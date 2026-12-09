#include "marisko_usb_cdc.h"

#include "marisko_emmc.h"
#include "stemware/marisko_usb.h"

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>
#include <string.h>

RING_BUF_DECLARE(g_marisko_rx, 65536);

static const struct device *g_cdc_dev;
static sw_marisko_emmc_t g_storage;
static sw_marisko_usb_server_t g_server;
static bool g_initialized;
static bool g_dtr_was_set;

static void cdc_irq_callback(const struct device *dev, void *user_data)
{
    ARG_UNUSED(user_data);
    while (uart_irq_update(dev) && uart_irq_is_pending(dev)) {
        if (uart_irq_rx_ready(dev)) {
            uint8_t *dst = NULL;
            const uint32_t space = ring_buf_put_claim(&g_marisko_rx, &dst, 4096u);
            if (space == 0u) {
                uint8_t discard[64];
                (void)uart_fifo_read(dev, discard, sizeof(discard));
                ring_buf_put_finish(&g_marisko_rx, 0u);
                continue;
            }
            const int n = uart_fifo_read(dev, dst, space);
            ring_buf_put_finish(&g_marisko_rx, n > 0 ? (uint32_t)n : 0u);
        }
    }
}

static bool cdc_read_exact(void *context, uint8_t *data, uint32_t length)
{
    ARG_UNUSED(context);
    uint32_t received = 0u;
    const uint32_t started = k_uptime_get_32();

    while (received < length) {
        const uint32_t n = ring_buf_get(&g_marisko_rx, data + received,
                                        length - received);
        received += n;
        if (received == length) return true;

        /* A stalled host must not leave the command parser blocked forever.
         * The host's normal 96-block batch is coalesced and fits in this ring. */
        if ((uint32_t)(k_uptime_get_32() - started) >= 1500u)
            return false;
        k_sleep(K_TICKS(1));
    }
    return true;
}

static bool cdc_write_all(void *context, const uint8_t *data, uint32_t length)
{
    ARG_UNUSED(context);
    if (g_cdc_dev == NULL || data == NULL) return false;
    for (uint32_t i = 0u; i < length; ++i)
        uart_poll_out(g_cdc_dev, data[i]);
    return true;
}

bool sw_marisko_usb_cdc_init(void)
{
    if (g_initialized) return true;
    g_cdc_dev = DEVICE_DT_GET_ONE(zephyr_cdc_acm_uart);
    if (!device_is_ready(g_cdc_dev)) {
        g_cdc_dev = NULL;
        return false;
    }

    if (!sw_marisko_emmc_init(&g_storage)) {
        g_cdc_dev = NULL;
        return false;
    }

    sw_marisko_upload_ops_t storage_ops;
    if (!sw_marisko_emmc_upload_ops(&g_storage, &storage_ops)) {
        sw_marisko_emmc_deinit(&g_storage);
        g_cdc_dev = NULL;
        return false;
    }

    const sw_marisko_usb_io_t io = {
        .context = NULL,
        .read_exact = cdc_read_exact,
        .write_all = cdc_write_all
    };
    if (!sw_marisko_usb_server_init(&g_server, &io, &storage_ops)) {
        sw_marisko_emmc_deinit(&g_storage);
        g_cdc_dev = NULL;
        return false;
    }

    ring_buf_reset(&g_marisko_rx);
    uart_irq_callback_set(g_cdc_dev, cdc_irq_callback);
    uart_irq_rx_enable(g_cdc_dev);
    g_dtr_was_set = false;
    g_initialized = true;
    return true;
}

bool sw_marisko_usb_cdc_connected(void)
{
    if (g_cdc_dev == NULL) return false;
    uint32_t dtr = 0u;
    return uart_line_ctrl_get(g_cdc_dev, UART_LINE_CTRL_DTR, &dtr) == 0 && dtr != 0u;
}

bool sw_marisko_usb_cdc_upload_active(void)
{
    return g_initialized &&
           sw_marisko_upload_state(&g_server.upload) == SW_MARISKO_UPLOAD_ACTIVE;
}

void sw_marisko_usb_cdc_poll(void)
{
    if (!g_initialized || g_cdc_dev == NULL) return;

    const bool dtr = sw_marisko_usb_cdc_connected();
    if (g_dtr_was_set && !dtr) {
        sw_marisko_usb_disconnect(&g_server);
        ring_buf_reset(&g_marisko_rx);
    }
    g_dtr_was_set = dtr;
    /* Match Marisko: raw-libusb clients may not assert CDC DTR. DTR is only
     * a disconnect hint; queued bulk data is authoritative. */
    if (ring_buf_size_get(&g_marisko_rx) < SW_MARISKO_USB_HEADER_SIZE)
        return;

    if (!sw_marisko_usb_handle_one(&g_server)) {
        /* Malformed or truncated batch: close the parser state and discard
         * queued tail bytes so they can never be mistaken for a new header. */
        sw_marisko_usb_disconnect(&g_server);
        ring_buf_reset(&g_marisko_rx);
    }
}

void sw_marisko_usb_cdc_deinit(void)
{
    if (!g_initialized) return;
    sw_marisko_usb_disconnect(&g_server);
    uart_irq_rx_disable(g_cdc_dev);
    ring_buf_reset(&g_marisko_rx);
    sw_marisko_emmc_deinit(&g_storage);
    g_cdc_dev = NULL;
    g_initialized = false;
    g_dtr_was_set = false;
}
