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
/* Wakes configures 16-bit samples in each 32-SCLK half-frame.
 * The codec-mastered frame is 64 SCLKs: 2 channels x 32 clocks. */
#define SW_SP01_AUDIO_BITS_PER_SAMPLE  16u
#define SW_SP01_AUDIO_CHANNELS         2u
/* Wakes' pinned default CONFIG_SP1_AUDIO_BLOCK_FRAMES is 96 (2 ms). */
#define SW_SP01_AUDIO_FRAMES_PER_BLOCK 96u

/* Existing bootloader watchdog is documented as an approximately 5-second
 * watchdog. This is a constraint, not a request to reconfigure hardware. */
#define SW_SP01_BOOT_WATCHDOG_LIMIT_MS 5000u

#endif
