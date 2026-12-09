#include "stemware/guardian.h"
#include <assert.h>
#include <stdint.h>
typedef struct { unsigned feeds,faults,reboots; } fake_platform_t;
static void feed(void*p){((fake_platform_t*)p)->feeds++;}
static void record(void*p,sw_guardian_fault_t f,uint32_t n){fake_platform_t*x=p;(void)n;assert(f==SW_GUARDIAN_FAULT_SERVICE_TIMEOUT);x->faults++;}
static void reboot(void*p){((fake_platform_t*)p)->reboots++;}
int main(void){
 fake_platform_t fake={0}; sw_guardian_t g;
 const sw_guardian_ops_t ops={.context=&fake,.feed_watchdog=feed,.record_fault=record,.request_reboot=reboot};
 assert(sw_guardian_init(&g,&ops,SW_GUARDIAN_AUDIO|SW_GUARDIAN_APP|SW_GUARDIAN_CONTROLS,100u,1000u));
 sw_guardian_poll(&g,1050u); assert(fake.feeds==1u);
 assert(sw_guardian_report(&g,SW_GUARDIAN_AUDIO,1100u)); assert(sw_guardian_report(&g,SW_GUARDIAN_APP,1100u)); assert(sw_guardian_report(&g,SW_GUARDIAN_CONTROLS,1100u));
 sw_guardian_poll(&g,1150u); assert(fake.feeds==2u);
 sw_guardian_poll(&g,1200u); assert(fake.feeds==2u); assert(fake.faults==1u); assert(fake.reboots==1u);
 assert(sw_guardian_fault_service(&g)==SW_GUARDIAN_AUDIO); assert(sw_guardian_fault_time(&g)==1200u);
 sw_guardian_poll(&g,1300u); assert(fake.feeds==2u); assert(fake.reboots==1u); return 0;
}