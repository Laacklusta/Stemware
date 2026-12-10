#ifndef STEMWARE_TE_EMMC_ZEPHYR_H
#define STEMWARE_TE_EMMC_ZEPHYR_H
#include "stemware/te_library.h"
#include "stemware/te_upload.h"
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Call only after emmc_init(). These adapters do not initialize, format or
 * write unless the transactional upload ops are explicitly invoked. */
uint32_t sw_te_zephyr_capacity_sectors(void);
bool sw_te_zephyr_read_sector(void *context,uint32_t sector,
 uint8_t data[SW_TE_SECTOR_SIZE]);
bool sw_te_zephyr_upload_ops(sw_te_upload_ops_t *ops);
#ifdef __cplusplus
}
#endif
#endif
