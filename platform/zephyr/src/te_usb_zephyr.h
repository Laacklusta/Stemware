#ifndef STEMWARE_TE_USB_ZEPHYR_H
#define STEMWARE_TE_USB_ZEPHYR_H
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Separate stock TE CDC server. Must not be started alongside the Marisko/Rome
 * USB server; the runtime selects exactly one protocol after read-only media
 * classification. Requires emmc_init() first. */
bool sw_te_usb_zephyr_init(void);
bool sw_te_usb_zephyr_poll(void);
void sw_te_usb_zephyr_set_read_only(bool read_only);
bool sw_te_usb_zephyr_upload_active(void);
#ifdef __cplusplus
}
#endif
#endif
