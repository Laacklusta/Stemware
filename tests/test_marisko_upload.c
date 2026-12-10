#include "stemware/marisko_upload.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

#define STORE_BLOCKS 32u

typedef struct {
    uint8_t data[STORE_BLOCKS][SW_MARISKO_BLOCK_SIZE];
    uint32_t next_block;
    uint32_t origin;
    uint32_t declared_audio;
    uint32_t declared_levels;
    uint32_t committed_total;
    uint32_t begin_calls;
    uint32_t multi_begin_calls;
    uint32_t multi_end_calls;
    uint32_t writes;
    uint32_t reads;
    uint32_t aborts;
    uint16_t song_index;
    uint32_t session_next;
    uint32_t session_left;
    bool session;
    bool fail_once_after_persist;
    bool fail_once_before_persist;
    bool fail_always_before_persist;
    bool fail_next_multi_end;
    bool commit_ok;
} fake_store_t;

static bool block_index(fake_store_t *s, uint32_t block, uint32_t *index)
{
    if (block < s->origin || block - s->origin >= STORE_BLOCKS) return false;
    *index = block - s->origin;
    return true;
}

static bool begin_song(void *ctx, const uint8_t name[24], uint32_t audio,
                       uint32_t levels, uint16_t *idx, uint32_t *start)
{
    fake_store_t *s = ctx;
    assert(name[23] == 0u);
    s->begin_calls++;
    s->declared_audio = audio;
    s->declared_levels = levels;
    s->song_index = 7u;
    *idx = s->song_index;
    *start = s->next_block;
    return true;
}
static bool write_single(void *ctx, uint32_t block, const uint8_t data[512])
{
    fake_store_t *s = ctx;
    uint32_t index;
    if (!block_index(s, block, &index)) return false;
    memcpy(s->data[index], data, 512);
    s->writes++;
    return true;
}
static bool multi_begin(void *ctx, uint32_t first, uint32_t count)
{
    fake_store_t *s = ctx;
    if (s->session || first < s->origin ||
        first - s->origin >= STORE_BLOCKS ||
        count > STORE_BLOCKS - (first - s->origin))
        return false;
    s->session = true;
    s->session_next = first;
    s->session_left = count;
    s->multi_begin_calls++;
    return true;
}
static bool multi_write(void *ctx, const uint8_t data[512])
{
    fake_store_t *s = ctx;
    if (!s->session || s->session_left == 0u) return false;
    if (s->fail_always_before_persist) return false;
    if (s->fail_once_before_persist) {
        s->fail_once_before_persist = false;
        return false;
    }
    uint32_t index;
    if (!block_index(s, s->session_next, &index)) return false;
    memcpy(s->data[index], data, 512);
    s->session_next++;
    s->session_left--;
    s->writes++;
    if (s->fail_once_after_persist) {
        s->fail_once_after_persist = false;
        return false;
    }
    return true;
}
static bool multi_end(void *ctx)
{
    fake_store_t *s = ctx;
    if (!s->session) return false;
    s->session = false;
    s->multi_end_calls++;
    if (s->fail_next_multi_end) {
        s->fail_next_multi_end = false;
        return false;
    }
    return true;
}
static bool read_block(void *ctx, uint32_t block, uint8_t data[512])
{
    fake_store_t *s = ctx;
    uint32_t index;
    if (!block_index(s, block, &index)) return false;
    memcpy(data, s->data[index], 512);
    s->reads++;
    return true;
}
static bool commit_song(void *ctx, uint16_t idx, uint32_t start,
                        uint32_t audio, uint32_t total)
{
    fake_store_t *s = ctx;
    assert(idx == s->song_index);
    assert(start == s->next_block);
    assert(audio == s->declared_audio);
    assert(total == audio + s->declared_levels);
    s->committed_total = total;
    s->next_block += total;
    return s->commit_ok;
}
static void abort_song(void *ctx, uint16_t idx)
{
    fake_store_t *s = ctx;
    assert(idx == s->song_index);
    s->aborts++;
}
static sw_marisko_upload_ops_t make_ops(fake_store_t *s)
{
    return (sw_marisko_upload_ops_t) {
        .context=s, .begin_song=begin_song, .write_single=write_single,
        .multi_begin=multi_begin, .multi_write=multi_write,
        .multi_end=multi_end, .read_block=read_block,
        .commit_song=commit_song, .abort_song=abort_song
    };
}

