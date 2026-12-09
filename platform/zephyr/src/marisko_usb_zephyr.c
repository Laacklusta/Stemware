#include "marisko_usb_zephyr.h"

#include "marisko_emmc.h"
#include "stemware/marisko_usb.h"
#include "emmc.h"
#include "util.h"

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>
#include <string.h>

#define SW_USB_RX_RING_SIZE 65536u
#define SW_USB_READ_TIMEOUT_MS 30000u

RING_BUF_DECLARE(s_rx_ring, SW_USB_RX_RING_SIZE);

static const struct device *s_cdc;
static sw_marisko_emmc_t s_storage;
static sw_marisko_usb_server_t s_server;
static bool s_started;
static bool s_dtr_was_set;

static void cdc_irq(const struct device *dev, void *user_data)
{
    (void)user_data;
    while (uart_irq_update(dev) && uart_irq_is_pending(dev)) {
        if (!uart_irq_rx_ready(dev)) continue;

        uint8_t *dst = NULL;
        const uint32_t space = ring_buf_put_claim(&s_rx_ring, &dst, 4096u);
        if (space == 0u) {
            uint8_t scratch[64];
            (void)uart_fifo_read(dev, scratch, sizeof(scratch));
            continue;
        }
        const int n = uart_fifo_read(dev, dst, space);
        ring_buf_put_finish(&s_rx_ring, n > 0 ? (uint32_t)n : 0u);
    }
}

static bool cdc_read_exact(void *context, uint8_t *data, uint32_t length)
{
    (void)context;
    if (data == NULL || s_cdc == NULL) return false;

    uint32_t received = 0u;
    const int64_t deadline = k_uptime_get() + SW_USB_READ_TIMEOUT_MS;
    while (received < length) {
        received += ring_buf_get(&s_rx_ring, data + received, length - received);
        if (received == length) return true;

        uint32_t dtr = 0u;
        if (uart_line_ctrl_get(s_cdc, UART_LINE_CTRL_DTR, &dtr) != 0 || dtr == 0u)
            return false;
        if (k_uptime_get() >= deadline) return false;

        /* Yield to the UDC/CDC worker instead of spinning and starving USB RX. */
        k_sleep(K_TICKS(1));
        feed_wdt();
    }
    return true;
}

static bool cdc_write_all(void *context, const uint8_t *data, uint32_t length)
{
    (void)context;
    if (data == NULL || s_cdc == NULL) return false;
    for (uint32_t i = 0u; i < length; ++i)
        uart_poll_out(s_cdc, data[i]);
    return true;
}

bool sw_marisko_usb_zephyr_init(void)
{
    if (s_started) return true;

    s_cdc = DEVICE_DT_GET_ONE(zephyr_cdc_acm_uart);
    if (!device_is_ready(s_cdc)) return false;

    /* eMMC init only validates the existing SP1F v3 disk. It never formats. */
    if (!sw_marisko_emmc_init(&s_storage)) return false;

    sw_marisko_upload_ops_t storage_ops;
    if (!sw_marisko_emmc_upload_ops(&s_storage, &storage_ops)) {
        sw_marisko_emmc_deinit(&s_storage);
        return false;
    }

    const sw_marisko_usb_io_t io = {
        .context = NULL,
        .read_exact = cdc_read_exact,
        .write_all = cdc_write_all
    };
    if (!sw_marisko_usb_server_init(&s_server, &io, &storage_ops)) {
        sw_marisko_emmc_deinit(&s_storage);
        return false;
    }

    ring_buf_reset(&s_rx_ring);
    uart_irq_callback_set(s_cdc, cdc_irq);
    uart_irq_rx_enable(s_cdc);
    s_dtr_was_set = false;
    s_started = true;
    return true;
}

void sw_marisko_usb_zephyr_poll(void)
{
    if (!s_started || s_cdc == NULL) return;

    uint32_t dtr = 0u;
    const bool connected =
        uart_line_ctrl_get(s_cdc, UART_LINE_CTRL_DTR, &dtr) == 0 && dtr != 0u;

    if (s_dtr_was_set && !connected) {
        sw_marisko_usb_disconnect(&s_server);
        ring_buf_reset(&s_rx_ring);
    }
    s_dtr_was_set = connected;

    /* Match Marisko's polling contract: do not enter the blocking parser until
     * a complete fixed-size command header is already buffered. */
    if (!connected || ring_buf_size_get(&s_rx_ring) < SW_MARISKO_USB_HEADER_SIZE)
        return;

    if (!sw_marisko_usb_handle_one(&s_server)) {
        sw_marisko_usb_disconnect(&s_server);
        ring_buf_reset(&s_rx_ring);
    }
}

void sw_marisko_usb_zephyr_deinit(void)
{
    if (!s_started) return;
    sw_marisko_usb_disconnect(&s_server);
    uart_irq_rx_disable(s_cdc);
    ring_buf_reset(&s_rx_ring);
    sw_marisko_emmc_deinit(&s_storage);
    s_started = false;
    s_dtr_was_set = false;
    s_cdc = NULL;
}
