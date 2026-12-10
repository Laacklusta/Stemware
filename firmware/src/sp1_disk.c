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

uint32_t sw_sp1_disk_v3_level_blocks(uint32_t audio_blocks)
{
    if (audio_blocks == 0u) return 0u;
    /* Disk allocation stores the complete level array. The audio runtime
     * may cache only its first 24 KiB, but that RAM limit must never shrink
     * the on-disk extent or allow the next song to overlap level blocks. */
    const uint64_t bytes =
        (((uint64_t)audio_blocks + SW_SP1_DISK_LEVEL_DECIM - 1u) /
         SW_SP1_DISK_LEVEL_DECIM) * SW_SP1_DISK_LEVEL_STEMS;
    return (uint32_t)((bytes + 511u) / 512u);
}

bool sw_sp1_disk_v3_extent_valid(uint32_t block_start, uint32_t audio_blocks,
                                 uint32_t next_free_block, uint32_t capacity_blocks)
{
    if (audio_blocks == 0u ||
        next_free_block < SW_SP1_DISK_DATA_START ||
        next_free_block > capacity_blocks ||
        block_start < SW_SP1_DISK_DATA_START ||
        block_start > next_free_block)
        return false;

    const uint64_t level_blocks = sw_sp1_disk_v3_level_blocks(audio_blocks);
    const uint64_t allocation_end = (uint64_t)block_start +
                                   (uint64_t)audio_blocks + level_blocks;
    return allocation_end <= next_free_block &&
           allocation_end <= capacity_blocks;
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
    uint8_t *catalog = d->catalog_scratch;
    if (!d->io.read_block(d->io.context, catalog_block(index), catalog))
        return false;
    memcpy(song, catalog + catalog_offset(index), sizeof(*song));
    return true;
}

static bool write_song_unlocked(sw_sp1_disk_t *d, uint16_t index,
                                const sw_sp1_disk_song_t *song)
{
    if (index >= SW_SP1_DISK_MAX_SONGS || song == NULL) return false;
    uint8_t *catalog = d->catalog_scratch;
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
    memset(d, 0, sizeof(*d));
    d->io = *io;
    return true;
}

bool sw_sp1_disk_read_header(sw_sp1_disk_t *d, sw_sp1_disk_header_t *h)
{
    if (d == NULL || h == NULL) return false;
    lock_disk(d);
    const bool ok = read_header_unlocked(d, h) &&
                    h->next_free_block <= d->io.capacity_blocks(d->io.context);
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
    sw_sp1_disk_header_t *header = &d->header_scratch[0];
    bool ok = read_header_unlocked(d, header) &&
              read_song_unlocked(d, index, song);
    if (ok && song->name[0] != 0u) {
        const uint32_t capacity = d->io.capacity_blocks(d->io.context);
        /* Validate audio plus its v3 baked-level tail before any consumer reads. */
        ok = sw_sp1_disk_v3_extent_valid(song->block_start, song->block_count,
                                         header->next_free_block, capacity);
    }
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
        audio_blocks == 0u ||
        level_blocks != sw_sp1_disk_v3_level_blocks(audio_blocks) ||
        level_blocks > UINT32_MAX - audio_blocks)
        return false;

    const uint32_t total = audio_blocks + level_blocks;
    lock_disk(d);
    sw_sp1_disk_header_t *header = &d->header_scratch[0];
    bool ok = !d->pending && read_header_unlocked(d, header);
    const uint32_t capacity = d->io.capacity_blocks(d->io.context);
    if (!ok || header->next_free_block > capacity ||
        total > capacity - header->next_free_block) {
        unlock_disk(d);
        return false;
    }

    uint16_t chosen = UINT16_MAX;
    for (uint16_t i = 0u; i < header->song_count; ++i) {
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

    const bool appended = chosen == UINT16_MAX;
    if (ok && appended && header->song_count < SW_SP1_DISK_MAX_SONGS)
        chosen = header->song_count;
    if (!ok || chosen == UINT16_MAX) {
        unlock_disk(d);
        return false;
    }

    /* Reserve only in RAM. Publishing a catalog entry here would leave a
     * visible, incomplete song if power is lost during the data transfer. */
    memset(&d->pending_song, 0, sizeof(d->pending_song));
    memcpy(d->pending_song.name, name, sizeof(d->pending_song.name));
    d->pending_song.name[23] = '\0';
    d->pending_song.block_start = header->next_free_block;
    d->pending_song.block_count = audio_blocks;
    d->pending = true;
    d->pending_appended = appended;
    d->pending_index = chosen;
    d->pending_start = header->next_free_block;
    d->pending_total_blocks = total;

    *song_index = chosen;
    *start_block = header->next_free_block;
    unlock_disk(d);
    return true;
}

