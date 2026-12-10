#include "stemware/te_upload.h"
#include "stemware/transfer.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

#define FAKE_BLOCKS 160u

typedef struct {
    uint8_t blocks[FAKE_BLOCKS][SW_TE_UPLOAD_BLOCK_SIZE];
    bool active;
    bool stock_te_mode;
    uint32_t next_block;
    uint32_t session_blocks;
    uint32_t writes;
    uint32_t flushes;
    uint32_t fail_block;
    bool fail_once;
    bool persist_before_nak;
} fake_emmc_t;

typedef struct {
    const uint8_t *bytes;
    uint32_t offset;
    uint32_t total;
} memory_reader_t;

static bool fake_validate_target(void *context, uint32_t total_sectors,
                                  sw_te_upload_target_mode_t target_mode)
{
    fake_emmc_t *fake = (fake_emmc_t *)context;
    return fake != NULL && fake->stock_te_mode && target_mode == SW_TE_UPLOAD_TARGET_STOCK_TE && total_sectors >= 3u &&
           (total_sectors - 1u) * SW_TE_UPLOAD_BLOCKS_PER_SECTOR <= FAKE_BLOCKS - SW_TE_UPLOAD_BLOCKS_PER_SECTOR;
}

static bool fake_multi_begin(void *context, uint32_t first, uint32_t count)
{
    fake_emmc_t *fake = (fake_emmc_t *)context;
    if (fake == NULL || fake->active || count == 0u ||
        first >= FAKE_BLOCKS || count > FAKE_BLOCKS - first)
        return false;
    fake->active = true;
    fake->next_block = first;
    fake->session_blocks = count;
    return true;
}

static bool fake_multi_write(void *context, const uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE])
{
    fake_emmc_t *fake = (fake_emmc_t *)context;
    if (fake == NULL || data == NULL || !fake->active ||
        fake->next_block >= FAKE_BLOCKS || fake->session_blocks == 0u)
        return false;

    const uint32_t address = fake->next_block;
    if (fake->fail_once && address == fake->fail_block) {
        fake->fail_once = false;
        if (fake->persist_before_nak)
            memcpy(fake->blocks[address], data, SW_TE_UPLOAD_BLOCK_SIZE);
        return false;
    }

    memcpy(fake->blocks[address], data, SW_TE_UPLOAD_BLOCK_SIZE);
    fake->next_block++;
    fake->session_blocks--;
    fake->writes++;
    return true;
}

static bool fake_multi_end(void *context)
{
    fake_emmc_t *fake = (fake_emmc_t *)context;
    if (fake == NULL || !fake->active) return false;
    fake->active = false;
    return true;
}

static bool fake_read(void *context, uint32_t address,
                      uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE])
{
    fake_emmc_t *fake = (fake_emmc_t *)context;
    if (fake == NULL || data == NULL || address >= FAKE_BLOCKS) return false;
    memcpy(data, fake->blocks[address], SW_TE_UPLOAD_BLOCK_SIZE);
    return true;
}

static bool fake_flush(void *context)
{
    fake_emmc_t *fake = (fake_emmc_t *)context;
    if (fake == NULL || fake->active) return false;
    fake->flushes++;
    return true;
}

static bool read_memory(void *context, uint8_t block[SW_TE_UPLOAD_BLOCK_SIZE])
{
    memory_reader_t *reader = (memory_reader_t *)context;
    if (reader == NULL || reader->bytes == NULL ||
        reader->offset > reader->total ||
        SW_TE_UPLOAD_BLOCK_SIZE > reader->total - reader->offset)
        return false;
    memcpy(block, reader->bytes + reader->offset, SW_TE_UPLOAD_BLOCK_SIZE);
    reader->offset += SW_TE_UPLOAD_BLOCK_SIZE;
    return true;
}

static sw_te_upload_ops_t make_ops(fake_emmc_t *fake)
{
    sw_te_upload_ops_t ops = {
        .context = fake,
        .validate_target = fake_validate_target,
        .multi_begin = fake_multi_begin,
        .multi_write = fake_multi_write,
        .multi_end = fake_multi_end,
        .read_block = fake_read,
        .flush = fake_flush
    };
    return ops;
}

static void make_fixture(uint8_t metadata[SW_TE_SECTOR_SIZE],
                         uint8_t data[32u * SW_TE_UPLOAD_BLOCK_SIZE])
{
    sw_te_song_info_t song = {
        .title = "Test Song",
        .artist = "Stemware",
        .frame_count = 1u,
        .bpm = 80.0
    };
    sw_te_song_extent_t extent;
    uint32_t sectors = 0u;
    assert(sw_te_build_metadata("TE Upload Test", &song, 1u,
                                 metadata, &extent, &sectors));
    assert(sectors == 3u);
    assert(extent.offset_sector == 1u && extent.length_sectors == 1u);

    memset(data, 0, 32u * SW_TE_UPLOAD_BLOCK_SIZE);
    for (uint32_t i = 0u; i < SW_TE_SECTOR_SIZE; ++i)
        data[i] = (uint8_t)((i * 17u + 3u) & 0xFFu);
    uint8_t end_sector[SW_TE_SECTOR_SIZE];
    sw_te_build_end_sector(end_sector);
    memcpy(data + SW_TE_SECTOR_SIZE, end_sector, SW_TE_SECTOR_SIZE);
}


