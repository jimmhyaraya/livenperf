/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table (order = PRESETS browsing order and the engine numbers of the editor protocol), the
 * factory patterns (SAVE > PHRASES) and the parts' sounds at power-on. */
#include "../engines/src/dsp.c"   /* Felucca-Engines (MIT): the shared DSP blocks */

/* The parts' engine memory (1.5): a part plays one engine at a time, so the engines with large per-part state
 * (engine_t.mem: PHYS's slots, GRAIN's grains and index, DRUM's lanes, FM6's notes, SLICE's reverse windows)
 * keep it in one region per part instead of an array each. The region holds the state of the engine that
 * last claimed it (eng_mem_owner); a switch to another such engine zeroes its engine_t.mem bytes, which is
 * the state each had at power-on, so a switch sounds as it did with the arrays (tests/union_test.c). State
 * that runs on across notes and switches stays outside (WHEEL's wheels, GRAIN's random numbers).
 * Sized by the largest, PHYS (3 x SYMP's slot); an engine that needs more than ENG_MEM_PART grows it for
 * every part (x NPART of the pool). Zero-initialised pool section: main.c fm1_cstart clears it. */
#define ENG_MEM_PART 12888u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} eng_mem[NPART] __attribute__((section(".pool")));
static uint8_t eng_mem_owner[NPART];       /* engine index + 1 whose state is in the region, 0 = none (zeros) */
#define ENG_MEM(p) ((void *)eng_mem[p].b)  /* part p's region (p < NPART) */
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#if FELUCCA_JUNO
/* Yei Edition: the rest of a factory preset of POLYMOD, DUAL and WHEEL's COMBO sounds (LIVEnPERF's preset_t.x, which
 * Felucca's preset_t has not): up to four (track parameter id + 1, value) pairs, 0 = none; yei_preset_x sets them */
#define YEI_PX 1
typedef struct { int8_t x[8]; } yei_px_t;
#endif
#if FELUCCA_JUNO
/* (Yei 0.4, Jim 2026-12-19) the Yei plays J-106 (JUNO), J-MINI (LADDER), J-PRO (POLYMOD), J-FISA (WHEEL), J-C80 (DUAL);
 * Felucca's other engines and their recordings are left out of the build (flash for the Yei's own synths). Their
 * places in ENGINES stay (stored sounds and the editor protocol number engines): a silent engine with no presets,
 * never offered (eng_ok), as DIGITAL's ENG_FM4_GONE. PHASE stays (a CZ-type synth to come) */
#define YEI_LEAN 1
static void yei_gone_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }
static void yei_gone_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
#define YEI_GONE_P {"-", F_INT, 0, 0, 0, 0, 0}
#define YEI_GONE(N) static const engine_t N = {.name = "-", .page_title = {"-", "-"},                              \
    .edit = {YEI_GONE_P, YEI_GONE_P, YEI_GONE_P, YEI_GONE_P, YEI_GONE_P, YEI_GONE_P, YEI_GONE_P, YEI_GONE_P},    \
    .note_on = yei_gone_note_on, .render = yei_gone_render, .knob = {P_E4, P_E5, P_E6, P_REL}}
