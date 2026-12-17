/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 (2026-12-17): DATOS. "Cada canción tiene que poder tener su batería" (Jim), what a song keeps of each of its 16
 * places, and the song record v5 of the 2.0 contract (contrato-2.0-sonidos.txt v2, sections 6 and 6b), on the real
 * firmware (tests/editor_host.c: flash in RAM `nor`, the real storage.c / lnp_song.c / lnp_bk.c). FM-1, or the SMK-37
 * with -DBOARD_SMK37=1. Nothing in firmware/src is changed. The same file compiles on 1.4.4 (format v4, git archive
 * v1.4.4) and on 2.0 (LNP_VER5): the 1.4.4 build makes the v4 flash and backup the 2.0 build reads.
 *
 *   datos_test today DIR            1.4.4: 6 songs (v4), each its own drums, places 1-7 mix, PAT arps, bank patterns,
 *                                   PART 1 links. 2.0: the same 6 songs made as v5 (16 places, the drums apart).
 *                                   Both: every switch i -> j in STAGE (stopped, playing: CUE), SHOW, SHOW by PC gives
 *                                   j's drums exactly, whatever i; SAVE paths. Writes DIR/<board>.img .bk .fp .nfp .raw
 *   datos_test boot IMG FP NFP      a unit powered on with that flash: its fingerprints (+ FP.raw)
 *   datos_test take BK FP NFP       a fresh unit, the backup restored as the web editor does (BK_PUT)
 *   datos_test retake BK BK_OUT FP NFP   the same, then that unit's own backup
 *   datos_test cap                  the capacity table
 *   2.0 only:
 *   datos_test v4boot IMG4 DIR      1.4.4's flash powered on with 2.0: nothing written, each v4 song played as 1.4.x
 *                                   plays it, then saved as v5 (expected record computed here from the contract)
 *   datos_test v4take BK4 DIR       the same from 1.4.4's backup (BK_PUT of a v4 bank: kept v4)
 *   datos_test checks               lnp_bk_bank_ok's v5 rules (BK_PUT of malformed records) and a malformed record
 *                                   read from flash ("played as far as it is sane")
 *   1.4.4 only:
 *   datos_test down IMG DIR         2.0's flash (v4 + v5 records) powered on with 1.4.4: the v5 songs empty there,
 *                                   their bytes untouched, also after 1.4.4 saves a song of the same bank
 * Lines: "OK <ID>", "FALLA <ID> ...", "INFO ...". run_datos.sh compares the FALLA ids with datos_known.txt. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#ifndef LNP_VIEW
#define LNP_VIEW 1
#endif
#include "../../editor_host.c"

#ifdef LNP_VER5
#define V20 1
#else
#define V20 0
#endif
#define BRD (BOARD_SMK37 ? "smk" : "fm1")
#define VER (V20 ? "2.0" : "1.4.4")

/* ------------------------------------------------------------------ results */
static int nfail, nok;
static void ok(const char *id) { printf("OK %s\n", id); nok++; }
static void fail(const char *id, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void fail(const char *id, const char *fmt, ...)
{
    va_list a;
    printf("FALLA %s [%s %s] ", id, BRD, VER);
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    printf("\n");
    nfail++;
}
#define CHECK(c, id, ...) do { if (c) ok(id); else fail(id, __VA_ARGS__); } while (0)

/* ------------------------------------------------------------------ input, frames */
static uint32_t phys;
static void frame1(void)
{
    uint32_t old = fm1_in.buttons, now = phys;
    fm1_in.buttons = now;
#if BOARD_SMK37
    fm1_in.pressed |= now & ~old;
    fm1_in.released |= old & ~now;
#else
    edges_btn |= now & ~old;
#endif
    ui_frame();
    lnp_poll();
}
static void frames(uint32_t n) { while (n--) frame1(); }
static void wait_ms(uint32_t ms) { uint32_t t0 = fm1_ms; while (fm1_ms - t0 < ms) frame1(); }
static uint32_t BIT(uint32_t b) { return 1u << panel.btn[b]; }
static void tap(uint32_t b) { phys |= BIT(b); frames(3); phys &= ~BIT(b); frames(3); }
static void usbmidi(uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w % MQ] = (st >> 4) | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24;
    mi_w++;
}
static void pc(uint32_t n) { usbmidi(0xC0u, n, 0); frames(6); }

/* ------------------------------------------------------------------ the songs */
typedef struct {
    uint8_t slot;
    const char *name;
    int16_t bpm;
    int8_t dplace;                                       /* v4: the drum place 0..6, -1 none (v5: that place empty) */
    uint8_t kit, groove, on;                             /* groove 1..LNP_NGROOVE, 0 none; on: PART 1's drums on */
    int16_t dlv, dpan, drev, ddly;
    int8_t lv[7], pan[7], mute[7];                       /* places 1..7 (not the drum place) */
    uint8_t nref;                                        /* places 8..: factory sounds */
} qa_song_t;
/* slots in both banks (14 a bank): 2, 9, 12 bank 1; 15, 20, 26 bank 2 */
static const qa_song_t QS[] = {
    {2, "DR KIT A P4", 92, 3, 3, 1, 1, 90, -20, 30, 10, {100, 80, 70, 0, 60, 50, 40}, {-30, 0, 20, 0, 10, -10, 5}, {0, 0, 1, 0, 0, 1, 0}, 3},
    {9, "DR KIT B P7", 120, 6, 5, 4, 1, 60, 30, 5, 40, {50, 110, 90, 30, 20, 127, 0}, {10, -40, 0, 63, -64, 0, 0}, {1, 0, 0, 0, 1, 0, 0}, 9},
    {15, "DR OFF P4", 100, 3, 9, 2, 0, 110, 0, 64, 0, {70, 70, 70, 0, 70, 70, 70}, {0, 0, 0, 0, 0, 0, 0}, {0, 1, 0, 0, 0, 0, 1}, 0},
    {20, "SIN BATERIA", 84, -1, 0, 0, 1, 0, 0, 0, 0, {64, 65, 66, 67, 68, 69, 70}, {1, 2, 3, 4, 5, 6, 7}, {0, 0, 0, 1, 0, 0, 0}, 2},
    {26, "DR KIT C P2", 140, 1, 12, 9, 1, 127, -64, 0, 90, {30, 0, 40, 50, 60, 70, 80}, {-5, 0, 5, 15, 25, 35, 45}, {0, 0, 0, 0, 0, 0, 1}, 5},
    {12, "DR NO GROOVE", 110, 4, 20, 0, 1, 77, 12, 20, 20, {90, 91, 92, 93, 0, 95, 96}, {-1, -2, -3, -4, 0, -6, -7}, {0, 0, 0, 0, 0, 0, 0}, 1},
};
#define QS_NOGRV 5u
#define QS_NODR 3u
#define NQS (sizeof QS / sizeof QS[0])
static const uint8_t ENG[] = {0, 2, 3, 4, 5};            /* (engines every board has; not 1, RETIRED in 2.0) */
/* the v4 extras the 1.4.4 build makes (read by 2.0): PART 1 links, the chosen sound on the drum place */
#define QS_LINK2 1u                                      /* PART 1: T1 place 1, T2 place 3, linked -> LAYER 1 <-> 3 */
#define QS_LINK3 2u                                      /* PART 1: T1..T3 places 1, 2, 3 linked -> LAYER 1 <-> 2 only */
#define QS_SNDDRUM 4u                                    /* PART 1: T1 on the drum place (2) -> loads on its first sound */

static void set_sound(uint32_t t, uint32_t eng, uint32_t preset)
{
    set_engine_of(&trk[t], eng);
    apply_preset_to(&trk[t], preset);
    trk[t].engine = trk[t].eng_req;
}
static void part_snd(lnp_snd_t *d, uint32_t n, uint32_t q)
{
    memset(d, 0, sizeof *d);
    d->kind = LNP_SND_PART;
    d->engine = ENG[(n + q) % sizeof ENG];
    d->preset = (uint8_t)((n + 2u * q) % 3u);
    lnp_sp_set(d, P_LEVEL, LNP_LV_DEF);
}
/* the pattern bank: all 24 patterns there (a song's place points at one; a pattern not there is dropped by a SAVE) */
static void pats_make(void)
{
    static lnp_pbank_t pb;
    uint32_t i;
    if (lnp_pbank_xip)
        memcpy(&pb, lnp_pbank_xip, sizeof pb);
    else
        memset(&pb, 0, sizeof pb);
    for (i = 0; i < LNP_NPAT; i++) {
        pb.p[i].used = LNP_PAT_USED, pb.p[i].len = 4;
        pb.p[i].ev[0] = (uint8_t)i, pb.p[i].ev[1] = 4, pb.p[i].ev[2] = 7, pb.p[i].ev[3] = 12;
    }
    if (st_save(OBJ_PATS, &pb, sizeof pb))
        fail("MAKE", "pattern bank not stored");
    lnp_pbank_find();
}
static void qa_arp_pat(lnp_snd_t *d, uint32_t qi)            /* MODE PAT and 7 values of its own */
{
    uint32_t j;
    lnp_sp_set(d, P_AMODE, LNP_AM_PAT);
    for (j = 1; j < LNP_NARP; j++)
        lnp_sp_set(d, P_AMODE + j, (int32_t)((j + qi) % 3u));
}

#if !V20
/* ---- 1.4.4: one song, as a player makes it: the tracks captured (SAVE), then its places as the web editor writes
 * them, then its PART 1 (the drums on / off, the groove, links) with the set */
static void make_song(const qa_song_t *q, uint32_t qi)
{
    lnp_song_t *s;
    uint32_t n, k = q->slot;
    set_sound(0, ENG[qi % 5u], 0);
    set_sound(1, ENG[(qi + 1u) % 5u], 1);
    set_sound(2, ENG[(qi + 2u) % 5u], 2);
    TDRUM->p[P_E0] = q->kit ? q->kit : DRUM_DEFAULT_KIT;
    song.g[G_DRLVL] = q->dlv, TDRUM->p[P_LEVEL] = q->dlv;
    song.g[G_DRREV] = q->drev, TDRUM->p[P_REV] = q->drev;
    song.g[G_DRDLY] = q->ddly, TDRUM->p[P_DLY] = q->ddly;
    TDRUM->p[P_PAN] = q->dpan;
    song.g[G_BPM] = q->bpm;
    lnp_cur = LNP_NONE;
    lnp_tsnd[0] = 0, lnp_tsnd[1] = 1, lnp_tsnd[2] = 2, lnp_drum_snd = 3;
    if (lnp_put(k, 1))
        fail("MAKE", "song %u not stored", k + 1);
    s = lnp_wget(k);
    memset(s->name, 0, sizeof s->name);
    memcpy(s->name, q->name, strlen(q->name));
    {
        lnp_snd_t dr = s->snd[3];                        /* (the drums as captured: kit, level, pan, sends) */
        for (n = 0; n < LNP_SND; n++) {
            if ((int)n == q->dplace) {
                s->snd[n] = dr;
                continue;
            }
            if (n >= 3u)
                part_snd(&s->snd[n], n, qi);
            lnp_sp_set(&s->snd[n], P_LEVEL, q->lv[n]);
            lnp_sp_set(&s->snd[n], P_PAN, q->pan[n]);
            lnp_sp_set(&s->snd[n], P_MUTE, q->mute[n]);
            s->pref[n] = (uint8_t)(n == 0u ? qi + 1u : n == 2u ? 24u - qi : n == 5u ? 7u : 0u);
            if (n == 1u || n == 4u)
                qa_arp_pat(&s->snd[n], qi);
        }
    }
    for (n = 0; n < LNP_NREF; n++) {
        memset(&s->ref[n], 0, sizeof s->ref[n]);
        if (n < q->nref)
            s->ref[n].kind = LNP_REF_FAC, s->ref[n].a = ENG[(n + qi) % 5u], s->ref[n].b = (uint8_t)(n % 3u);
    }
    if (lnp_wput(k, q->dplace >= 0 ? (uint32_t)q->dplace : 0u))
        fail("MAKE", "song %u places not stored", k + 1);
    lnp_load_now(k);
    lnp_scn[0].drum = (uint8_t)((q->on ? 1u : 0u) | (uint32_t)(q->on ? q->groove : 0u) << 1);
    if (qi == QS_LINK2)
        lnp_scn[0].snd[0] = 0, lnp_scn[0].snd[1] = 2, lnp_scn[0].snd[2] = LNP_NONE, lnp_scn[0].dry |= 0x18u;
    if (qi == QS_LINK3)
        lnp_scn[0].snd[0] = 0, lnp_scn[0].snd[1] = 1, lnp_scn[0].snd[2] = 2, lnp_scn[0].dry |= 0x38u;
    if (qi == QS_SNDDRUM)
        lnp_scn[0].snd[0] = (uint8_t)q->dplace;
    lnp_set_touch();
    lnp_set_save();
    lnp_scene_apply(0, 1);
}
#else
/* ---- 2.0: the song made as v5 (the working record, as the editor writes it), then SAVE on the unit (capture) */
static int v5_has(const qa_song_t *q, uint32_t n) { return n < LNP_SND ? (int)n != q->dplace : n - LNP_SND < q->nref; }
static int32_t v5_lv(const qa_song_t *q, uint32_t qi, uint32_t n)
{
    return n == 15u ? LNP_LV5_OWN : n < LNP_SND ? q->lv[n] : (int32_t)((20u + 7u * n + 3u * qi) & 127u);
}
static int32_t v5_pan(const qa_song_t *q, uint32_t qi, uint32_t n)
{
    return n == 15u ? LNP_PAN_OWN : n < LNP_SND ? q->pan[n] : (int32_t)((n * 9u + qi * 5u) % 128u) - 64;
}
static int v5_mute(const qa_song_t *q, uint32_t qi, uint32_t n) { return n < LNP_SND ? q->mute[n] : (n + qi) % 5u == 0u; }
static uint32_t v5_pat(uint32_t qi, uint32_t n) { return (n * 5u + qi) % 25u; }
static uint32_t v5_layer(uint32_t qi, uint32_t n)         /* the partner place + 1, 0 none */
{
    if (qi == 0u)
        return n == 0u ? 10u : n == 9u ? 1u : 0u;
    if (qi == 1u)
        return n == 2u ? 13u : n == 12u ? 3u : 0u;
    return 0;
}
static int v5_arp(const qa_song_t *q, uint32_t n) { return (n == 1u || n == 10u) && v5_has(q, n); }
static void dr_defaults(lnp_snd_t *d)
{
    uint32_t j;
    memset(d, 0, sizeof *d);
    d->kind = LNP_SND_DRUM;
    for (j = 0; j < P_E0; j++)
        lnp_sp_set(d, j, TP[j].def);
}
static void make_song(const qa_song_t *q, uint32_t qi)
{
    lnp_song_t *s;
    uint32_t n, k = q->slot;
    s = lnp_wget(k);
    memset(s, 0, sizeof *s);
    s->used = LNP_USED, s->ver = LNP_VER5, s->np = P_COUNT;
    s->bpm = q->bpm, s->swing = 0;
    memcpy(s->name, q->name, strlen(q->name));
    for (n = 0; n < LNP_SNDS; n++) {
        lnp_snd_t *d = &s->snd[n];
        if (!v5_has(q, n))
            continue;
        part_snd(d, n, qi);
        lnp_sp_set(d, P_LEVEL, v5_lv(q, qi, n));
        lnp_sp_set(d, P_PAN, v5_pan(q, qi, n));
        lnp_sp_set(d, P_MUTE, v5_mute(q, qi, n));
        s->pref[n] = (uint8_t)v5_pat(qi, n);
        s->layer[n] = (uint8_t)v5_layer(qi, n);
        if (v5_arp(q, n))
            qa_arp_pat(d, qi);
    }
    if (q->dplace >= 0) {
        lnp_snd_t *d = &s->snd[LNP_PL_DRUM];
        dr_defaults(d);
        d->p[P_E0] = (int8_t)q->kit;
        lnp_sp_set(d, P_LEVEL, q->dlv), lnp_sp_set(d, P_PAN, q->dpan);
        lnp_sp_set(d, P_REV, q->drev), lnp_sp_set(d, P_DLY, q->ddly);
    }                                                    /* (none: the record's default drums, kit 1) */
    if (lnp_wput(k))
        fail("MAKE", "song %u not stored", k + 1);
    lnp_load_now(k);
    lnp_scn[0].drum = (uint8_t)((q->on ? 1u : 0u) | (uint32_t)(q->on ? q->groove : 0u) << 1);
    lnp_scn[0].snd[0] = 0;
    lnp_set_touch();
    lnp_set_save();
    lnp_load_now(k);
    frames(4);
    if (lnp_put(k, 1))                                   /* (SAVE on the unit: the capture) */
        fail("MAKE", "song %u not saved", k + 1);
}
#endif
static void make_all(void)
{
    uint32_t i;
    pats_make();
    for (i = 0; i < NQS; i++)
        make_song(&QS[i], i);
    lnp_set.n = (uint8_t)NQS;
    for (i = 0; i < NQS; i++)
        lnp_set.slot[i] = QS[i].slot;
    lnp_mpc_off = 0;                                     /* (GLO > MIDI OPTIONS PC: SONG) */
    lnp_rmt_sync();
    lnp_set_touch();
    lnp_set_save();
    fm1_ms += 3000;
    frames(10);
    lnp_load_now(QS[0].slot);
    frames(10);
}

