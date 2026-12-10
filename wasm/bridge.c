#include "stemware/player.h"
#include "stemware/guardian.h"
#include "stemware/audio.h"
#include "stemware/ima_adpcm.h"
#include "stemware/te_album.h"
#include "stemware/te_wav.h"
#include "stemware/te_player.h"
#include "stemware/te_render.h"
#include "stemware/te_library.h"
#include "stemware/te_upload.h"
#include "stemware/transfer.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static sw_player_t player;
static sw_guardian_t guardian;
static sw_audio_t audio;
static bool audio_ready;
static int16_t *upload_samples;
static uint32_t upload_frames;
static uint8_t upload_stem;
static uint32_t watchdog_feeds, fault_count, reboot_requests;
static int16_t adpcm_predictor;
static int8_t adpcm_step_index;
static uint32_t required = SW_GUARDIAN_AUDIO | SW_GUARDIAN_STORAGE | SW_GUARDIAN_APP;

static void feed(void *ctx) { (void)ctx; watchdog_feeds++; }
static void fault(void *ctx, sw_guardian_fault_t f, uint32_t t) { (void)ctx;(void)f;(void)t;fault_count++; }
static void reboot(void *ctx) { (void)ctx;reboot_requests++; }

int sw_web_init(uint32_t ramp_ms, uint32_t timeout_ms, uint32_t now) {
 free(upload_samples); upload_samples=NULL; upload_frames=0u;
 if(audio_ready) sw_audio_clear(&audio);
 sw_audio_init(&audio); audio_ready=true;
 watchdog_feeds=fault_count=reboot_requests=0;
 sw_guardian_ops_t ops={0,feed,fault,reboot};
 return sw_player_init(&player,ramp_ms) &&
 sw_guardian_init(&guardian,&ops,required,timeout_ms,now);
}
int sw_web_command(int cmd,uint32_t now) { return sw_player_command(&player,(sw_player_command_t)cmd,now); }
void sw_web_tick(uint32_t now) { sw_player_tick(&player,now); }
int sw_web_set_stem(int i,uint32_t gain,int muted,int solo) {
 if(gain>SW_GAIN_Q15_MAX)return 0;
 return sw_player_set_stem(&player,(uint8_t)i,(uint16_t)gain,muted!=0,solo!=0);
}
int sw_web_set_master(uint32_t gain) { return gain<=SW_GAIN_Q15_MAX && sw_player_set_master_gain(&player,(uint16_t)gain); }
uint32_t sw_web_stem_gain(int i) { return sw_player_stem_output_gain(&player,(uint8_t)i); }
uint32_t sw_web_output_gain(void) { return player.output_gain_q15; }
uint32_t sw_web_transport(void) { return (uint32_t)sw_player_transport(&player); }
uint32_t sw_web_alloc(uint32_t bytes) { return (uint32_t)(uintptr_t)malloc((size_t)bytes); }
void sw_web_free(uint32_t ptr) { free((void *)(uintptr_t)ptr); }
int sw_web_upload_stem(int stem,uint32_t ptr,uint32_t frames) {
 if(!audio_ready || ptr==0u)return 0;
 return sw_audio_load_pcm16(&audio,(uint8_t)stem,(const int16_t *)(uintptr_t)ptr,frames);
}
int sw_web_upload_begin(int stem,uint32_t frames) {
 if(!audio_ready || stem<0 || stem>=(int)SW_AUDIO_STEM_COUNT || frames==0u ||
    (uint64_t)frames*sizeof(int16_t)>(uint64_t)SIZE_MAX)return 0;
 free(upload_samples); upload_samples=NULL; upload_frames=0u;
 upload_samples=(int16_t *)malloc((size_t)frames*sizeof(int16_t));
 if(upload_samples==NULL)return 0;
 upload_stem=(uint8_t)stem; upload_frames=frames;
 return 1;
}
int sw_web_upload_chunk(int stem,uint32_t offset,const int16_t *samples,uint32_t frames) {
 if(upload_samples==NULL || samples==NULL || stem!=(int)upload_stem ||
    offset>upload_frames || frames>upload_frames-offset)return 0;
 memcpy(upload_samples+offset,samples,(size_t)frames*sizeof(int16_t));
 return 1;
}
int sw_web_upload_finish(int stem) {
 if(upload_samples==NULL || stem!=(int)upload_stem)return 0;
 int ok=sw_audio_load_pcm16(&audio,upload_stem,upload_samples,upload_frames);
 free(upload_samples); upload_samples=NULL; upload_frames=0u;
 return ok;
}
void sw_web_upload_abort(void) {
 free(upload_samples); upload_samples=NULL; upload_frames=0u;
}
uint32_t sw_web_stem_frames(int stem) { return sw_audio_frames(&audio,(uint8_t)stem); }
uint32_t sw_web_render(uint32_t ptr,uint32_t frames) {
 if(!audio_ready || ptr==0u || frames==0u)return 0u;
 uint16_t gains[SW_AUDIO_STEM_COUNT];
 for(uint8_t i=0u;i<SW_AUDIO_STEM_COUNT;i++) gains[i]=sw_player_stem_output_gain(&player,i);
 return sw_audio_render(&audio,gains,(int16_t *)(uintptr_t)ptr,frames);
}
int sw_web_report(int service,uint32_t now) { return sw_guardian_report(&guardian,(uint32_t)service,now) ? 1 : 0; }
void sw_web_guardian_poll(uint32_t now) { sw_guardian_poll(&guardian,now); }
uint32_t sw_web_feeds(void) { return watchdog_feeds; }
uint32_t sw_web_faults(void) { return fault_count; }
uint32_t sw_web_reboots(void) { return reboot_requests; }
uint32_t sw_web_fault_service(void) { return sw_guardian_fault_service(&guardian); }

