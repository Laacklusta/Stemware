#include "stemware/ux.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    sw_ux_t u; sw_ux_leds_t leds;
    assert(sw_ux_init(&u,SW_UX_BASIC));
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_0,true,0));
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_0,false,100));
    assert(u.muted_mask==1 && sw_ux_effective_track_mask(&u)==14);
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_0,true,200));
    sw_ux_tick(&u,451);
    assert(u.solo_mask==1 && sw_ux_effective_track_mask(&u)==1);
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_0,false,460));
    assert(u.solo_mask==0 && u.muted_mask==1 && sw_ux_effective_track_mask(&u)==14);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,1000));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,true,1000));
    sw_ux_tick(&u,2800);
    assert(u.mode_select);
    assert(sw_ux_button(&u,SW_UX_BTN_VOL_UP,true,2801));
    assert(sw_ux_button(&u,SW_UX_BTN_VOL_UP,false,2802));
    assert(u.pending_mode==SW_UX_ADVANCED);
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,false,2803));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,2804));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,true,3000));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,false,3100));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,true,3150));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,false,3160));
    assert(u.mode==SW_UX_ADVANCED && u.transport==SW_UX_TRANSPORT_PLAYING);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,3200));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,3250));
    assert(u.track_select);
    sw_ux_led_state(&u,&leds); assert(leds.track_select && leds.top_led_mask==15);
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_2,true,3300));
    assert(u.selected_track==2 && !u.track_select);
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_2,false,3310));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,3400));
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_2,true,3401));
    assert(u.effect_active[2]);
    assert(sw_ux_button(&u,SW_UX_BTN_VOL_UP,true,3410));
    assert(sw_ux_button(&u,SW_UX_BTN_VOL_UP,false,3411));
    assert(u.effect_variation[2]==1);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,3420));
    assert(u.effect_latched_mask&(1u<<2));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,3500));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,3510));
    assert(!(u.effect_latched_mask&(1u<<2)));
    /* Basic Function+Track Gate is momentary and must stop whichever
       control is released first, without turning the Track release into mute. */
    assert(sw_ux_init(&u,SW_UX_BASIC));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,0));
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_1,true,1));
    assert(u.gate_mask==2 && u.gate_consumed_mask==2);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,10));
    assert(u.gate_mask==0 && u.gate_consumed_mask==2);
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_1,false,20));
    assert(u.gate_consumed_mask==0 && u.muted_mask==0);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,30));
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_2,true,31));
    assert(sw_ux_button(&u,SW_UX_BTN_TRACK_2,false,40));
    assert(u.gate_mask==0 && u.gate_consumed_mask==0 && u.muted_mask==0);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,50));

    /* Advanced loop latch: Function latches a held loop, Play aborts it. */
    assert(sw_ux_init(&u,SW_UX_ADVANCED));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,true,0));
    sw_ux_tick(&u,300);
    assert(u.loop_active);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,310));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,320));
    assert(u.loop_latched && u.loop_active);
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,false,330)); /* release the original held Play */
    assert(u.loop_latched && u.loop_active);
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,true,400));
    assert(!u.loop_latched && !u.loop_active);
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,false,410));

    /* Advanced FF/REW speed is clamped and releasing the rocker unlatches it. */
    assert(sw_ux_button(&u,SW_UX_BTN_NEXT,true,500));
    assert(u.ff_active);
    assert(sw_ux_button(&u,SW_UX_BTN_NEXT,false,505));
    for (int i=0;i<12;i++) {
        assert(sw_ux_button(&u,SW_UX_BTN_VOL_UP,true,510+i*2));
        assert(sw_ux_button(&u,SW_UX_BTN_VOL_UP,false,511+i*2));
    }
    assert(u.playback_speed==7);
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,540));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,541));
    assert(u.ff_latched);
    assert(sw_ux_button(&u,SW_UX_BTN_NEXT,true,550));
    assert(!u.ff_latched && !u.ff_active);
    assert(sw_ux_button(&u,SW_UX_BTN_NEXT,false,560));

    /* Mode selection must not start while playback is running. */
    assert(sw_ux_init(&u,SW_UX_BASIC));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,true,100));
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,true,100));
    sw_ux_set_transport(&u,SW_UX_TRANSPORT_PLAYING);
    sw_ux_tick(&u,2500);
    assert(!u.mode_select);
    assert(sw_ux_button(&u,SW_UX_BTN_PLAY,false,2600));
    assert(sw_ux_button(&u,SW_UX_BTN_FUNCTION,false,2610));

    puts("manual UX state machine: PASS");
    return 0;
}
