#include "stemware/te_wav.h"
#include <string.h>
static uint16_t u16(const uint8_t *p){return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool fail(sw_te_wav_t *w,sw_te_wav_error_t e){if(w)w->error=e;return false;}
bool sw_te_wav_open(sw_te_wav_t *w,const uint8_t *b,size_t n){
 if(!w) return false;
 memset(w,0,sizeof(*w));
 w->error=SW_TE_WAV_ERROR_ARGUMENT;
 if(!b||n<12u)return false;
 if(memcmp(b,"RIFF",4u)||memcmp(b+8,"WAVE",4u))return fail(w,SW_TE_WAV_ERROR_RIFF);
 uint32_t rs=u32(b+4);if(rs<4u||(uint64_t)rs+8u>n)return fail(w,SW_TE_WAV_ERROR_RIFF);
 size_t end=(size_t)rs+8u,off=12u,data_off=0u;uint32_t data_size=0u,rate=0u,byte_rate=0u;
 uint16_t tag=0u,ch=0u,align=0u,bits=0u;bool fmt=false,data=false;
 while(off<=end&&end-off>=8u){
  const uint8_t *ck=b+off;uint32_t sz=u32(ck+4);size_t payload=off+8u;
  if((uint64_t)payload+sz>end)return fail(w,SW_TE_WAV_ERROR_CHUNK);
  if(!memcmp(ck,"fmt ",4u)){
   if(fmt||sz<16u)return fail(w,SW_TE_WAV_ERROR_FORMAT);
   tag=u16(b+payload);ch=u16(b+payload+2u);rate=u32(b+payload+4u);
   byte_rate=u32(b+payload+8u);align=u16(b+payload+12u);bits=u16(b+payload+14u);fmt=true;
  }else if(!memcmp(ck,"data",4u)){
   if(data) return fail(w,SW_TE_WAV_ERROR_CHUNK);
   data_off=payload; data_size=sz; data=true;
  }
  uint64_t next=(uint64_t)payload+sz+(sz&1u);
  if(next>end){if((uint64_t)payload+sz==end)off=end;else return fail(w,SW_TE_WAV_ERROR_CHUNK);}
  else off=(size_t)next;
 }
 if(!fmt||!data)return fail(w,SW_TE_WAV_ERROR_FORMAT);
 if(tag!=1u)return fail(w,SW_TE_WAV_ERROR_FORMAT);
 if(rate!=48000u||byte_rate!=rate*(uint32_t)align)return fail(w,SW_TE_WAV_ERROR_RATE);
 if(bits!=24u)return fail(w,SW_TE_WAV_ERROR_DEPTH);
 if(ch==0u||ch>SW_TE_CHANNEL_COUNT)return fail(w,SW_TE_WAV_ERROR_CHANNELS);
 if(align!=ch*3u||data_size==0u||data_size%align!=0u)return fail(w,SW_TE_WAV_ERROR_LAYOUT);
 w->bytes=b;w->byte_count=n;w->data_offset=data_off;w->data_size=data_size;
 w->frame_count=data_size/align;w->channels=ch;w->block_align=align;w->error=SW_TE_WAV_OK;return true;
}
bool sw_te_wav_read_sample(void *ctx,uint32_t frame,uint8_t channel,int32_t *sample){
 const sw_te_wav_t *w=(const sw_te_wav_t*)ctx;
 if(!w||!sample||w->error!=SW_TE_WAV_OK||frame>=w->frame_count||channel>=SW_TE_CHANNEL_COUNT)return false;
 if(channel>=w->channels){*sample=0;return true;}
 uint64_t off=(uint64_t)w->data_offset+(uint64_t)frame*w->block_align+(uint64_t)channel*3u;
 if(off+3u>w->byte_count||off+3u>(uint64_t)w->data_offset+w->data_size)return false;
 const uint8_t *p=w->bytes+(size_t)off;uint32_t raw=(uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16);
 *sample=(raw&0x00800000u)?(int32_t)(raw|0xFF000000u):(int32_t)raw;return true;
}
sw_te_wav_error_t sw_te_wav_error(const sw_te_wav_t *w){return w?w->error:SW_TE_WAV_ERROR_ARGUMENT;}
