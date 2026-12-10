#include "stemware/audio.h"
#include <assert.h>
#include <stdint.h>
int main(void) {
    sw_audio_t audio;
    const int16_t a[] = {1000, -1000};
    const int16_t b[] = {2000, -2000};
    const int16_t sync[] = {10, 20, 30, 40};
    int16_t out[4] = {0,0,0,0};
    uint16_t gains[SW_AUDIO_STEM_COUNT] = {32767u,32767u,0u,0u};
    sw_audio_init(&audio);
    assert(sw_audio_load_pcm16(&audio,0u,a,2u));
    assert(sw_audio_load_pcm16(&audio,1u,b,2u));
    assert(sw_audio_frames(&audio,0u)==2u);
    assert(sw_audio_render(&audio,gains,out,4u)==4u);
    assert(out[0]==3000 && out[1]==-3000);
    assert(out[2]==0 && out[3]==0);
    gains[1]=0u;
    audio.cursor[0]=0u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==1000 && out[1]==-1000);
    assert(sw_audio_load_pcm16(&audio,0u,a,2u));
    sw_audio_clear(&audio);
    assert(sw_audio_frames(&audio,0u)==0u);

    /* A muted stem must still advance with the shared transport. */
    assert(sw_audio_load_pcm16(&audio,0u,sync,4u));
    gains[0]=0u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(audio.cursor[0]==2u);
    gains[0]=32767u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==30 && out[1]==40);
    assert(audio.cursor[0]==4u);

    /* The four-stem sum must saturate instead of wrapping when several hot
     * stems are summed, and must remain silent after every source is exhausted. */
    const int16_t hot[] = {INT16_MAX, INT16_MIN};
    assert(sw_audio_load_pcm16(&audio,0u,hot,2u));
    assert(sw_audio_load_pcm16(&audio,1u,hot,2u));
    gains[0]=32767u; gains[1]=32767u; gains[2]=0u; gains[3]=0u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==INT16_MAX);
    assert(out[1]==INT16_MIN);
    assert(audio.cursor[0]==2u && audio.cursor[1]==2u);
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==0 && out[1]==0);
    assert(audio.cursor[0]==2u && audio.cursor[1]==2u);

    sw_audio_clear(&audio);
    return 0;
}
