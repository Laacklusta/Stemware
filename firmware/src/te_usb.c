#include "stemware/te_usb.h"
#include <stddef.h>
#include <string.h>
static uint16_t get16(const uint8_t*p){return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t get32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool response_payload(sw_te_usb_server_t*s,uint8_t status,const uint8_t*payload,uint32_t length){
 uint8_t h[SW_TE_USB_HEADER_SIZE]={status,0,0,0,0};
 h[1]=(uint8_t)length;h[2]=(uint8_t)(length>>8);h[3]=(uint8_t)(length>>16);h[4]=(uint8_t)(length>>24);
 if(!s->io.write_all(s->io.context,h,sizeof(h)))return false;
 return length==0u||s->io.write_all(s->io.context,payload,length);
}
static bool response(sw_te_usb_server_t*s,uint8_t status){return response_payload(s,status,NULL,0u);}
static bool err(sw_te_usb_server_t*s){return response(s,SW_TE_USB_STATUS_ERR);}
static bool read_block(void*ctx,uint8_t block[SW_TE_UPLOAD_BLOCK_SIZE]){
 sw_te_usb_server_t*s=(sw_te_usb_server_t*)ctx;
 return s&&s->io.read_exact(s->io.context,block,SW_TE_UPLOAD_BLOCK_SIZE);
}
bool sw_te_usb_server_init(sw_te_usb_server_t*s,const sw_te_usb_io_t*io,const sw_te_upload_ops_t*storage){
 if(!s||!io||!storage||!io->read_exact||!io->write_all||
    !storage->multi_begin||!storage->multi_write||!storage->multi_end||
    !storage->read_block||!storage->flush)return false;
 memset(s,0,sizeof(*s));s->io=*io;s->storage=*storage;return true;
}
void sw_te_usb_server_set_read_only(sw_te_usb_server_t*s,bool ro){
 if(!s)return;
 s->read_only=ro;
 if(ro&&sw_te_upload_state(&s->upload)==SW_TE_UPLOAD_ACTIVE)sw_te_upload_abort(&s->upload);
}
bool sw_te_usb_handle_one(sw_te_usb_server_t*s){
 if(!s||!s->io.read_exact||!s->io.write_all)return false;
 uint8_t h[SW_TE_USB_HEADER_SIZE];
 if(!s->io.read_exact(s->io.context,h,sizeof(h))){sw_te_usb_disconnect(s);return false;}
 const uint8_t cmd=h[0];const uint32_t length=get32(h+1);
 if(cmd==SW_TE_USB_CMD_CAPABILITIES&&length==0u){
  const uint8_t caps[SW_TE_USB_CAPABILITY_BYTES]={SW_TE_USB_PROTOCOL_VERSION,
   (uint8_t)SW_TE_UPLOAD_MAX_BATCH,(uint8_t)(SW_TE_UPLOAD_MAX_BATCH>>8),
   (uint8_t)SW_TE_UPLOAD_BLOCK_SIZE,(uint8_t)(SW_TE_UPLOAD_BLOCK_SIZE>>8),
   (uint8_t)SW_TE_SECTOR_SIZE,(uint8_t)(SW_TE_SECTOR_SIZE>>8),0x03u};
  return response_payload(s,SW_TE_USB_STATUS_OK,caps,sizeof(caps));
 }
 if(cmd==SW_TE_USB_CMD_ALBUM_BEGIN&&length==4u){
  uint8_t payload[4];if(!s->io.read_exact(s->io.context,payload,4u)){sw_te_usb_disconnect(s);return false;}
  if(s->read_only||sw_te_upload_state(&s->upload)==SW_TE_UPLOAD_ACTIVE)return err(s);
  if(!sw_te_upload_begin(&s->upload,&s->storage,get32(payload)))return err(s);
  return response(s,SW_TE_USB_STATUS_OK);
 }
 if(cmd==SW_TE_USB_CMD_ALBUM_BATCH&&length==6u){
  uint8_t p[6];if(!s->io.read_exact(s->io.context,p,sizeof(p))){sw_te_usb_disconnect(s);return false;}
  const uint16_t count=get16(p);const uint32_t crc=get32(p+2);
  if(s->read_only||sw_te_upload_state(&s->upload)!=SW_TE_UPLOAD_ACTIVE){
   (void)err(s);sw_te_usb_disconnect(s);return false;
  }
  if(!sw_te_upload_write_stream(&s->upload,count,crc,read_block,s)){
   const sw_te_upload_error_t e=sw_te_upload_error(&s->upload);
   (void)err(s);sw_te_upload_abort(&s->upload);
   if(e!=SW_TE_UPLOAD_ERROR_CRC){sw_te_usb_disconnect(s);return false;}
   return true;
  }
  return response(s,SW_TE_USB_STATUS_OK);
 }
 if(cmd==SW_TE_USB_CMD_ALBUM_COMMIT&&length==SW_TE_SECTOR_SIZE){
  if(!s->io.read_exact(s->io.context,s->metadata,sizeof(s->metadata))){sw_te_usb_disconnect(s);return false;}
  if(s->read_only||sw_te_upload_state(&s->upload)!=SW_TE_UPLOAD_ACTIVE)return err(s);
  if(!sw_te_upload_commit(&s->upload,s->metadata)){sw_te_upload_abort(&s->upload);return err(s);}
  return response(s,SW_TE_USB_STATUS_OK);
 }
 if(cmd==SW_TE_USB_CMD_ALBUM_ABORT&&length==0u){
  sw_te_upload_abort(&s->upload);return response(s,SW_TE_USB_STATUS_OK);
 }
 /* Unknown payload-bearing commands cannot be safely resynchronized without
  * consuming an attacker-controlled length. Close transport instead. */
 (void)err(s);
 if(length==0u)return true;
 sw_te_usb_disconnect(s);return false;
}
void sw_te_usb_disconnect(sw_te_usb_server_t*s){
 if(!s)return;
 if(sw_te_upload_state(&s->upload)==SW_TE_UPLOAD_ACTIVE)sw_te_upload_abort(&s->upload);
 if(s->io.disconnect)s->io.disconnect(s->io.context);
}
bool sw_te_usb_upload_active(const sw_te_usb_server_t*s){
 return s&&sw_te_upload_state(&s->upload)==SW_TE_UPLOAD_ACTIVE;
}