/* ------------------------------------------------------------------ the drums as they play */
typedef struct {
    int kit, lv, glv, pan, rev, dly, mute, grv, place;
    uint32_t steps;
} qa_dr_t;
static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t qa_steps(void)
{
    uint32_t h = fnv(2166136261u, TDRUM->dstep, sizeof TDRUM->dstep);
    int16_t v[2] = {TDRUM->p[P_SLEN], TDRUM->p[P_SDIV]};
    if (!TDRUM->seq_active)
        return 0;                                        /* (no steps: silent) */
    return fnv(h, v, sizeof v);
}
static qa_dr_t dr_now(void)
{
    qa_dr_t d;
    d.kit = TDRUM->p[P_E0], d.lv = TDRUM->p[P_LEVEL], d.glv = song.g[G_DRLVL], d.pan = TDRUM->p[P_PAN];
    d.rev = TDRUM->p[P_REV], d.dly = TDRUM->p[P_DLY], d.mute = TDRUM->p[P_MUTE], d.grv = lnp_groove_now;
#if V20
    d.place = -1;                                        /* (2.0: the drums are not a place) */
#else
    d.place = lnp_drum_snd;
#endif
    d.steps = qa_steps();
    return d;
}
static void dr_str(const qa_dr_t *d, char *b, size_t n)
{
    snprintf(b, n, "kit %d lv %d (G %d) pan %d rev %d dly %d mute %d groove %d place %d steps %08x", d->kit, d->lv, d->glv,
             d->pan, d->rev, d->dly, d->mute, d->grv, d->place + 1, d->steps);
}
static uint32_t grv_hash[64];
static void grv_hashes(void)
{
    uint32_t g;
    for (g = 1; g <= LNP_NGROOVE && g < 64u; g++) {
        lnp_groove_put(g);
        grv_hash[g] = qa_steps();
    }
    lnp_groove_put(0);
}
/* what song q's drums must be. v4 (1.4.4, and v4 songs on 2.0): exact (the song made them); a song without drums only
 * "silent". v5 (songs made on 2.0): the song without drums has the record's default drums (kit 1, values' defaults) */
static int v5_songs;                                     /* 1: the songs under test are v5 (made on 2.0) */
static int dr_expect(const qa_song_t *q, const qa_dr_t *d, char *why, size_t n)
{
    char b[200];
    int kit = q->kit, lv = q->dlv, pan = q->dpan, rev = q->drev, dly = q->ddly, place = q->dplace;
    dr_str(d, b, sizeof b);
    if (q->dplace < 0 && !v5_songs) {
        if (!(d->mute || !d->steps)) {
            snprintf(why, n, "song without drums plays drums: %s", b);
            return 0;
        }
        return 1;
    }
    if (q->dplace < 0)                                   /* (v5: the defaults lnp_w_c5 writes) */
        kit = 0, lv = TP[P_LEVEL].def, pan = TP[P_PAN].def, rev = TP[P_REV].def, dly = TP[P_DLY].def;
    if (V20)
        place = -1;
    if (d->kit != kit || d->lv != lv || d->glv != lv || d->pan != pan || d->rev != rev || d->dly != dly ||
        d->mute != !q->on || d->place != place ||
        (q->on && q->groove && (d->grv != q->groove || d->steps != grv_hash[q->groove])) ||
        (!q->on && d->steps && !d->mute) || (q->dplace < 0 && d->steps && !d->mute)) {
        snprintf(why, n, "want kit %d lv %d pan %d rev %d dly %d mute %d groove %u place %d; got %s", kit, lv, pan, rev,
                 dly, !q->on, q->on ? q->groove : 0u, place + 1, b);
        return 0;
    }
    return 1;
}
static int dr_same(const qa_dr_t *a, const qa_dr_t *b)
{
    return a->kit == b->kit && a->lv == b->lv && a->glv == b->glv && a->pan == b->pan && a->rev == b->rev &&
           a->dly == b->dly && a->mute == b->mute && a->grv == b->grv && a->steps == b->steps && a->place == b->place;
}

/* ------------------------------------------------------------------ fingerprints (board-independent) */
static void hexrec(FILE *f, const void *p, uint32_t n)
{
    const uint8_t *b = p;
    while (n--)
        fprintf(f, "%02x", *b++);
}
/* .raw: every song slot's 274 bytes as stored */
static void raw_write(const char *path)
{
    FILE *f = fopen(path, "w");
    uint32_t k;
    if (!f) {
        printf("datos: cannot write %s\n", path);
        exit(2);
    }
    for (k = 0; k < LNP_SONGS; k++) {
        const lnp_csong_t *c = lnp_csong(k);
        fprintf(f, "rec %u ", k + 1);
        if (c)
            hexrec(f, c, sizeof *c);
        else
            fprintf(f, "none");
        fprintf(f, "\n");
    }
    fclose(f);
}
static void fp_rec(FILE *f, uint32_t k)                   /* the record as stored, field by field (v4 or v5) */
{
    const lnp_csong_t *c = lnp_csong(k);
    uint32_t n, j;
#if V20
    if (c->ver == LNP_VER5) {
        const lnp_c5song_t *v = (const lnp_c5song_t *)c;
        fprintf(f, "song %u '%.12s' ver 5 bpm %d dkit %u dathi %u dp", k + 1, v->name, v->bpm, v->dkit, v->dathi);
        for (n = 0; n < LNP_NDR; n++)
            fprintf(f, " %d", v->dp[n]);
        fprintf(f, "\n");
        for (n = 0; n < LNP_SNDS; n++) {
            const lnp_pl5_t *p = &v->pl[n];
            fprintf(f, " pl%u f %02x ref %04x lv %u pan %d pat %u layer %u\n", n + 1, p->f, p->rlo | p->rhi << 8, p->level,
                    p->pan, p->pat, p->layer);
        }
        for (j = 0; j < LNP_NARP5; j++) {
            fprintf(f, " arp%u", j);
            for (n = 0; n <= LNP_NARP; n++)
                fprintf(f, " %d", (int8_t)v->arp[j][n]);
            fprintf(f, "\n");
        }
        return;
    }
#endif
    fprintf(f, "song %u '%.12s' ver %u bpm %d drum %d dkit %u dathi %u dp", k + 1, c->name, c->ver, c->bpm,
            c->drum == 0xFFu ? 0 : c->drum + 1, c->dkit, c->dathi);
    for (n = 0; n < LNP_NDR; n++)
        fprintf(f, " %d", c->dp[n]);
    fprintf(f, "\n pref");
    for (n = 0; n < LNP_SND; n++)
        fprintf(f, " %u", c->pref[n]);
    fprintf(f, "\n");
    for (n = 0; n < LNP_SNDS; n++) {
        const lnp_plc_t *p = &c->plc[n];
        fprintf(f, " plc%u kind %u mute %u eng %u pre %u u %u lv %u pan %d", n + 1, p->kind & LNP_PL_KIND,
                !!(p->kind & LNP_PL_MUTE), p->engine, p->preset, p->ulo | p->uhi << 8, p->level, p->pan);
        if (n < LNP_SND) {
            fprintf(f, " arp");
            for (j = 0; j < LNP_NARP; j++)
                fprintf(f, " %d", c->arp[n][j]);
        }
        fprintf(f, "\n");
    }
}
/* .nfp: the song as it plays, the same words on 1.4.4 and on 2.0 (the drum place left out): each place with a sound
 * (engine, preset, USER slot, level, pan, mute, bank pattern, its PAT arp), the LAYER pairs (1.4.4: PART 1's first two
 * linked tracks' places, the contract's rule), the sound chosen at load (2.0), the drums */
static void nfp_song(FILE *g, uint32_t k)
{
    const lnp_song_t *s = lnp_song(k);
    uint32_t n, j;
    qa_dr_t d;
    char b[200];
    fprintf(g, "song %u '%.12s' bpm %d\n", k + 1, s->name, s->bpm);
    for (n = 0; n < LNP_SNDS; n++) {
        int eng, pre, u, lv, pan, mute, pat;
        const lnp_snd_t *x = 0;
#if V20
        x = &s->snd[n];
        if (x->kind != LNP_SND_PART)
            continue;
        u = (int)lnp_su(x), eng = u ? 0 : x->engine, pre = u ? 0 : x->preset;
        lv = x->p[P_LEVEL], pan = x->p[P_PAN], mute = x->p[P_MUTE], pat = s->pref[n];
#else
        if (n < LNP_SND) {
            x = &s->snd[n];
            if (x->kind != LNP_SND_PART)
                continue;
            u = (int)lnp_su(x), eng = u ? 0 : x->engine, pre = u ? 0 : x->preset;
            lv = x->p[P_LEVEL], pan = x->p[P_PAN], mute = x->p[P_MUTE], pat = s->pref[n];
        } else {
            const lnp_ref_t *r = &s->ref[n - LNP_SND];
            if (r->kind == LNP_REF_NONE)
                continue;
            u = r->kind == LNP_REF_USR ? (int)lnp_ru(r) + 1 : 0;
            eng = u ? 0 : r->a, pre = u ? 0 : r->b;
            lv = -1, pan = LNP_PAN_OWN, mute = 0, pat = 0;   /* (1.4.x: 8..16 the sound's own) */
        }
#endif
        fprintf(g, " pl%u eng %d pre %d u %d lv %d pan %d mute %d pat=%d", n + 1, eng, pre, u, lv, pan, mute, pat);
        if (x && LNP_SP(x, P_AMODE) == LNP_AM_PAT) {
            fprintf(g, " arp");
            for (j = 0; j < LNP_NARP; j++)
                fprintf(g, " %d", (int)LNP_SP(x, P_AMODE + j));
        }
        fprintf(g, "\n");
    }
    lnp_load_now(k);
    frames(8);
#if V20
    for (n = 0; n < LNP_SNDS; n++)
        if (s->layer[n] > n + 1u)
            fprintf(g, " layer %u %u\n", n + 1, s->layer[n]);
#else
    {   /* (the contract's rule on 1.4.4's own data: the first two linked tracks' places, PART 1's dry bits 3-5) */
        uint32_t t, a = LNP_NONE, bb = LNP_NONE;
        for (t = 0; t < NPART; t++)
            if (((lnp_scn[0].dry >> (3u + t)) & 1u) && lnp_scn[0].snd[t] < LNP_SND &&
                s->snd[lnp_scn[0].snd[t]].kind == LNP_SND_PART) {
                if (a == LNP_NONE)
                    a = lnp_scn[0].snd[t];
                else if (bb == LNP_NONE && lnp_scn[0].snd[t] != a)
                    bb = lnp_scn[0].snd[t];
            }
        if (bb != LNP_NONE)
            fprintf(g, " layer %u %u\n", (a < bb ? a : bb) + 1u, (a < bb ? bb : a) + 1u);
    }
#endif
    d = dr_now();
    d.place = 0;
    dr_str(&d, b, sizeof b);
    fprintf(g, " drums: %s\n", b);
}
static void fp_write(const char *path, const char *npath)
{
    FILE *f = fopen(path, "w"), *g = fopen(npath, "w");
    uint32_t i;
    char rp[600];
    if (!f || !g) {
        printf("datos: cannot write %s / %s\n", path, npath);
        exit(2);
    }
    fprintf(f, "set %u:", lnp_set.n);
    for (i = 0; i < lnp_set.n; i++)
        fprintf(f, " %u", lnp_set.slot[i]);
    fprintf(f, "\n");
    for (i = 0; i < NQS; i++) {
        uint32_t k = QS[i].slot;
        qa_dr_t d;
        char b[200];
        if (!lnp_used(k)) {
            fprintf(f, "song %u missing\n", k + 1), fprintf(g, "song %u missing\n", k + 1);
            continue;
        }
        fp_rec(f, k);
        nfp_song(g, k);
        d = dr_now();
        dr_str(&d, b, sizeof b);
        fprintf(f, " drums: %s\n", b);
    }
    fclose(f);
    fclose(g);
    snprintf(rp, sizeof rp, "%s.raw", path);
    raw_write(rp);
}

