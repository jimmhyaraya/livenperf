/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: the tempo on the last pad while its knob turns (the helpers: tests/yei_render.c) */
#define YEI_RENDER_LIB 1
static unsigned padled_rgb[16];
#define padled_set(p, r, g, b) (padled_rgb[p] = (unsigned)(g) << 16 | (unsigned)(r) << 8 | (unsigned)(b))
#include "yei_render.c"
int main(void)
{
    uint32_t g,bad=0,k,ms;
    ysetup();
    for (g=0;g<11;g++) {
        const yei_panel_t *pn; uint32_t own, on=0, rise=0, was=0, other=0, t0;
        yload(YG11[g]*64u); ydraw(); pn=jr_pn();
        jr_pads=0; jr_pk=0; jr_page=(uint8_t)jr_fxp(); jr_arpg=1; ydraw();   /* (the tempo: the ARP page's K1) */
        for (k=0;k<8;k++) if (jr_knob(k) && jr_knob(k)->param==YEI_K_BPM) break;
        if (k==8) { bad++; printf("%u: no BPM knob\n",g); continue; }
        song.g[G_BPM]=120; jr_pad_leds(); own=padled_rgb[15];
        fm1_ms+=5000; jr_pad_leds(); if (padled_rgb[15]!=own) bad++, printf("%u: pad 16 changed with no turn\n",g);
        jr_turn(k,1); t0=fm1_ms;
        for (ms=0; ms<2990; ms++) { uint32_t c; fm1_ms=t0+ms; beat_pos=(uint32_t)((uint64_t)ms*FS/1000u)%beat_samples(); jr_pad_leds(); c=padled_rgb[15];
            if (c==(255u<<8)) { on++; rise+=!was; was=1; } else if (c==0) was=0; else other++; }
        if (other || rise<5 || rise>7 || on<600 || on>900) bad++, printf("%u: blink wrong: red %u ms, %u beats, other %u (bpm %d)\n",g,on,rise,other,song.g[G_BPM]);
        /* (0.7.7, QA Y76-2) the song's beat: red as a beat starts and dark at its half, whatever the ms clock says;
         * an external clock that leads: its beat while it runs, dark while it does not */
        fm1_ms=t0+2991; beat_pos=0; jr_pad_leds(); if (padled_rgb[15]!=(255u<<8)) bad++, printf("%u: not red on the beat\n",g);
        beat_pos=beat_samples()/2u; jr_pad_leds(); if (padled_rgb[15]!=0) bad++, printf("%u: red at half a beat\n",g);
        song.g[G_CLOCK]=1; midi_beat_samples=FS; song.playing=1; beat_pos=FS/5u; jr_pad_leds();
        if (padled_rgb[15]!=(255u<<8)) bad++, printf("%u: external clock, 60 BPM: dark 200 ms into its beat\n",g);
        song.playing=0; beat_pos=0; jr_pad_leds(); if (padled_rgb[15]!=0) bad++, printf("%u: external clock stopped: red\n",g);
        song.g[G_CLOCK]=0; midi_beat_samples=0;
        fm1_ms=t0+4000; beat_pos=0; jr_pad_leds(); if (padled_rgb[15]!=(255u<<8)) bad++, printf("%u: pad 16 gone before 5 s\n",g);
        fm1_ms=t0+5001; jr_pad_leds(); if (padled_rgb[15]!=own) bad++, printf("%u: pad 16 not back after 5 s\n",g);
        jr_turn(k,-1); jr_patch=1; jr_pad_leds(); if (padled_rgb[15]==(255u<<8)) {} jr_patch=0; fm1_ms+=6000; jr_pad_leds();
    }
    printf("bpm pad: 11 synths, bad %u\n",bad);
    return bad!=0;
}
