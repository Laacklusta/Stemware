#include "stemware/marisko_usb.h"

#include <stddef.h>
#include <string.h>

static uint32_t read_u32_le(const uint8_t p[4])
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t read_u16_le(const uint8_t p[2])
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static bool send_response(sw_marisko_usb_server_t *s, uint8_t status,
                          const uint8_t *payload, uint32_t length)
{
    uint8_t header[SW_MARISKO_USB_HEADER_SIZE] = {
        status,
        (uint8_t)length,
        (uint8_t)(length >> 8),
        (uint8_t)(length >> 16),
        (uint8_t)(length >> 24)
    };
    if (!s->io.write_all(s->io.context, header, sizeof(header))) return false;
    return length == 0u || s->io.write_all(s->io.context, payload, length);
}

static bool send_ok(sw_marisko_usb_server_t *s, const uint8_t *p, uint32_t n)
{
    return send_response(s, SW_MARISKO_USB_STATUS_OK, p, n);
}

static bool send_error(sw_marisko_usb_server_t *s)
{
    return send_response(s, SW_MARISKO_USB_STATUS_ERR, NULL, 0u);
}

static void finish_audio(sw_marisko_usb_server_t *s, bool committed)
{
    if (!s->audio_paused) return;
    s->audio_paused = false;
    if (s->io.upload_finished != NULL)
        s->io.upload_finished(s->io.context, committed);
}

static uint8_t s_catalog_response[SW_MARISKO_USB_CATALOG_BYTES];

static bool send_catalog_read(sw_marisko_usb_server_t *s)
{
    if (s->storage.read_catalog_block == NULL) return send_error(s);

    /* Stage all catalog blocks before replying. Sending zero-filled blocks
     * after a storage read error would make a damaged/temporarily unavailable
     * catalog look like a valid empty library to Rome. Static storage avoids a
     * 4 KiB stack allocation on the nRF52840. */
    for (uint8_t i = 0u; i < 8u; ++i) {
        if (!s->storage.read_catalog_block(s->storage.context, i,
                                           &s_catalog_response[(uint32_t)i *
                                                               SW_MARISKO_BLOCK_SIZE]))
            return send_error(s);
    }
    return send_ok(s, s_catalog_response, SW_MARISKO_USB_CATALOG_BYTES);
}

static bool read_usb_block(void *context, uint8_t block[SW_MARISKO_BLOCK_SIZE])
{
    sw_marisko_usb_server_t *s = (sw_marisko_usb_server_t *)context;
    return s->io.read_exact(s->io.context, block, SW_MARISKO_BLOCK_SIZE);
}

bool sw_marisko_usb_server_init(sw_marisko_usb_server_t *s,
                                const sw_marisko_usb_io_t *io,
                                const sw_marisko_upload_ops_t *storage)
{
    if (s == NULL || io == NULL || storage == NULL ||
        io->read_exact == NULL || io->write_all == NULL ||
        storage->begin_song == NULL || storage->write_single == NULL ||
        storage->multi_begin == NULL || storage->multi_write == NULL ||
        storage->multi_end == NULL || storage->read_block == NULL ||
        storage->commit_song == NULL || storage->abort_song == NULL)
        return false;

    memset(s, 0, sizeof(*s));
    s->io = *io;
    s->storage = *storage;
    return true;
}

void sw_marisko_usb_server_set_read_only(sw_marisko_usb_server_t *s, bool read_only)
{
    if (s == NULL) return;
    s->read_only = read_only;
    if (read_only && sw_marisko_upload_state(&s->upload) == SW_MARISKO_UPLOAD_ACTIVE) {
        sw_marisko_upload_abort(&s->upload);
        finish_audio(s, false);
    }
}

