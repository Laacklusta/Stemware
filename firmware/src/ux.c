#include "stemware/ux.h"
#include <string.h>

static int track_for(sw_ux_button_t b) {
    return (b >= SW_UX_BTN_TRACK_0 && b <= SW_UX_BTN_TRACK_3) ? (int)b - (int)SW_UX_BTN_TRACK_0 : -1;
}
static bool fn(const sw_ux_t *u) { return u->pressed[SW_UX_BTN_FUNCTION]; }
static bool play(const sw_ux_t *u) { return u->pressed[SW_UX_BTN_PLAY]; }
static uint8_t held_tracks(const sw_ux_t *u) {
    uint8_t m=0;
    for (unsigned i=0;i<SW_UX_TRACKS;i++) if (u->pressed[SW_UX_BTN_TRACK_0+i]) m|=(uint8_t)(1u<<i);
    return m;
}
static bool any_effect(const sw_ux_t *u) {
    for (unsigned i=0;i<SW_UX_TRACKS;i++) if (u->effect_active[i]) return true;
    return false;
}
static void stop_momentary(sw_ux_t *u) {
    if (!u->loop_latched) u->loop_active=false;
    if (!u->ff_latched) u->ff_active=false;
    if (!u->rew_latched) u->rew_active=false;
    for(unsigned i=0;i<SW_UX_TRACKS;i++)
        if(!(u->effect_latched_mask&(1u<<i))) u->effect_active[i]=false;
}
bool sw_ux_init(sw_ux_t *u, sw_ux_mode_t mode) {
    if(!u || mode<SW_UX_BASIC || mode>SW_UX_ADVANCED_MIDI) return false;
    memset(u,0,sizeof(*u)); u->mode=mode; u->pending_mode=mode;
    u->transport=SW_UX_TRANSPORT_PAUSED; u->loop_divider=4; u->playback_speed=4;
    u->initialized=true; return true;
}
void sw_ux_set_transport(sw_ux_t *u, sw_ux_transport_t s) {
    if(!u||!u->initialized) return;
    u->transport=s;
    if(s==SW_UX_TRANSPORT_PLAYING) u->mode_select=false;
}
void sw_ux_tick(sw_ux_t *u, uint32_t now) {
    if(!u||!u->initialized) return;
    if(u->mode==SW_UX_BASIC && !fn(u)) {
        for(unsigned i=0;i<SW_UX_TRACKS;i++) {
            sw_ux_button_t b=(sw_ux_button_t)(SW_UX_BTN_TRACK_0+i);
            if(u->pressed[b] && !u->track_solo_fired[i] &&
               (uint32_t)(now-u->pressed_at[b])>=SW_UX_HOLD_MS) {
                u->track_solo_fired[i]=true; u->solo_mask|=(uint8_t)(1u<<i);
            }
        }
        if(play(u) && (uint32_t)(now-u->pressed_at[SW_UX_BTN_PLAY])>=SW_UX_HOLD_MS)
            u->loop_active=true;
    } else if(u->mode!=SW_UX_BASIC && play(u) &&
              (uint32_t)(now-u->pressed_at[SW_UX_BTN_PLAY])>=SW_UX_HOLD_MS) {
        u->loop_active=true;
    }
    if(!u->mode_select && u->transport==SW_UX_TRANSPORT_PAUSED &&
       fn(u) && play(u) &&
       (uint32_t)(now-u->pressed_at[SW_UX_BTN_FUNCTION])>=SW_UX_MODE_HOLD_MS &&
       (uint32_t)(now-u->pressed_at[SW_UX_BTN_PLAY])>=SW_UX_MODE_HOLD_MS) {
        u->mode_select=true; u->mode_select_confirm_armed=false;
        u->basic_slow_chord=false;
        u->pending_mode=u->mode; stop_momentary(u);
    }
}
bool sw_ux_button(sw_ux_t *u, sw_ux_button_t b, bool down, uint32_t now) {
    if(!u||!u->initialized||b<SW_UX_BTN_FUNCTION||b>=SW_UX_BUTTON_COUNT) return false;
    if(u->pressed[b]==down) return true;
    if(down) {
        u->pressed[b]=true; u->pressed_at[b]=now;
        int tr=track_for(b);
        if(u->mode_select) {
            if(b==SW_UX_BTN_VOL_UP) u->pending_mode=(sw_ux_mode_t)(u->pending_mode<4?u->pending_mode+1:1);
            else if(b==SW_UX_BTN_VOL_DOWN) u->pending_mode=(sw_ux_mode_t)(u->pending_mode>1?u->pending_mode-1:4);
            else if(tr>=0) u->pending_mode=(sw_ux_mode_t)(tr+1);
            else if(b==SW_UX_BTN_PLAY && u->mode_select_confirm_armed) {
                u->mode=u->pending_mode; u->mode_select=false; u->mode_confirm_release=true;
            }
            return true;
        }
        if(tr>=0) {
            if(u->mode==SW_UX_BASIC) {
                if(fn(u)) { u->gate_mask|=(uint8_t)(1u<<tr); u->gate_consumed_mask|=(uint8_t)(1u<<tr); }
                else u->track_solo_fired[tr]=false;
            } else if(u->track_select) {
                u->selected_track=(uint8_t)tr; u->track_select=false;
            } else if(fn(u)) {
                /* Track keys choose FX family; the effect is applied to the active stem. */
                u->effect_type[u->selected_track]=(sw_ux_fx_t)(tr+1);
                u->effect_active[u->selected_track]=true;
            }
            return true;
        }
        if(b==SW_UX_BTN_PLAY) {
            if(u->mode==SW_UX_BASIC && fn(u)) u->basic_slow_chord=true;
            if(u->mode!=SW_UX_BASIC && u->loop_latched) {
                u->loop_latched=false; u->loop_active=false; return true;
            }
            u->loop_moved=false;
            return true;
        }
        if(b==SW_UX_BTN_PREV || b==SW_UX_BTN_NEXT) {
            if(u->loop_active) { u->loop_offset+=(b==SW_UX_BTN_NEXT)?1:-1; u->loop_moved=true; }
            else if(fn(u)) { if(b==SW_UX_BTN_PREV) u->rew_active=true; else u->ff_active=true; }
            else if(u->mode!=SW_UX_BASIC) { if(b==SW_UX_BTN_PREV) u->rew_active=true; else u->ff_active=true; }
            return true;
        }
        if((b==SW_UX_BTN_VOL_UP||b==SW_UX_BTN_VOL_DOWN) && u->mode!=SW_UX_BASIC) {
            int d=b==SW_UX_BTN_VOL_UP?1:-1;
            if(u->loop_active) { int n=(int)u->loop_divider+d; if(n<0)n=0;if(n>7)n=7;u->loop_divider=(uint8_t)n; }
            else if(u->ff_active||u->rew_active) { int n=(int)u->playback_speed+d;if(n<0)n=0;if(n>7)n=7;u->playback_speed=(uint8_t)n; }
            else if(any_effect(u)) { int t=u->selected_track; int n=(int)u->effect_variation[t]+d;if(n<0)n=0;if(n>3)n=3;u->effect_variation[t]=(uint8_t)n; }
            return true;
        }
        return true;
    }

    int tr=track_for(b);
    if(u->mode_select && b==SW_UX_BTN_PLAY && !u->mode_confirm_release) {
        u->mode_select_confirm_armed=true; u->pressed[b]=false; return true;
    }
    if(u->mode_confirm_release && b==SW_UX_BTN_PLAY) {
        u->mode_confirm_release=false; u->pressed[b]=false; return true;
    }
    if(tr>=0) {
        uint8_t bit=(uint8_t)(1u<<tr);
        if(u->mode==SW_UX_BASIC) {
            if(u->gate_consumed_mask&bit) { u->gate_consumed_mask&=(uint8_t)~bit; u->gate_mask&=(uint8_t)~bit; }
            else if(u->gate_mask&bit) u->gate_mask&=(uint8_t)~bit;
            else if(u->track_solo_fired[tr]) u->solo_mask&=(uint8_t)~bit;
            else u->muted_mask^=bit;
        } else if(u->effect_active[u->selected_track] &&
                  !(u->effect_latched_mask&(1u<<u->selected_track)))
            u->effect_active[u->selected_track]=false;
    }
    if(b==SW_UX_BTN_PLAY) {
        if(u->mode==SW_UX_BASIC) {
            uint32_t held=(uint32_t)(now-u->pressed_at[b]);
            if(u->basic_slow_chord && held<SW_UX_MODE_HOLD_MS) u->slow_playback=!u->slow_playback;
            else if(held<SW_UX_HOLD_MS)
                u->transport=(u->transport==SW_UX_TRANSPORT_PLAYING)?SW_UX_TRANSPORT_PAUSED:SW_UX_TRANSPORT_PLAYING;
            u->loop_active=false; u->basic_slow_chord=false;
        } else if(!u->loop_latched) {
            uint32_t held=(uint32_t)(now-u->pressed_at[b]);
            if(u->loop_active) u->loop_active=false;
            else if(held<SW_UX_HOLD_MS)
                u->transport=(u->transport==SW_UX_TRANSPORT_PLAYING)?SW_UX_TRANSPORT_PAUSED:SW_UX_TRANSPORT_PLAYING;
        }
    }
    if(b==SW_UX_BTN_FUNCTION) {
        /* Gate is momentary: releasing either Function or its Track key stops it.
         * Keep gate_consumed_mask until the Track key is released so that a
         * Function-first release cannot fall through into a mute toggle. */
        if(u->mode==SW_UX_BASIC) u->gate_mask=0;
        if(u->mode!=SW_UX_BASIC && (u->effect_latched_mask&(1u<<u->selected_track))) {
            u->effect_latched_mask&=(uint8_t)~(1u<<u->selected_track);
            u->effect_active[u->selected_track]=false;
        } else if(u->mode!=SW_UX_BASIC && held_tracks(u)==0x0Fu) {
            u->effect_latched_mask=0;
            memset(u->effect_active,0,sizeof(u->effect_active));
        } else {
            bool action=u->loop_active||u->ff_active||u->rew_active||any_effect(u);
            if(action) {
                if(u->loop_active) u->loop_latched=true;
                if(u->ff_active) u->ff_latched=true;
                if(u->rew_active) u->rew_latched=true;
                for(unsigned i=0;i<SW_UX_TRACKS;i++) if(u->effect_active[i])
                    u->effect_latched_mask|=(uint8_t)(1u<<i);
            } else if(u->mode!=SW_UX_BASIC) {
                u->track_select=true;
            }
        }
    }
    if(b==SW_UX_BTN_PREV && u->rew_latched) { u->rew_latched=false;u->rew_active=false; }
    if(b==SW_UX_BTN_NEXT && u->ff_latched) { u->ff_latched=false;u->ff_active=false; }
    
    u->pressed[b]=false;
    if(b>=SW_UX_BTN_TRACK_0 && b<=SW_UX_BTN_TRACK_3) u->track_solo_fired[tr]=false;
    /* Releasing a volume key adjusts FF/REW speed or FX variation; it must not
       terminate the underlying momentary gesture while its initiating control
       (rocker, Function, Track, or Play) remains held. */
    if(!fn(u) && !play(u) && b!=SW_UX_BTN_VOL_UP && b!=SW_UX_BTN_VOL_DOWN)
        stop_momentary(u);
    return true;
}
uint8_t sw_ux_effective_track_mask(const sw_ux_t *u) {
    if(!u||!u->initialized) return 0;
    if(u->gate_mask) return u->gate_mask;
    if(u->solo_mask) return u->solo_mask;
    return (uint8_t)(0x0Fu & (uint8_t)~u->muted_mask);
}
void sw_ux_led_state(const sw_ux_t *u, sw_ux_leds_t *l) {
    if (!l) return;
    memset(l, 0, sizeof(*l));
    if (!u || !u->initialized) return;
    l->mode_select=u->mode_select;l->track_select=u->track_select;
    l->loop_active=u->loop_active;l->slow_playback=u->slow_playback;
    if(u->mode_select) l->top_led_mask=(uint8_t)(1u<<(u->pending_mode-1u));
    else if(u->track_select) l->top_led_mask=0x0Fu;
    else l->top_led_mask=(uint8_t)(1u<<u->selected_track);
    if(u->loop_active) l->side_led_mask=(uint8_t)(1u<<(u->loop_divider>3?3:u->loop_divider));
    else if(u->ff_active||u->rew_active) l->side_led_mask=(uint8_t)(1u<<(u->playback_speed>3?3:u->playback_speed));
}
