#include "stemware/sp1_disk.h"

#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(sw_sp1_disk_song_t) == 32u, "SP1 song entry must be 32 bytes");
_Static_assert(sizeof(sw_sp1_disk_header_t) == 512u, "SP1 disk header must be 512 bytes");

static void lock_disk(sw_sp1_disk_t *d)
{
    if (d->io.lock != NULL) d->io.lock(d->io.context);
}
static void unlock_disk(sw_sp1_disk_t *d)
{
    if (d->io.unlock != NULL) d->io.unlock(d->io.context);
}

static bool read_header_unlocked(sw_sp1_disk_t *d, sw_sp1_disk_header_t *h)
{
    if (!d->io.read_block(d->io.context, SW_SP1_DISK_HEADER_BLOCK, (uint8_t *)h))
        return false;
    return h->magic == SW_SP1_DISK_MAGIC && h->version == SW_SP1_DISK_VERSION &&
           h->song_count <= SW_SP1_DISK_MAX_SONGS &&
           h->next_free_block >= SW_SP1_DISK_DATA_START;
}

static bool write_header_unlocked(sw_sp1_disk_t *d, const sw_sp1_disk_header_t *h)
{
    return d->io.write_block(d->io.context, SW_SP1_DISK_HEADER_BLOCK,
                             (const uint8_t *)h);
}

static uint32_t catalog_block(uint16_t index)
{
    return SW_SP1_DISK_CATALOG_START + (uint32_t)index / SW_SP1_DISK_SONGS_PER_BLOCK;
}
static uint32_t catalog_offset(uint16_t index)
{
    return ((uint32_t)index % SW_SP1_DISK_SONGS_PER_BLOCK) * 32u;
}

static bool read_song_unlocked(sw_sp1_disk_t *d, uint16_t index,
                               sw_sp1_disk_song_t *song)
{
    if (index >= SW_SP1_DISK_MAX_SONGS || song == NULL) return false;
    uint8_t catalog[512];
    if (!d->io.read_block(d->io.context, catalog_block(index), catalog))
        return false;
    memcpy(song, catalog + catalog_offset(index), sizeof(*song));
    return true;
}

static bool write_song_unlocked(sw_sp1_disk_t *d, uint16_t index,
                                const sw_sp1_disk_song_t *song)
{
    if (index >= SW_SP1_DISK_MAX_SONGS || song == NULL) return false;
    uint8_t catalog[512];
    const uint32_t block = catalog_block(index);
    if (!d->io.read_block(d->io.context, block, catalog)) return false;
    memcpy(catalog + catalog_offset(index), song, sizeof(*song));
    return d->io.write_block(d->io.context, block, catalog);
}

bool sw_sp1_disk_init(sw_sp1_disk_t *d, const sw_sp1_block_io_t *io)
{
    if (d == NULL || io == NULL || io->read_block == NULL ||
        io->write_block == NULL || io->multi_begin == NULL ||
        io->multi_write == NULL || io->multi_end == NULL ||
        io->flush == NULL || io->capacity_blocks == NULL)
        return false;
    d->io = *io;
    return true;
}

bool sw_sp1_disk_read_header(sw_sp1_disk_t *d, sw_sp1_disk_header_t *h)
{
    if (d == NULL || h == NULL) return false;
    lock_disk(d);
    const bool ok = read_header_unlocked(d, h);
    unlock_disk(d);
    return ok;
}

bool sw_sp1_disk_read_raw_header(sw_sp1_disk_t *d, uint8_t data[512])
{
    if (d == NULL || data == NULL) return false;
    lock_disk(d);
    const bool ok = d->io.read_block(d->io.context, SW_SP1_DISK_HEADER_BLOCK, data);
    unlock_disk(d);
    return ok;
}

bool sw_sp1_disk_read_catalog_block(sw_sp1_disk_t *d, uint8_t index,
                                    uint8_t data[512])
{
    if (d == NULL || data == NULL || index >= SW_SP1_DISK_CATALOG_BLOCKS)
        return false;
    lock_disk(d);
    const bool ok = d->io.read_block(d->io.context,
                                     SW_SP1_DISK_CATALOG_START + index, data);
    unlock_disk(d);
    return ok;
}

static bool disk_read_info_callback(void *context, uint8_t data[512])
{
    return sw_sp1_disk_read_raw_header((sw_sp1_disk_t *)context, data);
}

static bool disk_read_catalog_callback(void *context, uint8_t index,
                                       uint8_t data[512])
{
    return sw_sp1_disk_read_catalog_block((sw_sp1_disk_t *)context, index, data);
}

bool sw_sp1_disk_read_song(sw_sp1_disk_t *d, uint16_t index,
                           sw_sp1_disk_song_t *song)
{
    if (d == NULL || song == NULL || index >= SW_SP1_DISK_MAX_SONGS)
        return false;
    lock_disk(d);
    const bool ok = read_song_unlocked(d, index, song);
    unlock_disk(d);
    return ok;
}

bool sw_sp1_disk_remove_song(sw_sp1_disk_t *d, uint16_t index)
{
    if (d == NULL || index >= SW_SP1_DISK_MAX_SONGS) return false;
    sw_sp1_disk_song_t empty;
    memset(&empty, 0, sizeof(empty));
    lock_disk(d);
    const bool ok = write_song_unlocked(d, index, &empty);
    unlock_disk(d);
    return ok;
}

