#include "stemware/te_render.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
static uint8_t sector[SW_TE_SECTOR_SIZE];
static bool read_sector(void*ctx,uint32_t s,uint8_t out[SW_TE_SECTOR_SIZE]){(void)ctx;(void)s;memcpy(out,sector,sizeof(sector));return true;}
int main(void){
 sw_te_album_song_t song={.offset_sector=1,.length_sectors=1};
 /* Frame 0 and 1 encode eight signed 24-bit channels in the TE interleave. */
 const int32_t v[8]={1000000,2000000,3000000,4000000,-5000000,-6000000,7000000,8000000};
 for(uint8_t stem=0;stem<4;stem++){uint32_t o=stem*6u;uint32_t l=(uint32_t)v[stem*2u]&0xFFFFFFu,r=(uint32_t)v[stem*2u+1u]&0xFFFFFFu;sector[o]=(uint8_t)(l>>8);sector[o+1]=(uint8_t)(l>>16);sector[o+3]=(uint8_t)l;sector[o+2]=(uint8_t)(r>>16);sector[o+5]=(uint8_t)(r>>8);sector[o+4]=(uint8_t)r;}
 sw_te_player_t p;assert(sw_te_player_init(&p,NULL,read_sector,&song,2));
 uint16_t g[4]={32767,0,32767,0};int16_t out[4]={0};
 assert(sw_te_render_frames(&p,g,out,2)==2);
 assert(out[0]==-15625&&out[1]==-15625);
 assert(out[2]==0&&out[3]==0); /* frame 1 is zero-filled in fixture */
 assert(sw_te_render_frames(&p,g,out,1)==0);
 assert(sw_te_player_position(&p)==2);
 assert(sw_te_player_seek(&p,0));int32_t i2s[2]={0};assert(sw_te_render_i2s24_frames(&p,g,i2s,1)==1);assert(i2s[0]==-15625*256&&i2s[1]==-15625*256);
 return 0;
}
