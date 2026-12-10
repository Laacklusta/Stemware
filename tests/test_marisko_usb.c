#include "stemware/marisko_usb.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    uint8_t input[65536u];
    uint32_t input_length;
    uint32_t input_offset;
    uint8_t output[8192];
    uint32_t output_length;
    uint8_t disk[128][512];
    uint32_t next_block;
    uint32_t written;
    bool session;
    uint32_t session_next;
    uint32_t session_left;
    uint16_t song_index;
    uint32_t aborts;
    uint32_t committed;
    uint32_t catalog_reads;
    uint32_t pause_calls;
    uint32_t finish_calls;
    uint32_t finish_committed;
    uint32_t song_commit_calls;
    uint32_t storage_progress_calls;
    uint32_t expected_audio;
    bool fail_catalog_read;
    bool fail_single_write;
    uint8_t fail_catalog_index;
} fixture_t;

static bool read_exact(void *ctx, uint8_t *data, uint32_t length)
{
    fixture_t *f=ctx;
    if(length>f->input_length-f->input_offset) return false;
    memcpy(data,f->input+f->input_offset,length);
    f->input_offset+=length;
    return true;
}
static bool write_all(void *ctx,const uint8_t *data,uint32_t length)
{
    fixture_t *f=ctx;
    if(length>sizeof(f->output)-f->output_length) return false;
    memcpy(f->output+f->output_length,data,length);
    f->output_length+=length;
    return true;
}
static void pause_audio(void *ctx)
{
    fixture_t *f=ctx;f->pause_calls++;
}
static void upload_finished(void *ctx,bool committed)
{
    fixture_t *f=ctx;f->finish_calls++;if(committed)f->finish_committed++;
}
static void song_committed(void *ctx,uint16_t idx,uint32_t start,uint32_t blocks)
{
    fixture_t *f=ctx;
    assert(idx==f->song_index&&start==9u&&blocks==f->expected_audio);
    f->song_commit_calls++;
}
static void storage_progress(void *ctx)
{
    fixture_t *f=ctx;f->storage_progress_calls++;
}
static bool begin_song(void *ctx,const uint8_t name[24],uint32_t audio,
                       uint32_t levels,uint16_t *idx,uint32_t *start)
{
    fixture_t *f=ctx;
    assert(name[23]==0u && audio==f->expected_audio && levels==0u);
    *idx=f->song_index=3u; *start=f->next_block; return true;
}
static bool write_single(void *ctx,uint32_t b,const uint8_t d[512])
{
    fixture_t *f=ctx;if(b>=128u||f->fail_single_write)return false;memcpy(f->disk[b],d,512);f->written++;return true;
}
static bool multi_begin(void *ctx,uint32_t b,uint32_t n)
{
    fixture_t *f=ctx;if(f->session||b>=128u||n>128u-b)return false;
    f->session=true;f->session_next=b;f->session_left=n;return true;
}
static bool multi_write(void *ctx,const uint8_t d[512])
{
    fixture_t *f=ctx;if(!f->session||!f->session_left)return false;
    memcpy(f->disk[f->session_next++],d,512);f->session_left--;f->written++;return true;
}
static bool multi_end(void *ctx)
{
    fixture_t *f=ctx;if(!f->session)return false;f->session=false;return true;
}
static bool read_block(void *ctx,uint32_t b,uint8_t d[512])
{
    fixture_t *f=ctx;if(b>=128u)return false;memcpy(d,f->disk[b],512);return true;
}
static bool commit_song(void *ctx,uint16_t idx,uint32_t start,uint32_t audio,uint32_t total)
{
    fixture_t *f=ctx;assert(idx==f->song_index&&start==f->next_block&&audio==f->expected_audio&&total==f->expected_audio);
    f->committed++;f->next_block+=total;return true;
}
static void abort_song(void *ctx,uint16_t idx)
{
    fixture_t *f=ctx;assert(idx==f->song_index);f->aborts++;
}
static bool read_disk_info(void *ctx,uint8_t data[512])
{
    fixture_t *f=ctx;memcpy(data,f->disk[0],512);return true;
}
static bool read_catalog_block(void *ctx,uint8_t index,uint8_t data[512])
{
    fixture_t *f=ctx;if(index>=8u)return false;
    if(f->fail_catalog_read&&index==f->fail_catalog_index)return false;
    memcpy(data,f->disk[1u+index],512);f->catalog_reads++;return true;
}
static void append(fixture_t *f,const uint8_t *p,uint32_t n)
{
    assert(n<=sizeof(f->input)-f->input_length);
    memcpy(f->input+f->input_length,p,n);f->input_length+=n;
}
static void command(fixture_t *f,uint8_t cmd,const uint8_t *p,uint32_t n)
{
    uint8_t h[5]={cmd,(uint8_t)n,(uint8_t)(n>>8),(uint8_t)(n>>16),(uint8_t)(n>>24)};
    append(f,h,5);if(n)append(f,p,n);
}
static void expect_ok(const fixture_t *f,uint32_t off)
{
    assert(f->output[off]==SW_MARISKO_USB_STATUS_OK);
}

