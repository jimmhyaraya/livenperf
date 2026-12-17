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
 * THE CONTRACT'S NAMES (v20-sonidos/contrato-2.0-sonidos.txt v2, Core 44b6ac3): only the block "contract adapter"
 * below names them. Built with -DBOARD_SMK37=1 the stage checks run on the SMK-37 too (its HAL's inputs: in_press,
 * in_hold, in_enc below); the walk stays the FM-1's. */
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
/* The 2.0 contract (v20-sonidos/contrato-2.0-sonidos.txt v2, §2 and §4), as Core landed it (44b6ac3, lnp_play.c):
 *   lnp_place            the chosen sound's PLACE 0..15 (LNP_NONE 0xFF none); never a list position
 *   lnp_nsounds()        N, the list's length; lnp_place_of(i) the i-th (0..N-1) -> its place; LNP_NONE past the end
 *   lnp_list_pos(p)      a place -> its list position 0..N-1 (LNP_NONE: empty)
 *   lnp_play_place(p)    choose the sound at PLACE p; lnp_sound_step(d): the list's previous / next, stops at the ends
 *   lnp_place_trk(p)     its player 0..2; lnp_drums_muted / lnp_drums_mute_toggle; lnp_tempo_step; lnp_view_sounds
 * Only this block names them. */
#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#if QA_V20_CONTRACT
#define QA_NONE ((uint32_t)LNP_NONE)
#define QA_N() ((uint32_t)lnp_nsounds())
#define QA_PLACE_OF(i) ((uint32_t)lnp_place_of(i))
#define QA_LIST_POS(p) ((uint32_t)lnp_list_pos(p))
#define QA_PLAY_PLACE(p) lnp_play_place(p)
#define QA_CHOSEN() ((uint32_t)lnp_place)                 /* a place, QA_NONE none */
#define QA_PLACE_TRK(p) ((uint32_t)lnp_place_trk(p))
#define QA_DRUM_MUTED() (lnp_drums_muted() != 0)
#define QA_DRUM_REAL() (TDRUM->p[P_MUTE] != 0)            /* the engine's own mute of the drum track */
#define QA_DRUM_MUTE_TGL() lnp_drums_mute_toggle()
#define QA_VSOUNDS(v) lnp_view_sounds(v)
typedef lnp_vsounds_t qa_vs_t;
#endif

/* ---- input: the FM-1's (nav_fm1_test.c: edges_btn, encs) or the SMK-37's (its HAL, as tests/qa/smk_test.c:
 * fm1_in.buttons / pressed / released, fm1_in.enc_steps; K3 = SELECT, K4 = ALGORITHM through panel.enc) */
#if BOARD_SMK37
static void in_down(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void in_up(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
static void in_press(uint32_t b) { in_down(b); frames(2); in_up(b); frames(3); }
static void in_hold(uint32_t b, uint32_t ms) { uint32_t t0 = fm1_ms; in_down(b); while (fm1_ms - t0 < ms) frames(1); in_up(b); frames(3); }
static void in_enc(uint32_t e, int32_t d)
{
    fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + d * panel.dir[e]);
    frames(3);
}
static void qa_inkey(int on) { smk__key_event(24u, on ? 100u : 0u); }
#else
static void in_press(uint32_t b) { press(b); }
static void in_hold(uint32_t b, uint32_t ms) { hold(b, ms); }
static void in_enc(uint32_t e, int32_t d) { enc(e, d); }
static void qa_inkey(int on) { if (on) fm1_in.notes |= 1u << 4; else fm1_in.notes &= ~(1u << 4); }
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
    in_hold(B_HOME, 3300);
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
        in_press(B_SAVE);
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
        in_press(B_HOME);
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
    in_press(B_ARP);                                          /* SHOW: ARP tapped */
    settle();
    latch_check("SHOW STAGE");
}

