/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table: order = PRESETS browsing order (and the engine numbers of the editor protocol). */
/* LIVEnPERF 2.7 (the J-106 on the SMK-37 Pro, DevOps 2026-12-24): where the code that runs every block of audio lies in
 * the image. It came out in the order it is included, one function after another, so a version that made one engine or a
 * screen larger moved every function after it, and what a block costs with them (the code is read from the flash through
 * a small cache). Now in groups the linker places first and in this order (app.ld): .text.lnp_a what every block runs
 * (dsp.c, the ladder and the ensemble the engines share; felucca.c: the drums, the voices, the effects, the sequencer,
 * the audio interrupt, the second core), _b this firmware's own engines, _c the classic synths', _d J-PRO's, the one
 * being made. A change to the screens moves none of them; an engine made larger moves only the groups after its own. */
#ifndef UI_SMALL                 /* LIVEnPERF 2.6: gfx.c's, for what runs once a sound (from25); the host tests: nothing */
#define UI_SMALL
#endif
#pragma clang section text=".text.lnp_a"
#include "dsp.c"
/* SLOOP 2.5: the big per-part state of GRAIN, FM6 and PHYS shares one arena per synth part (a part plays one
 * engine at a time: on a switch the old engine fades out, its voices end, then the new one starts, voice.c
 * engine_block). The first engine to ask for it after another one gets it cleared, as at power-on. */
static void *eng_arena_of(const track_t *t, uint32_t eng);
static inline int32_t voice_amp(int32_t s, const vmod_t *m, uint32_t i) { return mulq15(mulq15(s, amp_at(m, i)), VOICE_FS); }
/* LIVEnPERF 2.2 (Jim: no click from a value turned live): P_E0..P_E7 as the part's engine rendered its last block
 * (voice.c track_render). An engine that takes a gain or a mix from one of them once a block ramps it from the value
 * these give to this block's, sample by sample, only in a block where it moved (pe_moved): at rest the same samples.
 * Its switches (a value with names: a WAVE, an ALG, a MODEL) are voice.c's (PE_DIP) */
#define PE_N (8u + NPX)                                 /* (2.6: then the engine's own values, P_X0..) */
#define PE_ID(i) ((i) < 8u ? P_E0 + (i) : P_X0 - 8u + (i))
static int16_t pe_last[NTRK][PE_N];
static inline int32_t pe_was(const track_t *t, uint32_t id)
{
    return pe_last[(uint32_t)(t - trk) % NTRK][(id < P_X0 ? id - P_E0 : id - P_X0 + 8u) % PE_N];
}
static inline int pe_moved(const track_t *t, uint32_t id) { return t->p[id] != pe_was(t, id); }
/* a ramp from a (the last block's value) to b over the block (|a|, |b - a| < 2^26): pe_rmp_next once a sample gives a,
 * then on to b by CTL. a == b: b every sample (bit for bit) */
typedef struct {
    int32_t q, d;
} pe_rmp_t;
static inline void pe_rmp(pe_rmp_t *r, int32_t a, int32_t b) { r->q = a * CTL, r->d = b - a; }
static inline int32_t pe_rmp_next(pe_rmp_t *r)
{
    int32_t x = r->q >> CTL_LOG2;
    r->q += r->d;
    return x;
}
/* (2.4, Auditor) a swell (STRINGS' CRSC, BLADE's SLOW, LA's SWEL) started over by a note into a sounding voice: at 0 at
 * once it was a click. Now it falls first, halved a block (~4 ms; kept negative meanwhile), then swells from there */
static inline int32_t swell_again(int32_t r) { return r > 512 ? -r : r; }
static inline int32_t swell_fall(int32_t r) { r = -r >> 1; return r > 512 ? -r : r; }   /* r < 0: the next block's */
static inline int32_t soft_knee(int32_t y, int32_t k)   /* linear up to k, then only the peaks saturate */
{
    int32_t a = y < 0 ? -y : y;
    if (a <= k)
        return y;
    a = k + (softclip((a - k) * 2) >> 1);
    return y < 0 ? -a : a;
}
/* (pitch_inc: felucca_tables.h, SLOOP 2.5: from the top octave) */
/* (after Clipper 1.2) UNISON's start-phase spread (voice.c unison_spread): r (Q32: a turn of the note at pitch p16,
 * 1/16 semitone) in turns of an oscillator d16 (1/16 semitone) above it, the share of the same time; per note */
