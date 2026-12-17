/* QA SMK-37, LIVEnPERF 2.0 "la pantalla principal muestra sonidos": the cases (included by smk_v20_test.c).
 * Ids SMK20-<area>-<n>: TX texts (T1-T3), FD faders, SN pads SOUNDS, ST pads STAGE, SL K4 / SELECT, LA 4 sounds + LATCH.
 * TX and FD (labels, SHOW) run today; SN, ST, SL, LA, FD-2 only with Core's contract (QA_V20_CONTRACT). */
#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#include <ctype.h>

#if QA_V20_CONTRACT
/* the contract (fase1-dependencias A1-A2, lnp_view.h): the names as Core gives them; each in one place here.
 *   QA_V20_PLACE_SLOT(n)  place n of the list (1..15; 16 the drums) -> the song's v4 slot 0..15, >= LNP_SNDS none
 *   QA_V20_PLAY_PLACE(n)  pick place n (the keys play it: a free track or the oldest)
 *   QA_V20_CHOSEN()       the chosen sound, its place 1..15 (0 none): lnp_view.h, lnp_view_head's "place" */
#ifndef QA_V20_PLACE_SLOT
#define QA_V20_PLACE_SLOT(n) ((uint32_t)lnp_place_of(n))
#endif
#ifndef QA_V20_PLAY_PLACE
#define QA_V20_PLAY_PLACE(n) lnp_play_place(n)
#endif
#ifndef QA_V20_CHOSEN
static uint32_t v20_head_place(void) { lnp_vhead_t h; lnp_view_head(&h); return h.place; }
#define QA_V20_CHOSEN() v20_head_place()
#endif
/* the STAGE pads of 2.0 (by hardware slot; the bottom row's T1 T2 T3 DR replaced) and SOUNDS' pad of place n */
#ifndef QA_V20_SP_SNDM
#define QA_V20_SP_SNDM 8u
#define QA_V20_SP_SNDP 9u
#define QA_V20_SP_STOP 10u
#define QA_V20_SP_DRUMS 11u
#endif
#ifndef QA_V20_SND_PAD
#define QA_V20_SND_PAD(n) ((n) - 1u)
#endif
static uint32_t v20_chosen(void) { return (uint32_t)QA_V20_CHOSEN(); }
static uint32_t v20_slot(uint32_t n) { return n >= 1u && n <= 16u ? QA_V20_PLACE_SLOT(n) : LNP_NONE; }
static uint32_t v20_nsnd(void)                           /* the list's length (1..15 with a sound) */
{
    uint32_t n;
    for (n = 1; n <= 15u && v20_slot(n) < LNP_SNDS; n++)
        ;
    return n - 1u;
}
static uint32_t v20_trk_of_place(uint32_t n)             /* the synth track playing place n (NTRK none) */
{
    uint32_t t, s = v20_slot(n);
    for (t = 0; s < LNP_SNDS && t < NPART; t++)
        if (lnp_tsnd[t] == s) return t;
    return NTRK;
}
static int v20_place_sounds(uint32_t n)
{
    uint32_t t = v20_trk_of_place(n);
    return t < NPART && sounding(t);
}
static uint32_t v20_nsounding(void)
{
    uint32_t t, c = 0;
    for (t = 0; t < NPART; t++) c += sounding(t) != 0;
    return c;
}
static void v20_keys(uint32_t k) { key_on(k, 100); frames(4); key_off(k); frames(4); }
typedef struct { uint32_t chosen, playing, dmute, mutes, latch, pon, drop, scene, cur; } v20st_t;
static void v20_state(v20st_t *s)
{
    uint32_t t;
    s->chosen = v20_chosen(), s->playing = song.playing, s->dmute = trk[TRK_DRUM].p[P_MUTE] != 0;
    for (s->mutes = 0, t = 0; t < NPART; t++) s->mutes |= (trk[t].p[P_MUTE] != 0) << t;
    s->latch = lnp_latch, s->pon = lnp_pon, s->drop = lnp_drop, s->scene = lnp_scene, s->cur = lnp_cur;
}
/* what changed besides what the control may change ("chosen", "playing", "dmute") */
static void v20_others(const char *what, const v20st_t *a, const char *may)
{
    v20st_t b;
    v20_state(&b);
#define V20O(f) CHECK("SMK20-ST-7", strstr(may, #f) || a->f == b.f, "%s also changed " #f " (%u -> %u)", what, a->f, b.f)
    V20O(chosen); V20O(playing); V20O(dmute); V20O(mutes); V20O(latch); V20O(pon); V20O(drop); V20O(scene); V20O(cur);
#undef V20O
}

#endif /* QA_V20_CONTRACT: the adapter */

