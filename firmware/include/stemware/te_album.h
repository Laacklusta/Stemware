#ifndef STEMWARE_TE_ALBUM_H
#define STEMWARE_TE_ALBUM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Clean-room stock Teenage Engineering SP-1 album image format.
 * This is deliberately separate from Marisko/Rome SP1F v3. */
#define SW_TE_SECTOR_SIZE 8192u
#define SW_TE_FRAMES_PER_SECTOR 340u
#define SW_TE_FRAME_SIZE 24u
#define SW_TE_BLOCK_SIZE 2048u
#define SW_TE_STEM_COUNT 4u
#define SW_TE_CHANNEL_COUNT 8u
#define SW_TE_MAX_SONGS 59u /* 60 x 136-byte entries do not fit after byte 82 in 8192 bytes. */
#define SW_TE_MAX_ALBUM_SECTORS 0x76000u /* Solderless encoder's documented eMMC sector capacity. */
#define SW_TE_MAGIC "ALBUM_PRESENT"
#define SW_TE_MAGIC_SIZE 13u
#define SW_TE_METADATA_SONG_OFFSET 82u
#define SW_TE_METADATA_SONG_SIZE 136u

typedef bool (*sw_te_sample_read_fn)(void *context, uint32_t frame,
                                     uint8_t channel, int32_t *sample);
typedef bool (*sw_te_sector_write_fn)(void *context, uint32_t song_sector,
                                      const uint8_t sector[SW_TE_SECTOR_SIZE]);

typedef struct {
    const char *title;
    const char *artist;
    uint32_t frame_count;
    double bpm;
} sw_te_song_info_t;

typedef struct {
    uint32_t offset_sector;
    uint32_t length_sectors;
} sw_te_song_extent_t;

typedef struct {
    uint32_t offset_sector;
    uint32_t length_sectors;
    char artist[65];
    char title[65];
} sw_te_album_song_t;

typedef struct {
    uint32_t total_sectors;
    uint8_t song_count;
    char title[65];
    sw_te_album_song_t songs[SW_TE_MAX_SONGS];
} sw_te_album_t;

/* Returns ceil(frame_count / 340), or zero for an empty/overflowing song. */
uint32_t sw_te_song_sector_count(uint32_t frame_count);

/* Map a logical frame within one TE sector to its physical byte offset. */
uint32_t sw_te_frame_offset_in_sector(uint32_t frame_in_sector);

/* Decode the eight signed 24-bit channel samples from one 24-byte frame. */
bool sw_te_decode_frame(const uint8_t frame[SW_TE_FRAME_SIZE], int32_t samples[SW_TE_CHANNEL_COUNT]);

bool sw_te_decode_sector_frame(const uint8_t sector[SW_TE_SECTOR_SIZE],
                               uint32_t frame_in_sector,
                               int32_t samples[SW_TE_CHANNEL_COUNT]);

/* Stream-encode a stock-format song one 8192-byte sector at a time.
 * song_sector is relative to the album's first audio sector, not eMMC LBA.
 * Input samples are signed 24-bit PCM values, sign-extended into int32_t.
 * No full-song allocation is made; only one sector is buffered. */
bool sw_te_encode_song(uint32_t frame_count, double bpm,
                       sw_te_sample_read_fn read_sample, void *read_context,
                       sw_te_sector_write_fn write_sector, void *write_context);

/* Validate and parse a stock album image header plus terminal marker.
 * capacity_sectors is the physical eMMC capacity expressed in 8192-byte TE sectors. */
bool sw_te_parse_album(const uint8_t metadata[SW_TE_SECTOR_SIZE],
                       const uint8_t end_magic[SW_TE_MAGIC_SIZE],
                       uint32_t capacity_sectors, sw_te_album_t *album /* optional: NULL for validation only */);

/* Build stock album metadata. The first song starts at sector 1 because
 * sector 0 is metadata. album_sector_count includes metadata and end marker. */
bool sw_te_build_metadata(const char *album_title,
                          const sw_te_song_info_t *songs, uint8_t song_count,
                          uint8_t metadata[SW_TE_SECTOR_SIZE],
                          sw_te_song_extent_t *extents,
                          uint32_t *album_sector_count);

/* Build the final 8192-byte sector, with ALBUM_PRESENT at its end. */
void sw_te_build_end_sector(uint8_t sector[SW_TE_SECTOR_SIZE]);

#endif
