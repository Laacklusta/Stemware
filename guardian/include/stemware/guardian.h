#ifndef STEMWARE_GUARDIAN_H
#define STEMWARE_GUARDIAN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Service bits are one-hot values. Reserve bit 0 for the audio engine,
 * bit 1 for storage, and bit 2 for the application/control loop. */
typedef enum {
    SW_GUARDIAN_AUDIO   = 1u << 0,
    SW_GUARDIAN_STORAGE = 1u << 1,
    SW_GUARDIAN_APP     = 1u << 2
} sw_guardian_service_t;

typedef enum {
    SW_GUARDIAN_FAULT_NONE = 0,
    SW_GUARDIAN_FAULT_SERVICE_TIMEOUT = 1
} sw_guardian_fault_t;

typedef struct {
    void *context;
    void (*feed_watchdog)(void *context);
    void (*record_fault)(void *context, sw_guardian_fault_t fault, uint32_t now_ms);
    void (*request_reboot)(void *context);
} sw_guardian_ops_t;

typedef struct {
    sw_guardian_ops_t ops;
    uint32_t required_services;
    uint32_t timeout_ms;
    uint32_t last_progress_ms[32];
    bool fault_latched;
    bool initialized;
} sw_guardian_t;

/* Initialize with a required-service mask and a nonzero timeout.
 * Startup grace is provided by setting each required service's initial
 * progress time to now_ms. Hardware watchdog setup is platform-owned. */
bool sw_guardian_init(sw_guardian_t *guardian,
                      const sw_guardian_ops_t *ops,
                      uint32_t required_services,
                      uint32_t timeout_ms,
                      uint32_t now_ms);

/* Call only when the named service has completed meaningful work. */
bool sw_guardian_report(sw_guardian_t *guardian,
                        uint32_t service_bit,
                        uint32_t now_ms);

/* Call from the supervisor loop. It feeds the hardware watchdog only if
 * every required service has reported within timeout_ms. */
void sw_guardian_poll(sw_guardian_t *guardian, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
#endif