static bool disk_commit_song(void *context, uint16_t index, uint32_t start,
                             uint32_t audio_blocks, uint32_t total_blocks)
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    if (d == NULL || !d->pending || index != d->pending_index ||
        start != d->pending_start || audio_blocks != d->pending_song.block_count ||
        total_blocks != d->pending_total_blocks || total_blocks < audio_blocks ||
        start > UINT32_MAX - total_blocks)
        return false;

    lock_disk(d);
    sw_sp1_disk_header_t *old_header = &d->header_scratch[0];
    sw_sp1_disk_header_t *new_header = &d->header_scratch[1];
    bool ok = read_header_unlocked(d, old_header);
    const uint32_t capacity = d->io.capacity_blocks(d->io.context);
    if (!ok || old_header->next_free_block != start ||
        start > capacity || total_blocks > capacity - start) {
        unlock_disk(d);
        return false;
    }

    if (d->pending_appended) {
        if (index != old_header->song_count ||
            old_header->song_count >= SW_SP1_DISK_MAX_SONGS)
            ok = false;
    } else {
        sw_sp1_disk_song_t existing;
        if (index >= old_header->song_count ||
            !read_song_unlocked(d, index, &existing) ||
            existing.name[0] != 0)
            ok = false;
    }

    /* Data must be durable before allocator/catalog metadata can expose it. */
    if (ok) ok = d->io.flush(d->io.context);

    *new_header = *old_header;
    bool header_write_attempted = false;
    bool catalog_write_attempted = false;
    if (ok) {
        new_header->next_free_block = start + total_blocks;
        if (d->pending_appended) new_header->song_count++;
        header_write_attempted = true;
        ok = write_header_unlocked(d, new_header);
    }
    if (ok) {
        ok = d->io.flush(d->io.context);
    }

    /* Advance and flush the allocator BEFORE publishing the song. A reset
     * between these writes can leak space, but can never expose partial audio
     * or let a later upload overwrite a catalog-visible song. */
    if (ok) {
        catalog_write_attempted = true;
        ok = write_song_unlocked(d, index, &d->pending_song);
    }
    if (ok) ok = d->io.flush(d->io.context);

    if (!ok) {
        /* Never erase a pre-existing catalog entry when validation or a read
         * failed. Cleanup is needed only if this commit actually attempted to
         * publish its reserved slot. */
        bool safe_to_rollback = true;
        if (catalog_write_attempted) {
            sw_sp1_disk_song_t empty;
            memset(&empty, 0, sizeof(empty));
            safe_to_rollback = write_song_unlocked(d, index, &empty) &&
                               d->io.flush(d->io.context);
        }
        /* A failed/ambiguous header write is rolled back only after any
         * possibly published catalog entry has first been cleared. */
        if (safe_to_rollback && header_write_attempted) {
            (void)write_header_unlocked(d, old_header);
            (void)d->io.flush(d->io.context);
        }
        d->pending = false;
        unlock_disk(d);
        return false;
    }

    d->pending = false;
    unlock_disk(d);
    return true;
}

static void disk_abort_song(void *context, uint16_t index)
{
    sw_sp1_disk_t *d = (sw_sp1_disk_t *)context;
    if (d == NULL) return;
    lock_disk(d);
    if (d->pending && d->pending_index == index) {
        /* Nothing was published on disk before commit. */
        d->pending = false;
        memset(&d->pending_song, 0, sizeof(d->pending_song));
    }
    unlock_disk(d);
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
