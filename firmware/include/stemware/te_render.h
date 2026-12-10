#ifndef STEMWARE_TE_RENDER_H
#define STEMWARE_TE_RENDER_H
#include "stemware/te_player.h"
#include "stemware/te_mix.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Render stock TE decoded frames into interleaved stereo PCM16. Gains are
 * Q15 per stem, ordered drums/bass/vocals/other. Returns frames actually read;
 * at EOF it returns a short block rather than padding or advancing silently. */
uint32_t sw_te_render_frames(sw_te_player_t *player,
 const uint16_t gains_q15[SW_TE_MIX_STEM_COUNT],
 int16_t *interleaved_stereo,uint32_t requested_frames);
/* Pack rendered PCM16 into Marisko's Zephyr I2S 32-bit word format:
 * signed 24-bit sample in bits 23:0, scaled by <<8; stereo interleaved. */
uint32_t sw_te_render_i2s24_frames(sw_te_player_t *player,
 const uint16_t gains_q15[SW_TE_MIX_STEM_COUNT],
 int32_t *interleaved_i2s_words,uint32_t requested_frames);
#ifdef __cplusplus
}
#endif
#endif
