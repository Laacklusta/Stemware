#ifndef STEMWARE_SP01_BOARD_H
#define STEMWARE_SP01_BOARD_H

#include <stdint.h>

/* Public SP-1 board facts cross-checked against the pinned Wakes board DTS,
 * sp1_board.h and sp1_audio.c. Unverified controls, LEDs, UART and eMMC pins
 * remain deliberately out of this contract. */

#define SW_SP01_MCU_FLASH_BYTES       (1024u * 1024u)
#define SW_SP01_MCU_RAM_BYTES         (256u * 1024u)
#define SW_SP01_CPU_HZ                64000000u

/* Application region documented by the SP-1 bootloader Wiki. */
#define SW_SP01_APP_FLASH_ORIGIN      0x00020000u
#define SW_SP01_APP_MAX_BYTES         0x000DEFFFu

/* I2S: nRF52840 is a slave; the 3.072 MHz oscillator drives SCK and
 * CS42L42 masters LRCK. Wakes confirms these board pins and direction. */
#define SW_SP01_PIN_I2S_DOUT          41u /* P1.09: port*32 + pin */
#define SW_SP01_PIN_I2S_LRCLK         11u /* P0.11 */
#define SW_SP01_PIN_I2S_SCLK          12u /* P0.12 */
#define SW_SP01_PIN_I2S_OSC_EN        13u /* P0.13 */

#define SW_SP01_AUDIO_SAMPLE_RATE      48000u
#define SW_SP01_AUDIO_CHANNELS         2u
/* Both known SP-1 firmware paths use 64 BCLKs/frame: 2 x 32-bit slots.
 * Their configured sample widths and DMA block sizes differ. */
#define SW_SP01_AUDIO_SLOT_BITS         32u
#define SW_SP01_AUDIO_CLOCKS_PER_FRAME  64u

/* Marisko is the target upload/playback reference for Stemware. The nRF I2S
 * driver uses 24-bit sample width, right-aligned in 32-bit memory words. */
#define SW_SP01_AUDIO_WORD_BITS         24u
#define SW_SP01_AUDIO_BITS_PER_SAMPLE   SW_SP01_AUDIO_WORD_BITS
#define SW_SP01_AUDIO_FRAMES_PER_BLOCK  128u
#define SW_SP01_MARISKO_AUDIO_WORD_BITS 24u
#define SW_SP01_MARISKO_AUDIO_BLOCK_FRAMES 128u

/* Wakes is retained as an alternate board/audio reference, not the selected
 * Stemware audio format. */
#define SW_SP01_WAKES_AUDIO_WORD_BITS   16u
#define SW_SP01_WAKES_AUDIO_BLOCK_FRAMES 96u

/* Controls and analog inputs, cross-checked against Adafruit's SP-1 pinout
 * and the Wakes/Marisko board definitions. Pin values use port*32 + pin. */
#define SW_SP01_PIN_FADER1             5u  /* P0.05 */
#define SW_SP01_PIN_FADER2            30u  /* P0.30 */
#define SW_SP01_PIN_FADER3             4u  /* P0.04 */
#define SW_SP01_PIN_FADER4            31u  /* P0.31 */
#define SW_SP01_PIN_LADDER1            2u  /* P0.02 */
#define SW_SP01_PIN_LADDER2            3u  /* P0.03 */
#define SW_SP01_PIN_LADDER_POWER      42u  /* P1.10 */
#define SW_SP01_PIN_FUNCTION_BUTTON   27u  /* P0.27, active low */

/* Shared I2C bus and codec reset/clock enables. */
#define SW_SP01_PIN_I2C_SDA           39u  /* P1.07 */
#define SW_SP01_PIN_I2C_SCL           43u  /* P1.11 */
#define SW_SP01_PIN_TAS2505_RESET      9u  /* P0.09, active low */
#define SW_SP01_PIN_CS42L42_RESET     15u  /* P0.15, active low */

/* Four track LEDs followed by four side/play LEDs. */
#define SW_SP01_PIN_LED_TRACK1        29u  /* P0.29 */
#define SW_SP01_PIN_LED_TRACK2        26u  /* P0.26 */
#define SW_SP01_PIN_LED_TRACK3        47u  /* P1.15 */
#define SW_SP01_PIN_LED_TRACK4        46u  /* P1.14 */
#define SW_SP01_PIN_LED_PLAY1         45u  /* P1.13 */
#define SW_SP01_PIN_LED_PLAY2          0u  /* P0.00 */
#define SW_SP01_PIN_LED_PLAY3         44u  /* P1.12 */
#define SW_SP01_PIN_LED_PLAY4          1u  /* P0.01 */

/* One-bit eMMC bus and Bluetooth module reset. */
#define SW_SP01_PIN_EMMC_CLK           6u  /* P0.06 */
#define SW_SP01_PIN_EMMC_DAT0          7u  /* P0.07 */
#define SW_SP01_PIN_EMMC_CMD           8u  /* P0.08 */
#define SW_SP01_PIN_EMMC_RESET        40u  /* P1.08 */
#define SW_SP01_PIN_EMMC_VCCQ         14u  /* P0.14 */
#define SW_SP01_PIN_BLUETOOTH_RESET   10u  /* P0.10, active low */

/* Existing bootloader watchdog is documented as an approximately 5-second
 * watchdog. This is a constraint, not a request to reconfigure hardware. */
#define SW_SP01_BOOT_WATCHDOG_LIMIT_MS 5000u

#endif
