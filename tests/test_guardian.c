#include "stemware/guardian.h"

#include <assert.h>
#include <stdint.h>

typedef struct {
    unsigned feeds;
    unsigned faults;
    unsigned reboots;
} fake_platform_t;

static void feed(void *context)
{
    ((fake_platform_t *)context)->feeds++;
}

static void record(void *context, sw_guardian_fault_t fault, uint32_t now_ms)
{
    fake_platform_t *fake = (fake_platform_t *)context;
    (void)now_ms;
    assert(fault == SW_GUARDIAN_FAULT_SERVICE_TIMEOUT);
    fake->faults++;
}

static void reboot(void *context)
{
    ((fake_platform_t *)context)->reboots++;
}

int main(void)
{
    fake_platform_t fake = {0};
    sw_guardian_t guardian;
    const sw_guardian_ops_t ops = {
        .context = &fake,
        .feed_watchdog = feed,
        .record_fault = record,
        .request_reboot = reboot
    };

    assert(sw_guardian_init(&guardian, &ops,
                            SW_GUARDIAN_AUDIO | SW_GUARDIAN_APP,
                            100u, 1000u));
    sw_guardian_poll(&guardian, 1050u);
    assert(fake.feeds == 1u);

    assert(sw_guardian_report(&guardian, SW_GUARDIAN_AUDIO, 1100u));
    assert(sw_guardian_report(&guardian, SW_GUARDIAN_APP, 1100u));
    sw_guardian_poll(&guardian, 1150u);
    assert(fake.feeds == 2u);

    /* The app stops reporting. Guardian must stop feeding and request reset. */
    sw_guardian_poll(&guardian, 1201u);
    assert(fake.feeds == 2u);
    assert(fake.faults == 1u);
    assert(fake.reboots == 1u);

    /* A latched fault must not feed again or repeatedly request reset. */
    sw_guardian_poll(&guardian, 1300u);
    assert(fake.feeds == 2u);
    assert(fake.reboots == 1u);

    return 0;
}
