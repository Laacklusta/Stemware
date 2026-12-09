#include "stemware/marisko_upload.h"

#include <stddef.h>
#include <string.h>

static bool ops_valid(const sw_marisko_upload_ops_t *o)
{
    return o != NULL && o->begin_song != NULL && o->write_single != NULL &&
           o->multi_begin != NULL && o->multi_write != NULL &&
           o->multi_end != NULL && o->read_block != NULL &&
           o->commit_song != NULL && o->abort_song != NULL;
}

static bool fail(sw_marisko_upload_t *u, sw_marisko_upload_error_t error)
{
    if (u == NULL) return false;
    u->error = error;
    u->state = SW_MARISKO_UPLOAD_FAILED;
    if (u->multi_active) {
        (void)u->ops.multi_end(u->ops.context);
        u->multi_active = false;
    }
    if (u->provisional_active && u->ops.abort_song != NULL && u->song_index != UINT16_MAX) {
        u->ops.abort_song(u->ops.context, u->song_index);
        u->provisional_active = false;
    }
    return false;
}

bool sw_marisko_upload_begin(sw_marisko_upload_t *u,
                             const sw_marisko_upload_ops_t *ops,
                             const uint8_t name[SW_MARISKO_NAME_SIZE],
                             uint32_t audio_blocks, uint32_t level_blocks)
{
    if (u == NULL) return false;
    memset(u, 0, sizeof(*u));
    u->song_index = UINT16_MAX;
    if (!ops_valid(ops) || name == NULL || audio_blocks == 0u ||
        level_blocks > UINT32_MAX - audio_blocks) {
        u->error = SW_MARISKO_UPLOAD_ERROR_ARGUMENT;
        u->state = SW_MARISKO_UPLOAD_FAILED;
        return false;
    }

    u->ops = *ops;
    u->audio_blocks = audio_blocks;
    u->total_blocks = audio_blocks + level_blocks;

    uint8_t safe_name[SW_MARISKO_NAME_SIZE];
    memcpy(safe_name, name, sizeof(safe_name));
    safe_name[SW_MARISKO_NAME_SIZE - 1u] = 0u;

    if (!u->ops.begin_song(u->ops.context, safe_name, audio_blocks,
                           level_blocks, &u->song_index, &u->start_block)) {
        return fail(u, SW_MARISKO_UPLOAD_ERROR_BEGIN);
    }

    /* begin_song has now reserved a provisional catalog entry. Mark ownership
     * immediately so every later validation failure removes that reservation.
     * In particular, a wrapped extent must not strand a visible catalog slot. */
    u->provisional_active = true;
    if (u->song_index == UINT16_MAX ||
        u->start_block > UINT32_MAX - u->total_blocks) {
        return fail(u, SW_MARISKO_UPLOAD_ERROR_RANGE);
    }
    u->state = SW_MARISKO_UPLOAD_ACTIVE;
    return true;
}

void sw_marisko_upload_set_progress_hook(sw_marisko_upload_t *u,
                                         sw_marisko_upload_progress_fn hook,
                                         void *context)
{
    if (u == NULL) return;
    u->progress_hook = hook;
    u->progress_context = context;
}

static void report_progress(sw_marisko_upload_t *u)
{
    if (u->progress_hook != NULL)
        u->progress_hook(u->progress_context);
}

bool sw_marisko_upload_single_block(sw_marisko_upload_t *u,
                                    const uint8_t data[SW_MARISKO_BLOCK_SIZE])
{
    if (u == NULL || data == NULL || u->state != SW_MARISKO_UPLOAD_ACTIVE)
        return false;
    if (u->multi_active || u->blocks_written >= u->total_blocks)
        return fail(u, SW_MARISKO_UPLOAD_ERROR_RANGE);

    const uint32_t address = u->start_block + u->blocks_written;
    if (!u->ops.write_single(u->ops.context, address, data)) {
        u->failed_block = u->blocks_written;
        return fail(u, SW_MARISKO_UPLOAD_ERROR_WRITE);
    }
    u->blocks_written++;
    report_progress(u);
    return true;
}

static bool open_multi(sw_marisko_upload_t *u, uint32_t first, uint32_t remaining)
{
    if (remaining == 0u) return true;
    if (!u->ops.multi_begin(u->ops.context, first, remaining))
        return false;
    u->multi_active = true;
    return true;
}

/* Marisko's verified recovery strategy: stop the failed CMD25 session, read
 * back the exact failed address, and only rewrite if the bytes do not match.
 * Every rewrite starts a fresh CMD25 at the failed address, never an ambiguous
 * continuation of the previous stream. */
static bool recover_rejected_block(sw_marisko_upload_t *u,
                                   const uint8_t expected[SW_MARISKO_BLOCK_SIZE])
{
    const uint32_t failed_address = u->start_block + u->blocks_written;
    uint8_t verify[SW_MARISKO_BLOCK_SIZE];

    for (uint8_t attempt = 0u; attempt < 3u; ++attempt) {
        if (u->multi_active) {
            if (!u->ops.multi_end(u->ops.context)) {
                u->multi_active = false;
                return false;
            }
            u->multi_active = false;
        }

        if (u->ops.read_block(u->ops.context, failed_address, verify) &&
            memcmp(verify, expected, SW_MARISKO_BLOCK_SIZE) == 0) {
            return true;
        }

        if (attempt == 2u) break;

        const uint32_t remaining = u->total_blocks - u->blocks_written;
        if (!open_multi(u, failed_address, remaining)) break;
        if (u->ops.multi_write(u->ops.context, expected))
            return true;
        /* Next iteration closes that new session before verifying/retrying. */
    }
    return false;
}

