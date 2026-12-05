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
#define LNP_PER_BANK 3u
#define LNP_BANKS 9u
#define LNP_SONGS (LNP_PER_BANK * LNP_BANKS)
#define LNP_SETMAX 32u
#define LNP_USED 0xA6u
#define LNP_VER 2u                               /* 2: 7 sounds and their PAT notes (1: 8 sounds, the 8th dropped) */
#define LNP_SET_MAGIC 0x3154534Cu               /* "LST1" */
#define LNP_NONE 0xFFu
enum { LNP_SND_EMPTY, LNP_SND_PART, LNP_SND_DRUM };
typedef struct {
    uint8_t kind, engine, preset, user;          /* LNP_SND_*, the engine, its factory preset, user preset + 1 (0 none) */
    char name[8];                                /* (shown; not 0-terminated when 8 long) */
    int16_t p[UP_PMAX];
} lnp_snd_t;
typedef struct {
    uint8_t used, ver, np, root;                 /* LNP_USED, LNP_VER, P_COUNT when stored, key 0..11 */
    uint8_t scale, sig, rsv0[2];                 /* P_SCALE, the time signature (LNP_SIG) */
    int16_t bpm, swing;                          /* G_BPM, G_SWING */
    char name[12];                               /* ASCII 32..126, 0-padded */
    uint8_t rsv1[8];
    lnp_snd_t snd[LNP_SND];
    uint8_t pat[LNP_SND][ARP_PATN];              /* (v2) each sound's PAT notes (seq.c arp_pat), plen[] of them */
    uint8_t plen[LNP_SND];
    uint8_t rsv2[37];
} lnp_song_t;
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
    lnp_scn_t scn[LNP_PER_BANK * LNP_BANKS][LNP_SCN];
    lnp_ugr_t ugr[LNP_UGR];                      /* (7.2; an older object, without them, still read) */
    uint8_t ped[12];                             /* (8) the pedal's map, its first LNP_PA0 actions, then LNP_PED_OK */
    uint8_t ext[8];                              /* (v0.3) LNP_EXT_OK, QUANT, COUNT IN, the pedal's END and DROP, 3 spare */
} lnp_setobj_t;
#define LNP_SETOBJ_V1 ((uint32_t)__builtin_offsetof(lnp_setobj_t, ugr))
#define LNP_SETOBJ_V2 ((uint32_t)__builtin_offsetof(lnp_setobj_t, ped))
#define LNP_SETOBJ_V3 ((uint32_t)__builtin_offsetof(lnp_setobj_t, ext))
#define LNP_EXT_OK 0x5Eu
/* phase 8: what each CC or NOTE of the Show channel does (GLO > MIDI 5). A byte an action: 0..127 that CC, 0x81..0xFF
 * NOTE 1..127 (the same code seq.c lnp_pmap uses), 0x80 OFF. SCN 1-8: a CC by its value (0..7), a NOTE n by n..n + 7 */
#define LNP_PA0 11u                               /* (PUNCH, the 11th: an object with 10, its OK at [10], read) */
#define LNP_PA 13u                                /* (v0.3: END and DROP, kept in ext[3], ext[4]) */
#define LNP_PED_OFF 0x80u
#define LNP_PED_OK 0xA5u
enum { LNP_PA_SONGD, LNP_PA_SONGU, LNP_PA_SCND, LNP_PA_SCNU, LNP_PA_TAP, LNP_PA_SCN, LNP_PA_SNDD, LNP_PA_SNDU,
       LNP_PA_LATCH, LNP_PA_MUTE, LNP_PA_PUNCH, LNP_PA_END, LNP_PA_DROP };
static const char *const LNP_PAN[LNP_PA] = {"SONG-", "SONG+", "PART-", "PART+", "TAP", "PART#", "SND-", "SND+",
                                            "LATCH", "MUTE", "PUNCH", "END", "DROP"};
static uint8_t lnp_ped[LNP_PA], lnp_pact;
static uint8_t lnp_pfx = PX_STUT, lnp_pon;       /* STAGE KNOB 4: the punch-in effect the pedal's PUNCH holds; held */
static uint16_t lnp_latch;                       /* the latched key, as seq.c lnp_lreq has it (0: none) */
static void lnp_ped_sync(void);
static void lnp_mute_tgl(void);
static void lnp_end_tgl(void);
static void lnp_pick_key(uint32_t k);
_Static_assert(sizeof(lnp_ugr_t) == 32u, "user groove layout");
_Static_assert(sizeof(lnp_scn_t) == 16u, "scene layout");
_Static_assert(sizeof(lnp_setobj_t) <= ST_PAYLOAD_MAX, "the setlist and every song's scenes: one storage object");
_Static_assert(sizeof(lnp_snd_t) == 156u, "song sound layout");
_Static_assert(sizeof(lnp_song_t) == 1280u, "song layout");
_Static_assert(sizeof(lnp_song_t) * LNP_PER_BANK <= ST_PAYLOAD_MAX, "a bank fits one storage object");
_Static_assert(P_COUNT <= UP_PMAX, "song sound: P_COUNT");
_Static_assert(OBJ_SONG0 + LNP_BANKS == OBJ_COUNT, "the song banks: storage.c objects");

static const char *const LNP_SIG[] = {"4/4", "3/4", "2/4", "5/4", "6/8", "7/8", "12/8"};
#define LNP_NSIG (sizeof LNP_SIG / sizeof LNP_SIG[0])
static const uint8_t LNP_SIGE[LNP_NSIG] = {8, 6, 4, 10, 6, 7, 12};   /* (v0.3) a bar in eighths; */
static const uint8_t LNP_SIGC[LNP_NSIG] = {2, 2, 2, 2, 3, 2, 3};     /* the count-in clicks every c eighths */
/* v0.3 (Jim, the live functions): GLO > PLAY's QUANT (0 NOW, 1 1 BAR, 2 2 BARS, 3 4 BARS: a part or a song asked for
 * while playing comes on the bar the phrase ends on) and COUNT IN (0 OFF, 1 a bar of clicks before PLAY), with the set */
static uint8_t lnp_quant, lnp_cin;
static const char *const LNP_QN[4] = {"NOW", "1 BAR", "2 BARS", "4 BARS"};
static uint8_t lnp_qscn = 0xFFu, lnp_qsong;            /* the part waiting for its bar; 1: the song cued (lnp_cue) too */
static uint32_t lnp_qat;                                /* their bar: a sixteenth of the transport (seq.c lnp_six) */

static lnp_set_t lnp_set;
static uint8_t lnp_cur = LNP_NONE;               /* the song loaded (slot), LNP_NONE: none */
static uint8_t lnp_cue = LNP_NONE;               /* a song waiting for STOP */
static uint8_t lnp_sig_now;                      /* the loaded song's time signature (SONG > SIG) */
static uint8_t lnp_pos, lnp_slot;                /* SETLIST: the position under edit; SONGS: the slot */
static uint8_t lnp_set_dirty;
static uint32_t lnp_set_t0, lnp_gen;
static const lnp_song_t *lnp_bank_xip[LNP_BANKS];
static const lnp_setobj_t *lnp_setobj_xip;      /* the setlist object in flash (with the scenes), 0: none / old */
static uint32_t lnp_setobj_len;                  /* its length: sizeof, or LNP_SETOBJ_V1 (no user grooves yet) */
static lnp_scn_t lnp_scn[LNP_SCN];               /* the loaded song's scenes (or the defaults: no song) */
static uint8_t lnp_scene;                        /* the scene playing */
static uint8_t lnp_tsnd[3] = {0, 1, 2};          /* the song's sound each part track holds, LNP_NONE: silent / none */
static uint8_t lnp_drum_snd = 3;                 /* the song's sound the drum track holds */
/* a scene's arpeggiator / FX on a track over its sound: the track's own values kept (lnp_keep) and put back when a
 * scene without it comes, or written into the sound when it is saved (lnp_snd_from). Bit t + 3k: k 0 P_AMODE, 1 P_DLY,
 * 2 P_REV */
static uint16_t lnp_ovr;
static int16_t lnp_keep[3][3];
static const uint8_t LNP_OVR_P[3] = {P_AMODE, P_DLY, P_REV};
#define LNP_OVR_T(t) (0x49u << (t))

/* ------------------------------------------------------------ the flash --- */
UI_SMALL static void lnp_bank_find(uint32_t b)
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    if (flash_ok)
        p = st_xip(OBJ_SONG0 + b, &len);
#endif
    lnp_bank_xip[b] = p && len == sizeof(lnp_song_t) * LNP_PER_BANK ? (const lnp_song_t *)p : 0;
    lnp_gen++;
}
static lnp_song_t lnp_song_none;                   /* (zeros, in RAM: a const one took 1,280 B of the app's flash) */
UI_SMALL static const lnp_song_t *lnp_song(uint32_t k)
{
    const lnp_song_t *bk = k < LNP_SONGS ? lnp_bank_xip[k / LNP_PER_BANK] : 0;
    return bk ? &bk[k % LNP_PER_BANK] : &lnp_song_none;
}
UI_SMALL static int lnp_used(uint32_t k)
{
    const lnp_song_t *s = lnp_song(k);
    return s->used == LNP_USED && (s->ver == 1u || s->ver == LNP_VER) && s->np >= 8u && s->np <= UP_PMAX && s->name[0];
}
static void lnp_slot_label(char *b, uint32_t k);
UI_SMALL static void lnp_name(uint32_t k, char *b)        /* b holds 13 */
{
    const lnp_song_t *s = lnp_song(k);
    uint32_t i;
    for (i = 0; i < 12u && s->name[i] >= 32 && s->name[i] < 127; i++)
        b[i] = s->name[i];
    while (i && b[i - 1u] == ' ')
        i--;
    b[i] = 0;
    if (!i)                                              /* (a song not named yet, Jim O3: its slot, S07) */
        lnp_slot_label(b, k);
}

static void lnp_capture(lnp_song_t *s, uint32_t k);
static char lnp_nm[13];                          /* NAME: the loaded song's name under edit (lnp_nm_sync) */
static uint8_t lnp_nm_for = LNP_NONE, lnp_nm_pos;
static uint8_t lnp_grid_sel;                     /* the track selected before SEQ opened the GRID (+ 1), 0: none */
static uint32_t lnp_hdr_t0;                      /* SONG / NAME: (fm1_ms | 1) of the last change not saved yet, 0: none */
static void lnp_nm_to(lnp_song_t *s);
static int lnp_put_hdr(uint32_t k);
static void lnp_pv_end(int give_back);
static void lnp_pv_keys(uint32_t kind);
static uint8_t lnp_act, lnp_act_run, lnp_act_pg = 0xFFu, lnp_addk = 0xFFu, lnp_repk = 0xFFu;   /* (lnp_repk: SETLIST, KNOB 2 on a row: the song CHANGE puts there, SAVE twice) */
   /* (lnp_addk: SETLIST's ADD row, the song SAVE adds) */   /* KNOB 4 ACTION: which, running it, on which page */
static void lnp_knob(uint32_t g, uint32_t slot, int32_t steps);
static uint8_t lnp_pv_osel;                      /* SOUNDS: the track the keys played before KNOB 1 lent them another (+ 1) */
static void lnp_scene_apply(uint32_t n, int cut);
static void lnp_setobj_find(void);
static void lnp_scn_default(lnp_scn_t *sc);
static void lnp_load_now(uint32_t k);
/* song k: captured from the tracks (cap 1, its name kept) or erased (cap 0); its bank staged, then saved. 0 ok */
UI_SMALL static int lnp_put(uint32_t k, int cap)
{
    uint32_t b = k / LNP_PER_BANK;
    lnp_song_t *bk = (lnp_song_t *)up_stage();
    int rc = 3;
    if (k >= LNP_SONGS)
        return 1;
    if (lnp_bank_xip[b])
        memcpy(bk, lnp_bank_xip[b], sizeof(lnp_song_t) * LNP_PER_BANK);
    else
        memset(bk, 0, sizeof(lnp_song_t) * LNP_PER_BANK);
    if (cap) {
        lnp_song_t *s = &bk[k % LNP_PER_BANK];
        lnp_pv_end(1);                               /* (what the track had, not what SOUNDS lets you hear) */
        char nm[12];
        if (s->used != LNP_USED || (s->ver != 1u && s->ver != LNP_VER))   /* (v1: kept, lnp_capture moves it on) */
            memset(s, 0, sizeof *s);
        if (lnp_cur != LNP_NONE && lnp_cur != k && lnp_used(lnp_cur)) {   /* saved as another song: all its sounds */
            memcpy(nm, s->name, sizeof nm);
            memcpy(s, lnp_song(lnp_cur), sizeof *s);
            memcpy(s->name, nm, sizeof nm);
        }
        lnp_capture(s, k);
        if (k == lnp_cur && lnp_nm_for == k) {           /* (the name under edit, not saved yet, with it) */
            lnp_nm_to(s);
            lnp_hdr_t0 = 0;
        }
    } else {
        memset(&bk[k % LNP_PER_BANK], 0, sizeof(lnp_song_t));
    }
#if FELUCCA_FLASH
    if (flash_ok)
        rc = st_save(OBJ_SONG0 + b, bk, sizeof(lnp_song_t) * LNP_PER_BANK) ? 2 : 0;
#endif
    lnp_bank_find(b);
    return rc;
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
    lnp_setobj_t *o = (lnp_setobj_t *)up_stage();
    lnp_set.magic = LNP_SET_MAGIC;
    memset(o, 0, sizeof *o);
    if (lnp_setobj_xip)
        memcpy(o, lnp_setobj_xip, lnp_setobj_len);
    o->set = lnp_set;
    memcpy(o->ped, lnp_ped, LNP_PA0);
    o->ped[LNP_PA0] = LNP_PED_OK;
    o->ext[0] = LNP_EXT_OK, o->ext[1] = lnp_quant, o->ext[2] = lnp_cin;
    o->ext[3] = lnp_ped[LNP_PA_END], o->ext[4] = lnp_ped[LNP_PA_DROP];
    return o;
}
UI_SMALL static void lnp_set_save(void)
{
    lnp_setobj_t *o = lnp_set_stage();
    if (lnp_cur < LNP_SONGS)
        memcpy(o->scn[lnp_cur], lnp_scn, sizeof lnp_scn);
#if FELUCCA_FLASH
    if (flash_ok)
        st_save(OBJ_SETLIST, o, sizeof *o);
#endif
    lnp_setobj_find();
    lnp_set_dirty = 0;
}

UI_SMALL static void lnp_set_touch(void) { lnp_set_dirty = 1; lnp_set_t0 = fm1_ms; lnp_gen++; }

/* Robustness: a reset that is not a power-on (watchdog, fault) comes back on the song and scene it left, stopped.
 * The record lives in .noinit RAM; a power-on clears it (main.c sets lnp_warm). tries: once only, so a song that
 * resets the unit again gives the usual power-on next time. */
#define LNP_RST_MAGIC 0x4C4B5031u
static struct { uint32_t magic; uint8_t cur, scene, show, tries; uint32_t chk; } lnp_rst __attribute__((section(".noinit")));
static uint8_t lnp_warm, lnp_resumed;
static uint32_t lnp_scn_count(void);
static uint32_t lnp_rst_sum(void)
{
    return ~(lnp_rst.magic + lnp_rst.cur + ((uint32_t)lnp_rst.scene << 8) + ((uint32_t)lnp_rst.show << 16) +
             ((uint32_t)lnp_rst.tries << 24));
}
static int lnp_rst_ok(void) { return lnp_rst.magic == LNP_RST_MAGIC && lnp_rst.chk == lnp_rst_sum(); }
static void lnp_rst_put(uint32_t tries)
{
    lnp_rst.magic = LNP_RST_MAGIC;
    lnp_rst.cur = lnp_cur, lnp_rst.scene = lnp_scene, lnp_rst.show = lnp_show, lnp_rst.tries = (uint8_t)tries;
    lnp_rst.chk = lnp_rst_sum();
}

/* power-on (felucca_init): the banks and the setlist */
UI_SMALL static void lnp_boot(void)
{
    uint32_t b;
    for (b = 0; b < LNP_BANKS; b++)
        lnp_bank_find(b);
    memset(&lnp_set, 0, sizeof lnp_set);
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
    lnp_scn_default(lnp_scn);
    lnp_scene = 0;
    lnp_tsnd[0] = 0, lnp_tsnd[1] = 1, lnp_tsnd[2] = 2;
    lnp_drum_snd = 3;
    lnp_set_clean();
    lnp_cur = lnp_cue = LNP_NONE;
    if (lnp_set.rsv[0] == 1u && lnp_set.n) {             /* switched off in Show: Show again, on the set's first song */
        lnp_show = 1;
        lnp_stage = 1;
        lnp_load_now(lnp_set.slot[0]);
    } else {                                             /* rehearsal: STAGE too, on the set's first song (none: the first
                                                          * song stored), not on SLOOP's screen */
        lnp_show = 0;
        lnp_stage = 1;
        for (b = 0; !lnp_set.n && b < LNP_SONGS && !lnp_used(b); b++)
            ;
        if (lnp_set.n)
            lnp_load_now(lnp_set.slot[0]);
        else if (b < LNP_SONGS)
            lnp_load_now(b);
    }
    lnp_resumed = 0;
    if (!lnp_warm)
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
    lnp_ly_off = lnp_show ? 0xFEu : LNP_LY_REH;
    lnp_mch = lnp_set.rsv[1] <= 16u ? lnp_set.rsv[1] : 0u;   /* (phase 4: the Show channel, PC on / off) */
    lnp_mpc_off = lnp_set.rsv[2] & 1u;
    fx_mono = (uint8_t)((lnp_set.rsv[2] >> 1) & 1u);     /* (the menu's OUTPUT, with the set) */
    for (b = 0; b < LNP_PA; b++)
        lnp_ped[b] = (uint8_t)(20u + b);                 /* (by default CC 20..30, phase 4's 20..25 as they were) */
    if (lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V3 && lnp_setobj_xip->ped[LNP_PA0] == LNP_PED_OK)
        memcpy(lnp_ped, lnp_setobj_xip->ped, LNP_PA0);
    else if (lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V3 && lnp_setobj_xip->ped[LNP_PA0 - 1u] == LNP_PED_OK)
        memcpy(lnp_ped, lnp_setobj_xip->ped, LNP_PA0 - 1u);   /* (before PUNCH: its 10, PUNCH on CC 30) */
    lnp_quant = lnp_cin = 0;
    if (lnp_setobj_xip && lnp_setobj_len == sizeof(lnp_setobj_t) && lnp_setobj_xip->ext[0] == LNP_EXT_OK) {
        lnp_quant = lnp_setobj_xip->ext[1] & 3u, lnp_cin = lnp_setobj_xip->ext[2] & 1u;   /* (v0.3; before: NOW, OFF, */
        lnp_ped[LNP_PA_END] = lnp_setobj_xip->ext[3], lnp_ped[LNP_PA_DROP] = lnp_setobj_xip->ext[4];   /* CC 31, 32) */
    }
    lnp_pfx = (uint8_t)(((lnp_set.rsv[2] >> 2) & 31u) < PUNCH_NFX ? (lnp_set.rsv[2] >> 2) & 31u : PX_STUT);
    lnp_ped_sync();
}

/* -------------------------------------------------- tracks <-> a song --- */
/* ------------------------------------------------------------- scenes --- */
UI_SMALL static void lnp_setobj_find(void)
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    if (flash_ok)
        p = st_xip(OBJ_SETLIST, &len);
#endif
    lnp_setobj_xip = p && (len == sizeof(lnp_setobj_t) || len == LNP_SETOBJ_V3 || len == LNP_SETOBJ_V2 ||
                           len == LNP_SETOBJ_V1) ?
                     (const lnp_setobj_t *)p : 0;
    lnp_setobj_len = lnp_setobj_xip ? len : 0u;
}
/* phase 7.1: the drum grooves built in, a scene's choice (lnp_scn_t.drum bits 1..7: groove + 1, 0 none; bit 0: the drums
 * on). Written into the drum track's steps when a scene asks for another one: the sequencer plays them with PLAY, at the
 * song's tempo. A row: lane, level (LV_*), the steps it plays (bit i: step i, up to 16) */
