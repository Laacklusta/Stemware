#ifndef STEMWARE_TE_USB_H
#define STEMWARE_TE_USB_H
#include "stemware/te_upload.h"
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SW_TE_USB_HEADER_SIZE 5u
#define SW_TE_USB_STATUS_OK 0u
#define SW_TE_USB_STATUS_ERR 0xFFu
#define SW_TE_USB_CMD_CAPABILITIES 0x1Fu
#define SW_TE_USB_PROTOCOL_VERSION 1u
#define SW_TE_USB_CAPABILITY_BYTES 8u
#define SW_TE_USB_CMD_ALBUM_BEGIN 0x20u
#define SW_TE_USB_CMD_ALBUM_BATCH 0x21u
#define SW_TE_USB_CMD_ALBUM_COMMIT 0x22u
#define SW_TE_USB_CMD_ALBUM_ABORT 0x23u
typedef struct {
 void *context;
 bool (*read_exact)(void *context,uint8_t *data,uint32_t length);
 bool (*write_all)(void *context,const uint8_t *data,uint32_t length);
 void (*disconnect)(void *context);
} sw_te_usb_io_t;
typedef struct {
 sw_te_usb_io_t io;
 sw_te_upload_ops_t storage;
 sw_te_upload_t upload;
 bool read_only;
 uint8_t metadata[SW_TE_SECTOR_SIZE];
} sw_te_usb_server_t;
bool sw_te_usb_server_init(sw_te_usb_server_t *server,const sw_te_usb_io_t *io,
 const sw_te_upload_ops_t *storage);
void sw_te_usb_server_set_read_only(sw_te_usb_server_t *server,bool read_only);
bool sw_te_usb_handle_one(sw_te_usb_server_t *server);
void sw_te_usb_disconnect(sw_te_usb_server_t *server);
bool sw_te_usb_upload_active(const sw_te_usb_server_t *server);
#ifdef __cplusplus
}
#endif
#endif
