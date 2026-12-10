#include "stemware/storage_mode.h"
#include "stemware/sp1_disk.h"
#include <string.h>
static uint32_t le32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
sw_storage_mode_t sw_storage_classify(sw_storage_read_block_fn read_block,void*ctx,uint32_t capacity_blocks,uint32_t*sectors_out){
 if(sectors_out)*sectors_out=0u;
 if(!read_block||capacity_blocks==0u)return SW_STORAGE_MODE_IO_ERROR;
 uint8_t first[512];
 if(!read_block(ctx,0u,first))return SW_STORAGE_MODE_IO_ERROR;
 if(le32(first)==SW_SP1_DISK_MAGIC&&first[4]==SW_SP1_DISK_VERSION){
  uint16_t count=(uint16_t)((uint16_t)first[8]|((uint16_t)first[9]<<8));
  uint32_t next=le32(first+12u);
  if(count<=SW_SP1_DISK_MAX_SONGS&&next>=SW_SP1_DISK_DATA_START&&next<=capacity_blocks)
   return SW_STORAGE_MODE_SP1F_V3;
  return SW_STORAGE_MODE_UNKNOWN;
 }
 if(memcmp(first,SW_TE_MAGIC,SW_TE_MAGIC_SIZE)!=0){
  bool blank=true;
  for(size_t i=0;i<sizeof(first);i++)if(first[i]!=0x00u&&first[i]!=0xFFu){blank=false;break;}
  return blank?SW_STORAGE_MODE_EMPTY:SW_STORAGE_MODE_UNKNOWN;
 }
 if(capacity_blocks<SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR*3u)
  return SW_STORAGE_MODE_CORRUPT_STOCK_TE;
 uint32_t total=le32(first+13u);
 uint32_t capacity_sectors=capacity_blocks/SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR;
 if(total<3u||total>capacity_sectors||total>SW_TE_MAX_ALBUM_SECTORS)
  return SW_STORAGE_MODE_CORRUPT_STOCK_TE;
 uint8_t metadata[SW_TE_SECTOR_SIZE];
 memcpy(metadata,first,sizeof(first));
 for(uint8_t i=1u;i<SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR;i++){
  if(!read_block(ctx,i,metadata+(uint32_t)i*SW_STORAGE_MODE_BLOCK_SIZE))
   return SW_STORAGE_MODE_IO_ERROR;
 }
 uint8_t last[512];
 const uint32_t marker_lba=total*SW_STORAGE_MODE_BLOCKS_PER_TE_SECTOR-1u;
 if(!read_block(ctx,marker_lba,last))return SW_STORAGE_MODE_IO_ERROR;
 if(!sw_te_parse_album(metadata,last+SW_STORAGE_MODE_BLOCK_SIZE-SW_TE_MAGIC_SIZE,
                        capacity_sectors,NULL))
  return SW_STORAGE_MODE_CORRUPT_STOCK_TE;
 if(sectors_out)*sectors_out=total;
 return SW_STORAGE_MODE_STOCK_TE_VALID;
}
