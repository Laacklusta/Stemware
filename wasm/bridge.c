#include "stemware/player.h"
#include "stemware/guardian.h"
#include "stemware/audio.h"
#include "stemware/ima_adpcm.h"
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


