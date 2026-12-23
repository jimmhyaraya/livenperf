/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM6: classic 6-operator FM. The synthesis is msfa (Dexed's core), ported to integer C in fm6_core.c
 * (Apache-2.0); this file is the Felucca engine around it.
 *
 * The patch is the sound: every track has one (fm6_patch, the generic 155-byte single-voice layout: six
 * operators with their 4-rate / 4-level envelopes, keyboard level and rate scaling, velocity, ratio or
 * fixed frequency, detune; 32 algorithms, feedback, LFO, pitch envelope, transpose). It is edited in the
 * web editor (EDITOR_PROTOCOL.md FM6_*: a .syx voice sent to a track), loaded from the factory slots, and saved inside
 * projects (FUN8) and user presets (up_fm6.c). Whatever is loaded becomes the track's patch.
 * On the device the eight EDIT values are macros on top of it:
 *   ALG   PAT = the patch's algorithm, 1..32 another one
 *   FB    added to the patch's feedback (0..7)
 *   MLVL  the output level of every operator that is not a carrier (-36 .. +36 dB): the brightness
 *   MRAT  added to the coarse ratio of the modulators (ratio mode only)
 *   MEG   the modulators' envelope times: + slower (rates down to 40 steps), - faster
 *   VMOD  added to the modulators' velocity sensitivity (0..7)
 *   DTUN  spreads the carriers apart in pitch (up to about +-36 cents between the outer ones)
 *   SLOT  F1..F8 load a factory patch; OWN (8) is the track's own patch: what a project, a user preset or the
 *         editor put there. A load shows F n when the patch is that factory one unchanged, else OWN (fm6_adopt).
 *         B1..B32 (9..40, 1.4.1) load a voice of the 32-voice bank in flash (fm6_vbank.c) as F n do; a bank slot
 *         without a voice is skipped by the knob (params.c enum_step) and refused anywhere else (fm6_poll).
 *         Turning SLOT from OWN to F n / B n keeps the own patch aside; back to OWN brings it back (fm6_poll).
 *         Before 1.0.3 the values 8..34 were F1..F8 then B1..B27, a flash bank (retired: its patches moved into
 *         the user presets, up_fm6.c). A stored value is never a bank slot: projects, user presets and motion
 *         load 9..40 as 8, OWN (params.c param_fit), and the patch comes with the project / the record. So a
 *         project or a preset made with a bank voice sounds the same after the bank is replaced
 * The operator envelopes are the voice's amplitude and end it (engine_t.ownenv / done): the track's ADSR,
 * ENV DEST and the matrix's ENV do nothing here. The track's FLT moves MLVL (ENV / LFO -> FLT, the
 * matrix's CUT), SHP the feedback, PIT the pitch (bend, glide, tune: the voice's pitch and fine factor).
 * Six voices per part at most (engine_t.poly).
 *
 * State: per voice an fm6_note_t (in the part's engine memory as PHYS's slots, engines.c eng_mem; fm6_note_of:
 * voice_t.s[] is too small), per part the patch, the patch through the macros (fm6_eff, rebuilt in the audio ISR when either
 * changes) and the LFO (once a block).
 *
 * LIVEnPERF Yei Edition (YEI_LEAN, engines.c): J-DX7, the panel yei_panels_dx7.c. The same core and the same patch
 * format, with the Yei's own factory patches and presets (yei_dx7_patches.h, tools/gen_yei_dx7.py: none of Felucca's
 * F1..F8 is in the Yei build) and the macros a panel of knobs, faders and pads wants:
 *   ALG   1..32, the algorithm itself (a preset holds its patch's)
 *   FB    0..7, the feedback itself (a preset holds its patch's)
 *   MLVL MRAT MEG DTUN  as above (TIMBRE, MOD RATIO, MOD TIME, DETUNE on the panel)
 *   VMOD  added to the velocity sensitivity of every operator (carriers: the level, modulators: the brightness)
 *   SLOT  the preset's patch, F1..F64 (the panel never shows it); OWN and B1..B32 as above
 *   ATK DEC SUS REL (the faders, the ENV page's knobs)  the carriers' envelopes, from the patch's own: ATK 0 = the
 *         patch's attack, up to slower; DEC and REL 64 = the patch's, below faster, above slower; SUS 64 = the patch's
 *         sustain level, below towards silence, above towards a held note (fm6_yei_eg)
 *   P_ED_FX  (unused by Felucca, as J-MINI's PW) the operators switched off, bit n - 1 = operator n (the OP pads)
 *   LFO > SHP (P_LD_SHP, the panel's VIBRATO)  the track LFO as vibrato, smooth and in cents (fm6_render); the
 *         feedback no longer moves with SHP
 *   the mod wheel: vibrato, a sine of its own (5.5 Hz, +-50 cents at 127, as voice.c gives the Yei's other synths)
 *   velocity: the voice's (v->vel: through the synth's VELOCITY curve, yei_velo.h), not the key's
 *   OSC KEY SYNC (the patch's FP_OKS, which Felucca's FM6 does not read): on, every key starts the six phases
 *         again, also a key played over its own tail (the same voice, voice.c voice_alloc), so a repeated note of a
 *         patch with detuned carriers sounds each time as the first; off, a voice still sounding keeps its phases (no
 *         cut: the slow attacks, the free-running leads) (fm6_note_on)
 *   a voice the editor sends to a track, or a SLOT turned: ALG and FB take that patch's (fm6_yei_own)
 * Eight voices (NVOICE); the level of each preset and the rest of its sound (LFO, glide ..: DX7_LV, DX7_X) are set
 * with its patch (fm6_track_loaded). */
#include "fm6_core.c"
#define ENGI_FM6 12u             /* engines.c ENGINES[] (append-only) */
#if YEI_LEAN
#include "yei_dx7_patches.h"     /* tools/gen_yei_dx7.py: FM6_INIT, FM6_FACTORY[], DX7_PRESETS[], DX7_LV[], DX7_X[] */
#define FM6_POLY 8               /* engine_t.poly: every voice of the part */
#define FM6_NK 11u               /* what fm6_sync makes the patch from: E0..E6, ATK DEC SUS REL */
#else
#include "felucca_fm6.h"         /* tools/gen_fm6_patches.py: FM6_INIT, FM6_FACTORY[] */
#define FM6_POLY 6               /* engine_t.poly */
#define FM6_NK 7u                /* E0..E6 */
#endif
#define FM6_OWN FM6_NFACTORY     /* SLOT: the track's own patch (F1..F8 before it) */
#define FM6_NBANK 32u            /* SLOT: B1..B32 after OWN, the voice bank (fm6_vbank.c) */
#define FM6_PACKED 128u

static uint8_t fm6_patch[NTRK][FP_SIZE + 1u];   /* the tracks' patches (main loop writes, then fm6_pgen) */
static volatile uint8_t fm6_pgen[NTRK];          /* +1 after each write of fm6_patch[t] */
static uint8_t fm6_slot[NTRK];                   /* the SLOT value last loaded (main loop); 0xFF = none */
static uint8_t fm6_own[NTRK][FM6_PACKED] __attribute__((section(".pool")));   /* the own patch while SLOT shows a factory one (fm6_poll) */
static uint8_t fm6_own_ok;                       /* bit tr: fm6_own[tr] holds it */
static struct {                                  /* the patch through the macros: the audio ISR's copy */
    uint8_t p[FP_SIZE + 1u];
    uint8_t gen, alg, fb, ok;
    int16_t e[FM6_NK];                           /* P_E0..P_E6 (Yei: and ATK DEC SUS REL) it was made with */
    int32_t dt[6];                               /* DTUN: per operator, Q24 log2 */
} fm6_eff[NTRK];
static fm6_lfo_t fm6_lfo[NTRK];
static int32_t fm6_lfo_v[NTRK], fm6_lfo_d[NTRK]; /* this block's LFO value and delay (Q24) */
#if YEI_LEAN
static uint32_t fm6_vib_ph[NTRK];                /* the mod wheel's vibrato: its phase, this block's pitch (Q24 log2) */
static int32_t fm6_vib[NTRK];
static uint8_t fm6_off[NTRK];                    /* this block's operators off, bit k as the patch counts (the sixth first) */
static uint8_t fm6_off_t[NTRK];                  /* blocks since they changed, counted down from 2 (fm6_done) */
static uint8_t fm6_alg_new[NTRK];                /* another ALGORITHM: what sounds jumps (voice.c track_render smooths it) */
#define FM6_DC_END 16384                         /* a silent voice ends once its DC blocker holds less: -60 dB (Q24) */
#endif
#if YEI_LEAN
#define FM6_OFF(tr) fm6_off[tr]
#else
#define FM6_OFF(tr) 0u
#endif
ENG_MEM_FITS("FM6", sizeof(fm6_note_t) * FM6_POLY);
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

/* ------------------------------------------------------- patch formats --- */
/* the highest value of each byte of the 155-byte voice */
static uint32_t fm6_max(uint32_t i)
{
    static const uint8_t OPMAX[21] = {99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14};
    static const uint8_t VMAX[19] = {99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};
    if (i < 126u)
        return OPMAX[i % 21u];
    if (i < FP_NAME)
        return VMAX[i - 126u];
    return 126u;
}

/* every value inside its range (a name byte outside 32..126 becomes a space) */
static void fm6_sanitize(uint8_t *v)
{
    uint32_t i;
    for (i = 0; i < FP_SIZE; i++) {
        if (i >= FP_NAME)
            v[i] = v[i] < 32u || v[i] > 126u ? ' ' : v[i];
        else if (v[i] > fm6_max(i))
            v[i] = (uint8_t)fm6_max(i);
    }
    v[FP_SIZE] = 0;
}

/* 128-byte packed record (the 32-voice bank's) -> 155-byte voice; bits a record does not use are ignored */
static void fm6_unpack(const uint8_t *b, uint8_t *v)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = b + k * 17u;
        uint8_t *d = v + k * FP_OP;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[FP_LC] = o[11] & 3u;
        d[FP_RC] = (o[11] >> 2) & 3u;
        d[FP_RS] = o[12] & 7u;
        d[FP_DET] = (o[12] >> 3) & 15u;
        d[FP_AMS] = o[13] & 3u;
        d[FP_KVS] = (o[13] >> 2) & 7u;
        d[FP_OL] = o[14] & 0x7Fu;
        d[FP_MODE] = o[15] & 1u;
        d[FP_FC] = (o[15] >> 1) & 31u;
        d[FP_FF] = o[16] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        v[FP_PR1 + i] = b[102 + i] & 0x7Fu;              /* pitch EG, algorithm */
    v[FP_ALG] &= 31u;
    v[FP_FB] = b[111] & 7u;
    v[FP_OKS] = (b[111] >> 3) & 1u;
    for (i = 0; i < 4u; i++)
        v[FP_LFS + i] = b[112 + i] & 0x7Fu;
    v[FP_LKS] = b[116] & 1u;
    v[FP_LFW] = (b[116] >> 1) & 7u;
    v[FP_LPMS] = (b[116] >> 4) & 7u;
    v[FP_TRNSP] = b[117] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        v[FP_NAME + i] = b[118 + i] & 0x7Fu;
    fm6_sanitize(v);
}

/* 155-byte voice -> 128-byte packed record (7-bit bytes: it travels in SysEx as it is) */
static void fm6_pack(const uint8_t *v, uint8_t *b)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = v + k * FP_OP;
        uint8_t *d = b + k * 17u;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[11] = (uint8_t)((o[FP_LC] & 3u) | (o[FP_RC] & 3u) << 2);
        d[12] = (uint8_t)((o[FP_RS] & 7u) | (o[FP_DET] & 15u) << 3);
        d[13] = (uint8_t)((o[FP_AMS] & 3u) | (o[FP_KVS] & 7u) << 2);
        d[14] = o[FP_OL] & 0x7Fu;
        d[15] = (uint8_t)((o[FP_MODE] & 1u) | (o[FP_FC] & 31u) << 1);
        d[16] = o[FP_FF] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        b[102 + i] = v[FP_PR1 + i] & 0x7Fu;
    b[110] &= 31u;
    b[111] = (uint8_t)((v[FP_FB] & 7u) | (v[FP_OKS] & 1u) << 3);
    for (i = 0; i < 4u; i++)
        b[112 + i] = v[FP_LFS + i] & 0x7Fu;
    b[116] = (uint8_t)((v[FP_LKS] & 1u) | (v[FP_LFW] & 7u) << 1 | (v[FP_LPMS] & 7u) << 4);
    b[117] = v[FP_TRNSP] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        b[118 + i] = v[FP_NAME + i] & 0x7Fu;
}

/* ---------------------------------------------------- the track's patch --- */
/* track tr's patch = v (155 bytes, sanitized). Main loop: the ISR takes it at its next block */
static void fm6_set_patch(uint32_t tr, const uint8_t *v)
{
    uint8_t s[FP_SIZE + 1u];
    tr %= NTRK;
    memcpy(s, v, FP_SIZE);
    fm6_sanitize(s);                                /* not in place: fm6_sync must never copy an unsanitized byte */
    memcpy(fm6_patch[tr], s, FP_SIZE + 1u);
    RING_PUBLISH();
    fm6_pgen[tr]++;
}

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

/* -------------------------------------------------------------- macros --- */
#if YEI_LEAN
/* Yei Edition: a carrier's envelope through the faders, a = ATK DEC SUS REL (0..127; 0 64 64 64 leave op as the patch
 * has it). ATK: R1 down to 72 steps slower (never under 16, a few seconds); DEC: R2 and R3 up to 40 steps faster or
 * slower; SUS: L3 from the patch's down (0.75 dB a step of the level, 42 dB over the fader's lower half, silence at
 * the bottom) or up to 99, L2 never under it (at the top the note holds at full level); REL: R4 up to 40 steps faster
 * or slower (never under 28, about ten seconds to silence: a voice must end). For the same reason a patch's own R4 under
 * 28 counts as 28 and its L4 as 0 (a voice from the editor may hold them; no factory patch does): on the instrument
 * such a note sounds on for good once its key is up, here it would keep the voice, past ALL NOTES OFF too */
static void fm6_yei_eg(uint8_t *op, const int16_t *a)
{
    int32_t atk = clamp(a[0], 0, 127) * 72 / 127, dec = (clamp(a[1], 0, 127) - 64) * 40 / 64,
            sus = clamp(a[2], 0, 127) - 64, rel = (clamp(a[3], 0, 127) - 64) * 40 / 64, l3 = op[FP_L1 + 2];
    if (atk && op[FP_R1] > 16)
        op[FP_R1] = (uint8_t)clamp(op[FP_R1] - atk, 16, 99);
    op[FP_L1 + 3] = 0;
    if (op[FP_R1 + 3] < 28)
        op[FP_R1 + 3] = 28;
    op[FP_R1 + 1] = (uint8_t)clamp(op[FP_R1 + 1] - dec, 0, 99);
    op[FP_R1 + 2] = (uint8_t)clamp(op[FP_R1 + 2] - dec, 0, 99);
    if (rel < 0 || op[FP_R1 + 3] > 28)
        op[FP_R1 + 3] = (uint8_t)clamp(op[FP_R1 + 3] - rel, rel < 0 ? 0 : 28, 99);
    l3 = sus >= 0 ? l3 + (99 - l3) * sus / 63 : sus <= -64 ? 0 : clamp(l3 + sus * 56 / 64, 0, 99);
    op[FP_L1 + 2] = (uint8_t)l3;
    if (sus > 0 && op[FP_L1 + 1] < l3)                      /* (raised over the decay's first level: that one too) */
        op[FP_L1 + 1] = (uint8_t)l3;
}
#endif

/* the patch through E0..E6 (audio ISR; cheap when nothing changed) */
static void fm6_sync(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk), k, j, car, n = 0;
    int16_t e[FM6_NK];
    int32_t meg, step;
    if (tr >= NTRK || snd_pend(t))                      /* (a sound load: the old patch plays until it has faded) */
        return;
    for (k = 0; k < 7u; k++)
        e[k] = t->p[P_E0 + k];
#if YEI_LEAN
    for (k = 0; k < 4u; k++)
        e[7u + k] = t->p[P_ATK + k];
#endif
    if (fm6_eff[tr].ok && fm6_eff[tr].gen == fm6_pgen[tr]) {
        for (k = 0; k < FM6_NK && fm6_eff[tr].e[k] == e[k]; k++)
            ;
        if (k == FM6_NK)
            return;
    }
    fm6_eff[tr].gen = fm6_pgen[tr];
    memcpy(fm6_eff[tr].p, fm6_patch[tr], FP_SIZE);
    for (k = 0; k < FM6_NK; k++)
        fm6_eff[tr].e[k] = e[k];
    {
        uint8_t *p = fm6_eff[tr].p;
        uint32_t alg = e[0] >= 1 && e[0] <= 32 ? (uint32_t)e[0] - 1u : p[FP_ALG] & 31u;
#if YEI_LEAN
        fm6_alg_new[tr] |= fm6_eff[tr].ok && alg != fm6_eff[tr].alg;
#endif
        fm6_eff[tr].alg = (uint8_t)alg;
#if YEI_LEAN
        fm6_alg_new[tr] |= fm6_eff[tr].ok && (uint32_t)clamp(e[1], 0, 7) != fm6_eff[tr].fb;   /* (FEEDBACK too) */
        fm6_eff[tr].fb = (uint8_t)clamp(e[1], 0, 7);
#else
        fm6_eff[tr].fb = (uint8_t)clamp(p[FP_FB] + e[1], 0, 7);
#endif
        car = fm6_carriers(alg);
        meg = clamp(e[4], -64, 63) * 40 / 64;               /* MEG: rate steps (+ slower) */
        step = clamp(e[6], 0, 127) * (12 * 13981) / 127;    /* DTUN: up to 12 cents a step (1 cent = 13981) */
        for (k = 0; k < 6u; k++) {
            uint8_t *op = p + (5u - k) * FP_OP;              /* OP1 first: carriers in their order */
            uint32_t ki = 5u - k;
            fm6_eff[tr].dt[ki] = 0;
#if YEI_LEAN
            op[FP_KVS] = (uint8_t)clamp(op[FP_KVS] + e[5], 0, 7);   /* VMOD: every operator */
#endif
            if ((car >> ki) & 1u) {                          /* carriers 0, +1, -1, +2, -2, +3 steps apart */
                static const int8_t SPREAD[6] = {0, 1, -1, 2, -2, 3};
                fm6_eff[tr].dt[ki] = SPREAD[n++] * step;
#if YEI_LEAN
                fm6_yei_eg(op, &e[7]);
#endif
                continue;
            }
            if (!op[FP_MODE])
                op[FP_FC] = (uint8_t)clamp(op[FP_FC] + e[3], 0, 31);
            for (j = 0; j < 4u; j++)
                op[FP_R1 + j] = (uint8_t)clamp(op[FP_R1 + j] - meg, 0, 99);
#if !YEI_LEAN
            op[FP_KVS] = (uint8_t)clamp(op[FP_KVS] + e[5], 0, 7);
#endif
        }
        fm6_lfo_reset(&fm6_lfo[tr], p);
    }
    fm6_eff[tr].ok = 1;
}

/* --------------------------------------------------------------- voice --- */
static fm6_note_t *fm6_note_of(track_t *t, voice_t *v)
{
    uint32_t i;
    if (t < &trk[0] || t >= &trk[NPART])
        return 0;
    i = (uint32_t)(v - t->v);
    return i < FM6_POLY ? (fm6_note_t *)ENG_MEM(t - trk) + i : 0;
}

static void fm6_note_on(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk);
    const uint8_t *p;
    if (!n)
        return;
    fm6_sync(t);
    p = fm6_eff[tr].p;
    n->kt = t->p[P_VOICE] == V_UNISON ? VOICE_FS * 7 / 20 : VOICE_FS;   /* (eight voices in unison ~ one). The note's */
    if (!v->env_out || !n->k)                           /* own while it lasts: UNISON switched on it steps nothing (QA */
        n->k = n->kt;                                   /* Y06-02); struck again while it sounds: there in ~7 ms */
#if YEI_LEAN
    {   /* the voice's velocity (through the synth's curve); UNISON's share of it (voice.c mono_play) taken back.
         * OSC KEY SYNC (the patch's, as the instrument's): every key starts the six phases again, so a key played
         * again over its own tail sounds as the first time (the percussive patches: their carriers start together
         * and drift apart by their detune, and what steps voice.c smooths); off: a voice still sounding keeps them, and its
         * levels go on from where they are (no cut: the slow attacks) */
        uint32_t vel = v->vel;
        if (t->p[P_VOICE] == V_UNISON)
            vel = FM6_POLY >= NVOICE ? (vel * 100u + 35u) / 36u : vel * 2u;
        fm6_note_init(n, p, (int32_t)v->note + p[FP_TRNSP] - 24, (int32_t)(vel > 127u ? 127u : vel),
                      (!v->env && !v->env_out) || !n->live || p[FP_OKS]);
    }
#else
    fm6_note_init(n, p, (int32_t)v->note + p[FP_TRNSP] - 24, v->mvel ? v->mvel : v->vel,
                  (!v->env && !v->env_out) || !n->live);    /* from silence: phases and gains from 0 */
#endif
    fm6_lfo_key(&fm6_lfo[tr]);
}

static void fm6_block(track_t *t)       /* once a block and part: the macros, the LFO */
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr >= NTRK)
        return;
    fm6_sync(t);
    fm6_lfo_v[tr] = fm6_lfo_sample(&fm6_lfo[tr]);
    fm6_lfo_d[tr] = fm6_lfo_delay(&fm6_lfo[tr]);
