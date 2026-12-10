#ifndef STEMWARE_TE_UPLOAD_H
#define STEMWARE_TE_UPLOAD_H

#include "stemware/te_album.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SW_TE_UPLOAD_BLOCK_SIZE 512u
#define SW_TE_UPLOAD_BLOCKS_PER_SECTOR 16u
#define SW_TE_UPLOAD_MAX_BATCH 96u

typedef enum {
    SW_TE_UPLOAD_TARGET_STOCK_TE = 0,
    /* Explicitly replace an SP1F v3 header/catalog and song library. */
    SW_TE_UPLOAD_TARGET_REPLACE_SP1F_V3 = 1
} sw_te_upload_target_mode_t;

typedef enum {
    SW_TE_UPLOAD_IDLE = 0,
    SW_TE_UPLOAD_ACTIVE,
    SW_TE_UPLOAD_COMMITTED,
    SW_TE_UPLOAD_FAILED
} sw_te_upload_state_t;

typedef enum {
    SW_TE_UPLOAD_ERROR_NONE = 0,
    SW_TE_UPLOAD_ERROR_ARGUMENT,
    SW_TE_UPLOAD_ERROR_STORAGE_MODE,
    SW_TE_UPLOAD_ERROR_RANGE,
    SW_TE_UPLOAD_ERROR_READ,
    SW_TE_UPLOAD_ERROR_SESSION,
    SW_TE_UPLOAD_ERROR_WRITE,
    SW_TE_UPLOAD_ERROR_VERIFY,
    SW_TE_UPLOAD_ERROR_CRC,
    SW_TE_UPLOAD_ERROR_INCOMPLETE,
    SW_TE_UPLOAD_ERROR_METADATA,
    SW_TE_UPLOAD_ERROR_FLUSH
} sw_te_upload_error_t;

typedef bool (*sw_te_upload_read_fn)(void *context,
                                     uint8_t block[SW_TE_UPLOAD_BLOCK_SIZE]);
typedef void (*sw_te_upload_progress_fn)(void *context);

/* Raw eMMC adapter. The uploader itself only writes the stock TE album extent:
 * audio/end-marker blocks begin at LBA 16; metadata blocks 0..15 are published
 * last, after all data is durable and the terminal marker is verified. */
typedef struct {
    void *context;
    /* Must inspect the current disk signature and capacity, and only allow
     * SP1F v3 replacement when the host explicitly selected that mode. */
    bool (*validate_target)(void *context, uint32_t total_sectors,
                           sw_te_upload_target_mode_t target_mode);
    bool (*multi_begin)(void *context, uint32_t first_block, uint32_t block_count);
    bool (*multi_write)(void *context, const uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE]);
    bool (*multi_end)(void *context);
    bool (*read_block)(void *context, uint32_t block,
                       uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE]);
    bool (*flush)(void *context);
} sw_te_upload_ops_t;

typedef struct {
    sw_te_upload_ops_t ops;
    sw_te_upload_state_t state;
    sw_te_upload_error_t error;
    uint32_t total_sectors;
    sw_te_upload_target_mode_t target_mode;
    uint32_t data_blocks;
    uint32_t blocks_written;
    uint32_t failed_block;
    bool multi_active;
    sw_te_upload_progress_fn progress_hook;
    void *progress_context;
} sw_te_upload_t;

bool sw_te_upload_begin(sw_te_upload_t *upload,
                        const sw_te_upload_ops_t *ops,
                        uint32_t total_sectors);
bool sw_te_upload_begin_mode(sw_te_upload_t *upload,
                             const sw_te_upload_ops_t *ops,
                             uint32_t total_sectors,
                             sw_te_upload_target_mode_t target_mode);
void sw_te_upload_set_progress_hook(sw_te_upload_t *upload,
                                    sw_te_upload_progress_fn hook,
                                    void *context);

/* One USB batch carries count 512-byte blocks and one CRC32 over their exact
 * byte sequence. Batches are sequential, bounded to 96 blocks, and ACKed only
 * after every block is accepted/readback-recovered and the batch CRC matches. */
bool sw_te_upload_write_stream(sw_te_upload_t *upload, uint16_t count,
                               uint32_t expected_crc32,
                               sw_te_upload_read_fn read_block,
                               void *read_context);

/* Commit writes the metadata sector only after all audio and end-marker blocks
 * have been received, flushed, and checked. Metadata is validated against the
 * marker read from the final eMMC block, then written to eMMC blocks 0..15 and
 * read back byte-for-byte. */
bool sw_te_upload_commit(sw_te_upload_t *upload,
                         const uint8_t metadata[SW_TE_SECTOR_SIZE]);
void sw_te_upload_abort(sw_te_upload_t *upload);
sw_te_upload_state_t sw_te_upload_state(const sw_te_upload_t *upload);
sw_te_upload_error_t sw_te_upload_error(const sw_te_upload_t *upload);

#ifdef __cplusplus
}
#endif
#endif
