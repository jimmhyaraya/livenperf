/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: J-8 (shared/engines/je_j8.c, firmware/src/eng_ju8.c) on the host:
 *   1. the same values render the same samples here and in the J Edition: REF[] below, made by this file built against its
 *      sources (JU8_GEN). Every case was the same samples (a hash) as ported, then the shared engine was made lighter: cases 2, 4
 *      and 6 still are; the others by their level curve (the HPF at 0, 6 Hz, is not run when nothing brings DC; the cross
 *      modulation's product rounds elsewhere; voice.c's own pitch modulation is taken off to a fraction of a cent);
 *   2. every factory sound and random values over their whole range: the level bounded, no DC, nothing stuck;
 *   3. no click: a knob moved, a switch, a note played again on a sounding voice;
 *   4. a USER sound stored and loaded: the same values; every factory sound in its range;
 *   5. ENV DEST's FLT is EDIT 1's ENV (engine_t.fltv); SYNC's LOW: TUN2 in Hz.
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_ju8_test.c -lm
 * With -DJE_OLD_LAW=1 (what the J Edition builds) cases 0..8 are the same samples; 9 and 10 with its own pitch macros.
 * REF[] again (Y: the J Edition's tree, before it took the shared engine):
 *   gcc -O2 -w -DJU8_GEN='"Y/tests/hostsim.c"' -IY/build/gen -IY/firmware/src -IY/tests -o gen tests/shared_ju8_test.c -lm; ./gen */
#ifdef JU8_GEN
#define main hostsim_main
#include JU8_GEN
#undef main
#else
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("shared_ju8: FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#endif
#define E ENGI_JU8
typedef struct {
    int8_t cut, res, env, mix, w1, w2, tun2, fine, xmod, sync, pw, hpf, pwm, slope, trk, fsel, e1[4], adsr[4], dest, vlfo, venv, voice,
        detune, lrate, lwave, glide, note;
} jcase_t;
static const jcase_t C[] = {
    {67, 10, 15, 64, 1, 1, 0, 4, 0, 0, 0, 0, 1, 1, 64, 1, {69, 95, 45, 90}, {60, 60, 127, 87}, 0, 0, 0, V_POLY, 40, 80, 0, 0, 60},
    {52, 95, 85, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 64, 1, {0, 62, 0, 60}, {0, 65, 75, 35}, 0, 0, 0, V_LEGATO, 40, 75, 0, 40, 36},
    {85, 0, 0, 64, 2, 1, 0, 3, 0, 0, 50, 25, 0, 1, 64, 0, {0, 60, 64, 60}, {44, 60, 127, 85}, 0, 0, 0, V_POLY, 40, 65, 1, 0, 55},
    {77, 0, 40, 35, 1, 0, 12, 0, 30, 0, 0, 0, 1, 1, 64, 1, {0, 65, 0, 60}, {0, 80, 90, 42}, 0, 0, 0, V_MONO, 40, 75, 0, 0, 40},
    {90, 40, 30, 100, 1, 1, 12, 7, 0, 1, 0, 10, 1, 1, 64, 3, {10, 65, 20, 60}, {0, 60, 127, 55}, 0, 0, 0, V_POLY, 40, 75, 0, 0, 60},
    {90, 0, 0, 0, 1, 0, -12, 0, 27, 2, 0, 0, 1, 1, 64, 0, {0, 60, 64, 60}, {0, 60, 127, 65}, 0, 0, 0, V_POLY, 40, 75, 0, 0, 60},
    {72, 60, 85, 64, 2, 2, 0, 3, 0, 0, 60, 45, 2, 1, 100, 1, {0, 57, 0, 60}, {0, 75, 0, 75}, 0, 0, 0, V_POLY, 40, 75, 0, 0, 72},
    {25, 127, 100, 60, 3, 3, 0, 0, 0, 0, 0, 0, 1, 1, 0, 2, {60, 70, 127, 85}, {40, 60, 127, 60}, 0, 0, 0, V_POLY, 40, 75, 0, 0, 48},
    {90, 10, 20, 64, 1, 1, 0, 5, 0, 0, 0, 0, 1, 1, 64, 0, {0, 60, 64, 60}, {0, 60, 127, 55}, 0, 0, 0, V_UNISON, 16, 75, 0, 0, 60},
    {107, 0, 0, 127, 1, 1, 12, 0, 0, 1, 0, 0, 1, 1, 64, 0, {0, 67, 0, 60}, {0, 60, 127, 55}, 2, 0, 54, V_LEGATO, 40, 75, 0, 0, 60},
    {87, 5, 0, 30, 1, 1, 7, 4, 0, 0, 0, 35, 1, 1, 64, 0, {0, 60, 64, 60}, {20, 60, 127, 85}, 1, 40, 0, V_POLY, 40, 85, 0, 0, 60},
};
#define NC (sizeof C / sizeof C[0])
#define NSPAN 16u
#define RUN_BLOCKS (2u * FS / CTL)
/* two seconds of the engine by itself: its hooks (block, note_on, amp, render) called as voice.c calls them, with the
 * envelope, the glide, the LFO and the voices made here (the hosts' own differ: velocity curves, the release's end). Three
 * notes (UNISON: three voices of one), the first played again while it sounds, all let go */
static uint32_t run_case(const jcase_t *c, uint32_t *span)
{
    track_t *t = &trk[0];
    int16_t *p = t->p;
    uint32_t b, i, k, h = 2166136261u, uni = c->voice == V_UNISON, ph = 0;
    int32_t o[CTL];
    uint64_t s = 0;
    memset(t->v, 0, sizeof t->v);
    memset(p, 0, sizeof t->p);
    t->engine = t->eng_req = E;
#ifdef JU8_GEN
    eng_mem_claim(t);
    p[J8_VLFO] = c->vlfo, p[J8_VENV] = c->venv, p[J8_FLFO] = 0, p[J8_FSEL] = c->fsel, p[J8_DEST] = c->dest;
    t->mw = 0;
#else
    p[P_LD_PIT] = c->vlfo / 2, p[P_ED_PIT] = c->venv / 2, p[J8_ESRC] = c->fsel == 2 ? 3 : c->fsel == 3 ? 2 : c->fsel;
    p[P_LD_SHP] = c->dest;
#endif
    memset(JU8_PART(t), 0, sizeof(ju8_part_t));
    p[J8_CUT] = c->cut, p[J8_RES] = c->res, p[J8_FENV] = c->env, p[J8_MIX] = c->mix, p[J8_WAV1] = c->w1, p[J8_WAV2] = c->w2;
    p[J8_TUN2] = c->tun2, p[J8_FINE] = c->fine, p[J8_XMOD] = c->xmod, p[J8_V2MD] = c->sync, p[J8_PW] = c->pw, p[J8_HPF] = c->hpf;
    p[J8_PWMD] = c->pwm, p[J8_SLOPE] = c->slope, p[J8_FKEY] = c->trk;
    p[J8_E1A] = c->e1[0], p[J8_E1D] = c->e1[1], p[J8_E1S] = c->e1[2], p[J8_E1R] = c->e1[3];
    p[P_VOICE] = c->voice, p[P_GLIDE] = c->glide;
    for (b = 0; b < RUN_BLOCKS; b++) {
        ph += (uint32_t)c->lrate * 50000u;
        t->lfo_val = c->lwave ? osc_tri(ph) : osc_sine(ph), t->lfo_fade = 32767;
        ju8_block(t);
        memset(o, 0, sizeof o);
        for (k = 0; k < 3u; k++) {
            voice_t *v = &t->v[k];
            uint32_t on = uni ? 0u : k * RUN_BLOCKS / 6u;
            int32_t env, lfo = mulq15(t->lfo_val, t->lfo_fade), q;
            vmod_t m;
            if (b == on || (!k && b == RUN_BLOCKS / 2u)) {
                v->note = (uint8_t)(c->note + (uni ? 0u : k * 5u)), v->vel = 100, v->gate = v->active = 1, v->stage = 1;
                v->pitch16 = v->note * 16, v->pitch_cur = v->pitch_cur && c->glide ? v->pitch_cur : v->pitch16 - (c->glide ? 40 : 0);
#ifndef JU8_GEN
                v->penv = 32767;
#endif
                ju8_note_on(t, v);
            }
            if (b == RUN_BLOCKS * 3u / 4u)
                v->gate = 0, v->stage = 3;
            if (!v->active)
                continue;
            if (v->stage == 1u) {
                v->env += (int32_t)ENV_LIN[c->adsr[0]];
                if (v->env >= 1 << 24)
                    v->env = 1 << 24, v->stage = 2;
            } else if (v->stage == 2u) {
                v->env += mulq16((c->adsr[2] << 17) - v->env, ENV_EXP[c->adsr[1]]);
            } else {
                v->env -= mulq16(v->env, ENV_EXP[c->adsr[3]]);
            }
            env = ju8_amp(t, v, v->env >> 9);
            v->pitch_cur += v->pitch_cur < v->pitch16 && !(b & 7u);
            q = v->pitch_cur << 8;
#ifndef JU8_GEN
            v->penv = (int16_t)(v->penv - ((v->penv * 590 + 32767) >> 15));
            q += ((lfo * p[P_LD_PIT] * 3) >> 7) + ((v->penv * p[P_ED_PIT] * 3) >> 7);   /* (voice.c, taken off by the engine) */
#endif
            memset(&m, 0, sizeof m);
            m.pitch16 = q >> 8, m.fine = ((q & 255) * 3792 >> 16) + (uni ? ((int32_t)k - 1) * c->detune : 0);
            m.inc = pitch_inc((uint32_t)m.pitch16);
            m.envq15 = env, m.amp0 = v->env_out, m.amp1 = v->env_out = mulq15(env, v->vel * 258);
            m.shape = 64 << 8, m.cutoff = env * 5 >> 7;
#ifndef JU8_GEN
            m.shape += (lfo * p[P_LD_SHP]) >> 7;
#endif
            ju8_render(t, v, o, CTL, &m);
        }
        for (i = 0; i < CTL; i++) {
            h = (h ^ (uint32_t)o[i]) * 16777619u;
            s += (uint32_t)(o[i] < 0 ? -o[i] : o[i]);
        }
        if ((b + 1u) * NSPAN / RUN_BLOCKS != b * NSPAN / RUN_BLOCKS)
            span[b * NSPAN / RUN_BLOCKS] = (uint32_t)(s / (RUN_BLOCKS / NSPAN * CTL)), s = 0;
    }
    memset(t->v, 0, sizeof t->v);
    return h;
}
#ifdef JU8_GEN
int main(void)
{
    uint32_t k, i, sp[NSPAN];
    for (k = 0; k < NC; k++) {
        printf("    {0x%08Xu, {", run_case(&C[k], sp));
        for (i = 0; i < NSPAN; i++)
            printf("%u%s", sp[i], i + 1u < NSPAN ? ", " : "}},\n");
    }
    return 0;
}
#else
static const struct { uint32_t hash, span[NSPAN]; } REF[NC] = {
#include "shared_ju8_ref.h"
};
#if JE_OLD_LAW                                      /* the J Edition's build: all but the two whose pitch the host moves too */
#define JU8_SAME 0x1FFu
#else
#define JU8_SAME 0x44u
#endif
static void test_ref(void)
{
    uint32_t k, i, sp[NSPAN];
    static int16_t keep[P_NALL];
    memcpy(keep, trk[0].p, sizeof keep);
    for (k = 0; k < NC; k++) {
        uint32_t h = run_case(&C[k], sp), worst = 0;
        for (i = 0; i < NSPAN; i++) {
            uint32_t d = sp[i] > REF[k].span[i] ? sp[i] - REF[k].span[i] : REF[k].span[i] - sp[i], r = d * 1000u / (REF[k].span[i] + 100u);
            worst = r > worst ? r : worst;
        }
        if (!((JU8_SAME >> k) & 1u))
            CHECK(worst < 15u, "case %u: the J Edition's level curve within 1.5 %% (%u.%u %%)", k, worst / 10u, worst % 10u);
        else
            CHECK(h == REF[k].hash, "case %u: the J Edition's samples (%08X, %08X; level %u.%u %% off)", k, h, REF[k].hash,
                  worst / 10u, worst % 10u);
    }
    memcpy(trk[0].p, keep, sizeof keep);
}

/* a part of J-8 alone (no mix): preset pi, then n blocks into o's peak; the sum and the sum of magnitudes */
static void load(uint32_t pi)
{
    track_t *t = &trk[0];
    uint32_t i;
    song.sel = 0;
    set_engine_of(t, E), apply_preset_to(t, pi);
    memset(t->v, 0, sizeof t->v);
    t->engine = t->eng_req, t->pold = t->xf_on = 0, panic_req = 0;
    memset(JU8_PART(t), 0, sizeof(ju8_part_t));
    for (i = 0; i < 8u; i++)
        pe_last[0][i] = t->p[P_E0 + i];
    pm_last[0][4] = t->p[P_VOICE], pm_last[0][5] = t->p[P_FTYPE], pe_dip[0] = 0;
}
static int64_t r_sum, r_abs;
static int32_t r_last, r_step;
static int32_t run(uint32_t n)
{
    int32_t o[CTL], pk = 0, a;
    uint32_t i;
    r_sum = r_abs = 0, r_step = 0;
    while (n--) {
        track_render(&trk[0], o, CTL);
        for (i = 0; i < CTL; i++) {
            a = o[i] < 0 ? -o[i] : o[i], pk = a > pk ? a : pk;
            r_sum += o[i], r_abs += a;
            a = o[i] - r_last, a = a < 0 ? -a : a, r_step = a > r_step ? a : r_step;
            r_last = o[i];
        }
    }
    return pk;
}
static uint32_t rs = 12345u;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 8) % n; }
#define LIM (8 * 32768)                         /* a voice: at most 8 x full scale into the mix (a peak, before the trims) */
static void test_range(void)
{
    static const uint8_t CH[8] = {24, 36, 47, 59, 60, 72, 96, 108};
    track_t *t = &trk[0];
    uint32_t pi, k, i;
    int32_t pk;
    for (pi = 0; pi < ENG_JU8.npresets; pi++) {
        for (k = 0; k < P_NALL; k++) {
            load(pi);
            CHECK(t->p[k] >= up_desc(E, k)->min && t->p[k] <= up_desc(E, k)->max, "%s: value %u in range (%d)", JU8_PRESETS[pi].name, k, t->p[k]);
        }
        CHECK(strlen(JU8_PRESETS[pi].name) <= 10u, "%s: 10 characters at most", JU8_PRESETS[pi].name);
        for (k = 36; k <= 84; k += 12) {
            load(pi);
            trk_note_on(t, k, 100);
            pk = run(FS / CTL);
            CHECK(pk > 200 && pk < LIM, "%s, key %u: peak %d", JU8_PRESETS[pi].name, k, pk);
            CHECK((r_sum < 0 ? -r_sum : r_sum) * 8 < r_abs, "%s, key %u: DC", JU8_PRESETS[pi].name, k);
        }
    }
    for (pi = 0; pi < 400u; pi++) {             /* any values: the extremes, then at random */
        load(rnd(ENG_JU8.npresets));
        for (i = 0; i < 8u; i++) {
            const param_desc_t *d = &ENG_JU8.edit[i];
            t->p[P_E0 + i] = (int16_t)(pi < 100u ? rnd(2) ? d->max : d->min : d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
        }
        for (i = 0; i < 12u; i++) {
            const param_desc_t *d = &JU8_X[i];
            t->p[P_X0 + i] = (int16_t)(pi < 100u ? rnd(2) ? d->max : d->min : d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
        }
        t->p[P_LD_PIT] = (int16_t)rnd(128) - 64, t->p[P_LD_FLT] = (int16_t)rnd(128) - 64, t->p[P_LD_SHP] = (int16_t)rnd(3);
        t->p[P_ED_PIT] = (int16_t)rnd(128) - 64, t->p[P_LRATE] = (int16_t)rnd(128), t->p[P_LWAVE] = (int16_t)rnd(5);
        t->p[P_GLIDE] = (int16_t)rnd(128), t->p[P_SUS] = 127, t->p[P_VOICE] = V_POLY;
        for (k = 0; k < 8u; k++)
            trk_note_on(t, CH[k], 127);
        pk = run(FS / 4u / CTL);
        for (k = 0; k < 8u; k++)
            trk_note_on(t, CH[k], 100);
        i = (uint32_t)run(FS / 8u / CTL), pk = (int32_t)i > pk ? (int32_t)i : pk;
        CHECK(pk < 8 * LIM, "round %u: eight keys within their headroom (%d)", pi, pk);
        for (k = 0; k < 8u; k++)
            trk_note_off(t, CH[k]);
        t->p[P_REL] = 40;
        run(2u * FS / CTL);
        for (k = 0; k < NVOICE; k++)
            CHECK(!t->v[k].active, "round %u: voice %u stuck", pi, k);
    }
}
/* a jump of value id from a to b on a held note of a dark sound (triangle and sine through CUT 60: its own steps are small):
 * the largest step of the output in the 60 ms after it at most twice the sound's own, before and long after */
static int jump(uint32_t id, int32_t a, int32_t b, const char *what)
{
    track_t *t = &trk[0];
    int32_t s0, s1, s2;
    load(ENG_JU8.npresets - 1u);
    t->p[J8_WAV1] = 0, t->p[J8_WAV2] = 0, t->p[J8_MIX] = 64, t->p[J8_CUT] = 60, t->p[P_SUS] = 127, t->p[J8_ESRC] = 0;
    if (id == J8_PW || id == J8_PWMD)
        t->p[J8_WAV1] = 2, t->p[J8_PW] = 90, t->p[J8_CUT] = 50;
    if (id == J8_ESRC)
        t->p[J8_FENV] = 40, t->p[J8_CUT] = 40;
    if (id)
        t->p[id] = (int16_t)a;
    trk_note_on(t, 57, 100);
    run(FS / 2u / CTL), run(FS / 4u / CTL), s0 = r_step;
    if (id)
        t->p[id] = (int16_t)b;
    else
        trk_note_on(t, 57, 100);
    run(FS * 60u / 1000u / CTL), s1 = r_step;
    run(FS / 2u / CTL), run(FS / 4u / CTL), s2 = r_step;
    s0 = s2 > s0 ? s2 : s0;
    CHECK(s1 <= s0 * 2 + 40, "%s %d -> %d: no click (step %d, the sound's own %d)", what, a, b, s1, s0);
    return 0;
}
static void test_clicks(void)
{
    uint32_t i;
    static const uint8_t SW[] = {J8_V2MD, J8_PWMD, J8_SLOPE, J8_ESRC};
    jump(0, 0, 0, "the note again");
    for (i = 0; i < 8u; i++)
        if (i != 6u)                            /* (TUN2, an interval, is a step of the pitch itself: the wave goes on) */
            jump(P_E0 + i, ENG_JU8.edit[i].min, ENG_JU8.edit[i].max, ENG_JU8.edit[i].label),
            jump(P_E0 + i, ENG_JU8.edit[i].max, ENG_JU8.edit[i].min, ENG_JU8.edit[i].label);
    for (i = 0; i < NELEM(SW); i++) {
        const param_desc_t *d = &JU8_X[SW[i] - P_X0];
        int32_t a, b;
        for (a = 0; a <= d->max; a++)
            for (b = 0; b <= d->max; b++)
                if (a != b)
                    jump(SW[i], a, b, d->label);
    }
    for (i = 0; i < 4u; i++)
        if (JU8_X[i].fmt == F_PCT)
            jump(P_X0 + i, 0, 127, JU8_X[i].label), jump(P_X0 + i, 127, 0, JU8_X[i].label);
    jump(J8_FKEY, 0, 127, "TRK");
}
static void test_store(void)
{
    track_t *t = &trk[0];
    int16_t v[P_NALL];
    uint32_t i, r;
    for (r = 0; r < 40u; r++) {
        load(rnd(ENG_JU8.npresets));
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = (int16_t)(ENG_JU8.edit[i].min + (int32_t)rnd((uint32_t)(ENG_JU8.edit[i].max - ENG_JU8.edit[i].min + 1)));
        for (i = 0; i < 12u; i++)
            t->p[P_X0 + i] = (int16_t)(JU8_X[i].min + (int32_t)rnd((uint32_t)(JU8_X[i].max - JU8_X[i].min + 1)));
        t->p[P_LD_PIT] = (int16_t)rnd(128) - 64, t->p[P_ED_PIT] = (int16_t)rnd(128) - 64, t->p[P_LD_SHP] = (int16_t)rnd(3);
        memcpy(v, t->p, sizeof v);
        song.playing = 0;
        CHECK(up_store(3, "J8 TEST") == 0, "stored");
        load(0);
        CHECK(up_load(3) == 0, "loaded");
        for (i = 0; i < P_NALL; i++)
            CHECK(t->p[i] == v[i] || param_kept(i) || (i >= P_AMODE && i <= P_AORDER), "round %u: value %u back (%d, %d)", r, i, t->p[i], v[i]);
    }
}
static const page_t *page_of(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (!strcmp(PAGES[i].title, title))
            return &PAGES[i];
    return &PAGES[0];
}
static void test_pages(void)
{
    track_t *t = &trk[0];
    int16_t *vp;
    char b[8];
    const char *u;
    const param_desc_t *d;
    load(0);
    d = page_desc(page_of("ENV DEST"), 0, &vp);
    CHECK(d && !strcmp(d->label, "FLT") && vp == &t->p[J8_FENV] && d->min == 0 && d->max == 127, "ENV DEST: FLT is ENV");
    d = page_desc(page_of("ENV DEST"), 2, &vp);
    CHECK(d && !strcmp(d->label, "--") && d->min == d->max, "ENV DEST: no SHP");
    d = page_desc(page_of("LFO DEST"), 2, &vp);
    CHECK(d && !strcmp(d->label, "VCO") && d->max == 2 && vp == &t->p[P_LD_SHP], "LFO DEST: VCO");
    if (ENGINES[ENGI_JU8]->panel)                       /* (2.7: its rows of knobs, the common panel, in EDIT 3's and 4's place) */
        CHECK(!page_shown(page_of("EDIT 3")) && !page_shown(page_of("EDIT 4")) && page_shown(page_of("ENV FLT")),
              "its rows of knobs in EDIT 3's and EDIT 4's place, ENV FLT shown");
    else
        CHECK(page_shown(page_of("EDIT 3")) && page_shown(page_of("EDIT 4")) && page_shown(page_of("ENV FLT")), "EDIT 3, EDIT 4, ENV FLT shown");
    t->p[J8_V2MD] = 2, t->p[J8_TUN2] = -12;
    d = page_desc(page_of("EDIT 2"), 2, &vp);
    param_format(d, *vp, b, &u);
    CHECK(!strcmp(b, "1.00") && !strcmp(u, "Hz"), "LOW: TUN2 -12 is 1 Hz (%s %s)", b, u);
    t->p[J8_TUN2] = 24;
    param_format(page_desc(page_of("EDIT 2"), 2, &vp), 24, b, &u);
    CHECK(!strcmp(b, "64.0"), "LOW: TUN2 24 is 64 Hz (%s)", b);
    set_engine_of(t, ENGI_POLYMOD);
    page_desc(page_of("ENV DEST"), 0, &vp);
    CHECK(vp == &t->p[P_ED_FLT], "another engine: ENV DEST's FLT its own");
}
int main(void)
{
    harness_init();
    test_ref();
    test_range();
    test_clicks();
    test_store();
    test_pages();
    printf(fails ? "shared_ju8_test: %d FAILED\n" : "shared_ju8_test: ok (the part's memory %u B)\n", fails ? fails : (int)sizeof(ju8_part_t));
    return fails != 0;
}
#endif
