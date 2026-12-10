#include "stemware/te_player.h"
#include <string.h>
static int16_t pcm24_to_pcm16(int32_t value){
 value/=256;
 if(value>32767)value=32767;
 if(value<-32768)value=-32768;
 return (int16_t)value;
}
bool sw_te_player_init(sw_te_player_t*p,void*ctx,sw_te_player_read_sector_fn read,
 const sw_te_album_song_t*song,uint32_t frames){
 if(!p||!read||!song||frames==0u||song->offset_sector==0u||
    song->length_sectors==0u||song->offset_sector>SW_TE_MAX_ALBUM_SECTORS||
    song->length_sectors>SW_TE_MAX_ALBUM_SECTORS-song->offset_sector||
    sw_te_song_sector_count(frames)>song->length_sectors)return false;
 memset(p,0,sizeof(*p));p->context=ctx;p->read_sector=read;
 p->album_song_start_sector=song->offset_sector;p->song_sector_count=song->length_sectors;
 p->total_frames=frames;p->cursor_frame=0u;p->cache_valid=false;return true;
}
bool sw_te_player_seek(sw_te_player_t*p,uint32_t frame){
 if(!p||frame>p->total_frames) return false;
 p->cursor_frame=frame;
 return true;
}
bool sw_te_player_read_frame(sw_te_player_t*p,int16_t out[SW_TE_CHANNEL_COUNT]){
 if(!p||!out||p->cursor_frame>=p->total_frames)return false;
 uint32_t logical_sector=p->cursor_frame/SW_TE_FRAMES_PER_SECTOR;
 if(logical_sector>=p->song_sector_count)return false;
 if(!p->cache_valid||p->cached_sector_index!=logical_sector){
  if(!p->read_sector(p->context,p->album_song_start_sector+logical_sector,p->sector_cache))return false;
  p->cached_sector_index=logical_sector;p->cache_valid=true;
 }
 int32_t decoded[SW_TE_CHANNEL_COUNT];
 if(!sw_te_decode_sector_frame(p->sector_cache,p->cursor_frame%SW_TE_FRAMES_PER_SECTOR,decoded))return false;
 for(uint8_t ch=0;ch<SW_TE_CHANNEL_COUNT;ch++)out[ch]=pcm24_to_pcm16(decoded[ch]);
 p->cursor_frame++;return true;
}
uint32_t sw_te_player_position(const sw_te_player_t*p){return p?p->cursor_frame:0u;}
uint32_t sw_te_player_frames(const sw_te_player_t*p){return p?p->total_frames:0u;}
