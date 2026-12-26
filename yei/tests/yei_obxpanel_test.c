/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: J-OBX's panel as the original's (yei_panels_obx.c) on the host.
 *   O-0  every factory sound has a saw or a pulse on each oscillator, as the original, one of its two pads lit
 *   O-1  every knob end to end, up and down, on the 48 factory sounds: in range, both ends shown, no other knob or pad moves
 *   O-2  the pads of both pages: an on / off its own light alone, there and back; one of a choice (Saw / Pls, SIN / square / S/H)
 *        stays lit pressed again; HALF and FULL: one, the other, or none; the free ones nothing
 *   O-3  CHRD: nothing held, nothing kept; a chord held is kept, a key plays it from there up and lets all of it go; off: one note;
 *        on again: the chord kept; a mono sound becomes POLY; another synth's keys as they were; six notes at most
 *   O-4  FREQ 1 and FREQ 2 are apart: the pitches an oscillator plays; OSC 1 off and OSC 2 off: silence; HALF 7 dB less
 *   O-5  random knobs, pads and faders on random sounds: in range, the output bounded
 * cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_obxpanel_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
#include <math.h>
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei obxpanel: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
#define NS 48u
static uint32_t R = 12345;
static uint32_t rnd(uint32_t n) { R = R * 1664525u + 1013904223u; return (R >> 8) % n; }
static void kturn(uint32_t k, int32_t s) { fm1_ms += 200; jr_turn(k, s); jr_glide_run(); }
static void page(uint32_t pg) { jr_page = (uint8_t)pg; jr_pads = jr_pk = jr_arpg = jr_plv = 0; jr_view_t = 0; jr_pshown = jr_pn(); }
static void load(uint32_t pr) { yload(YEI_GX * YEI_GSIZE + pr); jr_dirty = 0; }
static void xpad(uint32_t p) { jr_pp2 = p >= 16u; jr_pad(p & 15u); }
static int in_range(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        if (t->p[i] < param_desc_of(ENGI_OBX, i)->min || t->p[i] > param_desc_of(ENGI_OBX, i)->max)
            return 0;
    return t->p[OBX_HW] == 4 && t->p[OBX_MSW] < 64 && t->p[OBX_SW] < 16 && t->p[OBX_LDST] < 16;
}
/* the knobs: their page, their place and what they show at each end */
#define NK 19u
static const struct { uint8_t pg, k; const char *lo, *hi; } KN[NK] = {
    {0, 1, "0.0", "10.0"}, {0, 2, "0.0", "10.0"}, {0, 4, "0.0", "10.0"}, {0, 5, "0.0", "10.0"}, {0, 6, "OFF", "ON"}, {0, 7, "OFF", "ON"},
    {1, 0, "0.0", "10.0"}, {1, 1, "0.0", "10.0"}, {1, 2, "0.0", "10.0"}, {1, 4, "-24", "+36"}, {1, 5, "0.0", "10.0"}, {1, 6, "-24", "+36"},
    {2, 0, "0.0", "10.0"}, {2, 1, "0.0", "10.0"}, {2, 2, "0.0", "10.0"}, {2, 4, "0.0", "10.0"}, {2, 5, "0.0", "10.0"}, {2, 6, "0.0", "10.0"}, {2, 7, "0.0", "10.0"}};