typedef struct {
    uint8_t lane, lvl;
    uint16_t on;
} lnp_grow_t;
typedef struct {
    char name[7];
    uint8_t len, div, first, n;                  /* steps, DIV (N_SDIV), its rows in LNP_GROW */
} lnp_groove_t;
static const lnp_grow_t LNP_GROW[] = {
    {0, 0, 0x0501}, {2, 0, 0x1010}, {4, 0, 0x5555}, {0, 0, 0x0481},
    {2, 0, 0x1010}, {4, 0, 0x4444}, {4, 3, 0x1111}, {0, 0, 0x0441},
    {2, 0, 0x1010}, {4, 0, 0x5555}, {4, 2, 0xAAAA}, {0, 0, 0x0501},
    {7, 0, 0x1010}, {4, 0, 0x1111}, {4, 2, 0x4444}, {0, 0, 0x0401},
    {2, 0, 0x0100}, {4, 0, 0x5555}, {0, 0, 0x2449}, {2, 0, 0x1010},
    {2, 2, 0x8280}, {4, 0, 0x5555}, {4, 2, 0xAAAA}, {0, 0, 0x1111},
    {3, 0, 0x1010}, {5, 0, 0x4444}, {4, 0, 0x1111}, {4, 2, 0x4444},
    {0, 0, 0x1111}, {3, 0, 0x1010}, {5, 0, 0x4444}, {13, 2, 0xFFFF},
    {0, 0, 0x0481}, {2, 0, 0x1010}, {4, 0, 0x5555}, {0, 0, 0x0C01},
    {2, 0, 0x1010}, {2, 2, 0x0280}, {4, 0, 0x5555}, {0, 0, 0x1111},
    {2, 0, 0x4848}, {4, 0, 0x5555}, {0, 0, 0x0100}, {7, 0, 0x0100},
    {4, 0, 0x4444}, {0, 0, 0x0101}, {13, 0, 0xDDDD}, {14, 0, 0x4444},
    {0, 0, 0x9999}, {7, 0, 0x2449}, {13, 0, 0x5555}, {13, 2, 0xAAAA},
    {0, 0, 0x9999}, {13, 2, 0xEEEE}, {13, 3, 0x1111}, {7, 0, 0x14A5},
    {0, 0, 0x0141}, {2, 0, 0x0208}, {4, 0, 0x0B6D}, {12, 0, 0x0A69},
    {6, 0, 0x0208}, {0, 0, 0x0041}, {2, 0, 0x0208}, {4, 0, 0x0FFF},
    {0, 0, 0x0001}, {7, 0, 0x0110}, {4, 0, 0x0555}, {13, 2, 0xEEEE},
    {13, 3, 0x1111}, {14, 0, 0x1424}, {15, 0, 0x0101}, {9, 0, 0x1049},
    {10, 0, 0x4140}, {13, 0, 0x5555}, {13, 2, 0xAAAA}, {7, 0, 0x1110},
    {7, 3, 0x0001},
};
static const lnp_groove_t LNP_GROOVE[] = {
    {"ROCK", 16, 2, 0, 3},
    {"ROCK 2", 16, 2, 3, 4},
    {"POP", 16, 2, 7, 4},
    {"BALAD", 16, 2, 11, 4},
    {"HALF", 16, 2, 15, 3},
    {"FUNK", 16, 2, 18, 5},
    {"DISCO", 16, 2, 23, 5},
    {"HOUSE", 16, 2, 28, 4},
    {"HIPHOP", 16, 2, 32, 3},
    {"BREAK", 16, 2, 35, 4},
    {"DEMBOW", 16, 2, 39, 3},
    {"REGGAE", 16, 2, 42, 3},
    {"CUMBIA", 16, 2, 45, 3},
    {"BOSSA", 16, 2, 48, 4},
    {"SAMBA", 16, 2, 52, 4},
    {"SHUFL", 12, 4, 56, 3},
    {"JAZZ", 12, 4, 59, 2},
    {"6/8", 12, 1, 61, 3},
    {"WALTZ", 12, 2, 64, 3},
    {"PERC", 16, 2, 67, 4},
    {"TOMS", 16, 2, 71, 4},
    {"CLICK", 16, 2, 75, 2},
};
#define LNP_NGROOVE NELEM(LNP_GROOVE)
#define LNP_NGALL (LNP_NGROOVE + LNP_UGR)        /* the built-in ones, then USER 1..8 */
UI_SMALL static const lnp_ugr_t *lnp_ugr(uint32_t i)   /* user groove i, 0: empty */
{
    const lnp_ugr_t *u;
    if (!lnp_setobj_xip || lnp_setobj_len < LNP_SETOBJ_V2 || i >= LNP_UGR)
        return 0;
    u = &lnp_setobj_xip->ugr[i];
    return u->len >= 1u && u->len <= 16u ? u : 0;
}
UI_SMALL static void lnp_groove_name(uint32_t g, char *b)   /* groove g (1..LNP_NGALL): "ROCK", "USER 3" */
{
    if (g >= 1u && g <= LNP_NGROOVE) {
        str_cpy(b, LNP_GROOVE[g - 1u].name, 8);
    } else {
        str_cpy(b, "USER ", 8);
        b[5] = (char)('1' + (g - LNP_NGROOVE - 1u) % LNP_UGR);
        b[6] = 0;
    }
}
/* groove g as cells: 2 bits a step for each lane (cell[lane]), its steps and DIV; 0: nothing there */
UI_SMALL static uint32_t lnp_groove_cells(uint32_t g, uint32_t *cell, uint32_t *div)
{
    uint32_t r, i, len = 0;
    memset(cell, 0, sizeof(uint32_t) * DRUM_LANES);
    if (g >= 1u && g <= LNP_NGROOVE) {
        const lnp_groove_t *gv = &LNP_GROOVE[g - 1u];
        for (r = gv->first; r < (uint32_t)gv->first + gv->n && r < NELEM(LNP_GROW); r++)
            for (i = 0; i < gv->len; i++)
                if ((LNP_GROW[r].on >> i) & 1u)
                    cell[LNP_GROW[r].lane % DRUM_LANES] |= (LNP_GROW[r].lvl == LV_HARD ? 3u : LNP_GROW[r].lvl ? 2u : 1u) << 2u * i;
        len = gv->len;
        *div = gv->div;
    } else if (g > LNP_NGROOVE && g <= LNP_NGALL) {
        const lnp_ugr_t *u = lnp_ugr(g - LNP_NGROOVE - 1u);
        if (u) {
            for (r = 0; r < LNP_UGRL; r++)
                if (u->lane[r] < DRUM_LANES)
                    cell[u->lane[r]] |= u->row[r];
            len = u->len;
            *div = u->div;
        }
    }
    return len;
}
static uint8_t lnp_groove_now;                   /* the groove in the drum steps (+ 1), 0: none written */
static uint8_t lnp_grv_ld;                       /* 0xFE above: the groove GROOVES' LOAD put in the steps */
UI_SMALL static uint32_t lnp_scn_groove(const lnp_scn_t *sc)   /* a scene's groove + 1, 0: none */
{
    uint32_t g = (uint32_t)sc->drum >> 1;
    return (sc->drum & 1u) && g <= LNP_NGALL ? g : 0u;
}
UI_SMALL static void lnp_groove_put(uint32_t g)  /* the drum steps <- groove g (0: emptied) */
{
    track_t *t = TDRUM;
    uint32_t cell[DRUM_LANES], div = 2, len = g <= LNP_NGALL ? lnp_groove_cells(g, cell, &div) : 0u, l, i;
    static const uint8_t LV_OF[4] = {LV_NORM, LV_NORM, LV_SOFT, LV_HARD};
    fm1_irq_off();
    memset(t->dstep, 0, sizeof t->dstep);
    memset(t->micro, 0, sizeof t->micro);
    memset(t->fill, 0, sizeof t->fill);
    for (l = 0; len && l < DRUM_LANES; l++)
        for (i = 0; i < len; i++) {
            uint32_t v = (cell[l] >> 2u * i) & 3u;
            if (v) {
                dstep_t *d = &t->dstep[i];
                d->on[l >> 3] |= (uint8_t)(1u << (l & 7u));
                d->lvl[l >> 2] = (uint8_t)((d->lvl[l >> 2] & ~(3u << 2u * (l & 3u))) | (uint32_t)LV_OF[v] << 2u * (l & 3u));
            }
        }
    if (len) {
        t->p[P_SLEN] = (int16_t)len;
        t->p[P_SDIV] = (int16_t)div;
    }
    t->seq_active = len ? 1u : 0u;
    fm1_irq_on();
    lnp_groove_now = (uint8_t)g;
}
/* GROOVES: KNOB 1 heard as it browses (with PLAY), for a while: the drum steps given back on leaving the page or
 * before SAVE; LOAD keeps what is heard. Dropped, not given back, when the song or the part changed */
static struct {
    uint8_t on, cur, scn, now, act;
    int16_t slen, sdiv;
    dstep_t st[NSTEP];
    int8_t micro[NSTEP];
    uint8_t fill[NSTEP / 4];
} lnp_gpv;
UI_SMALL static void lnp_gpv_end(int give_back)
{
    track_t *t = TDRUM;
    if (!lnp_gpv.on)
        return;
    lnp_gpv.on = 0;
    if (!give_back || lnp_cur != lnp_gpv.cur || lnp_scene != lnp_gpv.scn)
        return;
    fm1_irq_off();
    memcpy(t->dstep, lnp_gpv.st, sizeof t->dstep);
    memcpy(t->micro, lnp_gpv.micro, sizeof t->micro);
    memcpy(t->fill, lnp_gpv.fill, sizeof t->fill);
    t->p[P_SLEN] = lnp_gpv.slen;
    t->p[P_SDIV] = lnp_gpv.sdiv;
    t->seq_active = lnp_gpv.act;
    fm1_irq_on();
    lnp_groove_now = lnp_gpv.now;
}
UI_SMALL static void lnp_gpv_hear(uint32_t g)
{
    track_t *t = TDRUM;
    if (lnp_gpv.on && (lnp_gpv.cur != lnp_cur || lnp_gpv.scn != lnp_scene))
        lnp_gpv_end(0);
    if (!lnp_gpv.on) {
        lnp_gpv.on = 1, lnp_gpv.cur = lnp_cur, lnp_gpv.scn = (uint8_t)lnp_scene, lnp_gpv.now = lnp_groove_now;
        memcpy(lnp_gpv.st, t->dstep, sizeof t->dstep);
        memcpy(lnp_gpv.micro, t->micro, sizeof t->micro);
        memcpy(lnp_gpv.fill, t->fill, sizeof t->fill);
        lnp_gpv.slen = t->p[P_SLEN], lnp_gpv.sdiv = t->p[P_SDIV], lnp_gpv.act = t->seq_active;
    }
    lnp_groove_put(g);
}

/* 7.2: the drum steps -> a user groove (its first 16 steps, the 6 sounds with the most hits): the sounds left out */
UI_SMALL static uint32_t lnp_ugr_from(lnp_ugr_t *u)
{
    uint32_t len = trk_len(TDRUM) < 16u ? trk_len(TDRUM) : 16u, cnt[DRUM_LANES], l, i, r, used = 0, out = 0;
    static const uint8_t V_OF[4] = {1, 2, 2, 3};          /* LV_NORM GHOST SOFT HARD -> 1 2 2 3 */
    memset(u, 0, sizeof *u);
    memset(u->lane, 0xFF, sizeof u->lane);
    u->len = (uint8_t)len;
    u->div = (uint8_t)TDRUM->p[P_SDIV];
    for (l = 0; l < DRUM_LANES; l++)
        for (i = 0, cnt[l] = 0; i < len; i++)
            cnt[l] += dstep_has(&TDRUM->dstep[i], l) ? 1u : 0u;
    for (r = 0; r < LNP_UGRL; r++) {                     /* the busiest sound left, each time */
        uint32_t best = DRUM_LANES;
        for (l = 0; l < DRUM_LANES; l++)
            if (cnt[l] && (best == DRUM_LANES || cnt[l] > cnt[best]))
                best = l;
        if (best == DRUM_LANES)
            break;
        u->lane[r] = (uint8_t)best;
        for (i = 0; i < len; i++)
            if (dstep_has(&TDRUM->dstep[i], best))
                u->row[r] |= (uint32_t)V_OF[dstep_lvl(&TDRUM->dstep[i], best) & 3u] << 2u * i;
        cnt[best] = 0;
        used++;
    }
    for (l = 0; l < DRUM_LANES; l++)
        out += cnt[l] ? 1u : 0u;
    return used ? out : 0xFFu;                           /* (0xFF: no hit at all) */
}
/* user groove slot <- the drum steps (clear: emptied), with the setlist. 0 ok, 1 no hits, 2 the flash failed, 3 none */
UI_SMALL static int lnp_ugr_save(uint32_t slot, int clear, uint32_t *out)
{
    lnp_ugr_t u;
    lnp_setobj_t *o;
    int rc = 3;
    *out = 0;
    if (slot >= LNP_UGR)
        return 1;
    if (clear) {
        memset(&u, 0, sizeof u);
    } else if ((*out = lnp_ugr_from(&u)) == 0xFFu) {
        *out = 0;
        return 1;
    }
    o = lnp_set_stage();
    if (lnp_cur < LNP_SONGS)
        memcpy(o->scn[lnp_cur], lnp_scn, sizeof lnp_scn);
    o->ugr[slot] = u;
#if FELUCCA_FLASH
    if (flash_ok)
        rc = st_save(OBJ_SETLIST, o, sizeof *o) ? 2 : 0;
#endif
    lnp_setobj_find();
    lnp_set_dirty = 0;
    if (lnp_groove_now == LNP_NGROOVE + 1u + slot)
        lnp_groove_now = 0xFEu, lnp_grv_ld = (uint8_t)(LNP_NGROOVE + 1u + slot);                          /* (the scenes write it again, as it is now) */
    return rc;
}
static uint8_t lnp_grv_sel = 1;                          /* GROOVES: the groove under KNOB 1 (1..LNP_NGALL) */

UI_SMALL static void lnp_scn_default(lnp_scn_t *sc)     /* scene 1: sounds 1, 2, 3 on tracks 1, 2, 3, the drums on */
{
    memset(sc, 0, sizeof(lnp_scn_t) * LNP_SCN);
    sc[0].used = LNP_SCN_USED;
    sc[0].snd[0] = 0;
    sc[0].snd[1] = 1;
    sc[0].snd[2] = 2;
    sc[0].drum = 1;
}
UI_SMALL static void lnp_scn_read(uint32_t k, lnp_scn_t *sc)    /* song k's scenes (none stored: the default) */
{
    uint32_t i, t;
    if (lnp_setobj_xip && k < LNP_SONGS && lnp_setobj_xip->scn[k][0].used == LNP_SCN_USED)
        memcpy(sc, lnp_setobj_xip->scn[k], sizeof(lnp_scn_t) * LNP_SCN);
    else
        lnp_scn_default(sc);
    for (i = 0; i < LNP_SCN; i++) {                      /* (damaged values: silent) */
        for (t = 0; t < 3u; t++)
            if (sc[i].snd[t] >= LNP_SND)
                sc[i].snd[t] = LNP_NONE;
        if (!(sc[i].drum & 1u) || (uint32_t)(sc[i].drum >> 1) > LNP_NGALL)
            sc[i].drum &= 1u;                            /* (7.1: a groove only with the drums on) */
    }
}
UI_SMALL static uint32_t lnp_scn_count(void)            /* scenes 1..n in use (scene 1 always) */
{
    uint32_t n = 1;
    while (n < LNP_SCN && lnp_scn[n].used == LNP_SCN_USED)
        n++;
    return n;
}
/* the drums play GLO's song.g[G_DRLVL], G_DRREV and G_DRDLY (drums.c), SLOOP's settings of the unit; LIVEnPERF keeps
 * them in the drum sound, as its track's P_LEVEL, P_REV and P_DLY (the GLO review, Jim 2026-12-04: a song's drums
 * their own level and sends). Linked both ways: what changed since the last look wins (KIT edits the G_ ones, FX (DR)
 * and a song's sound the track's); once a frame (lnp_poll) and around each capture and load */
UI_SMALL static void lnp_drlink(void)
{
    static const uint8_t G[3] = {G_DRLVL, G_DRREV, G_DRDLY}, P[3] = {P_LEVEL, P_REV, P_DLY};
    static int16_t last[3] = {-1, -1, -1};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        int16_t *g = &song.g[G[i]], *q = &trk[TRK_DRUM].p[P[i]];
        if (*g != last[i] || *q == last[i])
            *q = *g;
        else
            *g = (int16_t)clamp(*q, 0, 127);
        last[i] = *g;
    }
}
/* track t's sound -> d (the mute is the scene's: d keeps its own, 0 when d was empty) */
UI_SMALL static void lnp_snd_from(lnp_snd_t *d, uint32_t t)
{
    const track_t *tr = &trk[t];
    char nm[13];
    uint32_t j;
    int16_t mute = d->kind != LNP_SND_EMPTY ? d->p[P_MUTE] : 0;
    if (t == TRK_DRUM)
        lnp_drlink();
    trk_short_name(t, nm);
    memset(d, 0, sizeof *d);
    d->kind = is_drum(tr) ? LNP_SND_DRUM : LNP_SND_PART;
    d->engine = tr->eng_req;
    d->preset = tr->preset;
    d->user = tr->user;
    for (j = 0; j < 8u && nm[j]; j++)
        d->name[j] = nm[j];
    for (j = 0; j < P_COUNT; j++)
        d->p[j] = tr->p[j];
    for (j = 0; t < 3u && j < 3u; j++)                    /* (a scene's arp / FX over it: the sound's own values) */
        if ((lnp_ovr >> (t + 3u * j)) & 1u)
            d->p[LNP_OVR_P[j]] = lnp_keep[t][j];
    d->p[P_MUTE] = mute;
}

/* 6.3: track t's PAT notes -> song s's sound n, and back (a v1 song, or no sound: none) */
UI_SMALL static void lnp_pat_from(lnp_song_t *s, uint32_t n, uint32_t t)
{
    if (n >= LNP_SND)
        return;
    memset(s->pat[n], 0, ARP_PATN);
    s->plen[n] = t < NPART ? (uint8_t)(arp_plen[t] <= ARP_PATN ? arp_plen[t] : ARP_PATN) : 0u;
    if (s->plen[n])
        memcpy(s->pat[n], arp_pat[t], s->plen[n]);
}
UI_SMALL static void lnp_pat_to(uint32_t t, const lnp_song_t *s, uint32_t n)
{
    uint32_t len = s->ver == LNP_VER && n < LNP_SND && s->plen[n] <= ARP_PATN ? s->plen[n] : 0u;
    if (t >= NPART)
        return;
    if (arp_prec == t + 1u)
        arp_prec = 0;                                    /* (another sound: its own notes, not recorded over) */
    arp_plen[t] = 0;
    if (len)
        memcpy(arp_pat[t], s->pat[n], len);
    arp_plen[t] = (uint8_t)len;
    arp_pgen++;
}

/* SOUNDS: KNOB 1 heard as it browses, for a while (Jim, 2026-12-04): the track is given back on leaving the page or
 * before anything is stored; TO keeps what is heard. Dropped, not given back, when the song or the part changed. */
static struct {
    uint8_t on, trk, cur, scn, tsnd, user, plen, hush, eng, preset;
    int16_t p[P_COUNT];
    uint8_t pat[ARP_PATN];
} lnp_pv;
UI_SMALL static void lnp_pv_end(int give_back)
{
    track_t *t = &trk[lnp_pv.trk];
    uint32_t i, ti = lnp_pv.trk, bit = 1u << lnp_pv.trk;
    if (!lnp_pv.on)
        return;
    lnp_pv.on = 0;
    if (!give_back || lnp_cur != lnp_pv.cur || lnp_scene != lnp_pv.scn)
        return;
    if (!is_drum(t))
        sound_change(t);
    fm1_irq_off();
    if (!is_drum(t))
        t->eng_req = lnp_pv.eng, t->preset = lnp_pv.preset;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = lnp_pv.p[i];
    fm1_irq_on();
    if (is_drum(t)) {
        lnp_drlink();
        lnp_drum_snd = lnp_pv.tsnd;
    } else {
        fm6_track_loaded(t);
        t->user = lnp_pv.user;
        memcpy(arp_pat[ti], lnp_pv.pat, ARP_PATN);
        arp_plen[ti] = lnp_pv.plen;
        arp_pgen++;
        lnp_tsnd[ti] = lnp_pv.tsnd;
        lnp_hush = (uint8_t)((lnp_hush & ~bit) | (lnp_pv.hush & bit));
    }
    if (t == TSEL)
        sync_reload = 1;
}

UI_SMALL static void lnp_capture(lnp_song_t *s, uint32_t k)     /* the tracks as they are now -> s (its name kept) */
{
    uint32_t i, j;
    if (!s->name[0]) {                                   /* a new song: no name yet (Jim O3; shown as its slot) */
        memset(s->name, 0, sizeof s->name);
        s->name[0] = ' ';
    }
    (void)k;
    if (s->ver != LNP_VER) {                             /* (v1: the 8th sound's bytes, now the PAT notes' room) */
        memset(s->pat, 0, sizeof s->pat + sizeof s->plen + sizeof s->rsv2);
    }
    s->used = LNP_USED;
    s->ver = LNP_VER;
    s->np = P_COUNT;
    s->root = (uint8_t)trk[0].p[P_ROOT];
    s->scale = (uint8_t)trk[0].p[P_SCALE];
    s->sig = lnp_sig_now < LNP_NSIG ? lnp_sig_now : 0u;
    s->bpm = song.g[G_BPM];
    s->swing = song.g[G_SWING];
    for (i = 0; i < NPART; i++)                          /* each track into the sound it came from (phase 3: the */
        if (lnp_tsnd[i] < LNP_SND) {                     /* others, and the silent tracks, stay as stored) */
            lnp_snd_from(&s->snd[lnp_tsnd[i]], i);
            lnp_pat_from(s, lnp_tsnd[i], i);
        }
    lnp_snd_from(&s->snd[lnp_drum_snd % LNP_SND], TRK_DRUM);
    (void)j;
}

/* a song's sound into track t: engine, every value (its pattern parameters stay the track's: the sequencer is not
 * the song's), as up_load_to does it (the old sound fades, the ISR never sees half a sound) */
UI_SMALL static void lnp_sound_to(track_t *t, const lnp_song_t *s, const lnp_snd_t *d, int cut)
{
    int16_t v[P_COUNT];
    uint32_t i;
    if (is_drum(t)) {
        if (d->kind != LNP_SND_DRUM)
            return;
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *pd = i == P_E0 ? &DRUM_KIT_DESC : i < P_E0 ? &TP[i] : 0;
            v[i] = pd && i < s->np && (!param_kept(i) || i == P_LEVEL || i == P_PAN) ? (int16_t)clamp(d->p[i], pd->min, pd->max)
                                                                              : t->p[i];   /* (the level too, as the synths') */
        }
        fm1_irq_off();
        for (i = 0; i < P_COUNT; i++)
            t->p[i] = v[i];
        fm1_irq_on();
        if (t == TDRUM)
            lnp_drlink();
        return;
    }
    if (d->kind != LNP_SND_PART || d->engine >= NENGINES)
        return;
    {
        up_rec_t r;                                      /* (up_values: mapped by count and clamped for the engine) */
        memset(&r, 0, sizeof r);
        r.used = UP_USED;
        r.ver = UP_VER;
        r.engine = d->engine;
        r.np = s->np;
        r.name[0] = 'S';
        for (i = 0; i < UP_PMAX; i++)
            r.p[i] = d->p[i];
        up_values(&r, v);
    }
    for (i = 0; i < P_COUNT; i++)
        if (param_kept(i) && i != P_LEVEL && i != P_PAN && i != P_MUTE)
            v[i] = t->p[i];                              /* (the mix is the song's; the pattern stays) */
    sound_change(t);
    if (cut)                                             /* (a song: its notes cut; a scene: they end with their release) */
        panic_req |= (uint8_t)(1u << trk_index(t));
    fm1_irq_off();
    t->eng_req = d->engine;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = v[i];
    t->preset = d->preset;
    fm1_irq_on();
    fm6_track_loaded(t);
    lnp_pat_to(trk_index(t), s, (uint32_t)(d - s->snd));
    t->user = d->user <= UP_SLOTS && (!d->user || up_used(d->user - 1u)) ? d->user : 0u;
    if (t == TSEL)
        sync_reload = 1;
}

static int lnp_unsaved(void);
/* v0.3: the sixteenth the next phrase of QUANT's bars starts on (bars: that many instead, 0: QUANT's); on its first
 * sixteenth already (a press a little late), this one: now */
UI_SMALL static uint32_t lnp_bar_at(uint32_t bars)
{
    static const uint8_t QB[4] = {1, 1, 2, 4};
    uint32_t p = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG] * (bars ? bars : QB[lnp_quant & 3u]), s = lnp_six();
    return s % p ? (s / p + 1u) * p : s;
}
/* the fill over the last beat before part n (its FILL on, the drums playing, a sixteenth still to come) */
UI_SMALL static void lnp_fill_arm(uint32_t n)
{
    uint32_t s = lnp_six(), f = lnp_qat > 4u ? lnp_qat - 4u : 0u;
    lnp_fill_s = LNP_S_NONE;
    if (n >= LNP_SCN || !(lnp_scn[n].col & 0x80u) || TDRUM->p[P_MUTE] || lnp_qat <= s + 1u)
        return;
    lnp_fill_e = lnp_qat;
    lnp_fill_s = f > s ? f : s + 1u;
}
UI_SMALL static void lnp_load_now(uint32_t k)
{
    const lnp_song_t *s = lnp_song(k);
    uint32_t i;
    char nm[13];
    if (!lnp_used(k))
        return;
    if (lnp_hdr_t0 && k != lnp_cur) {                    /* (SONG / NAME changed less than 1.5 s ago: kept first) */
        if (!song.playing)
            lnp_put_hdr(lnp_cur);
        lnp_hdr_t0 = 0;
    }
    if (lnp_latch)                                       /* (8: the pedal's LATCH let go with the song) */
        lnp_lreq = (uint16_t)(lnp_latch & ~0x4000u), lnp_latch = 0;
    if (lnp_set_dirty && !lnp_show)
        lnp_set_save();                                  /* (the scenes edited of the song before: kept) */
    song.g[G_BPM] = (int16_t)clamp(s->bpm, GP[G_BPM].min, GP[G_BPM].max);
    song.g[G_SWING] = (int16_t)clamp(s->swing, GP[G_SWING].min, GP[G_SWING].max);
    song.g[G_FILT] = 0, song.g[G_DUST] = 0, fx_space = 0;   /* (the STAGE knobs: each song starts clean) */
    lnp_scn_read(k, lnp_scn);
    for (i = 0, lnp_drum_snd = 3; i < LNP_SND; i++)      /* the drum sound: the first of its kind */
        if (s->snd[i].kind == LNP_SND_DRUM) {
            lnp_drum_snd = (uint8_t)i;
            break;
        }
    lnp_sound_to(TDRUM, s, &s->snd[lnp_drum_snd], 1);
    lnp_cur = (uint8_t)k;
    lnp_tsnd[0] = lnp_tsnd[1] = lnp_tsnd[2] = LNP_NONE;
    lnp_ovr = 0;                                         /* (every sound loaded again: its own values) */
    lnp_scene_apply(0, 1);
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_ROOT] = (int16_t)(s->root % 12u);
        trk[i].p[P_SCALE] = (int16_t)clamp(s->scale, TP[P_SCALE].min, TP[P_SCALE].max);
    }
    lnp_sig_now = s->sig < LNP_NSIG ? s->sig : 0u;
    lnp_cur = (uint8_t)k;
    lnp_cue = LNP_NONE;
    lnp_qsong = 0, lnp_qscn = LNP_NONE;
    lnp_fill_s = LNP_S_NONE;
    lnp_gen++;
    ui.force = 1;
    lnp_name(k, nm);
    ui_say("SONG ", nm);
}
/* a song asked for: at once when stopped, else at the next STOP (CUE) */
UI_SMALL static void lnp_go(uint32_t k)
{
    char nm[13];
    if (!lnp_used(k))
        return;
    if (!song.playing) {
        lnp_load_now(k);
        return;
    }
    lnp_cue = (uint8_t)k;
    lnp_gen++;
    lnp_name(k, nm);
    if (lnp_quant && (lnp_show || (!lnp_set_dirty && !lnp_hdr_t0 && !lnp_unsaved()))) {   /* (v0.3 QUANT: on the bar;
                                                         * rehearsal with something not saved: at STOP, as before) */
        if (!lnp_qsong)
            lnp_qat = lnp_bar_at(0);
        lnp_qsong = 1, lnp_qscn = LNP_NONE;
        lnp_fill_s = LNP_S_NONE;
        ui_say("CUED: ", nm);
        return;
    }
    ui_say("NEXT: ", nm);
}
/* scene n of the loaded song: each part track its sound (loaded only when it changes: the same sound goes on
 * sounding) or silent, the drums on / off. cut: the notes playing cut (a song), else they end with their release */
