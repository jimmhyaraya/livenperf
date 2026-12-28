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
        ui.msg_t = LNP_MSG_STAGE;                        /* long enough to be read on stage: QA, Jim 2026-12-06) */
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
    if (lnp_nsv_hold((uint32_t)i))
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
    if (lnp_nsv_hold(n))
        return;
    lnp_want = (uint8_t)n;
    lnp_go(lnp_set.slot[n]);
}

/* the header's right end (UX Expert, Jim 2026-12-05): [a state] [unsaved] [USB] [battery], as in draw_head */
#define LNP_HEAD_R 205u                                  /* (the text's room ends here on STAGE: the mark, the battery) */
static int lnp_unsaved(void);
static uint8_t lnp_dirty_c;                              /* 0, 1 (the bank, a kit), 2 (a preset edited) */
static int lnp_any_snd_edited(void);
static const char *lnp_pend_name(void);
UI_SMALL static int lnp_on_groove(void)                  /* the drums' GROOVE page on the screen */
{
    return !lnp_stage && !lnp_show && !ui.menu && !ui.home && !on_drum_page() && cur_page()->graph == GR_LGRV;
}
/* (2.4, Auditor) stopped, what saves by itself (SONG, NAME, BPM, PUNCH, the set) held back over 10 s by a sound that never
 * ends (a drone, LATCH: audio.c audio_out_quiet waits for the last voice): the header's mark says it is not saved yet */
UI_SMALL static int lnp_as_late(void)
{
    return !song.playing && ((lnp_hdr_t0 && (int32_t)(fm1_ms - lnp_hdr_t0) > 10000) ||
                             (lnp_set_dirty && fm1_ms - lnp_set_t0 > 10000u));
}
UI_SMALL static int lnp_dirty(void)                      /* lnp_unsaved, measured every 300 ms (a song's record) */
{
    static uint32_t t;
    if (fm1_ms - t >= 300u) {
        t = fm1_ms;
        lnp_dirty_c = (uint8_t)(!lnp_show && (lnp_unsaved_said() || lnp_as_late() || lnp_kit_dirty()));
        if (lnp_dirty_c && lnp_any_snd_edited())
            lnp_dirty_c = 2;                             /* (2.6, UX: a preset too, lnp_red_what) */
                                                         /* (2.4, UX: a preset edited, not stored, too: SHOW and a bank
                                                          * change lose it; 2.5: a kit's edit) */
    }
    return lnp_dirty_c;
}
/* (2.6, UX's rule of the red mark) STAGE's last line in rehearsal while there is one: what to do about it, in red, over
 * the help and the tips (a bank cued and the presets' list first); 0: none */
UI_SMALL static const char *lnp_red_what(void)
{
    uint32_t d = (uint32_t)lnp_dirty();
    return !d || lnp_show || lnp_cur == LNP_NONE ? 0 : d == 2u ? ((uint32_t)lnp_any_snd_edited() == song.sel + 1u ? "PRESET: SAVE, HOLD SAVE" :
                                                             lnp_pend_name()) : "NOT SAVED: HOLD SAVE";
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
    if ((LNP_SMK_PLAY || (LNP_PADS && lnp_kin())) && !stage)   /* (2.5, UX K5: a kit takes them in STAGE too) */
                                                  /* (the SMK-37: its pads play / load sounds, KNOB BANK +
                                                         * FADER BANK; 2.2: on STAGE its own line, lnp_stage_padsln) */
    {
        const char *w = lnp_kin() ? "KIT" : LNP_SMK_PLAY == 2u ? "PRST" : LNP_SMK_PLAY == 3u ? "BANK" : LNP_SMK_PLAY == 4u ? "ENG" : "PADS";
        int32_t n = text_w(&FONT_S, w) + 2;
        mx -= n > 38 ? n : 38, cv_text(mx, stage ? 2 : 1, &FONT_S, w, C_AMB);   /* (2.5: BANCO is wider) */
    }                                                    /* (2.0, QA QF-21: PADS in PLAY only; 2.0.1,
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
/* (LIVEnPERF 2.2, ux/lectura-1m 11, Jim 2026-12-18) the four STAGE knobs right under the preset: a column every 60 px
 * from x 4, the whole name in the knob's colour, under it its bar (52 x 6; FILTER from the middle) or, PUNCH, its
 * effect's name (red while it plays); y: the names' capitals */
UI_SMALL static void lnp_stage_knobs(int32_t y)
{
    static const char *const KN[4] = {"FILTER", "SPACE", "DUST", "PUNCH"};
    char pn[12];
    int32_t v[3], c;
    uint32_t i, j;
    str_cpy(pn, PUNCH_NAME[lnp_pfx % PUNCH_NFX], sizeof pn);
    if (str_len(pn) > 7u) {                              /* (7 letters fit its column: KILL L / M / H, AUTOPAN, FADEOUT) */
        if (pn[0] == 'K')
            pn[6] = 0;
        else
            for (i = j = 0; (pn[j] = pn[i]) != 0; i++)
                j += pn[i] != ' ' && pn[i] != '-';
    }
    v[0] = song.g[G_FILT] * 26 / 64, v[1] = fx_space * 52 / 127, v[2] = song.g[G_DUST] * 52 / 127;
    for (c = 0; c < 4; c++) {
        int32_t xc = c * 60 + 4, yb = y + 16;
        cv_text(xc, y - 2, &FONT_S, KN[c], TE_COL[c]);
        if (c == 3) {
            lng_nm = pn;                                 /* (2.5: LOW, HIGH: the effects' names) */
            cv_text(xc, y + 12, &FONT_S, pn, lnp_pon ? RGB(255, 60, 60) : C_HI);
            lng_nm = 0;
            continue;
        }
        cv_rect(xc, yb, 52, 6, RGB(48, 32, 8));
        if (c == 0) {
            cv_rect(xc + 26 + (v[0] < 0 ? v[0] : 0), yb, v[0] < 0 ? -v[0] : v[0], 6, TE_COL[0]);
            cv_rect(xc + 26, yb - 1, 1, 8, C_GRAY);      /* (its middle) */
        } else {
            cv_rect(xc, yb, v[c], 6, TE_COL[c]);
        }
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
/* (LIVEnPERF 2.2, ux/lectura-1m/regla-lectura-1m-es.txt 11-13, Jim 2026-12-18 22:09: STAGE read at 1 metre) the rows,
 * a text's y its capitals' top. Both modes: the header (0..17), the bank's name 30 px in its colour (19), the preset in
 * an amber band 54..101 (its name 40 px from 58), the engine and the next preset (107); the presets' list, the wheel's
 * second step, over 54..150 instead. Then, rehearsal / Show (13): */
typedef struct {
    uint8_t knob, line, dots, doth, drum, help;          /* the knobs' names; the bank line (20 rows); the beat's gap;
                                                          * the drums (19 rows; a notice over them); the help's letters */
} lnp_sy_t;
static const lnp_sy_t LNP_SYS[2] = {{124, 158, 178, 8, 186, 224}, {122, 153, 173, 3, 176, 229}};
#define LNP_SYM (&LNP_SYS[lnp_show != 0])
#define LNP_SY_BAND 54
#define LNP_SY_ENG 107
#define LNP_SY_FOOT 220                                  /* the footer's strip, rows 220..239 (the help, a tip, PCH ..) */
#define LNP_SY_DOTS ((int32_t)LNP_SYM->dots)             /* the beat's strip (doth rows) */
#define LNP_SY_DRUM ((int32_t)LNP_SYM->drum)
#define LNP_SY_HELP ((int32_t)LNP_SYM->help - 2)         /* the help's cell (FONT_S's top) */
#define LNP_VIS(a, b) ((b) > -cv_oy && (a) < -cv_oy + (int32_t)cv_h)   /* rows a .. b-1 in the canvas begun */
UI_SMALL static void lnp_beat_dots(int32_t y, int32_t h)  /* centred; the 1 wider, in amber when it is the beat now */
{
    uint32_t n, b = lnp_beat_now(&n), k, w = n > 4u ? 14u : 20u, g = n > 4u ? 6u : 8u, x;
    if (b == 0xFFu)
        return;
    x = 120u - (n * (w + g) - g + 6u) / 2u;
    for (k = 0; k < n; k++) {
        uint32_t ww = k ? w : w + 6u;
        cv_rect((int32_t)x, y, (int32_t)ww, h, lnp_beat_col(k, b));
        x += ww + g;
    }
}
UI_SMALL static void lnp_stage_dots(void)                /* (1.2, Jim on the Elite; 2.2: the bulb's line gone) the beat,
                                                          * thin, between the bank line and the drums */
{
    const lnp_sy_t *m = LNP_SYM;
    int32_t h = m->doth > 4u ? 4 : (int32_t)m->doth;
    lnp_beat_dots((int32_t)m->dots + ((int32_t)m->doth - h) / 2, h);
}
UI_SMALL static void lnp_stage_play_tri(int32_t x, int32_t y, uint16_t c)   /* "▶": a triangle 7 wide, 11 high */
{
    int32_t k;
    for (k = 0; k < 6; k++)
        cv_rect(x + k, y + k, 1, 11 - 2 * k, c);
}
/* (LIVEnPERF 2.7, Jim 2026-12-23, ux/show-volumen) SHOW's volumes by knob: PRESETS (K3) the chosen preset's, its layer the
 * same steps with it; ALGORITHM (K4) the drums' (muted: still muted). Not kept: the levels as Show found the bank
 * (lnp_vol_sv, lnp_song.c) are given back when Show ends, another bank loads as saved; in the bank each preset keeps
 * what was turned (its player's level, MIX's kept row: lnp_snd_on). The value turned (a fader's too) shows big over rows
 * 120..174 for LNP_VOL_MS, its saved one a white mark; then small, while it is not the saved one */
#define LNP_VOL_MS 1500u
#ifndef LNP_VOL_SMALL
#if defined(BOARD_SMK37) && BOARD_SMK37
#define LNP_VOL_SMALL 1
#else
#define LNP_VOL_SMALL 0                                  /* (the FM-1's room, 2.7: no "VOL 62" at rest; UX's order) */
#endif
#endif
static uint32_t lnp_mix_val(uint32_t n, int32_t *pan);   /* (lnp_play.c) */
static uint8_t lnp_vol_who;                              /* shown big: 1 the preset's, 2 the drums' */
static uint32_t lnp_vol_t;                               /* ... until (odd; 0: not shown) */
UI_SMALL static uint32_t lnp_vol_on(void)
{
    if (lnp_vol_t && (int32_t)(fm1_ms - lnp_vol_t) >= 0)
        lnp_vol_t = 0;
    return lnp_show && lnp_vol_t ? lnp_vol_who : 0u;
}
UI_SMALL static int32_t lnp_vol_get(uint32_t dr, int32_t *sv)   /* the level now, 0..127, and as saved; -1: no preset */
{
    uint32_t n = dr ? LNP_SNDS : lnp_place;
    int32_t pan;
    if (n > LNP_SNDS || lnp_cur == LNP_NONE || lnp_vol_k != lnp_cur + 1u)
        return -1;
    *sv = lnp_vol_sv[n];
    return (int32_t)lnp_mix_val(n, &pan);
}
/* (2.7, Jim 2026-12-25, UX definicion-de-controles 2: what Show's volumes were turned lasts until Show is left, another
 * bank or not) each bank's steps from its saved levels, while Show is on: given again when the bank comes back */
static int8_t lnp_vol_d[LNP_SONGS + 1u][LNP_SNDS + 1u];
static uint8_t lnp_vol_any;                              /* some bank has a step kept */
UI_SMALL static void lnp_vol_put(uint32_t n, int32_t v, uint32_t keep);
UI_SMALL static void lnp_vol_sync(void)                  /* every pass in Show: a bank just loaded, Show just entered */
{
    uint32_t n, c = lnp_cur;
    int32_t pan;
    if (c == LNP_NONE)
        return;
    if (lnp_vol_k == c + 1u) {                           /* (the knob's, a fader's: whoever moved it) */
        if (c <= LNP_SONGS)
            for (n = 0; n <= LNP_SNDS; n++)
                if ((lnp_vol_d[c][n] = (int8_t)clamp((int32_t)lnp_mix_val(n, &pan) - lnp_vol_sv[n], -127, 127)) != 0)
                    lnp_vol_any = 1;
        return;
    }
    for (n = 0; n <= LNP_SNDS; n++)
        lnp_vol_sv[n] = (int8_t)lnp_mix_val(n, &pan);
    lnp_vol_k = (uint8_t)(c + 1u);
    lnp_vol_t = 0;
    if (lnp_vol_any && c <= LNP_SONGS)
        for (n = 0; n <= LNP_SNDS; n++)
            if (lnp_vol_d[c][n])
                lnp_vol_put(n, clamp(lnp_vol_sv[n] + lnp_vol_d[c][n], 0, 127), 1);
}
/* place n's level where it is: its player, MIX's kept row; keep: on no player, a row is kept for it (as lnp_snd_on) */
UI_SMALL static void lnp_vol_put(uint32_t n, int32_t v, uint32_t keep)
{
    uint32_t t, on = 0;
    if (n >= LNP_SNDS) {
        song.g[G_DRLVL] = TDRUM->p[P_LEVEL] = (int16_t)v;
        lnp_drlink();
        return;
    }
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == n)
            trk[t].p[P_LEVEL] = (int16_t)v, on = 1;
    if (keep && !on && !(lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> n) & 1u))) {
        int32_t pan;
        (void)lnp_mix_val(n, &pan);
        if (lnp_mix_k != lnp_cur + 1u)
            lnp_mix_k = (uint8_t)(lnp_cur + 1u), lnp_mix_has = 0, lnp_mix_mom = 0;
        lnp_mix_pn[n] = (int8_t)clamp(pan, -64, 63);
        lnp_mix_has |= (uint16_t)(1u << n);
        lnp_mix_mom &= ~(3u << (2u * n));
    }
    if (lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> n) & 1u))
        lnp_mix_lv[n] = (int8_t)v;
}
UI_SMALL static void lnp_vol_back(void)                  /* Show ends: every level as it found them */
{
    uint32_t n;
    if (lnp_cur != LNP_NONE && lnp_vol_k == lnp_cur + 1u)
        for (n = 0; n <= LNP_SNDS; n++)
            lnp_vol_put(n, lnp_vol_sv[n], 0);
    lnp_vol_k = 0, lnp_vol_t = 0;
    if (lnp_vol_any)
        memset(lnp_vol_d, 0, sizeof lnp_vol_d);
    lnp_vol_any = 0;
}
UI_SMALL static void lnp_vol_view(uint32_t dr)
{
    lnp_vol_who = (uint8_t)(dr ? 2u : 1u);
    lnp_vol_t = (fm1_ms + LNP_VOL_MS) | 1u;
}
#if LNP_FADERS
static void lnp_fader_free(uint32_t dr);                /* (lnp_pads.c) */
#endif
UI_SMALL static int lnp_vol_knob(uint32_t dr, int32_t d) /* 0: no preset to turn */
{
    char b[24];
    int32_t sv, v = lnp_vol_get(dr, &sv), nv, lv = -1;
    uint32_t l = dr ? LNP_NONE : lnp_place_layer(lnp_place);
    if (v < 0)
        return 0;
    if (l != LNP_NONE) {                                 /* (UX: one of the two at an end, both stop: their balance kept) */
        lv = (int32_t)lnp_mix_val(l, &sv);
        d = clamp(d, -(v < lv ? v : lv), 127 - (v > lv ? v : lv));
    }
    nv = clamp(v + d, 0, 127);
    lnp_vol_put(dr ? LNP_SNDS : lnp_place, nv, 0);
    if (l != LNP_NONE)
        lnp_vol_put(l, clamp(lv + nv - v, 0, 127), 0);
#if LNP_FADERS
    lnp_fader_free(dr);
#endif
    lnp_vol_view(dr);
    if (lnp_show_list) {                                 /* (HOME's list: no STAGE under it, said) */
        str_cpy(b, dr ? "DRUMS VOL " : "PRESET VOL ", sizeof b);
        fmt_int(b + str_len(b), nv * 100 / 127);
        ui_message(b);
    }
    lnp_gen++;
    return 1;
}
UI_SMALL static void lnp_vol_big(uint32_t dr)            /* rows 120..174: the name, the value 0..100, its bar */
{
    char b[8];
    int32_t sv, v = lnp_vol_get(dr, &sv);
    uint16_t c = dr ? RGB(255, 60, 60) : C_AMB;
    if (v < 0)
        return;
    cv_rect(0, 120, 240, 55, C_BLACK);
    fmt_int(b, v * 100 / 127);
    lnp_textk(4, 121, dr ? "DRUMS VOL" : "PRESET VOL", c, 2, 3);
    lnp_textk(236 - text_w(&FONT_S, b) * 3, 121, b, C_WHITE, 3, 3);
    cv_rect(4, 162, 232, 10, RGB(48, 32, 8));
    cv_rect(4, 162, 232 * v / 127, 10, c);
    cv_rect(4 + 232 * sv / 127, 159, 2, 15, C_WHITE);    /* (as saved) */
}
#if LNP_VOL_SMALL
UI_SMALL static int lnp_vol_small(uint32_t dr, char *b)  /* "VOL 62" while it is not the saved one */
{
    int32_t sv, v = lnp_vol_get(dr, &sv);
    if (!lnp_show || v < 0 || v == sv)
        return 0;
    str_cpy(b, "VOL ", 5);
    fmt_int(b + 4, v * 100 / 127);
    return 1;
}
#endif
/* the engine's line (107): the engine (a layer: "+ LAYER" and its name instead), Show's counter, OCT, dim, left; the next preset (or
 * the part waiting for the bar, END) right, when it fits. st: the states alone (OCT, what waits), the list's last row
 * (y: the capitals') */
