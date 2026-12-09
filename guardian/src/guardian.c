#include "stemware/guardian.h"

#include <stddef.h>

static bool is_one_hot(uint32_t value)
{
    return value != 0u && (value & (value - 1u)) == 0u;
}

bool sw_guardian_init(sw_guardian_t *guardian,
                      const sw_guardian_ops_t *ops,
                      uint32_t required_services,
                      uint32_t timeout_ms,
                      uint32_t now_ms)
{
    if (guardian == NULL || ops == NULL || ops->feed_watchdog == NULL ||
        ops->request_reboot == NULL || required_services == 0u || timeout_ms == 0u) {
        return false;
    }

    guardian->ops = *ops;
    guardian->required_services = required_services;
    guardian->timeout_ms = timeout_ms;
    guardian->fault_service_bit = 0u;
    guardian->fault_time_ms = 0u;
    guardian->fault_latched = false;
    guardian->initialized = true;
    for (uint32_t i = 0u; i < 32u; ++i) {
        guardian->last_progress_ms[i] = now_ms;
    }
    return true;
}

bool sw_guardian_report(sw_guardian_t *guardian,
                        uint32_t service_bit,
                        uint32_t now_ms)
{
    if (guardian == NULL || !guardian->initialized || !is_one_hot(service_bit) ||
        (guardian->required_services & service_bit) == 0u || guardian->fault_latched) {
        return false;
    }

    uint32_t index = 0u;
    while ((service_bit >>= 1u) != 0u) {
        ++index;
    }
    guardian->last_progress_ms[index] = now_ms;
    return true;
}

void sw_guardian_poll(sw_guardian_t *guardian, uint32_t now_ms)
{
    if (guardian == NULL || !guardian->initialized || guardian->fault_latched) {
        return;
    }

    for (uint32_t i = 0u; i < 32u; ++i) {
        const uint32_t bit = (uint32_t)1u << i;
        if ((guardian->required_services & bit) == 0u) {
            continue;
        }

        /* Unsigned subtraction intentionally handles millisecond counter wrap.
         * >= makes the configured deadline exact rather than one tick late. */
        if ((uint32_t)(now_ms - guardian->last_progress_ms[i]) >= guardian->timeout_ms) {
            guardian->fault_latched = true;
            guardian->fault_service_bit = bit;
            guardian->fault_time_ms = now_ms;
            if (guardian->ops.record_fault != NULL) {
                guardian->ops.record_fault(guardian->ops.context,
                                           SW_GUARDIAN_FAULT_SERVICE_TIMEOUT, now_ms);
            }
            guardian->ops.request_reboot(guardian->ops.context);
            return;
        }
    }

    guardian->ops.feed_watchdog(guardian->ops.context);
}

uint32_t sw_guardian_fault_service(const sw_guardian_t *guardian)
{
    return guardian != NULL && guardian->initialized ? guardian->fault_service_bit : 0u;
}

uint32_t sw_guardian_fault_time(const sw_guardian_t *guardian)
{
    return guardian != NULL && guardian->initialized ? guardian->fault_time_ms : 0u;
}