UI_SMALL static void lnp_ovr_one(uint32_t t, uint32_t k, int32_t v)   /* v < 0: the track's own value back */
{
    uint32_t b = 1u << (t + 3u * k), p = LNP_OVR_P[k];
    if (v >= 0) {
        if (!(lnp_ovr & b)) {
            lnp_keep[t][k] = trk[t].p[p];
            lnp_ovr |= (uint16_t)b;
        }
        trk[t].p[p] = (int16_t)v;
    } else if (lnp_ovr & b) {
        trk[t].p[p] = lnp_keep[t][k];
        lnp_ovr &= (uint16_t)~b;
    }
}
UI_SMALL static uint32_t lnp_scn_link(const lnp_scn_t *sc)   /* the tracks linked and sounding (2 or more, else none) */
{
    uint32_t t, m = 0, c = 0;
    for (t = 0; t < NPART; t++)
        if (((sc->dry >> (3u + t)) & 1u) && sc->snd[t] < LNP_SND) {
            m |= 1u << t;
            c++;
        }
    return c >= 2u ? m : 0u;
}
UI_SMALL static int lnp_ringing(uint32_t t)               /* a voice of track t still sounding (its release too) */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[t].v[i].active)
            return 1;
    return 0;
}
UI_SMALL static void lnp_scene_apply(uint32_t n, int cut)
{
    const lnp_song_t *s;
    const lnp_scn_t *sc;
    uint32_t t;
    if (lnp_cur == LNP_NONE || n >= LNP_SCN || lnp_scn[n].used != LNP_SCN_USED)
        return;
    s = lnp_song(lnp_cur);
    sc = &lnp_scn[n];
    for (t = 0; t < NPART; t++) {
        uint32_t w = sc->snd[t];
        if (w < LNP_SND && s->snd[w].kind == LNP_SND_PART) {
            if (lnp_tsnd[t] != w) {
                lnp_ovr &= (uint16_t)~LNP_OVR_T(t);       /* (a new sound: its own arp and sends) */
                lnp_sound_to(&trk[t], s, &s->snd[w], cut);
            }
            lnp_tsnd[t] = (uint8_t)w;
            lnp_hush &= (uint8_t)~(1u << t);
            trk[t].p[P_MUTE] = 0;
        } else {
            if (!cut && !trk[t].p[P_MUTE] && lnp_ringing(t)) {   /* still sounding: no new notes, its notes released */
                lnp_hush |= (uint8_t)(1u << t);          /* and their tails ring out (a song: cut, muted at once) */
                kh_release(&trk[t]);
                fm1_irq_off();
                trk_all_off(&trk[t]);
                fm1_irq_on();
            } else {
                lnp_hush &= (uint8_t)~(1u << t);
                trk[t].p[P_MUTE] = 1;
            }
            lnp_tsnd[t] = LNP_NONE;
        }
        lnp_ovr_one(t, 0, sc->arp[t] ? clamp(sc->arp[t] - 1, TP[P_AMODE].min, TP[P_AMODE].max) : -1);
        lnp_ovr_one(t, 1, (sc->dry >> t) & 1u ? 0 : -1);   /* (bits 0..2) */
        lnp_ovr_one(t, 2, (sc->dry >> t) & 1u ? 0 : -1);
    }
    TDRUM->p[P_MUTE] = (int16_t)!(sc->drum & 1u);
    lnp_link = lnp_scn_link(sc);
    if (lnp_scn_groove(sc) != lnp_groove_now && (lnp_scn_groove(sc) || lnp_groove_now))
        lnp_groove_put(lnp_scn_groove(sc));             /* (7.1: none asked, none written: the steps left alone) */
    lnp_scene = (uint8_t)n;
    lnp_gen++;
    ui.force = 1;
}
/* phase 6: the scenes' colours, told apart on the small screen (a scene's own, or by its number: each new one another) */
static const uint16_t LNP_SCOL[8] = {RGB(110, 155, 224), RGB(108, 190, 140), RGB(227, 207, 92), RGB(224, 102, 74),
                                     RGB(208, 84, 112), RGB(183, 127, 196), RGB(111, 194, 201), RGB(216, 208, 196)};
static const char *const LNP_SCOLN[8] = {"BLUE", "GREEN", "YELLW", "ORANG", "RED", "PINK", "CYAN", "WHITE"};
UI_SMALL static uint32_t lnp_scn_col(uint32_t n)           /* scene n's colour, 0..7 */
{
    uint32_t c = n < LNP_SCN ? lnp_scn[n].col & 15u : 0u;   /* (bit 7: FILL, v0.3) */
    return c >= 1u && c <= 8u ? c - 1u : n % 8u;
}
/* scene n's name (b holds 7; spaces at the end dropped), 0 when it has none */
UI_SMALL static uint32_t lnp_scn_name(uint32_t n, char *b)
{
    uint32_t i, l = 0;
    for (i = 0; i < 6u; i++) {
        char c = n < LNP_SCN ? lnp_scn[n].name[i] : 0;
        b[i] = c >= 32 && c < 127 ? c : ' ';
        if (b[i] != ' ')
            l = i + 1u;
    }
    b[l] = 0;
    return l;
}
UI_SMALL static void lnp_scene_go(uint32_t n)            /* scene n, heard at once, its name (or number) said */
{
    char b[8];
    uint32_t nm = lnp_scn_name(n, b);
    if (!nm)                                             /* no name: PART n, as on the band (C3-1) */
        str_cpy(b, "PART ", sizeof b), fmt_int(b + 5, (int32_t)n + 1);
    if ((lnp_quant & 3u) && !(lnp_quant & 0x80u) && song.playing && lnp_cur != LNP_NONE && n != lnp_scene) {   /* (v0.3
                                                         * QUANT: it waits for the bar) */
        uint32_t at = lnp_qscn == LNP_NONE ? lnp_bar_at(0) : lnp_qat;
        if (at != lnp_six()) {
            lnp_qat = at, lnp_qscn = (uint8_t)n;
            lnp_fill_arm(n);
            lnp_gen++;
            ui_say("CUED: ", b);
            return;
        }
    }
    if (lnp_qscn != LNP_NONE && n == lnp_scene)
        ui_message("PART KEPT");                         /* (the one playing asked again: nothing waits) */
    else
        ui_say(nm ? "PART " : "", b);
    lnp_qscn = LNP_NONE;
    lnp_fill_s = LNP_S_NONE;
    lnp_scene_apply(n, 0);
}
UI_SMALL static void lnp_scene_now(uint32_t n)           /* (v0.3) the part that waited, on its bar */
{
    lnp_qscn = (uint8_t)n;
    lnp_quant |= 0x80u;                                  /* (not queued again) */
    lnp_scene_go(n);
    lnp_quant &= 3u;
}
static uint32_t lnp_nsv;                                 /* the scene change held back (NOT SAVED), since */
UI_SMALL static void lnp_scene_step(int32_t d)           /* the previous / next scene (no wrap; from the one waiting) */
{
    int32_t n = (int32_t)(lnp_qscn != LNP_NONE ? lnp_qscn : lnp_scene) + d;
    if (lnp_cur == LNP_NONE)
        return;
    if (n < 0 || n >= (int32_t)lnp_scn_count()) {
        ui_message(n < 0 ? "FIRST PART" : "LAST PART");
        return;
    }
    if (!lnp_show && n != (int32_t)lnp_scene && (!lnp_nsv || (int32_t)(fm1_ms - lnp_nsv) > 2000) && lnp_unsaved()) {   /* rehearsal, edits not saved: */
        lnp_nsv = fm1_ms | 1u;                           /* a new scene may load over them, so a second press goes */
        ui_message("NOT SAVED: AGAIN TO GO");
        return;
    }
    lnp_nsv = 0;
    lnp_scene_go((uint32_t)n);
}

/* main loop, once a frame: a cued song at STOP; the setlist into flash 1.5 s after its last change, stopped */
static void tap_tempo(void);
static void lnp_step(int32_t d);
/* phase 8: the pedal's map -> seq.c (what it takes from the Show channel; the TAP's code, resynced there) */
UI_SMALL static void lnp_ped_sync(void)
{
    uint32_t m[8], a, c, k;
    memset(m, 0, sizeof m);
    for (a = 0; a < LNP_PA; a++)
        if ((c = lnp_ped[a]) != LNP_PED_OFF)
            for (k = 0; k < (a == LNP_PA_SCN && c > 0x80u ? 8u : 1u) && c + k < 256u; k++)
                m[(c + k) >> 5] |= 1u << ((c + k) & 31u);
    fm1_irq_off();
    for (a = 0; a < 8u; a++)
        lnp_pmap[a] = m[a];
    lnp_ptap = lnp_ped[LNP_PA_TAP] == LNP_PED_OFF ? 0xFFFFu : lnp_ped[LNP_PA_TAP];
    fm1_irq_on();
}
static void lnp_snd_label(char *b, uint32_t k, uint32_t n);
/* the song's sound n into the selected track (the STAGE layer, the pedal's SND - / +); 0: not one it can take */
UI_SMALL static int lnp_snd_pick(uint32_t n)
{
    const lnp_song_t *s;
    uint32_t drum = is_drum(TSEL);
    char nm[9];
    if (lnp_cur == LNP_NONE || n >= LNP_SND)
        return 0;
    s = lnp_song(lnp_cur);
    if (s->snd[n].kind == LNP_SND_EMPTY || drum != (s->snd[n].kind == LNP_SND_DRUM))
        return 0;
    lnp_sound_to(TSEL, s, &s->snd[n], 0);
    if (drum) {
        lnp_drum_snd = (uint8_t)n;
    } else {
        lnp_tsnd[song.sel] = (uint8_t)n;
        TSEL->p[P_MUTE] = 0;
        lnp_hush &= (uint8_t)~(1u << song.sel);          /* (a track a scene silenced: playing again) */
    }
    lnp_snd_label(nm, lnp_cur, n);
    ui_say("SOUND ", nm);
    return 1;
}
UI_SMALL static void lnp_snd_step(int32_t d)
{
    uint32_t cur = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[song.sel % 3u], i;
    if (cur >= LNP_SND)
        cur = 0;
    for (i = 1; i < LNP_SND; i++)
        if (lnp_snd_pick((uint32_t)((int32_t)cur + d * (int32_t)i + 2 * (int32_t)LNP_SND) % LNP_SND))
            return;
    ui_message("NO OTHER SOUND");
}
/* LATCH: a key held for the selected track (the song's key, C4 up): its sound sustained, or its arpeggio / PAT going */
UI_SMALL static void lnp_latch_off(void)
{
    if (lnp_latch)
        lnp_lreq = (uint16_t)(lnp_latch & ~0x4000u);
    lnp_latch = 0;
}
UI_SMALL static void lnp_latch_tgl(void)
{
    if (lnp_latch) {
        lnp_latch_off();
        ui_message("LATCH OFF");
    } else if (song.sel >= NPART) {
        ui_message("NOT ON DRUMS");
    } else {
        lnp_latch = (uint16_t)(0xC000u | song.sel << 8 | (60u + (uint32_t)TSEL->p[P_ROOT] % 12u));
        lnp_lreq = lnp_latch;
        ui_message("LATCH ON");
    }
}
/* phase 4 / 8: what the Show channel asked (seq.c lnp_mq), in the main loop as the buttons */
static uint8_t lnp_mode_pend;                           /* the mode changed while playing: saved at the stop */
static uint16_t lnp_ped_hi;                              /* the actions whose pedal is down (>= 64) */
UI_SMALL static void lnp_midi_poll(void)
{
    while (lnp_mq_r != lnp_mq_w) {
        uint32_t e = lnp_mq[lnp_mq_r % LNP_MQ], c = (e >> 7) & 0xFFu, v = e & 0x7Fu, a, m;
        lnp_mq_r++;
        if (e & 0x8000u) {                               /* PC n: the set's song n + 1 (playing: CUE) */
            if (v < lnp_set.n)
                lnp_go(lnp_set.slot[v]);
            else
                ui_message("NO SUCH SONG");
            continue;
        }
        if (lnp_plearn) {                                /* LEARN: the first press, for the action shown */
            if (v >= 64u && c != LNP_PED_OFF) {
                for (a = 0; a < LNP_PA; a++)
                    if (lnp_ped[a] == c)
                        lnp_ped[a] = LNP_PED_OFF;        /* (one action a pedal: the one it had is let go) */
                lnp_ped[lnp_pact] = (uint8_t)c;
                lnp_plearn = 0;
                lnp_ped_sync();
                lnp_set_touch();
                ui_message("LEARNED");
                ui.force = 1;
            }
            continue;
        }
        for (a = 0; a < LNP_PA; a++) {
            if ((m = lnp_ped[a]) == LNP_PED_OFF)
                continue;
            if (a == LNP_PA_SCN) {                       /* a CC by its value, NOTE n..n + 7 */
                uint32_t sc = m < 128u ? (c == m ? v : 0xFFu) : c >= m && c < m + 8u && v >= 64u ? c - m : 0xFFu;
                if (sc == 0xFFu)
                    continue;
                if (lnp_cur != LNP_NONE && sc < lnp_scn_count())
                    lnp_scene_go(sc);
                else
                    ui_message("NO SUCH PART");
                continue;
            }
            if (c != m)
                continue;
            if (a == LNP_PA_DROP) {                      /* (v0.3) DROP: the drums' steps silent while it is held, */
                if (v >= 64u)                            /* back on the one after it is let go */
                    lnp_drop = 1, lnp_drop_s = LNP_S_NONE;
                else if (lnp_drop && song.playing)
                    lnp_drop_s = lnp_bar_at(1);
                else
                    lnp_drop = 0;
                lnp_gen++;
                continue;
            }
            if (a == LNP_PA_PUNCH) {                     /* PUNCH: the STAGE's KNOB 4 effect while it is held */
                if (v >= 64u)
                    punch.req = (int8_t)lnp_pfx, punch.keybit = 0, lnp_pon = 1;
                else if (lnp_pon && !punch.keybit)
                    punch.req = -1, lnp_pon = 0;
                continue;
            }
            if (v < 64u || ((lnp_ped_hi >> a) & 1u)) {  /* (a press acts once: again only after a release, < 64; a
                                                          * pedal or a controller that sends 127 twice, its CCs sent
                                                          * again on a preset change, steps once) */
                if (v < 64u)
                    lnp_ped_hi &= ~(1u << a);
                continue;
            }
            lnp_ped_hi |= 1u << a;
            if (a <= LNP_PA_SONGU)
                lnp_step(a ? 1 : -1);
            else if (a <= LNP_PA_SCNU)
                lnp_scene_step(a == LNP_PA_SCNU ? 1 : -1);
            else if (a == LNP_PA_TAP)
                tap_tempo();
            else if (a <= LNP_PA_SNDU)
                lnp_snd_step(a == LNP_PA_SNDU ? 1 : -1);
            else if (a == LNP_PA_LATCH)
                lnp_latch_tgl();
            else if (a == LNP_PA_END)
                lnp_end_tgl();
            else
                lnp_mute_tgl();
        }
    }
}
/* v0.3: what waits for its bar comes on it, the moment its last sixteenth is nearly over (a frame of the main loop
 * early at most: LNP_QLEAD ms, so the notes of the one are the new part's); stopped: at once */
#define LNP_QLEAD 30u
UI_SMALL static void lnp_qpoll(void)
{
    int32_t d;
    lnp_ci_e = lnp_cin ? LNP_SIGE[lnp_sig_now % LNP_NSIG] : 0u;   /* (seq.c: the count-in's bar) */
    lnp_ci_c = LNP_SIGC[lnp_sig_now % LNP_NSIG];
    if (lnp_qsong && lnp_cue == LNP_NONE)
        lnp_qsong = 0;
    if (lnp_qscn == LNP_NONE && !lnp_qsong)
        return;
    d = (int32_t)(lnp_qat - lnp_six());
    if (song.playing && (d > 1 || (d == 1 && (BEAT_U / 4u - clk_pos % (BEAT_U / 4u)) / ((uint32_t)FS / 1000u) >
                                                 LNP_QLEAD * (uint32_t)song.g[G_BPM])))
        return;
    if (lnp_qsong) {
        lnp_load_now(lnp_cue);
    } else {
        uint32_t n = lnp_qscn;
        lnp_qscn = LNP_NONE;
        if (n < lnp_scn_count()) {
            lnp_scene_now(n);
            lnp_qscn = LNP_NONE;
        }
    }
}
UI_SMALL static void lnp_end_tgl(void)                   /* (v0.3) END: a crash on the next one, then STOP; again: not */
{
    if (!song.playing) {
        ui_message("END: NOT PLAYING");
        return;
    }
    if (lnp_end_s != LNP_S_NONE) {
        lnp_end_s = LNP_S_NONE;
        ui_message("END CANCELLED");
    } else {
        lnp_qscn = LNP_NONE, lnp_fill_s = LNP_S_NONE;   /* (the part waiting: not now) */
        lnp_end_s = lnp_bar_at(1) == lnp_six() ? lnp_six() + 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG] : lnp_bar_at(1);
        ui_message("END ON THE NEXT ONE");
    }
    lnp_gen++;
}
UI_SMALL static void lnp_poll(void)
{
    static uint8_t lib_was;
    int lib = !ui.home && !lnp_stage && !ui.menu && cur_page()->graph == GR_LLIB;
    if (lib && !lib_was && lnp_cur != LNP_NONE)
        lnp_slot = lnp_cur, ui.force = 1;                /* (Jim N9: SONGS opens on the song loaded, as SETLIST) */
    lib_was = (uint8_t)lib;
    lnp_midi_poll();
    lnp_qpoll();
    if (!(lnp_set.rsv[2] & 0x80u)) {                     /* (once, after the boot's settings: the AMBER identity over a
                                                          * palette kept from before; COLOR picks another after, kept) */
        lnp_set.rsv[2] |= 0x80u;
        theme_on = 0;
        settings.palette = 1;
        palette_set(1);
        settings_later = 1;
        lnp_set_touch();
        ui.force = 1;
    }
    lnp_drlink();
    if (lnp_rst.cur != lnp_cur || lnp_rst.scene != lnp_scene || lnp_rst.show != lnp_show ||
        (lnp_rst.tries && fm1_ms >= 10000u) || !lnp_rst_ok())
        lnp_rst_put(lnp_rst.tries && fm1_ms < 10000u);   /* (10 s up: the resume worked, a later reset may again) */
    if (lnp_mode_pend && !song.playing && !transport_req) {   /* (the mode, changed while playing) */
        lnp_mode_pend = 0;
        lnp_set_save();
    }
    if (((lnp_set.rsv[2] >> 1) & 1u) != fx_mono && !lnp_show) {   /* the menu's OUTPUT (STEREO / MONO): with the set */
        lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & ~2u) | (uint32_t)fx_mono << 1);
        lnp_set_touch();
    }
    /* (REC held is no MUTE: a foot kept on the tap must never silence the unit, Jim 2026-12-04; MUTE: the pedal) */
    if (lnp_hush) {                                      /* (a scene's silent tracks: muted once their tails end) */
        uint32_t t;
        for (t = 0; t < NPART; t++)
            if (((lnp_hush >> t) & 1u) && !lnp_ringing(t)) {
                trk[t].p[P_MUTE] = 1;
                lnp_hush &= (uint8_t)~(1u << t);
            }
    }
    if ((lnp_pv.on || lnp_pv_osel) && (lnp_stage || ui.home || ui.menu || cur_page()->graph != GR_LSND)) {
        lnp_pv_end(1);                                   /* (SOUNDS left: the track given back, */
        lnp_pv_keys(LNP_SND_EMPTY);                      /* and the keys to the track selected before) */
    }
    if (lnp_gpv.on && (lnp_stage || ui.home || ui.menu || cur_page()->graph != GR_LGRV))
        lnp_gpv_end(1);                                  /* (GROOVES left: the drum steps given back) */
    if (lnp_plearn && cur_page()->graph != GR_LPED)
        lnp_plearn = 0;                                  /* (8: LEARN only on MIDI 5) */
    if (arp_prec && (cur_page()->graph != GR_LPAT || arp_prec != song.sel + 1u || ui.home))
        arp_prec = 0;                                    /* (6.3: REC only on ARP PAT, on its track) */
    if (lnp_cue != LNP_NONE && !song.playing)
        lnp_load_now(lnp_cue);
    if (lnp_set_dirty && !song.playing && !lnp_show && fm1_ms - lnp_set_t0 > 1500u)
        lnp_set_save();
    if (lnp_grid_sel && (lnp_stage || ui.home || ui.menu || !on_drum_page())) {   /* the GRID left (not for KIT): */
        if (is_drum(TSEL))
            track_select(lnp_grid_sel - 1u);            /* the track selected before it, back (Jim N3) */
        lnp_grid_sel = 0;
    }
    if (lnp_hdr_t0 && !song.playing && !lnp_show && fm1_ms - lnp_hdr_t0 > 1500u)
        lnp_put_hdr(lnp_cur);                            /* (SONG, NAME: by themselves, Jim O1 O2) */
}

/* ------------------------------------------------------------- the name --- */
/* NAME: the loaded song's name edited in RAM (lnp_nm, 12 characters, spaces at the end dropped), saved by KNOB 4 */
static const char LNP_CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.&'!?/#+";
#define LNP_NCHARS (sizeof LNP_CHARS - 1u)

UI_SMALL static void lnp_nm_sync(void)                   /* the buffer follows the loaded song */
{
    uint32_t i;
    if (lnp_nm_for == lnp_cur)
        return;
    lnp_nm_for = lnp_cur;
    lnp_nm_pos = 0;
    memset(lnp_nm, ' ', 12);
    lnp_nm[12] = 0;
    if (lnp_cur != LNP_NONE)                             /* (as stored: a song not named yet, all spaces) */
        for (i = 0; i < 12u && lnp_song(lnp_cur)->name[i] >= 32 && lnp_song(lnp_cur)->name[i] < 127; i++)
            lnp_nm[i] = lnp_song(lnp_cur)->name[i];
}
UI_SMALL static uint32_t lnp_char_at(char c)
{
    uint32_t i;
    for (i = 0; i < LNP_NCHARS; i++)
        if (LNP_CHARS[i] == c)
            return i;
    return 0;
}
/* the name under edit -> s (spaces at the end dropped; all spaces: not named, one space kept) */
UI_SMALL static void lnp_nm_to(lnp_song_t *s)
{
    uint32_t len = 12;
    while (len && lnp_nm[len - 1u] == ' ')
        len--;
    memset(s->name, 0, 12);
    if (!len)
        s->name[0] = ' ';
    memcpy(s->name, lnp_nm, len);
}
/* SONG and NAME save by themselves (Jim O1, O2): 1.5 s after the last change, stopped, as the parts do. Song k's
 * header (BPM, swing, key, scale, time signature) and name <- now; its sounds untouched. 0 ok */
