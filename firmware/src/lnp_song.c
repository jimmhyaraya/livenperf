/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: songs and the setlist (phase 1).
 *
 * A song is what a live set needs between two tunes: a name, BPM, key, scale, time signature, swing, and up to 8
 * sounds, each with every parameter (the user preset's layout, upreset.c: engine and P_COUNT values). In this phase
 * sounds 1..3 are the three synth parts and sound 4 the drum track, as they are when the song is saved; 5..8 are
 * reserved for the SOUNDS / SCENES pages (UX v0.2, phase 3).
 *
 * Flash: the 80 KiB that SLOOP 2.4 gave the user sample slot USR4 (0xE7000..0xFAFFF, fm1_flash.h FL_USR4), which
 * LIVEnPERF takes for the songs (decided 2026-12-03; USR1..USR3 stay): 10 storage.c objects with their A/B copies,
 * OBJ_SETLIST and 9 song banks of 3 songs (1,280 B each, 3,840 B a bank: exactly ST_PAYLOAD_MAX) = 27 songs. The
 * banks are read where they are (st_xip, as the user presets); a save stages its bank in the project buffer
 * (project.c up_stage) as up_put does, and the tracks are captured straight into it. RAM: the setlist and a few values.
 *
 * UI (SAVE family, after TOOLS): SETLIST (POS, SONG, MOVE, GO), SONG (BPM, KEY, SCALE, SIG), SONGS (SLOT, LOAD,
 * ERASE, SAVE), NAME (the loaded song's name: POS, CHAR, DEL, SAVE). A song chosen while the music plays waits (CUE) and loads at STOP. */
#ifndef UI_SMALL
#define UI_SMALL
#endif
#define LNP_SND 7u                               /* (8 up to v0.2's phase 6.3: the 8th's room holds the PAT notes) */
#define LNP_PER_BANK 14u                        /* (1.4.1, Jim 2026-12-14: songs as references, lnp_song4.h: 14 a bank in 2) */
#define LNP_BANKS 2u
#define LNP_PER_BANK3 4u                        /* (1.4: songs compact, 4 a bank in 7 banks; before, 3 in 9) */
#define LNP_BANKS3 7u
#define LNP_SONGS 27u                            /* (28 places: the setlist object holds 27 songs' scenes) */
#define LNP_OBANKS 9u                            /* (1.0..1.3's banks of 3: OBJ_SONG0..+8; +7, +8 the user presets' now) */
#define LNP_SETMAX 32u
#define LNP_USED 0xA6u
#define LNP_VER3 3u                              /* (1.4's, OBJ_SONG0..+6, converted once) */
#define LNP_VER 4u                               /* 4 (1.4.1): references, lnp_song4.h (lnp_song_t the working record);
                                                  * 3 (1.4): compact (int8 values); 2: 7 sounds and their PAT notes (1: 8
                                                  * sounds, the 8th dropped). 1, 2 and 3 converted at power-on */
#define LNP_SET_MAGIC 0x3154534Cu               /* "LST1" */
#define LNP_NONE 0xFFu
#define LNP_NOFL "UNKNOWN FLASH: NO SAVES"     /* (a flash part fm1_flash_id.h does not know: DevOps P2) */
enum { LNP_SND_EMPTY, LNP_SND_PART, LNP_SND_DRUM };
/* (0.7, Jim 2026-12-08) 16 sounds a song: 1..7 whole (lnp_snd_t, edits kept), 8..16 a factory or user sound as it is,
 * kept as its number in the record's spare bytes (the record's size, the format's version unchanged: an older song's
 * are zeros, none). An edit of one is not kept: STORE it into 1..7, or SAVE it as a USER sound first */
#define LNP_NREF 9u
#define LNP_SNDS (LNP_SND + LNP_NREF)
enum { LNP_REF_NONE, LNP_REF_FAC, LNP_REF_USR };
typedef struct {
    uint8_t kind, a, b, rsv;                     /* LNP_REF_*; FAC: a the engine, b its preset; USR: a the user slot */
} lnp_ref_t;
typedef struct {
    uint8_t kind, engine, preset, user;          /* LNP_SND_*, the engine, its factory preset, user preset + 1 (0 none) */
    char name[8];                                /* (shown; not 0-terminated when 8 long) */
    int8_t p[UP_PMAX];                           /* (1.4) every value fits a byte (tests/lnp_song_test.c), but P_AT: its */
    uint8_t athi;                                /* low byte here, its high byte in athi (LNP_SP, lnp_sp_set) */
} lnp_snd_t;
typedef struct {
    uint8_t used, ver, np, root;                 /* LNP_USED, LNP_VER, P_COUNT when stored, key 0..11 */
    uint8_t scale, sig, rsv0[2];                 /* P_SCALE, the time signature (LNP_SIG) */
    int16_t bpm, swing;                          /* G_BPM, G_SWING */
    char name[12];                               /* ASCII 32..126, 0-padded */
    uint8_t pref[LNP_SND], rsv1[1];              /* (0.9) each sound's bank pattern, 1 + its slot (0: its own, pat[]) */
    lnp_snd_t snd[LNP_SND];
    uint8_t pat[LNP_SND][LNP_PAT16];             /* (v2) each sound's PAT notes (seq.c arp_pat), plen[] of them; 0.9:
                                                  * a bank pattern's first 16 (the sound's own if the bank loses it) */
    uint8_t plen[LNP_SND];
    lnp_ref_t ref[LNP_NREF];                     /* (0.7) sounds 8..16: a factory or user sound as it is, by reference */
    uint8_t rsv2[2];
} lnp_song3_t;
_Static_assert(sizeof(lnp_song3_t) == 784u, "1.4's song record: 784 B (1,280 B before)");
/* (2.0, Jim 2026-12-17: the song's sounds, no T1 / T2 / T3) the working record: 16 equal places, each a sound by
 * reference with the song's own mix (level, pan, mute), PAT arp, bank pattern and LAYER partner, and the song's own
 * drums apart, in snd[LNP_PL_DRUM] (kind LNP_SND_DRUM). Stored as v5 (lnp_song5.h); a v4 record read as 1.4.x plays it */
#define LNP_VER5 5u
#define LNP_PL_DRUM LNP_SNDS                     /* the drums' slot in snd[] (not a place of the list) */
typedef struct {
    uint8_t used, ver, np, root;                 /* LNP_USED, LNP_VER5, P_COUNT, key 0..11 */
    uint8_t scale, sig, rsv0[2];                 /* P_SCALE, the time signature (LNP_SIG); rsv0: lnp_entm */
    int16_t bpm, swing;                          /* G_BPM, G_SWING */
    char name[12];                               /* ASCII 32..126, 0-padded */
    uint8_t pref[LNP_SNDS];                      /* each place's bank pattern, 1 + its slot (0 none) */
    uint8_t layer[LNP_SNDS];                     /* each place's LAYER partner, 1 + its place (0 none; mutual) */
    uint8_t from4, rsv1[3];                      /* 1: read from a v4 record (its links not made layers yet) */
    lnp_snd_t snd[LNP_SNDS + 1u];                /* places 0..15 (LNP_SND_EMPTY / PART), the drums (LNP_PL_DRUM) */
} lnp_song_t;
_Static_assert(__builtin_offsetof(lnp_song_t, pref) == 24u && __builtin_offsetof(lnp_song3_t, pref) == 24u,
               "the songs' header: 24 B, as stored");

/* a song's value i (1.4) */
#define LNP_SP(d, i) ((i) == P_AT ? (int32_t)(int16_t)(uint16_t)((uint32_t)(d)->athi << 8 | (uint8_t)(d)->p[P_AT]) \
                                  : (int32_t)(d)->p[i])
UI_SMALL static void lnp_sp_set(lnp_snd_t *d, uint32_t i, int32_t v)
{
    if (i == P_AT)
        d->athi = (uint8_t)((uint32_t)v >> 8), d->p[i] = (int8_t)(uint8_t)v;
    else if (i < UP_PMAX)
        d->p[i] = (int8_t)(v < -128 ? -128 : v > 127 ? 127 : v);
}
UI_SMALL static void lnp_sp_put(lnp_snd_t *d, const int16_t *v)   /* values 0..P_COUNT - 1 at once (a track's: each in its
                                                                  * range, every range in 8 bits but P_AT's, tested) */
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        d->p[i] = (int8_t)v[i];
    lnp_sp_set(d, P_AT, v[P_AT]);
}
UI_SMALL static void lnp_sp_get(const lnp_snd_t *d, int16_t *v)   /* values 0..UP_PMAX - 1 at once */
{
    uint32_t i;
    for (i = 0; i < UP_PMAX; i++)
        v[i] = d->p[i];
    v[P_AT] = (int16_t)LNP_SP(d, P_AT);
}
/* 1.0..1.3's song (1,280 B, 3 a bank): read once, at power-on, to convert it (lnp_song_conv) */
typedef struct {
    uint8_t kind, engine, preset, user;
    char name[8];
    int16_t p[UP_PMAX];
} lnp_snd2_t;
typedef struct {
    uint8_t used, ver, np, root, scale, sig, rsv0[2];
    int16_t bpm, swing;
    char name[12];
    uint8_t pref[LNP_SND], rsv1[1];
    lnp_snd2_t snd[LNP_SND];
    uint8_t pat[LNP_SND][LNP_PAT16], plen[LNP_SND];
    lnp_ref_t ref[LNP_NREF];
    uint8_t rsv2[1];
} lnp_song2_t;
_Static_assert(sizeof(lnp_song2_t) == 1280u && __builtin_offsetof(lnp_song2_t, snd) == 32u &&
               __builtin_offsetof(lnp_song3_t, snd) == 32u, "the songs of 1.0..1.3: their header as 1.4's");
/* (LIVEnPERF 1.4, Jim 2026-12-13: past 255 USER sounds) a sound's user slot + 1, 0 none. 1.0's byte, user, stays 1..255
 * (0 none); past it the rest in preset, which a user sound has not (0 before): slot + 1 = user + 255 preset. A reference's
 * slot: a, its high byte b (0 before) */
