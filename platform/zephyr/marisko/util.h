#pragma once

#include <zephyr/kernel.h>
#include <soc.h>
#include <stdint.h>

/* Stemware integration hook. The Marisko driver must never reload the
 * bootloader-owned watchdog directly; Guardian/platform code may install an
 * authorized callback after its health policy is initialized. */
void sw_marisko_emmc_watchdog_feed(void);

/* Standard GPIO output config: push-pull, input connected */
#define GPIO_OUT_CNF \
	((GPIO_PIN_CNF_DIR_Output    << GPIO_PIN_CNF_DIR_Pos)   | \
	 (GPIO_PIN_CNF_DRIVE_S0S1   << GPIO_PIN_CNF_DRIVE_Pos)  | \
	 (GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos))

static inline void feed_wdt(void)
{
	sw_marisko_emmc_watchdog_feed();
}

/* eMMC busy/ready loops are bounded but can legitimately wait longer than
 * Guardian's normal app deadline during NAND garbage collection. Report
 * progress only from the eMMC driver before polling the watchdog; generic
 * fatal/main-loop feed_wdt() calls must not refresh application health. */
void sw_marisko_emmc_progress(void);
static inline void feed_emmc_wdt(void)
{
	sw_marisko_emmc_progress();
	feed_wdt();
}

/* ~1 ms per count at 64 MHz (12000 NOPs). Not precise — use only for init delays. */
static inline void delay_ms(uint32_t ms)
{
	for (volatile uint32_t d = 0; d < ms * 12000; d++)
		__ASM volatile ("nop");
}
