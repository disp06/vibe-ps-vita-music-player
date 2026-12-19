#include "decoder.h"
/* preview build has no audio */
const Decoder dec_mp3, dec_ogg, dec_flac, dec_wav;

int sys_local_seconds(void) { return 15*3600+15*60; }
int player_folder_sleep(int enable) { return enable; }
void sys_sample(int *model,int *rev,int *temp,float *cpu,float *heap) {
    *model = *rev = *temp = -1;
    *cpu = -1; *heap = 0;
}
