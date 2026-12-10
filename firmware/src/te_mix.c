#include "stemware/te_mix.h"
#include <limits.h>
#include <stddef.h>
void sw_te_mix_frame(const int16_t in[8],const uint16_t gain[SW_TE_MIX_STEM_COUNT],int16_t out[2]){
 if(!in||!gain||!out)return;
 int64_t left=0,right=0;
 for(uint8_t stem=0;stem<SW_TE_MIX_STEM_COUNT;stem++){
  const uint16_t g=gain[stem]>SW_TE_MIX_GAIN_MAX?SW_TE_MIX_GAIN_MAX:gain[stem];
  left+=((int32_t)in[stem*2u]*(int32_t)g)/(int32_t)SW_TE_MIX_GAIN_MAX;
  right+=((int32_t)in[stem*2u+1u]*(int32_t)g)/(int32_t)SW_TE_MIX_GAIN_MAX;
 }
 if(left>INT16_MAX)left=INT16_MAX;
 if(left<INT16_MIN)left=INT16_MIN;
 if(right>INT16_MAX)right=INT16_MAX;
 if(right<INT16_MIN)right=INT16_MIN;
 out[0]=(int16_t)left;out[1]=(int16_t)right;
}
