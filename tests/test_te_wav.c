#include "stemware/te_wav.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
static void p16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void p32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static size_t wav_make(uint8_t*out,uint16_t channels,uint16_t bits,uint32_t rate,const uint8_t*pcm,uint32_t n){
 uint16_t align=(uint16_t)(channels*(bits/8u));uint32_t rs=4u+8u+16u+8u+n;
 memcpy(out,"RIFF",4);p32(out+4,rs);memcpy(out+8,"WAVE",4);memcpy(out+12,"fmt ",4);p32(out+16,16);
 p16(out+20,1);p16(out+22,channels);p32(out+24,rate);p32(out+28,rate*align);p16(out+32,align);p16(out+34,bits);
 memcpy(out+36,"data",4);p32(out+40,n);memcpy(out+44,pcm,n);return 44u+n;
}
typedef struct{uint8_t *out;bool wrote;} out_t;
static bool emit(void*ctx,uint32_t index,const uint8_t sector[SW_TE_SECTOR_SIZE]){
 out_t*o=(out_t*)ctx;if(index!=0u||o->wrote)return false;memcpy(o->out,sector,SW_TE_SECTOR_SIZE);o->wrote=true;return true;
}
int main(void){
 const uint8_t pcm[]={0x56,0x34,0x12,0xAA,0xCB,0xED,0xFF,0xFF,0x7F,0x00,0x00,0x80};
 uint8_t bytes[128];size_t n=wav_make(bytes,2,24,48000,pcm,sizeof(pcm));sw_te_wav_t w;
 assert(sw_te_wav_open(&w,bytes,n)&&w.frame_count==2u&&w.channels==2u);
 int32_t s=0;assert(sw_te_wav_read_sample(&w,0,0,&s)&&s==0x123456);
 assert(sw_te_wav_read_sample(&w,0,1,&s)&&s==-0x123456);
 assert(sw_te_wav_read_sample(&w,1,0,&s)&&s==0x7FFFFF);
 assert(sw_te_wav_read_sample(&w,1,1,&s)&&s==-0x800000);
 assert(sw_te_wav_read_sample(&w,0,7,&s)&&s==0);
 assert(!sw_te_wav_read_sample(&w,2,0,&s)&&!sw_te_wav_read_sample(&w,0,8,&s));
 uint8_t sector[SW_TE_SECTOR_SIZE];out_t out={sector,false};
 assert(sw_te_encode_song(w.frame_count,80.0,sw_te_wav_read_sample,&w,emit,&out));
 int32_t decoded[SW_TE_CHANNEL_COUNT];assert(sw_te_decode_sector_frame(sector,0,decoded));
 assert(decoded[0]==0x123456&&decoded[1]==-0x123456);
 for(uint8_t c=2;c<8;c++)assert(decoded[c]==0);
 n=wav_make(bytes,2,24,44100,pcm,sizeof(pcm));assert(!sw_te_wav_open(&w,bytes,n)&&sw_te_wav_error(&w)==SW_TE_WAV_ERROR_RATE);
 n=wav_make(bytes,2,16,48000,pcm,8);assert(!sw_te_wav_open(&w,bytes,n)&&sw_te_wav_error(&w)==SW_TE_WAV_ERROR_DEPTH);
 uint8_t nine[27]={0};n=wav_make(bytes,9,24,48000,nine,sizeof(nine));assert(!sw_te_wav_open(&w,bytes,n)&&sw_te_wav_error(&w)==SW_TE_WAV_ERROR_CHANNELS);
 /* All eight interleaved channel positions are exposed unchanged. */
 uint8_t pcm8[24]; int32_t expected[8];
 for(uint8_t ch=0;ch<8;ch++){
  uint32_t raw=0x010203u+(uint32_t)ch*0x010000u;expected[ch]=(int32_t)raw;
  pcm8[ch*3u]=(uint8_t)raw;pcm8[ch*3u+1u]=(uint8_t)(raw>>8);pcm8[ch*3u+2u]=(uint8_t)(raw>>16);
 }
 n=wav_make(bytes,8,24,48000,pcm8,sizeof(pcm8));assert(sw_te_wav_open(&w,bytes,n)&&w.frame_count==1u);
 for(uint8_t ch=0;ch<8;ch++)assert(sw_te_wav_read_sample(&w,0,ch,&s)&&s==expected[ch]);
 assert(!sw_te_wav_open(&w,bytes,8));
 return 0;
}
