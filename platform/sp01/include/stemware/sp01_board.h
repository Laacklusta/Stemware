#ifndef STEMWARE_SP01_BOARD_H
#define STEMWARE_SP01_BOARD_H

#include <stdint.h>

/* Values below are sourced from the public timknapen/SP-1-dev Wiki.
 * Keep all unverified controls, LED, UART and eMMC pins out of this header
 * until confirmed against the exact board revision. */

#define SW_SP01_MCU_FLASH_BYTES       (1024u * 1024u)
#define SW_SP01_MCU_RAM_BYTES         (256u * 1024u)
#define SW_SP01_CPU_HZ                64000000u

/* Application region documented by the SP-1 bootloader Wiki. */
#define SW_SP01_APP_FLASH_ORIGIN      0x00020000u
#define SW_SP01_APP_MAX_BYTES         0x000DEFFFu

/* I2S: nRF52840 is a slave; codec/3.072 MHz oscillator provide clocks. */
#define SW_SP01_PIN_I2S_DOUT          41u /* P1.09: encoded as port*32 + pin */
#define SW_SP01_PIN_I2S_LRCLK         11u /* P0.11 */
#define SW_SP01_PIN_I2S_SCLK          12u /* P0.12 */
#define SW_SP01_PIN_I2S_OSC_EN        13u /* P0.13 */

#define SW_SP01_AUDIO_SAMPLE_RATE     48000u
#define SW_SP01_AUDIO_BITS_PER_SAMPLE 24u
#define SW_SP01_AUDIO_CHANNELS        2u
#define SW_SP01_AUDIO_FRAMES_PER_BLOCK 128u

/* Existing bootloader watchdog is documented as a 5-second watchdog.
 * This is a constraint, not a request to reconfigure its hardware. */
#define SW_SP01_BOOT_WATCHDOG_LIMIT_MS 5000u

#endif
