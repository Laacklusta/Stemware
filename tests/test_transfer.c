#include "stemware/transfer.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>

int main(void)
{
    const uint8_t first[] = {1u,2u,3u};
    const uint8_t second[] = {4u,5u,6u};
    const uint8_t expected[] = {1u,2u,3u,4u,5u,6u};
    uint8_t buffer[8] = {0};
    sw_transfer_t t = {0};

    assert(sw_transfer_crc32((const uint8_t *)"123456789", 9u) == 0xCBF43926u);
    uint32_t incremental_crc = sw_transfer_crc32_begin();
    incremental_crc = sw_transfer_crc32_update(incremental_crc, first, sizeof(first));
    incremental_crc = sw_transfer_crc32_update(incremental_crc, second, sizeof(second));
    assert(sw_transfer_crc32_finish(incremental_crc) ==
           sw_transfer_crc32(expected, sizeof(expected)));
    assert(sw_transfer_begin(&t, buffer, sizeof(buffer), sizeof(expected)));
    assert(!sw_transfer_chunk(&t, 1u, 0u, first, sizeof(first),
                              sw_transfer_crc32(first, sizeof(first))));
    assert(sw_transfer_state(&t) == SW_TRANSFER_FAILED);

    assert(sw_transfer_begin(&t, buffer, sizeof(buffer), sizeof(expected)));
    assert(!sw_transfer_chunk(&t, 0u, 0u, first, sizeof(first), 0u));
    assert(sw_transfer_state(&t) == SW_TRANSFER_FAILED);

    assert(sw_transfer_begin(&t, buffer, sizeof(buffer), sizeof(expected)));
    assert(sw_transfer_chunk(&t, 0u, 0u, first, sizeof(first),
                             sw_transfer_crc32(first, sizeof(first))));
    assert(!sw_transfer_finish(&t, sw_transfer_crc32(expected, sizeof(expected))));
    assert(sw_transfer_state(&t) == SW_TRANSFER_FAILED);

    assert(sw_transfer_begin(&t, buffer, sizeof(buffer), sizeof(expected)));
    assert(sw_transfer_chunk(&t, 0u, 0u, first, sizeof(first),
                             sw_transfer_crc32(first, sizeof(first))));
    assert(sw_transfer_chunk(&t, 1u, 3u, second, sizeof(second),
                             sw_transfer_crc32(second, sizeof(second))));
    assert(memcmp(buffer, expected, sizeof(expected)) == 0);
    assert(sw_transfer_finish(&t, sw_transfer_crc32(expected, sizeof(expected))));
    assert(sw_transfer_state(&t) == SW_TRANSFER_COMPLETE);
    assert(!sw_transfer_chunk(&t, 2u, 6u, first, 1u, sw_transfer_crc32(first, 1u)));
    sw_transfer_abort(&t);
    assert(sw_transfer_state(&t) == SW_TRANSFER_IDLE);
    return 0;
}
