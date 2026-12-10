#include "stemware/transfer.h"

#include <stddef.h>
#include <string.h>

uint32_t sw_transfer_crc32_begin(void)
{
    return 0xFFFFFFFFu;
}

uint32_t sw_transfer_crc32_update(uint32_t crc, const uint8_t *data,
                                  uint32_t length)
{
    if (data == NULL && length != 0u) return crc;
    for (uint32_t i = 0u; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return crc;
}

uint32_t sw_transfer_crc32_finish(uint32_t crc)
{
    return crc ^ 0xFFFFFFFFu;
}

uint32_t sw_transfer_crc32(const uint8_t *data, uint32_t length)
{
    if (data == NULL && length != 0u) return 0u;
    return sw_transfer_crc32_finish(
        sw_transfer_crc32_update(sw_transfer_crc32_begin(), data, length));
}

bool sw_transfer_begin(sw_transfer_t *t, uint8_t *destination,
                       uint32_t capacity, uint32_t total_bytes)
{
    if (t == NULL || destination == NULL || capacity == 0u ||
        total_bytes == 0u || total_bytes > capacity) return false;
    t->destination = destination;
    t->capacity = capacity;
    t->total_bytes = total_bytes;
    t->received_bytes = 0u;
    t->next_sequence = 0u;
    t->state = SW_TRANSFER_RECEIVING;
    return true;
}

bool sw_transfer_chunk(sw_transfer_t *t, uint16_t sequence,
                       uint32_t offset, const uint8_t *data, uint32_t length,
                       uint32_t chunk_crc32)
{
    if (t == NULL || t->state != SW_TRANSFER_RECEIVING ||
        data == NULL || length == 0u || sequence != t->next_sequence ||
        offset != t->received_bytes || offset > t->total_bytes ||
        length > t->total_bytes - offset ||
        sw_transfer_crc32(data, length) != chunk_crc32) {
        if (t != NULL && t->state == SW_TRANSFER_RECEIVING)
            t->state = SW_TRANSFER_FAILED;
        return false;
    }

    memcpy(t->destination + offset, data, length);
    t->received_bytes += length;
    t->next_sequence = (uint16_t)(t->next_sequence + 1u);
    return true;
}

bool sw_transfer_finish(sw_transfer_t *t, uint32_t whole_crc32)
{
    if (t == NULL || t->state != SW_TRANSFER_RECEIVING ||
        t->received_bytes != t->total_bytes ||
        sw_transfer_crc32(t->destination, t->total_bytes) != whole_crc32) {
        if (t != NULL && t->state == SW_TRANSFER_RECEIVING)
            t->state = SW_TRANSFER_FAILED;
        return false;
    }
    t->state = SW_TRANSFER_COMPLETE;
    return true;
}

void sw_transfer_abort(sw_transfer_t *t)
{
    if (t == NULL) return;
    t->destination = NULL;
    t->capacity = 0u;
    t->total_bytes = 0u;
    t->received_bytes = 0u;
    t->next_sequence = 0u;
    t->state = SW_TRANSFER_IDLE;
}

sw_transfer_state_t sw_transfer_state(const sw_transfer_t *t)
{
    return t != NULL ? t->state : SW_TRANSFER_FAILED;
}
