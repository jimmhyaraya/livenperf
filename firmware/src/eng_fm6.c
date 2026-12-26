/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* J-DX7 (engine 9, FM6 up to 2.5): six-operator FM, the engine shared with the J Edition (shared/engines/je_dx7.c). Here:
 * where LIVEnPERF's patches come from, and how its values name the engine's.
 *
 * A part's patch comes from a PTCH slot: F1..F8 the factory's, B1..B27 the patch bank in flash (fm6_bank.c, imported
 * voices), F9..F16 (2.6, after the bank: PTCH is never renumbered). A USER sound keeps PTCH and the macros, not the
 * patch. A patch the web editor sent is the part's own until it loads another; "Store in bank" keeps it.
 * ALG and FB are the values themselves (2.6): a patch put in from PTCH or the editor brings its own. DX7_X_ALG, DX7_X_FB
 * keep the bank patch's they were set with: another voice stored in that slot later brings its own to the sounds that
 * had not changed them (fm6_relink). ALG 0 is a sound of before 2.6 (PAT), or one made from the defaults (the web app). */
#define DX7_ALG P_E0
#define DX7_FB P_E1
#define DX7_MLVL P_E2
#define DX7_MRAT P_E3
#define DX7_MEG P_E4
#define DX7_VMOD P_E5
#define DX7_DTUN P_E6
#define DX7_OFF P_X12            /* the operators off; EDIT 3 shows one: */
#define DX7_X_OP P_X0            /* which (1..6) */
#define DX7_X_ON P_X1            /* it, on or off (fm6_ops) */
#define DX7_X_ALG P_X13          /* the bank patch's ALG (1..32), FB + 1; 0: not a bank's */
#define DX7_X_FB P_X14
#define FM6_POLY 6               /* engine_t.poly */
#define DX7_POLY FM6_POLY
#define DX7_NT NPART
#define DX7_MEM(t) ((fm6_part_t *)eng_arena_of(t, ENGI_FM6))
#define DX7_BUS(t, out) ((out) == cv_buf ? cv_aux : DX7_MEM(t)->bus)   /* (core 1's voices: voice.c cv_go) */
#ifndef DX7_UNI_K
#define DX7_UNI_K (VOICE_FS * 2 / 5)
#endif
/* Jim 2026-12-12 (tools/velocity_engines.py: 2.4 dB from 40 to 127 against ~17 for the other engines): 5 ~17 dB, as the
 * SMK-37's velocity squared; 3 ~10 dB, the FM-1's linear */
#ifndef DX7_KVS_MIN
#if defined(LNP_VEL_SMK) ? LNP_VEL_SMK : BOARD_SMK37
#define DX7_KVS_MIN 5
#else
#define DX7_KVS_MIN 3
#endif
#endif
#ifndef DX7_DECLICK
#define DX7_DECLICK 1
#endif
#define DX7_SPREAD 1
static uint32_t trk_nvoice(const track_t *t);            /* voice.c */
static uint32_t fm6_vel(const track_t *t, const voice_t *v)   /* (mono_play: UNISON's voices hold a share) */
{
    uint32_t nv = t->p[P_VOICE] == V_UNISON ? trk_nvoice(t) : 1u, x = v->vel;
    x = nv >= NVOICE ? (x * 100u + 35u) / 36u : nv > 1u ? x * 2u : x;
    return x > 127u ? 127u : x;
}
#ifndef DX7_VEL
#define DX7_VEL(t, v) fm6_vel(t, v)
#endif
#define DX7_AT_SHP(m) ((m)->at_shp)      /* AFTERTOUCH > SHAPE moves the feedback, as before */
#include "../../shared/engines/je_dx7.c"
#include "../../shared/engines/je_dx7_voices.h"
#include "felucca_fm6.h"         /* tools/gen_fm6_patches.py: FM6_INIT, FM6_FACTORY[] */

