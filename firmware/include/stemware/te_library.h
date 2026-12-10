#ifndef STEMWARE_TE_LIBRARY_H
#define STEMWARE_TE_LIBRARY_H
#include "stemware/te_album.h"
#include "stemware/te_player.h"
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef bool (*sw_te_library_read_sector_fn)(void *context,uint32_t sector,
 uint8_t data[SW_TE_SECTOR_SIZE]);
typedef struct {
 void *context;
 sw_te_library_read_sector_fn read_sector;
 uint32_t capacity_sectors;
 sw_te_album_t album;
 bool mounted;
} sw_te_library_t;
/* Read-only stock TE mount. Reads metadata sector 0 and terminal sector only;
 * no format/repair/write path exists. */
bool sw_te_library_mount(sw_te_library_t *library,void *context,
 sw_te_library_read_sector_fn read_sector,uint32_t capacity_sectors);
bool sw_te_library_song_player(sw_te_library_t *library,uint8_t song_index,
 sw_te_player_t *player);
#ifdef __cplusplus
}
#endif
#endif