/* ================================================================ 1. T1 / T2 / T3 in what the player reads ===== */
/* a word T1 T2 T3 (not inside another: "OUT3", "T10"), or TRACK 1..3 */
static const char *t123_at(const char *s)
{
    const char *q;
    for (q = s; *q; q++) {
        int b = q == s || !isalnum((unsigned char)q[-1]);
        if (b && q[0] == 'T' && q[1] >= '1' && q[1] <= '3' && !isalnum((unsigned char)q[2]))
            return q;
        if (b && !strncmp(q, "TRACK ", 6) && q[6] >= '1' && q[6] <= '3' && !isalnum((unsigned char)q[7]))
            return q;
    }
    return 0;
}
typedef struct {
    char id[16], where[80], txt[64];
    unsigned n;
} t123_t;
static t123_t t123[400];
static unsigned t123_n;
static void t123_note(const char *id, const char *where, const char *s)
{
    unsigned i;
    if (!s || !s[0] || !t123_at(s))
        return;
    for (i = 0; i < t123_n; i++)
        if (!strcmp(t123[i].id, id) && !strcmp(t123[i].txt, s)) { t123[i].n++; return; }
    if (t123_n < sizeof t123 / sizeof *t123) {
        snprintf(t123[t123_n].id, sizeof t123[0].id, "%s", id);
        snprintf(t123[t123_n].where, sizeof t123[0].where, "%s", where);
        snprintf(t123[t123_n].txt, sizeof t123[0].txt, "%s", s);
        t123[t123_n++].n = 1;
    }
}
/* everything the last capture() drew: on GLO's pages TX-2 (BUTTON MAP TX-3), STAGE / SHOW TX-5, a page TX-6; the
 * columns (what K5-K8 turn) TX-4; a list's rows TX-10; the message TX-8 */
static void t123_scan(const char *where)
{
    unsigned i;
    char wb[96];
    const char *id = lnp_stage || lnp_show ? "SMK20-TX-5" : "SMK20-TX-6";
    snprintf(wb, sizeof wb, "%s @ %s", where, scr());     /* (what was done @ the screen it left) */
    where = wb;
    if (!lnp_stage && !lnp_show && !ui.menu && cur_page()->graph == GR_LMAP)
        id = "SMK20-TX-3";
    else if (!lnp_stage && !lnp_show && !ui.menu && lnp_glo_page())
        id = "SMK20-TX-2";
    for (i = 0; i < qa_txt_n; i++)
        t123_note(id, where, qa_txt_log[i]);
    if (lnp_view_cols_now())
        for (i = 0; i < 4u; i++) {
            char b[40];
            snprintf(b, sizeof b, "%s %s", lnp_view.col[i].lb, lnp_view.col[i].val);
            t123_note(cur_page()->graph == GR_LFAD ? "SMK20-TX-7" : "SMK20-TX-4", where, b);
        }
    if (lnp_view_rows_now())
        for (i = 0; i < lnp_view.nrows && i < LNP_VIEW_ROWS; i++) {
            char b[40];
            snprintf(b, sizeof b, "%s %s", lnp_view.row[i].tag, lnp_view.row[i].nm);
            t123_note("SMK20-TX-10", where, b);
        }
    t123_note("SMK20-TX-8", where, ui.msg);
}
static void t123_look(const char *where) { capture(); t123_scan(where); }
static void t123_msg(const char *where) { t123_note("SMK20-TX-8", where, ui.msg); }

