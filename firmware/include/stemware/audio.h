#ifndef STEMWARE_AUDIO_H
#define STEMWARE_AUDIO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define SW_AUDIO_STEM_COUNT 4u
typedef struct {
    int16_t *samples[SW_AUDIO_STEM_COUNT];
    uint32_t frame_count[SW_AUDIO_STEM_COUNT];
    uint32_t cursor[SW_AUDIO_STEM_COUNT];
} sw_audio_t;
void sw_audio_init(sw_audio_t *audio);
void sw_audio_clear(sw_audio_t *audio);
bool sw_audio_load_pcm16(sw_audio_t *audio, uint8_t stem, const int16_t *samples, uint32_t frames);
uint32_t sw_audio_render(sw_audio_t *audio, const uint16_t gains_q15[SW_AUDIO_STEM_COUNT], int16_t *output, uint32_t frames);
uint32_t sw_audio_frames(const sw_audio_t *audio, uint8_t stem);
#endif