#else
#define YEI_LEAN 0
#endif
#if YEI_LEAN
YEI_GONE(ENG_ANALOG);
#else
#include "../engines/src/eng_analog.c"   /* Felucca-Engines (MIT): ANALOG LOFI TRIO WHEEL NOISE */
#endif
#include "eng_phase.c"
#if YEI_LEAN
YEI_GONE(ENG_LOFI);
#else
#include "../engines/src/eng_lofi.c"
#endif
#include "eng_sample.c"
#if YEI_LEAN
YEI_GONE(ENG_FORMANT);
#else
#include "eng_formant.c"
#endif
#if YEI_LEAN
YEI_GONE(ENG_TRIO);
#else
#include "../engines/src/eng_trio.c"
#endif
#include "../engines/src/eng_wheel.c"
#if YEI_LEAN
YEI_GONE(ENG_GRAIN);
#else
#include "eng_grain.c"
#endif
#if YEI_LEAN
YEI_GONE(ENG_PHYS);
static void phys_legacy(int16_t *e) { (void)e; }   /* (old PHYS records: PHYS is not in the Yei) */
#else
#include "eng_phys.c"           /* PHYS: DaisySP physical models (phys_dsp.c, MIT) */
#endif
#if YEI_LEAN
#include "eng_drum_gone.c"
#else
#include "eng_drum.c"           /* DRUM: the 8-lane kit (shared je_beat.c) */
#endif
#if YEI_LEAN
YEI_GONE(ENG_NOISE);
#else
#include "../engines/src/eng_noise.c"
#endif
#include "eng_fm6.c"            /* FM6: 6-operator FM, msfa ported (shared je_dx7_core.c, Apache-2.0) */
#include "fm4_convert.c"        /* DIGITAL's tables, and its sounds -> FM6 */
#if FELUCCA_FM4
#include "eng_digital.c"        /* DIGITAL: four-operator FM (retired; FELUCCA_FM4=1 builds it) */
#endif
#if FELUCCA_SLICE
#include "eng_slice.c"
#endif
#if FELUCCA_JUNO
/* (Yei 0.6) the pitch a filter follows: the key's, or where GLIDE has it now (one control voltage drives both, as in the
 * originals; at the key's while the oscillators took a second to get there, a high resonance jumped alone) */
static inline int32_t yei_key16(const track_t *t, const voice_t *v) { return t->p[P_GLIDE] ? v->pitch_cur : v->pitch16; }
#include "je.h"
#include JE_SRC(je_common.h)     /* the engines shared with LIVEnPERF (shared/engines, one copy for both) */
#include JE_SRC(je_vint.h)       /* VINTAGE (P_VINT; voice.c) */
#include "eng_juno.c"           /* JUNO: the Juno-106 (Jr-106; the KR-106's constants, GPL-3.0) */
#include "eng_ladder.c"         /* Yei Edition: LADDER (J-MINI), from LIVEnPERF (GPL-3.0-only) */
#include "eng_polymod.c"        /* Yei Edition: POLYMOD (J-PRO), from LIVEnPERF; its sound: shared je_pro.c */
#include "eng_dual.c"           /* Yei Edition: DUAL (J-C80); its sound: shared je_c80.c */
#include "eng_tone.c"           /* Yei Edition 0.4: TONE (J-B3), WHEEL's organ under its own number */
#include "eng_ju8.c"            /* Yei Edition: JU8 (J-8), the voice of Mini-Ju08 (GPL-3.0-only, Stephane Schmitz) */
#include "eng_obx.c"            /* Yei Edition: OBX (J-OBX) */
#define ENG_TONE_P (&ENG_TONE)
YEI_GONE(ENG_TAPE_GONE);        /* 18: 0.5's J-TAPE, left in 0.6 */
#endif

#if YEI_LEAN
YEI_GONE(ENG_SAMPLE_GONE);
#endif
#ifndef ENG_TONE_P
#define ENG_TONE_P ((const engine_t *)0)
#endif
/* the editor protocol, user presets and projects store these indices: append, never reorder */
static const engine_t *const ENGINES[NENGINES] = {
    &ENG_ANALOG,                 /* 0 */
#if FELUCCA_FM4
    &ENG_DIGITAL,                /* 1 (ENGI_DIGITAL) */
#else
    &ENG_FM4_GONE,               /* 1: reserved (DIGITAL, retired: its sounds convert to FM6, fm4_convert.c) */
#endif
    &ENG_PHASE,                  /* 2 */
    &ENG_LOFI,                   /* 3 */
#if YEI_LEAN                     /* (Yei 0.4: SAMPLE compiled, its declarations used elsewhere, but not in the table: its
                                  * DSP and data left out by the compiler) */
    &ENG_SAMPLE_GONE,            /* 4 */
#else
    &ENG_SAMPLE,                 /* 4 */
