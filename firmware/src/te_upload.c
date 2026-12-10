#include "stemware/te_upload.h"
#include "stemware/transfer.h"

#include <stddef.h>
#include <string.h>

static uint32_t read_u32_le(const uint8_t bytes[4])
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static bool ops_valid(const sw_te_upload_ops_t *ops)
{
    return ops != NULL && ops->validate_target != NULL && ops->multi_begin != NULL &&
           ops->multi_write != NULL && ops->multi_end != NULL &&
           ops->read_block != NULL && ops->flush != NULL;
}

static bool close_multi(sw_te_upload_t *upload)
{
    if (!upload->multi_active) return true;
    const bool ok = upload->ops.multi_end(upload->ops.context);
    upload->multi_active = false;
    return ok;
}

static bool open_multi(sw_te_upload_t *upload, uint32_t first_block,
                       uint32_t remaining_blocks)
{
    if (remaining_blocks == 0u) return true;
    if (!upload->ops.multi_begin(upload->ops.context, first_block,
                                 remaining_blocks))
        return false;
    upload->multi_active = true;
    return true;
}

static bool fail(sw_te_upload_t *upload, sw_te_upload_error_t error)
{
    if (upload == NULL) return false;
    (void)close_multi(upload);
    upload->error = error;
    upload->state = SW_TE_UPLOAD_FAILED;
    return false;
}

static void report_progress(sw_te_upload_t *upload)
{
    if (upload->progress_hook != NULL)
        upload->progress_hook(upload->progress_context);
}

static bool write_with_recovery(sw_te_upload_t *upload, uint32_t address,
                                uint32_t remaining_blocks,
                                const uint8_t expected[SW_TE_UPLOAD_BLOCK_SIZE])
{
    uint8_t verify[SW_TE_UPLOAD_BLOCK_SIZE];
    for (uint8_t attempt = 0u; attempt < 3u; ++attempt) {
        if (!upload->multi_active &&
            !open_multi(upload, address, remaining_blocks))
            return false;

        if (upload->ops.multi_write(upload->ops.context, expected))
            return true;

        if (!close_multi(upload)) return false;
        if (upload->ops.read_block(upload->ops.context, address, verify) &&
            memcmp(verify, expected, SW_TE_UPLOAD_BLOCK_SIZE) == 0)
            return true;

        if (attempt == 2u) break;
        if (!open_multi(upload, address, remaining_blocks))
            return false;
    }
    return false;
}

bool sw_te_upload_begin_mode(sw_te_upload_t *upload,
                             const sw_te_upload_ops_t *ops,
                             uint32_t total_sectors,
                             sw_te_upload_target_mode_t target_mode)
{
    if (upload == NULL) return false;
    memset(upload, 0, sizeof(*upload));
    if (!ops_valid(ops) || total_sectors < 3u ||
        total_sectors > SW_TE_MAX_ALBUM_SECTORS ||
        (target_mode != SW_TE_UPLOAD_TARGET_STOCK_TE &&
         target_mode != SW_TE_UPLOAD_TARGET_REPLACE_SP1F_V3)) {
        upload->state = SW_TE_UPLOAD_FAILED;
        upload->error = SW_TE_UPLOAD_ERROR_ARGUMENT;
        return false;
    }

    upload->ops = *ops;
    upload->total_sectors = total_sectors;
    upload->target_mode = target_mode;
    upload->data_blocks = (total_sectors - 1u) * SW_TE_UPLOAD_BLOCKS_PER_SECTOR;
    if (!upload->ops.validate_target(upload->ops.context, total_sectors,
                                     target_mode))
        return fail(upload, SW_TE_UPLOAD_ERROR_STORAGE_MODE);
    upload->state = SW_TE_UPLOAD_ACTIVE;
    return true;
}

bool sw_te_upload_begin(sw_te_upload_t *upload,
                        const sw_te_upload_ops_t *ops,
                        uint32_t total_sectors)
{
    return sw_te_upload_begin_mode(upload, ops, total_sectors,
                                   SW_TE_UPLOAD_TARGET_STOCK_TE);
}

void sw_te_upload_set_progress_hook(sw_te_upload_t *upload,
                                    sw_te_upload_progress_fn hook,
                                    void *context)
{
    if (upload == NULL) return;
    upload->progress_hook = hook;
    upload->progress_context = context;
}

