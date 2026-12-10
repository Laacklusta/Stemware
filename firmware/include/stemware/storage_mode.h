#ifndef STEMWARE_STORAGE_MODE_H
#define STEMWARE_STORAGE_MODE_H
#include "stemware/te_album.h"
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SW_STORAGE_MODE_BLOCK_SIZE 512u
#define SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR 16u
typedef enum {
 SW_STORAGE_MODE_IO_ERROR=0,
 SW_STORAGE_MODE_EMPTY,
 SW_STORAGE_MODE_STOCK_TE_VALID,
 SW_STORAGE_MODE_SP1F_V3,
 SW_STORAGE_MODE_UNKNOWN,
 SW_STORAGE_MODE_CORRUPT_STOCK_TE
} sw_storage_mode_t;
typedef bool (*sw_storage_read_block_fn)(void *context,uint32_t lba,uint8_t data[SW_STORAGE_MODE_BLOCK_SIZE]);
/* Read-only classifier: never writes or formats. Valid stock TE requires both
 * the metadata root and terminal marker to parse against physical capacity. */
sw_storage_mode_t sw_storage_classify(sw_storage_read_block_fn read_block,
 void *context,uint32_t capacity_blocks,uint32_t *stock_te_sectors);
#ifdef __cplusplus
}
#endif
#endif