/* Exercise the same portable IMA-ADPCM nibble decoder used by the SP-1 audio
 * feed path. These controls are test-only state, isolated from PCM uploads. */
int sw_web_adpcm_reset(int32_t predictor, int32_t index) {
 if (predictor < -32768 || predictor > 32767 || index < -128 || index > 127) return 0;
 adpcm_predictor=(int16_t)predictor; adpcm_step_index=(int8_t)index; return 1;
}
int32_t sw_web_adpcm_decode(int32_t nibble) {
 return sw_ima_adpcm_decode_nibble((uint8_t)nibble,&adpcm_predictor,&adpcm_step_index);
}
int32_t sw_web_adpcm_unpack_nibble(int32_t packed, int32_t sample_in_pair) {
 if (packed < 0 || packed > 255 || sample_in_pair < 0 || sample_in_pair > 1) return -1;
 return sw_ima_adpcm_unpack_nibble((uint8_t)packed, (uint8_t)sample_in_pair);
}
int32_t sw_web_adpcm_predictor(void) { return adpcm_predictor; }
int32_t sw_web_adpcm_index(void) { return adpcm_step_index; }


/* Browser safety-bench smoke test for the same stock TE encoder used by the
 * native host tests. This is synthetic data only; it never touches USB/eMMC. */
typedef struct {
 uint8_t sector[SW_TE_SECTOR_SIZE];
 uint32_t sectors_written;
} sw_web_te_fixture_t;

