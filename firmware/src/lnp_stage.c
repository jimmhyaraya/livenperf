/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the STAGE screen and the modes. STAGE (lnp_stage_draw, its knobs), REHEARSAL / SHOW (HOME held), SHOW's
 * buttons and LEDs, and the buttons' taps on every LIVEnPERF page (SAVE down a level, HOME up: lnp_level_down,
 * lnp_save_tap, lnp_home_tap). Was lnp_song.c (split 2026-12-05, no change). */

/* ------------------------------------------------- ESCENARIO (minimal) --- */
/* The stage screen (UX v0.2 6.1, phase 1's minimal version): the song, where it is in the set, BPM large, key and
 * time signature, its sounds, the next song. HOME on SETLIST / SONG / SONGS opens it, HOME again closes it; EDIT /
 * GLO: the previous / next song of the set (cued while the music plays). Drawn only when something on it changed. */
static uint32_t lnp_stage_sig;
static uint8_t lnp_stage_bt = 0xFFu;                  /* (1.2.1) the beat the dots show */
static uint8_t lnp_stage_sb, lnp_stage_sh;               /* (2.0) the battery's bars, the hint's turn shown */
static int16_t lnp_stage_mo;                             /* (2.0) the tip's offset shown */
static uint8_t lnp_show_list;                           /* Show: HOME tapped, the setlist shown */
static uint8_t lnp_pick;                                /* (2.0: 1.x's Show STAGE layer gone; stays 0, read by the ports) */
static uint32_t lnp_home_held(void);
static void lnp_show_list_draw(void);

/* s in FONT_L at canvas row y, scaled num/den (the splash's way: drawn small at the left, scaled in place from the
 * end); too wide for the screen: unscaled */