#if QA_V20_CONTRACT
/* --- the 2.0 contract --- */
static uint32_t pos_now(void)                              /* the chosen one's list position 1..N, 0 none */
{
    uint32_t p = QA_CHOSEN();
    return p == QA_NONE || QA_LIST_POS(p) == QA_NONE ? 0u : QA_LIST_POS(p) + 1u;
}
static const char *where_(void) { return lnp_show ? "SHOW STAGE" : "STAGE"; }
static void sg_(char *sg, size_t n, const char *what) { snprintf(sg, n, "%s %s", where_(), what); }
/* the list: N places in order, each a sound (never the drums: they are not a place), list_pos its inverse, the
 * port's view (lnp_view_sounds) the same list, the same chosen one, the same drums' mute */
static void list_check(void)
{
    uint32_t N = QA_N(), i, last = 0, p;
    qa_vs_t v;
    char sg[60];
    sg_(sg, sizeof sg, "list");
    if (N > 16u)
        viol("C_LIST", sg, "%s: lnp_nsounds %u > 16", where_(), N);
    for (i = 0; i < N && i < 16u; i++) {
        p = QA_PLACE_OF(i);
        if (p >= 16u || (i && p <= last) || QA_LIST_POS(p) != i)
            viol("C_LIST", sg, "%s: list %u -> place %u (before %u), back %u", where_(), i, p, last, QA_LIST_POS(p));
        else if (lnp_snd_kind(lnp_song(lnp_cur), p) != LNP_SND_PART)
            viol("C_LIST", sg, "%s: list %u -> place %u, kind %u (not a sound)", where_(), i, p,
                 lnp_snd_kind(lnp_song(lnp_cur), p));
        last = p;
    }
    if (QA_PLACE_OF(N) != QA_NONE)
        viol("C_LIST", sg, "%s: lnp_place_of(N %u) = %u, not LNP_NONE", where_(), N, QA_PLACE_OF(N));
    memset(&v, 0x5A, sizeof v);
    QA_VSOUNDS(&v);
    sg_(sg, sizeof sg, "view");
    if (v.n != N)
        viol("C_VSOUNDS", sg, "%s: lnp_view_sounds n %u, lnp_nsounds %u", where_(), v.n, N);
    for (i = 0; i < v.n && i < N && i < 16u; i++)
        if (v.s[i].place != QA_PLACE_OF(i) || !v.s[i].kind || !v.s[i].nm[0])
            viol("C_VSOUNDS", sg, "%s: view s[%u] place %u kind %u nm \"%.15s\", list %u", where_(), i, v.s[i].place,
                 v.s[i].kind, v.s[i].nm, QA_PLACE_OF(i));
    if ((pos_now() ? v.sel != pos_now() - 1u : v.sel != 0xFFu))
        viol("C_VSOUNDS", sg, "%s: view sel %u, chosen position %u", where_(), v.sel, pos_now());
    if (pos_now()) {
        uint32_t f = pos_now() >= 2u ? pos_now() - 2u : 0u;
        if (N >= 4u && f > N - 4u)
            f = N - 4u;
        if (N < 4u)
            f = 0;
        if (v.first != f)
            viol("C_VSOUNDS", sg, "%s: view first %u, the contract's clamp(sel - 1, 0, n - 4) %u", where_(), v.first, f);
    }
    if ((v.muted != 0) != QA_DRUM_MUTED())
        viol("C_VSOUNDS", sg, "%s: view muted %u, lnp_drums_muted %d", where_(), v.muted, QA_DRUM_MUTED());
}
/* what STAGE shows of the list (design A: "SOUND n/N", four rows, the chosen one marked) */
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
static int name_drawn(const char *nm)                      /* a sound's name drawn (its first 4 letters: fitted) */
{
    char b[8];
    snprintf(b, sizeof b, "%.4s", nm);
    return b[0] && tx_has(b);
}
static void screen_check(void)
{
    uint32_t n = 0, NN = 0, i;
    qa_vs_t v;
    char sg[60];
    QA_VSOUNDS(&v);
    sg_(sg, sizeof sg, "SOUND n/N");
    if (!sound_nn(&n, &NN))
        viol("C_SOUNDNN", sg, "%s: chosen %u of %u, no \"SOUND n/N\" drawn", where_(), pos_now(), QA_N());
    else if (n != pos_now() || NN != QA_N())
        viol("C_SOUNDNN", sg, "%s: chosen %u of %u, drawn SOUND %u/%u", where_(), pos_now(), QA_N(), n, NN);
    sg_(sg, sizeof sg, "name");
    if (pos_now() && !name_drawn(v.s[pos_now() - 1u].nm))
        viol("C_SNDNAME", sg, "%s: the chosen sound \"%s\" (place %u) not drawn", where_(), v.s[pos_now() - 1u].nm,
             QA_CHOSEN());
    sg_(sg, sizeof sg, "rows");
    for (i = v.first; i < v.first + 4u && i < v.n; i++)
        if (!name_drawn(v.s[i].nm))
            viol("C_LIST4", sg, "%s: list row %u \"%s\" (rows %u..%u of %u) not drawn", where_(), i + 1u, v.s[i].nm,
                 v.first + 1u, v.first + 4u, v.n);
}
static void choose_first(void)
{
    QA_PLAY_PLACE(QA_PLACE_OF(0));
    ui.force = 1;
    settle();
}
static void sel_walk(void)
{
    uint32_t N = QA_N(), i, n, last;
    char sg[60];
    if (N < 2u) {
        sg_(sg, sizeof sg, "N");
        viol("C_SELECT", sg, "%s: the song's list has %u sounds (the set-up loads more)", where_(), N);
        return;
    }
    choose_first();
    last = pos_now();
    if (last != 1u) {
        sg_(sg, sizeof sg, "play_place");
        viol("C_SELECT", sg, "%s: lnp_play_place(place_of(0) %u): chosen position %u", where_(), QA_PLACE_OF(0), last);
    }
    for (i = 0; i < N + 1u; i++) {                         /* 1..N, then one past: stays N (the contract: stops) */
        tx_clear();
        ui.force = 1;
        in_enc(EN_SELECT, 1);
        settle();
        n = pos_now();
        if (last < N && n != last + 1u) {
            sg_(sg, sizeof sg, "+1");
            viol("C_SELECT", sg, "%s: SELECT +1 from %u: %u (N %u)", where_(), last, n, N);
        }
        if (last == N && n != N) {
            sg_(sg, sizeof sg, "end");
            viol("C_SELEND", sg, "%s: SELECT +1 on the last (%u): %u, not stopped", where_(), N, n);
        }
        if (!lnp_stage) {
            sg_(sg, sizeof sg, "page");
            viol("C_SELECT", sg, "%s: SELECT +1 left STAGE", where_());
            return;
        }
        screen_check();
        list_check();
        last = n;
    }
    for (i = 0; i < N + 1u; i++) {                         /* -1: the same, mirrored: stays 1 */
        tx_clear();
        in_enc(EN_SELECT, -1);
        settle();
        n = pos_now();
        if (last > 1u && n + 1u != last) {
            sg_(sg, sizeof sg, "-1");
            viol("C_SELECT", sg, "%s: SELECT -1 from %u: %u", where_(), last, n);
        }
        if (last == 1u && n != 1u) {
            sg_(sg, sizeof sg, "start");
            viol("C_SELEND", sg, "%s: SELECT -1 on the first: %u, not stopped", where_(), n);
        }
        last = n;
    }
    {   /* the player the chosen sound is on: the keys' (song.sel), holding that place */
        uint32_t t = QA_PLACE_TRK(QA_CHOSEN());
        sg_(sg, sizeof sg, "player");
        if (t == QA_NONE || t != song.sel || lnp_tsnd[t] != QA_CHOSEN())
            viol("C_PLAYER", sg, "%s: chosen place %u: lnp_place_trk %u, song.sel %u, lnp_tsnd %u", where_(), QA_CHOSEN(),
                 t, song.sel, t < NPART ? lnp_tsnd[t] : 0xFFu);
    }
}
static void algo_tempo(void)
{
    int32_t b0 = song.g[G_BPM], b1;
    uint32_t c0 = QA_CHOSEN();
    char sg[60];
    sg_(sg, sizeof sg, "ALGORITHM");
    in_enc(EN_ALGO, 1);
    settle();
    b1 = song.g[G_BPM];
    if (b1 <= b0)
        viol("C_ALGOBPM", sg, "%s: ALGORITHM +1, BPM %d -> %d", where_(), b0, b1);
    if (QA_CHOSEN() != c0)
        viol("C_ALGOSND", sg, "%s: ALGORITHM +1 changed the sound (place %u -> %u)", where_(), c0, QA_CHOSEN());
    if (!lnp_stage)
        viol("C_ALGOSND", sg, "%s: ALGORITHM +1 left STAGE", where_());
    in_enc(EN_ALGO, -1);
    settle();
    if (song.g[G_BPM] >= b1)
        viol("C_ALGOBPM", sg, "%s: ALGORITHM -1, BPM %d -> %d", where_(), b1, song.g[G_BPM]);
    if (QA_CHOSEN() != c0)
        viol("C_ALGOSND", sg, "%s: ALGORITHM -1 changed the sound (place %u -> %u)", where_(), c0, QA_CHOSEN());
}
/* the drums' voices sounding while the song plays (a groove): its mute is real when they stop */
static uint32_t drum_voices(uint32_t nfr)
{
    uint32_t i, k, a = 0;
    for (k = 0; k < nfr; k++) {
        frames(1);
        for (i = 0; i < NDRUM; i++)                        /* (drums.c: the drums' own voices) */
            a += drums.v[i].active != 0;
    }
    return a;
}
static void strip_check(const char *what)
{
    char sg[60], gk[40];
    qa_vs_t v;
    uint32_t i, strip = 0;
    for (i = 0; i < 400u && ui.msg_t; i++)                 /* (the message gone: "DRUMS MUTED" / "DRUMS ON" is no strip) */
        frames(1);
    QA_VSOUNDS(&v);
    redraw();
    for (i = 0; i < ntx; i++)                              /* the strip: DRUM(S) drawn, not in the hint line ("SEQ: ...") */
        if (strstr(qtx[i].s, "DRUM") && !strstr(qtx[i].s, ":"))
            strip = 1;
    snprintf(gk, sizeof gk, "%.7s|%.9s", v.groove, v.kitnm);
    sg_(sg, sizeof sg, "strip");
    if (!strip)
        viol("C_DRUMSTRIP", sg, "%s: no drums' strip (no DRUMS drawn outside a hint) %s", where_(), what);
    else if (!(v.groove[0] && tx_has(v.groove)) && !(v.kitnm[0] && tx_has(v.kitnm)))
        viol("C_DRUMSTRIP", sg, "%s: the drums' strip shows neither its groove nor its kit (%s) %s", where_(), gk, what);
    sg_(sg, sizeof sg, "MUTED");
    if (QA_DRUM_MUTED() != tx_has("MUTED"))
        viol("C_DRUMMUTE", sg, "%s: drums muted %d, MUTED drawn %d (no message on screen) %s", where_(), QA_DRUM_MUTED(),
             tx_has("MUTED"), what);
    sg_(sg, sizeof sg, "real");
    if (QA_DRUM_MUTED() != QA_DRUM_REAL())
        viol("C_DRUMREAL", sg, "%s: lnp_drums_muted %d, the drum track's P_MUTE %d %s", where_(), QA_DRUM_MUTED(),
             QA_DRUM_REAL(), what);
}
/* the drums' mute, by its control here (SHOW: SEQ; rehearsal: the API, the pedal's MUTE) */
static void mute_ctl(void)
{
    if (lnp_show)
        in_press(B_SEQ);
    else
        QA_DRUM_MUTE_TGL();
    settle();
}
static void drum_strip(void)
{
    int m0 = QA_DRUM_MUTED(), m;
    uint32_t i, a_on, a_off;
    char sg[60];
    strip_check("(as loaded)");
    for (i = 0; i < 2u; i++) {
        mute_ctl();
        m = QA_DRUM_MUTED();
        sg_(sg, sizeof sg, lnp_show ? "SEQ" : "mute");
        if (m == (i ? !m0 : m0))
            viol("C_DRUMMUTE", sg, "%s: %s: drums muted %d -> %d", where_(), lnp_show ? "SEQ" : "lnp_drums_mute_toggle",
                 i ? !m0 : m0, m);
        if (!lnp_stage)
            viol("C_DRUMMUTE", sg, "%s: the drums' mute left STAGE", where_());
        strip_check(m ? "(muted)" : "(on)");
    }
    /* real: playing, the drums sound unmuted and are silent muted (measured only when they sound at all) */
    if (QA_DRUM_MUTED())
        mute_ctl();
    if (!lnp_scn_groove(&lnp_scn[lnp_scene])) {            /* (the set-up's songs: no groove: part 1 given groove 1) */
        lnp_scn[lnp_scene].drum = (uint8_t)(1u | 1u << 1);
        lnp_scene_apply(lnp_scene, 1);
        settle();
    }
    transport_req = 1;
    frames(30);
    a_on = drum_voices(120);
    mute_ctl();
    frames(60);                                            /* (the tails die) */
    a_off = drum_voices(120);
    transport_req = 2;
    settle();
    sg_(sg, sizeof sg, "real");
    if (!a_on)
        printf("    %s: playing, no drum voice even unmuted (no groove on the set-up's song): real mute not measured\n",
               where_());
    else
        printf("    %s: playing, drum voices unmuted %u, muted %u\n", where_(), a_on, a_off);
    if (a_on && a_off)
        viol("C_DRUMREAL", sg, "%s: drums muted (%d), playing: %u drum voices active (unmuted %u)", where_(),
             QA_DRUM_MUTED(), a_off, a_on);
    if (QA_DRUM_MUTED() != m0)
        mute_ctl();
}
static void key_plays(void)
{
    uint32_t N = QA_N(), k, t, i;
    char sg[60];
    sg_(sg, sizeof sg, "key");
    for (k = 0; k < N && k < 4u; k++) {
        uint32_t on = 0xFFu, before[NPART], best = 0, pl = QA_PLACE_OF(k);
        QA_PLAY_PLACE(pl);
        settle();
        for (t = 0; t < NPART; t++)
            for (before[t] = 0, i = 0; i < NVOICE; i++)
                before[t] += trk[t].v[i].active != 0;
        qa_inkey(1);
        frames(6);
        for (t = 0; t < NPART; t++) {
            uint32_t a = 0;
            for (i = 0; i < NVOICE; i++)
                a += trk[t].v[i].active != 0;
            if (a > before[t] && a - before[t] > best)
                best = a - before[t], on = t;
        }
        qa_inkey(0);
        frames(6);
        if (on == 0xFFu)
            viol("C_KEY", sg, "%s: sound %u (place %u) chosen, a key: no player sounding", where_(), k + 1u, pl);
        else if (lnp_tsnd[on] != pl)
            viol("C_KEY", sg, "%s: sound %u (place %u) chosen, the key plays place %u", where_(), k + 1u, pl, lnp_tsnd[on]);
        settle();
    }
}
static void c_reh(void)
{
    tx_on = 1;
    list_check();
    sel_walk();
    algo_tempo();
    drum_strip();
    key_plays();
}
static void c_show(void)
{
    uint32_t f0;
    tx_on = 1;
    if (!enter_show())
        return;
    f0 = fl_now();
    list_check();
    sel_walk();
    algo_tempo();
    drum_strip();
    key_plays();
    if (fl_now() != f0) {
        char who[120];
        flash_who(who, sizeof who);
        viol("SHOWFLASH", "SHOW sounds", "SHOW: the sounds, the tempo, the drums' mute wrote %u times to flash [%s]",
             fl_now() - f0, who);
    }
}
/* SEQ: rehearsal opens the drums (GROOVE, the drums' first page) and mutes nothing */
static void c_seq_reh(void)
{
    int m0 = QA_DRUM_MUTED();
    const char *s;
    in_press(B_SEQ);
    settle();
    s = lnp_sv_screen();
    if (lnp_stage || !strstr(s, "GROOVE"))
        viol("C_SEQREH", "STAGE SEQ", "STAGE (rehearsal): SEQ: %s (stage %u), not GROOVE(S)", s, lnp_stage);
    if (QA_DRUM_MUTED() != m0)
        viol("C_SEQREH", "STAGE SEQ mute", "STAGE (rehearsal): SEQ changed the drums' mute %d -> %d", m0, QA_DRUM_MUTED());
    printf("    REH SEQ -> %s\n", s);
}
/* SHOW: the drums' mute is momentary: back to the song's saved state on a song change (and in rehearsal after SHOW) */
static void c_show_mute(void)
{
    int m0, m1;
    uint32_t s0;
    if (!enter_show())
        return;
    m0 = QA_DRUM_MUTED();
    s0 = lnp_cur;
    in_press(B_SEQ);
    settle();
    if (QA_DRUM_MUTED() == m0) {
        viol("C_SHOWMUTE", "SHOW SEQ", "SHOW: SEQ did not change the drums' mute (%d)", m0);
        return;
    }
    in_press(BOARD_SMK37 ? B_EDIT : B_GLO);                /* the next song (FM-1: GLO; SMK: EDIT, lnp_show_input) */
    settle();
    if (lnp_cur == s0) {                                   /* (playing: it waits; the same side again: at once) */
        in_press(BOARD_SMK37 ? B_EDIT : B_GLO);
        settle();
    }
    m1 = QA_DRUM_MUTED();
    if (lnp_cur == s0)
        viol("C_SHOWMUTE", "SHOW song", "SHOW: the next song pressed twice, still song %u", s0);
    else if (m1 != m0)                                     /* (the set-up's songs: all saved with the same drums) */
        viol("C_SHOWMUTE", "SHOW song", "SHOW: drums muted by SEQ, then song %u -> %u: muted %d (saved %d)", s0,
             lnp_cur, m1, m0);
    printf("    SHOW mute: song %u muted %d -> SEQ -> song %u muted %d\n", s0, m0, lnp_cur, m1);
}
/* rehearsal: the drums' mute is the song's: saved with it (SAVE held), back after loading another song and it */
static void c_reh_mute(void)
{
    uint32_t s0 = lnp_cur;
    int m0 = QA_DRUM_MUTED();
    QA_DRUM_MUTE_TGL();
    settle();
    in_hold(B_SAVE, 1300);
    settle();
    lnp_load_now((s0 + 1u) % 3u);
    settle();
    lnp_load_now(s0);
    settle();
    if (QA_DRUM_MUTED() == m0)
        viol("C_REHMUTE", "STAGE saved", "STAGE (rehearsal): drums mute %d -> %d, SAVE held, song reloaded: %d", m0, !m0,
             QA_DRUM_MUTED());
}
/* EDIT / ENV / LFO / FX / SEL / ARP from STAGE (rehearsal): the chosen sound's page, its player the keys'; never a
 * "SELECT T1, T2 OR T3"; ALGORITHM there: the next sound, the page kept */
