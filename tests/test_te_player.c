#include "stemware/te_player.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef struct{uint8_t sectors[3][SW_TE_SECTOR_SIZE];uint32_t reads;uint32_t last;} fake_t;
static bool read_sector(void*ctx,uint32_t sector,uint8_t out[SW_TE_SECTOR_SIZE]){
 fake_t*f=ctx;if(!f||sector<1u||sector>2u)return false;f->reads++;f->last=sector;memcpy(out,f->sectors[sector-1u],SW_TE_SECTOR_SIZE);return true;
}
typedef struct{bool valid;} samples_t;
static bool sample(void*ctx,uint32_t frame,uint8_t ch,int32_t*out){samples_t*s=ctx;(void)frame;if(!s||!out||ch>=8u)return false;*out=(int32_t)(ch+1u)*256;return true;}
static bool write_sector(void*ctx,uint32_t idx,const uint8_t sector[SW_TE_SECTOR_SIZE]){fake_t*f=ctx;if(!f||idx>=2u)return false;memcpy(f->sectors[idx],sector,SW_TE_SECTOR_SIZE);return true;}
int main(void){
 fake_t disk={0};samples_t source={.valid=true};
 assert(sw_te_encode_song(341u,80.0,sample,&source,write_sector,&disk));
 sw_te_album_song_t song={.offset_sector=1u,.length_sectors=2u};
 sw_te_player_t p;assert(sw_te_player_init(&p,&disk,read_sector,&song,341u));
 int16_t out[8];assert(sw_te_player_read_frame(&p,out));
 for(uint8_t c=0;c<8;c++)assert(out[c]==(int16_t)(c+1u));
 assert(disk.reads==1u&&disk.last==1u);
 assert(sw_te_player_seek(&p,339u));assert(sw_te_player_read_frame(&p,out));assert(disk.reads==1u);
 assert(sw_te_player_read_frame(&p,out));assert(disk.reads==2u&&disk.last==2u);
 assert(sw_te_player_position(&p)==341u&&sw_te_player_frames(&p)==341u);
 assert(!sw_te_player_read_frame(&p,out));assert(!sw_te_player_seek(&p,342u));
 assert(sw_te_player_seek(&p,340u));assert(sw_te_player_read_frame(&p,out));
 for(uint8_t c=0;c<8;c++)assert(out[c]==(int16_t)(c+1u));
 assert(!sw_te_player_init(&p,&disk,read_sector,&song,681u));
 assert(!sw_te_player_init(&p,&disk,read_sector,&song,0u));
 song.offset_sector=SW_TE_MAX_ALBUM_SECTORS-1u;song.length_sectors=3u;
 assert(!sw_te_player_init(&p,&disk,read_sector,&song,341u));
 song.offset_sector=1u;song.length_sectors=2u;
 return 0;
}
