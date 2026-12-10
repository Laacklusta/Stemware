#ifndef STEMWARE_IMA_ADPCM_H
#define STEMWARE_IMA_ADPCM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Decode one low-nibble-first IMA-ADPCM sample. Predictor and step index are
 * persistent per-channel state. Invalid step indices are clamped safely. */
/* SP1F packs two samples per byte, low nibble first. sample_in_pair is 0 or 1. */
uint8_t sw_ima_adpcm_unpack_nibble(uint8_t packed, uint8_t sample_in_pair);

int16_t sw_ima_adpcm_decode_nibble(uint8_t nibble,
                                  int16_t *predictor,
                                  int8_t *step_index);

#ifdef __cplusplus
}
#endif
#endif