static bool sw_web_te_read_sample(void *context,uint32_t frame,uint8_t channel,int32_t *sample) {
 (void)context;
 if(sample==NULL || frame!=0u || channel>=8u)return false;
 static const int32_t values[8]={0x123456,0x654321,0,0,0,0,0,0};
 *sample=values[channel];
 return true;
}
static bool sw_web_te_write_sector(void *context,uint32_t sector_index,const uint8_t sector[SW_TE_SECTOR_SIZE]) {
 sw_web_te_fixture_t *fixture=(sw_web_te_fixture_t *)context;
 if(fixture==NULL || sector==NULL || sector_index!=0u)return false;
 memcpy(fixture->sector,sector,SW_TE_SECTOR_SIZE);
 fixture->sectors_written++;
 return true;
}
int sw_web_te_encoder_test(void) {
 sw_web_te_fixture_t fixture={0};
 if(!sw_te_encode_song(1u,80.0,sw_web_te_read_sample,NULL,
                       sw_web_te_write_sector,&fixture))return 0;
 static const uint8_t expected[6]={0x34u,0x12u,0x65u,0x56u,0x21u,0x43u};
 if(fixture.sectors_written!=1u || memcmp(fixture.sector,expected,sizeof(expected))!=0 ||
    fixture.sector[2040]!=1u || fixture.sector[2041]!=0u ||
    fixture.sector[2042]!=0xDCu || fixture.sector[2043]!=0x05u)return 0;
 int32_t decoded[SW_TE_CHANNEL_COUNT]={0};
 if(!sw_te_decode_sector_frame(fixture.sector,0u,decoded) ||
    decoded[0]!=0x123456 || decoded[1]!=0x654321)return 0;
 sw_te_song_info_t song={.title="WASM",.artist="Stemware",.frame_count=1u,.bpm=80.0};
 uint8_t metadata[SW_TE_SECTOR_SIZE];
 sw_te_song_extent_t extent;
 uint32_t total=0u;
 if(!sw_te_build_metadata("Test",&song,1u,metadata,&extent,&total))return 0;
 uint8_t end_sector[SW_TE_SECTOR_SIZE];
 sw_te_build_end_sector(end_sector);
 sw_te_album_t parsed;
 if(!sw_te_parse_album(metadata,&end_sector[SW_TE_SECTOR_SIZE - SW_TE_MAGIC_SIZE],SW_TE_MAX_ALBUM_SECTORS,&parsed))return 0;
 return memcmp(metadata,SW_TE_MAGIC,SW_TE_MAGIC_SIZE)==0 &&
        extent.offset_sector==1u && extent.length_sectors==1u &&
        total==3u && parsed.song_count==1u &&
        strcmp(parsed.title,"Test")==0 ? 1 : 0;
}


/* Browser smoke test for the real PCM WAV importer feeding the TE encoder. */
int sw_web_te_wav_test(void) {
 uint8_t wav_bytes[68]={0};
 memcpy(wav_bytes,"RIFF",4);wav_bytes[4]=60u;memcpy(wav_bytes+8,"WAVE",4);
 memcpy(wav_bytes+12,"fmt ",4);wav_bytes[16]=16u;
 wav_bytes[20]=1u;wav_bytes[22]=2u;wav_bytes[24]=0x80u;wav_bytes[25]=0xBBu; /* 48000 */
 wav_bytes[28]=0x00u;wav_bytes[29]=0x65u;wav_bytes[30]=0x04u; /* byte rate 288000 */
 wav_bytes[32]=6u;wav_bytes[34]=24u;
 memcpy(wav_bytes+36,"data",4);wav_bytes[40]=24u;
 static const uint8_t pcm[24]={
  0x56u,0x34u,0x12u,0xAAu,0xCBu,0xEDu,0xFFu,0xFFu,0x7Fu,0x00u,0x00u,0x80u,
  0x00u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u
 };
 memcpy(wav_bytes+44,pcm,sizeof(pcm));
 sw_te_wav_t wav;
 if(!sw_te_wav_open(&wav,wav_bytes,sizeof(wav_bytes))||wav.frame_count!=4u||wav.channels!=2u)return 0;
 int32_t sample=0;
 if(!sw_te_wav_read_sample(&wav,0u,0u,&sample)||sample!=0x123456)return 0;
 if(!sw_te_wav_read_sample(&wav,0u,1u,&sample)||sample!=-0x123456)return 0;
 if(!sw_te_wav_read_sample(&wav,0u,7u,&sample)||sample!=0)return 0;
 sw_web_te_fixture_t fixture={0};
 if(!sw_te_encode_song(wav.frame_count,80.0,sw_te_wav_read_sample,&wav,
                       sw_web_te_write_sector,&fixture))return 0;
 int32_t decoded[SW_TE_CHANNEL_COUNT]={0};
 return sw_te_decode_sector_frame(fixture.sector,0u,decoded)&&
        decoded[0]==0x123456&&decoded[1]==-0x123456&&decoded[2]==0 ? 1 : 0;
}


/* Exercise the same sector-cached stock TE playback reader used by native
 * tests, including the 340-frame sector boundary. Synthetic data only. */
