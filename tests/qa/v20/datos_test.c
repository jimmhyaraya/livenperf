/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 (2026-12-17): DATOS. "Cada canción tiene que poder tener su batería" (Jim) and what a song keeps of each of
 * its 16 places, on the real firmware (tests/editor_host.c: flash in RAM `nor`, the real storage.c / lnp_song.c /
 * lnp_bk.c). FM-1, or the SMK-37 with -DBOARD_SMK37=1. Nothing in firmware/src is changed.
 *
 *   datos_test today OUTDIR     part 1 (format v4, measurable now): 5 songs, each its own drums (kit, groove, level,
 *                               pan, REV, on / off, drum place 4 or 7, none); every switch i -> j in STAGE (stopped,
 *                               playing: CUE at STOP) and in SHOW (lnp_go, MIDI PC) restores j's drums exactly and
 *                               independently of i; SAVE kept; places 1-7 mix kept; places 8-16: what is lost, measured.
 *                               Writes OUTDIR/<board>.img (the flash), .bk (the editor's backup), .fp and .nfp
 *   datos_test boot IMG FP NFP  a unit powered on with that flash: its fingerprints (the run compares them)
 *   datos_test take BK FP NFP   a fresh unit, the backup restored as the web editor does (BK_PUT): its fingerprints
 *   datos_test retake BK BK_OUT FP NFP   the same, then that unit's own backup (2.0 -> 1.4.x: the run gives it to 1.4.4)
 *   datos_test cap              the capacity table (song size with level / pan / mute of 16, 15, 14 places)
 *   datos_test v5 IMG_V4        (only with -DQA_V20_CONTRACT_V5=1) the v4 -> v5 conversion at power-on: idempotent,
 *                               nothing lost, the drums out of the 16, no holes, a power cut at every write
 * Lines: "OK <ID>", "FALLA <ID> ...", "INFO ...", "PENDIENTE CONTRATO <ID> ...". run_datos.sh compares the FALLA ids
 * with datos_known.txt. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifndef LNP_VIEW
#define LNP_VIEW 1
#endif
#define LNP_PARTS_KEEP 1
#include "../../editor_host.c"

#ifndef QA_V20_CONTRACT_V5
#define QA_V20_CONTRACT_V5 0
#endif
#define BRD (BOARD_SMK37 ? "smk" : "fm1")

/* ------------------------------------------------------------------ results */
static int nfail, nok;
static void ok(const char *id) { printf("OK %s\n", id); nok++; }
static void fail(const char *id, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void fail(const char *id, const char *fmt, ...)
{
    va_list a;
    printf("FALLA %s [%s] ", id, BRD);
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
    int8_t dplace;                                       /* the drum place 0..6, -1 none */
    uint8_t kit, groove, on;                             /* groove 1..LNP_NGROOVE, 0 none; on: PART 1's drums on */
    int16_t dlv, dpan, drev, ddly;
    int8_t lv[LNP_SND], pan[LNP_SND], mute[LNP_SND];     /* places 1..7 (not the drum place) */
    uint8_t nref;                                        /* places 8..: factory sounds */
} qa_song_t;
/* slots in both banks (14 a bank): 2, 9 bank 1; 15, 20, 26 bank 2 */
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
static const uint8_t ENG[] = {0, 1, 2, 3, 4};            /* (engines every board has) */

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
/* one song, as a player makes it: the tracks captured (SAVE), then its places as the web editor writes them, then its
 * PART 1 (the drums on / off, the groove) with the set */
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
    lnp_set_touch();
    lnp_set_save();
    lnp_scene_apply(0, 1);
}
static void make_all(void)
{
    uint32_t i;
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
    d.place = lnp_drum_snd, d.steps = qa_steps();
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
/* what song q's drums must be: exact (the song made them); a song without drums: only "silent" (no steps or muted) */
static int dr_expect(const qa_song_t *q, const qa_dr_t *d, char *why, size_t n)
{
    char b[200];
    dr_str(d, b, sizeof b);
    if (q->dplace < 0) {
        if (!(d->mute || !d->steps)) {
            snprintf(why, n, "song without drums plays drums: %s", b);
            return 0;
        }
        return 1;
    }
    if (d->kit != q->kit || d->lv != q->dlv || d->glv != q->dlv || d->pan != q->dpan || d->rev != q->drev ||
        d->dly != q->ddly || d->mute != !q->on || d->place != q->dplace ||
        (q->on && (d->grv != q->groove || d->steps != grv_hash[q->groove])) || (!q->on && d->steps && !d->mute)) {
        snprintf(why, n, "want kit %u lv %d pan %d rev %d dly %d mute %d groove %u place %d; got %s", q->kit, q->dlv, q->dpan,
                 q->drev, q->ddly, !q->on, q->on ? q->groove : 0u, q->dplace + 1, b);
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
/* .fp: the song as stored (lnp_song4.h record: every field) and the drums as they play after loading it;
 * .nfp: normalized (v4 / v5 alike): the song's sounds in list order, the drum place left out, then its drums */
static void fp_write(const char *path, const char *npath)
{
    FILE *f = fopen(path, "w"), *g = fopen(npath, "w");
    uint32_t i, n;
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
        const lnp_song_t *s;
        qa_dr_t d;
        char b[200];
        if (!lnp_used(k)) {
            fprintf(f, "song %u missing\n", k + 1), fprintf(g, "song %u missing\n", k + 1);
            continue;
        }
#if !QA_V20_CONTRACT_V5
        {
            const lnp_csong_t *c = lnp_csong(k);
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
                    uint32_t j;
                    fprintf(f, " arp");
                    for (j = 0; j < LNP_NARP; j++)
                        fprintf(f, " %d", c->arp[n][j]);
                }
                fprintf(f, "\n");
            }
        }
#else
        fprintf(f, "song %u (v5: the record's fields not printed: contract)\n", k + 1);
#endif
        lnp_load_now(k);
        frames(8);
        d = dr_now();
        dr_str(&d, b, sizeof b);
        fprintf(f, " drums: %s\n", b);
        s = lnp_song(k);
        fprintf(g, "song %u '%.12s' bpm %d\n", k + 1, s->name, s->bpm);
        for (n = 0; n < LNP_SND; n++) {
            const lnp_snd_t *x = &s->snd[n];
            if (x->kind != LNP_SND_PART)
                continue;                                /* (the drum place, empty ones: not in the list) */
            fprintf(g, " snd eng %u pre %u u %u lv %d pan %d mute %d pat=%u\n", x->engine, lnp_su(x) ? 0u : x->preset,
                    lnp_su(x), x->p[P_LEVEL], x->p[P_PAN], x->p[P_MUTE], s->pref[n]);
        }
        for (n = 0; n < LNP_NREF; n++)
            if (s->ref[n].kind != LNP_REF_NONE)
                fprintf(g, " ref kind %u a %u b %u\n", s->ref[n].kind, s->ref[n].a, s->ref[n].b);
        d.place = 0;                                     /* (v5: the drums have no place) */
        dr_str(&d, b, sizeof b);
        fprintf(g, " drums: %s\n", b);
    }
    fclose(f);
    fclose(g);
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
            if (rc)
                fail("BK_PUT", "object %u (%u B): rc %u", id, len, rc), bad++;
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

/* ------------------------------------------------------------------ part 1: today (v4) */
static int quick;
static uint32_t qa_ord(uint32_t k)                       /* song slot -> its index in QS */
{
    uint32_t i;
    for (i = 0; i < NQS; i++)
        if (QS[i].slot == k)
            return i;
    return 0;
}
static int32_t set_pos(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return (int32_t)i;
    return -1;
}
/* every ordered pair i -> j by `how`: j's drums as j made them, and the same whatever i was */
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
                if (bad++ < 4)
                    fail("DR_SWITCH_LOADS", "%s: %u -> %u, the song loaded is %u", GO_NAME[how], QS[i].slot + 1,
                         QS[j].slot + 1, lnp_cur + 1);
                continue;
            }
            d = dr_now();
            snprintf(id, sizeof id, QS[j].dplace < 0 ? "DR_NONE_%s" : "DR_EXACT_%s", GO_NAME[how]);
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
                snprintf(id, sizeof id, "DR_HISTORY_%s", GO_NAME[how]);
                if (bad++ < 6)
                    fail(id, "'%s' depends on the song before: after '%s' %s; after another %s", QS[j].name, QS[i].name,
                         b, a);
            }
        }
    snprintf(id, sizeof id, "DR_PAIRS_%s", GO_NAME[how]);
    if (!bad)
        ok(id);
    if (how == GO_STAGE_PLAY)
        CHECK(qa_cued > 0, "HARNESS_PLAYING", "the transport never ran: STAGE_PLAY did not test CUE");
    if (how >= GO_SHOW)
        CHECK(qa_inshow > 0, "HARNESS_SHOW", "SHOW not entered");
    qa_cued = qa_inshow = 0;
    if (how >= GO_SHOW) {
        snprintf(id, sizeof id, "SHOW_NO_WRITE_%s", GO_NAME[how]);
        CHECK(fl_progs == p0 && fl_erases == e0, id, "SHOW wrote the flash switching songs (%u programs, %u erases)",
              fl_progs - p0, fl_erases - e0);
        lnp_show_exit();
        frames(10);
    }
}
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
        if (!dr_expect(&QS[i], &d, why, sizeof why) && bad++ < 6)
            fail(QS[i].dplace < 0 ? "DR_NONE_KEPT" : "DR_KEPT", "%s: '%s': %s", when, QS[i].name, why);
    }
    snprintf(id, sizeof id, "DR_EACH_%s", when);
    if (!bad)
        ok(id);
}
/* the drums' mute and hand-made steps, as a player does them before SAVE: what the song keeps */
static void dr_leftover(void)
{
    const qa_song_t *g = &QS[QS_NOGRV], *z = &QS[QS_NODR];
    qa_dr_t d;
    char b[200];
    /* drums on without a groove: steps drawn on the GRID (not saved), then the song without drums, then back */
    lnp_load_now(g->slot), frames(6);
    TDRUM->dstep[0].on[0] |= 1u, TDRUM->dstep[4].on[0] |= 2u, TDRUM->p[P_SLEN] = 16, TDRUM->seq_active = 1;
    lnp_go(z->slot), frames(6);
    d = dr_now();
    dr_str(&d, b, sizeof b);
    CHECK(d.mute || !d.steps, "DR_NONE_LEFTOVER", "'%s' (no drums) after '%s' with steps drawn: plays them (%s)", z->name,
          g->name, b);
    lnp_go(QS[0].slot), frames(6);
    lnp_go(g->slot), frames(6);
    d = dr_now();
    dr_str(&d, b, sizeof b);
    CHECK(!d.steps, "DR_NOGROOVE_CLEAN", "'%s' (drums on, no groove) after a song with a groove: steps %08x (%s)",
          g->name, d.steps, b);
}
static void dr_save_paths(void)
{
    const qa_song_t *a = &QS[0], *b = &QS[1];
    qa_dr_t d;
    uint32_t h0;
    /* DR KIT A: the drums muted (MUTE on DR), SAVE, another song, back */
    lnp_load_now(a->slot);
    frames(6);
    TDRUM->p[P_MUTE] = 1;
    lnp_put(a->slot, 1);
    lnp_load_now(b->slot), frames(6);
    lnp_load_now(a->slot), frames(6);
    d = dr_now();
    CHECK(d.mute == 1, "DR_MUTE_SAVED", "the drums muted and saved come back %s (PART 1's drums on decides: lnp_scene_apply)",
          d.mute ? "muted" : "NOT muted");
    TDRUM->p[P_MUTE] = 0;
    lnp_put(a->slot, 1);
    /* a step drawn on the GRID over the groove, SAVE, another song, back */
    lnp_load_now(a->slot), frames(6);
    h0 = qa_steps();
    TDRUM->dstep[1].on[0] ^= 1u;                         /* (lane 1, step 2) */
    lnp_put(a->slot, 1);
    lnp_load_now(b->slot), frames(6);
    lnp_load_now(a->slot), frames(6);
    CHECK(qa_steps() != h0, "DR_STEPS_SAVED", "a step drawn on the drum GRID and saved with the song is gone (the song "
          "keeps the groove's number, not the steps: only GROOVES > SAVE as USER keeps them)");
    /* the kit changed on KIT, SAVE: kept */
    lnp_load_now(a->slot), frames(6);
    TDRUM->p[P_E0] = 17;
    lnp_put(a->slot, 1);
    lnp_load_now(b->slot), frames(6);
    lnp_load_now(a->slot), frames(6);
    CHECK(TDRUM->p[P_E0] == 17, "DR_KIT_SAVED", "the kit changed and saved: %d (want 17)", TDRUM->p[P_E0]);
    TDRUM->p[P_E0] = a->kit;
    lnp_put(a->slot, 1);
    lnp_load_now(a->slot), frames(6);
}
/* places 8..16: a level, pan, mute changed on one and saved; and on place 4 the same, for comparison */
static void lost_8_16(void)
{
    const qa_song_t *q = &QS[1];                          /* (9 places 8..16 in use) */
    uint32_t k = q->slot, w, t = 0;
    int32_t got[2][3], own[2];
    static const uint8_t PL[2] = {3, 8};                  /* place 4 (on no other track), place 9 */
    for (w = 0; w < 2u; w++) {
        lnp_load_now(k), frames(6);
        lnp_scn[0].snd[t] = PL[w];                       /* (place n on track 1, as SOUNDS / the keys put it) */
        lnp_scene_apply(0, 1), frames(4);
        own[w] = trk[t].p[P_LEVEL];
        trk[t].p[P_LEVEL] = 33, trk[t].p[P_PAN] = -17;
        trk[t].p[P_MUTE] = 1;                             /* (the track muted: P_MUTE, as SLOOP's MUTE) */
        frames(2);
        printf("INFO place %u before SAVE: track level %d pan %d mute %d\n", PL[w] + 1u, trk[t].p[P_LEVEL],
               trk[t].p[P_PAN], trk[t].p[P_MUTE]);
        lnp_put(k, 1);
        if (PL[w] < LNP_SND)
            printf("INFO place %u as stored: level %d pan %d mute %d\n", PL[w] + 1u, lnp_song(k)->snd[PL[w]].p[P_LEVEL],
                   lnp_song(k)->snd[PL[w]].p[P_PAN], lnp_song(k)->snd[PL[w]].p[P_MUTE]);
        lnp_load_now(QS[0].slot), frames(6);
        lnp_load_now(k), frames(6);
        lnp_scn[0].snd[t] = PL[w];
        lnp_scene_apply(0, 1), frames(4);
        got[w][0] = trk[t].p[P_LEVEL], got[w][1] = trk[t].p[P_PAN], got[w][2] = trk[t].p[P_MUTE];
        printf("INFO place %u: level 33 pan -17 muted, SAVE, back: level %d pan %d mute %d (its own level %d)\n",
               PL[w] + 1u, got[w][0], got[w][1], got[w][2], own[w]);
    }
    CHECK(got[0][0] == 33 && got[0][1] == -17, "MIX_PLACE4_SAVED", "place 4: level %d pan %d (want 33 -17)", got[0][0], got[0][1]);
    if (got[1][0] == 33 && got[1][1] == -17)
        printf("INFO place 9: level and pan kept\n");
    else
        printf("INFO LOST places 8-16: level 33 -> %d, pan -17 -> %d (lnp_capture keeps only places 1-7; lnp_song4.h's plc[] "
               "has room for them: level / pan 0xFF / -128 = the sound's own)\n", got[1][0], got[1][1]);
    printf("INFO mute after save: place 4 %d, place 9 %d (P_MUTE on a track is the player's, not the song's: neither kept "
           "by lnp_snd_from)\n", got[0][2], got[1][2]);
    lnp_load_now(QS[0].slot);
    lnp_put(k, 0);                                        /* (song B as made, again) */
    make_song(q, 1);
    lnp_load_now(QS[0].slot), frames(6);
}
static void cap_table(void)
{
    uint32_t pay = ST_PAYLOAD_MAX, hdr = (uint32_t)__builtin_offsetof(lnp_csong_t, pref);
    uint32_t drum = (uint32_t)(sizeof(((lnp_csong_t *)0)->dkit) + sizeof(((lnp_csong_t *)0)->dathi) + LNP_NDR);
    uint32_t spare = (uint32_t)(sizeof(((lnp_csong_t *)0)->drsv) + sizeof(((lnp_csong_t *)0)->rsv));
    uint32_t pl = (uint32_t)sizeof(lnp_plc_t), n;
    printf("INFO CAP v4: song %u B = header %u + pref %u + drum %u + plc %u x %u + arp %u x %u + drums %u + spare %u; bank "
           "payload %u B (ST_PAYLOAD_MAX) -> %u songs a bank (LNP_PER_BANK %u), %u banks = %u places for %u songs\n",
           (unsigned)sizeof(lnp_csong_t), hdr, LNP_SND, 1u, LNP_SNDS, pl, LNP_SND, LNP_NARP, drum, spare, pay,
           pay / (uint32_t)sizeof(lnp_csong_t), LNP_PER_BANK, LNP_BANKS, LNP_BANKS * LNP_PER_BANK, LNP_SONGS);
    printf("INFO CAP note: lnp_plc_t already keeps level, pan and mute (kind bit 7) for all 16 places; places 8-16 store "
           "level 0xFF / pan -128 (the sound's own): saving their mix needs no byte more in v4\n");
    printf("INFO CAP %-34s %6s %6s %6s\n", "variant (per song, bank 3840 B)", "16", "15", "14");
    {
        const char *nm[3] = {"A mix of N (level/pan/mute), as v4", "B A + ARP PAT 8 + pattern 1 for N",
                             "C every value of N (USER 90 B copy)"};
        for (n = 0; n < 3u; n++) {
            uint32_t N, sz[3], i = 0;
            char row[3][32];
            for (N = 16; N >= 14; N--, i++) {
                if (n == 0)
                    sz[i] = hdr + LNP_SND + 1u + N * pl + LNP_SND * LNP_NARP + drum + spare;
                else if (n == 1)
                    sz[i] = hdr + N + 1u + N * pl + N * LNP_NARP + drum + spare;
                else
                    sz[i] = hdr + N + 1u + N * 90u + drum + spare;
                snprintf(row[i], sizeof row[i], "%uB/%u", sz[i], pay / sz[i]);
            }
            printf("INFO CAP %-34s %10s %10s %10s  (27 songs need %u, %u, %u banks of 3840 B)\n", nm[n], row[0], row[1],
                   row[2], (LNP_SONGS + pay / sz[0] - 1u) / (pay / sz[0]), (LNP_SONGS + pay / sz[1] - 1u) / (pay / sz[1]),
                   (LNP_SONGS + pay / sz[2] - 1u) / (pay / sz[2]));
        }
    }
}
static int run_today(const char *dir)
{
    char p[512], q[512];
    uint32_t i;
    grv_hashes();
    make_all();
    for (i = 0; i < NQS; i++)
        CHECK(lnp_used(QS[i].slot), "MAKE_STORED", "song %u not stored", QS[i].slot + 1);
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
    dr_each("MADE");
    mix_17("MADE");
    pairs(GO_STAGE);
    pairs(GO_STAGE_PLAY);
    pairs(GO_SHOW);
    pairs(GO_SHOW_PC);
    dr_save_paths();
    dr_leftover();
    lost_8_16();
    dr_each("AFTER_EDITS");
    snprintf(p, sizeof p, "%s/%s.fp", dir, BRD), snprintf(q, sizeof q, "%s/%s.nfp", dir, BRD);
    fp_write(p, q);
    snprintf(p, sizeof p, "%s/%s.bk", dir, BRD);
    save_backup(p);
    snprintf(p, sizeof p, "%s/%s.img", dir, BRD);
    img_write(p);
    {   /* a power-on with this flash, in this process: the same drums */
        static uint8_t keep[sizeof nor];
        memcpy(keep, nor, sizeof nor);
        boot_from(keep);
        dr_each("REBOOT");
        mix_17("REBOOT");
        pairs(GO_STAGE);
    }
    cap_table();
    return 0;
}

