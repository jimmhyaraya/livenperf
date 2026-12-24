/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-C80 shared (shared/engines/je_c80.c) as LIVEnPERF's BLADE (2.6):
 *   A  the same values in this host and in the J Edition's own source (0.6.5, 4d823bf6: eng_dual.c, C80_LAW 2) give the
 *      same samples: NCASE random sounds played with changes, a note again, the key-up, the touch, the ring modulator;
 *      SLOW 0. HASH[] is what the J Edition gives. To make it again, in its tree (yei/), COPY.c this file outside its own
 *      folder; it also plays the shared engine there as the J Edition would build it (JE_OLD_LAW 1) against eng_dual.c, the
 *      sounds of its three laws, the volume envelope and the accent too:
 *        cc -O1 -w -DC80_YEI -DJR_HOST=1 -Ibuild/gen -Ifirmware/src -Itests -I../shared/engines -o ref COPY.c -lm && ./ref
 *   B  every value at its ends and in the middle, over every factory sound: no overflow, the peak bounded, silence after
 *   C  a note again under a note, every value thrown from one end to the other: no click
 *   D  the old BLADE's factory sounds as USER sounds of 2.5: converted in range, audible
 *   E  a USER sound stored and loaded: the same values, P_X12.. too
 *   F  SLOW: layer II's level in time
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_blade_test.c -lm */
#include <stdint.h>
#ifdef C80_YEI
#define main hostsim_main
#include "hostsim.c"
#undef main
#define C80_W1 P_E0
#define C80_W2 P_E1
#define C80_DET P_E2
#define C80_BAL P_E3
#define C80_BRI P_E4
#define C80_RES P_E5
#define C80_HPF P_E6
#define C80_IL P_E7
#define C80_AL P_ED_FLT
#define C80_PW P_ED_FX
#define JE_OLD_LAW 1
#define C80_MEM(t) ENG_MEM((t) - trk)
#define C80_TOUCH(t) (t)->at
#define C80_VEL(t, v) ((t)->p[P_VOICE] == V_UNISON ? clamp((v)->vel * 100 / 36, 1, 127) : (int32_t)(v)->vel)
#define C80_MV(t, v, m) ((m)->cutoff - (((m)->envq15 * (t)->p[P_ED_FLT]) >> 7) - \
                         ((v)->vel > 100 ? ((m)->envq15 * (((v)->vel - 100) * 8) / 9) >> 7 : 0))
#include "je_common.h"
#include "je_c80.c"
static int shared, law = 2;
#define ENG_N ENGI_DUAL
#define ON(t, v) (shared ? c80_note_on : dual_note_on)(t, v)
#define RENDER(t, v, o, n, m) (shared ? c80_render : dual_render)(t, v, o, n, m)
#define BLOCK(t) (shared ? c80_block : dual_block)(t)
#define RING(t, o, s, n) (shared ? c80_ring : dual_ring)(t, o, s, n)
#define TOUCH(x) (trk[0].at = (x))
#define PART() ((uint8_t (*)[512])ENG_MEM(0))
#else
static int32_t c80_test_touch;
#define C80_TOUCH(t) c80_test_touch
#include "editor_host.c"
#define ENG_N ENGI_BLADE
#define ON c80_note_on
#define RENDER c80_render
#define BLOCK c80_block
#define RING c80_ring
#define TOUCH(x) (c80_test_touch = (x))
#define PART() c80_part(&trk[0])
#endif
#include <math.h>
#include <stdio.h>
#include <string.h>
#define T (&trk[0])
#define NCASE 48u
static uint32_t sd;
static int fails;
static uint32_t rn(uint32_t n) { sd = sd * 1664525u + 1013904223u; return (sd >> 8) % n; }
static const struct { uint8_t id; int8_t lo; uint8_t n; } V[] = {
    {C80_W1, 0, 7}, {C80_W2, 0, 7}, {C80_DET, -50, 101}, {C80_BAL, 0, 128}, {C80_BRI, 0, 128}, {C80_RES, 0, 128},
    {C80_HPF, 0, 128}, {C80_IL, -64, 128}, {C80_AL, -64, 128}, {C80_PW, -64, 128}, {C80_FA, 0, 128}, {C80_FD, 0, 128},
    {C80_FR, 0, 128}, {C80_HR, 0, 128}, {C80_SIN, 0, 128}, {C80_VB, 0, 128}, {C80_RM, 0, 128}, {C80_RS, 0, 128},
    {C80_RD, 0, 128}, {C80_RA, 0, 128}, {C80_RE, 0, 128}};
