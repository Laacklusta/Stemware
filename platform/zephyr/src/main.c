#include "sp01_platform.h"
#include "marisko_emmc.h"

#include <zephyr/kernel.h>

static sw_guardian_t *s_guardian;

static void guardian_watchdog_service(void)
{
    if (s_guardian != NULL)
        sw_guardian_poll(s_guardian, k_uptime_get_32());
}

/*
 * This target exists to prove that Stemware's portable core links against the
 * Wakes SP-1 Zephyr board definition. It intentionally refuses service startup
 * and idles. It is NOT a bootable firmware release.
 */
void main(void)
{
    sw_app_t app;
    sw_app_platform_t platform;

    if (sw_sp01_zephyr_platform_init(&platform)) {
        /* Expected to fail closed on the first unverified hardware service. */
        if (sw_app_init(&app, &platform, 1000u, 100u)) {
            s_guardian = &app.guardian;
            sw_marisko_emmc_set_watchdog_feed_hook(guardian_watchdog_service);
        }
    }

    for (;;) {
        k_sleep(K_FOREVER);
    }
}