/* ------------------------------------------------------------------ the editor's backup (as lnp_xplat_test.c) */
static void ed(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint8_t f[700];
    f[0] = ED_HDR0; f[1] = ED_HDR1; f[2] = ED_HDR2; f[3] = (uint8_t)cmd;
    if (na)
        memcpy(f + 4, a, na);
    usb_sysex(f, 4 + na);
}
static uint32_t pack7(uint8_t *o, const uint8_t *p, uint32_t n)
{
    uint32_t w = 0;
    while (n) {
        uint32_t k = n > 7u ? 7u : n, m = 0, i;
        for (i = 0; i < k; i++) m |= (uint32_t)(p[i] >> 7) << i;
        o[w++] = (uint8_t)m;
        for (i = 0; i < k; i++) o[w++] = p[i] & 127u;
        p += k; n -= k;
    }
    return w;
}
static uint32_t r35(const uint8_t *a) { uint32_t v = 0, i; for (i = 0; i < 5; i++) v |= (uint32_t)a[i] << (7 * i); return v; }
static uint32_t w35(uint8_t *a, uint32_t v) { uint32_t i; for (i = 0; i < 5; i++) a[i] = (v >> (7 * i)) & 127u; return 5; }
static uint32_t list_len[128];
static uint8_t list_has[128];
static int bk_list(void)
{
    uint32_t i, n, p = 7;
    ed(ED_BK_LIST, 0, 0);
    memset(list_has, 0, sizeof list_has);
    if (rx_n < 8 || rx_last[4] != ED_BK_LIST || rx_last[5])
        return -1;
    n = rx_last[6];
    for (i = 0; i < n && p + 11 <= rx_n; i++, p += 11)
        list_has[rx_last[p] & 127u] = 1, list_len[rx_last[p] & 127u] = r35(rx_last + p + 1);
    return (int)n;
}
static uint32_t bk_get(uint32_t id, uint8_t *out, uint32_t len)
{
    uint32_t off, got = 0;
    for (off = 0; off < len; off += 256) {
        uint8_t a[8];
        uint32_t c = len - off > 256 ? 256 : len - off;
        a[0] = (uint8_t)id; w35(a + 1, off); a[6] = c & 127u; a[7] = (uint8_t)(c >> 7);
        ed(ED_BK_GET, a, 8);
        if (rx_n < 16 || rx_last[6])
            return got;
        got += ed_unpack7(rx_last + 14, rx_n - 15, out + off, c);
    }
    return got;
}
static uint32_t bk_put(uint32_t id, const uint8_t *p, uint32_t len)
{
    uint8_t a[700];
    uint32_t n = 0, pos;
    a[n++] = 0; a[n++] = (uint8_t)id; n += w35(a + n, len); n += w35(a + n, st_crc32(p, len));
    ed(ED_BK_PUT, a, n);
    if (rx_n < 9 || rx_last[7])
        return rx_n < 9 ? 99u : rx_last[7];
    for (pos = 0; pos < len; pos += 256) {
        uint32_t c = len - pos > 256 ? 256 : len - pos;
        n = 0; a[n++] = 1; a[n++] = (uint8_t)id; n += w35(a + n, pos);
        n += pack7(a + n, p + pos, c);
        ed(ED_BK_PUT, a, n);
        if (rx_n < 9 || rx_last[7])
            return rx_n < 9 ? 98u : rx_last[7];
    }
    a[0] = 2; a[1] = (uint8_t)id;
    ed(ED_BK_PUT, a, 2);
    return rx_n < 9 ? 97u : rx_last[7];
}
static int moved(uint32_t id)                            /* (web/editor/js/backup.js MOVE_KEYS: sounds, songs) */
{
    return (id >= LNP_BK_UB0 && id < 80u) || id == LNP_BK_FAV || id == LNP_BK_PATS ||
           (id > LNP_BK_SET && id <= LNP_BK_SET + LNP_BANKS) || id == LNP_BK_SET;
}
static uint32_t rank(uint32_t id)
{
    return id >= LNP_BK_UB0 && id < 80u ? 0u : id == LNP_BK_FAV ? 1u : id == LNP_BK_PATS ? 2u : id == LNP_BK_SET ? 4u : 3u;
}
static uint8_t obj[128][32768];
static uint32_t obj_len[128];
static void save_backup(const char *path)
{
    FILE *f = fopen(path, "wb");
    uint32_t id, n = 0;
    if (bk_list() <= 0)
        fail("BK_LIST", "the editor's LIST answered nothing");
    for (id = 0; id < 128; id++)
        if (list_has[id] && moved(id)) {
            uint32_t len = list_len[id];
            if (len > sizeof obj[0] || bk_get(id, obj[id], len) != len) {
                fail("BK_GET", "object %u (%u B)", id, len);
                continue;
            }
            fwrite(&id, 4, 1, f), fwrite(&len, 4, 1, f), fwrite(obj[id], 1, len, f);
            n++;
        }
    fclose(f);
    printf("INFO backup %s: %u objects\n", path, n);
}
static int bank_has_v5(uint32_t id, uint32_t len)        /* a song bank of the backup with a v5 record */
{
    uint32_t k;
    if (!(id > LNP_BK_SET && id <= LNP_BK_SET + LNP_BANKS) || len != LNP_BANK_LEN)
        return 0;
    for (k = 0; k < LNP_PER_BANK; k++)
        if (((const lnp_csong_t *)obj[id])[k].used == LNP_USED && ((const lnp_csong_t *)obj[id])[k].ver == 5u)
            return 1;
    return 0;
}
static uint32_t bk_v5_refused;                           /* (1.4.4: banks with v5 records it refused) */
static void take_backup(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint32_t id, len, r, bad = 0;
    if (!f) { printf("datos: no %s\n", path); exit(2); }
    while (fread(&id, 4, 1, f) == 1 && fread(&len, 4, 1, f) == 1 && id < 128 && len <= sizeof obj[0])
        if (fread(obj[id], 1, len, f) == len)
            obj_len[id] = len | 0x80000000u;
    fclose(f);
    bk_list();
    for (r = 0; r < 5; r++)
        for (id = 0; id < 128; id++) {
            uint32_t rc;
            if (!(obj_len[id] & 0x80000000u) || rank(id) != r)
                continue;
            len = obj_len[id] & 0x7FFFFFFFu;
            if (!list_has[id]) {
                printf("INFO object %u (%u B) not on this unit: left out\n", id, len);
                continue;
            }
            if (!len)
                continue;
            rc = bk_put(id, obj[id], len);
            if (rc && !V20 && rc == 2u && bank_has_v5(id, len)) {
                printf("INFO 1.4.4 refuses song bank %u of a 2.0 backup (v5 records in it): rc 2, the bank's v4 songs "
                       "not restored either\n", id - LNP_BK_SET);
                bk_v5_refused++;
            } else if (rc) {
                fail("BK_PUT", "object %u (%u B): rc %u", id, len, rc), bad++;
            }
            frames(2);
        }
    fm1_ms += 3000;
    frames(10);
    if (!bad)
        ok("BK_PUT");
}

/* ------------------------------------------------------------------ a unit powered on with a flash image */
static void boot_from(const uint8_t *img)
{
    uint32_t i;
    memcpy(nor, img, sizeof nor);
    panel = PANEL_DEFAULT;
    layers_init();
    settings.palette = 4;
    palette_set(4);
    host_tracks_init();
    persist_boot();
    for (i = 0; i < NPART; i++) { set_engine_of(&trk[i], TRK_DEF[i][0]); apply_preset_to(&trk[i], TRK_DEF[i][1]); trk[i].engine = trk[i].eng_req; }
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    lnp_groove_now = 0;                                  /* (RAM at power-on: in this process the last groove put stays,
                                                          * and a song on that groove would keep the session's steps) */
    lnp_boot();
    usb.config = 1;
    frames(30);
}
static uint8_t img_buf[sizeof nor];
static int img_read(const char *path, uint8_t *b)
{
    FILE *f = fopen(path, "rb");
    size_t n;
    if (!f)
        return 0;
    n = fread(b, 1, sizeof nor, f);
    fclose(f);
    return n == sizeof nor;
}
static void img_write(const char *path)
{
    FILE *f = fopen(path, "wb");
    fwrite(nor, 1, sizeof nor, f);
    fclose(f);
}

