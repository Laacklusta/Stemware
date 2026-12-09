#include "sp01_platform.h"

#include <zephyr/kernel.h>

#if defined(CONFIG_STEMWARE_ENABLE_SP1_HARDWARE) && CONFIG_STEMWARE_ENABLE_SP1_HARDWARE
#error "Stemware SP-1 hardware activation is not implemented or safety-approved"
#endif

static uint32_t platform_now_ms(void *context)
{
    ARG_UNUSED(context);
    return k_uptime_get_32();
}

/* These stubs are fail-closed: application startup stops at controls_init().
 * They must not be replaced with real drivers until the safety checklist is
 * completed and the hardware backend has its own review and fault tests. */
static bool hardware_not_ready(void *context)
{
    ARG_UNUSED(context);
    return false;
}

static bool service_not_ready(void *context)
{
    ARG_UNUSED(context);
    return false;
}

static void watchdog_feed_disabled(void *context)
{
    ARG_UNUSED(context);
}

static void reboot_disabled(void *context)
{
    ARG_UNUSED(context);
}

bool sw_sp01_zephyr_platform_init(sw_app_platform_t *platform)
{
    if (platform == NULL) {
        return false;
    }

    *platform = (sw_app_platform_t) {
        .context = NULL,
        .now_ms = platform_now_ms,
        .controls_init = hardware_not_ready,
        .audio_init = hardware_not_ready,
        .storage_init = hardware_not_ready,
        .controls_poll = service_not_ready,
        .audio_poll = service_not_ready,
        .storage_poll = service_not_ready,
        .watchdog_feed = watchdog_feed_disabled,
        .request_reboot = reboot_disabled
    };

    return true;
}
