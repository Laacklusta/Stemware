#include "stemware/sp1_disk.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

#define BLOCKS 64u
typedef struct {
    uint8_t bytes[BLOCKS][512];       /* card-visible write cache */
    uint8_t durable[BLOCKS][512];     /* NAND state after successful flush */
    uint32_t capacity;
    uint32_t lock_depth;
    uint32_t flushes;
    uint32_t fail_flush_at;
    bool session;
    uint32_t session_next;
    uint32_t session_left;
} fake_emmc_t;

static bool rd(void *ctx,uint32_t b,uint8_t d[512])
{
    fake_emmc_t *f=ctx;if(b>=f->capacity)return false;memcpy(d,f->bytes[b],512);return true;
}
static bool wr(void *ctx,uint32_t b,const uint8_t d[512])
{
    fake_emmc_t *f=ctx;if(b>=f->capacity)return false;memcpy(f->bytes[b],d,512);return true;
}
static bool mb(void *ctx,uint32_t b,uint32_t n)
{
    fake_emmc_t *f=ctx;if(f->session||b>=f->capacity||n>f->capacity-b)return false;
    f->session=true;f->session_next=b;f->session_left=n;return true;
}
static bool mw(void *ctx,const uint8_t d[512])
{
    fake_emmc_t *f=ctx;if(!f->session||!f->session_left)return false;
    memcpy(f->bytes[f->session_next++],d,512);f->session_left--;return true;
}
static bool me(void *ctx)
{
    fake_emmc_t *f=ctx;if(!f->session)return false;f->session=false;return true;
}
static bool flush(void *ctx)
{
    fake_emmc_t *f=ctx;
    f->flushes++;
    if(f->fail_flush_at!=0u && f->flushes==f->fail_flush_at){
        f->fail_flush_at=0u;
        return false;
    }
    memcpy(f->durable,f->bytes,sizeof(f->bytes));
    return true;
}
static uint32_t cap(void *ctx){return ((fake_emmc_t*)ctx)->capacity;}
static void lock(void *ctx){((fake_emmc_t*)ctx)->lock_depth++;}
static void unlock(void *ctx){fake_emmc_t*f=ctx;assert(f->lock_depth);f->lock_depth--;}