static bool disk_begin_song(void *context, const uint8_t name[24],
                            uint32_t audio_blocks, uint32_t level_blocks,
                            uint16_t *song_index, uint32_t *start_block)
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    if (d == NULL || name == NULL || song_index == NULL || start_block == NULL ||
        audio_blocks == 0u || level_blocks > UINT32_MAX - audio_blocks)
        return false;

    const uint32_t total = audio_blocks + level_blocks;
    lock_disk(d);
    sw_sp1_disk_header_t header;
    bool ok = read_header_unlocked(d, &header);
    const uint32_t capacity = d->io.capacity_blocks(d->io.context);
    if (!ok || header.next_free_block > capacity ||
        total > capacity - header.next_free_block) {
        unlock_disk(d);
        return false;
    }

    sw_sp1_disk_song_t entry;
    memset(&entry, 0, sizeof(entry));
    memcpy(entry.name, name, sizeof(entry.name));
    entry.name[23] = '\0';
    entry.block_start = header.next_free_block;
    entry.block_count = audio_blocks;

    uint16_t chosen = UINT16_MAX;
    for (uint16_t i = 0u; i < header.song_count; ++i) {
        sw_sp1_disk_song_t current;
        if (!read_song_unlocked(d, i, &current)) {
            ok = false;
            break;
        }
        if (current.name[0] == 0) {
            chosen = i;
            break;
        }
    }

    bool appended = false;
    if (ok && chosen == UINT16_MAX && header.song_count < SW_SP1_DISK_MAX_SONGS) {
        chosen = header.song_count;
        header.song_count++;
        appended = true;
    }
    if (ok && chosen == UINT16_MAX) ok = false;
    if (ok) ok = write_song_unlocked(d, chosen, &entry);
    if (ok && appended) ok = write_header_unlocked(d, &header);
    if (!ok && chosen != UINT16_MAX) {
        sw_sp1_disk_song_t empty;
        memset(&empty, 0, sizeof(empty));
        (void)write_song_unlocked(d, chosen, &empty);
    }
    if (ok) {
        *song_index = chosen;
        *start_block = entry.block_start;
    }
    unlock_disk(d);
    return ok;
}

static bool disk_commit_song(void *context, uint16_t index, uint32_t start,
                             uint32_t audio_blocks, uint32_t total_blocks)
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    if (d == NULL || index >= SW_SP1_DISK_MAX_SONGS ||
        audio_blocks == 0u || total_blocks < audio_blocks ||
        start > UINT32_MAX - total_blocks)
        return false;

    /* Flush the audio extent before making its catalog entry durable. */
    if (!d->io.flush(d->io.context)) return false;

    lock_disk(d);
    sw_sp1_disk_song_t song;
    sw_sp1_disk_header_t header;
    bool ok = read_song_unlocked(d, index, &song);
    if (ok && (song.block_start != start || song.block_count != audio_blocks))
        ok = false;
    if (ok) ok = read_header_unlocked(d, &header);
    if (ok && header.next_free_block != start) ok = false;

    /* Keep the pre-commit allocator value for best-effort rollback if the
     * metadata flush fails. The catalog entry was already provisional. */
    sw_sp1_disk_header_t old_header = {0};
    if (ok) old_header = header;
    if (ok) {
        header.next_free_block = start + total_blocks;
        ok = write_header_unlocked(d, &header);
    }
    unlock_disk(d);
    if (!ok) return false;

    /* The first flush above made the audio durable. This second flush makes
     * the allocator advance durable; otherwise a reboot could reuse blocks
     * whose catalog entry was already published. */
    if (d->io.flush(d->io.context)) return true;

    lock_disk(d);
    sw_sp1_disk_header_t current;
    if (read_header_unlocked(d, &current) &&
        current.next_free_block == start + total_blocks) {
        (void)write_header_unlocked(d, &old_header);
    }
    unlock_disk(d);
    (void)d->io.flush(d->io.context);
    return false;
}

static void disk_abort_song(void *context, uint16_t index)
{
    (void)sw_sp1_disk_remove_song((sw_sp1_disk_t *)context, index);
}

static bool disk_write_single(void *context, uint32_t block, const uint8_t data[512])
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    return d->io.write_block(d->io.context, block, data);
}
static bool disk_multi_begin(void *context, uint32_t block, uint32_t count)
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    return d->io.multi_begin(d->io.context, block, count);
}
static bool disk_multi_write(void *context, const uint8_t data[512])
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    return d->io.multi_write(d->io.context, data);
}
static bool disk_multi_end(void *context)
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    return d->io.multi_end(d->io.context);
}
static bool disk_read_block(void *context, uint32_t block, uint8_t data[512])
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    return d->io.read_block(d->io.context, block, data);
}

sw_marisko_upload_ops_t sw_sp1_disk_upload_ops(sw_sp1_disk_t *d)
{
    return (sw_marisko_upload_ops_t) {
        .context = d,
        .begin_song = disk_begin_song,
        .write_single = disk_write_single,
        .multi_begin = disk_multi_begin,
        .multi_write = disk_multi_write,
        .multi_end = disk_multi_end,
        .read_block = disk_read_block,
        .commit_song = disk_commit_song,
        .abort_song = disk_abort_song,
        .read_disk_info = disk_read_info_callback,
        .read_catalog_block = disk_read_catalog_callback
    };
}
