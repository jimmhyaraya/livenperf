/* SPDX-License-Identifier: GPL-3.0-only */
/* QA (2026-12-16): the FM-1's navigation and screens in rehearsal (REH, outside SHOW), on the real firmware (the
 * editor's harness, tests/editor_host.c, built with LNP_VIEW 1: what each screen shows is captured). A breadth-first
 * walk over every screen reachable from STAGE, each action tried from each screen in a fork (as tools/navmap/nav.c):
 * every button tapped, HOME held 1 s and 3.3 s, SAVE held 1.2 s, EDIT held, SEQ / FX held with a key, EDIT + OCT-,
 * OCT- + OCT+, SAVE twice, SAVE / KNOB 1 / SAVE, HOME + SAVE, a key, and every knob (SELECT, ALGORITHM, PRESETS,
 * KNOB 1-4) +-1 and +-10 detents. On each screen and after each action the invariants below are checked; a failure is
 * written with the shortest way found to it (the actions from STAGE).
 *   HOME      a level up the fixed tree (the mic's level - 1; STAGE says HOLD 3 S; GLO goes to STAGE; the two
 *             documented exceptions: a sound's page opened from STAGE, FX opened from a sound's page), the same place
 *             whatever the way in (every screen reached by up to 4 ways, HOME tried from each)
 *   PRESETS   a level down / up, the tree's (as HOME), nothing on GLO
 *   SELECT    stays on its level; on STAGE (1.x, SELBPM) the tempo; 2.0 (-DQA_V20_CONTRACT=1, SELSND / ALGOBPM) the
 *             next / previous sound (lnp_place, stopped at the list's ends), ALGORITHM the tempo, neither the other
 *   page btns ENV LFO FX SEL ARP EDIT GLO SEQ open their family (the drums: said)
 *   flash     written only by a save (SAVE held, SAVE on a SAVE page) or the documented autosave (a knob on a song /
 *             GLO / setlist page): any other action writing = a failure
 *   data      a song, a user sound or the setlist erased / overwritten: only by SAVE held (the loaded song), the
 *             autosave (the loaded song), or a second SAVE (a question armed)
 *   screen    the mic (pick) drawn at the top left, its lit bars the level; the footer (title k / n, 1 <= k <= n) on
 *             every screen but STAGE; columns: gauge 0..1000, a parameter's value as the parameter is; a frame with no
 *             input changes nothing (stopped); no text cut (LNP_CUT_CHECK)
 *   knobs     turned past either end: no wrap, inside the range (parameter columns, list cursors)
 *   SELECT    turned past either end: k stays at 1 / n (no wrap)
 *   notes     a key played and let go, stopped: no voice left after 8 s
 *   crash     a child killed by a signal (ASan / UBSan / assert) or stuck
 * Dead actions (nothing changed on screen, in the state, no message) are listed, not failures.
 *
 *   nav_fm1_test [-p] [-d DEPTH] [-n SCREENS] [-o DIR] [-k KNOWN]   -p: the parts shown (lnp_parts_on, the annex's
 *   set-up); -n: at most this many screens (default and most 2500)
 * Exit 0 when every failure found is in KNOWN (tests/qa/nav_fm1_known.txt: "NAV-n<TAB>signature" lines). */
#define LNP_ATUN 1
#define LNP_VIEW 1
/* 2.0 "sounds" (v20-sonidos/contrato-2.0-sonidos.txt §3): STAGE's SELECT walks the sounds (lnp_place), ALGORITHM the
 * tempo. Built with -DQA_V20_CONTRACT=1 (run_nav_fm1.sh: when firmware/src defines lnp_play_place and lnp_place_of)
 * the SELECT / ALGORITHM check is 2.0's; otherwise 1.x's (SELECT on STAGE = the tempo) */
#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
/* 2.1 "the presets first" (v21/spec-nav-2.1): level 1 the lists (PRESETS BANKS BANK LIST), 2 the bank's pages; HOME
 * from a list = STAGE, from the bank's pages = the lists, from a sound's or the drums' pages = where their button
 * opened them (lnp_ret: HOMEPATH tells those ways apart as it does fs / fx); the PRESETS knob (EN_PRESET) walks no
 * levels: STAGE stays (the bank), a list stays a list (its pages, the wheels swapped there: QA_LIST_ROWS below; its
 * rows before), anywhere else (2.5, Jim) it turns the pages, SELPAGE, and the presets' wheel none, PRSPAGE. Built with
 * -DQA_V21_CONTRACT=1 (run_nav_fm1.sh: when firmware/src has lnp_lists_pg) */
#ifndef QA_V21_CONTRACT
#define QA_V21_CONTRACT 0
#endif
#define LNP_CUT_CHECK 1
#include "editor_host.c"
/* 2.1 (the coordinator 2026-12-18, final): on the three lists the wheels swapped (lnp_stage.c LNP_LISTS_SWAP): the
 * presets' wheel (EN_SELECT, printed PRESETS) the rows, the banks' wheel (EN_PRESET, printed SELECT) the pages. A
 * firmware without it: the pages on EN_SELECT, the rows on EN_PRESET */
#if defined(LNP_LISTS_SWAP) && LNP_LISTS_SWAP
#define QA_LIST_ROWS EN_SELECT
#define QA_LIST_PAGES EN_PRESET
#else
#define QA_LIST_ROWS EN_PRESET
#define QA_LIST_PAGES EN_SELECT
#endif
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <stdarg.h>
#include <string.h>

