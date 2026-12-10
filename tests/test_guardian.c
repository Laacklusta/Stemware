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
 /* Deadline subtraction must remain correct when the 32-bit uptime counter
  * wraps. Reports on either side of wrap refresh only their own service. */
 fake_platform_t wrap_fake={0}; sw_guardian_t wrap_guardian;
 const sw_guardian_ops_t wrap_ops={.context=&wrap_fake,.feed_watchdog=feed,
   .record_fault=record,.request_reboot=reboot};
 assert(sw_guardian_init(&wrap_guardian,&wrap_ops,
   SW_GUARDIAN_AUDIO|SW_GUARDIAN_APP,32u,0xFFFFFFF0u));
 assert(!sw_guardian_report(&wrap_guardian,
   SW_GUARDIAN_AUDIO|SW_GUARDIAN_APP,0xFFFFFFF1u));
 assert(!sw_guardian_report(&wrap_guardian,SW_GUARDIAN_CONTROLS,0xFFFFFFF1u));
 assert(sw_guardian_report(&wrap_guardian,SW_GUARDIAN_AUDIO,0xFFFFFFF8u));
 assert(sw_guardian_report(&wrap_guardian,SW_GUARDIAN_APP,0x00000005u));
 sw_guardian_poll(&wrap_guardian,0x0000000Fu);
 assert(wrap_fake.feeds==1u&&wrap_fake.reboots==0u);
 sw_guardian_poll(&wrap_guardian,0x00000018u);
 assert(wrap_fake.feeds==1u&&wrap_fake.faults==1u&&wrap_fake.reboots==1u);
 assert(sw_guardian_fault_service(&wrap_guardian)==SW_GUARDIAN_AUDIO);
 assert(sw_guardian_fault_time(&wrap_guardian)==0x00000018u);

 /* A required service that never reports progress must time out from init. */
 fake_platform_t missing_fake={0}; sw_guardian_t missing_guardian;
 assert(sw_guardian_init(&missing_guardian,&wrap_ops,
   SW_GUARDIAN_STORAGE,10u,100u));
 missing_guardian.ops.context=&missing_fake;
 sw_guardian_poll(&missing_guardian,109u);
 assert(missing_fake.feeds==1u&&missing_fake.reboots==0u);
 sw_guardian_poll(&missing_guardian,110u);
 assert(missing_fake.feeds==1u&&missing_fake.faults==1u&&missing_fake.reboots==1u);
 assert(sw_guardian_fault_service(&missing_guardian)==SW_GUARDIAN_STORAGE);

 sw_guardian_poll(&g,1300u); assert(fake.feeds==2u); assert(fake.reboots==1u); return 0;
}