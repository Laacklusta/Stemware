#include "stemware/te_render.h"
#include <stddef.h>
uint32_t sw_te_render_frames(sw_te_player_t*p,const uint16_t gains[SW_TE_MIX_STEM_COUNT],int16_t*out,uint32_t n){
 if(!p||!gains||!out||n==0u)return 0u;
 uint32_t done=0u;int16_t channels[SW_TE_CHANNEL_COUNT],stereo[2];
 while(done<n){
  if(!sw_te_player_read_frame(p,channels))break;
  sw_te_mix_frame(channels,gains,stereo);
  out[done*2u]=stereo[0];out[done*2u+1u]=stereo[1];done++;
 }
 return done;
}

uint32_t sw_te_render_i2s24_frames(sw_te_player_t*p,const uint16_t gains[SW_TE_MIX_STEM_COUNT],int32_t*out,uint32_t n){
 if(!p||!gains||!out||n==0u)return 0u;
 uint32_t done=0u;int16_t channels[SW_TE_CHANNEL_COUNT],stereo[2];
 while(done<n){if(!sw_te_player_read_frame(p,channels))break;sw_te_mix_frame(channels,gains,stereo);out[done*2u]=(int32_t)stereo[0]*256;out[done*2u+1u]=(int32_t)stereo[1]*256;done++;}
 return done;
}
