#ifndef STEMWARE_BLUETOOTH_H
#define STEMWARE_BLUETOOTH_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Policy-only Bluetooth manager. The CYW20706 SDK driver supplies the actual
 * Classic Bluetooth/A2DP Source implementation through these callbacks. */
typedef enum {
    SW_BT_DISABLED = 0,
    SW_BT_IDLE,
    SW_BT_PAIRING,
    SW_BT_CONNECTING,
    SW_BT_CONNECTED,
    SW_BT_STREAMING,
    SW_BT_FAILED
} sw_bt_state_t;

typedef struct {
    void *context;
    bool (*start_pairing)(void *context);
    bool (*connect_last_peer)(void *context);
    bool (*disconnect)(void *context);
    bool (*set_audio_route)(void *context, bool bluetooth_output);
} sw_bt_ops_t;

typedef struct {
    sw_bt_ops_t ops;
    sw_bt_state_t state;
    bool enabled;
    bool audio_routed;
    bool initialized;
} sw_bt_t;

bool sw_bt_init(sw_bt_t *bt, const sw_bt_ops_t *ops);
bool sw_bt_enable(sw_bt_t *bt, bool enabled);
bool sw_bt_pair(sw_bt_t *bt);
bool sw_bt_connect_last_peer(sw_bt_t *bt);
bool sw_bt_disconnect(sw_bt_t *bt);

/* Called by the platform driver when asynchronous profile events arrive. */
bool sw_bt_on_connected(sw_bt_t *bt);
bool sw_bt_on_stream_started(sw_bt_t *bt);
bool sw_bt_on_stream_stopped(sw_bt_t *bt);
bool sw_bt_on_disconnected(sw_bt_t *bt);
void sw_bt_on_error(sw_bt_t *bt);

sw_bt_state_t sw_bt_state(const sw_bt_t *bt);
bool sw_bt_audio_routed(const sw_bt_t *bt);

#ifdef __cplusplus
}
#endif
#endif