static void make_disk(fake_emmc_t *f,sw_sp1_disk_t *d)
{
    f->capacity=BLOCKS;
    sw_sp1_disk_header_t h={0};
    h.magic=SW_SP1_DISK_MAGIC;h.version=SW_SP1_DISK_VERSION;
    h.next_free_block=SW_SP1_DISK_DATA_START;
    memcpy(f->bytes[0],&h,512);
    memcpy(f->durable,f->bytes,sizeof(f->bytes));
    sw_sp1_block_io_t io={.context=f,.read_block=rd,.write_block=wr,
      .multi_begin=mb,.multi_write=mw,.multi_end=me,.flush=flush,
      .capacity_blocks=cap,.lock=lock,.unlock=unlock};
    assert(sw_sp1_disk_init(d,&io));
}
int main(void)
{
    fake_emmc_t f={0};sw_sp1_disk_t d;make_disk(&f,&d);
    sw_sp1_disk_header_t h;
    assert(sw_sp1_disk_read_header(&d,&h));
    assert(h.song_count==0u&&h.next_free_block==9u);

    /* SP1F v3 allocates a four-stem level tail after audio. Validate the
     * complete extent, not only the audio range, using overflow-safe math. */
    assert(sw_sp1_disk_v3_level_blocks(1u) == 1u);
    assert(sw_sp1_disk_v3_level_blocks(16u) == 1u);
    assert(sw_sp1_disk_v3_level_blocks(17u) == 1u);
    assert(sw_sp1_disk_v3_level_blocks(2048u) == 1u);
    assert(sw_sp1_disk_v3_level_blocks(2049u) == 2u);
    assert(sw_sp1_disk_v3_level_blocks(200000u) == 98u); /* disk tail is not RAM-capped */
    assert(sw_sp1_disk_v3_extent_valid(9u, 2u, 12u, BLOCKS));
    assert(!sw_sp1_disk_v3_extent_valid(9u, 2u, 11u, BLOCKS));
    assert(!sw_sp1_disk_v3_extent_valid(8u, 2u, 12u, BLOCKS));
    assert(!sw_sp1_disk_v3_extent_valid(9u, 0u, 12u, BLOCKS));
    assert(!sw_sp1_disk_v3_extent_valid(9u, 2u, 12u, 10u));
    assert(!sw_sp1_disk_v3_extent_valid(UINT32_MAX - 1u, UINT32_MAX,
                                        UINT32_MAX, UINT32_MAX));

    uint8_t raw_header[512], raw_catalog[512];
    assert(sw_sp1_disk_read_raw_header(&d,raw_header));
    assert(memcmp(raw_header,&h,512u)==0);
    assert(sw_sp1_disk_read_catalog_block(&d,0u,raw_catalog));
    assert(raw_catalog[0]==0u);

    sw_marisko_upload_ops_t ops=sw_sp1_disk_upload_ops(&d);
    sw_marisko_upload_t up;uint8_t name[24]="disk song";
    uint8_t block[3][512];memset(block,0x5A,sizeof(block));
    assert(!sw_marisko_upload_begin(&up,&ops,name,2u,0u));
    assert(!sw_marisko_upload_begin(&up,&ops,name,2u,2u));
    assert(sw_marisko_upload_begin(&up,&ops,name,2u,1u));
    assert(up.song_index==0u&&up.start_block==9u&&up.total_blocks==3u);

    /* A reservation is RAM-only. A reboot during upload must see the old
     * allocator and an empty catalog, not a partially uploaded song. */
    fake_emmc_t power_cut=f;
    memcpy(power_cut.bytes,power_cut.durable,sizeof(power_cut.bytes));
    sw_sp1_block_io_t reboot_io=d.io;
    reboot_io.context=&power_cut;
    sw_sp1_disk_t rebooted;
    assert(sw_sp1_disk_init(&rebooted,&reboot_io));
    assert(sw_sp1_disk_read_header(&rebooted,&h));
    assert(h.song_count==0u&&h.next_free_block==9u);
    sw_sp1_disk_song_t hidden;
    assert(sw_sp1_disk_read_song(&rebooted,0u,&hidden));
    assert(hidden.name[0]==0);

    assert(sw_marisko_upload_multiblock(&up,&block[0][0],1u));
    assert(sw_marisko_upload_multiblock(&up,&block[0][0],2u));
    assert(sw_sp1_disk_read_song(&d,0u,&hidden));
    assert(hidden.name[0]==0); /* still hidden until commit */

    /* Simulate a reset after the data blocks were accepted but before commit.
     * Reopening the same media must still show the old header and no song. */
    fake_emmc_t after_data_cut=f;
    memcpy(after_data_cut.bytes,after_data_cut.durable,sizeof(after_data_cut.bytes));
    sw_sp1_block_io_t after_data_io=d.io;
    after_data_io.context=&after_data_cut;
    sw_sp1_disk_t after_data_reset;
    assert(sw_sp1_disk_init(&after_data_reset,&after_data_io));
    assert(sw_sp1_disk_read_header(&after_data_reset,&h));
    assert(h.song_count==0u&&h.next_free_block==9u);
    assert(sw_sp1_disk_read_song(&after_data_reset,0u,&hidden));
    assert(hidden.name[0]==0);

    assert(sw_marisko_upload_commit(&up));
    assert(f.flushes==3u&&f.lock_depth==0u);
    assert(sw_sp1_disk_read_header(&d,&h));
    assert(h.song_count==1u&&h.next_free_block==12u);
    sw_sp1_disk_song_t song;
    assert(sw_sp1_disk_read_song(&d,0u,&song));
    assert(strcmp(song.name,"disk song")==0);
    assert(song.block_start==9u&&song.block_count==2u);

    /* Catalog extents are untrusted: reject underflow, zero-length and
     * allocator/capacity overruns before callers can read song data. */
    sw_sp1_disk_song_t valid_song = song;
    song.block_start = 8u;
    song.block_count = 1u;
    memcpy(f.bytes[1], &song, sizeof(song));
    assert(!sw_sp1_disk_read_song(&d, 0u, &hidden));
    song = valid_song;
    song.block_count = 0u;
    memcpy(f.bytes[1], &song, sizeof(song));
    assert(!sw_sp1_disk_read_song(&d, 0u, &hidden));
    song = valid_song;
    song.block_start = 11u;
    song.block_count = 2u; /* audio itself exceeds committed next_free_block (12) */
    memcpy(f.bytes[1], &song, sizeof(song));
    assert(!sw_sp1_disk_read_song(&d, 0u, &hidden));
    song = valid_song;
    song.block_start = 10u;
    song.block_count = 2u; /* audio fits, but the required VU tail does not */
    memcpy(f.bytes[1], &song, sizeof(song));
    assert(!sw_sp1_disk_read_song(&d, 0u, &hidden));
    song = valid_song;
    song.block_start = 63u;
    song.block_count = 2u; /* exceeds the committed allocator */
    memcpy(f.bytes[1], &song, sizeof(song));
    assert(!sw_sp1_disk_read_song(&d, 0u, &hidden));

    /* A corrupt header allocator beyond the physical eMMC capacity must
     * also fail, even when the catalog extent is inside that claimed range. */
    sw_sp1_disk_header_t valid_header = h;
    h.next_free_block = BLOCKS + 1u;
    memcpy(f.bytes[0], &h, sizeof(h));
    assert(!sw_sp1_disk_read_header(&d, &h));
    song = valid_song;
    song.block_start = BLOCKS - 1u;
    song.block_count = 1u;
    memcpy(f.bytes[1], &song, sizeof(song));
    assert(!sw_sp1_disk_read_song(&d, 0u, &hidden));
    memcpy(f.bytes[0], &valid_header, sizeof(valid_header));
    memcpy(f.bytes[1], &valid_song, sizeof(valid_song));
    assert(sw_sp1_disk_read_song(&d, 0u, &hidden));
    assert(strcmp(hidden.name, "disk song") == 0);

    assert(sw_sp1_disk_read_catalog_block(&d,0u,raw_catalog));
    assert(memcmp(raw_catalog,"disk song",9u)==0);

    /* A reused hole is revalidated at commit. If another writer has occupied
     * it since reservation, a failed commit must not erase that other entry. */
    assert(sw_sp1_disk_remove_song(&d,0u));
    assert(sw_marisko_upload_begin(&up,&ops,name,1u,1u));
    assert(up.song_index==0u&&up.start_block==12u);
    sw_sp1_disk_song_t competing={0};
    memcpy(competing.name,"other writer",12u);
    competing.block_start=9u;
    competing.block_count=2u;
    memcpy(f.bytes[1],&competing,sizeof(competing));
    assert(sw_marisko_upload_multiblock(&up,&block[0][0],1u));
    assert(!sw_marisko_upload_commit(&up));
    assert(sw_sp1_disk_read_song(&d,0u,&song));
    assert(strcmp(song.name,"other writer")==0);
    assert(f.lock_depth==0u);

    /* Aborting an in-RAM reservation writes no catalog or allocator data. */
    assert(sw_marisko_upload_begin(&up,&ops,name,1u,1u));
    assert(up.song_index==1u&&up.start_block==12u);
    sw_marisko_upload_abort(&up);
    assert(sw_sp1_disk_read_header(&d,&h));
    assert(h.song_count==1u&&h.next_free_block==12u);
    assert(sw_sp1_disk_read_song(&d,1u,&song));
    assert(song.name[0]==0);
    assert(sw_marisko_upload_begin(&up,&ops,name,1u,1u));
    assert(up.song_index==1u&&up.start_block==12u);
    sw_marisko_upload_abort(&up);

    /* If catalog publication is not durable, cleanup clears it before
     * rolling the allocator back. */
    assert(sw_marisko_upload_begin(&up,&ops,name,1u,1u));
    assert(sw_marisko_upload_multiblock(&up,&block[0][0],1u));
    f.fail_flush_at=f.flushes+3u; /* audio + allocator flush pass; catalog flush fails */
    assert(!sw_marisko_upload_commit(&up));
    assert(sw_sp1_disk_read_header(&d,&h));
    assert(h.next_free_block==12u);
    assert(sw_sp1_disk_read_song(&d,1u,&song));
    assert(song.name[0]==0);
    assert(f.lock_depth==0u);

    /* No valid v3 header means no song allocation; this must not format. */
    memset(f.bytes[0],0,512u);
    assert(!sw_marisko_upload_begin(&up,&ops,name,1u,1u));
    assert(f.bytes[0][0]==0u);
    return 0;
}
