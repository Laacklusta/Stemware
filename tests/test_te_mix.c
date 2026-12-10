#include "stemware/te_mix.h"
#include <assert.h>
#include <stdint.h>
int main(void){
 int16_t in[8]={1000,2000,3000,4000,-5000,-6000,7000,8000};
 int16_t out[2];uint16_t g[4]={32767,0,32767,0};
 sw_te_mix_frame(in,g,out);assert(out[0]==-4000&&out[1]==-4000);
 g[0]=g[1]=g[2]=g[3]=32767;
 sw_te_mix_frame(in,g,out);assert(out[0]==6000&&out[1]==8000);
 int16_t loud[8]={32767,32767,32767,32767,32767,32767,32767,32767};
 sw_te_mix_frame(loud,g,out);assert(out[0]==32767&&out[1]==32767);
 int16_t quiet[8]={-32768,-32768,-32768,-32768,-32768,-32768,-32768,-32768};
 sw_te_mix_frame(quiet,g,out);assert(out[0]==-32768&&out[1]==-32768);
 g[0]=32768;g[1]=g[2]=g[3]=0;sw_te_mix_frame(in,g,out);assert(out[0]==1000&&out[1]==2000);
 return 0;
}
