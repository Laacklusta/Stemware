#ifndef STEMWARE_MARISKO_USB_H
#define STEMWARE_MARISKO_USB_H

#include "stemware/marisko_upload.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SW_MARISKO_USB_STATUS_OK  0x00u
#define SW_MARISKO_USB_STATUS_ERR 0xFFu
#define SW_MARISKO_USB_CMD_PING       0x01u
#define SW_MARISKO_USB_CMD_DISK_INFO  0x02u
#define SW_MARISKO_USB_CMD_CATALOG_READ 0x08u
#define SW_MARISKO_USB_CMD_READ_BLOCK 0x0Cu
#define SW_MARISKO_USB_CATALOG_BYTES  (8u * SW_MARISKO_BLOCK_SIZE)
#define SW_MARISKO_USB_HEADER_SIZE 5u

/* read_exact must be bounded, yield while waiting for USB and service the
 * watchdog from the owning application task. write_all must transmit all bytes
 * or return false. This adapter does not depend on Zephyr USB APIs. */
typedef struct {
    void *context;
    bool (*read_exact)(void *context, uint8_t *data, uint32_t length);
    bool (*write_all)(void *context, const uint8_t *data, uint32_t length);
    /* Optional playback coordination for a shared eMMC/audio bus. */
    void (*pause_audio)(void *context);
    /* Called once when the upload ends; committed=true leaves the new song paused. */
    void (*upload_finished)(void *context, bool committed);
    /* Called after each successfully written/verified block to refresh Guardian. */
    void (*storage_progress)(void *context);
    void (*song_committed)(void *context, uint16_t song_index,
                           uint32_t start_block, uint32_t audio_blocks);
} sw_marisko_usb_io_t;

typedef struct {
    sw_marisko_upload_t upload;
    sw_marisko_upload_ops_t storage;
    sw_marisko_usb_io_t io;
    bool audio_paused;
    bool read_only;
} sw_marisko_usb_server_t;

void sw_marisko_usb_server_set_read_only(sw_marisko_usb_server_t *server, bool read_only);

bool sw_marisko_usb_server_init(sw_marisko_usb_server_t *server,
                                const sw_marisko_usb_io_t *io,
                                const sw_marisko_upload_ops_t *storage);

/* Process exactly one request/response transaction. Returns false on a
 * transport failure; the caller should close the USB session and may retry
 * after the host reconnects. A command-level rejection is ACKed with status
 * 0xFF and returns true. */
bool sw_marisko_usb_handle_one(sw_marisko_usb_server_t *server);
void sw_marisko_usb_disconnect(sw_marisko_usb_server_t *server);

/* Read-only upload progress for the device UI/Guardian. */
bool sw_marisko_usb_upload_active(const sw_marisko_usb_server_t *server);
uint32_t sw_marisko_usb_upload_progress_permille(const sw_marisko_usb_server_t *server);

#ifdef __cplusplus
}
#endif
#endif
