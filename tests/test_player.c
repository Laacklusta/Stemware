#include "stemware/player.h"
#include <assert.h>
int main(void){
 sw_player_t p;assert(sw_player_init(&p,100u));
 assert(sw_player_transport(&p)==SW_TRANSPORT_STOPPED);
 assert(sw_player_command(&p,SW_PLAYER_PLAY,1000u));
 sw_player_tick(&p,1050u);assert(p.output_gain_q15>16000u&&p.output_gain_q15<17000u);
 uint16_t half=p.output_gain_q15;
 assert(sw_player_command(&p,SW_PLAYER_PAUSE,1050u));
 sw_player_tick(&p,1050u);assert(p.output_gain_q15==half);
 sw_player_tick(&p,1150u);assert(sw_player_transport(&p)==SW_TRANSPORT_PAUSED);
 assert(p.output_gain_q15==0u);
 assert(sw_player_command(&p,SW_PLAYER_TOGGLE,1200u));
 sw_player_tick(&p,1300u);assert(sw_player_transport(&p)==SW_TRANSPORT_PLAYING);
 assert(p.output_gain_q15==SW_GAIN_Q15_MAX);

 /* Normal fader output; tap-to-mute persists independently of solo. */
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,false,false));
 assert(sw_player_stem_output_gain(&p,0u)==SW_GAIN_Q15_MAX);
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,true,false));
 assert(sw_player_stem_output_gain(&p,0u)==0u);

 /* A held solo temporarily overrides mute, including for a muted stem. */
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,true,true));
 assert(sw_player_stem_output_gain(&p,0u)==SW_GAIN_Q15_MAX);
 assert(sw_player_stem_output_gain(&p,1u)==0u);

 /* Releasing solo restores the pre-existing mute; toggling back on restores
  * the unchanged fader level. */
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,true,false));
 assert(sw_player_stem_output_gain(&p,0u)==0u);
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX,false,false));
 assert(sw_player_stem_output_gain(&p,0u)==SW_GAIN_Q15_MAX);

 /* Fader level is also preserved across a solo of a muted stem. */
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX/2u,true,true));
 assert(sw_player_stem_output_gain(&p,0u)==SW_GAIN_Q15_MAX/2u);
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX/2u,true,false));
 assert(sw_player_stem_output_gain(&p,0u)==0u);
 assert(sw_player_set_stem(&p,0u,SW_GAIN_Q15_MAX/2u,false,false));
 assert(sw_player_stem_output_gain(&p,0u)==SW_GAIN_Q15_MAX/2u);

 assert(sw_player_command(&p,SW_PLAYER_PAUSE,1400u));
 sw_player_tick(&p,1500u);assert(sw_player_transport(&p)==SW_TRANSPORT_PAUSED);
 assert(p.output_gain_q15==0u);
 return 0;
}