/* ------------------------------------------------------------------ the drum switches, saves */
static int quick;
static int32_t set_pos(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return (int32_t)i;
    return -1;
}
enum { GO_STAGE, GO_STAGE_PLAY, GO_SHOW, GO_SHOW_PC };
static const char *const GO_NAME[] = {"STAGE", "STAGE_PLAY", "SHOW", "SHOW_PC"};
static uint32_t qa_cued, qa_inshow;                     /* (the harness's own check: playing, CUE; SHOW) */
static void go_song(uint32_t k, uint32_t how)
{
    qa_inshow += lnp_show != 0;
    switch (how) {
    case GO_STAGE:
    case GO_SHOW:
        lnp_go(k);
        frames(6);
        break;
    case GO_SHOW_PC:
        pc((uint32_t)set_pos(k));
        frames(6);
        break;
    case GO_STAGE_PLAY:                                  /* playing: CUE, loaded at STOP */
        tap(B_PLAY);
        wait_ms(400);
        lnp_go(k);
        qa_cued += song.playing && (lnp_cue == k || lnp_cur == k);
        wait_ms(300);
        tap(B_PLAY);
        wait_ms(300);
        break;
    }
}
static const char *vtag(void) { return v5_songs ? "V5_" : ""; }
static void pairs(uint32_t how)
{
    uint32_t i, j, bad = 0;
    qa_dr_t first[NQS];
    uint8_t have[NQS];
    char why[300], id[64];
    uint32_t p0 = fl_progs, e0 = fl_erases;
    memset(have, 0, sizeof have);
    if (how >= GO_SHOW) {
        lnp_show_enter();
        frames(10);
        p0 = fl_progs, e0 = fl_erases;
    }
    for (i = 0; i < NQS; i++)
        for (j = 0; j < NQS; j++) {
            qa_dr_t d;
            if (i == j || (quick && how == GO_STAGE_PLAY && j != (i + 1u) % NQS))
                continue;
            go_song(QS[i].slot, how);
            go_song(QS[j].slot, how);
            if (lnp_cur != QS[j].slot) {
                snprintf(id, sizeof id, "%sDR_SWITCH_LOADS", vtag());
                if (bad++ < 4)
                    fail(id, "%s: %u -> %u, the song loaded is %u", GO_NAME[how], QS[i].slot + 1, QS[j].slot + 1,
                         lnp_cur + 1);
                continue;
            }
            d = dr_now();
            snprintf(id, sizeof id, QS[j].dplace < 0 ? "%sDR_NONE_%s" : "%sDR_EXACT_%s", vtag(), GO_NAME[how]);
            if (!dr_expect(&QS[j], &d, why, sizeof why)) {
                if (bad++ < 6)
                    fail(id, "'%s' after '%s': %s", QS[j].name, QS[i].name, why);
                continue;
            }
            if (!have[j])
                first[j] = d, have[j] = 1;
            else if (!dr_same(&first[j], &d)) {
                char a[200], b[200];
                dr_str(&first[j], a, sizeof a);
                dr_str(&d, b, sizeof b);
                snprintf(id, sizeof id, "%sDR_HISTORY_%s", vtag(), GO_NAME[how]);
                if (bad++ < 6)
                    fail(id, "'%s' depends on the song before: after '%s' %s; after another %s", QS[j].name, QS[i].name,
                         b, a);
            }
        }
    snprintf(id, sizeof id, "%sDR_PAIRS_%s", vtag(), GO_NAME[how]);
    if (!bad)
        ok(id);
    if (how == GO_STAGE_PLAY)
        CHECK(qa_cued > 0, "HARNESS_PLAYING", "the transport never ran: STAGE_PLAY did not test CUE");
    if (how >= GO_SHOW)
        CHECK(qa_inshow > 0, "HARNESS_SHOW", "SHOW not entered");
    qa_cued = qa_inshow = 0;
    if (how >= GO_SHOW) {
        snprintf(id, sizeof id, "%sSHOW_NO_WRITE_%s", vtag(), GO_NAME[how]);
        CHECK(fl_progs == p0 && fl_erases == e0, id, "SHOW wrote the flash switching songs (%u programs, %u erases)",
              fl_progs - p0, fl_erases - e0);
        lnp_show_exit();
        frames(10);
    }
}
/* each song's drums when loaded, straight (after a boot, a backup) */
static void dr_each(const char *when)
{
    uint32_t i, bad = 0;
    char why[300], id[64];
    for (i = 0; i < NQS; i++) {
        qa_dr_t d;
        lnp_load_now(QS[i].slot);
        frames(6);
        d = dr_now();
        snprintf(id, sizeof id, "%s%s", vtag(), QS[i].dplace < 0 ? "DR_NONE_KEPT" : "DR_KEPT");
        if (!dr_expect(&QS[i], &d, why, sizeof why) && bad++ < 6)
            fail(id, "%s: '%s': %s", when, QS[i].name, why);
    }
    snprintf(id, sizeof id, "%sDR_EACH_%s", vtag(), when);
    if (!bad)
        ok(id);
}
#if !V20
/* places 1..7: the record keeps each one's level, pan, mute (as the song made them) */
static void mix_17(const char *when)
{
    uint32_t i, n, bad = 0;
    char id[64];
    for (i = 0; i < NQS; i++) {
        const lnp_song_t *s = lnp_song(QS[i].slot);
        for (n = 0; n < LNP_SND; n++) {
            const lnp_snd_t *x = &s->snd[n];
            if ((int)n == QS[i].dplace)
                continue;
            if (x->kind != LNP_SND_PART || x->p[P_LEVEL] != QS[i].lv[n] || x->p[P_PAN] != QS[i].pan[n] ||
                x->p[P_MUTE] != QS[i].mute[n]) {
                if (bad++ < 4)
                    fail("MIX_1_7", "%s: '%s' place %u: kind %u lv %d pan %d mute %d (want %d %d %d)", when, QS[i].name,
                         n + 1, x->kind, x->p[P_LEVEL], x->p[P_PAN], x->p[P_MUTE], QS[i].lv[n], QS[i].pan[n], QS[i].mute[n]);
            }
        }
    }
    snprintf(id, sizeof id, "MIX_1_7_%s", when);
    if (!bad)
        ok(id);
}
#else
/* the 16 places as the song made them (v5): sound, level, pan, mute, pattern, layer, PAT arp; the holes empty */
static void mix_16(const char *when)
{
    uint32_t i, n, bad = 0;
    char id[64];
    for (i = 0; i < NQS; i++) {
        const qa_song_t *q = &QS[i];
        const lnp_song_t *s = lnp_song(q->slot);
        for (n = 0; n < LNP_SNDS; n++) {
            const lnp_snd_t *x = &s->snd[n];
            lnp_snd_t w;
            int okp;
            if (!v5_has(q, n)) {
                okp = x->kind == LNP_SND_EMPTY && !s->layer[n] && !s->pref[n];
            } else {
                part_snd(&w, n, i);
                okp = x->kind == LNP_SND_PART && x->engine == w.engine && x->preset == w.preset && !lnp_su(x) &&
                      LNP_SP(x, P_LEVEL) == v5_lv(q, i, n) && LNP_SP(x, P_PAN) == v5_pan(q, i, n) &&
                      LNP_SP(x, P_MUTE) == v5_mute(q, i, n) && s->pref[n] == v5_pat(i, n) &&
                      s->layer[n] == v5_layer(i, n) && (LNP_SP(x, P_AMODE) == LNP_AM_PAT) == v5_arp(q, n);
            }
            if (!okp && bad++ < 6) {
                snprintf(id, sizeof id, "V5_MIX_16_%s", n < LNP_SND ? "1_7" : "8_16");
                fail(id, "%s: '%s' place %u: kind %u eng %u pre %u lv %d pan %d mute %d pat %u layer %u amode %d (want "
                     "%s lv %d pan %d mute %d pat %u layer %u arp %d)", when, q->name, n + 1, x->kind, x->engine, x->preset,
                     (int)LNP_SP(x, P_LEVEL), (int)LNP_SP(x, P_PAN), (int)LNP_SP(x, P_MUTE), s->pref[n], s->layer[n],
                     (int)LNP_SP(x, P_AMODE), v5_has(q, n) ? "sound" : "empty", (int)v5_lv(q, i, n), (int)v5_pan(q, i, n),
                     v5_mute(q, i, n), v5_pat(i, n), v5_layer(i, n), v5_arp(q, n));
            }
        }
    }
    snprintf(id, sizeof id, "V5_MIX_16_%s", when);
    if (!bad)
        ok(id);
}
#define mix_17 mix_16
#endif
/* the drums' mute and hand-made steps before SAVE: what the song keeps */
static void dr_leftover(void)
{
    const qa_song_t *g = &QS[QS_NOGRV], *z = &QS[QS_NODR];
    qa_dr_t d;
    char b[200], id[64];
    /* drums on without a groove: steps drawn on the GRID (not saved), then the song without drums, then back */
    lnp_load_now(g->slot), frames(6);
    TDRUM->dstep[0].on[0] |= 1u, TDRUM->dstep[4].on[0] |= 2u, TDRUM->p[P_SLEN] = 16, TDRUM->seq_active = 1;
    lnp_go(z->slot), frames(6);
    d = dr_now();
    dr_str(&d, b, sizeof b);
    snprintf(id, sizeof id, "%sDR_NONE_LEFTOVER", vtag());
    CHECK(d.mute || !d.steps, id, "'%s' (no drums) after '%s' with steps drawn: plays them (%s)", z->name, g->name, b);
    lnp_go(QS[0].slot), frames(6);
    lnp_go(g->slot), frames(6);
    d = dr_now();
    dr_str(&d, b, sizeof b);
    snprintf(id, sizeof id, "%sDR_NOGROOVE_CLEAN", vtag());
    CHECK(!d.steps, id, "'%s' (drums on, no groove) after a song with a groove: steps %08x (%s)", g->name, d.steps, b);
}
static void drums_mute(int on)
{
#if V20
    lnp_drums_mute(on);
#else
    TDRUM->p[P_MUTE] = (int16_t)on;                      /* (1.4.x: P_MUTE on DR) */
#endif
}
static void dr_save_paths(void)
{
    const qa_song_t *a = &QS[0], *b = &QS[1];
    qa_dr_t d;
    uint32_t h0;
    char id[64];
    /* DR KIT A: the drums muted (rehearsal), SAVE, another song, back */
    lnp_load_now(a->slot);
    frames(6);
    drums_mute(1);
    lnp_put(a->slot, 1);
    lnp_load_now(b->slot), frames(6);
    lnp_load_now(a->slot), frames(6);
    d = dr_now();
    snprintf(id, sizeof id, "%sDR_MUTE_SAVED", vtag());
    CHECK(d.mute == 1, id, "the drums muted and saved come back %s", d.mute ? "muted" : "NOT muted");
#if V20
    {
        const lnp_csong_t *c = lnp_csong(a->slot);
        const lnp_scn_t *sc = lnp_setobj_xip ? &lnp_setobj_xip->scn[a->slot][0] : 0;
        CHECK(c && c->ver == LNP_VER5 && ((const lnp_c5song_t *)c)->dp[P_MUTE] == 1 && sc && (sc->drum & 1u),
              "V5_DR_MUTE_IN_DP", "the drums' mute: dp[P_MUTE] %d, PART 1's drums-on bit %d (contract 6b: the mute is "
              "dp's P_MUTE, not .drum bit 0)", c ? ((const lnp_c5song_t *)c)->dp[P_MUTE] : -9, sc ? sc->drum & 1 : -1);
        /* SHOW: momentary. Muted song: unmute in SHOW, another song, back: muted again; nothing written */
        {
            uint32_t p0, e0;
            int m1, m2, m3;
            lnp_show_enter(), frames(10);
            p0 = fl_progs, e0 = fl_erases;
            lnp_go(a->slot), frames(6);
            m1 = lnp_drums_muted();
            lnp_drums_mute_toggle(), frames(2);
            m2 = lnp_drums_muted();
            lnp_go(b->slot), frames(6);
            lnp_go(a->slot), frames(6);
            m3 = lnp_drums_muted();
            CHECK(m1 == 1 && m2 == 0 && m3 == 1, "V5_DR_MUTE_SHOW_MOMENTARY", "SHOW: '%s' saved muted: at load %d, "
                  "toggled %d, after another song and back %d (want 1 0 1)", a->name, m1, m2, m3);
            lnp_go(b->slot), frames(6);
            m1 = lnp_drums_muted();
            lnp_drums_mute_toggle(), frames(2);
            m2 = lnp_drums_muted();
            lnp_go(a->slot), frames(6);
            lnp_go(b->slot), frames(6);
            m3 = lnp_drums_muted();
            CHECK(m1 == 0 && m2 == 1 && m3 == 0, "V5_DR_MUTE_SHOW_BACK", "SHOW: '%s' not muted: %d, muted in SHOW %d, "
                  "after another song and back %d (want 0 1 0)", b->name, m1, m2, m3);
            CHECK(fl_progs == p0 && fl_erases == e0, "V5_DR_MUTE_SHOW_NO_WRITE", "SHOW's drums mute wrote the flash");
            lnp_show_exit(), frames(10);
        }
    }
#endif
    lnp_load_now(a->slot), frames(6);
    drums_mute(0);
    lnp_put(a->slot, 1);
    /* a step drawn on the GRID over the groove, SAVE, another song, back (contract: the song keeps its groove's
     * number in PART 1, not the steps: INFO, by design) */
    lnp_load_now(a->slot), frames(6);
    h0 = qa_steps();
    TDRUM->dstep[1].on[0] ^= 1u;                         /* (lane 1, step 2) */
    lnp_put(a->slot, 1);
    lnp_load_now(b->slot), frames(6);
    lnp_load_now(a->slot), frames(6);
    printf("INFO DR_STEPS_SAVED %s: a step drawn on the drum GRID and saved with the song %s (the song keeps its groove "
           "in PART 1, contract 1 / 6b: by design)\n", vtag(), qa_steps() != h0 ? "comes back" : "is gone");
    /* the kit changed on KIT, SAVE: kept */
    lnp_load_now(a->slot), frames(6);
    TDRUM->p[P_E0] = 17;
    lnp_put(a->slot, 1);
    lnp_load_now(b->slot), frames(6);
    lnp_load_now(a->slot), frames(6);
    snprintf(id, sizeof id, "%sDR_KIT_SAVED", vtag());
    CHECK(TDRUM->p[P_E0] == 17, id, "the kit changed and saved: %d (want 17)", TDRUM->p[P_E0]);
    TDRUM->p[P_E0] = a->kit;
    lnp_put(a->slot, 1);
    lnp_load_now(a->slot), frames(6);
}
/* a place's level / pan changed on the unit and saved, on place 4 and on place 9 (1.4.x: lost in 8-16) */
static void mix_saved(void)
{
    const qa_song_t *q = &QS[1];                          /* (places 8..16 all in use) */
    uint32_t k = q->slot, w, t = 0;
    int32_t got[2][2];
    static const uint8_t PL[2] = {3, 8};
    char id[64];
    for (w = 0; w < 2u; w++) {
        lnp_load_now(k), frames(6);
#if V20
        lnp_play_place(PL[w]), frames(4);
        t = lnp_place_trk(PL[w]);
        if (t >= NPART) {
            fail("V5_PLAY_PLACE", "place %u not on a player", PL[w] + 1u);
            return;
        }
#else
        lnp_scn[0].snd[t] = PL[w];                       /* (place n on track 1, as SOUNDS / the keys put it) */
        lnp_scene_apply(0, 1), frames(4);
#endif
        trk[t].p[P_LEVEL] = 33, trk[t].p[P_PAN] = -17;
        frames(2);
        lnp_put(k, 1);
        lnp_load_now(QS[0].slot), frames(6);
        lnp_load_now(k), frames(6);
#if V20
        lnp_play_place(PL[w]), frames(4);
        t = lnp_place_trk(PL[w]);
        t = t < NPART ? t : 0u;
#else
        lnp_scn[0].snd[t] = PL[w];
        lnp_scene_apply(0, 1), frames(4);
#endif
        got[w][0] = trk[t].p[P_LEVEL], got[w][1] = trk[t].p[P_PAN];
        printf("INFO place %u: level 33 pan -17, SAVE, back: level %d pan %d\n", PL[w] + 1u, got[w][0], got[w][1]);
    }
    snprintf(id, sizeof id, "%sMIX_PLACE4_SAVED", vtag());
    CHECK(got[0][0] == 33 && got[0][1] == -17, id, "place 4: level %d pan %d (want 33 -17)", got[0][0], got[0][1]);
    if (V20)
        CHECK(got[1][0] == 33 && got[1][1] == -17, "V5_MIX_PLACE9_SAVED", "place 9: level %d pan %d (want 33 -17: the "
              "contract's 16 equal places)", got[1][0], got[1][1]);
    else
        printf("INFO 1.4.4 place 9: level 33 -> %d, pan -17 -> %d (1.4.x keeps only places 1-7's mix)\n", got[1][0], got[1][1]);
    lnp_load_now(QS[0].slot);
    lnp_put(k, 0);                                        /* (song B as made, again) */
    make_song(q, 1);
    lnp_load_now(QS[0].slot), frames(6);
}
static void cap_table(void)
{
    uint32_t pay = ST_PAYLOAD_MAX;
    printf("INFO CAP song record %u B (v4 and v5 the same size), bank payload %u B (ST_PAYLOAD_MAX) -> %u a bank "
           "(LNP_PER_BANK %u), %u banks = %u places for %u songs\n", (unsigned)sizeof(lnp_csong_t), pay,
           pay / (uint32_t)sizeof(lnp_csong_t), LNP_PER_BANK, LNP_BANKS, LNP_BANKS * LNP_PER_BANK, LNP_SONGS);
#if V20
    printf("INFO CAP v5: 16 places x 7 B (sound, level, pan, mute, pattern, layer), arp 7 x 9 B, rsv 9 B, drums 66 B\n");
#endif
}