static void test_six_sector_batch(void)
{
    uint8_t metadata[SW_TE_SECTOR_SIZE];
    uint8_t data[7u * SW_TE_SECTOR_SIZE];
    sw_te_song_info_t song = {
        .title = "Large Batch",
        .artist = "Stemware",
        .frame_count = 6u * SW_TE_FRAMES_PER_SECTOR,
        .bpm = 120.0
    };
    sw_te_song_extent_t extent;
    uint32_t sectors = 0u;
    assert(sw_te_build_metadata("Large Batch Test", &song, 1u,
                                metadata, &extent, &sectors));
    assert(sectors == 8u && extent.length_sectors == 6u);

    for (uint32_t i = 0u; i < 6u * SW_TE_SECTOR_SIZE; ++i)
        data[i] = (uint8_t)((i * 29u + 7u) & 0xFFu);
    uint8_t end_sector[SW_TE_SECTOR_SIZE];
    sw_te_build_end_sector(end_sector);
    memcpy(data + 6u * SW_TE_SECTOR_SIZE, end_sector, SW_TE_SECTOR_SIZE);

    fake_emmc_t fake = {0};
    fake.stock_te_mode = true;
    sw_te_upload_ops_t ops = make_ops(&fake);
    sw_te_upload_t upload;
    assert(sw_te_upload_begin(&upload, &ops, sectors));
    memory_reader_t reader = {.bytes=data,.offset=0u,.total=sizeof(data)};

    /* 96 blocks = six complete 8192-byte TE sectors. */
    assert(sw_te_upload_write_stream(&upload, SW_TE_UPLOAD_MAX_BATCH,
        sw_transfer_crc32(data, SW_TE_UPLOAD_MAX_BATCH * SW_TE_UPLOAD_BLOCK_SIZE),
        read_memory, &reader));
    assert(upload.blocks_written == 96u);
    assert(fake.blocks[0][0] == 0u);

    assert(sw_te_upload_write_stream(&upload, 16u,
        sw_transfer_crc32(data + 96u * SW_TE_UPLOAD_BLOCK_SIZE,
                          16u * SW_TE_UPLOAD_BLOCK_SIZE),
        read_memory, &reader));
    assert(upload.blocks_written == 112u);
    assert(sw_te_upload_commit(&upload, metadata));
    assert(sw_te_upload_state(&upload) == SW_TE_UPLOAD_COMMITTED);
    assert(memcmp(fake.blocks[16], data, SW_TE_UPLOAD_BLOCK_SIZE) == 0);
    assert(memcmp(fake.blocks[127],
                  data + 111u * SW_TE_UPLOAD_BLOCK_SIZE,
                  SW_TE_UPLOAD_BLOCK_SIZE) == 0);
    assert(memcmp(fake.blocks[0], metadata, SW_TE_UPLOAD_BLOCK_SIZE) == 0);
}

