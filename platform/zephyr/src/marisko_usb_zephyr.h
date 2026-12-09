#ifndef STEMWARE_MARISKO_USB_ZEPHYR_H
#define STEMWARE_MARISKO_USB_ZEPHYR_H

#include <stdbool.h>

bool sw_marisko_usb_zephyr_init(void);
void sw_marisko_usb_zephyr_poll(void);
void sw_marisko_usb_zephyr_deinit(void);

#endif
