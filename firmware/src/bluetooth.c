#include "stemware/bluetooth.h"

#include <stddef.h>

static bool route(sw_bt_t *bt, bool enabled)
{
    if (bt->audio_routed == enabled) return true;
    if (bt->ops.set_audio_route == NULL ||
        !bt->ops.set_audio_route(bt->ops.context, enabled)) {
        return false;
    }
    bt->audio_routed = enabled;
    return true;
}

bool sw_bt_init(sw_bt_t *bt, const sw_bt_ops_t *ops)
{
    if (bt == NULL || ops == NULL || ops->start_pairing == NULL ||
        ops->connect_last_peer == NULL || ops->disconnect == NULL ||
        ops->set_audio_route == NULL) return false;

    bt->ops = *ops;
    bt->state = SW_BT_DISABLED;
    bt->enabled = false;
    bt->audio_routed = false;
    bt->initialized = true;
    return true;
}

bool sw_bt_enable(sw_bt_t *bt, bool enabled)
{
    if (bt == NULL || !bt->initialized) return false;
    if (enabled) {
        /* FAILED can mean disconnect or output-route recovery failed. Do not
         * silently forget that state and start a new connection over it. */
        if (bt->state == SW_BT_FAILED) {
            if (!bt->ops.disconnect(bt->ops.context) || !route(bt, false))
                return false;
            bt->state = SW_BT_IDLE;
        }
        bt->enabled = true;
        if (bt->state == SW_BT_DISABLED) bt->state = SW_BT_IDLE;
        return true;
    }

    bt->enabled = false;
    /* A failed transition may still leave the radio connected or the audio
     * mux routed to Bluetooth. Always issue disconnect from FAILED, and
     * restore local output before declaring Bluetooth disabled. */
    if (bt->state == SW_BT_PAIRING || bt->state == SW_BT_CONNECTING ||
        bt->state == SW_BT_CONNECTED || bt->state == SW_BT_STREAMING ||
        bt->state == SW_BT_FAILED) {
        if (!bt->ops.disconnect(bt->ops.context) || !route(bt, false)) {
            bt->state = SW_BT_FAILED;
            return false;
        }
    } else if (!route(bt, false)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = SW_BT_DISABLED;
    return true;
}

bool sw_bt_pair(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized || !bt->enabled ||
        (bt->state != SW_BT_IDLE && bt->state != SW_BT_FAILED)) return false;
    if (!bt->ops.start_pairing(bt->ops.context)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = SW_BT_PAIRING;
    return true;
}

bool sw_bt_connect_last_peer(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized || !bt->enabled ||
        (bt->state != SW_BT_IDLE && bt->state != SW_BT_FAILED)) return false;
    if (!bt->ops.connect_last_peer(bt->ops.context)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = SW_BT_CONNECTING;
    return true;
}

bool sw_bt_disconnect(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized || !bt->enabled) return false;
    if (bt->state == SW_BT_IDLE) return true;
    if (bt->state == SW_BT_DISABLED) return false;
    if (!bt->ops.disconnect(bt->ops.context) || !route(bt, false)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = SW_BT_IDLE;
    return true;
}

bool sw_bt_on_connected(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized || !bt->enabled ||
        (bt->state != SW_BT_PAIRING && bt->state != SW_BT_CONNECTING)) return false;
    bt->state = SW_BT_CONNECTED;
    return true;
}

bool sw_bt_on_stream_started(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized || !bt->enabled ||
        bt->state != SW_BT_CONNECTED) return false;
    /* Switch output only after A2DP reports a live stream. A failed route
     * leaves local speaker output selected by the board integration. */
    if (!route(bt, true)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = SW_BT_STREAMING;
    return true;
}

bool sw_bt_on_stream_stopped(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized || bt->state != SW_BT_STREAMING) return false;
    if (!route(bt, false)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = SW_BT_CONNECTED;
    return true;
}

bool sw_bt_on_disconnected(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized) return false;
    if (!route(bt, false)) {
        bt->state = SW_BT_FAILED;
        return false;
    }
    bt->state = bt->enabled ? SW_BT_IDLE : SW_BT_DISABLED;
    return true;
}

void sw_bt_on_error(sw_bt_t *bt)
{
    if (bt == NULL || !bt->initialized) return;
    (void)route(bt, false);
    bt->state = bt->enabled ? SW_BT_FAILED : SW_BT_DISABLED;
}

sw_bt_state_t sw_bt_state(const sw_bt_t *bt)
{
    return bt != NULL && bt->initialized ? bt->state : SW_BT_FAILED;
}

bool sw_bt_audio_routed(const sw_bt_t *bt)
{
    return bt != NULL && bt->initialized && bt->audio_routed;
}
