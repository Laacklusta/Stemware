#include "te_emmc_zephyr.h"
#include "../marisko/emmc.h"
#include "stemware/storage_mode.h"
#include <stddef.h>
static bool block_read(void*ctx,uint32_t lba,uint8_t data[512]){(void)ctx;return emmc_read_block(lba,data);}
static bool sector_read(void*ctx,uint32_t sector,uint8_t data[SW_TE_SECTOR_SIZE]){
 (void)ctx;uint32_t cap=sw_te_zephyr_capacity_sectors();
 if(!data||sector>=cap||sector>UINT32_MAX/SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR)return false;
 return emmc_read_blocks(sector*SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR,data,SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR);
}
uint32_t sw_te_zephyr_capacity_sectors(void){return emmc_capacity_blocks()/SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR;}
bool sw_te_zephyr_read_sector(void*ctx,uint32_t sector,uint8_t data[SW_TE_SECTOR_SIZE]){return sector_read(ctx,sector,data);}
static bool validate_target(void*ctx,uint32_t total,sw_te_upload_target_mode_t mode){
 (void)ctx;if(mode!=SW_TE_UPLOAD_TARGET_STOCK_TE||total<3u||total>sw_te_zephyr_capacity_sectors())return false;
 uint32_t sectors=0u;return sw_storage_classify(block_read,NULL,emmc_capacity_blocks(),&sectors)==SW_STORAGE_MODE_STOCK_TE_VALID&&sectors<=sw_te_zephyr_capacity_sectors();
}
static bool multi_begin(void*ctx,uint32_t lba,uint32_t n){(void)ctx;return n>0u&&lba<emmc_capacity_blocks()&&n<=emmc_capacity_blocks()-lba&&emmc_write_multi_begin(lba,n);}
static bool multi_write(void*ctx,const uint8_t data[512]){(void)ctx;return data&&emmc_write_multi_block(data);}
static bool multi_end(void*ctx){(void)ctx;return emmc_write_multi_end();}
static bool read_block(void*ctx,uint32_t lba,uint8_t data[512]){return block_read(ctx,lba,data);}
static bool flush(void*ctx){(void)ctx;return emmc_cache_flush();}
bool sw_te_zephyr_upload_ops(sw_te_upload_ops_t*ops){
 if(!ops||emmc_capacity_blocks()==0u)return false;
 *ops=(sw_te_upload_ops_t){.context=NULL,.validate_target=validate_target,
  .multi_begin=multi_begin,.multi_write=multi_write,.multi_end=multi_end,
  .read_block=read_block,.flush=flush};
 return true;
}
