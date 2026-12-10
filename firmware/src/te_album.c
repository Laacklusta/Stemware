#include "stemware/te_album.h"

#include <string.h>

#define SW_TE_BLOCK_ORDER_0 0u
#define SW_TE_BLOCK_ORDER_1 2u
#define SW_TE_BLOCK_ORDER_2 1u
#define SW_TE_BLOCK_ORDER_3 3u
#define SW_TE_CLOCK_MAX 49152u
#define SW_TE_CLOCK_INCR 512.0
#define SW_TE_OFFSET_CLOCK 2040u
#define SW_TE_OFFSET_TEMPO 2042u
#define SW_TE_OFFSET_LEDS 2044u
#define SW_TE_MAX_TEXT_BYTES 62u

static void put_u16_le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static uint32_t get_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void read_padded_text(char *destination, size_t capacity,
                             const uint8_t *source, size_t source_capacity)
{
    if (destination == NULL || capacity == 0u) return;
    size_t length = source_capacity;
    if (length >= capacity) length = capacity - 1u;
    memcpy(destination, source, length);
    destination[length] = '\0';
    while (length > 0u &&
           (destination[length - 1u] == 'X' || destination[length - 1u] == '\0')) {
        destination[--length] = '\0';
    }
}

static void put_u32_le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint8_t block_for_frame(uint32_t frame)
{
    static const uint8_t order[4] = {
        SW_TE_BLOCK_ORDER_0, SW_TE_BLOCK_ORDER_1,
        SW_TE_BLOCK_ORDER_2, SW_TE_BLOCK_ORDER_3
    };
    return order[frame & 3u];
}

static uint32_t magnitude_i32(int32_t value)
{
    return value < 0 ? (uint32_t)(-(int64_t)value) : (uint32_t)value;
}

uint32_t sw_te_song_sector_count(uint32_t frame_count)
{
    if (frame_count == 0u) return 0u;
    return frame_count / SW_TE_FRAMES_PER_SECTOR +
           ((frame_count % SW_TE_FRAMES_PER_SECTOR) != 0u ? 1u : 0u);
}

uint32_t sw_te_frame_offset_in_sector(uint32_t frame_in_sector)
{
    if (frame_in_sector >= SW_TE_FRAMES_PER_SECTOR) return UINT32_MAX;
    return SW_TE_BLOCK_SIZE * block_for_frame(frame_in_sector) +
           SW_TE_FRAME_SIZE * (frame_in_sector / 4u);
}

static int32_t decode_signed_24(uint32_t raw)
{
    raw &= 0x00FFFFFFu;
    if ((raw & 0x00800000u) != 0u)
        return (int32_t)(raw & 0x007FFFFFu) - 0x00800000;
    return (int32_t)raw;
}

bool sw_te_decode_frame(const uint8_t frame[SW_TE_FRAME_SIZE],
                        int32_t samples[SW_TE_CHANNEL_COUNT])
{
    if (frame == NULL || samples == NULL) return false;
    for (uint8_t stem = 0u; stem < SW_TE_STEM_COUNT; ++stem) {
        const uint8_t *p = &frame[(uint32_t)stem * 6u];
        const uint32_t left = ((uint32_t)p[1] << 16) |
                              ((uint32_t)p[0] << 8) | p[3];
        const uint32_t right = ((uint32_t)p[2] << 16) |
                               ((uint32_t)p[5] << 8) | p[4];
        samples[(uint32_t)stem * 2u] = decode_signed_24(left);
        samples[(uint32_t)stem * 2u + 1u] = decode_signed_24(right);
    }
    return true;
}

bool sw_te_decode_sector_frame(const uint8_t sector[SW_TE_SECTOR_SIZE],
                               uint32_t frame_in_sector,
                               int32_t samples[SW_TE_CHANNEL_COUNT])
{
    if (sector == NULL || frame_in_sector >= SW_TE_FRAMES_PER_SECTOR)
        return false;
    const uint32_t offset = sw_te_frame_offset_in_sector(frame_in_sector);
    return sw_te_decode_frame(&sector[offset], samples);
}