UI_SMALL static void lnp_stage_engl(uint32_t sel, uint32_t n, const char *eng, uint32_t lay, int32_t y, int st)
{
    char b[24], e2[10], cb[8], vb[8], ob[8];
    int32_t x = 6, w, fit, vx = 0;
    uint16_t rc = C_DIM, lc = C_DIM;
    y -= 2;
    /* (QA S27-01) the line's left side, in forms each shorter until it fits the screen: as it was; the volume its number
     * alone; a layer "+ NAME" without the word; OCT its number alone. Measured, then drawn */
    for (fit = 0;; fit++) {
        b[0] = cb[0] = vb[0] = ob[0] = 0;
        if (st || lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE) {   /* (something waits for the bar: the engine left
                                                          * out, the room for what waits) */
            x = 6 - 16;
        } else {
            x = 6;
            if (lay != LNP_NONE && lay < LNP_SNDS) {            /* (2.0: the layer, in its purple) */
                lnp_lbl_n = 12;
                str_cpy(b, fit >= 2 ? "+ " : "+ LAYER ", sizeof b);
                w = (int32_t)lnp_place_info(lay, b + str_len(b), e2);
                lnp_lbl_n = 8;
                lc = RGB(190, 120, 255);
                if (!w)
                    b[0] = 0;
            }
            if (!b[0])
                str_cpy(b, eng, 10), lc = C_DIM;
            x += (int32_t)text_w(&FONT_S, b);
        }
        if (lnp_show && !st) {                                  /* (13: "WHEEL  3/12", the counter left the header) */
            fmt_int(cb, (int32_t)sel + 1);
            str_cpy(cb + str_len(cb), "/", 2);
            fmt_int(cb + str_len(cb), (int32_t)n);
            x += 16 + (int32_t)text_w(&FONT_S, cb);
        }
#if LNP_VOL_SMALL
        if (!st && lnp_vol_small(0, vb)) {               /* (2.7: Show's preset volume turned, amber, from x 82) */
            if (fit >= 1)
                str_cpy(vb, vb + 4, 4);
            vx = x + 8 > 82 ? x + 8 : 82;
            x = vx + (int32_t)text_w(&FONT_S, vb);
        }
#endif
        if (song.octave) {                               /* (the keys' octave, when moved: was on the beat's line) */
            str_cpy(ob, fit >= 3 ? song.octave > 0 ? "+" : "-" : song.octave > 0 ? "OCT +" : "OCT -", sizeof ob);
            fmt_int(ob + str_len(ob), song.octave > 0 ? song.octave : -song.octave);
            x += (fit >= 3 ? 8 : 16) + (int32_t)text_w(&FONT_S, ob);
        }
        if (x <= 236 || fit >= 3)
            break;
    }
    x = b[0] ? cv_text(6, y, &FONT_S, b, lc) : 6 - 16;
    if (cb[0])
        x = cv_text(x + 16, y, &FONT_S, cb, C_DIM);
    if (vb[0])
        x = cv_text(vx, y, &FONT_S, vb, C_AMB);
    if (ob[0])
        x = cv_text(x + (fit >= 3 ? 8 : 16), y, &FONT_S, ob, C_AMB);
    b[0] = 0;
    if (lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE) {   /* (v0.3) what waits for the bar, blinking */
        int e = lnp_end_s != LNP_S_NONE;
        if (e)
            str_cpy(b, "> END", sizeof b);
        else if (str_cpy(b, "> ", sizeof b), !lnp_scn_name(lnp_qscn, b + 2))
            str_cpy(b + 2, "PART ", 6), fmt_int(b + 7, (int32_t)lnp_qscn + 1);
        rc = (ui.frame / 8u) & 1u ? (e ? RGB(255, 60, 60) : LNP_SCOL[lnp_scn_col(lnp_qscn)]) : C_HI;
    } else if (sel + 1u < n && !st) {
        lnp_lbl_n = 12;
        w = (int32_t)lnp_place_info(lnp_place_of(sel + 1u), b, e2);
        lnp_lbl_n = 8;
        if (w)
            str_cpy(b + str_len(b), " >", sizeof b - str_len(b));
        else
            b[0] = 0;
    }
    w = text_w(&FONT_S, b);
    if (b[0] && 236 - w >= x + 8)
        cv_text(236 - w, y, &FONT_S, b, rc);
}
#if LNP_PADS
/* (2.7, UX) the ENGINE pads moved the sound that plays (lnp_eg.c: for the moment, not an edit): a dot of 8 px in the
 * layer's purple with a black edge (purple on amber: near in brightness), 6 px right of the name, its middle at y; the
 * name leaves it the room */
#define LNP_EGD (lnp_eg_on() ? 16 : 0)
UI_SMALL static void lnp_eg_dot(int32_t x, int32_t y)
{
    static const uint8_t IN[5] = {3, 2, 1, 0, 0};        /* (each row's inset, the edge's) */
    int32_t i;
    for (i = 0; i < 10 && LNP_EGD; i++) {
        int32_t in = IN[i < 5 ? i : 9 - i];
        cv_rect(x + 6 + in, y - 5 + i, 10 - 2 * in, 1, C_BLACK);
        if (i && i < 9) {
            in = i < 3 ? 3 - i : i > 6 ? i - 6 : 0;
            cv_rect(x + 6 + in + 1, y - 5 + i, 8 - 2 * in, 1, RGB(190, 120, 255));
        }
    }
}
#else
#define LNP_EGD 0
#define lnp_eg_dot(x, y) ((void)(x))
#endif
/* the song's presets: the one playing big in the amber band; the list (the wheel's second step) over 54..150. 1: the
 * list (the knobs not drawn) */
UI_SMALL static int lnp_stage_sounds(void)
{
    static const uint8_t LY[5] = {57, 71, 89, 121, 135};   /* (13: two rows above, the marked one, two below) */
    uint32_t n = lnp_nsounds(), sel = lnp_list_pos(lnp_place), r, lay = lnp_place_layer(lnp_place), k, c, on;
    char nm[16], eng[10], num[4];
    int32_t x;
    if (lnp_cur == LNP_NONE)
        return 0;
    if (!n) {
        cv_text(8, LNP_SY_BAND + 3, &FONT_S, "NO PRESETS YET", C_DIM);
        cv_text(8, LNP_SY_BAND + 25, &FONT_S, lnp_bw(LNP_HINT_ALLP), C_DIM);
        return 0;
    }
    if (sel < n && !lnp_snd_listing()) {                 /* (2.0.1, Jim 2026-12-18) playing: the chosen preset big */
        lnp_lbl_n = 12;
        x = (int32_t)lnp_place_info(lnp_place_of(sel), nm, eng);
        lnp_lbl_n = 8;
        if (x) {
            lnp_fitn(nm, 12);
            if (LNP_VIS(LNP_SY_BAND, LNP_SY_BAND + 48)) {
                lnp_rrect(0, LNP_SY_BAND, 240, 48, C_AMB);
                lng_nm = nm;
                k = lnp_kfit(nm, 232 - LNP_EGD, 3);      /* (3x wide to 9 letters, 2x to 14: never cut) */
                x = lnp_textk(120 - (text_w(&FONT_S, nm) * (int32_t)k + LNP_EGD) / 2, LNP_SY_BAND + 4, nm, C_BLACK,
                              k ? k : 1u, 4);
                lnp_eg_dot(x, LNP_SY_BAND + 24);
                lng_nm = 0;
            }
            eng[9] = 0;
            if (LNP_VIS(LNP_SY_ENG - 2, LNP_SY_ENG + 14))
                lnp_stage_engl(sel, n, eng, lay, LNP_SY_ENG, 0);
            return 0;
        }
    }
    if (!LNP_VIS(LNP_SY_BAND, 151))
        return 1;
    on = sel < n;
    c = on ? sel : 2u;
    k = song.octave || lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE;   /* (OCT, what waits: the last row's place) */
    if (k)
        lnp_stage_engl(sel, n, "", LNP_NONE, LY[4], 1);
    for (r = 0; r < 5u - k; r++) {
        uint32_t i = c + r - 2u, p;
        int32_t y = LY[r];
        if (c + r < 2u || i >= n)
            continue;
        p = lnp_place_of(i);
        lnp_lbl_n = 12;                                  /* (the list's names: 12 letters, nm holds 16) */
        x = (int32_t)lnp_place_info(p, nm, eng);
        lnp_lbl_n = 8;
        if (!x)
            continue;
        lnp_fitn(nm, 12);
        fmt_int(num, (int32_t)p + 1);
        if (r == 2u && on) {                             /* the marked one: 20 px in the band 85..113, its type 10 px */
            lnp_rrect(0, 85, 240, 29, C_AMB);
            x = lnp_textk(6, y, num, C_BLACK, 2, 2) + 8;
            x = x > 30 ? x : 30;
            lng_nm = nm;
            {                                            /* (2.2.1, QA V22-SMK-01: its own, k is the loop's end) */
                uint32_t kf = lnp_kfit(nm, 236 - text_w(&FONT_S, "KEYS") - 6 - LNP_EGD - x, 2);   /* (narrower, then smaller:
                                                         * never cut) */
                x = lnp_textk(x, kf ? y : y + 5, nm, C_BLACK, kf ? kf : 1u, kf ? 2u : 1u);
                lnp_eg_dot(x, y + 10);
            }
            lng_nm = 0;
            cv_text(236 - text_w(&FONT_S, "KEYS"), 92, &FONT_S, "KEYS", C_BLACK);
            continue;
        }
        if (r == 2u)
            y = 103;
        cv_text(6, y - 2, &FONT_S, num, C_DIM);
        lng_nm = nm;
        cv_text(30, y - 2, &FONT_S, nm, C_HI);
        lng_nm = 0;
        if (p == lay)
            cv_text(228 - text_w(&FONT_S, "+ LAYER"), y - 2, &FONT_S, "+ LAYER", RGB(190, 120, 255));
        else if (lnp_place_ringing(p))
            lnp_stage_play_tri(220, y, RGB(60, 220, 120));
    }
    return 1;
}
/* (2.2, Jim: the bar of NEXT / LAST BANK under the preset) the bank before, left, and the next, right, each in its
 * colour; FIRST BANK / LAST BANK outlined where there is none; the list empty: said across */
