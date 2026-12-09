#include "stemware/player.h"
#include <assert.h>
int main(void){
 sw_player_t p;assert(sw_player_init(&p,100u));
 assert(sw_player_transport(&p)==SW_TRANSPORT_STOPPED);
 assert(sw_player_command(&p,SW_PLAYER_PLAY,1000u));
 sw_player_tick(&p,1050u);assert(p.output_gain_q15>16000u&&p.output_gain_q15<17000u);
 sw_player_tick(&p,1100u);assert(sw_player_transport(&p)==SW_TRANSPORT_PLAYING);
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,false,true));
 assert(sw_player_stem_output_gain(&p,0u)==SW_GAIN_Q15_MAX);
 assert(sw_player_stem_output_gain(&p,1u)==0u);
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,true,true));
 assert(sw_player_stem_output_gain(&p,0u)==0u);
 assert(sw_player_command(&p,SW_PLAYER_PAUSE,1200u));
 sw_player_tick(&p,1300u);assert(sw_player_transport(&p)==SW_TRANSPORT_PAUSED);
 assert(p.output_gain_q15==0u);
 assert(sw_player_command(&p,SW_PLAYER_TOGGLE,1400u));
 sw_player_tick(&p,1500u);assert(sw_player_transport(&p)==SW_TRANSPORT_PLAYING);
 return 0;
}