/* ------------------------------------------------------------------ the v5 record: the contract, computed here */
#if V20
/* v4 record c (+ its PART 1) -> the v5 record the contract says a save writes (6, HOW): places keep their index, the
 * drum place empty, pref -> pattern, PAT arps of places 1..7 -> arp[] in place order, the drums' record (level / pan /
 * mute from their place) -> dkit / dathi / dp (no drums: kit 1 = 0, the defaults), PART 1's first two linked tracks'
 * places -> LAYER both ways. Places 1..7's own level / pan as 1.4.x plays them (104 / 0), 8..16's stay "own" */
static void exp_v5(lnp_c5song_t *e, const lnp_csong_t *c, const lnp_scn_t *sc)
{
    uint32_t n, j, a = 0;
    memset(e, 0, sizeof *e);
    memcpy(e, c, 24);
    e->ver = 5;
    for (n = 0; n < LNP_SNDS; n++) {
        const lnp_plc_t *p = &c->plc[n];
        lnp_pl5_t *q = &e->pl[n];
        uint32_t k = p->kind & LNP_PL_KIND, su = (uint32_t)p->ulo | (uint32_t)p->uhi << 8, r;
        if (k != LNP_SND_PART)
            continue;
        r = su ? 0x8000u | su : (uint32_t)p->engine << 8 | p->preset;
        q->f = (uint8_t)(1u | (p->kind & LNP_PL_MUTE ? 0x80u : 0u));
        q->rlo = (uint8_t)r, q->rhi = (uint8_t)(r >> 8);
        q->level = p->level != LNP_LV_OWN ? (uint8_t)(p->level & 127u) : n < LNP_SND ? (uint8_t)LNP_LV_DEF : 0xFFu;
        q->pan = p->pan != LNP_PAN_OWN ? p->pan : n < LNP_SND ? 0 : (int8_t)LNP_PAN_OWN;
        q->pat = n < LNP_SND && c->pref[n] <= LNP_NPAT ? c->pref[n] : 0u;
        if (n < LNP_SND && c->arp[n][0] == LNP_AM_PAT && a < 7u) {
            q->f |= 0x40u;
            e->arp[a][0] = (uint8_t)(n + 1u);
            for (j = 0; j < LNP_NARP; j++)
                e->arp[a][1u + j] = (uint8_t)c->arp[n][j];
            a++;
        }
    }
    if (sc && sc->used == LNP_SCN_USED) {
        uint32_t t, x = LNP_NONE, y = LNP_NONE;
        for (t = 0; t < NPART; t++)
            if (((sc->dry >> (3u + t)) & 1u) && sc->snd[t] < LNP_SNDS && (e->pl[sc->snd[t]].f & 3u) == 1u) {
                if (x == LNP_NONE)
                    x = sc->snd[t];
                else if (y == LNP_NONE && sc->snd[t] != x)
                    y = sc->snd[t];
            }
        if (y != LNP_NONE)
            e->pl[x].layer = (uint8_t)(y + 1u), e->pl[y].layer = (uint8_t)(x + 1u);
    }
    if (c->drum < LNP_SND && (c->plc[c->drum].kind & LNP_PL_KIND) == LNP_SND_DRUM) {
        const lnp_plc_t *p = &c->plc[c->drum];
        e->dkit = p->preset;
        e->dathi = c->dathi;
        memcpy(e->dp, c->dp, sizeof e->dp);
        if (p->level != LNP_LV_OWN)
            e->dp[P_LEVEL] = (int8_t)(p->level & 127u);
        if (p->pan != LNP_PAN_OWN)
            e->dp[P_PAN] = p->pan;
        e->dp[P_MUTE] = (int8_t)!!(p->kind & LNP_PL_MUTE);
    } else {
        e->dkit = 0;
        for (j = 0; j < LNP_NDR; j++)
            e->dp[j] = (int8_t)(j < P_E0 ? TP[j].def : 0);
        e->dp[P_AT] = (int8_t)(uint8_t)TP[P_AT].def;
        e->dathi = (uint8_t)((uint32_t)(int32_t)TP[P_AT].def >> 8);
    }
}
/* got vs exp; drums: 0 every byte, 1 only kit / level / pan / mute / REV / DLY (a SAVE captures the drum track) */
static int cmp_v5(const lnp_c5song_t *g, const lnp_c5song_t *e, int drums, char *why, size_t n)
{
    uint32_t i;
    if (memcmp(g, e, 24)) {
        snprintf(why, n, "header differs (ver %u want %u)", g->ver, e->ver);
        return 0;
    }
    for (i = 0; i < LNP_SNDS; i++)
        if (memcmp(&g->pl[i], &e->pl[i], sizeof g->pl[i])) {
            const lnp_pl5_t *a = &g->pl[i], *b = &e->pl[i];
            snprintf(why, n, "place %u: f %02x ref %04x lv %u pan %d pat %u layer %u; want f %02x ref %04x lv %u pan %d "
                     "pat %u layer %u", i + 1, a->f, a->rlo | a->rhi << 8, a->level, a->pan, a->pat, a->layer, b->f,
                     b->rlo | b->rhi << 8, b->level, b->pan, b->pat, b->layer);
            return 0;
        }
    if (memcmp(g->arp, e->arp, sizeof g->arp)) {
        snprintf(why, n, "arp[]: slot 0 place %u, 1 place %u; want %u, %u", g->arp[0][0], g->arp[1][0], e->arp[0][0],
                 e->arp[1][0]);
        return 0;
    }
    if (memcmp(g->rsv, e->rsv, sizeof g->rsv)) {
        snprintf(why, n, "rsv[] not 0");
        return 0;
    }
    if (g->dkit != e->dkit || g->dp[P_LEVEL] != e->dp[P_LEVEL] || g->dp[P_PAN] != e->dp[P_PAN] ||
        g->dp[P_MUTE] != e->dp[P_MUTE] || g->dp[P_REV] != e->dp[P_REV] || g->dp[P_DLY] != e->dp[P_DLY] ||
        (!drums && (g->dathi != e->dathi || memcmp(g->dp, e->dp, sizeof g->dp)))) {
        for (i = 0; i < LNP_NDR && g->dp[i] == e->dp[i]; i++)
            ;
        snprintf(why, n, "drums: kit %u lv %d pan %d mute %d rev %d dly %d (first other value: dp[%u] %d, want %d); want "
                 "kit %u lv %d pan %d mute %d rev %d dly %d", g->dkit, g->dp[P_LEVEL], g->dp[P_PAN], g->dp[P_MUTE],
                 g->dp[P_REV], g->dp[P_DLY], i, i < LNP_NDR ? g->dp[i] : 0, i < LNP_NDR ? e->dp[i] : 0, e->dkit,
                 e->dp[P_LEVEL], e->dp[P_PAN], e->dp[P_MUTE], e->dp[P_REV], e->dp[P_DLY]);
        return 0;
    }
    return 1;
}
/* each v4 song's place, played: on a player, its level / pan / engine as 1.4.x would give them */
static void play_each(const char *when)
{
    uint32_t i, n, bad = 0, cnt = 0;
    char id[64];
    for (i = 0; i < NQS; i++) {
        const lnp_song_t *s;
        lnp_load_now(QS[i].slot), frames(4);
        s = lnp_song(QS[i].slot);
        for (n = 0; n < LNP_SNDS; n++) {
            uint32_t t;
            const lnp_snd_t *x = &s->snd[n];
            int32_t lv = LNP_SP(x, P_LEVEL), pn = LNP_SP(x, P_PAN);
            if (x->kind != LNP_SND_PART)
                continue;
            lnp_play_place(n), frames(2);
            t = lnp_place_trk(n);
            cnt++;
            if (t >= NPART || lnp_place != n || (lv != LNP_LV5_OWN && trk[t].p[P_LEVEL] != lv) ||
                (pn != LNP_PAN_OWN && trk[t].p[P_PAN] != pn) || (!lnp_su(x) && trk[t].eng_req != x->engine)) {
                if (bad++ < 4)
                    fail("V5_PLAY_PLACE", "%s: '%s' place %u: player %u chosen %u level %d pan %d engine %u (want %d %d %u)",
                         when, QS[i].name, n + 1, t, lnp_place, t < NPART ? trk[t].p[P_LEVEL] : -1,
                         t < NPART ? trk[t].p[P_PAN] : -1, t < NPART ? trk[t].eng_req : 0u, (int)lv, (int)pn, x->engine);
            }
        }
    }
    snprintf(id, sizeof id, "V5_PLAY_PLACE_%s", when);
    if (!bad)
        ok(id);
    printf("INFO %s: %u places played\n", when, cnt);
}
/* the v4 songs read on 2.0 (powered on with 1.4.4's flash, or its backup restored): as 1.4.x plays them, then saved */
static uint8_t flash_v4[sizeof nor];
static void v4_suite(const char *when, const char *dir)
{
    uint32_t i, n, bad;
    char why[400], id[64], p[600], q[600];
    lnp_c5song_t exp[NQS];
    lnp_scn_t sc1[NQS][LNP_SCN];
    uint8_t raw4[NQS][sizeof(lnp_csong_t)];
    v5_songs = 0;
    grv_hashes();
    /* (0) every song there, a v4 record */
    bad = 0;
    for (i = 0; i < NQS; i++) {
        const lnp_csong_t *c = lnp_csong(QS[i].slot);
        if (!lnp_used(QS[i].slot) || !c || c->ver != 4u)
            bad++, fail("V4_READ", "%s: '%s' (slot %u): used %d ver %d", when, QS[i].name, QS[i].slot + 1,
                        lnp_used(QS[i].slot), c ? c->ver : -1);
    }
    snprintf(id, sizeof id, "V4_READ_%s", when);
    if (!bad)
        ok(id);
    if (bad)
        return;
    /* (1) the drums, the 16 places, the links, the sound chosen at load */
    dr_each(when);
    play_each(when);
    {   /* (a v4 song without drums, not saved yet: as 1.4.x plays it, the drums of the song before; contract I1) */
        int k1, k2;
        lnp_load_now(QS[0].slot), frames(4), lnp_load_now(QS[QS_NODR].slot), frames(4);
        k1 = TDRUM->p[P_E0];
        lnp_load_now(QS[1].slot), frames(4), lnp_load_now(QS[QS_NODR].slot), frames(4);
        k2 = TDRUM->p[P_E0];
        printf("INFO V4_DR_HISTORY %s: '%s' (v4, no drums, not saved on 2.0) plays kit %d after '%s', kit %d after '%s' "
               "(as 1.4.x: contract 6 HOW / I1)\n", when, QS[QS_NODR].name, k1, QS[0].name, k2, QS[1].name);
    }
    {
        const lnp_song_t *s = lnp_song(QS[QS_LINK2].slot);
        lnp_load_now(QS[QS_LINK2].slot), frames(4);
        CHECK(s->layer[0] == 3u && s->layer[2] == 1u && lnp_place_layer(0) == 2u && lnp_place_layer(2) == 0u &&
              (lnp_link & 7u) && __builtin_popcount(lnp_link & 7u) == 2, "V4_LINK_LAYER",
              "'%s' (PART 1: T1 place 1, T2 place 3, linked): layer[0] %u layer[2] %u, lnp_place_layer(0) %u, link %02x "
              "(want 3, 1, 2, two players)", QS[QS_LINK2].name, s->layer[0], s->layer[2], lnp_place_layer(0), lnp_link);
        s = lnp_song(QS[QS_LINK3].slot);
        lnp_load_now(QS[QS_LINK3].slot), frames(4);
        CHECK(s->layer[0] == 2u && s->layer[1] == 1u && s->layer[2] == 0u, "V4_LINK3_TWO_AT_MOST",
              "'%s' (T1..T3 places 1, 2, 3 linked): layers %u %u %u (want 2 1 0: the first two)", QS[QS_LINK3].name,
              s->layer[0], s->layer[1], s->layer[2]);
        lnp_load_now(QS[QS_SNDDRUM].slot), frames(4);
        CHECK(lnp_place == 0u, "V4_SND_ON_DRUM_PLACE", "'%s' (PART 1's T1 on its v4 drum place 2): the sound chosen at "
              "load: place %d (want 1, its first sound)", QS[QS_SNDDRUM].name, lnp_place == LNP_NONE ? -1 : lnp_place + 1);
        s = lnp_song(QS[0].slot);
        lnp_load_now(QS[0].slot), frames(4);
        CHECK(s->snd[QS[0].dplace].kind == LNP_SND_EMPTY && lnp_list_pos((uint32_t)QS[0].dplace) == LNP_NONE &&
              lnp_nsounds() == 6u + QS[0].nref, "V4_DRUM_PLACE_EMPTY", "'%s': the v4 drum place 4: kind %u, list pos %u, "
              "%u sounds (want empty, none, %u)", QS[0].name, s->snd[QS[0].dplace].kind,
              lnp_list_pos((uint32_t)QS[0].dplace), lnp_nsounds(), 6u + QS[0].nref);
    }
    snprintf(p, sizeof p, "%s/%s_v4read.fp", dir, BRD), snprintf(q, sizeof q, "%s/%s_v4read.nfp", dir, BRD);
    fp_write(p, q);
    /* (2) the expected v5 records, from the v4 ones as they are (before any save) */
    for (i = 0; i < NQS; i++) {
        uint32_t k = QS[i].slot;
        memcpy(raw4[i], lnp_csong(k), sizeof raw4[i]);
        memcpy(sc1[i], lnp_setobj_xip->scn[k], sizeof sc1[i]);
        exp_v5(&exp[i], (const lnp_csong_t *)raw4[i], &sc1[i][0]);
    }
    /* (3) a save that does not capture (SONG / NAME: lnp_put_hdr) of song 0: the record exactly as the contract says;
     * the bank's other records untouched (a bank mixes v4 and v5) */
    {
        uint32_t k = QS[0].slot, j, other = 0;
        const lnp_csong_t *c;
        lnp_load_now(k), frames(4);
        lnp_put_hdr(k);
        c = lnp_csong(k);
        CHECK(c && c->ver == 5u && cmp_v5((const lnp_c5song_t *)c, &exp[0], 0, why, sizeof why), "V5_SAVE_HDR_EXACT",
              "'%s' saved by SONG/NAME: %s", QS[0].name, c && c->ver == 5u ? why : "not v5");
        for (j = 0; j < NQS; j++)
            if (j && QS[j].slot / LNP_PER_BANK == k / LNP_PER_BANK && memcmp(lnp_csong(QS[j].slot), raw4[j], sizeof raw4[j]))
                other++, fail("V5_MIXED_BANK", "'%s' (v4, same bank) changed when '%s' was saved", QS[j].name, QS[0].name);
        if (!other)
            ok("V5_MIXED_BANK");
        CHECK(lnp_used(k) && lnp_used(QS[5].slot) && lnp_csong(QS[5].slot)->ver == 4u, "V5_MIXED_BANK_BOTH_PLAY",
              "the bank's v5 and v4 songs not both used");
        lnp_load_now(QS[5].slot), frames(4);
        lnp_load_now(k), frames(4);
        CHECK(lnp_cur == k, "V5_MIXED_BANK_LOADS", "the v5 song does not load");
    }
    /* (4) the no-drums v4 song saved without capture: the record's default drums (kit 1, defaults) */
    {
        uint32_t k = QS[QS_NODR].slot;
        const lnp_csong_t *c;
        lnp_load_now(QS[0].slot), frames(4);                /* (a song with drums before it) */
        lnp_load_now(k), frames(4);
        lnp_put_hdr(k);
        c = lnp_csong(k);
        CHECK(c && c->ver == 5u && cmp_v5((const lnp_c5song_t *)c, &exp[QS_NODR], 0, why, sizeof why),
              "V5_SAVE_HDR_NODRUMS", "'%s' saved by SONG/NAME: %s", QS[QS_NODR].name, c && c->ver == 5u ? why : "not v5");
    }
    /* (5) SAVE (capture) of each other v4 song: the contract's record (the drums: kit, level, pan, mute, sends) */
    bad = 0;
    for (i = 1; i < NQS; i++) {
        uint32_t k = QS[i].slot, s0 = i == QS_NODR;
        const lnp_csong_t *c;
        lnp_scn_t after[LNP_SCN];
        if (s0)
            continue;
        lnp_load_now(QS[0].slot), frames(4);                /* (another song's drums before: kit 3) */
        lnp_load_now(k), frames(4);
        lnp_put(k, 1);
        fm1_ms += 3000, frames(4);
        c = lnp_csong(k);
        if (!c || c->ver != 5u || !cmp_v5((const lnp_c5song_t *)c, &exp[i], 1, why, sizeof why)) {
            bad++;
            fail("V5_SAVE_FROM_V4", "'%s' SAVE: %s", QS[i].name, c && c->ver == 5u ? why : "not v5");
        }
        memcpy(after, lnp_setobj_xip->scn[k], sizeof after);
        if (memcmp(&after[1], &sc1[i][1], sizeof after - sizeof after[0]))
            fail("V5_PARTS_2_8_KEPT", "'%s': PART 2..8 changed by a SAVE (contract 6b: kept byte for byte)", QS[i].name);
        else if (after[0].drum != sc1[i][0].drum || after[0].dry != sc1[i][0].dry || after[0].col != sc1[i][0].col ||
                 memcmp(after[0].arp, sc1[i][0].arp, sizeof after[0].arp) || after[0].snd[1] != sc1[i][0].snd[1] ||
                 after[0].snd[2] != sc1[i][0].snd[2])
            fail("V5_PART1_KEPT", "'%s': PART 1 drum %02x dry %02x col %02x snd %u %u %u (was %02x %02x %02x %u %u %u)",
                 QS[i].name, after[0].drum, after[0].dry, after[0].col, after[0].snd[0], after[0].snd[1], after[0].snd[2],
                 sc1[i][0].drum, sc1[i][0].dry, sc1[i][0].col, sc1[i][0].snd[0], sc1[i][0].snd[1], sc1[i][0].snd[2]);
        else {
            char t[32];
            snprintf(t, sizeof t, "V5_PARTS_KEPT_%u", i);
            ok(t);
        }
    }
    if (!bad)
        ok("V5_SAVE_FROM_V4");
    /* (6) SAVE (capture) of the v4 song without drums, after a song with drums: contract "no drums: factory kit 1,
     * default values" (lnp_c4_w: the drum track keeps the kit it has, a save captures it) */
    {
        uint32_t k = QS[QS_NODR].slot;
        lnp_c5song_t e = exp[QS_NODR];
        const lnp_csong_t *c;
        static uint8_t keep[sizeof nor];
        memcpy(keep, nor, sizeof nor);
        boot_from(flash_v4);                              /* (again from the v4 flash: the song v4 once more) */
        lnp_load_now(QS[0].slot), frames(4);
        lnp_load_now(k), frames(4);
        lnp_put(k, 1);
        c = lnp_csong(k);
        CHECK(c && c->ver == 5u && cmp_v5((const lnp_c5song_t *)c, &e, 1, why, sizeof why), "V5_SAVE_NODRUMS_DEFAULT",
              "'%s' (v4, no drums) loaded after '%s' and SAVEd: %s", QS[QS_NODR].name, QS[0].name,
              c && c->ver == 5u ? why : "not v5");
        boot_from(keep);
    }
    /* (7) after the saves: power on again, each song (now v5) plays as before */
    {
        static uint8_t keep[sizeof nor];
        memcpy(keep, nor, sizeof nor);
        boot_from(keep);
        v5_songs = 0;
        bad = 0;
        for (i = 0; i < NQS; i++) {
            const lnp_csong_t *c = lnp_csong(QS[i].slot);
            if (!c || c->ver != 5u)
                bad++, fail("V5_SAVED_ALL", "'%s' ver %d after its save", QS[i].name, c ? c->ver : -1);
        }
        if (!bad)
            ok("V5_SAVED_ALL");
        dr_each("V5SAVED");
        snprintf(p, sizeof p, "%s/%s_v5saved.fp", dir, BRD), snprintf(q, sizeof q, "%s/%s_v5saved.nfp", dir, BRD);
        fp_write(p, q);
    }
    (void)n;
}
/* a v5 bank of this unit, one record changed: BK_PUT must refuse it (rc 2) or take it (rule says so) */
static uint8_t bank0[LNP_BANK_LEN], bank1[LNP_BANK_LEN];
static void bk_case(const char *id, uint32_t k, int want_ok, void (*mut)(lnp_c5song_t *))
{
    uint32_t b = k / LNP_PER_BANK, rc;
    uint8_t before[LNP_BANK_LEN];
    memcpy(bank1, bank0, sizeof bank1);
    mut((lnp_c5song_t *)&((lnp_csong_t *)bank1)[k % LNP_PER_BANK]);
    memcpy(before, lnp_bank_xip[b], sizeof before);
    rc = bk_put(LNP_BK_SET + 1u + b, bank1, LNP_BANK_LEN);
    frames(2);
    if (want_ok)
        CHECK(rc == 0u, id, "BK_PUT rc %u (want 0: the contract takes it)", rc);
    else
        CHECK(rc == 2u && !memcmp(before, lnp_bank_xip[b], sizeof before), id, "BK_PUT rc %u (want 2: refused), bank %s",
              rc, memcmp(before, lnp_bank_xip[b], sizeof before) ? "CHANGED" : "unchanged");
    if (rc == 0u && memcmp(lnp_bank_xip[b], bank0, sizeof bank0))   /* (back as it was) */
        bk_put(LNP_BK_SET + 1u + b, bank0, LNP_BANK_LEN), frames(2);
}
/* the song under test: QS[1] (bank 0, slot 9): places 1..16 but 7 (empty), layer 3 <-> 13, arps on 2 and 11 */
#define CK_SLOT 9u
static void m_fbits(lnp_c5song_t *s) { s->pl[0].f |= 0x04u; }
static void m_fbit5(lnp_c5song_t *s) { s->pl[0].f |= 0x20u; }
static void m_kind2(lnp_c5song_t *s) { s->pl[0].f = (uint8_t)((s->pl[0].f & ~3u) | 2u); }
static void m_kind3(lnp_c5song_t *s) { s->pl[0].f = (uint8_t)((s->pl[0].f & ~3u) | 3u); }
static void m_user0(lnp_c5song_t *s) { s->pl[0].rhi = 0x80u, s->pl[0].rlo = 0; }
static void m_userbig(lnp_c5song_t *s) { uint32_t r = 0x8000u | (UP_SLOTS_ANY + 1u); s->pl[0].rlo = (uint8_t)r, s->pl[0].rhi = (uint8_t)(r >> 8); }
static void m_usermax(lnp_c5song_t *s) { uint32_t r = 0x8000u | UP_SLOTS_ANY; s->pl[0].rlo = (uint8_t)r, s->pl[0].rhi = (uint8_t)(r >> 8); }
static void m_lv128(lnp_c5song_t *s) { s->pl[0].level = 128; }
static void m_lv254(lnp_c5song_t *s) { s->pl[0].level = 254; }
static void m_lvown(lnp_c5song_t *s) { s->pl[0].level = 0xFFu; }
static void m_lv127(lnp_c5song_t *s) { s->pl[0].level = 127; }
static void m_pan65(lnp_c5song_t *s) { s->pl[0].pan = -65; }
static void m_pan64(lnp_c5song_t *s) { s->pl[0].pan = 64; }
static void m_panown(lnp_c5song_t *s) { s->pl[0].pan = -128; }
static void m_panends(lnp_c5song_t *s) { s->pl[0].pan = -64, s->pl[1].pan = 63; }
static void m_pat25(lnp_c5song_t *s) { s->pl[0].pat = 25; }
static void m_pat24(lnp_c5song_t *s) { s->pl[0].pat = 24; }
static void m_lyself(lnp_c5song_t *s) { s->pl[0].layer = 1; }
static void m_lyonce(lnp_c5song_t *s) { s->pl[0].layer = 2; }             /* (place 2's layer 0: not mutual) */
static void m_lyempty(lnp_c5song_t *s) { s->pl[0].layer = 7, s->pl[6].layer = 1; }   /* (place 7 empty) */
static void m_ly17(lnp_c5song_t *s) { s->pl[0].layer = 17; }
static void m_lyonempty(lnp_c5song_t *s) { s->pl[6].layer = 1; }         /* (an empty place naming a partner) */
static void m_lychain(lnp_c5song_t *s) { s->pl[0].layer = 3; }           /* (3 <-> 13 already: 1 -> 3 one way) */
static void m_lyok(lnp_c5song_t *s) { s->pl[0].layer = 2, s->pl[1].layer = 1; }
static void m_arpdup(lnp_c5song_t *s) { memcpy(s->arp[2], s->arp[0], sizeof s->arp[0]); }
static void m_arpempty(lnp_c5song_t *s) { memcpy(s->arp[2], s->arp[0], sizeof s->arp[0]); s->arp[2][0] = 7; }
static void m_arp17(lnp_c5song_t *s) { memcpy(s->arp[2], s->arp[0], sizeof s->arp[0]); s->arp[2][0] = 17; }
static void m_arpok(lnp_c5song_t *s) { memcpy(s->arp[2], s->arp[0], sizeof s->arp[0]); s->arp[2][0] = 4; }
static void m_arpmode(lnp_c5song_t *s) { memcpy(s->arp[2], s->arp[0], sizeof s->arp[0]); s->arp[2][0] = 4; s->arp[2][1] = 3; }
static void m_enggone(lnp_c5song_t *s) { s->pl[3].rhi = (uint8_t)NENGINES, s->pl[3].rlo = 2; }
static void run_checks(void)
{
    uint32_t b = CK_SLOT / LNP_PER_BANK;
    v5_songs = 1;
    make_all();
    fm1_ms += 3000, frames(10);
    if (bk_list() <= 0 || bk_get(LNP_BK_SET + 1u + b, bank0, LNP_BANK_LEN) != LNP_BANK_LEN) {
        fail("CK_BK_GET", "bank %u", b);
        return;
    }
    {
        const lnp_c5song_t *s = (const lnp_c5song_t *)&((const lnp_csong_t *)bank0)[CK_SLOT % LNP_PER_BANK];
        if (s->ver != 5u || (s->pl[6].f & 3u) || !(s->pl[0].f & 1u) || s->pl[2].layer != 13u || s->arp[0][0] != 2u) {
            fail("CK_HARNESS", "song %u not as made (ver %u pl7 f %02x layer3 %u arp0 %u)", CK_SLOT + 1, s->ver,
                 s->pl[6].f, s->pl[2].layer, s->arp[0][0]);
            return;
        }
    }
    bk_case("CK_SAME_BANK_OK", CK_SLOT, 1, m_lvown);
    bk_case("CK_F_BITS_2_5_REFUSED", CK_SLOT, 0, m_fbits);
    bk_case("CK_F_BIT5_REFUSED", CK_SLOT, 0, m_fbit5);
    bk_case("CK_KIND2_REFUSED", CK_SLOT, 0, m_kind2);
    bk_case("CK_KIND3_REFUSED", CK_SLOT, 0, m_kind3);
    bk_case("CK_USER_SLOT0_REFUSED", CK_SLOT, 0, m_user0);
    bk_case("CK_USER_PAST_ANY_REFUSED", CK_SLOT, 0, m_userbig);
    bk_case("CK_USER_ANY_OK", CK_SLOT, 1, m_usermax);
    bk_case("CK_LEVEL128_REFUSED", CK_SLOT, 0, m_lv128);
    bk_case("CK_LEVEL254_REFUSED", CK_SLOT, 0, m_lv254);
    bk_case("CK_LEVEL127_OK", CK_SLOT, 1, m_lv127);
    bk_case("CK_PAN_M65_REFUSED", CK_SLOT, 0, m_pan65);
    bk_case("CK_PAN_64_REFUSED", CK_SLOT, 0, m_pan64);
    bk_case("CK_PAN_OWN_OK", CK_SLOT, 1, m_panown);
    bk_case("CK_PAN_ENDS_OK", CK_SLOT, 1, m_panends);
    bk_case("CK_PAT25_REFUSED", CK_SLOT, 0, m_pat25);
    bk_case("CK_PAT24_OK", CK_SLOT, 1, m_pat24);
    bk_case("CK_LAYER_SELF_REFUSED", CK_SLOT, 0, m_lyself);
    bk_case("CK_LAYER_NOT_MUTUAL_REFUSED", CK_SLOT, 0, m_lyonce);
    bk_case("CK_LAYER_EMPTY_PARTNER_REFUSED", CK_SLOT, 0, m_lyempty);
    bk_case("CK_LAYER_17_REFUSED", CK_SLOT, 0, m_ly17);
    bk_case("CK_LAYER_CHAIN_REFUSED", CK_SLOT, 0, m_lychain);
    bk_case("CK_LAYER_ON_EMPTY_REFUSED", CK_SLOT, 0, m_lyonempty);
    bk_case("CK_LAYER_MUTUAL_OK", CK_SLOT, 1, m_lyok);
    bk_case("CK_ARP_TWICE_REFUSED", CK_SLOT, 0, m_arpdup);
    bk_case("CK_ARP_EMPTY_PLACE_REFUSED", CK_SLOT, 0, m_arpempty);
    bk_case("CK_ARP_17_REFUSED", CK_SLOT, 0, m_arp17);
    bk_case("CK_ARP_NEW_OK", CK_SLOT, 1, m_arpok);
    {   /* (not in the contract's list: an arp[] slot whose mode byte is not PAT) */
        uint32_t rc;
        memcpy(bank1, bank0, sizeof bank1);
        m_arpmode((lnp_c5song_t *)&((lnp_csong_t *)bank1)[CK_SLOT % LNP_PER_BANK]);
        rc = bk_put(LNP_BK_SET + 1u + b, bank1, LNP_BANK_LEN), frames(2);
        printf("INFO CK_ARP_MODE_NOT_PAT: an arp[] slot whose P_AMODE byte is not PAT (15): BK_PUT rc %u (the contract "
               "lists no such rule; lnp_bk_ok5 refuses it)\n", rc);
        if (!rc)
            bk_put(LNP_BK_SET + 1u + b, bank0, LNP_BANK_LEN), frames(2);
    }
    {   /* an engine this build lacks (>= NENGINES): taken, and it plays (contract: "plays INIT") */
        uint32_t rc, t;
        const lnp_c5song_t *s;
        memcpy(bank1, bank0, sizeof bank1);
        m_enggone((lnp_c5song_t *)&((lnp_csong_t *)bank1)[CK_SLOT % LNP_PER_BANK]);
        rc = bk_put(LNP_BK_SET + 1u + b, bank1, LNP_BANK_LEN), frames(2);
        CHECK(rc == 0u, "CK_ENGINE_GONE_TAKEN", "BK_PUT of a place with engine %u (NENGINES %u): rc %u (want 0)", NENGINES,
              NENGINES, rc);
        s = (const lnp_c5song_t *)lnp_csong(CK_SLOT);
        printf("INFO CK_ENGINE_GONE: stored as ref %04x (engine %u preset %u)\n", s->pl[3].rlo | s->pl[3].rhi << 8,
               s->pl[3].rhi & 0x7Fu, s->pl[3].rlo);
        lnp_load_now(CK_SLOT), frames(4);
        lnp_play_place(3), frames(2);
        t = lnp_place_trk(3);
        CHECK(lnp_place == 3u && t < NPART && trk[t].eng_req < NENGINES &&
              trk[t].preset == eng_init_pi(trk[t].eng_req), "CK_ENGINE_GONE_PLAYS_INIT",
              "place 4 (engine %u): chosen %d, player %d, engine %u preset %u (want an INIT)", NENGINES,
              lnp_place == LNP_NONE ? -1 : lnp_place + 1, (int)t, t < NPART ? trk[t].eng_req : 0u,
              t < NPART ? trk[t].preset : 0u);
        bk_put(LNP_BK_SET + 1u + b, bank0, LNP_BANK_LEN), frames(2);
    }
    /* a malformed v5 record in flash (another build wrote it, a bit gone): played as far as it is sane */
    {
        lnp_c5song_t *s;
        const lnp_song_t *w;
        uint32_t n, bad = 0, t;
        memcpy(bank1, bank0, sizeof bank1);
        s = (lnp_c5song_t *)&((lnp_csong_t *)bank1)[CK_SLOT % LNP_PER_BANK];
        s->pl[0].layer = 2;                              /* not mutual */
        s->pl[2].layer = 3;                              /* itself (was 13 <-> 3) */
        s->pl[1].f |= 0x24u;                             /* bits not used */
        s->pl[3].level = 200, s->pl[4].pan = 100, s->pl[5].pat = 30;
        s->pl[7].f = (uint8_t)((s->pl[7].f & ~3u) | 2u);  /* kind 2 */
        s->pl[8].rhi = (uint8_t)NENGINES, s->pl[8].rlo = 1;   /* an engine this build lacks */
        s->pl[9].f = (uint8_t)((s->pl[9].f & ~3u) | 3u);  /* kind 3 */
        s->pl[11].rhi = 0x80u | (uint8_t)((UP_SLOTS_ANY + 5u) >> 8), s->pl[11].rlo = (uint8_t)(UP_SLOTS_ANY + 5u);
        memcpy(s->arp[2], s->arp[0], sizeof s->arp[0]);  /* place 2 twice */
        memcpy(s->arp[3], s->arp[0], sizeof s->arp[0]), s->arp[3][0] = 7;   /* an empty place */
        memcpy(s->arp[4], s->arp[0], sizeof s->arp[0]), s->arp[4][0] = 40;  /* past 16 */
        s->dkit = 250;
        st_save(OBJ_SONG0 + b, bank1, LNP_BANK_LEN);
        lnp_bank_find(b);
        CHECK(lnp_used(CK_SLOT), "CK_FLASH_BAD_USED", "the malformed record is not shown at all");
        lnp_load_now(CK_SLOT), frames(6);
        w = lnp_song(CK_SLOT);
        if (w->layer[0] || w->layer[1] || w->layer[2])
            bad++, fail("CK_FLASH_BAD_LAYER", "layers kept: %u %u %u (want 0 0 0: not mutual / itself)", w->layer[0],
                        w->layer[1], w->layer[2]);
        if (w->layer[12])
            bad++, fail("CK_FLASH_BAD_LAYER", "place 13's layer %u kept, its partner (3) names itself", w->layer[12]);
        if (w->snd[7].kind != LNP_SND_EMPTY || w->snd[9].kind != LNP_SND_EMPTY)
            bad++, fail("CK_FLASH_BAD_KIND", "places of kind 2 / 3: %u %u (want empty)", w->snd[7].kind, w->snd[9].kind);
        if (w->pref[5] != 0u)
            bad++, fail("CK_FLASH_BAD_PAT", "pattern 30 read as %u (want 0)", w->pref[5]);
        if (LNP_SP(&w->snd[3], P_LEVEL) != LNP_LV5_OWN)
            bad++, fail("CK_FLASH_BAD_LEVEL", "level 200 read as %d (want own)", (int)LNP_SP(&w->snd[3], P_LEVEL));
        for (n = 0; n < LNP_SNDS; n++) {                 /* every sane place plays; values in range */
            if (lnp_snd_kind(w, n) != LNP_SND_PART)
                continue;
            lnp_play_place(n), frames(2);
            t = lnp_place_trk(n);
            if (t >= NPART || lnp_place != n || trk[t].p[P_LEVEL] < TP[P_LEVEL].min || trk[t].p[P_LEVEL] > TP[P_LEVEL].max ||
                trk[t].p[P_PAN] < TP[P_PAN].min || trk[t].p[P_PAN] > TP[P_PAN].max) {
                bad++;
                fail("CK_FLASH_BAD_PLAYS", "place %u: player %d chosen %d level %d pan %d", n + 1, (int)t,
                     lnp_place == LNP_NONE ? -1 : lnp_place + 1, t < NPART ? trk[t].p[P_LEVEL] : 0,
                     t < NPART ? trk[t].p[P_PAN] : 0);
            }
        }
        if (LNP_SP(&w->snd[1], P_AMODE) != LNP_AM_PAT)
            bad++, fail("CK_FLASH_BAD_ARP", "place 2's arp (its first slot) lost: amode %d", (int)LNP_SP(&w->snd[1], P_AMODE));
        if (TDRUM->p[P_E0] < DRUM_KIT_DESC.min || TDRUM->p[P_E0] > DRUM_KIT_DESC.max)
            bad++, fail("CK_FLASH_BAD_KIT", "kit 250 played as %d", TDRUM->p[P_E0]);
        printf("INFO CK_FLASH_BAD: %u sounds in the list (place 9: engine %u, this build %u engines: %s; place 12: USER "
               "slot %u past this unit's: %s)\n", lnp_nsounds(), NENGINES, NENGINES,
               lnp_list_pos(8) == LNP_NONE ? "left out of the list" : "in the list",
               UP_SLOTS_ANY + 4u, lnp_list_pos(11) == LNP_NONE ? "left out" : "in the list");
        CHECK(lnp_list_pos(8) != LNP_NONE, "CK_FLASH_ENGINE_GONE_PLAYS", "a place whose factory engine (%u) this build "
              "lacks, read from flash: not in the list, it does not play (contract 6: \"is NOT rejected: it plays "
              "INIT\"; BK_PUT turns it into PHYS INIT, the flash path lnp_snd_kind / lnp_sound_put drop it)", NENGINES);
        if (!bad)
            ok("CK_FLASH_BAD_SANE");
        {   /* the same song SAVEd on the unit, then its bank backed up and restored (BK_GET, BK_PUT): taken back */
            uint32_t rc = 99, i, why = 0;
            const lnp_c5song_t *v;
            lnp_put(CK_SLOT, 1);
            fm1_ms += 3000, frames(6);
            v = (const lnp_c5song_t *)lnp_csong(CK_SLOT);
            for (i = 0; i < LNP_SNDS; i++) {
                uint32_t r = (uint32_t)v->pl[i].rlo | (uint32_t)v->pl[i].rhi << 8;
                if ((v->pl[i].f & 3u) == 1u && (r & 0x8000u) && (r & 0x7FFFu) > UP_SLOTS_ANY)
                    printf("INFO CK_FLASH_BAD saved: place %u keeps USER slot+1 %u (> UP_SLOTS_ANY %u)\n", i + 1,
                           r & 0x7FFFu, UP_SLOTS_ANY), why |= 1u;
                if ((v->pl[i].f & 3u) == 1u && !(r & 0x8000u) && ((r >> 8) & 0x7Fu) >= NENGINES)
                    printf("INFO CK_FLASH_BAD saved: place %u keeps engine %u\n", i + 1, (r >> 8) & 0x7Fu), why |= 2u;
                if (v->pl[i].layer || (v->pl[i].f & ~0xC3u) || (v->pl[i].level > 127u && v->pl[i].level != 0xFFu) || v->pl[i].pat > 24u)
                    printf("INFO CK_FLASH_BAD saved: place %u f %02x level %u pat %u layer %u\n", i + 1, v->pl[i].f,
                           v->pl[i].level, v->pl[i].pat, v->pl[i].layer), why |= 4u;
            }
            bk_list();
            if (bk_get(LNP_BK_SET + 1u + b, bank1, LNP_BANK_LEN) == LNP_BANK_LEN)
                rc = bk_put(LNP_BK_SET + 1u + b, bank1, LNP_BANK_LEN), frames(2);
            CHECK(rc == 0u, "CK_FLASH_BAD_SAVED_RESTORES", "the malformed song SAVEd on the unit: its bank's backup is "
                  "refused by BK_PUT (rc %u)%s: lnp_w_c5 writes back a USER reference past UP_SLOTS_ANY that lnp_c5_w read "
                  "as it was, and lnp_bk_ok5 refuses the bank (all its 14 songs)", rc,
                  why & 1u ? " (a USER slot past UP_SLOTS_ANY kept)" : "");
        }
    }
}
#endif /* V20 */