/* ------------------------------------------------------------------ input --- */
static char msg_log[256];                                  /* the messages shown during an action, "|"-separated */
static uint32_t msg_prev_t;
static char arm_msg[256];                                  /* SAVE, X, SAVE: the messages after the first SAVE */
static void msg_watch(void)
{
    if (ui.msg_t && (ui.msg_t > msg_prev_t || !strstr(msg_log, ui.msg))) {
        if (!strstr(msg_log, ui.msg) && strlen(msg_log) + strlen(ui.msg) + 2 < sizeof msg_log) {
            strcat(msg_log, ui.msg);
            strcat(msg_log, "|");
        }
    }
    msg_prev_t = ui.msg_t;
}
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); msg_watch(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void hold(uint32_t b, uint32_t ms) { uint32_t t0 = fm1_ms; bdown(b); while (fm1_ms - t0 < ms) frames(1); bup(b); frames(3); }
static void enc(uint32_t e, int32_t d) { encs[panel.enc[e]] += d; frames(3); }
static void qa_key(uint32_t bit) { fm1_in.notes |= 1u << bit; frames(4); fm1_in.notes &= ~(1u << bit); frames(3); }
static void qa_held_key(uint32_t b, uint32_t bit) { bdown(b); frames(4); qa_key(bit); frames(2); bup(b); frames(3); }

enum { A_HOME, A_SAVE, A_SEQ, A_EDIT, A_GLO, A_ENV, A_LFO, A_FX, A_SEL, A_ARP, A_PLAY, A_REC, A_OCTU, A_OCTD,
       A_HOME1, A_HOME3, A_SAVEH, A_EDITH, A_SEQK, A_FXK, A_EDOCT, A_OCTB, A_SAVE2, A_SAVEK1, A_KEY, A_SELH, A_ARPH,
       A_HOMESAVE, A_SAVEK4, A_SAVEALG, A_ENC0 };
static const char *const ANAME[] = {"HOME", "SAVE", "SEQ", "EDIT", "GLO", "ENV", "LFO", "FX", "SEL", "ARP", "PLAY",
    "REC", "OCT+", "OCT-", "HOME hold 1s", "HOME hold 3.3s", "SAVE hold 1.2s", "EDIT hold 1.2s", "SEQ hold+key",
    "FX hold+key", "EDIT hold+OCT-", "OCT-+OCT+", "SAVE,SAVE", "SAVE,K1+1,SAVE", "key", "SEL hold 1.2s",
    "ARP hold 1.2s", "HOME+SAVE", "SAVE,K4+1,SAVE", "SAVE,ALGORITHM+1,SAVE"};
static const char *const ENAME[] = {"SELECT", "ALGORITHM", "PRESETS", "K1", "K2", "K3", "K4"};
static const int8_t EDET[4] = {1, -1, 10, -10};
#define NACT (A_ENC0 + 7 * 4)
static void act_name(uint32_t a, char *b)
{
    if (a < A_ENC0) strcpy(b, ANAME[a]);
    else sprintf(b, "%s %+d", ENAME[(a - A_ENC0) / 4u], EDET[(a - A_ENC0) % 4u]);
}
static void act(uint32_t a)
{
    static const uint8_t BT[] = {B_HOME, B_SAVE, B_SEQ, B_EDIT, B_GLO, B_ENV, B_LFO, B_FX, B_SCL, B_ARP, B_PLAY, B_REC,
                                 B_OCTUP, B_OCTDN};
    if (a <= A_OCTD) { press(BT[a]); return; }
    switch (a) {
    case A_HOME1: hold(B_HOME, 1000); break;
    case A_HOME3: hold(B_HOME, 3300); break;
    case A_SAVEH: hold(B_SAVE, 1200); break;
    case A_EDITH: hold(B_EDIT, 1200); break;
    case A_SEQK: qa_held_key(B_SEQ, 0); break;
    case A_FXK: qa_held_key(B_FX, 0); break;
    case A_EDOCT: bdown(B_EDIT); frames(4); press(B_OCTDN); frames(2); bup(B_EDIT); frames(3); break;
    case A_OCTB: bdown(B_OCTDN); bdown(B_OCTUP); frames(4); bup(B_OCTDN); bup(B_OCTUP); frames(3); break;
    case A_SAVE2: press(B_SAVE); frames(6); press(B_SAVE); break;
    case A_SAVEK1: press(B_SAVE); frames(4); strcpy(arm_msg, msg_log); enc(EN_K1, 1); frames(4); press(B_SAVE); break;
    case A_SAVEK4: press(B_SAVE); frames(4); strcpy(arm_msg, msg_log); enc(EN_K4, 1); frames(4); press(B_SAVE); break;
    case A_SAVEALG: press(B_SAVE); frames(4); strcpy(arm_msg, msg_log); enc(EN_ALGO, 1); frames(4); press(B_SAVE); break;
    case A_KEY: qa_key(4); break;
    case A_SELH: hold(B_SCL, 1200); break;
    case A_ARPH: hold(B_ARP, 1200); break;
    case A_HOMESAVE: bdown(B_HOME); bdown(B_SAVE); frames(5); bup(B_HOME); bup(B_SAVE); frames(3); break;
    default: enc((a - A_ENC0) / 4u, EDET[(a - A_ENC0) % 4u]); break;
    }
}
#define SETTLE_MS 2600u                                    /* past the 1.5 s autosave, the 2 s question, the message */
static void settle(void) { uint32_t t0 = fm1_ms; while (fm1_ms - t0 < SETTLE_MS) frames(1); }

/* ------------------------------------------------------------------ state --- */
static uint32_t crc(const void *p, uint32_t n) { return lnp_dh_b(0xFFFFFFFFu, p, n) ^ 0xFFFFFFFFu; }
static uint32_t lv_now(void) { return lnp_pick_lv(); }
static int on_glo(void) { return !lnp_stage && !ui.home && !ui.menu && cur_page()->fam == FAM_GLO; }
static void skey(char *b, size_t n)                        /* the screen as a node: its name, title, k / n and modes */
{
    const char *ti = lnp_view_foot_now() ? lnp_view.title : "-";
    snprintf(b, n, "%s|%s|%u/%u|%s%s%s%s%s%s%s%s%s%s%s%s|a%u", lnp_sv_screen(), ti, lnp_view_foot_now() ? lnp_view.k : 0u,
             lnp_view_foot_now() ? lnp_view.n : 0u, is_drum(TSEL) ? "DR" : "T", song.playing ? " PLAY" : "",
             lnp_cur == LNP_NONE ? " NOSONG" : "", lnp_ask ? " ASK" : "", lnp_spk ? " PICKER" : "",
             lnp_pon_on() ? " PUTON" : "", lnp_usub_on() ? " USUB" : "", lnp_lconf ? " LCONF" : "",
             lnp_urn_on() ? " UNAME" : "", vis_on ? " VIS" : "", lnp_show ? " SHOW" : "",
             arp_prec ? " PREC" : lnp_drec ? " DREC" : "", (unsigned)lnp_act);
}
static void sname(char *b, size_t n)                       /* the screen without the modes: for the signatures */
{
    const char *ti = lnp_view_foot_now() ? lnp_view.title : "-";
    snprintf(b, n, "%s|%s%s", lnp_sv_screen(), ti, is_drum(TSEL) ? "|DR" : "");
}
typedef struct {
    uint32_t fl, songs_used, song_crc[LNP_SONGS], set_crc, set_n, users, user_crc, st_hash, scr;
} snap_t;
static void snap(snap_t *s)
{
    uint32_t k, h = 0;
    memset(s, 0, sizeof *s);
    s->fl = fl_erases + fl_progs;
    for (k = 0; k < LNP_SONGS; k++)
        if (lnp_used(k)) {
            s->songs_used |= 1u << k;
            s->song_crc[k] = crc(lnp_csong(k), sizeof(lnp_csong_t));
        }
    s->set_n = lnp_set.n;
    s->set_crc = crc(lnp_set.slot, lnp_set.n);
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k)) {
            s->users++;
            h = h * 31u + crc(up_crec(k), sizeof *up_crec(k));
        }
    s->user_crc = h;
    h = crc(song.g, sizeof song.g);
    for (k = 0; k < NTRK; k++)
        h = h * 31u + crc(trk[k].p, sizeof trk[k].p) + trk[k].eng_req;
    h = h * 31u + (uint32_t)song.octave * 7u + song.playing * 3u + lnp_cur * 11u + song.sel * 13u + lnp_scene * 17u +
        lnp_mute * 19u + lnp_latch * 23u + crc(lnp_tsnd, sizeof lnp_tsnd) + lnp_drum_snd + drum_lane * 29u;
    s->st_hash = h;
    s->scr = crc(screen + 240 * 20, sizeof screen - 240 * 20 * 2);   /* (the header's battery and USB left out) */
}

/* ---------------------------------------------------------- shared tables --- */
#define MAXN 2500u
#define MAXD 14u
#define NALT 4u
typedef struct { char key[112]; uint8_t path[MAXD], len, nalt; uint8_t alt[NALT][MAXD], altlen[NALT]; char altpred[NALT][112];
                 char pred[112]; uint8_t expanded; } node_t;
