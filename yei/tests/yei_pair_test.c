/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition (JJ, 26-Dec): J-8's KEY MODE, DUAL and SPLIT (yei_panels_j8pair.c, eng_ju8.c, voice.c, seq.c).
 *   K-1  Dual: every key on both layers, four voices each; Spl: below the split point LOWER, from it UPPER; Whl: eight
 *   K-2  the split point moved with keys down, the modes changed with keys down: every key ends
 *   K-3  PANEL: the knobs, the asterisk and a sound change are the layer's; UPPER notes LOWER's number
 *   K-4  the pair kept with UPPER's sound (WRITE), back with it; LOWER's place emptied: LOWER EMPTY, WHOLE; a pair by hand
 *        stays over other sounds, one that came with a sound goes with it; another synth ends it
 *   K-5  the arpeggio: LOWER alone in a SPLIT, UPPER's keys as played; both in DUAL; POLY 2 as it goes on
 *   K-6  BALANCE: a layer alone at either end, both whole in the middle; WHOLE: nothing
 *   K-7  PORTAMENTO: On both, Upp the UPPER of a SPLIT alone; never both lit
 *   K-8  Spl held: the next key is the split point and does not sound, MIDI IN's too
 *   K-9  the wheels, MIDI IN and the pedal reach both; a fuzz of all of it: at the end nothing sounds
 *   K-0  -DYEI_PAIR=0, 1 or 2, a synth left out: nothing puts it in two sounds, a sound kept as a pair plays alone, eight voices
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_pair_test tests/yei_pair_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei pair: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static uint32_t rnd_ = 11;
static uint32_t rnd(uint32_t n) { rnd_ = rnd_ * 1664525u + 1013904223u; return (rnd_ >> 8) % n; }
static void run(uint32_t n) { pair_poll(0), yblocks(n), pair_poll(0); }
static void key(uint32_t k, int dn) { fm1_in.notes = dn ? fm1_in.notes | 1u << k : fm1_in.notes & ~(1u << k); run(3); }
static uint32_t pg(uint32_t t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[t].v[i].active && trk[t].v[i].gate;
    return n;
}
static int has(uint32_t t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[t].v[i].active && trk[t].v[i].gate && trk[t].v[i].note == note)
            return 1;
    return 0;
}
static void up_all(void) { uint32_t k; for (k = 0; k < 27u; k++) key(k, 0); }
static int X;                       /* 1: J-OBX's SPLIT and DOUBLE, by its own pads (no WHOLE: the one lit, pressed again) */
#define J8(n) ((X ? YEI_GX : YEI_GJ) * YEI_GSIZE + (n))
#define CUT (X ? OBX_CUT : J8_CUT)
static void ppress(int p)
{
    if (!X)
        yj8_press(p);
    else if (p != YJ8_WHL)
        yx_press(p == YJ8_DUAL ? YX_DBL : p == YJ8_SPL ? YX_SPL : p == YJ8_PLOW ? YX_LOW : YX_UPP);
    else if (pair_mode())
        yx_press(pair_mode() == 2u ? YX_SPL : YX_DBL);
}
static int plit(int p)
{
    return !X ? yj8_lit(p) : p == YJ8_WHL ? !pair_mode() : yx_lit(p == YJ8_DUAL ? YX_DBL : p == YJ8_SPL ? YX_SPL : p == YJ8_PLOW ? YX_LOW : YX_UPP);
}
#define U(n) (YEI_GU * YEI_GSIZE + (n))
static void whole(uint32_t n) { up_all(), ppress(YJ8_WHL), run(3), yload(J8(n)), run(60); trk[0].p[P_AMODE] = 0; run(3); }
static double loud(uint32_t t)      /* the mix with the other layer's keys not down */
{
    static int32_t o[2 * CTL];
    double e = 0;
    uint32_t i, k;
    (void)t;
    for (k = 0; k < 3000u; k++) {              /* (4 s: the oscillators beat) */
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            e += (double)mix_l[i % CTL] * mix_l[i % CTL];
    }
    return e;
}

