#ifndef STEMWARE_MARISKO_USB_CDC_H
#define STEMWARE_MARISKO_USB_CDC_H

#include <stdbool.h>

typedef struct sw_marisko_usb_cdc sw_marisko_usb_cdc_t;

/* Initialize the Zephyr CDC-ACM transport and the read-only-safe Marisko eMMC
 * adapter. This does not format the disk. It is compiled but not called by the
 * fail-closed platform entry point yet. */
bool sw_marisko_usb_cdc_init(void);
void sw_marisko_usb_cdc_poll(void);
void sw_marisko_usb_cdc_deinit(void);
bool sw_marisko_usb_cdc_connected(void);
bool sw_marisko_usb_cdc_upload_active(void);

#endif