UI_SMALL static void lnp_stage_banks(int32_t at, int32_t y)
{
    char b[20], nm[13];
    int32_t side, i, lo = at - 1, hi = at + 1;
    if (!lnp_set.n) {
        lnp_rframe(2, y, 236, 20, C_DIM);
        cv_text(120 - text_w(&FONT_S, "THE LIST IS EMPTY") / 2, y + 3, &FONT_S, "THE LIST IS EMPTY", C_DIM);
        return;
    }
    if (at < 0)                                          /* (taken out of the list: around the place it left, as EDIT /
                                                          * GLO step from it, lnp_step) */
        lo = (int32_t)lnp_spos - 1, hi = (int32_t)lnp_spos;
    for (side = 0; side < 2; side++) {
        int32_t x0 = side ? 121 : 2;
        i = side ? hi : lo;
        if (i < 0 || i >= (int32_t)lnp_set.n) {
            const char *t = side ? "LAST BANK" : "FIRST BANK";
            lnp_rframe(x0, y, 117, 20, C_DIM);
            cv_text(x0 + 58 - text_w(&FONT_S, t) / 2, y + 3, &FONT_S, t, C_DIM);
            continue;
        }
        lnp_name(lnp_set.slot[i], nm);
        lnp_fitn(nm, 12);
        str_cpy(b, side ? "" : "< ", sizeof b);
        str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
        if (side)
            str_cpy(b + str_len(b), " >", sizeof b - str_len(b));
        lnp_rrect(x0, y, 117, 20, LNP_SCOL[lnp_song_col(lnp_set.slot[i])]);
        cv_text(x0 + 58 - text_w(&FONT_S, b) / 2, y + 3, &FONT_S, b, C_BLACK);
    }
}
UI_SMALL static void lnp_stage_drums(int32_t y)          /* DRUMS (red, muted), their groove, their kit; ▶ while they play
                                                          * (2.2, UX: nothing when they do not: MUTED says the silence) */
{
    char g[10], k[16];
    int m = lnp_drums_muted(), off = m && !(lnp_scn[lnp_scene % LNP_SCN].drum & 1u);
    const char *w = m && !off ? "MUTED" : "DRUMS";       /* (2.5, QA Web S-9: no groove: DRUMS OFF, as GROOVE and GRID; */
    int32_t x;                                           /* MUTED: the player's) */
    uint16_t rc = m ? C_GRAY : RGB(255, 60, 60);         /* (UX: muted, a box in a middle tone, never filled red: that
                                                          * reads as on, recording, and competes with SHOW) */
    if (lnp_cur == LNP_NONE)
        return;
    lnp_rframe(2, y, 58, 19, rc);
    cv_text(31 - text_w(&FONT_S, w) / 2, y + 2, &FONT_S, w, rc);
    lnp_drum_what(g);
    g[7] = 0;
    x = cv_text(68, y + 2, &FONT_S, g, m ? C_DIM : C_HI) + 10;
    str_cpy(k, drum_kit() >= DRUM_UKT ? "" : "KIT ", sizeof k);   /* (2.5: "K3 909MIX") */
    str_cpy(k + str_len(k), lnp_kit_nm(drum_kit()), sizeof k - str_len(k));
    lnp_fitn(k, 12);
    cv_text(x, y + 2, &FONT_S, k, m ? C_DIM : C_AMB);
#if LNP_VOL_SMALL
    if (lnp_vol_small(1, k)) {                           /* (2.7: Show's drums volume turned, red, right; over the mark) */
        x = 232 - text_w(&FONT_S, k);
        cv_rect(x, y, 240 - x, 19, C_BLACK);
        cv_text(x + 4, y + 2, &FONT_S, k, RGB(255, 60, 60));
        return;
    }
#endif
    if (song.playing && !m && (lnp_scn[lnp_scene % LNP_SCN].drum & 1u))
        lnp_stage_play_tri(226, y + 4, RGB(60, 220, 120));
}
#if BOARD_SMK37
/* (2.2, UX 14, Jim on the Elite: which pads' mode is on) the SMK's pads' mode, always: an icon of 2 x 2 pads and
 * "PADS STAGE" .. "PADS ENGINE" at 10 px, right, y 210 (Show: in the footer's row, 229, the mode's word alone, its help
 * left). STAGE, the factory's, in the mid tone; another in full colour: PLAY green (the play mark's), PRESETS amber,
 * BANKS the bank's colour (its pads: the banks in theirs), ENGINE violet (as a layer's) */
UI_SMALL static void lnp_stage_padsln(void)
{
    static const char *const PM[LNP_PADS_N] = {"STAGE", "PLAY", "PRESETS", "BANKS", "ENGINE"};
    uint32_t m = lnp_smk_play % LNP_PADS_N;
    char b[16];
    int32_t y = lnp_show ? 229 : 210, x, a;
    uint16_t c = m == 0u ? RGB(181, 113, 33) : m == 1u ? RGB(60, 220, 120) : m == 2u ? C_AMB : m == 4u ? RGB(190, 120, 255) :
                 lnp_cur != LNP_NONE ? LNP_SCOL[lnp_song_col(lnp_cur)] : C_AMB;
    str_cpy(b, lnp_show ? "" : "PADS ", sizeof b);
    str_cpy(b + str_len(b), PM[m], sizeof b - str_len(b));
    x = 236 - text_w(&FONT_S, b) - 14;
    for (a = 0; a < 4; a++)
        cv_rect(x + (a & 1) * 5, y + (a >> 1) * 5, 4, 4, c);
    cv_text(x + 14, y - 2, &FONT_S, b, c);
}
#endif
/* the header (0..17), the bank's name in its colour, the key and the place right of it (Show: the tempo) */
UI_SMALL static void lnp_stage_head(int32_t at)
{
    char b[40], nm[13], pt[24];
    uint32_t i, x, w, bq, k;
    int32_t hr, rw = 0;
    uint16_t bc = lnp_cur != LNP_NONE ? LNP_SCOL[lnp_song_col(lnp_cur)] : C_DIM;   /* (2.2, Jim: the bank in its colour;
                                                          * the eight: 5.4:1 or more on black, tests/lnp_stage22_test.c) */
    lnp_pick_draw(0);                                    /* (UX Expert, Jim 2026-12-05: the pages' header, level 0) */
    hr = lnp_head_marks(1);                              /* the transport, the battery, REH's unsaved mark */
    x = (uint32_t)cv_text(44, 2, &FONT_S, lnp_mute ? "MUTE" : lnp_drop ? "DROP" : lnp_show ? "SHOW" : "REH",
                          lnp_show || lnp_mute || lnp_drop ? RGB(255, 60, 60) : C_AMB) + 7u;
    str_cpy(b, "BANK ", sizeof b);                       /* (2.1, Jim: BANK 3/16, was SONG; QA M21-12: "--" as "n/n") */
    if (at >= 0) {
        fmt_int(b + 5, at + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)lnp_set.n);
    } else {
        str_cpy(b + 5, "--", 3);
    }
    bq = at >= 0 ? 0u : 8u;
    pt[0] = 0;
    i = lnp_show ? 5u : 0u;                              /* (2.2, UX 13: Show "SHOW 2/3 C MAJ 4/4") */
    if (lnp_cur != LNP_NONE && lnp_parts_on) {           /* the scene: "PART 2/3", "VERSO 2/3" when named */
        char kn[10];
        if (!lnp_scn_name(lnp_scene, pt))
            str_cpy(pt, "PART", sizeof pt);
        str_cpy(kn, " ", sizeof kn);
        fmt_int(kn + 1, (int32_t)lnp_scene + 1);
        str_cpy(kn + str_len(kn), "/", 2);
        fmt_int(kn + str_len(kn), (int32_t)lnp_scn_count());
        w = text_w(&FONT_S, kn);                         /* (no room: "BANK " goes, then the part's name shortens) */
        if (x + text_w(&FONT_S, b) + bq + 7u + text_w(&FONT_S, pt) + w > LNP_HEAD_R)
            i = 5;
        while (str_len(pt) > 1u && x + text_w(&FONT_S, b + i) + 7u + text_w(&FONT_S, pt) + w > LNP_HEAD_R)
            LNP_CUTN(pt, str_len(pt) - 1u);
        str_cpy(pt + str_len(pt), kn, sizeof pt - str_len(pt));
    }
    if (!pt[0] && !i) {                                  /* (QA QW-V20-E29: no room for the tempo: "BANK " goes) */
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
    str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);        /* the key and time */
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), LNP_SIG[lnp_sig_now % LNP_NSIG], 5);
    if (lnp_show) {                                      /* (13) the key in the header when it fits (the presets' list
                                                          * shown: PRESET n/N, the engine's line under it); the tempo,
                                                          * white, 20 px right of the bank */
        uint32_t n = lnp_nsounds(), sel = lnp_list_pos(lnp_place);
        if (lnp_cur != LNP_NONE && n && sel < n && lnp_snd_listing()) {
            str_cpy(b, "PRESET ", sizeof b);
            fmt_int(b + 7, (int32_t)sel + 1);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)n);
        }
        if (!pt[0] && (int32_t)x + text_w(&FONT_S, b) <= hr)
            cv_text((int32_t)x, 2, &FONT_S, b, C_GRAY);
        fmt_int(b, song.g[G_BPM]);
        rw = 236 - 30 - text_w(&FONT_S, b) * 2;
        lnp_textk(rw, 24, b, C_WHITE, 2, 2);
        cv_text(236 - text_w(&FONT_S, "BPM"), 32, &FONT_S, "BPM", C_GRAY);
        rw = 236 - rw;
    } else {
        int top = !pt[0];
        char tb[12];
        fmt_int(tb, song.g[G_BPM]);
        str_cpy(tb + str_len(tb), " BPM", 5);
        top = top && hr - text_w(&FONT_S, tb) > (int32_t)x;
        if (top)                                         /* (2.2, Jim: "100 BPM" in white) */
            cv_text(hr - text_w(&FONT_S, tb), 2, &FONT_S, tb, C_WHITE);
        else                                             /* (a part in the header, or no room: the tempo with the key) */
            str_cpy(b + str_len(b), " ", 2), fmt_int(b + str_len(b), song.g[G_BPM]);
        rw = text_w(&FONT_S, b);
        cv_text(236 - rw, 18, &FONT_S, b, C_GRAY);
        if (lnp_cur != LNP_NONE && lnp_nsounds() && lnp_list_pos(lnp_place) < lnp_nsounds()) {
            str_cpy(b, "PRESET ", sizeof b);             /* (2.1, Jim: PRESET 4/15, was SOUND) */
            fmt_int(b + 7, (int32_t)lnp_list_pos(lnp_place) + 1);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)lnp_nsounds());
            cv_text(236 - text_w(&FONT_S, b), 34, &FONT_S, b, C_GRAY);
            rw = rw > text_w(&FONT_S, b) ? rw : text_w(&FONT_S, b);
        }
    }
    if (lnp_cur != LNP_NONE)                             /* the bank's name, 30 px: 3x wide to 5 letters, 2x to 8 (Show:
                                                          * 2x), then narrow; never cut */
        lnp_name(lnp_cur, nm), lng_nm = nm;
    else
        str_cpy(nm, "NO BANK", sizeof nm);
    while (!(k = lnp_kfit(nm, 236 - rw - 8 - 6, lnp_show ? 2u : 3u)) && str_len(nm) > 1u)
        LNP_CUTN(nm, str_len(nm) - 1u);
    lnp_textk(6, 19, nm, bc, k ? k : 1u, 3);
    lng_nm = 0;
}
/* one part of STAGE: what lies in the canvas begun (cv_oy: its top's screen row) drawn, the rest left out (h: unused
 * since 2.2, each part drawn where its rows fall) */