static void c_edit_btns(void)
{
    static const uint32_t BT[6] = {B_EDIT, B_ENV, B_LFO, B_FX, B_SCL, B_ARP};
    static const char *const BN[6] = {"EDIT", "ENV", "LFO", "FX", "SEL", "ARP"};
    uint32_t b, N = QA_N(), pl;
    char sg[60], k0[112];
    if (N < 3u)
        return;
    for (b = 0; b < 6u; b++) {
        uint32_t c, h;
        lnp_vhead_t hd;
        pl = QA_PLACE_OF(1);
        QA_PLAY_PLACE(pl);
        settle();
        tx_clear();
        msg_log[0] = 0;
        in_press(BT[b]);
        settle();
        snprintf(sg, sizeof sg, "STAGE %s", BN[b]);
        lnp_view_head(&hd);
        if (lnp_stage)
            viol("C_EDITBTN", sg, "STAGE (rehearsal): %s: still STAGE (%s)", BN[b], hd.msg);
        else if (song.sel != QA_PLACE_TRK(pl) || QA_CHOSEN() != pl)
            viol("C_EDITBTN", sg, "STAGE: sound 2 (place %u, player %u) chosen, %s: song.sel %u, chosen place %u (%s)",
                 pl, QA_PLACE_TRK(pl), BN[b], song.sel, QA_CHOSEN(), lnp_sv_screen());
        if (tx_has("SELECT T") || strstr(msg_log, "SELECT T") || tx_has("DRUM SOUND"))
            viol("C_EDITBTN", sg, "STAGE: %s: \"SELECT T1, T2 OR T3\" / \"DRUM SOUND\" (msgs %s)", BN[b], msg_log);
        if (!lnp_stage) {                                  /* ALGORITHM on the page: the next sound, the same page */
            skey(k0, sizeof k0);
            printf("    REH %s -> %s (player %u, place %u)", BN[b], lnp_sv_screen(), song.sel, QA_CHOSEN());
            c = cur_page()->fam;
            in_enc(EN_ALGO, 1);
            settle();
            snprintf(sg, sizeof sg, "%s ALGORITHM", BN[b]);
            if (QA_CHOSEN() != QA_PLACE_OF(2))
                viol("C_ALGOPAGE", sg, "%s (%s): ALGORITHM +1: chosen place %u, the list's 3rd %u", BN[b], k0,
                     QA_CHOSEN(), QA_PLACE_OF(2));
            if (lnp_stage || cur_page()->fam != c)
                viol("C_ALGOPAGE", sg, "%s: ALGORITHM +1 left the page (%s -> %s)", BN[b], k0, lnp_sv_screen());
            else if (song.sel != QA_PLACE_TRK(QA_CHOSEN()))
                viol("C_ALGOPAGE", sg, "%s: ALGORITHM +1: song.sel %u, the chosen sound's player %u", BN[b], song.sel,
                     QA_PLACE_TRK(QA_CHOSEN()));
            printf("; ALGORITHM +1 -> %s (place %u)\n", lnp_sv_screen(), QA_CHOSEN());
        }
        for (h = 0; h < 8u && !lnp_stage; h++)
            in_press(B_HOME), settle();
    }
}
#endif