UI_SMALL static void lnp_big(uint32_t y, const char *s, uint16_t col, uint32_t num, uint32_t den)
{
    uint32_t w = text_w(&FONT_L, s), h = FONT_L.h, W = w * num / den, H = h * num / den, r, x, off;
    if (W > 236u || y + H > cv_h) {
        if (H > h && y + H <= cv_h)                      /* (1.1, Jim: a long name, unscaled, centred in the scaled */
            y += (H - h) / 2u;                           /* one's height) */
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

/* EDIT / GLO on the stage: the previous / next place of the set (from the one waiting, if any). By place, not by
 * song: a song twice in the set is two places (QA, Jim's set 2026-12-06) */
UI_SMALL static void lnp_step(int32_t d)
{
    int32_t p = lnp_at(lnp_cur, lnp_spos), i = lnp_cue != LNP_NONE ? lnp_at(lnp_cue, lnp_qpos) : p;
    if (!lnp_set.n || (i >= 0 && (i + d < 0 || i + d >= (int32_t)lnp_set.n))) {
        ui_message(!lnp_set.n ? "THE LIST IS EMPTY" : d < 0 ? "FIRST BANK" : "LAST BANK");   /* (said, not silent; */
        ui.msg_t = 90;                                   /* long enough to be read on stage: QA, Jim 2026-12-06) */
        return;
    }
    if (i < 0 && lnp_spos < lnp_set.n)                   /* (taken out of the set: from the place it left, QA 16-dic) */
        i = d > 0 ? (int32_t)lnp_spos : lnp_spos ? (int32_t)lnp_spos - 1 : 0;
    else
        i = i < 0 ? 0 : clamp(i + d, 0, (int32_t)lnp_set.n - 1);
    if (i == p) {
        if (lnp_cue != LNP_NONE) {
            lnp_cue = LNP_NONE;                          /* (back to the place playing: nothing waits) */
            lnp_qsong = 0;
            lnp_gen++;
        }
        return;
    }
    if (lnp_nsv_hold())
        return;
    lnp_want = (uint8_t)i;
    lnp_go(lnp_set.slot[i]);                             /* (the same song at another place: loaded again, from its start) */
}
/* the parts hidden (0.7): what picked part n (the pedal's PART#, the SMK-37's top pads) picks the set's place n */
UI_SMALL static void lnp_set_go(uint32_t n)
{
    if (n >= lnp_set.n) {
        ui_message("NO SUCH BANK");
        return;
    }
    if ((int32_t)n == lnp_at(lnp_cur, lnp_spos)) {       /* (the place playing: nothing waits, as lnp_step) */
        if (lnp_cue != LNP_NONE)
            lnp_cue = LNP_NONE, lnp_qsong = 0, lnp_gen++;
        return;
    }
    if (lnp_nsv_hold())
        return;
    lnp_want = (uint8_t)n;
    lnp_go(lnp_set.slot[n]);
}

/* the header's right end (UX Expert, Jim 2026-12-05): [a state] [unsaved] [USB] [battery], as in draw_head */
#define LNP_HEAD_R 205u                                  /* (the text's room ends here on STAGE: the mark, the battery) */
static int lnp_unsaved(void);
static uint8_t lnp_dirty_c;
UI_SMALL static int lnp_dirty(void)                      /* lnp_unsaved, measured every 300 ms (a song's record) */
{
    static uint32_t t;
    if (fm1_ms - t >= 300u) {
        t = fm1_ms;
        lnp_dirty_c = (uint8_t)(!lnp_show && lnp_unsaved());
    }
    return lnp_dirty_c;
}
/* the transport (stage: as the pages', at 28), the battery, USB (pages), the unsaved mark: red, left of them; its x */
UI_SMALL static int32_t lnp_head_marks(int stage)
{
    int32_t lvl = batt_shown(), k, bx = 236 - 19, mx;
    if (stage) {
        if (song.playing || ci_on || lnp_w1) {           /* (1.0.1: WAIT 1, amber as the count-in) */
            for (k = 0; k < 5; k++)
                cv_rect(28 + k * 2, 4 + k, 2, 10 - 2 * k, ci_on || lnp_w1 ? C_AMB : C_WHITE);
        } else {
            cv_rect(28, 5, 8, 8, C_HI);
        }
        cv_rect(bx, 4, 17, 1, C_GRAY);
        cv_rect(bx, 12, 17, 1, C_GRAY);
        cv_rect(bx, 4, 1, 9, C_GRAY);
        cv_rect(bx + 16, 4, 1, 9, C_GRAY);
        cv_rect(bx + 17, 6, 2, 5, C_GRAY);
        for (k = 0; k < lvl; k++)
            cv_rect(bx + 2 + k * 5, 6, 3, 5, lvl == 1 && batt_level() <= 1 ? C_WHITE : C_HI);
    }
    mx = (!stage && usb.config && !usb.suspended ? bx - 28 : bx) - 9;
    if (lnp_dirty())
        cv_rect(mx, 7, 5, 5, RGB(255, 60, 60));
    if (LNP_SMK_PLAY)                                    /* (the SMK-37: its pads play / load sounds, KNOB BANK +
                                                         * FADER BANK) */
        mx -= 38, cv_text(mx, stage ? 2 : 1, &FONT_S, LNP_SMK_PLAY == 2u ? "PRST" : LNP_SMK_PLAY == 3u ? "BANK" :
                          LNP_SMK_PLAY == 4u ? "ENG" : "PADS", C_AMB);   /* (2.0, QA QF-21: PADS in PLAY only; 2.0.1,
                                                         * QA P201-H-01: PADS: SONGS says SONG; ENGINE ENG; 2.1: PADS:
                                                         * PRESETS PRST, PADS: BANKS BANK) */
#if LNP_TEST
    if (lnp_t_on)                                        /* (the hardware tests: unlocked, lnp_test.c) */
        mx -= 38, cv_text(mx, stage ? 2 : 1, &FONT_S, "TEST", RGB(255, 60, 60));
#endif
    return mx - 5;
}
/* the pages' header, right of the BPM: the state that matters most, one at a time (PAT REC, LEARN, the part or song
 * waiting, OCT), in amber, right-aligned to the unsaved mark */
UI_SMALL static void lnp_head_state(void)
{
    char t[12], nm[13];
    int32_t r = lnp_head_marks(0);
    t[0] = 0;
    if (arp_prec)
        str_cpy(t, "PAT REC", sizeof t);
    else if (mlu.on || lnp_plearn || lnp_rlrn)           /* (C7-1: the pedal's LEARN, GLO > MIDI 4, too; the remote's) */
        str_cpy(t, "LEARN", sizeof t);
    else if (lnp_qscn != LNP_NONE) {
        str_cpy(t, "> ", sizeof t);
        if (!lnp_scn_name(lnp_qscn, t + 2))
            str_cpy(t + 2, "PART ", 6), fmt_int(t + 7, (int32_t)lnp_qscn + 1);
    } else if (lnp_cue != LNP_NONE) {
        lnp_name(lnp_cue, nm);
        lnp_fitn(nm, 6);
        str_cpy(t, "> ", sizeof t);
        str_cpy(t + 2, nm, sizeof t - 2);
    } else if (song.octave) {
        str_cpy(t, song.octave > 0 ? "OCT +" : "OCT -", sizeof t);
        fmt_int(t + 5, song.octave > 0 ? song.octave : -song.octave);
    }
    if (t[0])
        cv_text(r - text_w(&FONT_S, t), 1, &FONT_S, t, C_AMB);
}
UI_SMALL static uint32_t lnp_head_sig(void)
{
    return lnp_pick_lv() * 0x9E3779B1u ^ (uint32_t)lnp_dirty() * 0x2545Fu ^ (uint32_t)arp_prec * 0x6B43u ^
           (uint32_t)lnp_qscn * 0x3C6EFu ^ (uint32_t)lnp_cue * 0x1B873u ^ (uint32_t)lnp_plearn * 0x7F4A7u ^
           (uint32_t)LNP_SMK_PLAY * 0x5BD1Eu;
}
/* the STAGE knobs' names under their bars (UX Expert, Jim 2026-12-05): FLT SPC DST, then PUNCH's effect, red while it
 * plays; y in the canvas begun */
UI_SMALL static void lnp_knob_names(int32_t y)
{
    static const char *const KN[3] = {"FLT", "SPC", "DST"};
    char pn[12];
    uint32_t c, i, j;
    str_cpy(pn, PUNCH_NAME[lnp_pfx % PUNCH_NFX], sizeof pn);
    if (str_len(pn) > 7u) {                              /* (7 letters fit its column: KILL L / M / H, AUTOPAN, FADEOUT) */
        if (pn[0] == 'K')
            pn[6] = 0;
        else
            for (i = j = 0; (pn[j] = pn[i]) != 0; i++)
                j += pn[i] != ' ' && pn[i] != '-';
    }
    for (c = 0; c < 4u; c++) {
        const char *t = c < 3u ? KN[c] : pn;
        cv_text((int32_t)c * 60 + 30 - text_w(&FONT_S, t) / 2, y, &FONT_S, t, c == 3u && lnp_pon ? RGB(255, 60, 60) : C_DIM);
    }
}
/* (1.0, Jim 2026-12-09) TIPS: on STAGE in rehearsal, stopped, after 20 s untouched, one every 8 s in turn, on a
 * band of their own (a bulb; a long one moves); GLO > SETUP KNOB 3 turns them off. The FM-1's 10, the SMK-37's 20 (its buttons by lnp_bw) */
#include "lnp_tips.h"                                   /* (the table: tests/smk_words_test.c checks each fits) */
#define LNP_NTIP (sizeof LNP_TIPS / sizeof LNP_TIPS[0])
#define LNP_TIPS_OFF (LNP_TEST && !BOARD_SMK37)          /* (1.0.1: none in the FM-1's -test, for room; tools/hil checks none) */
static uint8_t lnp_tip_i = LNP_NTIP - 1u, lnp_tip_on;
static uint32_t lnp_tip_t;
UI_SMALL static const char *lnp_tip(void)                /* the tip to show now, 0: none */
{
    if (LNP_TIPS_OFF || !lnp_tips || lnp_show || song.playing || transport_req || lnp_cur == LNP_NONE) {
        lnp_tip_on = 0;
        return 0;
    }
    if (lnp_set.rsv[2] & LNP_R2_ALLS) {                  /* (1.2.3, Jim) a unit as new: the way to every sound, at once and
                                                          * held, till BROWSE is opened (lnp_pages.c lnp_brw_poll) */
        lnp_tip_on = 2;
        lnp_tip_t = fm1_ms;
        return LNP_TIP_ALLS;
    }
    if (fm1_ms - ui_input_ms < 20000u) {
        lnp_tip_on = 0;
        return 0;
    }
    if (!lnp_tip_on || fm1_ms - lnp_tip_t >= 8000u) {    /* (the next one: in turn, every one before any again) */
        lnp_tip_on = 1;
        lnp_tip_t = fm1_ms;
        lnp_tip_i = (uint8_t)((lnp_tip_i + 1u) % LNP_NTIP);
    }
    return LNP_TIPS[lnp_tip_i];
}

/* (1.2, Jim on the Elite: no beat to see on the screen) the bar's beats as dots, by TAP's figure (as PLAY's light: 4/4
 * four, 6/8 two, 5/8 five); its beat now, 0xFF when no clock runs (stopped without the background clock, a count-in) */
UI_SMALL static uint32_t lnp_beat_now(uint32_t *n)
{
    uint32_t uu = (uint32_t)lnp_tapu * (BEAT_U / 4u), e = lnp_bar_e ? lnp_bar_e : 8u;
    *n = uu ? e * (BEAT_U / 2u) / uu : 0u;
    if (*n > 16u)
        *n = 16u;
    if (!uu || !*n || ci_on || (!song.playing && !lnp_bg))
        return 0xFFu;
    return lnp_inbar() / uu % *n;
}
static uint16_t lnp_beat_col(uint32_t k, uint32_t b)   /* (1.1.3, Jim on the Elite) stopped, the background clock's
                                                         * beat dimmer: the 1 seen before PLAY, not taken for playing */
{
    if (!song.playing)
        return k != b ? C_LINE : k ? C_DIM : C_GRAY;
    return k != b ? C_DIM : k ? C_WHITE : C_AMB;
}
UI_SMALL static void lnp_beat_dots(int32_t y)            /* centred; the 1 wider, in amber when it is the beat now */
{
    uint32_t n, b = lnp_beat_now(&n), k, w = n > 4u ? 14u : 20u, g = n > 4u ? 6u : 8u, x;
    if (b == 0xFFu)
        return;
    x = 120u - (n * (w + g) - g + 6u) / 2u;
    for (k = 0; k < n; k++) {
        uint32_t ww = k ? w : w + 6u;
        cv_rect((int32_t)x, y, (int32_t)ww, 10, lnp_beat_col(k, b));
        x += ww + g;
    }
}
/* (2.0, Jim 2026-12-17; UX's alternative A) STAGE: the song's sounds in a list, its drums apart. The rows of the screen
 * (one layout of 240, drawn in two halves of 120: cv_oy): */
#define LNP_SY_BAND 48                                  /* the band: NEXT, the part, what waits */
#define LNP_SY_ROWS 68                                  /* four sounds, 22 each */
#define LNP_SY_DRUM 158                                 /* the drums: muted, their groove, their kit */
#define LNP_SY_DOTS 180                                 /* the beat (OCT left of it); the tip's band over it */
#define LNP_SY_KNOB 198                                 /* the STAGE knobs' names, their bars under them */
#define LNP_SY_FOOT 220                                 /* the hint, Show's PCH DRP LAT; a message over it */
UI_SMALL static void lnp_stage_dots(int32_t y)           /* the beat strip (16 rows): OCT, the dots */
{
    char b[12];
    lnp_beat_dots(y + 3);
    if (song.octave) {                                   /* the keys' octave, when moved */
        str_cpy(b, song.octave > 0 ? "OCT +" : "OCT -", sizeof b);
        fmt_int(b + 5, song.octave > 0 ? song.octave : -song.octave);
        cv_text(4, y, &FONT_S, b, C_AMB);
    }
}
UI_SMALL static void lnp_stage_play_tri(int32_t x, int32_t y, uint16_t c)   /* "▶": a triangle 7 wide, 11 high */
{
    int32_t k;
    for (k = 0; k < 6; k++)
        cv_rect(x + k, y + k, 1, 11 - 2 * k, c);
}
UI_SMALL static void lnp_stage_sounds(void)              /* four of the song's sounds, the chosen one's row lit */
{
    uint32_t n = lnp_nsounds(), sel = lnp_list_pos(lnp_place), first, r, lay = lnp_place_layer(lnp_place);
    char nm[16], eng[10], num[4];
    if (lnp_cur == LNP_NONE)
        return;
    if (!n) {
        cv_text(8, LNP_SY_ROWS + 3, &FONT_S, "NO PRESETS YET", C_DIM);
        cv_text(8, LNP_SY_ROWS + 25, &FONT_S, lnp_bw(LNP_HINT_ALLP), C_DIM);
        return;
    }
    if (sel < n && !lnp_snd_listing()) {                 /* (2.0.1, Jim 2026-12-18) playing: the chosen sound big, its
                                                          * neighbours small; the list only while searching */
        uint32_t p = lnp_place_of(sel);
        int32_t x;
        lnp_lbl_n = 12;
        x = (int32_t)lnp_place_info(p, nm, eng);
        lnp_lbl_n = 8;
        if (x) {
            char b[24];
            lnp_fitn(nm, 12);
            fmt_int(b, (int32_t)sel + 1);
            str_cpy(b + str_len(b), " / ", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)n);
            cv_text(6, LNP_SY_ROWS + 1, &FONT_S, b, C_DIM);
            eng[9] = 0;
            cv_text(234 - text_w(&FONT_S, eng), LNP_SY_ROWS + 1, &FONT_S, eng, C_DIM);
            cv_text(120 - (int32_t)text_w(&FONT_L, nm) / 2, LNP_SY_ROWS + 22, &FONT_L, nm, C_AMB);
            if (lay != LNP_NONE && lay < LNP_SNDS) {
                lnp_lbl_n = 12;
                str_cpy(b, "+ LAYER ", sizeof b);
                x = (int32_t)lnp_place_info(lay, b + 8, eng);
                lnp_lbl_n = 8;
                if (x)
                    cv_text(120 - (int32_t)text_w(&FONT_S, b) / 2, LNP_SY_ROWS + 56, &FONT_S, b, RGB(190, 120, 255));
            }
            for (r = 0; r < 2u; r++) {                   /* the one before, the one after */
                if (r ? sel + 1u >= n : !sel)
                    continue;
                lnp_lbl_n = 12;
                str_cpy(b, r ? "" : "< ", sizeof b);
                x = (int32_t)lnp_place_info(lnp_place_of(r ? sel + 1u : sel - 1u), b + str_len(b), eng);
                lnp_lbl_n = 8;
                if (!x)
                    continue;
                if (r)
                    str_cpy(b + str_len(b), " >", sizeof b - str_len(b));
                cv_text(r ? 234 - (int32_t)text_w(&FONT_S, b) : 6, LNP_SY_ROWS + 72, &FONT_S, b, C_DIM);
            }
            return;
        }
    }
    first = sel < n && n > 4u ? (uint32_t)clamp((int32_t)sel - 1, 0, (int32_t)n - 4) : 0u;
    for (r = 0; r < 4u && first + r < n; r++) {
        uint32_t p = lnp_place_of(first + r), on = first + r == sel;
        int32_t y = LNP_SY_ROWS + (int32_t)r * 22;
        uint16_t tc = on ? C_BLACK : C_HI;
        uint32_t ok;
        lnp_lbl_n = 12;                                  /* (the list's names: 12 letters, nm holds 16) */
        ok = lnp_place_info(p, nm, eng);
        lnp_lbl_n = 8;
        if (!ok)
            continue;
        if (on)
            lnp_rrect(0, y, 234, 21, C_AMB);   /* (2.0 image D: rounded, lnp_gfx.h) */
        fmt_int(num, (int32_t)p + 1);
        cv_text(6, y + 3, &FONT_S, num, on ? C_BLACK : C_DIM);
        lnp_fitn(nm, 12);
        cv_text(30, y + 3, &FONT_S, nm, tc);
        if (on)
            cv_text(228 - text_w(&FONT_S, "KEYS"), y + 3, &FONT_S, "KEYS", C_BLACK);
        else if (p == lay)
            cv_text(228 - text_w(&FONT_S, "+ LAYER"), y + 3, &FONT_S, "+ LAYER", RGB(190, 120, 255));
        else if (lnp_place_ringing(p))
            lnp_stage_play_tri(220, y + 5, RGB(60, 220, 120));
    }
    if (n > 4u) {                                        /* where the four are in the list */
        int32_t h = 88 * 4 / (int32_t)n, y0 = (88 - h) * (int32_t)first / (int32_t)(n - 4u);
        cv_rect(237, LNP_SY_ROWS, 2, 88, C_LINE);
        cv_rect(237, LNP_SY_ROWS + y0, 2, h, C_GRAY);
    }
}
UI_SMALL static void lnp_stage_drums(void)               /* DRUMS (red, muted), their groove, their kit; ▶ while they play */
{
    char g[10], k[16];
    int m = lnp_drums_muted();
    int32_t x;
    uint16_t rc = m ? C_GRAY : RGB(255, 60, 60);         /* (UX: muted, a box in a middle tone, never filled red: that
                                                          * reads as on, recording, and competes with SHOW) */
    if (lnp_cur == LNP_NONE)
        return;
    lnp_rframe(2, LNP_SY_DRUM, 58, 19, rc);
    cv_text(31 - text_w(&FONT_S, m ? "MUTED" : "DRUMS") / 2, LNP_SY_DRUM + 2, &FONT_S, m ? "MUTED" : "DRUMS", rc);
    lnp_drum_what(g);
    g[7] = 0;
    x = cv_text(68, LNP_SY_DRUM + 2, &FONT_S, g, m ? C_DIM : C_HI) + 10;
    str_cpy(k, "KIT ", sizeof k);
    str_cpy(k + 4, DRUM_KIT_NAMES[drum_kit() % DRUM_KITS], sizeof k - 4u);
    lnp_fitn(k, 12);
    cv_text(x, LNP_SY_DRUM + 2, &FONT_S, k, m ? C_DIM : C_AMB);
    if (song.playing && !m && (lnp_scn[lnp_scene % LNP_SCN].drum & 1u))
        lnp_stage_play_tri(226, LNP_SY_DRUM + 4, RGB(60, 220, 120));
    else
        cv_rect(226, LNP_SY_DRUM + 5, 8, 8, C_AMB);
}
/* one half of STAGE: h 0 the top (cv_oy 0), 1 the bottom (cv_oy -120); what crosses the line, drawn in both */
UI_SMALL static void lnp_stage_half(uint32_t h, int32_t at, const char *tip, char *tb, int32_t mo, uint32_t ring)
{
    char b[40], nm[13], pt[24];
    uint32_t i, x, w;
    int32_t nx;
    if (!h) {
        int32_t hr;
        lnp_pick_draw(0);                                /* (UX Expert, Jim 2026-12-05: the pages' header, level 0) */
        hr = lnp_head_marks(1);                          /* the transport, the battery, REH's unsaved mark */
        uint32_t bq;                                     /* (2.1, QA M21-12: "--" kept "BANK " where "1/1" would not:
                                                          * one form, SHOW 3/3 and SHOW --; measured as "n/n") */
        x = (uint32_t)cv_text(44, 2, &FONT_S, lnp_mute ? "MUTE" : lnp_drop ? "DROP" : lnp_show ? "SHOW" : "REH",
                              lnp_show || lnp_mute || lnp_drop ? RGB(255, 60, 60) : C_AMB) + 7u;
        str_cpy(b, "BANK ", sizeof b);           /* (2.1, Jim: BANK 3/16, was SONG) */
        if (at >= 0) {
            fmt_int(b + 5, at + 1);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)lnp_set.n);
        } else {
            str_cpy(b + 5, "--", 3);
        }
        bq = at >= 0 ? 0u : 8u;
        pt[0] = 0;
        i = 0;
        if (lnp_cur != LNP_NONE && lnp_parts_on) {       /* the scene: "PART 2/3", "VERSO 2/3" when named */
            char kn[10];
            if (!lnp_scn_name(lnp_scene, pt))
                str_cpy(pt, "PART", sizeof pt);
            str_cpy(kn, " ", sizeof kn);
            fmt_int(kn + 1, (int32_t)lnp_scene + 1);
            str_cpy(kn + str_len(kn), "/", 2);
            fmt_int(kn + str_len(kn), (int32_t)lnp_scn_count());
            w = text_w(&FONT_S, kn);                     /* (no room: "BANK " goes, then the part's name shortens) */
            if (x + text_w(&FONT_S, b) + bq + 7u + text_w(&FONT_S, pt) + w > LNP_HEAD_R)
                i = 5;
            while (str_len(pt) > 1u && x + text_w(&FONT_S, b + i) + 7u + text_w(&FONT_S, pt) + w > LNP_HEAD_R)
                LNP_CUTN(pt, str_len(pt) - 1u);
            str_cpy(pt + str_len(pt), kn, sizeof pt - str_len(pt));
        }
        if (!pt[0] && !i) {                              /* (QA QW-V20-E29: no room for the tempo, Show's longer word:
                                                          * "SONG " goes, as for a part, not the name's letters) */
            char tb3[12];
            fmt_int(tb3, song.g[G_BPM]);
            str_cpy(tb3 + str_len(tb3), " BPM", 5);
            if (hr - text_w(&FONT_S, tb3) <= (int32_t)(x + text_w(&FONT_S, b) + bq + 7u))
                i = 5;
        }
        x = (uint32_t)cv_text((int32_t)x, 2, &FONT_S, b + i, C_GRAY) + 7u;
        if (pt[0]) {
            int32_t xs = (int32_t)LNP_HEAD_R - (int32_t)text_w(&FONT_S, pt);
            xs = xs < 132 ? xs : 132;
            cv_text(xs > (int32_t)x ? xs : (int32_t)x, 2, &FONT_S, pt, LNP_SCOL[lnp_scn_col(lnp_scene)]);
        }
        {                                                /* (2.0) the tempo, right in the header; the key and time and
                                                          * the sound's place, right under it; the name left */
            int32_t rw;
            int top;
            fmt_int(b, song.g[G_BPM]);
            str_cpy(b + str_len(b), " BPM", 5);
            top = !pt[0] && hr - text_w(&FONT_S, b) > (int32_t)x;
            if (top)
                cv_text(hr - text_w(&FONT_S, b), 2, &FONT_S, b, C_AMB);
            str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), LNP_SIG[lnp_sig_now % LNP_NSIG], 5);
            if (!top) {                                  /* (a part in the header, or no room there even without
                                                          * "SONG " (QA QF-54, E29): the tempo with the key) */
                char tb2[12];
                fmt_int(tb2, song.g[G_BPM]);
                str_cpy(b + str_len(b), " ", 2);
                str_cpy(b + str_len(b), tb2, 5);
            }
            rw = text_w(&FONT_S, b);
            cv_text(236 - rw, 17, &FONT_S, b, C_GRAY);
            if (lnp_cur != LNP_NONE && lnp_nsounds() && lnp_list_pos(lnp_place) < lnp_nsounds()) {
                char sn[16];
                str_cpy(sn, "PRESET ", sizeof sn);       /* (2.1, Jim: PRESET 4/15, was SOUND) */
                fmt_int(sn + 7, (int32_t)lnp_list_pos(lnp_place) + 1);
                str_cpy(sn + str_len(sn), "/", 2);
                fmt_int(sn + str_len(sn), (int32_t)lnp_nsounds());
                cv_text(236 - text_w(&FONT_S, sn), 31, &FONT_S, sn, C_GRAY);
                rw = rw > text_w(&FONT_S, sn) ? rw : text_w(&FONT_S, sn);
            }
            if (lnp_cur != LNP_NONE)                     /* the song's name, large, left of them */
                lnp_name(lnp_cur, nm);
            else
                str_cpy(nm, "NO BANK", sizeof nm);
            while (str_len(nm) > 1u && 4 + text_w(&FONT_L, nm) > 236 - rw - 8)
                LNP_CUTN(nm, str_len(nm) - 1u);
            cv_text(4, 14, &FONT_L, nm, lnp_cur != LNP_NONE ? C_HI : C_DIM);
        }
    }
    if (lnp_cur != LNP_NONE && LNP_SY_BAND < 120 && !h) {   /* the band, in the part's colour (the song's) */
        nm[0] = 0, pt[0] = 0;
        if (!lnp_parts_on) {                             /* (1.1: no parts: the next song of the set, "LAST SONG"; 2.1,
                                                          * Jim: "NEXT BANK: RIVER", "LAST BANK") */
            if (at >= 0 && (uint32_t)at + 1u < lnp_set.n) {
                char nx2[13];
                lnp_name(lnp_set.slot[at + 1], nx2);
                lnp_fitn(nx2, 12);
                str_cpy(pt, "NEXT BANK: ", sizeof pt);
                str_cpy(pt + 11, nx2, sizeof pt - 11u);
            } else if (at >= 0) {
                str_cpy(pt, "LAST BANK", sizeof pt);
            } else if (lnp_spos < lnp_set.n) {           /* (taken out of the set: the song now at its place) */
                char nx2[13];
                lnp_name(lnp_set.slot[lnp_spos], nx2);
                lnp_fitn(nx2, 12);
                str_cpy(pt, "NEXT BANK: ", sizeof pt);
                str_cpy(pt + 11, nx2, sizeof pt - 11u);
            } else {                                     /* (2.1, QA M21-13: not an empty band) */
                str_cpy(pt, lnp_set.n ? "NOT IN THE LIST" : "THE LIST IS EMPTY", sizeof pt);
            }
        } else if (!lnp_scn_name(lnp_scene, nm)) {
            str_cpy(nm, "PART ", sizeof nm);
            fmt_int(nm + 5, (int32_t)lnp_scene + 1);
        }
        lnp_rrect(0, LNP_SY_BAND, 240, 18, LNP_SCOL[lnp_scn_col(lnp_scene)]);
        if (lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE) {   /* (v0.3) what waits for the bar: the right half */
            char wn[13];
            int e = lnp_end_s != LNP_S_NONE;
            if (!lnp_parts_on) {
                str_cpy(nm, pt, sizeof nm);
                if (pt[0] == 'N')                        /* (2.1: in half the band "NEXT: RIV", as 2.0) */
                    str_cpy(nm + 4, pt + 9, sizeof nm - 4u);
            }
            lnp_fitn(nm, 9);
            cv_text(60 - (int32_t)text_w(&FONT_S, nm) / 2, LNP_SY_BAND + 1, &FONT_S, nm, C_BLACK);
            if (e)
                str_cpy(wn, "> END", sizeof wn);
            else if (str_cpy(wn, "> ", sizeof wn), !lnp_scn_name(lnp_qscn, wn + 2))
                str_cpy(wn + 2, "PART ", 6), fmt_int(wn + 7, (int32_t)lnp_qscn + 1);
            if ((ui.frame / 8u) & 1u) {
                lnp_rrect(120, LNP_SY_BAND, 120, 18, e ? RGB(255, 60, 60) : LNP_SCOL[lnp_scn_col(lnp_qscn)]);
                cv_text(180 - (int32_t)text_w(&FONT_S, wn) / 2, LNP_SY_BAND + 1, &FONT_S, wn, C_BLACK);
            } else {
                cv_rect(120, LNP_SY_BAND, 120, 18, C_BLACK), lnp_rrect(110, LNP_SY_BAND, 10, 18, LNP_SCOL[lnp_scn_col(lnp_scene)]);
                cv_text(180 - (int32_t)text_w(&FONT_S, wn) / 2, LNP_SY_BAND + 1, &FONT_S, wn, C_HI);
            }
        } else {
            const char *t = lnp_parts_on ? nm : pt;
            cv_text(120 - (int32_t)text_w(&FONT_S, t) / 2, LNP_SY_BAND + 1, &FONT_S, t, C_BLACK);
        }
    }
    lnp_stage_sounds();                                  /* (rows 68..156: both halves) */
    if (!h)
        return;
    lnp_stage_drums();
    if (tip) {   /* (1.0, Jim 2026-12-09) the tip's band: dark amber, a lighter line on top, a bulb, the text (a window
                  * of it while it moves: never past the band) */
        static const uint8_t BULB[7][4] = {{5, 2, 6, 1}, {4, 3, 8, 1}, {3, 4, 10, 4}, {4, 8, 8, 1}, {5, 9, 6, 2},
                                           {6, 12, 4, 1}, {6, 14, 4, 1}};   /* (the bulb: its rows, x y w h) */
        uint32_t k = (uint32_t)mo >> 3, m = (uint32_t)mo & 7u, n = 28u;
        int32_t y = LNP_SY_DOTS - 2;
        tb[k + n] = 0;
        lnp_rrect(0, y, 240, 18, RGB(58, 46, 10));
        cv_text(16 - (int32_t)m, y + 1, &FONT_S, tb + k, RGB(255, 226, 120));
        cv_rect(234, y, 6, 18, C_BLACK), lnp_rrect(226, y, 14, 18, RGB(58, 46, 10));   /* (the text's tail inside) */
        lnp_rrect(0, y, 15, 18, RGB(58, 46, 10)), cv_rect(5, y, 10, 18, RGB(58, 46, 10));
        cv_rect(3, y, 234, 1, RGB(150, 118, 34));
        for (n = 0; n < 7u; n++)
            cv_rect(BULB[n][0], y + BULB[n][1], BULB[n][2], BULB[n][3], RGB(255, 226, 120));
    } else {
        lnp_stage_dots(LNP_SY_DOTS);                     /* (1.2: where the tips go, stopped) */
    }
    lnp_knob_names(LNP_SY_KNOB);
    {   /* the STAGE knobs, under each one, in its colour: FILTER from the middle, SPACE, DUST, PUNCH (full while held) */
        int32_t v[4], c, yb = LNP_SY_KNOB + 16;
        v[0] = song.g[G_FILT] * 26 / 64, v[1] = fx_space * 52 / 127, v[2] = song.g[G_DUST] * 52 / 127, v[3] = lnp_pon ? 52 : 0;
        for (c = 0; c < 4; c++) {
            int32_t xc = c * 60 + 4;
            lnp_dots(xc, yb + 2, 52, C_DIM);
            if (c == 0) {
                cv_rect(xc + 26 + (v[0] < 0 ? v[0] : 0), yb, v[0] < 0 ? -v[0] : v[0], 4, TE_COL[0]);
                cv_rect(xc + 26, yb - 1, 1, 6, C_DIM);
            } else {
                cv_rect(xc, yb, v[c], 4, TE_COL[c]);
            }
        }
    }
    if (lnp_ask) {                                       /* RF-11: the question over the drums and below */
        int32_t y = LNP_SY_DRUM;
        cv_rect(0, y, 240, 240 - y, C_BLACK);
        cv_text(8, y, &FONT_S, "NOT SAVED", RGB(255, 60, 60));
        cv_text(cv_text(cv_text(cv_text(8, y + 18, &FONT_S, lnp_bname(B_GLO), C_AMB), y + 18, &FONT_S, "/", C_AMB),
                        y + 18, &FONT_S, lnp_bname(B_SAVE), C_AMB) + 8, y + 18, &FONT_S, "SAVE + SHOW", C_AMB);
        cv_text(cv_text(8, y + 36, &FONT_S, lnp_bname(B_EDIT), C_AMB) + 8, y + 36, &FONT_S, "DISCARD + SHOW", C_AMB);
        cv_text(cv_text(8, y + 54, &FONT_S, lnp_bname(B_HOME), C_GRAY) + 8, y + 54, &FONT_S, "CANCEL", C_GRAY);
        lnp_foot_msg(LNP_SY_FOOT);
        return;
    }
    x = 4;
    if (lnp_show) {                                      /* Show (UX Expert, Jim 2026-12-05): what the buttons hold:
                                                          * PCH, DRP, LAT, always in place */
        static const char *const LB[3] = {"PCH", "DRP", "LAT"};
        uint32_t on = (uint32_t)lnp_pon | (uint32_t)(lnp_drop != 0) << 1 | (uint32_t)(lnp_latch != 0) << 2;
        int32_t by = LNP_SY_FOOT + 2;
        for (i = 0; i < 3u; i++) {
            int32_t bx = 2 + 33 * (int32_t)i;
            uint16_t c = (on >> i) & 1u ? (i < 2u ? RGB(255, 60, 60) : C_AMB) : C_DIM;
            if ((on >> i) & 1u) {
                lnp_rrect(bx, by, 30, 16, c);
            } else {
                lnp_rframe(bx, by, 30, 16, c);
            }
            cv_text(bx + 15 - (int32_t)text_w(&FONT_S, LB[i]) / 2, by, &FONT_S, LB[i], (on >> i) & 1u ? C_BLACK : c);
        }
        x = 104;
    } else if (lnp_latch) {                              /* (2.0.1, QA B_LATCH_REH: rehearsal's LATCH said, as Show's LAT
                                                          * box; the hint or NEXT beside it, the hint when it fits) */
        lnp_rrect(2, LNP_SY_FOOT + 2, 30, 16, C_AMB);
        cv_text(17 - (int32_t)text_w(&FONT_S, "LAT") / 2, LNP_SY_FOOT + 2, &FONT_S, "LAT", C_BLACK);
        x = 37;
    }
    nx = lnp_cue != LNP_NONE ? (int32_t)lnp_cue : -1;
    if (nx >= 0) {                                       /* a song cued: said on the last line */
        str_cpy(b, "NEXT: ", sizeof b);
        lnp_name((uint32_t)nx, b + 6);
        cv_text((int32_t)x + ((236 - (int32_t)x) - text_w(&FONT_S, b)) / 2, LNP_SY_FOOT + 2, &FONT_S, b, C_HI);
    } else {
        const char *hn = LNP_TIP_KNOBS;                  /* (QA QW-V20-E12: the knobs as printed; SELECT's role is
                                                          * printed PRESETS; 2.1, UX: PRESET and BANK, lnp_tips.h) */
        const char *hh = lnp_show ? "HOME: BANK LIST" :  /* (2.0.1, QA BF-F-02: Show's line fixed, Show's screen still
                                                          * with nothing touched, QA fuzz. 2.1, the coordinator on QA
                                                          * N21-04: HOME's list of the banks, was EDIT<BANK>GLO; the
                                                          * SMK's HOME by its printed name, PATCH, lnp_bw) */
                         lnp_cur == LNP_NONE ? "SAVE: NEW BANK" :
                         LNP_HINT_ALLP;                  /* (2.1, Jim 2026-12-18: fixed, the way to every preset; the
                                                          * tips still turn above it) */
        if (tip && str_eq(hh, tip))
            hh = hn;                                     /* (1.0, QA: not the tip above it twice: the knobs then) */
        hh = lnp_bw(hh);
        if ((int32_t)text_w(&FONT_S, hh) <= 236 - (int32_t)x)
            cv_text((int32_t)x + ((236 - (int32_t)x) - text_w(&FONT_S, hh)) / 2, LNP_SY_FOOT + 2, &FONT_S, hh, C_DIM);
    }
    lnp_foot_msg(LNP_SY_DOTS - 2);                       /* a message (SHOW LOCK, NEXT ..) over the beat or the tip (UX:
                                                          * one place in both modes; PCH DRP LAT, the hint always seen) */
    if (ring) {                                          /* HOME held: the 3 s to the other mode, a bar */
        cv_rect(0, LNP_SY_KNOB - 3, 240, 3, C_DIM);   /* (Auditor M2: between the beat and the knobs, not on their bars) */
        cv_rect(0, LNP_SY_KNOB - 3, (int32_t)(ring * 240u / 1000u), 3, lnp_show ? C_AMB : RGB(255, 60, 60));
    }
}
/* (2.0) rows y .. y + n of the stage alone: its half drawn into a strip (the rest clipped), one small transfer */
UI_SMALL static void lnp_stage_strip(uint32_t h, int32_t at, const char *tip, char *tb, int32_t mo, uint32_t ring,
                                     int32_t y, int32_t n)
{
    cv_begin(240, (uint32_t)n, C_BLACK);
    cv_oy = -y;
    lnp_stage_half(h, at, tip, tb, mo, ring);
    cv_oy = 0;
    cv_blit(0, (uint32_t)y);
}
UI_SMALL static void lnp_stage_draw(void)
{
    const char *tip = lnp_tip();                         /* (1.0) */
    char tb[40];
    int32_t mo = 0;
    if (tip) {   /* (1.0, Jim 2026-12-09) on a band of its own; one wider moves left after 1.5 s, a pixel in 100 ms */
        str_cpy(tb, lnp_bw(tip), sizeof tb);
        mo = (int32_t)text_w(&FONT_S, tb) - 208;   /* (2.0, QA BF2-01: x 16 .. 224, the band's rounded end from 226) */
        if (mo > 0) {
            int32_t e = (int32_t)((fm1_ms - lnp_tip_t) / 100u) - 15;
            mo = e < 0 ? 0 : e < mo ? e : mo;
        } else {
            mo = 0;
        }
    }
    uint32_t ring = lnp_home_held(), msg = ui.msg_t ? str_hash(2166136261u, ui.msg) : 0u, x;
    uint32_t sig = lnp_sig() ^ (uint32_t)song.playing * 0x9E3779B9u ^ (ring / 50u) * 40503u ^ msg ^ lnp_show * 7u ^
                   lnp_show_list * 11u ^ lnp_ask * 0x51ED27u ^
                   (uint32_t)lnp_scene * 0x9E37u ^ (uint32_t)(trk[0].p[P_MUTE] | trk[1].p[P_MUTE] << 1 | trk[2].p[P_MUTE] << 2) ^ (uint32_t)song.octave * 97u ^ (lnp_cue != LNP_NONE ? (ui.frame / 8u) & 1u : 0u) ^
                   (uint32_t)(song.g[G_FILT] + 64) * 65599u ^ (uint32_t)fx_space * 0x3B9ACA07u ^
                   (uint32_t)song.g[G_DUST] * 0x27D4EB2Du ^ (uint32_t)lnp_pon * 0x165667B1u ^
                   (uint32_t)lnp_qscn * 0x2F0B3u ^ lnp_qsong * 0x61C8u ^ (lnp_end_s != LNP_S_NONE) * 0x7A3Bu ^
                   (uint32_t)lnp_drop * 0x1B873u ^ (uint32_t)(ci_on | lnp_w1 << 1) * 0x3C6EFu ^ (uint32_t)lnp_pfx * 0x6F4F2u ^
                   (uint32_t)(lnp_latch != 0) * 0x2D51u ^
                   (lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE ? (ui.frame / 8u) & 1u : 0u) * 0x5BD1u ^
                   LNP_BT_SIG * 0x45D9u ^ (uint32_t)lnp_dirty() * 0x1F3Du ^   /* (the header's mark) */
                   (uint32_t)lnp_tip_on * 0x3A7u ^ (uint32_t)lnp_tip_i * 0x9Du ^ (mo > 0) * 0x1F1Fu ^   /* (1.0: the tips) */
                   (uint32_t)lnp_place * 0x2F1D3u ^ (uint32_t)lnp_drums_muted() * 0x6A09Eu ^ lnp_nsounds() * 0x3C6Fu ^
                   (uint32_t)(lnp_trk_rings(0) | lnp_trk_rings(1) << 1 | lnp_trk_rings(2) << 2) * 0x1A2B3u ^
                   (uint32_t)song.g[G_BPM] * 0x9F3Bu ^   /* (2.0: the sounds, the drums, the tempo in the right column) */
                   (uint32_t)lnp_snd_listing() * 0x5A5A3u;   /* (2.0.1: the sounds' list or the chosen one big) */
    uint32_t bt = lnp_beat_now(&x);                      /* (1.2: the beat) */
    int32_t at = lnp_at(lnp_cur, lnp_spos);
    uint32_t sb = (uint32_t)batt_shown(), sh = fm1_ms / 4000u % 6u;   /* (the battery, the hint's turn, the tip moving:) */
    if (lnp_show && lnp_show_list && sb != lnp_stage_sb)
        sig ^= 0x7F4Au;                                  /* (Show's list: drawn whole, its header's battery with it) */
    if (!ui.force && sig == lnp_stage_sig) {             /* (1.2.1, Jim: the dots after PLAY's light, by a whole screen's
                                                         * transfer) only the beat moved: its strip alone, at once */
        /* (2.0, DevOps on the Elite: a whole screen every 0.6 s for the battery's bars, 2 x 57,600 B, held the main loop
         * past two SysEx frames) only their strips: the header's 20 rows, the hint's, the tip's band */
        if (sb != lnp_stage_sb && !(lnp_show && lnp_show_list))
            lnp_stage_strip(0, at, tip, tb, mo, ring, 0, 20);
        if (sh != lnp_stage_sh && !lnp_ask && !ui.msg_t && !(lnp_show && lnp_show_list))
            lnp_stage_strip(1, at, tip, tb, mo, ring, LNP_SY_FOOT, 20);
        if (mo != lnp_stage_mo && tip && !lnp_ask && !ui.msg_t && !(lnp_show && lnp_show_list))
            lnp_stage_strip(1, at, tip, tb, mo, ring, LNP_SY_DOTS - 2, 18);
        lnp_stage_sb = (uint8_t)sb, lnp_stage_sh = (uint8_t)sh, lnp_stage_mo = (int16_t)mo;
        if (bt != lnp_stage_bt && !tip && !lnp_ask && !ui.msg_t && !(lnp_show && lnp_show_list)) {   /* (Auditor M1: not over the
                                                          * Show list's rows) */
            cv_begin(240, 16, C_BLACK);
            lnp_stage_dots(0);
            cv_blit(0, LNP_SY_DOTS);
        }
        lnp_stage_bt = (uint8_t)bt;
        return;
    }
    lnp_stage_sig = sig;
    lnp_stage_bt = (uint8_t)bt;
    lnp_stage_sb = (uint8_t)sb, lnp_stage_sh = (uint8_t)sh, lnp_stage_mo = (int16_t)mo;
    if (lnp_show && lnp_show_list) {
        lnp_show_list_draw();
        return;
    }
    cv_begin(240, 120, C_BLACK);                         /* (2.0) one layout of 240 rows, drawn in two halves */
    lnp_stage_half(0, at, tip, tb, mo, ring);
    cv_blit(0, 0);
    cv_begin(240, 120, C_BLACK);
    cv_oy = -120;
    lnp_stage_half(1, at, tip, tb, mo, ring);
    cv_oy = 0;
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
 *   ALGORITHM, PRESETS   the track, the song's sounds on it (not saved; Show left: the song as saved)
 *   FX / SEL held  PUNCH (KNOB 4's effect) / DROP, as their pedals; ARP tapped: LATCH on / off (let go leaving Show)
 *   HOME           tapped: the setlist (to look at), again: the stage; held 3 s: back to rehearsal (REH)
 *   the rest       "SHOW LOCK" (ENV / LFO and SEQ: the scenes, phase 3)
 * HOME held 3 s in rehearsal enters it. The mode is kept in the setlist object: a unit switched off in Show starts
 * in Show, on the set's first song. */
#define LNP_HOLD_MS 3000u
static uint32_t lnp_home_t0;                             /* HOME down since (fm1_ms | 1), 0: up */
static uint8_t lnp_home_fired, lnp_last_dir, lnp_home_hint;   /* hint: "LET GO" shown for this MIDI hold (Jim 0.7) */

/* the song before (d -1) / after (+1) in the set: playing, it waits (lnp_step); the same side again: the song waiting,
 * at once (1.1.2, Jim on the Elite: the SMK-37's pads 15 / 16 as EDIT / GLO, one side whichever is pressed) */
UI_SMALL static void lnp_song_dir(int32_t d)
{
    uint8_t dir = d > 0 ? 2u : 1u;
    if (lnp_cue != LNP_NONE && lnp_last_dir == dir)
        lnp_load_now(lnp_cue);
    else
        lnp_step(d);
    lnp_last_dir = dir;
}
UI_SMALL static void lnp_mode_save(void)                 /* the mode with the set (a transition: Show writes nothing) */
{
    lnp_set.rsv[0] = (uint8_t)((lnp_set.rsv[0] & ~LNP_R0_SHOW) | lnp_show);   /* (1.0: the other bits kept) */
    if ((lnp_show && song.playing) ||                    /* (1.4.4, QA QF-10: Show entered playing writes nothing, not */
        (lnp_setobj_xip && !((lnp_setobj_xip->set.rsv[0] ^ lnp_set.rsv[0]) & LNP_R0_SHOW))) {   /* at its STOP either; */
        lnp_mode_pend = 0;                               /* the mode the flash has already: nothing to write) */
        return;
    }
    if (song.playing)
        lnp_mode_pend = 1;                               /* (robustness 2: no flash erase under the music) */
    else
        lnp_set_save();
}
static uint8_t lnp_sbtn;                                 /* Show: FX (1) / SEL (2) holding PUNCH / DROP */
UI_SMALL static void lnp_show_btn_off(void)              /* FX / SEL let go (or Show left): their hold ends */
{
    uint32_t up = ~fm1_in.buttons | (uint32_t)!lnp_show * 0xFFFFFFFFu;
    if ((lnp_sbtn & 1u) && ((up >> panel.btn[B_FX]) & 1u))
        lnp_sbtn &= (uint8_t)~1u, lnp_punch_hold(0);
    if ((lnp_sbtn & 2u) && ((up >> panel.btn[B_SCL]) & 1u))
        lnp_sbtn &= (uint8_t)~2u, lnp_drop_hold(0);
}
UI_SMALL static void lnp_show_enter(void)
{
    ui.menu = 0;
    if (on_drum_page())
        go_home();                                       /* (1.4.3, QA QF-06) not the drum page under STAGE: KNOB 1 FILTER */
    lnp_show = 1;
    lnp_dirty_c = 0;                                     /* (2.0.1, QA OBS-1: no red mark in Show, not 300 ms of it) */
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
    ui_message(str_eq(lnp_saved_msg(), "BANK SAVED") ? "SHOW" : "SHOW: PRESET NOT STORED");   /* (2.0, QA NV-16, the
                                                         * coordinator: a sound edited, not STOREd, said as SAVE held says it) */
}
#if LNP_FADERS
static void lnp_fsv_back(void);                         /* (lnp_pads.c) */
#endif
#if LNP_PADS
static void lnp_eg_back(void);                          /* (lnp_pads.c, 2.0.1: ENGINE's pads in Show) */
#endif
UI_SMALL static void lnp_show_exit(void)
{
    lnp_show = 0;
    lnp_show_btn_off();                                  /* (FX / SEL's hold, ARP's LATCH: Show's, let go) */
    lnp_latch_off();
    lnp_kb_pick = 0;
    lnp_ly_off = LNP_LY_REH;
    lnp_show_list = 0;
    lnp_stage = 1;                                       /* (back on the same screen: STAGE, in rehearsal) */
    vis_on = 0;
#if LNP_FADERS
    lnp_fsv_back();                                      /* (2.0, QA QF-05: the faders' moves on the tracks too) */
#endif
#if LNP_PADS
    lnp_eg_back();                                       /* (2.0.1: ENGINE's pads' too) */
#endif
    if (lnp_cur != LNP_NONE) {                           /* what Show did does not stay (Jim, UX Expert 2026-12-05): the
                                                         * song's tempo and swing as saved, the STAGE knobs clean, the
                                                         * part as designed (only the tracks changed reload) */
        const lnp_song_t *sv = lnp_song(lnp_cur);
        song.g[G_BPM] = (int16_t)clamp(sv->bpm, GP[G_BPM].min, GP[G_BPM].max);
        lnp_bpm_mom = -1;
        song.g[G_SWING] = (int16_t)clamp(sv->swing, GP[G_SWING].min, GP[G_SWING].max);
        song.g[G_FILT] = 0, song.g[G_DUST] = 0, fx_space = 0;
        lnp_gen++;
        lnp_scene_apply(lnp_scene, 0);
        lnp_load_crc = LNP_ED_STAGING() ? LNP_CRC_LATER : lnp_cap_crc();   /* (the song as saved, on the part Show
                                                         * left: not "unsaved", QA C11-2) */
    }
    lnp_mode_save();
    ui.force = 1;
    ui_message("REHEARSAL");
}
/* every pass of ui_input: HOME held 3 s switches the mode (both ways). 1: it just did */
static int lnp_unsaved(void);
static void lnp_home_mode(void);
UI_SMALL static int lnp_home_poll(void)
{
    uint32_t down = (fm1_in.buttons >> panel.btn[B_HOME]) & 1u, rm = lnp_home_rm;
    int32_t held = lnp_home_t0 ? (int32_t)(fm1_ms - lnp_home_t0) : 0;
    /* held over MIDI: the mode only at its let-go, after 3 s and before the 5 s a stuck one is let go at (R1, lnp_rmt.c);
     * timed from the messages as they came in (lnp_rbt, lnp_rhup: the audio side), so a main loop held up by a flash
     * write does not shorten it (HW 2026-12-07, the Elite) */
    if (down && ((fm1_remote_btn >> panel.btn[B_HOME]) & 1u)) {
        if (!lnp_home_rm && lnp_rbt[B_HOME])
            lnp_home_t0 = lnp_rbt[B_HOME];
        lnp_home_rm = 1;
    }
    if (!down) {
        if (rm && lnp_rhup && lnp_home_t0)
            held = (int32_t)(lnp_rhup - lnp_home_t0);
        lnp_home_t0 = 0;
        lnp_home_rm = 0;
        lnp_home_hint = 0;
        if (rm && !lnp_home_fired && held >= (int32_t)LNP_HOLD_MS && held < 5000) {
            lnp_home_fired = 1;
            lnp_home_mode();
            lnp_home_fired = 0;
            return 1;
        }
        lnp_home_fired = 0;
        return 0;
    }
    if (!lnp_home_t0)
        lnp_home_t0 = fm1_ms | 1u;
    if (lnp_home_rm && !lnp_home_hint && (int32_t)(fm1_ms - lnp_home_t0) >= (int32_t)LNP_HOLD_MS) {
        lnp_home_hint = 1;                               /* over MIDI the mode changes at the let-go: say so at 3 s (QA C16-1,
                                                         * Jim 2026-12-08) */
        ui_message(lnp_show ? "LET GO: REHEARSAL" : "LET GO: SHOW");
    }
    if (!lnp_home_fired && !lnp_home_rm && (int32_t)(fm1_ms - lnp_home_t0) >= (int32_t)LNP_HOLD_MS) {   /* (t0 may be
                                                         * fm1_ms + 1) */
        lnp_home_fired = 1;
        lnp_home_mode();
        return 1;
    }
    return 0;
}
UI_SMALL static void lnp_home_mode(void)                 /* HOME held 3 s: the other mode */
{
    if (!lnp_show && !lnp_stage && !ui.home && !ui.menu && cur_page()->graph == GR_BROWSE)
        lnp_bun_back();                                  /* (2.1, QA N21-06: PRESETS left, the preset tried given back
                                                         * first, as HOME tapped: not asked for as unsaved) */
    if (lnp_show)
        lnp_show_exit();
    else if (!lnp_ask && lnp_unsaved()) {
        lnp_ask = 1;                                     /* RF-11: save, discard or cancel first */
        lnp_stage = 1;
        ui.menu = 0;
        ui.msg_t = 0;
        ui.force = 1;
    } else if (!lnp_ask) {
        lnp_show_enter();
    }
}
UI_SMALL static uint32_t lnp_home_held(void)            /* 0..1000 of the 3 s (the ring), 0: not held */
{
    int32_t d = (int32_t)(fm1_ms - lnp_home_t0);
    return lnp_home_t0 && !lnp_home_fired && d > 0 ? (uint32_t)d * 1000u / LNP_HOLD_MS : 0u;
}

/* RF-11: the loaded song's sound changed since it was saved (its record recaptured in the staging buffer and
 * compared). No song loaded: nothing to lose */
/* the song loaded as a save would write it now: its CRC (0: as stored). Captured in the staging buffer: not while the
 * editor gathers an object there (the last one then, Auditor B2) */
UI_SMALL static uint32_t lnp_cap_crc(void)
{
    static uint32_t last;
    const lnp_song_t *o;
    lnp_song_t *s;
    if (LNP_ED_STAGING())
        return last;
    if (lnp_cur == LNP_NONE || !(o = lnp_song(lnp_cur)))
        return last = 0;
    s = (lnp_song_t *)lnp_stage_buf();                    /* (the editor's snapshot, if any, is gone) */
    memcpy(s, o, sizeof *s);
    lnp_capture(s, lnp_cur);
    lnp_ccm_back(s, o, lnp_cur);                         /* (2.0, QA Web M2: CC 7 / 10 over MIDI, as the tempo below) */
    if (lnp_cap_nobpm || (lnp_bpm_mom >= 0 && song.g[G_BPM] == lnp_bpm_mom))
        s->bpm = o->bpm;                                 /* (1.4.4, the coordinator: a tempo tapped is not asked for;
                                                          * 2.0, E28: ALGORITHM's or TAP's, while it stands, is not
                                                          * unsaved at all: no red mark, no NOT SAVED; SAVE writes it) */
    if (lnp_cap_nohdr) {                                 /* (2.0, E10: lnp_put_hdr's look) */
        s->root = o->root, s->scale = o->scale, s->sig = o->sig, s->bpm = o->bpm, s->swing = o->swing;
        memcpy(s->name, o->name, sizeof s->name);
    }
    {   /* (1.4.1) as it would be stored: what a song keeps (2.0: v5, lnp_song5.h), not the sounds' own values */
        lnp_c5song_t *a = (lnp_c5song_t *)(s + 1), *b = a + 1;
        lnp_w_c5(a, o);
        lnp_w_c5(b, s);
        return last = memcmp(a, b, sizeof *a) ? st_crc32(b, sizeof *b) | 1u : 0u;
    }
}
/* changed since it was stored or loaded: a song loaded as stored can still differ from what a save writes (QA D1:
 * one written by the web editor, a value clamped on the load); what the load gave counts as saved (loaded while the
 * editor was sending: taken at the first look after) */
UI_SMALL static int lnp_unsaved(void)
{
    uint32_t c = lnp_cap_crc();
    if (lnp_pats_unsaved())                              /* (2.0, the coordinator: another sound chosen is not an edit) */
        return 1;                                        /* (0.9: a long PAT, the bank's, edited) */                                        /* (0.7: the parts hidden, a track on another of its sounds) */
    if (lnp_load_crc == LNP_CRC_LATER && !LNP_ED_STAGING())
        lnp_load_crc = c;
    return c && c != lnp_load_crc;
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
    if (pressed & (1u << panel.btn[B_GLO] | 1u << panel.btn[B_SAVE])) {   /* (1.4.3, QA A6: SAVE saves too) */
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
        lnp_hdr_t0 = 0;                                  /* (SONG / NAME not kept either) */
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

/* ui_input in Show: the buttons pressed (matrix bits), HOME's tap; the STAGE's knobs, ALGORITHM the track, PRESETS its
 * sound from the song's (the others read and dropped) */
UI_SMALL static void lnp_show_input(uint32_t pressed, uint32_t home)
{
    uint32_t id, k, locked = 0;
    lnp_show_btn_off();
    for (k = 0; k < NE; k++) {
        int32_t st = panel_enc(k);
        if (st && k >= EN_K1 && k <= EN_K4 && !lnp_show_list)
            lnp_stage_knob(k - EN_K1, st);
        else if (st && k == EN_ALGO) {                   /* (2.0, Jim) the tempo; not saved: Show writes nothing */
            lnp_tempo_step(accel(EN_ALGO, st, 200));
            lnp_gen++;
        } else if (st && (k == EN_SELECT || k == EN_PRESET) && !lnp_show_list) {
            lnp_sound_knob(st);                          /* (2.0, Jim) the song's sounds; nothing saved (D3: every detent;
                                                          * 2.0.1: the list shown while searching) */
            ui.force = 1;
        } else if (st)
            locked = 1;
    }
    if (home == BT_TAP && !lnp_home_fired) {
        lnp_show_list ^= 1u;
        ui.force = 1;
    }
    for (id = 0; id < FM1_NBTN; id++) {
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
#if BOARD_SMK37
            lnp_song_dir(b == B_GLO ? -1 : 1);           /* (1.1.2, Jim: GLOBE is left of BT: GLOBE the one before) */
#else
            lnp_song_dir(b == B_GLO ? 1 : -1);
#endif
            lnp_show_list = 0;
            break;
        }
        case B_REC:
            lnp_tap(lnp_press_ms());                     /* (1.0.1: TAP, the background clock) */
            break;
        case B_ENV:                                      /* the previous / next scene, at once */
        case B_LFO:
            lnp_scene_step(b == B_LFO ? 1 : -1);
            break;
        case B_SEQ:                                      /* (2.0, Jim) the drums muted / on, till the next song (1.x's
                                                         * STAGE layer gone: SELECT walks the sounds; coordinator) */
            lnp_drums_mute_toggle();
            break;
        case B_FX:                                       /* (UX Expert, Jim 2026-12-05) FX held: PUNCH, as the pedal */
            lnp_sbtn |= 1u;
            lnp_punch_hold(1);
            break;
        case B_SCL:                                      /* SEL held: DROP */
            lnp_sbtn |= 2u;
            lnp_drop_hold(1);
            break;
        case B_ARP:                                      /* ARP tapped: LATCH on the selected track, again: off */
            lnp_latch_tgl();
            break;
        case B_HOME:
            break;
#if BOARD_SMK37
        case NB:                                         /* (2.0, QA QF-25) the SMK's own (KNOB BANK, FADER BANK, < >): */
            break;                                       /* they act in Show (lnp_smk.c), not locked */
#endif
        default:
            locked = 1;
            break;
        }
    }
    lk_r = lk_w;                                         /* (the layers' keys: none in Show) */
    lnp_kb_pick = 0;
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
        if (lnp_tsnd[i] < LNP_SNDS)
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
    lnp_ret = 0;                                         /* (2.1: a page of the tree: HOME by the tree from here) */
    lnp_spk = 0;
    lnp_newnm = 0;
    lnp_fk = 0xFFu;                                      /* (the knob's view: the page's 2 x 2 again) */
    vis_on = 0;
    ui.page = (uint8_t)i;
    ui.fam_last[PAGES[i].fam] = (uint8_t)i;
    ui.home = 0;
    if (lnp_level(&PAGES[i]) == 1u)
        lnp_lists_pg = (uint8_t)i;                       /* (2.1: SAVE on STAGE opens it again) */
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
/* (1.2.1, Jim 2026-12-12, UX Expert's A) SETLIST's one ADD SONG row: SAVE there opens the songs to pick from (lnp_spk,
 * drawn over the setlist: lnp_graph_pick), by name, those in the set marked (a song can be there twice), NEW SONG first;
 * KNOB 1 walks them (lnp_addk: the one picked, 0xFF NEW SONG), SAVE adds, HOME back. No KNOB 2 pick, no CHANGE */
UI_SMALL static int lnp_in_set(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < lnp_set.n && lnp_set.slot[i] != k; i++)
        ;
    return i < lnp_set.n;
}
UI_SMALL static void lnp_pick_open(uint32_t k)
{
    lnp_pos = lnp_set.n;                                 /* (on the ADD row: SAVE comes here) */
    lnp_spk = 1;
    lnp_addk = (uint8_t)k;
    ui.force = 1;
}
/* (2.1, Jim 2026-12-18: the presets first) the lists' level (PRESETS, BANKS, BANK LIST) from STAGE or from below: on the
 * page last shown there (RAM; at first PRESETS), BANKS and BANK LIST on the bank loaded. PRESETS from STAGE: on the sound
 * the keys play, every type and engine (as EDIT held did, 1.0) */
UI_SMALL static void lnp_open_lists(void)
{
    uint32_t g = lnp_lists_pg < NPAGES && lnp_level(&PAGES[lnp_lists_pg]) == 1u ? PAGES[lnp_lists_pg].graph : GR_BROWSE;
    int32_t i = lnp_at(lnp_cur, lnp_spos);
    if (i >= 0)
        lnp_pos = (uint8_t)i;                            /* (the cursor on the bank loaded, its place if twice) */
    if (lnp_cur != LNP_NONE)
        lnp_slot = lnp_cur;
    if (g == GR_BROWSE && lnp_stage) {
        lnp_ldest = 0xFFFFu;
        lnp_lconf = 0;
        lnp_lib_pos = 0, lnp_lib_eng = 0, lnp_btype = 0;
    }
    lnp_open_graph(g);
}
/* (2.1, QA N21-10, the rule of N21-01 on the lists) BANKS' and BANK LIST's SAVE (LOAD) on another bank, edits not saved:
 * "NOT SAVED: AGAIN TO GO" is asked for that row. Its answer is SAVE again on the same row within its 2 s; another row,
 * another page, a knob turned, a button but SAVE or a key is a no (the text gone): the next SAVE asks again. A NOT SAVED
 * asked elsewhere (a pedal, a PC, the levels' wheel) is no answer here. lnp_ls_at: the list's graph and its row asked for
 * (lnp_slot on BANKS, lnp_pos on BANK LIST); lnp_ls_nsv: lnp_nsv as it asked (0: nothing asked) */
static uint32_t lnp_ls_nsv;
static uint16_t lnp_ls_at;
UI_SMALL static void lnp_ls_no(void)
{
    if (!lnp_ls_nsv)
        return;
    if (lnp_nsv == lnp_ls_nsv)
        lnp_nsv = 0;
    lnp_ls_nsv = 0;
    if (ui.msg_t && str_eq(ui.msg, "NOT SAVED: AGAIN TO GO"))
        ui.msg_t = 0, ui.force = 1;
}
UI_SMALL static int lnp_ls_hold(uint32_t g, uint32_t row)   /* 1: asked now (or still to answer), nothing done */
{
    uint16_t at = (uint16_t)(g << 8 | (row & 0xFFu));
    if (lnp_ls_nsv && (lnp_nsv != lnp_ls_nsv || lnp_ls_at != at || (lnp_touched & 0x7Fu)))
        lnp_ls_no();                                     /* (another row, a knob turned in this pass: asked again) */
    if (!lnp_ls_nsv)
        lnp_nsv = 0;                                     /* (a NOT SAVED asked elsewhere: not this row's answer) */
    if (lnp_nsv_hold()) {
        lnp_ls_nsv = lnp_nsv, lnp_ls_at = at;
        return 1;
    }
    lnp_ls_nsv = 0;
    return 0;
}
UI_SMALL static void lnp_level_down(uint32_t g)
{
    uint32_t k, t;
    if (g == GR_LSET || g == GR_LLIB) {                  /* the song on the row: loaded (playing: cued), its scenes */
        if (g == GR_LSET && lnp_pos >= lnp_set.n && !lnp_spk) {   /* (1.2.1) ADD SONG: the songs to pick from, on the
                                                         * first not in the set yet (none: NEW SONG) */
            for (k = 0; k < LNP_SONGS && (!lnp_used(k) || lnp_in_set(k)); k++)
                ;
            lnp_pick_open(k < LNP_SONGS ? k : 0xFFu);
            return;
        }
        if (g == GR_LSET && lnp_spk && lnp_addk >= LNP_SONGS) {   /* NEW SONG: the song loaded, copied to the first free slot */
            for (k = 0; k < LNP_SONGS && lnp_used(k); k++)
                ;
            if (song.playing) {
                ui_message("STOP TO SAVE");
            } else if (k >= LNP_SONGS || lnp_set.n >= LNP_SETMAX) {
                ui_message(k >= LNP_SONGS ? "NO FREE SLOT" : "LIST FULL");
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
                lnp_spk = 0;
                lnp_open_graph(GR_LNAME);
                lnp_newnm = 1;
                ui_message("NEW BANK: NAME IT");
            } else {
                ui_message("SAVE FAILED");
            }
            return;
        }
        if (g == GR_LSET && lnp_spk) {                 /* the picker: SAVE adds the song at the end, the setlist on it */
            if (!lnp_used(lnp_addk)) {
                ui_message("NO BANK HERE");
            } else if (lnp_set.n >= LNP_SETMAX) {
                ui_message("LIST FULL");
            } else {
                lnp_set.slot[lnp_set.n++] = lnp_addk;
                lnp_set_touch();
                lnp_pos = (uint8_t)(lnp_set.n - 1u);
                lnp_spk = 0;
                ui.force = 1;
                ui_message("ADDED TO THE LIST");
            }
            return;
        }
        if (g == GR_LSET)
            k = lnp_pos < lnp_set.n ? lnp_set.slot[lnp_pos] : LNP_NONE;
        else
            k = lnp_used(lnp_slot) ? lnp_slot : LNP_NONE;
        if (k == LNP_NONE) {
            ui_message("NO BANK HERE");
            return;
        }
        if (k != lnp_cur && lnp_ls_hold(g, g == GR_LSET ? lnp_pos : lnp_slot))   /* (1.4.4, QF-04: rehearsal, NOT
                                                         * SAVED: SAVE again goes; 2.1, N21-10: on the same row) */
            return;
        if (g == GR_LSET)                                /* (the place picked: a song can be there twice) */
            lnp_want = lnp_pos;
        if (k != lnp_cur && song.playing) {
            lnp_go(k);
            return;
        }
        if (k != lnp_cur)
            lnp_load_now(k);
        else if (lnp_at_ok(lnp_want, k))
            lnp_spos = lnp_want, lnp_gen++;
        lnp_want = LNP_NONE;
        ui.force = 1;
        if (g == GR_LSET)                                /* (2.1, Jim 2026-12-18) BANK LIST: SAVE is LOAD, the list stays */
            return;
        if (lnp_place < LNP_SNDS)                        /* BANKS: SAVE opens the bank's pages, PLACES first, on the */
            lnp_snd_sel = lnp_place;                     /* chosen preset (the parts shown: SONG, as before) */
        lnp_open_graph(lnp_parts_on ? GR_LSONG : GR_LSND);
    } else if (g == GR_LNAME && lnp_newnm) {            /* (1.2.3, Jim 2026-12-12: making a song is not opening it) the new
                                                         * song named: saved, the setlist again, on it */
        lnp_newnm = 0;
        if (song.playing && lnp_hdr_t0)
            ui_message("NAME: SAVED AT STOP");
        else
            ui_message(lnp_hdr_t0 && lnp_put_hdr(lnp_cur) ? "SAVE FAILED" : "BANK SAVED");
        lnp_open_graph(GR_LSET);
    } else if ((g == GR_LSONG || g == GR_LNAME) && lnp_parts_on) {
        lnp_scn_sel = lnp_scene;
        lnp_open_graph(GR_LSCN);
    } else if (g == GR_LSONG || g == GR_LNAME) {        /* (0.7: the parts hidden, SOUNDS, on the selected track's) */
        if (lnp_place < LNP_SNDS)                        /* (2.0: on the chosen sound) */
            lnp_snd_sel = lnp_place;
        lnp_open_graph(GR_LSND);
    } else if (g >= GR_LSCN && g <= GR_LSCNN && lnp_cur != LNP_NONE && lnp_scn_sel >= lnp_scn_count() && lnp_parts_on) {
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
    } else if (g == GR_LSCN2) {                          /* PART DRUMS: GROOVES, on the part's groove (the first if OFF /
                                                         * KEYS; UX Expert, Jim 2026-12-05) */
        t = lnp_cur != LNP_NONE && lnp_scn_sel < lnp_scn_count() ? lnp_scn_groove(&lnp_scn[lnp_scn_sel]) : 0u;
        lnp_grv_sel = (uint8_t)(t ? t : 1u);
        lnp_open_graph(GR_LGRV);
    } else if (g >= GR_LSCN && g <= GR_LSCNN) {          /* SOUNDS, on what the selected track plays in that scene */
        if (lnp_cur != LNP_NONE && lnp_scn_sel < lnp_scn_count()) {
            t = is_drum(TSEL) ? lnp_drum_snd : lnp_scn[lnp_scn_sel].snd[song.sel % 3u];
            if (t < LNP_SNDS)
                lnp_snd_sel = (uint8_t)t;
        }
        lnp_open_graph(GR_LSND);
    } else if (g == GR_LSND) {                           /* (2.0) the sound on the cursor: chosen (lnp_play_place), its EDIT
                                                         * pages; no "SELECT T1, T2 OR T3", no copy into 1-7 */
        uint32_t n = lnp_snd_sel;
        if (lnp_cur == LNP_NONE || n >= LNP_SNDS)
            return;
        if (lnp_snd_kind(lnp_song(lnp_cur), n) == LNP_SND_EMPTY) {
            ui_message("EMPTY PLACE");
            return;
        }
        lnp_pv_osel = 0;                                 /* (0.9: browsed with KNOB 1: the keys' sound is the one chosen) */
        if (lnp_pv.on && lnp_pv.snd == n && lnp_pv.trk < NPART)
            lnp_pv_keep();                               /* (the sound heard: stays on its player, chosen there) */
        else
            lnp_pv_end(1);                               /* (another heard: given back first) */
        lnp_play_place(n);
        open_family(FAM_EDIT);
    } else if (g == GR_LGRV) {                           /* GROOVES: the drum track's GRID (as SEQ) */
        lnp_seq_tap();
    } else if (g == GR_BROWSE) {                         /* (1.4.1) BROWSE: its row's actions (lnp_brw_act); no row:
                                                         * nothing (UX Expert) */
    } else {                                             /* (SLOOP's TOOLS: the song) */
        lnp_open_graph(GR_LSONG);
    }
}
/* SAVE tapped: into what is on the screen (a level down). STAGE: the lists (2.1: PRESETS, or the one last shown);
 * TRACKS (MIX, the bank's level): PLACES; a bank's page: a level down; a preset's page (no level below): how to save */
UI_SMALL static int lnp_save_tap(void)
{
    if (lnp_stage && lnp_cur == LNP_NONE) {            /* no song (an empty unit): the picker on NEW SONG (1.2.1; before,
                                                         * a new one at once, Jim O8) */
        lnp_open_graph(GR_LSET);
        lnp_pick_open(0xFFu);
    } else if (lnp_stage) {
        lnp_open_lists();                                /* (2.1, Jim 2026-12-18: "SAVE: ALL PRESETS") */
    } else if (ui.home || cur_page()->scope == SC_TRK) {
        lnp_level_down(GR_LSONG);                        /* (2.1: PLACES) */
    } else if (lnp_act_do()) {                          /* a page with actions: KNOB 4's (ENTER: a level down) */
    } else if (cur_page()->fam == FAM_SAVE) {
        lnp_level_down(cur_page()->graph);
    } else {
        ui_message("HOLD SAVE TO SAVE");
    }
    return 1;
}
/* HOME tapped: a level up the tree (Jim, 2026-12-04; 2.1, Jim 2026-12-18, the presets first):
 *   STAGE > the lists (PRESETS, BANKS, BANK LIST) > the bank's pages (PLACES, BANK, NAME, DRUMS, LAYER, MIX)
 *   [> PARTS, the parts shown]; GLO (the unit's settings) > STAGE. STAGE is the top. A preset's pages (EDIT, ENV, LFO, FX,
 *   SEL, ARP) and the drums' (GROOVE, GRID, KIT, DRUM): back where their button opened them (lnp_ret, lnp_from_stg),
 *   else PLACES (the drums: the bank's DRUMS) */
UI_SMALL static void lnp_home_tap(void)
{
    uint32_t lv = ui.home || lnp_stage ? 0u : lnp_level(cur_page()), n, fs = lnp_from_stg, ue = lnp_uedit, fb = lnp_fx_back,
             rt = lnp_ret, sub = !lnp_stage && lnp_ret_sub() && cur_fam() != FAM_GLO;
    ui.force = 1;
    lnp_disarm();                                        /* (1.4.3, QA QW-E2: HOME is no to a question armed) */
    lnp_uedit = 0;
    lnp_newnm = 0;
    if (lnp_urn_on()) {                                  /* (1.0: USER's NAME: HOME, as it was) */
        lnp_urn = 0, lnp_act = 0;
        ui_message("NAME NOT SAVED");
        return;
    }
    if (lnp_spk && !lnp_stage) {                        /* (1.2.1: the picker, nothing added: the setlist's ADD row) */
        lnp_spk = 0;
        return;
    }
    if (lnp_pon_on()) {                                  /* (1.4.1) PUT ON: HOME, back */
        lnp_pon_src = 0;
        ui_message("NOT PUT IN BANK");
        return;
    }
    if (lnp_usub_on()) {                                 /* (1.4) USER's SEND TO, NEW: HOME, back to the list */
        ui_message(lnp_usub == 1u ? "NOT SENT" : "NO NEW PRESET");
        lnp_usub = 0, lnp_lconf = 0, lnp_act = 0;
        return;
    }
    if (lnp_lconf) {                                     /* (LIBRARY's question: HOME, no) */
        lnp_lconf = 0;
        ui_message("NOT STORED");
        return;
    }
    if (!lnp_stage && !ui.home && !ui.menu && cur_page()->graph == GR_BROWSE)
        lnp_bun_back();                                  /* (1.4.3, QA QW-E4: HOME out of BROWSE changes nothing) */
    vis_on = 0;
    lnp_fx_back = 0;
    if (fb && !lnp_stage && !ui.home && !ui.menu && cur_fam() == FAM_FX && PAGES[fb - 1u].fam != FAM_FX &&
        page_shown(&PAGES[fb - 1u])) {                  /* (1.2.2, Jim) FX opened from a sound's page: back there; STAGE */
        lnp_uedit = (uint16_t)ue;                        /* or USER after it, as it was */
        ui.page = (uint8_t)(fb - 1u);
        page_entered();
        return;
    }
    lnp_from_stg = 0;
    lnp_ret = 0;
    if (lnp_stage) {
#if LNP_BT_N
        char t[24];                                      /* (1.0, Jim 2026-12-09: HOME tapped at the top, the battery) */
        str_cpy(t, "BATT ", sizeof t);
        lnp_bt_text(t + 5);
        str_cpy(t + str_len(t), " HOLD 3S:SHOW", sizeof t - str_len(t));
        ui_message(t);
#else
        ui_message("HOLD 3 S: SHOW");
#endif
    } else if (fs && sub) {
        if (on_drum_page())                             /* (not under STAGE: the drum screen reads the buttons) */
            lnp_open_graph(GR_LSND);
        lnp_stage = 1;                                  /* (a preset's or the drums' page opened from STAGE: back there at
                                                         * once; Jim O4; 2.1: the drums' too, the GRID too) */
    } else if (ue && sub && !on_drum_page() && cur_page()->graph != GR_LGRV) {
        lnp_brw_back(ue - 1u);                           /* (0.9.2, Jim) a user preset's pages, opened by its EDIT (KNOB 4):
                                                         * back to PRESETS on its row, KNOB 4 on SAVE (1.4.1) */
    } else if (rt && sub && (rt == LNP_RET_MIX || (rt - 1u < NPAGES && rt - 1u != ui.page && page_shown(&PAGES[rt - 1u])))) {
        if (rt == LNP_RET_MIX)                           /* (2.1, Jim 2026-12-18) where their button opened them: a list, */
            go_home();                                   /* a bank's page, MIX, GLO */
        else
            lnp_lib_back = 1, lnp_open_idx(rt - 1u);     /* (N21-03: BANKS on the row it was left on) */
    } else if (lv == 3u || lv == 5u || on_drum_page()) {   /* the part's level: its song; GROOVES and (2.0) its siblings
                                                         * GRID, KIT, DRUM: the parts (hidden: the song's DRUMS) */
        lnp_open_graph(lv == 3u ? GR_LSONG : lnp_parts_on ? GR_LSCN : GR_LSCN2);
    } else if (lv == 1u || cur_fam() == FAM_GLO) {      /* the lists' level, GLO: the top (2.1: PRESETS too, nothing */
        lnp_stage = 1;                                   /* changed: lnp_bun_back above) */
    } else if (lv == 2u || ui.home || cur_page()->scope == SC_TRK) {   /* the bank's level (MIX: TRACKS too) */
        lnp_open_lists();                                /* (2.1: the lists' page last shown) */
    } else if (lv == 4u) {                              /* (SLOOP's interface) SOUNDS: the parts (hidden, 0.7: the song) */
        lnp_scn_sel = lnp_scene;
        lnp_open_graph(lnp_parts_on ? GR_LSCN : GR_LSONG);
    } else if (lnp_cur == LNP_NONE) {                   /* a sound's page, no song loaded: the SETLIST */
        lnp_open_graph(GR_LSET);
    } else {                                            /* a sound's page: SOUNDS, on the selected track's sound */
        n = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[song.sel % 3u];
        if (n < LNP_SNDS)
            lnp_snd_sel = (uint8_t)n;
        lnp_open_graph(GR_LSND);
    }
}
/* (2.1, Jim 2026-12-18, the presets first) the levels' knob (printed SELECT on the FM-1, its role EN_PRESET; the
 * SMK-37's K2) walks no levels any more: HOME and SAVE do. In rehearsal, read first so nothing else sees it:
 *   STAGE        the bank before / after in BANK LIST at once, no list (lnp_step: playing, it waits for STOP; the
 *                next detent from the one waiting). Edits not saved: NOT SAVED asks (lnp_nsv_hold); the answer is a
 *                detent after the knob rested (LNP_BW_REST), so the turn that asked never answers it
 *   the lists    PRESETS, BANKS, BANK LIST: the pages (the wheels swapped there, lnp_lists_wheel below)
 *   elsewhere    nothing (2.0.1: a knob turned by mistake changes nothing under the page)
 * GLO, a layer held: nothing. Show: lnp_show_input (unchanged) */
/* (2.1, the coordinator 2026-12-18, final) THE LISTS' WHEELS, the one place they are decided. On the three lists
 * (PRESETS 1/3, BANKS 2/3, BANK LIST 3/3; not on STAGE, HOME or the menu):
 *   the presets' wheel (role EN_SELECT: the FM-1's printed PRESETS, the SMK-37's K3)  the ROWS, KNOB 1's steps
 *                (PRESETS: each row heard, as KNOB 1; PUT IN BANK's places, ADD's picker too)
 *   the banks' wheel (role EN_PRESET: the FM-1's printed SELECT, the SMK-37's K2), and the SMK's < >   the PAGES
 *                PRESETS / BANKS / BANK LIST (lnp_page_step: out of PRESETS the preset given back, no wrap)
 * LNP_LISTS_SWAP 0 puts them back as 2.1 had them first (the pages' wheel the pages, the levels' wheel the rows).
 * Everywhere else the roles are as they were: the pages' wheel walks a level's pages (lnp_page_step), the levels'
 * wheel nothing (STAGE: the bank) */
#ifndef LNP_LISTS_SWAP
#define LNP_LISTS_SWAP 1
#endif
UI_SMALL static int lnp_on_lists(void)                  /* 1: one of the three lists is shown (rehearsal) */
{
    const page_t *pg = cur_page();
    return !LNP_SEQ_UI && !lnp_stage && !lnp_show && !ui.home && !ui.menu && pg->fam == FAM_SAVE && lnp_level(pg) == 1u;
}
UI_SMALL static uint32_t lnp_lists_pages_role(void)     /* the role whose steps walk the pages here (the SMK's < >) */
{
    return LNP_LISTS_SWAP && lnp_on_lists() ? EN_PRESET : EN_SELECT;
}
UI_SMALL static int lnp_lists_wheel(uint32_t role, int32_t s)   /* role turned s on a list: 1 done here */
{
    if (!s || !lnp_on_lists())
        return 0;
    if ((role == EN_SELECT) == !LNP_LISTS_SWAP)
        return lnp_pon_on() ? 1 : lnp_page_step(s);     /* (the pages; 2.1, UX: not out of PUT IN BANK's places, which
                                                          * left for BANKS unsaid: there nothing, HOME is the way back) */
    fm1_irq_off();                                       /* (the rows: KNOB 1's steps this pass, as the remote's, */
    lnp_rmt_steps(EN_K1, s);                             /* lnp_rmt_steps) */
    fm1_irq_on();
    return 1;
}
#define LNP_BW_MS 150u                                   /* (a bank a detent, at most one each 150 ms: the load's time) */
#define LNP_BW_REST 400u
static uint32_t lnp_bw_t, lnp_bw_at;                     /* the last detent; the last bank asked for */
static uint8_t lnp_bw_ask;                               /* NOT SAVED asked by the knob: the answer after a rest */
static uint8_t lnp_bw_q;                                 /* (2.1, QA N21-01) NOT SAVED, the wheel's: still asked */
UI_SMALL static void lnp_bank_wheel(int32_t s)
{
    uint32_t now = fm1_ms, rest = now - lnp_bw_t >= LNP_BW_REST, q = lnp_nsv;
    lnp_bw_t = now;
    if (lnp_bw_ask && !rest)
        return;                                          /* (the turn that asked: not its answer) */
    if (!rest && now - lnp_bw_at < LNP_BW_MS)
        return;
    lnp_bw_at = now;
    lnp_bw_ask = 0;
    if (lnp_cur == LNP_NONE && !lnp_set.n) {
        ui_message("NO BANK: SAVE=NEW BANK");            /* (no bank, none in the list: how to make one, QA C14-1) */
        return;
    }
    lnp_bw_q = 0;
    lnp_step(s > 0 ? 1 : -1);
    if (lnp_nsv != q && lnp_nsv)
        lnp_bw_ask = 1, lnp_bw_q = 1;                    /* (lnp_nsv_hold asked now: "NOT SAVED: AGAIN TO GO") */
    lnp_show_list = 0;
    ui.force = 1;
}
/* (2.1, QA N21-01, the coordinator) the wheel's NOT SAVED is a question as ui.arm's: any other control is a no (a
 * button, a key, SAVE, another knob: lnp_touched), the question's text gone with it; only the levels' wheel answers.
 * Its 2 s as before (lnp_nsv_hold). lnp_poll, after the input */
UI_SMALL static void lnp_bw_poll(void)
{
    uint8_t t = lnp_touched;
    lnp_touched = 0;
    if (t & 0x7Fu)
        lnp_ls_no();                                     /* (2.1, QA N21-10: a knob turned, the lists' NOT SAVED: no) */
    if (!lnp_bw_q || !lnp_nsv || !(t & (uint8_t)~(1u << EN_PRESET))) {
        lnp_bw_q = (uint8_t)(lnp_bw_q && lnp_nsv);
        return;
    }
    lnp_bw_q = 0, lnp_bw_ask = 0, lnp_nsv = 0;
    if (ui.msg_t && str_eq(ui.msg, "NOT SAVED: AGAIN TO GO"))
        ui.msg_t = 0, ui.force = 1;
}
UI_SMALL static void lnp_lvl_wheel(void)
{
    int32_t s;
    if (LNP_SEQ_UI || ui.menu || ui.hold_kind || layer_now() != LY_PLAY)
        return;
    s = panel_enc(EN_PRESET);
    enc_hold |= 1u << EN_PRESET;                         /* (1.2.3, Jim on the Elite: K2 changed DRUM KIT's kit) its one
                                                          * reader this pass: a detent counted after this read never
                                                          * reaches a page's own (the kit, HOME's presets) */
    if (!s)
        return;
    if (lnp_stage) {
        lnp_bank_wheel(s);
    } else {
        lnp_lists_wheel(EN_PRESET, s);                   /* (the lists: the pages, LNP_LISTS_SWAP; elsewhere nothing) */
    }
}
static void lnp_drums_open(uint32_t page);              /* (lnp_play.c) */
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
        uint8_t r = (uint8_t)lnp_ret_here(), fs = lnp_stage;   /* (2.1: HOME goes back where SEQ was tapped) */
        lnp_drums_open(0);                               /* (2.0.1, QA PUB-H-01 / BF-F-01: on the song's groove, as SONG's */
        lnp_ret = r, lnp_from_stg = fs;                  /* PART DRUMS and SELECT GRID -> GROOVE) */
    }
}
/* a STAGE-layer key (seq.c lnp_kb_pick): 1..8 a scene, 9..16 a sound into the selected track; the parts hidden (0.7):
 * 1..16 the song's sounds */