/* the GLO help in the states that change it (as tests/lnp_gloh_test.c) */
static void v20_chans(uint32_t s)
{
    song.g[G_CH1] = 0, song.g[G_CH1 + 1] = 0, song.g[G_CH1 + 2] = 0, song.g[G_DRCH] = 0;
    lnp_play = 2, lnp_rctl = 1, lnp_pedset = 1, lnp_multi = 0, lnp_mpc_off = 0;
    if (s == 1u) lnp_pedset = 0;
    if (s == 2u) lnp_rctl = 0;
    if (s == 3u) lnp_multi = 1, lnp_mpc_off = 1;
    if (s == 4u) lnp_multi = 1, song.g[G_CH1] = 1;
    if (s == 5u) lnp_rctl = 5, song.g[G_CH1 + 1] = 4, song.g[G_CH1 + 2] = 9;
    lnp_rmt_sync();
}
static void case_v20_help(void)
{
    uint32_t i, g, k, s;
    char b[64];
    int16_t ch[4] = {song.g[G_CH1], song.g[G_CH1 + 1], song.g[G_CH1 + 2], song.g[G_DRCH]};
    uint8_t pl = lnp_play, rc = lnp_rctl, pe = lnp_pedset, mu = lnp_multi, pc = lnp_mpc_off;
    CASE("v20 tips, guide, GLO help");
    for (i = 0; i < sizeof LNP_TIPS / sizeof *LNP_TIPS; i++) {
        str_cpy(b, LNP_TIPS[i], sizeof b);
        lnp_smk_words(b, sizeof b);
        t123_note("SMK20-TX-1", "TIPS", b);
    }
    for (i = 0; i < LNP_GD_N; i++) {
        str_cpy(b, LNP_GD_BIG[i], sizeof b); lnp_smk_words(b, sizeof b); t123_note("SMK20-TX-1", "GUIDE", b);
        str_cpy(b, LNP_GD_SMALL[i], sizeof b); lnp_smk_words(b, sizeof b); t123_note("SMK20-TX-1", "GUIDE", b);
    }
    str_cpy(b, LNP_TIP_ALLS, sizeof b); lnp_smk_words(b, sizeof b); t123_note("SMK20-TX-1", "TIP ALLS", b);
    for (s = 0; s < 6u; s++) {
        v20_chans(s);
        for (g = 0; g < 256u; g++)
            for (k = 0; k < 16u; k++) {
                const char *h = lnp_glo_help(g, k, 0);
                char w[24];
                if (!h) break;
                snprintf(w, sizeof w, "GLO HELP g%u st%u", g, s);
                t123_note("SMK20-TX-2", w, h);
            }
    }
    song.g[G_CH1] = ch[0], song.g[G_CH1 + 1] = ch[1], song.g[G_CH1 + 2] = ch[2], song.g[G_DRCH] = ch[3];
    lnp_play = pl, lnp_rctl = rc, lnp_pedset = pe, lnp_multi = mu, lnp_mpc_off = pc;
    lnp_rmt_sync();
    /* the faders' names (lnp_pads.c LNP_FTN / LNP_FDN) */
    for (i = 0; i <= NTRK; i++) t123_note("SMK20-TX-7", "LNP_FTN", LNP_FTN[i]);
    for (i = 0; i < LNP_FD_N; i++) t123_note("SMK20-TX-7", "LNP_FDN", LNP_FDN[i]);
}
/* every screen a player reaches: STAGE (each track, each pads mode, playing), SHOW, every page of every family (a
 * synth track and the drums; all four in full), GLO > FADERS with each track, the messages of the pads and knobs */
static void case_v20_screens(int quick)
{
    static const uint8_t F[] = {ARP, NREP, SCALE, CHORD, GLOBE, BT, FXB, PARA, SEQB};
    uint32_t sel, m, f, k, p;
    char w[48];
    CASE("v20 screens");
    force_stage();
    for (m = 0; m < 4u; m++) {
        pads_set_mode(m);
        for (sel = 0; sel < NTRK; sel++) {
            song.sel = sel; frames(3);
            snprintf(w, sizeof w, "STAGE REH sel%u pads%u", sel, m);
            t123_look(w);
            if (m >= 2u)                                 /* SOUNDS, SONG+TRACKS: each pad tapped, its message */
                for (p = 0; p < 16u; p++) {
                    ui.msg[0] = 0;
                    pad_tap(p);
                    snprintf(w, sizeof w, "STAGE pads%u sel%u pad %u", m, sel, p + 1u);
                    t123_msg(w);
                    t123_look(w);
                    song.sel = sel;
                }
            else if (m == 0u)
                for (p = 8; p < 12u; p++) {
                    ui.msg[0] = 0;
                    pad_tap(p);
                    snprintf(w, sizeof w, "STAGE pad %u", p + 1u);
                    t123_msg(w);
                    t123_look(w);
                }
        }
    }
    pads_set_mode(0);
    force_stage(); song.sel = 0; frames(2);
    for (k = 1; k <= 4u; k++) {                          /* K1-K4 on STAGE: their messages */
        ui.msg[0] = 0; knob(k, 1); frames(2);
        snprintf(w, sizeof w, "STAGE K%u", k); t123_msg(w); t123_look(w);
        knob(k, -1); frames(2);
    }
    press(SPLAY); frames(20); t123_look("STAGE playing"); press(SPLAY); frames(10);
    for (k = 0; k < (quick ? 3u : 10u); k++) { t123_look("STAGE REH tips"); frames(60); }   /* (the tips turn) */
    for (f = 0; f < sizeof F; f++)
        for (sel = 0; sel < NTRK; sel++) {
            if (quick && sel != 0u && sel != TRK_DRUM) continue;
            force_stage(); song.sel = sel; frames(2);
            press(F[f]);
            for (k = 0; k < 16u && !lnp_stage; k++) {
                snprintf(w, sizeof w, "%s sel%u", scr(), sel);
                t123_look(w);
                if (!quick) {                            /* K5-K8 turned: their values, their messages */
                    uint32_t c;
                    for (c = 5; c <= 8u && !lnp_glo_page(); c++) {
                        ui.msg[0] = 0; knob(c, 1); t123_msg(w); t123_look(w); knob(c, -1);
                    }
                }
                knob(3, 1);
            }
        }
    /* GLO > FADERS: slot A1 a LEVEL of each track */
    if (open_glo_graph(GR_LFAD)) {
        uint8_t keep[12];
        memcpy(keep, lnp_fad, 12);
        knob_n(5, -8);
        lnp_fd_store(0, LNP_FD_LEVEL, 0, 0);
        for (k = 0; k <= NTRK; k++) {
            knob_n(7, -10); knob_n(7, (int32_t)k);
            snprintf(w, sizeof w, "GLO FADERS A1 LEVEL trk%u", k);
            t123_look(w);
        }
        memcpy(lnp_fad, keep, 12);
    }
    /* SHOW: each pads mode, K4 and K2 turned */
    go_show();
    if (lnp_show) {
        for (m = 0; m < 4u; m++) {
            pads_set_mode(m);
            snprintf(w, sizeof w, "SHOW pads%u", m);
            t123_look(w);
            for (k = 2; k <= 4u; k++) {
                ui.msg[0] = 0; knob(k, 1); frames(2);
                snprintf(w, sizeof w, "SHOW pads%u K%u", m, k); t123_msg(w); t123_look(w);
            }
            if (m == 0u)
                for (p = 8; p < 12u; p++) {
                    ui.msg[0] = 0; pad_tap(p);
                    snprintf(w, sizeof w, "SHOW pad %u", p + 1u); t123_msg(w); t123_look(w);
                }
        }
        pads_set_mode(0);
        for (k = 0; k < 4u; k++) { t123_look("SHOW"); frames(60); }
        leave_show();
    }
    force_stage();
}
static void v20_texts_report(void)
{
    unsigned i;
    char fn[200];
    FILE *o;
    snprintf(fn, sizeof fn, "%s/t123.txt", getenv("QA_SMK20_DIR") ? getenv("QA_SMK20_DIR") : "/tmp/qa-smk20");
    o = fopen(fn, "w");
    for (i = 0; i < t123_n; i++) {
        printf("T123 %s x%u [%s] '%s'\n", t123[i].id, t123[i].n, t123[i].where, t123[i].txt);
        if (o) fprintf(o, "%s\t%u\t%s\t%s\n", t123[i].id, t123[i].n, t123[i].where, t123[i].txt);
        snprintf(cur_case, sizeof cur_case, "%s", t123[i].where);
        FAIL(t123[i].id, "names T1-T3: '%s'", t123[i].txt);
    }
    if (o) fclose(o);
}