#define FM6_BANK_N 27u           /* patch bank slots (fm6_bank.c) */
static const uint8_t FM6_FACTORY2[][FM6_PACKED] = {      /* F9.. */
    DX7V_CRYSTAL_EP, DX7V_SLAP_BASS, DX7V_FRETLESS, DX7V_VIBES, DX7V_STEEL_DRUM, DX7V_FLUTE, DX7V_HARMONICA, DX7V_CHOIR_AAH,
};
#define FM6_F2 (FM6_NFACTORY + FM6_BANK_N)               /* PTCH of F9 */
#define FM6_NSLOT (FM6_F2 + NELEM(FM6_FACTORY2))         /* PTCH: F1..F8, B1..B27, F9..F16 */

static uint8_t fm6_slot[NPART];                  /* the PTCH value last loaded (main loop); 0xFF = none */
static uint8_t fm6_opv[NPART];                   /* the operator EDIT 3 shows, 0: not yet (fm6_ops) */
static uint8_t fm6_offv[NPART];                  /* DX7_OFF as EDIT 3 last saw it */

/* ---------------------------------------------------- the track's patch --- */
/* the patch bank (fm6_bank.c sets it with FELUCCA_FLASH): slot k's packed record -> pk, 0 = got it */
static int (*fm6_bank_read)(uint32_t k, uint8_t *pk);

/* PTCH value s -> its packed record (an empty bank slot: the init voice) */
static void fm6_slot_get(uint32_t s, uint8_t *pk)
{
    if (s < FM6_NFACTORY)
        memcpy(pk, FM6_FACTORY[s], FM6_PACKED);
    else if (s >= FM6_F2 && s < FM6_NSLOT)
        memcpy(pk, FM6_FACTORY2[s - FM6_F2], FM6_PACKED);
    else if (s >= FM6_NSLOT || !fm6_bank_read || fm6_bank_read(s - FM6_NFACTORY, pk))
        memcpy(pk, FM6_INIT, FM6_PACKED);
}

static void fm6_load_slot(uint32_t tr, uint32_t s)
{
    uint8_t pk[FM6_PACKED], v[FP_SIZE + 1u];
    if (tr >= NPART)
        return;
    fm6_slot_get(s, pk);
    fm6_unpack(pk, v);
    fm6_set_patch(tr, v);
    fm6_slot[tr] = (uint8_t)s;
}

/* (2.6) the sound p (P_NALL values) against its PTCH's patch as it is now: ALG and FB still the bank voice's it was made
 * with follow the slot's; ALG 0 (2.5's PAT, FB an offset; nothing of its own): the engine's values, engine_t.from25 */
static void fm6_relink(int16_t *p)
{
    uint8_t pk[FM6_PACKED];
    int32_t s = clamp(p[P_E7], 0, (int32_t)FM6_NSLOT - 1), alg, fb, bank = s >= (int32_t)FM6_NFACTORY && s < (int32_t)FM6_F2;
    fm6_slot_get((uint32_t)s, pk);
    alg = (pk[110] & 31) + 1, fb = pk[111] & 7;
    if (p[DX7_ALG] < 1 || p[DX7_ALG] > 32) {
        p[DX7_ALG] = (int16_t)alg;
        p[DX7_FB] = (int16_t)clamp(fb + p[DX7_FB], 0, 7);
        p[P_ATK] = 0, p[P_DEC] = p[P_SUS] = p[P_REL] = 64;   /* (they did nothing) */
        p[P_ESYNC] = p[P_ED_FLT] = p[P_ED_SHP] = 0;
        p[P_LD_SHP] = 0;                                /* (it moved the feedback; a vibrato now) */
        p[DX7_OFF] = 0;
    } else {
        if (p[DX7_X_ALG] && p[DX7_ALG] == p[DX7_X_ALG])
            p[DX7_ALG] = (int16_t)alg;
        if (p[DX7_X_FB] && p[DX7_FB] == p[DX7_X_FB] - 1)
            p[DX7_FB] = (int16_t)fb;
    }
    p[DX7_X_ALG] = (int16_t)(bank ? alg : 0);
    p[DX7_X_FB] = (int16_t)(bank ? fb + 1 : 0);
}
UI_SMALL static void fm6_from25(int16_t *p)               /* a USER sound of before 2.6: its FB an offset whatever its ALG */
{
    int32_t alg = p[DX7_ALG];
    p[DX7_ALG] = 0;
    fm6_relink(p);
    if (alg >= 1 && alg <= 32)
        p[DX7_ALG] = (int16_t)alg;
}

