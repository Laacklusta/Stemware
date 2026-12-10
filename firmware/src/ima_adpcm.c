#include "stemware/ima_adpcm.h"

static const int16_t s_step_table[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28,
    31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
    1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
    11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767
};

static const int8_t s_index_table[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8
};

uint8_t sw_ima_adpcm_unpack_nibble(uint8_t packed, uint8_t sample_in_pair)
{
    if (sample_in_pair == 0u) return (uint8_t)(packed & 0x0Fu);
    if (sample_in_pair == 1u) return (uint8_t)(packed >> 4);
    return 0u;
}

int16_t sw_ima_adpcm_decode_nibble(uint8_t nibble,
                                  int16_t *predictor,
                                  int8_t *step_index)
{
    if (predictor == 0 || step_index == 0) return 0;

    int index = *step_index;
    if (index < 0) index = 0;
    if (index > 88) index = 88;

    nibble &= 0x0Fu;
    const int step = s_step_table[index];
    int diff = step >> 3;
    if ((nibble & 4u) != 0u) diff += step;
    if ((nibble & 2u) != 0u) diff += step >> 1;
    if ((nibble & 1u) != 0u) diff += step >> 2;
    if ((nibble & 8u) != 0u) diff = -diff;

    int value = (int)*predictor + diff;
    if (value > 32767) value = 32767;
    if (value < -32768) value = -32768;
    *predictor = (int16_t)value;

    index += s_index_table[nibble];
    if (index < 0) index = 0;
    if (index > 88) index = 88;
    *step_index = (int8_t)index;
    return *predictor;
}
