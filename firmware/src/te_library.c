#include "stemware/te_library.h"
#include <string.h>
static bool player_read(void*ctx,uint32_t sector,uint8_t out[SW_TE_SECTOR_SIZE]){
 sw_te_library_t*l=(sw_te_library_t*)ctx;
 return l&&l->mounted&&sector<l->capacity_sectors&&l->read_sector(l->context,sector,out);
}
bool sw_te_library_mount(sw_te_library_t*l,void*ctx,sw_te_library_read_sector_fn read,uint32_t cap){
 if(!l||!read||cap<3u||cap>SW_TE_MAX_ALBUM_SECTORS)return false;
 memset(l,0,sizeof(*l));l->context=ctx;l->read_sector=read;l->capacity_sectors=cap;
 uint8_t metadata[SW_TE_SECTOR_SIZE],end[SW_TE_SECTOR_SIZE];
 if(!read(ctx,0u,metadata))return false;
 uint32_t total=0u;
 /* Metadata carries total sector count at bytes 13..16; reject before reading
  * the terminal sector to prevent a hostile header from seeking out of range. */
 total=(uint32_t)metadata[13]|((uint32_t)metadata[14]<<8)|((uint32_t)metadata[15]<<16)|((uint32_t)metadata[16]<<24);
 if(total<3u||total>cap||total>SW_TE_MAX_ALBUM_SECTORS)return false;
 if(!read(ctx,total-1u,end))return false;
 if(!sw_te_parse_album(metadata,&end[SW_TE_SECTOR_SIZE-SW_TE_MAGIC_SIZE],cap,&l->album))return false;
 l->mounted=true;return true;
}
bool sw_te_library_song_player(sw_te_library_t*l,uint8_t idx,sw_te_player_t*p){
 if(!l||!p||!l->mounted||idx>=l->album.song_count)return false;
 const sw_te_album_song_t*s=&l->album.songs[idx];
 /* Stock album metadata stores sectors, not exact final-frame count. Until
  * the reference's final-sector length field is verified, expose full padded
  sector extent rather than guessing/truncating a song's tail. */
 const uint32_t frames=s->length_sectors*SW_TE_FRAMES_PER_SECTOR;
 return sw_te_player_init(p,l,player_read,s,frames);
}