/* ------------------------------------------------------------------ today */
static int run_today(const char *dir)
{
    char p[512], q[512];
    uint32_t i;
    v5_songs = V20;
    grv_hashes();
    make_all();
    for (i = 0; i < NQS; i++)
        CHECK(lnp_used(QS[i].slot), "MAKE_STORED", "song %u not stored", QS[i].slot + 1);
#if !V20
    {   /* the drum place in the record: 4, 7, 2, none */
        uint32_t bad = 0;
        for (i = 0; i < NQS; i++) {
            const lnp_csong_t *c = lnp_csong(QS[i].slot);
            int want = QS[i].dplace < 0 ? 0xFF : QS[i].dplace;
            if (!c || c->drum != want)
                bad++, fail("DR_PLACE_FIELD", "'%s': drum field %d (want %d)", QS[i].name, c ? c->drum : -1, want);
        }
        if (!bad)
            ok("DR_PLACE_FIELD");
    }
#else
    {
        uint32_t bad = 0;
        for (i = 0; i < NQS; i++) {
            const lnp_csong_t *c = lnp_csong(QS[i].slot);
            if (!c || c->ver != 5u)
                bad++, fail("V5_MADE", "'%s' ver %d", QS[i].name, c ? c->ver : -1);
        }
        if (!bad)
            ok("V5_MADE");
    }
    {   /* the list: holes skipped, the sound chosen at load; a PART 1 naming an empty place: the first sound */
        const qa_song_t *q0 = &QS[0];
        uint32_t n, c = 0;
        lnp_load_now(q0->slot), frames(4);
        for (n = 0; n < LNP_SNDS; n++)
            c += (uint32_t)v5_has(q0, n);
        CHECK(lnp_nsounds() == c && lnp_place_of(3) == 4u && lnp_list_pos((uint32_t)q0->dplace) == LNP_NONE &&
              lnp_place == 0u, "V5_LIST", "'%s': %u sounds (want %u), 4th = place %u (want 5), place 4 at %u, chosen %u",
              q0->name, lnp_nsounds(), c, lnp_place_of(3) + 1u, lnp_list_pos((uint32_t)q0->dplace), lnp_place);
        lnp_scn[0].snd[0] = (uint8_t)q0->dplace;         /* (PART 1 on an empty place) */
        lnp_set_touch(), lnp_set_save();
        lnp_load_now(QS[1].slot), frames(4);
        lnp_load_now(q0->slot), frames(4);
        CHECK(lnp_place == 0u, "V5_SND_ON_EMPTY_PLACE", "PART 1 on empty place 4: the chosen sound %d (want 1)",
              lnp_place == LNP_NONE ? -1 : lnp_place + 1);
        lnp_scn[0].snd[0] = 0;
        lnp_set_touch(), lnp_set_save();
        lnp_load_now(q0->slot), frames(4);
        CHECK(lnp_place_layer(0) == 9u && lnp_place_layer(9) == 0u && __builtin_popcount(lnp_link & 7u) == 2,
              "V5_LAYER_PLAYS", "'%s' place 1's layer %u (want 10), place 10's %u, players %02x", q0->name,
              lnp_place_layer(0) + 1u, lnp_place_layer(9) + 1u, lnp_link);
    }
#endif
    dr_each("MADE");
    mix_17("MADE");
    pairs(GO_STAGE);
    pairs(GO_STAGE_PLAY);
    pairs(GO_SHOW);
    pairs(GO_SHOW_PC);
    dr_save_paths();
    dr_leftover();
    mix_saved();
    dr_each("AFTER_EDITS");
    mix_17("AFTER_EDITS");
    snprintf(p, sizeof p, "%s/%s.fp", dir, BRD), snprintf(q, sizeof q, "%s/%s.nfp", dir, BRD);
    fp_write(p, q);
    snprintf(p, sizeof p, "%s/%s.bk", dir, BRD);
    save_backup(p);
    snprintf(p, sizeof p, "%s/%s.img", dir, BRD);
    img_write(p);
    {   /* a power-on with this flash, in this process: the same drums */
        static uint8_t keep[sizeof nor];
        uint32_t p0 = fl_progs, e0 = fl_erases;
        memcpy(keep, nor, sizeof nor);
        boot_from(keep);
        CHECK(fl_progs == p0 && fl_erases == e0 && !memcmp(keep, nor, sizeof nor), "BOOT_NO_WRITE",
              "the power-on wrote %u programs %u erases", fl_progs - p0, fl_erases - e0);
        dr_each("REBOOT");
        mix_17("REBOOT");
        pairs(GO_STAGE);
    }
    cap_table();
    return 0;
}