typedef struct { uint8_t sectors[2][SW_TE_SECTOR_SIZE]; } sw_web_te_player_fixture_t;
static bool sw_web_te_player_sample(void *ctx,uint32_t frame,uint8_t ch,int32_t *out){
 (void)ctx;(void)frame;if(!out||ch>=8u)return false;*out=(int32_t)(ch+1u)*256;return true;
}
static bool sw_web_te_player_write(void *ctx,uint32_t index,const uint8_t sector[SW_TE_SECTOR_SIZE]){
 sw_web_te_player_fixture_t*f=(sw_web_te_player_fixture_t*)ctx;
 if(!f||index>=2u) return false;
 memcpy(f->sectors[index],sector,SW_TE_SECTOR_SIZE);
 return true;
}
static bool sw_web_te_player_read(void *ctx,uint32_t sector,uint8_t out[SW_TE_SECTOR_SIZE]){
 sw_web_te_player_fixture_t*f=(sw_web_te_player_fixture_t*)ctx;
 if(!f||sector<1u||sector>2u) return false;
 memcpy(out,f->sectors[sector-1u],SW_TE_SECTOR_SIZE);
 return true;
}
int sw_web_te_player_test(void){
 static sw_web_te_player_fixture_t fixture;
 memset(&fixture,0,sizeof(fixture));
 if(!sw_te_encode_song(341u,80.0,sw_web_te_player_sample,NULL,sw_web_te_player_write,&fixture))return 0;
 sw_te_album_song_t song={.offset_sector=1u,.length_sectors=2u};
 sw_te_player_t player;
 if(!sw_te_player_init(&player,&fixture,sw_web_te_player_read,&song,341u))return 0;
 int16_t out[8];if(!sw_te_player_seek(&player,339u)||!sw_te_player_read_frame(&player,out))return 0;
 if(!sw_te_player_read_frame(&player,out))return 0;
 for(uint8_t ch=0;ch<8u;ch++)if(out[ch]!=(int16_t)(ch+1u))return 0;
 if(sw_te_player_position(&player)!=341u||sw_te_player_read_frame(&player,out))return 0;
 return sw_te_player_seek(&player,340u)&&sw_te_player_read_frame(&player,out)?1:0;
}


/* Fake-eMMC smoke test for the stock TE metadata-last uploader. */
typedef struct {
 uint8_t blocks[64][SW_TE_UPLOAD_BLOCK_SIZE];
 bool active;
 uint32_t next;
 uint32_t remaining;
} sw_web_te_fake_emmc_t;
typedef struct {
 const uint8_t *end_sector;
 uint32_t block_index;
} sw_web_te_fake_reader_t;
static sw_web_te_fake_emmc_t sw_web_te_fake;
static uint8_t sw_web_te_metadata[SW_TE_SECTOR_SIZE];
static uint8_t sw_web_te_end_sector[SW_TE_SECTOR_SIZE];

