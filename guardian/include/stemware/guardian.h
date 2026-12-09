#ifndef STEMWARE_GUARDIAN_H
#define STEMWARE_GUARDIAN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SW_GUARDIAN_AUDIO   = 1u << 0,
    SW_GUARDIAN_STORAGE = 1u << 1,
    SW_GUARDIAN_APP     = 1u << 2,
    SW_GUARDIAN_CONTROLS = 1u << 3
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
    uint32_t fault_service_bit;
    uint32_t fault_time_ms;
    bool fault_latched;
    bool initialized;
} sw_guardian_t;

bool sw_guardian_init(sw_guardian_t *guardian,
                      const sw_guardian_ops_t *ops,
                      uint32_t required_services,
                      uint32_t timeout_ms,
                      uint32_t now_ms);

/* Report only after meaningful, bounded work has completed. */
bool sw_guardian_report(sw_guardian_t *guardian,
                        uint32_t service_bit,
                        uint32_t now_ms);

/* Feeds hardware watchdog only while every required service is in deadline. */
void sw_guardian_poll(sw_guardian_t *guardian, uint32_t now_ms);

/* Diagnostics: zero means no service timeout has been latched. */
uint32_t sw_guardian_fault_service(const sw_guardian_t *guardian);
uint32_t sw_guardian_fault_time(const sw_guardian_t *guardian);

#ifdef __cplusplus
}
#endif
#endif
