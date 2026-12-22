/* SPDX-License-Identifier: Apache-2.0 */
/* Copyright (C) 2026 ARAMAR SpA */
/* stagedsp: every block driven by a fixed sequence, one hash of its output bits (bits.sh compares the compilers) */
#include "../stagedsp.h"
#ifdef __wasm__
#define X __attribute__((visibility("default")))
#else
#define X
#endif
static sds_ladder v; static sds_dec d; static sds_reverb R; static sds_amp A; static float acc[256],y[32],l[32],r[32];
X uint32_t run(uint32_t blocks){ uint32_t h=2166136261u,s=1,ph[3]={0,0x15555555u,77}; sds_ladder_reset(&v,0); sds_dec_reset(&d); sds_reverb_reset(&R); sds_amp_reset(&A);
 sds_ladder_par p={0,3,{25000000,25100000,12500000},0x70000000u,{.5f,.4f,.3f},2.f,1.2f,.3f,1.1f,0,1}; sds_reverb_par q={44100,2.1f,1.f,4000,0};
 for(uint32_t k=0;k<blocks;k++){ for(int i=0;i<256;i++)acc[i]=0; s=s*1664525u+1013904223u; p.g=.01f+(float)(s>>20)/4096.f; p.k=(float)(s>>8&255)/200.f; p.wave1=k>>6&3; p.amp0=p.amp1; p.amp1=(float)(k&63)/64.f; if(k%700==0)q.t_lo=.5f+(float)(k/700); q.hold=k%900>800;
  sds_ladder_run(&v,&p,ph,acc,32); sds_dec_run(&d,acc,y,32); sds_reverb_run(&R,&q,y,l,r,32); sds_amp_run(&A,1.f+(float)(k&255)/40.f,2.f,44100,y,32);
  for(int i=0;i<32;i++){ union{float f;uint32_t u;}a={l[i]},b={r[i]},c={y[i]}; h=(h^a.u)*16777619u; h=(h^b.u)*16777619u; h=(h^c.u)*16777619u; } } return h; }
#ifndef __wasm__
#include <stdio.h>
int main(){printf("%u\n",run(6000));}
#endif
