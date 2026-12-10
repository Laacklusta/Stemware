#ifndef STEMWARE_TE_MIX_H
#define STEMWARE_TE_MIX_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SW_TE_MIX_STEM_COUNT 4u
#define SW_TE_MIX_GAIN_MAX 32767u
/* Stock TE channels are four interleaved stereo stems in drums/bass/
 * vocals/other order. Gains are Q15 post mute/solo/master/transport policy.
 * The result is stereo PCM16 with saturating accumulation. */
void sw_te_mix_frame(const int16_t te_channels[8],
                     const uint16_t gains_q15[SW_TE_MIX_STEM_COUNT],
                     int16_t stereo_out[2]);
#ifdef __cplusplus
}
#endif
#endif