UI_SMALL static void lnp_hdr_touch(void) { lnp_hdr_t0 = fm1_ms | 1u; }
UI_SMALL static int lnp_put_hdr(uint32_t k)
{
    uint32_t b = k / LNP_PER_BANK, i;
    lnp_song_t *bk = (lnp_song_t *)up_stage(), *s;
    int rc = 3;
    lnp_hdr_t0 = 0;
    if (k >= LNP_SONGS || !lnp_used(k))
        return 1;
    memcpy(bk, lnp_bank_xip[b], sizeof(lnp_song_t) * LNP_PER_BANK);
    s = &bk[k % LNP_PER_BANK];
    s->root = (uint8_t)trk[0].p[P_ROOT];
    s->scale = (uint8_t)trk[0].p[P_SCALE];
    s->sig = lnp_sig_now < LNP_NSIG ? lnp_sig_now : 0u;
    s->bpm = song.g[G_BPM];
    s->swing = song.g[G_SWING];
    for (i = 0; i < LNP_SND; i++)                        /* (the key and scale each synth sound keeps, as a SAVE would) */
        if (s->snd[i].kind == LNP_SND_PART) {
            s->snd[i].p[P_ROOT] = (int16_t)s->root;
            s->snd[i].p[P_SCALE] = (int16_t)s->scale;
        }
    if (lnp_nm_for == k)
        lnp_nm_to(s);
#if FELUCCA_FLASH
    if (flash_ok)
        rc = st_save(OBJ_SONG0 + b, bk, sizeof(lnp_song_t) * LNP_PER_BANK) ? 2 : 0;
#endif
    lnp_bank_find(b);
    return rc;
}

/* SOUNDS: the loaded song's sound n <- track t (STORE), or emptied (t = LNP_NONE, CLEAR); saved at once. 0 ok */
UI_SMALL static int lnp_put_snd(uint32_t n, uint32_t t)
{
    uint32_t k = lnp_cur, b = k / LNP_PER_BANK;
    lnp_song_t *bk = (lnp_song_t *)up_stage();
    int rc = 3;
    lnp_pv_end(1);                                       /* (what the track had, not what is heard) */
    if (k >= LNP_SONGS || !lnp_used(k) || n >= LNP_SND)
        return 1;
    memcpy(bk, lnp_bank_xip[b], sizeof(lnp_song_t) * LNP_PER_BANK);
    if (bk[k % LNP_PER_BANK].ver != LNP_VER) {          /* (v1 -> v2: as lnp_capture) */
        memset(bk[k % LNP_PER_BANK].pat, 0, sizeof bk->pat + sizeof bk->plen + sizeof bk->rsv2);
        bk[k % LNP_PER_BANK].ver = LNP_VER;
    }
    if (t < NTRK)
        lnp_snd_from(&bk[k % LNP_PER_BANK].snd[n], t);
    else
        memset(&bk[k % LNP_PER_BANK].snd[n], 0, sizeof(lnp_snd_t));
    lnp_pat_from(&bk[k % LNP_PER_BANK], n, t);
#if FELUCCA_FLASH
    if (flash_ok)
        rc = st_save(OBJ_SONG0 + b, bk, sizeof(lnp_song_t) * LNP_PER_BANK) ? 2 : 0;
#endif
    lnp_bank_find(b);
    return rc;
}
static uint8_t lnp_snd_sel, lnp_scn_sel;               /* SOUNDS: the sound under the cursor; SCENES: the scene */
UI_SMALL static void lnp_snd_label(char *b, uint32_t k, uint32_t n)   /* song k's sound n: its name, "EMPTY" */
{
    const lnp_snd_t *d = &lnp_song(k)->snd[n % LNP_SND];
    uint32_t i;
    if (d->kind == LNP_SND_EMPTY) {
        str_cpy(b, "--", 9);
        return;
    }
    for (i = 0; i < 8u && d->name[i] >= 32 && d->name[i] < 127; i++)
        b[i] = d->name[i];
    b[i] = 0;
}
/* QA 9: the footer names a song's sound as the song pages do ("RESO PLU"), not by its SLOOP preset; the drums too */
UI_SMALL static int lnp_foot_name(uint32_t t, char *b)
{
    uint32_t n = t == TRK_DRUM ? lnp_drum_snd : t < NPART ? lnp_tsnd[t] : LNP_SND;
    if (lnp_pv.on && lnp_pv.trk == t)                    /* (SOUNDS browsing: what is heard, Jim 2026-12-04) */
        n = lnp_snd_sel;
    if (lnp_cur == LNP_NONE || n >= LNP_SND)
        return 0;
    lnp_snd_label(b, lnp_cur, n);
    {                                                    /* (the stored 8 letters of a factory sound: its whole name) */
        const lnp_snd_t *d = &lnp_song(lnp_cur)->snd[n];
        const engine_t *e = ENGINES[d->engine % NENGINES];
        uint32_t i = 0;
        if (!d->user && d->preset < e->npresets && str_len(b) == 8u)
            while (i < 8u && e->presets[d->preset].name[i] == b[i])
                i++;
        if (i == 8u)
            str_cpy(b, e->presets[d->preset].name, 16);
    }
    return 1;
}
/* scene n's tracks 1..3 polyphonic sounds (POLY / UNISON): more than 2 share the 8 voices (the ensayo's warning) */
UI_SMALL static uint32_t lnp_scn_poly(uint32_t n)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t t, c = 0;
    for (t = 0; t < 3u; t++) {
        uint32_t w = lnp_scn[n].snd[t];
        if (w < LNP_SND && s->snd[w].kind == LNP_SND_PART &&
            (s->snd[w].p[P_VOICE] == V_POLY || s->snd[w].p[P_VOICE] == V_UNISON))
            c++;
    }
    return c;
}

/* ------------------------------------------------------------ the pages --- */
#define LNP_SCNPG(g) ((g) >= GR_LSCN && (g) <= GR_LSCNN)  /* SCENES, SCENES 2, SCENES 3, SCN LINK, SCN NAME */
static uint8_t lnp_sn_pos;                               /* SCN NAME: the character under edit */
UI_SMALL static uint32_t lnp_sig(void)                  /* ui_draw.c graph_signature */
{
    return lnp_gen * 2654435761u ^ (uint32_t)lnp_pos * 7919u ^ (uint32_t)lnp_slot * 104729u ^ (uint32_t)lnp_cur * 31u ^
           (uint32_t)lnp_cue * 977u ^ (uint32_t)song.g[G_BPM] * 13u ^ (uint32_t)trk[0].p[P_ROOT] * 65537u ^
           (uint32_t)trk[0].p[P_SCALE] * 257u ^ (uint32_t)lnp_sig_now * 3u ^ (uint32_t)lnp_nm_pos * 7u ^
           (uint32_t)lnp_snd_sel * 65537u ^ (uint32_t)lnp_scn_sel * 0x3001u ^ (uint32_t)lnp_scene * 0x101u ^
           (uint32_t)song.sel * 0x7F4A7C15u ^ (uint32_t)arp_pgen * 0x9E3779B1u ^ (uint32_t)arp_prec * 0x51u ^
           (uint32_t)TSEL->p[P_AMODE] * 0x1F1u ^ (uint32_t)lnp_grv_sel * 0x2F9u ^ lnp_setobj_len * 3u ^
           (uint32_t)(uintptr_t)lnp_setobj_xip ^ (uint32_t)lnp_pact * 0x6F3u ^ (uint32_t)lnp_plearn * 0x7A1u ^
           (uint32_t)lnp_mute * 0x3Bu;
}

UI_SMALL static void lnp_slot_label(char *b, uint32_t k)    /* "S07" */
{
    b[0] = 'S';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

UI_SMALL static void lnp_row(int32_t y, const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue)
{
    if (sel)                                         /* (identity: the selected row filled, black on amber) */
        cv_rect(0, y - 1, 240, 17, C_AMB);
    cv_text(14, y, &FONT_S, tag, sel ? C_BLACK : C_GRAY);
    cv_text(54, y, &FONT_S, nm, sel ? C_BLACK : c);
    if (cur)
        cv_text(206, y, &FONT_S, "<", sel ? C_BLACK : C_WHITE);
    if (cue)
        cv_text(196, y, &FONT_S, "NXT", sel ? C_BLACK : C_AMB);
}

/* the list over the columns: the setlist (GR_LSET) or the songs (GR_LLIB); SONG (GR_LSONG): the song loaded */
UI_SMALL static void lnp_graph_grv(void) /* 7.2: the groove under KNOB 1, a row a sound */
{
    char nm[13];
    uint32_t cell[DRUM_LANES], div = 2, len = lnp_groove_cells(lnp_grv_sel, cell, &div), l, i, y = 22;
    lnp_groove_name(lnp_grv_sel, nm);
    cv_text(14, 2, &FONT_S, nm, lnp_grv_sel > LNP_NGROOVE ? C_AMB : C_HI);
    if (!len) {
        cv_text(14, 30, &FONT_S, "EMPTY: SEQ OPENS GRID,", C_DIM);
        cv_text(14, 48, &FONT_S, "MAKE IT, THEN SAVE", C_DIM);
        return;
    }
    fmt_int(nm, (int32_t)len);
    str_cpy(nm + str_len(nm), " x ", 4);
    str_cpy(nm + str_len(nm), N_SDIV[div % NELEM(N_SDIV)], 5);
    cv_text(150, 2, &FONT_S, nm, C_DIM);
    for (l = 0; l < DRUM_LANES && y < 100u; l++) {
        if (!cell[l])
            continue;
        cv_text(4, (int32_t)y - 3, &FONT_S, LANE_SHORT[l], C_GRAY);
        for (i = 0; i < len; i++) {
            uint32_t v = (cell[l] >> 2u * i) & 3u;
            cv_rect(48 + (int32_t)i * 12, (int32_t)y, 10, 8, v == 3u ? C_WHITE : v == 2u ? TE_COL[1] : v ? TE_COL[3] :
                    (i % 4u) ? C_DIM : C_GRAY);
        }
        y += 13;
    }
    return;
}
UI_SMALL static void lnp_graph_pat(void) /* 6.3: the selected track's PAT notes, 4 a row */
{
    char tag[4], nm[13];
    uint32_t ti = song.sel, i, n;
    if (is_drum(TSEL) || ti >= NPART) {
        cv_text(14, 40, &FONT_S, "SYNTH TRACKS ONLY", C_DIM);
        return;
    }
    n = arp_plen[ti] <= ARP_PATN ? arp_plen[ti] : ARP_PATN;
    tag[0] = 'T', tag[1] = (char)('1' + ti), tag[2] = 0;
    cv_text(14, 4, &FONT_S, tag, TE_COL[ti & 3u]);
    cv_text(40, 4, &FONT_S, arp_prec ? "REC: PLAY NOTES" : n ? "PAT NOTES" : "NO NOTES YET",
            arp_prec ? RGB(255, 70, 70) : C_GRAY);
    fmt_int(nm, (int32_t)arp_psteps(ti));            /* (events: the steps they last, of 64) */
    str_cpy(nm + str_len(nm), "/64", 4);
    cv_text(190, 4, &FONT_S, nm, C_DIM);
    for (i = 0; i < n; i++) {
        uint32_t v = arp_pat[ti][i];
        if (v >= 0x80u) {                            /* a run: "_3" a tie, "-3" a rest */
            nm[0] = (v & 0xC0u) == 0x80u ? '_' : '-';
            fmt_int(nm + 1, (int32_t)pat_dur(v));
        } else {
            str_cpy(nm, N_NOTE[v % 12u], 4);
            fmt_int(nm + str_len(nm), (int32_t)(v / 12u) - 1);
        }
        cv_text(14 + (int32_t)(i % 4u) * 56, 24 + (int32_t)(i / 4u) * 16, &FONT_S, nm,
                i + 1u == n && arp_prec ? C_WHITE : C_HI);
    }
    if (arp_prec)
        cv_text(14, 90, &FONT_S, "OCT- REST  OCT+ TIE", C_DIM);
    else if (TSEL->p[P_AMODE] != AM_PAT)
        cv_text(14, 90, &FONT_S, "MODE PAT (KNOB 2) PLAYS THEM", C_DIM);
    return;
}
UI_SMALL static void lnp_graph_set(void)
{
    int32_t row;
    char tag[4], nm[13];
    int32_t first = clamp((int32_t)lnp_pos - 3, 0, lnp_set.n + 2 > 7 ? (int32_t)lnp_set.n + 2 - 7 : 0);
    for (row = 0; row < 7; row++) {
        uint32_t i = (uint32_t)(first + row);
        int32_t y = 4 + row * 17;
        int sel = i == lnp_pos;
        if (i > lnp_set.n + 1u)
            break;
        if (i == lnp_set.n) {
            lnp_row(y, "+", sel ? "ADD: KNOB 2, SAVE" : "ADD", sel, sel ? C_HI : C_DIM, 0, 0);   /* (obs. 3) */
            continue;
        }
        if (i > lnp_set.n) {                             /* a new song: SAVE makes it (Jim, 2026-12-04) */
            lnp_row(y, "+", "NEW SONG (SAVE)", sel, sel ? C_WHITE : C_DIM, 0, 0);
            break;
        }
        tag[0] = (char)('0' + (i + 1u) / 10u);
        tag[1] = (char)('0' + (i + 1u) % 10u);
        tag[2] = 0;
        lnp_name(lnp_set.slot[i], nm);
        lnp_row(y, tag, nm, sel, sel ? C_WHITE : C_HI, lnp_set.slot[i] == lnp_cur, lnp_set.slot[i] == lnp_cue);
    }
    return;
}
UI_SMALL static void lnp_graph_lib(void)
{
    int32_t row;
    char tag[4], nm[13];
    int32_t first = clamp((int32_t)lnp_slot - 3, 0, LNP_SONGS - 7);
    for (row = 0; row < 7; row++) {
        uint32_t k = (uint32_t)(first + row);
        int used = lnp_used(k);
        lnp_slot_label(tag, k);
        if (used)
            lnp_name(k, nm);
        else
            str_cpy(nm, "EMPTY", sizeof nm);
        lnp_row(4 + row * 17, tag, nm, k == lnp_slot, used ? (k == lnp_slot ? C_WHITE : C_HI) : C_DIM, k == lnp_cur,
                k == lnp_cue);
    }
    return;
}
UI_SMALL static void lnp_graph_name(void) /* the name, its character under edit marked */
{
    uint32_t i, x = 12;
    lnp_nm_sync();
    if (lnp_cur == LNP_NONE) {
        cv_text(14, 30, &FONT_S, "LOAD OR SAVE A SONG", C_DIM);
        cv_text(14, 48, &FONT_S, "TO NAME IT", C_DIM);
        return;
    }
    for (i = 0; i < 12u; i++) {
        char c[2] = {lnp_nm[i], 0};
        uint32_t w = 18;
        if (i == lnp_nm_pos)
            cv_rect((int32_t)x - 1, 40, (int32_t)w, 3, C_WHITE);
        if (c[0] != ' ')
            cv_text((int32_t)x + ((int32_t)w - (int32_t)text_w(&FONT_L, c)) / 2 - 1, 4, &FONT_L, c,
                    i == lnp_nm_pos ? C_WHITE : C_HI);
        else
            cv_rect((int32_t)x + 5, 34, 6, 2, C_DIM);
        x += w;
    }
    cv_text(14, 60, &FONT_S, "SAVED WITH THE SONG", C_DIM);
    return;
}
UI_SMALL static void lnp_graph_midi(void) /* what the Show channel does */
{
    int32_t row;
    static const char *const L[3] = {"PC n  SONG n+1 OF THE SET", "GLO 6/7: WHAT EACH CC OR", "NOTE OF THIS CHANNEL DOES"};
    for (row = 0; row < 3; row++)
        cv_text(14, 4 + row * 18, &FONT_S, L[row], !lnp_mch || (!row && lnp_mpc_off) ? C_DIM : C_HI);
    return;
}
UI_SMALL static void lnp_graph_ped(void) /* 8: the pedal's map, every action */
{
    int32_t row;
    if (!lnp_mch) {
        cv_text(14, 22, &FONT_S, "SHOW CH OFF", C_DIM);
        cv_text(14, 40, &FONT_S, "SET IT IN GLO 5/7", C_DIM);
        return;
    }
    for (row = 0; row < (int)LNP_PA; row++) {
        char b[16];
        uint32_t m = lnp_ped[row];
        str_cpy(b, LNP_PAN[row], sizeof b);
        cv_text(row < 7 ? 14 : 124, 4 + (row % 7) * 17, &FONT_S, b, row == lnp_pact ? C_HI : C_DIM);
        if (m == LNP_PED_OFF)
            str_cpy(b, "--", sizeof b);
        else
            str_cpy(b, m < 128u ? "C" : "N", sizeof b), fmt_int(b + 1, (int32_t)(m & 0x7Fu));
        cv_text(row < 7 ? 72 : 182, 4 + (row % 7) * 17, &FONT_S, b, row == lnp_pact ? C_HI : C_DIM);
    }
    return;
}
UI_SMALL static uint32_t lnp_snd_trk(uint32_t n)       /* the track that plays song sound n (NTRK: none) */
{
    uint32_t t;
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == n)
            return t;
    return lnp_drum_snd == n && lnp_song(lnp_cur)->snd[n].kind == LNP_SND_DRUM ? TRK_DRUM : NTRK;
}
UI_SMALL static void lnp_graph_snd(void) /* the 7 sounds, the track holding each */
{
    int32_t row;
    char tag[4], nm[13];
    for (row = 0; row < (int32_t)LNP_SND; row++) {
        uint32_t n = (uint32_t)row, t;
        char hold[4] = {0, 0, 0, 0};
        const lnp_snd_t *d = &lnp_song(lnp_cur)->snd[n];
        tag[0] = (char)('1' + n);
        tag[1] = 0;
        lnp_snd_label(nm, lnp_cur, n);
        for (t = 0; t < 3u; t++)
            if (lnp_tsnd[t] == n)
                hold[0] = 'T', hold[1] = (char)('1' + t), hold[3] = (char)t;
        if (d->kind == LNP_SND_DRUM && lnp_drum_snd == n)
            str_cpy(hold, "DR", 4), hold[3] = 3;     /* (the drums only when they play it) */
        lnp_row(4 + row * 17, tag, nm, n == lnp_snd_sel,
                d->kind == LNP_SND_EMPTY ? C_DIM : n == lnp_snd_sel ? C_WHITE : C_HI, 0, 0);
        if (hold[0]) {
            uint32_t lv = (uint32_t)((hold[3] & 3) == TRK_DRUM ? song.g[G_DRLVL] : trk[hold[3] & 3].p[P_LEVEL]);
            cv_rect(198, 3 + row * 17, (int32_t)text_w(&FONT_S, hold) + 5, 17, TE_COL[hold[3] & 3]);
            cv_text(200, 4 + row * 17, &FONT_S, hold, C_BLACK);   /* (the track's colour: its badge) */
            cv_rect(160, 4 + row * 17 + 12, 30, 2, n == lnp_snd_sel ? C_BLACK : C_DIM);   /* (its LEVEL, KNOB 3) */
            cv_rect(160, 4 + row * 17 + 12, (int32_t)(30u * lv / 127u), 2, TE_COL[hold[3] & 3]);
        }
    }
    return;
}
UI_SMALL static void lnp_graph_scnn(void) /* the scene's name, large, its character under edit marked */
{
    char tag[4];
    uint32_t i, x = 48;
    char c[2] = {0, 0};
    if (lnp_scn_sel >= lnp_scn_count()) {
        cv_text(14, 40, &FONT_S, "PICK A PART (KNOB 1)", C_DIM);
        return;
    }
    tag[0] = (char)('1' + lnp_scn_sel);
    tag[1] = 0;
    cv_text(14, 14, &FONT_S, tag, LNP_SCOL[lnp_scn_col(lnp_scn_sel)]);
    for (i = 0; i < 6u; i++, x += 24) {
        c[0] = lnp_scn[lnp_scn_sel].name[i];
        if (i == lnp_sn_pos)
            cv_rect((int32_t)x - 1, 40, 22, 3, C_WHITE);
        if (c[0] > ' ' && c[0] < 127)
            cv_text((int32_t)x + (22 - (int32_t)text_w(&FONT_L, c)) / 2, 4, &FONT_L, c,
                    i == lnp_sn_pos ? C_WHITE : LNP_SCOL[lnp_scn_col(lnp_scn_sel)]);
        else
            cv_rect((int32_t)x + 8, 34, 6, 2, C_DIM);
    }
    cv_text(14, 60, &FONT_S, "SAVED WITH THE SONG", C_DIM);
    return;
}
UI_SMALL static void lnp_graph_scn(uint32_t g) /* the scenes: tracks 1..3's sounds, the drums */
{
    int32_t row;
    char tag[4], nm[13];
    uint32_t n = lnp_scn_count(), i, t;
    int32_t first = clamp((int32_t)lnp_scn_sel - 3, 0, (int32_t)n + 1 > 6 ? (int32_t)n + 1 - 6 : 0);
    for (row = 0; row < 6; row++) {                  /* (obs. 1: each value under its knob, in its colour: column 0
                                                      * the scene, its drums, the one playing; 1..3 tracks 1..3) */
        uint32_t sc = (uint32_t)(first + row);
        int32_t y = 4 + row * 17;
        int sel = sc == lnp_scn_sel, fill;
        if (sc > n || sc >= LNP_SCN)
            break;
        fill = sel && sc < n;                        /* (identity: the selected part filled with its colour, black on it;
                                                      * the others with a stripe of it) */
#define LNP_INK(c) (fill ? C_BLACK : (c))
        if (sc < n)
            cv_rect(0, y - 1, fill ? 240 : 3, 17, LNP_SCOL[lnp_scn_col(sc)]);
        else if (sel)
            cv_rect(4, y + 6, 3, 3, C_WHITE);
        tag[0] = (char)('1' + sc);
        tag[1] = 0;
        cv_text(8, y, &FONT_S, sc == n ? "+" : tag, sc == n ? C_GRAY : LNP_INK(C_GRAY));
        if (sc == n) {
            cv_text(20, y, &FONT_S, sel ? "NEW (SAVE)" : "NEW", sel ? C_WHITE : C_DIM);
            break;
        }
        if (lnp_scn_name(sc, nm)) {                  /* (Jim 2026-12-04: the part's name, not its drums: "DR" read
                                                      * as a name; the drums are on PARTS 2) */
            nm[5] = 0;
            cv_text(18, y, &FONT_S, nm, LNP_INK(C_AMB));
        }
        if (sc == lnp_scene)                         /* (the part playing: its stripe wider; filled, a black one) */
            cv_rect(fill ? 1 : 3, y - 1, 3, 17, fill ? C_BLACK : LNP_SCOL[lnp_scn_col(sc)]);
        for (t = 0; t < 3u; t++) {                   /* (QA 5: each page shows what its knobs set) */
            const lnp_scn_t *q = &lnp_scn[sc];
            uint32_t w = q->snd[t], a, on = 1;
            const char *v = "--";
            if (g == GR_LSCN2) {                     /* DRUMS, FX, (ERASE) */
                if (t == 0u && (a = lnp_scn_groove(q)) != 0u) {
                    lnp_groove_name(a, nm), v = nm;
                    if (nm[4] == ' ')                /* (review C2-2: "USER3" in five letters, not "USER") */
                        nm[4] = nm[5], nm[5] = 0;
                }
                else
                    v = t == 0u ? ((q->drum & 1u) ? "KEYS" : "OFF") : t == 1u ? ((q->dry & 7u) ? "DRY" : "SND") : "";
            } else if (g == GR_LSCNF) {              /* (v0.3) FILL */
                v = t ? "" : (q->col & 0x80u) ? "FILL" : "--", on = t == 0u && (q->col & 0x80u);
            } else if (g == GR_LSCN3) {              /* ARP 1..3 */
                a = q->arp[t];
                v = a ? N_AMODE[(a - 1u) % NELEM(N_AMODE)] : "SND", on = a != 0u;
            } else if (g == GR_LSCNL) {              /* LINK 1..3 */
                on = (q->dry >> (3u + t)) & 1u;
                v = on ? "ON" : "OFF";
            } else if (w < LNP_SND) {
                lnp_snd_label(nm, lnp_cur, w), v = nm;
            } else {
                on = 0;
            }
            if (v != nm)
                str_cpy(nm, v, sizeof nm);
            nm[5] = 0;
            cv_text(64 + 60 * (int32_t)t, y, &FONT_S, nm, LNP_INK(on ? C_HI : C_DIM));
        }
#undef LNP_INK
    }
    i = lnp_scn_sel < n ? lnp_scn_poly(lnp_scn_sel) : 0u;
    if (i > 2u)
        cv_text(14, 106, &FONT_S, "3 POLY SOUNDS SHARE 8 VOICES", RGB(255, 60, 60));
    return;
}
UI_SMALL static void lnp_graph_song(void) /* the song loaded, large */
{
    char nm[13];
    char b[16];
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm);
    else
        str_cpy(nm, "NO SONG", sizeof nm);
    cv_text(8, 4, &FONT_L, nm, lnp_cur != LNP_NONE ? C_WHITE : C_DIM);
    fmt_int(b, song.g[G_BPM]);
    str_cpy(b + str_len(b), " BPM", 5);
    cv_text(8, 44, &FONT_L, b, C_HI);
    str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
    cv_text(8, 84, &FONT_S, b, C_AMB);
    cv_text(150, 84, &FONT_S, LNP_SIG[lnp_sig_now % LNP_NSIG], C_AMB);
}
UI_SMALL static void lnp_graph(uint32_t g)
{
    if ((g == GR_LSND || LNP_SCNPG(g)) && lnp_cur == LNP_NONE) {
        cv_text(14, 30, &FONT_S, "LOAD OR SAVE A SONG", C_DIM);
        cv_text(14, 48, &FONT_S, g == GR_LSND ? "FOR ITS SOUNDS" : "FOR ITS PARTS", C_DIM);
        return;
    }
    if (LNP_SCNPG(g) && g != GR_LSCNN) {
        lnp_graph_scn(g);
        return;
    }
    switch (g) {
    case GR_LGRV: lnp_graph_grv(); break;
    case GR_LPAT: lnp_graph_pat(); break;
    case GR_LSET: lnp_graph_set(); break;
    case GR_LLIB: lnp_graph_lib(); break;
    case GR_LNAME: lnp_graph_name(); break;
    case GR_LMIDI: lnp_graph_midi(); break;
    case GR_LPLAY:                                       /* (v0.3) */
        cv_text(14, 4, &FONT_S, "QUANT: A PART OR A SONG", C_HI);
        cv_text(14, 22, &FONT_S, "ASKED FOR COMES ON THE BAR", C_HI);
        cv_text(14, 44, &FONT_S, "COUNT IN: A BAR OF CLICKS", C_GRAY);
        cv_text(14, 62, &FONT_S, "BEFORE PLAY", C_GRAY);
        cv_text(14, 84, &FONT_S, "FILL: PART FILL, PER PART", C_DIM);
        break;
    case GR_LSETUP:                                      /* the menu's door: what is behind it */
        cv_text(14, 4, &FONT_S, "SAVE: OPEN THE SETUP", C_HI);
        cv_text(14, 26, &FONT_S, "SCREEN LIGHTS AUDIO", C_GRAY);
        cv_text(14, 44, &FONT_S, "MORE SYS (CALIBRATION)", C_GRAY);
        break;
    case GR_LPED: lnp_graph_ped(); break;
    case GR_LSND: lnp_graph_snd(); break;
    case GR_LSCNN: lnp_graph_scnn(); break;
    case GR_LSONG: lnp_graph_song(); break;
    default: break;
    }
}

