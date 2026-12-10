#ifndef STEMWARE_TE_PLAYER_H
#define STEMWARE_TE_PLAYER_H
#include "stemware/te_album.h"
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef bool (*sw_te_player_read_sector_fn)(void *context,uint32_t absolute_sector,
 uint8_t sector[SW_TE_SECTOR_SIZE]);
typedef struct {
 void *context;
 sw_te_player_read_sector_fn read_sector;
 uint32_t album_song_start_sector;
 uint32_t song_sector_count;
 uint32_t total_frames;
 uint32_t cursor_frame;
 uint32_t cached_sector_index;
 bool cache_valid;
 uint8_t sector_cache[SW_TE_SECTOR_SIZE];
} sw_te_player_t;
/* Initialize from a validated stock TE song extent and known decoded frame
 * count. Reads lazily cache one 8192-byte sector, not the whole track. */
bool sw_te_player_init(sw_te_player_t *player,void *context,
 sw_te_player_read_sector_fn read_sector,const sw_te_album_song_t *song,
 uint32_t total_frames);
bool sw_te_player_seek(sw_te_player_t *player,uint32_t frame);
bool sw_te_player_read_frame(sw_te_player_t *player,int16_t samples[SW_TE_CHANNEL_COUNT]);
uint32_t sw_te_player_position(const sw_te_player_t *player);
uint32_t sw_te_player_frames(const sw_te_player_t *player);
#ifdef __cplusplus
}
#endif
#endif
