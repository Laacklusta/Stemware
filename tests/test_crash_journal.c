#include "stemware/crash_journal.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    sw_crash_journal_state_t state;
    uint8_t marker = 0u, detail = 0u, next_marker = 0u, next_detail = 0u;

    /* A clean power-on has no crash history and cannot enter safe mode. */
    sw_crash_journal_boot(marker, detail, false, false, &state,
                          &next_marker, &next_detail);
    assert(state.crash_count == 0u && !state.safe_mode);
    assert(next_marker == 0u && next_detail == 0u);

    /* Fatal handler records one event; boot consumes it without double count. */
    sw_crash_journal_record_fault(marker, detail, 5u, &marker, &detail);
    assert(marker == SW_CRASH_JOURNAL_PENDING_MARKER);
    sw_crash_journal_boot(marker, detail, true, false, &state,
                          &next_marker, &next_detail);
    assert(state.crash_count == 1u && state.last_reason == 5u);
    assert(!state.safe_mode);
    assert(next_marker == SW_CRASH_JOURNAL_CONSUMED_MARKER);
    marker = next_marker;
    detail = next_detail;

    /* A watchdog reset with no pending fatal record increments the streak. */
    sw_crash_journal_boot(marker, detail, true, false, &state,
                          &next_marker, &next_detail);
    assert(state.crash_count == 2u && state.last_reason == 1u);
    assert(!state.safe_mode);
    marker = next_marker;
    detail = next_detail;

    /* Three consecutive failures trigger safe mode. */
    sw_crash_journal_boot(marker, detail, false, true, &state,
                          &next_marker, &next_detail);
    assert(state.crash_count == 3u && state.last_reason == 2u);
    assert(state.safe_mode);
    marker = next_marker;
    detail = next_detail;

    /* A fatal event while already in safe mode increments exactly once. */
    sw_crash_journal_record_fault(marker, detail, 7u, &next_marker, &next_detail);
    assert((next_detail & 0x0Fu) == 4u);
    assert((next_detail >> 4) == 7u);

    /* Counts saturate and corrupt markers are ignored. */
    sw_crash_journal_record_fault(SW_CRASH_JOURNAL_CONSUMED_MARKER,
                                  0x0Fu, 3u, &next_marker, &next_detail);
    assert((next_detail & 0x0Fu) == 0x0Fu);
    sw_crash_journal_boot(0x00u, 0xFFu, false, false, &state,
                          &next_marker, &next_detail);
    assert(state.crash_count == 0u && !state.safe_mode);
    assert(next_marker == 0u && next_detail == 0u);

    sw_crash_journal_clear(&next_marker, &next_detail);
    assert(next_marker == 0u && next_detail == 0u);
    return 0;
}