UI_SMALL static void lnp_grid_title(char *b)              /* the GRID's top line (Jim N3): "GRV 3/30 ROCK", the groove in
                                                           * the steps (review C2-3: not the GROOVES cursor) */
{
    uint32_t g = lnp_groove_now == 0xFEu ? lnp_grv_ld : lnp_groove_now;
    str_cpy(b, "GRV ", 5);
    if (g < 1u || g > LNP_NGALL) {
        str_cpy(b + 4, "--", 3);                         /* (none: KEYS, or the steps of before) */
        return;
    }
    fmt_int(b + 4, (int32_t)g);
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)LNP_NGALL);
    str_cpy(b + str_len(b), " ", 2);
    lnp_groove_name(g, b + str_len(b));
}
UI_SMALL static void lnp_cols_grv(void)
{
    char val[16];
    int user = lnp_grv_sel > LNP_NGROOVE, full = user && lnp_ugr(lnp_grv_sel - LNP_NGROOVE - 1u);
    char u[8];
    fmt_int(val, (int32_t)lnp_grv_sel);                 /* (where in the list: 3/30, Jim 2026-12-04) */
    str_cpy(u, "/", sizeof u);
    fmt_int(u + 1, (int32_t)LNP_NGALL);
    draw_column(0, "GRV", val, u, VAL(0u), -1, ICON_AUTO);
    (void)full;
    lnp_act_cols(1);
    return;
}
UI_SMALL static void lnp_cols_pat(void)
{
    int on = !is_drum(TSEL) && song.sel < NPART, any = on && arp_plen[song.sel % NPART];
    draw_column(0, "REC", !on ? "--" : arp_prec ? "ON" : "OFF", "", on ? (arp_prec ? RGB(255, 70, 70) : VAL(0u)) : C_DIM,
                -1, ICON_AUTO);
    draw_column(1, "MODE", on ? N_AMODE[(uint32_t)TSEL->p[P_AMODE] % NELEM(N_AMODE)] : "--", "", on ? VAL(1u) : C_DIM, -1,
                ICON_AUTO);
    (void)any;
    lnp_act_cols(2);
    return;
}
UI_SMALL static void lnp_cols_set(void)
{
    char val[16], u[8];
    int on = lnp_pos < lnp_set.n, nw = lnp_pos > lnp_set.n;
    uint32_t s = on ? lnp_set.slot[lnp_pos] : LNP_NONE;
    fmt_int(val, (int32_t)lnp_pos + 1);
    str_cpy(u, "/", 8);
    fmt_int(u + 1, (int32_t)lnp_set.n);
    draw_column(0, "POS", on ? val : nw ? "NEW" : "ADD", on ? u : "", VAL(0u), -1, ICON_AUTO);
    if (on && lnp_repk < LNP_SONGS) {                  /* (a pick not yet CHANGEd: S03?) */
        lnp_slot_label(val, lnp_repk);
        str_cpy(val + str_len(val), "?", 2);
    } else if (on)
        lnp_slot_label(val, s);
    else if (!nw && lnp_addk < LNP_SONGS && lnp_used(lnp_addk))   /* (the ADD row: the song SAVE adds) */
        lnp_slot_label(val, lnp_addk);
    else
        str_cpy(val, "--", sizeof val);
    draw_column(1, "SONG", val, "", VAL(1u), -1, ICON_AUTO);
    draw_column(2, "MOVE", on ? "<>" : "--", "", on ? C_HI : C_DIM, -1, ICON_AUTO);
    if (on)
        lnp_act_cols(3);
    else
        draw_column(3, "SAVE", nw ? "NEW" : "ADD", "", VAL(3u), -1, ICON_AUTO);
    return;
}
UI_SMALL static void lnp_cols_song(void)
{
    char val[16];
    fmt_int(val, song.g[G_BPM]);
    draw_column(0, "BPM", val, "", VAL(0u), -1, ICON_AUTO);
    {
        const char *u;
        param_format(&GP[G_SWING], song.g[G_SWING], val, &u);
        draw_column(1, "SWING", val, u, VAL(1u), -1, ICON_AUTO);   /* (the song's groove, Jim 2026-12-04) */
    }
    draw_column(2, "KEY", N_NOTE[trk[0].p[P_ROOT] % 12], "", VAL(2u), -1, ICON_AUTO);
    draw_column(3, "SCALE", N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], "", VAL(3u), -1, ICON_AUTO);
    return;
}
UI_SMALL static void lnp_cols_name(void)
{
    char val[16];
    int on = lnp_cur != LNP_NONE;
    char c[4] = {0, 0, 0, 0};
    lnp_nm_sync();
    draw_column(0, "SIG", LNP_SIG[lnp_sig_now % LNP_NSIG], "", VAL(0u), -1, ICON_AUTO);
    fmt_int(val, (int32_t)lnp_nm_pos + 1);
    draw_column(1, "POS", on ? val : "--", on ? "/12" : "", on ? VAL(1u) : C_DIM, -1, ICON_AUTO);
    c[0] = lnp_nm[lnp_nm_pos];
    if (c[0] == ' ')
        str_cpy(c, "SPC", sizeof c);
    draw_column(2, "CHAR", on ? c : "--", "", on ? VAL(2u) : C_DIM, -1, ICON_AUTO);
    lnp_act_cols(3);
    return;
}
UI_SMALL static void lnp_cols_snd(void)
{
    char val[16], u[8];
    int on = lnp_cur != LNP_NONE, full = on && lnp_song(lnp_cur)->snd[lnp_snd_sel].kind != LNP_SND_EMPTY;
    fmt_int(val, (int32_t)lnp_snd_sel + 1);
    draw_column(0, "SOUND", on ? val : "--", on ? "/7" : "", on ? VAL(0u) : C_DIM, -1, ICON_AUTO);
    u[0] = 'T', u[1] = (char)('1' + song.sel), u[2] = 0;
    if (is_drum(TSEL))
        str_cpy(u, "DR", sizeof u);
    draw_column(1, "TRACK", u, "", C_HI, -1, ICON_AUTO);   /* (where TO and STORE go: the selected track) */
    {                                                /* LEVEL: the sound's, where a track plays it */
        uint32_t h = on ? lnp_snd_trk(lnp_snd_sel) : NTRK;
        const char *un = "";
        if (h == TRK_DRUM)
            param_format(&GP[G_DRLVL], song.g[G_DRLVL], val, &un);   /* (the drums': GLO > DRUMS LVL) */
        else if (h < NTRK)
            param_format(&TP[P_LEVEL], trk[h].p[P_LEVEL], val, &un);
        else
            str_cpy(val, "--", sizeof val);
        draw_column(2, "LEVEL", val, un, h < NTRK ? VAL(2u) : C_DIM, -1, ICON_AUTO);
    }
    (void)full;
    lnp_act_cols(3);
    return;
}
UI_SMALL static void lnp_cols_scn(uint32_t g)
{
    char val[16];
    int on = lnp_cur != LNP_NONE, ex = on && lnp_scn_sel < lnp_scn_count();
    uint32_t t;
    if (lnp_scn_sel >= LNP_SCN || (lnp_scn_sel > lnp_scn_count()))
        lnp_scn_sel = (uint8_t)(lnp_scn_count() < LNP_SCN ? lnp_scn_count() : LNP_SCN - 1u);
    {                                                /* (Jim 2026-12-04: which part these pages edit, by its name:
                                                      * "PART 2" over "VERSE"; unnamed, its number) */
        char lb[8];
        int nmd = ex && lnp_scn_name(lnp_scn_sel, val);
        str_cpy(lb, "PART ", sizeof lb);
        fmt_int(lb + 5, (int32_t)lnp_scn_sel + 1);
        if (!nmd)
            fmt_int(val, (int32_t)lnp_scn_sel + 1);
        draw_column(0, nmd ? lb : "PART", !on ? "--" : ex ? val : "NEW", "", on ? VAL(0u) : C_DIM, -1, ICON_AUTO);
    }
    if (g == GR_LSCN2) {
        uint32_t gq = ex ? lnp_scn_groove(&lnp_scn[lnp_scn_sel]) : 0u;
        if (gq)
            lnp_groove_name(gq, val);
        draw_column(1, "DRUMS", !ex ? "--" : gq ? val : (lnp_scn[lnp_scn_sel].drum & 1u) ? "KEYS" : "OFF", "",
                    ex ? VAL(1u) : C_DIM, -1,
                    ICON_AUTO);
        draw_column(2, "FX", !ex ? "--" : (lnp_scn[lnp_scn_sel].dry & 7u) ? "DRY" : "SND", "", ex ? VAL(2u) : C_DIM, -1,
                    ICON_AUTO);
        lnp_act_cols(3);
        return;
    }
    if (g == GR_LSCNF) {                             /* (v0.3) a drum fill leads into the part (QUANT on, drums playing) */
        int f = ex && (lnp_scn[lnp_scn_sel].col & 0x80u);
        draw_column(1, "FILL", !ex ? "--" : f ? "ON" : "OFF", "", ex ? VAL(1u) : C_DIM, -1, ICON_AUTO);
        draw_column(2, "QUANT", LNP_QN[lnp_quant & 3u], "", C_DIM, -1, ICON_AUTO);   /* (GLO 2/7's, shown) */
        draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
        return;
    }
    if (g == GR_LSCN3) {
        for (t = 0; t < 3u; t++) {
            static const char *const AL[3] = {"ARP 1", "ARP 2", "ARP 3"};
            uint32_t a = ex ? lnp_scn[lnp_scn_sel].arp[t] : 0u;
            draw_column(t + 1u, AL[t], !ex ? "--" : a ? N_AMODE[(a - 1u) % NELEM(N_AMODE)] : "SND", "",
                        ex ? VAL(t + 1u) : C_DIM, -1, ICON_AUTO);
        }
        return;
    }
    if (g == GR_LSCNL) {                             /* 6.4: LINK 1..3 */
        for (t = 0; t < 3u; t++) {
            static const char *const KL[3] = {"LNK 1", "LNK 2", "LNK 3"};
            int on = ex && ((lnp_scn[lnp_scn_sel].dry >> (3u + t)) & 1u);
            draw_column(t + 1u, KL[t], !ex ? "--" : on ? "ON" : "OFF", "",
                        !ex ? C_DIM : on && (lnp_scn_link(&lnp_scn[lnp_scn_sel]) >> t & 1u) ? TE_COL[t] : VAL(t + 1u),
                        -1, ICON_AUTO);
        }
        return;
    }
    if (g == GR_LSCNN) {
        char c[4] = {0, 0, 0, 0};
        fmt_int(val, (int32_t)lnp_sn_pos + 1);
        draw_column(1, "POS", ex ? val : "--", ex ? "/6" : "", ex ? VAL(1u) : C_DIM, -1, ICON_AUTO);
        c[0] = ex ? lnp_scn[lnp_scn_sel].name[lnp_sn_pos] : 0;
        if (c[0] <= ' ' || c[0] >= 127)
            str_cpy(c, "SPC", sizeof c);
        draw_column(2, "CHAR", ex ? c : "--", "", ex ? VAL(2u) : C_DIM, -1, ICON_AUTO);
        draw_column(3, "COLOR", ex ? LNP_SCOLN[lnp_scn_col(lnp_scn_sel)] : "--", "",
                    ex ? LNP_SCOL[lnp_scn_col(lnp_scn_sel)] : C_DIM, -1, ICON_AUTO);
        return;
    }
    for (t = 0; t < 3u; t++) {
        static const char *const TL[3] = {"TRK 1", "TRK 2", "TRK 3"};
        uint32_t w = ex ? lnp_scn[lnp_scn_sel].snd[t] : LNP_NONE;
        if (w < LNP_SND)
            fmt_int(val, (int32_t)w + 1);
        else
            str_cpy(val, "--", sizeof val);
        draw_column(t + 1u, TL[t], val, "", on ? VAL(t + 1u) : C_DIM, -1, ICON_AUTO);
    }
    return;
}
UI_SMALL static void lnp_cols_midi(void)
{
    char val[16];
    if (lnp_mch)
        fmt_int(val, lnp_mch);
    draw_column(0, "SHOW", lnp_mch ? val : "OFF", "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "PC", lnp_mpc_off ? "OFF" : "SONG", "", lnp_mch ? VAL(1u) : C_DIM, -1, ICON_AUTO);
    draw_column(2, "MAP", "MIDI4", "", lnp_mch ? C_HI : C_DIM, -1, ICON_AUTO);
    draw_column(3, "DRMAP", N_DRMAP[song.g[G_DRMAP] & 1], "", VAL(3u), -1, ICON_AUTO);   /* (the GLO review: from MIDI 3) */
    return;
}
UI_SMALL static void lnp_cols_ped(void)
{
    char val[16];
    uint32_t m = lnp_ped[lnp_pact];
    draw_column(0, "ACT", LNP_PAN[lnp_pact], "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "TYPE", m == LNP_PED_OFF ? "OFF" : m < 128u ? "CC" : "NOTE", "", VAL(1u), -1, ICON_AUTO);
    if (m != LNP_PED_OFF)
        fmt_int(val, (int32_t)(m & 0x7Fu));
    draw_column(2, "NUM", m == LNP_PED_OFF ? "--" : val, "", m == LNP_PED_OFF ? C_DIM : VAL(2u), -1, ICON_AUTO);
    lnp_act_cols(3);
    return;
}
UI_SMALL static void lnp_cols_lib(void)
{
    char val[16];
    int used = lnp_used(lnp_slot);
    lnp_slot_label(val, lnp_slot);
    draw_column(0, "SLOT", val, "", VAL(0u), (int32_t)lnp_slot * 1000 / (int32_t)(LNP_SONGS - 1u), ICON_AUTO);
    (void)used;
    lnp_act_cols(1);
}
UI_SMALL static void lnp_columns(uint32_t g)
{
    if (LNP_SCNPG(g)) {
        lnp_cols_scn(g);
        return;
    }
    switch (g) {
    case GR_LGRV: lnp_cols_grv(); break;
    case GR_LPAT: lnp_cols_pat(); break;
    case GR_LSET: lnp_cols_set(); break;
    case GR_LSONG: lnp_cols_song(); break;
    case GR_LNAME: lnp_cols_name(); break;
    case GR_LSND: lnp_cols_snd(); break;
    case GR_LMIDI: lnp_cols_midi(); break;
    case GR_LPLAY: {                                     /* (v0.3) QUANT, COUNT IN; DUCK (MASTER's, a setting of the unit) */
        char v[8];
        draw_column(0, "QUANT", LNP_QN[lnp_quant & 3u], "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "COUNT", lnp_cin ? "1 BAR" : "OFF", "", VAL(1u), -1, ICON_AUTO);
        draw_column(2, "", "", "", C_DIM, -1, ICON_AUTO);
        fmt_int(v, song.g[G_DUCK] * 100 / 127);
        draw_column(3, "DUCK", v, "%", VAL(3u), song.g[G_DUCK] * 1000 / 127, ICON_AUTO);
        break;
    }
    case GR_LSETUP:
        for (g = 0; g < 3u; g++)
            draw_column(g, "", "", "", C_DIM, -1, ICON_AUTO);
        {                                                /* (the GLO review: the CPU here; no USB host: its state) */
            char v[8];
            if (usb.config)
                fmt_int(v, (int32_t)(song.cpu_q8 * 100u / 256u));
            else
                str_cpy(v, !usb.up ? "OFF" : usb.setups ? "ENUM" : usb.sof_seen ? "BUS" : "WAIT", sizeof v);
            draw_column(3, usb.config ? "CPU" : "USB", v, usb.config ? "%" : "", C_HI, -1, ICON_AUTO);
        }
        break;
    case GR_LPED: lnp_cols_ped(); break;
    case GR_LLIB: lnp_cols_lib(); break;
    default: break;
    }
}

/* one detent arms a GO, a second one within ~1.5 s acts (as SAVE > USER) */
UI_SMALL static int lnp_armed(uint32_t id, const char *what)
{
    if (song.playing && id >= 0xD0u && ((0xCDCu >> (id - 0xD0u)) & 1u)) {   /* (robustness 2: ERASE, SAVE, SAVE NAME,
                                                          * STORE, CLEAR, SAVE / CLEAR GROOVE write the flash, whose
                                                          * erase silences the sound ~50 ms: stopped only) */
        ui.arm = 0;
        ui_message("STOP TO SAVE");
        return 0;
    }
    if (ui.arm != id) {
        ui.arm = (uint8_t)id;
        ui.arm_t = 90;
        ui_say(LNP_AGAIN, what);
        return 0;
    }
    ui.arm = 0;
    return 1;
}

/* SAVE is the one "do it" (Jim, 2026-12-04): the knobs only pick. Where a page has something to do, KNOB 4 is ACTION
 * (ENTER first where there is a level below) and SAVE runs it; then ACTION is the first again. What erases or
 * overwrites asks for SAVE twice (lnp_armed). Each action: its name << 3 | the knob code that does it (0: ENTER) */
enum { LA_ENTER, LA_GO, LA_REMOVE, LA_LOAD, LA_SAVE, LA_ERASE, LA_TO, LA_STORE, LA_CLEAR, LA_UNDO, LA_LEARN, LA_INIT,
       LA_CLRPAT, LA_NEW, LA_DEL, LA_CHANGE };
static const char *const LNP_AN[] = {"ENTER", "GO", "REMOVE", "LOAD", "SAVE", "ERASE", "TO", "STORE", "CLEAR", "UNDO",
                                     "LEARN", "INIT", "CLR PAT", "NEW", "DEL", "CHANGE"};
#define LA(n, s) ((uint8_t)((n) << 3 | (s)))
#define GR_TOOLS 0xFEu                                   /* (SLOOP's TOOLS has no graph of its own) */
typedef struct {
    uint8_t g, dead, n, a[5];                            /* dead: bit c, KNOB c+1 did an action (now nothing) */
} lnp_acts_t;
static const lnp_acts_t LNP_ACTS[] = {
    {GR_LSET, 0, 4, {LA(LA_ENTER, 0), LA(LA_GO, 3), LA(LA_REMOVE, 4), LA(LA_CHANGE, 5)}},
    {GR_LLIB, 6, 4, {LA(LA_ENTER, 0), LA(LA_LOAD, 1), LA(LA_SAVE, 3), LA(LA_ERASE, 2)}},
    {GR_LNAME, 0, 2, {LA(LA_ENTER, 0), LA(LA_DEL, 5)}},
    {GR_LSND, 2, 5, {LA(LA_ENTER, 0), LA(LA_TO, 1), LA(LA_STORE, 5), LA(LA_CLEAR, 3), LA(LA_INIT, 6)}},
    {GR_LSCN2, 0, 2, {LA(LA_ENTER, 0), LA(LA_ERASE, 3)}},
    {GR_LGRV, 6, 4, {LA(LA_ENTER, 0), LA(LA_LOAD, 1), LA(LA_SAVE, 2), LA(LA_CLEAR, 3)}},
    {GR_LPAT, 4, 2, {LA(LA_UNDO, 4), LA(LA_CLEAR, 5)}},
    {GR_LPED, 0, 1, {LA(LA_LEARN, 3)}},
    {GR_USER, 6, 3, {LA(LA_LOAD, 1), LA(LA_SAVE, 3), LA(LA_ERASE, 2)}},
};
UI_SMALL static const lnp_acts_t *lnp_acts(void)          /* the page's actions (0: none) */
{
    const page_t *pg = cur_page();
    uint32_t g = pg->fam == FAM_SAVE && pg->graph == GR_NONE ? GR_TOOLS : pg->graph, i;
    if (LNP_SEQ_UI || ui.home || lnp_stage || ui.menu)
        return 0;
    if (lnp_act_pg != ui.page)                           /* (another page: its first action) */
        lnp_act_pg = ui.page, lnp_act = 0;
    for (i = 0; i < NELEM(LNP_ACTS); i++)
        if (LNP_ACTS[i].g == g)
            return &LNP_ACTS[i];
    return 0;
}
/* ui_input.c edit_param: 1 the knob was the action's (KNOB 4: which one; a knob that acted before: nothing now) */
UI_SMALL static int lnp_act_knob(uint32_t slot, int32_t steps)
{
    const lnp_acts_t *t = lnp_act_run ? 0 : lnp_acts();
    if (!t)
        return 0;
    if (slot == 3u) {
        lnp_act = (uint8_t)clamp((int32_t)lnp_act + steps, 0, (int32_t)t->n - 1);
        ui.arm = 0;
        lnp_gen++;
        return 1;
    }
    return (t->dead >> slot) & 1u;
}
UI_SMALL static void lnp_act_cols(uint32_t from)        /* KNOB 4: ACTION; the knobs from "from" up that acted: blank */
{
    const lnp_acts_t *t = lnp_acts();
    uint32_t c;
    if (!t)
        return;
    for (c = from; c < 3u; c++)
        if ((t->dead >> c) & 1u)
            draw_column(c, "", "", "", C_DIM, -1, ICON_AUTO);
    draw_column(3, "SAVE", LNP_SEQ_UI ? "" : t->g == GR_LPED && lnp_plearn ? "PRESS" : LNP_AN[t->a[lnp_act % t->n] >> 3],
                "", VAL(3u), -1, ICON_AUTO);
}
static void edit_param(uint32_t slot, int32_t steps);
static void lnp_level_down(uint32_t g);
/* SAVE tapped on a page with actions: the one KNOB 4 shows (1: the page has some) */
UI_SMALL static int lnp_act_do(void)
{
    const lnp_acts_t *t = lnp_acts();
    uint32_t a, k;
    if (!t)
        return 0;
    a = t->a[lnp_act % t->n];
    k = a & 7u;
    if ((a >> 3) == LA_ENTER || (t->g == GR_LSET && lnp_pos >= lnp_set.n)) {   /* (the ADD row: SAVE adds) */
        lnp_level_down(cur_page()->graph);
        return 1;
    }
    lnp_act_run = 1;
    if (LNP_PAGE(cur_page()))
        lnp_knob(cur_page()->graph, k, 1);
    else
        edit_param(k, 1);                                /* (SLOOP's USER, TOOLS: their GO knobs) */
    lnp_act_run = 0;
    if (!ui.arm)                                         /* (done, not waiting for the second SAVE) */
        lnp_act = 0;
    ui.force = 1;
    return 1;
}

UI_SMALL static void lnp_set_add(uint32_t k)            /* a saved song not in the set yet: at its end */
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return;
    if (lnp_set.n < LNP_SETMAX) {
        lnp_set.slot[lnp_set.n++] = (uint8_t)k;
        lnp_set_touch();
    }
}

/* a name's character turned: A..Z first after the space, wrapping (song NAME, SCN NAME) */
UI_SMALL static char lnp_char_step(char ch, int32_t steps)
{
    const int32_t n = (int32_t)LNP_NCHARS;
    return LNP_CHARS[((int32_t)lnp_char_at(ch) + steps % n + n) % n];
}
UI_SMALL static void lnp_knob_grv(uint32_t slot, int32_t steps) /* GROOVE, LOAD (into the drum steps), SAVE (from them), CLEAR */
{
    int user = lnp_grv_sel > LNP_NGROOVE, rc;
    uint32_t us = user ? lnp_grv_sel - LNP_NGROOVE - 1u : 0u, out = 0;
    lnp_gen++;
    if (slot == 0u) {
        lnp_grv_sel = (uint8_t)clamp((int32_t)lnp_grv_sel + steps, 1, (int32_t)LNP_NGALL);
        ui.arm = 0;
        if (lnp_grv_sel <= LNP_NGROOVE || lnp_ugr(lnp_grv_sel - LNP_NGROOVE - 1u))
            lnp_gpv_hear(lnp_grv_sel);               /* (heard as it is picked, given back on leaving) */
        return;
    }
    if (steps <= 0)
        return;
    if (slot == 1u) {                                /* LOAD: into the drum steps, to hear and edit (DRUMS > GRID) */
        if (user && !lnp_ugr(us)) {
            ui_message("EMPTY GROOVE");
        } else if (lnp_armed(0xD9u, "LOAD GROOVE")) {
            lnp_gpv_end(0);                          /* (what is heard: kept) */
            lnp_groove_put(lnp_grv_sel);
            lnp_groove_now = 0xFEu;                  /* (a scene writes its own again) */
            lnp_grv_ld = lnp_grv_sel;
            ui_message("LOADED: EDIT IN GRID");   /* (review C2-1: it fits, the page's name) */
        }
    } else if (slot == 2u) {                         /* SAVE: the drum steps into this user groove */
        if (!user) {
            ui_message("SAVE INTO USER 1-8");
        } else if (lnp_armed(0xDAu, "SAVE GROOVE")) {
            lnp_gpv_end(1);                          /* (the steps as they were, not the one heard) */
            rc = lnp_ugr_save(us, 0, &out);
            ui_message(rc == 1 ? "NO DRUM HITS" : rc ? "SAVE FAILED" : out ? "SAVED: 6 SOUNDS KEPT" : "GROOVE SAVED");
        }
    } else if (slot == 3u && user && lnp_ugr(us) && lnp_armed(0xDBu, "CLEAR GROOVE")) {
        rc = lnp_ugr_save(us, 1, &out);
        ui_message(rc ? "CLEAR FAILED" : "GROOVE CLEARED");
    }
    return;
}
UI_SMALL static void lnp_knob_pat(uint32_t slot, int32_t steps) /* REC on / off, UNDO the last note, CLEAR (twice), MODE PAT / OFF */
{
    uint32_t ti = song.sel;
    if (is_drum(TSEL) || ti >= NPART)
        return;
    if (slot == 0u) {
        arp_prec = steps > 0 ? (uint8_t)(ti + 1u) : 0u;
        if (steps > 0 && (arp_plen[ti] >= ARP_PATN || arp_psteps(ti) >= ARP_PSTEPS))
            ui_message("PAT FULL: UNDO / CLEAR");
    } else if (slot == 4u && steps > 0 && arp_plen[ti]) {   /* UNDO: the last note, or a run one step shorter */
        uint8_t *e = &arp_pat[ti][arp_plen[ti] - 1u];
        if (*e >= 0x80u && pat_dur(*e) > 1u)
            (*e)--;
        else
            arp_plen[ti]--;
    } else if (slot == 5u && steps > 0 && arp_plen[ti] && lnp_armed(0xD8u, "CLEAR PAT")) {
        arp_plen[ti] = 0;
        ui_message("PAT CLEARED");
    } else if (slot == 1u) {                         /* MODE: PAT / OFF (KNOB 2; KNOB 4 is ACTION) */
        TSEL->p[P_AMODE] = (int16_t)(steps > 0 ? AM_PAT : AM_OFF);
    }
    arp_pgen++;
    return;
}
UI_SMALL static void lnp_knob_set(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        lnp_pos = (uint8_t)clamp((int32_t)lnp_pos + steps, 0, lnp_set.n + 1);
        ui.arm = 0;
        if (lnp_repk < LNP_SONGS && lnp_act == 3u)
            lnp_act = 0;                                 /* (review R2-2: the pick dropped, KNOB 4 back on ENTER) */
        lnp_repk = 0xFFu;
    } else if (slot == 1u) {                         /* the song at POS: the next / previous saved one (ADD row: the one
                                                      * SAVE adds; ACTION REMOVE takes a position out) */
        uint32_t n = 0, k, cur, i;
        uint8_t list[LNP_SONGS];
        for (k = 0; k < LNP_SONGS; k++)
            if (lnp_used(k))
                list[n++] = (uint8_t)k;
        if (!n)
            return;
        cur = lnp_pos < lnp_set.n ? (lnp_repk < LNP_SONGS ? lnp_repk : lnp_set.slot[lnp_pos]) : lnp_addk;
        for (i = 0; i < n && list[i] != cur; i++)
            ;
        if (i >= n)
            i = steps > 0 ? n - 1u : 0u;
        k = list[(uint32_t)(((int32_t)i + steps % (int32_t)n + (int32_t)n) % (int32_t)n)];
        if (lnp_pos > lnp_set.n)
            return;
        if (lnp_pos == lnp_set.n) {
            lnp_addk = (uint8_t)k;
            lnp_gen++;
            return;
        }
        lnp_repk = (uint8_t)(k == lnp_set.slot[lnp_pos] ? 0xFFu : k);   /* (Jim's rule: a knob picks, SAVE does: the
                                                      * row changes on CHANGE, SAVE twice) */
        lnp_act = lnp_repk < LNP_SONGS ? 3u : 0u;
        ui.arm = 0;
        if (lnp_repk < LNP_SONGS)
            ui_message("SAVE TWICE: CHANGE");
    } else if (slot == 5u && lnp_pos < lnp_set.n) {   /* CHANGE: the song KNOB 2 picked, at POS */
        if (lnp_repk >= LNP_SONGS || !lnp_used(lnp_repk))
            ui_message("PICK A SONG: KNOB 2");
        else if (lnp_armed(0xDDu, "CHANGE")) {
            lnp_set.slot[lnp_pos] = lnp_repk;
            lnp_repk = 0xFFu;
            lnp_set_touch();
            ui_message("SONG CHANGED");
        }
    } else if (slot == 2u && lnp_pos < lnp_set.n) {   /* MOVE: one place up / down */
        int32_t to = clamp((int32_t)lnp_pos + (steps > 0 ? 1 : -1), 0, (int32_t)lnp_set.n - 1);
        uint8_t t = lnp_set.slot[to];
        lnp_set.slot[to] = lnp_set.slot[lnp_pos];
        lnp_set.slot[lnp_pos] = t;
        lnp_pos = (uint8_t)to;
        lnp_set_touch();
    } else if (slot == 3u && steps > 0 && lnp_pos < lnp_set.n) {
        lnp_go(lnp_set.slot[lnp_pos]);
    } else if (slot == 4u && lnp_pos < lnp_set.n && lnp_armed(0xDCu, "REMOVE")) {   /* (the song stays in SONGS) */
        uint32_t i;
        for (i = lnp_pos; i + 1u < lnp_set.n; i++)
            lnp_set.slot[i] = lnp_set.slot[i + 1u];
        lnp_set.n--;
        lnp_set_touch();
        ui_message("REMOVED FROM THE SET");
    }
    lnp_gen++;
    return;
}
UI_SMALL static void lnp_knob_song(uint32_t slot, int32_t steps)
{
    uint32_t i;
    if (slot == 0u) {
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_K1, steps, GP[G_BPM].max - GP[G_BPM].min), GP[G_BPM].min,
                                       GP[G_BPM].max);
    } else if (slot == 1u) {
        song.g[G_SWING] = (int16_t)clamp(song.g[G_SWING] + steps, GP[G_SWING].min, GP[G_SWING].max);
    } else if (slot == 2u) {
        int32_t r = ((int32_t)trk[0].p[P_ROOT] + steps % 12 + 12) % 12;
        for (i = 0; i < NPART; i++)
            trk[i].p[P_ROOT] = (int16_t)r;
    } else if (slot == 3u) {
        int32_t s = clamp(trk[0].p[P_SCALE] + steps, TP[P_SCALE].min, TP[P_SCALE].max);
        for (i = 0; i < NPART; i++)
            trk[i].p[P_SCALE] = (int16_t)s;
    }
    if (slot < 4u && lnp_cur != LNP_NONE)
        lnp_hdr_touch();                             /* (saved by itself, Jim O1) */
    lnp_gen++;
    return;
}
UI_SMALL static void lnp_knob_name(uint32_t slot, int32_t steps)
{
    uint32_t i;
    lnp_nm_sync();
    if (lnp_cur == LNP_NONE)
        return;
    if (slot == 1u) {                                /* (Jim O2: as PART NAME, KNOB 2 the position, KNOB 3 the letter) */
        lnp_nm_pos = (uint8_t)clamp((int32_t)lnp_nm_pos + steps, 0, 11);
    } else if (slot == 2u) {                         /* the character: A..Z first after the space, wrapping */
        lnp_nm[lnp_nm_pos] = lnp_char_step(lnp_nm[lnp_nm_pos], steps);
        lnp_hdr_touch();
    } else if (slot == 0u) {                         /* SIG: the song's time signature (MIX gone, Jim 2026-12-04) */
        lnp_sig_now = (uint8_t)clamp((int32_t)lnp_sig_now + steps, 0, (int32_t)LNP_NSIG - 1);
        lnp_hdr_touch();
    } else if (slot == 5u && steps > 0) {            /* DEL: the character out, the rest moves left */
        for (i = lnp_nm_pos; i < 11u; i++)
            lnp_nm[i] = lnp_nm[i + 1u];
        lnp_nm[11] = ' ';
        lnp_hdr_touch();
    }
    lnp_gen++;
    return;
}
/* SOUNDS, KNOB 1: the keys play the track that sounds (a drum sound: DR; a synth sound with DR selected: T1) for a
 * while; the track selected before (lnp_pv_osel - 1) given back on an empty sound, on leaving, before STORE / CLEAR */