bool sw_te_parse_album(const uint8_t metadata[SW_TE_SECTOR_SIZE],
                       const uint8_t end_magic[SW_TE_MAGIC_SIZE],
                       uint32_t capacity_sectors, sw_te_album_t *album)
{
    if (metadata == NULL || end_magic == NULL || capacity_sectors == 0u)
        return false;
    if (memcmp(metadata, SW_TE_MAGIC, SW_TE_MAGIC_SIZE) != 0 ||
        memcmp(end_magic, SW_TE_MAGIC, SW_TE_MAGIC_SIZE) != 0)
        return false;

    const uint32_t total_sectors = get_u32_le(&metadata[13]);
    const uint8_t song_count = metadata[17];
    if (song_count == 0u || song_count > SW_TE_MAX_SONGS ||
        total_sectors < 3u || total_sectors > capacity_sectors ||
        total_sectors > SW_TE_MAX_ALBUM_SECTORS)
        return false;

    uint32_t expected_song_sector = 1u;
    for (uint8_t i = 0u; i < song_count; ++i) {
        const uint32_t entry_offset = SW_TE_METADATA_SONG_OFFSET +
                                      (uint32_t)i * SW_TE_METADATA_SONG_SIZE;
        if (entry_offset + SW_TE_METADATA_SONG_SIZE > SW_TE_SECTOR_SIZE)
            return false;
        const uint32_t song_offset = get_u32_le(&metadata[entry_offset]);
        const uint32_t song_length = get_u32_le(&metadata[entry_offset + 4u]);
        const uint32_t end_marker_sector = total_sectors - 1u;
        if (song_offset != expected_song_sector || song_length == 0u ||
            song_length > end_marker_sector - expected_song_sector)
            return false;
        expected_song_sector += song_length;
    }
    if (expected_song_sector != total_sectors - 1u)
        return false;

    if (album != NULL) {
        memset(album, 0, sizeof(*album));
        album->total_sectors = total_sectors;
        album->song_count = song_count;
        read_padded_text(album->title, sizeof(album->title), &metadata[18], 64u);
        for (uint8_t i = 0u; i < song_count; ++i) {
            const uint32_t entry_offset = SW_TE_METADATA_SONG_OFFSET +
                                          (uint32_t)i * SW_TE_METADATA_SONG_SIZE;
            sw_te_album_song_t *song = &album->songs[i];
            song->offset_sector = get_u32_le(&metadata[entry_offset]);
            song->length_sectors = get_u32_le(&metadata[entry_offset + 4u]);
            read_padded_text(song->artist, sizeof(song->artist),
                             &metadata[entry_offset + 8u], 64u);
            read_padded_text(song->title, sizeof(song->title),
                             &metadata[entry_offset + 72u], 64u);
        }
    }
    return true;
}

