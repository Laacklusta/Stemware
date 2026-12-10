#ifndef STEMWARE_IMA_ADPCM_H
#define STEMWARE_IMA_ADPCM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Decode one low-nibble-first IMA-ADPCM sample. Predictor and step index are
 * persistent per-channel state. Invalid step indices are clamped safely. */
int16_t sw_ima_adpcm_decode_nibble(uint8_t nibble,
                                  int16_t *predictor,
                                  int8_t *step_index);

#ifdef __cplusplus
}
#endif
#endif