static void stage_tests(void)
{
    tx_on = 0;
    run_case("pick (STAGE, SHOW)", c_pick);
    run_case("HOME / SAVE levels", c_levels);
#if !BOARD_SMK37
    run_case("SHOW: no flash", c_show_flash);             /* (nav_fm1_test's actions: the FM-1's inputs) */
#endif
    run_case("LATCH shown", c_latch);
#if QA_V20_CONTRACT
    run_case("REH: sounds", c_reh);
    run_case("SHOW: sounds", c_show);
    run_case("REH: SEQ opens GROOVE", c_seq_reh);
    run_case("SHOW: drums mute momentary", c_show_mute);
    run_case("REH: drums mute saved", c_reh_mute);
#if !BOARD_SMK37
    run_case("REH: EDIT..ARP on chosen", c_edit_btns);    /* (the SMK's own buttons: BUTTON MAP, smk_test's) */
#endif
#else
    pend("SELECT recorre sonidos 1..N sin la bateria, se detiene en los extremos (STAGE y SHOW)");
    pend("\"SOUND n/N\" = sonido elegido (STAGE y SHOW)");
    pend("ALGORITHM cambia el tempo y no el sonido (STAGE y SHOW)");
    pend("franja de bateria visible y fuera de la lista; MUTED = mute real (STAGE y SHOW)");
    pend("una tecla suena con el sonido elegido (STAGE y SHOW)");
    pend("SEQ: ensayo abre GROOVE, SHOW alterna mute (momentaneo)");
    pend("EDIT/ENV/LFO/FX/SEL/ARP sobre el sonido elegido; ALGORITHM en la pagina = el siguiente");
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
#if BOARD_SMK37
    if (lnp_gd) {                                          /* the SMK's first power-on guide: PATCH + PARA close it (ids 12,
                                                         * 13, as tests/qa/smk_test.c boot) */
        fm1_in.buttons |= 1u << 12, fm1_in.pressed |= 1u << 12;
        frames(1);
        fm1_in.buttons |= 1u << 13, fm1_in.pressed |= 1u << 13;
        frames(2);
        fm1_in.buttons &= ~(3u << 12), fm1_in.released |= 3u << 12;
        frames(4);
    }
    ui.home = 0; lnp_stage = 1; song.sel = 0;
    settle();
    if (lnp_gd)
        fprintf(stderr, "nav_stage: the SMK's guide still open (%u)\n", lnp_gd);
#endif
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