static uint32_t uni_turns(uint32_t r, int32_t p16, int32_t d16)
{
    uint32_t b = pitch_inc((uint32_t)clamp(p16, 0, 2047));
    return b ? (uint32_t)(((uint64_t)r * pitch_inc((uint32_t)clamp(p16 + d16, 0, 2047))) / b) : r;
}

/* (LIVEnPERF 1.1) CHIP (eng_chip.c) plays TRIO in its own EDIT order: TRIO reads its values through chip_trio_p */
#if LNP_CHIP
static const int16_t *chip_trio_p(const track_t *t);
#define TRIO_P(t) chip_trio_p(t)
#endif
#pragma clang section text=".text.lnp_b"
#include "eng_analog.c"
#pragma clang section text=".text.lnp_c"
#include "eng_phase.c"
#if LNP_CHIP
#pragma clang section text=".text.lnp_b"
#include "eng_lofi.c"
#endif
#pragma clang section text=".text.lnp_b"
#include "eng_sample.c"
#pragma clang section text=".text.lnp_b"
#include "eng_formant.c"
#if LNP_CHIP
#pragma clang section text=".text.lnp_b"
#include "eng_trio.c"
#pragma clang section text=".text.lnp_b"
#include "eng_chip.c"           /* LIVEnPERF 1.1: LOFI + TRIO */
#endif
#include "../../shared/engines/je_common.h"   /* (2.6) the engines shared with the J Edition */
static inline uint32_t cents_inc(int32_t pitch16, int32_t ct, int32_t fine)   /* (Felucca-Engines dsp.c, MIT) */
{
    int32_t d16 = ct * 16 / 100, rem = ct * 16 - d16 * 100;          /* rem: 1/1600 semitone */
    uint32_t inc = pitch_inc((uint32_t)clamp(pitch16 + d16, 0, 2047));
    return inc + (uint32_t)((int32_t)(inc >> 12) * (rem * 2367 / 16000 + fine));
}
#pragma clang section text=".text.lnp_c"
#include "eng_drawbar.c"
#pragma clang section text=".text.lnp_c"
#include "eng_fm6.c"            /* FM6: J-DX7, 6-operator FM (shared/engines/je_dx7.c; msfa, Apache-2.0) */
#pragma clang section text=".text.lnp_b"
#include "eng_phys.c"           /* PHYS: physical models, from Felucca 1.0 (DaisySP, Rings: MIT); SLOOP 2.5 */
#pragma clang section text=".text.lnp_b"
#include "eng_noise.c"          /* NOISE: from Felucca 1.0; SLOOP 2.5 */
#pragma clang section text=".text.lnp_a"
#include "eng_lad4.c"           /* the ladder ACID, LA, SUPERSAW and WAVE share */
#pragma clang section text=".text.lnp_c"
#include "eng_ladder.c"         /* LADDER: LIVEnPERF 1.1, the first classic engine */
#pragma clang section text=".text.lnp_a"
#include "eng_bbd.c"            /* LIVEnPERF 1.1: STRINGS' ensemble; the parts' side channels */
#pragma clang section text=".text.lnp_d"
#include "eng_polymod.c"
#pragma clang section text=".text.lnp_c"
#include "eng_dco.c"
#pragma clang section text=".text.lnp_b"
#include "eng_acid.c"
#pragma clang section text=".text.lnp_b"
#include "eng_strings.c"
#pragma clang section text=".text.lnp_b"
#include "eng_tine.c"
#pragma clang section text=".text.lnp_b"
#include "eng_clav.c"
#if LNP_OPS4
#pragma clang section text=".text.lnp_b"
#include "eng_ops4.c"           /* (LIVEnPERF after 1.2.3) OPS4: SLOOP's DIGITAL, its own number and sounds */
#endif
#pragma clang section text=".text.lnp_b"
#include "eng_wave.c"           /* (after 1.2.3) WAVE: wavetables and vector, our own tables */
#pragma clang section text=".text.lnp_b"
#include "eng_supersaw.c"       /* (after 1.2.3) SUPERSAW: seven saws a voice */
#pragma clang section text=".text.lnp_b"
#include "eng_la.c"             /* (after 1.3, lot B) LA: an attack over a sustain */
#pragma clang section text=".text.lnp_b"
#include "eng_reed.c"           /* (after 1.3) REED: accordion, bandoneon, harmonica */
#if LNP_OBX
#pragma clang section text=".text.lnp_c"
#include "eng_obx.c"            /* (2.6) J-OBX: the J Edition's */
#endif
#pragma clang section text=".text.lnp_c"
#include "eng_blade.c"          /* (after 1.3; 2.6: the J Edition's, shared) BLADE: two layers a voice */
#if LNP_JU8
#pragma clang section text=".text.lnp_c"
#include "eng_ju8.c"            /* (2.6) J-8, shared with the J Edition */
#endif
#if LNP_CUERPO
#pragma clang section text=".text.lnp_b"
#include "eng_cuerpo.c"         /* (2.1 prototype) CUERPO: a source that excites a ringing body (PHYS's modal bank) */
#endif
#pragma clang section text=""

