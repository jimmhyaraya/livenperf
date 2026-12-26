/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca core types: tracks, voices, engines, parameters.
 * Four tracks: tracks 1..3 are synth parts (each its own engine, preset, parameters,
 * voices and 64-step pattern), track 4 is the GM drum part (drums.c; its own voices,
 * pattern and the pattern parameters of its track_t). The parts share one budget of
 * NVOICE sounding voices (voice.c). */
#include <stdint.h>
#define NVOICE 8                 /* voices per part, and the budget shared by all parts */
#define NPOLY 8
#define NPART 3                  /* synth parts: tracks 1..3 */
#define NTRK 4                   /* + the drum track */
#define TRK_DRUM 3
enum { V_POLY, V_MONO, V_LEGATO, V_UNISON };   /* P_VOICE */
#define NSTEP 64
#define HALF_FRAMES 256          /* I2S half buffer: 5.8 ms at 44.1 kHz */
#ifndef FELUCCA_SLICE
#define FELUCCA_SLICE 1          /* the SLICE engine (eng_slice.c) (LIVEnPERF after 1.2.3, Jim 2026-12-13: built; was 0) */
#endif
/* SLOOP 2.4: FM6 (eng_fm6.c) is engine 9 in every build; SLICE, when built, comes last (10). Projects and user
 * presets store the engine index as a byte, and no shipped SLOOP was built with SLICE, so its number is stored
 * nowhere: FM6 may take 9 and SLICE moves up (engines.c ENGINES[], params.c N_ENGNAME follow this order) */
#ifndef LNP_CUERPO               /* (2.1 prototype, Core 4) the CUERPO engine (eng_cuerpo.c), 26: off in every build until it ships */
#define LNP_CUERPO 0
#endif
#define NENGINES 30u               /* (LIVEnPERF 2.6: 26 REZO's place, empty without LNP_CUERPO; JU8 27, OBX 28, FISA 29. 1.1: + LADDER 12, POLYMOD .. CLAV 13 .. 18; after 1.2.3: OPS4 19,
                                  * SLICE 20 (stored from now: a build without it keeps its place, empty), WAVE 21,
                                  * SUPERSAW 22; after 1.3: LA 23, REED 24, BLADE 25) */
#define ENGI_GRAIN 8u            /* GRAIN, PHYS, NOISE (SLOOP 2.5, appended after FM6: the stores keep the numbers) */
#define ENGI_DIGITAL 1u          /* (LIVEnPERF 1.1, Jim 2026-12-11) retired: DIGITAL, TRIO (into CHIP) and GRAIN; */
#define ENGI_CHIP 3u             /* CHIP takes LOFI's number (a LOFI sound is a CHIP sound) */
#define ENGI_TRIO 6u
#define ENGI_SAMPLE 4u
/* (2.7, Jim 2026-12-23: CHIP leaves, with the TRIO it plays, for the room the classic synths need: its sounds become
 * the nearest of another engine, lnp_parts.c lnp_retired; the numbers, the favourites and the Program Changes stay.
 * 1 brings it back as it was) */
#ifndef LNP_CHIP
#define LNP_CHIP 0
#endif
/* (2.7, Jim 2026-12-23: OPS4 leaves too: J-DX7 has that FM; its sounds become J-DX7's nearest. 1 brings it back) */
#ifndef LNP_OPS4
#define LNP_OPS4 0
#endif
/* (after 2.7, Jim 2026-12-24: WAVE leaves the FM-1 and, the same day, the SMK-37 too, for the room the classic synths
 * and the panels need: 10 KB, most of it its tables. Its sounds become the nearest of another engine as CHIP's did
 * (lnp_parts.c); a USER sound or a song's keeps what it had stored. A port with the room: -DLNP_WAVE=1) */
#ifndef LNP_WAVE
#define LNP_WAVE 0
#endif
#define ENG_HIDDEN(e) ((e) == ENGI_DIGITAL || (e) == ENGI_TRIO || (e) == ENGI_GRAIN || (!LNP_CHIP && (e) == ENGI_CHIP) || \
                       (!LNP_OPS4 && (e) == 19u /* ENGI_OPS4 */) || (!LNP_WAVE && (e) == 21u /* ENGI_WAVE */) || \
                       (!LNP_CUERPO && (e) == ENGI_CUERPO) || ((e) >= ENGI_JU8 && !LNP_NEW26(e)) || (!FELUCCA_SLICE && (e) == ENGI_SLICE))   /* never offered (engines.c) */
#define ENGI_PHYS 10u
#define ENGI_NOISE 11u
#define ENGI_LADDER 12u          /* (LIVEnPERF 1.1) the classic engines, appended */
#define ENGI_POLYMOD 13u
#define ENGI_DCO 14u
#define ENGI_ACID 15u
#define ENGI_STRINGS 16u
#define ENGI_TINE 17u
#define ENGI_CLAV 18u
#define ENGI_OPS4 19u            /* (LIVEnPERF after 1.2.3) 4-operator FM, appended (DIGITAL's 1 stays retired) */
#define ENGI_SLICE 20u           /* (LIVEnPERF 1.1: 19; after 1.2.3: 20, built and stored from now) */
#define ENGI_WAVE 21u            /* (after 1.2.3, Jim 2026-12-13: lot A) */
#define ENGI_SUPERSAW 22u
#define ENGI_LA 23u              /* (after 1.3, Jim 2026-12-13: lot B) */
#define ENGI_REED 24u
#define ENGI_BLADE 25u
#define ENGI_CUERPO 26u          /* (2.1 prototype, LNP_CUERPO) */
#ifndef LNP_JU8                  /* (2.6) built: 1 */
#define LNP_JU8 1
#endif
#ifndef LNP_OBX
#define LNP_OBX 1
#endif
#ifndef LNP_OBX_SIDE            /* J-OBX: each voice at its own place in the stereo (eng_obx.c), in the part's side channel */
#define LNP_OBX_SIDE LNP_OBX
#endif
#ifndef LNP_FISA
#define LNP_FISA 1
#endif
#define LNP_NEW26(e) ((e) == ENGI_JU8 ? LNP_JU8 : (e) == ENGI_OBX ? LNP_OBX : (e) == ENGI_FISA && LNP_FISA)
#define ENG_LACK(e) ((e) >= NENGINES || (!LNP_CUERPO && (e) == ENGI_CUERPO) || ((e) >= ENGI_JU8 && !LNP_NEW26(e)))   /* a number this
                                  * build has no engine for: its sounds are PHYS's (lnp_bk.c) */