/* ================================================================ 4. faders: what the label says moves ========= */
typedef struct {
    int16_t lv[NTRK], rv[NTRK], dl[NTRK];
    int32_t filt, space, dust, pdep, mst;
} fdsnap_t;
static void fd_snap(fdsnap_t *s)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++) s->lv[t] = trk[t].p[P_LEVEL], s->rv[t] = trk[t].p[P_REV], s->dl[t] = trk[t].p[P_DLY];
    s->filt = song.g[G_FILT], s->space = fx_space, s->dust = song.g[G_DUST], s->pdep = lnp_pdepth, s->mst = ed_master;
}
/* what moved, as "LEVEL 2" (track index) or "FILTER" ...; "" nothing, "+" more than one */
static void fd_diff(const fdsnap_t *a, const fdsnap_t *b, char *o, size_t n)
{
    uint32_t t, c = 0;
    o[0] = 0;
#define FDD(cond, ...) if (cond) { if (c++) { snprintf(o, n, "+"); return; } snprintf(o, n, __VA_ARGS__); }
    for (t = 0; t < NTRK; t++) {
        FDD(a->lv[t] != b->lv[t], "LEVEL %u", t);
        FDD(a->rv[t] != b->rv[t], "REV %u", t);
        FDD(a->dl[t] != b->dl[t], "DLY %u", t);
    }
    FDD(a->filt != b->filt, "FILTER");
    FDD(a->space != b->space, "SPACE");
    FDD(a->dust != b->dust, "DUST");
    FDD(a->pdep != b->pdep, "PUNCH");
    FDD(a->mst != b->mst, "MASTER");
#undef FDD
}
/* the label as GLO > FADERS draws it (DEST, TRACK) -> what should move: "LEVEL t", "FILTER" ... */
static int fd_expect(const char *dest, const char *tr, char *o, size_t n)
{
    int t = -1;
    if (!strcmp(dest, "LEVEL") || !strcmp(dest, "REV") || !strcmp(dest, "DLY")) {
        if (tr[0] == 'T' && tr[1] >= '1' && tr[1] <= '3' && !tr[2]) t = tr[1] - '1';
        else if (!strcmp(tr, "DR") || !strncmp(tr, "DRUM", 4)) t = TRK_DRUM;
        else if (!strcmp(tr, "SEL") || !strcmp(tr, "SOUND")) {
#if QA_V20_CONTRACT
            t = (int)v20_trk_of_place(v20_chosen());     /* (2.0: the chosen sound, wherever it plays) */
#else
            t = (int)song.sel;
#endif
        }
#if QA_V20_CONTRACT
        else {                                           /* (2.0: a sound by its place, "S3" / "3") */
            const char *d = tr;
            while (*d && !isdigit((unsigned char)*d)) d++;
            if (*d) t = (int)v20_trk_of_place((uint32_t)atoi(d));
        }
#endif
        if (t < 0 || t >= (int)NTRK) return 0;
        snprintf(o, n, "%s %d", dest, t);
        return 1;
    }
    snprintf(o, n, "%s", dest);
    return 1;
}
static void fd_label(uint32_t slot, char *dest, char *tr)
{
    dest[0] = tr[0] = 0;
    if (!open_glo_graph(GR_LFAD)) return;
    knob_n(5, -8); knob_n(5, (int32_t)slot);
    capture();
    if (lnp_fsel == slot && lnp_view_cols_now())
        snprintf(dest, 14, "%s", lnp_view.col[1].val), snprintf(tr, 14, "%s", lnp_view.col[2].val);
}
static void fd_sweep_stage(uint32_t slot)                /* on STAGE, its bank, 0 -> 127 -> 30 (caught on the way) */
{
    uint32_t f = slot & 3u;
    force_stage();
    if (lnp_fbank != slot / 4u) press(FBNK);
    fm1_in.fader[f] = 0; frames(2);
    lnp_fsig = ~0u; frames(1);
    fader_sweep_to(f, 0, 127);
    fader_sweep_to(f, 127, 30);
    frames(2);
}
static void case_v20_faders(void)
{
    uint32_t slot;
    const char *id = "SMK20-FD-1";
    char dest[16], tr[16], want[24], got[24];
    fdsnap_t a, b;
    for (slot = 0; slot < 12u; slot++) lnp_fad[slot] = 0;   /* (the factory's) */
    for (slot = 0; slot < 8u; slot++) {
        fd_label(slot, dest, tr);
        CASE("v20 fader %c%u = %s %s", slot < 4u ? 'A' : 'B', slot % 4u + 1u, dest, tr);
        if (!dest[0]) { FAIL("SMK20-FD-1", "GLO > FADERS: slot %u not shown (%s)", slot, scr()); continue; }
        force_stage();
        song.sel = 0; frames(2);
#if QA_V20_CONTRACT
        QA_V20_PLAY_PLACE(2); frames(3);                 /* (SEL: the chosen sound, not the first) */
        id = strcmp(tr, "T1") && strcmp(tr, "T2") && strcmp(tr, "T3") && strcmp(tr, "DR") && strcmp(dest, "LEVEL") == 0
                 ? "SMK20-FD-2" : "SMK20-FD-1";
#endif
        if (!fd_expect(dest, tr, want, sizeof want)) { FAIL("SMK20-FD-1", "label '%s %s' names nothing known", dest, tr); continue; }
        fd_snap(&a);
        fd_sweep_stage(slot);
        fd_snap(&b);
        fd_diff(&a, &b, got, sizeof got);
        CHECK(id, !strcmp(want, got), "the label says %s %s (%s) but the fader moved '%s'", dest, tr, want, got);
        { uint32_t t; for (t = 0; t < NTRK; t++) trk[t].p[P_LEVEL] = a.lv[t]; }
        song.g[G_FILT] = (int16_t)a.filt, fx_space = (uint8_t)a.space, song.g[G_DUST] = (int16_t)a.dust,
        lnp_pdepth = (uint8_t)a.pdep, ed_master = (uint8_t)a.mst;
    }
    force_stage();
    if (lnp_fbank) press(FBNK);
    /* QF-05: SHOW keeps nothing of the faders (the song as saved, not unsaved after) */
    CASE("v20 faders SHOW");
    {
        int16_t l0[NTRK];
        uint32_t t;
        if (lnp_unsaved()) { lnp_set_go(1); frames(10); lnp_set_go(1); frames(10); }
        lnp_set_go(0); frames(10);
        if (lnp_unsaved()) { lnp_set_go(0); frames(10); }
        for (t = 0; t < NTRK; t++) l0[t] = trk[t].p[P_LEVEL];
        go_show();
        if (lnp_show) {
            for (slot = 0; slot < 4u; slot++) {
                fm1_in.fader[slot] = 0; frames(2); lnp_fsig = ~0u; frames(1);
                fader_sweep_to(slot, 0, 127); fader_sweep_to(slot, 127, 20);
            }
            leave_show();
            frames(10);
            for (t = 0; t < NTRK; t++)
                CHECK("SMK20-FD-3", trk[t].p[P_LEVEL] == l0[t], "QF-05: T%u's LEVEL moved in SHOW stays after it (%d, was %d)",
                      t + 1u, trk[t].p[P_LEVEL], l0[t]);
            CHECK("SMK20-FD-3", !lnp_unsaved(), "QF-05: after SHOW the song reads unsaved (the faders' moves kept)");
        } else FAIL("SMK20-FD-3", "SHOW not reached (%s)", scr());
    }
}

