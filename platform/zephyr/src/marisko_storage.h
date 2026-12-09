#ifndef STEMWARE_MARISKO_STORAGE_H
#define STEMWARE_MARISKO_STORAGE_H

#include "stemware/marisko_upload.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SP-1 storage adapter built on the MIT-licensed Marisko eMMC and disk
 * drivers. Initialization is READ-ONLY with respect to disk contents:
 * it never formats, repartitions, or writes an unrecognized disk header. */
typedef struct {
    bool ready;
    bool pending;
    uint32_t pending_start;
    uint32_t pending_total;
} sw_marisko_storage_t;

bool sw_marisko_storage_init(sw_marisko_storage_t *storage);
void sw_marisko_storage_deinit(sw_marisko_storage_t *storage);
bool sw_marisko_storage_get_ops(sw_marisko_storage_t *storage,
                                sw_marisko_upload_ops_t *ops);
uint32_t sw_marisko_storage_capacity_blocks(void);

#ifdef __cplusplus
}
#endif
#endif
