#include "stemware/te_library.h"
#include <assert.h>
#include <string.h>
static uint8_t media[3][SW_TE_SECTOR_SIZE];static int reads;
static bool rd(void*ctx,uint32_t s,uint8_t out[SW_TE_SECTOR_SIZE]){(void)ctx;if(s>=3)return false;reads++;memcpy(out,media[s],SW_TE_SECTOR_SIZE);return true;}
int main(void){
 sw_te_song_info_t song={.title="Song",.artist="Artist",.frame_count=1,.bpm=80};
 sw_te_song_extent_t ext;uint32_t total;assert(sw_te_build_metadata("Album",&song,1,media[0],&ext,&total));assert(total==3);sw_te_build_end_sector(media[2]);
 sw_te_library_t l;assert(sw_te_library_mount(&l,NULL,rd,524288u));assert(l.mounted&&l.album.song_count==1&&strcmp(l.album.songs[0].title,"Song")==0);assert(reads==2);
 sw_te_player_t p;assert(sw_te_library_song_player(&l,0,&p));assert(sw_te_player_frames(&p)==SW_TE_FRAMES_PER_SECTOR);
 assert(!sw_te_library_song_player(&l,1,&p));
 media[2][SW_TE_SECTOR_SIZE-SW_TE_MAGIC_SIZE]=0;assert(!sw_te_library_mount(&l,NULL,rd,3));
 assert(!sw_te_library_mount(&l,NULL,rd,2));
 return 0;
}