UI_SMALL static uint32_t lnp_su(const lnp_snd_t *d) { return d->user ? d->user + 255u * d->preset : 0u; }
UI_SMALL static void lnp_su_set(lnp_snd_t *d, uint32_t u)
{
    if (u)
        d->user = (uint8_t)((u - 1u) % 255u + 1u), d->preset = (uint8_t)((u - 1u) / 255u);
    else
        d->user = 0;
}
#define lnp_ru(r) ((uint32_t)(r)->a | (uint32_t)(r)->b << 8)   /* a LNP_REF_USR reference's user slot */
_Static_assert(UP_SLOTS < 255u * 255u, "a song's sound: its user slot + 1");
#include "lnp_song4.h"                           /* (1.4.1) a song as stored: lnp_csong_t, lnp_c_pack, lnp_c_unpack */
#define LNP_BANK_LEN ((uint32_t)sizeof(lnp_csong_t) * LNP_PER_BANK)   /* 3,836 B */
#define LNP_BANK3_LEN ((uint32_t)sizeof(lnp_song3_t) * LNP_PER_BANK3)  /* 1.4's: 3,136 B */
typedef struct {
    uint32_t magic;
    uint8_t n, rsv[3];
    uint8_t slot[LNP_SETMAX];                    /* the songs in the set, in order */
} lnp_set_t;
/* a scene (UX v0.2 4.1, phase 3): which of the song's sounds tracks 1..3 play (LNP_NONE: the track silent) and whether
 * the drums play. Up to 8 a song; scene 1 always there. Kept with the setlist (OBJ_SETLIST: 40 B of setlist, then
 * 27 x 8 scenes = 3,496 B, one storage object), the loaded song's in RAM (lnp_scn) */
#define LNP_SCN 8u
#define LNP_SCN_USED 0x5Cu
typedef struct {
    uint8_t used;                                /* LNP_SCN_USED */
    uint8_t snd[3];                              /* tracks 1..3: the song's sound 0..7, LNP_NONE: silent */
    uint8_t drum;                                /* 1: the drum track plays */
    uint8_t arp[3];                              /* tracks 1..3's arpeggiator: 0 the sound's own, else 1 + P_AMODE */
    uint8_t dry;                                 /* bit t: track t without its DLY / REV sends (0: the sound's); bit 3 + t:
                                                  * track t linked (6.4: the keys play the linked tracks together) */
    char name[6];                                /* ASCII 32..126, 0-padded; empty: "PART n" (phase 3, v2) */
    uint8_t col;                                 /* its colour: 0 by its number (LNP_SCOL), 1..8 one of them (phase 6) */
} lnp_scn_t;
/* 7.2: the user grooves, made on the DRUMS GRID and kept with the setlist: up to 16 steps, 6 sounds (lanes), each row
 * 2 bits a step (0 none, 1 NORM, 2 SOFT, 3 HARD) */
#define LNP_UGR 8u
#define LNP_UGRL 6u
typedef struct {
    uint8_t len, div;                            /* steps (0: empty), DIV (N_SDIV) */
    uint8_t lane[LNP_UGRL];
    uint32_t row[LNP_UGRL];
} lnp_ugr_t;
typedef struct {
    lnp_set_t set;
    lnp_scn_t scn[LNP_SONGS][LNP_SCN];
    lnp_ugr_t ugr[LNP_UGR];                      /* (7.2; an older object, without them, still read) */
    uint8_t ped[12];                             /* (8) the pedal's map, its first LNP_PA0 actions, then LNP_PED_OK */
    uint8_t ext[8];                              /* (v0.3) LNP_EXT_OK, QUANT, COUNT IN, the pedal's END and DROP, 3 spare */
    uint8_t rmt[56];                             /* (0.5) the MIDI remote: LNP_RMT_OK, CONTROL, the knobs' mode, the 25
                                                  * controls' codes, their channels, 3 spare (lnp_rmt.c) */
    uint8_t fad[12];                             /* (0.6) the SMK-37's faders A1..B4 (lnp_smk.c), what the storage's
                                                  * payload had left: fad[i] bits 0-4 slot i's code (0: the factory's),
                                                  * bits 5-7 its CC / parameter's bits 0-2; fad[8 + i / 2] its bits
                                                  * 3-6 (i even: the low nibble). The FM-1 keeps them for a backup's
                                                  * sake */
} lnp_setobj_t;
#define LNP_SETOBJ_V1 ((uint32_t)__builtin_offsetof(lnp_setobj_t, ugr))
#define LNP_SETOBJ_V2 ((uint32_t)__builtin_offsetof(lnp_setobj_t, ped))
#define LNP_SETOBJ_V3 ((uint32_t)__builtin_offsetof(lnp_setobj_t, ext))
#define LNP_EXT_OK 0x5Eu
#define LNP_SETOBJ_V4 ((uint32_t)__builtin_offsetof(lnp_setobj_t, rmt))
#define LNP_SETOBJ_V5 ((uint32_t)__builtin_offsetof(lnp_setobj_t, fad))   /* (0.5: 3,828 B, before the faders) */
static uint8_t lnp_fad[12];
/* fad[] in RAM (the SMK-37's faders; lnp_smk.c) */
#define LNP_FD_N 15u                             /* the faders' destinations (lnp_smk.c LNP_FD_*) */
#define LNP_FD_CODE(f, i) ((uint32_t)(f)[i] & 31u)
#define LNP_FD_ARG(f, i) ((uint32_t)(f)[i] >> 5 | (((uint32_t)(f)[8u + (i) / 2u] >> (4u * ((i) & 1u))) & 15u) << 3)
/* code <-> destination (lnp_smk.c LNP_FD_*: 0 OFF 1 LEVEL 2..6 FILTER SPACE DUST PUNCH MASTER 7 REV 8 DLY 9..12 KNOB 1-4
 * 13 SOUND PARAM 14 CC), t the track (SEL T1 T2 T3 DR) where it has one; the web editor's format.js the same.
 * (1.4.3, QA VB-06: codes 2..6 were read one down, a FILTER fader drove LEVEL, MASTER and PUNCH unreachable) */
#define LNP_FD_DEST(c) ((c) >= 27u ? 13u : (c) >= 22u ? 8u : (c) >= 17u ? 7u : (c) >= 12u ? 1u : (c) == 11u ? 14u \
                        : (c) >= 7u ? (c) + 2u : (c) == 1u ? 0u : (c))
#define LNP_FD_ENC(d, t) ((d) == 0u ? 1u : (d) == 1u ? 12u + (t) : (d) <= 6u ? (d) : (d) == 7u ? 17u + (t) \
                          : (d) == 8u ? 22u + (t) : (d) <= 12u ? (d) - 2u : (d) == 13u ? 27u + (t) : 11u)
#define LNP_FD_CPRM 27u                          /* codes 27..31: SOUND PARAM (SEL T1 T2 T3 DR), a P_* it may drive */
#define LNP_FD_POK(id) ((id) < P_COUNT && ((id) >= P_E0 || (!TP[id].names && TP[id].max - TP[id].min >= 16 && (id) != P_SLEN && (id) != P_AT)))
_Static_assert(P_COUNT <= 128u, "a fader's SOUND PARAM: a 7-bit argument");
#define LNP_RMT_OK 0x7Eu
#define LNP_RMT_STOPHI 8u                        /* (2.0.1, QA MAN-2) rmt[54] bit 3: ext[7] 0xC0.. is STOP >'s NOTE 64..127 */
#define LNP_RMT_CABS 16u                         /* (2.4) rmt[54] bit 4: the SMK-37 controller's knobs absolute (lnp_ctl.c) */
#define LNP_RMT_NOAS 32u                         /* (2.4, Jim) rmt[54] bit 5: GLO > SETUP AUTOSAVE OFF (the bank only with SAVE held) */
#define LNP_RMT_LANG 64u                         /* (2.5) rmt[54] bit 6: the loaded language shown, not English (lnp_lang.h) */
static uint8_t lnp_asoff;                        /* (2.4) AUTOSAVE OFF: SONG / NAME and the GRID wait for SAVE held, NOT SAVED */
/* phase 8: what each CC or NOTE of the Show channel does (GLO > MIDI 5). A byte an action: 0..127 that CC, 0x81..0xFF
 * NOTE 1..127 (the same code seq.c lnp_pmap uses), 0x80 OFF. SCN 1-8: a CC by its value (0..7), a NOTE n by n..n + 7 */
