#ifndef STEMWARE_TRANSFER_H
#define STEMWARE_TRANSFER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SW_TRANSFER_IDLE = 0,
    SW_TRANSFER_RECEIVING,
    SW_TRANSFER_COMPLETE,
    SW_TRANSFER_FAILED
} sw_transfer_state_t;

/* Protocol-independent staging layer. The caller owns the destination buffer;
 * this module never writes to eMMC or firmware flash. */
typedef struct {
    uint8_t *destination;
    uint32_t capacity;
    uint32_t total_bytes;
    uint32_t received_bytes;
    uint16_t next_sequence;
    sw_transfer_state_t state;
} sw_transfer_t;

uint32_t sw_transfer_crc32_begin(void);\nuint32_t sw_transfer_crc32_update(uint32_t crc, const uint8_t *data, uint32_t length);\nuint32_t sw_transfer_crc32_finish(uint32_t crc);\nuint32_t sw_transfer_crc32(const uint8_t *data, uint32_t length);
bool sw_transfer_begin(sw_transfer_t *transfer, uint8_t *destination,
                       uint32_t capacity, uint32_t total_bytes);
bool sw_transfer_chunk(sw_transfer_t *transfer, uint16_t sequence,
                       uint32_t offset, const uint8_t *data, uint32_t length,
                       uint32_t chunk_crc32);
bool sw_transfer_finish(sw_transfer_t *transfer, uint32_t whole_crc32);
void sw_transfer_abort(sw_transfer_t *transfer);
sw_transfer_state_t sw_transfer_state(const sw_transfer_t *transfer);

#ifdef __cplusplus
}
#endif
#endif
