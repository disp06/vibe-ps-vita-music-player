#include "decoder.h"
/* preview build has no audio */
const Decoder dec_mp3, dec_ogg, dec_flac, dec_wav;

void sys_sample(int *model,int *rev,int *temp,float *cpu,float *heap) {
    *model = *rev = *temp = -1;
    *cpu = -1; *heap = 0;
}