/* ================================================================ 2, 3, 5: Core's contract ==================== */
#if QA_V20_CONTRACT
/* -------------------------------------------- 2. pads SOUNDS: the list's mirror */
static void sn_lights(const char *where)
{
    uint32_t n, N = v20_nsnd(), c = v20_chosen();
    frames(1);
    for (n = 1; n <= 16u; n++) {
        uint32_t p = QA_V20_SND_PAD(n), l = pad_lum(p);
        if (n > N)
            CHECK("SMK20-SN-2", l == 0u, "%s: pad %u (no sound %u in the list of %u) lit (%u)", where, p + 1u, n, N, l);
        else {
            CHECK("SMK20-SN-3", l > 0u, "%s: pad %u (sound %u) dark", where, p + 1u, n);
            if (n != c)
                CHECK("SMK20-SN-4", pad_lum(QA_V20_SND_PAD(c)) > l, "%s: the chosen sound %u's pad not brighter than %u's", where,
                      c, n);
        }
    }
}
static void case_v20_sounds(void)
{
    uint32_t n, N, i, s, prev = 0;
    unsigned long fw;
    force_stage();
    CASE("v20 SN the list");
    N = v20_nsnd();
    CHECK("SMK20-SN-0", N >= 4u, "the test song has %u sounds in the list (4 at least for LATCH)", N);
    /* the list = the song's sounds (kind PART) in their order, the drums out */
    for (n = 1, i = 0; i < LNP_SNDS; i++) {
        uint32_t k = lnp_snd_kind(lnp_song(lnp_cur), i);
        if (k != LNP_SND_PART) continue;
        CHECK("SMK20-SN-1", v20_slot(n) == i, "place %u: slot %u, the song's %u-th sound is slot %u", n, v20_slot(n), n, i);
        n++;
    }
    CHECK("SMK20-SN-1", n - 1u == N, "the list has %u, the song %u sounds", N, n - 1u);
    for (n = 1; n <= N; n++) {
        s = v20_slot(n);
        CHECK("SMK20-SN-1", lnp_snd_kind(lnp_song(lnp_cur), s) != LNP_SND_DRUM, "place %u is the drums (slot %u)", n, s);
        CHECK("SMK20-SN-1", s > prev || n == 1u, "place %u (slot %u) not after place %u (slot %u)", n, s, n - 1u, prev);
        prev = s;
    }
    pads_set_mode(2);
    CASE("v20 SN pads SOUNDS (REH)");
    CHECK("SMK20-SN-0", lnp_smk_stage == 2u, "SOUNDS mode (%u)", lnp_smk_stage);
    sn_lights("REH");
    for (n = 1; n <= 16u; n++) {
        uint32_t c0 = v20_chosen();
        pad_tap(QA_V20_SND_PAD(n)); frames(3);
        if (n > N) {
            CHECK("SMK20-SN-7", v20_chosen() == c0, "pad %u (no sound) changed the chosen %u -> %u", QA_V20_SND_PAD(n) + 1u,
                  c0, v20_chosen());
            continue;
        }
        CHECK("SMK20-SN-5", v20_chosen() == n, "pad %u: sound %u chosen (%u)", QA_V20_SND_PAD(n) + 1u, n, v20_chosen());
        key_on(12, 100); frames(4);
        CHECK("SMK20-SN-6", v20_place_sounds(n), "pad %u then a key: sound %u (slot %u) not heard (track %u)",
              QA_V20_SND_PAD(n) + 1u, n, v20_slot(n), v20_trk_of_place(n));
        key_off(12); frames(30);
        sn_lights("REH picked");
    }
    /* LATCH: the sound left sounding shows apart from an idle one */
    pad_tap(LNP_SP_LATCH);
    pads_set_mode(2);
    if (!lnp_latch) lnp_latch_tgl();
    pad_tap(QA_V20_SND_PAD(1)); v20_keys(12);
    pad_tap(QA_V20_SND_PAD(2)); frames(4);
    if (N >= 3u && v20_place_sounds(1))
        CHECK("SMK20-SN-8", pad_lum(QA_V20_SND_PAD(1)) > pad_lum(QA_V20_SND_PAD(3)), "LATCH: sound 1 sounding, its pad (%u) "
              "not apart from an idle one's (%u)", pad_lum(QA_V20_SND_PAD(1)), pad_lum(QA_V20_SND_PAD(3)));
    else
        FAIL("SMK20-SN-8", "LATCH: sound 1 not left sounding after another was chosen");
    sn_lights("REH LATCH");
    lnp_latch_tgl(); frames(30);
    /* SHOW: the same; nothing written */
    go_show();
    if (lnp_show) {
        CASE("v20 SN pads SOUNDS (SHOW)");
        pads_set_mode(2);
        fw = flash_writes();
        sn_lights("SHOW");
        for (n = 1; n <= N && n <= 4u; n++) {
            pad_tap(QA_V20_SND_PAD(n)); frames(3);
            CHECK("SMK20-SN-9", v20_chosen() == n, "SHOW pad %u: sound %u chosen (%u)", QA_V20_SND_PAD(n) + 1u, n, v20_chosen());
            key_on(12, 100); frames(4);
            CHECK("SMK20-SN-9", v20_place_sounds(n), "SHOW pad then a key: sound %u not heard", n);
            key_off(12); frames(30);
        }
        CHECK("SMK20-SN-10", flash_writes() == fw, "SOUNDS in SHOW wrote the flash");
        leave_show();
    } else FAIL("SMK20-SN-9", "SHOW not reached");
    pads_set_mode(0);
}

