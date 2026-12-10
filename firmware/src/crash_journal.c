#include "stemware/crash_journal.h"

static bool marker_valid(uint8_t marker)
{
    return marker == SW_CRASH_JOURNAL_PENDING_MARKER ||
           marker == SW_CRASH_JOURNAL_CONSUMED_MARKER;
}

static uint8_t count_from(uint8_t marker, uint8_t detail)
{
    return marker_valid(marker) ? (uint8_t)(detail & 0x0Fu) : 0u;
}

static uint8_t reason_from(uint8_t marker, uint8_t detail)
{
    return marker_valid(marker) ? (uint8_t)(detail >> 4) : 0u;
}

static uint8_t pack_detail(uint8_t count, uint8_t reason)
{
    return (uint8_t)(((reason & 0x0Fu) << 4) | (count & 0x0Fu));
}

void sw_crash_journal_boot(uint8_t marker, uint8_t detail,
                           bool watchdog_reset, bool lockup_reset,
                           sw_crash_journal_state_t *state,
                           uint8_t *next_marker, uint8_t *next_detail)
{
    if (state == 0 || next_marker == 0 || next_detail == 0) return;

    uint8_t count = count_from(marker, detail);
    uint8_t reason = reason_from(marker, detail);

    /* A pending record was written by the fatal handler immediately before
     * its watchdog reset. Consume it without double-counting that same event. */
    if (marker == SW_CRASH_JOURNAL_PENDING_MARKER) {
        *next_marker = SW_CRASH_JOURNAL_CONSUMED_MARKER;
    } else if (watchdog_reset || lockup_reset) {
        if (count < 0x0Fu) count++;
        reason = watchdog_reset ? 1u : 2u;
        *next_marker = SW_CRASH_JOURNAL_CONSUMED_MARKER;
    } else if (marker_valid(marker)) {
        *next_marker = SW_CRASH_JOURNAL_CONSUMED_MARKER;
    } else {
        *next_marker = 0u;
        count = 0u;
        reason = 0u;
    }

    *next_detail = pack_detail(count, reason);
    state->crash_count = count;
    state->last_reason = reason;
    state->safe_mode = count >= SW_CRASH_JOURNAL_SAFE_THRESHOLD;
}

void sw_crash_journal_record_fault(uint8_t marker, uint8_t detail,
                                   uint8_t reason,
                                   uint8_t *next_marker, uint8_t *next_detail)
{
    if (next_marker == 0 || next_detail == 0) return;
    uint8_t count = count_from(marker, detail);
    if (count < 0x0Fu) count++;
    *next_marker = SW_CRASH_JOURNAL_PENDING_MARKER;
    *next_detail = pack_detail(count, reason);
}

void sw_crash_journal_clear(uint8_t *next_marker, uint8_t *next_detail)
{
    if (next_marker == 0 || next_detail == 0) return;
    *next_marker = 0u;
    *next_detail = 0u;
}