UI_SMALL static void lnp_pv_keys(uint32_t kind)
{
    uint32_t orig = lnp_pv_osel ? lnp_pv_osel - 1u : song.sel;
    uint32_t want = kind == LNP_SND_DRUM ? TRK_DRUM : kind == LNP_SND_EMPTY ? orig : orig < NPART ? orig : 0u;
    if (want != orig) {
        if (!lnp_pv_osel)
            lnp_pv_osel = (uint8_t)(orig + 1u);
        track_select(want);
    } else if (lnp_pv_osel) {
        track_select(orig);
        lnp_pv_osel = 0;
    }
}
/* SOUNDS, KNOB 1: sound n heard on a track that can take it (a drum sound: the drums; else the selected synth track) */
UI_SMALL static void lnp_pv_hear(uint32_t n)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t ti, i;
    track_t *t;
    if (s->snd[n].kind == LNP_SND_EMPTY)
        return;
    ti = s->snd[n].kind == LNP_SND_DRUM ? TRK_DRUM : song.sel < NPART ? song.sel : 0u;
    if (lnp_pv.on && (lnp_pv.trk != ti || lnp_pv.cur != lnp_cur || lnp_pv.scn != lnp_scene))
        lnp_pv_end(1);
    t = &trk[ti];
    if (!lnp_pv.on) {
        lnp_pv.on = 1, lnp_pv.trk = (uint8_t)ti, lnp_pv.cur = lnp_cur, lnp_pv.scn = (uint8_t)lnp_scene;
        if (ti == TRK_DRUM)
            lnp_drlink();
        for (i = 0; i < P_COUNT; i++)
            lnp_pv.p[i] = t->p[i];
        lnp_pv.eng = t->eng_req, lnp_pv.preset = t->preset, lnp_pv.user = t->user;
        lnp_pv.tsnd = ti == TRK_DRUM ? lnp_drum_snd : lnp_tsnd[ti];
        if (ti < NPART) {
            memcpy(lnp_pv.pat, arp_pat[ti], ARP_PATN);
            lnp_pv.plen = arp_plen[ti];
            lnp_pv.hush = lnp_hush;
        }
    }
    lnp_sound_to(t, s, &s->snd[n], 0);
    if (ti < NPART) {
        t->p[P_MUTE] = 0;
        lnp_hush &= (uint8_t)~(1u << ti);
    }
}
UI_SMALL static void lnp_knob_snd(uint32_t slot, int32_t steps)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t n = lnp_snd_sel, t = song.sel, drum = is_drum(TSEL);
    if (lnp_cur == LNP_NONE)
        return;
    if (slot == 0u) {
        lnp_snd_sel = (uint8_t)clamp((int32_t)lnp_snd_sel + steps, 0, LNP_SND - 1);
        ui.arm = 0;
        lnp_pv_keys(s->snd[lnp_snd_sel].kind);       /* (the keys play the track that sounds) */
        lnp_pv_hear(lnp_snd_sel);                    /* (heard as it is picked, given back on leaving) */
    } else if (slot == 2u) {                         /* LEVEL: the sound's, on the track that plays it (MIX gone) */
        uint32_t h = lnp_snd_trk(n);
        if (h >= NTRK) {
            ui_message("NOT ON A TRACK: TO");
        } else {
            int16_t v;
            if (h == TRK_DRUM)
                lnp_drlink();
            v = (int16_t)clamp(trk[h].p[P_LEVEL] + steps, TP[P_LEVEL].min, TP[P_LEVEL].max);
            trk[h].p[P_LEVEL] = v;
            if (h == TRK_DRUM)
                lnp_drlink();
            if (lnp_pv.on && lnp_pv.trk == h)
                lnp_pv.p[P_LEVEL] = v;               /* (browsing on it: kept when it is given back) */
        }
    } else if (steps <= 0) {
        return;
    } else if (lnp_pv_osel) {                        /* (a track lent to the keys: TO loads into it, kept; */
        if (slot != 1u)                              /* STORE / CLEAR: the track selected before, first) */
            lnp_pv_keys(LNP_SND_EMPTY);
        lnp_pv_osel = 0;
        lnp_knob_snd(slot, steps);
        return;
    } else if (slot == 1u) {                         /* TO: the sound into the selected track */
        if (s->snd[n].kind == LNP_SND_EMPTY)
            ui_message("EMPTY SOUND");
        else if (drum != (s->snd[n].kind == LNP_SND_DRUM))
            ui_message(drum ? "NOT A DRUM SOUND" : "A DRUM SOUND");
        else {                                       /* (SAVE once: nothing is lost, the song keeps it) */
            lnp_pv_end(lnp_pv.trk != t);             /* (on this track: kept, not given back) */
            lnp_sound_to(TSEL, s, &s->snd[n], 1);
            if (drum) {
                lnp_drum_snd = (uint8_t)n;
            } else {
                lnp_tsnd[t] = (uint8_t)n;
                TSEL->p[P_MUTE] = 0;
            }
            ui_message("SOUND LOADED");
        }
    } else if (slot == 6u && lnp_armed(0xDFu, "INIT")) {   /* INIT: the selected track's sound from its engine's start */
        if (drum) {
            ui_message("NOT ON DRUMS");
        } else {
            lnp_pv_end(1);
            set_engine(TSEL->eng_req);
            ui_message("SOUND INIT");
        }
    } else if (slot == 5u && lnp_armed(0xD6u, "STORE")) {   /* STORE: the selected track's sound into sound n */
        if (lnp_put_snd(n, t) == 0) {
            if (drum)
                lnp_drum_snd = (uint8_t)n;
            else
                lnp_tsnd[t] = (uint8_t)n;
            ui_message("SOUND STORED");
        } else {
            ui_message("STORE FAILED");
        }
    } else if (slot == 3u && s->snd[n].kind != LNP_SND_EMPTY && lnp_armed(0xD7u, "CLEAR")) {
        uint32_t i, j;
        lnp_pv_end(1);
        if (lnp_tsnd[0] == n || lnp_tsnd[1] == n || lnp_tsnd[2] == n || lnp_drum_snd == n) {
            ui_message("IN USE ON A TRACK");
        } else if (lnp_put_snd(n, LNP_NONE) == 0) {
            for (i = 0; i < LNP_SCN; i++)            /* (the scenes playing it: that track silent) */
                for (j = 0; j < 3u; j++)
                    if (lnp_scn[i].snd[j] == n)
                        lnp_scn[i].snd[j] = LNP_NONE;
            lnp_set_touch();
            ui_message("SOUND CLEARED");
        } else {
            ui_message("CLEAR FAILED");
        }
    }
    lnp_gen++;
    return;
}
UI_SMALL static void lnp_knob_scn(uint32_t g, uint32_t slot, int32_t steps)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t n = lnp_scn_count(), sc = lnp_scn_sel;
    if (lnp_cur == LNP_NONE)
        return;
    if (slot == 0u) {
        lnp_scn_sel = (uint8_t)clamp((int32_t)lnp_scn_sel + steps, 0, (int32_t)(n < LNP_SCN ? n : LNP_SCN - 1u));
        if (lnp_scn_sel < n)
            lnp_scene_apply(lnp_scn_sel, 0);         /* (heard as it is picked) */
        ui.arm = 0;
        lnp_gen++;
        return;
    }
    if (sc >= n) {                                   /* NEW: SAVE makes it (lnp_level_down), no knob does */
        ui_message("NEW PART: PRESS SAVE");
        return;
    }
    if (g == GR_LSCN) {                              /* TRK 1..3: "--" or one of the song's synth sounds */
        uint8_t list[LNP_SND + 1u];
        uint32_t c = 0, i, at = 0, w = lnp_scn[sc].snd[slot - 1u];
        list[c++] = LNP_NONE;
        for (i = 0; i < LNP_SND; i++)
            if (s->snd[i].kind == LNP_SND_PART)
                list[c++] = (uint8_t)i;
        for (i = 0; i < c; i++)
            if (list[i] == w)
                at = i;
        lnp_scn[sc].snd[slot - 1u] = list[(uint32_t)clamp((int32_t)at + steps, 0, (int32_t)c - 1)];
        if (song.sel != slot - 1u)
            track_select(slot - 1u);                 /* (the keys play the track just changed) */
    } else if (g == GR_LSCNL) {                      /* 6.4: LINK 1..3 on / off */
        if (slot < 1u || slot > 3u)
            return;
        if (steps > 0)
            lnp_scn[sc].dry |= (uint8_t)(1u << (2u + slot));
        else
            lnp_scn[sc].dry &= (uint8_t)~(1u << (2u + slot));
    } else if (g == GR_LSCNF) {                      /* (v0.3) FILL on / off */
        if (slot != 1u)
            return;
        lnp_scn[sc].col = (uint8_t)((lnp_scn[sc].col & 15u) | (steps > 0 ? 0x80u : 0u));
    } else if (g == GR_LSCN3) {                      /* ARP 1..3: SND (the sound's own), OFF, UP, .. */
        lnp_scn[sc].arp[slot - 1u] = (uint8_t)clamp((int32_t)lnp_scn[sc].arp[slot - 1u] + steps, 0,
                                                     TP[P_AMODE].max + 1);
    } else if (g == GR_LSCNN) {                      /* the name: saved with the setlist (no SAVE) */
        char *nm = lnp_scn[sc].name;
        uint32_t i;
        if (slot == 1u) {
            lnp_sn_pos = (uint8_t)clamp((int32_t)lnp_sn_pos + steps, 0, 5);
            lnp_gen++;
            return;
        }
        if (slot == 3u) {                            /* COLOR: the next / previous of the eight */
            lnp_scn[sc].col = (uint8_t)((lnp_scn[sc].col & 0x80u) | (1u + (lnp_scn_col(sc) + 8u + (uint32_t)(steps % 8)) % 8u));
            lnp_set_touch();
            return;
        }
        for (i = 0; i < 6u; i++)
            if (nm[i] < 32 || nm[i] > 126)
                nm[i] = ' ';
        if (slot == 2u) {
            nm[lnp_sn_pos] = lnp_char_step(nm[lnp_sn_pos], steps);
        } else {
            return;
        }
        for (i = 6u; i > 0u && nm[i - 1u] == ' '; i--)
            nm[i - 1u] = 0;                          /* (0-padded, as stored) */
        lnp_set_touch();
        lnp_gen++;
        return;
    } else if (slot == 1u) {
        int32_t ix = (lnp_scn[sc].drum & 1u) ? 1 + (int32_t)lnp_scn_groove(&lnp_scn[sc]) : 0;   /* OFF, KEYS, the grooves */
        ix = clamp(ix + steps, 0, (int32_t)LNP_NGALL + 1);
        lnp_scn[sc].drum = (uint8_t)(ix ? ((uint32_t)(ix - 1) << 1) | 1u : 0u);
    } else if (slot == 2u) {
        lnp_scn[sc].dry = (uint8_t)((lnp_scn[sc].dry & ~7u) | (steps > 0 ? 7u : 0u));
    } else if (slot == 3u && steps > 0) {
        uint32_t i;
        if (!sc) {
            ui_message("PART 1 STAYS");
            return;
        }
        if (!lnp_armed(0xD8u, "ERASE PART"))
            return;
        for (i = sc; i + 1u < LNP_SCN; i++)
            lnp_scn[i] = lnp_scn[i + 1u];
        memset(&lnp_scn[LNP_SCN - 1u], 0, sizeof(lnp_scn_t));
        n--;
        if (lnp_scn_sel >= n)
            lnp_scn_sel = (uint8_t)(n - 1u);
        lnp_scene_apply(lnp_scn_sel, 0);
        lnp_set_touch();
        ui_message("PART ERASED");
        return;
    } else {
        return;
    }
    lnp_scn[sc].used = LNP_SCN_USED;
    lnp_scene_apply(sc, 0);
    lnp_set_touch();
    return;
}
UI_SMALL static void lnp_knob_ped(uint32_t slot, int32_t steps) /* 8: ACTION, TYPE, NUMBER, LEARN (kept with the setlist) */
{
    uint32_t m = lnp_ped[lnp_pact], n = m == LNP_PED_OFF ? 20u + lnp_pact : m & 0x7Fu;
    int32_t ty = m == LNP_PED_OFF ? 2 : m < 128u ? 0 : 1;
    if (slot == 0u) {
        lnp_pact = (uint8_t)clamp((int32_t)lnp_pact + steps, 0, LNP_PA - 1);
        lnp_plearn = 0;
        return;
    }
    if (slot == 3u) {                                /* right: the next press on the Show channel; left: not */
        lnp_plearn = (uint8_t)(lnp_act_run ? !lnp_plearn && lnp_mch : steps > 0 && lnp_mch);   /* (SAVE: on / off) */
        ui_message(!lnp_mch ? "SHOW CH: GLO 5/7" : lnp_plearn ? "PRESS A PEDAL" : "LEARN OFF");
        return;
    }
    if (slot == 1u)
        ty = clamp(ty + steps, 0, 2);
    else if (slot == 2u && ty < 2)
        n = (uint32_t)clamp((int32_t)n + steps, ty, 127);   /* (NOTE 0 is OFF's code) */
    else
        return;
    lnp_ped[lnp_pact] = (uint8_t)(ty == 2 ? LNP_PED_OFF : ty ? 0x80u | (n ? n : 1u) : n);
    lnp_ped_sync();
    lnp_set_touch();
    return;
}
UI_SMALL static void lnp_knob_midi(uint32_t slot, int32_t steps) /* kept with the setlist */
{
    if (slot == 0u)
        lnp_mch = (uint8_t)clamp((int32_t)lnp_mch + steps, 0, 16);
    else if (slot == 1u)
        lnp_mpc_off = steps < 0;
    else if (slot == 3u) {
        song.g[G_DRMAP] = (int16_t)(steps > 0);          /* (a setting of the unit: SLOOP's autosave keeps it) */
        return;
    } else
        return;
    lnp_set.rsv[1] = lnp_mch;
    lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & ~1u) | lnp_mpc_off);
    lnp_set_touch();
    return;
}
UI_SMALL static void lnp_knob_lib(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        lnp_slot = (uint8_t)clamp((int32_t)lnp_slot + steps, 0, LNP_SONGS - 1);
        ui.arm = 0;
        return;
    }
    if (steps <= 0)
        return;
    if (slot == 1u && lnp_used(lnp_slot) && lnp_armed(0xD1u, "LOAD")) {
        lnp_go(lnp_slot);
    } else if (slot == 2u && lnp_used(lnp_slot) && lnp_armed(0xD2u, "ERASE")) {
        if (lnp_put(lnp_slot, 0) == 0) {
            if (lnp_cur == lnp_slot)
                lnp_cur = LNP_NONE;
            if (lnp_cue == lnp_slot)
                lnp_cue = LNP_NONE;
            lnp_set_clean();
            lnp_set_touch();
            ui_message("SONG ERASED");
        } else {
            ui_message("ERASE FAILED");
        }
    } else if (slot == 3u && lnp_armed(0xD3u, "SAVE")) {
        if (lnp_put(lnp_slot, 1) == 0) {
            lnp_cur = lnp_slot;
            lnp_set_add(lnp_slot);
            lnp_set_save();                          /* (its scenes with it, at once) */
            ui_message("SONG SAVED");
        } else {
            ui_message("SAVE FAILED");
        }
    }
    lnp_gen++;
}
/* a knob turned on one of LIVEnPERF's pages (g: its graph), slot 0..3, steps (0: nothing) */
UI_SMALL static void lnp_knob(uint32_t g, uint32_t slot, int32_t steps)
{
    if (!steps)
        return;
    if (LNP_SCNPG(g)) {
        lnp_knob_scn(g, slot, steps);
        return;
    }
    switch (g) {
    case GR_LGRV: lnp_knob_grv(slot, steps); break;
    case GR_LPAT: lnp_knob_pat(slot, steps); break;
    case GR_LSET: lnp_knob_set(slot, steps); break;
    case GR_LSONG: lnp_knob_song(slot, steps); break;
    case GR_LNAME: lnp_knob_name(slot, steps); break;
    case GR_LSND: lnp_knob_snd(slot, steps); break;
    case GR_LPED: lnp_knob_ped(slot, steps); break;
    case GR_LMIDI: lnp_knob_midi(slot, steps); break;
    case GR_LPLAY:                                       /* (v0.3) kept with the setlist; DUCK by SLOOP's autosave */
        if (slot == 3u) {
            song.g[G_DUCK] = (int16_t)clamp(song.g[G_DUCK] + accel(EN_K1 + 3u, steps, 127), 0, 127);
            break;
        }
        if (slot == 0u)
            lnp_quant = (uint8_t)clamp((int32_t)lnp_quant + steps, 0, 3);
        else if (slot == 1u)
            lnp_cin = steps > 0;
        else
            break;
        lnp_set_touch();
        break;
    case GR_LLIB: lnp_knob_lib(slot, steps); break;
    default: break;
    }
}