static void look(char s[NK][24], uint32_t *l)
{
    uint32_t k;
    char n[JR_KN];
    memset(s, 0, NK * 24u);
    for (k = 0; k < NK; k++)
        page(KN[k].pg), jr_kshow(KN[k].k, n, s[k]);
    for (*l = 0, k = 0; k < 32u; k++)
        *l |= (uint32_t)(jr_pn()->pad_lit((int)k) != 0) << k;
}
static int32_t ob[2 * CTL];
static double run(uint32_t blocks)                      /* -> dB, and the largest sample in pk */
{
    double e = 0;
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        mix_block(ob, CTL);
        for (i = 0; i < 2u * CTL; i++)
            e += (double)ob[i] * ob[i];
    }
    return 10 * log10(e / (blocks * 2u * CTL) + 1e-9);
}
static void key(uint32_t n, int on) { midi_in_q[mi_w++ % MQ] = (on ? 0x09u | 0x90u << 8 : 0x08u | 0x80u << 8) | n << 16 | (on ? 100u << 24 : 0u); run(3); }
static uint32_t xheld(uint8_t *o)                       /* the notes held, from the lowest */
{
    uint32_t n = 0, i, x;
    for (x = 0; x < 128u; x++)
        for (i = 0; i < NVOICE; i++)
            if (TSEL->v[i].active && TSEL->v[i].gate && TSEL->v[i].note == x) {
                o[n++] = (uint8_t)x;
                break;
            }
    return n;
}
static int are(const char *w)                           /* the notes held are these */
{
    uint8_t o[16];
    char b[80] = "";
    uint32_t i, n = xheld(o);
    for (i = 0; i < n; i++)
        sprintf(b + strlen(b), "%s%u", i ? " " : "", o[i]);
    if (strcmp(b, w))
        printf("  held \"%s\", not \"%s\"\n", b, w);
    return !strcmp(b, w);
}
int main(void)
{
    static const uint32_t G2[4][3] = {{2, 3, 99}, {6, 7, 99}, {16, 17, 18}, {9, 10, 99}};
    static char a[NK][24], c[NK][24];
    uint32_t pr, k, i, n, bad, l0, l1, j;
    track_t *t;
    ydir = ".";
    ysetup();
    t = TSEL;
    smk_master = 1023, song.master_q12 = 1600;
    for (pr = bad = 0; pr < NS; pr++) {                 /* O-0: each oscillator a saw or a pulse, one of its two pads lit */
        load(pr), ydraw();
        for (i = 0; i < 2u; i++)
            bad += (t->p[P_E0 + i] != 1 && t->p[P_E0 + i] != 2) || (jr_pn()->pad_lit(i ? 6 : 2) != 0) == (jr_pn()->pad_lit(i ? 7 : 3) != 0);
    }
    CK(!bad, "O-0 every factory sound: a saw or a pulse on each oscillator (%u bad)", bad);
    for (pr = bad = 0; pr < NS; pr++)                   /* O-1 */
        for (k = 0; k < NK; k++) {
            char v[24], nn[JR_KN];
            load(pr);
            look(a, &l0);
            page(KN[k].pg);
            j = KN[k].k;
            for (i = 0; i < 90u; i++)
                kturn(j, -8);
            jr_glide_flush(t), jr_kshow(j, nn, v);
            bad += strcmp(v, KN[k].lo) != 0 || !in_range(t);
            for (i = 0; i < 90u; i++)
                kturn(j, 8), bad += !in_range(t);
            jr_glide_flush(t), jr_kshow(j, nn, v);
            bad += strcmp(v, KN[k].hi) != 0;
            look(c, &l1);
            for (i = 0; i < NK; i++)
                bad += i != k && strcmp(a[i], c[i]) != 0;
            bad += l0 != l1 || !jr_dirty;
        }
    CK(!bad, "O-1 the nineteen knobs from end to end, %u sounds (%u bad)", NS, bad);
    for (pr = bad = 0; pr < NS; pr++)                   /* O-2 */
        for (k = 0; k < 32u; k++) {
            const uint32_t *grp = 0;
            int has = k < 24u || k >= 30u;
            if (k == 0u || k == 24u || k == 25u)      /* (CHORD: O-3; SPLIT and DOUBLE: O-7) */
                continue;
            for (i = 0; i < 4u; i++)
                for (j = 0; j < 3u; j++)
                    if (G2[i][j] == k)
                        grp = G2[i];
            load(pr);
            look(a, &l0);
            xpad(k), look(c, &l1);
            bad += memcmp(a, c, sizeof a) != 0 || !in_range(t) || jr_dirty != (has && l0 != l1);
            if (!grp) {
                bad += (l0 ^ l1) != (has ? 1u << k : 0u);
                xpad(k), look(c, &l1), bad += l0 != l1;
                continue;
            }
            for (n = 0, j = 0; j < 3u; j++)
                n |= grp[j] < 32u ? 1u << grp[j] : 0u;
            bad += ((l0 ^ l1) & ~n) != 0 || (l1 & n) != (grp == G2[3] && (l0 & 1u << k) ? 0u : 1u << k);
            xpad(k), look(c, &l0);
            bad += grp == G2[3] ? (l0 & 1u << k) == (l1 & 1u << k) : l0 != l1;
        }
    CK(!bad, "O-2 the pads of both pages, their lights (%u bad)", bad);
    load(1), bad = 0;                                   /* O-3 */
    xpad(0), bad += jr_pn()->pad_lit(0) || strcmp(ui.msg, "HOLD A CHORD");
    key(60, 1), key(64, 1), key(67, 1), key(71, 1), xpad(0);
    bad += !jr_pn()->pad_lit(0);
    key(60, 0), key(64, 0), key(67, 0), key(71, 0), bad += !are("");
    key(50, 1), bad += !are("50 54 57 61");
    key(48, 1), bad += !are("48 50 52 54 55 57 59 61");
    key(50, 0), bad += !are("48 52 55 59");
    xpad(0), bad += jr_pn()->pad_lit(0), key(48, 0), bad += !are("");
    key(48, 1), bad += !are("48"), key(48, 0);
    xpad(0), bad += !jr_pn()->pad_lit(0), key(40, 1), bad += !are("40 44 47 51"), key(40, 0);
    load(32), run(400), bad += jr_pn()->pad_lit(0), key(40, 1), bad += !are("40"), key(40, 0);     /* (Fat Bass: MONO) */
    xpad(0), bad += !jr_pn()->pad_lit(0) || t->p[P_VOICE] != V_POLY, key(40, 1), bad += !are("40 44 47 51"), key(40, 0);
    yload(YEI_GP * YEI_GSIZE), t->p[P_VOICE] = V_POLY, run(400), key(40, 1), bad += !are("40"), key(40, 0);
    load(1), xpad(0), bad += jr_pn()->pad_lit(0);
    for (i = 0; i < 8u; i++)
        key(40u + 3u * i, 1);
    xpad(0);
    for (i = 0; i < 8u; i++)
        key(40u + 3u * i, 0);
    key(50, 1), bad += !are("50 53 56 59 62 65"), key(50, 0), xpad(0);
    CK(!bad, "O-3 CHRD: the chord held kept, one key plays it, let go whole; POLY; J-OBX alone (%u bad)", bad);
    {   /* O-4 */
        double q[5];
        int32_t f[2];
        load(47);
        t->p[OBX_DRIFT] = t->p[OBX_DET] = 0;
        page(1);
        for (i = 0; i < 7u; i++)
            kturn(4, 1);
        for (i = 0; i < 12u; i++)
            kturn(6, -1);
        key(60, 1), run(20);
        for (i = 0; i < NVOICE && !t->v[i].gate; i++)
            ;
        for (k = 0; k < 2u; k++) {
            uint32_t p0 = t->v[i].ph[k];
            mix_block(ob, CTL);
            f[k] = (int32_t)lround(1200 * log2((uint32_t)(t->v[i].ph[k] - p0) / (double)CTL / 4294967296.0 * FS / 261.6256));
        }
        key(60, 0);
        for (k = 0; k < 5u; k++) {                      /* both, 1 alone, 2 alone, 2 HALF alone, none */
            load(47);
            t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 0, t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = 0;
            if (k == 1u || k == 4u)
                xpad(10);
            if (k >= 2u)
                xpad(8);
            if (k == 3u)
                xpad(9);
            run(200), key(48, 1), run(40), q[k] = run(400), key(48, 0), run(200);
        }
        CK(abs(f[0] - 700) < 3 && abs(f[1] + 1200) < 3 && q[4] < 0 && fabs(q[2] - q[3] - 7.1) < 0.7 && fabs(q[1] - q[2]) < 1.5,
           "O-4 FREQ 1 +7: %d ct, FREQ 2 -12: %d ct; both %.1f dB, OSC 1 %.1f, OSC 2 %.1f, HALF %.1f, none %.1f", (int)f[0], (int)f[1],
           q[0], q[1], q[2], q[3], q[4]);
    }
    for (bad = k = 0; k < 2u; k++) {                    /* O-6: a sound saved under the knob's travel (RANGE 32') */
        const uint32_t id = k ? OBX_FRQ2 : OBX_FRQ1;
        const int32_t o = k ? 0 : 60;
        load(0), t->p[id] = (int16_t)(o - 48);
        yx_kturn(t, k ? YX_KF2 : YX_KF1, 1), jr_glide_flush(t), bad += t->p[id] != o - 47;
        yx_kturn(t, k ? YX_KF2 : YX_KF1, -5), jr_glide_flush(t), bad += t->p[id] != o - 47;
        for (n = 0; n < 200u; n++)
            yx_kturn(t, k ? YX_KF2 : YX_KF1, 1), jr_glide_flush(t);
        bad += t->p[id] != o + YX_FMAX;
        for (n = 0; n < 200u; n++)
            yx_kturn(t, k ? YX_KF2 : YX_KF1, -1), jr_glide_flush(t);
        bad += t->p[id] != o + YX_FMIN;
    }
    CK(!bad, "O-6 FREQ 1 and 2 of a sound saved at -48: a step at a time, no jump (%u bad)", bad);
    for (n = bad = 0; n < 6000u; n++) {                 /* O-5 */
        if (n % 40u == 0u)
            load(rnd(NS)), key(36u + rnd(48u), 1);
        if (n % 40u == 30u)
            for (i = 30; i < 100u; i++)
                key(i, 0);
        if (n % 10u == 0u)
            page(rnd(4u));
        switch (rnd(3u)) {
        case 0: kturn(rnd(8u), (int32_t)rnd(41u) - 20); break;
        case 1: xpad(rnd(32u)), t = TSEL; break;
        default: jr_fader(rnd(4u), rnd(128u));
        }
        bad += !in_range(t);
        if (n % 3u == 0u)
            for (mix_block(ob, CTL), i = 0; i < 2u * CTL; i++)
                bad += ob[i] > 32767 || ob[i] < -32768;
        if (n % 100u == 99u)
            ydraw();
    }
    CK(!bad, "O-5 %u random moves: in range, the output bounded (%u bad)", n, bad);
    printf("yei obxpanel: %s\n", cfails ? "FAILED" : "all ok");
    return cfails != 0;
}