#endif
    &ENG_FORMANT,                /* 5 VOICE (eng_formant.c: "voice" is a sounding note in voice.c) */
    &ENG_TRIO,                   /* 6 */
    &ENG_WHEEL,                  /* 7 */
    &ENG_GRAIN,                  /* 8 */
    &ENG_PHYS,                   /* 9 (ENGI_PHYS) */
#if YEI_LEAN
    &ENG_DRUM,                   /* 10 (ENGI_DRUM: 0.5's J-BEAT, gone after 0.9.4: eng_drum_gone.c; its number kept) */
    &ENG_NOISE,                  /* 11 */
    &ENG_FM6,                    /* 12 (ENGI_FM6; Yei: J-DX7, six-operator FM, je_dx7_core.c) */
#else
    &ENG_DRUM,                   /* 10 (ENGI_DRUM) */
    &ENG_NOISE,                  /* 11 */
    &ENG_FM6,                    /* 12 (ENGI_FM6) */
#endif
#if FELUCCA_SLICE
    &ENG_SLICE,                  /* 13 (FELUCCA_SLICE=0 builds without it) */
#endif
#if FELUCCA_JUNO
    &ENG_JUNO,                   /* 13 (Jr-106: in SLICE's place) */
    &ENG_LADDER,                 /* 14 (Yei Edition: ENGI_LADDER, J-MINI) */
    &ENG_POLYMOD,                /* 15 (Yei Edition: ENGI_POLYMOD, J-PRO) */
    &ENG_DUAL,                   /* 16 (Yei Edition: ENGI_DUAL, J-C80) */
    &ENG_TONE,                   /* 17 (Yei Edition 0.4: ENGI_TONE, J-B3) */
    &ENG_TAPE_GONE,              /* 18 (0.5's J-TAPE, left in 0.6: nothing takes its number) */
    &ENG_OBX,                    /* 19 (Yei Edition: ENGI_OBX, J-OBX) */
    &ENG_JU8,                    /* 20 (Yei Edition: ENGI_JU8, J-8) */
#endif
};

#if FELUCCA_JUNO
/* Yei Edition: the rest of factory preset pi of engine e (the YEI_PX tables of POLYMOD, DUAL, WHEEL's COMBO sounds),
 * after ui.c apply_preset_to has set the preset and every other sound value to its default; the values are in range
 * (tests/yei_engines_test.c checks them against TP) */
/* (0.4) J-CZ1's and J-B3's levels (P_LEVEL; 0.6: tools/yei_levels.py writes them, as every synth's) */
static const uint8_t TONE_LV[NELEM(TONE_PRESETS)] = {71, 85, 82, 107, 77, 80, 85, 112, 88, 89, 82, 86, 87, 84, 80, 96, 80, 89, 90, 83, 76, 96, 75, 85};
/* (0.9.4, JJ) J-B3 and J-MINI have one engine: a sound saved with one of before is brought to it as it is loaded (ui.c
 * load_end, project.c) and wherever else its mark shows up (jr106.c jr_today: an editor's values, one by one). 1: it was */
