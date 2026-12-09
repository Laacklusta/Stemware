#ifndef STEMWARE_MARISKO_EMMC_H
#define STEMWARE_MARISKO_EMMC_H

#include "stemware/sp1_disk.h"
#include <stdbool.h>

typedef struct {
    sw_sp1_disk_t disk;
    bool initialized;
} sw_marisko_emmc_t;

bool sw_marisko_emmc_init(sw_marisko_emmc_t *storage);
void sw_marisko_emmc_deinit(sw_marisko_emmc_t *storage);
bool sw_marisko_emmc_upload_ops(sw_marisko_emmc_t *storage,
                                sw_marisko_upload_ops_t *ops);

#endif
