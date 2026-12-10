#include "stemware/bluetooth.h"
#include <assert.h>

typedef struct { unsigned pair, connect, disconnect, route_on, route_off; bool fail_route; } fake_t;
static bool pair(void *p) { ((fake_t *)p)->pair++; return true; }
static bool connect_peer(void *p) { ((fake_t *)p)->connect++; return true; }
static bool disconnect_peer(void *p) { ((fake_t *)p)->disconnect++; return true; }
static bool set_route(void *p, bool on) {
    fake_t *f = p;
    if (f->fail_route) return false;
    if (on) f->route_on++; else f->route_off++;
    return true;
}
int main(void)
{
    fake_t f = {0};
    sw_bt_t bt;
    const sw_bt_ops_t ops = { &f, pair, connect_peer, disconnect_peer, set_route };
    assert(sw_bt_init(&bt, &ops));
    assert(sw_bt_state(&bt) == SW_BT_DISABLED);
    assert(!sw_bt_pair(&bt));
    assert(sw_bt_enable(&bt, true));
    assert(sw_bt_pair(&bt) && f.pair == 1u);
    assert(sw_bt_state(&bt) == SW_BT_PAIRING);
    assert(sw_bt_on_connected(&bt));
    assert(sw_bt_state(&bt) == SW_BT_CONNECTED);
    assert(!sw_bt_audio_routed(&bt));
    assert(sw_bt_on_stream_started(&bt));
    assert(sw_bt_audio_routed(&bt) && f.route_on == 1u);
    assert(sw_bt_on_stream_stopped(&bt));
    assert(!sw_bt_audio_routed(&bt) && f.route_off == 1u);
    assert(sw_bt_on_stream_started(&bt));
    assert(sw_bt_enable(&bt, false));
    assert(sw_bt_state(&bt) == SW_BT_DISABLED);
    assert(!sw_bt_audio_routed(&bt) && f.disconnect == 1u);

    assert(sw_bt_enable(&bt, true));
    assert(sw_bt_connect_last_peer(&bt));
    assert(sw_bt_on_connected(&bt));
    f.fail_route = true;
    assert(!sw_bt_on_stream_started(&bt));
    assert(sw_bt_state(&bt) == SW_BT_FAILED);
    assert(!sw_bt_audio_routed(&bt));

    /* Disabling after a failed pairing/stream transition must still issue a
     * disconnect, rather than merely relabeling FAILED as DISABLED. */
    f.fail_route = false;
    assert(sw_bt_enable(&bt, false));
    assert(sw_bt_state(&bt) == SW_BT_DISABLED);
    assert(f.disconnect == 2u);

    /* If restoring local output fails, FAILED must retain the fact that the
     * Bluetooth route is still active. A later disable retries both cleanup
     * operations before reporting DISABLED. */
    assert(sw_bt_enable(&bt, true));
    assert(sw_bt_connect_last_peer(&bt));
    assert(sw_bt_on_connected(&bt));
    assert(sw_bt_on_stream_started(&bt));
    assert(sw_bt_audio_routed(&bt));
    f.fail_route = true;
    sw_bt_on_error(&bt);
    assert(sw_bt_state(&bt) == SW_BT_FAILED);
    assert(sw_bt_audio_routed(&bt));
    f.fail_route = false;
    assert(sw_bt_enable(&bt, false));
    assert(sw_bt_state(&bt) == SW_BT_DISABLED);
    assert(!sw_bt_audio_routed(&bt));
    assert(f.disconnect == 3u);
    return 0;
}
