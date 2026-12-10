#include "stemware/storage_mode.h"
#include "stemware/sp1_disk.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define BLOCKS 128u
typedef struct{uint8_t b[BLOCKS][512];bool fail_read;} disk_t;
static bool readb(void*ctx,uint32_t lba,uint8_t out[512]){disk_t*d=ctx;if(!d||lba>=BLOCKS||d->fail_read)return false;memcpy(out,d->b[lba],512);return true;}
static void p32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
int main(void){
 disk_t d={0};uint32_t sectors=99;
 assert(sw_storage_classify(readb,&d,BLOCKS,&sectors)==SW_STORAGE_MODE_EMPTY&&sectors==0u);
 p32(d.b[0],SW_SP1_DISK_MAGIC);d.b[0][4]=SW_SP1_DISK_VERSION;p32(d.b[0]+12u,9u);
 assert(sw_storage_classify(readb,&d,BLOCKS,&sectors)==SW_STORAGE_MODE_SP1F_V3);
 memset(d.b,0,sizeof(d.b));sw_te_song_info_t song={.title="Test",.artist="Stemware",.frame_count=1u,.bpm=80.0};
 uint8_t meta[SW_TE_SECTOR_SIZE];sw_te_song_extent_t extent;uint32_t total=0;
 assert(sw_te_build_metadata("Classifier",&song,1u,meta,&extent,&total)&&total==3u);
 memcpy(d.b[0],meta,512);for(uint8_t i=1;i<16;i++)memcpy(d.b[i],meta+(uint32_t)i*512u,512);
 uint8_t end[SW_TE_SECTOR_SIZE];sw_te_build_end_sector(end);memcpy(d.b[47],end+15u*512u,512);
 assert(sw_storage_classify(readb,&d,BLOCKS,&sectors)==SW_STORAGE_MODE_STOCK_TE_VALID&&sectors==3u);
 d.b[47][511]^=1u;assert(sw_storage_classify(readb,&d,BLOCKS,&sectors)==SW_STORAGE_MODE_CORRUPT_STOCK_TE);
 d.fail_read=true;assert(sw_storage_classify(readb,&d,BLOCKS,&sectors)==SW_STORAGE_MODE_IO_ERROR);
 assert(sw_storage_classify(NULL,&d,BLOCKS,&sectors)==SW_STORAGE_MODE_IO_ERROR);
 return 0;
}