UI_SMALL static void lnp_stage_half(uint32_t h, int32_t at, const char *tip, char *tb, int32_t mo, uint32_t ring)
{
    const lnp_sy_t *m = LNP_SYM;
    char b[40];
    uint32_t i, x, listed;
    int32_t nx, hy = LNP_SY_HELP;
    (void)h;
    if (LNP_VIS(0, 50))
        lnp_stage_head(at);
    listed = lnp_stage_sounds();                         /* (54..150) */
    if (!listed && LNP_VIS(m->knob - 2, m->knob + 22))
        lnp_stage_knobs(m->knob);
    if (lnp_ask) {                                       /* RF-11: the question over the bank line and below */
        int32_t y = m->line;
        cv_rect(0, y, 240, 240 - y, C_BLACK);
        int pe = lnp_any_snd_edited(), ke = lnp_kit_dirty();   /* (2.5, UX: a preset, a kit edited too: said, a */
        int32_t d = pe || ke ? 16 : 18;                  /* fifth line) */
        cv_text(8, y, &FONT_S, pe && ke ? "NOT SAVED: BANK+PRESET+KIT" : ke ? "NOT SAVED: BANK + KIT" :
                               pe ? "NOT SAVED: BANK + PRESET" : "NOT SAVED", RGB(255, 60, 60));
        cv_text(cv_text(cv_text(cv_text(8, y + d, &FONT_S, lnp_bname(B_GLO), C_AMB), y + d, &FONT_S, " OR ", C_AMB),
                        y + d, &FONT_S, lnp_bname(B_SAVE), C_AMB), y + d, &FONT_S, ": KEEP + SHOW", C_AMB);   /* (2.4, UX
                                                          * on fed7bd05: was "GLO/SAVE SAVE + SHOW") */
        cv_text(cv_text(8, y + 2 * d, &FONT_S, lnp_bname(B_EDIT), C_AMB) + 8, y + 2 * d, &FONT_S, "DISCARD + SHOW", C_AMB);
        cv_text(cv_text(8, y + 3 * d, &FONT_S, lnp_bname(B_HOME), C_GRAY) + 8, y + 3 * d, &FONT_S, "CANCEL", C_GRAY);
        if (d == 16)
            cv_text(8, y + 4 * d, &FONT_S, "KEEP SAVES THE BANK ONLY", C_GRAY);
        lnp_foot_msg(LNP_SY_FOOT);
        return;
    }
    if (lnp_cur != LNP_NONE && LNP_VIS(m->line, m->line + 20))
        lnp_stage_banks(at, m->line);
    if ((i = lnp_vol_on()) != 0u && LNP_VIS(120, 175))   /* (2.7: Show's volume turned, over the knobs and the banks) */
        lnp_vol_big(i - 1u);
    if (ring)                                            /* HOME held: the 3 s to the other mode, a bar, the beat's place */
        cv_rect(0, m->dots + (m->doth - 3) / 2, 240, 3, C_DIM),
        cv_rect(0, m->dots + (m->doth - 3) / 2, (int32_t)(ring * 240u / 1000u), 3, lnp_show ? C_AMB : RGB(255, 60, 60));
    else if (!i)
        lnp_stage_dots();
    lnp_stage_drums(m->drum);
#if BOARD_SMK37
    lnp_stage_padsln();
#endif
    x = 4;
    if (lnp_show) {                                      /* Show (13): PCH, DRP, LAT, 20 px, three boxes 76 x 25; lit:
                                                          * filled, black letters; off: outlined */
        static const char *const LB[3] = {"PCH", "DRP", "LAT"};
        uint32_t on = (uint32_t)lnp_pon | (uint32_t)(lnp_drop != 0) << 1 | (uint32_t)(lnp_latch != 0) << 2;
        for (i = 0; i < 3u; i++) {
            int32_t bx = 2 + 80 * (int32_t)i;
            uint16_t c = (on >> i) & 1u ? (i < 2u ? RGB(255, 60, 60) : C_AMB) : C_GRAY;
            if ((on >> i) & 1u)
                lnp_rrect(bx, 201, 76, 25, c);
            else
                lnp_rframe(bx, 201, 76, 25, c);
            lnp_textk(bx + 38 - text_w(&FONT_S, LB[i]), 204, LB[i], (on >> i) & 1u ? C_BLACK : c, 2, 2);
        }
    } else if (lnp_latch) {                              /* (2.0.1, QA B_LATCH_REH: rehearsal's LATCH said, as Show's LAT) */
        lnp_rrect(2, hy, 30, 16, C_AMB);
        cv_text(17 - (int32_t)text_w(&FONT_S, "LAT") / 2, hy, &FONT_S, "LAT", C_BLACK);
        x = 37;
    }
    nx = lnp_cue != LNP_NONE ? (int32_t)lnp_cue : -1;
    if (nx >= 0) {                                       /* a bank cued: said on the last line */
        str_cpy(b, "NEXT: ", sizeof b);
        lnp_name((uint32_t)nx, b + 6);
        if (BOARD_SMK37 && lnp_show) {                   /* (2.2, Auditor M1: left as the help, the pads' mode right of
                                                          * it; "NEXT: " + 10 letters 128 px, PRESETS' word from 166) */
            if (text_w(&FONT_S, b) > 158u)               /* (2.5, UX I1: too long, a language's word: "> NAME") */
                b[0] = '>', b[1] = ' ', lnp_name((uint32_t)nx, b + 2), lng_nm = b;
            cv_text(4, hy, &FONT_S, b, C_HI);
            lng_nm = 0;
        }
        else
            cv_text((int32_t)x + ((236 - (int32_t)x) - text_w(&FONT_S, b)) / 2, hy, &FONT_S, b, C_HI);
    } else if (tip && x == 4u && !listed) {              /* (2.2: the tips in the footer, rehearsal at rest; a wide one
                                                          * moves, a window of 28 letters, x 8 .. 232) */
        uint32_t k = (uint32_t)mo >> 3, mm = (uint32_t)mo & 7u;
        if (text_w(&FONT_S, tb) <= 224) {
            cv_text(120 - text_w(&FONT_S, tb) / 2, hy, &FONT_S, tb, C_DIM);
        } else {
            tb[k + 28u] = 0;
            cv_text(8 - (int32_t)mm, hy, &FONT_S, tb + k, C_DIM);
            cv_rect(0, hy, 8, 16, C_BLACK);
        }
    } else {
        const char *rd = listed ? 0 : lnp_red_what();
        const char *hh = lnp_show ? LNP_HINT_ORDER :     /* (2.0.1, QA BF-F-02; 2.1, QA N21-04: HOME's list of the banks;
                                                          * the SMK's HOME by its printed name, PATCH, lnp_bw) */
                         lnp_cur == LNP_NONE ? "SAVE: NEW BANK" :
                         listed ? LNP_TIP_KNOBS :        /* (2.2: the list: the wheels' roles) */
                         rd ? rd :
                         LNP_HINT_ALLP;                  /* (2.1, Jim 2026-12-18: the way to every preset) */
        hh = lnp_bw(hh);
        if (BOARD_SMK37 && lnp_show)                     /* (the pads' mode right of it, lnp_stage_padsln) */
            cv_text(4, hy, &FONT_S, hh, C_DIM);
        else if ((int32_t)text_w(&FONT_S, hh) <= 236 - (int32_t)x)
            cv_text((int32_t)x + ((236 - (int32_t)x) - text_w(&FONT_S, hh)) / 2, hy, &FONT_S, hh,
                    rd ? RGB(255, 60, 60) : C_DIM);
    }
    lnp_foot_msg(m->drum);                               /* a notice (SHOW LOCK, FIRST BANK ..) over the drums' row (2.2,
                                                          * UX 11: the bulb's line gone) */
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
UI_SMALL static uint32_t lnp_vol_sig(void)
{
    int32_t sv;
    return (uint32_t)(lnp_vol_get(0, &sv) + 1) << 10 | (uint32_t)(lnp_vol_get(1, &sv) + 1) << 2 | lnp_vol_on();
}
UI_SMALL static void lnp_stage_draw(void)
{
    const char *tip = lnp_tip();                         /* (1.0) */
    if (lnp_red_what())
        tip = 0;                                         /* (2.6, UX: not over the red line) */
    char tb[40];
    int32_t mo = 0;
    if (tip) {   /* (1.0, Jim 2026-12-09) on a band of its own; one wider moves left after 1.5 s, a pixel in 100 ms */
        str_cpy(tb, lnp_bw(tip), sizeof tb);
        mo = (int32_t)text_w(&FONT_S, tb) - 224;   /* (2.2: in the footer, x 8 .. 232; 2.0, QA BF2-01: the band's) */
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
                   (uint32_t)lnp_snd_listing() * 0x5A5A3u ^   /* (2.0.1: the sounds' list or the chosen one big) */
                   (uint32_t)LNP_EGD * 0x4C95Bu ^        /* (2.7: ENGINE's mark) */
                   lnp_vol_sig() * 0x2545Fu;             /* (2.7: Show's volumes) */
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
            lnp_stage_strip(1, at, tip, tb, mo, ring, LNP_SY_FOOT, 20);   /* (2.2: the tip in the footer) */
        lnp_stage_sb = (uint8_t)sb, lnp_stage_sh = (uint8_t)sh, lnp_stage_mo = (int16_t)mo;
        if (bt != lnp_stage_bt && !ring && !lnp_ask && !(lnp_show && lnp_show_list) && !lnp_vol_on()) {   /* (Auditor M1: not over the
                                                          * Show list's rows; 2.2: their own gap, under no tip) */
            cv_begin(240, LNP_SYM->doth, C_BLACK);
            cv_oy = -LNP_SY_DOTS;
            lnp_stage_dots();
            cv_oy = 0;
            cv_blit(0, (uint32_t)LNP_SY_DOTS);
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
 *   (2.7, Jim 2026-12-25, UX definicion-de-controles 1, 2) the wheels as on STAGE: the banks' wheel (K2) the bank, its
 *                  first detent only says which is on, the next ones change it; the presets' wheel (K3) the bank's
 *                  presets (not saved; Show left: the bank as saved); the fourth (K4) the tempo
 *   SAVE tapped    the shift, for one action: K3 the drums' volume, K4 the preset's (lnp_vol_knob; Show left: as
 *                  saved). Over 2 s after the last detent, 3 s if nothing is turned, or at any other control; SAVE held
 *                  and a wheel turned does the same. Just after it K4's first detent only shows the tempo
 *   FX / SEL held  PUNCH (KNOB 4's effect) / DROP, as their pedals; ARP tapped: LATCH on / off (let go leaving Show)
 *   HOME           tapped: the setlist (to look at), again: the stage; held 3 s: back to rehearsal (REH)
 *   the rest       "SHOW LOCK" (ENV / LFO and SEQ: the scenes, phase 3)
 * HOME held 3 s in rehearsal enters it. The mode is kept in the setlist object: a unit switched off in Show starts
 * in Show, on the set's first song. */
#define LNP_HOLD_MS 3000u
/* Show's shift (2.7): SAVE tapped, one action */
#define LNP_SH_IDLE 3000u
#define LNP_SH_TURN 2000u
#define LNP_SH_LOOK 2000u                                /* the bank's first detent: how long the next ones change it */
static uint32_t lnp_shf_t, lnp_shf_bk, lnp_shf_bw;                   /* the shift on until (ms | 1), 0: off; the bank said at (| 1); the
                                                          * last bank asked for at */
static uint8_t lnp_shf_bpm;                               /* the shift just over: K4's first detent only shows the tempo */
static uint8_t lnp_shf_k3;                               /* K3 turned a volume under this shift */
static uint8_t lnp_shf_snd;                              /* (QA CT-1) and K3's first only shows the list: no preset changed */
static uint32_t lnp_shf_vt;                              /* the shift over at (ms | 1): how long K3's first only shows */
static uint32_t lnp_home_t0;                             /* HOME down since (fm1_ms | 1), 0: up */
static uint8_t lnp_home_fired, lnp_last_dir, lnp_home_hint;   /* hint: "LET GO" shown for this MIDI hold (Jim 0.7) */

/* the song before (d -1) / after (+1) in the set: playing, it waits (lnp_step); the same side again: the song waiting,
 * at once (1.1.2, Jim on the Elite: the SMK-37's pads 15 / 16 as EDIT / GLO, one side whichever is pressed) */
UI_SMALL static void lnp_song_dir(int32_t d)
{
    uint8_t dir = d > 0 ? 2u : 1u;
    if (lnp_ask || lnp_kq)                               /* (2.4, UX K1: nothing under a question; 2.5: a kit's) */
        return;
    if (lnp_cue != LNP_NONE && lnp_last_dir == dir) {
        if (!lnp_cue_held())                             /* (2.1, QA fuzz: rehearsal, edited since it was cued) */
            lnp_load_now(lnp_cue);
    } else
        lnp_step(d);
    lnp_last_dir = dir;
}
UI_SMALL static void lnp_mode_save(void)                 /* the mode with the set (a transition: Show writes nothing) */
{
    lnp_set.rsv[0] = (uint8_t)((lnp_set.rsv[0] & ~LNP_R0_SHOW) | lnp_show);   /* (1.0: the other bits kept) */
    if ((lnp_show && lnp_audio_busy()) ||                /* (1.4.4, QA QF-10: Show entered playing writes nothing, not */
        (lnp_setobj_xip && !((lnp_setobj_xip->set.rsv[0] ^ lnp_set.rsv[0]) & LNP_R0_SHOW))) {   /* at its STOP either; */
        lnp_mode_pend = 0;                               /* the mode the flash has already: nothing to write) */
        return;
    }
    if (lnp_audio_busy())                                /* (2.3, Auditor L2 of 2.2: COUNT IN's clicks, WAIT 1 too) */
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
    lnp_vol_k = 0;                                       /* (2.7: the levels as Show finds them, lnp_vol_sync) */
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
    if (!str_eq(ui.msg, LNP_PNK_TXT) || !ui.msg_t)        /* (2.5: no bank loaded, the first one's load said it) */
        ui_message(lnp_kit_dirty() ? "SHOW: KIT NOT SAVED" : "SHOW");   /* (2.0, QA NV-16, the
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
    lnp_ly_skip = 1;                                     /* (a button held now is not a tap: ui_input.c layers_input) */
    lnp_show_btn_off();                                  /* (FX / SEL's hold, ARP's LATCH: Show's, let go) */
    lnp_latch_off();
    lnp_kb_pick = 0;
    lnp_ly_off = LNP_LY_REH;
    lnp_shf_t = 0, lnp_shf_bk = 0, lnp_shf_bpm = 0, lnp_shf_snd = 0, lnp_shf_vt = 0, lnp_shf_k3 = 0;   /* (2.7: the shift) */
    lnp_show_list = 0;
    lnp_stage = 1;                                       /* (back on the same screen: STAGE, in rehearsal) */
    vis_on = 0;
#if LNP_FADERS
    lnp_fsv_back();                                      /* (2.0, QA QF-05: the faders' moves on the tracks too) */
#endif
#if LNP_PADS
    lnp_eg_back();                                       /* (2.0.1: ENGINE's pads' too) */
#endif
    lnp_vol_back();                                      /* (2.7: the volumes Show's knobs turned) */
    if (lnp_cur != LNP_NONE) {                           /* what Show did does not stay (Jim, UX Expert 2026-12-05): the
                                                         * song's tempo and swing as saved, the STAGE knobs clean, the
                                                         * part as designed (only the tracks changed reload) */
        const lnp_song_t *sv = lnp_song(lnp_cur);
        song.g[G_BPM] = (int16_t)clamp(sv->bpm, GP[G_BPM].min, GP[G_BPM].max);
        lnp_bpm_mom = -1;
        song.g[G_SWING] = (int16_t)clamp(sv->swing, GP[G_SWING].min, GP[G_SWING].max);
        song.g[G_FILT] = 0, song.g[G_DUST] = 0, fx_space = 0;
        lnp_gen++;
        lnp_sh_stay = (uint8_t)(!lnp_parts_on && lnp_place < LNP_SNDS && lnp_any_snd_edited());
        lnp_scene_apply(lnp_scene, 0);
        lnp_sh_stay = 0;
        lnp_load_crc = LNP_ED_STAGING() ? LNP_CRC_LATER : lnp_cap_crc();   /* (the song as saved, on the part Show
                                                         * left: not "unsaved", QA C11-2) */
    }
    lnp_pfx_set();                                       /* (2.5, QA Web S-7: PUNCH's effect too, rehearsal's) */
    if (lnp_pon)
        punch.req = (int8_t)lnp_pfx;                     /* (held by a pedal: at once) */
    lnp_mode_save();
    ui.force = 1;
    ui_message("REHEARSAL");
}
/* every pass of ui_input: HOME held 3 s switches the mode (both ways). 1: it just did */
static int lnp_unsaved(void);
static void lnp_home_mode(void);
/* (2.5, UX show-preset-sin-guardar) HOME held 3 s with only a kit edited, not saved: LNP_KIT_TXT, and Show at the
 * next hold, begun within LNP_NSV_MS of the release; any other control, a shorter HOME or another message is a no */
static uint32_t lnp_sh_q;                                /* 0 not asked, 1 asked and HOME still down, else since when */
static uint8_t lnp_sh_ok;                                /* HOME's hold now is the answer */
static int lnp_sh_txt_on(void) { return ui.msg_t && str_eq(ui.msg, LNP_KIT_TXT); }
UI_SMALL static void lnp_sh_off(void)
{
    if (lnp_sh_txt_on())
        ui.msg_t = 0, ui.force = 1;
    lnp_sh_q = 0, lnp_sh_ok = 0;
}
UI_SMALL static int lnp_home_poll(void)
{
    uint32_t down = (fm1_in.buttons >> panel.btn[B_HOME]) & 1u, rm = lnp_home_rm;
    int32_t held = lnp_home_t0 ? (int32_t)(fm1_ms - lnp_home_t0) : 0;
    /* held over MIDI: the mode only at its let-go, after 3 s and before the 5 s a stuck one is let go at (R1, lnp_rmt.c);
     * timed from the messages as they came in (lnp_rbt, lnp_rhup: the audio side), so a main loop held up by a flash
     * write does not shorten it (HW 2026-12-07, the Elite) */
    if (down && !lnp_home_t0)                            /* (2.6, Port: before a hold over MIDI sets its own start) */
        lnp_sh_ok = (uint8_t)(lnp_sh_q > 1u && lnp_sh_txt_on() && (int32_t)(fm1_ms - lnp_sh_q) <= LNP_NSV_MS);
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
        if (lnp_sh_ok && held < (int32_t)LNP_HOLD_MS)
            lnp_sh_off();                                /* (2.5: the question's second hold let go early: a no) */
        if (lnp_sh_q == 1u && !rm) {                     /* (2.5: the question's time from HOME's release) */
            lnp_sh_q = fm1_ms | 2u;
            if (lnp_sh_txt_on())
                ui.msg_t = (uint8_t)(LNP_NSV_MS / UI_TICK_MS);
        }
        if (rm && !lnp_home_fired && held >= (int32_t)LNP_HOLD_MS && held < 5000) {
            lnp_home_fired = 1;
            lnp_home_mode();
            lnp_home_fired = 0;
            if (lnp_sh_q == 1u)
                lnp_sh_q = fm1_ms | 2u;                  /* (2.5: over MIDI said at the release) */
            return 1;
        }
        if (lnp_home_fired || (rm && held >= (int32_t)LNP_HOLD_MS)) {
            lnp_home_fired = 0;                          /* (2.3, QA: the 3 s hold's let-go, or a stuck one's, is no tap: */
            return 1;                                    /* ui_input's 0.7 s hold, which swallowed it, gone) */
        }
        return 0;
    }
    if (!lnp_home_t0)
        lnp_home_t0 = fm1_ms | 1u;
    if ((lnp_sh_ok || lnp_sh_q == 1u) && lnp_sh_txt_on())   /* (2.5: the question stays while HOME is down) */
        ui.msg_t = (uint8_t)(LNP_NSV_MS / UI_TICK_MS);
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
    if (!lnp_ask)
        lnp_kq = 0;                                      /* (2.5: a kit's question: HOME, a no) */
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
    } else if (!lnp_ask && lnp_kit_dirty() && !lnp_sh_ok) {
        lnp_sh_q = 1u;                                   /* (2.5, UX) only a kit edited, not saved: said, HOME held again */
        ui_message(LNP_KIT_TXT);                         /* goes in. (2.7.x, Jim: a preset edited does not hold Show back: */
                                                         /* it is said when it is left, lnp_leave_held) */
        ui.msg_t = (uint8_t)(LNP_NSV_MS / UI_TICK_MS);
    } else if (!lnp_ask) {
        lnp_sh_q = 0, lnp_sh_ok = 0;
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
    lnp_sp_set(&s->snd[LNP_PL_DRUM], P_MUTE, o->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM &&
                                                 LNP_SP(&o->snd[LNP_PL_DRUM], P_MUTE));
                                                         /* (2.6, Jim on the Pro: DRUMS tapped, the red mark for good:
                                                          * playing, not an edit; lnp_drums_mute) */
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
UI_SMALL static int lnp_unsaved_own(void)                /* what is not in the sounds: PAT, SONG / NAME, the GRID */
{
    if (lnp_pats_unsaved())                              /* (2.0, the coordinator: another sound chosen is not an edit) */
        return 1;
    if (lnp_hdr_man && lnp_cur != LNP_NONE)              /* (2.4, QA G-2: MANUAL, SONG / NAME changed: NOT SAVED) */
        return 1;
    if (lnp_grv_edited())                                /* (2.3, QA VIBE V23-01: the GRID edited, not stored: a bank */
        return 1;                                        /* change asks NOT SAVED, the mark red; SAVE held stores it, D3) */
    return 0;
}
UI_SMALL static int lnp_unsaved_snd(void)                /* the bank's record, its sounds' values */
{
    uint32_t c = lnp_cap_crc();
    if (lnp_load_crc == LNP_CRC_LATER && !LNP_ED_STAGING())
        lnp_load_crc = c;
    return c && c != lnp_load_crc;
}
UI_SMALL static int lnp_unsaved(void) { return lnp_unsaved_own() || lnp_unsaved_snd(); }
/* RF-11 asked: GLO saves the song and goes on to Show, EDIT puts the saved song back and goes on, HOME cancels.
 * Every knob dropped; PLAY still plays */
UI_SMALL static void lnp_ask_input(uint32_t pressed, uint32_t home)
{
    uint32_t k;
    const char *gm;
    for (k = 0; k < NE; k++)
        panel_enc(k);
    if (pressed & (1u << panel.btn[B_PLAY]))
        transport_req = song.playing ? 2 : 1;
    if (pressed & (1u << panel.btn[B_GLO] | 1u << panel.btn[B_SAVE])) {   /* (1.4.3, QA A6: SAVE saves too) */
        if (lnp_audio_busy()) {                          /* (robustness 2: a save stopped only; 2.3: not counting in) */
            ui_message("STOP TO SAVE");
            return;
        }
        if (lnp_kit_leaves(2))                           /* (2.5: its kit out of the list, another on it: asked) */
            return;
        gm = 0;
        if (lnp_grv_edited()) {                          /* (2.3: the GRID edited goes with the bank, as SAVE held) */
            uint32_t u = 0;
            gm = lnp_grv_keep(&u);
            if (gm && !str_eq(gm, "NO DRUM HITS")) {     /* (2.3.1, Auditor L: no USER free or the write failed: said, */
                ui_message(gm);                          /* still asked, nothing lost; EDIT drops it, HOME stays. 2.3.2, */
                ui.force = 1;                            /* QA M-1: GROOVE NOT SAVED stops it too) */
                return;
            }
        }
        lnp_ask = 0;
        if (lnp_put(lnp_cur, 1) == 2) {
            ui_message("SAVE FAILED");
            ui.force = 1;
            return;
        }
        if (gm)                                          /* (2.3.2, Auditor L2 / QA M-2: an emptied GRID does not stop */
            lnp_groove_put(lnp_drum_grv());              /* the bank's save; SHOW plays and names what was saved, its
                                                          * groove back on the GRID, said first and longer. QA M-4: the
                                                          * GRID only, not lnp_load_now: presets edited, knobs kept) */
        lnp_gen++;
        lnp_show_enter();
        if (gm) {
            lnp_say2("EMPTY GRID NOT SAVED", "SAVED - SHOW");
            ui.msg_t = UI_ARM_T;
        } else if (lnp_kit_dirty()) {
            lnp_say2("SAVED - SHOW", "KIT NOT SAVED");
        } else {
            ui_message("SAVED - SHOW");
        }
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
UI_SMALL static int lnp_msg_has(const char *w)          /* the message shown says w */
{
    uint32_t i, j;
    if (!ui.msg_t)
        return 0;
    for (i = 0; ui.msg[i]; i++) {
        for (j = 0; w[j] && ui.msg[i + j] == w[j]; j++)
            ;
        if (!w[j])
            return 1;
    }
    return 0;
}
/* (2.4, QA B-3) a notice of what was not kept (EMPTY GRID NOT SAVED, PRESET NOT STORED, ...) is not covered by a
 * STAGE knob's value: the value is turned, its bar shows it; a question (AGAIN) is not held */
UI_SMALL static int lnp_msg_loss(void)
{
    return (lnp_msg_has("NOT SAVED") || lnp_msg_has("NOT STORED")) && !lnp_msg_has("AGAIN");
}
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
        if (!lnp_show) {                                 /* (kept with the set; in Show, nothing written; 2.5, QA Web */
            lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & 0x83u) | (uint32_t)lnp_pfx << 2);   /* S-7: nor kept, */
            lnp_set_touch();                             /* lnp_show_exit) */
        }
        if (lnp_pon)
            punch.req = (int8_t)lnp_pfx;                 /* (held: the new one at once) */
        str_cpy(b, "PUNCH ", sizeof b);
        str_cpy(b + 6, PUNCH_NAME[lnp_pfx], sizeof b - 6);
    }
    str_cpy(b + str_len(b), u, 3);
    if (!lnp_msg_loss())
        ui_message(b);
    ui.force = 1;
}

UI_SMALL static int lnp_shf_line(void)                   /* the message up is the shift's ("DRUMS n  PRESET n") */
{
    return ui.msg[0] == 'D' && ui.msg[1] == 'R' && ui.msg[2] == 'U' && ui.msg[5] == ' ' && ui.msg[6] >= '0' && ui.msg[6] <= '9';
}
UI_SMALL static void lnp_shf_off(void)
{
    if (lnp_shf_t) {
        lnp_shf_bpm = 1;
        lnp_shf_snd = lnp_shf_k3, lnp_shf_k3 = 0;        /* (the drums' volume was turned: K3 by habit goes on) */
        lnp_shf_vt = fm1_ms | 1u;                        /* (from here: over at) */
        if (ui.msg_t && lnp_shf_line())  /* (its line as long as the shift, no longer) */
            ui.msg_t = 0, ui.force = 1;
    }
    lnp_shf_t = 0;
}
UI_SMALL static int lnp_shf_on(void)
{
    if (lnp_shf_t && (int32_t)(lnp_shf_t - fm1_ms) <= 0 && !(fm1_in.buttons & (1u << panel.btn[B_SAVE])))
        lnp_shf_off();                                   /* (SAVE held: on while it is) */
    return lnp_shf_t != 0u;
}
UI_SMALL static void lnp_shf_say(void)                    /* the two volumes, 0..100 */
{
    char b[24];
    int32_t sv, d = lnp_vol_get(1, &sv), v = lnp_vol_get(0, &sv);
    str_cpy(b, "DRUMS ", sizeof b);
    fmt_int(b + str_len(b), d < 0 ? 0 : d * 100 / 127);
    str_cpy(b + str_len(b), "  PRESET ", sizeof b - str_len(b));
    if (v < 0)
        str_cpy(b + str_len(b), "--", sizeof b - str_len(b));
    else
        fmt_int(b + str_len(b), v * 100 / 127);
    ui_message(b);
}
/* ui_input in Show: the buttons pressed (matrix bits), HOME's tap; the STAGE's knobs and wheels; SAVE the shift */
UI_SMALL static void lnp_show_input(uint32_t pressed, uint32_t home)
{
    uint32_t id, k, locked = 0, sh;
    lnp_show_btn_off();
    lnp_vol_sync();
    sh = (uint32_t)lnp_shf_on();
    if (sh && ui.msg_t && lnp_shf_line())
        ui.msg_t = UI_MSG_T;                             /* (UX: the shift's line while it is on) */
    for (k = 0; k < NE; k++) {
        int32_t st = panel_enc(k);
        if (!st)
            continue;
        if (sh && (k == EN_ALGO || k == EN_SELECT)) {    /* (2.7, Jim 2026-12-23: DRUMS VOL, PRESET VOL; 12-25: under */
            if (!lnp_vol_knob(k == EN_SELECT, accel(k, st, 127)))   /* the shift, K3 the drums', K4 the preset's) */
                locked = 1;
            else if (!lnp_show_list)
                lnp_shf_say();                           /* (UX: the two values as they are now; HOME's list: the one turned) */
            lnp_shf_t = (fm1_ms + LNP_SH_TURN) | 1u;
            if (k == EN_SELECT)
                lnp_shf_k3 = 1;
            continue;
        }
        if (sh)                                          /* (any other control: the shift over) */
            lnp_shf_off(), sh = 0;
        if (k >= EN_K1 && k <= EN_K4 && !lnp_show_list)
            lnp_stage_knob(k - EN_K1, st);
        else if (k == EN_ALGO) {                         /* (2.0: the tempo; momentary, as a tempo tapped) */
            if (lnp_shf_bpm)
                lnp_shf_bpm = 0, ui.bpm_t = 40, ui.force = 1;   /* (shown, not moved: turned out of habit after a volume) */
            else
                lnp_tempo_step(accel(EN_ALGO, st, 200));
        } else if (k == EN_SELECT && !lnp_show_list && lnp_shf_snd && (fm1_ms | 1u) - lnp_shf_vt < LNP_SH_LOOK) {
            lnp_shf_snd = 0;                             /* (QA CT-1: the shift just over, the drums' volume still being
                                                          * turned: the preset that sounds stays, its list is shown) */
            lnp_sound_look();
            ui.force = 1;
        } else if (k == EN_SELECT && !lnp_show_list) {
            lnp_shf_snd = 0;
            lnp_sound_knob(st);                          /* (2.0, Jim) the song's sounds; nothing saved (D3: every detent;
                                                          * 2.0.1: the list shown while searching) */
            ui.force = 1;
        } else if (k == EN_PRESET) {
            if (lnp_cur == LNP_NONE || !lnp_shf_bk || fm1_ms - lnp_shf_bk >= LNP_SH_LOOK) {
                char nm[16];                             /* the first detent: which bank is on */
                if (lnp_cur == LNP_NONE)
                    ui_message("NO BANK");
                else
                    lnp_name(lnp_cur, nm), ui_say("BANK ", nm);
            } else if (fm1_ms - lnp_shf_bw >= 150u) {     /* (a bank a detent, one each 150 ms: lnp_bank_wheel) */
                lnp_shf_bw = fm1_ms;
                lnp_song_dir(st > 0 ? 1 : -1);
                lnp_show_list = 0;
                ui.force = 1;
            }
            lnp_shf_bk = fm1_ms | 1u;
        } else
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
        if (b != B_SAVE && sh)
            lnp_shf_off(), sh = 0;
        switch (b) {
        case B_SAVE:                                     /* (2.7) the shift, one action; again: off */
            if (sh)
                lnp_shf_off();
            else {
                lnp_shf_t = (fm1_ms + LNP_SH_IDLE) | 1u;
                lnp_shf_bpm = 0, lnp_shf_snd = 0, lnp_shf_vt = 0, lnp_shf_k3 = 0;
                lnp_shf_say();
            }
            break;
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
            lnp_groove_long(gq, e, 9u);              /* (2.4, UX: "u1 rock") */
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
    lnp_pdr = 0;
    lnp_spk = 0;
    lnp_newnm = 0;
    lnp_fk = 0xFFu;                                      /* (the knob's view: the page's 2 x 2 again) */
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
/* (2.3, UX D6) the drums opened by SEQ from a preset's page: that page + 1 (0: not), and its own way back then (lnp_ret,
 * lnp_from_stg, lnp_fx_back; lnp_uedit), given back when HOME returns to it */
static uint8_t lnp_dpre, lnp_dpre_r[3];
static uint16_t lnp_dpre_ue;
static void lnp_drums_back(void);                       /* (lnp_play.c) */
static void lnp_drums_open(uint32_t page);              /* (lnp_play.c) */
/* (2.2, Jim on the Elite) the lists' level (BANK PRESETS, BANKS, ALL PRESETS, BANK ORDER) from STAGE: always on BANK
 * PRESETS, its cursor on the preset playing (lnp_place; no page remembered, 2.1's lnp_lists_pg gone); BANKS and BANK
 * ORDER on the bank loaded; ALL PRESETS, reached by the banks' wheel, on the sound the keys play, every type and engine
 * (as EDIT held did, 1.0) */
UI_SMALL static void lnp_open_lists(void)
{
    int32_t i = lnp_at(lnp_cur, lnp_spos);
    if (i >= 0)
        lnp_pos = (uint8_t)i;                            /* (the cursor on the bank loaded, its place if twice) */
    if (lnp_cur != LNP_NONE)
        lnp_slot = lnp_cur;
    if (lnp_stage) {
        lnp_ldest = 0xFFFFu;
        lnp_lconf = 0;
        lnp_lib_pos = 0, lnp_lib_eng = 0, lnp_btype = 0;
    }
    if (lnp_place < LNP_SNDS)
        lnp_snd_sel = lnp_place;                         /* (the preset playing) */
    lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;             /* (2.3) STAGE's "SAVE: BANK PRESETS" taken: gone for good (it
                                                          * waited for ALL PRESETS, a wheel further); with the set's next
                                                          * write, none of its own */
    lnp_open_graph(lnp_parts_on ? GR_LLIB : GR_LSND);   /* (the parts shown, a test's only: SOUNDS below PARTS as
                                                          * before, the lists BANKS 1/3, ALL PRESETS, BANK ORDER) */
}
static char lnp_nm_mk[13];                               /* (2.3) NEW BANK's name as made (lnp_level_down, lnp_home_tap) */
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
            if (lnp_audio_busy()) {                      /* (2.3, Auditor L2 of 2.2: COUNT IN, WAIT 1 too) */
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
                lnp_nm_sync();                           /* (2.3, QA M5: its name as made, for HOME) */
                memcpy(lnp_nm_mk, lnp_nm, sizeof lnp_nm_mk);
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
        lnp_nsv_src = LNP_NS_BTN(panel.btn[B_SAVE]);    /* (2.1, S21-10: SAVE again, on the same row, answers) */
        if (k != lnp_cur && lnp_nsv_hold(g == GR_LSET ? lnp_pos : 0x8000u | k))   /* (1.4.4, QF-04: rehearsal, NOT */
            return;                                      /* SAVED: SAVE again goes) */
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
        if (k == lnp_cur && g == GR_LSET)
            ui_message("BANK LOADED");                   /* (2.3.1, QA L231-5: BANK ORDER's LOAD on the bank loaded:
                                                          * said, not silent) */
        lnp_want = LNP_NONE;
        ui.force = 1;
        if (g == GR_LSET)                                /* (2.1, Jim 2026-12-18) BANK LIST: SAVE is LOAD, the list stays */
            return;
        if (lnp_place < LNP_SNDS)                        /* BANKS: SAVE opens the bank's pages (2.2, Jim: BANK first; */
            lnp_snd_sel = lnp_place;                     /* BANK PRESETS is the lists'; the parts shown: SONG) */
        lnp_open_graph(GR_LSONG);
    } else if (g == GR_LNAME && lnp_newnm) {            /* (1.2.3, Jim 2026-12-12: making a song is not opening it) the new
                                                         * song named: saved, the setlist again, on it */
        lnp_newnm = 0;
        if (lnp_audio_busy() && lnp_hdr_t0)              /* (2.3: COUNT IN, WAIT 1 too: lnp_poll saves it stopped) */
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
    } else if (g == GR_LSCN2) {                          /* PART DRUMS: GROOVE, on the bank's drums (2.3, UX D6: HOME
                                                         * back here, to DRUMS 3/5, where they were opened) */
        k = ui.page + 1u;
        lnp_drums_open(0);
        lnp_ret = (uint8_t)k, lnp_from_stg = 0, lnp_dpre = 0;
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
        if (lnp_leave_held(n))                           /* (2.7.x: over an edit: said first) */
            return;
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
/* SAVE tapped: into what is on the screen (a level down). STAGE: the lists (2.2: always BANK PRESETS); BANK PRESETS:
 * the marked preset's EDIT pages; TRACKS (MIX, the bank's level): BANK PRESETS; a bank's page: a level down (BANK,
 * NAME, LAYER: BANK PRESETS, as 2.1's PLACES); a preset's page (no level below): how to save */
/* SAVE held 1 s, stopped, a bank loaded (2.3.1, Jim; UX guardado-2.3.1): what is on the screen saved, said what and
 * where. A preset's own pages, its sound edited: the preset, then the bank (lnp_preset_save). Elsewhere the bank, the
 * GRID edited with it (its groove into a USER first, 2.3 UX D3; a USER groove other banks play: asked first, 0xCA);
 * a preset edited left out: said after BANK SAVED. Also SAVE tapped over its question (lnp_save_tap) */
#define LNP_ARM_GSAVE 0xCAu
static void lnp_save_bank(void);
UI_SMALL static void lnp_save_held(void)                /* (2.5: a kit edited with it. The bank first: its questions
                                                          * before anything is written, UX; said the kit first) */
{
    char kt[24], m[24];
    int r;
    if (ST_FOREIGN) {                                    /* (2.7.2, UX: another edition's data kept: never SAVED) */
        ui_message("KEPT: NOTHING IS SAVED");
        ui.msg_t = 255;
        return;
    }
    if (lnp_kin() && lnp_kpg == LNP_KP_NAME && !lnp_kit_name_done())
        return;                                          /* (UX K2: the name written taken first; empty: said) */
    if (lnp_on_preset_page()) {                          /* (2.7.x, Jim: a preset's page: it, neither the bank nor a kit) */
        lnp_sh_keep = 1;
        if (lnp_preset_save())
            return;
    }
    if (!((ui.arm == LNP_ARM_PSAVE || ui.arm == LNP_ARM_GSAVE) && lnp_sarm_is(ui.arm)) && lnp_kit_leaves(1))
        return;                                          /* (STORE's yes: LEAVES? was answered before it) */
    lnp_save_bank();
    if (ui.arm)                                          /* (STORE ... IN n BANKS: the kit with its yes) */
        return;
    r = lnp_kit_store(kt, sizeof kt);
    if (!r)
        return;
    if (r < 0)
        str_cpy(kt, "KIT SAVE FAILED", sizeof kt);
    if (r > 0 && !memcmp(ui.msg, "GRV USER ", 9)) {      /* (GRV USER 1 + BANK SAVED) */
        lnp_say2("KIT + GROOVE SAVED", "BANK SAVED");
        return;
    }
    if (lnp_mq2[0] && !str_eq(ui.msg, "BANK SAVED") && r > 0)
        return;                                          /* (the bank says two things of its own: they stay) */
    str_cpy(m, lnp_mq2[0] && r > 0 ? lnp_mq2 : ui.msg, sizeof m);
    lnp_say2(kt, m);
}
UI_SMALL static void lnp_save_bank(void)
{
    const char *gm = 0;
    uint32_t u = 0, g, o, hd;
    lnp_sh_keep = 1;                                     /* (2.3.2: its message kept while SAVE is down, lnp_mq_poll) */
    if (lnp_preset_save())
        return;
    if (lnp_bun_new()) {                                 /* (2.4: ALL PRESETS' NEW row, edited: it, as its SAVE) */
        lnp_brw_act(LA_SAVE);
        return;
    }
    g = lnp_drum_grv();
    if (lnp_grv_edited() && g > LNP_NGROOVE && (o = lnp_ugr_in(g - LNP_NGROOVE - 1u, lnp_cur)) != 0u &&
        !lnp_sarm_is(LNP_ARM_GSAVE)) {                       /* (C2: a USER groove other banks play: "STORE USER 1 IN 3
                                                          * BANKS", SAVE again stores it) */
        char m[28];
        str_cpy(m, "STORE USER 1 IN ", sizeof m);
        m[11] = (char)('0' + (g - LNP_NGROOVE) % 10u);
        fmt_int(m + 16, (int32_t)o + 1);
        str_cpy(m + str_len(m), " BANKS", sizeof m - str_len(m));
        lnp_sarm(LNP_ARM_GSAVE);
        lnp_say_saved(m);
        ui.msg_t = UI_ARM_T;
        return;
    }
    ui.arm = 0, ui.arm_t = 0;
    if (lnp_grv_edited())                                /* (2.3, UX D3: the GRID edited: its groove into a USER, the */
        gm = lnp_grv_keep(&u);                           /* bank on it, then the bank; no USER free: said, not stored) */
    if (gm && lnp_grv_noroom(gm)) {                      /* (2.3.1, the coordinator: no room for the groove, the bank */
        if (str_eq(gm, "NO FREE USER GROOVE"))           /* not saved either, as a preset's NO FREE USER PRESET; the */
            lnp_say2(gm, "CLEAR ONE IN GROOVE");         /* GRID's edit kept, NOT SAVED as before) */
        else
            ui_message(gm);
        return;
    }
    hd = (uint32_t)lnp_bun_save();                       /* (2.4, QA Web G-1: ALL PRESETS: only heard, not stored) */
    if (lnp_put(lnp_cur, 1) != 0) {
        ui_message("SAVE FAILED");
        return;
    }
    lnp_set_save();
    if (gm) {
        lnp_say_saved(gm);
    } else if (!str_eq(lnp_saved_msg(), "BANK SAVED")) {
        lnp_say2("BANK SAVED", lnp_pend_name());     /* (A: was SAVED: PRESET UNSTORED; not UX's PRESET EDIT: NOT
                                                          * STORED: the SMK names EDIT as its button, BT) */
    } else if (hd) {
        lnp_say2("BANK SAVED", "PREVIEW NOT IN THE BANK");
    } else if (u) {
        char m[24];                                      /* (23 letters, ui.msg's room) */
        str_cpy(m, "GRV USER 1 + BANK SAVED", sizeof m);
        m[9] = (char)('0' + u % 10u);
        lnp_say_saved(m);
    } else if (lnp_mu_said) {                            /* (2.6, UX: GROOVE: its mute with it) */
        lnp_say2("BANK SAVED", lnp_mu_said == 2u ? "IT STARTS DRUMS MUTED" : "IT STARTS DRUMS ON");
    } else {
        lnp_say_saved("BANK SAVED");
    }
}
/* (2.4, Jim: one rule, the bank's things saved by themselves, as SONG / NAME) the GRID edited, stopped, 1.5 s
 * untouched: its groove stored as SAVE held stores it (its own USER, or a factory one's first free USER), the set
 * then saved by itself (lnp_grv_store: lnp_set_touch). Left NOT SAVED, SAVE held asking or saying as before: a USER
 * other banks play, no USER free, no hit; a failed write not tried again until the GRID changes. 1.5 s after any
 * control, none held */
static uint32_t lnp_ga_h, lnp_ga_t, lnp_ga_c;            /* (lnp_ga_x: lnp_pages.c) */
#define LNP_GA_WAIT 5000u                                /* (Auditor M5: the grid written 5 s after its last edit, not at
                                                          * every 1.5 s pause: fewer erase cycles of OBJ_PATS) */
UI_SMALL static void lnp_grv_auto(void)
{
    uint32_t g, h, u = 0;
    const char *gm;
    if (lnp_asoff || lnp_cur == LNP_NONE || lnp_show || lnp_ask || lnp_kq || lnp_cue != LNP_NONE || ui.arm || fm1_ms - lnp_ga_c < 100u ||
        LNP_ED_STAGING())                                /* (2.5, Auditor L-2: the editor's transfer first, not cut) */
        return;
    lnp_ga_c = fm1_ms;
    if (!lnp_grv_edited()) {
        lnp_ga_h = 0;
        return;
    }
    h = lnp_drum_hash();
    if (h != lnp_ga_h) {                                 /* (each edit: LNP_GA_WAIT again) */
        lnp_ga_h = h, lnp_ga_t = fm1_ms;
        return;
    }
    if (h == lnp_ga_x || fm1_ms - lnp_ga_t <= LNP_GA_WAIT || fm1_ms - ui_input_ms <= 1500u ||
        (fm1_in.buttons & ((1u << FM1_NBTN) - 1u)) || lnp_audio_busy() || !AUDIO_OUT_QUIET() ||   /* (no control touched,
                                                          * none held: SAVE held says its own) */
        (lnp_bg && (fm1_ms - ui_input_ms < LNP_BG_IDLE || !audio_quiet())) || !lnp_grid_hits())
        return;
    g = lnp_drum_grv();
    if (g > LNP_NGROOVE && lnp_ugr_in(g - LNP_NGROOVE - 1u, lnp_cur)) {
        lnp_ga_x = h;                                    /* (QA M-3: what keeps it NOT SAVED said once) */
        ui_message("NOT SAVED: SHARED USER");
        return;
    }
    lnp_ga_reuse = 1;
    gm = lnp_grv_keep(&u);
    lnp_ga_reuse = 0;
    if (gm) {
        lnp_ga_x = h;                                    /* (no USER free, a failed write: said once, NOT SAVED) */
        if (!str_eq(gm, "NO DRUM HITS"))
            ui_message(gm);
        return;
    }
    lnp_set_save();                                      /* (QA G-1: the bank naming its USER written with it, before
                                                          * AUTO SAVED is said, as SAVE held) */
    {                                                    /* (2.4, Jim: each one said; its USER, a factory one's too) */
        char m[24];
        str_cpy(m, "AUTO SAVED: GRV USER 1", sizeof m);
        m[21] = (char)('0' + u % 10u);
        ui_message(m);
        ui.msg_t = lnp_msg_dur(ui.msg);                  /* (QA B-1: a USER's number, 2.5 s) */
    }
}
UI_SMALL static int lnp_save_tap(void)
{
    if ((ui.arm == LNP_ARM_PSAVE || ui.arm == LNP_ARM_GSAVE) && lnp_cur != LNP_NONE &&
        !lnp_sarm_is(ui.arm))                            /* (2.3.1, Auditor L1: asked elsewhere: no more, SAVE is SAVE) */
        ui.arm = 0, ui.arm_t = 0;
    if ((ui.arm == LNP_ARM_PSAVE || ui.arm == LNP_ARM_GSAVE) && lnp_cur != LNP_NONE) {   /* (2.3.1: the store's
                                                          * question, SAVE again its yes) */
        if (lnp_audio_busy()) {
            ui.arm = 0;
            ui_message("STOP TO SAVE");
        } else {
            lnp_save_held();
        }
        return 1;
    }
    if (lnp_stage && lnp_cur == LNP_NONE) {            /* no song (an empty unit): the picker on NEW SONG (1.2.1; before,
                                                         * a new one at once, Jim O8) */
        lnp_open_graph(GR_LSET);
        lnp_pick_open(0xFFu);
    } else if (lnp_stage) {
        lnp_open_lists();                                /* (2.2, Jim: "SAVE: BANK PRESETS", always) */
    } else if (ui.home || cur_page()->scope == SC_TRK) {
        lnp_level_down(GR_LSONG);                        /* (2.1: PLACES; 2.2: BANK PRESETS) */
    } else if (lnp_kit_save_tap()) {                    /* (2.5: KIT 3/4, a user's kit) */
    } else if (lnp_drum_rst()) {                        /* (2.3, UX K4: DRUM 4/4's RESET) */
    } else if (lnp_act_do()) {                          /* a page with actions: KNOB 4's (ENTER: a level down) */
    } else if (cur_page()->fam == FAM_SAVE) {
        lnp_level_down(cur_page()->graph);
    } else {
        ui_message(lnp_in_glo() ? "GLO SAVES ITSELF" : "HOLD SAVE TO SAVE");   /* (2.3, UX's GLO review 5.3 A: GLO's
                                                         * settings are kept as turned; SAVE held there saves nothing) */
    }
    return 1;
}
/* HOME tapped: a level up the tree (Jim, 2026-12-04; 2.1, Jim 2026-12-18, the presets first; 2.2, Jim on the Elite):
 *   STAGE > the lists (BANK PRESETS, BANKS, ALL PRESETS, BANK ORDER) > the bank's pages (BANK, NAME, DRUMS, LAYER,
 *   MIX), whose HOME is BANKS (SAVE there opened them) [> PARTS, the parts shown]; GLO (the unit's settings) > STAGE.
 *   STAGE is the top. A preset's pages (EDIT, ENV, LFO, FX, SEL, ARP) and the drums' (GROOVE, GRID, KIT, DRUM): back
 *   where their button opened them (lnp_ret, lnp_from_stg), else BANK PRESETS (the drums: the bank's DRUMS) */
UI_SMALL static void lnp_home_tap(void)
{
    uint32_t lv = ui.home || lnp_stage ? 0u : lnp_level(cur_page()), n, fs = lnp_from_stg, ue = lnp_uedit, fb = lnp_fx_back,
             rt = lnp_ret, sub = !lnp_stage && lnp_ret_sub() && cur_fam() != FAM_GLO, dp = lnp_dpre,
             dr = !lnp_stage && !ui.menu && (on_drum_page() || (!ui.home && cur_page()->graph == GR_LGRV));
    if (lnp_kit_home())                                  /* (2.5: in a user's kit) */
        return;
    ui.force = 1;
    lnp_disarm();                                        /* (1.4.3, QA QW-E2: HOME is no to a question armed) */
    lnp_uedit = 0;
    if (lnp_newnm && !lnp_stage && !ui.home && !ui.menu && cur_page()->graph == GR_LNAME && lnp_cur != LNP_NONE) {
        lnp_newnm = 0;                                   /* (2.3, QA M5 on 2.2: NEW BANK named half way, HOME: the bank
                                                          * stays, made by SAVE, with the name it was made with, as
                                                          * USER's NAME (NAME NOT SAVED); back to BANK ORDER, where
                                                          * NEW BANK was asked, as NAME's SAVE goes) */
        lnp_nm_sync();
        if (memcmp(lnp_nm, lnp_nm_mk, 12)) {
            memcpy(lnp_nm, lnp_nm_mk, sizeof lnp_nm_mk);
            lnp_hdr_touch();                             /* (written as NAME's letters are, lnp_poll; maybe already) */
        }
        lnp_nm_pos = 0;
        lnp_open_graph(GR_LSET);
        ui_message("NAME NOT SAVED");
        return;
    }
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
        lnp_msg_once = "NOT PUT IN BANK", lnp_msg_once_new = 1;   /* (2.2, UX: gone with the next control,
                                                         * lnp_msg_poll) */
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
    if (lnp_pdr && sub && !dr && !ui.menu) {             /* (2.3, QA VIBE V23-04, UX: a preset's page opened from the */
        uint32_t i = lnp_pdr - 1u;                       /* drums: back on that drums' page, where they go back kept) */
        lnp_pdr = 0;
        lnp_drums_open(i);
        lnp_ret = lnp_pdr_r[0], lnp_from_stg = lnp_pdr_r[1];
        return;
    }
    lnp_pdr = 0;
    lnp_from_stg = 0;
    lnp_ret = 0;
    lnp_dpre = 0;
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
        if (rt == LNP_RET_MIX) {                         /* (2.1, Jim 2026-12-18) where their button opened them: a list, */
            go_home();                                   /* a bank's page, MIX, GLO */
        } else {
            dp = dr && dp == rt;                         /* (2.3, UX D6: the drums opened from a preset's page: back */
            if (dp && is_drum(TSEL))                     /* there, on the sound, its own way back kept) */
                lnp_drums_back();
            lnp_lib_back = 1, lnp_open_idx(rt - 1u);     /* (N21-03: BANKS on the row it was left on) */
            if (dp)
                lnp_ret = lnp_dpre_r[0], lnp_from_stg = lnp_dpre_r[1], lnp_fx_back = lnp_dpre_r[2], lnp_uedit = lnp_dpre_ue;
        }
    } else if (dr) {                                     /* (2.3, UX D6) the drums, where they were opened not known (the
                                                         * menu): STAGE, never the bank's DRUMS 3/5 unasked */
        if (on_drum_page())
            lnp_open_graph(GR_LSND);
        lnp_stage = 1;
    } else if (lv == 3u) {                               /* the part's level: its song */
        lnp_open_graph(GR_LSONG);
    } else if (lv == 1u || cur_fam() == FAM_GLO) {      /* the lists' level, GLO: the top (2.1: PRESETS too, nothing */
        lnp_stage = 1;                                   /* changed: lnp_bun_back above) */
    } else if (lv == 2u || ui.home || cur_page()->scope == SC_TRK) {   /* the bank's level (MIX: TRACKS too) */
        lnp_open_graph(GR_LLIB);                         /* (2.2, Jim: BANKS, where SAVE opened them, on the bank) */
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
 *   elsewhere    the pages (2.5, Jim 2026-12-22: SELECT turns the pages on every screen that has more than one: a preset's,
 *                a bank's, the drums', a kit's, GLO's; 2.1 to 2.4 only on the lists, PRESETS on the others)
 * GLO (2.3): PRESETS and ALGORITHM too. A layer held: nothing. Show: lnp_show_input (unchanged) */
/* (2.1, the coordinator 2026-12-18, final) THE LISTS' WHEELS, the one place they are decided. On the lists (2.2: four,
 * BANK PRESETS 1/4, BANKS 2/4, ALL PRESETS 3/4, BANK ORDER 4/4; not on STAGE, HOME or the menu):
 *   the presets' wheel (role EN_SELECT: the FM-1's printed PRESETS, the SMK-37's K3)  the ROWS, KNOB 1's steps
 *                (PRESETS: each row heard, as KNOB 1; PUT IN BANK's places, ADD's picker too)
 *   the banks' wheel (role EN_PRESET: the FM-1's printed SELECT, the SMK-37's K2), and the SMK's < >   the PAGES
 *                PRESETS / BANKS / BANK LIST (lnp_page_step: out of PRESETS the preset given back, no wrap)
 * LNP_LISTS_SWAP 0 puts them back as 2.1 had them first (the pages' wheel the pages, the levels' wheel the rows).
 * Everywhere else (2.5, Jim) the banks' wheel walks the pages too, the presets' wheel nothing (STAGE: the preset) */
#ifndef LNP_LISTS_SWAP
#define LNP_LISTS_SWAP 1
#endif
UI_SMALL static int lnp_on_lists(void)                  /* 1: one of the lists is shown (rehearsal) */
{
    const page_t *pg = cur_page();
    return !LNP_SEQ_UI && !lnp_stage && !lnp_show && !ui.home && !ui.menu && pg->fam == FAM_SAVE && lnp_level(pg) == 1u;
}
UI_SMALL static uint32_t lnp_lists_pages_role(void)     /* the role whose steps walk the pages here (the SMK's < >) */
{
    return lnp_show || (LNP_LISTS_SWAP && !lnp_stage) ? EN_PRESET : EN_SELECT;   /* (STAGE, BUTTON MAP's < > PAGES: the
                                                          * preset, as before; the bank is SONGS'. 2.7, QA S27-09: in SHOW
                                                          * the preset is EN_PRESET's, EN_SELECT there the preset's volume) */
}
UI_SMALL static int lnp_lists_wheel(uint32_t role, int32_t s)   /* role turned s on a list: 1 done here */
{
    if (!s || !lnp_on_lists())
        return 0;
    if ((role == EN_SELECT) == !LNP_LISTS_SWAP)
        return lnp_pon_on() || lnp_spk ? 1 : lnp_page_step(s);   /* (2.6, UX: nor ADD TO LIST's picker) */
                                                              /* (the pages; 2.1, UX: not out of PUT IN BANK's places, which
                                                          * left for BANKS unsaid: there nothing, HOME is the way back) */
    fm1_irq_off();                                       /* (the rows: KNOB 1's steps this pass, as the remote's, */
    lnp_rmt_steps(EN_K1, s);                             /* lnp_rmt_steps) */
    fm1_irq_on();
    lnp_touched &= (uint8_t)~(1u << role);               /* (2.3, QA MU-01: KNOB 1 for NOT SAVED's question too, which
                                                          * its steps ask and answer: lnp_pv_held) */
    return 1;
}
#define LNP_BW_MS 150u                                   /* (a bank a detent, at most one each 150 ms: the load's time) */
#define LNP_BW_REST 400u
static uint32_t lnp_bw_t, lnp_bw_at;                     /* the last detent; the last bank asked for */
static uint8_t lnp_bw_ask;                               /* NOT SAVED asked by the knob: the answer after a rest */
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
    lnp_nsv_src = LNP_NS_KNOB(EN_PRESET);               /* (2.1, S21-11: only the wheel answers its question) */
    lnp_step(s > 0 ? 1 : -1);
    if (lnp_nsv != q && lnp_nsv)
        lnp_bw_ask = 1;                                  /* (lnp_nsv_hold asked now: "NOT SAVED: AGAIN TO GO") */
    lnp_show_list = 0;
    ui.force = 1;
}
/* (2.1, QA N21-01, the coordinator) NOT SAVED is a question as ui.arm's: any other control is a no, the question's
 * text gone with it; only the control that asked answers (2.1, S21-10 / S21-11: whichever asked, lnp_nsv_touch). The
 * knobs turned this pass here (lnp_touched); a button, a key, a pad, a fader at once (lnp_ui.c lnp_on_touch); a pedal,
 * a PC as read (lnp_midi.c). Its 2 s as before (lnp_nsv_hold). lnp_poll, after the input */
UI_SMALL static void lnp_bw_poll(void)
{
    uint32_t t = lnp_touched & 0x7Fu, r;
    lnp_touched = 0;
    lnp_nsv_src = 0;                                     /* (a control says it just before it asks) */
    for (r = 0; t && r < 7u; r++)
        if ((t >> r) & 1u)
            lnp_nsv_touch(LNP_NS_KNOB(r));
    lnp_lv_id = 0;
    if (!lnp_nsv)
        lnp_bw_ask = 0;
}
UI_SMALL static void lnp_lvl_wheel(void)
{
    int32_t s;
    if (LNP_SEQ_UI || ui.menu)
        return;
    s = panel_enc(EN_PRESET);
    enc_hold |= 1u << EN_PRESET;                         /* (1.2.3, Jim on the Elite: K2 changed DRUM KIT's kit) its one
                                                          * reader this pass: a detent counted after this read never
                                                          * reaches a page's own (the kit, HOME's presets) */
    if (!s || ui.hold_kind || layer_now() != LY_PLAY)   /* (a layer held: dropped, never the page's kit) */
        return;
    if (lnp_stage) {
        lnp_bank_wheel(s);
    } else if (!lnp_lists_wheel(EN_PRESET, s) && !lnp_drum_sib(s)) {   /* (the lists: the pages, LNP_LISTS_SWAP) */
        lnp_page_step(s);                                /* (2.5, Jim: every page's; 2.3: GLO's) */
    }
}
/* (2.5, Jim, UX's table ruedas-pantalla-por-pantalla) PRESETS (role EN_SELECT) off STAGE: the lists' rows; GLO's pages
 * as before; elsewhere nothing changes under it, and where the page has siblings it says once a turn which knob turns
 * them (2.1 to 2.4 it was this one) */
UI_SMALL static uint32_t lnp_pages_n(void)              /* how many pages the footer counts here (0: a kit's NAME) */
{
    char ti[20];
    uint32_t n, k = page_pos(&n);
    ti[0] = 0;
    lnp_foot_title(cur_page(), ti, &k, &n);
    return n;
}
UI_SMALL static void lnp_prst_wheel(int32_t s)
{
    static uint32_t t0;
    uint32_t rest = fm1_ms - t0 >= LNP_BW_REST;
    if (lnp_lists_wheel(EN_SELECT, s))
        return;
    if (lnp_in_glo()) {
        lnp_page_step(s);
        return;
    }
    (void)t0, (void)rest;
    if (!ui.menu && !ui.hold_kind && !lnp_drum_sib(s)) { /* (2.7, Jim 12-25, UX: the row of controls, then the next page: a */
        lnp_step_row = 1;                                /* page is a row of four, so the pages too: a row a detent, the
                                                          * banks' wheel a screen. 2.5 to 2.6.2 it only said "PAGES: SELECT") */
        lnp_page_step(s);
        lnp_step_row = 0;
    }
}
/* SEQ tapped: the drums' GROOVE; on the drums' pages the next one, round (2.3, UX D7: GROOVE, GRID, KIT, DRUM,
 * GROOVE, as FX, ENV, LFO walk theirs), where HOME goes back kept (D6). From a preset's page HOME comes back to it,
 * and from it where it would have gone (lnp_dpre) */
UI_SMALL static void lnp_seq_tap(void)
{
    uint8_t r, fs;
    if (lnp_kin()) {                                     /* (2.5, UX: in a user's kit, SOUND <-> MORE; HOME leaves) */
        if (lnp_kpg != LNP_KP_NAME)                      /* (NAME: nothing, as before; 2.7: the wheels reach it) */
            (void)lnp_kit_page(lnp_kpg == LNP_KP_SOUND ? 1 : -1);
        return;
    }
    if (!ui.home && !lnp_stage && !ui.menu && (on_drum_page() || cur_page()->graph == GR_LGRV)) {
        uint32_t i = lnp_drum_sib_at(), j = (i + 1u) % 4u;
        if (!LNP_DGRID && j == 1u)
            j = 2u;
        lnp_drum_go(i, j);
        return;
    }
    r = (uint8_t)lnp_ret_here(), fs = lnp_stage;         /* (2.1: HOME goes back where SEQ was tapped) */
    lnp_dpre = 0;
    lnp_pdr = 0;                                         /* (2.3: the drums opened again: their own way back) */
    if (!LNP_SEQ_UI && !lnp_stage && !ui.menu && !ui.home && lnp_ret_sub()) {   /* (a preset's page: there, not where */
        lnp_dpre = r = (uint8_t)(ui.page + 1u);          /* it came from; 2.2 fell on DRUMS 3/5) */
        lnp_dpre_r[0] = lnp_ret, lnp_dpre_r[1] = lnp_from_stg, lnp_dpre_r[2] = lnp_fx_back, lnp_dpre_ue = lnp_uedit;
    }
    lnp_drums_open(0);                                   /* (2.0.1, QA PUB-H-01 / BF-F-01: on the song's groove, as SONG's */
    lnp_ret = r, lnp_from_stg = fs;                      /* PART DRUMS and SELECT GRID -> GROOVE) */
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
    if (l == LY_SONG && d && !*used && !lnp_show) {      /* (2.7, Jim 12-25, UX: a knob turned with SAVE down: no save, and */
        uint32_t k;                                      /* the turn does nothing; SAVE let go and held again saves) */
        for (k = 0; k < NE; k++)
            if (panel_enc(k))
                *used = 1;
        if (*used)
            ui_message("SAVE CANCELLED");
    }
    if (l == LY_SONG && d && dt >= 1000u && !*used) {     /* SAVE held 1 s: the loaded song saved, its scenes too */
        *used = 1;
        lnp_sh_keep = 1;                                 /* (2.4, QA B-1: every answer kept while SAVE is down) */
        if (lnp_in_glo())
            ui_message("GLO SAVES ITSELF");              /* (2.3, UX's GLO review 5.3 A: not in GLO, a page that does not
                                                          * show the bank; was BANK SAVED there. Its tap not run either;
                                                          * 2.3.1, QA L231-3: said, as its tap) */
        else if (lnp_cur == LNP_NONE)
            ui_message("NO BANK: BANKS > SAVE");
        else if (lnp_audio_busy())                       /* (2.2, Auditor L-1: COUNT IN / WAIT 1 too) */
            ui_message("STOP TO SAVE");                  /* (robustness 2: a flash erase silences ~50 ms) */
        else
            lnp_save_held();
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
            ui_message("NO CHANGES TO SAVE");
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
    char tag[20], nm[13];                                /* (2.2: "BANK ORDER 32/32", 16 letters) */
    first = clamp(at - 2, 0, lnp_set.n > 10u ? (int32_t)lnp_set.n - 10 : 0);
    for (half = 0; half < 2; half++) {                    /* (two 120-row canvases; the last one ends with the footer) */
        cv_begin(240, 120, C_BLACK);
        if (!half)                                       /* (the pick, as on STAGE) */
            cv_text(cv_text(2 + lnp_pick_draw(0), 2, &FONT_S, "SHOW", RGB(255, 60, 60)) + 7, 2, &FONT_S, "BANK ORDER", C_GRAY);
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
            lng_nm = nm;
            cv_text(40, y, &FONT_S, nm, (int32_t)i == at ? C_WHITE : (int32_t)i == cq ? C_AMB : C_HI);
            lng_nm = 0;
            if ((int32_t)i == at)                        /* (by place: a song can be there twice) */
                cv_text(214, y, &FONT_S, "<", C_WHITE);
            if ((int32_t)i == cq)
                cv_text(200, y, &FONT_S, "NXT", C_AMB);
        }
        if (!lnp_set.n && !half)                         /* (2.1, QA F21-02 / M21-13: said, as the wheels say it) */
            cv_text(120 - (int32_t)text_w(&FONT_S, "THE LIST IS EMPTY") / 2, 22 + 17, &FONT_S, "THE LIST IS EMPTY", C_DIM);
        if (half) {                                     /* the footer, as every page's (Jim F2): the setlist, k/n */
            str_cpy(tag, "BANK ORDER ", sizeof tag);      /* (2.2, Jim: was BANK LIST) */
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
 * the factory banks (2.3: MYGIRLS, MYATUN, MYMILA), and again from GLO > INFO (KNOB 4 GUIDE). SAVE the next one, HOME out (again at the next power-on), the last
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
    cv_text(120 - (int32_t)text_w(&FONT_S, "SAVE: GOT IT   HOME: CLOSE") / 2, 84, &FONT_S, "SAVE: GOT IT   HOME: CLOSE", C_AMB);   /* (2.4:
                                                          * was LATER, the guide not shown again but on a new unit) */
    cv_blit(0, 120);
}
#endif
#if BOARD_SMK37 && FELUCCA_FLASH
/* (2.7.2, Jim 2026-12-27) the store holds another firmware's data (storage.c st_foreign): asked before anything is
 * erased. SAVE held 3 s: erased, and started again; HOME: kept, it plays and saves nothing until the next power-on asks */
static uint32_t lnp_fq_t __attribute__((section(".bss.lnp_tail")));
static uint32_t lnp_fq_at __attribute__((section(".bss.lnp_tail")));   /* on the screen since */
static uint8_t lnp_fq_was __attribute__((section(".bss.lnp_tail"))), lnp_fq_h __attribute__((section(".bss.lnp_tail")));
UI_SMALL static void lnp_fq_draw(void)
{
    uint32_t h = lnp_fq_t ? fm1_ms - lnp_fq_t : 0u;
    if (!lnp_fq_was) {
        lcd_fill(0, 0, 240, 240, C_BLACK);
        lnp_fq_was = 1, lnp_fq_h = 0, lnp_fq_at = fm1_ms;
    }
    cv_begin(240, 120, C_BLACK);
    lnp_gd_lines("OTHER DATA\nFOUND", 8, &FONT_L, 34, C_HI);
    lnp_gd_lines("SOUNDS OF ANOTHER EDITION\nNOTHING ERASED YET", 80, &FONT_S, 18, C_GRAY);
    cv_blit(0, 0);
    cv_begin(240, 120, C_BLACK);
    lnp_gd_lines("HOME: KEEP THEM\nPLAY WITHOUT SAVING", 12, &FONT_S, 18, C_AMB);   /* (UX: the safe way first) */
    lnp_gd_lines("HOLD SAVE 3S: ERASE THEM", 72, &FONT_S, 18, RGB(255, 60, 60));
    cv_rect(0, 96, (int32_t)((h < 3000u ? h : 3000u) * 240u / 3000u), 4, RGB(255, 60, 60));
    cv_blit(0, 120);
}
UI_SMALL static void lnp_fq_close(void)
{
    lnp_fq_t = 0, lnp_fq_was = 0;
    st_foreign = 2;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    lnp_stage_last = 0;
    ui.force = 1;
    ui_message("KEPT: NOTHING IS SAVED");
    ui.msg_t = 255;
}
UI_SMALL static void lnp_fq_input(uint32_t pressed, uint32_t home)
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
    if (!lnp_fq_was || fm1_ms - lnp_fq_at < 1000u)       /* (a button from the boot picture on is no answer: it closed the */
        pressed = 0;                                     /* question before anyone read it, 2026-12-28) */
    if (pressed & 1u << panel.btn[B_HOME])
        lnp_fq_h = 1;
    if (pressed & 1u << panel.btn[B_SAVE])
        lnp_fq_t = fm1_ms ? fm1_ms : 1u;
    if (!((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u))
        lnp_fq_t = 0;
    if (lnp_fq_t && fm1_ms - lnp_fq_t >= 3000u && !song.playing) {   /* (never over a transport: MIDI's clock) */
        if (st_take(1)) {
            lnp_fq_close();
            ui_message("ERASE FAILED");
            return;
        }
        LNP_REBOOT();                                    /* (the banks, the settings, USER: read as any power-on does) */
    } else if (home == BT_TAP && lnp_fq_h) {
        lnp_fq_close();
    }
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
