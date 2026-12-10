#include "marisko_emmc.h"
#include "emmc.h"
#include "stemware/storage_mode.h"
#include <string.h>

static sw_marisko_watchdog_feed_fn g_watchdog_feed_hook;
static sw_marisko_progress_fn g_progress_hook;

void sw_marisko_emmc_set_watchdog_feed_hook(sw_marisko_watchdog_feed_fn hook)
{
    g_watchdog_feed_hook = hook;
}

void sw_marisko_emmc_watchdog_feed(void)
{
    if (g_watchdog_feed_hook != NULL) g_watchdog_feed_hook();
}

void sw_marisko_emmc_set_progress_hook(sw_marisko_progress_fn hook)
{
    g_progress_hook = hook;
}

void sw_marisko_emmc_progress(void)
{
    if (g_progress_hook != NULL) g_progress_hook();
}

static bool io_read(void *ctx,uint32_t b,uint8_t d[512]){(void)ctx;return emmc_read_block(b,d);}
static bool io_write(void *ctx,uint32_t b,const uint8_t d[512]){(void)ctx;return emmc_write_block(b,d);}
static bool io_mb(void *ctx,uint32_t b,uint32_t n){(void)ctx;return emmc_write_multi_begin(b,n);}
static bool io_mw(void *ctx,const uint8_t d[512]){(void)ctx;return emmc_write_multi_block(d);}
static bool io_me(void *ctx){(void)ctx;return emmc_write_multi_end();}
static bool io_flush(void *ctx){(void)ctx;return emmc_cache_flush();}
static uint32_t io_capacity(void *ctx){(void)ctx;return emmc_capacity_blocks();}
static void io_lock(void *ctx){(void)ctx;emmc_bus_lock();}
static void io_unlock(void *ctx){(void)ctx;emmc_bus_unlock();}

/* Classify the live media before exposing it to the SP1F catalog code.
 * This is strictly read-only. Stock TE, blank, corrupt and unknown media
 * are rejected here; none may be initialized, formatted or "repaired" by
 * the Marisko-compatible runtime. */
static sw_storage_mode_t classify_live_media(uint32_t *te_sectors)
{
    return sw_storage_classify(io_read, NULL, emmc_capacity_blocks(), te_sectors);
}

bool sw_marisko_emmc_init(sw_marisko_emmc_t *s)
{
    if(!s)return false;
    memset(s,0,sizeof(*s));
    if(!emmc_init()){emmc_power_down();return false;}

    uint32_t te_sectors = 0u;
    const sw_storage_mode_t mode = classify_live_media(&te_sectors);
    (void)te_sectors;
    if(mode != SW_STORAGE_MODE_SP1F_V3){
        /* Preserve stock TE/unknown/blank/corrupt libraries for a future
         * explicit mode-specific runtime. Never fall through to SP1F. */
        emmc_power_down();
        return false;
    }

    const sw_sp1_block_io_t io={.context=s,.read_block=io_read,.write_block=io_write,
      .multi_begin=io_mb,.multi_write=io_mw,.multi_end=io_me,.flush=io_flush,
      .capacity_blocks=io_capacity,.lock=io_lock,.unlock=io_unlock};
    if(!sw_sp1_disk_init(&s->disk,&io)){emmc_power_down();return false;}
    sw_sp1_disk_header_t h;
    if(!sw_sp1_disk_read_header(&s->disk,&h) ||
       h.next_free_block>emmc_capacity_blocks()){
        /* Never initialize or rewrite an unrecognized on-disk layout. */
        emmc_power_down();return false;
    }
    s->initialized=true;
    return true;
}
void sw_marisko_emmc_deinit(sw_marisko_emmc_t *s)
{
    if(!s)return;
    if(s->initialized){
        if(emmc_write_multi_active())(void)emmc_write_multi_end();
        (void)emmc_cache_flush();
        emmc_power_down();
    }
    memset(s,0,sizeof(*s));
}
bool sw_marisko_emmc_upload_ops(sw_marisko_emmc_t *s,sw_marisko_upload_ops_t *ops)
{
    if(!s||!ops||!s->initialized)return false;
    *ops=sw_sp1_disk_upload_ops(&s->disk);
    return true;
}
