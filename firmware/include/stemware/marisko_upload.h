#ifndef STEMWARE_MARISKO_UPLOAD_H
#define STEMWARE_MARISKO_UPLOAD_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Wire-compatible command IDs used by Marisko/Rome for song management. */
#define SW_MARISKO_CMD_SONG_BEGIN      0x04u
#define SW_MARISKO_CMD_SONG_BLOCK      0x05u
#define SW_MARISKO_CMD_SONG_COMMIT     0x06u
#define SW_MARISKO_CMD_SONG_MULTIBLOCK 0x09u
#define SW_MARISKO_BLOCK_SIZE          512u
#define SW_MARISKO_NAME_SIZE           24u
#define SW_MARISKO_DEFAULT_BATCH       96u
#define SW_MARISKO_MAX_BATCH           65535u

typedef enum {
    SW_MARISKO_UPLOAD_IDLE = 0,
    SW_MARISKO_UPLOAD_ACTIVE,
    SW_MARISKO_UPLOAD_COMMITTED,
    SW_MARISKO_UPLOAD_FAILED
} sw_marisko_upload_state_t;

typedef enum {
    SW_MARISKO_UPLOAD_ERROR_NONE = 0,
    SW_MARISKO_UPLOAD_ERROR_ARGUMENT,
    SW_MARISKO_UPLOAD_ERROR_READ,
    SW_MARISKO_UPLOAD_ERROR_BEGIN,
    SW_MARISKO_UPLOAD_ERROR_RANGE,
    SW_MARISKO_UPLOAD_ERROR_SESSION,
    SW_MARISKO_UPLOAD_ERROR_WRITE,
    SW_MARISKO_UPLOAD_ERROR_VERIFY,
    SW_MARISKO_UPLOAD_ERROR_INCOMPLETE,
    SW_MARISKO_UPLOAD_ERROR_COMMIT
} sw_marisko_upload_error_t;

/*
 * Storage/catalog adapter. Implementations must bound every wait and feed the
 * bootloader-owned watchdog from long-running loops. multi_begin owns the
 * eMMC bus until multi_end. commit must close/flush the card write cache before
 * reporting success and must publish catalog metadata only after all data blocks
 * are durable.
 */
typedef struct {
    void *context;
    bool (*begin_song)(void *context, const uint8_t name[SW_MARISKO_NAME_SIZE],
                       uint32_t audio_blocks, uint32_t level_blocks,
                       uint16_t *song_index, uint32_t *start_block);
    bool (*write_single)(void *context, uint32_t block, const uint8_t data[SW_MARISKO_BLOCK_SIZE]);
    bool (*multi_begin)(void *context, uint32_t first_block, uint32_t block_count);
    bool (*multi_write)(void *context, const uint8_t data[SW_MARISKO_BLOCK_SIZE]);
    bool (*multi_end)(void *context);
    bool (*read_block)(void *context, uint32_t block, uint8_t data[SW_MARISKO_BLOCK_SIZE]);
    bool (*commit_song)(void *context, uint16_t song_index, uint32_t start_block,
                        uint32_t audio_blocks, uint32_t total_blocks);
    void (*abort_song)(void *context, uint16_t song_index);
    /* Optional read-only Rome inspection commands. */
    bool (*read_disk_info)(void *context, uint8_t data[SW_MARISKO_BLOCK_SIZE]);
    bool (*read_catalog_block)(void *context, uint8_t index,
                               uint8_t data[SW_MARISKO_BLOCK_SIZE]);
} sw_marisko_upload_ops_t;

typedef void (*sw_marisko_upload_progress_fn)(void *context);

typedef bool (*sw_marisko_upload_read_fn)(void *context,
                                          uint8_t data[SW_MARISKO_BLOCK_SIZE]);

typedef struct {
    sw_marisko_upload_ops_t ops;
    sw_marisko_upload_state_t state;
    sw_marisko_upload_error_t error;
    uint16_t song_index;
    uint32_t start_block;
    uint32_t audio_blocks;
    uint32_t total_blocks;
    uint32_t blocks_written;
    uint32_t failed_block;
    bool multi_active;
    bool provisional_active;
    sw_marisko_upload_progress_fn progress_hook;
    void *progress_context;
    /* Upload/retry staging lives in the persistent session object, not on
     * the USB/main thread stack. One buffer holds incoming data; the second
     * holds readback while the expected bytes remain intact. */
    uint8_t block_scratch[SW_MARISKO_BLOCK_SIZE];
    uint8_t verify_scratch[SW_MARISKO_BLOCK_SIZE];
} sw_marisko_upload_t;

/* Begin reserves a RAM-only pending catalog slot; it is not visible on disk
 * until commit has flushed the audio/level extent. name is exactly 24 bytes;
 * byte 23 is forced to NUL as on the original path. */
bool sw_marisko_upload_begin(sw_marisko_upload_t *upload,
                             const sw_marisko_upload_ops_t *ops,
                             const uint8_t name[SW_MARISKO_NAME_SIZE],
                             uint32_t audio_blocks, uint32_t level_blocks);

/* CMD 0x05 compatibility path: one standalone 512-byte block. */
void sw_marisko_upload_set_progress_hook(sw_marisko_upload_t *upload,
                                         sw_marisko_upload_progress_fn hook,
                                         void *context);
bool sw_marisko_upload_single_block(sw_marisko_upload_t *upload,
                                    const uint8_t data[SW_MARISKO_BLOCK_SIZE]);

/* CMD 0x09 compatibility path: count blocks in contiguous memory. A successful
 * call corresponds to exactly one batch ACK. CMD25 remains open across batches. */
bool sw_marisko_upload_multiblock_stream(sw_marisko_upload_t *upload,
                                         uint16_t count,
                                         sw_marisko_upload_read_fn read_block,
                                         void *read_context);
bool sw_marisko_upload_multiblock(sw_marisko_upload_t *upload,
                                  const uint8_t *blocks, uint16_t count);

/* CMD 0x06: succeeds only after every declared audio + level block is present. */
bool sw_marisko_upload_commit(sw_marisko_upload_t *upload);
void sw_marisko_upload_abort(sw_marisko_upload_t *upload);
sw_marisko_upload_state_t sw_marisko_upload_state(const sw_marisko_upload_t *upload);
sw_marisko_upload_error_t sw_marisko_upload_error(const sw_marisko_upload_t *upload);

#ifdef __cplusplus
}
#endif
#endif
