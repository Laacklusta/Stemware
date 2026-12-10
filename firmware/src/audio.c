#include "stemware/audio.h"
#include <stdlib.h>
#include <string.h>

static const uint32_t s_rate_steps_q16[5] = {
    32768u, 49152u, 65536u, 81920u, 98304u
};

void sw_audio_init(sw_audio_t *a) {
    if (a == NULL) return;
    memset(a, 0, sizeof(*a));
    a->rate_q16 = SW_AUDIO_RATE_ONE_Q16;
    a->rate_target_q16 = SW_AUDIO_RATE_ONE_Q16;
}
void sw_audio_clear(sw_audio_t *a) {
    if (a == NULL) return;
    for (uint8_t i = 0u; i < SW_AUDIO_STEM_COUNT; ++i) {
        free(a->samples[i]);
        a->samples[i] = NULL;
        a->frame_count[i] = 0u;
        a->cursor[i] = 0u;
    }
    a->phase_frac_q16 = 0u;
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
bool sw_audio_set_speed_index(sw_audio_t *a, uint8_t speed_index) {
    if (a == NULL || speed_index >= 5u) return false;
    a->rate_q16 = s_rate_steps_q16[speed_index];
    a->rate_target_q16 = a->rate_q16;
    a->rate_ramp_frames = 0u;
    return true;
}
bool sw_audio_tape_stop(sw_audio_t *a, uint32_t ramp_frames) {
    if (a == NULL || ramp_frames == 0u) return false;
    a->rate_target_q16 = 0u;
    a->rate_ramp_frames = ramp_frames;
    return true;
}
uint32_t sw_audio_rate_q16(const sw_audio_t *a) {
    return a == NULL ? 0u : a->rate_q16;
}
static int16_t interpolate(int16_t a, int16_t b, uint32_t frac_q16) {
    const int64_t delta = (int32_t)b - (int32_t)a;
    int64_t value = (int64_t)a + ((delta * frac_q16) >> 16);
    if (value > INT16_MAX) value = INT16_MAX;
    if (value < INT16_MIN) value = INT16_MIN;
    return (int16_t)value;
}
static void rate_ramp_step(sw_audio_t *a) {
    if (a->rate_ramp_frames == 0u) return;
    const int64_t delta = (int64_t)a->rate_target_q16 - (int64_t)a->rate_q16;
    /* Divide the remaining distance by remaining frames: exact arrival at
     * target, with monotonic integer steps and no overshoot. */
    int64_t step = delta / (int64_t)a->rate_ramp_frames;
    if (step == 0 && delta != 0) step = delta > 0 ? 1 : -1;
    a->rate_q16 = (uint32_t)((int64_t)a->rate_q16 + step);
    if (--a->rate_ramp_frames == 0u) a->rate_q16 = a->rate_target_q16;
}
uint32_t sw_audio_render(sw_audio_t *a, const uint16_t gains[SW_AUDIO_STEM_COUNT], int16_t *out, uint32_t frames) {
    if (a == NULL || gains == NULL || out == NULL) return 0u;
    for (uint32_t f = 0u; f < frames; ++f) {
        int64_t mixed = 0;
        for (uint8_t s = 0u; s < SW_AUDIO_STEM_COUNT; ++s) {
            if (a->samples[s] == NULL || a->frame_count[s] == 0u) continue;
            const uint32_t pos = a->cursor[s];
            if (pos >= a->frame_count[s]) continue;

            /* PCM interpolation provides fractional-rate playback. All stems
             * share the same fractional phase and rate; muted stems still
             * advance, so a later unmute cannot drift out of sync. */
            uint32_t next = pos + 1u;
            if (next >= a->frame_count[s]) next = pos;
            const int16_t sample = interpolate(a->samples[s][pos],
                                               a->samples[s][next],
                                               a->phase_frac_q16);
            if (gains[s] != 0u)
                mixed += ((int32_t)sample * (int32_t)gains[s]) / 32767;
        }
        if (mixed > INT16_MAX) mixed = INT16_MAX;
        if (mixed < INT16_MIN) mixed = INT16_MIN;
        out[f] = (int16_t)mixed;

        const uint64_t phase = (uint64_t)a->phase_frac_q16 + a->rate_q16;
        const uint32_t advance = (uint32_t)(phase >> 16);
        a->phase_frac_q16 = (uint32_t)(phase & 0xFFFFu);
        for (uint8_t s = 0u; s < SW_AUDIO_STEM_COUNT; ++s) {
            if (a->samples[s] == NULL || a->frame_count[s] == 0u) continue;
            uint32_t pos = a->cursor[s];
            if (pos < a->frame_count[s]) {
                const uint64_t updated = (uint64_t)pos + advance;
                a->cursor[s] = updated >= a->frame_count[s]
                    ? a->frame_count[s] : (uint32_t)updated;
            }
        }
        rate_ramp_step(a);
    }
    return frames;
}
uint32_t sw_audio_frames(const sw_audio_t *a, uint8_t stem) {
    if (a == NULL || stem >= SW_AUDIO_STEM_COUNT) return 0u;
    return a->frame_count[stem];
}
