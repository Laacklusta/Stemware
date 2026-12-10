#include "stemware/ima_adpcm.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    /* SP1F channel bytes are low-nibble-first, then high-nibble. */
    assert(sw_ima_adpcm_unpack_nibble(0xA5u, 0u) == 5u);
    assert(sw_ima_adpcm_unpack_nibble(0xA5u, 1u) == 10u);
    assert(sw_ima_adpcm_unpack_nibble(0xA5u, 2u) == 0u);

    int16_t predictor = 0;
    int8_t index = 0;

    /* Standard IMA-ADPCM step 7: nibble 7 advances by 11 and index by 8. */
    assert(sw_ima_adpcm_decode_nibble(0x17u, &predictor, &index) == 11);
    assert(predictor == 11 && index == 8);

    /* State carries between samples; index 8 has step size 16. */
    assert(sw_ima_adpcm_decode_nibble(0x00u, &predictor, &index) == 13);
    assert(predictor == 13 && index == 7);

    /* Repeated negative full-scale deltas saturate rather than wrap. */
    predictor = -32760;
    index = 88;
    assert(sw_ima_adpcm_decode_nibble(0x0Fu, &predictor, &index) == -32768);
    assert(predictor == -32768 && index == 88);

    /* Positive full-scale deltas also saturate. */
    predictor = 32760;
    index = 88;
    assert(sw_ima_adpcm_decode_nibble(0x07u, &predictor, &index) == 32767);
    assert(predictor == 32767 && index == 88);

    /* Corrupt persisted state cannot index outside the step table. */
    predictor = 0;
    index = -8;
    assert(sw_ima_adpcm_decode_nibble(0x00u, &predictor, &index) == 0);
    assert(index == 0);
    predictor = 0;
    index = 127;
    assert(sw_ima_adpcm_decode_nibble(0x00u, &predictor, &index) == 4095);
    assert(predictor == 4095 && index == 87);

    /* Null state pointers fail closed without dereferencing. */
    assert(sw_ima_adpcm_decode_nibble(0u, 0, &index) == 0);
    assert(sw_ima_adpcm_decode_nibble(0u, &predictor, 0) == 0);
    /* Golden two-block vector emitted by Laacklusta/rome's Rust SP1F encoder:
     * 128 samples at +10000 followed by 128 at -10000. Predictor/index state
     * carries from block 1 into block 2. Only channel 0's 64-byte slice is
     * included here; the other seven channels are independent. */
    static const uint8_t rome_block_1[64] = {
        0x77,0x77,0x77,0x77,0x85,0x00,0x08,0x88,
        0x80,0x00,0x08,0x88,0x00,0x88,0x80,0x00,
        0x08,0x88,0x00,0x88,0x00,0x88,0x00,0x88,
        0x00,0x88,0x00,0x88,0x00,0x88,0x00,0x88,
        0x80,0x80,0x80,0x00,0x08,0x08,0x08,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    };
    static const uint8_t rome_block_2[64] = {
        0xFF,0xFF,0xFF,0xFF,0xCF,0x08,0x08,0x08,
        0x08,0x08,0x80,0x80,0x08,0x08,0x80,0x08,
        0x80,0x80,0x08,0x08,0x80,0x80,0x08,0x08,
        0x80,0x80,0x08,0x80,0x08,0x08,0x80,0x08,
        0x80,0x08,0x80,0x08,0x08,0x08,0x08,0x80,
        0x80,0x80,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    };
    int16_t rome_predictor = 0;
    int8_t rome_index = 0;
    int16_t sample = 0;
    for (uint8_t i = 0; i < 128u; ++i) {
        const uint8_t nibble = sw_ima_adpcm_unpack_nibble(
            rome_block_1[i / 2u], (uint8_t)(i & 1u));
        sample = sw_ima_adpcm_decode_nibble(nibble, &rome_predictor, &rome_index);
        if (i == 0u) assert(sample == 11);
        if (i == 1u) assert(sample == 41);
        if (i == 2u) assert(sample == 104);
    }
    assert(sample == 10000);
    for (uint8_t i = 0; i < 128u; ++i) {
        const uint8_t nibble = sw_ima_adpcm_unpack_nibble(
            rome_block_2[i / 2u], (uint8_t)(i & 1u));
        sample = sw_ima_adpcm_decode_nibble(nibble, &rome_predictor, &rome_index);
        if (i == 0u) assert(sample == 9989);
        if (i == 1u) assert(sample == 9959);
        if (i == 7u) assert(sample == 4569);
    }
    assert(sample == -10000);

    return 0;
}