int main(void)
{
    uint8_t metadata[SW_TE_SECTOR_SIZE];
    uint8_t data[32u * SW_TE_UPLOAD_BLOCK_SIZE];
    make_fixture(metadata, data);

    test_six_sector_batch();

    /* Normal two-batch upload: data/end marker first, root metadata last. */
    fake_emmc_t fake = {0};
    fake.stock_te_mode = true;
    sw_te_upload_ops_t ops = make_ops(&fake);
    sw_te_upload_t upload;
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    assert(upload.data_blocks == 32u);
    memory_reader_t reader = {.bytes=data,.offset=0u,.total=sizeof(data)};
    assert(sw_te_upload_write_stream(&upload, 16u,
        sw_transfer_crc32(data, 16u * SW_TE_UPLOAD_BLOCK_SIZE),
        read_memory, &reader));
    assert(upload.blocks_written == 16u);
    assert(fake.blocks[0][0] == 0u); /* no metadata publication yet */
    assert(sw_te_upload_write_stream(&upload, 16u,
        sw_transfer_crc32(data + 16u * SW_TE_UPLOAD_BLOCK_SIZE,
                          16u * SW_TE_UPLOAD_BLOCK_SIZE),
        read_memory, &reader));
    assert(upload.blocks_written == 32u);
    assert(fake.blocks[0][0] == 0u);
    assert(sw_te_upload_commit(&upload, metadata));
    assert(sw_te_upload_state(&upload) == SW_TE_UPLOAD_COMMITTED);
    assert(fake.flushes == 2u);
    assert(!fake.active);
    assert(memcmp(fake.blocks[0], metadata, SW_TE_UPLOAD_BLOCK_SIZE) == 0);
    assert(memcmp(fake.blocks[15], metadata + 15u * SW_TE_UPLOAD_BLOCK_SIZE,
                  SW_TE_UPLOAD_BLOCK_SIZE) == 0);
    assert(memcmp(fake.blocks[32], data + SW_TE_SECTOR_SIZE,
                  SW_TE_UPLOAD_BLOCK_SIZE) == 0);

    /* A persisted write rejected by the card is accepted after exact-address readback. */
    fake_emmc_t false_negative = {0};
    false_negative.stock_te_mode = true;
    false_negative.fail_once = true;
    false_negative.persist_before_nak = true;
    false_negative.fail_block = 20u;
    ops = make_ops(&false_negative);
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    reader = (memory_reader_t){.bytes=data,.offset=0u,.total=sizeof(data)};
    assert(sw_te_upload_write_stream(&upload, 32u,
        sw_transfer_crc32(data, sizeof(data)), read_memory, &reader));
    assert(upload.blocks_written == 32u);
    assert(sw_te_upload_commit(&upload, metadata));

    /* A genuine rejected block is retried in a fresh CMD25 session at that address. */
    fake_emmc_t retry = {0};
    retry.stock_te_mode = true;
    retry.fail_once = true;
    retry.persist_before_nak = false;
    retry.fail_block = 21u;
    ops = make_ops(&retry);
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    reader = (memory_reader_t){.bytes=data,.offset=0u,.total=sizeof(data)};
    assert(sw_te_upload_write_stream(&upload, 32u,
        sw_transfer_crc32(data, sizeof(data)), read_memory, &reader));
    assert(retry.blocks[21][0] == data[5u * SW_TE_UPLOAD_BLOCK_SIZE]);
    assert(sw_te_upload_commit(&upload, metadata));

    /* CRC mismatch aborts before the metadata root is published. */
    fake_emmc_t bad_crc = {0};
    bad_crc.stock_te_mode = true;
    ops = make_ops(&bad_crc);
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    reader = (memory_reader_t){.bytes=data,.offset=0u,.total=sizeof(data)};
    assert(!sw_te_upload_write_stream(&upload, 16u, 0x12345678u,
                                      read_memory, &reader));
    assert(sw_te_upload_state(&upload) == SW_TE_UPLOAD_FAILED);
    assert(bad_crc.blocks[0][0] == 0u);

    /* Incomplete and malformed albums never publish metadata. */
    fake_emmc_t incomplete = {0};
    incomplete.stock_te_mode = true;
    ops = make_ops(&incomplete);
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    assert(!sw_te_upload_commit(&upload, metadata));
    assert(incomplete.blocks[0][0] == 0u);

    fake_emmc_t invalid_meta = {0};
    invalid_meta.stock_te_mode = true;
    ops = make_ops(&invalid_meta);
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    reader = (memory_reader_t){.bytes=data,.offset=0u,.total=sizeof(data)};
    assert(sw_te_upload_write_stream(&upload, 32u,
        sw_transfer_crc32(data, sizeof(data)), read_memory, &reader));
    uint8_t malformed[SW_TE_SECTOR_SIZE];
    memcpy(malformed, metadata, sizeof(malformed));
    malformed[0] = 0u;
    assert(!sw_te_upload_commit(&upload, malformed));
    assert(sw_te_upload_state(&upload) == SW_TE_UPLOAD_FAILED);
    assert(invalid_meta.blocks[0][0] == 0u);

    fake_emmc_t mismatched_size = {0};
    mismatched_size.stock_te_mode = true;
    ops = make_ops(&mismatched_size);
    assert(sw_te_upload_begin(&upload, &ops, 3u));
    reader = (memory_reader_t){.bytes=data,.offset=0u,.total=sizeof(data)};
    assert(sw_te_upload_write_stream(&upload, 32u,
        sw_transfer_crc32(data, sizeof(data)), read_memory, &reader));
    uint8_t wrong_size_metadata[SW_TE_SECTOR_SIZE];
    memcpy(wrong_size_metadata, metadata, sizeof(wrong_size_metadata));
    wrong_size_metadata[13] = 4u; /* metadata claims four sectors; only three were transferred */
    assert(!sw_te_upload_commit(&upload, wrong_size_metadata));
    assert(sw_te_upload_error(&upload) == SW_TE_UPLOAD_ERROR_METADATA);
    assert(mismatched_size.blocks[0][0] == 0u);

    fake_emmc_t wrong_mode = {0};
    ops = make_ops(&wrong_mode);
    assert(!sw_te_upload_begin(&upload, &ops, 3u));
    assert(sw_te_upload_error(&upload) == SW_TE_UPLOAD_ERROR_STORAGE_MODE);
    assert(wrong_mode.writes == 0u && wrong_mode.flushes == 0u);

    assert(!sw_te_upload_begin(&upload, &ops, 2u));
    assert(sw_te_upload_error(&upload) == SW_TE_UPLOAD_ERROR_ARGUMENT);
    return 0;
}
