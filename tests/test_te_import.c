#include "stemware/te_import.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
typedef struct{uint8_t sectors[8][SW_TE_SECTOR_SIZE];uint32_t writes;bool fail;} sink_t;
static void p16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void p32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static uint8_t*make_wav(uint32_t frames,size_t*out_size){
 uint32_t data_size=frames*6u;size_t total=44u+data_size;uint8_t*b=(uint8_t*)calloc(total,1u);assert(b);
 memcpy(b,"RIFF",4);p32(b+4,(uint32_t)total-8u);memcpy(b+8,"WAVE",4);memcpy(b+12,"fmt ",4);p32(b+16,16);
 p16(b+20,1);p16(b+22,2);p32(b+24,48000);p32(b+28,288000);p16(b+32,6);p16(b+34,24);
 memcpy(b+36,"data",4);p32(b+40,data_size);*out_size=total;return b;
}
static bool write_sector(void*ctx,uint32_t index,const uint8_t sector[SW_TE_SECTOR_SIZE]){
 sink_t*s=(sink_t*)ctx;if(!s||index!=s->writes+1u||index>=8u||s->fail)return false;
 memcpy(s->sectors[index],sector,SW_TE_SECTOR_SIZE);s->writes++;return true;
}
int main(void){
 size_t n0=0,n1=0;uint8_t*b0=make_wav(1u,&n0),*b1=make_wav(341u,&n1);
 sw_te_wav_t w0,w1;assert(sw_te_wav_open(&w0,b0,n0)&&sw_te_wav_open(&w1,b1,n1));
 sw_te_wav_track_t tracks[2]={
  {.title="Short",.artist="Test Artist",.bpm=80.0,.wav=&w0},
  {.title="Long",.artist="Test Artist",.bpm=120.0,.wav=&w1}
 };
 uint8_t metadata[SW_TE_SECTOR_SIZE];uint32_t total=0;sink_t sink={0};
 assert(sw_te_import_album_stream("Import Test",tracks,2u,metadata,&total,write_sector,&sink));
 assert(total==5u&&sink.writes==4u);
 sw_te_album_t parsed;
 assert(sw_te_parse_album(metadata,&sink.sectors[4][SW_TE_SECTOR_SIZE-SW_TE_MAGIC_SIZE],
                          SW_TE_MAX_ALBUM_SECTORS,&parsed));
 assert(parsed.song_count==2u&&parsed.total_sectors==5u);
 assert(parsed.songs[0].offset_sector==1u&&parsed.songs[0].length_sectors==1u);
 assert(parsed.songs[1].offset_sector==2u&&parsed.songs[1].length_sectors==2u);
 assert(strcmp(parsed.songs[0].title,"Short")==0&&strcmp(parsed.songs[1].title,"Long")==0);
 assert(memcmp(sink.sectors[4]+SW_TE_SECTOR_SIZE-SW_TE_MAGIC_SIZE,SW_TE_MAGIC,SW_TE_MAGIC_SIZE)==0);
 sink_t fail_sink={.fail=true};
 assert(!sw_te_import_album_stream("Import Test",tracks,2u,metadata,&total,write_sector,&fail_sink));
 free(b0);free(b1);return 0;
}
