#include "marisko_usb_zephyr.h"

#include "marisko_emmc.h"
#include "audio.h"
#include "codec.h"
#include "usb.h"
#include "stemware/marisko_usb.h"
#include "emmc.h"
#include "util.h"

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/sys/atomic.h>
#include <string.h>

#define SW_USB_RX_RING_SIZE 65536u
#define SW_USB_READ_TIMEOUT_MS 1500u
#define SW_USB_UPLOAD_IDLE_TIMEOUT_MS 10000u

RING_BUF_DECLARE(s_rx_ring, SW_USB_RX_RING_SIZE);

static const struct device *s_cdc;
static sw_marisko_emmc_t s_storage;
static sw_marisko_usb_server_t s_server;
static sw_sp1_disk_header_t s_committed_header; /* main-thread-only callback scratch */
static sw_sp1_disk_header_t s_startup_header; /* init-only song scan scratch */
static bool s_started;
static bool s_dtr_was_set;
static int64_t s_last_command_ms;
static bool s_discard_rx_until_quiet;
static bool s_read_only;
static int64_t s_discard_quiet_since_ms;
static void (*s_storage_heartbeat_hook)(void);
static atomic_t s_upload_active;
static atomic_t s_rx_overflow;
static atomic_t s_upload_progress;
static bool s_audio_was_playing;

