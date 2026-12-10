#ifndef STEMWARE_MARISKO_USB_ZEPHYR_H
#define STEMWARE_MARISKO_USB_ZEPHYR_H

#include <stdbool.h>

bool sw_marisko_usb_zephyr_init(void);
void sw_marisko_usb_zephyr_poll(void);
void sw_marisko_usb_zephyr_deinit(void);
void sw_marisko_usb_zephyr_set_storage_heartbeat_hook(void (*hook)(void));
void sw_marisko_usb_zephyr_set_read_only(bool read_only);

#endif