#define LNP_PA0 11u                               /* (PUNCH, the 11th: an object with 10, its OK at [10], read) */
#define LNP_PA 15u                                /* (v0.3: END and DROP, kept in ext[3], ext[4]; 2.0 STOP > in ext[7]:
                                                  * 1..0x7F its CC, 0x80 OFF, 0x81..0xFF NOTE 1..127 (0xC0.. with
                                                  * rmt[54] bit 3, 2.0.1); 0 (1.x, never set) or 0xC0.. unmarked (0.9's SMK
                                                  * KEY VELOCITY mark): CC 80; 2.0 MUTE, the
                                                  * master, in ext[5] as its code ^ 0x80 (0: OFF, a 1.x set's) */
#define LNP_PED_OFF 0x80u
#define LNP_PED_OK 0xA5u
enum { LNP_PA_SONGD, LNP_PA_SONGU, LNP_PA_SCND, LNP_PA_SCNU, LNP_PA_TAP, LNP_PA_SCN, LNP_PA_SNDD, LNP_PA_SNDU,
       LNP_PA_LATCH, LNP_PA_MUTE, LNP_PA_PUNCH, LNP_PA_END, LNP_PA_DROP, LNP_PA_STOP, LNP_PA_MALL };
/* (2.4, Jim 2026-12-21: "the parts no longer exist") PART- / PART+ out of the pedal's map while the parts are hidden: not
 * listed, not picked, not answered (BANK- / BANK+ step the banks) */
#define LNP_PA_HID(a) (!lnp_parts_on && ((a) == LNP_PA_SCND || (a) == LNP_PA_SCNU))
static const char *const LNP_PAN[LNP_PA] = {"BANK-", "BANK+", "PART-", "PART+", "TAP", "BANK#", "PRST-", "PRST+",
                                            "LATCH", "DR MUTE", "PUNCH", "END", "DROP", "STOP", "ALL MUTE"};   /* (QA QF-57,
                                                          * the coordinator: DR MUTE, ALL MUTE; was DRUMS, MUTE; 2.1:
                                                          * BANK-, PRST-, were SONG-, SND-) */   /* (2.0 "sounds":
                                                          * SND- + the list, DRUMS (was MUTE) the drums' mute, STOP > what still
                                                          * sounds, MUTE the master's, as before) */
static uint8_t lnp_ped[LNP_PA], lnp_pact;
static uint8_t lnp_home_rm;                       /* HOME held over MIDI (lnp_stage.c lnp_home_poll) */
static uint16_t lnp_ped_hi;                      /* DROP / PUNCH on by their pedal (lnp_midi_poll) */
static uint16_t lnp_ped_trs;                     /* of those, the ones a TRS pedal holds (USB gone: still held, P2) */
static uint32_t lnp_ped_t[LNP_PA];               /* each action's last press (ms) */
#define LNP_PED_DEB 150u                         /* (a second press within it: a bounce, ignored) */
#define LNP_PED_STOP0 80u                        /* (2.0, coordinator, QA MIDI M2) STOP >'s factory CC: 80, a general
                                                  * purpose button's; on 86 it took the remote's PAGES (SELECT) away */
static uint8_t lnp_pfx = PX_STUT, lnp_pon;       /* STAGE KNOB 4: the punch-in effect the pedal's PUNCH holds; held */
static uint16_t lnp_latch;                       /* the latched key, as seq.c lnp_lreq has it (0: none) */
static void lnp_ped_sync(void);
static void lnp_ped_codes(void);
static int lnp_pa_yield(uint32_t a);              /* (2.5) lnp_rmt.c: a hidden PART- / PART+ whose code another has */
static void lnp_rmt_put(uint8_t *r);
static void lnp_rmt_get(const uint8_t *r);
static void lnp_rmt_poll(void);
static uint32_t lnp_rmt_sig(void);
static void lnp_graph_mch(void);
static void lnp_cols_mch(void);
static void lnp_knob_mch(uint32_t slot, int32_t steps);
static void lnp_graph_tch(void);
static void lnp_cols_tch(void);
static void lnp_knob_tch(uint32_t slot, int32_t steps);
static void lnp_code_lbl(char *b, uint32_t c);
static uint32_t lnp_code_step(uint32_t c, int32_t steps);
static int lnp_ped_busy(uint32_t c);                      /* (lnp_rmt.c: a code the pedal map cannot take) */
static void lnp_graph_rmt(void);
static void lnp_cols_rmt(uint32_t g);
static void lnp_knob_rmt(uint32_t g, uint32_t slot, int32_t steps);
static void lnp_mute_tgl(void);
static void lnp_end_tgl(void);
static void lnp_pick_key(uint32_t k);
_Static_assert(sizeof(lnp_ugr_t) == 32u, "user groove layout");
_Static_assert(sizeof(lnp_scn_t) == 16u, "scene layout");
_Static_assert(sizeof(lnp_setobj_t) <= ST_PAYLOAD_MAX, "the setlist and every song's scenes: one storage object");
_Static_assert(sizeof(lnp_snd_t) == 85u, "song sound layout");
_Static_assert(LNP_BANK_LEN <= ST_PAYLOAD_MAX && LNP_PER_BANK * LNP_BANKS >= LNP_SONGS &&
                   LNP_PER_BANK3 * LNP_BANKS3 >= LNP_SONGS, "a bank fits one storage object; the banks the songs");
_Static_assert(LNP_BANK_LEN != LNP_BANK3_LEN && LNP_BANK_LEN != sizeof(lnp_song2_t) * 3u &&
                   LNP_BANK3_LEN != sizeof(lnp_song2_t) * 3u && LNP_BANK_LEN != 3784u,
               "a bank's length tells its format (3784: a USER bank, upreset.c, where 1.4's banks 2..6 were)");
_Static_assert(P_COUNT <= UP_PMAX && P_AT < UP_PMAX, "song sound: P_COUNT");
_Static_assert(OBJ_SONG0 + LNP_OBANKS == OBJ_PATS && OBJ_PATS + 1 == OBJ_UB0, "the song banks, the patterns: storage.c");

static const char *const LNP_SIG[] = {"4/4", "3/4", "2/4", "5/4", "6/8", "7/8", "12/8", "8/4", "5/8"};   /* (1.0.1: 8/4,
                                                 * 5/8 after the others, the songs' indices kept) */
#define LNP_NSIG (sizeof LNP_SIG / sizeof LNP_SIG[0])
static const uint8_t LNP_SIGE[LNP_NSIG] = {8, 6, 4, 10, 6, 7, 12, 16, 5};   /* (v0.3) a bar in eighths; */
static const uint8_t LNP_SIGC[LNP_NSIG] = {2, 2, 2, 2, 3, 2, 3, 2, 2};      /* the count-in clicks every c eighths (3:
                                                 * compound, TAP's dotted beat) */
/* v0.3 (Jim, the live functions): GLO > PLAY's QUANT (0 NOW, 1 1 BAR, 2 2 BARS, 3 4 BARS: a part or a song asked for
 * while playing comes on the bar the phrase ends on) and COUNT IN (0 OFF, 1 a bar of clicks before PLAY), with the set */
static uint8_t lnp_quant, lnp_cin;
#ifndef LNP_PARTS_KEEP
#define LNP_PARTS_KEEP 0                         /* (1.1: the parts gone from the unit; tests/lnp_song_test.c keeps them) */
#endif
#define LNP_PARTS_MK 0x5Bu                       /* ext[5]: the parts shown (lnp_parts_on, lnp_ui.h) */
#define LNP_PADS_MK 0xA0u                        /* ext[6]: 0xA0 | the SMK's pads mode (0 STAGE, 1 PLAY, 2 SOUNDS,
                                                  * 3 SONG + TRACKS: 1.1, 4 ENGINE: 2.0.1) */
#define LNP_VEL_MK 0xC0u                         /* ext[7]: 0xC0 | the SMK's KEY VELOCITY (smk_vel.h VEL_*, 0.9) */
#include "lnp_tips.h"                                    /* (2.2: LNP_HINT_ALLP, STAGE's help, said there once) */
static const char *const LNP_QN[4] = {"NOW", "1 BAR", "2 BARS", "4 BARS"};
static uint8_t lnp_qscn = 0xFFu, lnp_qsong;            /* the part waiting for its bar; 1: the song cued (lnp_cue) too */
static uint32_t lnp_qat;                                /* their bar: a sixteenth of the transport (seq.c lnp_six) */
/* (1.1, Jim 2026-12-11) ENTRY, a sound's: NOW, or ON THE 1. Kept in the song's rsv0 (a bit a sound, 16; an older
 * song's are zeros: NOW; the loaded song's in lnp_entm). (1.2, Jim 2026-12-12) a sound is changed at once, never waits;
 * what waits for the 1 is its arp / PAT, a chord played while playing (lnp_seq.c lnp_on_arp_new, lnp_arp_bar) */
#define LNP_ENTRY(n) ((lnp_entm >> ((n) & 15u)) & 1u)
static uint16_t lnp_entm;                                /* the loaded song's (its rsv0), as a save writes it */

static lnp_set_t lnp_set;
static uint8_t lnp_cur = LNP_NONE;               /* the song loaded (slot), LNP_NONE: none */
static uint8_t lnp_cue = LNP_NONE;               /* a song waiting for STOP */
static uint8_t lnp_spos = LNP_NONE, lnp_qpos = LNP_NONE;   /* their places in the set (a song can be there twice: QA, */
static uint8_t lnp_want = LNP_NONE;              /* Jim's set 2026-12-06); the place asked for with the next lnp_go */
static uint8_t lnp_sig_now;                      /* the loaded song's time signature (SONG > SIG) */
static uint8_t lnp_pos, lnp_slot;                /* SETLIST: the position under edit; SONGS: the slot */
static uint8_t lnp_set_dirty;
static uint32_t lnp_set_t0, lnp_gen;
/* (1.0, Jim 2026-12-09) the set's rsv[0]: bit 0 Show at power-off (as before); with LNP_R0_MK, the TIPS off and the
 * SMK-37's first-power-on GUIDE seen. An object without the mark (before 1.0): TIPS on, the GUIDE seen */
#define LNP_R0_SHOW 1u
#define LNP_R0_TIPOFF 2u
#define LNP_R0_GDONE 4u
#define LNP_R0_TAP8 0x20u                               /* (1.0.1) TAP 8THS: 6/8, 12/8 tapped by eighths */
#define LNP_R0_LT11 0x40u                               /* (1.1) LIGHTS OFF taken to LOW once (lnp_midi.c) */
#define LNP_R2_ALLS 1u                                  /* (1.2.3, rsv[2] bit 0: PC OFF before 0.5, not read since) STAGE's
                                                         * line to every sound, on a unit as new till LIBRARY opens */
#define LNP_R0_MK 0x80u
#define LNP_R0_UP(r) ((uint32_t)(r) & LNP_R0_MK ? (uint32_t)(r) : (uint32_t)(r) | LNP_R0_MK | LNP_R0_GDONE)   /* (a set
                                                          * from before 1.0, marked: its guide stays seen) */
#define LNP_R0_LR(r) (((r) >> 3) & 3u)                  /* (0.9.1, SMK) < > : 0 SONG/PAGE, 1 SONGS, 2 PAGES, 3 OFF */
#define LNP_TAP8() ((lnp_set.rsv[0] & LNP_R0_TAP8) != 0u)
/* (lnp_tips, lnp_gd: lnp_ui.h) */
static const lnp_csong_t *lnp_bank_xip[LNP_BANKS];
/* (0.9, Jim 2026-12-08) the pattern bank: PAT patterns of up to 64 events (P01..P48), one storage object (OBJ_PATS),
 * shared by the songs' sounds (lnp_song_t pref[]). A pattern edited that other sounds use is stored as a new one; one
 * deleted: its sounds play their own first 16 (pat[]). A slot is taken again only once no sound points at it */
#define LNP_NPAT 24u                             /* (Jim 2026-12-08: 24 are plenty; the rest for the grooves) */
#define LNP_PAT_USED 0x50u
typedef struct {
    uint8_t used, len;                           /* LNP_PAT_USED; events */
    char name[8];                                /* (later: a name of its own; "" shows P01..) */
    uint8_t next;                                /* (2.0) the pattern after it (1 + slot, 0: none; else read as 0) */
    uint8_t rsv[5];
    uint8_t ev[ARP_PATN];                        /* as arp_pat (lnp_seq.h) */
} lnp_patrec_t;
/* (0.9, Jim 2026-12-08) the user grooves of up to 64 steps and the 16 sounds, kept beside the patterns: each groove
 * a header (its steps, DIV, the rows it holds) and its rows one after another in the pool, groove 0's first; a row
 * the sound (lane) and its 64 steps, 2 bits each (0 none, 1 NORM, 2 SOFT, 3 HARD). Only the sounds it uses are kept:
 * the pool holds LNP_LGR_ROWS rows for all 8. ok 0: never written here (the setlist object's 16-step one is read);
 * LNP_LGR_OK this one; LNP_LGR_CLR cleared (the older one no more) */
#define LNP_LGR_OK 0x6Bu
#define LNP_LGR_CLR 0x6Cu
#define LNP_LGR_ROW 17u
#define LNP_LGR_ROWS 111u
typedef struct {
    uint8_t ok, len, div, nl;
} lnp_lgrh_t;
typedef struct {
    lnp_patrec_t p[LNP_NPAT];
    lnp_lgrh_t gh[LNP_UGR];
    uint8_t pool[LNP_LGR_ROWS * LNP_LGR_ROW];
} lnp_pbank_t;
_Static_assert(DRUM_LANES == 16 && NSTEP == 64, "a user groove's row: 16 lanes, 64 steps");
_Static_assert(sizeof(lnp_pbank_t) <= ST_PAYLOAD_MAX, "the pattern bank: one storage object");
_Static_assert(LNP_PCH == LNP_NPAT && LNP_NPAT <= 32u && __builtin_offsetof(lnp_patrec_t, next) == 10u && sizeof(lnp_patrec_t) == 80u &&
               __builtin_offsetof(lnp_patrec_t, ev) == 16u && LNP_PAT_USED == 0x50u,
               "the bank's NEXT: byte 10 of each 80 (the editor's)");
