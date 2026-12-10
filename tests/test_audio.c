#include "stemware/audio.h"
#include <assert.h>
#include <stdint.h>
int main(void) {
    sw_audio_t audio;
    const int16_t a[] = {1000, -1000};
    const int16_t b[] = {2000, -2000};
    const int16_t sync[] = {10, 20, 30, 40};
    int16_t out[8] = {0};
    uint16_t gains[SW_AUDIO_STEM_COUNT] = {32767u,32767u,0u,0u};
    sw_audio_init(&audio);
    assert(sw_audio_rate_q16(&audio)==SW_AUDIO_RATE_ONE_Q16);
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

    /* Muted stems remain synchronized under normal-rate playback. */
    assert(sw_audio_load_pcm16(&audio,0u,sync,4u));
    gains[0]=0u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(audio.cursor[0]==2u);
    gains[0]=32767u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==30 && out[1]==40);
    assert(audio.cursor[0]==4u);

    /* The four-stem sum saturates rather than wrapping. */
    const int16_t hot[] = {INT16_MAX, INT16_MIN};
    assert(sw_audio_load_pcm16(&audio,0u,hot,2u));
    assert(sw_audio_load_pcm16(&audio,1u,hot,2u));
    gains[0]=32767u; gains[1]=32767u; gains[2]=0u; gains[3]=0u;
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==INT16_MAX && out[1]==INT16_MIN);
    assert(audio.cursor[0]==2u && audio.cursor[1]==2u);
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==0 && out[1]==0);
    assert(audio.cursor[0]==2u && audio.cursor[1]==2u);

    /* Half-rate uses fractional PCM interpolation, not block repeat/drop. */
    assert(sw_audio_load_pcm16(&audio,0u,sync,4u));
    gains[0]=32767u; gains[1]=0u;
    assert(sw_audio_set_speed_index(&audio,0u));
    assert(sw_audio_render(&audio,gains,out,2u)==2u);
    assert(out[0]==10 && out[1]==15);
    assert(audio.cursor[0]==1u && audio.phase_frac_q16==0u);
    assert(sw_audio_set_speed_index(&audio,2u));
    assert(sw_audio_rate_q16(&audio)==65536u);

    /* Tape-stop ramp lands exactly at zero and does not overshoot. */
    assert(sw_audio_tape_stop(&audio,4u));
    assert(sw_audio_render(&audio,gains,out,4u)==4u);
    assert(sw_audio_rate_q16(&audio)==0u);
    assert(!sw_audio_tape_stop(&audio,0u));
    assert(sw_audio_set_speed_index(&audio,3u));
    assert(sw_audio_rate_q16(&audio)==81920u);

    sw_audio_clear(&audio);
    return 0;
}