bool sw_marisko_usb_handle_one(sw_marisko_usb_server_t *s)
{
    if (s == NULL || s->io.read_exact == NULL || s->io.write_all == NULL)
        return false;

    uint8_t header[SW_MARISKO_USB_HEADER_SIZE];
    if (!s->io.read_exact(s->io.context, header, sizeof(header))) {
        sw_marisko_usb_disconnect(s);
        return false;
    }

    const uint8_t command = header[0];
    const uint32_t payload_length = read_u32_le(&header[1]);

    if (command == SW_MARISKO_USB_CMD_PING && payload_length == 0u)
        return send_ok(s, NULL, 0u);

    /* Read-only product identity, deliberately separate from Marisko's
     * empty PING response so a host can identify Stemware without touching
     * the disk or changing the legacy Rome wire contract. */
    if (command == SW_STEMWARE_USB_CMD_FIRMWARE_INFO && payload_length == 0u) {
        static const uint8_t firmware_info[SW_STEMWARE_FIRMWARE_INFO_SIZE] = {
            'S', 'T', 'E', 'M', 'W', 'A', 'R', 'E', 1u, 0u, 0u
        };
        return send_ok(s, firmware_info, sizeof(firmware_info));
    }

    if (command == SW_MARISKO_USB_CMD_DISK_INFO && payload_length == 0u) {
        uint8_t info[SW_MARISKO_BLOCK_SIZE];
        if (s->storage.read_disk_info == NULL ||
            !s->storage.read_disk_info(s->storage.context, info))
            return send_error(s);
        return send_ok(s, info, sizeof(info));
    }

    if (command == SW_MARISKO_USB_CMD_CATALOG_READ && payload_length == 0u)
        return send_catalog_read(s);

    /* Rome's block-dump command is read-only and is useful for verifying
     * catalog/data extents without exposing any arbitrary-write operation. */
    if (command == SW_MARISKO_USB_CMD_READ_BLOCK) {
        if (payload_length != 4u) {
            (void)send_error(s);
            return false;
        }
        uint8_t address_bytes[4];
        uint8_t block[SW_MARISKO_BLOCK_SIZE];
        if (!s->io.read_exact(s->io.context, address_bytes, sizeof(address_bytes))) {
            sw_marisko_usb_disconnect(s);
            return false;
        }
        if (!s->storage.read_block(s->storage.context,
                                   read_u32_le(address_bytes), block))
            return send_error(s);
        return send_ok(s, block, sizeof(block));
    }

    if (command == SW_MARISKO_CMD_SONG_BEGIN) {
        if (payload_length != 28u && payload_length != 32u) {
            (void)send_error(s);
            return false;
        }
        uint8_t payload[32] = {0};
        if (!s->io.read_exact(s->io.context, payload, payload_length)) {
            sw_marisko_usb_disconnect(s);
            return false;
        }
        if (s->read_only) return send_error(s);

        if (sw_marisko_upload_state(&s->upload) == SW_MARISKO_UPLOAD_ACTIVE)
            sw_marisko_upload_abort(&s->upload);
        finish_audio(s, false);

        /* Marisko pauses playback before the first catalog/eMMC access so the
         * audio feed thread cannot contend with the upload stream. */
        if (s->io.pause_audio != NULL) {
            s->io.pause_audio(s->io.context);
            s->audio_paused = true;
        }

        const uint32_t audio_blocks = read_u32_le(&payload[24]);
        const uint32_t level_blocks = payload_length >= 32u ?
                                      read_u32_le(&payload[28]) : 0u;
        if (!sw_marisko_upload_begin(&s->upload, &s->storage, payload,
                                     audio_blocks, level_blocks)) {
            finish_audio(s, false);
            return send_error(s);
        }
        sw_marisko_upload_set_progress_hook(&s->upload,
                                            s->io.storage_progress,
                                            s->io.context);
        if (s->io.storage_progress != NULL)
            s->io.storage_progress(s->io.context);

        uint8_t response[2] = {
            (uint8_t)s->upload.song_index,
            (uint8_t)(s->upload.song_index >> 8)
        };
        return send_ok(s, response, sizeof(response));
    }

    if (command == SW_MARISKO_CMD_SONG_BLOCK) {
        if (payload_length != SW_MARISKO_BLOCK_SIZE) {
            (void)send_error(s);
            return false;
        }
        uint8_t block[SW_MARISKO_BLOCK_SIZE];
        if (!s->io.read_exact(s->io.context, block, sizeof(block))) {
            sw_marisko_usb_disconnect(s);
            return false;
        }
        if (s->read_only) return send_error(s);
        if (!sw_marisko_upload_single_block(&s->upload, block)) {
            finish_audio(s, false);
            return send_error(s);
        }
        return send_ok(s, NULL, 0u);
    }

    if (command == SW_MARISKO_CMD_SONG_MULTIBLOCK) {
        if (payload_length != 2u) {
            (void)send_error(s);
            return false;
        }
        uint8_t count_bytes[2];
        if (!s->io.read_exact(s->io.context, count_bytes, sizeof(count_bytes))) {
            sw_marisko_usb_disconnect(s);
            return false;
        }
        const uint16_t count = read_u16_le(count_bytes);
        if (s->read_only) {
            (void)send_error(s);
            sw_marisko_usb_disconnect(s);
            return false;
        }
        if (!sw_marisko_upload_multiblock_stream(&s->upload, count,
                                                  read_usb_block, s)) {
            (void)send_error(s);
            /* A short/failed batch may leave raw block bytes queued. Close the
             * transport instead of interpreting those bytes as a new header. */
            sw_marisko_usb_disconnect(s);
            return false;
        }
        /* Rome expects one ACK after the entire batch, not one per block. */
        return send_ok(s, NULL, 0u);
    }

    if (command == SW_MARISKO_CMD_SONG_COMMIT && payload_length == 0u) {
        if (s->read_only) return send_error(s);
        if (!sw_marisko_upload_commit(&s->upload)) {
            finish_audio(s, false);
            return send_error(s);
        }
        if (s->io.song_committed != NULL)
            s->io.song_committed(s->io.context, s->upload.song_index,
                                 s->upload.start_block, s->upload.audio_blocks);
        finish_audio(s, true);
        return send_ok(s, NULL, 0u);
    }

    /* This compact server only owns the song path. Do not silently consume
     * arbitrary/possibly huge payloads for commands it does not implement. */
    const bool response_sent = send_error(s);
    /* A command with no payload is fully consumed even when unsupported.
     * Return a protocol error but keep the CDC session alive so Rome can
     * continue with read-only catalog inspection after optional diagnostics.
     * Unknown commands with payloads still require transport resynchronization. */
    return response_sent && payload_length == 0u;
}

void sw_marisko_usb_disconnect(sw_marisko_usb_server_t *s)
{
    if (s == NULL) return;
    if (sw_marisko_upload_state(&s->upload) == SW_MARISKO_UPLOAD_ACTIVE)
        sw_marisko_upload_abort(&s->upload);
    finish_audio(s, false);
}

bool sw_marisko_usb_upload_active(const sw_marisko_usb_server_t *s)
{
    return s != NULL &&
           sw_marisko_upload_state(&s->upload) == SW_MARISKO_UPLOAD_ACTIVE;
}

uint32_t sw_marisko_usb_upload_progress_permille(const sw_marisko_usb_server_t *s)
{
    if (s == NULL || s->upload.total_blocks == 0u ||
        sw_marisko_upload_state(&s->upload) != SW_MARISKO_UPLOAD_ACTIVE)
        return 0u;
    const uint64_t progress =
        (uint64_t)s->upload.blocks_written * 1000u / s->upload.total_blocks;
    return (uint32_t)(progress > 1000u ? 1000u : progress);
}