#if YEI_LEAN
    {
        uint32_t off = (uint32_t)t->p[P_ED_FX] & 63u, k, r = 0;
        for (k = 0; k < 6u; k++)                        /* operator k + 1 is the patch's 5 - k */
            r |= ((off >> k) & 1u) << (5u - k);
        if (r != fm6_off[tr])
            fm6_off_t[tr] = 2;
        else if (fm6_off_t[tr])
            fm6_off_t[tr]--;
        fm6_off[tr] = (uint8_t)r;
        fm6_vib[tr] = 0;
        if (t->mw) {                                    /* 1 / 256 semitone steps, as the bend the others get */
            fm6_vib_ph[tr] += (uint32_t)(5.5 * 4294967296.0 / FS) * CTL;
            fm6_vib[tr] = ((osc_sine(fm6_vib_ph[tr]) * (int32_t)t->mw) >> 15) * ((1 << 24) / (12 * 256));
        }
    }
#endif
}

/* every carrier has gone silent for good: the voice ends (voice.c, engine_t.done) */
static int fm6_done(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk);
    if (!n || !n->live)
        return 1;
#if YEI_LEAN    /* (a carrier switched off under a held key is silent, not over: its pad brings it back, and the
                 * block after it has its gain again) */
    if (v->gate && ((fm6_off[tr] & fm6_carriers(fm6_eff[tr].alg)) || fm6_off_t[tr]))
        return 0;
