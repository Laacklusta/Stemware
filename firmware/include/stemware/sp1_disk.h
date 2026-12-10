#ifndef STEMWARE_SP1_DISK_H
#define STEMWARE_SP1_DISK_H

#include "stemware/marisko_upload.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SW_SP1_DISK_MAGIC          0x53503146u
#define SW_SP1_DISK_VERSION        3u
#define SW_SP1_DISK_HEADER_BLOCK   0u
#define SW_SP1_DISK_CATALOG_START  1u
#define SW_SP1_DISK_CATALOG_BLOCKS 8u
#define SW_SP1_DISK_SONGS_PER_BLOCK 16u
#define SW_SP1_DISK_MAX_SONGS      128u
#define SW_SP1_DISK_DATA_START     9u
#define SW_SP1_DISK_SETTINGS_MAGIC 0xA5u
#define SW_SP1_DISK_LEVEL_DECIM    16u
#define SW_SP1_DISK_LEVEL_STEMS    4u


typedef struct {
    char name[24];
    uint32_t block_start;
    uint32_t block_count;
} sw_sp1_disk_song_t;

typedef struct {
    uint32_t magic;
    uint8_t version;
    uint8_t pad0[3];
    uint16_t song_count;
    uint8_t pad1[2];
    uint32_t next_free_block;
    uint8_t settings_magic;
    uint8_t volume_level;
    uint8_t pad2[494];
} sw_sp1_disk_header_t;

typedef struct {
    void *context;
    bool (*read_block)(void *context, uint32_t block, uint8_t data[512]);
    bool (*write_block)(void *context, uint32_t block, const uint8_t data[512]);
    bool (*multi_begin)(void *context, uint32_t first_block, uint32_t count);
    bool (*multi_write)(void *context, const uint8_t data[512]);
    bool (*multi_end)(void *context);
    bool (*flush)(void *context);
    uint32_t (*capacity_blocks)(void *context);
    void (*lock)(void *context);
    void (*unlock)(void *context);
} sw_sp1_block_io_t;

typedef struct {
    sw_sp1_block_io_t io;
    /* Serialized I/O scratch is context-owned, not placed on the main-thread
     * stack. The disk bus lock protects these buffers across catalog/commit. */
    sw_sp1_disk_header_t header_scratch[2];
    uint8_t catalog_scratch[512];
    /* In-flight song reservation is RAM-only until durable commit. */
    sw_sp1_disk_song_t pending_song;
    uint32_t pending_start;
    uint32_t pending_total_blocks;
    uint16_t pending_index;
    bool pending;
    bool pending_appended;
} sw_sp1_disk_t;

bool sw_sp1_disk_init(sw_sp1_disk_t *disk, const sw_sp1_block_io_t *io);
bool sw_sp1_disk_read_header(sw_sp1_disk_t *disk, sw_sp1_disk_header_t *header);
bool sw_sp1_disk_read_raw_header(sw_sp1_disk_t *disk, uint8_t data[512]);
bool sw_sp1_disk_read_catalog_block(sw_sp1_disk_t *disk, uint8_t index,
                                    uint8_t data[512]);
bool sw_sp1_disk_read_song(sw_sp1_disk_t *disk, uint16_t index,
                           sw_sp1_disk_song_t *song);
/* Number of baked level blocks required by the SP1F v3 audio length. */
uint32_t sw_sp1_disk_v3_level_blocks(uint32_t audio_blocks);
/* Validate the complete v3 allocation: audio followed by baked VU blocks. */
bool sw_sp1_disk_v3_extent_valid(uint32_t block_start, uint32_t audio_blocks,
                                 uint32_t next_free_block, uint32_t capacity_blocks);
bool sw_sp1_disk_remove_song(sw_sp1_disk_t *disk, uint16_t index);

/* No format operation is exposed here. A valid v3 header must already exist. */
sw_marisko_upload_ops_t sw_sp1_disk_upload_ops(sw_sp1_disk_t *disk);

#ifdef __cplusplus
}
#endif
#endif