static int yei_past(const int16_t *p, uint32_t e)       /* 1: not brought yet */
{
    return e == ENGI_TONE ? p[TONE_LAW] != 2 : e == ENGI_WHEEL ? p[TONE_LAW] != 3 : e == ENGI_LADDER ? p[MINI_LAW] != 4 : e == ENGI_DUAL ? p[C8_LAW] != 4 : e == ENGI_OBX && p[OBX_HW] != 4;
}
static int yei_today(int16_t *p, uint32_t e)
{
    if (!yei_past(p, e))
        return 0;
    if (e == ENGI_TONE)
        b3_up(p);
    else if (e == ENGI_WHEEL)
        fisa_up(p);
    else if (e == ENGI_LADDER)
        mini_up(p);
    else if (e == ENGI_DUAL)
        c8_up(p);
    else
        obx_up(p);
    return 1;
}
static void yei_preset_x(int16_t *p, uint32_t e, uint32_t pi)
{
    if (e == ENGI_OBX) {
        obx_preset_x(p, pi);
        return;
    }
    if (e == ENGI_PHASE) {                             /* (0.6) J-CZ1: its level and the rest of the sound (eng_phase.c CZ_X); */
        cz_tone_t q;                                   /* a complete one's envelopes: the track's, whose values p are */
        uint32_t k;
        cz_preset_x(p, pi, &q);
        for (k = 0; CZ_ISFULL(p) && k < NTRK; k++)
            if (p == trk[k].p)
                cz_tone[k] = q;
        return;
    }
    if (e == ENGI_TONE) {
        if (pi < NELEM(TONE_LV))
            p[P_LEVEL] = TONE_LV[pi], tone_preset_x(p, pi);
        return;
    }
    if (e == ENGI_JU8) {                        /* J-8: the rest of the patch (eng_ju8.c JU8_X) */
        if (pi < NELEM(JU8_X))
            ju8_preset_x(p, pi);
        return;
    }
    if (e == ENGI_DUAL) {                       /* (0.9.5) J-C80: its tones and the rest (eng_dual.c) */
        if (pi < NELEM(DUAL_PRESETS))
            dual_preset_x(p, pi);
        return;
    }
    const yei_px_t *x = 0;
    uint32_t i;
    if (e == ENGI_LADDER) {                     /* J-MINI (0.6.4): the filter's contour and the rest (eng_ladder.c LADDER_X) */
        if (pi < NELEM(LADDER_X))
            ladder_preset_x(p, pi);
        return;
    }
    if (e == ENGI_POLYMOD && pi < NELEM(POLYMOD_X))
        x = &POLYMOD_X[pi], polymod_preset_x(p, pi);
    else if (e == ENGI_WHEEL && pi < NELEM(WHEEL_X))
        x = &WHEEL_X[pi];
    if (!x)
        return;
    for (i = 0; i + 1u < 8u; i += 2u) {
        int32_t id = x->x[i] - 1;
        if (id >= 0 && id < P_E0)
            p[id] = x->x[i + 1u];
    }
    if (e == ENGI_WHEEL)
        fisa_up(p), fisa_factory(p, pi);                /* (every factory sound on the organ as wired, JJ) */
}
/* Yei Edition: UNISON's extra voice v started r (Q32, a turn of its note) sooner (voice.c mono_play moved ph[0]): LADDER's
 * and POLYMOD's other oscillators by the same time, as LIVEnPERF's unison_spread (their *_spread, after Clipper 1.2) */
static uint32_t uni_turns(uint32_t r, int32_t p16, int32_t d16)
{
    uint32_t b = pitch_inc((uint32_t)clamp(p16, 0, 2047));
    return b ? (uint32_t)(((uint64_t)r * pitch_inc((uint32_t)clamp(p16 + d16, 0, 2047))) / b) : r;
}
static void yei_uni_spread(track_t *t, voice_t *v, uint32_t r)
{
    if (t->engine == ENGI_LADDER) {
        v->ph[1] += uni_turns(r, v->pitch16, t->p[P_E2] * 16 / 100);
        v->ph[2] += r >> 1;
    } else if (t->engine == ENGI_POLYMOD) {
        v->ph[1] += uni_turns(r, v->pitch16, t->p[P_E2] * 16);
    } else if (t->engine == ENGI_DUAL) {
        v->ph[1] += uni_turns(r, v->pitch16, t->p[C8_DET] * 16 / 100);
    }
}
#endif

/* a track's engine number as an index (the audio paths: a compare, cheaper than % NENGINES; a bad number: 0) */
static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }

/* part t's engine memory goes to its engine (t->engine; voice.c engine_block, once a block: on a switch, after
 * the old engine's fade, before any note on the new one): zeroed (its engine_t.mem bytes) when another
 * engine's state is in it. An engine without memory leaves it as it is: a switch back finds its state. */