static bool sw_web_te_validate_target(void *ctx,uint32_t sectors,sw_te_upload_target_mode_t mode) {
 sw_web_te_fake_emmc_t *f=(sw_web_te_fake_emmc_t *)ctx;
 return f!=NULL && mode==SW_TE_UPLOAD_TARGET_STOCK_TE && sectors==3u && ((sectors-1u)*SW_TE_UPLOAD_BLOCKS_PER_SECTOR)<=48u;
}
static bool sw_web_te_multi_begin(void *ctx,uint32_t first,uint32_t count) {
 sw_web_te_fake_emmc_t *f=(sw_web_te_fake_emmc_t *)ctx;
 if(f==NULL || f->active || count==0u || first>=64u || count>64u-first)return false;
 f->active=true;f->next=first;f->remaining=count;return true;
}
static bool sw_web_te_multi_write(void *ctx,const uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE]) {
 sw_web_te_fake_emmc_t *f=(sw_web_te_fake_emmc_t *)ctx;
 if(f==NULL || data==NULL || !f->active || f->remaining==0u || f->next>=64u)return false;
 memcpy(f->blocks[f->next],data,SW_TE_UPLOAD_BLOCK_SIZE);f->next++;f->remaining--;return true;
}
static bool sw_web_te_multi_end(void *ctx) {
 sw_web_te_fake_emmc_t *f=(sw_web_te_fake_emmc_t *)ctx;
 if(f==NULL || !f->active)return false;f->active=false;return true;
}
static bool sw_web_te_read_block(void *ctx,uint32_t address,uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE]) {
 sw_web_te_fake_emmc_t *f=(sw_web_te_fake_emmc_t *)ctx;
 if(f==NULL || data==NULL || address>=64u)return false;
 memcpy(data,f->blocks[address],SW_TE_UPLOAD_BLOCK_SIZE);return true;
}
static bool sw_web_te_flush(void *ctx) {
 sw_web_te_fake_emmc_t *f=(sw_web_te_fake_emmc_t *)ctx;
 return f!=NULL && !f->active;
}
static bool sw_web_te_read_data(void *ctx,uint8_t block[SW_TE_UPLOAD_BLOCK_SIZE]) {
 sw_web_te_fake_reader_t *r=(sw_web_te_fake_reader_t *)ctx;
 if(r==NULL || block==NULL || r->block_index>=32u)return false;
 if(r->block_index<16u) {
  for(uint32_t i=0u;i<SW_TE_UPLOAD_BLOCK_SIZE;i++)
   block[i]=(uint8_t)(((r->block_index*SW_TE_UPLOAD_BLOCK_SIZE+i)*17u+3u)&0xFFu);
 } else {
  memcpy(block,r->end_sector+(r->block_index-16u)*SW_TE_UPLOAD_BLOCK_SIZE,
         SW_TE_UPLOAD_BLOCK_SIZE);
 }
 r->block_index++;return true;
}
static uint32_t sw_web_te_batch_crc(uint32_t first_block,uint32_t count,
                                    const uint8_t end_sector[SW_TE_SECTOR_SIZE]) {
 uint32_t crc=sw_transfer_crc32_begin();uint8_t block[SW_TE_UPLOAD_BLOCK_SIZE];
 for(uint32_t b=first_block;b<first_block+count;b++) {
  if(b<16u) {
   for(uint32_t i=0u;i<SW_TE_UPLOAD_BLOCK_SIZE;i++)
    block[i]=(uint8_t)(((b*SW_TE_UPLOAD_BLOCK_SIZE+i)*17u+3u)&0xFFu);
  } else {
   memcpy(block,end_sector+(b-16u)*SW_TE_UPLOAD_BLOCK_SIZE,SW_TE_UPLOAD_BLOCK_SIZE);
  }
  crc=sw_transfer_crc32_update(crc,block,SW_TE_UPLOAD_BLOCK_SIZE);
 }
 return sw_transfer_crc32_finish(crc);
}
int sw_web_te_upload_test(void) {
 memset(&sw_web_te_fake,0,sizeof(sw_web_te_fake));
 sw_te_build_end_sector(sw_web_te_end_sector);
 sw_te_song_info_t song={.title="WASM",.artist="Stemware",.frame_count=1u,.bpm=80.0};
 sw_te_song_extent_t extent;uint32_t total=0u;
 if(!sw_te_build_metadata("TE Upload Test",&song,1u,sw_web_te_metadata,&extent,&total) || total!=3u)return 0;
 const sw_te_upload_ops_t ops={
  .context=&sw_web_te_fake,.validate_target=sw_web_te_validate_target,.multi_begin=sw_web_te_multi_begin,
  .multi_write=sw_web_te_multi_write,.multi_end=sw_web_te_multi_end,
  .read_block=sw_web_te_read_block,.flush=sw_web_te_flush
 };
 sw_te_upload_t upload;
 if(!sw_te_upload_begin(&upload,&ops,total))return 0;
 sw_web_te_fake_reader_t reader={.end_sector=sw_web_te_end_sector,.block_index=0u};
 if(!sw_te_upload_write_stream(&upload,16u,sw_web_te_batch_crc(0u,16u,sw_web_te_end_sector),
                               sw_web_te_read_data,&reader))return 0;
 if(!sw_te_upload_write_stream(&upload,16u,sw_web_te_batch_crc(16u,16u,sw_web_te_end_sector),
                               sw_web_te_read_data,&reader))return 0;
 if(sw_web_te_fake.blocks[0][0]!=0u)return 0;
 if(!sw_te_upload_commit(&upload,sw_web_te_metadata))return 0;
 return sw_te_upload_state(&upload)==SW_TE_UPLOAD_COMMITTED &&
        memcmp(sw_web_te_fake.blocks[0],sw_web_te_metadata,SW_TE_UPLOAD_BLOCK_SIZE)==0 &&
        memcmp(sw_web_te_fake.blocks[15],sw_web_te_metadata+15u*SW_TE_UPLOAD_BLOCK_SIZE,
               SW_TE_UPLOAD_BLOCK_SIZE)==0 ? 1 : 0;
}