/* ------------------------------------------------------------------ part 2: the v5 contract */
#if QA_V20_CONTRACT_V5
/* What the contract is expected to give (fase1-dependencias, modelo-datos-hechos 6): LNP_VER 5, songs converted at
 * power-on (lnp_boot), the drums out of the 16 places (no place of kind LNP_SND_DRUM), the drums' record its own. The
 * working record lnp_song_t is assumed to keep snd[] / ref[] / pref[] (if it does not, this part does not compile:
 * then the contract changed, adapt fp_write / v5_places). Patterns per USER ("extras de sonido"): QA_SX_GET(u) adapter */
#ifndef QA_V5_DRYRUN                                     /* (the harness's own check of this part on a v4 firmware) */
_Static_assert(LNP_VER >= 5u, "QA_V20_CONTRACT_V5: the firmware's song format is not 5");
#endif
static int v5_places(const char *when)
{
    uint32_t i, n, bad = 0;
    for (i = 0; i < NQS; i++) {
        const lnp_song_t *s = lnp_song(QS[i].slot);
        int hole = 0;
        if (!lnp_used(QS[i].slot)) {
            fail("V5_CONV_SONGS", "%s: song %u not there (ver %u)", when, QS[i].slot + 1, lnp_csong(QS[i].slot) ?
                 lnp_csong(QS[i].slot)->ver : 0u), bad++;
            continue;
        }
        for (n = 0; n < LNP_SNDS; n++) {
            uint32_t kd = n < LNP_SND ? s->snd[n].kind : s->ref[n - LNP_SND].kind != LNP_REF_NONE ? LNP_SND_PART : LNP_SND_EMPTY;
            if (kd == LNP_SND_DRUM)
                fail("V5_DRUM_OUT", "%s: '%s' place %u still the drums", when, QS[i].name, n + 1), bad++;
            if (kd == LNP_SND_EMPTY)
                hole = 1;
            else if (hole)
                fail("V5_NO_HOLES", "%s: '%s' place %u after an empty one", when, QS[i].name, n + 1), bad++, hole = 0;
        }
    }
    return !bad;
}
static int run_v5(const char *img4, const char *nfp_out)
{
    uint32_t p0, e0, p1, cuts = 0, n, bad = 0, step;
    static uint8_t v4[sizeof nor], once[sizeof nor];
    char fp[600];
    if (!img_read(img4, v4)) { printf("datos: no image %s\n", img4); return 2; }
    grv_hashes();
    p0 = fl_progs, e0 = fl_erases;
    boot_from(v4);
    p1 = fl_progs - p0;
    printf("INFO V5 conversion: %u programs, %u erases\n", p1, fl_erases - e0);
    CHECK(v5_places("CONV"), "V5_CONV_PLACES", "see above");
    dr_each("V5_CONV");
    snprintf(fp, sizeof fp, "%s.fp", nfp_out);
    fp_write(fp, nfp_out);
    memcpy(once, nor, sizeof nor);
    p0 = fl_progs, e0 = fl_erases;
    boot_from(once);                                      /* (a second power-on: nothing to convert) */
    CHECK(fl_progs == p0 && fl_erases == e0, "V5_IDEMPOTENT_NO_WRITE", "the 2nd power-on wrote %u programs %u erases",
          fl_progs - p0, fl_erases - e0);
    CHECK(!memcmp(once, nor, sizeof nor), "V5_IDEMPOTENT_SAME", "the 2nd power-on changed the flash");
    step = quick ? (p1 / 12u + 1u) : 1u;
    for (n = 1; n <= p1; n += step) {                     /* a power cut at the n-th write, then a normal power-on */
        boot_from(v4);                                    /* (state reset) */
        memcpy(nor, v4, sizeof nor);
        fl_fail_at = (int)n;
        boot_from(v4);
        fl_fail_at = -1;
        {
            static uint8_t cut[sizeof nor];
            memcpy(cut, nor, sizeof nor);
            boot_from(cut);
        }
        cuts++;
        if (!v5_places("CUT")) {
            if (bad++ < 3)
                fail("V5_POWER_CUT", "a power cut at write %u of %u leaves the songs wrong", n, p1);
            continue;
        }
        {
            uint32_t i;
            for (i = 0; i < NQS; i++) {
                qa_dr_t d;
                char why[300];
                lnp_load_now(QS[i].slot), frames(4);
                d = dr_now();
                if (!dr_expect(&QS[i], &d, why, sizeof why)) {
                    if (bad++ < 3)
                        fail("V5_POWER_CUT", "cut at write %u: '%s': %s", n, QS[i].name, why);
                    break;
                }
            }
        }
    }
    if (!bad)
        ok("V5_POWER_CUT");
    printf("INFO V5 power cuts tried: %u\n", cuts);
#ifdef QA_SX_GET
    printf("INFO V5 extras: adapter present\n");
#else
    printf("PENDIENTE CONTRATO V5_EXTRAS: the per-USER pattern (objeto extras de sonido) has no name yet: define "
           "QA_SX_GET(u) / QA_SX_SET(u, p)\n");
#endif
    return 0;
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
        if (!img_read(argv[2], img_buf)) { printf("datos: no image %s\n", argv[2]); return 2; }
        grv_hashes();
        boot_from(img_buf);
        dr_each("BOOT");
        mix_17("BOOT");
        fp_write(argv[3], argv[4]);
    } else if (argc == 5 && !strcmp(argv[1], "take")) {
        harness_init();
        frames(60);
        song.playing = 0;
        grv_hashes();
        take_backup(argv[2]);
        dr_each("TAKE");
        mix_17("TAKE");
        fp_write(argv[3], argv[4]);
    } else if (argc == 6 && !strcmp(argv[1], "retake")) {   /* a fresh unit takes a backup, then gives its own */
        harness_init();
        frames(60);
        song.playing = 0;
        grv_hashes();
        take_backup(argv[2]);
        dr_each("RETAKE");
        fp_write(argv[4], argv[5]);
        save_backup(argv[3]);
#if QA_V20_CONTRACT_V5
    } else if (argc == 4 && !strcmp(argv[1], "v5")) {
        run_v5(argv[2], argv[3]);
#endif
    } else {
        printf("usage: datos_test today DIR | boot IMG FP NFP | take BK FP NFP | retake BK BK_OUT FP NFP | cap%s\n",
               QA_V20_CONTRACT_V5 ? " | v5 IMG_V4 NFP" : "");
        return 2;
    }
    printf("datos_test %s %s: %d OK, %d FALLA\n", BRD, argv[1], nok, nfail);
    return nfail ? 1 : 0;
}
