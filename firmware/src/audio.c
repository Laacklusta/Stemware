#include "stemware/audio.h"
#include <stdlib.h>
#include <string.h>
void sw_audio_init(sw_audio_t *a) {
    if (a == NULL) return;
    memset(a, 0, sizeof(*a));
}
void sw_audio_clear(sw_audio_t *a) {
    if (a == NULL) return;
    for (uint8_t i = 0u; i < SW_AUDIO_STEM_COUNT; ++i) {
        free(a->samples[i]);
        a->samples[i] = NULL;
        a->frame_count[i] = 0u;
        a->cursor[i] = 0u;
    }
}
bool sw_audio_load_pcm16(sw_audio_t *a, uint8_t stem, const int16_t *samples, uint32_t frames) {
    if (a == NULL || stem >= SW_AUDIO_STEM_COUNT || samples == NULL || frames == 0u ||
        frames > (uint32_t)(SIZE_MAX / sizeof(int16_t))) return false;
    int16_t *copy = (int16_t *)malloc((size_t)frames * sizeof(int16_t));
    if (copy == NULL) return false;
    memcpy(copy, samples, (size_t)frames * sizeof(int16_t));
    free(a->samples[stem]);
    a->samples[stem] = copy;
    a->frame_count[stem] = frames;
    a->cursor[stem] = 0u;
    return true;
}
uint32_t sw_audio_render(sw_audio_t *a, const uint16_t gains[SW_AUDIO_STEM_COUNT], int16_t *out, uint32_t frames) {
    if (a == NULL || gains == NULL || out == NULL) return 0u;
    for (uint32_t f = 0u; f < frames; ++f) {
        int64_t mixed = 0;
        for (uint8_t s = 0u; s < SW_AUDIO_STEM_COUNT; ++s) {
            if (a->samples[s] == NULL || a->frame_count[s] == 0u) continue;
            const uint32_t pos = a->cursor[s];
            if (pos >= a->frame_count[s]) continue;

            /* Every loaded stem follows the shared transport clock. Muting,
             * solo exclusion, or zero gain must never freeze its cursor. */
            if (gains[s] != 0u) {
                mixed += ((int32_t)a->samples[s][pos] * (int32_t)gains[s]) / 32767;
            }
            a->cursor[s] = pos + 1u;
        }
        if (mixed > INT16_MAX) mixed = INT16_MAX;
        if (mixed < INT16_MIN) mixed = INT16_MIN;
        out[f] = (int16_t)mixed;
    }
    return frames;
}
uint32_t sw_audio_frames(const sw_audio_t *a, uint8_t stem) {
    if (a == NULL || stem >= SW_AUDIO_STEM_COUNT) return 0u;
    return a->frame_count[stem];
}