#define ENGI_PHASE 2u            /* (2.6) J-CZ1's (eng_phase.c) */
#define ENGI_JU8 27u             /* (2.6, Jim 2026-12-22: the Yei Edition's tuned engines) J-8's */
#define ENGI_OBX 28u             /* J-OBX's */
#define ENGI_FISA 29u            /* J-FISA's: the organ engine's combo registrations (7, J-B3, has the tonewheels') */
#define ENGI_FM6 9u              /* the FM6 engine's index (eng_fm6.c, the stores: append-only) */
#ifndef LNP_AT                   /* (2.0-A, capabilities not boards) the sound's AFTERTOUCH (P_AT) in voice.c: the SMK-37's pads,
                                  * and a MIDI keyboard's channel or poly pressure (2.0, coordinator, QA MIDI M6: on every
                                  * board, the FM-1 too; its sound's P_AT as stored, no PRESSURE page there) */
#define LNP_AT 1
#endif
#if defined(BOARD_SMK37) && BOARD_SMK37   /* user presets (upreset.c; LIVEnPERF 1.0, Jim 2026-12-09: 32 before): */
#define UP_NBANK 17u             /* storage objects (OBJ_UB0..; 1.4: + the 2 song banks the compact songs left;
                                  * LIVEnPERF 1.4.1: + 5 more, the songs as references) */
#define UP_NBANK3 12u            /* (LIVEnPERF 1.4.1: 1.4's banks; 1.0 .. 1.3's: UP_NBANK2) */
#define UP_NBANK2 10u
#else
#define UP_NBANK 13u
#define UP_NBANK3 8u
#define UP_NBANK2 6u
#endif
#define UP_PER_BANK 42u          /* (LIVEnPERF 1.4: 24 before, 144 / 240; now 336 / 504) */
#define UP_SLOTS ((UP_NBANK - 1u) * UP_PER_BANK)   /* (2.7: the last bank keeps J-CZ1's envelopes, lnp_czt.c) */
#define UP_SLOTS_ANY (17u * UP_PER_BANK)   /* (LIVEnPERF 2.0) the most of any board (the SMK's): a song or a favourite
                                          * brought from it keeps its USER reference; one past this unit's is a USER
                                          * sound gone (lnp_bk.c; tests/lnp_xplat_test.c) */
_Static_assert(UP_SLOTS <= UP_SLOTS_ANY, "UP_SLOTS_ANY: the most USER slots of any board");
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))

/* ------------------------------------------------------- parameters --- */
enum {
    F_INT, F_PCT, F_BIPCT, F_TIME, F_LFOHZ, F_CUTOFF, F_DB, F_SEMI, F_ENUM, F_BPM, F_NOTE,
    F_ONOFF, F_OCT, F_STEPS,
    F_SWING,                    /* 0..100: MPC swing, 50 % (straight) .. 75 % */
    F_FILT,                     /* -64..63: the DJ filter, LP <- OFF -> HP */
    F_PW                        /* (LIVEnPERF 2.6) a pulse's width as it sounds: 50 % (square) at 0, unit[0] % at max */
};

typedef struct {
    const char *label;
    uint8_t fmt;
    int16_t min, max, def;
    const char *const *names;   /* F_ENUM */
    const char *unit;           /* F_INT / F_ENUM optional unit */
} param_desc_t;