UI_SMALL static void lnp_pick_key(uint32_t k)
{
    int32_t w = punch_key(k);
    if (w < 0 || w > 15)
        return;
    ui.force = 1;
    if (!lnp_parts_on) {
        if (!lnp_snd_pick((uint32_t)w))
            ui_message("NO SUCH PRESET");
    } else if (w < 8) {
        if ((uint32_t)w < lnp_scn_count())
            lnp_scene_go((uint32_t)w);
        else
            ui_message("NO SUCH PART");
    } else if (!lnp_snd_pick((uint32_t)w - 8u)) {
        ui_message("NO SUCH PRESET");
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
    if (l == LY_SONG && d && LNP_CH_EXIT())
        *used = 1;                                       /* (2.0: an SMK-37 controller's HOME + SAVE, leaving CONTROL) */
    if (l == LY_SONG && ui.arm == 0xDEu && !lnp_stage && !ui.home && cur_page()->graph == GR_LSETUP) {
        if (!d || (int32_t)(fm1_ms - dt - lnp_fac_ms) < 0) {   /* (1.4.3, QA A7: ERASE ALL armed, SAVE held 3 s, */
            lnp_fac_hold = 0;                            /* from a press after it was armed; let go: still armed) */
            ui.force = 1;
            return;
        }
        *used = 1;                                       /* (not the song's save at 1 s) */
        ui.arm_t = UI_ARM_T, lnp_fac_hold = dt | 1u, ui.force = 1;
        if (dt >= 3000u && !lnp_fac_t) {
            ui.arm = 0, lnp_fac_hold = 0;
            if (song.playing || transport_req || lnp_show) {   /* (1.4.4, Auditor N1: as KNOB 4's way; PLAY since */
                ui_message("STOP FIRST");                /* it was armed) */
                return;
            }
            ui_message("ERASING: KEEP POWER ON");
            lnp_fac_t = fm1_ms | 1u;
        }
        return;
    }
    if (l == LY_SONG && d && dt >= 1000u && !*used) {     /* SAVE held 1 s: the loaded song saved, its scenes too */
        *used = 1;
        if (lnp_cur == LNP_NONE)
            ui_message("NO BANK: BANKS > SAVE");
        else if (song.playing)
            ui_message("STOP TO SAVE");                  /* (robustness 2: a flash erase silences ~50 ms) */
        else if (lnp_put(lnp_cur, 1) == 0) {
            lnp_set_save();
            ui_message(lnp_saved_msg());                 /* (1.4.3: a sound's edit not with it, said) */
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
        if (lnp_cur != LNP_NONE && n < LNP_SNDS && lnp_snd_kind(lnp_song(lnp_cur), n) != LNP_SND_EMPTY) {
            lnp_snd_to(TSEL, lnp_song(lnp_cur), n, 0);
            ui_message("PRESET AS SAVED");
        } else {
            ui_message("NOT SAVED YET");
        }
    } else if (l == LY_ERASE && d && dt >= 1000u && !*used && !lnp_show && !ui.menu && !lnp_ask) {
        *used = 1;                                       /* EDIT held 1 s: BROWSE on the track (0.7, Jim 2026-12-08); 2.1:
                                                          * PRESETS, kept as a way (said nowhere: SAVE on STAGE is) */
        lnp_ldest = 0xFFFFu;
        lnp_lconf = 0;
        lnp_lib_pos = 0, lnp_lib_eng = 0, lnp_btype = 0; /* (1.0: on the track's own sound, every engine, 1.4.1 type) */
        lnp_open_graph(GR_BROWSE);
        ui.force = 1;
    }
}

/* ui_leds in Show: only the stage buttons lit (the rest dark), PLAY as it was */
UI_SMALL static void lnp_show_leds(uint8_t *nl, uint8_t *dl)
{
    static const uint8_t ON[] = {B_EDIT, B_GLO, B_REC, B_HOME, B_OCTDN, B_OCTUP, B_ENV, B_LFO, B_SEQ, B_FX, B_SCL, B_ARP,
                                 B_PLAY};
    uint32_t b, i;
    for (b = 0; b < NB; b++) {
        if (b == B_PLAY)
            continue;
        led_clr(nl, panel.btn[b]);
        led_clr(dl, panel.btn[b]);
    }
    for (i = 0; i < sizeof ON; i++)
        led_put(dl, panel.btn[ON[i]], 1);                /* (the glow: these work) */
    if (lnp_cue != LNP_NONE)
        led_put(nl, panel.btn[B_GLO], (ui.frame / 8u) & 1u);   /* a song waits: GLO blinks */
    led_put(nl, panel.btn[B_FX], lnp_pon);               /* (1.0.1, the lights' rule: full while it acts) PUNCH, */
    led_put(nl, panel.btn[B_SCL], lnp_drop);             /* DROP, LATCH; REC a flash at each TAP */
    led_put(nl, panel.btn[B_ARP], lnp_latch != 0u);
    led_put(nl, panel.btn[B_REC], fm1_ms - lnp_tap_t < 120u);
    led_put(nl, panel.btn[B_OCTDN], song.octave < 0);    /* (2.0, QA VBF-SCR-6: the octave, as in rehearsal: full while */
    led_put(nl, panel.btn[B_OCTUP], song.octave > 0);    /* the keys are shifted) */
}
/* (1.0.1) the lights: Show's; (1.2.3) PLAY's as the clock's side has it (lnp_seq.c lnp_pled_blk), its three levels
 * as the layers: full lit, mid (the SMK: fm1_led 3, lnp_smk.c; the FM-1: the glow), low (the backlight, bl) */
UI_SMALL static void lnp_on_leds(uint8_t *nl, uint8_t *dl, uint8_t *bl)
{
    uint32_t id = panel.btn[B_PLAY], st = lnp_pled;
    if (lnp_show)
        lnp_show_leds(nl, dl);
#if BOARD_SMK37
    lnp_pled_p = id < SMK_NLED ? &fm1_led[id] : 0;
#else
    lnp_pled_bit = (uint8_t)(1u << (led_pos[id] & 7u));
    lnp_pled_bp = led_pos[id] != 0xFFu ? &fm1_led_bg[led_pos[id] >> 3] : 0;
    lnp_pled_dp = led_pos[id] != 0xFFu ? &fm1_led_dim[led_pos[id] >> 3] : 0;
    lnp_pled_p = led_pos[id] != 0xFFu ? &fm1_led[led_pos[id] >> 3] : 0;
#endif
    if (st) {                                            /* (dark between the beats, LIGHTS too: Jim's "B") */
        led_clr(nl, id);
        led_clr(dl, id);
        led_clr(bl, id);
        if (st == 4u)
            led_put(nl, id, 1);
        else if (st == 3u)
            led_put(dl, id, 1);                          /* (the SMK: mid, lnp_smk.c) */
        else if (st == 2u)
            led_put(bl, id, 1);
    }
    lnp_ctlh_leds(nl, dl, bl);                           /* (2.0: an SMK-37 controller's, lnp_ctlh.c) */
}

/* the set as a list (HOME tapped in Show), the song playing and the one waiting marked */
UI_SMALL static void lnp_show_list_draw(void)
{
    int32_t at = lnp_at(lnp_cur, lnp_spos), first, row, half, cq = lnp_at(lnp_cue, lnp_qpos);
    char tag[16], nm[13];
    first = clamp(at - 2, 0, lnp_set.n > 10u ? (int32_t)lnp_set.n - 10 : 0);
    for (half = 0; half < 2; half++) {                    /* (two 120-row canvases; the last one ends with the footer) */
        cv_begin(240, 120, C_BLACK);
        if (!half)                                       /* (the pick, as on STAGE) */
            cv_text(cv_text(2 + lnp_pick_draw(0), 2, &FONT_S, "SHOW", RGB(255, 60, 60)) + 7, 2, &FONT_S, "BANK LIST", C_GRAY);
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
            cv_text(40, y, &FONT_S, nm, (int32_t)i == at ? C_WHITE : (int32_t)i == cq ? C_AMB : C_HI);
            if ((int32_t)i == at)                        /* (by place: a song can be there twice) */
                cv_text(214, y, &FONT_S, "<", C_WHITE);
            if ((int32_t)i == cq)
                cv_text(200, y, &FONT_S, "NXT", C_AMB);
        }
        if (!lnp_set.n && !half)                         /* (2.1, QA F21-02 / M21-13: said, as the wheels say it) */
            cv_text(120 - (int32_t)text_w(&FONT_S, "THE LIST IS EMPTY") / 2, 22 + 17, &FONT_S, "THE LIST IS EMPTY", C_DIM);
        if (half) {                                     /* the footer, as every page's (Jim F2): the setlist, k/n */
            str_cpy(tag, "BANK LIST ", sizeof tag);
            fmt_int(tag + str_len(tag), at >= 0 ? at + 1 : 0);
            str_cpy(tag + str_len(tag), "/", 2);
            fmt_int(tag + str_len(tag), (int32_t)lnp_set.n);
            cv_rect(0, Y_FOOT - 120 - 2, 240, 1, C_LINE);
            cv_text(4, Y_FOOT - 120 + 10, &FONT_S, "SHOW", RGB(255, 60, 60));
#if LNP_BT_N
            lnp_bt_text(nm);                             /* (1.0, Jim 2026-12-09: HOME tapped in Show, the battery) */
            cv_text(58, Y_FOOT - 120 + 10, &FONT_S, nm, C_AMB);
#endif
            cv_text(236 - (int32_t)text_w(&FONT_S, tag), Y_FOOT - 120 + 10, &FONT_S, tag, C_GRAY);
            lnp_foot_msg(Y_FOOT - 120 - 23);             /* (2.1, QA M21-14: above the footer's line, as STAGE's above its
                                                          * hint; over the last row while it is said, not the footer) */
        }
        cv_blit(0, half * 120);
    }
}

/* (1.0, Jim 2026-12-09) the SMK-37's GUIDE: 8 screens at the first power-on (a unit as new, or after a RESET), before
 * MY ATUN, and again from GLO > INFO (KNOB 4 GUIDE). SAVE the next one, HOME out (again at the next power-on), the last
 * one or HOME + SAVE: never again (the set's rsv[0], LNP_R0_GDONE). Big words over a sketch of the panel, the control
 * lit; the buttons by their printed names (lnp_bw: BUTTON MAP's) */
UI_SMALL static void lnp_gd_lines(const char *s, int32_t y, const felucca_font_t *f, int32_t dy, uint16_t c)
{
    char b[32];
    uint32_t n;
    while (*s) {
        for (n = 0; s[n] && s[n] != '\n' && n + 1u < sizeof b; n++)
            b[n] = s[n];
        b[n] = 0;
        s += n + (s[n] == '\n');
        {
            const char *t = lnp_bw(b);
            cv_text(120 - (int32_t)text_w(f, t) / 2, y, f, t, c);
        }
        y += dy;
    }
}
#if BOARD_SMK37
UI_SMALL static void lnp_gd_btn(uint32_t id, uint16_t c)  /* a printed button by its place (LNP_PR's order) */
{
    if (id < 6u)                                         /* KNOB BANK, FADER BANK, < >, OCTAVE- + : under the screen */
        cv_rect(10 + (int32_t)(id & 1u) * 14, 32 + (int32_t)(id >> 1) * 8, 12, 6, c);
    else if (id < FM1_NBTN)                              /* ARP .. BT, PATCH .. SEQ REC: two rows of six */
        cv_rect(160 + (int32_t)((id - 6u) % 6u) * 12, 38 + (int32_t)((id - 6u) / 6u) * 9, 10, 7, c);
}
UI_SMALL static void lnp_gd_draw(void)
{
    static uint8_t last;
    uint32_t i, g = (uint32_t)lnp_gd - 1u, hl = LNP_GD_HL[g % LNP_GD_N];   /* (what is lit: lnp_tips.h) */
    uint16_t on = C_WHITE, off = C_DIM;
    char f[32];
    if (last != lnp_gd) {
        lcd_fill(0, 0, 240, 240, C_BLACK);
        last = lnp_gd;
    }
    cv_begin(240, 120, C_BLACK);
    lnp_gd_lines(LNP_GD_BIG[g], 4, &FONT_L, 34, C_HI);
    lnp_gd_lines(LNP_GD_SMALL[g], 76, &FONT_S, 18, C_GRAY);
    cv_blit(0, 0);
    cv_begin(240, 120, C_BLACK);                         /* the panel, as the SMK-37 has it */
    cv_rect(4, 4, 232, 1, off), cv_rect(4, 76, 232, 1, off), cv_rect(4, 4, 1, 73, off), cv_rect(235, 4, 1, 73, off);
    cv_rect(10, 10, 26, 18, hl == 0u ? on : off);        /* the screen */
    for (i = 0; i < 6u; i++)
        lnp_gd_btn(i, off);
    cv_rect(10, 58, 6, 16, off), cv_rect(20, 58, 6, 16, off);   /* the wheels */
    for (i = 0; i < 8u; i++) {
        cv_rect(44 + (int32_t)i * 14, 10, 10, 10, (hl == 2u && i < 3u) || (hl == 3u && i >= 4u) ? on : off);   /* K1-K8 */
        cv_rect(44 + (int32_t)i * 14, 26, 12, 10, hl == 8u ? on : off);   /* the pads */
        cv_rect(44 + (int32_t)i * 14, 40, 12, 10, hl == 8u ? on : off);
    }
    for (i = 0; i < 4u; i++)                             /* the faders */
        cv_rect(170 + (int32_t)i * 16, 8, 4, 26, hl == 5u ? on : off), cv_rect(166 + (int32_t)i * 16, 18, 12, 4, hl == 5u ? on : off);
    for (i = 6u; i < FM1_NBTN; i++)
        lnp_gd_btn(i, off);
    if (hl == 1u || hl == 6u)
        lnp_gd_btn(panel.btn[B_HOME], on);
    if (hl == 1u || hl == 7u || hl == 8u)               /* (2.1: 8, SAVE and the pads; EDIT held before) */
        lnp_gd_btn(panel.btn[B_SAVE], on);
    cv_rect(44, 56, 190, 18, C_GRAY);                    /* the keys */
    for (i = 0; i < 23u; i++)
        cv_rect(44 + (int32_t)i * 8 + 7, 56, 1, 18, C_BLACK);
    str_cpy(f, lnp_bname(B_SAVE), sizeof f);
    str_cpy(f + str_len(f), ": NEXT  ", 9);
    str_cpy(f + str_len(f), lnp_bname(B_HOME), 9);
    str_cpy(f + str_len(f), ": EXIT  ", 9);
    fmt_int(f + str_len(f), (int32_t)g + 1);
    str_cpy(f + str_len(f), "/", 2);
    fmt_int(f + str_len(f), (int32_t)LNP_GD_N);
    cv_text(120 - (int32_t)text_w(&FONT_S, f) / 2, 84, &FONT_S, f, C_AMB);
    str_cpy(f, lnp_bname(B_HOME), sizeof f);
    str_cpy(f + str_len(f), "+", 2);
    str_cpy(f + str_len(f), lnp_bname(B_SAVE), 9);
    str_cpy(f + str_len(f), ": NEVER AGAIN", 14);
    cv_text(120 - (int32_t)text_w(&FONT_S, f) / 2, 100, &FONT_S, f, C_DIM);
    cv_blit(0, 120);
}
#else
UI_SMALL static void lnp_gd_draw(void)                   /* (1.2.3, Jim) the FM-1's: one screen, the way to every sound */
{
    static uint8_t last;
    if (last != lnp_gd) {
        lcd_fill(0, 0, 240, 240, C_BLACK);
        last = lnp_gd;
    }
    cv_begin(240, 120, C_BLACK);
    lnp_gd_lines(LNP_GD_BIG[0], 30, &FONT_L, 34, C_HI);
    cv_blit(0, 0);
    cv_begin(240, 120, C_BLACK);
    lnp_gd_lines(LNP_GD_SMALL[0], 0, &FONT_S, 18, C_GRAY);
    cv_text(120 - (int32_t)text_w(&FONT_S, "SAVE: GOT IT   HOME: LATER") / 2, 84, &FONT_S, "SAVE: GOT IT   HOME: LATER", C_AMB);
    cv_blit(0, 120);
}
#endif
UI_SMALL static void lnp_gd_close(int never)
{
    lnp_gd = 0;
    if (never) {                                         /* (written when stopped: lnp_midi.c, as any set change) */
        lnp_set.rsv[0] |= LNP_R0_MK | LNP_R0_GDONE;
        lnp_set_touch();
    }
    lcd_fill(0, 0, 240, 240, C_BLACK);
    lnp_stage_last = 0;
    ui.force = 1;
}
UI_SMALL static void lnp_gd_input(uint32_t pressed, uint32_t home)
{
    uint32_t k;
    for (k = 0; k < NE; k++)                             /* (the knobs turned meanwhile: nothing) */
        panel_enc(k);
    if (pressed & 1u << panel.btn[B_PLAY]) {             /* (after 1.3, Jim 2026-12-13) PLAY, the panel's or the remote's
                                                          * (the SMK-37's SEQ PLAY): LATER, as HOME, and it plays */
        lnp_gd_close(0);
        if (!ft_owns_press())
            transport_req = song.playing ? 2 : 1;
        return;
    }
    if (pressed & 1u << panel.btn[B_SAVE]) {
        if ((fm1_in.buttons >> panel.btn[B_HOME]) & 1u) {   /* HOME + SAVE: never again */
            lnp_gd_eat = 1;
            lnp_gd_close(1);
        } else if (lnp_gd >= LNP_GD_N) {                 /* the last one: seen */
            lnp_gd_eat = 1;                              /* (1.2.3: SAVE's release is no tap on STAGE: not SETLIST) */
            lnp_gd_close(1);
        } else {
            lnp_gd++;
        }
    } else if (home == BT_TAP) {
        lnp_gd_close(0);                                 /* (again at the next power-on) */
    }
}