static const lnp_pbank_t *lnp_pbank_xip;
static const lnp_setobj_t *lnp_setobj_xip;      /* the setlist object in flash (with the scenes), 0: none / old */
/* (2.4, UX: "U1 ROCK") each USER groove's origin, the factory groove it was made from (1..LNP_NGROOVE; 0 none, "USER 1").
 * Kept in the setlist object's 7.2 ugr[i] once the bank holds USER i (its 7.2 one no more read): len 0, lane[0]
 * LNP_UGO_MK, lane[1] the origin; any unit reads len 0 as none there, the editor's backup carries it as it is */
#define LNP_UGO_MK 0xA7u
static uint8_t lnp_ugo[LNP_UGR];
/* (2.4, the coordinator, QA M-3 / G-3 / M-6) USER i written by the autosave of bank lnp_ugw[i] - 1 and not kept by a
 * SAVE held since (0: none): that bank's autosave takes it again for another factory groove instead of a new USER.
 * Kept in the set with the origin (ugr[i].lane[2]) */
static uint8_t lnp_ugw[LNP_UGR];
/* (QA G-4) that draft as the autosave wrote it (lnp_ugr_hash, 24 bits; ugr[i].lane[3..5]): a USER changed since, by any
 * way (an older version too), is the player's and never taken again */
static uint32_t lnp_ugh[LNP_UGR];
UI_SMALL static uint32_t lnp_scn_groove(const lnp_scn_t *sc);
/* (QA G-4, M-8) bank k stored (cap) or erased: no draft of the bank that was there, nor the USERs the stored one plays */
UI_SMALL static void lnp_ugw_drop(uint32_t k, int cap);
static uint32_t lnp_setobj_len;                  /* its length: sizeof, or LNP_SETOBJ_V1 (no user grooves yet) */
static lnp_scn_t lnp_scn[LNP_SCN];               /* the loaded song's scenes (or the defaults: no song) */
/* (2.2, Auditor M1 of 2.1) a bank left while playing with the set not saved: its scenes, as edited, wait here for the set's
 * save once stopped (lnp_midi.c), not written at the bar; read as if stored (lnp_scn_of). (2.2, Auditor M-1 of 2.2) up to
 * LNP_SCN_PN banks' (128 B each), oldest first: lnp_scn_keep; never the flash while playing */
#define LNP_SCN_PN 4u
/* (2.2, Auditor L-1 of 2.2) the sound runs or is about to: playing, PLAY's wait (COUNT IN's clicks, WAIT 1) or a START /
 * STOP queued. No flash write then (an erase: ~50 ms of silence); the editor's lnp_flash_rc is the same test */
UI_SMALL static uint32_t lnp_audio_busy(void) { return song.playing || transport_req || ci_on || lnp_w1; }
static lnp_scn_t lnp_scn_pd[LNP_SCN_PN][LNP_SCN];
static uint8_t lnp_scn_pk[LNP_SCN_PN];                   /* their songs (slots) */
static uint8_t lnp_scn_pn;                               /* how many wait, 0: none */
UI_SMALL static const lnp_scn_t *lnp_scn_of(uint32_t k)  /* song k's scenes as kept (waiting, else stored), 0: none */
{
    uint32_t i;
    for (i = 0; i < lnp_scn_pn; i++)
        if (k == lnp_scn_pk[i])
            return lnp_scn_pd[i][0].used == LNP_SCN_USED ? lnp_scn_pd[i] : 0;
    return lnp_setobj_xip && k < LNP_SONGS && lnp_setobj_xip->scn[k][0].used == LNP_SCN_USED ? lnp_setobj_xip->scn[k] : 0;
}
static uint8_t lnp_scene;                        /* the scene playing */
static uint8_t lnp_tsnd[3] = {0, 1, 2};          /* the song's sound each part track holds, LNP_NONE: silent / none */
#define lnp_drum_snd LNP_PL_DRUM                 /* (2.0) the song's drums: its own, not a place (snd[LNP_PL_DRUM]) */
static uint8_t lnp_drmute;                       /* (2.0) the loaded song's drums muted (rehearsal; saved with it), apart
                                                 * from PART 1's drums OFF; SHOW mutes TDRUM alone (lnp_play.c) */
/* a scene's arpeggiator / FX on a track over its sound: the track's own values kept (lnp_keep) and put back when a
 * scene without it comes, or written into the sound when it is saved (lnp_snd_from). Bit t + 3k: k 0 P_AMODE, 1 P_DLY,
 * 2 P_REV */
static uint16_t lnp_ovr;
static int16_t lnp_keep[3][3];
static const uint8_t LNP_OVR_P[3] = {P_AMODE, P_DLY, P_REV};
#define LNP_OVR_T(t) (0x49u << (t))

/* ------------------------------------------------------------ the flash --- */
#if FELUCCA_FLASH
static uint32_t lnp_flash_max, lnp_flash_n;              /* (STATS, lnp_stats.c) the longest write (ms), the writes */
UI_SMALL static int lnp_st_save(uint32_t obj, const void *p, uint32_t n)   /* st_save, timed */
{
    uint32_t t0 = fm1_ms, ol = 0;
    const void *o = st_xip(obj, &ol);
    int rc;
    if (o && ol == n && !memcmp(o, p, n))                /* (the same already stored: nothing written, no erase heard; */
        return 0;                                        /* a mode change, SAVE on a saved song: QA C11-3) */
    rc = st_save(obj, p, n);
    t0 = fm1_ms - t0;
    lnp_flash_n++;
    if (t0 > lnp_flash_max)
        lnp_flash_max = t0;
    return rc;
}
#else
static uint32_t lnp_flash_max, lnp_flash_n;
#endif
/* the staging buffer (project.c up_stage, proj_tmp) is the editor's too: BK_PUT gathers an object there, LIST keeps
 * the working project's snapshot (object 0) there (editor.c, the same two flags: tentative definitions). A save on the
 * unit takes it: the transfer is cut off, the editor answered rc 5 (it sends again, Auditor B2) instead of a CRC wrong */
static uint32_t lnp_bk_rd;                               /* the editor's last LIST or GET (lnp_bk.c) */
#if FELUCCA_FLASH
static uint8_t ed_bk_valid, ed_bk_put;
/* the snapshot of 0 kept while the editor reads (3 s after its last LIST or GET): the unsaved check waits, after
 * that it takes the buffer and the snapshot is gone (GET: rc 5, LIST again) instead of a CRC wrong (App Developer) */
#define LNP_ED_STAGING() (ed_bk_put || (ed_bk_valid && fm1_ms - lnp_bk_rd < 3000u))
#else
#define LNP_ED_STAGING() 0
#endif
UI_SMALL static void *lnp_stage_buf(void)
{
#if FELUCCA_FLASH
    ed_bk_put = 0, ed_bk_valid = 0;
#endif
    return up_stage();
}
static void lnp_sc_gone(void);
UI_SMALL static void lnp_bank_find(uint32_t b)
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    if (flash_ok)
        p = st_xip(OBJ_SONG0 + b, &len);
#endif
    lnp_bank_xip[b] = p && len == LNP_BANK_LEN ? (const lnp_csong_t *)p : 0;
    lnp_sc_gone();
    lnp_gen++;
}
/* (1.4, Jim 2026-12-13) 1.0..1.3's banks of 3 songs -> banks of 4, at power-on, every bank written once (a bank not
 * written would be made again at the next power-on, from banks the user presets may have taken since). In order: bank
 * b's songs (4b..4b + 3) come from the old banks 4b / 3.. only, b or after it, not converted yet; a power-off in the
 * middle, the next power-on goes on. OBJ_SONG0 + 7, + 8 are the user presets' banks 6, 7 afterwards (storage.c) */
UI_SMALL static void lnp_song_pack(lnp_song3_t *d, const lnp_song2_t *s)
{
    uint32_t n, i, nc = s->np - 8u;
    memset(d, 0, sizeof *d);
    if (s->used != LNP_USED || (s->ver != 1u && s->ver != 2u) || s->np < 8u || s->np > UP_PMAX || !s->name[0])
        return;
    memcpy(d, s, __builtin_offsetof(lnp_song3_t, snd));  /* (the header, as it was) */
    d->ver = LNP_VER3, d->np = P_COUNT;
    for (n = 0; n < LNP_SND; n++) {                     /* (by count, as lnp_song_np did: before 0.6, P_AT its default) */
        const lnp_snd2_t *o = &s->snd[n];
        lnp_snd_t *w = &d->snd[n];
        memcpy(w, o, 12u);
        if (w->user)                                    /* (a user sound's preset: 1.4's slot past 255; before it, a */
            w->preset = 0;                              /* factory preset left there by 0.x editors: Web Developer) */
        for (i = 0; i < P_COUNT; i++)
            lnp_sp_set(w, i, i >= P_E0 ? o->p[nc + i - P_E0] : i < nc ? o->p[i] : TP[i].def);
    }
    if (s->ver == 2u) {                                 /* (v1: the 8th sound's bytes there, none) */
        memcpy(d->pat, s->pat, sizeof d->pat);
        memcpy(d->plen, s->plen, sizeof d->plen);
        memcpy(d->ref, s->ref, sizeof d->ref);
        for (n = 0; n < LNP_NREF; n++)                  /* (a user sound's: a, b its high byte since 1.4) */
            if (d->ref[n].kind == LNP_REF_USR)
                d->ref[n].b = 0, d->ref[n].rsv = 0;
    }
}
#if FELUCCA_FLASH
UI_SMALL static int lnp_song_v4(void)                    /* 1: the songs are 1.4.1's (both banks) */
{
    uint32_t b, len;
    for (b = 0; b < LNP_BANKS; b++)
        if (!st_xip(OBJ_SONG0 + b, &len) || len != LNP_BANK_LEN)
            return 0;
    return 1;
}
UI_SMALL static void lnp_song_conv(void)
{
    uint32_t b, j, k, len;
    const void *p;
    lnp_song3_t *bk;
    if (!flash_ok)
        return;
    for (b = 0; b < LNP_BANKS && !(st_xip(OBJ_SONG0 + b, &len) && len == LNP_BANK_LEN); b++)
        ;
    for (j = 0; j < 9u && !(st_xip(OBJ_SONG0 + j, &len) && len == sizeof(lnp_song2_t) * 3u); j++)
        ;
    if (b < LNP_BANKS || j >= 9u)                        /* (1.4.1: 1.4's or later, or no song of 1.0..1.3 left) */
        return;
    for (b = 0; b < LNP_BANKS3; b++) {
        p = st_xip(OBJ_SONG0 + b, &len);
        if (p && len == LNP_BANK3_LEN)
            continue;
        bk = (lnp_song3_t *)lnp_stage_buf();
        for (j = 0; j < LNP_PER_BANK3; j++) {
            const void *o;
            k = b * LNP_PER_BANK3 + j;
            o = k < LNP_SONGS ? st_xip(OBJ_SONG0 + k / 3u, &len) : 0;
            if (o && len == sizeof(lnp_song2_t) * 3u)
                lnp_song_pack(&bk[j], (const lnp_song2_t *)o + k % 3u);
            else
                memset(&bk[j], 0, sizeof bk[j]);
        }
        st_save(OBJ_SONG0 + b, bk, LNP_BANK3_LEN);
        fm1_wdt_feed();
    }
}
/* (1.4.1, Jim 2026-12-14) 1.4's 7 banks of 4 -> 2 of 14 (lnp_song4.h), at power-on, once. Bank 0 (songs 1..14, from
 * 1.4's banks 0..3) over 1.4's bank 0, then bank 1 (15..27, from 1.4's 3..6) over 1.4's 1, whose songs bank 0 holds
 * already: a power-off in the middle loses nothing, the next power-on goes on. A bank already 1.4.1's stays; none of
 * 1.4 (a new unit): empty. 1.4's banks 2..6 are the user presets' afterwards (storage.c, upreset.c up_hi) */
