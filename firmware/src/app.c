#include "stemware/app.h"

#include <stddef.h>

static void guardian_feed(void *context)
{
    sw_app_t *app = (sw_app_t *)context;
    app->platform.watchdog_feed(app->platform.context);
}

static void guardian_record(void *context, sw_guardian_fault_t fault, uint32_t now_ms)
{
    sw_app_t *app = (sw_app_t *)context;
    if (app->platform.record_fault != NULL) {
        app->platform.record_fault(app->platform.context, fault, now_ms);
    }
}

static void guardian_reboot(void *context)
{
    sw_app_t *app = (sw_app_t *)context;
    app->state = SW_APP_RECOVERY_REQUESTED;
    if (app->platform.leds_update != NULL) {
        app->platform.leds_update(app->platform.context, app->state);
    }
    app->platform.request_reboot(app->platform.context);
}

bool sw_app_init(sw_app_t *app,
                 const sw_app_platform_t *platform,
                 uint32_t guardian_timeout_ms,
                 uint32_t supervisor_period_ms)
{
    if (app == NULL || platform == NULL || platform->now_ms == NULL ||
        platform->controls_init == NULL || platform->audio_init == NULL ||
        platform->storage_init == NULL || platform->controls_poll == NULL ||
        platform->audio_poll == NULL || platform->storage_poll == NULL ||
        platform->watchdog_feed == NULL || platform->request_reboot == NULL ||
        guardian_timeout_ms == 0u || supervisor_period_ms == 0u ||
        supervisor_period_ms >= guardian_timeout_ms) {
        return false;
    }

    app->platform = *platform;
    app->state = SW_APP_STARTING;
    app->supervisor_period_ms = supervisor_period_ms;
    app->initialized = false;

    /* Startup sequence is deliberately explicit. Hardware clock/power setup
     * belongs in the board layer before this portable application is entered. */
    if (!app->platform.controls_init(app->platform.context) ||
        !app->platform.storage_init(app->platform.context) ||
        !app->platform.audio_init(app->platform.context)) {
        app->state = SW_APP_FAILED;
        if (app->platform.leds_update != NULL) {
            app->platform.leds_update(app->platform.context, app->state);
        }
        return false;
    }

    const uint32_t now = app->platform.now_ms(app->platform.context);
    const sw_guardian_ops_t guardian_ops = {
        .context = app,
        .feed_watchdog = guardian_feed,
        .record_fault = guardian_record,
        .request_reboot = guardian_reboot
    };

    if (!sw_guardian_init(&app->guardian, &guardian_ops,
                          SW_GUARDIAN_AUDIO | SW_GUARDIAN_STORAGE | SW_GUARDIAN_APP,
                          guardian_timeout_ms, now)) {
        app->state = SW_APP_FAILED;
        return false;
    }

    app->last_supervisor_ms = now;
    app->state = SW_APP_RUNNING;
    app->initialized = true;
    if (app->platform.leds_update != NULL) {
        app->platform.leds_update(app->platform.context, app->state);
    }
    return true;
}

void sw_app_step(sw_app_t *app)
{
    if (app == NULL || !app->initialized || app->state != SW_APP_RUNNING) {
        return;
    }

    const uint32_t now = app->platform.now_ms(app->platform.context);

    /* Each service must return only after a bounded, meaningful unit of work.
     * A false return leaves its previous heartbeat unchanged. */
    if (app->platform.controls_poll(app->platform.context)) {
        (void)sw_guardian_report(&app->guardian, SW_GUARDIAN_APP, now);
    }
    if (app->platform.storage_poll(app->platform.context)) {
        (void)sw_guardian_report(&app->guardian, SW_GUARDIAN_STORAGE, now);
    }
    if (app->platform.audio_poll(app->platform.context)) {
        (void)sw_guardian_report(&app->guardian, SW_GUARDIAN_AUDIO, now);
    }

    if ((uint32_t)(now - app->last_supervisor_ms) >= app->supervisor_period_ms) {
        app->last_supervisor_ms = now;
        sw_guardian_poll(&app->guardian, now);
    }
}

sw_app_state_t sw_app_state(const sw_app_t *app)
{
    return app != NULL ? app->state : SW_APP_FAILED;
}
