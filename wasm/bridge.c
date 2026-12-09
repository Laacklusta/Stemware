#include "stemware/player.h"
#include "stemware/guardian.h"
#include <stdint.h>
#include <stdbool.h>

static sw_player_t player;
static sw_guardian_t guardian;
static uint32_t watchdog_feeds, fault_count, reboot_requests;
static uint32_t required = SW_GUARDIAN_AUDIO | SW_GUARDIAN_STORAGE | SW_GUARDIAN_APP;
static bool healthy[3] = {true,true,true};

static void feed(void *ctx) { (void)ctx; watchdog_feeds++; }
static void fault(void *ctx, sw_guardian_fault_t f, uint32_t t) { (void)ctx;(void)f;(void)t;fault_count++; }
static void reboot(void *ctx) { (void)ctx;reboot_requests++; }

int sw_web_init(uint32_t ramp_ms, uint32_t timeout_ms, uint32_t now) {
 watchdog_feeds=fault_count=reboot_requests=0;
 sw_guardian_ops_t ops={0,feed,fault,reboot};
 return sw_player_init(&player,ramp_ms) &&
 sw_guardian_init(&guardian,&ops,required,timeout_ms,now);
}
int sw_web_command(int cmd,uint32_t now) { return sw_player_command(&player,(sw_player_command_t)cmd,now); }
void sw_web_tick(uint32_t now) { sw_player_tick(&player,now); }
int sw_web_set_stem(int i,uint32_t gain,int muted,int solo) {
 if(gain>SW_GAIN_Q15_MAX)return 0;
 return sw_player_set_stem(&player,(uint8_t)i,(uint16_t)gain,muted!=0,solo!=0);
}
int sw_web_set_master(uint32_t gain) { return gain<=SW_GAIN_Q15_MAX && sw_player_set_master_gain(&player,(uint16_t)gain); }
uint32_t sw_web_stem_gain(int i) { return sw_player_stem_output_gain(&player,(uint8_t)i); }
uint32_t sw_web_output_gain(void) { return player.output_gain_q15; }
uint32_t sw_web_transport(void) { return (uint32_t)sw_player_transport(&player); }
void sw_web_report(int service,uint32_t now) { (void)sw_guardian_report(&guardian,(uint32_t)service,now); }
void sw_web_guardian_poll(uint32_t now) { sw_guardian_poll(&guardian,now); }
uint32_t sw_web_feeds(void) { return watchdog_feeds; }
uint32_t sw_web_faults(void) { return fault_count; }
uint32_t sw_web_reboots(void) { return reboot_requests; }
uint32_t sw_web_fault_service(void) { return sw_guardian_fault_service(&guardian); }