UI_SMALL static void lnp_song_conv4(void)
{
    uint32_t b, j, k, len;
    const void *p;
    lnp_csong_t *bk;
    if (!flash_ok)
        return;
    for (b = 0; b < LNP_BANKS; b++) {
        p = st_xip(OBJ_SONG0 + b, &len);
        if (p && len == LNP_BANK_LEN)
            continue;
        bk = (lnp_csong_t *)lnp_stage_buf();
        for (j = 0; j < LNP_PER_BANK; j++) {
            const void *o;
            k = b * LNP_PER_BANK + j;
            o = k < LNP_SONGS ? st_xip(OBJ_SONG0 + k / LNP_PER_BANK3, &len) : 0;
            if (o && len == LNP_BANK3_LEN)
                lnp_c_pack(&bk[j], (const lnp_song3_t *)o + k % LNP_PER_BANK3, LNP_NONE);
            else
                memset(&bk[j], 0, sizeof bk[j]);
        }
        if (st_save(OBJ_SONG0 + b, bk, LNP_BANK_LEN))
            return;
        fm1_wdt_feed();
    }
}
#endif
UI_SMALL static void lnp_pbank_find(void)
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    if (flash_ok)
        p = st_xip(OBJ_PATS, &len);
#endif
    lnp_pbank_xip = p && len == sizeof(lnp_pbank_t) ? (const lnp_pbank_t *)p : 0;
    lnp_gen++;
    lnp_pbank_raw = lnp_pbank_xip ? (const uint8_t *)lnp_pbank_xip->p : 0;
    lnp_pbgen++;
}
UI_SMALL static const lnp_patrec_t *lnp_patrec(uint32_t slot)   /* slot's pattern, 0: none */
{
    const lnp_patrec_t *r = lnp_pbank_xip && slot < LNP_NPAT ? &lnp_pbank_xip->p[slot] : 0;
    return r && r->used == LNP_PAT_USED && r->len && r->len <= ARP_PATN ? r : 0;
}
#include "lnp_song5.h"                           /* (2.0) a song as stored, v5: lnp_c5song_t, lnp_cx_w, lnp_w_c5 */
static const lnp_song_t lnp_song_none;             /* (zeros; 2.0: const, in flash: 1,502 B of RAM back, the Auditor's R1) */
UI_SMALL static const lnp_csong_t *lnp_csong(uint32_t k)   /* song k as stored, 0: none */
{
    const lnp_csong_t *bk = k < LNP_SONGS ? lnp_bank_xip[k / LNP_PER_BANK] : 0;
    return bk ? &bk[k % LNP_PER_BANK] : 0;
}
/* (1.4.1) song k as the working record (2.0: lnp_song5.h lnp_cx_w, a v4 or v5 record), the last LNP_SC ones kept: a pointer stays good
 * while fewer than LNP_SC other songs are asked for; a save (lnp_bank_find) unpacks them again */
#define LNP_SC 4u
static lnp_song_t lnp_sc[LNP_SC];
/* (2.0) a v4 song's LINK (PART 1's dry bits 3-5: tracks played together) -> its places' LAYER, the first two linked
 * tracks' places, both ways (as 1.4.x plays it; a save keeps it as v5) */
UI_SMALL static void lnp_w_links(lnp_song_t *w, uint32_t k)
{
    const lnp_scn_t *sc = lnp_scn_of(k);
    uint32_t t, a = LNP_NONE, b = LNP_NONE;
    if (!w->from4 || !sc)
        return;
    for (t = 0; t < NPART; t++)
        if (((sc->dry >> (3u + t)) & 1u) && sc->snd[t] < LNP_SNDS && w->snd[sc->snd[t]].kind == LNP_SND_PART) {
            if (a == LNP_NONE)
                a = sc->snd[t];
            else if (b == LNP_NONE && sc->snd[t] != a)
                b = sc->snd[t];
        }
    if (b != LNP_NONE && !w->layer[a] && !w->layer[b])
        w->layer[a] = (uint8_t)(b + 1u), w->layer[b] = (uint8_t)(a + 1u);
}
/* (2.0, QA QF-47, QF-48) a record as read, made sane as BK_PUT takes it: a factory sound of an engine this build lacks
 * (REZO): PHYS's INIT (lnp_bk_gone_songs); a USER reference past any unit's slots: no sound (else SAVE wrote it back
 * as it was and BK_PUT turned the backup's bank down) */
UI_SMALL static void lnp_w_sane(lnp_song_t *w)
{
    uint32_t n, su;
    for (n = 0; n < LNP_SNDS; n++) {
        lnp_snd_t *d = &w->snd[n];
        if (d->kind != LNP_SND_PART)
            continue;
        if ((su = lnp_su(d)) > UP_SLOTS_ANY) {
            d->kind = LNP_SND_EMPTY;
            w->pref[n] = 0, w->layer[n] = 0;
        } else if (!su && ENG_LACK(d->engine)) {
            d->engine = (uint8_t)ENGI_PHYS, d->preset = (uint8_t)eng_init_pi(ENGI_PHYS);
        }
    }
}
/* (2.0, coordinator on QA QW-V20-E7: 1.x's LINK is the places' LAYER) a LAYER made on the unit (SONG's LAYER page,
 * lnp_layer_set): the loaded song's partners, unsaved (the red mark) until SAVE stores them (lnp_capture), as a sound's
 * level and pan (UX, coordinator); another song loaded: gone. Mutual, both places sounds */
static uint8_t lnp_lay_k, lnp_lay_new[LNP_SNDS];  /* song + 1 (0: none waiting), each place's partner (1 + place) */
static uint8_t lnp_lay_cp = 0xFFu, lnp_lay_snap[LNP_SNDS];   /* (QA E21) KNOB 2's walk: its place (0xFF none), the pairs before */
/* (2.0, QA QW-V20-E30) a place's level and pan, its player taken by another sound before SAVE: kept here (the red
 * mark, NOT SAVED) until SAVE stores them (lnp_capture) or the song is left, and given back when it plays again */
static uint8_t lnp_mix_k;                        /* song + 1 (0: none kept) */
static uint16_t lnp_mix_has;                     /* the places kept */
static int8_t lnp_mix_lv[LNP_SNDS], lnp_mix_pn[LNP_SNDS];
static uint32_t lnp_mix_mom;                     /* (2.0, QA Web M2) kept as MIDI CC 7 / 10 left them: bit 2n level, 2n + 1
                                                  * pan (momentary: lnp_ccm_back) */
/* (2.7, Jim 2026-12-23) SHOW's volumes by knob (lnp_stage.c lnp_vol_knob): the levels of the bank's places as Show found
 * them, the drums' last; given back when Show ends, gone with the bank */
static uint8_t lnp_vol_k;                        /* song + 1 (0: none taken) */
static int8_t lnp_vol_sv[LNP_SNDS + 1u];
UI_SMALL static void lnp_mix_apply(lnp_song_t *s, uint32_t k)
{
    uint32_t n;
    lnp_snd_t *d;
    if (lnp_mix_k != k + 1u)
        return;
    for (n = 0; n < LNP_SNDS; n++)
        if (((lnp_mix_has >> n) & 1u) && (d = &s->snd[n])->kind == LNP_SND_PART) {
            if (!(LNP_SP(d, P_LEVEL) == LNP_LV5_OWN && lnp_mix_lv[n] == LNP_LV_DEF))   /* (its own: still its own) */
                lnp_sp_set(d, P_LEVEL, lnp_mix_lv[n]);
            if (!(LNP_SP(d, P_PAN) == LNP_PAN_OWN && !lnp_mix_pn[n]))
                lnp_sp_set(d, P_PAN, lnp_mix_pn[n]);
        }
}
UI_SMALL static void lnp_lay_apply(lnp_song_t *s, uint32_t k)
{
    uint32_t n, l;
    if (lnp_lay_k != k + 1u)
        return;
    for (n = 0; n < LNP_SNDS; n++) {
        l = lnp_lay_new[n];
        s->layer[n] = (uint8_t)(l && l - 1u < LNP_SNDS && l - 1u != n && lnp_lay_new[l - 1u] == n + 1u &&
                                        s->snd[n].kind == LNP_SND_PART && s->snd[l - 1u].kind == LNP_SND_PART
                                    ? l
                                    : 0u);
    }
}
static uint8_t lnp_sck[LNP_SC], lnp_scu[LNP_SC], lnp_sct;   /* song + 1 (0: none), its last use */
UI_SMALL static void lnp_sc_gone(void) { memset(lnp_sck, 0, sizeof lnp_sck); }
UI_SMALL static const lnp_song_t *lnp_song(uint32_t k)
{
    const lnp_csong_t *c = lnp_csong(k);
    uint32_t i, o = 0;
    if (!c || c->used != LNP_USED)
        return &lnp_song_none;
    for (i = 0; i < LNP_SC; i++) {
        if (lnp_sck[i] == k + 1u) {
            lnp_scu[i] = ++lnp_sct;
            return &lnp_sc[i];
        }
        if (lnp_sck[o] && (!lnp_sck[i] || (uint8_t)(lnp_sct - lnp_scu[i]) > (uint8_t)(lnp_sct - lnp_scu[o])))
            o = i;                                       /* (an empty one, else the one used longest ago) */
    }
    lnp_cx_w(&lnp_sc[o], c);
    lnp_w_sane(&lnp_sc[o]);
    lnp_w_links(&lnp_sc[o], k);
    lnp_sck[o] = (uint8_t)(k + 1u), lnp_scu[o] = ++lnp_sct;
    return &lnp_sc[o];
}
UI_SMALL static int lnp_used(uint32_t k)
{
    const lnp_csong_t *s = lnp_csong(k);
    return s && s->used == LNP_USED && (s->ver == LNP_VER || s->ver == LNP_VER5) && s->np == P_COUNT && s->name[0];
                                                         /* (older ones converted; 2.0: v4 or v5, by record) */
}
/* (1.4.1) a save: song k's bank into the staging buffer, k as the working record (lnp_ws); lnp_wput packs it back */
static lnp_song_t lnp_ws;
static lnp_csong_t *lnp_wbk;
UI_SMALL static lnp_song_t *lnp_wget(uint32_t k)
{
    const lnp_csong_t *bk = lnp_bank_xip[(k / LNP_PER_BANK) % LNP_BANKS];
    lnp_wbk = (lnp_csong_t *)lnp_stage_buf();
    if (bk)
        memcpy(lnp_wbk, bk, LNP_BANK_LEN);
    else
        memset(lnp_wbk, 0, LNP_BANK_LEN);
    lnp_cx_w(&lnp_ws, &lnp_wbk[k % LNP_PER_BANK]);
    lnp_w_sane(&lnp_ws);
    lnp_w_links(&lnp_ws, k);
    return &lnp_ws;
}
UI_SMALL static int lnp_wput(uint32_t k)                 /* (2.0: written as v5, the bank's others as they are) 0 ok, 2, 3 */
{
    uint32_t b = (k / LNP_PER_BANK) % LNP_BANKS;
    int rc = 3;
    lnp_w_c5((lnp_c5song_t *)&lnp_wbk[k % LNP_PER_BANK], &lnp_ws);
#if FELUCCA_FLASH
    if (flash_ok)
        rc = lnp_st_save(OBJ_SONG0 + b, lnp_wbk, LNP_BANK_LEN) ? 2 : 0;
#endif
    lnp_bank_find(b);
    return rc;
}
static void lnp_slot_label(char *b, uint32_t k);
UI_SMALL static void lnp_name(uint32_t k, char *b)        /* b holds 13 */
{
    const lnp_csong_t *s = lnp_csong(k);
    uint32_t i;
    for (i = 0; s && i < 12u && s->name[i] >= 32 && s->name[i] < 127; i++)
        b[i] = s->name[i];
    while (i && b[i - 1u] == ' ')
        i--;
    b[i] = 0;
    if (!i)                                              /* (a song not named yet, Jim O3: its slot, S07) */
        lnp_slot_label(b, k);
}

