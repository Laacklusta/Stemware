#include "stemware/app.h"

#include <assert.h>
#include <stdint.h>

typedef struct {
    uint32_t now;
    unsigned feeds;
    unsigned reboots;
    unsigned controls;
    unsigned storage;
    unsigned audio;
    bool controls_ok;
    bool storage_ok;
    bool audio_ok;
} fake_t;

static uint32_t now_ms(void *p) { return ((fake_t *)p)->now; }
static bool init_ok(void *p) { (void)p; return true; }
static bool poll_controls(void *p) { fake_t *f=p; f->controls++; return f->controls_ok; }
static bool poll_storage(void *p) { fake_t *f=p; f->storage++; return f->storage_ok; }
static bool poll_audio(void *p) { fake_t *f=p; f->audio++; return f->audio_ok; }
static void feed(void *p) { ((fake_t *)p)->feeds++; }
static void reboot(void *p) { ((fake_t *)p)->reboots++; }

int main(void)
{
    fake_t fake = { .now=0u, .controls_ok=true, .storage_ok=true, .audio_ok=true };
    sw_app_t app;
    const sw_app_platform_t platform = {
        .context=&fake, .now_ms=now_ms,
        .controls_init=init_ok, .audio_init=init_ok, .storage_init=init_ok,
        .controls_poll=poll_controls, .audio_poll=poll_audio,
        .storage_poll=poll_storage, .watchdog_feed=feed,
        .request_reboot=reboot
    };

    assert(sw_app_init(&app, &platform, 1000u, 100u));
    assert(sw_app_state(&app) == SW_APP_RUNNING);

    fake.now=100u;
    sw_app_step(&app);
    assert(fake.feeds == 1u);
    assert(fake.reboots == 0u);

    /* Storage stops making progress; other services continue. */
    fake.storage_ok=false;
    for (fake.now=200u; fake.now<=1100u; fake.now+=100u) {
        sw_app_step(&app);
    }
    assert(fake.feeds == 9u);
    assert(fake.reboots == 1u);
    assert(sw_app_state(&app) == SW_APP_RECOVERY_REQUESTED);

    /* A latched failure stops normal application work. */
    const unsigned audio_before=fake.audio;
    fake.now=1200u;
    sw_app_step(&app);
    assert(fake.audio == audio_before);
    return 0;
}
