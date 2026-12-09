#include "stemware/sp01_board.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    /* Both known SP-1 firmware configurations share the same electrical
     * clocking: 64 BCLKs/frame, 48 kHz stereo, 32-bit slots. */
    assert(SW_SP01_AUDIO_SAMPLE_RATE == 48000u);
    assert(SW_SP01_AUDIO_CHANNELS == 2u);
    assert(SW_SP01_AUDIO_SLOT_BITS == 32u);
    assert(SW_SP01_AUDIO_CLOCKS_PER_FRAME == 64u);

    /* Wakes and Marisko choose different word/block formats. */
    assert(SW_SP01_WAKES_AUDIO_WORD_BITS == 16u);
    assert(SW_SP01_WAKES_AUDIO_BLOCK_FRAMES == 96u);
    assert((SW_SP01_WAKES_AUDIO_BLOCK_FRAMES * 1000u) /
           SW_SP01_AUDIO_SAMPLE_RATE == 2u);
    assert(SW_SP01_MARISKO_AUDIO_WORD_BITS == 24u);
    assert(SW_SP01_MARISKO_AUDIO_BLOCK_FRAMES == 128u);
    assert(SW_SP01_AUDIO_WORD_BITS == SW_SP01_MARISKO_AUDIO_WORD_BITS);
    assert(SW_SP01_AUDIO_FRAMES_PER_BLOCK == SW_SP01_MARISKO_AUDIO_BLOCK_FRAMES);

    assert(SW_SP01_PIN_I2S_DOUT == 41u);
    assert(SW_SP01_PIN_I2S_LRCLK == 11u);
    assert(SW_SP01_PIN_I2S_SCLK == 12u);
    assert(SW_SP01_PIN_I2S_OSC_EN == 13u);

    assert(SW_SP01_APP_FLASH_ORIGIN == 0x00020000u);
    assert(SW_SP01_BOOT_WATCHDOG_LIMIT_MS == 5000u);
    return 0;
}