#endif
    if (!fm6_note_done(n, fm6_eff[tr].p, fm6_eff[tr].alg, FM6_OFF(tr)))
        return 0;
#if YEI_LEAN
    if (n->dc > FM6_DC_END || n->dc < -FM6_DC_END)      /* (~80 ms at most: cut there, it was a step) */
        return 0;
#endif
    n->live = 0;
    return 1;
}

static void fm6_render(track_t *t, voice_t *v, int32_t *out, uint32_t len, const vmod_t *m)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk), i;
    const uint8_t *p;
    int32_t bus[FM6_N], lf, fb, lvl, k, k1, a, da;
    if (!n || !n->live || len != FM6_N)
        return;
    p = fm6_eff[tr].p;
    if (!v->gate && n->down)
        fm6_note_key(n, p, 0);
    lf = fm6_note_logfreq(m->pitch16 + (p[FP_TRNSP] - 24) * 16, m->fine);
#if YEI_LEAN
    {   /* Yei: the track LFO's SHP is the vibrato (voice.c's own LFO > PIT moves in 1 / 16 semitone steps, three of
         * them at its first value). m->shape - 64 is the LFO x P_LD_SHP x 256, through its DELAY: v of P_LD_SHP is
         * +-(v * v / 4 + v) cents (1: 1.25, 6: 15, 12: 48, 63: an octave less a tone) */
        int32_t v = t->p[P_LD_SHP];
        fb = fm6_eff[tr].fb;
        lf += fm6_vib[tr] + (int32_t)(((int64_t)(m->shape - (64 << 8)) * ((v < 0 ? -v : v) + 4) * 13981) >> 10);
    }
