#ifndef STEMWARE_TE_IMPORT_H
#define STEMWARE_TE_IMPORT_H
#include "stemware/te_wav.h"
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
 const char *title;
 const char *artist;
 double bpm;
 const sw_te_wav_t *wav;
} sw_te_wav_track_t;
typedef bool (*sw_te_album_sector_write_fn)(void *context,uint32_t album_sector,
 const uint8_t sector[SW_TE_SECTOR_SIZE]);
/* Preflight all track WAV views, build root metadata, and stream audio sectors
 * plus the terminal marker in album-sector order. Metadata sector zero is
 * returned separately for metadata-last transactional publication. */
bool sw_te_import_album_stream(const char *album_title,
 const sw_te_wav_track_t *tracks,uint8_t track_count,
 uint8_t metadata[SW_TE_SECTOR_SIZE],uint32_t *album_sector_count,
 sw_te_album_sector_write_fn write_sector,void *write_context);
#ifdef __cplusplus
}
#endif
#endif