static void lnp_capture(lnp_song_t *s, uint32_t k);
static uint8_t lnp_mu_said;                      /* (2.6) lnp_put wrote the drums' mute: 1 on, 2 muted */
static int lnp_on_groove(void);
static void lnp_pats_commit(uint32_t k);                 /* (0.9, the pattern bank: lnp_parts.c) */
static char lnp_nm[13];                          /* NAME: the loaded song's name under edit (lnp_nm_sync) */
static uint8_t lnp_nm_for = LNP_NONE, lnp_nm_pos;
static uint8_t lnp_grid_sel;                     /* the track selected before SEQ opened the GRID (+ 1), 0: none */
#define LNP_CRC_LATER 2u                         /* (lnp_load_crc: taken at the next look; a CRC taken is odd) */
static uint32_t lnp_load_crc;                     /* (lnp_unsaved) the song as loaded, a save's CRC of it; 0: as stored */
static uint8_t lnp_hdr_man;                      /* (2.4, QA G-2: SAVE MANUAL: SONG / NAME changed, not saved: NOT
                                                    * SAVED as any bank edit; SAVE held or BANK SAVED writes it) */
static uint32_t lnp_hdr_t0;                      /* SONG / NAME: (fm1_ms | 1) of the last change not saved yet, 0: none */
static void lnp_nm_to(lnp_song_t *s);
static int lnp_put_hdr(uint32_t k);
static void lnp_grv_auto(void);                 /* (2.4) the GRID edited: saved by itself (lnp_stage.c) */
static uint8_t lnp_cap_nohdr;                    /* (2.0, QA QW-V20-E10) lnp_cap_crc: the header as stored (BPM, swing,
                                                  * key, scale, time, name): what SONG / NAME save by themselves aside */
static uint32_t lnp_cap_crc(void);
static void lnp_pv_end(int give_back);
static void lnp_pv_keys(uint32_t kind);
static uint8_t lnp_act, lnp_act_run, lnp_act_pg = 0xFFu, lnp_addk = 0xFFu;
static uint32_t lnp_arm_at, lnp_arm_ob, lnp_fac_ms, lnp_fac_hold;   /* (1.4.3: lnp_pages.c lnp_armed, ERASE ALL held) */
   /* (lnp_addk: SETLIST's picker, the song SAVE adds; 0xFF NEW SONG) */   /* KNOB 4 ACTION: which, running it, on which page */
static void lnp_knob(uint32_t g, uint32_t slot, int32_t steps);
static uint8_t lnp_pv_osel;                      /* SOUNDS: the track the keys played before KNOB 1 lent them another (+ 1) */
static void lnp_scene_apply(uint32_t n, int cut);
static void lnp_setobj_find(void);
static void lnp_scn_default(lnp_scn_t *sc);
static void lnp_load_now(uint32_t k);
#ifndef LNP_GD_FM1
#define LNP_GD_FM1 1                                     /* (1.2.3: the FM-1's GUIDE; the host tests: 0) */
#endif
#ifndef LNP_ATUN
#define LNP_ATUN 1                                       /* (lnp_parts.c lnp_atun: the factory banks; the host tests: 0) */
#endif
#if LNP_ATUN
static void lnp_atun(void);
#endif
/* song k: captured from the tracks (cap 1, its name kept) or erased (cap 0); its bank staged, then saved. 0 ok */
static void lnp_set_touch(void);
static uint32_t lnp_snd_kind(const lnp_song_t *s, uint32_t n);
/* the parts hidden (0.7): a track on another of the song's sounds than PART 1 puts there (as lnp_scene_apply: a synth
 * sound or an empty one; else none) */
UI_SMALL static int lnp_tsnd_moved(void)
{
    const lnp_song_t *s;
    uint32_t t, w;
    if (lnp_parts_on || lnp_cur == LNP_NONE || lnp_scene)
        return 0;
    s = lnp_song(lnp_cur);
    (void)t;
    w = lnp_scn[0].snd[0];                               /* (2.0: PART 1's first = the sound chosen when it loads) */
    return lnp_place < LNP_SNDS && lnp_snd_kind(s, lnp_place) == LNP_SND_PART && w != lnp_place;
}
UI_SMALL static int lnp_put(uint32_t k, int cap)
{
    lnp_song_t *s;
    if (k >= LNP_SONGS)
        return 1;
    if (cap && lnp_dtw_row &&                           /* (2.4, Auditor M2: the bank's tuning row written first: a power */
        (memcmp(lnp_dtw_kit, lnp_dtw_skit, sizeof lnp_dtw_kit) || memcmp(lnp_dtw_v, lnp_dtw_sv, sizeof lnp_dtw_v)))
        settings_save();                                 /* cut between leaves no bank naming a row never written; also a save into another bank, Auditor L-A) */
    if (cap)
        lnp_pats_commit(k);                              /* (0.9: the long PATs into the bank first: the same buffer) */
    s = lnp_wget(k);
    if (cap) {
        lnp_pv_end(1);                               /* (what the track had, not what SOUNDS lets you hear) */
        lnp_bun_save();                              /* (2.4, QA Web G-1: nor ALL PRESETS) */
        char nm[12];
        if (!lnp_used(k))
            memset(s, 0, sizeof *s);
        if (lnp_cur != LNP_NONE && lnp_cur != k && lnp_used(lnp_cur)) {   /* saved as another song: all its sounds */
            memcpy(nm, s->name, sizeof nm);
            memcpy(s, lnp_song(lnp_cur), sizeof *s);
            memcpy(s->name, nm, sizeof nm);
        }
        if (lnp_tsnd_moved()) {                         /* (0.7: the parts hidden, PART 1 plays what the tracks
                                                         * play when the song is saved: SOUNDS' TO, the keys, the pads) */
            lnp_scn[0].snd[0] = lnp_place;               /* (2.0: the chosen sound; 1.4.x plays it on T1) */
            lnp_set_touch();
        }
        {   /* (2.6, UX) the drums muted while playing: not kept with something else saved; on GROOVE it is, and said */
            const lnp_snd_t *dr = &s->snd[LNP_PL_DRUM];
            uint32_t om = dr->kind == LNP_SND_DRUM && LNP_SP(dr, P_MUTE);
            lnp_capture(s, k);
            lnp_mu_said = (uint8_t)(k == lnp_cur && lnp_on_groove() && om != lnp_drmute ? 1u + lnp_drmute : 0u);
            if (!lnp_mu_said)
                lnp_sp_set(&s->snd[LNP_PL_DRUM], P_MUTE, (int32_t)om);
        }
        if (k == lnp_cur && lnp_nm_for == k) {           /* (the name under edit, not saved yet, with it) */
            lnp_nm_to(s);
            lnp_hdr_t0 = 0;
        }
        if (k == lnp_cur) {
            lnp_hdr_man = 0;
        }
    } else {
        memset(s, 0, sizeof *s);
    }
    {
        int rc = lnp_wput(k);
        if (!rc)
            lnp_ugw_drop(k, cap);                        /* (QA G-3, G-4, M-8) */
        if (k == lnp_cur)
            lnp_load_crc = 0;                            /* (stored as it is now) */
        if (!rc && cap && lnp_lay_k == k + 1u)
            lnp_lay_k = 0;                               /* (2.0, E7: the LAYER made, stored) */
        if (!rc && cap && lnp_mix_k == k + 1u)
            lnp_mix_k = 0;                               /* (2.0, E30: the levels kept, stored) */
        return rc;
    }
}