bool sw_te_encode_song(uint32_t frame_count, double bpm,
                       sw_te_sample_read_fn read_sample, void *read_context,
                       sw_te_sector_write_fn write_sector, void *write_context)
{
    if (frame_count == 0u || read_sample == NULL || write_sector == NULL)
        return false;

    const uint32_t sectors = sw_te_song_sector_count(frame_count);
    if (sectors == 0u || sectors > SW_TE_MAX_ALBUM_SECTORS - 2u) return false;

    if (!(bpm == bpm)) bpm = 80.0; /* NaN */
    if (bpm < 20.0) bpm = 20.0;
    if (bpm > 300.0) bpm = 300.0;

    const double samples_per_tick = (48000.0 * 60.0) / (24.0 * bpm);
    const uint16_t tempo = (uint16_t)(samples_per_tick + 0.5);

    uint32_t clock = 0u;
    double clock_acc = 0.0;
    uint32_t last_tick_sector = 0u;
    double next_tick_sample = 0.0;
    bool first_tick = true;

    uint8_t sector[SW_TE_SECTOR_SIZE];
    for (uint32_t s = 0u; s < sectors; ++s) {
        memset(sector, 0, sizeof(sector));
        const uint32_t sector_frame_start = s * SW_TE_FRAMES_PER_SECTOR;
        const uint32_t sector_frame_end = sector_frame_start + SW_TE_FRAMES_PER_SECTOR;
        uint32_t envelopes[SW_TE_STEM_COUNT] = {0u, 0u, 0u, 0u};

        for (uint32_t local_frame = 0u; local_frame < SW_TE_FRAMES_PER_SECTOR; ++local_frame) {
            const uint32_t global_frame = sector_frame_start + local_frame;
            if (global_frame >= frame_count) break;

            const uint32_t block_offset = SW_TE_BLOCK_SIZE * block_for_frame(local_frame);
            const uint32_t frame_offset = SW_TE_FRAME_SIZE * (local_frame / 4u);
            const uint32_t frame_base = block_offset + frame_offset;

            for (uint8_t stem = 0u; stem < SW_TE_STEM_COUNT; ++stem) {
                int32_t left = 0;
                int32_t right = 0;
                if (!read_sample(read_context, global_frame, (uint8_t)(stem * 2u), &left) ||
                    !read_sample(read_context, global_frame, (uint8_t)(stem * 2u + 1u), &right))
                    return false;

                /* The source encoder consumes signed 24-bit PCM. Reject
                 * out-of-range values rather than silently wrap them. */
                if (left < -8388608 || left > 8388607 ||
                    right < -8388608 || right > 8388607)
                    return false;

                const uint32_t left_mag = magnitude_i32(left);
                const uint32_t right_mag = magnitude_i32(right);
                if (left_mag > envelopes[stem]) envelopes[stem] = left_mag;
                if (right_mag > envelopes[stem]) envelopes[stem] = right_mag;

                const uint32_t dst = frame_base + (uint32_t)stem * 6u;
                /* Stock byte order: L_MID, L_MSB, R_MSB, L_LSB, R_LSB, R_MID. */
                sector[dst + 0u] = (uint8_t)((uint32_t)left >> 8);
                sector[dst + 1u] = (uint8_t)((uint32_t)left >> 16);
                sector[dst + 2u] = (uint8_t)((uint32_t)right >> 16);
                sector[dst + 3u] = (uint8_t)left;
                sector[dst + 4u] = (uint8_t)right;
                sector[dst + 5u] = (uint8_t)((uint32_t)right >> 8);
            }
        }

        for (uint8_t stem = 0u; stem < SW_TE_STEM_COUNT; ++stem) {
            sector[SW_TE_OFFSET_LEDS + stem] =
                (uint8_t)((255u * (uint64_t)envelopes[stem]) / 0x800000u);
        }

        bool clock_tick = false;
        while (next_tick_sample < (double)sector_frame_end) {
            clock_tick = true;
            if (first_tick) {
                clock = 1u;
                first_tick = false;
            } else {
                const uint32_t elapsed_samples = (s - last_tick_sector) * SW_TE_FRAMES_PER_SECTOR;
                clock_acc += SW_TE_CLOCK_INCR + samples_per_tick - (double)elapsed_samples;
                const uint32_t increment = (uint32_t)clock_acc; /* clock_acc remains non-negative */
                clock_acc -= (double)increment;
                clock = (clock + increment) % SW_TE_CLOCK_MAX;
            }
            last_tick_sector = s;
            next_tick_sample += samples_per_tick;
        }

        if (clock_tick) {
            put_u16_le(&sector[SW_TE_OFFSET_CLOCK], (uint16_t)clock);
            put_u16_le(&sector[SW_TE_OFFSET_TEMPO], tempo);
        } else {
            sector[SW_TE_OFFSET_CLOCK] = 0xFFu;
            sector[SW_TE_OFFSET_CLOCK + 1u] = 0xFFu;
            sector[SW_TE_OFFSET_TEMPO] = 0u;
            sector[SW_TE_OFFSET_TEMPO + 1u] = 0u;
        }

        if (!write_sector(write_context, s, sector)) return false;
    }
    return true;
}

