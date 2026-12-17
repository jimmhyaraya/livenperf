/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 "La pantalla principal muestra sonidos" (QA navegación, 2026-12-17): the FM-1, on the real firmware (the
 * editor's host harness with LNP_VIEW 1), reusing tests/qa/nav_fm1_test.c's walk helpers (act, settle, replay, the
 * node table, viol, the known list's format). Nothing in the firmware is changed: the texts drawn are read where
 * gfx.c draws them (cv_text's colour, then lnp_names' text: the same token-pasting probe as tests/qa/show_test.c).
 *
 *   nav_stage_test walk [-p] [-d DEPTH] [-n SCREENS] [-o DIR] [-k KNOWN]
 *       1. the global invariant measurable today: every screen reachable from STAGE (a breadth-first walk, a fork per
 *          action, as nav_fm1_test: the same 58 actions; SHOW's screens expanded too), every text drawn: none may
 *          name a track: "T1" "T2" "T3" as a word ("SELECT T1, T2 OR T3", the footer's badge, a row's tag) nor
 *          "TRACK 1".."TRACK 3". Check T123, signature "screen|text" (screen = lnp_sv_screen() when it was drawn).
 *          The message on screen (lnp_view_head().msg) too. All found: DIR/t123.txt (count, screen, text, the way).
 *   nav_stage_test stage [-o DIR] [-k KNOWN]
 *       2. STAGE (rehearsal) and SHOW with the list of sounds (the 2.0 contract): SELECT walks the sounds 1..N
 *          (never the drums) with a coherent end, "SOUND n/N" = the one chosen; ALGORITHM the tempo (BPM) and not the
 *          sound; the drums' strip shown and apart from the list; MUTED = the drums' real mute; a key plays the
 *          sound chosen; LATCH shown while on; the pick at the top left; HOME / SAVE a level; in SHOW nothing
 *          written to flash. Built with -DQA_V20_CONTRACT=1 (run_nav_stage.sh: when firmware/src defines
 *          lnp_play_place and lnp_place_of) the contract's checks run; without it each prints
 *          "PENDIENTE CONTRATO: <check>" and passes. The checks that do not need the contract run always.
 * Exit 0 when every failure found is in KNOWN (tests/qa/v20/nav_stage_known.txt, "ID<TAB>CHECK<TAB>signature").
 *
 * THE CONTRACT'S NAMES (fase1-dependencias-T1T3-es.txt A1, A2; "sonido elegido" in lnp_view.h): only the block
 * "contract adapter" below names them; when Core lands it, adjust there. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* ---- the texts drawn (as tests/qa/show_test.c): cv_text asks rgb565_over(c, 15, 15) for its colour, then
 * lnp_names(s) for its text; text_w asks lnp_names alone. Both renamed by token pasting */
static const char *qa_ln(const char *s);
static uint16_t qa_ro(uint32_t c, uint32_t a, uint32_t n);
#define rgb565_over(a, b, c) QA_RO_##a, b, c)
#define QA_RO_uint32_t rgb565_over_real(uint32_t
#define QA_RO_c qa_ro(c
#define lnp_names(x) QA_LN_##x)
#define QA_LN_const lnp_names_real(const
#define QA_LN_s qa_ln(s
#define NAV_NO_MAIN 1
#include "../nav_fm1_test.c"
#undef rgb565_over
#undef lnp_names

/* ------------------------------------------------------------- contract adapter --- */
#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#if QA_V20_CONTRACT                                       /* (each #ifndef: a stub build may name its own) */
#ifndef QA_PLACE_NONE
#define QA_PLACE_NONE 0xFFu                               /* lnp_place_of(i): no place i (past the list's end) */
#endif
#ifndef QA_PLACE_OF
#define QA_PLACE_OF(i) ((uint32_t)lnp_place_of(i))        /* the list's i-th sound (0..14) -> its place in the song */
#endif
#ifndef QA_PLAY_PLACE
#define QA_PLAY_PLACE(n) lnp_play_place(n)                /* choose the list's n-th sound (1..N) */
#endif
#ifndef QA_CHOSEN
#define QA_CHOSEN(h) ((uint32_t)(h)->place)               /* lnp_vhead_t: the sound chosen, 1..N (0: none) */
#endif
#ifndef QA_DRUM_PLACE
#define QA_DRUM_PLACE ((uint32_t)lnp_drum_snd)            /* the drums' place in the song (v4: one of 1-7) */
#endif
#ifndef QA_DRUM_MUTED
#define QA_DRUM_MUTED() (trk[NTRK - 1u].p[P_MUTE] != 0)   /* the drums' real mute */
#endif
#ifndef QA_DRUM_MUTE_TGL
#define QA_DRUM_MUTE_TGL() (trk[NTRK - 1u].p[P_MUTE] = (int16_t)!trk[NTRK - 1u].p[P_MUTE], ui.force = 1)
#endif
#endif

/* ------------------------------------------------------------------ texts --- */
#define NTX 600u
static struct { char s[48], scr[20]; } qtx[NTX];           /* the texts drawn since tx_clear (this process) */
static uint32_t ntx, tx_arm, tx_on, t_on;           /* t_on: the T1-T3 check (the walk) */
static uint16_t qa_ro(uint32_t c, uint32_t a, uint32_t n)
{
    if (n == 15u && a == 15u)
        tx_arm = 1;
    return rgb565_over_real(c, a, n);
}
static int alnum_(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
/* a track named: "T1".."T3" as a word, "TRACK 1".."TRACK 3" (spaces or none); what: the match */
static int t_named(const char *s, char *what)
{
    uint32_t i, j;
    for (i = 0; s[i]; i++) {
        if (i && alnum_(s[i - 1u]))
            continue;
        if ((s[i] == 'T' || s[i] == 't') && s[i + 1u] >= '1' && s[i + 1u] <= '3' && !alnum_(s[i + 2u])) {
            snprintf(what, 12, "T%c", s[i + 1u]);
            return 1;
        }
        if (!strncasecmp(s + i, "TRACK", 5)) {
            for (j = i + 5u; s[j] == ' '; j++)
                ;
            if (s[j] >= '1' && s[j] <= '3' && !alnum_(s[j + 1u])) {
                snprintf(what, 12, "TRACK %c", s[j]);
                return 1;
            }
        }
    }
    return 0;
}
/* the signature's text: a sound's name in it left out ("T1: TINE EP" -> "T1: *", "STAGE EP ON T1" -> "* ON T1"), so
 * one text is one line of the known list whatever sound the way loaded */
static void t_norm(const char *s, char *o, size_t n)
{
    const char *c = strstr(s, ": "), *on = strstr(s, " ON T");
    if (c && c - s <= 8)
        snprintf(o, n, "%.*s*", (int)(c - s + 2), s);
    else if (on && !on[6])
        snprintf(o, n, "*%s", on);
    else
        snprintf(o, n, "%.60s", s);
}
static void t_check(const char *scr, const char *s)
{
    char w[12], sg[120], nt[64];
    if (!t_on || !t_named(s, w))
        return;
    t_norm(s, nt, sizeof nt);
    snprintf(sg, sizeof sg, "%s|%s", scr, nt);
    viol("T123", sg, "\"%s\" drawn on %s (names %s)", s, scr, w);
}
static const char *qa_ln(const char *s)
{
    const char *r = lnp_names_real(s);
    if (tx_arm) {
        tx_arm = 0;
        if (tx_on && r[0]) {
            const char *scr = lnp_sv_screen();
            if (ntx < NTX) {
                snprintf(qtx[ntx].s, sizeof qtx[0].s, "%s", r);
                snprintf(qtx[ntx].scr, sizeof qtx[0].scr, "%s", scr);
                ntx++;
            }
            t_check(scr, r);
        }
    }
    return r;
}
static void tx_clear(void) { ntx = 0; }
static int tx_has(const char *sub)                         /* a text drawn since tx_clear holds sub */
{
    uint32_t i;
    for (i = 0; i < ntx; i++)
        if (strstr(qtx[i].s, sub))
            return 1;
    return 0;
}

/* ------------------------------------------------------------ 1. the walk --- */
static void t_expand(uint32_t ni)
{
    node_t *nd = &S->node[ni];
    char k[112];
    uint32_t a;
    memcpy(cur_path, nd->path, nd->len);
    cur_len = nd->len;
    replay(nd->path, nd->len);                             /* (texts drawn on the way: their screens' own) */
    skey(k, sizeof k);
    if (strcmp(k, nd->key)) {
        viol("NONDET", nd->key, "replayed: %s", k);
        return;
    }
    for (a = 0; a < NACT; a++) {
        pid_t p = fork();
        int st = 0;
        if (p == 0) {
            alarm(30);
            cur_path[cur_len] = (uint8_t)a;
            cur_len++;
            act(a);                                        /* (its messages: drawn, so read as any text) */
            settle();
            skey(S->res[a].key, sizeof S->res[a].key);
            S->res[a].valid = 1;
            _exit(0);
        }
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st))
            S->res[a].valid = 0;                           /* (a crash: nav_fm1_test's; not followed here) */
    }
}
static uint32_t walk(uint32_t maxd, uint32_t maxn)
{
    uint32_t i, a;
    skey(S->node[0].key, sizeof S->node[0].key);
    strcpy(S->node[0].pred, "-");
    S->nn = 1;
    tx_on = t_on = 1;
    for (i = 0; i < S->nn; i++) {
        node_t *nd = &S->node[i];
        pid_t p;
        int st = 0;
        memset(S->res, 0, sizeof S->res);
        p = fork();
        if (p == 0) {
            alarm(1800);
            t_expand(i);
            _exit(0);
        }
        waitpid(p, &st, 0);
        nd->expanded = 1;
        if (i % 25u == 0u)
            fprintf(stderr, "nav_stage: %u / %u screens, %u T1-T3 texts\n", i, S->nn, S->nv);
        for (a = 0; a < NACT; a++) {
            int j;
            if (!S->res[a].valid)
                continue;
            j = find(S->res[a].key);
            if (j < 0 && S->nn < maxn && nd->len < maxd) {
                node_t *nw = &S->node[S->nn++];
                snprintf(nw->key, sizeof nw->key, "%s", S->res[a].key);
                memcpy(nw->path, nd->path, nd->len);
                nw->path[nd->len] = (uint8_t)a;
                nw->len = (uint8_t)(nd->len + 1u);
                snprintf(nw->pred, sizeof nw->pred, "%s", nd->key);
            }
        }
    }
    return S->nn;
}

/* ------------------------------------------------------- 2. STAGE and SHOW --- */
static uint32_t npend, npass, nrun;
static void pend(const char *what) { printf("PENDIENTE CONTRATO: %s\n", what); npend++; }
static uint32_t fl_now(void) { return fl_erases + fl_progs; }
static int enter_show(void)
{
    hold(B_HOME, 3300);
    settle();
    return lnp_show != 0;
}
/* the pick at the top left (STAGE and SHOW: the mic drawn, every bar unlit) */
static int pick_ok(void)
{
    uint32_t i, ok = 1;
    frames(2);
    for (i = 0; i < (parts ? 5u : 4u); i++)
        ok &= px(7, 1u + 3u * i) == C_LINE;
    return (int)ok;
}
/* each check in a fork from the set-up state; its name first */
typedef void (*tcase_f)(void);
static void run_case(const char *name, tcase_f f)
{
    pid_t p;
    int st = 0;
    uint32_t nv0 = S->nv;
    fflush(stdout);
    p = fork();
    if (p == 0) {
        alarm(300);
        cur_len = 0;
        f();
        fflush(stdout);
        _exit(0);
    }
    waitpid(p, &st, 0);
    nrun++;
    if (!WIFEXITED(st) || WEXITSTATUS(st)) {
        viol("CRASH", name, "the check's process: %s %d", WIFSIGNALED(st) ? "signal" : "exit",
             WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
        printf("CASE %-22s CRASH\n", name);
    } else
        printf("CASE %-22s %s\n", name, S->nv == nv0 ? "ok" : "failures (see below)");
    npass += S->nv == nv0;
}

/* --- today: no contract needed --- */
static void c_pick(void)
{
    if (!pick_ok())
        viol("STGPICK", "STAGE", "STAGE (rehearsal): the mic not drawn unlit at the top left");
    if (!enter_show()) {
        viol("STGSHOW", "enter", "HOME held 3.3 s on STAGE: not in SHOW");
        return;
    }
    if (!pick_ok())
        viol("STGPICK", "SHOW STAGE", "SHOW: the mic not drawn unlit at the top left");
}
/* HOME / SAVE: SAVE a level down from STAGE, again and again; HOME a level up each, back to STAGE */
static void c_levels(void)
{
    uint32_t lv[8], n = 0, i;
    char k[112];
    lv[n++] = lv_now();
    for (i = 0; i < 4u; i++) {
        uint32_t l0 = lv_now();
        int stg0 = lnp_stage;
        press(B_SAVE);
        settle();
        if (lnp_stage && stg0) {
            viol("STGSAVE", "STAGE", "SAVE on STAGE: still STAGE");
            return;
        }
        if (!stg0 && lv_now() != l0 + 1u && lv_now() != l0)
            viol("STGSAVE", "level", "SAVE: level %u -> %u", l0, lv_now());
        if (lv_now() == l0 && !stg0)
            break;                                         /* (the tree's bottom on this way: SAVE asks / saves) */
        lv[n++] = lv_now();
    }
    for (i = 0; i < 8u && !lnp_stage; i++) {
        uint32_t l0 = lv_now();
        press(B_HOME);
        settle();
        if (!lnp_stage && lv_now() + 1u != l0) {
            skey(k, sizeof k);
            viol("STGHOME", "level", "HOME: level %u -> %u (%s)", l0, lv_now(), k);
        }
    }
    printf("    SAVE from STAGE: levels");
    for (i = 0; i < n; i++)
        printf(" %u", lv[i]);
    printf("; HOME back to %s\n", lnp_stage ? "STAGE" : "?");
    if (!lnp_stage) {
        skey(k, sizeof k);
        viol("STGHOME", "back", "HOME x8 from SAVE x%u: not back on STAGE (%s)", n - 1u, k);
    }
}
/* SHOW: nothing written to flash, whatever is done (but the settings' own autosave, AUTOSAVE / SETTINGS) */
static void c_show_flash(void)
{
    static const uint32_t SEQ[] = {A_ENC0 + EN_SELECT * 4u, A_ENC0 + EN_SELECT * 4u + 1u, A_ENC0 + EN_ALGO * 4u,
        A_ENC0 + EN_ALGO * 4u + 1u, A_ENC0 + EN_PRESET * 4u, A_ENC0 + EN_PRESET * 4u + 1u, A_ARP, A_KEY, A_ARP,
        A_ENC0 + EN_K1 * 4u, A_ENC0 + EN_K2 * 4u, A_ENC0 + EN_K3 * 4u, A_ENC0 + EN_K4 * 4u, A_PLAY, A_KEY, A_PLAY,
        A_OCTU, A_OCTD, A_REC, A_REC, A_SEQ, A_SEQ, A_ENV, A_LFO, A_HOME, A_HOME, A_GLO, A_EDIT, A_SAVE, A_SAVEH,
        A_FX, A_SEL, A_ENC0 + EN_SELECT * 4u + 2u, A_ENC0 + EN_ALGO * 4u + 3u};
    uint32_t i;
    if (!enter_show()) {
        viol("STGSHOW", "enter", "HOME held 3.3 s on STAGE: not in SHOW");
        return;
    }
    settle();
    for (i = 0; i < sizeof SEQ / sizeof SEQ[0] && lnp_show; i++) {
        if (lnp_cur == LNP_NONE)
            break;
        uint32_t f0 = fl_now();
        char an[40], who[120], sg[80];
        memcpy(nor0, nor, sizeof nor);
        act(SEQ[i]);
        settle();
        if (fl_now() != f0) {
            flash_who(who, sizeof who);
            if (strcmp(who, "AUTOSAVE ") && strcmp(who, "SETTINGS ") && strcmp(who, "AUTOSAVE SETTINGS ") &&
                strcmp(who, "SETTINGS AUTOSAVE ")) {
                act_name(SEQ[i], an);
                snprintf(sg, sizeof sg, "SHOW %s", an);
                viol("SHOWFLASH", sg, "SHOW: %s wrote %u times to flash [%s]", an, fl_now() - f0, who);
            }
        }
    }
    printf("    SHOW: %u actions done, still in SHOW: %s\n", i, lnp_show ? "yes" : "no");
}
/* LATCH: shown while on (the header's latch = the state, and a text with LATCH drawn), REH and SHOW */
static void redraw(void)                                   /* the screen drawn again, its texts only */
{
    uint32_t i;
    tx_clear();
    ui.force = 1;
    frames(6);
    if (getenv("QA_TXDUMP"))
        for (i = 0; i < ntx; i++)
            printf("    tx [%s] %s\n", qtx[i].scr, qtx[i].s);
}
static void latch_check(const char *where)
{
    lnp_vhead_t h;
    char sg[40];
    snprintf(sg, sizeof sg, "%s", where);
    redraw();                                              /* (the message gone: the indicator itself) */
    if (!lnp_latch) {
        viol("STGLATCH", sg, "%s: LATCH toggled, still off", where);
        return;
    }
    lnp_view_head(&h);
    if (!h.latch)
        viol("STGLATCH", sg, "%s: LATCH on, lnp_view_head().latch 0", where);
    if (!tx_has("LAT"))
        viol("STGLATCHTX", sg, "%s: LATCH on, no LATCH / LAT drawn (once its message gone)", where);
}
static void c_latch(void)
{
    ui.force = 1;
    tx_on = 1;
    tx_clear();
    lnp_latch_tgl();                                       /* (rehearsal: the pedal's toggle; the FM-1 has no button) */
    ui.force = 1;
    settle();
    latch_check("STAGE");
    if (lnp_latch)
        lnp_latch_tgl();
    settle();
    if (!enter_show())
        return;
    tx_clear();
    press(B_ARP);                                          /* SHOW: ARP tapped */
    settle();
    latch_check("SHOW STAGE");
}

#if QA_V20_CONTRACT
/* --- the 2.0 contract --- */
static uint32_t nplaces(void)                              /* N: the list's length (the drums left out) */
{
    uint32_t i;
    for (i = 0; i < 15u && QA_PLACE_OF(i) != QA_PLACE_NONE; i++)
        ;
    return i;
}
static uint32_t chosen(void) { lnp_vhead_t h; lnp_view_head(&h); return QA_CHOSEN(&h); }
static int sound_nn(uint32_t *n, uint32_t *N)              /* the last "SOUND n/N" drawn since tx_clear */
{
    int32_t i;
    for (i = (int32_t)ntx - 1; i >= 0; i--) {
        const char *p = strstr(qtx[i].s, "SOUND ");
        if (p && sscanf(p + 6, "%u/%u", n, N) == 2)
            return 1;
    }
    return 0;
}
static void sel_walk(const char *where)
{
    uint32_t N = nplaces(), i, n, nn = 0, NN = 0, last;
    char sg[60];
    if (!N) {
        snprintf(sg, sizeof sg, "%s N", where);
        viol("C_SELECT", sg, "%s: the song's list is empty", where);
        return;
    }
    for (i = 0; i < N; i++)
        if (QA_PLACE_OF(i) == QA_DRUM_PLACE) {
            snprintf(sg, sizeof sg, "%s drums", where);
            viol("C_SELECT", sg, "%s: the drums' place %u in the list (i %u)", where, QA_DRUM_PLACE, i);
        }
    QA_PLAY_PLACE(1);
    ui.force = 1;
    settle();
    last = chosen();
    for (i = 0; i < N + 2u; i++) {                         /* +1 a click: 1..N, then its end (stays N, or round to 1) */
        tx_clear();
        ui.force = 1;
        enc(EN_SELECT, 1);
        settle();
        n = chosen();
        if (last < N && n != last + 1u) {
            snprintf(sg, sizeof sg, "%s +1", where);
            viol("C_SELECT", sg, "%s: SELECT +1 from %u: %u (N %u)", where, last, n, N);
        }
        if (last == N && n != N && n != 1u) {
            snprintf(sg, sizeof sg, "%s end", where);
            viol("C_SELEND", sg, "%s: SELECT +1 past N %u: %u (neither stays nor 1)", where, N, n);
        }
        if (!sound_nn(&nn, &NN) || nn != n || NN != N) {
            snprintf(sg, sizeof sg, "%s SOUND n/N", where);
            viol("C_SOUNDNN", sg, "%s: chosen %u of %u, drawn SOUND %u/%u", where, n, N, nn, NN);
        }
        last = n;
    }
    for (i = 0; i < N + 2u; i++) {                         /* -1: the same end, mirrored */
        enc(EN_SELECT, -1);
        settle();
        n = chosen();
        if (last > 1u && n + 1u != last) {
            snprintf(sg, sizeof sg, "%s -1", where);
            viol("C_SELECT", sg, "%s: SELECT -1 from %u: %u", where, last, n);
        }
        last = n;
    }
}
static void algo_tempo(const char *where)
{
    lnp_vhead_t h0, h1;
    uint32_t c0;
    char sg[60];
    lnp_view_head(&h0);
    c0 = chosen();
    enc(EN_ALGO, 1);
    settle();
    lnp_view_head(&h1);
    snprintf(sg, sizeof sg, "%s", where);
    if (h1.bpm <= h0.bpm)
        viol("C_ALGOBPM", sg, "%s: ALGORITHM +1, BPM %u -> %u", where, h0.bpm, h1.bpm);
    if (chosen() != c0)
        viol("C_ALGOSND", sg, "%s: ALGORITHM +1 changed the sound %u -> %u", where, c0, chosen());
    enc(EN_ALGO, -1);
    settle();
    lnp_view_head(&h0);
    if (h0.bpm >= h1.bpm)
        viol("C_ALGOBPM", sg, "%s: ALGORITHM -1, BPM %u -> %u", where, h1.bpm, h0.bpm);
}
static void drum_strip(const char *where)
{
    uint32_t i;
    int m;
    char sg[60];
    snprintf(sg, sizeof sg, "%s", where);
    tx_clear();
    ui.force = 1;
    settle();
    if (lnp_view_rows_now())                               /* the list: no row is the drums */
        for (i = 0; i < lnp_view.nrows; i++)
            if (!strcmp(lnp_view.row[i].eng, "DRUM") || lnp_view.row[i].trk == NTRK - 1u)
                viol("C_DRUMLIST", sg, "%s: row %u (%s) is the drums", where, i, lnp_view.row[i].nm);
    if (!tx_has("DRUM") && !tx_has(lnp_song(lnp_cur)->snd[QA_DRUM_PLACE].name))
        viol("C_DRUMSTRIP", sg, "%s: no drums' strip drawn (no DRUM, no kit name)", where);
    for (m = 0; m < 2; m++) {
        QA_DRUM_MUTE_TGL();
        tx_clear();
        settle();
        if (QA_DRUM_MUTED() != tx_has("MUTED"))
            viol("C_DRUMMUTE", sg, "%s: drums muted %d, MUTED drawn %d", where, QA_DRUM_MUTED(), tx_has("MUTED"));
    }
}
static void key_plays(const char *where)
{
    uint32_t N = nplaces(), n, t, i;
    char sg[60];
    snprintf(sg, sizeof sg, "%s", where);
    for (n = 1u; n <= N && n <= 4u; n++) {
        uint32_t on = 0xFFu, before[NPART], best = 0;
        QA_PLAY_PLACE(n);
        settle();
        for (t = 0; t < NPART; t++)                        /* (a tail still sounding: counted before the key) */
            for (before[t] = 0, i = 0; i < NVOICE; i++)
                before[t] += trk[t].v[i].active != 0;
        fm1_in.notes |= 1u << 4;
        frames(6);
        for (t = 0; t < NPART; t++) {                      /* the track whose voices the key started */
            uint32_t a = 0;
            for (i = 0; i < NVOICE; i++)
                a += trk[t].v[i].active != 0;
            if (a > before[t] && a - before[t] > best)
                best = a - before[t], on = t;
        }
        fm1_in.notes &= ~(1u << 4);
        frames(6);
        if (on == 0xFFu)
            viol("C_KEY", sg, "%s: sound %u chosen, a key: no track sounding", where, n);
        else if (lnp_tsnd[on] != QA_PLACE_OF(n - 1u))
            viol("C_KEY", sg, "%s: sound %u (place %u) chosen, the key plays place %u", where, n, QA_PLACE_OF(n - 1u),
                 lnp_tsnd[on]);
        settle();
    }
}
static void c_reh(void) { tx_on = 1; sel_walk("STAGE"); algo_tempo("STAGE"); drum_strip("STAGE"); key_plays("STAGE"); }
static void c_show(void)
{
    uint32_t f0;
    tx_on = 1;
    if (!enter_show())
        return;
    f0 = fl_now();
    sel_walk("SHOW STAGE");
    algo_tempo("SHOW STAGE");
    drum_strip("SHOW STAGE");
    key_plays("SHOW STAGE");
    if (fl_now() != f0) {
        char who[120];
        flash_who(who, sizeof who);
        viol("SHOWFLASH", "SHOW sounds", "SHOW: walking the sounds wrote %u times to flash [%s]", fl_now() - f0, who);
    }
}
#endif

static void stage_tests(void)
{
    tx_on = 0;
    run_case("pick (STAGE, SHOW)", c_pick);
    run_case("HOME / SAVE levels", c_levels);
    run_case("SHOW: no flash", c_show_flash);
    run_case("LATCH shown", c_latch);
#if QA_V20_CONTRACT
    run_case("REH: sounds", c_reh);
    run_case("SHOW: sounds", c_show);
#else
    pend("SELECT recorre sonidos 1..N sin la bateria, vuelta/tope coherente (STAGE y SHOW)");
    pend("\"SOUND n/N\" = sonido elegido (STAGE y SHOW)");
    pend("ALGORITHM cambia el tempo (lnp_view_head bpm) y no el sonido (STAGE y SHOW)");
    pend("franja de bateria visible y fuera de la lista (STAGE y SHOW)");
    pend("MUTED de bateria = mute real (STAGE y SHOW)");
    pend("una tecla suena con el sonido elegido (STAGE y SHOW)");
    pend("SHOW: recorrer los sonidos no escribe flash");
#endif
}

/* ------------------------------------------------------------------- main --- */
static int report(const char *kbuf, const char *mode)
{
    FILE *f = fopen("violations.txt", "w");
    char ps[700], line[260];
    uint32_t i, nfail = 0, nknown = 0, nt = 0, ndrawn = 0;
    for (i = 0; i < S->nv; i++) {
        viol_t *v = &S->v[i];
        const char *id = 0;
        snprintf(line, sizeof line, "\t%s\t%s\n", v->check, v->sig);
        {
            const char *h = strstr(kbuf, line);
            if (h) {
                const char *b0 = h;
                while (b0 > kbuf && b0[-1] != '\n') b0--;
                id = b0;
            }
        }
        if (!strcmp(v->check, "T123"))
            nt++, ndrawn += v->count;
        path_str(v->path, v->len, ps, sizeof ps);
        if (id)
            nknown++;
        else {
            nfail++;
            printf("NEW %s\t%s\n    %s (x%u)\n    repro: %s\n", v->check, v->sig, v->detail, v->count, ps);
        }
        if (f) {
            char idb[16] = "NEW";
            if (id) { size_t n = strcspn(id, "\t"); snprintf(idb, sizeof idb, "%.*s", (int)(n < 15 ? n : 15), id); }
            fprintf(f, "%s\t%s\t%s\n\t%s (x%u)\n\trepro: %s\n", idb, v->check, v->sig, v->detail, v->count, ps);
        }
    }
    if (f) fclose(f);
    f = fopen("t123.txt", "w");                            /* the inventory: count, screen|text, the way */
    for (i = 0; f && i < S->nv; i++)
        if (!strcmp(S->v[i].check, "T123")) {
            path_str(S->v[i].path, S->v[i].len, ps, sizeof ps);
            fprintf(f, "%u\t%s\t%s\n", S->v[i].count, S->v[i].sig, ps);
        }
    if (f) fclose(f);
    printf("nav_stage %s (%s): %u failures (%u known, %u new); T1-T3 texts: %u (signatures), drawn %u times%s\n", mode,
           parts ? "parts shown" : "parts hidden", S->nv, nknown, nfail, nt, ndrawn,
           QA_V20_CONTRACT ? "" : "; contract: absent");
    return nfail ? 1 : 0;
}
int main(int argc, char **argv)
{
    uint32_t maxd = 4, maxn = MAXN, i;
    const char *known = "tests/qa/v20/nav_stage_known.txt", *mode = argc > 1 ? argv[1] : "walk";
    static char kbuf[1 << 17];
    int c, rc;
    optind = 2;
    while ((c = getopt(argc, argv, "pd:n:o:k:")) != -1)
        if (c == 'p') parts = 1;
        else if (c == 'n') maxn = (uint32_t)atoi(optarg) < MAXN ? (uint32_t)atoi(optarg) : MAXN;
        else if (c == 'd') maxd = (uint32_t)atoi(optarg);
        else if (c == 'o') outdir = optarg;
        else if (c == 'k') known = optarg;
    if (maxd >= MAXD) maxd = MAXD - 1u;
    {
        FILE *f = fopen(known, "r");
        if (f) { size_t r = fread(kbuf, 1, sizeof kbuf - 1, f); kbuf[r] = 0; fclose(f); }
        else fprintf(stderr, "nav_stage: no known list %s\n", known);
    }
    {
        char cmd[300];
        snprintf(cmd, sizeof cmd, "mkdir -p %s", outdir);
        if (system(cmd)) {}
        if (chdir(outdir)) { perror(outdir); return 2; }
    }
    S = mmap(0, sizeof *S, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (S == MAP_FAILED) { perror("mmap"); return 2; }
    setup();                                               /* (t_on 0: set-up's texts are no screen walked) */
    if (!strcmp(mode, "stage")) {
        stage_tests();
        printf("nav_stage stage: %u checks run, %u clean, %u PENDIENTE CONTRATO\n", nrun, npass, npend);
        return report(kbuf, mode);
    }
    i = walk(maxd, maxn);
    fprintf(stderr, "nav_stage: %u screens walked\n", i);
    {
        FILE *f = fopen("nodes.txt", "w");
        char ps[700];
        for (i = 0; f && i < S->nn; i++) {
            path_str(S->node[i].path, S->node[i].len, ps, sizeof ps);
            fprintf(f, "%s\t%s\n", S->node[i].key, ps);
        }
        if (f) fclose(f);
    }
    printf("nav_stage walk: %u screens, depth %u\n", S->nn, maxd);
    rc = report(kbuf, mode);
    return rc;
}