UI_SMALL static void lnp_set_clean(void)                 /* only songs that exist, each a valid slot */
{
    uint32_t i, n = 0;
    if (lnp_set.n > LNP_SETMAX)
        lnp_set.n = 0;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] < LNP_SONGS && lnp_used(lnp_set.slot[i]))
            lnp_set.slot[n++] = lnp_set.slot[i];
    lnp_set.n = (uint8_t)n;
    if (lnp_pos > lnp_set.n)
        lnp_pos = lnp_set.n;
}
/* the setlist object: the set, every song's scenes as stored, the loaded song's from RAM; staged as a bank is */
UI_SMALL static lnp_setobj_t *lnp_set_stage(void)        /* the setlist object as it is now, staged (up_stage) */
{
    lnp_setobj_t *o = (lnp_setobj_t *)lnp_stage_buf();
    uint32_t i;
    lnp_set.magic = LNP_SET_MAGIC;
    memset(o, 0, sizeof *o);
    if (lnp_setobj_xip)
        memcpy(o, lnp_setobj_xip, lnp_setobj_len);
    o->set = lnp_set;
    memcpy(o->ped, lnp_ped, LNP_PA0);
    o->ped[LNP_PA0] = LNP_PED_OK;
    o->ext[0] = LNP_EXT_OK, o->ext[1] = lnp_quant, o->ext[2] = lnp_cin;
    o->ext[3] = lnp_ped[LNP_PA_END], o->ext[4] = lnp_ped[LNP_PA_DROP];
    o->ext[5] = lnp_parts_on ? LNP_PARTS_MK : (uint8_t)(lnp_ped[LNP_PA_MALL] ^ 0x80u);   /* (0.7: the parts shown; a 0.6
                                                          * draft's pressure was here. 2.0: the master MUTE's code ^ 0x80, the
                                                          * parts gone since 1.1: units 1.1..1.4.x do not read it, 0.7..1.0
                                                          * show the parts only for NOTE 91 (0x5B)) */
#if LNP_PADS
    o->ext[6] = (uint8_t)(LNP_PADS_MK | lnp_smk_play);   /* (0.7: the SMK's pads mode, remembered) */
#endif
    if (lnp_ped[LNP_PA_STOP] != LNP_PED_STOP0 || (o->ext[7] && o->ext[7] < 0xC0u))   /* (2.0: STOP >; at its CC 80
                                                          * a 1.x byte that reads as it (0, the SMK's KEY VELOCITY mark
                                                          * 0xC0..) is kept as it was; CC 0 reads back as 80) */
        o->ext[7] = lnp_ped[LNP_PA_STOP];               /* (2.0.1, QA MAN-2: NOTE 64..127 too, 0xC0.., marked) */
                                                         /* (1.0, DevOps: the FM-1 keeps ext[6] as read: an SMK's set
                                                          * through an FM-1 and back keeps its pads) */
    lnp_rmt_put(o->rmt);
    if (o->ext[7] >= 0xC0u && o->ext[7] == lnp_ped[LNP_PA_STOP])
        o->rmt[54] |= LNP_RMT_STOPHI;                   /* (2.0.1: this ext[7] is STOP >'s NOTE, not 0.9's mark) */
    memcpy(o->fad, lnp_fad, sizeof lnp_fad);
    for (i = 0; i < LNP_UGR; i++)                       /* (2.4) the USER grooves' origins, where the bank has them */
        if (lnp_pbank_xip && lnp_pbank_xip->gh[i].ok) {
            memset(&o->ugr[i], 0, sizeof o->ugr[i]);
            if (lnp_ugo[i] || lnp_ugw[i])
                o->ugr[i].lane[0] = LNP_UGO_MK, o->ugr[i].lane[1] = lnp_ugo[i], o->ugr[i].lane[2] = lnp_ugw[i],
                o->ugr[i].lane[3] = (uint8_t)lnp_ugh[i], o->ugr[i].lane[4] = (uint8_t)(lnp_ugh[i] >> 8),
                o->ugr[i].lane[5] = (uint8_t)(lnp_ugh[i] >> 16);
        }
    return o;
}
UI_SMALL static void lnp_set_save(void)
{
    lnp_setobj_t *o = lnp_set_stage();
    int rc = 0;
    uint32_t i;
    for (i = 0; i < lnp_scn_pn; i++)                     /* (2.2, M1: the banks left while playing; the loaded */
        memcpy(o->scn[lnp_scn_pk[i]], lnp_scn_pd[i], sizeof lnp_scn_pd[i]);   /* song's own after them, the newer) */
    if (lnp_cur < LNP_SONGS)
        memcpy(o->scn[lnp_cur], lnp_scn, sizeof lnp_scn);
#if FELUCCA_FLASH
    if (flash_ok)
        rc = lnp_st_save(OBJ_SETLIST, o, sizeof *o);
    else
        ui_message(LNP_NOFL), rc = 1;
#endif
    lnp_setobj_find();
    if (!rc)
        lnp_scn_pn = 0;                                  /* (written: read from the flash now; not written: still read
                                                          * from here, as before the flash kept nothing) */
    lnp_set_dirty = 0;
}

UI_SMALL static void lnp_set_touch(void) { lnp_set_dirty = 1; lnp_set_t0 = fm1_ms; lnp_gen++; }

/* Robustness: a reset that is not a power-on (watchdog, fault) comes back on the song and scene it left, stopped.
 * The record lives in .noinit RAM; a power-on clears it (main.c sets lnp_warm). tries: once only, so a song that
 * resets the unit again gives the usual power-on next time. */
#define LNP_RST_MAGIC 0x4C4B5032u                        /* (2.5: with the volume; ..31: 2.4's, not read) */
#define LNP_FAC_MAGIC 0x4C4E5046u                        /* a RESET (lnp_factory_poll) just done */
static struct { uint32_t magic, cur : 8, scene : 8, show : 1, tries : 1, vol : 14, chk; } lnp_rst __attribute__((section(".noinit")));
#if BOARD_SMK37                                          /* (2.5, QA: the SMK's volume is an endless knob and SHOW writes nothing: */
#define LNP_RST_VOL ((uint32_t)smk_master)               /* a reset there came back at the flash's, much louder) */
#else
#define LNP_RST_VOL 0u
#endif
static uint8_t lnp_warm, lnp_resumed;
static void lnp_play_place(uint32_t place);
static uint8_t lnp_cur0;                                 /* (2.5) the power-on's bank: nothing to write till another */
_Static_assert(LNP_SONGS < 32u, "ui.c vol_put: the last bank + 1 in 5 bits");
static uint32_t lnp_scn_count(void);
static uint32_t lnp_rst_sum(void)
{
    return ~(lnp_rst.magic + lnp_rst.cur + ((uint32_t)lnp_rst.scene << 8) + ((uint32_t)lnp_rst.show << 16) +
             ((uint32_t)lnp_rst.tries << 17) + ((uint32_t)lnp_rst.vol << 18));
}
static int lnp_rst_ok(void) { return lnp_rst.magic == LNP_RST_MAGIC && lnp_rst.chk == lnp_rst_sum(); }
static void lnp_pfx_set(void)                            /* PUNCH's effect as the set keeps it: rehearsal's */
{
    uint32_t f = (lnp_set.rsv[2] >> 2) & 31u;
    lnp_pfx = (uint8_t)(f < PUNCH_NFX ? f : PX_STUT);
}
static void lnp_rst_put(uint32_t tries)
{
    if (lnp_rst.magic == LNP_FAC_MAGIC)
        return;                                          /* (a RESET waits for its reset: kept) */
    lnp_rst.magic = LNP_RST_MAGIC;
    lnp_rst.cur = lnp_cur, lnp_rst.scene = lnp_scene, lnp_rst.show = lnp_show & 1u, lnp_rst.tries = tries & 1u, lnp_rst.vol = LNP_RST_VOL;
    lnp_rst.chk = lnp_rst_sum();
}

/* GLO > DEVICE SETUP, FACTORY (Jim, 2026-12-06): every object this firmware stores (the settings, SLOOP's projects,
 * presets and autosave, the FM6 bank, the setlist and the songs) erased, then a reset: the unit starts as new. Only
 * the copies that hold this store's commit record (what another firmware or the unit's maker keeps there stays as
 * it is: the radio's calibration); the user samples stay too. Stopped and out of Show only (lnp_pages.c). Run a
 * frame after it was asked, so the screen says it first */
#ifdef FM1_P3_PR_PWR
#define LNP_REBOOT() fm1_reboot()
#else
static uint8_t lnp_rebooted;                             /* (the host tests and the emulator: a reset asked) */
#define LNP_REBOOT() (lnp_rebooted = 1)
#endif
static uint32_t lnp_fac_t;
UI_SMALL static void lnp_factory_poll(void)
{
#if FELUCCA_FLASH
    uint32_t o, c;
    st_hdr_t h;
    if (!lnp_fac_t || fm1_ms - lnp_fac_t < 100u)
        return;
    lnp_fac_t = 0;
    if (!flash_ok) {                                     /* (a part not known: never written, Auditor F2) */
        ui_message(LNP_NOFL);
        return;
    }
#if BOARD_SMK37
    if (st_foreign && st_take(1)) {                      /* (2.7.2: ERASE ALL held 3 s is an answer too) */
        ui_message("ERASE FAILED");
        return;
    }
#endif
    for (o = 0; o < OBJ_COUNT; o++)
        for (c = 0; c < 2u; c++)
            if (!st_head(o, c, &h)) {
                st_erase(st_sector(o, c));
                fm1_wdt_feed();
            }
    memset(proj_slot, 0, sizeof proj_slot);              /* (.noinit: a warm reset would write them back) */
    settings.magic = 0;                                  /* (.noinit too: the theme, LOW CUT as new, Auditor F1) */
    lnp_rst.magic = LNP_FAC_MAGIC;                       /* (nor the song and part come back; the next boot stores the */
    LNP_REBOOT();                                        /* settings with the panel's map kept: lnp_boot) */
#endif
}

/* the setlist object as stored: the set, the Show channel, PC, OUTPUT, the pedal, QUANT, COUNT IN, PUNCH's effect (at
 * power-on, and after the web editor wrote it: lnp_bk.c) */