typedef union {
    organ_part_t organ;                  /* eng_drawbar.c, J-B3 and J-FISA: the part's wheels, percussion and rotary */
    cz_part_t cz1;                       /* (2.6) eng_phase.c: where each voice's lines ended their last block */
    fm6_part_t fm6;                      /* eng_fm6.c: six notes and the operator buses */
    uint32_t phys[PHYS_ARENA / 4u];      /* eng_phys.c: two SYMP slots or three small ones */
    bbd_t bbd;                           /* (LIVEnPERF 1.1) eng_bbd.c: STRINGS' ensemble; TINE's tremolo */
    dco_part_t dco;                      /* (2.6) eng_dco.c: J-106's chorus line, LFO and envelopes */
    ssw_part_t supersaw;                 /* (after 1.2.3) eng_supersaw.c: each voice's seven phases */
    reed_part_t reed;                    /* (after 1.3) eng_reed.c: each voice's four reeds, shake and air */
#if LNP_OBX
    obx_part_t obx;                      /* (2.6) J-OBX: the part's gains, glides, LFO, noise */
#endif
    c80_part_t c80;                      /* (2.6) shared/engines/je_c80.c: BLADE's glides, swells and ring modulator */
#if LNP_JU8
    ju8_part_t ju8;                      /* (2.6) je_j8.c: each voice's oscillators, filter and ENV-1, the knobs smoothed */
#endif
#if LNP_CUERPO
    cb_part_t cuerpo;                    /* (2.1 prototype) eng_cuerpo.c: each voice's modes and exciter */
#endif
} eng_arena_t;
static eng_arena_t eng_arena[NPART] __attribute__((section(".pool")));
static uint8_t eng_arena_own[NPART];            /* the engine + 1 whose state is in it, 0 = none */
#ifdef ARENA_STATS
static uint32_t eng_arena_claims, eng_arena_bad;   /* host tests: claims, accesses by an engine the part does not play */
#endif
static void *eng_arena_of(const track_t *t, uint32_t eng)
{
    uint32_t p = (uint32_t)(t - trk);
    if (p >= NPART)
        return 0;
#ifdef ARENA_STATS
    if (t->engine != eng)
        eng_arena_bad++;
#endif
    if (eng_arena_own[p] != eng + 1u) {
        memset(&eng_arena[p], 0, sizeof eng_arena[p]);
        eng_arena_own[p] = (uint8_t)(eng + 1u);
#ifdef ARENA_STATS
        eng_arena_claims++;
#endif
    }
    return &eng_arena[p];
}

/* fx.c units_split: rendering t this block would draw rng() (libc.c), so t stays on core 0, where the draws
 * keep their order: a sounding voice's slot is not on the part's MODEL (phys_render resets it with a draw).
 * When the arena or the layout is not PHYS's yet, every slot starts over (phys_slot_of): taken as a draw */
static int phys_render_draws(const track_t *t, int32_t model)   /* model: the MODEL this block renders with (fx.c) */
{
    uint32_t p = (uint32_t)(t - trk), md = (uint32_t)model % PM_COUNT, big = md == PM_SYMP, i;
    uint32_t sz = big ? PHYS_SLOT_BIG : PHYS_SLOT_SMALL;
    const uint8_t *a = (const uint8_t *)&eng_arena[p % NPART];
    if (p >= NPART)
        return 0;
    if (eng_arena_own[p] != ENGI_PHYS + 1u || phys_lay[p] != big + 1u)
        return 1;
    for (i = 0; i < phys_poly(t) && (i + 1u) * sz <= sizeof eng_arena[0]; i++)   /* (LIVEnPERF 2.0, QA QF-59: the slots
                                                         * the arena's layout holds, not MODEL's new voice count) */
        if (t->v[i].active && ((const phys_slot_t *)(a + i * sz))->model != md)
            return 1;
    return 0;
}
#if FELUCCA_SLICE
#pragma clang section text=".text.lnp_b"
#include "eng_slice.c"
#pragma clang section text=""
#endif