static bool copy_text_field(uint8_t *destination, size_t capacity, const char *text,
                            size_t max_bytes, bool use_unknown)
{
    if (destination == NULL || capacity == 0u) return false;
    if (text == NULL || text[0] == '\0') {
        if (!use_unknown) return true;
        text = "unknown";
    }
    const size_t length = strlen(text);
    if (length > max_bytes || length + 1u > capacity) return false;
    memcpy(destination, text, length);
    destination[length] = 0u;
    return true;
}

bool sw_te_build_metadata(const char *album_title,
                          const sw_te_song_info_t *songs, uint8_t song_count,
                          uint8_t metadata[SW_TE_SECTOR_SIZE],
                          sw_te_song_extent_t *extents,
                          uint32_t *album_sector_count)
{
    if (metadata == NULL || extents == NULL || album_sector_count == NULL ||
        songs == NULL || song_count == 0u || song_count > SW_TE_MAX_SONGS)
        return false;

    memset(metadata, 0x58, SW_TE_SECTOR_SIZE);
    memcpy(metadata, SW_TE_MAGIC, SW_TE_MAGIC_SIZE);

    uint32_t next_song_sector = 1u; /* sector zero is the metadata sector */
    for (uint8_t i = 0u; i < song_count; ++i) {
        const uint32_t song_sectors = sw_te_song_sector_count(songs[i].frame_count);
        if (song_sectors == 0u || song_sectors >= SW_TE_MAX_ALBUM_SECTORS ||
            next_song_sector > SW_TE_MAX_ALBUM_SECTORS - song_sectors - 1u)
            return false;
        extents[i].offset_sector = next_song_sector;
        extents[i].length_sectors = song_sectors;
        next_song_sector += song_sectors;
    }

    /* Include metadata sector and final marker sector. */
    const uint32_t total_sectors = next_song_sector + 1u;
    if (total_sectors > SW_TE_MAX_ALBUM_SECTORS) return false;
    put_u32_le(&metadata[13], total_sectors);
    metadata[17] = song_count;

    const char *safe_album_title = (album_title == NULL || album_title[0] == '\0') ?
                                  "untitled" : album_title;
    if (!copy_text_field(&metadata[18], 64u, safe_album_title, SW_TE_MAX_TEXT_BYTES, false))
        return false;

    for (uint8_t i = 0u; i < song_count; ++i) {
        uint8_t *entry = &metadata[SW_TE_METADATA_SONG_OFFSET +
                                   (uint32_t)i * SW_TE_METADATA_SONG_SIZE];
        put_u32_le(&entry[0], extents[i].offset_sector);
        put_u32_le(&entry[4], extents[i].length_sectors);
        const char *safe_song_title = (songs[i].title == NULL || songs[i].title[0] == '\0') ?
                                      "untitled" : songs[i].title;
        if (!copy_text_field(&entry[8], 63u, songs[i].artist,
                             SW_TE_MAX_TEXT_BYTES, true) ||
            !copy_text_field(&entry[72], 64u, safe_song_title,
                             SW_TE_MAX_TEXT_BYTES, false))
            return false;
    }

    *album_sector_count = total_sectors;
    return true;
}

void sw_te_build_end_sector(uint8_t sector[SW_TE_SECTOR_SIZE])
{
    if (sector == NULL) return;
    memset(sector, 0, SW_TE_SECTOR_SIZE);
    memcpy(&sector[SW_TE_SECTOR_SIZE - SW_TE_MAGIC_SIZE],
           SW_TE_MAGIC, SW_TE_MAGIC_SIZE);
}