static void cdc_irq(const struct device *dev, void *user_data)
{
    (void)user_data;
    while (uart_irq_update(dev) && uart_irq_is_pending(dev)) {
        if (!uart_irq_rx_ready(dev)) continue;

        uint8_t *dst = NULL;
        const uint32_t space = ring_buf_put_claim(&s_rx_ring, &dst, 4096u);
        if (space == 0u) {
            /* Never silently splice a truncated USB stream into a later command. */
            atomic_set(&s_rx_overflow, 1);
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
        if (atomic_get(&s_rx_overflow) != 0) return false;
        received += ring_buf_get(&s_rx_ring, data + received, length - received);
        if (atomic_get(&s_rx_overflow) != 0) return false;
        if (received == length) return true;

        if (k_uptime_get() >= deadline) return false;

        /* Yield to the UDC/CDC worker instead of spinning and starving USB RX. */
        k_sleep(K_TICKS(1));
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

void sw_marisko_usb_zephyr_set_storage_heartbeat_hook(void (*hook)(void))
{
    s_storage_heartbeat_hook = hook;
}

void sw_marisko_usb_zephyr_set_read_only(bool read_only)
{
    s_read_only = read_only;
    if (s_started)
        sw_marisko_usb_server_set_read_only(&s_server, read_only);
}

static void update_upload_ui_state(void)
{
    const bool active = sw_marisko_usb_upload_active(&s_server);
    atomic_set(&s_upload_active, active ? 1 : 0);
    atomic_set(&s_upload_progress,
               (atomic_val_t)sw_marisko_usb_upload_progress_permille(&s_server));
    audio_set_storage_busy(active);
}

static void cdc_storage_progress(void *context)
{
    (void)context;
    /* Keep the UI suppressed through the post-commit audio_load_song callback;
     * the command poll refreshes atomics after the whole command completes. */
    if (sw_marisko_usb_upload_active(&s_server))
        update_upload_ui_state();
    if (s_storage_heartbeat_hook != NULL)
        s_storage_heartbeat_hook();
}

static void begin_rx_discard_until_quiet(void)
{
    s_discard_rx_until_quiet = true;
    s_discard_quiet_since_ms = k_uptime_get();
}

static void cdc_pause_audio(void *context)
{
    (void)context;
    s_audio_was_playing = audio_is_playing();
    /* Publish upload state before pausing so the higher-priority UI thread
     * cannot restart playback during catalog reservation. */
    atomic_set(&s_upload_active, 1);
    atomic_set(&s_upload_progress, 0);
    audio_set_storage_busy(true);
}

static void cdc_upload_finished(void *context, bool committed)
{
    (void)context;
    audio_set_storage_busy(false);
    /* A failed/interrupted upload leaves the old catalog song intact. Restore
     * playback only if it was playing before the upload began. A committed
     * upload loads the new song paused, matching the Marisko UI behavior. */
    if (!committed && s_audio_was_playing)
        audio_play();
    s_audio_was_playing = false;
}

static void cdc_song_committed(void *context, uint16_t song_index,
                               uint32_t start_block, uint32_t audio_blocks)
{
    sw_marisko_emmc_t *storage = context;
    if (storage == NULL || !storage->initialized) return;

    if (!sw_sp1_disk_read_header(&storage->disk, &s_committed_header)) return;
    audio_set_source(AUDIO_SRC_ADPCM);
    audio_set_playlist(s_committed_header.song_count, song_index);
    audio_set_levels_enabled(s_committed_header.version >= 2u);
    audio_load_song(start_block, audio_blocks);
}

bool sw_marisko_usb_zephyr_init(void)
{
    if (s_started) return true;

    s_cdc = DEVICE_DT_GET_ONE(zephyr_cdc_acm_uart);
    if (!device_is_ready(s_cdc)) return false;

    /* eMMC init only validates the existing SP1F v3 disk. It never formats. */
    if (!sw_marisko_emmc_init(&s_storage)) return false;

    /* Reuse Marisko's proven CS42L42/TAS2505 and I2S playback path. The
     * Marisko UI loop owns Play/Pause, so initialize the stream paused. */
    if (!codec_init()) {
        codec_power_down();
        sw_marisko_emmc_deinit(&s_storage);
        return false;
    }
    if (!audio_init()) {
        codec_power_down();
        sw_marisko_emmc_deinit(&s_storage);
        return false;
    }

    if (sw_sp1_disk_read_header(&s_storage.disk, &s_startup_header)) {
        audio_set_levels_enabled(s_startup_header.version >= 2u);
        for (uint16_t i = 0u; i < s_startup_header.song_count; ++i) {
            sw_sp1_disk_song_t song;
            if (sw_sp1_disk_read_song(&s_storage.disk, i, &song) &&
                song.name[0] != '\0' && song.block_count != 0u) {
                audio_set_source(AUDIO_SRC_ADPCM);
                audio_set_playlist(s_startup_header.song_count, i);
                audio_load_song(song.block_start, song.block_count);
                break;
            }
        }
    }

    sw_marisko_upload_ops_t storage_ops;
    if (!sw_marisko_emmc_upload_ops(&s_storage, &storage_ops)) {
        if (!audio_shutdown(1000u)) return false;
        codec_power_down();
        sw_marisko_emmc_deinit(&s_storage);
        return false;
    }

    const sw_marisko_usb_io_t io = {
        .context = &s_storage,
        .read_exact = cdc_read_exact,
        .write_all = cdc_write_all,
        .pause_audio = cdc_pause_audio,
        .upload_finished = cdc_upload_finished,
        .storage_progress = cdc_storage_progress,
        .song_committed = cdc_song_committed
    };
    if (!sw_marisko_usb_server_init(&s_server, &io, &storage_ops)) {
        if (!audio_shutdown(1000u)) return false;
        codec_power_down();
        sw_marisko_emmc_deinit(&s_storage);
        return false;
    }

    ring_buf_reset(&s_rx_ring);
    uart_irq_callback_set(s_cdc, cdc_irq);
    uart_irq_rx_enable(s_cdc);
    s_dtr_was_set = false;
    s_last_command_ms = 0;
    s_discard_rx_until_quiet = false;
    s_discard_quiet_since_ms = 0;
    atomic_set(&s_upload_active, 0);
    atomic_set(&s_upload_progress, 0);
    atomic_set(&s_rx_overflow, 0);
    s_audio_was_playing = false;
    sw_marisko_usb_server_set_read_only(&s_server, s_read_only);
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
        update_upload_ui_state();
        begin_rx_discard_until_quiet();
    }
    s_dtr_was_set = connected;

    /* Ring overflow means bytes were lost: abort the current command/session
     * and drain to a quiet transport before accepting another header. */
    if (atomic_get(&s_rx_overflow) != 0 && !s_discard_rx_until_quiet) {
        sw_marisko_usb_disconnect(&s_server);
        update_upload_ui_state();
        begin_rx_discard_until_quiet();
        s_last_command_ms = 0;
    }

    /* If a batch fails, Rome may already have queued the remainder of its
     * coalesced write. Drain those bytes until the transport has been quiet
     * for 100 ms; otherwise a tail block could be misread as a new command. */
    if (s_discard_rx_until_quiet) {
        uint8_t discard[256];
        const uint32_t dropped = ring_buf_get(&s_rx_ring, discard, sizeof(discard));
        const int64_t now = k_uptime_get();
        if (dropped != 0u) {
            s_discard_quiet_since_ms = now;
        } else if (now - s_discard_quiet_since_ms >= 100) {
            s_discard_rx_until_quiet = false;
            atomic_set(&s_rx_overflow, 0);
        }
        return;
    }

    /* Rome opens CDC bulk endpoints directly with libusb and does not assert
     * DTR. A DTR edge therefore cannot be the only disconnect signal: if the
     * host vanishes between two batches, release the CMD25 session after a
     * bounded idle period instead of holding the eMMC bus indefinitely. */
    if (sw_marisko_upload_state(&s_server.upload) == SW_MARISKO_UPLOAD_ACTIVE &&
        s_last_command_ms != 0 &&
        (k_uptime_get() - s_last_command_ms) >= SW_USB_UPLOAD_IDLE_TIMEOUT_MS) {
        sw_marisko_usb_disconnect(&s_server);
        update_upload_ui_state();
        begin_rx_discard_until_quiet();
        s_last_command_ms = 0;
        return;
    }

    /* Do not enter the blocking parser until a complete command header is
     * buffered. Raw libusb clients need not assert CDC DTR. */
    if (ring_buf_size_get(&s_rx_ring) < SW_MARISKO_USB_HEADER_SIZE)
        return;

    if (!sw_marisko_usb_handle_one(&s_server)) {
        sw_marisko_usb_disconnect(&s_server);
        update_upload_ui_state();
        begin_rx_discard_until_quiet();
        s_last_command_ms = 0;
    } else {
        update_upload_ui_state();
        s_last_command_ms = k_uptime_get();
    }
}

void sw_marisko_usb_zephyr_deinit(void)
{
    if (!s_started) return;
    sw_marisko_usb_disconnect(&s_server);
    update_upload_ui_state();
    if (!audio_shutdown(1000u)) return;
    codec_power_down();
    uart_irq_rx_disable(s_cdc);
    ring_buf_reset(&s_rx_ring);
    sw_marisko_emmc_deinit(&s_storage);
    s_started = false;
    s_dtr_was_set = false;
    s_last_command_ms = 0;
    s_discard_rx_until_quiet = false;
    s_discard_quiet_since_ms = 0;
    s_cdc = NULL;
}

/* Compatibility entry points used by Marisko's tested SP-1 UI loop. The
 * underlying command server is Stemware's restricted Rome implementation:
 * it intentionally does not expose DISK_FORMAT, WRITE_PROBE, WRITE_STRESS,
 * raw writes, or POWER_OFF commands. */
bool usb_cdc_init(void)
{
    return sw_marisko_usb_zephyr_init();
}

bool usb_cdc_connected(void)
{
    if (!s_started || s_cdc == NULL) return false;
    uint32_t dtr = 0u;
    return uart_line_ctrl_get(s_cdc, UART_LINE_CTRL_DTR, &dtr) == 0 && dtr != 0u;
}

bool usb_upload_active(void)
{
    return atomic_get(&s_upload_active) != 0;
}

uint32_t usb_upload_progress_permille(void)
{
    return (uint32_t)atomic_get(&s_upload_progress);
}

bool usb_power_off_requested(void)
{
    return false; /* Host power-off is intentionally not exposed yet. */
}

void usb_cdc_poll(void)
{
    sw_marisko_usb_zephyr_poll();
}
