/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition)
 * Derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield
 * J-106 (JUNO, engine 13): Jr-106's voice, chorus, envelope and LFO, shared with LIVEnPERF (shared/engines/je_106.c,
 * je_106_chorus.h, je_106_tables.h: the sound and its sources are described there), as the Yei has them: the pages, the
 * 256 patches (juno_patches.h) and their levels (juno_levels.h).
 * voice.c makes the envelope, the LFO and m->cutoff (juno_env, juno_lfo_*, juno_cut_mod), fx.c runs the chorus on the
 * part's sum (juno_chorus). On a JUNO track CHO is an OFF / I / II / I+II selector (JUNO_CHO).
 * P_ED_FX is the patch's model: bit 0 the Juno-60 (the C / D patches: its resonance, VCA and release curves), bit 1 the
 * service manual's law. ATK DEC REL, the LFO's RATE and DELAY are the 106's sliders with P_ED_FX 2 (juno_native); what was
 * saved before Yei 0.6.4 (0) and the Juno-60's patches keep Felucca's envelope and LFO, their values being times; so do
 * ENV SYNC and LFO SYNC */
#define JUNO_WAVE P_E0
#define JUNO_PWM P_E1
#define JUNO_SUB P_E2
#define JUNO_NOISE P_E3
#define JUNO_CUTF P_E4
#define JUNO_RES P_E5
#define JUNO_HPF P_E6
#define JUNO_KYBD P_E7
#define JUNO_VCA P_FTYPE                              /* 0 ENV, 1 GATE (jr106.c, the ENV/GATE pad) */
#define JUNO_MODEL(p) ((p)[P_ED_FX])
#define JUNO_MEM(t) juno_mem(t)
static inline void *juno_mem(const track_t *t);
#include JE_SRC(je_106.c)
static juno_part_t juno_part[NTRK] __attribute__((section(".pool")));
static inline void *juno_mem(const track_t *t) { return &juno_part[(uint32_t)(t - trk) % NTRK]; }

static int juno_native(const track_t *t) { return t->engine == ENGI_JUNO && t->p[P_ED_FX] == 2; }
static int32_t juno_pwm_lfo(const track_t *t) { return juno_native(t) ? JLOOP(t)->pwm >> 8 : t->lfo_val; }

static const char *const N_JUNO_WAVE[] = {"SAW", "PLS", "S+P", "OFF"};
static const char *const N_JUNO_HPF[] = {"0", "1", "2", "3"};
/* CHO (the chorus send) of a JUNO track: the 106's chorus buttons (params.c track_desc, fx.c mix_part) */
static const char *const N_JUNO_CHO[] = {"OFF", "I", "II", "I+II"};
static const param_desc_t JUNO_CHO = {"CHO", F_ENUM, 0, 3, 0, N_JUNO_CHO, 0};
/* YEI-P-10: the LFO's depth to the VCF and the pulse width's ENV / LFO depths reach +64 here (B27, B32, B76: VCF LFO
 * 64; C18: P_ED_SHP 64, juno_patches.h): a JUNO track's range is -64..64 (params.c juno_desc: track_desc,
 * param_desc_of), so a load, a save, a project and the knobs keep 64 as it is (the sound unchanged; before: 63 after
 * a save) */
static const param_desc_t JUNO_LD64[3] = {{"FLT", F_BIPCT, -64, 64, 0, 0, 0}, {"SHP", F_BIPCT, -64, 64, 0, 0, 0},
                                          {"SHP", F_BIPCT, -64, 64, 0, 0, 0}};
static const param_desc_t *juno_desc(uint32_t id)   /* 0: the common one */
{
    return id == P_LD_FLT ? &JUNO_LD64[0] : id == P_LD_SHP ? &JUNO_LD64[1] : id == P_ED_SHP ? &JUNO_LD64[2] : 0;
}

/* the patches: 256, A/B the Juno-106's factory set, C/D the Juno-60's (juno_patches.h, made by gen_patches.cpp from
 * the KR-106's presets). preset_t holds what Felucca already loads (ui.c apply_preset_to); juno_x_t the rest, set by
 * juno_patch_x at the end of the load */
typedef struct {
    uint8_t lrate, lfade, ldpit, ldflt, ldshp, edshp, level;
    int8_t trans;
    uint8_t vca;
} juno_x_t;
#include "juno_patches.h"
#if YEI
#include "juno_levels.h"        /* (0.6) JUNO_LV: LEVEL steps a patch, on top of its own (tools/yei_levels.py) */
#endif

static void juno_patch_x(track_t *t, uint32_t pi)
{
    const juno_x_t *x = &JUNO_X[pi % 256u];
    t->p[P_LRATE] = x->lrate;
    t->p[P_LFADE] = x->lfade;
    t->p[P_LWAVE] = 1;                                  /* the Juno's LFO: a triangle */
    t->p[P_LD_PIT] = x->ldpit;
    t->p[P_LD_FLT] = x->ldflt;
    t->p[P_LD_SHP] = x->ldshp;
    t->p[P_ED_SHP] = x->edshp;
    t->p[P_ED_PIT] = 0;
    t->p[P_LD_AMP] = 0;
#if YEI
    t->p[P_LEVEL] = (int16_t)clamp(x->level + JUNO_LV[pi % 256u], 1, 127);
#else
    t->p[P_LEVEL] = x->level;
#endif
    t->p[P_TRANS] = x->trans;
    t->p[P_FTYPE] = x->vca;
    t->p[P_GLIDE] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_LTRIG] = 1;                                  /* the Juno's LFO runs free: a key starts its DELAY, not the wave */
    t->p[P_ED_FX] = pi % 256u >= 128u ? 3 : 2;          /* the model (P_ED_FX, unused by Felucca: kept by a U slot): bit 0
                                                         * the Juno-60 (its resonance, VCA and release curves); bit 1 (Yei
                                                         * 0.6.4) the service manual's LFO depths and noise, and for the
                                                         * 106 its own envelope and LFO (juno_native). What was saved
                                                         * before has no bit 1 and sounds as it did */
}

static const engine_t ENG_JUNO = {
    .name = YEI ? "J-106" : "JUNO",   /* Yei Edition: no trademark on screen (menus, INFO, auto names); ENGI_JUNO stays */
    .page_title = {"DCO", "VCF"},
    .edit = {
        {"WAVE", F_ENUM, 0, 3, 0, N_JUNO_WAVE, 0},
        {"PWM", F_PCT, 0, 127, 0, 0, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 80, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
        {"HPF", F_ENUM, 0, 3, 1, N_JUNO_HPF, 0},
        {"KYBD", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = JUNO_PRESETS,
    .npresets = 256,
    .note_on = juno_note_on,
    .render = juno_render,
    .amp = juno_amp,
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .poly = 6,                   /* six voices, as the Juno-106 */
    .keep = 0xF3,                /* the integrators and the HPF (s[3], its remainder, restarts at 0: under a step) */
};