static void eng_mem_claim(const track_t *t)
{
    uint32_t p = (uint32_t)(t - trk), e, k, n;
    uint32_t *w;
    if (p >= NPART)
        return;
    e = eng_idx(t->engine);
    n = ENGINES[e]->mem;
    if (!n || eng_mem_owner[p] == e + 1u)
        return;
    w = (uint32_t *)ENG_MEM(p);
    for (k = 0; k < (n + 3u) / 4u; k++)
        w[k] = 0;
    eng_mem_owner[p] = (uint8_t)(e + 1u);
}

/* the sample source a track's sound plays that has no data (SAMPLE's SET, GRAIN's SRC, SLICE's SRC: an empty or
 * invalid user slot, a set or PIANO this build lacks): its name (it plays a sine: eng_sample.c smp_sine), 0 = none;
 * *code a small number for it (1.., per engine and source) so the UI says it once (ui_input.c sample_notice) */
static uint8_t snd_said[NTRK];   /* per track: the code last said, 0 = none (a project load clears them: said again) */
static const char *snd_missing(const track_t *t, uint32_t *code)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t si = (uint32_t)t->p[P_E0] % SMP_NALL;
#if FELUCCA_SLICE
    if (e == &ENG_SLICE) {
        si = slc_src_of(t->p);
        *code = 64u + si;
        return slc_get(si) ? 0 : N_SLC_SRC[si];
    }
#endif
    if (e != &ENG_SAMPLE && e != &ENG_GRAIN)
        return 0;
    *code = (e == &ENG_GRAIN ? 32u : 1u) + si % 32u;
    return smp_set_missing(si) ? SMP_ALL_NAMES[si] : 0;
}

/* the order the engines are shown in (PRESETS browsing and its ENG knob, the EDIT layer's keys, the editor's list):
 * engine indices, never DIGITAL's reserved 1 (with FELUCCA_FM4 it follows FM6). The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
#if FELUCCA_JUNO
    13, 14, 15, 7, 16, 2, 17, 10, 20, 12, 19,   /* (0.6: J-8 (JU8), J-DX7 (FM6), J-OBX (OBX)) Yei Edition: J-106 (JUNO), J-MINI (LADDER), J-PRO (POLYMOD), J-FISA (WHEEL), J-C80
                                  * (DUAL), 0.4: J-CZ1 (PHASE), J-B3 (TONE), 0.5: J-BEAT (DRUM) (0.5's J-TAPE, 18, left in 0.6)
                                  * (DUAL); the other engines stay in the code, nothing picks them */
#else
    0,                           /* ANALOG */
    12,                          /* FM6 */
#if FELUCCA_FM4
    1,                           /* DIGITAL */
#endif
    2, 3, 4, 5, 6, 7, 8, 9,      /* PHASE LOFI SAMPLE VOICE TRIO WHEEL GRAIN PHYS */
    11,                          /* NOISE */
#if FELUCCA_SLICE
    13,                          /* SLICE */
#endif
    10,                          /* DRUM */
#endif
};

/* the engines one can pick (engine 1 only with FELUCCA_FM4), in ENGINE_ORDER: eng_ok(e), the n-th of them
 * eng_vis(n), e's place among them eng_rank(e), the next / previous one eng_step(e, dir) (wraps) */
#if YEI_LEAN                                    /* (Yei 0.4: an engine left out is never offered) */
static int eng_ok(uint32_t e) { return e < NENGINES && e != ENGI_DIGITAL && ENGINES[e]->render != yei_gone_render; }
#else
static int eng_ok(uint32_t e) { return e < NENGINES && (FELUCCA_FM4 || e != ENGI_DIGITAL); }
#endif
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    if (!eng_ok(e))
        e = ENGI_FM6;                            /* (DIGITAL without FELUCCA_FM4: its sounds play as FM6) */
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}

/* factory sequence patterns: SAVE > PHRASES loads one into the selected track (ui.c pat_load); a preset
 * only suggests one with PAT(n), loading a sound never touches the steps. Absolute notes, loaded as they
 * are (DRUM plays them as GM drums, SLICE as slices; SCL TRANS and OCT transpose): 0 = rest;
 * flags 1 = accent, 2 = slide, 4 = tie (holds the previous note). Names: at most 8 characters */
