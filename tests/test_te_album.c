#include "stemware/te_album.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    int32_t samples[341][8];
    uint8_t sectors[2][SW_TE_SECTOR_SIZE];
    uint32_t written;
} fixture_t;

static bool read_sample(void *context, uint32_t frame, uint8_t channel, int32_t *sample)
{
    fixture_t *f = (fixture_t *)context;
    if (f == NULL || sample == NULL || frame >= 341u || channel >= 8u) return false;
    *sample = f->samples[frame][channel];
    return true;
}

static bool write_sector(void *context, uint32_t sector_index,
                         const uint8_t sector[SW_TE_SECTOR_SIZE])
{
    fixture_t *f = (fixture_t *)context;
    if (f == NULL || sector == NULL || sector_index >= 2u) return false;
    memcpy(f->sectors[sector_index], sector, SW_TE_SECTOR_SIZE);
    f->written++;
    return true;
}

static uint32_t get_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int main(void)
{
    fixture_t f = {0};
    f.samples[0][0] = 0x123456;
    f.samples[0][1] = 0x654321;
    f.samples[0][2] = -0x123456;
    f.samples[0][3] = -0x234567;
    f.samples[1][0] = 0x112233;
    f.samples[2][0] = 0x223344;
    f.samples[3][0] = 0x334455;
    f.samples[4][0] = 0x7FFFFF;
    f.samples[4][1] = -0x800000;

    assert(sw_te_song_sector_count(0u) == 0u);
    assert(sw_te_song_sector_count(1u) == 1u);
    assert(sw_te_song_sector_count(340u) == 1u);
    assert(sw_te_song_sector_count(341u) == 2u);
    assert(sw_te_song_sector_count(UINT32_MAX) > SW_TE_MAX_ALBUM_SECTORS);
    assert(!sw_te_encode_song(UINT32_MAX, 80.0, read_sample, &f, write_sector, &f));
    assert(sw_te_frame_offset_in_sector(0u) == 0u);
    assert(sw_te_frame_offset_in_sector(1u) == 2u * SW_TE_BLOCK_SIZE);
    assert(sw_te_frame_offset_in_sector(2u) == SW_TE_BLOCK_SIZE);
    assert(sw_te_frame_offset_in_sector(3u) == 3u * SW_TE_BLOCK_SIZE);
    assert(sw_te_frame_offset_in_sector(4u) == SW_TE_FRAME_SIZE);
    assert(sw_te_frame_offset_in_sector(340u) == UINT32_MAX);

    assert(sw_te_encode_song(341u, 80.0, read_sample, &f, write_sector, &f));
    assert(f.written == 2u);

    /* Frame zero: custom signed-24-bit byte packing in block zero. */
    const uint8_t expected_stem0[6] = {0x34u,0x12u,0x65u,0x56u,0x21u,0x43u};
    assert(memcmp(&f.sectors[0][0], expected_stem0, sizeof(expected_stem0)) == 0);
    /* Stem one starts six bytes later. */
    assert(f.sectors[0][6] == 0xCBu);
    /* Frame four returns to block zero, next 24-byte frame slot. */
    assert(f.sectors[0][24] == 0xFFu);
    assert(f.sectors[0][25] == 0x7Fu);
    int32_t decoded[SW_TE_CHANNEL_COUNT] = {0};
    assert(sw_te_decode_sector_frame(f.sectors[0], 0u, decoded));
    for (uint8_t channel = 0u; channel < SW_TE_CHANNEL_COUNT; ++channel)
        assert(decoded[channel] == f.samples[0][channel]);
    assert(!sw_te_decode_sector_frame(f.sectors[0], 340u, decoded));
    /* Frames 1, 2 and 3 are physically in blocks 2, 1 and 3. */
    assert(f.sectors[0][2u * SW_TE_BLOCK_SIZE] == 0x22u);
    assert(f.sectors[0][SW_TE_BLOCK_SIZE] == 0x33u);
    assert(f.sectors[0][3u * SW_TE_BLOCK_SIZE] == 0x44u);

    /* First sector has first MIDI clock tick and 80 BPM tempo (1500 samples/tick). */
    assert(f.sectors[0][2040] == 1u && f.sectors[0][2041] == 0u);
    assert(f.sectors[0][2042] == 0xDCu && f.sectors[0][2043] == 0x05u);
    /* Second sector has no clock tick yet. */
    assert(f.sectors[1][2040] == 0xFFu && f.sectors[1][2041] == 0xFFu);
    assert(f.sectors[1][2042] == 0u && f.sectors[1][2043] == 0u);
    /* Envelope peak for stem zero is normalized into the LED side data. */
    assert(f.sectors[0][2044] == 255u);

    sw_te_song_info_t songs[2] = {
        {.title="First", .artist="Artist", .frame_count=341u, .bpm=80.0},
        {.title="Second", .artist="", .frame_count=340u, .bpm=120.0}
    };
    uint8_t metadata[SW_TE_SECTOR_SIZE];
    sw_te_song_extent_t extents[2];
    uint32_t album_sectors = 0u;
    assert(sw_te_build_metadata("Test Album", songs, 2u, metadata, extents, &album_sectors));
    assert(memcmp(metadata, "ALBUM_PRESENT", 13u) == 0);
    assert(get_u32_le(&metadata[13]) == 5u); /* metadata + 3 song sectors + end */
    assert(metadata[17] == 2u);
    assert(strcmp((const char *)&metadata[18], "Test Album") == 0);
    assert(extents[0].offset_sector == 1u && extents[0].length_sectors == 2u);
    assert(extents[1].offset_sector == 3u && extents[1].length_sectors == 1u);
    assert(get_u32_le(&metadata[82]) == 1u);
    assert(get_u32_le(&metadata[86]) == 2u);
    assert(strcmp((const char *)&metadata[90], "Artist") == 0);
    assert(strcmp((const char *)&metadata[154], "First") == 0);
    assert(strcmp((const char *)&metadata[82 + 136 + 72], "Second") == 0);
    assert(album_sectors == 5u);

    uint8_t end_sector[SW_TE_SECTOR_SIZE];
    sw_te_build_end_sector(end_sector);
    assert(memcmp(&end_sector[SW_TE_SECTOR_SIZE - 13u], "ALBUM_PRESENT", 13u) == 0);
    assert(end_sector[0] == 0u);
    sw_te_album_t parsed;
    assert(sw_te_parse_album(metadata, &end_sector[SW_TE_SECTOR_SIZE - SW_TE_MAGIC_SIZE], SW_TE_MAX_ALBUM_SECTORS, &parsed));
    assert(parsed.total_sectors == 5u && parsed.song_count == 2u);
    assert(strcmp(parsed.title, "Test Album") == 0);
    assert(parsed.songs[0].offset_sector == 1u && parsed.songs[0].length_sectors == 2u);
    assert(strcmp(parsed.songs[1].title, "Second") == 0);
    assert(!sw_te_parse_album(metadata, end_sector, 4u, &parsed));
    uint8_t corrupt_metadata[SW_TE_SECTOR_SIZE];
    memcpy(corrupt_metadata, metadata, sizeof(corrupt_metadata));
    corrupt_metadata[82] = 2u; /* break contiguous song extent ordering */
    assert(!sw_te_parse_album(corrupt_metadata, &end_sector[SW_TE_SECTOR_SIZE - SW_TE_MAGIC_SIZE],
                              SW_TE_MAX_ALBUM_SECTORS, &parsed));
    uint8_t corrupt_end[SW_TE_SECTOR_SIZE];
    memcpy(corrupt_end, end_sector, sizeof(corrupt_end));
    corrupt_end[SW_TE_SECTOR_SIZE - 1u] = 0u;
    assert(!sw_te_parse_album(metadata, &corrupt_end[SW_TE_SECTOR_SIZE - SW_TE_MAGIC_SIZE],
                              SW_TE_MAX_ALBUM_SECTORS, &parsed));

    /* Reject invalid channel samples, empty metadata and oversized titles. */
    f.samples[0][0] = 0x800000;
    assert(!sw_te_encode_song(1u, 80.0, read_sample, &f, write_sector, &f));
    assert(!sw_te_build_metadata("x", songs, 0u, metadata, extents, &album_sectors));
    sw_te_song_info_t too_many[SW_TE_MAX_SONGS + 1u] = {0};
    for (uint8_t i = 0u; i < SW_TE_MAX_SONGS + 1u; ++i) {
        too_many[i].title = "Track";
        too_many[i].frame_count = 1u;
    }
    sw_te_song_extent_t too_many_extents[SW_TE_MAX_SONGS + 1u];
    assert(!sw_te_build_metadata("x", too_many, SW_TE_MAX_SONGS + 1u,
                                 metadata, too_many_extents, &album_sectors));
    char too_long[64];
    memset(too_long, 'A', sizeof(too_long) - 1u);
    too_long[sizeof(too_long) - 1u] = '\0';
    assert(!sw_te_build_metadata(too_long, songs, 2u, metadata, extents, &album_sectors));
    return 0;
}
