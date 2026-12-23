// SPDX-License-Identifier: GPL-3.0-only
#include "sy_int.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
float sy_sqrt(float x){return x>0?sqrtf(x):0;}
void* cf_fx_new(void){return calloc(1,sizeof(sy_synth));}
void cf_fx_reset(void* ptr){
    sy_synth *s=ptr;
    if(!s)return;
    memset(s,0,sizeof *s);
    s->fs=44100.f;s->ifs=1.f/s->fs;s->bdt=SY_BLOCK/s->fs;
    s->part_g=s->part_g_prev=s->dry_g=1.f;
    s->ch_rng=777;s->ch_sh_from=s->ch_sh_to=.5f;s->ch_hold=207;
    sy_fx_reset(s);hyb_rv_set_full(s,1);
}
void cf_fx_run(void* ptr,const unsigned char* patch,const unsigned char* shim,float tempo,
               const float* in,const float* right,float* l,float* r){
    sy_synth *s=ptr;
    for(int i=0;i<256;i++){s->patch[i]=patch[i];s->pv[i]=patch[i];}
    s->bpm_now=tempo;
    s->dry_g=patch[186]/127.f;
    hyb_rv_shim(s,shim);
    sy_fx_render(s,l,r,in,right);
    for(int k=0;k<SY_BLOCK;k++){l[k]*=-1.f/.86f;r[k]*=-1.f/.86f;}
}
