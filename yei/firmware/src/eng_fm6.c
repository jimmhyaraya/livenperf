/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition) */
/* FM6, on screen J-DX7: six-operator FM, the engine shared with LIVEnPERF (shared/engines/je_dx7.c; msfa, Dexed's core,
 * Apache-2.0: je_dx7_core.c). Here: where the engine's values are, where a track's patch comes from (SLOT, the flash
 * bank, the editor), its presets. The other builds have Felucca's own FM6 (eng_fm6_fel.c).
 *
 * The patch is the sound: every track has one (fm6_patch, the generic 155-byte single-voice layout). It is edited in the
 * web editor (EDITOR_PROTOCOL.md FM6_*: a .syx voice sent to a track), loaded from the factory slots, and saved inside
 * projects (FUN8) and user presets (up_fm6.c). Whatever is loaded becomes the track's patch.
 *   ALG, FB  the algorithm (1..32) and the feedback (0..7) themselves: a preset holds its patch's; a voice the editor
 *         sends to a track, or a SLOT turned, brings its own (fm6_yei_own)
 *   MLVL MRAT MEG DTUN  TIMBRE, MOD RATIO, MOD TIME, DETUNE on the panel (yei_panels_dx7.c)
 *   SLOT  F1..F64 load a factory patch (the panel never shows it); OWN (64) is the track's own patch: what a project, a
 *         user preset or the editor put there. A load shows F n when the patch is that factory one unchanged, else OWN
 *         (fm6_adopt). B1..B32 after it (1.4.1) load a voice of the 32-voice bank in flash (fm6_vbank.c) as F n do; a
 *         bank slot without a voice is skipped by the knob (params.c enum_step) and refused anywhere else (fm6_poll).
 *         Turning SLOT from OWN to F n / B n keeps the own patch aside; back to OWN brings it back (fm6_poll).
 *         A stored value is never a bank slot: projects, user presets and motion load it as OWN (params.c param_fit), and
 *         the patch comes with the project / the record. So a project or a preset made with a bank voice sounds the same
 *         after the bank is replaced
 *   P_ED_FX  (unused by Felucca, as J-MINI's PW) the operators switched off, bit n - 1 = operator n (the OP pads)
 *   velocity: the voice's (v->vel: through the synth's VELOCITY curve, yei_velo.h), not the key's
 * Eight voices (NVOICE); the level of each preset and the rest of its sound (LFO, glide ..: DX7_LV, DX7_X) are set
 * with its patch (fm6_track_loaded). voice.c smooths what a restart or another algorithm or feedback steps. */
#define ENGI_FM6 12u             /* engines.c ENGINES[] (append-only) */
#if YEI_LEAN
#define DX7_ALG P_E0
#define DX7_FB P_E1
#define DX7_MLVL P_E2
#define DX7_MRAT P_E3
#define DX7_MEG P_E4
#define DX7_VMOD P_E5
#define DX7_DTUN P_E6
#define DX7_OFF P_ED_FX
#define FM6_POLY 8               /* engine_t.poly: every voice of the part */
#define DX7_POLY FM6_POLY
#define DX7_NT NTRK
#define DX7_MEM(t) ((fm6_part_t *)ENG_MEM((t) - trk))
#define DX7_UNI_K (VOICE_FS * 7 / 20)                    /* (eight voices in unison ~ one) */
#define DX7_HOLD(t) snd_pend(t)                          /* (a sound load: the old patch plays until it has faded) */
#define DX7_MW(t) ((t)->mw)
#define DX7_VEL(t, v) fm6_vel(t, v)
static inline uint32_t fm6_vel(const track_t *t, const voice_t *v)   /* UNISON's share (voice.c mono_play) taken back */
{
    uint32_t vel = t->p[P_VOICE] == V_UNISON ? (v->vel * 100u + 35u) / 36u : v->vel;
    return vel > 127u ? 127u : vel;
}
#include "je.h"
#include JE_SRC(je_dx7.c)
#include JE_SRC(je_dx7_voices.h)
#include "yei_dx7_patches.h"     /* tools/gen_yei_dx7.py: FM6_INIT, FM6_FACTORY[], DX7_PRESETS[], DX7_LV[], DX7_X[] */
#define FM6_MEM_SIZE sizeof(fm6_part_t)
#else
#include "eng_fm6_fel.c"
#endif
ENG_MEM_FITS("FM6", FM6_MEM_SIZE);
#define FM6_OWN FM6_NFACTORY     /* SLOT: the track's own patch (the factory's before it) */
#define FM6_NBANK 32u            /* SLOT: B1..B32 after OWN, the voice bank (fm6_vbank.c) */