typedef struct { char check[12], sig[200], detail[260]; uint8_t path[MAXD + 1], len; uint32_t count; } viol_t;
typedef struct { char key[112]; uint8_t valid, crashed; } res_t;
#define MAXV 6000u
static struct shm {
    uint32_t nn, nv, ndead, nedge;
    node_t node[MAXN];
    res_t res[NACT];
    viol_t v[MAXV];
} *S;
static uint8_t cur_path[MAXD + 1], cur_len;               /* the way to the screen under test (+ the action) */
static void viol(const char *check, const char *sig, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void viol(const char *check, const char *sig, const char *fmt, ...)
{
    uint32_t i;
    va_list ap;
    for (i = 0; i < S->nv; i++)
        if (!strcmp(S->v[i].check, check) && !strcmp(S->v[i].sig, sig)) {
            S->v[i].count++;
            return;
        }
    if (S->nv >= MAXV)
        return;
    viol_t *v = &S->v[S->nv++];
    snprintf(v->check, sizeof v->check, "%s", check);
    snprintf(v->sig, sizeof v->sig, "%s", sig);
    va_start(ap, fmt);
    vsnprintf(v->detail, sizeof v->detail, fmt, ap);
    va_end(ap);
    memcpy(v->path, cur_path, cur_len);
    v->len = cur_len;
    v->count = 1;
}
static void path_str(const uint8_t *p, uint32_t n, char *b, size_t bn)
{
    char a[40];
    uint32_t i;
    b[0] = 0;
    snprintf(b, bn, "STAGE");
    for (i = 0; i < n; i++) {
        act_name(p[i], a);
        snprintf(b + strlen(b), bn - strlen(b), " > %s", a);
    }
}

/* ---------------------------------------------------------------- set-up --- */
static int parts;
static void setup(void)
{
    uint32_t k;
    harness_init();
    settings.palette = 1; palette_set(1);
    frames(200);
    lnp_parts_on = (uint8_t)parts;
    for (k = 0; k < 3; k++) { song.g[G_BPM] = (int16_t)(90 + 8 * k); lnp_put(k, 1); lnp_load_now(k); }
    for (k = 0; k < 3; k++) {
        static const char *const NM[3] = {"OPENER", "RIVER", "NEON"};
        lnp_load_now(k); lnp_nm_sync(); memset(lnp_nm, ' ', 12); memcpy(lnp_nm, NM[k], strlen(NM[k])); lnp_put_hdr(k);
    }
    lnp_set.n = 3; for (k = 0; k < 3; k++) lnp_set.slot[k] = (uint8_t)k;
    lnp_set_touch(); lnp_set_save();
    lnp_load_now(0);
    if (parts) {
        memcpy(lnp_scn[0].name, "INTRO", 5);
        lnp_scn[1] = lnp_scn[0]; lnp_scn[1].used = LNP_SCN_USED; lnp_scn[1].snd[0] = 2; lnp_scn[1].col = 2;
        memcpy(lnp_scn[1].name, "VERSE", 5); lnp_set_touch(); lnp_set_save();
        lnp_scene_apply(0, 1);
    }
    lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;              /* (BROWSE's one-time STAGE hint: gone, as after a first
                                                         * visit; its one write is NAV's own finding, not every path's) */
    lnp_set_save();
    frames(100);
    ui.home = 0; lnp_stage = 1; song.sel = 0;
    settle();
}

/* ------------------------------------------------------------ node checks --- */
static uint16_t px(uint32_t x, uint32_t y) { return swap16(screen[y * 240u + x]); }
static void check_pick(const char *sg)
{
    uint32_t bars = parts ? 5u : 4u, i, lit = 0, unlit = 0, other = 0, lv = lv_now();
    char s[240];
    for (i = 0; i < bars; i++) {
        uint32_t y = 1u + 3u * i;
        uint16_t a = px(7, y), b = px(7, y + 1u), g = px(7, y + 2u);
        if (a == C_LINE && b == C_LINE) unlit++;
        else if (a != C_BLACK && b != C_BLACK && a != C_LINE) { lit++; if (unlit) other++; }   /* (lit below an unlit one) */
        else other++;
        if (i + 1u < bars && g != C_BLACK) other++;
    }
    snprintf(s, sizeof s, "%s", sg);
    if (other || lit + unlit != bars)
        viol("PICK", s, "mic not drawn at the top left as 5/4 bars (lit %u unlit %u odd %u)", lit, unlit, other);
    else if (lit != lv)
        viol("PICKLV", s, "mic lights %u bars, the level is %u", lit, lv);
}
static void check_screen(void)
{
    char sg[160], val[16];
    const char *unit;
    uint32_t c;
    sname(sg, sizeof sg);
    if (!lnp_stage)
        check_pick(sg);
    else {
        uint32_t i, ok = 1;                                  /* STAGE: the mic whole and unlit */
        for (i = 0; i < (parts ? 5u : 4u); i++)
            ok &= px(7, 1u + 3u * i) == C_LINE;
        if (!ok)
            viol("PICK", sg, "STAGE: the mic not drawn unlit at the top left");
    }
    if (!lnp_stage && !ui.menu && !lnp_kq) {                /* (2.5: a kit's question: its own screen) */
        if (!lnp_view_foot_now())
            viol("FOOT", sg, "no footer drawn");
        else if (!lnp_view.title[0] && !on_glo())
            viol("FOOT", sg, "footer without a title (k/n %u/%u)", lnp_view.k, lnp_view.n);
        else if (lnp_view.n < 1u || lnp_view.k < 1u || lnp_view.k > lnp_view.n)
            viol("FOOTKN", sg, "footer k/n %u/%u", lnp_view.k, lnp_view.n);
        if (lnp_view_foot_now() && lnp_view.track != song.sel)
            viol("FOOTTRK", sg, "footer track %u, selected %u", lnp_view.track, song.sel);
        if (lnp_view_foot_now() && !lnp_view.sound[0] && !on_glo())
            viol("FOOTSND", sg, "footer without the sound's name");
        if (lnp_view_foot_now() && !on_glo() && lnp_cur != LNP_NONE && !is_drum(TSEL) && song.sel < NPART &&
            lnp_tsnd[song.sel] < LNP_SND && !lnp_pv.on) {
            const lnp_song_t *so = lnp_song(lnp_cur);
            const lnp_snd_t *d = &so->snd[lnp_tsnd[song.sel]];
            if (lnp_snd_is(TSEL, so, lnp_tsnd[song.sel]) && lnp_su(d) == 0 && d->engine != TSEL->eng_req)
                viol("FOOTENG", sg, "footer names song sound %u (engine %u) but the track plays engine %u",
                     lnp_tsnd[song.sel], d->engine, TSEL->eng_req);
        }
    }
    if (lnp_view_cols_now() && !lnp_stage) {
        for (c = 0; c < 4u; c++) {
            const lnp_vcol_t *v = &lnp_view.col[c];
            int16_t *vp = 0;
            const param_desc_t *d = ui.home ? home_param(c, &vp) : page_desc(cur_page(), c, &vp);
            if (v->ratio < -1 || v->ratio > 1000)
                viol("COLRATIO", sg, "column %u (%s %s) gauge %d", c + 1u, v->lb, v->val, v->ratio);
            if (!v->lb[0] && v->val[0])
                viol("COLLBL", sg, "column %u: value %s without a label", c + 1u, v->val);
            if (d && vp && d->label && !strncmp(d->label, v->lb, sizeof v->lb - 1) && !LNP_PAGE(cur_page()) &&
                !on_drum_page() && !(is_drum(TSEL) && !page_for_drum(cur_page()))) {
                param_format(d, *vp, val, &unit);
                if (strncmp(val, v->val, sizeof v->val - 1))
                    viol("COLVAL", sg, "column %u %s shows %s, the parameter is %d (%s)", c + 1u, v->lb, v->val, *vp, val);
                if (*vp < d->min || *vp > d->max)
                    viol("COLRANGE", sg, "column %u %s = %d outside %d..%d", c + 1u, v->lb, *vp, d->min, d->max);
            }
        }
    }
    if (!song.playing && !lnp_stage) {                       /* a frame with no input: nothing changes */
        uint32_t ver = lnp_view.ver, scr;
        frames(1);
        scr = crc(screen + 240 * 20, sizeof screen - 240 * 20 * 2);
        frames(2);
        ver = lnp_view.ver - ver;
        if (crc(screen + 240 * 20, sizeof screen - 240 * 20 * 2) != scr || ver > 0u)
            viol("UNSTABLE", sg, "the screen changes with no input (ver +%u)", ver);
    }
}
/* knobs past their ends: inside the range, no wrap (in a fork each) */
static void check_knob_ends(void)
{
    uint32_t k, e;
    char sg[160];
    sname(sg, sizeof sg);
    for (k = 0; k < 5u; k++) {
        pid_t p = fork();
        if (p == 0) {
            int dir, i;
            uint32_t ee = k < 4u ? EN_K1 + k : QA_LIST_PAGES;
            char nm[16];
            snprintf(nm, sizeof nm, "%s", k < 4u ? ENAME[3 + k] : "SELECT");
            alarm(60);
            if (lnp_stage || ui.menu || song.playing)
                _exit(0);
            for (dir = 1; dir >= -1; dir -= 2) {
                int16_t *vp = 0;
                const param_desc_t *d;
                int32_t lastv = 0, lastpos = -1, lastk = -1, first = 1;
                char key0[112];
                skey(key0, sizeof key0);
                for (i = 0; i < 30; i++) {
                    char kk[112];
                    enc(ee, 5 * dir);
                    frames(2);
                    skey(kk, sizeof kk);
                    if (k == 4u) {                       /* SELECT: k toward 1 / n, never round */
                        if (strcmp(strchr(kk, '|') ? kk : "", "") && lnp_view_foot_now()) {
                            int32_t kn = lnp_view.k;
                            if (!first && lastk >= 0 && ((dir > 0 && kn < lastk) || (dir < 0 && kn > lastk)) &&
                                lv_now() == lv_now())
                                viol("SELWRAP", sg, "SELECT %s: page %d -> %d of %u (wrapped)", dir > 0 ? "+" : "-",
                                     lastk, kn, lnp_view.n);
                            lastk = kn;
                        }
                        first = 0;
                        if (lnp_stage)
                            break;                       /* (left the level: SELECT to TRACKS etc.) */
                        continue;
                    }
                    if (strcmp(kk, key0))
                        break;                           /* (the knob changed the screen: another check) */
                    d = ui.home ? home_param(k, &vp) : page_desc(cur_page(), k, &vp);
                    if (d && vp && !LNP_PAGE(cur_page()) && !on_drum_page()) {
                        if (*vp < d->min || *vp > d->max)
                            viol("KNOBRANGE", sg, "%s %s: %d outside %d..%d", nm, d->label, *vp, d->min, d->max);
                        if (!first && ((dir > 0 && *vp < lastv) || (dir < 0 && *vp > lastv)))
                            viol("KNOBWRAP", sg, "%s %s turned %s: %d -> %d (wrapped)", nm, d->label, dir > 0 ? "+" : "-",
                                 lastv, *vp);
                        lastv = *vp;
                    } else if (lnp_view_rows_now() && lnp_view.pos != 0xFFFFu && k == 0u) {
                        if (lastpos >= 0 && ((dir > 0 && (int32_t)lnp_view.pos < lastpos) ||
                                             (dir < 0 && (int32_t)lnp_view.pos > lastpos)))
                            viol("LISTWRAP", sg, "%s turned %s: list place %d -> %u of %u (wrapped)", nm,
                                 dir > 0 ? "+" : "-", lastpos, lnp_view.pos, lnp_view.total);
                        lastpos = lnp_view.pos;
                    } else if (lnp_view_cols_now() && lnp_view.col[k].ratio >= 0) {
                        int32_t r = lnp_view.col[k].ratio;
                        if (!first && ((dir > 0 && r < lastv) || (dir < 0 && r > lastv)) &&
                            strcmp(lnp_view.col[k].lb, "SAVE") && strcmp(lnp_view.col[k].lb, "ACTION"))
                            viol("KNOBWRAP", sg, "%s (%s) turned %s: gauge %d -> %d (%s)", nm, lnp_view.col[k].lb,
                                 dir > 0 ? "+" : "-", lastv, r, lnp_view.col[k].val);
                        lastv = r;
                    }
                    first = 0;
                }
            }
            _exit(0);
        }
        waitpid(p, 0, 0);
    }
    (void)e;
}

/* -------------------------------------------------------- action checks --- */
static uint8_t nor0[sizeof nor];                           /* the flash before the action: what was written */
static void flash_who(char *b, size_t n)
{
    static const char *const ON[] = {"SETTINGS", "PROJ0", "PROJ1", "PROJ2", "PROJ3", "UPRESET0", "UPRESET1", "AUTOSAVE",
                                     "FM6BANK", "SETLIST"};
    uint32_t o, c;
    b[0] = 0;
    for (o = 0; o < OBJ_COUNT; o++)
        for (c = 0; c < 2u; c++) {
            uint32_t off = st_sector(o, c);
            if (off + 0x1000u <= sizeof nor && memcmp(nor + off, nor0 + off, 0x1000u)) {
                char t[24];
                if (o < 10u) snprintf(t, sizeof t, "%s", ON[o]);
                else if (o < OBJ_PATS) snprintf(t, sizeof t, "SONGBANK%u", o - OBJ_SONG0);
                else if (o == OBJ_PATS) snprintf(t, sizeof t, "PATS");
                else snprintf(t, sizeof t, "UB%u", o - OBJ_UB0);
                if (!strstr(b, t) && strlen(b) + strlen(t) + 2 < n) strcat(b, t), strcat(b, " ");
            }
        }
}
#if QA_V20_CONTRACT
static uint8_t qa_kpg0;                                    /* a kit's own page (KIT SOUND / MORE) before the action */
static uint32_t qa_pk0, qa_pn0;                            /* (2.5) the footer's k/n before the action */
static uint32_t qa_foot_k(uint32_t *n)
{
    char ti[20];
    uint32_t k = page_pos(n);
    strncpy(ti, cur_page()->title, 9), ti[9] = 0;
    lnp_foot_title(cur_page(), ti, &k, n);
    return k;
}
static uint32_t qa_place0;                                 /* lnp_place before the action (2.0's SELECT check) */
#endif
static int knob_act(uint32_t a)                            /* KNOB 1..4, and ALGORITHM: KNOB 1's off STAGE (2.0.1, Jim
                                                          * 2026-12-18), the tempo on STAGE: it saves as they do */
{ return a >= A_ENC0 && ((a - A_ENC0) / 4u >= EN_K1 || (a - A_ENC0) / 4u == EN_ALGO); }
static int arm_act(uint32_t a) { return a == A_SAVEK1 || a == A_SAVEK4 || a == A_SAVEALG; }
static int save_act(uint32_t a) { return a == A_SAVE || a == A_SAVEH || a == A_SAVE2 || arm_act(a) || a == A_HOMESAVE; }
static int song_page(void)                                 /* a page that saves itself (the song's level, the setlist) */
{
    const page_t *pg = cur_page();
    return lnp_stage || ui.home || pg->scope == SC_TRK || pg->fam == FAM_SAVE || pg->fam == FAM_GLO;   /* (STAGE's knobs:
                                                         * the PUNCH effect kept with the set) */
}
static void check_action(uint32_t a, const char *k0, const snap_t *s0, uint32_t lv0, int from_stg, int fxb,
                         int sub0, int glo0, int stage0, uint32_t arm0, int sp0, uint32_t bpm0, int drum0,
                         uint32_t fam0, int nosong0, int play0, const char *sg0)
{
    snap_t s1;
    char k1[112], an[40], sg[300];
    uint32_t lv1 = lv_now(), k;
    int sub1;
    int ask0 = strstr(k0, " ASK") != 0;
    snap(&s1);
    skey(k1, sizeof k1);
    act_name(a, an);
    snprintf(sg, sizeof sg, "%s @ %s", an, sg0);
    sub1 = lnp_spk || lnp_pon_on() || lnp_usub_on() || lnp_lconf || lnp_urn_on() || lnp_ask || lnp_kq;   /* (2.5: a kit's question) */
    if (lnp_show && a != A_HOME3 && !ask0)
        viol("SHOW", sg, "entered SHOW with %s", an);
    /* flash */
    if (s1.fl != s0->fl) {
        int ok = save_act(a) || (knob_act(a) && sp0) || a == A_HOME3 || ask0;   /* (SHOW entered: the mode with the set) */
        char who[120];
        flash_who(who, sizeof who);
        if (!strcmp(who, "AUTOSAVE "))
            ok = 1;                                        /* (SLOOP's working-state autosave, 2.5 s idle, 20 s apart:
                                                         * in the background, whatever the last action) */
        if (!strcmp(who, "SETTINGS ") && knob_act(a) && drum0 && strstr(k0, "DRUM|DRUM"))
            ok = 1;                                        /* (2.4: DRUM's TUNE / DECAY, the draft row of the kits' table
                                                         * kept with the settings; the bank's own stays until SAVE) */
        if (!ok)
            viol("FLASH", sg, "%u flash writes [%s] (msg: %s)", s1.fl - s0->fl, who, msg_log);
        {
            FILE *f = fopen("writes.tmp", "a");
            if (f) { fprintf(f, "%s\t%s\t%s\n", an, sg0, who); fclose(f); }
        }
    }
    /* data */
    {
        uint32_t gone = s0->songs_used & ~s1.songs_used, changed = 0;
        for (k = 0; k < LNP_SONGS; k++)
            if ((s0->songs_used & s1.songs_used & (1u << k)) && s0->song_crc[k] != s1.song_crc[k])
                changed |= 1u << k;
        if (gone && !(arm0 && save_act(a)) && a != A_SAVE2 && !arm_act(a))
            viol("ERASE", sg, "song(s) %x erased without a second SAVE (msg: %s)", gone, msg_log);
        if (arm_act(a) && !arm0 && strstr(arm_msg, "AGAIN")) {   /* (arm0: asked before: the first SAVE answered it) */
                                                             /* a question armed, then another control: it must be gone */
            char who[120];
            flash_who(who, sizeof who);
            if (gone || (s1.fl != s0->fl && strcmp(who, "AUTOSAVE ")) || s1.users != s0->users || s1.user_crc != s0->user_crc ||
                s1.set_n != s0->set_n)
                viol("ARMMOVE", sg, "SAVE armed (%s), then %s, then SAVE: it ran [%s songs-gone %x] (msg: %s)", arm_msg,
                     a == A_SAVEK1 ? "KNOB 1" : a == A_SAVEK4 ? "KNOB 4" : "ALGORITHM", who, gone, msg_log);
        }
        if (changed & ~(lnp_cur != LNP_NONE ? 1u << lnp_cur : 0u) && !(a == A_SAVE2 || arm_act(a) || a == A_SAVE))
            viol("OVERWR", sg, "song(s) %x changed, not the loaded one (msg: %s)", changed, msg_log);
        if (changed && !save_act(a) && !(knob_act(a) && sp0) && a != A_HOME3 && !(ask0 && a == A_GLO))
                                                         /* (the question NOT SAVED: GLO / SAVE = SAVE + SHOW, an explicit
                                                          * save; lnp_stage.c lnp_ask; as FLASH's ask0) */
            viol("SONGW", sg, "song(s) %x written by %s (msg: %s)", changed, an, msg_log);
        if (s1.users < s0->users && !(a == A_SAVE2 || arm_act(a)))
            viol("UERASE", sg, "user sound erased without a second SAVE (msg: %s)", msg_log);
        if (s1.user_crc != s0->user_crc && s1.users == s0->users && !save_act(a))
            viol("UWRITE", sg, "user sound changed by %s", an);
        if (s1.set_n < s0->set_n && !(a == A_SAVE2 || arm_act(a) || (a == A_SAVE && arm0)))
            viol("SETRM", sg, "setlist %u -> %u songs (msg: %s)", s0->set_n, s1.set_n, msg_log);
    }
    if (stage0 || glo0 || sub0)
        ;
    /* HOME */
#if QA_V21_CONTRACT
    if (a == A_HOME && !sub0 && !stage0 && !glo0) {
        if (qa_kpg0 ? lnp_kpg != 0 || strncmp(k1, "KIT|", 4) :   /* (2.5: from a kit's own page back to KIT) */
            lv0 == 1u ? !lnp_stage : lv0 == 2u ? lv1 != 1u : !(lnp_stage || lv1 < lv0))
            viol("HOMELV", sg, "HOME (2.1): level %u -> %u (%s)", lv0, lv1, k1);
    } else
#endif
    if (a == A_HOME && !sub0) {
        if (stage0) {
            if (!lnp_stage || !strstr(msg_log, "HOLD 3"))
                viol("HOMESTG", sg, "HOME on STAGE: %s, message %s", k1, msg_log);
        } else if (glo0) {
            if (!lnp_stage)
                viol("HOMEGLO", sg, "HOME on GLO went to %s, not STAGE", k1);
        } else if (from_stg && lv0 >= (parts ? 5u : 4u)) {
            if (!lnp_stage)
                viol("HOMEFS", sg, "HOME on a page opened from STAGE went to %s", k1);
        } else if (fxb) {
            ;                                              /* (FX from a sound's page: back there; checked below) */
        } else if (nosong0 && lv0 >= 2u && lv1 == 1u) {
            ;                                              /* (no song loaded: a sound's page goes up to SETLIST) */
        } else if (lv1 + 1u != lv0) {
            viol("HOMELV", sg, "HOME: level %u -> %u (%s)", lv0, lv1, k1);
        }
    }
    if (a == A_HOME && sub0 && strcmp(k0, k1) == 0)
        viol("HOMESUB", sg, "HOME in a sub-screen changed nothing");
    /* PRESETS: a level, as HOME / SAVE would */
#if QA_V21_CONTRACT
    if (a >= A_ENC0 && (a - A_ENC0) / 4u == EN_PRESET && !sub0) {   /* (2.1: no level: the bank, the rows, nothing) */
        size_t t0 = strcspn(k0, "|");
        if (stage0 ? !lnp_stage
                   : lv0 == 1u ? lv1 != 1u || (QA_LIST_ROWS == EN_PRESET && strncmp(k0, k1, t0 + 1u))
                   : glo0 ? lnp_stage || cur_page()->fam != FAM_GLO   /* (2.3: GLO's pages, as SELECT; never out of GLO) */
                          : QA_LIST_PAGES == EN_PRESET ? lnp_stage || lv1 != lv0   /* (2.5: the pages, one level) */
                                                       : strcmp(k0, k1) != 0)
            viol("PRESLV", sg, "SELECT (2.5) on %s: %s", stage0 ? "STAGE" : lv0 == 1u ? "a list" : "a page", k1);
        if (QA_LIST_PAGES == EN_PRESET && !stage0 && !ask0 && !lnp_ask) {   /* (2.5, Jim) every page: the next one, no wrap */
            uint32_t n, k9 = qa_foot_k(&n);
            int d = EDET[(a - A_ENC0) % 4u], to = (int)qa_pk0 + d;
            to = to < 1 ? 1 : to > (int)qa_pn0 ? (int)qa_pn0 : to;
            if (qa_pn0 && (int)k9 != to)
                viol("SELPAGE", sg, "SELECT %+d on %u/%u: %u/%u", d, qa_pk0, qa_pn0, k9, n);
        }
    } else if (QA_LIST_PAGES == EN_PRESET && a >= A_ENC0 && (a - A_ENC0) / 4u == EN_SELECT && !sub0 && !stage0 && !glo0 &&
               lv0 != 1u) {                                /* (2.5) PRESETS turns no page */
        if (strcmp(k0, k1))
            viol("PRSPAGE", sg, "PRESETS (2.5) on a page: %s", k1);
    } else
#endif
    if (a >= A_ENC0 && (a - A_ENC0) / 4u == EN_PRESET && !sub0) {
        int d = EDET[(a - A_ENC0) % 4u] > 0 ? 1 : -1;
        uint32_t top = nosong0 ? 1u : parts ? 5u : 4u;
        if (glo0) {
            if (strcmp(k0, k1))
                viol("PRESGLO", sg, "PRESETS on GLO moved to %s", k1);
        } else if (nosong0 && d < 0 && lv0 >= 2u && lv1 == 1u) {
            ;                                              /* (no song: STAGE and SETLIST only) */
        } else if ((int)lv1 != (int)lv0 + d && !(d < 0 && lv0 == 0u) && !(d > 0 && lv0 >= top) &&
                   !(drum0 && d > 0 && (strstr(k0, "GRID") || !strncmp(k0, "DRUMS ", 6) || !strncmp(k0, "KIT|", 4) ||
                                    !strncmp(k0, "DRUM|", 5)))) {   /* (2.0.1, AP-4: the screens' 2.0 names) */   /* (the GRID, 1.x; 2.0:
                                                          * its siblings KIT / DRUM too, the drums' bottom: nothing below) */
            viol("PRESLV", sg, "PRESETS %+d: level %u -> %u (%s)", d, lv0, lv1, k1);
        }
    }
#if QA_V21_CONTRACT
    if (QA_LIST_ROWS == EN_SELECT && a >= A_ENC0 && (a - A_ENC0) / 4u == EN_SELECT && !sub0 && !stage0 && !glo0 &&
        lv0 == 1u) {                                       /* (2.1: the wheels swapped: a list's rows, its page kept) */
        size_t t0 = strcspn(k0, "|");
        if (lv1 != 1u || strncmp(k0, k1, t0 + 1u))
            viol("SELROW", sg, "the presets' wheel (2.1) on a list: %s", k1);
    }
#endif
    /* SELECT: the same level */
    if (a >= A_ENC0 && (a - A_ENC0) / 4u == EN_SELECT && !sub0 && lv1 != lv0 && !(lv0 == 2u && lv1 == 2u))
        viol("SELLV", sg, "SELECT: level %u -> %u (%s)", lv0, lv1, k1);
#if QA_V20_CONTRACT
    /* 2.0: SELECT on STAGE = the previous / next sound (lnp_sound_step: stops at the ends), the tempo untouched;
     * ALGORITHM = the tempo (lnp_tempo_step), the sound untouched */
    if (a >= A_ENC0 && (a - A_ENC0) / 4u == EN_SELECT && stage0 && !lnp_ask && !lnp_kq && !nosong0) {
        int d = EDET[(a - A_ENC0) % 4u] > 0 ? 1 : -1;
        uint32_t n = lnp_nsounds(), p0 = qa_place0 < 16u ? lnp_list_pos(qa_place0) : LNP_NONE;
        int end = p0 == LNP_NONE ? n == 0u : d > 0 ? p0 + 1u >= n : p0 == 0u;
        if (!end && lnp_place == qa_place0)
            viol("SELSND", sg, "SELECT on STAGE: the sound did not change (place %u, %u of %u)", qa_place0, p0 + 1u, n);
        if ((uint32_t)song.g[G_BPM] != bpm0)
            viol("SELSND", sg, "SELECT on STAGE: the tempo changed %u -> %d", bpm0, song.g[G_BPM]);
    }
    if (a >= A_ENC0 && (a - A_ENC0) / 4u == EN_ALGO && stage0 && !lnp_ask && !lnp_kq && !nosong0) {
        int d = EDET[(a - A_ENC0) % 4u] > 0 ? 1 : -1;
        int32_t b = song.g[G_BPM];
        if ((uint32_t)b == bpm0 && !(d > 0 ? bpm0 >= (uint32_t)GP[G_BPM].max : bpm0 <= (uint32_t)GP[G_BPM].min))
            viol("ALGOBPM", sg, "ALGORITHM on STAGE: the tempo did not change (%u)", bpm0);
        if (lnp_place != qa_place0)
            viol("ALGOBPM", sg, "ALGORITHM on STAGE: the sound changed (place %u -> %u)", qa_place0, lnp_place);
    }
#else
    if (a >= A_ENC0 && (a - A_ENC0) / 4u == EN_SELECT && stage0 && (uint32_t)song.g[G_BPM] == bpm0 && !lnp_ask)
        viol("SELBPM", sg, "SELECT on STAGE: the tempo did not change (%u)", bpm0);
#endif
    /* the page buttons open their family */
    if (!sub0 && !play0 && a >= A_EDIT && a <= A_ARP && !lnp_ask) {
        static const uint8_t FAM[] = {FAM_EDIT, FAM_GLO, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_ARP};
        uint32_t want = FAM[a - A_EDIT];
        int ok = !lnp_stage && !ui.home && cur_page()->fam == want;
        if (drum0 && (want == FAM_ENV || want == FAM_LFO))
            ok = strstr(msg_log, "DRUMS: NO") != 0 || (!lnp_stage && cur_page()->fam == want);
        if (drum0 && want == FAM_EDIT)
            ok = on_drum_page() && drum_page;
        if (drum0 && !ok && !lnp_stage && !ui.home && cur_page()->fam == want)
            ok = 1;
        if (!ok)
            viol("PAGEBTN", sg, "%s went to %s (msg %s)", an, k1, msg_log);
        (void)fam0;
    }
    if (a == A_SEQ && !sub0 && !strstr(k1, "GROOVE") && !strstr(k1, "GRID") &&   /* (GROOVES 1.x, GROOVE 2.0.1) */
        !(drum0 && (!strncmp(k1, "KIT|", 4) || !strncmp(k1, "DRUM|", 5) || !strncmp(k1, "KIT ", 4))))   /* (2.3: SEQ walks GROOVE GRID
                                                         * KIT DRUM; 2.5: in a kit, SOUND and MORE) */
        viol("SEQBTN", sg, "SEQ went to %s", k1);
    /* new cuts */
    /* dead */
    if (!strcmp(k0, k1) && s1.scr == s0->scr && s1.st_hash == s0->st_hash && !msg_log[0] && s1.fl == s0->fl) {
        FILE *f = fopen("dead.tmp", "a");
        if (f) { fprintf(f, "%s\t%s\n", an, sg0); fclose(f); }
    }
    {
        FILE *f = fopen("edges.tmp", "a");
        if (f) { fprintf(f, "%s\t%s\t%s\t%s\t%u\n", k0, an, k1, msg_log, s1.fl - s0->fl); fclose(f); }
    }
}
static void check_notes(const char *sg0)
{
    uint32_t t, i, a = 0, k_;
    if (song.playing || lnp_latch || lnp_bg)
        return;
    for (t = 0; t < 400u; t++) {                           /* up to 6.4 s more */
        a = 0;
        for (k_ = 0; k_ < NPART; k_++) for (i = 0; i < NVOICE; i++) a += trk[k_].v[i].active;
        for (i = 0; i < NDRUM; i++) a += drums.v[i].active;
        if (!a)
            return;
        frames(1);
    }
    {
        uint32_t held = 0;
        for (k_ = 0; k_ < NPART; k_++) held += trk[k_].nheld;
        viol("HANG", sg0, "a key played and let go: %u voice(s) still on after 9 s (held %u)", a, held);
    }
}

/* ------------------------------------------------------------------ walk --- */
static void replay(const uint8_t *p, uint32_t n) { uint32_t i; for (i = 0; i < n; i++) { act(p[i]); settle(); } }
static void strip_act(char *k) { char *p = strstr(k, "|a"); if (p) *p = 0; }
static void expand(uint32_t ni)
{
    node_t *nd = &S->node[ni];
    char k[112], sg0[160];
    uint32_t a;
    replay(nd->path, nd->len);
    skey(k, sizeof k);
    memcpy(cur_path, nd->path, nd->len);
    cur_len = nd->len;
    if (strcmp(k, nd->key)) {
        viol("NONDET", nd->key, "replayed: %s", k);
        return;
    }
    check_screen();
    check_knob_ends();
    sname(sg0, sizeof sg0);
    if (lnp_show)
        return;                                            /* (SHOW: not this walk's) */
    for (a = 0; a < NACT; a++) {
        pid_t p = fork();
        int st = 0;
        if (p == 0) {
            snap_t s0;
            char k0[112];
            uint32_t lv0 = lv_now(), arm0 = ui.arm, ncut0 = lnp_ncut, i, bpm0 = (uint32_t)song.g[G_BPM];
            int from_stg = lnp_from_stg, fxb = lnp_fx_back != 0, glo0 = on_glo(), stage0 = lnp_stage, sp0 = song_page();
            int sub0 = lnp_spk || lnp_pon_on() || lnp_usub_on() || lnp_lconf || lnp_urn_on() || lnp_ask || lnp_kq;
            int drum0 = is_drum(TSEL) != 0, nosong0 = lnp_cur == LNP_NONE, play0 = song.playing;
            uint32_t fam0 = lnp_stage || ui.home ? 0xFFu : cur_page()->fam;
            alarm(20);
            snap(&s0);
#if QA_V20_CONTRACT
            qa_place0 = lnp_place, qa_kpg0 = lnp_kpg, qa_pk0 = qa_foot_k(&qa_pn0);
#endif
            memcpy(nor0, nor, sizeof nor);
            skey(k0, sizeof k0);
            msg_log[0] = 0, arm_msg[0] = 0;
            msg_prev_t = ui.msg_t;
            cur_path[cur_len] = (uint8_t)a;
            cur_len++;
            act(a);
            settle();
            check_action(a, k0, &s0, lv0, from_stg, fxb, sub0, glo0, stage0, arm0, sp0, bpm0, drum0, fam0, nosong0, play0,
                         sg0);
            if (a == A_KEY)
                check_notes(sg0);
            for (i = ncut0; i < lnp_ncut; i++)
                viol("CUT", lnp_cuts[i], "text cut on %s", sg0);
            skey(S->res[a].key, sizeof S->res[a].key);
            S->res[a].valid = 1;
            _exit(0);
        }
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st)) {
            char an[40], sg[240];
            act_name(a, an);
            snprintf(sg, sizeof sg, "%s @ %s", an, sg0);
            cur_path[cur_len] = (uint8_t)a;
            cur_len++;
            viol("CRASH", sg, "child %s %d", WIFSIGNALED(st) ? "signal" : "exit", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
            cur_len--;
            S->res[a].valid = 0;
        }
    }
}
static int find(const char *k) { uint32_t i; for (i = 0; i < S->nn; i++) if (!strcmp(S->node[i].key, k)) return (int)i; return -1; }