UI_SMALL static void lnp_set_read(void)
{
    uint32_t b;
    memset(&lnp_set, 0, sizeof lnp_set);
    lnp_scn_pn = 0;                                      /* (2.2, M1: the set as stored wins, the editor's too) */
    lnp_setobj_find();
    if (lnp_setobj_xip)
        memcpy(&lnp_set, &lnp_setobj_xip->set, sizeof lnp_set);
#if FELUCCA_FLASH
    else if (flash_ok && st_load(OBJ_SETLIST, &lnp_set, sizeof lnp_set) != (int)sizeof lnp_set)   /* (0.2 dev, before
                                                         * the scenes: the set alone) */
        memset(&lnp_set, 0, sizeof lnp_set);
#endif
    if (lnp_set.magic != LNP_SET_MAGIC)
        memset(&lnp_set, 0, sizeof lnp_set);
    lnp_set_clean();
    lnp_mch = lnp_set.rsv[1] <= 16u ? lnp_set.rsv[1] : 0u;   /* (phase 4: the Show channel; 0.5: it and PC in rmt[], */
                                                         /* lnp_rmt_get; rsv[2] bit 0, PC OFF before 0.5: not read) */
    fx_mono = (uint8_t)((lnp_set.rsv[2] >> 1) & 1u);     /* (the menu's OUTPUT, with the set) */
    lnp_tips = !(lnp_set.rsv[0] & LNP_R0_MK) || !(lnp_set.rsv[0] & LNP_R0_TIPOFF);   /* (1.0) */
    for (b = 0; b < LNP_PA; b++)
        lnp_ped[b] = (uint8_t)(20u + b);                 /* (by default CC 20..31, phase 4's 20..25 as they were; */
    lnp_ped[LNP_PA_DROP] = 85u;                          /* DROP CC 85: 32 is the bank select's LSB, Jim 2026-12-05) */
    lnp_ped[LNP_PA_STOP] = LNP_PED_STOP0;                /* (2.0: STOP > CC 80; QA MIDI M2) */
    lnp_ped[LNP_PA_MALL] = LNP_PED_OFF;                  /* (2.0: the master MUTE OFF, a pedal of 1.x unchanged) */
    if (lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V3 && lnp_setobj_xip->ped[LNP_PA0] == LNP_PED_OK)
        memcpy(lnp_ped, lnp_setobj_xip->ped, LNP_PA0);
    else if (lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V3 && lnp_setobj_xip->ped[LNP_PA0 - 1u] == LNP_PED_OK)
        memcpy(lnp_ped, lnp_setobj_xip->ped, LNP_PA0 - 1u);   /* (before PUNCH: its 10, PUNCH on CC 30) */
    lnp_quant = lnp_cin = lnp_parts_on = 0;
#if LNP_PADS
    lnp_smk_play = 2u;                                   /* (0.7, a unit as new: the pads on the song's SOUNDS) */
#endif
    if (lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V4 && lnp_setobj_xip->ext[0] == LNP_EXT_OK) {
        lnp_quant = lnp_setobj_xip->ext[1] & 3u, lnp_cin = lnp_setobj_xip->ext[2] & 1u;   /* (v0.3; before: NOW, OFF, */
        lnp_ped[LNP_PA_END] = lnp_setobj_xip->ext[3], lnp_ped[LNP_PA_DROP] = lnp_setobj_xip->ext[4];   /* CC 31, 32) */
        if (lnp_setobj_xip->ext[7] && (lnp_setobj_xip->ext[7] < 0xC0u ||   /* (2.0: STOP >; 0: a 1.x set, 0xC0..: */
            (lnp_setobj_len >= LNP_SETOBJ_V5 && lnp_setobj_xip->rmt[0] == LNP_RMT_OK &&   /* 0.9's KEY VELOCITY mark, */
             (lnp_setobj_xip->rmt[54] & LNP_RMT_STOPHI))))  /* CC 80; 2.0.1: NOTE 64..127, marked in rmt[54]) */
            lnp_ped[LNP_PA_STOP] = lnp_setobj_xip->ext[7];
        lnp_parts_on = LNP_PARTS_KEEP && lnp_setobj_xip->ext[5] == LNP_PARTS_MK;
        if (!lnp_parts_on)                               /* (2.0: the master MUTE; 0, a 1.x set's: OFF) */
            lnp_ped[LNP_PA_MALL] = (uint8_t)(lnp_setobj_xip->ext[5] ^ 0x80u);   /* (1.1, Jim 2026-12-11: no parts;
                                                          * the host tests of their code keep them) */
#if LNP_PADS
        if ((lnp_setobj_xip->ext[6] & 0xF8u) == LNP_PADS_MK && (lnp_setobj_xip->ext[6] & 7u) < LNP_PADS_N)
            lnp_smk_play = lnp_setobj_xip->ext[6] & 7u;  /* (2.0.1: 4 ENGINE, 0xA4: 2.0 reads no mode there) */
#endif
#if BOARD_SMK37
        /* (1.2) 0.9's KEY VELOCITY (ext[7]) no longer read: the factory curves per engine (lnp_vel.h); still written */
#endif
    }
    lnp_pfx_set();
    lnp_rmt_get(lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V5 ? lnp_setobj_xip->rmt : 0);
    if (lnp_setobj_xip && lnp_setobj_len == sizeof(lnp_setobj_t))
        memcpy(lnp_fad, lnp_setobj_xip->fad, sizeof lnp_fad);
    else
        memset(lnp_fad, 0, sizeof lnp_fad);              /* (before 0.6: the factory's faders) */
    lnp_ped_sync();
}
/* power-on (felucca_init): the banks and the setlist */
#define LNP_PAD_P0 50u                                   /* (0.9.3) the pads' curve: its first point at most */
UI_SMALL static void lnp_boot(void)
{
    uint32_t b;
#if FELUCCA_FLASH
    lnp_song_conv();                                     /* (1.4: songs compact, once) */
    lnp_song_conv4();                                    /* (1.4.1: songs as references, once) */
    up_hi = (uint8_t)lnp_song_v4();                      /* (1.4's banks 2..6 the user presets' now: upreset.c) */
    for (b = UP_NBANK3; b < UP_NBANK; b++)               /* (up_boot found 1.4's songs there, if any: none) */
        up_bank_find(b);
#else
    up_hi = 1;
#endif
    for (b = 0; b < LNP_BANKS; b++)
        lnp_bank_find(b);
    lnp_pbank_find();
    lnp_set_read();
#if BOARD_SMK37                                          /* (0.9.3, Jim on the Elite) the pads' velocity: the factory curve's
                                                          * first point at most LNP_PAD_P0. Some units keep 220 there: a
                                                          * soft hit under it played velocity 1 (hard pads; a mono sound
                                                          * dull at each new pad). 50 is the stock default (Snoop37) and
                                                          * the Pro's, its next points far above */
    for (b = 0; b < SMK_NPAD; b++)
        if (smk_trim_pad[b][0] > LNP_PAD_P0 && smk_trim_pad[b][1] > LNP_PAD_P0)
            smk_trim_pad[b][0] = LNP_PAD_P0;
#endif
    if ((BOARD_SMK37 || LNP_GD_FM1) &&                   /* (the host tests: no FM-1 GUIDE, tests/hostsim.c) */
        !lnp_setobj_xip) {                               /* (1.0) the GUIDE: a unit as new (1.2.3: the FM-1 too). 2.4 (Jim
                                                          * 2026-12-21): only then; was also one that left it with HOME,
                                                          * shown again after an update. The SMK's GLO > INFO GUIDE
                                                          * opens it any time */
        lnp_set.rsv[0] |= LNP_R0_MK;                     /* (the factory set keeps it: again at the next power-on) */
        lnp_gd = 1;
    }
#if LNP_ATUN && FELUCCA_FLASH
    if (flash_ok && !lnp_setobj_xip && !lnp_set.n) {     /* (nothing stored: the factory banks, lnp_parts.c lnp_atun; a
                                                          * unit with songs or a setlist object: never, an update keeps them) */
        for (b = 0; b < LNP_SONGS && !lnp_used(b); b++)
            ;
        if (b >= LNP_SONGS)
            lnp_atun();
    }
#endif
    lnp_scn_default(lnp_scn);
    lnp_scene = 0;
    lnp_tsnd[0] = 0, lnp_tsnd[1] = 1, lnp_tsnd[2] = 2;
    lnp_cur = lnp_cue = LNP_NONE;
    if ((lnp_set.rsv[0] & LNP_R0_SHOW) && lnp_set.n) {   /* switched off in Show: Show again, on the set's first song */
        lnp_show = 1;
        lnp_stage = 1;
        lnp_load_now(lnp_set.slot[0]);
    } else {                                             /* rehearsal: STAGE too, on the last bank, else the set's first song (none: the first
                                                          * song stored), not on SLOOP's screen */
        lnp_show = 0;
        lnp_stage = 1;
        for (b = 0; !lnp_set.n && b < LNP_SONGS && !lnp_used(b); b++)
            ;
        if (bank_last && bank_last <= LNP_SONGS && lnp_used(bank_last - 1u)) {
            lnp_load_now(bank_last - 1u);                /* (2.5, Jim 2026-12-22: the bank played last) */
            if (place_kept < LNP_SNDS)
                lnp_play_place(place_kept);              /* (2.6: and its preset; one gone: the bank's first, as ever) */
        } else if (lnp_set.n)
            lnp_load_now(lnp_set.slot[0]);
        else if (b < LNP_SONGS)
            lnp_load_now(b);
    }
    lnp_resumed = 0;
#if FELUCCA_FLASH
    if (lnp_rst.magic == LNP_FAC_MAGIC && flash_ok)      /* after a RESET: the settings as new, the buttons' and knobs' */
        settings_save();                                 /* map (panel, .noinit) kept, so a power-off loses no calibration */
#endif
#if BOARD_SMK37
    if (lnp_warm && lnp_rst_ok() && lnp_rst.vol <= 1023u && (lnp_rst.show || lnp_rst.vol >= (uint32_t)VOL_MIN))
        smk_master = (int32_t)lnp_rst.vol;               /* (as it was left, whatever comes back; but not mute out of SHOW:
                                                          * an update's reset would look like a dead unit, QA S25-06) */
#endif
    if (!lnp_warm || lnp_rst.magic == LNP_FAC_MAGIC)
        lnp_rst.magic = 0;
    else if (lnp_rst_ok() && lnp_rst.tries < 1u && lnp_rst.cur < LNP_SONGS && lnp_used(lnp_rst.cur)) {
        uint32_t k = lnp_rst.cur, sc = lnp_rst.scene;
        lnp_rst.tries = 1, lnp_rst.chk = lnp_rst_sum();   /* (counted first: a reset in the load is the last try) */
        lnp_show = lnp_rst.show & 1u;
        lnp_load_now(k);
        if (sc < lnp_scn_count())
            lnp_scene_apply(sc, 1);
        lnp_rst_put(1);                                  /* (a reset within 10 s: the usual boot) */
        lnp_resumed = 1;
        ui_say("RESUMED", "");
    }
    lnp_cur0 = lnp_cur;
    place_last = place_kept;                              /* (2.6: SHOW's own first bank: the last one's as it was) */
    if ((!lnp_show && (!bank_last || bank_last == lnp_cur + 1u)) || place_last >= LNP_SNDS)
        place_last = lnp_place < LNP_SNDS && !lnp_show ? lnp_place : 0u;   /* (what sounds now: nothing to write) */
    if (place_kept >= LNP_SNDS)
        place_kept = place_last;
    lnp_ly_off = lnp_show ? 0xFEu : LNP_LY_REH;
    if (!lnp_show && !lnp_resumed) {                     /* (0.7: the way to the sounds, 2 s at power-on (QA, 16-dic: it hid the foot); never in Show) */
        ui_message(LNP_HINT_ALLP);
        ui.msg_t = 100;
    }
#if FELUCCA_FLASH
    if (!flash_ok) {                                     /* (a flash part not known: nothing is ever written, said) */
        ui_message(LNP_NOFL);
        ui.msg_t = 255;
    }
#endif
}
