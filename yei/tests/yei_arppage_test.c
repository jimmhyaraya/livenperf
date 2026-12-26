/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: the arpeggio's page of knobs (the helpers: tests/yei_render.c) */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
int main(void)
{
    static const uint8_t AP[8] = {YEI_K_BPM, P_AMODE, P_ARATE, P_AOCT, P_AGATE, P_ASWING, P_APROB, P_AORDER};
    uint32_t g, bad = 0, k, i, shots = 0;
    ysetup();
    for (g = 0; g < 11; g++) {
        track_t *t; int16_t snap[P_COUNT]; int dirty0 = 0, dirty1 = 0; uint8_t pg0; char n[JR_KN], v[24];
        yload(YG11[g] * 64u); ydraw(); t = TSEL;
        jr_pads = 0; jr_pk = 0; jr_page = 0; ydraw(); pg0 = jr_page;
        jr_ed_now(&dirty0);
        for (i = 0; i < P_COUNT; i++) snap[i] = t->p[i];
        yui_button(B_ARP, JR_LR_HOLD + 60); ydraw();
        if (!jr_arpg) { bad++; printf("%u: ARP held did not open the page\n", g); continue; }
        if (t->p[P_AMODE] != snap[P_AMODE]) bad++, printf("%u: the hold changed ARP on/off\n", g);
        if (!jr_dial()) bad++, printf("%u: not round knobs\n", g);
        for (k = 0; k < 8; k++) {
            const yei_knob_t *kn = jr_knob(k); const param_desc_t *d; int32_t x;
            if (!kn || kn->param != AP[k]) { bad++; printf("%u: knob %u wrong\n", g, k); continue; }
            if (AP[k] == YEI_K_BPM) {                        /* the tempo: a global, no parameter of the track touched */
                int32_t b = song.g[G_BPM];
                for (i = 0; i < 2000; i++) jr_turn(k, -1);
                if (song.g[G_BPM] != GP[G_BPM].min) bad++, printf("%u: BPM low end %d\n", g, song.g[G_BPM]);
                for (i = 0; i < 2000; i++) jr_turn(k, 1);
                if (song.g[G_BPM] != GP[G_BPM].max) bad++, printf("%u: BPM high end %d\n", g, song.g[G_BPM]);
                jr_kshow(k, n, v); ydraw();
                if (!v[0]) bad++, printf("%u: BPM shows nothing\n", g);
                song.g[G_BPM] = (int16_t)b;
                continue;
            }
            d = track_desc(t, AP[k]);
            for (i = 0; i < 300; i++) { jr_turn(k, -1); if (!(i % 37)) ydraw(); }
            if (t->p[AP[k]] != d->min) bad++, printf("%u: knob %u low end %d, not %d\n", g, k, t->p[AP[k]], d->min);
            x = jr_kshow(k, n, v); ydraw();
            if (x != 0 || !v[0]) bad++, printf("%u: knob %u shows %d '%s' at the low end\n", g, k, x, v);
            for (i = 0; i < 300; i++) { jr_turn(k, 1); if (!(i % 37)) ydraw(); }
            if (t->p[AP[k]] != d->max) bad++, printf("%u: knob %u high end %d, not %d\n", g, k, t->p[AP[k]], d->max);
            x = jr_kshow(k, n, v); ydraw();
            if (x != 100 || !v[0]) bad++, printf("%u: knob %u shows %d '%s' at the high end\n", g, k, x, v);
            if (g == 2 && k == 7 && !shots++) yshot("arp_page_jpro");
            jr_turn(k, 1); jr_turn(k, 1);
            if (t->p[AP[k]] != d->max) bad++, printf("%u: knob %u past the top\n", g, k);
            for (i = 0; i < 300; i++) jr_turn(k, -1);
            for (i = 0; t->p[AP[k]] < snap[AP[k]] && i < 400; i++) jr_turn(k, 1);     /* back as it was (a wide one: near) */
            yei_put_moment(t, AP[k], snap[AP[k]]);
        }
        for (i = 0; i < P_COUNT; i++) if (t->p[i] != snap[i]) { bad++; printf("%u: parameter %u changed (%d -> %d)\n", g, i, snap[i], t->p[i]); break; }
        jr_ed_now(&dirty1);
        if (dirty1 != dirty0) bad++, printf("%u: the arpeggio's knobs left the preset EDITED\n", g);
        yui_button(B_ARP, 30);                               /* a tap: on / off, the page stays */
        if (!jr_arpg || t->p[P_AMODE] == snap[P_AMODE]) bad++, printf("%u: a tap with the page open\n", g);
        yui_button(B_ARP, 30);
        jr_page_next(); ydraw();
        if (jr_arpg || jr_page != pg0 || jr_pads) bad++, printf("%u: KNOB BANK did not go back to the page before\n", g);
        if (jr_knob(0) && jr_knob(0)->param == YEI_K_BPM) bad++, printf("%u: still the arpeggio's knobs\n", g);
        yui_button(B_ARP, JR_LR_HOLD + 60);
        jr_fx_page(); ydraw();
        if (jr_arpg || jr_page != jr_fxp()) bad++, printf("%u: FX did not close it\n", g);
        jr_page = 0;
        yui_button(B_ARP, JR_LR_HOLD + 60); yui_button(B_ARP, JR_LR_HOLD + 60); ydraw();
        if (jr_arpg) bad++, printf("%u: ARP held again did not close it\n", g);
        jr_patch = 1; yui_button(B_ARP, JR_LR_HOLD + 60);
        if (jr_arpg) bad++, printf("%u: opened over PATCH\n", g);
        jr_patch = 0;
        yui_button(B_ARP, JR_LR_HOLD + 60); jr_pads = jr_pk = 1; ydraw(); jr_turn(1, 1); ydraw();   /* a pad's PADS, then a knob */
        if (!jr_arpg || jr_pads || !jr_dial()) bad++, printf("%u: a knob after a pad's PADS\n", g);
        yei_put_moment(t, P_ARATE, snap[P_ARATE]);
        jr_page_next();
    }
    printf("arp page: 11 synths, bad %u\n", bad);
    return bad != 0;
}