/* HOME from every way in: the same place */
static void home_paths(void)
{
    uint32_t i, j;
    for (i = 0; i < S->nn; i++) {
        node_t *nd = &S->node[i];
        char ref[112] = "", refpre[160] = "";
        if (!nd->nalt || strstr(nd->key, "STAGE") == nd->key || strstr(nd->key, " SHOW"))
            continue;
        for (j = 0; j <= nd->nalt; j++) {
            int fd[2];
            pid_t p;
            char buf[300] = "";
            if (pipe(fd))
                continue;
            p = fork();
            if (p == 0) {
                char k[112], pre[160];
                const uint8_t *pa = j ? nd->alt[j - 1u] : nd->path;
                uint32_t n = j ? nd->altlen[j - 1u] : nd->len;
                close(fd[0]);
                alarm(120);
                replay(pa, n);
#if QA_V21_CONTRACT
                snprintf(pre, sizeof pre, "fs%u fx%u rt%u dp%u pd%u", lnp_from_stg, lnp_fx_back != 0, lnp_ret,
                         lnp_dpre, lnp_pdr);             /* (2.1: the origin; 2.3, D6: the drums' own) */
#else
                snprintf(pre, sizeof pre, "fs%u fx%u", lnp_from_stg, lnp_fx_back != 0);
#endif
                press(B_HOME);
                settle();
                skey(k, sizeof k);
                strip_act(k);
                dprintf(fd[1], "%s\t%s", k, pre);
                _exit(0);
            }
            close(fd[1]);
            waitpid(p, 0, 0);
            {
                ssize_t r = read(fd[0], buf, sizeof buf - 1);
                buf[r > 0 ? r : 0] = 0;
            }
            close(fd[0]);
            {
                char *t = strchr(buf, '\t');
                if (!t)
                    continue;
                *t++ = 0;
                if (!j) {
                    strcpy(ref, buf), strcpy(refpre, t);
                } else if (strcmp(ref, buf) && !strcmp(refpre, t)) {   /* (fs / fx: the two documented exceptions) */
                    char an[600], pa[400], pb[400], sg[200];
                    path_str(nd->path, nd->len, pa, sizeof pa);
                    path_str(nd->alt[j - 1u], nd->altlen[j - 1u], pb, sizeof pb);
                    snprintf(an, sizeof an, "%s", nd->key);
                    strip_act(an);
                    snprintf(sg, sizeof sg, "%s (%s / %s)", an, refpre, t);
                    memcpy(cur_path, nd->alt[j - 1u], nd->altlen[j - 1u]);
                    cur_len = nd->altlen[j - 1u];
                    viol("HOMEPATH", sg, "HOME: %s [%s] via {%s}; %s [%s] via {%s}", ref, refpre, pa, buf, t, pb);
                }
            }
        }
    }
}