/* -------------------------------------------- 3. STAGE pads SOUND-, SOUND+, STOP >, DRUMS */
static void st_walk(uint32_t how, int32_t d, uint32_t *seq, uint32_t n)   /* how: 0 K4, 1 the pads, 2 K3 (SELECT) */
{
    uint32_t i;
    QA_V20_PLAY_PLACE(1); frames(3);
    for (i = 0; i < n; i++) {
        if (how == 0u) knob(4, d);
        else if (how == 2u) knob(3, d);
        else pad_tap(d > 0 ? QA_V20_SP_SNDP : QA_V20_SP_SNDM);
        frames(3);
        seq[i] = v20_chosen();
    }
}
static void case_v20_stage_pads(void)
{
    uint32_t N, i, sk[20], sp[20], l0, l1;
    int32_t d;
    v20st_t a;
    force_stage();
    pads_set_mode(0);
    N = v20_nsnd();
    for (int show = 0; show < 2; show++) {
        if (show) { go_show(); if (!lnp_show) { FAIL("SMK20-ST-8", "SHOW not reached"); break; } pads_set_mode(0); }
        CASE("v20 ST STAGE pads (%s)", show ? "SHOW" : "REH");
        CHECK("SMK20-ST-0", lnp_smk_stage == 1u, "the stage's pads (%u)", lnp_smk_stage);
        /* SOUND- / SOUND+ walk as K4 (SELECT) does, both ways */
        for (d = -1; d <= 1; d += 2) {
            st_walk(0, d, sk, N + 1u);
            st_walk(1, d, sp, N + 1u);
            for (i = 0; i <= N; i++)
                CHECK(show ? "SMK20-ST-8" : "SMK20-ST-1", sk[i] == sp[i], "SOUND%c step %u: %u, K4 gives %u", d > 0 ? '+' : '-',
                      i + 1u, sp[i], sk[i]);
        }
        QA_V20_PLAY_PLACE(1); frames(3);
        v20_state(&a);
        pad_tap(QA_V20_SP_SNDP); frames(3);
        CHECK(show ? "SMK20-ST-8" : "SMK20-ST-1", v20_chosen() == 2u, "SOUND+ from sound 1: %u", v20_chosen());
        v20_others("SOUND+", &a, "chosen");
        v20_state(&a);
        pad_tap(QA_V20_SP_SNDM); frames(3);
        CHECK(show ? "SMK20-ST-8" : "SMK20-ST-1", v20_chosen() == 1u, "SOUND- back: %u", v20_chosen());
        v20_others("SOUND-", &a, "chosen");
        /* STOP >: the transport */
        v20_state(&a);
        pad_tap(QA_V20_SP_STOP); frames(10);
        CHECK(show ? "SMK20-ST-8" : "SMK20-ST-3", song.playing, "STOP > (stopped): plays");
        CHECK("SMK20-ST-3", pad_lum(QA_V20_SP_STOP) > 0u, "STOP > playing: its pad dark");
        v20_others("STOP > (play)", &a, "playing scene");
        v20_state(&a);
        pad_tap(QA_V20_SP_STOP); frames(10);
        CHECK(show ? "SMK20-ST-8" : "SMK20-ST-3", !song.playing, "STOP > (playing): stops");
        v20_others("STOP > (stop)", &a, "playing scene");
        if (song.playing) { transport_req = 2; frames(5); }
        /* DRUMS: the drums muted / back, said on the screen and by the pad */
        trk[TRK_DRUM].p[P_MUTE] = 0; frames(3);
        l0 = pad_lum(QA_V20_SP_DRUMS);
        v20_state(&a);
        pad_tap(QA_V20_SP_DRUMS); frames(3);
        l1 = pad_lum(QA_V20_SP_DRUMS);
        CHECK(show ? "SMK20-ST-8" : "SMK20-ST-4", trk[TRK_DRUM].p[P_MUTE], "DRUMS: the drums muted");
        capture();
        CHECK("SMK20-ST-5", drawn("MUTED"), "DRUMS muted: the screen does not say MUTED");
        CHECK("SMK20-ST-6", l1 < l0, "DRUMS muted: its pad not dimmer (%u -> %u)", l0, l1);
        v20_others("DRUMS", &a, "dmute");
        pad_tap(QA_V20_SP_DRUMS); frames(3);
        CHECK(show ? "SMK20-ST-8" : "SMK20-ST-4", !trk[TRK_DRUM].p[P_MUTE], "DRUMS again: the drums back");
        capture();
        CHECK("SMK20-ST-5", !drawn("MUTED"), "DRUMS back: the screen still says MUTED");
        CHECK("SMK20-ST-6", pad_lum(QA_V20_SP_DRUMS) == l0, "DRUMS back: its pad as before (%u, %u)", pad_lum(QA_V20_SP_DRUMS), l0);
        trk[TRK_DRUM].p[P_MUTE] = 0;
        if (show) leave_show();
    }
    force_stage();
}

/* -------------------------------------------- 5. K4 / SELECT walk the sounds; 4 sounds with LATCH */
static void case_v20_select(void)
{
    uint32_t N, i, seq[20];
    int show;
    force_stage();
    N = v20_nsnd();
    for (show = 0; show < 2; show++) {
        if (show) { go_show(); if (!lnp_show) { FAIL("SMK20-SL-3", "SHOW not reached"); break; } }
        CASE("v20 SL K4 / SELECT (%s)", show ? "SHOW" : "REH");
        st_walk(0, 1, seq, N - 1u);
        for (i = 0; i + 1u < N; i++)
            CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", seq[i] == i + 2u, "K4 +%u from sound 1: %u, the list's %u", i + 1u, seq[i],
                  i + 2u);
        st_walk(0, -1, seq, 1);
        CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", seq[0] == 1u || seq[0] == N, "K4 -1 from sound 1: %u (1 or %u)", seq[0], N);
        st_walk(2, 1, seq, N - 1u);
        for (i = 0; i + 1u < N; i++)
            CHECK(show ? "SMK20-SL-4" : "SMK20-SL-2", seq[i] == i + 2u, "K3 (SELECT) +%u from sound 1: %u, the list's %u", i + 1u,
                  seq[i], i + 2u);
        QA_V20_PLAY_PLACE(1); frames(3);
        key_on(14, 100); frames(4);
        CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", v20_place_sounds(1), "sound 1 chosen: the keys play it");
        key_off(14); frames(30);
        if (show) leave_show();
    }
    /* LATCH, 4 sounds one after another (K4), a key each */
    force_stage();
    CASE("v20 LA 4 sounds + LATCH");
    if (N < 4u) { FAIL("SMK20-LA-0", "the song has %u sounds: 4 needed", N); return; }
    if (!lnp_latch) lnp_latch_tgl();
    QA_V20_PLAY_PLACE(1); frames(3);
    v20_keys(10);
    for (i = 2; i <= 4u; i++) {
        knob(4, 1); frames(3);
        CHECK("SMK20-LA-0", v20_chosen() == i, "K4: sound %u (%u)", i, v20_chosen());
        v20_keys(10 + i);
        CHECK("SMK20-LA-1", v20_nsounding() <= 3u, "sound %u latched: %u tracks sounding", i, v20_nsounding());
    }
    CHECK("SMK20-LA-2", !v20_place_sounds(1), "the 4th sound latched: the oldest (1) still sounds");
    for (i = 2; i <= 4u; i++)
        CHECK("SMK20-LA-3", v20_place_sounds(i), "the 4th sound latched: sound %u (not the oldest) cut", i);
    lnp_latch_tgl(); frames(40);
    {
        char why[96];
        CHECK("SMK20-LA-4", notes_quiet(why, sizeof why), "LATCH off after 4 sounds: %s", why);
    }
    release_all();
}
#endif /* QA_V20_CONTRACT */