static uint8_t fm6_slot[NTRK];                   /* the SLOT value last loaded (main loop); 0xFF = none */
static uint8_t fm6_own[NTRK][FM6_PACKED] __attribute__((section(".pool")));   /* the own patch while SLOT shows a factory one (fm6_poll) */
static uint8_t fm6_own_ok;                       /* bit tr: fm6_own[tr] holds it */
/* the voice bank (fm6_vbank.c; in the pool, zeroed at boot: no bank without the store) */
static uint32_t fm6_bank_used __attribute__((section(".pool")));   /* bit k: B k+1 holds a voice */
static int (*fm6_bank_read)(uint32_t k, uint8_t *pk) __attribute__((section(".pool")));   /* voice k -> pk, 0 = read */

/* SLOT value s is a bank slot (B1..B32): its voice number, else -1 */
static int32_t fm6_bank_slot(int32_t s)
{
    return s > (int32_t)FM6_OWN && s <= (int32_t)(FM6_OWN + FM6_NBANK) ? s - (int32_t)FM6_OWN - 1 : -1;
}
/* SLOT value s can load: a factory slot, OWN, or a bank slot with a voice */
static int fm6_slot_ok(int32_t s)
{
    int32_t k = fm6_bank_slot(s);
    return k < 0 ? s >= 0 && s <= (int32_t)FM6_OWN : (int)((fm6_bank_used >> k) & 1u);
}

/* ---------------------------------------------------- the track's patch --- */
/* SLOT value s < FM6_NFACTORY: that factory patch into track tr; a bank slot: its voice (0 = loaded; 1 = the bank
 * has none there, nothing changed) */
static int fm6_load_slot(uint32_t tr, uint32_t s)
{
    uint8_t v[FP_SIZE + 1u], pk[FM6_PACKED];
    int32_t k = fm6_bank_slot((int32_t)s);
    if (k < 0) {
        s %= FM6_NFACTORY;
        memcpy(pk, FM6_FACTORY[s], FM6_PACKED);
    } else if (!fm6_slot_ok((int32_t)s) || !fm6_bank_read || fm6_bank_read((uint32_t)k, pk)) {
        return 1;
    }
    fm6_unpack(pk, v);
    fm6_set_patch(tr, v);
    fm6_slot[tr % NTRK] = (uint8_t)s;
    return 0;
}

/* track tr's patch was just put in as its own (a project, a user preset, the editor, a conversion): an FM6 track's
 * SLOT shows the factory patch it equals unchanged (F n; the SLOT it had first), else OWN; nothing reloads over it
 * (fm6_poll) */
static void fm6_adopt(uint32_t tr)
{
    track_t *t = &trk[tr % NTRK];
    int32_t s = t->p[P_E7];
    tr %= NTRK;
    fm6_own_ok &= (uint8_t)~(1u << tr);
    if (t->eng_req == ENGI_FM6) {
        uint8_t v[FP_SIZE + 1u];
        uint32_t k, f = s >= 0 && s < (int32_t)FM6_NFACTORY ? (uint32_t)s : 0u;
        for (k = 0; k < FM6_NFACTORY; k++) {
            fm6_unpack(FM6_FACTORY[(f + k) % FM6_NFACTORY], v);
            if (!memcmp(v, fm6_patch[tr], FP_SIZE))
                break;
        }
        s = k < FM6_NFACTORY ? (int32_t)((f + k) % FM6_NFACTORY) : (int32_t)FM6_OWN;
        t->p[P_E7] = (int16_t)s;
    }
    fm6_slot[tr] = (uint8_t)s;
}

/* a factory sound load put a SLOT value in (a preset, an engine change): its patch (OWN: the patch stays).
 * Yei Edition: and the rest of that preset's sound, which preset_t has no room for: its level (DX7_LV:
 * tools/yei_levels.py) and up to four more track parameters (DX7_X: the LFO, glide, spread ..), as
 * engines.c yei_preset_x does for the other synths (ui.c apply_preset_rec calls this just before it, after the preset's
 * own values and the defaults of every other one; a user's version or a J-FAV slot is loaded over it) */
static void fm6_track_loaded(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr < NTRK && t->eng_req == ENGI_FM6) {
        fm6_own_ok &= (uint8_t)~(1u << tr);
        if (t->p[P_E7] >= 0 && t->p[P_E7] < (int32_t)FM6_NFACTORY) {
            fm6_load_slot(tr, (uint32_t)t->p[P_E7]);
#if YEI_LEAN
            {
                const yei_px_t *x = &DX7_X[t->p[P_E7]];
                int16_t *p = trk[tr].p;
                uint32_t i;
                p[P_LEVEL] = DX7_LV[t->p[P_E7]];
                for (i = 0; i + 1u < 8u; i += 2u) {
                    int32_t id = x->x[i] - 1;
                    if (id >= 0 && id < P_E0)
                        p[id] = x->x[i + 1u];
                }
            }
#endif
        } else {
            fm6_adopt(tr);
        }
    }
}

