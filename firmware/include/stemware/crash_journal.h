#ifndef STEMWARE_CRASH_JOURNAL_H
#define STEMWARE_CRASH_JOURNAL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Reset-retained breadcrumb format. This deliberately uses only two
 * platform-provided 8-bit retention registers; it does not claim cold-power
 * persistence or consume an unverified flash partition. */
#define SW_CRASH_JOURNAL_PENDING_MARKER  0xA7u
#define SW_CRASH_JOURNAL_CONSUMED_MARKER 0xA6u
#define SW_CRASH_JOURNAL_SAFE_THRESHOLD  3u

typedef struct {
    uint8_t crash_count;
    uint8_t last_reason;
    bool safe_mode;
} sw_crash_journal_state_t;

/* Read and consume a pending fatal-handler record. Watchdog/lockup resets
 * without a pending record are counted here. The returned marker/detail are
 * written back by the platform so a second reset during safe-mode startup is
 * counted independently. */
void sw_crash_journal_boot(uint8_t marker, uint8_t detail,
                           bool watchdog_reset, bool lockup_reset,
                           sw_crash_journal_state_t *state,
                           uint8_t *next_marker, uint8_t *next_detail);

/* Record a fatal event before the Guardian lets the watchdog reset the MCU. */
void sw_crash_journal_record_fault(uint8_t marker, uint8_t detail,
                                   uint8_t reason,
                                   uint8_t *next_marker, uint8_t *next_detail);

/* Clear only after the platform's stable-boot window has elapsed. */
void sw_crash_journal_clear(uint8_t *next_marker, uint8_t *next_detail);

#ifdef __cplusplus
}
#endif
#endif