enum {                          /* per-track parameters */
    P_LEVEL,
    P_ATK, P_DEC, P_SUS, P_REL,
    P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ED_FX,     /* P_ED_FX: the sound's level trim (1/2 dB), set by the presets so
                                                * every factory sound comes out as loud as the others (fx.c) */
    P_LRATE, P_LWAVE, P_LPHASE, P_LFADE,
    P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP,
    P_AMODE, P_ARATE, P_AOCT, P_AGATE,
    P_ASWING, P_APROB, P_AHOLD, P_AORDER,
    P_ROOT, P_SCALE, P_QUANT, P_TRANS,
    P_SLEN, P_SDIV, P_SSWING, P_SGATE,
    P_DIST, P_CHOR, P_DLY, P_REV,
    P_VOICE, P_GLIDE, P_PAN, P_MUTE,
    P_GLMODE, P_PRIO, P_ALLOC, P_DETUNE,
    P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH,      /* SLICER insert (slicer.c); new common parameters go just
                                                * before P_E0 (user presets and projects map by count) */
    P_CHORD,                                   /* chord mode: one key plays a chord of the scale (seq.c) */
    P_TFLT,                                    /* SLOOP 2.4: the track's filter, < 0 low-pass, > 0 high-pass (fx.c) */
    P_STRUM,                                   /* SLOOP 2.4: a chord's notes one after the other, ms each (> 0 down, < 0 up) */
    P_VLEAD,                                   /* SLOOP 2.4: chord mode, each chord voiced nearest the last (seq.c) */
    /* SLOOP 2.6, after Felucca 1.5 / 1.4 (Leo Kuroshita). Projects (format 6) keep them in a byte each: 0..127 */
    P_ITYPE, P_IA, P_IB, P_IC, P_IMIX,         /* the track's INSERT after DIST: TYPE, its three values, dry / wet (fx.c) */
    P_FTYPE,                                   /* ANALOG's filter TYPE: LP (as before) / BP / HP (eng_analog.c) */
    P_ESYNC,                                   /* ENV SYNC: ATK DEC REL as note values of the tempo (voice.c) */
    P_LSYNC, P_LTRIG, P_LPOL,                  /* LFO 2: SYNC to the tempo, TRIG (NOTE / FREE), POL (BI / UNI) (voice.c) */
    P_AT,                                      /* LIVEnPERF 0.6, after Felucca 1.8's three: AFTERTOUCH, the sound's, in
                                                * one value (the stores have room for one parameter more, UP_PMAX):
                                                * SENS 0..10 (0 OFF) | DEST << 4 | AMOUNT << 7, signed: -8192..8191, the editor's v14 (LNP_AT_*,
                                                * lnp_core.h; voice.c; the SMK-37's pads in PLAY). Projects: format 7 */
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_COUNT,                                   /* what the stores and the editor's DUMP count (72: UP_PMAX) */
    /* LIVEnPERF 2.6: an engine's own values past its eight EDIT ones (engine_t.xedit: its filter's envelope, tracking...),
     * int8 each. Not counted in P_COUNT: a USER record keeps them in the places of the values a sound does not bring
     * (upreset.c UP_XAT, then the engine's own list, engine_t.xat); a bank's sound is a reference */
    P_X0 = P_COUNT, P_X1, P_X2, P_X3, P_X4, P_X5, P_X6, P_X7, P_X8, P_X9, P_X10, P_X11,
    P_X12, P_X13, P_X14, P_X15, P_X16, P_X17, P_X18, P_X19, P_X20, P_X21, P_X22, P_X23,
    P_VINT,                                    /* VINTAGE, every engine's (shared/engines/je_vint.h): 0..10, 0 as before it. A
                                                * USER record keeps it with PRIO (upreset.c up_vint) */
    P_NALL
};
#define NPX 24u
#include "lnp_xpack.h"

enum {                          /* global parameters */
    G_BPM, G_SWING, G_CLOCK, G_TUNE,
    G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX,
    G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH,
    G_MIDI, G_SYNC, G_ROUTE, G_INFO,
    G_SLOT, G_NAME, G_LOAD, G_SAVE,
    G_ENGSEL, G_ENGGO,          /* no page (the ENGINE page is gone); a SET of G_ENGSEL switches the engine (editor) */
    G_CLRSEQ, G_INITSND,
    G_DRCH, G_DRLVL, G_DRREV,
    G_DUST, G_DUCK, G_FILT,     /* the master bus: lo-fi / vinyl, the kick ducking the parts, the DJ filter (fx.c) */
    G_ROLL,                     /* note repeat rate (ARP + key, seq.c) */
    G_NEWPRJ,                   /* TOOLS > NEW: a new project (GO) */
    G_DRDLY,                    /* SLOOP 2.5: the drums' delay send (GLO > DRUMS; a project keeps it in its own byte) */
    G_CH1, G_CH2, G_CH3,        /* SLOOP 2.6: GLO > MIDI, the MIDI channel of synth tracks 1..3 (0 OFF, 1..16; in and out) */
    G_CHOTH,                    /* .. and what the other channels play: 0 SEL (the selected track), 1 OFF. Settings of
                                 * the FM-1 (with G_DRCH): not in a project (project.c, panel.c midi_set) */
    G_TXSRC, G_TXLVL, G_TXTONE, G_TXMOVE,   /* SLOOP 2.6, GLO > TEXTURE: a looping bed under the mix (fx.c texture_*): */
    G_TXRATE, G_TXWHEN, G_TXDUCK,           /* its source, level, tone, movement; its rate, when it plays, the DUCK pump.
                                             * In a project (project.c: the spare bytes) */
    G_BEND,                     /* SLOOP 2.6, GLO > MIDI 2: the pitch bend's range, 1..12 semitones (a setting of the FM-1) */
    G_FXCH,                     /* SLOOP 2.7, GLO > MIDI 3: the punch-in FX's MIDI channel (0 OFF, 1..16; a setting of the
                                 * FM-1): its notes F3..G5 hold the effects as FX + the FM-1's keys do (seq.c midi_fx) */
    G_DRMAP,                    /* SLOOP 2.7, GLO > MIDI 3: how MIDI notes pick the drum sounds: 0 GM (the General MIDI notes, as
                                 * before), 1 1-16 (any 16 notes in a row: the 16 sounds in order, again each 16; seq.c
                                 * midi_drum_lane; a setting of the FM-1) */
    G_RMCH,                     /* SLOOP 2.7, GLO > MIDI 3: REMOTE, the channel whose CCs 102..115 press the 14 buttons (0 OFF,
                                 * 1..16; seq.c remote_cc, ui_input.c remote_poll; a setting of the FM-1) */
    G_CLKOUT,                   /* SLOOP 2.7, GLO > MIDI 3: CLK OUT, the MIDI clock (24 a beat) and START / STOP out on USB
                                 * while SYNC is INT (seq.c clkout_block; a setting of the FM-1, kept in DR MAP's byte) */
    G_FXFADE,                   /* SLOOP 2.7.2, the FX layer (FX held), SELECT: how fast a punch-in FX fades in and out, 0 (instant, as
                                 * before) .. 15 (punch.c; a setting of the FM-1, kept in BEND's byte) */
    G_COUNT
};

