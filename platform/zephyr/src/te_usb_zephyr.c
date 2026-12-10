#include "te_usb_zephyr.h"
#include "te_emmc_zephyr.h"
#include "stemware/te_usb.h"
#include "stemware/te_library.h"
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/sys/atomic.h>

#define TE_CDC_RX_SIZE 65536u
#define TE_CDC_TIMEOUT_MS 10000u

RING_BUF_DECLARE(s_te_rx, TE_CDC_RX_SIZE);
static const struct device *s_cdc;
static sw_te_usb_server_t s_server;
static sw_te_library_t s_library;
static atomic_t s_overflow;
static bool s_started;

static bool read_exact(void *ctx, uint8_t *out, uint32_t len)
{
    (void)ctx;
    if (out == NULL || s_cdc == NULL) return false;
    uint32_t got = 0u;
    const int64_t deadline = k_uptime_get() + TE_CDC_TIMEOUT_MS;
    while (got < len) {
        if (atomic_get(&s_overflow) != 0) return false;
        got += ring_buf_get(&s_te_rx, out + got, len - got);
        if (got == len) return true;
        if (k_uptime_get() >= deadline) return false;
        k_sleep(K_TICKS(1));
    }
    return true;
}

static bool write_all(void *ctx, const uint8_t *data, uint32_t len)
{
    (void)ctx;
    if (data == NULL || s_cdc == NULL) return false;
    for (uint32_t i = 0u; i < len; i++) uart_poll_out(s_cdc, data[i]);
    return true;
}

static void disconnect(void *ctx)
{
    (void)ctx;
    atomic_set(&s_overflow, 0);
    ring_buf_reset(&s_te_rx);
}

static void rx_irq(const struct device *dev, void *ctx)
{
    (void)ctx;
    while (uart_irq_update(dev) && uart_irq_is_pending(dev)) {
        if (!uart_irq_rx_ready(dev)) continue;
        uint8_t *dst = NULL;
        const uint32_t space = ring_buf_put_claim(&s_te_rx, &dst, 2048u);
        if (space == 0u) {
            atomic_set(&s_overflow, 1);
            uint8_t scratch[64];
            (void)uart_fifo_read(dev, scratch, sizeof(scratch));
            continue;
        }
        const int n = uart_fifo_read(dev, dst, space);
        ring_buf_put_finish(&s_te_rx, n > 0 ? (uint32_t)n : 0u);
    }
}

bool sw_te_usb_zephyr_init(void)
{
    if (s_started) return true;
    s_cdc = DEVICE_DT_GET_ONE(zephyr_cdc_acm_uart);
    if (!device_is_ready(s_cdc)) return false;

    /* Validate stock media read-only before exposing this protocol. */
    if (!sw_te_library_mount(&s_library, NULL, sw_te_zephyr_read_sector,
                             sw_te_zephyr_capacity_sectors())) return false;

    ring_buf_reset(&s_te_rx);
    atomic_set(&s_overflow, 0);
    uart_irq_callback_user_data_set(s_cdc, rx_irq, NULL);
    uart_irq_rx_enable(s_cdc);

    sw_te_usb_io_t io = {
        .context = NULL,
        .read_exact = read_exact,
        .write_all = write_all,
        .disconnect = disconnect
    };
    sw_te_upload_ops_t ops;
    if (!sw_te_zephyr_upload_ops(&ops) ||
        !sw_te_usb_server_init(&s_server, &io, &ops)) {
        uart_irq_rx_disable(s_cdc);
        return false;
    }
    s_started = true;
    return true;
}

bool sw_te_usb_zephyr_poll(void)
{
    return s_started && sw_te_usb_handle_one(&s_server);
}

void sw_te_usb_zephyr_set_read_only(bool read_only)
{
    if (s_started) sw_te_usb_server_set_read_only(&s_server, read_only);
}

bool sw_te_usb_zephyr_upload_active(void)
{
    return s_started && sw_te_usb_upload_active(&s_server);
}
