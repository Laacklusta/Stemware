#ifndef STEMWARE_AUDIO_H
#define STEMWARE_AUDIO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define SW_AUDIO_STEM_COUNT 4u
#define SW_AUDIO_RATE_ONE_Q16 65536u
typedef struct {
    int16_t *samples[SW_AUDIO_STEM_COUNT];
    uint32_t frame_count[SW_AUDIO_STEM_COUNT];
    uint32_t cursor[SW_AUDIO_STEM_COUNT];
    /* One fractional transport phase shared by all four stems. Q16.16 source
     * frames/output frame; keeping a common phase prevents stem drift. */
    uint32_t phase_frac_q16;
    uint32_t rate_q16;
    uint32_t rate_target_q16;
    uint32_t rate_ramp_frames;
} sw_audio_t;
void sw_audio_init(sw_audio_t *audio);
void sw_audio_clear(sw_audio_t *audio);
bool sw_audio_load_pcm16(sw_audio_t *audio, uint8_t stem, const int16_t *samples, uint32_t frames);
uint32_t sw_audio_render(sw_audio_t *audio, const uint16_t gains_q15[SW_AUDIO_STEM_COUNT], int16_t *output, uint32_t frames);
uint32_t sw_audio_frames(const sw_audio_t *audio, uint8_t stem);
/* Speed steps 0..4 map to 0.50x, 0.75x, 1.00x, 1.25x, 1.50x.
 * Linear interpolation is applied to PCM samples, not whole ADPCM blocks. */
bool sw_audio_set_speed_index(sw_audio_t *audio, uint8_t speed_index);
/* Smoothly decelerate toward a held/near-stop rate over output frames.
 * Use sw_audio_set_speed_index() to restore a normal rate afterward. */
bool sw_audio_tape_stop(sw_audio_t *audio, uint32_t ramp_frames);
uint32_t sw_audio_rate_q16(const sw_audio_t *audio);
#endif