/* ----------------------------------------------------------- voices --- */
typedef struct {
    uint8_t note, vel, gate, active;
    uint8_t stage;               /* env: 0 off, 1 attack, 2 decay/sustain, 3 release, 4 fading out (given up) */
    uint8_t kill;                /* stage 4: blocks of the fade left */
    uint8_t pitch_frac;          /* the glide between 1/16 semitones: pitch_cur + pitch_frac / 256 */
    uint8_t pend;                /* (2.8.3) VP_*: a sample's note waiting for its voice's fade (voice.c voice_start) */
    int16_t penv;                /* the pitch envelope (ENV > PIT): Q15, a fast fall from the note's start */
    uint8_t pend_note, pend_vel; /* (2.8.3) that note (in the padding: voice_t keeps its size) */
    int32_t env;                 /* Q24 */
    int32_t env_out;             /* last control-rate amplitude, Q15 */
    int32_t pitch16, pitch_cur;  /* 1/16 semitone, with glide */
    int32_t gstep;               /* glide: 1/4096 semitone per control tick, 0 = RATE (GLIDE: the time an octave takes) */
    int32_t fine;                /* unison detune: phase increment * (1 + fine / 4096) */
    uint32_t ph[3];
    int32_t s[8];                /* engine state (filters, envs) */
    uint32_t age;
} voice_t;

typedef struct {                 /* per-voice control-rate modulation, computed in voice.c */
    uint32_t inc;                /* phase increment of the base pitch */
    int32_t pitch16;
    int32_t amp0, amp1;          /* Q15 ramp over the block */
    int32_t cutoff;              /* 0..127 << 8 */
    int32_t shape;               /* 0..127 << 8 */
    int32_t envq15;              /* env value (for engines that use it as a mod source) */
    int32_t fine;                /* the residual below 1/16 semitone in inc: unison detune, TUNE, the glide's
                                  * fraction (1/4096); FM6 reads it (the others take inc) */
    int32_t cut0, shp0;          /* LIVEnPERF 2.2: cutoff and shape with the last block's ENV / LFO amounts (voice.c:
                                  * cutoff and shape themselves unless one moved; an engine ramps from them) */
    int32_t at_shp;              /* (2.6) AFTERTOUCH's part of shape (J-DX7: the feedback; the LFO's is its vibrato) */
} vmod_t;

/* LIVEnPERF 2.7: a synth's panel as this firmware keeps it (lnp_panel.h): n knobs, eight a page, two rows of four; a
 * knob: the value it turns (a track value; 0xFF: an empty place, or one this firmware has no value for yet), its section
 * (drawn once over the knobs side by side that share it) and the name under it, both words of JE_NAMES (params.c).
 * An engine with none (.panel 0) shows its EDIT 1 and EDIT 2 the same way, from its own page_title and edit[].
 * P_PK0 + n: the panel's knob n as a page's id (params.c page_id): past every track value, and not 0xFF */
/* LNP_PANEL_SHORT (Jim 2026-12-23, the FM-1's room): the words only under a knob (JE_NAME_K) are not built and a knob
 * keeps no name: under it goes the value's own short label, the one its page had (CUT for CUTOFF). The sections' names
 * stay. The words are numbered the sections' first, so the short table is the long one's start. */
#ifndef LNP_PANEL_SHORT
#if defined(BOARD_SMK37) && BOARD_SMK37
#define LNP_PANEL_SHORT 0
#else
#define LNP_PANEL_SHORT 1
#endif
#endif
enum {
#define JE_NAME(t, s) JE_N_##t,
#define JE_NAME_K(t, s)
#include "../../shared/engines/je_panel_names.h"
#undef JE_NAME
#undef JE_NAME_K
    JE_N_SEC,
    JE_N_SEC_ = JE_N_SEC - 1,
#define JE_NAME(t, s)
#define JE_NAME_K(t, s) JE_N_##t,
#include "../../shared/engines/je_panel_names.h"
#undef JE_NAME
#undef JE_NAME_K
    JE_N_N
};
#if LNP_PANEL_SHORT
/* (UX 2026-12-23) a short label that would say the wrong thing, or the same as its neighbour's (J-106's VCF: ENV and LFO
 * both FLT): the section's two high bits, from the list's own name, put one of three words there instead */
#define JE_NC(n) ((n) == JE_N_ENV || (n) == JE_N_ENV_AMT || (n) == JE_N_AMOUNT ? 0x40 : (n) == JE_N_LFO ? 0x80 : \
                  (n) == JE_N_DEPTH || (n) == JE_N_ATT_LVL ? 0xC0 : 0)
_Static_assert(JE_N_SEC <= 64, "a section's number: six bits");
typedef struct { uint8_t id, s; } synknob_t;
#else
typedef struct { uint8_t id, s, n; } synknob_t;
#endif
typedef struct synpanel { uint8_t n; synknob_t k[]; } synpanel_t;
#define P_PK0 0xC0u
#define P_PKN 48u                /* (UX fm1-interruptores-con-giro: twelve rows, a switch a place) */
/* (2.7, J-PRO) a place of a panel that is no single value: a switch kept over several (top 1), or a dial 0 .. top over
 * more than one. Its id on the panel: P_SW0 + its number in the engine's table (engine_t.sw). ml: the value under it for
 * everything that knows values alone (MIDI LEARN, a fader, the controllers' text), 0: none (params.c page_id) */
#define P_SW0 0x80u
#define P_SWN 32u
typedef struct { uint8_t top, ml; char lab[6]; } synsw_t;   /* lab: a switch's name; the FM-1: a dial's too */
/* v reads place g of the sound p (set < 0) or sets it to `set`; *old: a word that says what a sound of before has there
 * and no switch does, until one is set (0: none) */
