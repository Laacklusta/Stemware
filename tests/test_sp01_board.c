#include "stemware/sp01_board.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    /* Cross-checked against Worldwave/Wakes at the pinned board-support
     * revision: 16-bit stereo I2S, 48 kHz, 96-frame default blocks. */
    assert(SW_SP01_AUDIO_SAMPLE_RATE == 48000u);
    assert(SW_SP01_AUDIO_BITS_PER_SAMPLE == 16u);
    assert(SW_SP01_AUDIO_CHANNELS == 2u);
    assert(SW_SP01_AUDIO_FRAMES_PER_BLOCK == 96u);
    assert((SW_SP01_AUDIO_FRAMES_PER_BLOCK * 1000u) /
           SW_SP01_AUDIO_SAMPLE_RATE == 2u);

    assert(SW_SP01_PIN_I2S_DOUT == 41u);
    assert(SW_SP01_PIN_I2S_LRCLK == 11u);
    assert(SW_SP01_PIN_I2S_SCLK == 12u);
    assert(SW_SP01_PIN_I2S_OSC_EN == 13u);

    assert(SW_SP01_APP_FLASH_ORIGIN == 0x00020000u);
    assert(SW_SP01_BOOT_WATCHDOG_LIMIT_MS == 5000u);
    return 0;
}
