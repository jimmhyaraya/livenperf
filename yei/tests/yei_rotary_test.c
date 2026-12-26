/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei 0.6.3 (JJ: ROTARY from FAST to OFF was cut dead): J-B3, a chord held, the rotary FAST and then OFF:
 * the sound still turns between left and right, slower and less, until it stands still in the middle; no step in the
 * output; another preset with no rotary comes in still, at once; OFF from the start is as mono as ever.
 * J-FISA (JJ, 26-Dec: its original has none): in the middle, whatever its old value and the mod wheel say.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_rotary_test tests/yei_rotary_test.c -lm */
#define YEI_LEVEL_LIB 1
#include "yei_level_test.c"
static double wid, step, last_l, last_r;
static uint32_t turns;                              /* half turns of the sound, left to right and back */
/* s seconds: wid = how far it stands to a side, at its most (0 middle, 1 a side alone); step = the largest in a sample */
static void play(double s)
{
    int32_t o[2 * CTL];
    uint32_t b, i, nb = (uint32_t)(s * FS / CTL), side = 0;
    double d = 0, a = 0;
    wid = step = 0, turns = 0;
    for (b = 0; b < nb; b++) {
        blk1(o);
        for (i = 0; i < CTL; i++) {
            double l = mix_l[i] + (double)wet[i], r = mix_r[i] + (double)wet[i];
            d += fabs(l) - fabs(r), a += fabs(l) + fabs(r);
            step = fmax(step, fmax(fabs(l - last_l), fabs(r - last_r)));
            last_l = l, last_r = r;
        }
        if (b % 16u == 15u) {                       /* 12 ms */
            double p = a > 0 ? d / a : 0;
            wid = fmax(wid, fabs(p));
            if (fabs(p) > 0.02) {
                turns += side && side != (p > 0 ? 1u : 2u);
                side = p > 0 ? 1u : 2u;
            }
            d = a = 0;
        }
    }
}
static int bad;
static void ck(int ok, const char *s) { printf("yei rotary: %-108s %s\n", s, ok ? "ok" : "FAIL"); bad += !ok; }
int main(void)
{
    static const struct { uint32_t idx; const char *n; } S[2] = {{YEI_GH * YEI_GSIZE, "J-B3"}, {YEI_GO * YEI_GSIZE, "J-FISA"}};
    static const uint8_t N[4] = {48, 60, 64, 67};
    char m[200];
    uint32_t k, i, from;
    ui_power_on();
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0, jr_patch = jr_write = 0, ui.home = 1;
    fm1_in.notes = fm1_in.buttons = 0;
    song.master_q12 = MASTER_FULL;
    for (k = 0; k < 24u; k++) {                         /* (J-FISA: every factory sound, dry) */
        jr_load_q(S[1].idx + k, 1);
        TSEL->p[P_E7] = 2, TSEL->mw = 127, TSEL->p[P_REV] = TSEL->p[P_DLY] = 0;
        play(0.3);
        for (i = 0; i < 4u; i++)
            midi_in_q[mi_w++ % MQ] = 0x9009u | (uint32_t)N[i] << 16 | 100u << 24;
        play(1.5);
        sprintf(m, "J-FISA %u: nothing moves from side to side (%.3f)", (unsigned)k + 1u, wid);
        ck(wid < 0.002, m);
        for (i = 0; i < 4u; i++)
            midi_in_q[mi_w++ % MQ] = 0x8008u | (uint32_t)N[i] << 16;
        TSEL->mw = 0;
        play(0.3);
    }
    for (k = 0; k < 1u; k++)
        for (from = 2; from; from--) {
            double w[9], own, st = 0;
            uint32_t t[9], ok;
            jr_load_q(S[k].idx, 1);
            TSEL->p[P_E7] = 0, TSEL->p[P_CHOR] = 0, TSEL->p[P_REV] = TSEL->p[P_DLY] = 0, TSEL->p[P_LD_AMP] = 0;
            play(8);
            for (i = 0; i < 4u; i++)
                midi_in_q[mi_w++ % MQ] = 0x9009u | (uint32_t)N[i] << 16 | 100u << 24;
            play(1), play(1);
            sprintf(m, "%s, ROTARY OFF from the start: in the middle (%.3f)", S[k].n, wid);
            ck(wid < 0.01, m);
            TSEL->p[P_E7] = (int16_t)from;
            play(8), own = step, play(1);          /* (as long as the 8 s after it: the wheels' phases drift) */
            w[0] = wid, t[0] = turns, own = fmax(own, step);
            TSEL->p[P_E7] = 0;
            for (i = 1; i < 9u; i++)
                play(1), w[i] = wid, t[i] = turns, st = fmax(st, step);
            if (S[k].idx / YEI_GSIZE == YEI_GH)
                play(7), play(1), w[8] = wid;          /* (its drum needs ten from FAST, as the measured one's) */
            printf("  %s from %s, second by second:", S[k].n, from == 2u ? "FAST" : "SLOW");
            for (i = 0; i < 9u; i++)
                printf(" %.2f/%u", w[i], t[i]);
            printf("  (width / half turns)\n");
            ok = from == 2u ? w[1] > w[0] * 0.6 && t[1] > 2u && (t[1] < t[0] || t[2] < t[0]) && w[2] > 0.05 : w[1] > w[0] * 0.3;
            sprintf(m, "%s, %s to OFF: heard slowing down, then still (%.3f after 8 s, J-B3 16)", S[k].n, from == 2u ? "FAST" : "SLOW", w[8]);
            ck(ok && w[8] < 0.02, m);
            sprintf(m, "%s: no step on the way: the largest %.0f (turning %.0f)", S[k].n, st, own);
            ck(st < own * 1.1, m);
            TSEL->p[P_E7] = 2;                          /* another preset, no rotary: still at once */
            play(4);
            jr_load_q(S[k].idx + 1u, 1);
            TSEL->p[P_E7] = 0, TSEL->p[P_CHOR] = 0, TSEL->p[P_REV] = TSEL->p[P_DLY] = 0, TSEL->p[P_LD_AMP] = 0;
            for (i = 0; i < 4u; i++)
                midi_in_q[mi_w++ % MQ] = 0x9009u | (uint32_t)N[i] << 16 | 100u << 24;
            play(S[k].idx / YEI_GSIZE == YEI_GH ? 11 : 0.3), play(1);   /* (J-B3's rotors run out as the cabinet's) */
            sprintf(m, "%s: a preset without it after one on FAST: in the middle after 0.3 s (J-B3: 15 s) (%.3f)", S[k].n, wid);
            ck(wid < 0.01, m);
            for (i = 0; i < 4u; i++)
                midi_in_q[mi_w++ % MQ] = 0x8008u | (uint32_t)N[i] << 16;
            play(1);
        }
    printf("yei rotary: %s (%d FAIL)\n", bad ? "FAILED" : "all ok", bad);
    return bad != 0;
}
