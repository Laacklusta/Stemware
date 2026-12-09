#if defined(CONFIG_STEMWARE_ENABLE_SP1_HARDWARE) && CONFIG_STEMWARE_ENABLE_SP1_HARDWARE

/* Opt-in hardware runtime. It reuses Marisko's proven SP-1 controls, power
 * sequencing, codec/I2S player and the restricted Stemware Rome upload path.
 * CI compiles this branch in a separate no-BIN/no-HEX preflight build. */
#include "../marisko/main.c"

#else

#include "sp01_platform.h"
#include <zephyr/kernel.h>

/* Default CI/runtime target is deliberately inert. The hardware runtime is
 * an explicit Kconfig opt-in and is not selected by the normal build. */
void main(void)
{
    sw_app_t app;
    sw_app_platform_t platform;

    if (sw_sp01_zephyr_platform_init(&platform)) {
        (void)sw_app_init(&app, &platform, 1000u, 100u);
    }

    for (;;) {
        k_sleep(K_FOREVER);
    }
}

#endif