typedef struct { int32_t (*v)(int16_t *p, uint32_t g, int32_t set, const char **old); synsw_t sw[]; } synsws_t;
_Static_assert((uint32_t)P_NALL <= P_SW0 && P_SW0 + P_SWN <= P_PK0, "the panel's own ids");
typedef struct {
    const char *name;
    int8_t e[8];                 /* P_E0..P_E7 (signed: an interval below the note; every value fits) */
    uint8_t env[4];              /* ATK DEC SUS REL */
    int8_t fenv;                 /* ENV -> FILTER amount (-64..63) */
    uint8_t mono;                /* 1 = MONO (bass / lead), 0 = POLY, 2 = UNISON (LIVEnPERF 2.6) */
    /* the rest of the patch; each value is stored + 1, 0 = the default */
    uint8_t fx[4];               /* DIST, CHORUS, DELAY, REVERB sends */
    uint8_t arp[4];              /* MODE, RATE, OCT, GATE */
    uint8_t pat;                 /* sequence pattern (PATTERNS[pat - 1]), loaded only into an empty sequencer */
    int8_t x[8];                 /* more of the patch: up to 4 (track parameter id + 1, value) pairs, 0 = none
                                  * (glide, pitch / LFO modulation, voice mode...: preset_extras) */
} preset_t;
#define PRESET_VOICE(p) ((p)->mono == 2 ? V_UNISON : (p)->mono ? V_LEGATO : V_POLY)   /* LIVEnPERF 2.6 */
#define FX(d, c, dl, r) .fx = {(d) + 1, (c) + 1, (dl) + 1, (r) + 1}
#define ARP(m, rt, o, g) .arp = {(m) + 1, (rt) + 1, (o) + 1, (g) + 1}
#define PAT(n) .pat = (n)
#define XP(...) .x = {__VA_ARGS__}  /* XP(P_GLIDE + 1, 30, P_ED_PIT + 1, 8): parameter id + 1, value */

struct track;
typedef struct {
    const char *name;            /* "VA" */
    const char *page_title[2];
    param_desc_t edit[8];        /* P_E0..P_E7 */
    const preset_t *presets;
    uint8_t npresets;
    int8_t fil_page;             /* EDIT page that holds the filter, -1 = none */
    void (*note_on)(struct track *t, voice_t *v);
    void (*render)(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m);
    uint16_t color;              /* accent colour of the engine (RGB565) */
    uint8_t macro[4];            /* HOME: the four parameters on KNOB 1..4 */
    uint8_t poly;                /* voice cap for POLY and UNISON, 0 = NVOICE */
    /* optional (0 = none): the voice amplitude instead of the ADSR curve, once per control tick;
     * gets the ADSR value (Q15, env_tick already ran: it still gates the voice), returns Q15 */
    int32_t (*amp)(struct track *t, voice_t *v, int32_t adsr);
    /* optional: a mode-dependent descriptor of EDIT k (the same range and default as edit[k],
     * another label / value names), 0 = edit[k] */
    const param_desc_t *(*desc)(const struct track *t, uint32_t k);
    /* optional: once per block and part, before its voices (also with no voice sounding) */
    void (*block)(struct track *t);
    /* 1 = the engine's own envelopes are the voice's amplitude (FM6): voice.c renders it at 1.0 (no ADSR, no
     * velocity; LFO -> AMP and the fades still apply; ENV is 0) and the voice ends when done() says so (once
     * per control tick, before the render), not at the end of the ADSR's release */
    uint8_t ownenv;
    int (*done)(struct track *t, voice_t *v);
    /* (LIVEnPERF 1.1, the classic engines; optional) UNISON's start-phase spread of all its oscillators (voice.c
     * unison_spread), and the part's block after its voices (the DCO's chorus, the STRINGS' ensemble: eng_bbd.c) */
    void (*spread)(struct track *t, voice_t *v, uint32_t r);
    void (*post)(struct track *t, int32_t *out, uint32_t n);
    /* (LIVEnPERF 2.6; optional) P_X0..: the descriptors (xn of them; a label of 0: none), each preset's values (xn a
     * preset; 0: the defaults), the envelope the filter gets in place of the amplitude's (voice.c: v's, this block, Q15),
     * and a USER sound stored for this engine before 2.6 (p: P_NALL values, P_X* at the defaults) made this engine's */
    const param_desc_t *xedit;
    const int8_t *xpre;
    uint8_t xn;
    int32_t (*fenv)(struct track *t, voice_t *v, int32_t env);
    void (*from25)(int16_t *p);
    void (*xload)(int16_t *v, uint32_t pi);   /* (2.7) preset pi's values, any of them, over what the tables give (J-CZ1's forty) */
    uint8_t xprn;                /* (2.7) how many presets xpre has a row for (0: all) */
    void (*older)(int16_t *p);   /* (2.7) every sound that is loaded passes here before its values are clamped: one stored with
                                  * this engine's values of before is told by the values themselves (J-OBX: OBX_SW_27) */
    const char *xtitle[3];       /* the pages' titles: P_X0..3 EDIT 3, P_X4..7 EDIT 4, P_X8..11 ENV FLT (0: those); a page is
                                  * shown if any of its four has a label; P_X12.. are on no page (the web editor's) */
    /* (LIVEnPERF 2.7; optional) the synth's panel, from the list both firmwares read (shared/engines/je_<engine>_panel.h):
     * its knobs in the original's order, pages of eight, each shown as two rows of four (PAGES' PANEL rows, P_PK0 ..) */
    const struct synpanel *panel;
    const synsws_t *sw;          /* (2.7) the panel's places over several values */
    const param_desc_t *(*cdesc)(const struct track *t, uint32_t id);   /* a common value (not P_E0..) as this engine means it
                                  * (its label, names, range: P_ED_SHP, P_LD_SHP ...; "--": nothing here), 0: as every engine's */
    const int8_t *xpk;           /* (2.7) its own values packed in a USER record (lnp_xpack.h): {x, bits, min} each, x < 0
                                  * the end; 0: a byte each (UP_XAT, xat) */
    uint8_t xpw;                 /* (2.7) how many of them a row of xpre has (0: xn) */
    const uint8_t *xat;          /* an engine with more than 12 of them: 12 P_* ids it does not use, where a USER record
                                  * keeps P_X12..23 (those read back at their defaults); 0: P_X12.. are not stored */
    uint8_t fltv;                /* (2.6) the P_* value ENV DEST's FLT shows and turns (J-8: EDIT 1's ENV; .cdesc its label,
                                  * range), P_ED_FLT staying at 0; 0: P_ED_FLT */
    /* (2.6, J-CZ1's DCW envelope, the volume's until it is touched) P_X id: the value it shows now (itself, or another's
     * it follows), and before the player turns it (a knob, a fader): made its own, what to say (0: it is) */
    uint32_t (*xshow)(const struct track *t, uint32_t id);
    const char *(*touch)(struct track *t, uint32_t id);
} engine_t;