#if !V20
/* 1.4.4 with 2.0's flash (v4 and v5 records): the v5 songs empty, their bytes untouched, also when 1.4.4 saves a song
 * of the same bank */
static void run_down(const char *imgp, const char *dir)
{
    static uint8_t img[sizeof nor];
    uint8_t v5raw[LNP_SONGS][sizeof(lnp_csong_t)];
    uint8_t is5[LNP_SONGS];
    uint32_t k, n5 = 0, shown = 0, b, saved = LNP_NONE, bad = 0;
    char p[600], q[600];
    if (!img_read(imgp, img)) { printf("datos: no image %s\n", imgp); exit(2); }
    grv_hashes();
    boot_from(img);
    for (k = 0; k < LNP_SONGS; k++) {
        const lnp_csong_t *c = lnp_csong(k);
        is5[k] = c && c->used == LNP_USED && c->ver == 5u;
        if (is5[k]) {
            memcpy(v5raw[k], c, sizeof v5raw[k]);
            n5++;
            shown += (uint32_t)lnp_used(k);
        }
    }
    printf("INFO 1.4.4 powered on with 2.0's flash: %u v5 songs, %u of them shown\n", n5, shown);
    CHECK(n5 > 0, "DOWN_HAS_V5", "the 2.0 flash has no v5 song: nothing measured");
    CHECK(!shown, "DOWN_V5_EMPTY", "1.4.4 shows %u v5 songs as songs", shown);
    for (b = 0; b < LNP_BANKS && saved == LNP_NONE; b++)  /* (a v4 song in a bank with a v5 one: saved on 1.4.4) */
        for (k = b * LNP_PER_BANK; k < (b + 1u) * LNP_PER_BANK && k < LNP_SONGS; k++) {
            uint32_t j, has5 = 0;
            for (j = b * LNP_PER_BANK; j < (b + 1u) * LNP_PER_BANK && j < LNP_SONGS; j++)
                has5 |= is5[j];
            if (has5 && lnp_used(k)) {
                saved = k;
                break;
            }
        }
    if (saved != LNP_NONE) {
        lnp_load_now(saved), frames(6);
        lnp_put(saved, 1);
        fm1_ms += 3000, frames(6);
        printf("INFO 1.4.4 saved song %u (v4) in a bank with v5 songs\n", saved + 1);
    }
    for (k = 0; k < LNP_SONGS; k++)
        if (is5[k] && (!lnp_csong(k) || memcmp(lnp_csong(k), v5raw[k], sizeof v5raw[k])))
            bad++, fail("DOWN_V5_BYTES_KEPT", "song %u (v5): its bytes changed on 1.4.4", k + 1);
    if (!bad)
        ok("DOWN_V5_BYTES_KEPT");
    snprintf(p, sizeof p, "%s/down.fp", dir), snprintf(q, sizeof q, "%s/down.nfp", dir);
    fp_write(p, q);
    snprintf(p, sizeof p, "%s/down.img", dir);
    img_write(p);
}
#endif

