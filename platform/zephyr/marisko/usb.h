#pragma once

#include <stdbool.h>
#include <stdint.h>

/*
 * Stemware's restricted Rome-compatible CDC upload interface.
 *
 * Supported commands:
 *   0x01 PING
 *   0x02 DISK_INFO       -> OK + 512-byte SP1F header
 *   0x04 SONG_BEGIN      -> OK + song index
 *   0x05 SONG_BLOCK      -> OK
 *   0x06 SONG_COMMIT     -> OK
 *   0x08 CATALOG_READ    -> OK + 8 x 512-byte catalog
 *   0x09 SONG_MULTIBLOCK count[2 LE] + count x 512-byte blocks -> one ACK
 *   0x0C READ_BLOCK       block address[4 LE] -> OK + 512-byte block
 *
 * Formatting, raw arbitrary writes, destructive write tests, EXT_CSD writes,
 * remote power-off, and undocumented diagnostic commands are not exposed.
 */

bool usb_cdc_init(void);
bool usb_cdc_connected(void);
bool usb_upload_active(void);
uint32_t usb_upload_progress_permille(void);
bool usb_power_off_requested(void); /* always false until a safe host command exists */
void usb_cdc_poll(void);

/* Stemware: refresh the Guardian storage heartbeat after each verified block. */
void usb_set_storage_heartbeat_hook(void (*hook)(void));
