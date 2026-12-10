#define _POSIX_C_SOURCE 200809L
#include "stemware/te_import.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <io.h>
#else
#include <sys/types.h>
#endif

typedef struct { FILE *file; uint32_t last_sector; } output_t;
typedef struct { const uint8_t *data; uint32_t frames; uint32_t data_size; } pcm16_view_t;

static uint16_t read_u16(const uint8_t *p){return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t read_u32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void put_u16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void put_u32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}

static int seek_file(FILE *file,uint64_t offset){
#if defined(_WIN32)
 return _fseeki64(file,(__int64)offset,SEEK_SET);
#else
 return fseeko(file,(off_t)offset,SEEK_SET);
#endif
}
static uint8_t *read_file(const char *path,size_t *size_out){
 FILE *f=fopen(path,"rb");if(!f){fprintf(stderr,"error: cannot open %s: %s\n",path,strerror(errno));return NULL;}
#if defined(_WIN32)
 if(_fseeki64(f,0,SEEK_END)!=0){fclose(f);return NULL;} __int64 length=_ftelli64(f);
#else
 if(fseeko(f,0,SEEK_END)!=0){fclose(f);return NULL;} off_t length=ftello(f);
#endif
 if(length<44||seek_file(f,0u)!=0){fprintf(stderr,"error: %s is too short or not seekable\n",path);fclose(f);return NULL;}
 if((uint64_t)length>SIZE_MAX){fprintf(stderr,"error: %s is too large for host memory\n",path);fclose(f);return NULL;}
 uint8_t *b=(uint8_t*)malloc((size_t)length);if(!b){fclose(f);return NULL;}
 if(fread(b,1u,(size_t)length,f)!=(size_t)length){fprintf(stderr,"error: short read from %s\n",path);free(b);fclose(f);return NULL;}
 fclose(f);*size_out=(size_t)length;return b;
}
static bool parse_pcm16_stereo(const uint8_t*b,size_t n,pcm16_view_t*out){
 if(!b||!out||n<12u||memcmp(b,"RIFF",4u)||memcmp(b+8,"WAVE",4u))return false;
 uint32_t riff_size=read_u32(b+4);if(riff_size<4u||(uint64_t)riff_size+8u>n)return false;
 size_t end=(size_t)riff_size+8u,off=12u,data_off=0u;uint32_t data_size=0u,rate=0u,byte_rate=0u;
 uint16_t tag=0u,ch=0u,align=0u,bits=0u;bool fmt=false,data=false;
 while(off<=end&&end-off>=8u){
  const uint8_t*ck=b+off;uint32_t sz=read_u32(ck+4);size_t payload=off+8u;
  if((uint64_t)payload+sz>end)return false;
  if(!memcmp(ck,"fmt ",4u)){
   if(fmt||sz<16u)return false;
   tag=read_u16(b+payload);ch=read_u16(b+payload+2u);
   rate=read_u32(b+payload+4u);byte_rate=read_u32(b+payload+8u);
   align=read_u16(b+payload+12u);bits=read_u16(b+payload+14u);fmt=true;
  }else if(!memcmp(ck,"data",4u)){
   if(data)return false;
   data_off=payload;data_size=sz;data=true;
  }
  uint64_t next=(uint64_t)payload+sz+(sz&1u);
  if(next>end){if((uint64_t)payload+sz==end)off=end;else return false;}else off=(size_t)next;
 }
 if(!fmt||!data||tag!=1u||ch!=2u||rate!=48000u||bits!=16u||align!=4u||
    byte_rate!=192000u||data_size==0u||data_size%4u!=0u)return false;
 out->data=&b[data_off];out->data_size=data_size;out->frames=data_size/4u;return true;
}
static uint8_t *make_combined_wav(const pcm16_view_t stems[4],size_t*out_size,uint32_t*frames_out){
 uint32_t frames=0u;for(uint8_t i=0;i<4;i++)if(stems[i].frames>frames)frames=stems[i].frames;
 uint64_t data64=(uint64_t)frames*24u,total64=44u+data64;
 if(frames==0u||data64>UINT32_MAX||total64>SIZE_MAX)return NULL;
 uint32_t data_size=(uint32_t)data64;size_t total=(size_t)total64;
 uint8_t*b=(uint8_t*)calloc(total,1u);if(!b)return NULL;
 memcpy(b,"RIFF",4u);put_u32(b+4,(uint32_t)total-8u);memcpy(b+8,"WAVE",4u);
 memcpy(b+12,"fmt ",4u);put_u32(b+16,16u);put_u16(b+20,1u);put_u16(b+22,8u);
 put_u32(b+24,48000u);put_u32(b+28,1152000u);put_u16(b+32,24u);put_u16(b+34,24u);
 memcpy(b+36,"data",4u);put_u32(b+40,data_size);
 uint8_t*dst=b+44u;
 for(uint32_t frame=0;frame<frames;frame++){
  for(uint8_t stem=0;stem<4;stem++){
   for(uint8_t channel=0;channel<2;channel++){
    int32_t sample=0;
    if(frame<stems[stem].frames){
     const uint8_t*p=stems[stem].data+(uint64_t)frame*4u+(uint32_t)channel*2u;
     sample=(int32_t)(int16_t)read_u16(p)*256;
    }
    uint32_t raw=(uint32_t)sample&0x00FFFFFFu;
    *dst++=(uint8_t)raw;*dst++=(uint8_t)(raw>>8);*dst++=(uint8_t)(raw>>16);
   }
  }
 }
 *out_size=total;*frames_out=frames;return b;
}
static bool write_sector(void*context,uint32_t index,const uint8_t sector[SW_TE_SECTOR_SIZE]){
 output_t*out=(output_t*)context;if(!out||!out->file||!sector||index==0u||index>SW_TE_MAX_ALBUM_SECTORS)return false;
 uint64_t offset=(uint64_t)index*SW_TE_SECTOR_SIZE;
 if(seek_file(out->file,offset)!=0||fwrite(sector,1u,SW_TE_SECTOR_SIZE,out->file)!=SW_TE_SECTOR_SIZE)return false;
 out->last_sector=index;return true;
}
static void usage(const char*program){
 fprintf(stderr,
  "Usage (combined 8-channel WAV input):\n  %s <output.tealbum> <album-title> <track-title> <artist> <bpm> <8ch-24bit-48kHz.wav> [track tuple ...]\n"
  "Usage (four stereo stem files per track):\n  %s --stems <output.tealbum> <album-title> <track-title> <artist> <bpm> <drums.wav> <bass.wav> <vocals.wav> <other.wav> [track tuple ...]\n"
  "\n--stems accepts classic PCM 16-bit stereo 48 kHz WAV files; channels are interleaved in drums,bass,vocals,other L/R order and shorter stems are padded with silence.\n",
  program,program);
}
int main(int argc,char**argv){
 bool stems_mode=argc>1&&strcmp(argv[1],"--stems")==0;
 const int base=stems_mode?2:1;const int tuple=stems_mode?7:4;const int start=base+2;
 if(argc<start+tuple||((argc-start)%tuple)!=0){usage(argv[0]);return 2;}
 uint32_t count=(uint32_t)(argc-start)/tuple;
 if(count==0u||count>SW_TE_MAX_SONGS){fprintf(stderr,"error: track count must be 1..%u\n",SW_TE_MAX_SONGS);return 2;}
 uint8_t*file_bytes[SW_TE_MAX_SONGS]={0};size_t file_sizes[SW_TE_MAX_SONGS]={0};
 sw_te_wav_t wavs[SW_TE_MAX_SONGS];sw_te_wav_track_t tracks[SW_TE_MAX_SONGS];
 memset(wavs,0,sizeof(wavs));memset(tracks,0,sizeof(tracks));
 for(uint32_t i=0;i<count;i++){
  int at=start+(int)i*tuple;const char*title=argv[at];const char*artist=argv[at+1];const char*bpm_text=argv[at+2];
  char*end=NULL;double bpm=strtod(bpm_text,&end);if(end==bpm_text||*end!='\0'){fprintf(stderr,"error: invalid BPM for '%s'\n",title);goto cleanup;}
  if(!stems_mode){
   const char*path=argv[at+3];file_bytes[i]=read_file(path,&file_sizes[i]);if(!file_bytes[i])goto cleanup;
  }else{
   uint8_t*stem_bytes[4]={0};size_t stem_sizes[4]={0};pcm16_view_t views[4];bool ok=true;
   for(uint8_t s=0;s<4;s++){
    const char*path=argv[at+3+s];stem_bytes[s]=read_file(path,&stem_sizes[s]);
    if(!stem_bytes[s]||!parse_pcm16_stereo(stem_bytes[s],stem_sizes[s],&views[s])){
     fprintf(stderr,"error: %s must be classic PCM 16-bit stereo 48 kHz WAV\n",path);ok=false;break;
    }
   }
   if(ok)file_bytes[i]=make_combined_wav(views,&file_sizes[i],&wavs[i].frame_count);
   for(uint8_t s=0;s<4;s++)free(stem_bytes[s]);
   if(!ok||!file_bytes[i])goto cleanup;
  }
  if(!sw_te_wav_open(&wavs[i],file_bytes[i],file_sizes[i])){
   fprintf(stderr,"error: track '%s' is not valid stock TE PCM WAV (code %u)\n",title,(unsigned)sw_te_wav_error(&wavs[i]));goto cleanup;
  }
  tracks[i]=(sw_te_wav_track_t){.title=title,.artist=artist,.bpm=bpm,.wav=&wavs[i]};
  fprintf(stderr,"preflight: %s — %u frames, %u channels\n",title,wavs[i].frame_count,wavs[i].channels);
 }
 FILE*out_file=fopen(argv[base],"wb+");if(!out_file){fprintf(stderr,"error: cannot create %s: %s\n",argv[base],strerror(errno));goto cleanup;}
 output_t output={.file=out_file,.last_sector=0u};uint8_t metadata[SW_TE_SECTOR_SIZE];uint32_t total=0u;
 if(!sw_te_import_album_stream(argv[base+1],tracks,(uint8_t)count,metadata,&total,write_sector,&output)){
  fprintf(stderr,"error: album encoding failed; metadata root not published\n");fclose(out_file);goto cleanup;
 }
 if(output.last_sector!=total-1u||seek_file(out_file,0u)!=0||
    fwrite(metadata,1u,sizeof(metadata),out_file)!=sizeof(metadata)||fflush(out_file)!=0){
  fprintf(stderr,"error: failed to finalize album image metadata\n");fclose(out_file);goto cleanup;
 }
 fclose(out_file);
 fprintf(stderr,"created %s: %u TE sectors, %.2f MiB, %u tracks\n",argv[base],total,
  (double)total*SW_TE_SECTOR_SIZE/(1024.0*1024.0),count);
 for(uint32_t i=0;i<count;i++)free(file_bytes[i]);
 return 0;
cleanup:
 for(uint32_t i=0;i<count;i++)free(file_bytes[i]);
 return 1;
}