int main(void)
{
    fixture_t f={.next_block=9u,.expected_audio=2u};
    sw_marisko_upload_ops_t storage={.context=&f,.begin_song=begin_song,
      .write_single=write_single,.multi_begin=multi_begin,.multi_write=multi_write,
      .multi_end=multi_end,.read_block=read_block,.commit_song=commit_song,
      .abort_song=abort_song,.read_disk_info=read_disk_info,
      .read_catalog_block=read_catalog_block};
    sw_marisko_usb_io_t io={.context=&f,.read_exact=read_exact,.write_all=write_all,
      .pause_audio=pause_audio,.upload_finished=upload_finished,.storage_progress=storage_progress,.song_committed=song_committed};
    sw_marisko_usb_server_t server;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));

    uint8_t begin[32]={0};
    memcpy(begin,"USB song",8);
    begin[24]=2u; /* audio blocks = 2 */
    memset(f.disk[0],0xA5,512u);
    memset(f.disk[1],0xB1,512u);
    memset(f.disk[8],0xB8,512u);
    command(&f,SW_MARISKO_USB_CMD_DISK_INFO,NULL,0u);
    command(&f,SW_MARISKO_USB_CMD_CATALOG_READ,NULL,0u);
    command(&f,SW_MARISKO_CMD_SONG_BEGIN,begin,sizeof(begin));

    uint8_t multi_header[2]={2u,0u};
    command(&f,SW_MARISKO_CMD_SONG_MULTIBLOCK,multi_header,2u);
    uint8_t payload[1024];
    for(uint32_t i=0;i<sizeof(payload);i++)payload[i]=(uint8_t)(i*13u);
    append(&f,payload,sizeof(payload));
    command(&f,SW_MARISKO_CMD_SONG_COMMIT,NULL,0u);

    assert(sw_marisko_usb_handle_one(&server)); /* DISK_INFO */
    assert(sw_marisko_usb_handle_one(&server)); /* CATALOG_READ */
    assert(sw_marisko_usb_handle_one(&server)); /* SONG_BEGIN */
    assert(sw_marisko_usb_handle_one(&server)); /* SONG_MULTIBLOCK */
    assert(sw_marisko_usb_handle_one(&server)); /* SONG_COMMIT */
    assert(f.input_offset==f.input_length);
    assert(f.output_length==5u+512u+5u+4096u+7u+5u+5u);
    expect_ok(&f,0u);
    assert(f.output[1]==0u&&f.output[2]==2u); /* 512-byte disk header */
    assert(f.output[5]==0xA5u);
    expect_ok(&f,517u);
    assert(f.output[518]==0u&&f.output[519]==0x10u); /* 4096-byte catalog */
    assert(f.output[522]==0xB1u);
    assert(f.output[522u+7u*512u]==0xB8u);
    expect_ok(&f,4618u); /* SONG_BEGIN */
    assert(f.output[4623]==3u&&f.output[4624]==0u);
    expect_ok(&f,4625u); /* one batch ACK */
    expect_ok(&f,4630u); /* SONG_COMMIT */
    assert(f.committed==1u&&f.next_block==11u);
    assert(f.pause_calls==1u&&f.song_commit_calls==1u);
    assert(f.finish_calls==1u&&f.finish_committed==1u);
    assert(f.storage_progress_calls==4u);
    assert(memcmp(f.disk[9],payload,512)==0);
    assert(memcmp(f.disk[10],payload+512,512)==0);

    /* Disconnect during a declared batch aborts the provisional catalog item. */
    fixture_t g={.next_block=9u,.expected_audio=2u};
    storage.context=&g;io.context=&g;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    command(&g,SW_MARISKO_CMD_SONG_BEGIN,begin,sizeof(begin));
    command(&g,SW_MARISKO_CMD_SONG_MULTIBLOCK,multi_header,2u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(!sw_marisko_usb_handle_one(&server));
    assert(g.aborts==1u&&g.pause_calls==1u&&g.song_commit_calls==0u);
    assert(g.finish_calls==1u&&g.finish_committed==0u);
    assert(g.storage_progress_calls==1u);

    /* A rejected single-block write must also unlock audio immediately;
     * the host may keep the CDC session open after this command-level ERR. */
    fixture_t failed_block={.next_block=9u,.expected_audio=2u,.fail_single_write=true};
    storage.context=&failed_block;io.context=&failed_block;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    command(&failed_block,SW_MARISKO_CMD_SONG_BEGIN,begin,sizeof(begin));
    uint8_t one_block[512]={0xD7};
    command(&failed_block,SW_MARISKO_CMD_SONG_BLOCK,one_block,sizeof(one_block));
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(failed_block.output[7u]==SW_MARISKO_USB_STATUS_ERR);
    assert(failed_block.aborts==1u);
    assert(failed_block.finish_calls==1u&&failed_block.finish_committed==0u);
    assert(sw_marisko_upload_state(&server.upload)!=SW_MARISKO_UPLOAD_ACTIVE);

    /* A premature commit must release the upload audio lock even though
     * the USB connection remains available for later read-only inspection. */
    fixture_t failed_commit={.next_block=9u,.expected_audio=2u};
    storage.context=&failed_commit;io.context=&failed_commit;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    command(&failed_commit,SW_MARISKO_CMD_SONG_BEGIN,begin,sizeof(begin));
    command(&failed_commit,SW_MARISKO_CMD_SONG_COMMIT,NULL,0u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(failed_commit.output[7u]==SW_MARISKO_USB_STATUS_ERR);
    assert(failed_commit.aborts==1u);
    assert(failed_commit.finish_calls==1u&&failed_commit.finish_committed==0u);
    assert(sw_marisko_upload_state(&server.upload) != SW_MARISKO_UPLOAD_ACTIVE);

    /* Safe mode preserves diagnostic reads while rejecting every song-write phase. */
    fixture_t readonly={.next_block=9u,.expected_audio=2u};
    storage.context=&readonly;io.context=&readonly;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    sw_marisko_usb_server_set_read_only(&server,true);
    memset(readonly.disk[0],0xA5,512u);
    memset(readonly.disk[1],0x44,512u);
    uint8_t ro_address[4]={1u,0u,0u,0u};
    command(&readonly,SW_MARISKO_USB_CMD_DISK_INFO,NULL,0u);
    command(&readonly,SW_MARISKO_USB_CMD_CATALOG_READ,NULL,0u);
    command(&readonly,SW_MARISKO_USB_CMD_READ_BLOCK,ro_address,sizeof(ro_address));
    command(&readonly,SW_MARISKO_CMD_SONG_BEGIN,begin,sizeof(begin));
    uint8_t ro_block[512]={0x77};
    command(&readonly,SW_MARISKO_CMD_SONG_BLOCK,ro_block,sizeof(ro_block));
    command(&readonly,SW_MARISKO_CMD_SONG_COMMIT,NULL,0u);
    multi_header[0]=2u; multi_header[1]=0u;
    command(&readonly,SW_MARISKO_CMD_SONG_MULTIBLOCK,multi_header,2u);
    assert(sw_marisko_usb_handle_one(&server)); /* disk info */
    assert(sw_marisko_usb_handle_one(&server)); /* catalog */
    assert(sw_marisko_usb_handle_one(&server)); /* read block */
    assert(sw_marisko_usb_handle_one(&server)); /* begin rejected */
    assert(sw_marisko_usb_handle_one(&server)); /* block rejected */
    assert(sw_marisko_usb_handle_one(&server)); /* commit rejected */
    assert(!sw_marisko_usb_handle_one(&server)); /* multiblock rejected + disconnect */
    assert(readonly.output[0]==SW_MARISKO_USB_STATUS_OK);
    assert(readonly.output[517]==SW_MARISKO_USB_STATUS_OK);
    assert(readonly.output[4618]==SW_MARISKO_USB_STATUS_OK); /* READ_BLOCK */
    assert(readonly.output[5135]==SW_MARISKO_USB_STATUS_ERR);
    assert(readonly.output[5140]==SW_MARISKO_USB_STATUS_ERR);
    assert(readonly.output[5145]==SW_MARISKO_USB_STATUS_ERR);
    assert(readonly.output[5150]==SW_MARISKO_USB_STATUS_ERR);
    assert(readonly.pause_calls==0u && readonly.written==0u &&
           readonly.committed==0u && readonly.aborts==0u);
    assert(readonly.output_length==5u+512u+5u+4096u+5u+512u+5u+5u+5u+5u);

    /* Rome's read-only inspection commands return the raw 512-byte header and
     * all eight catalog blocks (4096 bytes) without touching storage. */
    fixture_t inspect={0};
    storage.context=&inspect;io.context=&inspect;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    memset(inspect.disk[0],0xA5,512u);
    for(uint32_t i=0;i<8u;i++)memset(inspect.disk[1u+i],(int)(0x40u+i),512u);
    command(&inspect,SW_MARISKO_USB_CMD_DISK_INFO,NULL,0u);
    command(&inspect,SW_MARISKO_USB_CMD_CATALOG_READ,NULL,0u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(inspect.output_length==5u+512u+5u+4096u);
    expect_ok(&inspect,0u);
    assert(inspect.output[1]==0u&&inspect.output[2]==2u);
    assert(inspect.output[5]==0xA5u);
    const uint32_t catalog_header=5u+512u;
    expect_ok(&inspect,catalog_header);
    assert(inspect.output[catalog_header+1u]==0u);
    assert(inspect.output[catalog_header+2u]==0x10u);
    assert(inspect.output[catalog_header+5u]==0x40u);
    assert(inspect.output[catalog_header+5u+512u]==0x41u);
    assert(inspect.catalog_reads==8u&&inspect.written==0u&&inspect.committed==0u);

    /* Rome's info command may query optional diagnostics before reading the
     * catalog. Unsupported zero-payload commands should return ERR without
     * tearing down the session, so the following catalog read still works. */
    fixture_t optional={0};
    storage.context=&optional;io.context=&optional;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    command(&optional,0x0Au,NULL,0u); /* EXTCSD_DUMP not exposed */
    command(&optional,0x12u,NULL,0u); /* BATTERY not exposed */
    uint8_t read_address[4]={5u,0u,0u,0u};
    memset(optional.disk[5],0x5C,512u);
    command(&optional,SW_MARISKO_USB_CMD_READ_BLOCK,read_address,sizeof(read_address));
    command(&optional,SW_MARISKO_USB_CMD_CATALOG_READ,NULL,0u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(optional.output[0]==SW_MARISKO_USB_STATUS_ERR);
    assert(optional.output[5]==SW_MARISKO_USB_STATUS_ERR);
    assert(optional.output[10]==SW_MARISKO_USB_STATUS_OK);
    assert(optional.output[15]==0x5Cu);
    assert(optional.output[527]==SW_MARISKO_USB_STATUS_OK);
    assert(optional.catalog_reads==8u&&optional.written==0u);

    /* A failed catalog block read must produce ERR, never a zero-filled
     * response that looks like a valid empty library. */
    fixture_t broken_catalog={.fail_catalog_read=true,.fail_catalog_index=3u};
    storage.context=&broken_catalog;io.context=&broken_catalog;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    command(&broken_catalog,SW_MARISKO_USB_CMD_CATALOG_READ,NULL,0u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(broken_catalog.output_length==5u);
    assert(broken_catalog.output[0]==SW_MARISKO_USB_STATUS_ERR);

    /* Match Rome's production batch size exactly: 96 blocks in one coalesced
     * USB command, one batch ACK, then a separate commit ACK. */
    fixture_t batch={.next_block=9u,.expected_audio=96u};
    storage.context=&batch;
    io.context=&batch;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    begin[24]=96u;
    begin[25]=0u;
    command(&batch,SW_MARISKO_CMD_SONG_BEGIN,begin,sizeof(begin));
    multi_header[0]=96u;
    multi_header[1]=0u;
    command(&batch,SW_MARISKO_CMD_SONG_MULTIBLOCK,multi_header,2u);
    uint8_t large_payload[96u*512u];
    for(uint32_t i=0;i<sizeof(large_payload);i++)
        large_payload[i]=(uint8_t)(i*7u+3u);
    append(&batch,large_payload,sizeof(large_payload));
    command(&batch,SW_MARISKO_CMD_SONG_COMMIT,NULL,0u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(sw_marisko_usb_handle_one(&server));
    assert(batch.input_offset==batch.input_length);
    assert(batch.output_length==17u); /* BEGIN(7) + one batch ACK(5) + COMMIT(5) */
    expect_ok(&batch,0u);
    expect_ok(&batch,7u);
    expect_ok(&batch,12u);
    assert(batch.written==96u&&batch.committed==1u&&batch.next_block==105u);
    assert(memcmp(batch.disk[9],large_payload,512u)==0);
    assert(memcmp(batch.disk[104],large_payload+95u*512u,512u)==0);

    /* Firmware identity is a distinct read-only query; it must not touch disk. */
    fixture_t identify={0};
    storage.context=&identify;
    io.context=&identify;
    assert(sw_marisko_usb_server_init(&server,&io,&storage));
    command(&identify,SW_STEMWARE_USB_CMD_FIRMWARE_INFO,NULL,0u);
    assert(sw_marisko_usb_handle_one(&server));
    assert(identify.output_length==5u+SW_STEMWARE_FIRMWARE_INFO_SIZE);
    assert(identify.output[0]==SW_MARISKO_USB_STATUS_OK);
    assert(identify.output[1]==SW_STEMWARE_FIRMWARE_INFO_SIZE);
    assert(memcmp(&identify.output[5],"STEMWARE",8u)==0);
    assert(identify.output[13]==1u && identify.output[14]==0u && identify.output[15]==0u);
    assert(identify.written==0u && identify.committed==0u && identify.catalog_reads==0u);
    return 0;
}