#else
    fb = clamp(fm6_eff[tr].fb + ((m->shape - (64 << 8)) >> 11), 0, 7);
#endif
    lvl = clamp(t->p[P_E2], -64, 63) * 24 + clamp(m->cutoff >> 8, -150, 150) * 16;   /* microsteps */
#if YEI_LEAN
    if (!fm6_note_compute(n, p, bus, fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg, fb, fm6_eff[tr].dt, lvl << 16,
                          fm6_off[tr]))
        for (i = 0; i < FM6_N; i++)                     /* every carrier below the threshold: the DC blocker rings out */
            bus[i] = 0;
    k = n->k;
    k1 = n->k = k + clamp(n->kt - k, -(VOICE_FS / 16), VOICE_FS / 16);
#else
    if (!fm6_note_compute(n, p, bus, fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg, fb, fm6_eff[tr].dt, lvl << 16, 0))
        return;                                         /* every carrier below the threshold */
    /* the voice's amplitude ramp x VOICE_FS (one carrier at full: VOICE_FS / 2), six voices in unison ~ one */
    k = k1 = t->p[P_VOICE] == V_UNISON ? VOICE_FS * 2 / 5 : VOICE_FS;
#endif
    a = mulq15(m->amp0, k);
    da = (mulq15(m->amp1, k1) - a) >> FM6_LG_N;
    for (i = 0; i < FM6_N; i++) {
        int32_t x = bus[i] - n->dc;
        n->dc += x >> 10;                                 /* a one-pole high-pass, ~7 Hz: FM puts sidebands at 0 Hz */
        a += da;
        out[i] += (int32_t)(((int64_t)x * a) >> 26);
    }
}

