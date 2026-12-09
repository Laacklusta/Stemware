#include "sp01_platform.h"

#include <zephyr/kernel.h>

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
        (void)sw_app_init(&app, &platform, 1000u, 100u);
    }

    for (;;) {
        k_sleep(K_FOREVER);
    }
}
