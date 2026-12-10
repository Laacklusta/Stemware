#include "stemware/player.h"
#include <stddef.h>
static uint16_t scale_q15(uint16_t a,uint16_t b){return (uint16_t)(((uint32_t)a*(uint32_t)b)/SW_GAIN_Q15_MAX);}
static void begin_ramp(sw_player_t*p,sw_transport_state_t state,uint32_t now){p->transition_initial_gain_q15=p->output_gain_q15;p->transport=state;p->transition_started_ms=now;}
bool sw_player_init(sw_player_t*p,uint32_t duration){
 if(p==NULL||duration==0u)return false;
 p->transport=SW_TRANSPORT_STOPPED;p->master_gain_q15=SW_GAIN_Q15_MAX;p->output_gain_q15=0u;
 p->transition_started_ms=0u;p->transition_duration_ms=duration;p->transition_initial_gain_q15=0u;p->initialized=true;
 for(uint8_t i=0u;i<SW_PLAYER_STEM_COUNT;i++){p->stems[i].gain_q15=SW_GAIN_Q15_MAX;p->stems[i].muted=false;p->stems[i].solo=false;}
 return true;
}
bool sw_player_command(sw_player_t*p,sw_player_command_t cmd,uint32_t now){
 if(p==NULL||!p->initialized)return false;
 if(cmd==SW_PLAYER_TOGGLE)cmd=(p->transport==SW_TRANSPORT_PLAYING||p->transport==SW_TRANSPORT_RESUME_RAMP)?SW_PLAYER_PAUSE:SW_PLAYER_PLAY;
 switch(cmd){
 case SW_PLAYER_PLAY:
  if(p->transport==SW_TRANSPORT_PLAYING||p->transport==SW_TRANSPORT_RESUME_RAMP)return true;
  begin_ramp(p,SW_TRANSPORT_RESUME_RAMP,now);return true;
 case SW_PLAYER_PAUSE:
  if(p->transport==SW_TRANSPORT_PAUSED||p->transport==SW_TRANSPORT_PAUSE_RAMP||p->transport==SW_TRANSPORT_STOPPED)return true;
  begin_ramp(p,SW_TRANSPORT_PAUSE_RAMP,now);return true;
 case SW_PLAYER_STOP:
  p->transport=SW_TRANSPORT_STOPPED;p->output_gain_q15=0u;p->transition_started_ms=now;return true;
 default:return false;
 }
}
void sw_player_tick(sw_player_t*p,uint32_t now){
 if(p==NULL||!p->initialized)return;
 if(p->transport!=SW_TRANSPORT_PAUSE_RAMP&&p->transport!=SW_TRANSPORT_RESUME_RAMP)return;
 uint32_t elapsed=(uint32_t)(now-p->transition_started_ms);
 if(elapsed>=p->transition_duration_ms){
  if(p->transport==SW_TRANSPORT_PAUSE_RAMP){p->output_gain_q15=0u;p->transport=SW_TRANSPORT_PAUSED;}
  else{p->output_gain_q15=SW_GAIN_Q15_MAX;p->transport=SW_TRANSPORT_PLAYING;}
  return;
 }
 uint32_t fraction=(uint32_t)(((uint64_t)elapsed*SW_GAIN_Q15_MAX)/p->transition_duration_ms);
 int32_t target=(p->transport==SW_TRANSPORT_PAUSE_RAMP)?0:(int32_t)SW_GAIN_Q15_MAX;
 int32_t delta=target-(int32_t)p->transition_initial_gain_q15;
 int32_t value=(int32_t)p->transition_initial_gain_q15+(delta*(int32_t)fraction)/(int32_t)SW_GAIN_Q15_MAX;
 p->output_gain_q15=(uint16_t)value;
}
bool sw_player_set_stem(sw_player_t*p,uint8_t stem,uint16_t gain,bool muted,bool solo){
 if(p==NULL||!p->initialized||stem>=SW_PLAYER_STEM_COUNT||gain>SW_GAIN_Q15_MAX)return false;
 p->stems[stem].gain_q15=gain;p->stems[stem].muted=muted;p->stems[stem].solo=solo;return true;
}
bool sw_player_set_master_gain(sw_player_t*p,uint16_t gain){
 if(p==NULL||!p->initialized||gain>SW_GAIN_Q15_MAX)return false;
 p->master_gain_q15=gain;return true;
}
uint16_t sw_player_stem_output_gain(const sw_player_t*p,uint8_t stem){
 if(p==NULL||!p->initialized||stem>=SW_PLAYER_STEM_COUNT)return 0u;
 bool any_solo=false;
 for(uint8_t i=0u;i<SW_PLAYER_STEM_COUNT;i++){if(p->stems[i].solo)any_solo=true;}
 const sw_stem_control_t*s=&p->stems[stem];
 /* A held solo temporarily overrides that stem's latched mute. On release,
  * the unchanged mute flag takes effect again; fader/master gains are never
  * modified by either gesture. */
 if((any_solo&&!s->solo)||(!any_solo&&s->muted))return 0u;
 return scale_q15(scale_q15(s->gain_q15,p->master_gain_q15),p->output_gain_q15);
}
sw_transport_state_t sw_player_transport(const sw_player_t*p){return p!=NULL&&p->initialized?p->transport:SW_TRANSPORT_STOPPED;}
