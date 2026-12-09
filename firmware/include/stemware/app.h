#ifndef STEMWARE_APP_H
#define STEMWARE_APP_H

#include "stemware/guardian.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SW_APP_COLD = 0,
    SW_APP_STARTING,
    SW_APP_RUNNING,
    SW_APP_RECOVERY_REQUESTED,
    SW_APP_FAILED
} sw_app_state_t;

/* A poll callback returns true only after completing a bounded unit of useful
 * work. Returning false does not immediately fail the service; Guardian's
 * deadline detects a stall. Never return true from a timer-only callback. */
typedef struct {
    void *context;
    uint32_t (*now_ms)(void *context);
    bool (*controls_init)(void *context);
    bool (*audio_init)(void *context);
    bool (*storage_init)(void *context);
    bool (*controls_poll)(void *context);
    bool (*audio_poll)(void *context);
    bool (*storage_poll)(void *context);
    void (*leds_update)(void *context, sw_app_state_t state);
    void (*watchdog_feed)(void *context);
    void (*record_fault)(void *context, sw_guardian_fault_t fault, uint32_t now_ms);
    void (*request_reboot)(void *context);
} sw_app_platform_t;

typedef struct {
    sw_app_platform_t platform;
    sw_guardian_t guardian;
    sw_app_state_t state;
    uint32_t supervisor_period_ms;
    uint32_t last_supervisor_ms;
    bool initialized;
} sw_app_t;

/* Initialize services in a conservative order. The caller must provide
 * platform hooks that respect the existing SP-1 bootloader and its watchdog. */
bool sw_app_init(sw_app_t *app,
                 const sw_app_platform_t *platform,
                 uint32_t guardian_timeout_ms,
                 uint32_t supervisor_period_ms);

/* Run one non-blocking application iteration. Call frequently from the
 * platform main loop; all service poll callbacks must be bounded. */
void sw_app_step(sw_app_t *app);

sw_app_state_t sw_app_state(const sw_app_t *app);

#ifdef __cplusplus
}
#endif
#endif