static uint8_t sw_web_te_render_sector[SW_TE_SECTOR_SIZE];
static bool sw_web_te_render_read(void *ctx,uint32_t sector,uint8_t out[SW_TE_SECTOR_SIZE]){
 (void)ctx;(void)sector;memcpy(out,sw_web_te_render_sector,SW_TE_SECTOR_SIZE);return true;
}
int sw_web_te_render_test(void){
 memset(sw_web_te_render_sector,0,sizeof(sw_web_te_render_sector));
 const int32_t l0=1000000,r0=2000000,l2=-5000000,r2=-6000000;
 uint8_t *p=&sw_web_te_render_sector[0];
 p[0]=(uint8_t)((uint32_t)l0>>8);p[1]=(uint8_t)((uint32_t)l0>>16);p[3]=(uint8_t)l0;
 p[2]=(uint8_t)((uint32_t)r0>>16);p[5]=(uint8_t)((uint32_t)r0>>8);p[4]=(uint8_t)r0;
 p+=12u;p[0]=(uint8_t)((uint32_t)l2>>8);p[1]=(uint8_t)((uint32_t)l2>>16);p[3]=(uint8_t)l2;
 p[2]=(uint8_t)((uint32_t)r2>>16);p[5]=(uint8_t)((uint32_t)r2>>8);p[4]=(uint8_t)r2;
 sw_te_album_song_t song={.offset_sector=1u,.length_sectors=1u};sw_te_player_t te;
 if(!sw_te_player_init(&te,NULL,sw_web_te_render_read,&song,1u))return 0;
 uint16_t gains[4]={32767u,0u,32767u,0u};int16_t out[2]={0};
 return sw_te_render_frames(&te,gains,out,1u)==1u&&out[0]==-15625&&out[1]==-15625?1:0;
}

static uint8_t sw_web_te_library_media[3][SW_TE_SECTOR_SIZE];
static bool sw_web_te_library_read(void*ctx,uint32_t sector,uint8_t out[SW_TE_SECTOR_SIZE]){
 (void)ctx;if(sector>=3u)return false;memcpy(out,sw_web_te_library_media[sector],SW_TE_SECTOR_SIZE);return true;
}
int sw_web_te_library_test(void){
 memset(sw_web_te_library_media,0,sizeof(sw_web_te_library_media));
 sw_te_song_info_t info={.title="Test",.artist="Stemware",.frame_count=1u,.bpm=80.0};
 sw_te_song_extent_t extent;uint32_t total;
 if(!sw_te_build_metadata("Bench",&info,1u,sw_web_te_library_media[0],&extent,&total)||total!=3u)return 0;
 sw_te_build_end_sector(sw_web_te_library_media[2]);
 uint8_t*p=sw_web_te_library_media[1];const int32_t l=1000000,r=-2000000;
 p[0]=(uint8_t)((uint32_t)l>>8);p[1]=(uint8_t)((uint32_t)l>>16);p[3]=(uint8_t)l;
 p[2]=(uint8_t)((uint32_t)r>>16);p[5]=(uint8_t)((uint32_t)r>>8);p[4]=(uint8_t)r;
 sw_te_library_t lib;if(!sw_te_library_mount(&lib,NULL,sw_web_te_library_read,3u))return 0;
 sw_te_player_t player;if(!sw_te_library_song_player(&lib,0u,&player))return 0;
 uint16_t gains[4]={32767u,0u,0u,0u};int16_t out[2]={0};
 return sw_te_render_frames(&player,gains,out,1u)==1u&&out[0]==3906&&out[1]==-7812?1:0;
}