/* ------------------------------------------------------------ track --- */
enum { ST_NOTE, ST_TIE, ST_REST };
#define SF_ACCENT 1u
#define SF_SLIDE 2u
/* SLOOP 2.7: bits 3..6 of a NOTE step's flags: note k goes on from the step before (not triggered, not released),
 * so notes held in the pattern carry on under a note recorded over them (seq.c rec_note, seq_step_cont). An older
 * SLOOP ignores them (the notes play again there). Bit 2 stays free (the user presets' patterns use 4 for a tie). */
#define SF_CONT0 8u
#define SF_CONT(k) (SF_CONT0 << (k))
#define SF_CONT_ALL (15u * SF_CONT0)
/* SLOOP 2.7.2: bit 7 of a NOTE step's flags (MONO / LEGATO / UNISON parts): played legato, recorded while the note
 * before was still held: the note before is held to it and this one takes over as a held key does (LEGATO: the
 * envelope goes on; a glide only with GLIDE or a SLIDE), not released and played again (seq.c rec_note, seq_step).
 * An older SLOOP ignores it (the note plays again there) */
#define SF_LEG 0x80u
/* the dynamics of a note or a drum hit (2 bits each in the steps): played without velocity
 * (OCT- / OCT+ held on the drum track, the step page) or from a MIDI velocity */
enum { LV_NORM, LV_GHOST, LV_SOFT, LV_HARD };
typedef struct {                 /* a step of a synth part (10 bytes): up to 4 notes (POLY), time, accent, slide */
    uint8_t note[4];
    uint8_t n;                   /* notes in use, 0 = empty */
    uint8_t time;                /* ST_NOTE / ST_TIE / ST_REST */
    uint8_t flags;               /* SF_ACCENT | SF_SLIDE */
    uint8_t vel;
    uint8_t lvl;                 /* 2 bits per note (note k: bits 2k..2k+1): LV_* */
    uint8_t rat;                 /* 2 bits per note: the hits it plays in its step - 1 (ratchet x1..x4) */
} step_t;
#define DRUM_LANES 16            /* the drum track: 16 sounds, one per white key (drums.c LANE_*) */
typedef struct {                 /* a step of the drum track (10 bytes, the size of a step_t) */
    uint8_t on[2];               /* bit per lane */
    uint8_t lvl[4];              /* 2 bits per lane (lane k: byte k / 4, bits 2 (k % 4)..): LV_* */
    uint8_t rat[4];              /* 2 bits per lane: ratchet */
} dstep_t;
_Static_assert(sizeof(step_t) == 10 && sizeof(dstep_t) == 10, "a step is 10 bytes on every track");
/* SLOOP 2.4: per-step nudge (micro timing) and parameter locks (seq.c seq_tick / lock_step) */
#define MICRO_MIN (-32)          /* a step's nudge in 1/64 of its length: half a step early .. */
#define MICRO_MAX 31             /* .. just under half a step late (0 = on the grid) */
#define NLOCK 24                 /* parameter locks per track (several may share a step: other params) */
typedef struct {                 /* a lock: on step `step` the track's p[param] is `val` (4 bytes) */
    uint8_t step;                /* 0xFF = a free slot */
    uint8_t param;               /* P_* (a lockable one: p_lockable) */
    int16_t val;
} plock_t;
#define LOCK_FREE 0xFFu
/* a step's condition (SLOOP 2.4 fill, GLO + key 9 / 10): plays always, only during a fill, never during one */
enum { FC_NORM, FC_FILL, FC_NOFILL };     /* (3: as FC_NORM) */