/* ------------------------------------------------- ESCENARIO (minimal) --- */
/* The stage screen (UX v0.2 6.1, phase 1's minimal version): the song, where it is in the set, BPM large, key and
 * time signature, its sounds, the next song. HOME on SETLIST / SONG / SONGS opens it, HOME again closes it; EDIT /
 * GLO: the previous / next song of the set (cued while the music plays). Drawn only when something on it changed. */
static uint32_t lnp_stage_sig;
static uint8_t lnp_show_list;                           /* Show: HOME tapped, the setlist shown */
static uint8_t lnp_pick;                                /* Show: SEQ tapped, the STAGE layer: the next white key picks */
static uint32_t lnp_home_held(void);
static void lnp_show_list_draw(void);

/* s in FONT_L at canvas row y, scaled num/den (the splash's way: drawn small at the left, scaled in place from the
 * end); too wide for the screen: unscaled */
UI_SMALL static void lnp_big(uint32_t y, const char *s, uint16_t col, uint32_t num, uint32_t den)
{
    uint32_t w = text_w(&FONT_L, s), h = FONT_L.h, W = w * num / den, H = h * num / den, r, x, off;
    if (W > 236u || y + H > cv_h) {
        W = w;
        H = h;
    }
    if (!w || y + H > cv_h)
        return;
    off = (240u - W) / 2u;
    cv_text(0, (int32_t)y, &FONT_L, s, col);
    for (r = H; r-- > 0;)
        for (x = W; x-- > 0;)
            cv_px[(y + r) * 240u + off + x] = cv_px[(y + r * h / H) * 240u + x * w / W];
    for (r = 0; r < H; r++)
        for (x = 0; x < off; x++)
            cv_px[(y + r) * 240u + x] = swap16(C_BLACK);
}

UI_SMALL static int32_t lnp_set_index(uint32_t k)       /* k's place in the set, -1: not there */
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return (int32_t)i;
    return -1;
}

/* EDIT / GLO on the stage: the previous / next song of the set (from the one waiting, if any) */
UI_SMALL static void lnp_step(int32_t d)
{
    int32_t i = lnp_set_index(lnp_cue != LNP_NONE ? lnp_cue : lnp_cur);
    if (!lnp_set.n)
        return;
    if (i >= 0 && (i + d < 0 || i + d >= (int32_t)lnp_set.n)) {
        ui_message(d < 0 ? "FIRST SONG" : "LAST SONG");  /* (said, not silent) */
        return;
    }
    i = i < 0 ? 0 : clamp(i + d, 0, (int32_t)lnp_set.n - 1);
    if (lnp_set.slot[i] == lnp_cur && lnp_cue != LNP_NONE) {
        lnp_cue = LNP_NONE;                              /* (back to the one playing: nothing waits) */
        lnp_qsong = 0;
        lnp_gen++;
        return;
    }
    if (lnp_set.slot[i] != lnp_cur)
        lnp_go(lnp_set.slot[i]);
}

#define LNP_HINT "ENV<PART>LFO  EDIT<SONG>GLO"
UI_SMALL static void lnp_stage_draw(void)
{
    char b[24], nm[13];
    uint32_t ring = lnp_home_held(), msg = ui.msg_t ? str_hash(2166136261u, ui.msg) : 0u, i, x, w;
    uint32_t sig = lnp_sig() ^ (uint32_t)song.playing * 0x9E3779B9u ^ (ring / 50u) * 40503u ^ msg ^ lnp_show * 7u ^
                   lnp_show_list * 11u ^ lnp_ask * 0x51ED27u ^ lnp_pick * 0x2545F491u ^
                   (uint32_t)lnp_scene * 0x9E37u ^ (uint32_t)(trk[0].p[P_MUTE] | trk[1].p[P_MUTE] << 1 | trk[2].p[P_MUTE] << 2) ^ (uint32_t)song.octave * 97u ^ (lnp_cue != LNP_NONE ? (ui.frame / 8u) & 1u : 0u) ^
                   (uint32_t)(song.g[G_FILT] + 64) * 65599u ^ (uint32_t)fx_space * 0x3B9ACA07u ^
                   (uint32_t)song.g[G_DUST] * 0x27D4EB2Du ^ (uint32_t)lnp_pon * 0x165667B1u ^
                   (uint32_t)lnp_qscn * 0x2F0B3u ^ lnp_qsong * 0x61C8u ^ (lnp_end_s != LNP_S_NONE) * 0x7A3Bu ^
                   (uint32_t)lnp_drop * 0x1B873u ^ (uint32_t)ci_on * 0x3C6EFu ^
                   (lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE ? (ui.frame / 8u) & 1u : 0u) * 0x5BD1u;
    int32_t at = lnp_set_index(lnp_cur), nx;
    if (!ui.force && sig == lnp_stage_sig)
        return;
    lnp_stage_sig = sig;
    if (lnp_show && lnp_show_list) {
        lnp_show_list_draw();
        return;
    }
    cv_begin(240, 120, C_BLACK);                         /* the top: the mode, where in the set, the name, the sounds */
    cv_text(4, 2, &FONT_S, lnp_mute ? "MUTE" : lnp_drop ? "DROP" : lnp_show ? "SHOW" : "REH",   /* (8: MUTE over the mode
                                                         * while on; v0.3: DROP) */
            lnp_show || lnp_mute || lnp_drop ? RGB(255, 60, 60) : C_AMB);
    str_cpy(b, "SONG ", sizeof b);
    if (at >= 0) {
        fmt_int(b + 5, at + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)lnp_set.n);
    } else {
        str_cpy(b + 5, "--", 3);
    }
    cv_text(48, 2, &FONT_S, b, C_GRAY);
    if (lnp_cur != LNP_NONE) {                           /* the scene: "PART 2/3", "VERSO 2/3" when named */
        if (!lnp_scn_name(lnp_scene, b))
            str_cpy(b, "PART", sizeof b);
        str_cpy(b + str_len(b), " ", 2);
        fmt_int(b + str_len(b), (int32_t)lnp_scene + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)lnp_scn_count());
        {                                                /* (a long name: left of PLAY / STOP, never under it) */
            int32_t xs = 228 - (int32_t)text_w(&FONT_S, song.playing ? "PLAY" : "STOP") - (int32_t)text_w(&FONT_S, b);
            cv_text(xs < 132 ? xs : 132, 2, &FONT_S, b, LNP_SCOL[lnp_scn_col(lnp_scene)]);
        }
    }
    {
        const char *pl = ci_on ? "COUNT" : song.playing ? "PLAY" : "STOP";   /* (v0.3: the count-in) */
        cv_text(236 - text_w(&FONT_S, pl), 2, &FONT_S, pl, song.playing || ci_on ? C_HI : C_DIM);
    }
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm);
    else
        str_cpy(nm, "NO SONG", sizeof nm);
    lnp_big(24, nm, lnp_cur != LNP_NONE ? C_HI : C_DIM, 3, 2);
    if (lnp_cur != LNP_NONE) {                           /* phase 6: the scene, a band in its colour */
        if (!lnp_scn_name(lnp_scene, nm)) {
            str_cpy(nm, "PART ", sizeof nm);
            fmt_int(nm + 5, (int32_t)lnp_scene + 1);
        }
        cv_rect(0, 68, 240, 18, LNP_SCOL[lnp_scn_col(lnp_scene)]);
        if (lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE) {   /* (v0.3) what waits for the bar: the band's right half,
                                                         * blinking, in its colour (END in red) */
            char wn[13];
            int e = lnp_end_s != LNP_S_NONE;
            nm[9] = 0;
            cv_text(60 - (int32_t)text_w(&FONT_S, nm) / 2, 71, &FONT_S, nm, C_BLACK);
            if (e)
                str_cpy(wn, "> END", sizeof wn);
            else if (str_cpy(wn, "> ", sizeof wn), !lnp_scn_name(lnp_qscn, wn + 2))
                str_cpy(wn + 2, "PART ", 6), fmt_int(wn + 7, (int32_t)lnp_qscn + 1);
            if ((ui.frame / 8u) & 1u) {
                cv_rect(120, 68, 120, 18, e ? RGB(255, 60, 60) : LNP_SCOL[lnp_scn_col(lnp_qscn)]);
                cv_text(180 - (int32_t)text_w(&FONT_S, wn) / 2, 71, &FONT_S, wn, C_BLACK);
            } else {
                cv_rect(120, 68, 120, 18, C_BLACK);
                cv_text(180 - (int32_t)text_w(&FONT_S, wn) / 2, 71, &FONT_S, wn, C_HI);
            }
        } else {
            cv_text(120 - (int32_t)text_w(&FONT_S, nm) / 2, 71, &FONT_S, nm, C_BLACK);
        }
    }
    for (i = 0, x = 0; i < NTRK; i++)                    /* (QA 8: four playing, 6 letters each, so the drums fit) */
        x += !trk[i].p[P_MUTE];
    w = x > 3u ? 6u : 8u;
    for (i = 0, x = 4; i < NTRK; i++) {                  /* the sounds playing, in their tracks' colours (silent: */
        if (trk[i].p[P_MUTE])                            /* left out) */
            continue;
        trk_short_name(i, nm);
        nm[w] = 0;
        if (x + text_w(&FONT_S, nm) > 236u)
            break;
        {
            uint32_t x1 = (uint32_t)cv_text((int32_t)x, 90, &FONT_S, nm, TE_COL[i & 3u]);
            if (i == song.sel)                           /* (the track the keys play: underlined) */
                cv_rect((int32_t)x, 107, (int32_t)(x1 - x), 2, TE_COL[i & 3u]);
            x = x1 + 10u;
        }
    }
    {   /* the STAGE knobs, under each one, in its colour: FILTER from the middle, SPACE, DUST, PUNCH (full while held) */
        int32_t v[4], c;
        v[0] = song.g[G_FILT] * 26 / 64, v[1] = fx_space * 52 / 127, v[2] = song.g[G_DUST] * 52 / 127, v[3] = lnp_pon ? 52 : 0;
        for (c = 0; c < 4; c++) {
            int32_t xc = c * 60 + 4;
            cv_rect(xc, 114, 52, 1, C_LINE);
            if (c == 0) {
                cv_rect(xc + 26 + (v[0] < 0 ? v[0] : 0), 112, v[0] < 0 ? -v[0] : v[0], 4, TE_COL[0]);
                cv_rect(xc + 26, 111, 1, 6, C_DIM);
            } else {
                cv_rect(xc, 112, v[c], 4, TE_COL[c]);
            }
        }
    }
    cv_blit(0, 0);
    cv_begin(240, 120, C_BLACK);                         /* the bottom: BPM, key and time, the next song */
    if (lnp_pick) {                                      /* STAGE (SEQ in Show): a key picks */
        lnp_big(4, "PICK", C_HI, 1, 1);
        cv_text(8, 46, &FONT_S, "WHITE KEYS 1-8   PART", C_AMB);
        cv_text(8, 64, &FONT_S, "WHITE KEYS 9-15  SOUND", C_AMB);
        cv_text(8, 82, &FONT_S, "SEQ  CLOSE", C_GRAY);
        cv_blit(0, 120);
        return;
    }
    if (lnp_ask) {                                       /* RF-11: the question instead */
        lnp_big(4, "NOT SAVED", RGB(255, 60, 60), 1, 1);
        cv_text(8, 46, &FONT_S, "GLO   SAVE + SHOW", C_AMB);
        cv_text(8, 64, &FONT_S, "EDIT  DISCARD + SHOW", C_AMB);
        cv_text(8, 82, &FONT_S, "HOME  CANCEL", C_GRAY);
        if (ui.msg_t) {
            cv_rect(0, 100, 240, 20, C_WHITE);
            cv_text(120 - (int32_t)text_w(&FONT_S, ui.msg) / 2, 102, &FONT_S, ui.msg, C_BLACK);
        }
        cv_blit(0, 120);
        return;
    }
    fmt_int(b, song.g[G_BPM]);
    lnp_big(0, b, C_HI, 2, 1);
    cv_text(196, 44, &FONT_S, "BPM", C_GRAY);
    str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
    str_cpy(b + str_len(b), "  ", 3);
    str_cpy(b + str_len(b), LNP_SIG[lnp_sig_now % LNP_NSIG], 5);
    cv_text(120 - (int32_t)text_w(&FONT_L, b) / 2, 62, &FONT_L, b, C_AMB);
    if (song.octave) {                                   /* the keys' octave, when moved */
        str_cpy(b, song.octave > 0 ? "OCT +" : "OCT -", sizeof b);
        fmt_int(b + 5, song.octave > 0 ? song.octave : -song.octave);
        cv_text(4, 44, &FONT_S, b, C_AMB);
    }
    {
        const char *h = lnp_show ? LNP_HINT : lnp_cur == LNP_NONE ? "SAVE: NEW SONG" : "SAVE:SETLIST  HOME 3S:SHOW";
        cv_text(120 - (int32_t)text_w(&FONT_S, h) / 2, 87, &FONT_S, h, C_DIM);
    }   /* the stage's buttons */
    nx = lnp_cue != LNP_NONE ? (int32_t)lnp_cue : at >= 0 && at + 1 < (int32_t)lnp_set.n ? lnp_set.slot[at + 1] : -1;
    if (nx >= 0) {
        str_cpy(b, lnp_cue != LNP_NONE ? "NEXT: " : "THEN: ", sizeof b);
        lnp_name((uint32_t)nx, b + 6);
        cv_text(4, 102, &FONT_S, b, lnp_cue != LNP_NONE ? C_HI : C_DIM);
    } else if (lnp_set.n) {
        cv_text(4, 102, &FONT_S, "END OF SET", C_DIM);
    }
    if (ui.msg_t) {                                      /* a message (SHOW LOCK, NEXT ..) over the last line */
        cv_rect(0, 100, 240, 20, C_WHITE);
        cv_text(120 - (int32_t)text_w(&FONT_S, ui.msg) / 2, 102, &FONT_S, ui.msg, C_BLACK);
    }
    if (ring) {                                          /* HOME held: the 3 s to the other mode, a bar */
        cv_rect(0, 96, 240, 4, C_DIM);
        cv_rect(0, 96, (int32_t)(ring * 240u / 1000u), 4, lnp_show ? C_AMB : RGB(255, 60, 60));
    }
    cv_blit(0, 120);
}

/* a layer button tapped on the stage: EDIT / GLO walk the set (1: taken); SAVE goes into the song (0: lnp_save_tap);
 * FX, SEL and ARP (a sound's pages) wait under SAVE, as in Show */
UI_SMALL static int lnp_stage_tap(uint32_t layer)    /* (Jim, 2026-12-04: in rehearsal STAGE is the top screen only,
                                                       * the buttons open their pages, GLO the unit's; the stage
                                                       * controls are Show's, lnp_show_input) */
{
    (void)layer;
    return 0;
}

/* ------------------------------------------------------------ Show mode --- */
/* Show (UX v0.2 5, 7): the stage screen only, the stage controls only, one hand; nothing written to flash.
 *   EDIT / GLO     the previous / next song of the set (playing: it waits for STOP; the same button again: at once)
 *   REC            tap tempo (from the second tap)
 *   PLAY, OCT- / OCT+, MASTER, the keys   as always
 *   HOME           tapped: the setlist (to look at), again: the stage; held 3 s: back to rehearsal (REH)
 *   the rest       "SHOW LOCK" (ENV / LFO and SEQ: the scenes, phase 3)
 * HOME held 3 s in rehearsal enters it. The mode is kept in the setlist object: a unit switched off in Show starts
 * in Show, on the set's first song. */
#define LNP_HOLD_MS 3000u
static uint32_t lnp_home_t0;                             /* HOME down since (fm1_ms | 1), 0: up */
static uint8_t lnp_home_fired, lnp_last_dir;

UI_SMALL static void lnp_mode_save(void)                 /* the mode with the set (a transition: Show writes nothing) */
{
    lnp_set.rsv[0] = lnp_show;
    if (song.playing)
        lnp_mode_pend = 1;                               /* (robustness 2: no flash erase under the music) */
    else
        lnp_set_save();
}
UI_SMALL static void lnp_show_enter(void)
{
    ui.menu = 0;
    lnp_show = 1;
    lnp_ly_off = 0xFEu;                                  /* (no layer under the stage controls: seq.c) */
    ly_lock = LY_PLAY;
    lnp_stage = 1;
    lnp_show_list = 0;
    ui.layer = LY_PLAY;
    lnp_set_clean();
    lnp_mode_save();
    if (lnp_cur == LNP_NONE && lnp_set.n)
        lnp_go(lnp_set.slot[0]);
    ui.force = 1;
    ui_message("SHOW");
}
UI_SMALL static void lnp_show_exit(void)
{
    lnp_show = 0;
    lnp_pick = 0;
    lnp_kb_pick = 0;
    lnp_ly_off = LNP_LY_REH;
    lnp_show_list = 0;
    lnp_stage = 1;                                       /* (back on the same screen: STAGE, in rehearsal) */
    vis_on = 0;
    lnp_mode_save();
    ui.force = 1;
    ui_message("REHEARSAL");
}
/* every pass of ui_input: HOME held 3 s switches the mode (both ways). 1: it just did */
static int lnp_unsaved(void);
UI_SMALL static int lnp_home_poll(void)
{
    uint32_t down = (fm1_in.buttons >> panel.btn[B_HOME]) & 1u;
    if (!down) {
        lnp_home_t0 = 0;
        lnp_home_fired = 0;
        return 0;
    }
    if (!lnp_home_t0)
        lnp_home_t0 = fm1_ms | 1u;
    if (!lnp_home_fired && (int32_t)(fm1_ms - lnp_home_t0) >= (int32_t)LNP_HOLD_MS) {   /* (t0 may be fm1_ms + 1) */
        lnp_home_fired = 1;
        if (lnp_show)
            lnp_show_exit();
        else if (!lnp_ask && lnp_unsaved()) {
            lnp_ask = 1;                                 /* RF-11: save, discard or cancel first */
            lnp_stage = 1;
            ui.menu = 0;
            ui.msg_t = 0;
            ui.force = 1;
        } else if (!lnp_ask) {
            lnp_show_enter();
        }
        return 1;
    }
    return 0;
}
UI_SMALL static uint32_t lnp_home_held(void)            /* 0..1000 of the 3 s (the ring), 0: not held */
{
    int32_t d = (int32_t)(fm1_ms - lnp_home_t0);
    return lnp_home_t0 && !lnp_home_fired && d > 0 ? (uint32_t)d * 1000u / LNP_HOLD_MS : 0u;
}

/* RF-11: the loaded song's sound changed since it was saved (its record recaptured in the staging buffer and
 * compared). No song loaded: nothing to lose */
UI_SMALL static int lnp_unsaved(void)
{
    const lnp_song_t *o;
    lnp_song_t *s;
    if (lnp_cur == LNP_NONE || !(o = lnp_song(lnp_cur)))
        return 0;
    s = (lnp_song_t *)up_stage();
    memcpy(s, o, sizeof *s);
    lnp_capture(s, lnp_cur);
    return memcmp(s, o, sizeof *s) != 0;
}
/* RF-11 asked: GLO saves the song and goes on to Show, EDIT puts the saved song back and goes on, HOME cancels.
 * Every knob dropped; PLAY still plays */
UI_SMALL static void lnp_ask_input(uint32_t pressed, uint32_t home)
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
    if (pressed & (1u << panel.btn[B_PLAY]))
        transport_req = song.playing ? 2 : 1;
    if (pressed & (1u << panel.btn[B_GLO])) {
        if (song.playing) {                              /* (robustness 2: a save stopped only) */
            ui_message("STOP TO SAVE");
            return;
        }
        lnp_ask = 0;
        if (lnp_put(lnp_cur, 1) == 2) {
            ui_message("SAVE FAILED");
            ui.force = 1;
            return;
        }
        lnp_gen++;
        lnp_show_enter();
        ui_message("SAVED - SHOW");
    } else if (pressed & (1u << panel.btn[B_EDIT])) {
        lnp_ask = 0;
        lnp_load_now(lnp_cur);
        lnp_show_enter();
        ui_message("DISCARDED - SHOW");
    } else if (home == BT_TAP && !lnp_home_fired) {
        lnp_ask = 0;
        ui_message("CANCELLED");
        ui.force = 1;
    }
}

/* the STAGE's knobs, in rehearsal and Show (Jim, 2026-12-04): 1 FILTER (the DJ filter, G_FILT: left low-pass, right
 * high-pass), 2 SPACE (both THROWs held that far, fx_space), 3 DUST (G_DUST), 4 PUNCH (the punch-in effect the
 * pedal's PUNCH holds). A song loaded starts them clean (lnp_load_now); the value shows as a message */