#if YEI_LEAN
/* Yei Edition: ALG and FB are the values themselves, so a patch put into a track from outside a preset (SLOT turned by
 * the editor or MIDI, a voice sent by the editor: editor_fm6.c) brings its own */
static void fm6_yei_own(uint32_t tr)
{
    tr %= NTRK;
    trk[tr].p[P_E0] = (int16_t)((fm6_patch[tr][FP_ALG] & 31u) + 1u);
    trk[tr].p[P_E1] = (int16_t)(fm6_patch[tr][FP_FB] & 7u);
}
#endif

/* power-on: every track the init voice (what a project stores for the tracks that never played FM6) */
static void fm6_init(void)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t tr;
    fm6_unpack(FM6_INIT, v);
    for (tr = 0; tr < NTRK; tr++) {
        fm6_set_patch(tr, v);
        fm6_slot[tr] = 0xFFu;
    }
}

/* main loop: SLOT turned (a knob, the editor, MIDI, motion) -> that factory patch or bank voice; from OWN the own
 * patch is kept aside (fm6_own), and turning back to OWN brings it back. A bank slot without a voice (the editor, a
 * MIDI CC) is refused: SLOT goes back to what it was, nothing loads */
static void fm6_poll(void)
{
    uint32_t tr, bit;
    for (tr = 0; tr < NTRK; tr++) {
        int32_t s = trk[tr].p[P_E7];
        if (trk[tr].eng_req != ENGI_FM6 || s == fm6_slot[tr])
            continue;
        bit = 1u << tr;
        if (s < 0 || (s >= (int32_t)FM6_NFACTORY && fm6_bank_slot(s) < 0)) {   /* OWN */
            if (fm6_own_ok & bit) {
                uint8_t v[FP_SIZE + 1u];
                fm6_unpack(fm6_own[tr], v);
                fm6_set_patch(tr, v);
            }
            fm6_own_ok &= (uint8_t)~bit;
            fm6_slot[tr] = FM6_OWN;
            if (s != FM6_OWN)
                trk[tr].p[P_E7] = FM6_OWN;
            continue;
        }
        if (fm6_slot[tr] == FM6_OWN && !(fm6_own_ok & bit) && fm6_slot_ok(s)) {
            fm6_pack(fm6_patch[tr], fm6_own[tr]);
            fm6_own_ok |= (uint8_t)bit;
        }
        if (fm6_load_slot(tr, (uint32_t)s))                  /* a bank slot without a voice: SLOT back */
            trk[tr].p[P_E7] = (int16_t)(fm6_slot[tr] <= FM6_OWN + FM6_NBANK ? fm6_slot[tr] : FM6_OWN);
#if YEI_LEAN
        else
            fm6_yei_own(tr);
#endif
    }
}

/* --------------------------------------------------------- the engine --- */
#if YEI_LEAN
/* (Yei: the panel names the values; SLOT, which it never shows, reads PATCH on any page of Felucca's. params.c knows
 * SLOT by this table) */
static const char *const N_FM6_PATCH[] = {"PATCH", 0};
#endif

static const engine_t ENG_FM6 = {
    .name = "FM6",
    .page_title = {"OPS", "PATCH"},
    .edit = {
#if YEI_LEAN
        {"ALG", F_INT, 1, 32, 1, 0, 0},
        {"FB", F_INT, 0, 7, 0, 0, 0},
#else
        {"ALG", F_INT, 0, 32, 0, N_FM6_ALG, 0},
        {"FB", F_INT, -7, 7, 0, 0, 0},
#endif
        {"MLVL", F_BIPCT, -64, 63, 0, 0, 0},
        {"MRAT", F_INT, -16, 16, 0, 0, 0},
        {"MEG", F_BIPCT, -64, 63, 0, 0, 0},
        {"VMOD", F_INT, -7, 7, 0, 0, 0},
        {"DTUN", F_PCT, 0, 127, 0, 0, 0},
        {"SLOT", F_INT, 0, FM6_OWN + FM6_NBANK, 0, N_FM6_PATCH, 0},
    },
#if YEI_LEAN
    .presets = DX7_PRESETS,
    .npresets = NELEM(DX7_PRESETS),
#else
    .presets = FM6_PRESETS,
    .npresets = NELEM(FM6_PRESETS),
#endif
    .note_on = fm6_note_on,
    .render = fm6_render,
    .knob = {P_E2, P_E3, P_E4, P_E7},
    .poly = FM6_POLY,
    .block = fm6_block,
    .ownenv = 1,
    .done = fm6_done,
    .mem = FM6_MEM_SIZE,
};