/* a patch put into part tr from outside a sound (PTCH turned, the editor): ALG and FB are its own */
static void fm6_own(uint32_t tr, int own)        /* own: the editor's, not the slot's */
{
    int16_t *p = trk[tr % NPART].p;
    int32_t alg = (fm6_patch[tr % NPART][FP_ALG] & 31) + 1, fb = fm6_patch[tr % NPART][FP_FB] & 7,
            bank = own || (p[P_E7] >= (int32_t)FM6_NFACTORY && p[P_E7] < (int32_t)FM6_F2);
    fm1_irq_off();
    p[DX7_ALG] = (int16_t)alg, p[DX7_FB] = (int16_t)fb;
    p[DX7_X_ALG] = (int16_t)(bank ? alg : 0), p[DX7_X_FB] = (int16_t)(bank ? fb + 1 : 0);
    fm1_irq_on();
}

/* a sound load put a PTCH value in (a preset, a user preset, a project, an engine change): its patch */
static uint8_t fm6_pend;                            /* (2.6) bit per part: a preset's patch waiting for the fade */
static void fm6_track_loaded(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr < NPART && t->eng_req == ENGI_FM6) {
        uint32_t i, any = 0;
        fm6_relink(trk[tr].p);
        fm6_opv[tr] = 0;
        for (i = 0; i < NVOICE; i++)
            any |= t->v[i].active;
        if (any && (t->pold || t->xf_on)) {             /* the old sound still fading out (voice.c sound_change): */
            fm6_pend |= (uint8_t)(1u << tr);           /* its patch stays until then (fm6_poll; engine_block holds */
            return;                                     /* the new notes for it) */
        }
        fm6_load_slot(tr, (uint32_t)clamp(t->p[P_E7], 0, FM6_NSLOT - 1));
    }
}

/* power-on: every part the init voice */
static void fm6_init(void)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t tr;
    fm6_unpack(FM6_INIT, v);
    for (tr = 0; tr < NPART; tr++) {
        fm6_set_patch(tr, v);
        fm6_slot[tr] = 0xFFu;
    }
}

/* EDIT 3 (UX): KNOB 1 the operator, KNOB 2 it on or off, a view of DX7_OFF */
static void fm6_ops(uint32_t tr)
{
    int16_t *p = trk[tr].p;
    uint32_t op = (uint32_t)clamp(p[DX7_X_OP], 1, 6), bit = 1u << (op - 1u);
    if (fm6_opv[tr] != op || fm6_offv[tr] != (uint8_t)p[DX7_OFF]) {   /* (or OFF itself written: the editor, a lock) */
        fm6_offv[tr] = (uint8_t)p[DX7_OFF];
        fm6_opv[tr] = (uint8_t)op;
        p[DX7_X_OP] = (int16_t)op;
        p[DX7_X_ON] = (int16_t)!((uint32_t)p[DX7_OFF] & bit);
    } else if (!p[DX7_X_ON] != !!((uint32_t)p[DX7_OFF] & bit)) {
        p[DX7_OFF] = (int16_t)(p[DX7_OFF] ^ (int32_t)bit);
        fm6_offv[tr] = (uint8_t)p[DX7_OFF];
    }
}
/* (lnp_parts.c lnp_snd_edited) what EDIT 3 looks at is no edit: DX7_OFF is */
static int fm6_view(const track_t *t, uint32_t i) { return t->eng_req == ENGI_FM6 && (i == DX7_X_OP || i == DX7_X_ON); }

/* main loop: PTCH turned (a knob, the editor, MIDI, a lock) -> that patch */
static void fm6_poll(void)
{
    uint32_t tr;
    for (tr = 0; tr < NPART; tr++) {
        if ((trk[tr].pold || trk[tr].xf_on) && !(trk[tr].xf_on && !trk[tr].xf))
            continue;                                   /* (a fade under way: the patch after it; faded out, the
                                                         * notes wait for it: voice.c engine_block) */
        if (trk[tr].eng_req == ENGI_FM6) {
            uint32_t was = fm6_slot[tr], pend = (fm6_pend >> tr) & 1u;
            if (pend || trk[tr].p[P_E7] != (int32_t)was) {
                fm6_load_slot(tr, (uint32_t)clamp(trk[tr].p[P_E7], 0, FM6_NSLOT - 1));
                if (was == 0xFFu && !pend)              /* (another voice stored in its bank slot) */
                    fm6_relink(trk[tr].p);
                else if (!pend)
                    fm6_own(tr, 0);
            }
            fm6_ops(tr);
        }
        fm6_pend &= (uint8_t)~(1u << tr);
    }
}

