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

typedef struct {
 const char *path;
 uint64_t data_offset;
 uint32_t frames;
 FILE *file;
 uint32_t last_read_frame;
 bool read_initialized;
} stem_file_t;

typedef struct {
 stem_file_t stems[4];
 uint32_t frame_count;
 uint32_t cached_frame;
 bool cache_valid;
 int32_t samples[SW_TE_CHANNEL_COUNT];
} track_reader_t;

typedef struct {FILE *file;uint32_t last_sector;} output_t;

static uint16_t read_u16(const uint8_t*p){return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t read_u32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void put_u16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void put_u32(uint8_t*p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}

static int seek_file(FILE*f,uint64_t offset){
#if defined(_WIN32)
 return _fseeki64(f,(__int64)offset,SEEK_SET);
#else
 return fseeko(f,(off_t)offset,SEEK_SET);
#endif
}
static bool read_at(FILE*f,uint64_t offset,uint8_t*bytes,size_t length){
 return f&&seek_file(f,offset)==0&&fread(bytes,1u,length,f)==length;
}
static bool file_length(FILE*f,uint64_t*out){
 if(!f||!out)return false;
#if defined(_WIN32)
 if(_fseeki64(f,0,SEEK_END)!=0)return false;
 __int64 n=_ftelli64(f);if(n<0)return false;*out=(uint64_t)n;
#else
 if(fseeko(f,0,SEEK_END)!=0)return false;
 off_t n=ftello(f);if(n<0)return false;*out=(uint64_t)n;
#endif
 return true;
}

/* Parse only the bounded PCM16-stereo WAV header; audio remains file-backed. */
static bool inspect_stem_file(const char*path,stem_file_t*out){
 FILE*f=fopen(path,"rb");if(!f){fprintf(stderr,"error: cannot open %s: %s\n",path,strerror(errno));return false;}
 uint64_t length=0u;uint8_t head[12];
 if(!file_length(f,&length)||length<12u||!read_at(f,0u,head,sizeof(head))||
    memcmp(head,"RIFF",4u)||memcmp(head+8,"WAVE",4u)){fclose(f);return false;}
 uint32_t riff_size=read_u32(head+4);if(riff_size<4u||(uint64_t)riff_size+8u>length){fclose(f);return false;}
 uint64_t riff_end=(uint64_t)riff_size+8u,off=12u,data_off=0u;
 uint32_t data_size=0u,rate=0u,byte_rate=0u;uint16_t tag=0u,channels=0u,align=0u,bits=0u;
 bool fmt=false,data=false;
 while(off<=riff_end&&riff_end-off>=8u){
  uint8_t chunk[8];if(!read_at(f,off,chunk,sizeof(chunk))){fclose(f);return false;}
  uint32_t size=read_u32(chunk+4);uint64_t payload=off+8u;
  if(payload+(uint64_t)size>riff_end){fclose(f);return false;}
  if(!memcmp(chunk,"fmt ",4u)){
   uint8_t fmt_bytes[16];if(fmt||size<16u||!read_at(f,payload,fmt_bytes,sizeof(fmt_bytes))){fclose(f);return false;}
   tag=read_u16(fmt_bytes);channels=read_u16(fmt_bytes+2u);rate=read_u32(fmt_bytes+4u);
   byte_rate=read_u32(fmt_bytes+8u);align=read_u16(fmt_bytes+12u);bits=read_u16(fmt_bytes+14u);fmt=true;
  }else if(!memcmp(chunk,"data",4u)){
   if(data){fclose(f);return false;}data_off=payload;data_size=size;data=true;
  }
  uint64_t next=payload+(uint64_t)size+(size&1u);
  if(next>riff_end){if(payload+(uint64_t)size==riff_end)off=riff_end;else{fclose(f);return false;}}
  else off=next;
 }
 fclose(f);
 if(!fmt||!data||tag!=1u||channels!=2u||rate!=48000u||byte_rate!=192000u||
    align!=4u||bits!=16u||data_size==0u||data_size%4u!=0u)return false;
 out->path=path;out->data_offset=data_off;out->frames=data_size/4u;out->file=NULL;
 out->last_read_frame=0u;out->read_initialized=false;return true;
}

static void close_track_files(track_reader_t*track){
 if(!track)return;
 for(uint8_t s=0;s<4u;s++){if(track->stems[s].file){fclose(track->stems[s].file);track->stems[s].file=NULL;}}
}
static bool read_track_sample(void*context,uint32_t frame,uint8_t channel,int32_t*sample){
 track_reader_t*track=(track_reader_t*)context;
 if(!track||!sample||frame>=track->frame_count||channel>=SW_TE_CHANNEL_COUNT)return false;
 if(!track->cache_valid||track->cached_frame!=frame){
  for(uint8_t s=0;s<4u;s++){
   stem_file_t*stem=&track->stems[s];
   int32_t left=0,right=0;
   if(frame<stem->frames){
    if(!stem->file){stem->file=fopen(stem->path,"rb");if(!stem->file)return false;stem->read_initialized=false;}
    if(!stem->read_initialized||frame!=stem->last_read_frame+1u){
     if(seek_file(stem->file,stem->data_offset+(uint64_t)frame*4u)!=0)return false;
    }
    uint8_t pcm[4];if(fread(pcm,1u,sizeof(pcm),stem->file)!=sizeof(pcm))return false;
    left=(int32_t)(int16_t)read_u16(pcm)*256;
    right=(int32_t)(int16_t)read_u16(pcm+2u)*256;
    stem->last_read_frame=frame;stem->read_initialized=true;
   }
   track->samples[(uint32_t)s*2u]=left;
   track->samples[(uint32_t)s*2u+1u]=right;
  }
  track->cached_frame=frame;track->cache_valid=true;
 }
 *sample=track->samples[channel];
 if(frame==track->frame_count-1u&&channel==SW_TE_CHANNEL_COUNT-1u){
  close_track_files(track);track->cache_valid=false;
 }
 return true;
}

static bool write_sector(void*context,uint32_t index,const uint8_t sector[SW_TE_SECTOR_SIZE]){
 output_t*out=(output_t*)context;if(!out||!out->file||!sector||index==0u||index>SW_TE_MAX_ALBUM_SECTORS)return false;
 if(seek_file(out->file,(uint64_t)index*SW_TE_SECTOR_SIZE)!=0||
    fwrite(sector,1u,SW_TE_SECTOR_SIZE,out->file)!=SW_TE_SECTOR_SIZE)return false;
 out->last_sector=index;return true;
}
static void usage(const char*program){
 fprintf(stderr,"Usage:\n  %s --stems <output.tealbum> <album-title> <track-title> <artist> <bpm> <drums.wav> <bass.wav> <vocals.wav> <other.wav> [track tuple ...]\n"
  "\nInput files must be classic PCM 16-bit stereo 48 kHz WAV. The packer reads them file-backed while encoding; stems are interleaved drums,bass,vocals,other L/R and shorter stems are padded with silence. Metadata/root sector is published to the output only after all data sectors succeed.\n",program);
}

int main(int argc,char**argv){
 if(argc<10||strcmp(argv[1],"--stems")!=0||((argc-3)%7)!=0){usage(argv[0]);return 2;}
 const int start=3,tuple=7;uint32_t count=(uint32_t)(argc-start)/tuple;
 if(count==0u||count>SW_TE_MAX_SONGS){fprintf(stderr,"error: track count must be 1..%u\n",SW_TE_MAX_SONGS);return 2;}
 track_reader_t readers[SW_TE_MAX_SONGS];sw_te_pcm_track_t tracks[SW_TE_MAX_SONGS];
 sw_te_song_extent_t unused_extents[SW_TE_MAX_SONGS];
 (void)unused_extents;
 memset(readers,0,sizeof(readers));memset(tracks,0,sizeof(tracks));
 for(uint32_t i=0;i<count;i++){
  int at=start+(int)i*tuple;const char*title=argv[at];const char*artist=argv[at+1];const char*bpm_text=argv[at+2];
  char*end=NULL;double bpm=strtod(bpm_text,&end);if(end==bpm_text||*end!='\0'){fprintf(stderr,"error: invalid BPM for track '%s'\n",title);goto cleanup;}
  uint32_t frames=0u;
  for(uint8_t s=0;s<4u;s++){
   if(!inspect_stem_file(argv[at+3+s],&readers[i].stems[s])){
    fprintf(stderr,"error: %s must be classic PCM 16-bit stereo 48 kHz WAV\n",argv[at+3+s]);goto cleanup;
   }
   if(readers[i].stems[s].frames>frames)frames=readers[i].stems[s].frames;
  }
  if(frames==0u){fprintf(stderr,"error: track '%s' has no audio frames\n",title);goto cleanup;}
  readers[i].frame_count=frames;
  tracks[i]=(sw_te_pcm_track_t){.title=title,.artist=artist,.bpm=bpm,.frame_count=frames,
   .read_sample=read_track_sample,.read_context=&readers[i]};
  fprintf(stderr,"preflight: %s — %u frames, file-backed 4-stem input\n",title,frames);
 }
 FILE*out_file=fopen(argv[2],"wb+");if(!out_file){fprintf(stderr,"error: cannot create %s: %s\n",argv[2],strerror(errno));goto cleanup;}
 output_t output={.file=out_file,.last_sector=0u};uint8_t metadata[SW_TE_SECTOR_SIZE];uint32_t total=0u;
 if(!sw_te_import_album_pcm_stream(argv[2],tracks,(uint8_t)count,metadata,&total,write_sector,&output)){
  fprintf(stderr,"error: album encoding failed; output root metadata not published\n");fclose(out_file);goto cleanup;
 }
 if(output.last_sector!=total-1u||seek_file(out_file,0u)!=0||
    fwrite(metadata,1u,sizeof(metadata),out_file)!=sizeof(metadata)||fflush(out_file)!=0){
  fprintf(stderr,"error: failed to finalize album image metadata\n");fclose(out_file);goto cleanup;
 }
 fclose(out_file);
 fprintf(stderr,"created %s: %u TE sectors, %.2f MiB, %u tracks\n",argv[2],total,
  (double)total*SW_TE_SECTOR_SIZE/(1024.0*1024.0),count);
 return 0;
cleanup:
 for(uint32_t i=0;i<count;i++)close_track_files(&readers[i]);
 return 1;
}