typedef struct {
    const uint8_t *next;
} memory_reader_t;

static bool read_memory_block(void *context, uint8_t data[SW_MARISKO_BLOCK_SIZE])
{
    memory_reader_t *reader = (memory_reader_t *)context;
    if (reader == NULL || reader->next == NULL) return false;
    memcpy(data, reader->next, SW_MARISKO_BLOCK_SIZE);
    reader->next += SW_MARISKO_BLOCK_SIZE;
    return true;
}

bool sw_marisko_upload_multiblock_stream(sw_marisko_upload_t *u,
                                         uint16_t count,
                                         sw_marisko_upload_read_fn read_block,
                                         void *read_context)
{
    if (u == NULL || read_block == NULL || u->state != SW_MARISKO_UPLOAD_ACTIVE)
        return false;
    if (count == 0u || (uint32_t)count > u->total_blocks - u->blocks_written)
        return fail(u, SW_MARISKO_UPLOAD_ERROR_RANGE);

    if (!u->multi_active) {
        if (!open_multi(u, u->start_block + u->blocks_written,
                        u->total_blocks - u->blocks_written))
            return fail(u, SW_MARISKO_UPLOAD_ERROR_SESSION);
    }

    uint8_t block[SW_MARISKO_BLOCK_SIZE];
    for (uint16_t i = 0u; i < count; ++i) {
        if (!read_block(read_context, block))
            return fail(u, SW_MARISKO_UPLOAD_ERROR_READ);

        if (!u->ops.multi_write(u->ops.context, block)) {
            u->failed_block = u->blocks_written;
            if (!recover_rejected_block(u, block))
                return fail(u, SW_MARISKO_UPLOAD_ERROR_VERIFY);
        }
        u->blocks_written++;
        report_progress(u);

        /* A verify-only recovery ends the old CMD25 session. Re-open at the
         * next exact address so later blocks cannot be shifted. */
        if (!u->multi_active && u->blocks_written < u->total_blocks) {
            if (!open_multi(u, u->start_block + u->blocks_written,
                            u->total_blocks - u->blocks_written))
                return fail(u, SW_MARISKO_UPLOAD_ERROR_SESSION);
        }
    }
    return true;
}

bool sw_marisko_upload_multiblock(sw_marisko_upload_t *u,
                                  const uint8_t *blocks, uint16_t count)
{
    if (blocks == NULL) return false;
    memory_reader_t reader = { .next = blocks };
    return sw_marisko_upload_multiblock_stream(u, count, read_memory_block, &reader);
}

bool sw_marisko_upload_commit(sw_marisko_upload_t *u)
{
    if (u == NULL || u->state != SW_MARISKO_UPLOAD_ACTIVE) return false;
    if (u->blocks_written != u->total_blocks)
        return fail(u, SW_MARISKO_UPLOAD_ERROR_INCOMPLETE);

    if (u->multi_active) {
        if (!u->ops.multi_end(u->ops.context)) {
            u->multi_active = false;
            return fail(u, SW_MARISKO_UPLOAD_ERROR_COMMIT);
        }
        u->multi_active = false;
    }

    if (!u->ops.commit_song(u->ops.context, u->song_index, u->start_block,
                            u->audio_blocks, u->total_blocks))
        return fail(u, SW_MARISKO_UPLOAD_ERROR_COMMIT);

    u->provisional_active = false;
    u->state = SW_MARISKO_UPLOAD_COMMITTED;
    u->error = SW_MARISKO_UPLOAD_ERROR_NONE;
    report_progress(u);
    return true;
}

void sw_marisko_upload_abort(sw_marisko_upload_t *u)
{
    if (u == NULL) return;
    if (u->multi_active && u->ops.multi_end != NULL)
        (void)u->ops.multi_end(u->ops.context);
    u->multi_active = false;
    if ((u->state == SW_MARISKO_UPLOAD_ACTIVE ||
         u->state == SW_MARISKO_UPLOAD_FAILED) &&
        u->provisional_active && u->ops.abort_song != NULL && u->song_index != UINT16_MAX) {
        u->ops.abort_song(u->ops.context, u->song_index);
        u->provisional_active = false;
    }
    u->state = SW_MARISKO_UPLOAD_IDLE;
    u->error = SW_MARISKO_UPLOAD_ERROR_NONE;
    u->song_index = UINT16_MAX;
}

sw_marisko_upload_state_t sw_marisko_upload_state(const sw_marisko_upload_t *u)
{
    return u != NULL ? u->state : SW_MARISKO_UPLOAD_FAILED;
}

sw_marisko_upload_error_t sw_marisko_upload_error(const sw_marisko_upload_t *u)
{
    return u != NULL ? u->error : SW_MARISKO_UPLOAD_ERROR_ARGUMENT;
}