static const char *outdir = "/tmp/qa-nav/out";
static void cat_unique(const char *src, const char *dst)
{
    char cmd[600];
    snprintf(cmd, sizeof cmd, "sort %s 2>/dev/null | uniq -c | sort -rn > %s/%s; rm -f %s", src, outdir, dst, src);
    if (system(cmd)) {}
}
#ifndef NAV_NO_MAIN                                         /* (a probe built on it: its own main) */
int main(int argc, char **argv)
{
    uint32_t maxd = 10, maxn = MAXN, i, a, nfail = 0, nknown = 0;
    const char *known = "tests/qa/nav_fm1_known.txt";
    char kbuf[1 << 16] = "";
    int c;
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
    }
    {
        char cmd[300];
        snprintf(cmd, sizeof cmd, "mkdir -p %s", outdir);
        if (system(cmd)) {}
        if (chdir(outdir)) { perror(outdir); return 2; }
        unlink("dead.tmp"), unlink("edges.tmp"), unlink("writes.tmp");
    }
    S = mmap(0, sizeof *S, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (S == MAP_FAILED) { perror("mmap"); return 2; }
    setup();
    skey(S->node[0].key, sizeof S->node[0].key);
    strcpy(S->node[0].pred, "-");
    S->nn = 1;
    for (i = 0; i < S->nn; i++) {
        node_t *nd = &S->node[i];
        pid_t p;
        int st = 0;
        memset(S->res, 0, sizeof S->res);
        p = fork();
        if (p == 0) {
            alarm(1800);
            expand(i);
            _exit(0);
        }
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st)) {
            memcpy(cur_path, nd->path, nd->len);
            cur_len = nd->len;
            viol("CRASH", nd->key, "node process %s %d", WIFSIGNALED(st) ? "signal" : "exit",
                 WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
        }
        nd->expanded = 1;
        {   /* PRESETS a click counterclockwise and HOME: the same place up the tree (but where HOME has its exceptions:
             * opened from STAGE, FX from a sound's page, STAGE itself, GLO) */
            char h[112], pr[112], sg[300];
            uint32_t ap = A_ENC0 + EN_PRESET * 4u + 1u;
            if (!QA_V21_CONTRACT &&                        /* (2.1: PRESETS walks no levels: not HOME's twin) */
                S->res[A_HOME].valid && S->res[ap].valid && !strstr(nd->key, " SHOW") && !strstr(nd->key, " ASK")) {
                snprintf(h, sizeof h, "%s", S->res[A_HOME].key), snprintf(pr, sizeof pr, "%s", S->res[ap].key);
                strip_act(h), strip_act(pr);
                if (strcmp(h, pr) && strncmp(h, "STAGE|", 6) && strncmp(nd->key, "STAGE|", 6) && !strstr(nd->key, "PICKER") &&
                    !strstr(nd->key, "PUTON") && !strstr(nd->key, "USUB") && !strstr(nd->key, "LCONF") &&
                    !strstr(nd->key, "UNAME")) {
                    char k2[112];
                    snprintf(k2, sizeof k2, "%s", nd->key);
                    strip_act(k2);
                    snprintf(sg, sizeof sg, "%s", k2);
                    memcpy(cur_path, nd->path, nd->len);
                    cur_len = nd->len;
                    viol("PRESHOME", sg, "HOME goes to %s, PRESETS -1 to %s", h, pr);
                }
            }
        }
        if (i % 25u == 0u) {
            fprintf(stderr, "nav_fm1: %u / %u screens, %u failures\n", i, S->nn, S->nv);
        }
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
            } else if (j >= 0 && (uint32_t)j != i && nd->len < maxd) {
                node_t *o = &S->node[j];
                uint32_t q, dup = !strcmp(o->pred, nd->key);
                for (q = 0; q < o->nalt; q++)
                    dup |= !strcmp(o->altpred[q], nd->key);
                if (!dup && o->nalt < NALT) {
                    memcpy(o->alt[o->nalt], nd->path, nd->len);
                    o->alt[o->nalt][nd->len] = (uint8_t)a;
                    o->altlen[o->nalt] = (uint8_t)(nd->len + 1u);
                    snprintf(o->altpred[o->nalt], sizeof o->altpred[0], "%s", nd->key);
                    o->nalt++;
                }
            }
        }
    }
    fprintf(stderr, "nav_fm1: %u screens walked, HOME from every way in...\n", S->nn);
    home_paths();
    {
        FILE *f = fopen("nodes.txt", "w");
        char ps[700];
        for (i = 0; f && i < S->nn; i++) {
            path_str(S->node[i].path, S->node[i].len, ps, sizeof ps);
            fprintf(f, "%s\t%u alt\t%s\n", S->node[i].key, S->node[i].nalt, ps);
        }
        if (f) fclose(f);
    }
    cat_unique("dead.tmp", "dead.txt");
    cat_unique("writes.tmp", "writes.txt");
    {
        char cmd[300];
        snprintf(cmd, sizeof cmd, "mv -f edges.tmp edges.tsv 2>/dev/null");
        if (system(cmd)) {}
    }
    {
        FILE *f = fopen("violations.txt", "w");
        char ps[700], line[260];
        for (i = 0; i < S->nv; i++) {
            viol_t *v = &S->v[i];
            const char *id = 0;
            snprintf(line, sizeof line, "\t%s\t%s\n", v->check, v->sig);
            {
                char *h = strstr(kbuf, line);
                if (h) {                                     /* the id: the line's start */
                    char *b0 = h;
                    while (b0 > kbuf && b0[-1] != '\n') b0--;
                    id = b0;
                }
            }
            path_str(v->path, v->len, ps, sizeof ps);
            if (id) {
                nknown++;
            } else {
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
    }
    printf("nav_fm1: %u screens (%s), %u actions each, %u failures (%u known, %u new); %s/violations.txt\n", S->nn,
           parts ? "parts shown" : "parts hidden", NACT, S->nv, nknown, nfail, outdir);
    return nfail ? 1 : 0;
}
#endif
