#ifndef STEMWARE_TE_WAV_H
#define STEMWARE_TE_WAV_H
#include "stemware/te_album.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
 SW_TE_WAV_OK=0, SW_TE_WAV_ERROR_ARGUMENT, SW_TE_WAV_ERROR_RIFF,
 SW_TE_WAV_ERROR_CHUNK, SW_TE_WAV_ERROR_FORMAT, SW_TE_WAV_ERROR_RATE,
 SW_TE_WAV_ERROR_DEPTH, SW_TE_WAV_ERROR_CHANNELS, SW_TE_WAV_ERROR_LAYOUT
} sw_te_wav_error_t;
/* Non-owning RIFF/WAVE PCM view: signed 24-bit, 48 kHz, 1..8 channels.
 * Channels map sequentially; absent SP-1 channels are silent. */
typedef struct {
 const uint8_t *bytes; size_t byte_count; size_t data_offset;
 uint32_t data_size; uint32_t frame_count; uint16_t channels;
 uint16_t block_align; sw_te_wav_error_t error;
} sw_te_wav_t;
bool sw_te_wav_open(sw_te_wav_t *wav,const uint8_t *bytes,size_t byte_count);
bool sw_te_wav_read_sample(void *context,uint32_t frame,uint8_t channel,int32_t *sample);
sw_te_wav_error_t sw_te_wav_error(const sw_te_wav_t *wav);
#ifdef __cplusplus
}
#endif
#endif
