#include "stemware/audio.h"
#include <assert.h>
#include <stdint.h>
int main(void) {
    sw_audio_t audio;
    const int16_t a[] = {1000, -1000};
    const int16_t b[] = {2000, -2000};
    int16_t out[4] = {0,0,0,0};
    uint16_t gains[SW_AUDIO_STEM_COUNT] = {32767u,32767u,0u,0u};
    sw_audio_init(&audio);
    assert(sw_audio_load_pcm16(&audio,0u,a,2u));
    assert(sw_audio_load_pcm16(&audio,1u,b,2u));
    assert(sw_audio_frames(&audio,0u)==2u);
    assert(sw_audio_render(&audio,gains,out,4u)==4u);
    assert(out[0]==3000 && out[1]==-3000);
    /* Playback must stop at end-of-buffer rather than loop stale samples. */
    assert(out[2]==0 && out[3]==0);
    gains[1]=0u;
    audio.cursor[0]=0u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==1000 && out[1]==-1000);
    assert(sw_audio_load_pcm16(&audio,0u,a,2u));
    sw_audio_clear(&audio);
    assert(sw_audio_frames(&audio,0u)==0u);
    return 0;
}