/* (LIVEnPERF 1.1, Jim 2026-12-11) retired engines: DIGITAL (1), TRIO (6: in CHIP) and GRAIN (8). The stores keep
 * engine numbers, so their places stay, empty: never offered (eng_retired), a sound that names one comes in as the
 * nearest engine (eng_migrate) */
/* (TRIO's place keeps ENG_TRIO, never offered: a TRIO sound loads as it was, then lnp_parts.c lnp_retired makes it
 * CHIP's; DIGITAL's and GRAIN's are silent: their sounds become the nearest preset) */
static void retired_note_on(track_t *t, voice_t *v) { (void)t; v->active = 0; }
static void retired_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t, (void)out, (void)n, (void)m;
    v->active = 0;
}
static const preset_t RETIRED_PRESET[1] = {{"-", {0}, {0, 0, 127, 0}, 0, 0}};
static const engine_t ENG_RETIRED = {
    "-", {"-", "-"},
    {{"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
     {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    RETIRED_PRESET, 1, -1, retired_note_on, retired_render, 0x8410, {P_LEVEL, P_LEVEL, P_LEVEL, P_LEVEL},
};   /* (one empty preset: a part on it until lnp_retired never divides by 0 presets) */
#if !LNP_OPS4                     /* (2.7: OPS4 retired; its place stays) */
#define ENG_OPS4 ENG_RETIRED
#endif
#if !LNP_CHIP                     /* (2.7: CHIP and its TRIO retired; their places stay) */
#define ENG_CHIP ENG_RETIRED
#define ENG_TRIO ENG_RETIRED
#endif
static const engine_t *const ENGINES[NENGINES] = {&ENG_ANALOG, &ENG_RETIRED, &ENG_PHASE, &ENG_CHIP, &ENG_SAMPLE,
                                                    &ENG_FORMANT, &ENG_TRIO, &ENG_DRAWBAR,   /* 7: ENGI_DRAWBAR (eng_drawbar.c) */
                                                    &ENG_RETIRED,
                                                    &ENG_FM6,    /* 9 (ENGI_FM6): always; SLICE after it (core.h) */
                                                    &ENG_PHYS, &ENG_NOISE,
                                                    &ENG_LADDER, /* 12 (ENGI_LADDER, LIVEnPERF 1.1) */
                                                    &ENG_POLYMOD, &ENG_DCO, &ENG_ACID, &ENG_STRINGS, &ENG_TINE, &ENG_CLAV,   /* 13 .. 18 */
                                                    &ENG_OPS4,   /* 19 (ENGI_OPS4, after 1.2.3) */
#if FELUCCA_SLICE
                                                    &ENG_SLICE,  /* 20 (ENGI_SLICE) */
#else
                                                    &ENG_RETIRED,
#endif
                                                    &ENG_WAVE, &ENG_SUPERSAW,   /* 21, 22 (after 1.2.3) */
                                                    &ENG_LA, &ENG_REED, &ENG_BLADE,   /* 23 .. 25 (after 1.3) */
#if LNP_CUERPO
                                                    &ENG_CUERPO,   /* 26 (2.1 prototype) */
#else
                                                    &ENG_RETIRED,
#endif
#if LNP_JU8
                                                    &ENG_JU8,   /* 27 (2.6) */
#else
                                                    &ENG_RETIRED,
#endif
#if LNP_OBX
                                                    &ENG_OBX,   /* 28 (2.6) */
#else
                                                    &ENG_RETIRED,
#endif
#if LNP_FISA
                                                    &ENG_FISA,   /* 29 (2.6; eng_drawbar.c) */
#else
                                                    &ENG_RETIRED,
#endif
};
_Static_assert(ENGI_FM6 == 9u, "ENGINES[ENGI_FM6] is FM6");
_Static_assert(ENGI_DIGITAL == 1u && ENGI_CHIP == 3u && ENGI_SAMPLE == 4u && ENGI_TRIO == 6u && ENGI_GRAIN == 8u && ENGI_PHYS == 10u && ENGI_NOISE == 11u && ENGI_LADDER == 12u && ENGI_POLYMOD == 13u &&
               ENGI_DCO == 14u && ENGI_ACID == 15u && ENGI_STRINGS == 16u && ENGI_TINE == 17u && ENGI_CLAV == 18u &&
               ENGI_OPS4 == 19u && ENGI_SLICE == 20u && ENGI_WAVE == 21u && ENGI_SUPERSAW == 22u &&
               ENGI_LA == 23u && ENGI_REED == 24u && ENGI_BLADE == 25u, "ENGINES[] order");

/* (LIVEnPERF 1.1) the engine a retired one's sounds go to: DIGITAL FM6, TRIO CHIP, GRAIN SAMPLE (Jim 2026-12-11) */
static uint32_t eng_live(uint32_t e)
{
    e %= NENGINES;
    if (!LNP_CHIP && (e == ENGI_CHIP || e == ENGI_TRIO))   /* (2.7: CHIP's go to ANALOG, the nearest) */
        return 0u;
    if (!LNP_OPS4 && e == ENGI_OPS4)                     /* (2.7: OPS4's to J-DX7) */
        return ENGI_FM6;
    return e == ENGI_DIGITAL ? ENGI_FM6 : e == ENGI_TRIO ? ENGI_CHIP : e == ENGI_GRAIN ? ENGI_SAMPLE :
           ENG_LACK(e) ? ENGI_PHYS : e;   /* (REZO's number, never published) */
}

/* a USER sound of a retired engine: the preset of eng_live's it becomes: its first; (2.7) CHIP's: ANALOG's INIT, a
 * plain saw (its first is a kick's bass) */
#if LNP_CHIP
#define LNP_LIVE_P(e) 0u
#else
#define LNP_LIVE_P(e) ((e) == ENGI_CHIP || (e) == ENGI_TRIO ? (uint32_t)(sizeof ANALOG_PRESETS / sizeof ANALOG_PRESETS[0]) - 1u : 0u)
#endif
/* (2.6, UX, Jim 2026-12-23) the engines in the order the player meets them: ENGINE of ALL PRESETS, NEW PRESET, VELO, and
 * each kind's rows: the classic synths, the keys, the digital ones, the rest. The numbers stay (stored) */
static const uint8_t ENG_ORDER[] = {
    ENGI_LADDER, ENGI_POLYMOD, ENGI_OBX, ENGI_JU8, ENGI_DCO, ENGI_BLADE, ENGI_DRAWBAR, ENGI_FISA, ENGI_FM6, 2u /* PHASE */,
    0u /* ANALOG */, ENGI_SUPERSAW, ENGI_ACID, ENGI_STRINGS, ENGI_TINE, ENGI_CLAV, ENGI_REED,
#if LNP_OPS4
    ENGI_OPS4,
#endif
    ENGI_WAVE, ENGI_LA,
#if LNP_CHIP
    ENGI_CHIP,
#endif
    ENGI_PHYS, 5u /* VOICE */, ENGI_SAMPLE, ENGI_SLICE, ENGI_NOISE, ENGI_CUERPO};
#define NORDER ((uint32_t)(sizeof ENG_ORDER / sizeof ENG_ORDER[0]))
static uint32_t eng_ord(uint32_t e)                 /* its place there (a retired one: past the end) */
{
    uint32_t i = 0;
    while (i < NORDER && ENG_ORDER[i] != e)
        i++;
    return i;
}
/* the engine after place i (d 1) or before it (-1) that is offered: its place; NORDER: none that way */
static uint32_t eng_ord_next(int32_t i, int32_t d)
{
    for (i += d; i >= 0 && i < (int32_t)NORDER; i += d)
        if (!ENG_HIDDEN(ENG_ORDER[i]))
            return (uint32_t)i;
    return NORDER;
}

/* every factory sound as loud as the others: a level trim per preset, 1/2 dB, measured on a phrase
 * that fits the sound (tools/level_presets.py writes preset_trim.h); a track keeps it in P_ED_FX */
#include "preset_trim.h"
/* (2.6) engine e's own value P_X0 + i (names 0, a range of nothing: it has none there) */
static const param_desc_t *eng_x(const engine_t *e, uint32_t i)
{
    static const param_desc_t NONE = {"-", F_INT, 0, 0, 0, 0, 0};
    return i < e->xn && e->xedit[i].label ? &e->xedit[i] : &NONE;
}
/* (2.6) preset pi of engine e: its own values P_X0.. -> v[P_X0..] (0 for an engine with none) */
static void preset_x(int16_t *v, uint32_t e, uint32_t pi)
{
    const engine_t *en = ENGINES[e % NENGINES];
    uint32_t i;
    for (i = 0; i < NPX; i++)
        v[P_X0 + i] = (int16_t)(en->xpre && pi < en->npresets && i < (en->xpw ? en->xpw : en->xn) ?
                                en->xpre[pi * (en->xpw ? en->xpw : en->xn) + i] : eng_x(en, i)->def);
}
static int16_t preset_trim(uint32_t e, uint32_t pi)
{
    return e < PT_ENGINES && pi < PT_MAX ? PRESET_TRIM[e][pi] : 0;
}
