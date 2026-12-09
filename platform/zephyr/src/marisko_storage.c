#include "stemware/marisko_storage.h"

#include "disk.h"
#include "emmc.h"

#include <string.h>

static bool storage_begin_song(void *context,
                               const uint8_t name[SW_MARISKO_NAME_SIZE],
                               uint32_t audio_blocks,
                               uint32_t level_blocks,
                               uint16_t *song_index,
                               uint32_t *start_block)
{
    sw_marisko_storage_t *s = context;
    if (s == NULL || !s->ready || s->pending || name == NULL ||
        song_index == NULL || start_block == NULL || audio_blocks == 0u ||
        level_blocks > UINT32_MAX - audio_blocks) return false;

    disk_header_t hdr;
    if (!disk_read_header(&hdr)) return false;

    const uint32_t total = audio_blocks + level_blocks;
    const uint32_t start = hdr.next_free_block;
    const uint32_t capacity = emmc_capacity_blocks();
    if (start < DISK_DATA_START_BLOCK || start > capacity ||
        total > capacity - start) return false;

    disk_song_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    memcpy(entry.name, name, SW_MARISKO_NAME_SIZE);
    entry.name[SW_MARISKO_NAME_SIZE - 1u] = '\0';
    entry.block_start = start;
    entry.block_count = audio_blocks;

    const uint16_t index = disk_add_song(&hdr, &entry);
    if (index == UINT16_MAX) return false;
    if (!disk_write_header(&hdr)) {
        (void)disk_remove_song(index);
        return false;
    }

    s->pending = true;
    s->pending_start = start;
    s->pending_total = total;
    *song_index = index;
    *start_block = start;
    return true;
}

static bool storage_write_single(void *context, uint32_t block,
                                 const uint8_t data[SW_MARISKO_BLOCK_SIZE])
{
    sw_marisko_storage_t *s = context;
    return s != NULL && s->ready && data != NULL &&
           emmc_write_block(block, data);
}

static bool storage_multi_begin(void *context, uint32_t first, uint32_t count)
{
    sw_marisko_storage_t *s = context;
    return s != NULL && s->ready && emmc_write_multi_begin(first, count);
}

static bool storage_multi_write(void *context,
                                const uint8_t data[SW_MARISKO_BLOCK_SIZE])
{
    sw_marisko_storage_t *s = context;
    return s != NULL && s->ready && data != NULL &&
           emmc_write_multi_block(data);
}

static bool storage_multi_end(void *context)
{
    sw_marisko_storage_t *s = context;
    return s != NULL && s->ready && emmc_write_multi_end();
}

static bool storage_read_block(void *context, uint32_t block,
                               uint8_t data[SW_MARISKO_BLOCK_SIZE])
{
    sw_marisko_storage_t *s = context;
    return s != NULL && s->ready && data != NULL &&
           emmc_read_block(block, data);
}

static bool storage_commit_song(void *context, uint16_t index,
                                uint32_t start, uint32_t audio_blocks,
                                uint32_t total_blocks)
{
    sw_marisko_storage_t *s = context;
    if (s == NULL || !s->ready || !s->pending ||
        start != s->pending_start || total_blocks != s->pending_total ||
        audio_blocks == 0u || audio_blocks > total_blocks) return false;

    /* Data must be durable before publishing the catalog entry. CMD25 end
     * already flushes in Marisko; this also covers the CMD24-only path. */
    if (!emmc_cache_flush()) return false;

    disk_song_entry_t old_entry;
    if (!disk_read_song(index, &old_entry) ||
        old_entry.block_start != start) return false;

    disk_header_t old_header;
    if (!disk_read_header(&old_header)) return false;

    disk_song_entry_t entry = old_entry;
    entry.block_count = audio_blocks;
    if (!disk_write_song(index, &entry)) return false;

    disk_header_t new_header;
    if (!disk_read_header(&new_header)) return false;
    if (new_header.next_free_block != start) return false;
    new_header.next_free_block = start + total_blocks;
    if (!disk_write_header(&new_header)) {
        (void)disk_write_song(index, &old_entry);
        return false;
    }

    if (!emmc_cache_flush()) {
        /* Best-effort rollback. An interrupted power loss between metadata
         * writes is not atomic on the legacy on-disk format; don't claim it is. */
        (void)disk_write_song(index, &old_entry);
        (void)disk_write_block; /* intentionally no generic raw metadata path */
        old_header.next_free_block = start;
        (void)disk_write_header(&old_header);
        (void)emmc_cache_flush();
        return false;
    }

    s->pending = false;
    s->pending_start = 0u;
    s->pending_total = 0u;
    return true;
}

static void storage_abort_song(void *context, uint16_t index)
{
    sw_marisko_storage_t *s = context;
    if (s == NULL || !s->ready) return;
    (void)disk_remove_song(index);
    if (s->pending) {
        disk_header_t hdr;
        if (disk_read_header(&hdr) &&
            hdr.next_free_block == s->pending_start + s->pending_total) {
            hdr.next_free_block = s->pending_start;
            (void)disk_write_header(&hdr);
            (void)emmc_cache_flush();
        }
    }
    s->pending = false;
    s->pending_start = 0u;
    s->pending_total = 0u;
}

bool sw_marisko_storage_init(sw_marisko_storage_t *s)
{
    if (s == NULL) return false;
    memset(s, 0, sizeof(*s));

    /* This runs Marisko's eMMC initialization, but it never formats the disk.
     * An absent, unformatted, or unsupported disk is left untouched. */
    if (!emmc_init()) return false;

    disk_header_t hdr;
    if (!disk_read_header(&hdr) ||
        hdr.next_free_block < DISK_DATA_START_BLOCK ||
        hdr.next_free_block > emmc_capacity_blocks()) {
        emmc_power_down();
        return false;
    }

    s->ready = true;
    return true;
}

void sw_marisko_storage_deinit(sw_marisko_storage_t *s)
{
    if (s == NULL) return;
    if (s->ready && emmc_write_multi_active())
        (void)emmc_write_multi_end();
    if (s->ready) emmc_power_down();
    memset(s, 0, sizeof(*s));
}

bool sw_marisko_storage_get_ops(sw_marisko_storage_t *s,
                                sw_marisko_upload_ops_t *ops)
{
    if (s == NULL || ops == NULL || !s->ready) return false;
    *ops = (sw_marisko_upload_ops_t) {
        .context = s,
        .begin_song = storage_begin_song,
        .write_single = storage_write_single,
        .multi_begin = storage_multi_begin,
        .multi_write = storage_multi_write,
        .multi_end = storage_multi_end,
        .read_block = storage_read_block,
        .commit_song = storage_commit_song,
        .abort_song = storage_abort_song
    };
    return true;
}

uint32_t sw_marisko_storage_capacity_blocks(void)
{
    return emmc_capacity_blocks();
}