typedef struct track {
    int16_t p[P_NALL];
    uint8_t engine, preset;      /* engine: what the audio ISR renders */
    uint8_t eng_req;             /* engine the UI asked for (the ISR switches at a block start) */
    uint16_t user;               /* user preset slot + 1 the sound came from (UI), 0 = none (LIVEnPERF 1.4: 16 bits) */
    voice_t v[NVOICE];
    /* LFO */
    uint32_t lfo_ph;
    int32_t lfo_val;             /* Q15 */
    int32_t lfo_fade;            /* Q15 ramp after note-on */
    uint32_t lfo_rnd;
    /* keyboard / arp input: held notes in press order */
    uint8_t held[16];
    uint8_t nheld;
    uint8_t arp_phys;            /* keys physically held for the arp */
    uint8_t latched;             /* HOLD: keep notes after release */
    /* arp runtime (clock units: samples x BPM, fx.c BEAT_U) */
    uint32_t arp_pos;            /* stopped: units into the current arp step */
    uint32_t arp_abs;            /* playing: the arp step of the transport grid last played */
    uint32_t arp_idx;
    uint8_t arp_note;            /* sounding arp note, 0 = none */
    uint8_t arp_new;             /* a chord just started: its first note now */
    uint8_t arp_ch[3];           /* (2.7) MODE CHORD: the other notes sounding with arp_note, 0 = none */
    uint8_t arp_walk;            /* (2.7) MODE WALK: the place in the note list it stands on */
    uint8_t arp_odd;             /* (2.7) stopped: the next arp step is an odd one (its SWG: late) */
    uint32_t arp_off;            /* units to its note-off */
    /* sequencer: synth parts step[], the drum track dstep[] (16 lanes) */
    union {
        step_t step[NSTEP];
        dstep_t dstep[NSTEP];
    };
    int8_t micro[NSTEP];         /* each step's nudge, MICRO_MIN..MICRO_MAX (1/64 of a step; - early, + late) */
    plock_t lock[NLOCK];         /* parameter locks, unsorted (step LOCK_FREE = a free slot) */
    uint8_t fill[NSTEP / 4];     /* each step's condition, 2 bits (seq.c step_fill): FC_* */
    /* the locks in force (seq.c lock_step): the params overridden now, what they were, what the lock set */
    uint8_t lk_n;
    uint8_t lk_param[NLOCK];
    int16_t lk_base[NLOCK];
    int16_t lk_set[NLOCK];
    uint32_t seq_abs;            /* the step of the transport grid last played (seq.c trk_grid), SEQ_NONE */
    int16_t bend, bend_s;        /* 2.6: MIDI pitch bend -8192..8191 (seq.c), and as it glides (voice.c, a block at a time) */
    uint16_t seq_idx;            /* its index in the pattern */
    uint8_t seq_den;             /* the DIV it was played on (a DIV change waits for the next step) */
    uint8_t arp_den;             /* the same for the arp's RATE */
    uint8_t seq_notes[4];        /* sounding seq notes */
    uint8_t seq_n;
    uint8_t seq_hold;            /* last step slides: keep the notes until the next step */
    uint8_t seq_skip;            /* the step playing failed its fill condition: nothing of it sounds */
    uint8_t slide_glide;         /* next legato note glides (slide) */
    uint32_t seq_off;            /* units to the note-off of the step's notes */
    uint8_t seq_active;          /* any step programmed */
    uint8_t rat_done[4];         /* ratchet hits played in this step: per note (synth) */
    uint32_t rat_lanes;          /* .. per lane (drums): 2 bits each */
    uint32_t rskip_abs;          /* live recording put notes into the step about to play: */
    uint8_t rskip_n, rskip[4];   /* do not trigger them again there (they sound already) */
    uint16_t rskip_lanes;        /* (the drum track: lanes) */
    /* live recording of held notes (seq.c rec_hold): the steps they are held into become TIEs */
    uint8_t rh_n, rh_note[4];    /* recorded notes still held, 0 = none */
    uint8_t rh_start;            /* the step they were recorded into */
    uint8_t rh_ties;             /* TIE steps written after it */
    uint8_t rh_last;             /* the last of them; rh_bak: what it held (an early release puts it back) */
    uint32_t rh_last_abs;        /* (its step of the transport grid) */
    step_t rh_bak;
    step_t rh_put;               /* (2.8.3) what the hold wrote into rh_last (an early release puts rh_bak back only over it) */
    uint8_t rh_end;              /* (2.7.1) one of them let go, others still held: the next step, only those go on */
    uint8_t rh_rs;               /* (2.7.1) rh_start is such a step (rh_last, rh_last_abs: it) */
    uint8_t rh_offn, rh_off[4];  /* (2.7.1) the ones let go since the hold's last NOTE step (they end there) */
    uint32_t pass;               /* loops played since PLAY (a recording pass: one undo) */
    /* mono */
    uint8_t mono_stack[8];
    uint8_t nmono;
    uint8_t mono_note;           /* note the MONO / LEGATO / UNISON voice(s) play, 0 = none */
    uint8_t rr;                  /* POLY ROTATE: next voice to try */
    /* mix runtime */
    int32_t lvl;                 /* the LEVEL gain (Q12) of the last block: a change glides (fx.c mix_glide) */
    int32_t gpl, gpr;            /* (2.7) the PAN gains (Q12) of the last block: a change glides too */
    uint8_t mix_on;              /* (2.7) lvl / gpl / gpr hold a block's values (0: the first block starts at its own) */
    int32_t peak;
    int32_t dist_hp, dist_lp1, dist_lp2;   /* DIST insert state (fx.c) */
    int32_t att;                 /* mute / solo fade: attenuation, Q15 (0 = heard; fx.c mix_part, drums_mix) */
    uint8_t dist_on;             /* DIST was on in the last block (its states restart when it comes on) */
    uint8_t tail;                /* blocks to mix after the last voice (the DIST / INSERT tail) */
    uint8_t ins_run;             /* 2.6: the INSERT runs (or fades out) (fx.c track_insert) */
    int16_t armp, aholdp;        /* P_AMODE / P_AHOLD as last seen by the ISR */
    /* engine switch (voice.c engine_block): the old engine's voices fade out, then it switches */
    uint8_t xf_on, xf;           /* fading; blocks of the fade still to render */
    int16_t pe_old[8];           /* P_E0..P_E7 of the sounding engine: the fade renders with these */
    int16_t p_old[P_NALL];      /* 2.6: the whole sound before a preset loaded (voice.c sound_change): the fade's */
    uint8_t pold;                /* 1: a preset loaded, the sounding voices fade out with p_old first */
    uint16_t ins_res;            /* 2.6: |the INSERT's last output| (fx.c: its tail runs until it is ~0) */
    uint8_t ins_xt;              /* 2.6: the blocks it ran past its tail for that (at most 255) */
    uint8_t xp_n, xp_note[4], xp_vel[4];   /* note-ons during the fade, played on the new engine */
} track_t;

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t rec;                 /* live recording armed: bit per track */
    uint8_t sel;                 /* selected track 0..NTRK-1: keys, pages, editor */
    int8_t octave;
    volatile uint8_t solo;       /* bit per track soloed (GLO + key), 0 = none: the others are silent */
    uint32_t tick;               /* sub-blocks since play */
    uint32_t cpu_q8;             /* audio ISR load, 1/256 */
    uint32_t master_q12;
    int32_t batt_raw;            /* smoothed ADC ch3 (battery divider), 0 = not read yet */
} song_t;

