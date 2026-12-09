#ifndef STEMWARE_PLAYER_H
#define STEMWARE_PLAYER_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SW_PLAYER_STEM_COUNT 4u
#define SW_GAIN_Q15_MAX 32767u
typedef enum { SW_TRANSPORT_STOPPED=0, SW_TRANSPORT_PLAYING, SW_TRANSPORT_PAUSE_RAMP, SW_TRANSPORT_PAUSED, SW_TRANSPORT_RESUME_RAMP } sw_transport_state_t;
typedef enum { SW_PLAYER_PLAY=0, SW_PLAYER_PAUSE, SW_PLAYER_STOP, SW_PLAYER_TOGGLE } sw_player_command_t;
typedef struct { uint16_t gain_q15; bool muted; bool solo; } sw_stem_control_t;
typedef struct {
    sw_transport_state_t transport;
    sw_stem_control_t stems[SW_PLAYER_STEM_COUNT];
    uint16_t master_gain_q15;
    uint16_t output_gain_q15;
    uint16_t transition_initial_gain_q15;
    uint32_t transition_started_ms;
    uint32_t transition_duration_ms;
    bool initialized;
} sw_player_t;
/* transition_duration_ms is a measured/configured envelope duration. It does
 * not implement the original tape-pitch DSP; that remains a separate engine. */
bool sw_player_init(sw_player_t *player, uint32_t transition_duration_ms);
bool sw_player_command(sw_player_t *player, sw_player_command_t command, uint32_t now_ms);
void sw_player_tick(sw_player_t *player, uint32_t now_ms);
bool sw_player_set_stem(sw_player_t *player, uint8_t stem, uint16_t gain_q15, bool muted, bool solo);
bool sw_player_set_master_gain(sw_player_t *player, uint16_t gain_q15);
uint16_t sw_player_stem_output_gain(const sw_player_t *player, uint8_t stem);
sw_transport_state_t sw_player_transport(const sw_player_t *player);
#ifdef __cplusplus
}
#endif
#endif
