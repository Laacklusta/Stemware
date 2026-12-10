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

    /* Adafruit's published pinout, cross-checked against Marisko and Wakes. */
    assert(SW_SP01_PIN_FADER1 == 5u && SW_SP01_PIN_FADER2 == 30u);
    assert(SW_SP01_PIN_FADER3 == 4u && SW_SP01_PIN_FADER4 == 31u);
    assert(SW_SP01_PIN_LADDER1 == 2u && SW_SP01_PIN_LADDER2 == 3u);
    assert(SW_SP01_PIN_LADDER_POWER == 42u);
    assert(SW_SP01_PIN_FUNCTION_BUTTON == 27u);
    assert(SW_SP01_PIN_I2C_SDA == 39u && SW_SP01_PIN_I2C_SCL == 43u);
    assert(SW_SP01_PIN_TAS2505_RESET == 9u);
    assert(SW_SP01_PIN_CS42L42_RESET == 15u);
    assert(SW_SP01_PIN_EMMC_CLK == 6u && SW_SP01_PIN_EMMC_DAT0 == 7u);
    assert(SW_SP01_PIN_EMMC_CMD == 8u && SW_SP01_PIN_EMMC_RESET == 40u);
    assert(SW_SP01_PIN_EMMC_VCCQ == 14u);
    assert(SW_SP01_PIN_BLUETOOTH_RESET == 10u);
    assert(SW_SP01_PIN_LED_TRACK1 == 29u && SW_SP01_PIN_LED_TRACK2 == 26u);
    assert(SW_SP01_PIN_LED_TRACK3 == 47u && SW_SP01_PIN_LED_TRACK4 == 46u);
    assert(SW_SP01_PIN_LED_PLAY1 == 45u && SW_SP01_PIN_LED_PLAY2 == 0u);
    assert(SW_SP01_PIN_LED_PLAY3 == 44u && SW_SP01_PIN_LED_PLAY4 == 1u);

    assert(SW_SP01_APP_FLASH_ORIGIN == 0x00020000u);
    assert(SW_SP01_BOOT_WATCHDOG_LIMIT_MS == 5000u);
    return 0;
}