#define T_ 4
static const struct {
    const char *name;
    uint8_t note[16], flags[16];
} PATTERNS[] = {
    {"ACID", {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50},          /* 1 */
     {1, 0, 2, 0, 0, 0, 1, 2, 0, 0, 1, 0, 0, 2, 0, 1}},
    {"OFFBEAT", {0, 36, 0, 36, 0, 36, 0, 48, 0, 36, 0, 36, 0, 39, 0, 43},          /* 2 bass */
     {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    {"MELODY", {60, 0, 67, 0, 72, 67, 0, 64, 62, 0, 69, 0, 74, 69, 0, 67},         /* 3 pluck */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    {"LEAD", {72, 0, 0, 74, 0, 0, 76, 0, 79, 0, 76, 0, 74, 0, 0, 0},               /* 4 */
     {1, T_, 0, 2, T_, 0, 0, 0, 1, 0, 2, 0, 0, T_, T_, 0}},
    {"PAD", {60, 0, 0, 0, 0, 0, 0, 0, 57, 0, 0, 0, 55, 0, 0, 0},                   /* 5 long notes */
     {0, T_, T_, T_, T_, T_, T_, 0, 0, T_, T_, 0, 0, T_, T_, 0}},
    {"KEYS", {0, 0, 60, 0, 0, 63, 0, 0, 0, 0, 60, 0, 0, 65, 0, 63},                /* 6 offbeat stabs */
     {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}},
    {"BELL", {72, 0, 0, 79, 0, 0, 84, 0, 0, 0, 76, 0, 0, 0, 0, 0},                 /* 7 sparse */
     {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"SUB", {36, 0, 0, 0, 0, 0, 0, 36, 0, 0, 34, 0, 0, 0, 0, 0},                   /* 8 low, held */
     {1, T_, T_, T_, 0, 0, 0, 0, 0, 0, 0, T_, T_, T_, 0, 0}},
    /* SLICE (eng_slice.c): note = C4 + slice */
    {"CHOP", {60, 61, 62, 67, 64, 65, 60, 69, 68, 70, 62, 67, 72, 72, 74, 64},     /* 9 16 slices re-ordered */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"STUTTER", {60, 60, 61, 61, 62, 0, 63, 63, 64, 65, 65, 0, 66, 66, 66, 67},    /* 10 8 slices, repeats */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"SLICES", {60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75},   /* 11 in order */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* DRUM (General MIDI: 36 kick, 38 snare, 42 closed / 46 open hi-hat) */
    {"BEAT", {36, 42, 42, 42, 38, 42, 36, 42, 36, 42, 42, 36, 38, 42, 46, 42},     /* 12 */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* 16ths up a C minor arpeggio, twice: the line the ARP presets (RAVE, ARP 8BIT, ARP LEAD) suggest
     * now that the arpeggiator is the track's and a preset no longer switches it on */
    {"ARP", {48, 51, 55, 60, 63, 67, 72, 75, 48, 51, 55, 60, 63, 67, 72, 75},       /* 13 */
     {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}},
};
#undef T_
#define NPATTERNS (sizeof PATTERNS / sizeof PATTERNS[0])

/* the parts at power-on (engine, preset, PATTERNS[n - 1] in the sequencer, 0 = empty: all are): bass, pad, lead, drums */
#if FELUCCA_JUNO
static const uint8_t TRK_DEF[NPART][3] = {{ENGI_JUNO, 0, 0}, {ENGI_JUNO, 0, 0}, {ENGI_JUNO, 0, 0}, {ENGI_JUNO, 0, 0}};   /* Jr-106 */
#else
static const uint8_t TRK_DEF[NPART][3] = {{0, 4, 0}, {ENGI_FM6, 4, 0}, {3, 0, 0}, {ENGI_DRUM, 0, 0}};
#endif /* ANALOG ACID,
                                                                       * FM6 PAD (was DIGITAL PAD), LOFI PULSE LD, DRUM KIT */
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }
