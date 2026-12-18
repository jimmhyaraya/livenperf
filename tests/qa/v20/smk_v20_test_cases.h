/* QA SMK-37, LIVEnPERF 2.0 "la pantalla principal muestra sonidos": the cases (included by smk_v20_test.c).
 * Ids SMK20-<area>-<n>: TX texts (T1-T3), FD faders, SN pads SOUNDS, ST pads STAGE / SONG+TRACKS, SL K3 (SELECT) and
 * K4 (ALGORITHM), LA 4 sounds + LATCH, CT the controller host (lnp_ctlh TEXT 4, STATE) and the app's STATE (28 bytes).
 * TX and FD-1/FD-3 run always; the rest with Core's contract (QA_V20_CONTRACT: lnp_play_place + lnp_place_of found). */
#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#include <ctype.h>

#if QA_V20_CONTRACT
/* THE CONTRACT (v20-sonidos/contrato-2.0-sonidos.txt v2, section 2, 3, 5): the names used, all here.
 *   lnp_place                the chosen sound's place 0..15 (LNP_NONE none)        (QA_V20_CHOSEN)
 *   lnp_nsounds()            the list's length; lnp_place_of(i) list position i -> place; lnp_list_pos(place)
 *   lnp_play_place(place)    choose it; lnp_sound_step(d) SELECT (stops at the ends); lnp_place_ringing(place),
 *   lnp_place_layer(place)   lnp_ring_stop() STOP >; lnp_drums_muted(); lnp_view_sounds(&v)
 * Pads (section 3): SOUNDS: pad n = place n (hardware slot n: top row places 1-8, bottom 9-16), lit = chosen; STAGE
 * and SONG+TRACKS: the bottom row's first four (the old T1 T2 T3 DR) SOUND-, SOUND+, STOP >, DRUMS. SMK: K3 = SELECT,
 * K4 = ALGORITHM (the tempo). */
#ifndef QA_V20_CHOSEN
#define QA_V20_CHOSEN() ((uint32_t)lnp_place)
#endif
#ifndef QA_V20_SP_SNDM
#define QA_V20_SP_SNDM 8u
#define QA_V20_SP_SNDP 9u
#define QA_V20_SP_STOP 10u
#define QA_V20_SP_DRUMS 11u
#endif
#ifndef QA_V20_SP_TAP
#define QA_V20_SP_TAP 10u                                /* (2.1, Jim 2026-12-18: STAGE's TAP, where STOP > was) */
#endif
#ifndef QA_V20_SND_PAD
#define QA_V20_SND_PAD(place) (place)
#endif
#define QA_V20_K_SELECT 3u
#define QA_V20_K_ALGO 4u
static uint32_t v20_chosen(void) { return QA_V20_CHOSEN(); }
static uint32_t v20_n(void) { return lnp_nsounds(); }
static uint32_t v20_pl(uint32_t i) { return lnp_place_of(i); }    /* list position i -> its place */
static uint32_t v20_trk_of_place(uint32_t p)             /* the synth player holding place p (NTRK none) */
{
    uint32_t t;
    for (t = 0; p < 16u && t < NPART; t++)
        if (lnp_tsnd[t] == p) return t;
    return NTRK;
}
static int v20_place_sounds(uint32_t p)
{
    uint32_t t = v20_trk_of_place(p);
    return t < NPART && sounding(t);
}
static uint32_t v20_nsounding(void)
{
    uint32_t t, c = 0;
    for (t = 0; t < NPART; t++) c += sounding(t) != 0;
    return c;
}
static void v20_keys(uint32_t k) { key_on(k, 100); frames(4); key_off(k); frames(4); }
static int v20_active(uint32_t t)                        /* a voice of player t active (its release too) */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[t].v[i].active) return 1;
    return 0;
}
static void v20_quiet(void)                              /* until no synth voice is active (its release ended), 20 s max */
{
    uint32_t i, t, a = 1;
    for (i = 0; i < 1200u && a; i++) {
        frames(1);
        for (a = 0, t = 0; t < NPART; t++) a |= (uint32_t)v20_active(t);
    }
}
static void v20_choose(uint32_t p) { lnp_play_place(p); frames(3); }
typedef struct { uint32_t chosen, playing, dmute, mutes, latch, pon, drop, scene, cur, bpm; } v20st_t;
static void v20_state(v20st_t *s)
{
    uint32_t t;
    s->chosen = v20_chosen(), s->playing = song.playing, s->dmute = trk[TRK_DRUM].p[P_MUTE] != 0;
    for (s->mutes = 0, t = 0; t < NPART; t++) s->mutes |= (trk[t].p[P_MUTE] != 0) << t;
    s->latch = lnp_latch != 0, s->pon = lnp_pon, s->drop = lnp_drop, s->scene = lnp_scene, s->cur = lnp_cur;
    s->bpm = (uint32_t)song.g[G_BPM];
}
/* what changed besides what the control may change ("chosen", "playing", "dmute", "bpm" ...) */
static void v20_others(const char *id, const char *what, const v20st_t *a, const char *may)
{
    v20st_t b;
    v20_state(&b);
#define V20O(f) CHECK(id, strstr(may, #f) || a->f == b.f, "%s also changed " #f " (%u -> %u)", what, a->f, b.f)
    V20O(chosen); V20O(playing); V20O(dmute); V20O(mutes); V20O(latch); V20O(pon); V20O(drop); V20O(scene); V20O(cur);
    V20O(bpm);
#undef V20O
}
/* the test songs: 0 and 1 as songs_setup() leaves them (15 sounds, places 0..14); 2 with holes (places 1, 4, 5 and 15
 * empty: 12 sounds, list 0 2 3 6 7 .. 14) and a LAYER, places 6 + 7 (mutual) */
#define V20_SH 2u
static void v20_songs(void)
{
    lnp_song_t *s = lnp_wget(V20_SH);
    s->snd[1].kind = s->snd[4].kind = s->snd[5].kind = LNP_SND_EMPTY;
    s->layer[6] = 8, s->layer[7] = 7;
    if (lnp_wput(V20_SH)) FAIL("SMK20-SN-0", "the song with holes not written");
}
static void v20_go(uint32_t k)                           /* song k, by its place in the set (the full TX walk may reorder it) */
{
    uint32_t i, at = k;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k) { at = i; break; }
    if (lnp_cur != k) { lnp_set_go(at); frames(10); }
    if (lnp_cur != k) { lnp_set_go(at); frames(10); }   /* (unsaved: asked, again goes) */
    if (lnp_cur != k) FAIL("SMK20-SN-0", "setup: song %u not reached (cur %u, %s, at %u, cue %u, playing %u, set %u %u %u)", k, lnp_cur, scr(), at, lnp_cue, song.playing, lnp_set.slot[0], lnp_set.slot[1], lnp_set.slot[2]);
}
static void v20_song(uint32_t k)                         /* song k on STAGE, nothing unsaved, its first sound chosen */
{
    force_stage();
    v20_go(k);
    if (lnp_latch) lnp_latch_tgl();
    if (lnp_drums_muted()) lnp_drums_mute(0);
    release_all(); frames(30);
    if (v20_n()) v20_choose(v20_pl(0));
    frames(2);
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
    {   /* (2.0, contract 3) the SMK's tips and guide say K3 = the sound, K4 = the tempo */
        int k3 = 0, k4 = 0;
        for (i = 0; i < sizeof LNP_TIPS / sizeof *LNP_TIPS + 2u * LNP_GD_N; i++) {
            const char *t = i < sizeof LNP_TIPS / sizeof *LNP_TIPS ? LNP_TIPS[i] : (i - sizeof LNP_TIPS / sizeof *LNP_TIPS) % 2u
                            ? LNP_GD_BIG[(i - sizeof LNP_TIPS / sizeof *LNP_TIPS) / 2u] : LNP_GD_SMALL[(i - sizeof LNP_TIPS / sizeof *LNP_TIPS) / 2u];
            const char *q3 = strstr(t, "K3"), *q4 = strstr(t, "K4");
            k3 |= q3 && strstr(q3, "PRESET") != 0;       /* (2.1: was SOUND) */
            k4 |= q4 && strstr(q4, "TEMPO") != 0;
        }
        CHECK("SMK20-TX-11", k3 && k4, "no tip / guide line says K3 = the sound (%d), K4 = the tempo (%d)", k3, k4);
    }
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
            if (QA_V20_CONTRACT && sel == TRK_DRUM) continue;   /* (2.0: the drums are never chosen on STAGE, contract 0) */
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
        force_stage(); song.sel = 0; frames(2);
        ui.msg[0] = 0; knob(k, 1); frames(2);
        snprintf(w, sizeof w, "STAGE K%u", k); t123_msg(w); t123_look(w);
        knob(k, -1); frames(2);
    }
    press(SPLAY); frames(20); t123_look("STAGE playing"); press(SPLAY); frames(10);
    for (k = 0; k < (quick ? 3u : 10u); k++) { t123_look("STAGE REH tips"); frames(60); }   /* (the tips turn) */
    for (f = 0; f < sizeof F; f++)
        for (sel = 0; sel < NTRK; sel++) {
            if (quick && sel != 0u && sel != TRK_DRUM) continue;
            if (QA_V20_CONTRACT && sel == TRK_DRUM) continue;   /* (the drums' pages: lnp_drums_open, below) */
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
#if QA_V20_CONTRACT
    for (p = 0; p < 4u; p++) {                           /* (2.0) the drums' four pages: GROOVE GRID KIT DRUM */
        force_stage();
        lnp_drums_open(p); frames(5);
        snprintf(w, sizeof w, "DRUMS page %u", p);
        t123_look(w);
        for (k = 5; k <= 8u && !quick; k++) { ui.msg[0] = 0; knob(k, 1); t123_msg(w); t123_look(w); knob(k, -1); }
        press(ARP); frames(5);                           /* (a sound page from a drums page: the chosen sound's again) */
        snprintf(w, sizeof w, "ARP from DRUMS page %u", p);
        t123_look(w);
    }
#endif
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
static void fd_back(const fdsnap_t *a)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++) trk[t].p[P_LEVEL] = a->lv[t], trk[t].p[P_REV] = a->rv[t], trk[t].p[P_DLY] = a->dl[t];
    song.g[G_FILT] = (int16_t)a->filt, fx_space = (uint8_t)a->space, song.g[G_DUST] = (int16_t)a->dust,
    lnp_pdepth = (uint8_t)a->pdep, ed_master = (uint8_t)a->mst;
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
        if (tr[0] == 'T' && tr[1] >= '1' && tr[1] <= '3' && !tr[2]) t = tr[1] - '1';          /* (1.x) */
        else if (!strcmp(tr, "DR") || !strncmp(tr, "DRUM", 4)) t = TRK_DRUM;
        else if (!strcmp(tr, "SEL") || !strcmp(tr, "SND") || !strcmp(tr, "SOUND") || !strcmp(tr, "PRST")) {   /* (2.1 PRST) */
#if QA_V20_CONTRACT
            t = (int)v20_trk_of_place(v20_chosen());     /* (2.0: the chosen sound, wherever it plays) */
#else
            t = (int)song.sel;
#endif
        }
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
    const char *id;
    char dest[16], tr[16], want[24], got[24];
    fdsnap_t a, b;
    for (slot = 0; slot < 12u; slot++) lnp_fad[slot] = 0;   /* (the factory's) */
    for (slot = 0; slot < 8u; slot++) {
        fd_label(slot, dest, tr);
        CASE("v20 fader %c%u = %s %s", slot < 4u ? 'A' : 'B', slot % 4u + 1u, dest, tr);
        if (!dest[0]) { FAIL("SMK20-FD-1", "GLO > FADERS: slot %u not shown (%s)", slot, scr()); continue; }
        force_stage();
        id = "SMK20-FD-1";
#if QA_V20_CONTRACT
        /* the chosen sound on a player other than the first: a key held on the first while K3 (SELECT) chooses the
         * next one (the first player busy: another takes it) */
        v20_song(0);
        key_on(10, 100); frames(4);
        knob(QA_V20_K_SELECT, 1); frames(3);
        key_off(10); frames(40);
        if (v20_trk_of_place(v20_chosen()) == 0u)
            FAIL("SMK20-FD-0", "setup: the chosen sound (place %u) still on the first player", v20_chosen());
        if (!strcmp(tr, "SND") || !strcmp(tr, "PRST")) id = "SMK20-FD-2";
#else
        song.sel = 0; frames(2);
#endif
        if (!fd_expect(dest, tr, want, sizeof want)) { FAIL(id, "label '%s %s' names nothing known", dest, tr); continue; }
        fd_snap(&a);
        fd_sweep_stage(slot);
        fd_snap(&b);
        fd_diff(&a, &b, got, sizeof got);
        CHECK(id, !strcmp(want, got), "the label says %s %s (%s) but the fader moved '%s'", dest, tr, want, got);
        fd_back(&a);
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
                CHECK("SMK20-FD-3", trk[t].p[P_LEVEL] == l0[t], "QF-05: player %u's LEVEL moved in SHOW stays after it (%d, was %d)",
                      t, trk[t].p[P_LEVEL], l0[t]);
            CHECK("SMK20-FD-3", !lnp_unsaved(), "QF-05: after SHOW the song reads unsaved (the faders' moves kept)");
        } else FAIL("SMK20-FD-3", "SHOW not reached (%s)", scr());
    }
}

/* ================================================================ 2, 3, 5, 6: Core's contract ================= */
#if QA_V20_CONTRACT
/* -------------------------------------------- 2. pads SOUNDS: place n, lit = chosen */
static uint32_t sn_lum_max(uint32_t p, uint32_t nf, uint32_t *mn)   /* a pad's light over nf frames: max (and min) */
{
    uint32_t i, l, mx = 0;
    *mn = ~0u;
    for (i = 0; i < nf; i++) {
        frames(1);
        l = pad_lum(p);
        if (l > mx) mx = l;
        if (l < *mn) *mn = l;
    }
    return mx;
}
static void sn_lights(const char *where)
{
    uint32_t p, c = v20_chosen(), ly = c < 16u ? lnp_place_layer(c) : LNP_NONE, lc;
    frames(1);
    lc = c < 16u ? pad_lum(QA_V20_SND_PAD(c)) : 0u;
    for (p = 0; p < 16u; p++) {
        uint32_t l = pad_lum(QA_V20_SND_PAD(p));
        if (lnp_list_pos(p) == LNP_NONE)
            CHECK("SMK20-SN-2", l == 0u, "%s: pad %u (place %u empty) lit (%u)", where, QA_V20_SND_PAD(p) + 1u, p + 1u, l);
        else {
            CHECK("SMK20-SN-3", l > 0u, "%s: pad %u (place %u, a sound) dark", where, QA_V20_SND_PAD(p) + 1u, p + 1u);
            if (c < 16u && p != c)
                CHECK("SMK20-SN-4", lc > l, "%s: the chosen place %u's pad (%u) not brighter than place %u's (%u)", where, c + 1u,
                      lc, p + 1u, l);
        }
    }
    if (ly < 16u) {
        uint32_t o, li = 0;
        for (o = 0; o < 16u; o++)
            if (o != c && o != ly && lnp_list_pos(o) != LNP_NONE && !lnp_place_ringing(o)) { li = pad_lum(QA_V20_SND_PAD(o)); break; }
        CHECK("SMK20-SN-11", pad_lum(QA_V20_SND_PAD(ly)) > li && pad_lum(QA_V20_SND_PAD(ly)) < lc, "%s: the LAYER partner "
              "(place %u, %u) not apart from the chosen (%u) and an idle one (%u)", where, ly + 1u, pad_lum(QA_V20_SND_PAD(ly)), lc, li);
    }
}
static void case_v20_sounds(void)
{
    uint32_t i, p, n, prev = 0, c0;
    unsigned long fw;
    lnp_vsounds_t v;
    v20_song(V20_SH);
    CASE("v20 SN the list (song with holes)");
    CHECK("SMK20-SN-0", lnp_cur == V20_SH && v20_n() == 12u, "the song with holes: cur %u, %u sounds (12)", lnp_cur, v20_n());
    /* the list = the places with a sound, in place order, the drums out; list_pos its inverse */
    for (n = 0, p = 0; p < 16u; p++) {
        if (lnp_snd_kind(lnp_song(lnp_cur), p) != LNP_SND_PART) {
            CHECK("SMK20-SN-1", lnp_list_pos(p) == LNP_NONE, "empty place %u: list position %u", p + 1u, lnp_list_pos(p));
            continue;
        }
        CHECK("SMK20-SN-1", v20_pl(n) == p && lnp_list_pos(p) == n, "list %u: place %u (place_of %u, list_pos %u)", n + 1u, p + 1u,
              v20_pl(n), lnp_list_pos(p));
        n++;
    }
    CHECK("SMK20-SN-1", n == v20_n() && v20_pl(n) == LNP_NONE, "the list has %u, the song %u sounds (place_of past the end %u)",
          v20_n(), n, v20_pl(n));
    for (i = 1; i < v20_n(); i++) {
        CHECK("SMK20-SN-1", v20_pl(i) > prev, "list %u (place %u) not after list %u (place %u)", i + 1u, v20_pl(i), i, prev);
        prev = v20_pl(i);
    }
    lnp_view_sounds(&v);
    CHECK("SMK20-SN-1", v.n == v20_n(), "lnp_view_sounds: n %u, the list %u", v.n, v20_n());
    for (i = 0; i < v.n && i < 16u; i++)
        CHECK("SMK20-SN-1", v.s[i].place == v20_pl(i), "lnp_view_sounds: row %u place %u, the list's %u", i, v.s[i].place, v20_pl(i));
    CHECK("SMK20-SN-1", v.sel == lnp_list_pos(v20_chosen()), "lnp_view_sounds: sel %u, the chosen one's list position %u", v.sel,
          lnp_list_pos(v20_chosen()));
    pads_set_mode(2);
    CASE("v20 SN pads SOUNDS (REH)");
    CHECK("SMK20-SN-0", lnp_smk_stage == 2u, "SOUNDS mode (%u)", lnp_smk_stage);
    sn_lights("REH");
    for (p = 0; p < 16u; p++) {
        c0 = v20_chosen();
        ui.msg[0] = 0;
        pad_tap(QA_V20_SND_PAD(p)); frames(3);
        if (lnp_list_pos(p) == LNP_NONE) {
            CHECK("SMK20-SN-7", v20_chosen() == c0, "pad %u (place %u empty) changed the chosen %u -> %u", QA_V20_SND_PAD(p) + 1u,
                  p + 1u, c0, v20_chosen());
            CHECK("SMK20-SN-7", ui.msg[0] && !t123_at(ui.msg), "pad %u (place %u empty): said '%s'", QA_V20_SND_PAD(p) + 1u, p + 1u,
                  ui.msg);
            continue;
        }
        CHECK("SMK20-SN-5", v20_chosen() == p, "pad %u: place %u chosen (%u)", QA_V20_SND_PAD(p) + 1u, p + 1u, v20_chosen());
        key_on(12, 100); frames(4);
        CHECK("SMK20-SN-6", v20_place_sounds(p) && song.sel == v20_trk_of_place(p), "pad %u then a key: place %u not heard "
              "(player %u, the keys' %u)", QA_V20_SND_PAD(p) + 1u, p + 1u, v20_trk_of_place(p), song.sel);
        if (lnp_place_layer(p) < 16u)
            CHECK("SMK20-SN-12", v20_place_sounds(lnp_place_layer(p)), "place %u's LAYER (place %u) not heard with it", p + 1u,
                  lnp_place_layer(p) + 1u);
        if (lnp_place_layer(p) < 16u)                    /* (its LAYER played with it: "+ LAYER", not ">") */
            CHECK("SMK20-SN-13", !lnp_place_ringing(lnp_place_layer(p)), "place %u held: its LAYER partner (place %u) shown "
                  "ringing (>)", p + 1u, lnp_place_layer(p) + 1u);
        key_off(12); v20_quiet();
        sn_lights("REH chosen");
    }
    /* LATCH: the sound left ringing shows apart from an idle one (it blinks). LATCH turned on with it chosen */
    if (lnp_latch) lnp_latch_tgl();
    pad_tap(QA_V20_SND_PAD(0)); frames(3);
    lnp_latch_tgl();
    v20_keys(12);
    pad_tap(QA_V20_SND_PAD(2)); frames(4);
    if (lnp_place_ringing(0) && v20_place_sounds(0)) {
        uint32_t mn, mx = sn_lum_max(QA_V20_SND_PAD(0), 48, &mn), mi, ix = sn_lum_max(QA_V20_SND_PAD(3), 48, &mi);
        CHECK("SMK20-SN-8", mx != mn || mx != ix, "LATCH: place 1 ringing, its pad (%u..%u) as an idle one's (%u)", mn, mx, ix);
    } else
        FAIL("SMK20-SN-8", "LATCH: place 1 not left ringing after another was chosen (ringing %d, sounds %d)", lnp_place_ringing(0),
             v20_place_sounds(0));
    sn_lights("REH LATCH");
    if (lnp_latch) lnp_latch_tgl();
    lnp_ring_stop(); v20_quiet();
    /* SHOW: the same; nothing written */
    go_show();
    if (lnp_show) {
        CASE("v20 SN pads SOUNDS (SHOW)");
        v20_go(V20_SH); frames(10);
        pads_set_mode(2);
        fw = flash_writes();
        sn_lights("SHOW");
        for (i = 0; i < v20_n() && i < 5u; i++) {
            p = v20_pl(i);
            pad_tap(QA_V20_SND_PAD(p)); frames(3);
            CHECK("SMK20-SN-9", v20_chosen() == p, "SHOW pad %u: place %u chosen (%u)", QA_V20_SND_PAD(p) + 1u, p + 1u, v20_chosen());
            key_on(12, 100); frames(4);
            CHECK("SMK20-SN-9", v20_place_sounds(p), "SHOW pad then a key: place %u not heard", p + 1u);
            key_off(12); v20_quiet();
            sn_lights("SHOW chosen");
        }
        c0 = v20_chosen();
        pad_tap(QA_V20_SND_PAD(1)); frames(3);
        CHECK("SMK20-SN-9", v20_chosen() == c0, "SHOW: pad of an empty place changed the chosen %u -> %u", c0, v20_chosen());
        CHECK("SMK20-SN-10", flash_writes() == fw, "SOUNDS in SHOW wrote the flash");
        leave_show();
    } else FAIL("SMK20-SN-9", "SHOW not reached");
    pads_set_mode(0);
    v20_song(0);
}

/* -------------------------------------------- 3. STAGE pads SOUND-, SOUND+, STOP >, DRUMS */
static void st_walk(uint32_t how, int32_t d, uint32_t *seq, uint32_t n)   /* how: 0 K3 (SELECT), 1 the pads */
{
    uint32_t i;
    v20_choose(d > 0 ? v20_pl(0) : v20_pl(v20_n() - 1u));
    for (i = 0; i < n; i++) {
        if (how == 0u) knob(QA_V20_K_SELECT, d);
        else pad_tap(d > 0 ? QA_V20_SP_SNDP : QA_V20_SP_SNDM);
        frames(3);
        seq[i] = v20_chosen();
    }
}
static void st_four(int show, uint32_t mode)             /* mode 0 STAGE, 3 SONG+TRACKS */
{
    uint32_t N, i, sk[20], sp[20], l0, l1, a0, b0;
    int32_t d;
    v20st_t a;
    const char *i1 = show ? "SMK20-ST-8" : mode ? "SMK20-ST-11" : "SMK20-ST-1";
    N = v20_n();
    pads_set_mode(mode);
    CHECK(i1, lnp_smk_stage == (mode ? 3u : 1u), "pads mode %u: taken (%u)", mode, lnp_smk_stage);
    /* SOUND- / SOUND+ = SELECT (K3), both ways, stopping at the ends */
    for (d = -1; d <= 1; d += 2) {
        st_walk(0, d, sk, N + 1u);
        st_walk(1, d, sp, N + 1u);
        for (i = 0; i <= N; i++)
            CHECK(i1, sk[i] == sp[i], "SOUND%c step %u: place %u, K3 (SELECT) gives %u", d > 0 ? '+' : '-', i + 1u, sp[i], sk[i]);
        CHECK("SMK20-ST-2", sp[N] == (d > 0 ? v20_pl(N - 1u) : v20_pl(0)), "SOUND%c past the end: place %u (stops at %u)",
              d > 0 ? '+' : '-', sp[N], d > 0 ? v20_pl(N - 1u) : v20_pl(0));
    }
    v20_choose(v20_pl(0)); frames(1);
    CHECK("SMK20-ST-2", pad_lum(QA_V20_SP_SNDM) == 0u && pad_lum(QA_V20_SP_SNDP) > 0u, "the first sound: SOUND- dark (%u), "
          "SOUND+ lit (%u)", pad_lum(QA_V20_SP_SNDM), pad_lum(QA_V20_SP_SNDP));
    v20_choose(v20_pl(N - 1u)); frames(1);
    CHECK("SMK20-ST-2", pad_lum(QA_V20_SP_SNDP) == 0u && pad_lum(QA_V20_SP_SNDM) > 0u, "the last sound: SOUND+ dark (%u), "
          "SOUND- lit (%u)", pad_lum(QA_V20_SP_SNDP), pad_lum(QA_V20_SP_SNDM));
    v20_choose(v20_pl(0));
    v20_state(&a);
    pad_tap(QA_V20_SP_SNDP); frames(3);
    CHECK(i1, v20_chosen() == v20_pl(1), "SOUND+ from the first: place %u (%u)", v20_pl(1), v20_chosen());
    v20_others("SMK20-ST-7", "SOUND+", &a, "chosen");
    v20_state(&a);
    pad_tap(QA_V20_SP_SNDM); frames(3);
    CHECK(i1, v20_chosen() == v20_pl(0), "SOUND- back: %u", v20_chosen());
    v20_others("SMK20-ST-7", "SOUND-", &a, "chosen");
    if (!mode) {                                         /* (2.1) STAGE: TAP, as REC (STOP > on SONG+TRACKS' pads) */
        uint32_t t0 = fm1_ms, seen0 = 0, seen1 = 0, k;
        int16_t b0 = song.g[G_BPM];
        v20_state(&a);
        CHECK("SMK21-TAP-1", lnp_smk_stage == 1u, "STAGE: pads %u", lnp_smk_stage);
        for (i = 0; i < 5u; i++) {                       /* 30 frames, 480 ms apart: 125 BPM */
            if (!i) t0 = fm1_ms;
            pad_on(QA_V20_SP_TAP, 100); frames(1);
            if (!i) CHECK("SMK21-TAP-2", lnp_tp_t[lnp_tp_j & 15u] == t0, "TAP pad: the hit's ms (%u), not the frame's (%u)",
                          lnp_tp_t[lnp_tp_j & 15u], t0);
            if (!i) CHECK("SMK21-TAP-3", pad_lum(QA_V20_SP_TAP) == 600u, "TAP pad held: white (%u)", pad_lum(QA_V20_SP_TAP));
            pad_off(QA_V20_SP_TAP); frames(29);
        }
        CHECK("SMK21-TAP-1", song.g[G_BPM] == 125 && b0 != 125, "TAP pad x5 at 480 ms: 125 BPM (%d, was %d)", song.g[G_BPM], b0);
        v20_others("SMK21-TAP-1", "TAP", &a, "bpm");
        CHECK("SMK21-TAP-1", !lnp_unsaved(), "TAP pad: the tempo momentary, not unsaved");
        for (k = 0; k < 60u; k++) {                      /* (the light: PLAY's, lit on the beats, dark between) */
            frames(1);
            if (pad_lum(QA_V20_SP_TAP)) seen1++; else seen0++;
            CHECK("SMK21-TAP-4", (pad_lum(QA_V20_SP_TAP) != 0u) == (lnp_pled != 1u), "TAP light %u, PLAY's clock state %u",
                  pad_lum(QA_V20_SP_TAP), lnp_pled);
        }
        CHECK("SMK21-TAP-4", seen0 && seen1, "TAP: lit on the beats (%u), dark between (%u)", seen1, seen0);
        if (lnp_bg && !song.playing) { transport_req = 2; frames(5); }   /* (the background clock off again) */
        song.g[G_BPM] = b0, lnp_bpm_mom = b0;
        frames(3);
    } else {
    /* STOP >: lets go the sounds still ringing (LATCH), not the chosen one; not the transport */
    v20_state(&a);
    ui.msg[0] = 0;
    pad_tap(QA_V20_SP_STOP); frames(3);
    v20_others("SMK20-ST-7", "STOP > (nothing ringing)", &a, "");
    CHECK("SMK20-ST-3", pad_lum(QA_V20_SP_STOP) == 0u, "nothing ringing: STOP > lit (%u)", pad_lum(QA_V20_SP_STOP));
    /* a sound latched (LATCH on with it chosen), another chosen and played: STOP > lets the first go, not the chosen */
    if (lnp_latch) lnp_latch_tgl();
    v20_choose(v20_pl(0));
    lnp_latch_tgl();
    v20_keys(10);
    a0 = v20_pl(0), b0 = v20_pl(1);
    pad_tap(QA_V20_SP_SNDP); frames(3);
    key_on(15, 100); frames(4);                          /* (the chosen one sounding too: STOP > leaves it) */
    CHECK("SMK20-ST-3", lnp_place_ringing(a0) && v20_place_sounds(a0), "setup: place %u latched, another chosen: not ringing "
          "(%d, sounds %d)", a0 + 1u, lnp_place_ringing(a0), v20_place_sounds(a0));
    CHECK("SMK20-ST-3", pad_lum(QA_V20_SP_STOP) > 0u, "place %u ringing: STOP > dark", a0 + 1u);
    v20_state(&a);
    pad_tap(QA_V20_SP_STOP); frames(3);
    CHECK(show ? "SMK20-ST-8" : "SMK20-ST-3", !v20_place_sounds(a0), "STOP >: place %u still sounds", a0 + 1u);
    CHECK(show ? "SMK20-ST-8" : "SMK20-ST-3", v20_chosen() == b0 && v20_place_sounds(b0), "STOP >: the chosen one (place %u, "
          "chosen %u) cut too (sounds %d)", b0 + 1u, v20_chosen(), v20_place_sounds(b0));
    v20_others("SMK20-ST-7", "STOP >", &a, "latch");     /* (LATCH: it was the stopped sound's) */
    key_off(15);
    v20_quiet();
    CHECK("SMK20-ST-3", !lnp_place_ringing(a0) && pad_lum(QA_V20_SP_STOP) == 0u, "STOP > done, quiet: place %u ringing %d, "
          "STOP > lit %u", a0 + 1u, lnp_place_ringing(a0), pad_lum(QA_V20_SP_STOP));
    if (lnp_latch) lnp_latch_tgl();
    /* a note played and let go (no LATCH, no key held, no arp), another sound chosen: the first does not ring (>) */
    v20_choose(v20_pl(2)); v20_keys(10);
    pad_tap(QA_V20_SP_SNDP); frames(3);
    CHECK("SMK20-ST-12", !lnp_place_ringing(v20_pl(2)) && pad_lum(QA_V20_SP_STOP) == 0u, "a note let go on place %u, another "
          "chosen: shown ringing %d (only its release fading), STOP > lit %u", v20_pl(2) + 1u, lnp_place_ringing(v20_pl(2)),
          pad_lum(QA_V20_SP_STOP));
    v20_quiet();
    /* STOP > with the transport playing: it keeps playing (REH: SHOW's PLAY / END are another area's) */
    if (!show) { press(SPLAY); frames(10); }
    if (song.playing) {
        pad_tap(QA_V20_SP_STOP); frames(10);
        CHECK("SMK20-ST-3", song.playing, "STOP > (the transport playing): it stopped the transport");
        press(SPLAY); frames(10);
    }
    }                                                    /* (2.1: STOP >, SONG+TRACKS only) */
    if (song.playing) { transport_req = 2; frames(5); }
    /* DRUMS: the drums muted / back, said on the screen and by the pad */
    if (lnp_drums_muted()) lnp_drums_mute(0);
    frames(3);
    l0 = pad_lum(QA_V20_SP_DRUMS);
    v20_state(&a);
    pad_tap(QA_V20_SP_DRUMS); frames(3);
    l1 = pad_lum(QA_V20_SP_DRUMS);
    CHECK(show ? "SMK20-ST-8" : "SMK20-ST-4", lnp_drums_muted() && trk[TRK_DRUM].p[P_MUTE], "DRUMS: the drums muted (%d, %d)",
          lnp_drums_muted(), trk[TRK_DRUM].p[P_MUTE]);
    capture();
    CHECK("SMK20-ST-5", drawn("MUTED"), "DRUMS muted: the screen does not say MUTED");
    CHECK("SMK20-ST-6", l1 < l0 && l1 > 0u, "DRUMS muted: its pad not dimmer (%u -> %u)", l0, l1);
    v20_others("SMK20-ST-7", "DRUMS", &a, "dmute");
    if (!show && !mode)
        CHECK("SMK20-ST-10", lnp_unsaved(), "REH: the drums muted (saved with the song) not an unsaved change");
    pad_tap(QA_V20_SP_DRUMS); frames(3);
    CHECK(show ? "SMK20-ST-8" : "SMK20-ST-4", !lnp_drums_muted() && !trk[TRK_DRUM].p[P_MUTE], "DRUMS again: the drums back");
    capture();
    CHECK("SMK20-ST-5", !drawn("DRUMS MUTED"), "DRUMS back: the screen still says DRUMS MUTED");
    CHECK("SMK20-ST-6", pad_lum(QA_V20_SP_DRUMS) == l0, "DRUMS back: its pad as before (%u, %u)", pad_lum(QA_V20_SP_DRUMS), l0);
    if (mode) {                                          /* SONG+TRACKS: 13 LATCH, 14 dark */
        uint32_t la = lnp_latch != 0;
        pad_tap(12); frames(3);
        CHECK("SMK20-ST-11", (lnp_latch != 0) != la, "SONG+TRACKS pad 13: LATCH (%u -> %u)", la, lnp_latch != 0);
        pad_tap(12); frames(3);
        v20_state(&a);
        pad_tap(13); frames(3);
        CHECK("SMK20-ST-11", pad_lum(13) == 0u, "SONG+TRACKS pad 14 lit (%u)", pad_lum(13));
        v20_others("SMK20-ST-11", "SONG+TRACKS pad 14", &a, "");
    }
    pads_set_mode(0);
}
static void case_v20_stage_pads(void)
{
    int show;
    unsigned long fw;
    for (show = 0; show < 2; show++) {
        v20_song(0);
        if (show) { go_show(); if (!lnp_show) { FAIL("SMK20-ST-8", "SHOW not reached"); break; } }
        fw = flash_writes();
        CASE("v20 ST STAGE pads (%s)", show ? "SHOW" : "REH");
        st_four(show, 0);
        CASE("v20 ST SONG+TRACKS pads (%s)", show ? "SHOW" : "REH");
        st_four(show, 3);
        if (show) {
            /* SHOW: the drums' mute is momentary: the next song brings its own state back; nothing written */
            CASE("v20 ST DRUMS in SHOW, the next song");
            pads_set_mode(0);
            if (lnp_drums_muted()) lnp_drums_mute(0);
            pad_tap(QA_V20_SP_DRUMS); frames(3);
            v20_go(1); frames(10);
            CHECK("SMK20-ST-9", lnp_cur == 1u && !lnp_drums_muted(), "SHOW: drums muted, the next song (cur %u): still muted (%d)",
                  lnp_cur, lnp_drums_muted());
            v20_go(0); frames(10);
            CHECK("SMK20-ST-9", !lnp_drums_muted(), "SHOW: back on the song: its drums muted (%d)", lnp_drums_muted());
            CHECK("SMK20-ST-9", flash_writes() == fw, "SHOW: the four pads wrote the flash (%lu)", flash_writes() - fw);
            leave_show();
            CHECK("SMK20-ST-9", !lnp_drums_muted() && !lnp_unsaved(), "after SHOW: drums muted %d, unsaved %d", lnp_drums_muted(),
                  lnp_unsaved());
        }
    }
    v20_song(0);
}

/* -------------------------------------------- 5. K3 = SELECT (the sounds), K4 = ALGORITHM (the tempo); LATCH */
static void case_v20_select(void)
{
    uint32_t N, i, seq[20];
    int show;
    v20st_t a;
    for (show = 0; show < 2; show++) {
        v20_song(show ? 0u : V20_SH);                    /* (REH: the song with holes; SHOW: song 0) */
        if (show) { go_show(); if (!lnp_show) { FAIL("SMK20-SL-3", "SHOW not reached"); break; } }
        N = v20_n();
        CASE("v20 SL K3 / K4 (%s)", show ? "SHOW" : "REH");
        st_walk(0, 1, seq, N);
        for (i = 0; i + 1u < N; i++)
            CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", seq[i] == v20_pl(i + 1u), "K3 +%u from the first: place %u, the list's %u",
                  i + 1u, seq[i], v20_pl(i + 1u));
        CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", seq[N - 1u] == v20_pl(N - 1u) && strstr(ui.msg, "LAST"), "K3 past the last: "
              "place %u (stops at %u), said '%s'", seq[N - 1u], v20_pl(N - 1u), ui.msg);
        st_walk(0, -1, seq, N);
        for (i = 0; i + 1u < N; i++)
            CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", seq[i] == v20_pl(N - 2u - i), "K3 -%u from the last: place %u, the list's %u",
                  i + 1u, seq[i], v20_pl(N - 2u - i));
        CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", seq[N - 1u] == v20_pl(0), "K3 before the first: place %u (stops at %u)",
              seq[N - 1u], v20_pl(0));
        v20_choose(v20_pl(1));
        key_on(14, 100); frames(4);
        CHECK(show ? "SMK20-SL-3" : "SMK20-SL-1", v20_place_sounds(v20_pl(1)) && song.sel == v20_trk_of_place(v20_pl(1)),
              "place %u chosen: the keys don't play it", v20_pl(1) + 1u);
        key_off(14); frames(30);
        /* K4: the tempo, the chosen sound stays */
        v20_state(&a);
        knob(QA_V20_K_ALGO, 1); frames(3);
        CHECK(show ? "SMK20-SL-4" : "SMK20-SL-2", (uint32_t)song.g[G_BPM] == a.bpm + 1u, "K4 +1: BPM %u -> %d", a.bpm, song.g[G_BPM]);
        v20_others(show ? "SMK20-SL-4" : "SMK20-SL-2", "K4 +1", &a, "bpm");
        knob(QA_V20_K_ALGO, -1); frames(3);
        CHECK(show ? "SMK20-SL-4" : "SMK20-SL-2", (uint32_t)song.g[G_BPM] == a.bpm, "K4 -1: BPM back %u (%d)", a.bpm, song.g[G_BPM]);
        if (show) leave_show();
    }
    /* 4 sounds one after another (K3), each left sounding on its own (the first LATCHed, the next two a key held): 3
     * players, so the 4th cuts the one chosen longest ago (contract 2, the player choice) */
    v20_song(0);
    CASE("v20 LA 4 sounds + LATCH");
    N = v20_n();
    if (N < 4u) { FAIL("SMK20-LA-0", "the song has %u sounds: 4 needed", N); return; }
    v20_choose(v20_pl(0));
    lnp_latch_tgl();
    v20_keys(10);
    for (i = 1; i < 4u; i++) {
        knob(QA_V20_K_SELECT, 1); frames(3);
        CHECK("SMK20-LA-0", v20_chosen() == v20_pl(i), "K3: place %u (%u)", v20_pl(i), v20_chosen());
        key_on(10 + i, 100); frames(4);                  /* (held) */
        CHECK("SMK20-LA-1", v20_nsounding() <= 3u, "sound %u: %u players sounding", i + 1u, v20_nsounding());
    }
    CHECK("SMK20-LA-2", !v20_place_sounds(v20_pl(0)), "the 4th sound: the oldest (place %u, LATCHed) still sounds", v20_pl(0) + 1u);
    for (i = 1; i < 4u; i++)
        CHECK("SMK20-LA-3", v20_place_sounds(v20_pl(i)), "the 4th sound: place %u (not the oldest) cut", v20_pl(i) + 1u);
    for (i = 1; i < 3u; i++)
        CHECK("SMK20-LA-3", lnp_place_ringing(v20_pl(i)), "place %u held, another chosen: not ringing (>)", v20_pl(i) + 1u);
    for (i = 1; i < 4u; i++) key_off(10 + i);
    frames(4);
    if (lnp_latch) lnp_latch_tgl();
    lnp_ring_stop(); v20_quiet();
    {
        char why[96];
        CHECK("SMK20-LA-4", notes_quiet(why, sizeof why), "4 sounds, LATCH off + STOP >: %s", why);
    }
    release_all();
    /* the LATCHed sound kept while a player is only fading out: LATCH on place 1, then 3 sounds chosen one after another,
     * a short note each (let go): the 4th takes a player whose note was let go, not the LATCHed one */
    v20_song(0);
    CASE("v20 LA LATCH kept, short notes");
    v20_choose(v20_pl(0));
    lnp_latch_tgl();
    v20_keys(10);
    for (i = 1; i < 4u; i++) {
        knob(QA_V20_K_SELECT, 1); frames(3);
        v20_keys(10 + i);                                /* (key down 64 ms, up 64 ms: the next one at once) */
    }
    CHECK("SMK20-LA-5", v20_place_sounds(v20_pl(0)) && lnp_latch, "LATCH on place %u, 3 more sounds played short: the LATCHed one "
          "cut (sounds %d) and LATCH %s (players: %u %u %u)", v20_pl(0) + 1u, v20_place_sounds(v20_pl(0)), lnp_latch ? "on" : "OFF",
          lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2]);
    if (lnp_latch) lnp_latch_tgl();
    lnp_ring_stop(); v20_quiet(); release_all();
    /* LATCH on, then another sound chosen. QF-43 decided (coordinator / UX, 17-dic-2026): LATCH stays on the player it
     * was turned on with: the other sound's key let go stops, LATCH still on (its LED); back on the first sound its key
     * latches. (Inverted: until then this case wanted the other sound latched, SMK20-LA-6 "CRITERIO".) */
    v20_song(0);
    CASE("v20 LA LATCH, another sound");
    {
        uint32_t p0 = v20_chosen();
        lnp_latch_tgl();
        knob(QA_V20_K_SELECT, 1); frames(3);
        v20_keys(12); frames(10);
        CHECK("SMK20-LA-6", !v20_place_sounds(v20_chosen()) && lnp_latch, "QF-43: LATCH on with place %u, then place %u "
              "chosen: its key let go %s (want: stops), LATCH %s (want: on, on the first player)", p0 + 1u,
              v20_chosen() + 1u, v20_place_sounds(v20_chosen()) ? "still sounds" : "stops", lnp_latch ? "on" : "OFF");
        knob(QA_V20_K_SELECT, -1); frames(3);
        v20_keys(12); frames(10);
        CHECK("SMK20-LA-6", v20_chosen() != p0 || v20_place_sounds(p0), "QF-43: back on place %u (LATCH's): its key let "
              "go does not latch (chosen %u)", p0 + 1u, v20_chosen() + 1u);
    }
    if (lnp_latch) lnp_latch_tgl();
    lnp_ring_stop(); v20_quiet(); release_all();
}

/* QF-54 (e6db836): the tempo always in sight on STAGE, REH and SHOW (the SMK's header has its marks: no room there,
 * the tempo goes on the key line "C MAJ 4/4 106"). 2 and 3 digits: a text drawn holding the BPM as a word */
static int v20_word_in(const char *s, const char *w)
{
    const char *q = s;
    size_t n = strlen(w);
    while ((q = strstr(q, w)) != NULL) {
        int a = q == s || q[-1] == ' ', b = q[n] == 0 || q[n] == ' ';
        if (a && b) return 1;
        q++;
    }
    return 0;
}
static void v20_bpm_to(int16_t b)                       /* K4 one detent at a time (no acceleration) */
{
    uint32_t g;
    for (g = 0; g < 300u && song.g[G_BPM] != b; g++) {
        knob(QA_V20_K_ALGO, song.g[G_BPM] < b ? 1 : -1);
        frames(12);
    }
}
static void case_v20_bpm(void)
{
    static const int16_t bp[] = {92, 106, 140};
    uint32_t i, k, has;
    int show;
    char w[8], where[40];
    int16_t b0;
    for (show = 0; show < 2; show++) {
        v20_song(0);
        if (show) { go_show(); if (!lnp_show) { FAIL("SMK20-BPM-1", "SHOW not reached"); break; } }
        CASE("v20 BPM in sight (%s), QF-54", show ? "SHOW" : "REH");
        b0 = song.g[G_BPM];
        for (k = 0; k < sizeof bp / sizeof bp[0]; k++) {
            v20_bpm_to(bp[k]);
            capture();
            snprintf(w, sizeof w, "%d", song.g[G_BPM]);
            for (i = 0, has = 0; i < qa_txt_n; i++)
                has |= (unsigned)v20_word_in(qa_txt_log[i], w);
            snprintf(where, sizeof where, "%s %s", show ? "SHOW" : "STAGE", scr());
            CHECK("SMK20-BPM-1", song.g[G_BPM] == bp[k] && has, "%s: BPM %d (asked %d): \"%s\" not drawn on STAGE", where,
                  song.g[G_BPM], bp[k], w);
        }
        v20_bpm_to(b0);
        if (show) leave_show();
    }
    v20_song(0);
}

/* -------------------------------------------- 6. the controller host (lnp_ctlh) and the app's STATE */
static int ct_state(uint8_t *a)                          /* lnp_ctlh's STATE (06), as sent: its 8 bytes */
{
    uint8_t cur[80];
    uint32_t nc = 0, got = 0, k;
    so_r = so_w;
    lnp_ctlh_due |= 4u;
    if (!lnp_ctlh_one(2))
        return 0;
    while (so_r != so_w) {
        uint32_t pkt = sx_out_q[so_r % SXQ], cin = pkt & 15u, nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        so_r++;
        for (k = 0; k < nb; k++) {
            uint8_t b = (uint8_t)(pkt >> (8u * (k + 1u)));
            if (b == 0xF0u) nc = 0;
            if (nc < sizeof cur) cur[nc++] = b;
            if (b == 0xF7u && nc >= 14u && cur[4] == 6u) memcpy(a, cur + 5, 8), got = 1;
        }
    }
    return (int)got;
}
static void ct_check(const char *where)
{
    char b[24], w[24];
    uint8_t s[LNP_SV_N], a[8];
    uint32_t p, c = v20_chosen(), ly = c < 16u ? lnp_place_layer(c) : LNP_NONE, ring[3] = {0, 0, 0};
    lnp_ctlh_text(4, b);
    if (c < 16u && lnp_list_pos(c) != LNP_NONE) snprintf(w, sizeof w, "%u/%u", lnp_list_pos(c) + 1u, v20_n());
    else w[0] = 0;
    CHECK("SMK20-CT-1", !strcmp(b, w), "%s: controller TEXT 4 '%s', the sound in the list '%s'", where, b, w);
    CHECK("SMK20-CT-1", !t123_at(b), "%s: controller TEXT 4 names T1-T3 '%s'", where, b);
    if (ct_state(a))
        CHECK("SMK20-CT-2", a[3] == (c < 16u ? c : 127u), "%s: controller STATE byte 3 %u, the chosen place %u", where, a[3],
              c < 16u ? c : 127u);
    else FAIL("SMK20-CT-2", "%s: controller STATE not sent", where);
    CHECK("SMK20-CT-3", LNP_SV_N == 28u, "the app's STATE: %u bytes (28)", (unsigned)LNP_SV_N);
    lnp_sv_fill(s);
    for (p = 0; p < 16u; p++)
        if (p != c && lnp_place_ringing(p)) ring[p / 7u] |= 1u << (p % 7u);
    CHECK("SMK20-CT-3", s[0] == 1u && s[13] == (song.sel & 127u), "%s: STATE byte 0 %u (1), 13 %u (song.sel %u)", where, s[0], s[13],
          song.sel);
    CHECK("SMK20-CT-3", s[21] == (c < 16u ? c : 127u) && s[22] == v20_n() && s[23] == (lnp_drums_muted() != 0),
          "%s: STATE 21-23 %u %u %u: the chosen %u, %u sounds, drums muted %d", where, s[21], s[22], s[23], c, v20_n(),
          lnp_drums_muted());
    CHECK("SMK20-CT-3", s[24] == ring[0] && s[25] == ring[1] && s[26] == ring[2], "%s: STATE 24-26 (ringing) %02x %02x %02x, "
          "%02x %02x %02x", where, s[24], s[25], s[26], ring[0], ring[1], ring[2]);
    CHECK("SMK20-CT-3", s[27] == (ly < 16u ? ly + 1u : 0u), "%s: STATE 27 %u, the LAYER partner + 1 %u", where, s[27],
          ly < 16u ? ly + 1u : 0u);
    for (p = 0; p < LNP_SV_N; p++)
        CHECK("SMK20-CT-3", s[p] < 128u, "%s: STATE byte %u = %u (not 7-bit)", where, p, s[p]);
}
static void case_v20_ctl(void)
{
    CASE("v20 CT controller + STATE");
    v20_song(0);
    ct_check("song 0, the first");
    knob(QA_V20_K_SELECT, 1); knob(QA_V20_K_SELECT, 1); frames(3);
    ct_check("song 0, K3 twice");
    v20_song(V20_SH);
    v20_choose(6);                                       /* (the LAYER 6 + 7) */
    ct_check("song with holes, a LAYER");
    if (lnp_latch) lnp_latch_tgl();
    v20_choose(0); lnp_latch_tgl(); v20_keys(10);
    v20_choose(9); frames(3);
    lnp_drums_mute(1); frames(3);
    ct_check("place 1 ringing, the drums muted");
    if (lnp_latch) lnp_latch_tgl();
    lnp_ring_stop(); lnp_drums_mute(0); v20_quiet();
    v20_song(0);
}
#endif /* QA_V20_CONTRACT */

static void v20_all(int quick)
{
    boot();
    songs_setup();
#if QA_V20_CONTRACT
    v20_songs();
#endif
    case_v20_help();
    case_v20_screens(quick);
    v20_texts_report();
    case_v20_faders();
#if QA_V20_CONTRACT
    v20_song(0);
    printf("CONTRATO 2.0 (v2): lnp_place / lnp_nsounds / lnp_place_of found: song 0 %u sounds\n", v20_n());
    case_v20_sounds();
    case_v20_stage_pads();
    case_v20_select();
    case_v20_bpm();
    case_v20_ctl();
#else
    printf("PENDIENTE CONTRATO: SMK20-SN pads SOUNDS = places 1-16, lit = chosen, a pad chooses, in SHOW too\n");
    printf("PENDIENTE CONTRATO: SMK20-ST STAGE / SONG+TRACKS pads SOUND- SOUND+ (= SELECT), STOP > (ringing), DRUMS (mute)\n");
    printf("PENDIENTE CONTRATO: SMK20-FD-2 a fader on SND drives the chosen sound's player\n");
    printf("PENDIENTE CONTRATO: SMK20-SL K3 = SELECT (the sounds), K4 = ALGORITHM (tempo), REH and SHOW\n");
    printf("PENDIENTE CONTRATO: SMK20-LA 4 sounds with LATCH: 3 at most sounding, the oldest cut, no hung notes\n");
    printf("PENDIENTE CONTRATO: SMK20-CT controller TEXT 4 / STATE byte 3, the app's STATE of 28 bytes\n");
#endif
}