/* --------------------------------------------------------- the engine --- */
/* (names: a change of ALG goes through voice.c's PE_DIP, no click) */
static const char *const N_FM6_ALG[] = {"PAT", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                        "14", "15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25",
                                        "26", "27", "28", "29", "30", "31", "32", 0};
static const char *const N_FM6_PATCH[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "B1", "B2", "B3", "B4",
                                          "B5", "B6", "B7", "B8", "B9", "B10", "B11", "B12", "B13", "B14", "B15",
                                          "B16", "B17", "B18", "B19", "B20", "B21", "B22", "B23", "B24", "B25",
                                          "B26", "B27", "F9", "F10", "F11", "F12", "F13", "F14", "F15", "F16", 0};
_Static_assert(NELEM(N_FM6_PATCH) == FM6_NSLOT + 1u, "a PTCH name per slot");

/* the knob: 1..32 (0, "as the patch", only in what is stored: fm6_relink) */
static const param_desc_t *fm6_desc(const track_t *t, uint32_t k)
{
    static const param_desc_t ALG = {"ALG", F_INT, 1, 32, 1, N_FM6_ALG + 1, 0};
    (void)t;
    return k ? 0 : &ALG;
}
/* the common values as this engine means them: ENV from the voice's own (0 % DEC SUS REL: as the voice has them), LFO > SHP
 * the vibrato; the ADSR moves nothing else */
static const param_desc_t *fm6_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t D[] = {{"ATK", F_PCT, 0, 127, 0, 0, 0}, {"DEC", F_BIPCT, 0, 127, 64, 0, 0},
                                     {"SUS", F_BIPCT, 0, 127, 64, 0, 0}, {"REL", F_BIPCT, 0, 127, 64, 0, 0},
                                     {"VIB", F_BIPCT, -64, 63, 0, 0, 0}, {"--", F_INT, 0, 0, 0, 0, 0}};
    (void)t;
    return id >= P_ATK && id <= P_REL ? &D[id - P_ATK] : id == P_LD_SHP ? &D[4] :
           id == P_ED_FLT || id == P_ED_SHP || id == P_ESYNC ? &D[5] : 0;
}
enum { FM6_NX = 15 };                 /* how many P_X it has */
static const param_desc_t FM6_X[FM6_NX] = {
    [0] = {"OP", F_INT, 1, 6, 1, 0, 0},
    [1] = {"ON/OFF", F_ONOFF, 0, 1, 1, 0, 0},
    [12] = {"OFF", F_INT, 0, 63, 0, 0, 0},
    [13] = {"ALG0", F_INT, 0, 32, 0, 0, 0},
    [14] = {"FB0", F_INT, 0, 8, 0, 0, 0},
};
/* where a USER record keeps P_X12..: the places of P_X4..11, which this engine has not; P_X20.. (none) in ANALOG's TYPE */
static const uint8_t FM6_XAT[12] = {P_SDIV, P_SSWING, P_SGATE, P_CHORD, P_TFLT, P_STRUM, P_VLEAD, P_MUTE,
                                    P_FTYPE, P_FTYPE, P_FTYPE, P_FTYPE};

/* {ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN, PTCH}: the factory patch as it is (its ALG and FB: tests/shared_dx7_test.c), DTUN
 * on the pad. Names as ui.c BANK[] lists them (by kind). From the ninth: the J Edition's */
