#include "stemware/te_import.h"
#include <string.h>

typedef struct {
 sw_te_album_sector_write_fn write;
 void *context;
 uint32_t base;
} sector_context_t;

static bool write_song_sector(void *context,uint32_t song_sector,
 const uint8_t sector[SW_TE_SECTOR_SIZE]){
 sector_context_t*s=(sector_context_t*)context;
 if(!s||!s->write||song_sector>UINT32_MAX-s->base)return false;
 return s->write(s->context,s->base+song_sector,sector);
}

bool sw_te_import_album_pcm_stream(const char *album_title,
 const sw_te_pcm_track_t *tracks,uint8_t count,
 uint8_t metadata[SW_TE_SECTOR_SIZE],uint32_t *total,
 sw_te_album_sector_write_fn write_sector,void *write_context){
 if(!tracks||count==0u||count>SW_TE_MAX_SONGS||!metadata||!total||!write_sector)return false;
 sw_te_song_info_t songs[SW_TE_MAX_SONGS];
 sw_te_song_extent_t extents[SW_TE_MAX_SONGS];
 for(uint8_t i=0;i<count;i++){
  if(tracks[i].frame_count==0u||tracks[i].read_sample==NULL)return false;
  songs[i].title=tracks[i].title;songs[i].artist=tracks[i].artist;
  songs[i].frame_count=tracks[i].frame_count;songs[i].bpm=tracks[i].bpm;
 }
 if(!sw_te_build_metadata(album_title,songs,count,metadata,extents,total))return false;
 for(uint8_t i=0;i<count;i++){
  sector_context_t output={.write=write_sector,.context=write_context,.base=extents[i].offset_sector};
  if(!sw_te_encode_song(tracks[i].frame_count,tracks[i].bpm,tracks[i].read_sample,
      tracks[i].read_context,write_song_sector,&output))return false;
 }
 uint8_t end_sector[SW_TE_SECTOR_SIZE];sw_te_build_end_sector(end_sector);
 return write_sector(write_context,*total-1u,end_sector);
}

static bool read_wav_sample(void *context,uint32_t frame,uint8_t channel,int32_t *sample){
 const sw_te_wav_t*wav=(const sw_te_wav_t*)context;
 return sw_te_wav_read_sample((void*)wav,frame,channel,sample);
}

bool sw_te_import_album_stream(const char *album_title,
 const sw_te_wav_track_t *tracks,uint8_t count,
 uint8_t metadata[SW_TE_SECTOR_SIZE],uint32_t *total,
 sw_te_album_sector_write_fn write_sector,void *write_context){
 if(!tracks||count==0u||count>SW_TE_MAX_SONGS)return false;
 sw_te_pcm_track_t pcm[SW_TE_MAX_SONGS];
 memset(pcm,0,sizeof(pcm));
 for(uint8_t i=0;i<count;i++){
  const sw_te_wav_t*w=tracks[i].wav;
  if(!w||w->error!=SW_TE_WAV_OK||w->bytes==NULL||w->frame_count==0u)return false;
  pcm[i]=(sw_te_pcm_track_t){.title=tracks[i].title,.artist=tracks[i].artist,
   .bpm=tracks[i].bpm,.frame_count=w->frame_count,
   .read_sample=read_wav_sample,.read_context=(void*)w};
 }
 return sw_te_import_album_pcm_stream(album_title,pcm,count,metadata,total,
  write_sector,write_context);
}