/* --------------------------------------------------------- the engine --- */
#if YEI_LEAN
/* (Yei: the panel names the values; SLOT, which it never shows, reads PATCH on any page of Felucca's. params.c knows
 * SLOT by this table) */
static const char *const N_FM6_PATCH[] = {"PATCH", 0};
#else
static const char *const N_FM6_ALG[] = {"PAT", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                        "14", "15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25",
                                        "26", "27", "28", "29", "30", "31", "32", 0};
static const char *const N_FM6_PATCH[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "OWN",
                                          "B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8", "B9", "B10", "B11", "B12",
                                          "B13", "B14", "B15", "B16", "B17", "B18", "B19", "B20", "B21", "B22", "B23",
                                          "B24", "B25", "B26", "B27", "B28", "B29", "B30", "B31", "B32", 0};
_Static_assert(NELEM(N_FM6_PATCH) == FM6_OWN + FM6_NBANK + 2u, "a SLOT name per value");

/* {ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN, SLOT}: the factory patch F1..F8 as it is, DTUN on the pad */
static const preset_t FM6_PRESETS[] = {
    {"TINE EP", {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 0}, 0, 0, FX(0, 45, 25, 35), PAT(6)},
    {"BELL", {0, 0, 0, 0, 0, 0, 0, 1}, {0, 0, 127, 0}, 0, 0, FX(0, 10, 30, 70), PAT(7)},
    {"FM BASS", {0, 0, 0, 0, 0, 0, 0, 2}, {0, 0, 127, 0}, 0, 1, FX(0, 0, 10, 10), PAT(2)},
    {"BRASS", {0, 0, 0, 0, 0, 0, 0, 3}, {0, 0, 127, 0}, 0, 0, FX(0, 25, 20, 40), PAT(4)},
    {"PAD", {0, 0, 0, 0, 0, 0, 30, 4}, {0, 0, 127, 0}, 0, 0, FX(0, 60, 30, 70), PAT(5)},
    {"MARIMBA", {0, 0, 0, 0, 0, 0, 0, 5}, {0, 0, 127, 0}, 0, 0, FX(0, 0, 25, 40), PAT(3)},
    {"ORGAN", {0, 0, 0, 0, 0, 0, 0, 6}, {0, 0, 127, 0}, 0, 0, FX(10, 40, 0, 30), PAT(6)},
    {"PLUCK", {0, 0, 0, 0, 0, 0, 0, 7}, {0, 0, 127, 0}, 0, 0, FX(0, 20, 35, 30), PAT(13)},
};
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
    .mem = sizeof(fm6_note_t) * FM6_POLY,
};
