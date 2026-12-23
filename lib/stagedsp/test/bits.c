/* SPDX-License-Identifier: Apache-2.0 */
/* Copyright (C) 2026 ARAMAR SpA */
/* stagedsp: every block driven by a fixed sequence, one hash of its output bits (bits.sh compares the compilers) */
#include "../stagedsp.h"
#ifdef __wasm__
#define X __attribute__((visibility("default")))
#else
#define X
#endif
static sds_ladder v[5]; static sds_dec d; static sds_reverb R; static sds_amp A; static float acc[256],y[32],l[32],r[32];
X uint32_t run(uint32_t blocks){ uint32_t h=2166136261u,s=1,c; sds_ladder*vp[5]; sds_ladder_par p[5]; sds_dec_reset(&d); sds_reverb_reset(&R); sds_amp_reset(&A);
 for(uint32_t i=0;i<5;i++){ sds_ladder_par a={{i&3,3,i>>1},{25000000+i*9000000,25100000,12500000},0x70000000u,{.5f,.4f,.3f},{.5f,.4f,.3f},2.f,.3f,.3f,1.f,1.f,0,1}; p[i]=a; vp[i]=&v[i]; sds_ladder_reset(&v[i]); v[i].ph[0]=0; v[i].ph[1]=0x15555555u; v[i].ph[2]=77; }
 sds_reverb_par q={44100,2.1f,1.f,4000,0};
 for(uint32_t k=0;k<blocks;k++){ for(int i=0;i<256;i++)acc[i]=0; s=s*1664525u+1013904223u; c=1+k/64%5; for(uint32_t i=0;i<5;i++){ p[i].g0=p[i].g1; p[i].g1=.01f+(float)((s>>20)*(i+1)&4095)/2048.f; p[i].k0=p[i].k1; p[i].k1=(float)(s>>8&255)/60.f; p[i].level0[1]=p[i].level1[1]; p[i].level1[1]=(float)(k>>4&3)/4.f; p[i].wave[0]=((k>>6)+i)&3; p[i].amp0=p[i].amp1; p[i].amp1=(float)(k&63)/64.f; } if(k%700==0)q.t_lo=.5f+(float)(k/700); q.hold=k%900>800;
  sds_ladder_run(vp,p,c,acc,32); sds_dec_run(&d,acc,y,32); sds_reverb_run(&R,&q,y,l,r,32); sds_amp_run(&A,1.f+(float)(k&255)/40.f,2.f,44100,y,32);
  for(int i=0;i<32;i++){ union{float f;uint32_t u;}a={l[i]},b={r[i]},c={y[i]}; h=(h^a.u)*16777619u; h=(h^b.u)*16777619u; h=(h^c.u)*16777619u; } } return h; }
#ifndef __wasm__
#include <stdio.h>
int main(){printf("%u\n",run(6000));}
#endif
