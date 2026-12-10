#include "stemware/te_usb.h"
#include "stemware/transfer.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define EMMC_BLOCKS 128u
#define INPUT_CAP 60000u
typedef struct{
 uint8_t blocks[EMMC_BLOCKS][SW_TE_UPLOAD_BLOCK_SIZE];
 bool active;uint32_t next,remaining,flushes;
} fake_t;
typedef struct{uint8_t input[INPUT_CAP],output[64];uint32_t in_len,in_pos,out_len,disconnects;} io_t;
static void p16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void p32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static uint32_t g32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool validate_target(void*ctx,uint32_t sectors,sw_te_upload_target_mode_t mode){fake_t*f=ctx;return f&&mode==SW_TE_UPLOAD_TARGET_STOCK_TE&&sectors==3u&&((sectors-1u)*SW_TE_UPLOAD_BLOCKS_PER_SECTOR)<=EMMC_BLOCKS-SW_TE_UPLOAD_BLOCKS_PER_SECTOR;}
static bool begin(void*ctx,uint32_t first,uint32_t count){fake_t*f=ctx;if(!f||f->active||!count||first>=EMMC_BLOCKS||count>EMMC_BLOCKS-first)return false;f->active=true;f->next=first;f->remaining=count;return true;}
static bool write_block(void*ctx,const uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE]){fake_t*f=ctx;if(!f||!f->active||!f->remaining)return false;memcpy(f->blocks[f->next],data,SW_TE_UPLOAD_BLOCK_SIZE);f->next++;f->remaining--;return true;}
static bool end(void*ctx){fake_t*f=ctx;if(!f||!f->active)return false;f->active=false;return true;}
static bool read_block(void*ctx,uint32_t addr,uint8_t data[SW_TE_UPLOAD_BLOCK_SIZE]){fake_t*f=ctx;if(!f||addr>=EMMC_BLOCKS)return false;memcpy(data,f->blocks[addr],SW_TE_UPLOAD_BLOCK_SIZE);return true;}
static bool flush(void*ctx){fake_t*f=ctx;if(!f||f->active)return false;f->flushes++;return true;}
static bool read_exact(void*ctx,uint8_t*data,uint32_t n){io_t*i=ctx;if(!i||n>i->in_len-i->in_pos)return false;memcpy(data,i->input+i->in_pos,n);i->in_pos+=n;return true;}
static bool write_all(void*ctx,const uint8_t*data,uint32_t n){io_t*i=ctx;if(!i||n>sizeof(i->output)-i->out_len)return false;memcpy(i->output+i->out_len,data,n);i->out_len+=n;return true;}
static void disconnect(void*ctx){io_t*i=ctx;if(i)i->disconnects++;}
static void add_header(io_t*i,uint8_t cmd,uint32_t len){uint8_t h[5]={cmd,0,0,0,0};p32(h+1,len);memcpy(i->input+i->in_len,h,5);i->in_len+=5;}
int main(void){
 fake_t fake={0};io_t io={0};
 sw_te_upload_ops_t storage={.context=&fake,.validate_target=validate_target,.multi_begin=begin,.multi_write=write_block,.multi_end=end,.read_block=read_block,.flush=flush};
 sw_te_usb_io_t transport={.context=&io,.read_exact=read_exact,.write_all=write_all,.disconnect=disconnect};
 sw_te_usb_server_t server;assert(sw_te_usb_server_init(&server,&transport,&storage));
 add_header(&io,SW_TE_USB_CMD_CAPABILITIES,0u);
 sw_te_song_info_t song={.title="Test",.artist="Stemware",.frame_count=1u,.bpm=80.0};
 uint8_t metadata[SW_TE_SECTOR_SIZE];sw_te_song_extent_t extent;uint32_t total=0;
 assert(sw_te_build_metadata("USB Test",&song,1u,metadata,&extent,&total)&&total==3u);
 uint8_t audio_sector[SW_TE_SECTOR_SIZE];for(uint32_t i=0;i<sizeof(audio_sector);i++)audio_sector[i]=(uint8_t)(i*13u+5u);
 uint8_t end_sector[SW_TE_SECTOR_SIZE];sw_te_build_end_sector(end_sector);
 uint8_t data[32u*SW_TE_UPLOAD_BLOCK_SIZE];memcpy(data,audio_sector,SW_TE_SECTOR_SIZE);memcpy(data+SW_TE_SECTOR_SIZE,end_sector,SW_TE_SECTOR_SIZE);
 add_header(&io,SW_TE_USB_CMD_ALBUM_BEGIN,4u);p32(io.input+io.in_len,3u);io.in_len+=4u;
 add_header(&io,SW_TE_USB_CMD_ALBUM_BATCH,6u);p16(io.input+io.in_len,32u);
 p32(io.input+io.in_len+2u,sw_transfer_crc32(data,sizeof(data)));io.in_len+=6u;memcpy(io.input+io.in_len,data,sizeof(data));io.in_len+=sizeof(data);
 add_header(&io,SW_TE_USB_CMD_ALBUM_COMMIT,SW_TE_SECTOR_SIZE);memcpy(io.input+io.in_len,metadata,sizeof(metadata));io.in_len+=sizeof(metadata);
 assert(sw_te_usb_handle_one(&server));assert(!sw_te_usb_upload_active(&server)); /* capabilities */
 assert(sw_te_usb_handle_one(&server));assert(sw_te_usb_upload_active(&server)); /* begin */
 assert(sw_te_usb_handle_one(&server));assert(sw_te_usb_upload_active(&server)); /* batch */
 assert(sw_te_usb_handle_one(&server));assert(!sw_te_usb_upload_active(&server)); /* commit */
 assert(io.in_pos==io.in_len&&io.out_len==28u);
 assert(io.output[0]==SW_TE_USB_STATUS_OK&&g32(io.output+1u)==SW_TE_USB_CAPABILITY_BYTES);
 assert(io.output[5]==SW_TE_USB_PROTOCOL_VERSION&&io.output[6]==SW_TE_UPLOAD_MAX_BATCH&&io.output[7]==0u);
 assert(io.output[8]==0u&&io.output[9]==2u&&io.output[10]==0u&&io.output[11]==32u&&io.output[12]==0x03u);
 for(uint32_t n=13u;n<28u;n+=5u)assert(io.output[n]==SW_TE_USB_STATUS_OK&&g32(io.output+n+1u)==0u);
 assert(fake.flushes==2u&&!fake.active);
 assert(memcmp(fake.blocks[16],data,SW_TE_UPLOAD_BLOCK_SIZE)==0);
 assert(memcmp(fake.blocks[47],data+31u*SW_TE_UPLOAD_BLOCK_SIZE,SW_TE_UPLOAD_BLOCK_SIZE)==0);
 for(uint8_t b=0;b<16u;b++)assert(memcmp(fake.blocks[b],metadata+(uint32_t)b*SW_TE_UPLOAD_BLOCK_SIZE,SW_TE_UPLOAD_BLOCK_SIZE)==0);
 /* Safe-mode read-only rejects a new album before storage begins. */
 sw_te_usb_server_set_read_only(&server,true);
 add_header(&io,SW_TE_USB_CMD_ALBUM_BEGIN,4u);p32(io.input+io.in_len,3u);io.in_len+=4u;
 assert(sw_te_usb_handle_one(&server));assert(io.output[28]==SW_TE_USB_STATUS_ERR);
 assert(fake.flushes==2u);
 /* CRC rejection consumes the whole batch, aborts publication, and preserves
  * framing so a fresh begin command can be handled on the same connection. */
 sw_te_usb_server_set_read_only(&server,false);
 add_header(&io,SW_TE_USB_CMD_ALBUM_BEGIN,4u);p32(io.input+io.in_len,3u);io.in_len+=4u;
 add_header(&io,SW_TE_USB_CMD_ALBUM_BATCH,6u);p16(io.input+io.in_len,32u);p32(io.input+io.in_len+2u,0xBAD0C0DEu);io.in_len+=6u;
 memcpy(io.input+io.in_len,data,sizeof(data));io.in_len+=sizeof(data);
 assert(sw_te_usb_handle_one(&server));assert(sw_te_usb_upload_active(&server));
 assert(sw_te_usb_handle_one(&server));assert(!sw_te_usb_upload_active(&server));
 assert(io.output[38]==SW_TE_USB_STATUS_ERR&&io.disconnects==0u);
 add_header(&io,SW_TE_USB_CMD_ALBUM_BEGIN,4u);p32(io.input+io.in_len,3u);io.in_len+=4u;
 assert(sw_te_usb_handle_one(&server));assert(sw_te_usb_upload_active(&server));
 assert(io.output[43]==SW_TE_USB_STATUS_OK);
 sw_te_usb_server_set_read_only(&server,true);
 assert(!sw_te_usb_upload_active(&server));
 return 0;
}