int main(void)
{
    fake_store_t store = { .next_block=9u, .commit_ok=true };
    sw_marisko_upload_ops_t ops = make_ops(&store);
    sw_marisko_upload_t upload;
    uint8_t name[24] = "Rome-compatible song";
    uint8_t blocks[4][512];
    for (uint32_t b=0;b<4u;b++)
        for (uint32_t i=0;i<512u;i++)
            blocks[b][i]=(uint8_t)(b*31u+i);

    /* A successful reservation followed by an invalid wrapped extent must
     * abort the provisional catalog entry rather than leak it. */
    store.next_block = UINT32_MAX - 1u;
    assert(!sw_marisko_upload_begin(&upload,&ops,name,2u,0u));
    assert(sw_marisko_upload_error(&upload)==SW_MARISKO_UPLOAD_ERROR_RANGE);
    assert(store.aborts==1u);
    store.next_block = 9u;

    /* Audio blocks + level blocks share one contiguous eMMC extent. */
    assert(sw_marisko_upload_begin(&upload,&ops,name,3u,1u));
    assert(upload.start_block==9u && upload.total_blocks==4u);
    assert(store.declared_audio==3u && store.declared_levels==1u);

    /* CMD25 stays open across host batches, with one ACK per call at the
     * protocol adapter. A 2-block batch followed by another 2-block batch. */
    assert(sw_marisko_upload_multiblock(&upload,&blocks[0][0],2u));
    assert(upload.blocks_written==2u && upload.multi_active);
    assert(sw_marisko_upload_multiblock(&upload,&blocks[2][0],2u));
    assert(upload.blocks_written==4u && upload.multi_active);
    assert(sw_marisko_upload_commit(&upload));
    assert(sw_marisko_upload_state(&upload)==SW_MARISKO_UPLOAD_COMMITTED);
    assert(store.committed_total==4u && store.next_block==13u);
    assert(store.multi_begin_calls==1u && store.multi_end_calls==1u);
    assert(memcmp(store.data[9],blocks[0],512)==0);
    assert(memcmp(store.data[12],blocks[3],512)==0);

    /* False-negative data-response: bytes really landed. Readback verifies
     * the failed address and resumes at the following block. */
    store.fail_once_after_persist=true;
    name[0]='V';
    assert(sw_marisko_upload_begin(&upload,&ops,name,2u,0u));
    assert(sw_marisko_upload_multiblock(&upload,&blocks[0][0],2u));
    assert(store.reads==1u);
    assert(sw_marisko_upload_commit(&upload));

    /* Genuine reject: no bytes persisted; the driver starts a fresh CMD25 at
     * the exact failed address and retries without shifting later data. */
    store.fail_once_before_persist=true;
    assert(sw_marisko_upload_begin(&upload,&ops,name,2u,0u));
    assert(sw_marisko_upload_multiblock(&upload,&blocks[1][0],2u));
    assert(sw_marisko_upload_commit(&upload));
    assert(store.multi_begin_calls>=4u);

    /* Commit cannot publish an incomplete song. */
    assert(sw_marisko_upload_begin(&upload,&ops,name,2u,0u));
    assert(!sw_marisko_upload_commit(&upload));
    assert(sw_marisko_upload_error(&upload)==SW_MARISKO_UPLOAD_ERROR_INCOMPLETE);
    assert(store.aborts==2u);

    /* Single-block CMD24 path remains available outside a CMD25 session. */
    assert(sw_marisko_upload_begin(&upload,&ops,name,1u,0u));
    assert(sw_marisko_upload_single_block(&upload,blocks[3]));
    assert(sw_marisko_upload_commit(&upload));

    /* A failed final catalog/flush commit aborts the provisional song. */
    store.commit_ok=false;
    assert(sw_marisko_upload_begin(&upload,&ops,name,1u,0u));
    assert(sw_marisko_upload_single_block(&upload,blocks[0]));
    assert(!sw_marisko_upload_commit(&upload));
    assert(sw_marisko_upload_error(&upload)==SW_MARISKO_UPLOAD_ERROR_COMMIT);
    assert(store.aborts==3u);

    /* Reproduce the real device's previously troublesome high block range.
     * Address arithmetic and recovery must remain exact beyond 16-bit offsets. */
    store.origin = 57888u;
    store.next_block = 57888u;
    store.commit_ok = true;
    store.fail_once_before_persist = true;
    assert(sw_marisko_upload_begin(&upload,&ops,name,2u,0u));
    assert(upload.start_block == 57888u);
    assert(sw_marisko_upload_multiblock(&upload,&blocks[2][0],2u));
    assert(store.reads >= 3u);
    assert(sw_marisko_upload_commit(&upload));
    assert(store.next_block == 57890u);
    assert(memcmp(store.data[0],blocks[2],512)==0);
    assert(memcmp(store.data[1],blocks[3],512)==0);

    /* Persistent rejection exhausts the bounded retry budget. The upload must
     * fail closed, close the last CMD25 session, and release its reservation. */
    store.fail_always_before_persist = true;
    assert(sw_marisko_upload_begin(&upload,&ops,name,1u,0u));
    assert(!sw_marisko_upload_multiblock(&upload,&blocks[0][0],1u));
    assert(sw_marisko_upload_error(&upload)==SW_MARISKO_UPLOAD_ERROR_VERIFY);
    assert(!store.session);
    assert(store.aborts==4u);
    store.fail_always_before_persist = false;

    /* A failed CMD12/session close must prevent catalog commit and release the
     * provisional song reservation. The adapter reports the bus session closed
     * even though its stop/flush result is false. */
    store.fail_next_multi_end = true;
    assert(sw_marisko_upload_begin(&upload,&ops,name,1u,0u));
    assert(sw_marisko_upload_multiblock(&upload,&blocks[0][0],1u));
    assert(upload.multi_active && store.session);
    assert(!sw_marisko_upload_commit(&upload));
    assert(sw_marisko_upload_error(&upload)==SW_MARISKO_UPLOAD_ERROR_COMMIT);
    assert(!upload.multi_active && !store.session);
    assert(store.aborts==5u);

    /* An explicit host disconnect/abort between batches must close CMD25 and
     * discard the provisional catalog reservation without publishing it. */
    assert(sw_marisko_upload_begin(&upload,&ops,name,2u,0u));
    assert(sw_marisko_upload_multiblock(&upload,&blocks[1][0],1u));
    assert(upload.multi_active && store.session);
    const uint32_t ends_before_abort = store.multi_end_calls;
    sw_marisko_upload_abort(&upload);
    assert(!upload.multi_active && !store.session);
    assert(store.multi_end_calls==ends_before_abort+1u);
    assert(store.aborts==6u);
    assert(sw_marisko_upload_state(&upload)==SW_MARISKO_UPLOAD_IDLE);
    return 0;
}