#define FE {0, 64, 64, 64}
static const preset_t FM6_PRESETS[] = {
    {"TINE EP", {5, 3, 0, 0, 0, 0, 0, 0}, FE, 0, 0, FX(0, 45, 6, 5)},
    {"GLASS BELL", {5, 0, 0, 0, 0, 0, 0, 1}, FE, 0, 0, FX(0, 10, 9, 12)},
    {"ROUND BASS", {5, 0, 0, 0, 0, 0, 0, 2}, FE, 0, 1, FX(0, 0, 0, 0)},
    {"BRASS SECT", {5, 5, 0, 0, 0, 0, 0, 3}, FE, 0, 0, FX(0, 25, 0, 6)},
    {"SOFT PAD", {5, 2, 0, 0, 0, 0, 30, 4}, FE, 0, 0, FX(0, 60, 9, 12)},
    {"WOOD BARS", {5, 0, 0, 0, 0, 0, 0, 5}, FE, 0, 0, FX(0, 0, 6, 5)},
    {"DRAWBARS", {32, 0, 0, 0, 0, 0, 0, 6}, FE, 0, 0, FX(10, 40, 0, 5)},
    {"NYLON PICK", {5, 0, 0, 0, 0, 0, 0, 7}, FE, 0, 0, FX(0, 20, 12, 5)},
    {"CRYSTAL EP", {5, 2, 0, 0, 0, 0, 0, 35}, FE, 0, 0, FX(0, 45, 0, 0)},
    {"FM SLAP", {3, 4, 0, 0, 0, 0, 0, 36}, FE, 0, 0, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
    {"FRETLESS", {5, 0, 0, 0, 0, 0, 0, 37}, FE, 0, 1, FX(0, 0, 0, 0),
     XP(P_TRANS + 1, -12, P_GLIDE + 1, 40, P_LD_SHP + 1, 4, P_LFADE + 1, 84)},
    {"FM VIBES", {5, 0, 0, 0, 0, 0, 0, 38}, FE, 0, 0, FX(0, 0, 0, 8), XP(P_LD_AMP + 1, 36, P_LRATE + 1, 88)},
    {"STEEL DRUM", {5, 2, 0, 0, 0, 0, 0, 39}, FE, 0, 0, FX(0, 20, 0, 8)},
    {"FLUTE", {5, 7, 0, 0, 0, 0, 0, 40}, FE, 0, 0, FX(0, 0, 0, 8), XP(P_LD_SHP + 1, 4, P_LRATE + 1, 88, P_LFADE + 1, 90)},
    {"FM HARP", {5, 6, 0, 0, 0, 0, 0, 41}, FE, 0, 0, FX(0, 0, 0, 6), XP(P_LD_SHP + 1, 5, P_LRATE + 1, 90, P_LFADE + 1, 82)},
    {"FM CHOIR", {5, 5, 0, 0, 0, 0, 10, 42}, FE, 0, 0, FX(0, 60, 0, 10),
     XP(P_LD_SHP + 1, 4, P_LRATE + 1, 88, P_LFADE + 1, 86)},
};
#undef FE

/* (2.7) the panel, from the shared list (lnp_panel.h) */
#define DX7_PATCH P_E7
static const synpanel_t FM6_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_dx7_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_FM6 = {
    "J-DX7", {"ALG", "PATCH"},                           /* (EDIT 3 is OPS) */
    {
        {"ALG", F_INT, 0, 32, 0, N_FM6_ALG, 0},
        {"FB", F_INT, 0, 7, 0, 0, 0},
        {"MLVL", F_BIPCT, -64, 63, 0, 0, 0},
        {"MRAT", F_INT, -16, 16, 0, 0, 0},
        {"MEG", F_BIPCT, -64, 63, 0, 0, 0},
        {"VMOD", F_INT, -7, 7, 0, 0, 0},
        {"DTUN", F_PCT, 0, 127, 0, 0, 0},
        {"PTCH", F_INT, 0, FM6_NSLOT - 1, 0, N_FM6_PATCH, 0},
    },
    FM6_PRESETS, NELEM(FM6_PRESETS), -1, fm6_note_on, fm6_render,
    0x4E99, {P_E2, P_E3, P_E4, P_E7}, FM6_POLY, 0, fm6_desc, fm6_block,
    .ownenv = 1, .done = fm6_done,
    .xedit = FM6_X, .xn = FM6_NX, .from25 = fm6_from25, .xtitle = {"OPS"}, .cdesc = fm6_cdesc, .xat = FM6_XAT,
    .panel = &FM6_PANEL,
};
