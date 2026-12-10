#ifndef STEMWARE_MARISKO_EMMC_H
#define STEMWARE_MARISKO_EMMC_H

#include "stemware/sp1_disk.h"
#include <stdbool.h>

typedef struct {
    sw_sp1_disk_t disk;
    bool initialized;
} sw_marisko_emmc_t;

typedef void (*sw_marisko_watchdog_feed_fn)(void);
typedef void (*sw_marisko_progress_fn)(void);
void sw_marisko_emmc_set_watchdog_feed_hook(sw_marisko_watchdog_feed_fn hook);
void sw_marisko_emmc_watchdog_feed(void);
void sw_marisko_emmc_set_progress_hook(sw_marisko_progress_fn hook);
void sw_marisko_emmc_progress(void);

bool sw_marisko_emmc_init(sw_marisko_emmc_t *storage);
void sw_marisko_emmc_deinit(sw_marisko_emmc_t *storage);
bool sw_marisko_emmc_upload_ops(sw_marisko_emmc_t *storage,
                                sw_marisko_upload_ops_t *ops);

#endif