#define NV (sizeof V / sizeof V[0])
static void draw(uint32_t i) { T->p[V[i].id] = (int16_t)(V[i].lo + (int32_t)rn(V[i].n)); }
static uint32_t one(uint32_t c, int env)           /* env: with the volume envelope in m->cutoff (the J Edition's) */
{
    uint32_t h = 2166136261u, i, b, k;
    int32_t cut = 0, sh = 64 << 8;
    sd = 0x9E3779B9u * (c + 1u);
    memset(T->v, 0, sizeof T->v);
    T->engine = T->eng_req = ENG_N;
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    memset(PART(), 0, sizeof *PART());
#ifdef C80_YEI
    T->p[C80_LAW] = law;
#else
    T->p[C80_SLOW] = 0;
#endif
    for (i = 0; i < NV; i++)
        draw(i);
    if (c & 1u)
        T->p[C80_RM] = 0;
    if (c & 2u)
        T->p[C80_PW] = 0;
    T->p[P_VOICE] = c % 7u == 6u ? V_UNISON : V_POLY;
    TOUCH(c & 4u ? (int32_t)rn(128) : 0);
    for (b = 0; b < 600u; b++) {
        int32_t o[CTL] = {0};
        if (b % 150u == 0 && b < 450u) {                /* a note; the last on the first's voice, sounding */
            voice_t *v = &T->v[b / 150u % 2u];
            int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], was = v->active;
            uint32_t p0 = v->ph[0], p1 = v->ph[1];
            v->pitch16 = v->pitch_cur = (int32_t)(24u + rn(72)) * 16;
            v->vel = (uint8_t)(1u + rn(127));
            v->gate = v->active = 1;
            ON(T, v);
            if (was)
                v->s[0] = s0, v->s[1] = s1, v->s[4] = s4, v->s[5] = s5, v->ph[0] = p0, v->ph[1] = p1;
        }
        if (b == 500u)
            T->v[0].gate = 0, TOUCH(0);
        if (b > 60u && b % 40u == 0)
            draw(rn(NV));
        cut += (int32_t)rn(401) - 200, sh = clamp(sh + (int32_t)rn(401) - 200, 0, 127 << 8);
        T->lfo_val = (int16_t)((int32_t)rn(65535) - 32767);
        BLOCK(T);
        for (k = 0; k < NVOICE; k++) {
            voice_t *v = &T->v[k];
            vmod_t m;
            if (!v->active)
                continue;
            memset(&m, 0, sizeof m);
            m.pitch16 = v->pitch16;
            m.fine = (int32_t)(b & 7u) - 3;
            m.inc = pitch_inc((uint32_t)m.pitch16);
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
            m.amp0 = v->env_out, m.amp1 = v->env_out = v->env_out < 24000 ? v->env_out + 1500 : 24000;
            v->env = v->env_out << 9;
            m.cutoff = cut, m.shape = sh;
            if (env) {
                m.envq15 = v->env_out;
                m.cutoff += ((m.envq15 * T->p[P_ED_FLT]) >> 7) + (v->vel > 100 ? (m.envq15 * ((v->vel - 100) * 8) / 9) >> 7 : 0);
            }
            RENDER(T, v, o, CTL, &m);
        }
        RING(T, o, 0, CTL);
        for (i = 0; i < CTL; i++)
            h = (h ^ (uint32_t)o[i]) * 16777619u;
    }
    TOUCH(0);
    return h;
}
#ifdef C80_YEI
int main(void)
{
    uint32_t c;
    host_tracks_init();
    for (c = 0; c < NCASE; c++)
        printf("0x%08Xu,%s", one(c, 0), c % 8u == 7u ? "\n" : " ");
    for (law = 0; law < 3; law++) {
        uint32_t bad = 0, a;
        for (c = 0; c < 200u; c++)
            shared = 0, a = one(c, 1), shared = 1, bad += one(c, 1) != a;
        fprintf(stderr, "the shared engine in the J Edition, C80_LAW %d: %u of 200 sounds differ\n", law, bad);
        fails += bad != 0;
    }
    return fails;
}
#else
static const uint32_t HASH[NCASE] = {
    0xD5456690u, 0x7163FF33u, 0x9F91B999u, 0xEE177215u, 0xA986065Fu, 0xD6A77D87u, 0x7517A465u, 0xC277E40Du,
    0xDD9831DAu, 0x07ADEA3Du, 0x00578891u, 0xB2CF6E7Fu, 0xD1F620E7u, 0x7A0D5AC7u, 0x3B806AB5u, 0xE378AD23u,
    0xF0349E37u, 0x6E7801E6u, 0x250a7560u, 0x9AC7B63Du, 0x35C7D245u, 0x0069E41Du, 0x95F57C43u, 0xDA1254BDu,
    0xCA9C4A48u, 0xECBCF5B7u, 0x54B4AC34u, 0xEA18E5A6u, 0x7CF14F58u, 0x25603C25u, 0x635F9D8Fu, 0x231377ADu,
    0x73812BEBu, 0x4F1AB561u, 0x880BFF50u, 0x97BCBE0Bu, 0x86F01D43u, 0xA056E231u, 0xBF45E59Eu, 0x9B191A2Cu,
    0xA4FEA24Au, 0x4458692Fu, 0xA812AD5Fu, 0x50BF1390u, 0xE84D3351u, 0x3C3DD797u, 0xF632DCCFu, 0x71858CB5u,
};
static int verbose;
#define CHK(c, ...) (printf("shared_blade: " __VA_ARGS__), printf("  %s\n", (c) ? "ok" : (fails++, "FAIL")))
static void fresh(uint32_t pi)
{
    uint32_t i;
    memset(T->v, 0, sizeof T->v);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    T->lfo_val = 0, T->lfo_ph = 0;
    host_preset(T, ENGI_BLADE, pi);
    memset(eng_arena_of(T, ENGI_BLADE), 0, sizeof(c80_part_t));
    je_gl_reset(&lnp_glp[(uint32_t)(T - trk) % NTRK]);  /* (2.8) as a load: the sound's first note does not glide (voice.c) */
}
static double z1, z2;                                   /* the last two samples */
static int32_t pk;
static double run(uint32_t blocks, double *e)           /* the steepest bend (second difference); e: the energy added */
{
    double d = 0;
    uint32_t i;
    while (blocks--) {
        int32_t o[CTL];
        engine_block(T);
        track_render(T, o, CTL);
        for (i = 0; i < CTL; i++) {
            double x = o[i], q = fabs(x - 2 * z1 + z2);
            if (q > d)
                d = q;
            if (o[i] > pk || -o[i] > pk)
                pk = o[i] < 0 ? -o[i] : o[i];
            if (e)
                *e += x * x;
            z2 = z1, z1 = x;
        }
    }
    return d;
}
static const param_desc_t *dsc(uint32_t id) { return track_desc(T, id); }
static uint32_t ids(uint8_t *o)                         /* the engine's values, and the envelope's level */
{
    uint32_t i, n = 0;
    for (i = P_E0; i < P_NALL; i++)
        if (i < P_COUNT || BLADE_XD[i - P_X0].label)
            o[n++] = (uint8_t)i;
    o[n++] = P_ED_FLT;
    return n;
}
int main(int argc, char **argv)
{
    uint8_t id[40];
    uint32_t c, i, k, n = ids(id), bad = 0;
    (void)argv;
    verbose = argc > 1;
    host_tracks_init();
    T->engine = T->eng_req = ENGI_BLADE;
    for (c = 0; c < NCASE; c++)
        if (one(c, 0) != HASH[c])
            bad++, printf("  case %u: %08X, the J Edition %08X\n", c, one(c, 0), HASH[c]);
    CHK(!bad, "A the J Edition's samples: %u of %u sounds", NCASE - bad, NCASE);

    {   /* B: chords of eight, each value at 3 places; and 200 sounds drawn at random */
        int32_t top = 0;
        uint32_t loud = 0;
        for (c = 0; c < ENG_BLADE.npresets * n * 3u + 200u; c++) {
            fresh(c % ENG_BLADE.npresets);
            pk = 0;
            if (c < ENG_BLADE.npresets * n * 3u) {
                const param_desc_t *d = dsc(id[c / ENG_BLADE.npresets % n]);
                k = c / ENG_BLADE.npresets / n;
                T->p[id[c / ENG_BLADE.npresets % n]] = (int16_t)(!k ? d->min : k == 1 ? d->max : (d->min + d->max) / 2);
            } else {
                for (i = 0; i < n; i++)
                    T->p[id[i]] = (int16_t)(dsc(id[i])->min + (int32_t)rn((uint32_t)(dsc(id[i])->max - dsc(id[i])->min) + 1u));
                T->p[P_ATK] = 0;
            }
            T->p[P_VOICE] = V_POLY, T->p[P_REL] = 10;
            for (i = 0; i < 8u; i++)
                trk_note_on(T, 36u + 5u * i, 127);
            run(120, 0);
            for (i = 0; i < 8u; i++)
                trk_note_off(T, 36u + 5u * i);
            run(200, 0);
            top = pk > top ? pk : top;
            loud += pk > 8 * 65536;
            for (i = 0; i < NVOICE; i++)
                loud += T->v[i].active;
        }
        CHK(!loud, "B %u chords of eight: peak %d (a voice's 65536 x 8), all quiet after", c, top);
    }
    {   /* C: a note again, a value thrown: the bend against the sound's own, before and after */
        double w = 0, r, d0, d1, d2, wfa = 0;
        uint32_t wi = 0, wk = 0;
        for (k = 0; k < ENG_BLADE.npresets; k++) {
            fresh(k);
            T->p[P_ATK] = 0;
            z1 = z2 = 0;
            trk_note_on(T, 48, 100);
            d0 = run(700, 0);                           /* (its own attack too) */
            trk_note_on(T, 48, 100);
            d1 = run(40, 0), d2 = run(300, 0);
            r = d1 / (fmax(d0, d2) + 20);
            if (verbose)
                printf("  again %-10s %.2f\n", BLADE_PRESETS[k].name, r);
            if (r > w)
                w = r, wk = k;
        }
        CHK(w < 1.6, "C a note again on a sounding voice: %.2f of the sound's own bend at most (%s)", w, BLADE_PRESETS[wk].name);
        for (w = 0, k = 0; k < ENG_BLADE.npresets * n * 2u; k++) {
            const param_desc_t *d = dsc(id[k / 2u % n]);
            uint32_t q = id[k / 2u % n], up = k & 1u, j;
            double b[3], dip = 0;
            for (j = 0; j < 3u; j++) {                  /* the value at one end, at the other, thrown at block 500 */
                fresh(k / 2u / n);
                T->p[P_ATK] = 0, T->p[P_SUS] = 127;
                T->p[q] = (int16_t)(up != (j == 1u) ? d->min : d->max);
                z1 = z2 = 0;
                trk_note_on(T, 48, 100);
                r = run(500, 0);
                pk = 0;
                if (j == 2u)
                    T->p[q] = (int16_t)(up ? d->max : d->min);
                b[j] = run(500, 0);
                dip = j < 2u ? fmax(dip, pk) : dip;
                if (q == P_X8 && j < 2u)                /* (F-ATK to 1 ms within it: as steep as a note's own) */
                    b[j] = fmax(b[j], r);
            }
            d0 = b[0], d1 = b[2], d2 = b[1];
            /* (a wave: voice.c's PE_DIP, 1/2 the level a block, out and then in: a bend of 2 x peak / (2 x CTL) in its middle,
             * all there is to see in a dark sound) */
            r = d1 / (fmax(d0, d2) + 40 + (dsc(q)->names ? dip / CTL : 0));
            if (q == P_X8 && !up) {                     /* (F-ATK 1 s -> 1 ms while it still climbs: the rest of the sweep in a
                                                         * block, as the J Edition does; DARK SWEEP, RES 80: 3.1. Its own bound) */
                if (r > wfa)
                    wfa = r;
                continue;
            }
            if (verbose && r > 1.3)
                printf("  %-10s %-5s %s %.2f (%.0f %.0f %.0f)\n", BLADE_PRESETS[k / 2u / n].name, d->label, up ? "up" : "down", r, d0, d1, d2);
            if (r > w)
                w = r, wk = k / 2u / n, wi = q;
        }
        CHK(w < 2.5, "C every value end to end under a note: %.2f at most (%s, %s)", w, BLADE_PRESETS[wk].name, dsc(wi)->label);
        CHK(wfa < 3.5, "C the filters' attack to 1 ms while it climbs: %.2f at most", wfa);
    }
    {   /* D: 2.5's BLADE, its factory sounds as a USER sound stored then */
        static const struct { const char *n; int8_t e[8]; uint8_t env[4]; int8_t f; } O[9] = {
            {"FILM BRASS", {64, 0, 20, 40, 40, 60, 56, 20}, {8, 90, 110, 50}, 40},
            {"BLADE PAD", {70, 10, 60, 50, 90, 30, 60, 10}, {50, 100, 120, 100}, 10},
            {"SWELL BRSS", {80, 0, 0, 30, 70, 70, 50, 30}, {20, 100, 120, 60}, 30},
            {"DARK STRNG", {60, 0, 0, 60, 60, 20, 48, 0}, {40, 100, 120, 90}, 0},
            {"SYNC HORNS", {50, 20, 40, 20, 20, 80, 60, 40}, {4, 90, 100, 40}, 40},
            {"HOLLOW PAD", {64, 127, 100, 40, 80, 20, 64, 10}, {40, 100, 120, 90}, 0},
            {"SOLO BRASS", {50, 0, 30, 20, 30, 90, 54, 30}, {6, 90, 110, 40}, 50},
            {"EPIC CHORD", {64, 0, 0, 50, 50, 50, 70, 10}, {10, 90, 110, 70}, 20},
            {"INIT", {64, 0, 0, 30, 0, 40, 90, 0}, {0, 64, 127, 16}, 0}};
        uint32_t range = 0, quiet = 0, wave = 0;
        for (k = 0; k < 9u; k++) {
            int16_t v[P_NALL], w[P_NALL];
            up_crec_t r;
            double e = 0;
            up_defs(ENGI_BLADE, v);
            for (i = 0; i < 8u; i++)
                v[P_E0 + i] = O[k].e[i];
            for (i = 0; i < 4u; i++)
                v[P_ATK + i] = O[k].env[i];
            v[P_ED_FLT] = O[k].f;
            up_pack(&r, ENGI_BLADE, O[k].n, v, 1);
            r.kind = 1;                                 /* (no 2.6 mark, the common values in their places) */
            for (i = 0; i < 12u; i++)
                r.p[UP_XAT[i]] = (int8_t)v[UP_XAT[i]], r.p[BLADE_XAT[i]] = (int8_t)v[BLADE_XAT[i]];
            fresh(8);
            up_cvalues(&r, w);
            memcpy(v, w, sizeof v);
            up_clampv(ENGI_BLADE, v);
            range += memcmp(v, w, sizeof v) != 0;
            wave += w[P_E1] != (O[k].e[1] < 43 ? 0 : O[k].e[1] < 85 ? 2 : 1) || w[P_E3] != (int)(O[k].e[3] * .317 + .5) ||
                    w[P_E0] != O[k].e[0] || w[P_E4] != O[k].e[4] || w[P_E5] != O[k].e[5] || w[P_E6] != O[k].e[6] + O[k].f * O[k].env[2] / 127 || w[P_E6] + w[P_ED_FLT] != O[k].e[6] + O[k].f || w[P_E6] + w[P_X10] != O[k].e[6] || w[P_E7] != O[k].e[7];
            for (i = 0; i < P_NALL; i++)
                T->p[i] = w[i];
            for (i = 0; i < 3u; i++)
                trk_note_on(T, 48u + 7u * i, 100);
            run(1400, 0), run(1400, &e);
            e = sqrt(e / (1400 * CTL));
            quiet += e < 1000;
            if (verbose)
                printf("  2.5's %-10s rms %.0f DTUN %d F-ATK %d F-DEC %d F-REL %d\n", O[k].n, e, w[P_E3], w[P_X8], w[P_X9], w[P_X11]);
        }
        CHK(!range && !quiet && !wave, "D 2.5's nine sounds converted: %u out of range, %u quiet, %u not as agreed", range, quiet, wave);
    }
    for (bad = 0, c = 0; c < 200u; c++) {   /* E */
        int16_t v[P_NALL], w[P_NALL];
        up_crec_t r;
        up_defs(ENGI_BLADE, v);
        for (i = 0; i < n; i++)
            v[id[i]] = (int16_t)(dsc(id[i])->min + (int32_t)rn((uint32_t)(dsc(id[i])->max - dsc(id[i])->min) + 1u));
        up_pack(&r, ENGI_BLADE, "X", v, 1);
        up_cvalues(&r, w);
        bad += memcmp(v, w, sizeof v) != 0;
    }
    CHK(!bad, "E a USER sound stored and loaded: %u of 200 differ", bad);
    {   /* F: layer II alone, SLOW 60: 0.69 s */
        double e[4] = {0};
        fresh(8);
        T->p[P_E0] = 127, T->p[P_E4] = 60;
        trk_note_on(T, 48, 100);
        run(20, &e[0]), e[0] /= 20;
        run(455, 0), run(40, &e[1]), e[1] /= 40;        /* (half way) */
        run(600, 0), run(200, &e[2]), e[2] /= 200;
        trk_note_on(T, 48, 100);
        run(16, 0), run(20, &e[3]), e[3] /= 20;         /* (a note again: down, then up) */
        for (i = 0; i < 4u; i++)
            if (i != 2u)
                e[i] = 10 * log10(e[i] / e[2] + 1e-9);
        CHK(e[0] < -25 && e[1] > -8 && e[1] < -4 && e[3] < -20, "F SLOW 60, layer II: start %.1f dB, half way %.1f, played again %.1f", e[0], e[1], e[3]);
    }
    printf("shared_blade: %d failures\n", fails);
    return fails != 0;
}
#endif