static track_t trk[NTRK];        /* the instrument: three parts and the drum track */
static song_t song;
/* (LIVEnPERF, after Felucca #282: a divide by the BPM never by 0, a BPM out of range for a moment; its range is 40..240) */
static inline uint32_t bpm_div(void) { return song.g[G_BPM] >= 40 ? (uint32_t)song.g[G_BPM] : 120u; }

/* The transport clock (seq.c runs it). One unit = one sample at 1 BPM: a beat is BEAT_U units at any
 * tempo, and every division of it (1/4 .. 1/64, the triplets) is a whole number of units. The steps
 * of every track, the arp, the rolls, the click, the SLICER and the song arranger (which counts the
 * same units) all follow it: no rounding, no drift between them, a tempo change moves them together.
 * clk_beat: beats since PLAY, clk_pos: units into that beat, at the start of the block being rendered
 * (events_block advances it by CTL x BPM after the block's events). */
#ifndef FS
#define FS 44100                 /* (as build/gen/felucca_tables.h: tools/gen_tables.py) */
#endif
#define BEAT_U ((uint32_t)FS * 60u)
static volatile uint32_t clk_beat, clk_pos;
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* N_DIV 0..5: beats = 1 / DEN */
#define NDIV_SHORT 6u            /* the divisions inside a beat (N_DIV, the arp's RATE) */
#define NDIV_STEP 9u             /* N_SDIV: + 1/2 note, a bar, two bars (whole beats: DIV_BEATS) */
#define NDIV_DLY 8u              /* N_DLY: + 1/8 and 1/16 dotted */
static const uint8_t DIV_BEATS[3] = {2, 4, 8};
/* a step's length in clock units (N_SDIV order; the arp's RATE uses 0..5) */
static uint32_t div_units(uint32_t div)
{
    return div < NDIV_SHORT ? BEAT_U / DIV_DEN[div] : BEAT_U * DIV_BEATS[(div - NDIV_SHORT) % 3u];
}
/* the delay's TIME in clock units (N_DLY order) */
static uint32_t dly_units(uint32_t d)
{
    return d < NDIV_SHORT ? BEAT_U / DIV_DEN[d] : d == NDIV_SHORT ? BEAT_U * 3u / 4u : d == NDIV_SHORT + 1u ? BEAT_U * 3u / 8u
                                                                                         : BEAT_U * 3u / 2u;   /* 1/4D (2.6) */
}
/* length of one step (N_SDIV order) in samples at the song tempo (rounded down) */
static uint32_t div_samples(uint32_t div) { return div_units(div) / bpm_div(); }
/* length of the delay's TIME (N_DLY order) in samples at the song tempo (rounded down) */
static uint32_t dly_samples(uint32_t d) { return dly_units(d) / bpm_div(); }
/* SLOOP 2.6, after Felucca 1.5.1: REV THROW / ECHO THROW (FX held + OCT- / OCT+, ui_input.c): while held, every
 * track's send to the reverb / the delay goes full, gliding in and out (~12 ms); ECHO THROW also takes the delay's FDBK
 * up to 70 % if it is lower. The song's values never change, nothing is saved or recorded. thr_req: bit 0 the reverb,
 * bit 1 the echo (the UI); thr_rev, thr_dly: the glide now, Q15 (fx.c mix_block, a block at a time) */
static volatile uint8_t thr_req;
/* (2.7.1) MIDI CC 11, EXPRESSION, per track: 127 - its value (0, the default: full). A gain over the track's LEVEL (the
 * drums': GLO > DRUMS LVL), 40 log10(v / 127) dB as GM's: the mix is not touched. CC 121 and a project loaded reset it */
static volatile uint8_t ex_off[NTRK];
static inline int32_t expr_gain(int32_t lvl, uint32_t k)
{
    uint32_t e = 127u - ex_off[k % NTRK];
    return e >= 127u ? lvl : (int32_t)(((uint32_t)lvl * ((e * e * 16384u + 8064u) / 16129u)) >> 14);
}
static volatile uint8_t thr_ed;          /* (2.7) the editor's LIVE page: its own THROWs (editor_live.c), with thr_req's */
/* (2.7) the editor's LIVE page: the master level from there (0: the MASTER knob; 1..127: its level + 1). The knob takes
 * it back when it is turned (main.c); ed_master_k: the knob's reading when the page set it (0xFFFF: not read yet) */
static volatile uint8_t ed_master;
static volatile uint16_t ed_master_k = 0xFFFFu;
static int32_t thr_rev, thr_dly;
static inline int32_t send_thr(int32_t s, int32_t g) { return g ? s + (((127 * 258 - s) * g) >> 15) : s; }   /* s 0..32766 */
#define TSEL (&trk[song.sel])    /* the selected track */
#define TDRUM (&trk[TRK_DRUM])
static int is_drum(const track_t *t) { return t == TDRUM; }
#include "lnp_core.h"                    /* LIVEnPERF: the state its audio side reads (SPACE, the scene's hush, MUTE, MONO) */
/* silent: MUTE, or another track is soloed */
static int trk_silent(const track_t *t)
{
    uint32_t i = (uint32_t)(t - trk);
    return t->p[P_MUTE] || (song.solo && !((song.solo >> i) & 1u));
}
#ifndef RING_PUBLISH                                    /* (LIVEnPERF 2.0: a port on a multicore CPU brings its barrier) */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */
#endif
static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR in main.c) */
/* Two early failed boots -> USB recovery; recovery reset -> mask-ROM UBOOT. */
#include "bootguard.h"
bootguard_t bootguard __attribute__((section(".noinit")));