int main(int argc, char **argv)
{
    quick = getenv("QUICK") && atoi(getenv("QUICK"));
    if (argc >= 2 && !strcmp(argv[1], "cap")) {
        cap_table();
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "today")) {
        harness_init();
        frames(60);
        song.playing = 0;
        run_today(argv[2]);
    } else if (argc == 5 && !strcmp(argv[1], "boot")) {
        uint32_t p0, e0;
        if (!img_read(argv[2], img_buf)) { printf("datos: no image %s\n", argv[2]); return 2; }
        grv_hashes();
        v5_songs = V20;
        p0 = fl_progs, e0 = fl_erases;
        boot_from(img_buf);
        CHECK(fl_progs == p0 && fl_erases == e0, "BOOT_NO_WRITE", "the power-on wrote %u programs %u erases",
              fl_progs - p0, fl_erases - e0);
        dr_each("BOOT");
        mix_17("BOOT");
        fp_write(argv[3], argv[4]);
    } else if (argc == 5 && !strcmp(argv[1], "take")) {
        harness_init();
        frames(60);
        song.playing = 0;
        grv_hashes();
        take_backup(argv[2]);
        v5_songs = V20;
        if (!bk_v5_refused) {
            dr_each("TAKE");
            mix_17("TAKE");
        }
        fp_write(argv[3], argv[4]);
    } else if (argc == 6 && !strcmp(argv[1], "retake")) {   /* a fresh unit takes a backup, then gives its own */
        harness_init();
        frames(60);
        song.playing = 0;
        grv_hashes();
        take_backup(argv[2]);
        v5_songs = V20;
        dr_each("RETAKE");
        fp_write(argv[4], argv[5]);
        save_backup(argv[3]);
#if V20
    } else if (argc == 4 && !strcmp(argv[1], "v4boot")) {
        char p[600];
        uint32_t p0, e0, k, v4n = 0;
        if (!img_read(argv[2], flash_v4)) { printf("datos: no image %s\n", argv[2]); return 2; }
        p0 = fl_progs, e0 = fl_erases;
        boot_from(flash_v4);
        CHECK(fl_progs == p0 && fl_erases == e0 && !memcmp(nor, flash_v4, sizeof nor), "V4_BOOT_NO_WRITE",
              "2.0 powered on with 1.4.4's flash wrote: %u programs, %u erases, flash %s", fl_progs - p0, fl_erases - e0,
              memcmp(nor, flash_v4, sizeof nor) ? "CHANGED" : "the same");
        for (k = 0; k < LNP_SONGS; k++)
            v4n += lnp_csong(k) && lnp_csong(k)->used == LNP_USED && lnp_csong(k)->ver == 4u;
        printf("INFO v4 songs in the flash: %u\n", v4n);
        {
            uint32_t i;
            p0 = fl_progs, e0 = fl_erases;
            for (i = 0; i < NQS; i++)
                lnp_load_now(QS[i].slot), frames(6);
            CHECK(fl_progs == p0 && fl_erases == e0, "V4_LOAD_NO_WRITE", "loading the v4 songs wrote %u programs %u "
                  "erases", fl_progs - p0, fl_erases - e0);
            boot_from(flash_v4);
        }
        snprintf(p, sizeof p, "%s/%s_v4.img", argv[3], BRD);
        img_write(p);
        v4_suite("V4BOOT", argv[3]);
        snprintf(p, sizeof p, "%s/%s_v5mix.img", argv[3], BRD);   /* (v5 and v4 records: for 1.4.4's down) */
        {
            static uint8_t keep[sizeof nor];
            memcpy(keep, nor, sizeof nor);
            boot_from(flash_v4);                          /* (only songs 3 and 16 saved: banks mixed) */
            lnp_load_now(QS[0].slot), frames(4), lnp_put_hdr(QS[0].slot);
            lnp_load_now(QS[2].slot), frames(4), lnp_put(QS[2].slot, 1);
            fm1_ms += 3000, frames(6);
            img_write(p);
            snprintf(p, sizeof p, "%s/%s_v5mix.bk", argv[3], BRD);
            save_backup(p);
            memcpy(nor, keep, sizeof nor);
        }
    } else if (argc == 4 && !strcmp(argv[1], "v4take")) {
        char p[600];
        uint32_t i, b, bad = 0;
        FILE *f;
        harness_init();
        frames(60);
        song.playing = 0;
        take_backup(argv[2]);
        f = fopen(argv[2], "rb");                         /* (the backup's banks: kept as v4, byte for byte) */
        if (f) {
            uint32_t id, len;
            static uint8_t o[32768];
            while (fread(&id, 4, 1, f) == 1 && fread(&len, 4, 1, f) == 1 && len <= sizeof o && fread(o, 1, len, f) == len)
                if (id > LNP_BK_SET && id <= LNP_BK_SET + LNP_BANKS) {
                    b = id - LNP_BK_SET - 1u;
                    if (!lnp_bank_xip[b] || len != LNP_BANK_LEN || memcmp(lnp_bank_xip[b], o, len))
                        bad++, fail("V5_BKPUT_V4_KEPT", "bank %u: not stored byte for byte (a v4 bank is kept v4)", b);
                }
            fclose(f);
        }
        for (i = 0; i < NQS; i++)
            if (!lnp_csong(QS[i].slot) || lnp_csong(QS[i].slot)->ver != 4u)
                bad++, fail("V5_BKPUT_V4_KEPT", "'%s' not v4 after BK_PUT", QS[i].name);
        if (!bad)
            ok("V5_BKPUT_V4_KEPT");
        memcpy(flash_v4, nor, sizeof nor);
        snprintf(p, sizeof p, "%s/%s_v4take.bk", argv[3], BRD);   /* (its backup before any save: v4, for 1.4.4) */
        save_backup(p);
        v4_suite("V4TAKE", argv[3]);
    } else if (argc == 2 && !strcmp(argv[1], "checks")) {
        harness_init();
        frames(60);
        song.playing = 0;
        grv_hashes();
        run_checks();
#else
    } else if (argc == 4 && !strcmp(argv[1], "down")) {
        run_down(argv[2], argv[3]);
#endif
    } else {
        printf("usage: datos_test today DIR | boot IMG FP NFP | take BK FP NFP | retake BK BK_OUT FP NFP | cap%s\n",
               V20 ? " | v4boot IMG4 DIR | v4take BK4 DIR | checks" : " | down IMG DIR");
        return 2;
    }
    printf("datos_test %s %s %s: %d OK, %d FALLA\n", BRD, VER, argv[1], nok, nfail);
    return nfail ? 1 : 0;
}