int main(void)
{
    uint32_t i, bad, k, a, b;
    double x, y, z;
    ysetup();
    ydir = ".";
    fm1_in.notes = 0;
    kb_boot_hold = 0;
    if (!(YEI_PAIR >> X & 1)) {                         /* K-0 */
        whole(8), TSEL->p[P_VOICE] = V_POLY;
        for (bad = i = 0; i < 6u; i++) {
            if (i < 3u)
                trk[0].p[J8_KEYM] = (int16_t)(i + (i == 0u ? 4u : 0u)), trk[0].p[J8_LOWL] = 1, trk[0].p[J8_LOWH] = 0, pair_after(), run(3);
            else
                ppress(i == 3u ? YJ8_DUAL : i == 4u ? YJ8_SPL : YJ8_PLOW), run(3);
            for (k = 0; k < 8u; k++) key(2u * k, 1);
            bad += pair_mode() || ju8_pair || pg(0) != 8u || pg(1) || TSEL != &trk[0] || plit(YJ8_DUAL) || plit(YJ8_SPL) || plit(YJ8_PLOW) || plit(YJ8_PUPP);
            up_all(), bad += pg(0) != 0;
        }
        CK(!bad, "%s K-0 left out of two sounds (%u bad)", X ? "J-OBX" : "J-8", bad);
        goto next;
    }
    whole(8);                                           /* K-1 */
    TSEL->p[P_VOICE] = V_POLY;
    for (k = 0; k < 8u; k++) key(2u * k, 1);
    bad = pg(0) != 8u || pg(1);
    up_all();
    ppress(YJ8_DUAL), run(4);
    trk[1].p[P_VOICE] = V_POLY;
    bad += pair_mode() != 1u || ju8_pair != 1u || !plit(YJ8_DUAL) || !plit(YJ8_PUPP) || plit(YJ8_WHL);
    for (k = 0; k < 4u; k++) key(2u * k, 1), bad += !has(0, 53u + 2u * k) || !has(1, 53u + 2u * k);
    bad += pg(0) != 4u || pg(1) != 4u;
    for (k = 4; k < 8u; k++) key(2u * k, 1), bad += pg(0) > 4u || pg(1) > 4u;
    up_all(), bad += pg(0) || pg(1);
    CK(!bad, "%s K-1 DUAL: both layers, four and four (%u bad)", X ? "J-OBX" : "J-8", bad);
    ppress(YJ8_SPL), run(4), bad = ju8_pair != 2u;
    key(6, 1), bad += pg(0) || !has(1, 59), key(7, 1), bad += !has(0, 60) || has(1, 60);
    key(6, 0), bad += pg(1) || pg(0) != 1u, key(7, 0), bad += pg(0) != 0;
    CK(!bad, "%s K-1 SPLIT at C4 (%u bad)", X ? "J-OBX" : "J-8", bad);
    key(10, 1), pair_put(J8_SPLT, 70), key(10, 0), bad = pg(0) || pg(1);    /* K-2 */
    key(10, 1), bad += !pg(1), pair_put(J8_SPLT, 60), key(10, 0), bad += pg(0) || pg(1);
    for (i = 0; i < 9u; i++) {
        ppress(YJ8_DUAL + (int)(i % 3u)), run(3), key(3, 1), key(12, 1);
        ppress(YJ8_DUAL + (int)((i + 1u + i / 3u) % 3u)), run(3), key(3, 0), key(12, 0);
        bad += pg(0) || pg(1);
        if (bad) { printf("  change %u: %u %u\n", i, pg(0), pg(1)); break; }
    }
    CK(!bad, "%s K-2 changes with keys down (%u bad)", X ? "J-OBX" : "J-8", bad);
    whole(8), ppress(YJ8_DUAL), run(3);              /* K-3 */
    jr_dirty = 0;
    ppress(YJ8_PLOW), run(3);
    bad = TSEL != &trk[1] || !plit(YJ8_PLOW) || plit(YJ8_PUPP) || jr_dirty;
    a = trk[0].p[CUT], yei_put(TSEL, CUT, 33), bad += trk[0].p[CUT] != (int)a || trk[1].p[CUT] != 33 || !jr_dirty;
    ppress(YJ8_PUPP), run(3), bad += jr_dirty != 0, ppress(YJ8_PLOW), bad += !jr_dirty;
    jr_load(J8(5)), run(60);
    bad += jr_cur(&trk[1]) != J8(5) || jr_cur(&trk[0]) != J8(8) || jr_dirty || ((uint32_t)trk[0].p[J8_LOWL] | (uint32_t)trk[0].p[J8_LOWH] << 7) != J8(5);
    key(9, 1), bad += pg(0) != 1u || pg(1) != 1u, key(9, 0);
    ppress(YJ8_PUPP), bad += !jr_dirty;              /* (the pair is an edit of UPPER's) */
    CK(!bad, "%s K-3 PANEL: knobs, asterisk, sound change (%u bad)", X ? "J-OBX" : "J-8", bad);
    key(9, 1), ppress(YJ8_PLOW), jr_load(J8(6)), run(60);
    bad = pg(0) != 1u || pg(1) != 1u, key(9, 0), bad += pg(0) || pg(1), ppress(YJ8_PUPP);
    key(9, 1), jr_load(J8(7)), run(60), bad += pg(0) != 1u || pg(1) != 1u, key(9, 0), bad += pg(0) || pg(1);
    CK(!bad, "%s K-3 a sound change with a key down, either layer (%u bad)", X ? "J-OBX" : "J-8", bad);
    bad = !pair_mode() || !jr_dirty;                    /* K-4 */
    ppress(YJ8_SPL), pair_put(J8_SPLT, 65), pair_put(J8_BAL, 40), run(3);
    jr_store(3, 0), run(10), bad += jr_dirty != 0;
    yload(J8(2)), run(60), bad += pair_mode() != 2u;    /* (by hand: it stays) */
    yload(U(3)), run(60);
    bad += pair_mode() != 2u || jr_cur(&trk[1]) != J8(6) || trk[0].p[J8_SPLT] != 65 || trk[0].p[J8_BAL] != 40 || jr_dirty;
    if (bad) printf("  mode %u low %u split %d bal %d dirty %u\n", pair_mode(), jr_cur(&trk[1]), trk[0].p[J8_SPLT], trk[0].p[J8_BAL], jr_dirty);
    yload(J8(2)), run(60), bad += pair_mode() != 0u || ju8_pair || trk[0].p[J8_KEYM] != 127;   /* (the sound's: gone with it) */
    yload(U(3)), run(60), yload(YEI_GP * YEI_GSIZE), run(60), bad += pair_mode() || ju8_pair || TSEL != &trk[0];
    yload(U(3)), run(60), ppress(YJ8_PLOW), jr_load(YEI_GP * YEI_GSIZE + 1u), run(60);
    bad += pair_mode() || TSEL != &trk[0] || eng_idx(trk[0].eng_req) != ENGI_POLYMOD;
    CK(!bad, "%s K-4 kept with UPPER's sound; another synth ends it (%u bad)", X ? "J-OBX" : "J-8", bad);
    yload(J8(4)), run(60), jr_store(5, 0), run(5);      /* (a user's LOWER, then its place emptied) */
    yload(J8(1)), run(60), ppress(YJ8_DUAL), ppress(YJ8_PLOW), jr_load(U(5)), run(60), ppress(YJ8_PUPP);
    jr_store(6, 0), run(5), yload(J8(2)), ppress(YJ8_WHL), run(60);
    yload(U(6)), run(60), bad = pair_mode() != 1u || jr_cur(&trk[1]) != U(5);
    (void)up_put(5, 0), yload(U(6)), run(60), bad += pair_mode() != 0u;
    CK(!bad, "%s K-4 a user's sound as LOWER; its place emptied (%u bad)", X ? "J-OBX" : "J-8", bad);
    whole(8), ppress(YJ8_SPL), run(3);               /* K-5 */
    trk[0].p[P_AOCT] = 3, trk[0].p[P_AMODE] = 1, run(3);
    bad = !(trk[1].p[J8_SW] & 4) || trk[1].p[P_VOICE] != V_POLY;
    key(3, 1), key(10, 1);
    for (i = a = b = 0; i < 3000u; i++) {
        yblocks(1);
        a |= has(1, 56) | has(1, 68) << 1 | has(1, 80) << 2;
        b |= pg(0) != 1u || !has(0, 63);
    }
    bad += a != 7u || b;
    key(10, 0), bad += pg(0) != 0, key(3, 0), yblocks(600), bad += pg(1) != 0;
    CK(!bad, "%s K-5 the arpeggio in a SPLIT: LOWER, three octaves; UPPER's key held (%u bad: %u %u)", X ? "J-OBX" : "J-8", bad, a, b);
    ppress(YJ8_DUAL), run(3), key(3, 1);
    for (i = a = b = 0; i < 2000u; i++)
        yblocks(1), a |= has(1, 68), b |= has(0, 68);
    key(3, 0), yblocks(600), bad = !a || !b || pg(0) || pg(1);
    key(3, 1), key(12, 1), yblocks(40), ppress(YJ8_SPL), run(40), trk[0].p[P_AMODE] = 0, run(4);
    bad += !has(1, 56) || !has(0, 65) || pg(0) != 1u || pg(1) != 1u, up_all(), yblocks(10), bad += pg(0) || pg(1);
    CK(!bad, "%s K-5 in DUAL both; into SPLIT and off with keys down (%u bad: %u %u)", X ? "J-OBX" : "J-8", bad, pg(0), pg(1));
    whole(8), ppress(YJ8_SPL), run(3);               /* K-6 */
    trk[0].p[P_REV] = trk[0].p[P_DLY] = 0, run(100);
    pair_put(J8_BAL, 0), key(12, 1), yblocks(400), x = loud(0), key(12, 0), run(2500);
    key(3, 1), yblocks(400), y = loud(1);          /* (J-OBX: its slow LFO is free, 5 dB by itself) */
    key(3, 0), run(2500), pair_put(J8_BAL, 64), key(3, 1), yblocks(400), z = loud(1), key(3, 0), run(2500);
    bad = x > y / 1e6 || y < z * (X ? .25 : .5) || y > z * (X ? 4 : 2) || z <= 0;
    pair_put(J8_BAL, 127), key(3, 1), yblocks(400), bad += loud(1) > z / 1e6, key(3, 0), run(3);
    CK(!bad, "%s K-6 BALANCE (%u bad; %.3g %.3g %.3g)", X ? "J-OBX" : "J-8", bad, x, y, z);
    if (!X) {
        whole(8);                                           /* K-7 */
        for (k = bad = 0; k < 3u; k++) {
            yj8_press(YJ8_WHL), run(3);
            if (k) yj8_press(YJ8_DUAL + (int)k - 1), run(3);
            if (yj8_lit(YJ8_PUP)) yj8_press(YJ8_PUP);
            if (!yj8_lit(YJ8_PON)) yj8_press(YJ8_PON);
            run(2), bad += !ju8_porta(&trk[0]) || (k && !ju8_porta(&trk[1])) || yj8_lit(YJ8_PUP);
            yj8_press(YJ8_PUP), run(2), bad += yj8_lit(YJ8_PON) || !yj8_lit(YJ8_PUP) || ju8_porta(&trk[0]) != (k == 2u) || ju8_porta(&trk[1]) && k;
            yj8_press(YJ8_PUP), run(2), bad += yj8_lit(YJ8_PON) || yj8_lit(YJ8_PUP) || ju8_porta(&trk[0]) || (k && ju8_porta(&trk[1]));
        }
        CK(!bad, "%s K-7 PORTAMENTO (%u bad)", X ? "J-OBX" : "J-8", bad);
    }
    whole(8), ppress(YJ8_SPL), pair_poll(1), yblocks(2);       /* K-8 */
    fm1_in.notes = 1u << 14, yblocks(3), bad = pg(0) || pg(1), pair_poll(1), fm1_in.notes = 0, yblocks(3);
    bad += trk[0].p[J8_SPLT] != 67, midi_note_event(0, 48, 90), midi_note_event(0, 48, 0), pair_poll(0), bad += trk[0].p[J8_SPLT] != 48 || pg(0) || pg(1);
    yblocks(3), key(0, 1), bad += pg(0) != 1u || pg(1), key(0, 0);
    CK(!bad, "%s K-8 Spl and a key: the split point (%u bad; %d)", X ? "J-OBX" : "J-8", bad, trk[0].p[J8_SPLT]);
    ppress(YJ8_DUAL), run(3), midi_note_event(0, 50, 90), yblocks(3), bad = !has(0, 50) || !has(1, 50); /* K-9 */
    midi_event(0xB0, 0, 1, 77), yblocks(3), bad += trk[0].mw != 77 || trk[1].mw != 77;
    ped_set(1), midi_note_event(0, 50, 0), yblocks(3), bad += !has(0, 50) || !has(1, 50), ped_set(0), yblocks(3), bad += pg(0) || pg(1);
    CK(!bad, "%s K-9 MIDI IN, the wheel, the pedal (%u bad)", X ? "J-OBX" : "J-8", bad);
    for (i = 0; i < 9000u; i++) {
        k = rnd(27u);
        switch (rnd(24u)) {
        case 0: ped_set(!ped_dn); break;
        case 1: if (!rnd(6u)) jr_load(rnd(5u) ? rnd(4u) ? J8(rnd(20u)) : U(3u + 3u * rnd(2u)) : YEI_GP * YEI_GSIZE + rnd(9u)); break;
        case 2: case 3: midi_note_event(0, 48u + rnd(24u), rnd(2u) * 90u); break;
        case 4: if (pair_is(eng_idx(TSEL->eng_req)) && !rnd(3u)) { if (X) yx_press((int)rnd(32u)); else yj8_press(YJ8_SOLO + (int)rnd(16u)); }; break;
        case 5: if (!rnd(5u)) TSEL->p[P_AMODE] = rnd(2u) * (1u + rnd(4u)); break;
        case 6: if (!rnd(5u)) TSEL->p[P_AHOLD] = rnd(2u); break;
        case 7: if (pair_is(eng_idx(TSEL->eng_req))) pair_put(J8_SPLT, 50 + (int)rnd(25u)); break;
        default: key(k, !(fm1_in.notes >> k & 1u));
        }
        run(1 + (rnd(20u) ? 0 : rnd(60u)));
        for (a = 0; a < 2u && ju8_pair; a++)
            if (pg(a) > 4u) { bad++; if (bad < 4u) printf("  %u: layer %u has %u\n", i, a, pg(a)); }
    }
    TSEL->p[P_AHOLD] = 0, run(3);
    up_all();
    for (k = 0; k < 128u; k++)
        midi_note_event(0, k, 0);
    ped_set(0), run(10), TSEL->p[P_AMODE] = 0, run(600);
    CK(!pg(0) && !pg(1) && !bad, "%s K-9 %u random moves: nothing left (%u %u voices, %u bad)", X ? "J-OBX" : "J-8", i, pg(0), pg(1), bad);
next:
    if (!X++) {
        whole(8);
        return main();
    }
    printf("yei pair: %s (%d FAIL)\n", cfails ? "FAILED" : "all ok", cfails);
    return cfails != 0;
}