static void v20_all(int quick)
{
    boot();
    songs_setup();
    case_v20_help();
    case_v20_screens(quick);
    v20_texts_report();
    case_v20_faders();
#if QA_V20_CONTRACT
    printf("CONTRATO: lnp_play_place / lnp_place_of found: %u sounds in the list\n", v20_nsnd());
    case_v20_sounds();
    case_v20_stage_pads();
    case_v20_select();
#else
    printf("PENDIENTE CONTRATO: SMK20-SN pads SOUNDS = the song's list (order, colours chosen/sounding/LATCH, drums out), "
           "a pad picks, the keys play it, in SHOW too\n");
    printf("PENDIENTE CONTRATO: SMK20-ST STAGE pads SOUND- SOUND+ (as SELECT), STOP > (transport), DRUMS (mute, MUTED, LED), "
           "nothing else moved, in SHOW too\n");
    printf("PENDIENTE CONTRATO: SMK20-FD-2 a fader labelled by sound (SEL / place) drives that sound's track\n");
    printf("PENDIENTE CONTRATO: SMK20-SL K4 / K3 (SELECT) walk the sounds, REH and SHOW\n");
    printf("PENDIENTE CONTRATO: SMK20-LA 4 sounds with LATCH: 3 at most sounding, the oldest cut, no hung notes\n");
#endif
}
