#ifndef STEMWARE_UX_H
#define STEMWARE_UX_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SW_UX_TRACKS 4u
#define SW_UX_HOLD_MS 250u
#define SW_UX_MODE_HOLD_MS 1800u

typedef enum { SW_UX_BASIC=1, SW_UX_ADVANCED=2, SW_UX_ADVANCED_PO=3, SW_UX_ADVANCED_MIDI=4 } sw_ux_mode_t;
typedef enum { SW_UX_FX_NONE=0, SW_UX_FX_FILTER, SW_UX_FX_CHORUS_DELAY, SW_UX_FX_DISTORTION, SW_UX_FX_GATE } sw_ux_fx_t;
typedef enum { SW_UX_BTN_FUNCTION=0, SW_UX_BTN_PLAY, SW_UX_BTN_VOL_UP, SW_UX_BTN_VOL_DOWN, SW_UX_BTN_PREV, SW_UX_BTN_NEXT, SW_UX_BTN_TRACK_0, SW_UX_BTN_TRACK_1, SW_UX_BTN_TRACK_2, SW_UX_BTN_TRACK_3, SW_UX_BUTTON_COUNT } sw_ux_button_t;
typedef enum { SW_UX_TRANSPORT_PAUSED=0, SW_UX_TRANSPORT_PLAYING } sw_ux_transport_t;
typedef struct {
    sw_ux_mode_t mode, pending_mode;
    sw_ux_transport_t transport;
    uint8_t selected_track, loop_divider, playback_speed;
    uint8_t muted_mask, solo_mask, effect_latched_mask, gate_mask, gate_consumed_mask;
    int8_t loop_offset;
    bool mode_select_confirm_armed, mode_confirm_release, basic_slow_chord;
    uint8_t effect_variation[SW_UX_TRACKS];
    sw_ux_fx_t effect_type[SW_UX_TRACKS];
    bool pressed[SW_UX_BUTTON_COUNT];
    uint32_t pressed_at[SW_UX_BUTTON_COUNT];
    bool track_solo_fired[SW_UX_TRACKS];
    bool slow_playback, track_select, mode_select;
    bool loop_active, loop_latched, loop_moved;
    bool ff_active, rew_active, ff_latched, rew_latched;
    bool effect_active[SW_UX_TRACKS];
    bool initialized;
} sw_ux_t;

typedef struct {
    uint8_t top_led_mask, side_led_mask;
    bool mode_select, track_select, loop_active, slow_playback;
} sw_ux_leds_t;

bool sw_ux_init(sw_ux_t *ux, sw_ux_mode_t initial_mode);
void sw_ux_set_transport(sw_ux_t *ux, sw_ux_transport_t state);
bool sw_ux_button(sw_ux_t *ux, sw_ux_button_t button, bool pressed, uint32_t now_ms);
void sw_ux_tick(sw_ux_t *ux, uint32_t now_ms);
void sw_ux_led_state(const sw_ux_t *ux, sw_ux_leds_t *leds);
uint8_t sw_ux_effective_track_mask(const sw_ux_t *ux);
#ifdef __cplusplus
}
#endif
#endif