UI_SMALL static void lnp_stage_knob(uint32_t k, int32_t st)
{
    char b[24];
    const char *u = "";
    int32_t d = accel(EN_K1 + k, st, 127);
    if (k == 0u) {
        song.g[G_FILT] = (int16_t)clamp(song.g[G_FILT] + d, -64, 63);
        str_cpy(b, "FILTER ", sizeof b);
        param_format(&GP[G_FILT], song.g[G_FILT], b + 7, &u);
    } else if (k == 1u) {
        fx_space = (uint8_t)clamp((int32_t)fx_space + d, 0, 127);
        str_cpy(b, "SPACE ", sizeof b);
        fmt_int(b + 6, (int32_t)fx_space * 100 / 127);
        u = "%";
    } else if (k == 2u) {
        song.g[G_DUST] = (int16_t)clamp(song.g[G_DUST] + d, 0, 127);
        str_cpy(b, "DUST ", sizeof b);
        fmt_int(b + 5, song.g[G_DUST] * 100 / 127);
        u = "%";
    } else {
        lnp_pfx = (uint8_t)(((int32_t)lnp_pfx + (st > 0 ? 1 : -1) + (int32_t)PUNCH_NFX) % (int32_t)PUNCH_NFX);
        lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & 0x83u) | (uint32_t)lnp_pfx << 2);
        if (!lnp_show)
            lnp_set_touch();                             /* (kept with the set; in Show, nothing written) */
        if (lnp_pon)
            punch.req = (int8_t)lnp_pfx;                 /* (held: the new one at once) */
        str_cpy(b, "PUNCH ", sizeof b);
        str_cpy(b + 6, PUNCH_NAME[lnp_pfx], sizeof b - 6);
    }
    str_cpy(b + str_len(b), u, 3);
    ui_message(b);
    ui.force = 1;
}

/* ui_input in Show: the buttons pressed (matrix bits), HOME's tap; the STAGE's knobs (the others read and dropped) */
UI_SMALL static void lnp_show_input(uint32_t pressed, uint32_t home)
{
    uint32_t id, k, locked = 0;
    for (k = 0; k < NE; k++) {
        int32_t st = panel_enc(k);
        if (st && k >= EN_K1 && k <= EN_K4 && !lnp_show_list)
            lnp_stage_knob(k - EN_K1, st);
        else if (st && k == EN_SELECT) {                 /* the tempo (Jim F3); not saved: Show writes nothing */
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, st, 200), GP[G_BPM].min, GP[G_BPM].max);
            lnp_gen++;
        } else if (st)
            locked = 1;
    }
    if (home == BT_TAP && !lnp_home_fired) {
        lnp_show_list ^= 1u;
        ui.force = 1;
    }
    for (id = 0; id < 14u; id++) {
        uint32_t b;
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            transport_req = song.playing ? 2 : 1;
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) == both)
                song.octave = 0;
            else
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
            break;
        }
        case B_EDIT:
        case B_GLO: {
            uint8_t dir = b == B_GLO ? 2u : 1u;
            if (lnp_cue != LNP_NONE && lnp_last_dir == dir)
                lnp_load_now(lnp_cue);                   /* the same button again: the song waiting, at once */
            else
                lnp_step(b == B_GLO ? 1 : -1);
            lnp_last_dir = dir;
            lnp_show_list = 0;
            break;
        }
        case B_REC:
            tap_tempo();
            lnp_rsq = 1;                                 /* (phase 8: a beat now) */
            break;
        case B_ENV:                                      /* the previous / next scene, at once */
        case B_LFO:
            lnp_pick = 0;
            lnp_scene_step(b == B_LFO ? 1 : -1);
            break;
        case B_SEQ:                                      /* the STAGE layer: open / closed */
            lnp_pick ^= 1u;
            ui.force = 1;
            break;
        case B_HOME:
            break;
        default:
            locked = 1;
            break;
        }
    }
    while (lk_r != lk_w) {                               /* the keys the STAGE layer took (seq.c lnp_kb_pick) */
        uint32_t e = lk_q[lk_r % LKQ];
        lk_r++;
        if ((e >> 8) != KB_GRID || !((e >> 7) & 1u) || !lnp_pick)
            continue;
        lnp_pick = 0;
        lnp_pick_key(e & 31u);
    }
    lnp_kb_pick = lnp_pick;
    if (lnp_cue == LNP_NONE)
        lnp_last_dir = 0;
    if (locked)
        ui_message("SHOW LOCK");
}

/* The buttons (UX "filosofía de botones", 2026-12-03): SAVE tapped on a SAVE page goes a level down (setlist -> song ->
 * scene -> sound -> the sound's pages), held 1 s saves the song; HOME goes a level up, from the top to STAGE; SEQ: the
 * drums' GROOVES and GRID, held: scenes and sounds on the keys; EDIT + OCT-: the sound as saved; REC: the tap only */
/* TRACKS, the instruments screen (ui_studio.c): track i's song sound ("--": the scene silences it), the drums' groove,
 * LINK; i = NTRK: the title, the scene. 0: no song (SLOOP's names) */
UI_SMALL static uint16_t lnp_trk_label(uint32_t i, char *b, char *e)
{
    uint32_t gq, n;
    if (i >= NTRK) {                                     /* the title: where (the song's MIX page) and of how many */
        str_cpy(b, "MIX ", 12);
        fmt_int(b + 4, (int32_t)lnp_mix_pos(&n));
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)n);
        return C_GRAY;
    }
    if (lnp_cur == LNP_NONE)
        return 0;
    if (i == TRK_DRUM) {
        if ((gq = lnp_scn_groove(&lnp_scn[lnp_scene])) != 0)
            lnp_groove_name(gq, e);
        else
            str_cpy(e, (lnp_scn[lnp_scene].drum & 1u) ? "keys" : "off", 16);
        te_lower(e, e, 16);
    } else {
        if (lnp_tsnd[i] < LNP_SND)
            lnp_snd_label(b, lnp_cur, lnp_tsnd[i]);
        else
            str_cpy(b, "--", 3);
        if ((lnp_link >> i) & 1u)
            str_cpy(e, "link", 16);
    }
    return 1;
}
/* TRACKS KNOB 1: the scene's sound on the selected track (as SCENES does), heard at once; the drums: the song's next */
UI_SMALL static void lnp_trk_snd(int32_t d)
{
    uint8_t k = lnp_scn_sel;
    if (!d || lnp_cur == LNP_NONE)
        return;
    if (is_drum(TSEL)) {
        lnp_snd_step(d > 0 ? 1 : -1);
        return;
    }
    lnp_scn_sel = lnp_scene;
    lnp_knob(GR_LSCN, song.sel + 1u, d > 0 ? 1 : -1);
    lnp_scn_sel = k;
}
UI_SMALL static void lnp_open_idx(uint32_t i)
{
    lnp_stage = 0;
    lnp_from_stg = 0;
    vis_on = 0;
    ui.page = (uint8_t)i;
    ui.fam_last[PAGES[i].fam] = (uint8_t)i;
    ui.home = 0;
    page_entered();
}
UI_SMALL static void lnp_open_graph(uint32_t g)
{
    uint32_t i;
    for (i = 0; i < NPAGES && PAGES[i].graph != g; i++)
        ;
    if (i < NPAGES)
        lnp_open_idx(i);
}
UI_SMALL static void lnp_level_down(uint32_t g)
{
    uint32_t k, t;
    if (g == GR_LSET || g == GR_LLIB) {                  /* the song on the row: loaded (playing: cued), its scenes */
        if (g == GR_LSET && lnp_pos > lnp_set.n) {      /* NEW SONG: the song loaded, copied to the first free slot */
            for (k = 0; k < LNP_SONGS && lnp_used(k); k++)
                ;
            if (song.playing) {
                ui_message("STOP TO SAVE");
            } else if (k >= LNP_SONGS || lnp_set.n >= LNP_SETMAX) {
                ui_message(k >= LNP_SONGS ? "NO FREE SLOT" : "SET FULL");
            } else if (lnp_put(k, 1) == 0) {
                uint32_t n;
                lnp_cur = (uint8_t)k;
                for (n = 0; n < LNP_SCN; n++)            /* (its parts as the song copied, but not their names: Jim O9) */
                    memset(lnp_scn[n].name, 0, sizeof lnp_scn[n].name);
                lnp_scene_apply(0, 1);                   /* (it opens on its first part, as a song loaded: Jim N4) */
                lnp_scn_sel = 0;
                lnp_set_add(k);
                lnp_set_save();
                lnp_pos = (uint8_t)(lnp_set.n - 1u);
                lnp_open_graph(GR_LNAME);
                ui_message("NEW SONG: NAME IT");
            } else {
                ui_message("SAVE FAILED");
            }
            return;
        }
        if (g == GR_LSET && lnp_pos >= lnp_set.n) {     /* the ADD row: SAVE adds the song KNOB 2 picked */
            if (lnp_addk >= LNP_SONGS || !lnp_used(lnp_addk)) {
                ui_message("PICK A SONG: KNOB 2");
            } else if (lnp_set.n >= LNP_SETMAX) {
                ui_message("SET FULL");
            } else {
                lnp_set.slot[lnp_set.n++] = lnp_addk;
                lnp_set_touch();
                ui_message("ADDED TO THE SET");
            }
            return;
        }
        if (g == GR_LSET)
            k = lnp_pos < lnp_set.n ? lnp_set.slot[lnp_pos] : LNP_NONE;
        else
            k = lnp_used(lnp_slot) ? lnp_slot : LNP_NONE;
        if (k == LNP_NONE) {
            ui_message("NO SONG HERE");
            return;
        }
        if (k != lnp_cur && song.playing) {
            lnp_go(k);
            return;
        }
        if (k != lnp_cur)
            lnp_load_now(k);
        lnp_open_graph(GR_LSONG);
    } else if (g == GR_LSONG || g == GR_LNAME) {
        lnp_scn_sel = lnp_scene;
        lnp_open_graph(GR_LSCN);
    } else if (g >= GR_LSCN && g <= GR_LSCNN && lnp_cur != LNP_NONE && lnp_scn_sel >= lnp_scn_count()) {
        k = lnp_scn_sel;                                 /* "+ NEW (SAVE)": a part, from the one before, picked */
        if (k >= LNP_SCN)
            return;
        lnp_scn[k] = lnp_scn[k - 1u];
        memset(lnp_scn[k].name, 0, sizeof lnp_scn[k].name);   /* (its own name, later; its colour by its number) */
        lnp_scn[k].col = 0;
        lnp_scn[k].used = LNP_SCN_USED;
        lnp_scene_apply(k, 0);
        lnp_set_touch();
        ui_message("PART ADDED");
    } else if (g >= GR_LSCN && g <= GR_LSCNN) {          /* SOUNDS, on what the selected track plays in that scene */
        if (lnp_cur != LNP_NONE && lnp_scn_sel < lnp_scn_count()) {
            t = is_drum(TSEL) ? lnp_drum_snd : lnp_scn[lnp_scn_sel].snd[song.sel % 3u];
            if (t < LNP_SND)
                lnp_snd_sel = (uint8_t)t;
        }
        lnp_open_graph(GR_LSND);
    } else if (g == GR_LSND) {                           /* the sound on the cursor: the track that holds it, its EDIT pages */
        const lnp_song_t *s = lnp_song(lnp_cur);
        uint32_t n = lnp_snd_sel, kd;
        char nm[16];
        if (lnp_cur == LNP_NONE || n >= LNP_SND)
            return;
        kd = s->snd[n].kind;
        for (t = 0; t < NPART && lnp_tsnd[t] != n; t++)
            ;
        if (t >= NPART)
            t = lnp_drum_snd == n ? TRK_DRUM : NTRK;
        if (t >= NTRK) {                                 /* on no track: onto the selected one, if it can take it */
            if (kd == LNP_SND_EMPTY) {
                ui_message("EMPTY SOUND");
                return;
            }
            if ((kd == LNP_SND_DRUM) != (is_drum(TSEL) != 0)) {
                ui_message(kd == LNP_SND_DRUM ? "DRUM SOUND: SELECT DR" : "SELECT T1, T2 OR T3");
                return;
            }
            t = song.sel;
            lnp_sound_to(TSEL, s, &s->snd[n], 1);
            if (kd == LNP_SND_DRUM) {
                lnp_drum_snd = (uint8_t)n;
            } else {
                lnp_tsnd[t] = (uint8_t)n;
                TSEL->p[P_MUTE] = 0;
                lnp_hush &= (uint8_t)~(1u << t);
            }
            lnp_snd_label(nm, lnp_cur, n);
            str_cpy(nm + str_len(nm), kd == LNP_SND_DRUM ? " ON DR" : " ON T1", 8);
            if (kd != LNP_SND_DRUM)
                nm[str_len(nm) - 1u] = (char)('1' + t);
            ui_message(nm);
        }
        track_select(t);
        if (is_drum(TSEL))
            studio_open(SC_DRUM);
        else
            open_family(FAM_EDIT);
    } else if (g == GR_LGRV) {                           /* GROOVES: the drum track's GRID (as SEQ) */
        lnp_seq_tap();
    } else {                                             /* PRESETS, USER, TOOLS: the song */
        lnp_open_graph(GR_LSONG);
    }
}
/* SAVE tapped: into what is on the screen (a level down). STAGE: the SETLIST, on the song loaded; TRACKS (MIX, the song's level):
 * PARTS; a song page: a level down; a sound's page (no level below): how to save */
UI_SMALL static int lnp_save_tap(void)
{
    if (lnp_stage && lnp_cur == LNP_NONE) {            /* no song (an empty unit): a new one, NAME (Jim O8) */
        lnp_pos = (uint8_t)(lnp_set.n + 1u);
        lnp_level_down(GR_LSET);
    } else if (lnp_stage) {
        uint32_t i;
        for (i = 0; i < lnp_set.n && lnp_set.slot[i] != lnp_cur; i++)
            ;
        if (i < lnp_set.n)
            lnp_pos = (uint8_t)i;                         /* (the cursor on the song loaded: SAVE again, into it) */
        lnp_open_graph(GR_LSET);
    } else if (ui.home || cur_page()->scope == SC_TRK) {
        lnp_level_down(GR_LSONG);
    } else if (lnp_act_do()) {                          /* a page with actions: KNOB 4's (ENTER: a level down) */
    } else if (cur_page()->fam == FAM_SAVE) {
        lnp_level_down(cur_page()->graph);
    } else if (cur_page()->graph == GR_LSETUP) {        /* GLO > SETUP: the menu (HOME closes it, back here) */
        layer_unlock();
        ui.menu = 1;
        ui.menu_sel = 0;
        ui.confirm = 0;
        song.seq_mode = 0;
    } else {
        ui_message("HOLD SAVE: SAVE SONG");
    }
    return 1;
}
/* HOME tapped: a level up the tree, always to the same place whatever the way in (Jim, 2026-12-04):
 *   STAGE > SETLIST (SONGS, PRESETS, USER, TOOLS) > SONG (NAME, MIX: TRACKS) > PARTS (2, 3, LINK, NAME)
 *   > SOUNDS (and GROOVES, the drums' parts) > the sound's pages (EDIT, ENV, LFO, FX, SEL, ARP, the drums' KIT / SOUND); the GRID > GROOVES;
 *   GLO (the unit's settings) > STAGE. STAGE is the top */
UI_SMALL static void lnp_home_tap(void)
{
    uint32_t lv = ui.home || lnp_stage ? 0u : lnp_level(cur_page()), n, fs = lnp_from_stg;
    ui.force = 1;
    vis_on = 0;
    lnp_from_stg = 0;
    if (lnp_stage) {
        ui_message("HOLD 3 S: SHOW");
    } else if (fs && !lv && !ui.home && cur_fam() != FAM_GLO && !(on_drum_page() && !drum_page)) {
        if (on_drum_page())                             /* (not under STAGE: the drum screen reads the buttons) */
            lnp_open_graph(GR_LSND);
        lnp_stage = 1;                                  /* (a sound's page opened from STAGE: back there at once; Jim O4,
                                                         * the one exception to the fixed tree) */
    } else if (lv == 3u || lv == 5u) {                 /* the part's level: its song; GROOVES: the parts */
        lnp_open_graph(lv == 5u ? GR_LSCN : GR_LSONG);
    } else if (lv == 1u || cur_fam() == FAM_GLO) {      /* the setlist's level, GLO: the top */
        lnp_stage = 1;
    } else if (lv == 2u || ui.home || cur_page()->scope == SC_TRK) {   /* the song's level (MIX: TRACKS too) */
        lnp_open_graph(GR_LSET);
    } else if (lv == 4u) {
        lnp_scn_sel = lnp_scene;
        lnp_open_graph(GR_LSCN);
    } else if (on_drum_page() && !drum_page) {          /* the GRID: GROOVES */
        lnp_open_graph(GR_LGRV);
    } else if (lnp_cur == LNP_NONE) {                   /* a sound's page, no song loaded: the SETLIST */
        lnp_open_graph(GR_LSET);
    } else {                                            /* a sound's page: SOUNDS, on the selected track's sound */
        n = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[song.sel % 3u];
        if (n < LNP_SND)
            lnp_snd_sel = (uint8_t)n;
        lnp_open_graph(GR_LSND);
    }
}
/* SEQ tapped: GROOVES, and from there the drum track's GRID (and back) */
UI_SMALL static void lnp_seq_tap(void)
{
    if (!ui.home && !lnp_stage && cur_page()->graph == GR_LGRV) {
        if (!is_drum(TSEL))
            lnp_grid_sel = (uint8_t)(song.sel + 1u);    /* (the track given back on leaving the GRID, Jim N3) */
        track_select(TRK_DRUM);
        studio_open(SC_DRUM);
        drum_page = 0;                                  /* (after studio_open, which opens the drums on KIT) */
    } else {
        lnp_open_graph(GR_LGRV);
    }
}
/* a STAGE-layer key (seq.c lnp_kb_pick): 1..8 a scene, 9..16 a sound into the selected track */
UI_SMALL static void lnp_pick_key(uint32_t k)
{
    int32_t w = punch_key(k);
    if (w < 0 || w > 15)
        return;
    ui.force = 1;
    if (w < 8) {
        if ((uint32_t)w < lnp_scn_count())
            lnp_scene_go((uint32_t)w);
        else
            ui_message("NO SUCH PART");
    } else if (!lnp_snd_pick((uint32_t)w - 8u)) {
        ui_message("NO SUCH SOUND");
    }
}
UI_SMALL static void lnp_mute_tgl(void)                 /* MUTE: the master at 0, every note let go; again: back */
{
    lnp_mute ^= 1u;
    if (lnp_mute) {
        lnp_latch_off();
        panic_req = (uint8_t)((1u << NTRK) - 1u);
    }
    ui_message(lnp_mute ? "MUTED" : "SOUND ON");
}
/* the holds of the buttons whose SLOOP layer is off (ui_input.c layers_input, each frame): d down, dt ms since */
UI_SMALL static void lnp_hold(uint32_t l, uint32_t d, uint32_t dt, uint8_t *used, uint32_t *pressed)
{
    if (l == LY_SONG && d && dt >= 1000u && !*used) {     /* SAVE held 1 s: the loaded song saved, its scenes too */
        *used = 1;
        if (lnp_cur == LNP_NONE)
            ui_message("NO SONG: SONGS > SAVE");
        else if (song.playing)
            ui_message("STOP TO SAVE");                  /* (robustness 2: a flash erase silences ~50 ms) */
        else if (lnp_put(lnp_cur, 1) == 0) {
            lnp_set_save();
            ui_message("SONG SAVED");
        } else {
            ui_message("SAVE FAILED");
        }
    } else if (l == LY_STEP) {                           /* SEQ held: the keys pick scenes and sounds */
        lnp_kb_pick = (uint8_t)d;
        while (d && lk_r != lk_w) {
            uint32_t e = lk_q[lk_r % LKQ];
            lk_r++;
            *used = 1;
            if ((e >> 8) == KB_GRID && ((e >> 7) & 1u))
                lnp_pick_key(e & 31u);
        }
    } else if (l == LY_ERASE && d && (*pressed & (1u << panel.btn[B_OCTDN]))) {   /* EDIT + OCT-: as saved */
        uint32_t n = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[song.sel % 3u];
        *pressed &= ~(1u << panel.btn[B_OCTDN]);
        *used = 1;
        if (lnp_cur != LNP_NONE && n < LNP_SND && lnp_song(lnp_cur)->snd[n].kind != LNP_SND_EMPTY) {
            lnp_sound_to(TSEL, lnp_song(lnp_cur), &lnp_song(lnp_cur)->snd[n], 0);
            ui_message("SOUND AS SAVED");
        } else {
            ui_message("NOT SAVED YET");
        }
    }
}

/* ui_leds in Show: only the stage buttons lit (the rest dark), PLAY as it was */
UI_SMALL static void lnp_show_leds(uint8_t *nl, uint8_t *dl)
{
    static const uint8_t ON[] = {B_EDIT, B_GLO, B_REC, B_HOME, B_OCTDN, B_OCTUP, B_ENV, B_LFO, B_SEQ};
    uint32_t b, i;
    for (b = 0; b < NB; b++) {
        uint8_t q = led_pos[panel.btn[b]];
        if (q == 0xFF || b == B_PLAY)
            continue;
        nl[q >> 3] &= (uint8_t)~(1u << (q & 7u));
        dl[q >> 3] &= (uint8_t)~(1u << (q & 7u));
    }
    for (i = 0; i < sizeof ON; i++)
        led_put(dl, panel.btn[ON[i]], 1);                /* (the glow: these work) */
    if (lnp_cue != LNP_NONE)
        led_put(nl, panel.btn[B_GLO], (ui.frame / 8u) & 1u);   /* a song waits: GLO blinks */
}

/* the set as a list (HOME tapped in Show), the song playing and the one waiting marked */
UI_SMALL static void lnp_show_list_draw(void)
{
    int32_t at = lnp_set_index(lnp_cur), first, row, half;
    char tag[16], nm[13];
    first = clamp(at - 2, 0, lnp_set.n > 10u ? (int32_t)lnp_set.n - 10 : 0);
    for (half = 0; half < 2; half++) {                    /* (two 120-row canvases; the last one ends with the footer) */
        cv_begin(240, 120, C_BLACK);
        if (!half) {
            cv_text(4, 2, &FONT_S, "SHOW", RGB(255, 60, 60));
            cv_text(48, 2, &FONT_S, "SETLIST", C_GRAY);
        }
        for (row = 0; row < 10 && first + row < (int32_t)lnp_set.n; row++) {   /* (10 rows: the footer below) */
            uint32_t i = (uint32_t)(first + row);
            int32_t y = 22 + row * 17 - half * 120;
            uint8_t sl = lnp_set.slot[i];
            if (y < -16 || y >= 120)
                continue;
            tag[0] = (char)('0' + (i + 1u) / 10u);
            tag[1] = (char)('0' + (i + 1u) % 10u);
            tag[2] = 0;
            lnp_name(sl, nm);
            cv_text(10, y, &FONT_S, tag, C_GRAY);
            cv_text(40, y, &FONT_S, nm, sl == lnp_cur ? C_WHITE : sl == lnp_cue ? C_AMB : C_HI);
            if (sl == lnp_cur)
                cv_text(214, y, &FONT_S, "<", C_WHITE);
            if (sl == lnp_cue)
                cv_text(200, y, &FONT_S, "NXT", C_AMB);
        }
        if (half) {                                     /* the footer, as every page's (Jim F2): the setlist, k/n */
            str_cpy(tag, "SETLIST ", sizeof tag);
            fmt_int(tag + str_len(tag), at >= 0 ? at + 1 : 0);
            str_cpy(tag + str_len(tag), "/", 2);
            fmt_int(tag + str_len(tag), (int32_t)lnp_set.n);
            cv_rect(0, Y_FOOT - 120 - 2, 240, 1, C_LINE);
            cv_text(4, Y_FOOT - 120 + 10, &FONT_S, "SHOW", RGB(255, 60, 60));
            cv_text(236 - (int32_t)text_w(&FONT_S, tag), Y_FOOT - 120 + 10, &FONT_S, tag, C_GRAY);
        }
        cv_blit(0, half * 120);
    }
}