bool sw_te_upload_write_stream(sw_te_upload_t *upload, uint16_t count,
                               uint32_t expected_crc32,
                               sw_te_upload_read_fn read_block,
                               void *read_context)
{
    if (upload == NULL || upload->state != SW_TE_UPLOAD_ACTIVE ||
        read_block == NULL)
        return false;
    if (count == 0u || count > SW_TE_UPLOAD_MAX_BATCH ||
        count > upload->data_blocks - upload->blocks_written)
        return fail(upload, SW_TE_UPLOAD_ERROR_RANGE);

    const uint32_t first_address = SW_TE_UPLOAD_BLOCKS_PER_SECTOR +
                                  upload->blocks_written;
    const uint32_t remaining = upload->data_blocks - upload->blocks_written;
    if (!upload->multi_active &&
        !open_multi(upload, first_address, remaining))
        return fail(upload, SW_TE_UPLOAD_ERROR_SESSION);

    uint32_t crc = sw_transfer_crc32_begin();
    uint8_t block[SW_TE_UPLOAD_BLOCK_SIZE];
    for (uint16_t i = 0u; i < count; ++i) {
        if (!read_block(read_context, block))
            return fail(upload, SW_TE_UPLOAD_ERROR_READ);

        crc = sw_transfer_crc32_update(crc, block, SW_TE_UPLOAD_BLOCK_SIZE);
        const uint32_t address = SW_TE_UPLOAD_BLOCKS_PER_SECTOR +
                                 upload->blocks_written;
        const uint32_t after_this = upload->data_blocks -
                                    upload->blocks_written - 1u;
        if (!write_with_recovery(upload, address, remaining, block))
            return fail(upload, SW_TE_UPLOAD_ERROR_VERIFY);

        upload->blocks_written++;
        report_progress(upload);

        if (!upload->multi_active && after_this > 0u &&
            !open_multi(upload, address + 1u, after_this))
            return fail(upload, SW_TE_UPLOAD_ERROR_SESSION);
    }

    crc = sw_transfer_crc32_finish(crc);
    if (crc != expected_crc32)
        return fail(upload, SW_TE_UPLOAD_ERROR_CRC);
    return true;
}

bool sw_te_upload_commit(sw_te_upload_t *upload,
                         const uint8_t metadata[SW_TE_SECTOR_SIZE])
{
    if (upload == NULL || metadata == NULL ||
        upload->state != SW_TE_UPLOAD_ACTIVE)
        return false;
    if (upload->blocks_written != upload->data_blocks)
        return fail(upload, SW_TE_UPLOAD_ERROR_INCOMPLETE);
    if (read_u32_le(&metadata[13]) != upload->total_sectors)
        return fail(upload, SW_TE_UPLOAD_ERROR_METADATA);
    if (!close_multi(upload))
        return fail(upload, SW_TE_UPLOAD_ERROR_SESSION);
    if (!upload->ops.flush(upload->ops.context))
        return fail(upload, SW_TE_UPLOAD_ERROR_FLUSH);

    uint8_t last_block[SW_TE_UPLOAD_BLOCK_SIZE];
    const uint32_t end_marker_lba = SW_TE_UPLOAD_BLOCKS_PER_SECTOR +
                                    upload->data_blocks - 1u;
    if (!upload->ops.read_block(upload->ops.context, end_marker_lba, last_block))
        return fail(upload, SW_TE_UPLOAD_ERROR_READ);
    const uint8_t *end_magic = &last_block[SW_TE_UPLOAD_BLOCK_SIZE - SW_TE_MAGIC_SIZE];
    if (!sw_te_parse_album(metadata, end_magic, SW_TE_MAX_ALBUM_SECTORS, NULL))
        return fail(upload, SW_TE_UPLOAD_ERROR_METADATA);

    /* Publish the root metadata sector last. A reset before this point leaves
     * no valid stock album header for the runtime to mount. */
    if (!open_multi(upload, 0u, SW_TE_UPLOAD_BLOCKS_PER_SECTOR))
        return fail(upload, SW_TE_UPLOAD_ERROR_SESSION);
    for (uint8_t i = 0u; i < SW_TE_UPLOAD_BLOCKS_PER_SECTOR; ++i) {
        const uint8_t *expected = &metadata[(uint32_t)i * SW_TE_UPLOAD_BLOCK_SIZE];
        if (!write_with_recovery(upload, i, SW_TE_UPLOAD_BLOCKS_PER_SECTOR - i,
                                 expected))
            return fail(upload, SW_TE_UPLOAD_ERROR_VERIFY);
    }
    if (!close_multi(upload))
        return fail(upload, SW_TE_UPLOAD_ERROR_SESSION);
    if (!upload->ops.flush(upload->ops.context))
        return fail(upload, SW_TE_UPLOAD_ERROR_FLUSH);

    for (uint8_t i = 0u; i < SW_TE_UPLOAD_BLOCKS_PER_SECTOR; ++i) {
        uint8_t verify[SW_TE_UPLOAD_BLOCK_SIZE];
        if (!upload->ops.read_block(upload->ops.context, i, verify))
            return fail(upload, SW_TE_UPLOAD_ERROR_READ);
        if (memcmp(verify, &metadata[(uint32_t)i * SW_TE_UPLOAD_BLOCK_SIZE],
                   SW_TE_UPLOAD_BLOCK_SIZE) != 0)
            return fail(upload, SW_TE_UPLOAD_ERROR_VERIFY);
    }

    upload->state = SW_TE_UPLOAD_COMMITTED;
    upload->error = SW_TE_UPLOAD_ERROR_NONE;
    return true;
}

void sw_te_upload_abort(sw_te_upload_t *upload)
{
    if (upload == NULL) return;
    (void)close_multi(upload);
    upload->state = SW_TE_UPLOAD_IDLE;
    upload->error = SW_TE_UPLOAD_ERROR_NONE;
    upload->blocks_written = 0u;
    upload->data_blocks = 0u;
    upload->total_sectors = 0u;
}

sw_te_upload_state_t sw_te_upload_state(const sw_te_upload_t *upload)
{
    return upload != NULL ? upload->state : SW_TE_UPLOAD_FAILED;
}

sw_te_upload_error_t sw_te_upload_error(const sw_te_upload_t *upload)
{
    return upload != NULL ? upload->error : SW_TE_UPLOAD_ERROR_ARGUMENT;
}
