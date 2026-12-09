#ifndef STEMWARE_SP01_ZEPHYR_PLATFORM_H
#define STEMWARE_SP01_ZEPHYR_PLATFORM_H

#include "stemware/app.h"

/*
 * Compile-only adapter. All hardware service initialization is deliberately
 * refused until the board revision, peripheral ownership, watchdog handoff,
 * and recovery path have been verified.
 */
bool sw_sp01_zephyr_platform_init(sw_app_platform_t *platform);

#endif
