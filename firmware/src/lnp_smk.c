/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF on the M-Vave SMK-37 Pro (BOARD_SMK37): what its controls do beyond the FM-1's. The hardware layer is
 * Snoop37's (hal/smk_input.h); the keys, knobs and buttons behave as the FM-1's (panel.c). The PO's control map
 * (/smk37/mapa-controles-smk37-en-es.txt, Jim's decisions 2026-12-06):
 *   a  the button LEDs; away from STAGE the pads are the FM-1's 16 white keys F3..G5, lit in the track's colour
 *   b  on STAGE (REH and SHOW) the pads are the stage's: the top row the song's parts 1-8, the bottom row T1 T2 T3 DR,
 *      PUNCH and DROP while held, LATCH, END / the next song (SHOW); the pedal jack: NEXT PART, held 1 s in SHOW the
 *      next song
 *   c  the faders: 2 banks of 4, each assigned (GLO > FADERS), with pickup and a dead band
 *   d  KNOB BANK + FADER BANK: the pads STAGE -> PLAY (an instrument) -> SOUNDS (pad n the song's sound n, Jim 2026-12-08)
 * Next: the pressure (lnp_smk.c grows here). */

/* the screen's track colours (TE_COL), for the pads */
static const uint8_t LNP_SMK_PAL[NTRK][3] = {{40, 124, 255}, {30, 204, 112}, {255, 198, 24}, {255, 98, 26}};
#define LNP_SMK_TOP(p) ((p) < 8u)                        /* hardware pads 0..7: the top row, 8..15 the bottom */
enum { LNP_SP_PUNCH = 12, LNP_SP_DROP, LNP_SP_LATCH, LNP_SP_END };   /* the bottom row after T1 T2 T3 DR */
static uint8_t lnp_smk_stage;                            /* the pads now: 1 the stage's, 2 SOUNDS', 0 the UI's */
static uint16_t lnp_smk_held;                            /* stage pads held (hardware pad bits) */
static uint8_t lnp_smk_muted;                            /* tracks the pads muted in SHOW (given back after it) */

static void lnp_smk_dim(uint32_t p, const uint8_t *c, uint32_t sh)
{
    padled_set(p, (uint8_t)(c[0] >> sh), (uint8_t)(c[1] >> sh), (uint8_t)(c[2] >> sh));
}
static void lnp_smk_565(uint16_t v, uint8_t *c)          /* the screen's RGB565 -> the pads' RGB */
{
    c[0] = (uint8_t)((v >> 11) << 3), c[1] = (uint8_t)(((v >> 5) & 63u) << 2), c[2] = (uint8_t)((v & 31u) << 3);
}

/* the stage pads' lights (lnp_smk_leds, every UI frame) */
UI_SMALL static void lnp_smk_stage_leds(void)
{
    static const uint8_t PUNCH[3] = {255, 60, 0}, DROP[3] = {183, 127, 196}, WHITE[3] = {200, 200, 200},
                         RED[3] = {255, 0, 0}, GREEN[3] = {0, 220, 60};
    uint32_t p, beat = (lnp_six() & 3u) < 2u, n = lnp_cur == LNP_NONE ? 0u : lnp_scn_count();
    uint8_t c[3];
    if (!lnp_parts_on) {                                 /* (0.7: the parts hidden, the set's places, 8 a row: the one
                                                         * playing full, the one waiting blinks, others dim) */
        int32_t at = lnp_at(lnp_cur, lnp_spos), q = lnp_cue != LNP_NONE ? lnp_at(lnp_cue, lnp_qpos) : -1;
        uint32_t b0 = at > 0 ? (uint32_t)at / 8u * 8u : 0u;
        for (p = 0; p < 8u; p++) {
            uint32_t i = b0 + p;
            if (i >= lnp_set.n) {
                padled_set(p, 0, 0, 0);
                continue;
            }
            lnp_smk_565(LNP_SCOL[lnp_song_col(lnp_set.slot[i])], c);   /* (1.1: each song its colour) */
            lnp_smk_dim(p, c, (int32_t)i == q ? (beat ? 0u : 4u) : (int32_t)i == at ? 0u : 3u);
        }
        n = 0;
    }
    for (p = 0; p < 8u && lnp_parts_on; p++) {           /* the parts: playing full, waiting blinks, others dim */
        if (p >= n || p >= LNP_SCN) {
            padled_set(p, 0, 0, 0);
            continue;
        }
        lnp_smk_565(LNP_SCOL[lnp_scn_col(p)], c);
        if (p == lnp_qscn)
            lnp_smk_dim(p, c, beat ? 0u : 4u);
        else
            lnp_smk_dim(p, c, p == lnp_scene ? 0u : 3u);
    }
    for (p = 0; p < NTRK; p++)                           /* the tracks: selected full, muted barely */
        lnp_smk_dim(8u + p, LNP_SMK_PAL[p], trk[p].p[P_MUTE] ? 5u : p == song.sel ? 0u : 2u);
    lnp_smk_dim(LNP_SP_PUNCH, PUNCH, lnp_pon ? 0u : 3u);
    lnp_smk_dim(LNP_SP_DROP, DROP, lnp_drop ? 0u : 3u);
    lnp_smk_dim(LNP_SP_LATCH, WHITE, lnp_latch ? 0u : 4u);
    if (!lnp_show)
        padled_set(LNP_SP_END, 0, 0, 0);
    else if (!song.playing)
        lnp_smk_dim(LNP_SP_END, GREEN, 0u);              /* (after END: the next song) */
    else
        lnp_smk_dim(LNP_SP_END, RED, lnp_end_s != LNP_S_NONE ? (beat ? 0u : 4u) : 3u);
}

static uint8_t lnp_fbank;                         /* the faders' bank: 0 A, 1 B (below: the faders) */

/* PLAY (KNOB BANK + FADER BANK): the 16 pads an instrument for the selected track, the bottom row first (left to right),
 * then the top: a synth track's scale from its root, 16 degrees (C3 + ROOT, OCT, TRANS); the drums' 16 sounds.
 * Velocity as the keys'. The notes in the audio block (seq.c ext_keys_block -> lnp_on_ext_pad: SMK_EXT_DAW + pad) */
static uint8_t lnp_pp_note[SMK_NPAD], lnp_pp_trk[SMK_NPAD];   /* a pad's note + 1 (or its drum lane + 1), its track */
static uint16_t lnp_pp_drum;                                 /* pads that hold a drum */
#define LNP_PP_DEG(p) ((p) >= 8u ? (p) - 8u : (p) + 8u)       /* a pad's degree / drum lane, 0..15 */
static uint32_t lnp_pp_root(const track_t *t)
{
    return (uint32_t)clamp(48 + t->p[P_ROOT] + 12 * song.octave + t->p[P_TRANS], 0, 103);
}
static void lnp_on_ext_pad(uint32_t k, uint32_t v)
{
    uint32_t p = k - SMK_EXT_DAW, sel = song.sel % NTRK, d, n, lvl;
    track_t *t = &trk[sel];
    if (p >= SMK_NPAD)
        return;
    d = LNP_PP_DEG(p);
    if (!v) {                                            /* let go: what it played, wherever it is now */
        if (!lnp_pp_note[p])
            return;
        n = lnp_pp_note[p] - 1u;
        if ((lnp_pp_drum >> p) & 1u) {
            midi_out_note(trk_midi_ch(TRK_DRUM), (uint32_t)LANE_NOTE[n & 15u], 0);
        } else {
            input_off(&trk[lnp_pp_trk[p] % NTRK], n);
            midi_out_note(trk_midi_ch(lnp_pp_trk[p] % NTRK), n, 0);
        }
        lnp_pp_note[p] = 0, lnp_pp_drum &= (uint16_t)~(1u << p);
        return;
    }
    if (layer_now() != LY_PLAY || lnp_pp_note[p])
        return;
    LNP_T_PAD(p);
    if (is_drum(t)) {
        lvl = smk_vel_lvl(v);
        lnp_pp_note[p] = (uint8_t)(d + 1u), lnp_pp_drum |= (uint16_t)(1u << p);
        drum_input(d, lvl, 0, 1);
        midi_out_note(trk_midi_ch(TRK_DRUM), (uint32_t)LANE_NOTE[d], lvl_vel(lvl, 100));
        if (lnp_grid_shown() && drum_lane != d)          /* (0.9) the GRID: the pad's sound under KNOB 1 too */
            drum_lane = (uint8_t)d, ui.force = 1;
        return;
    }
    n = scale_up(t, lnp_pp_root(t), d);
    if (n > 127u)
        return;
    lnp_pp_note[p] = (uint8_t)(n + 1u), lnp_pp_trk[p] = (uint8_t)sel;
    input_on(t, n, v);
    midi_out_note(trk_midi_ch(sel), n, v);
}
/* (1.0, Jim 2026-12-09) HARDWARE CALIBRATION's wheels, after the buttons and knobs (ui_input.c panel_setup), as
 * Snoop37's wheel_setup: one step a screen, the reading shown, OCTAVE+ (as just taught) takes it. A step at an end
 * counts the furthest reading of the whole step; a step at rest samples 0.3 s after OCTAVE+ (its noise: the dead band).
 * Kept in the settings (project.c persist_t wcal); 30 s idle or too little travel: the wheels as they were */
static int lnp_wheel_step(uint32_t ch, const char *wheel, const char *where, int rest, int32_t *lo, int32_t *hi)
{
    uint32_t t0 = fm1_ms, shown = 0, ok = 1u << panel.btn[B_OCTUP];
    char b[8];
    lcd_fill(0, 60, 240, 130, C_BLACK);
    draw_text_box(0, 70, 240, &FONT_S, wheel, C_GRAY, 1);
    draw_text_box(0, 92, 240, &FONT_L, where, C_WHITE, 1);
    draw_text_box(0, 160, 240, &FONT_S, "THEN PRESS OCTAVE+", C_GRAY, 1);
    *lo = 1023, *hi = 0;
    fm1_input_edges(0);
    for (;;) {
        int32_t v = fm1_in.wheel[ch];
        fm1_wdt_feed();
        *lo = v < *lo ? v : *lo, *hi = v > *hi ? v : *hi;
        if (fm1_input_edges(0) & ok)
            break;
        if (fm1_ms - t0 > SETUP_IDLE_MS)
            return 0;
        if (fm1_ms - shown >= 100u) {                    /* (the reading, ten times a second) */
            shown = fm1_ms;
            fmt_int(b, v);
            draw_text_box(0, 128, 240, &FONT_S, b, C_AMB, 1);
        }
    }
    if (rest)                                            /* (at rest: the readings after OCTAVE+) */
        for (*lo = 1023, *hi = 0, t0 = fm1_ms; fm1_ms - t0 < 300u;) {
            int32_t v = fm1_in.wheel[ch];
            fm1_wdt_feed();
            *lo = v < *lo ? v : *lo, *hi = v > *hi ? v : *hi;
        }
    return 1;
}
static void lnp_wheel_setup(void)
{
    int32_t rlo, rhi, lo, hi, dlo, dhi;
    smk_wcal_t c = wcal;
    const char *msg = 0;
    if (!lnp_wheel_step(0, "PITCH WHEEL", "LET IT REST", 1, &rlo, &rhi) ||
        !lnp_wheel_step(0, "PITCH WHEEL", "FULL DOWN", 0, &dlo, &dhi) ||
        !lnp_wheel_step(0, "PITCH WHEEL", "FULL UP", 0, &lo, &hi))
        msg = "WHEELS NOT CHANGED";
    else if (!smk_wcal_pitch(&c, rlo, rhi, dlo, hi))
        msg = "PITCH: TOO LITTLE TRAVEL";
    if (!msg && (!lnp_wheel_step(1, "MOD WHEEL", "AT THE BOTTOM", 1, &rlo, &rhi) ||
                 !lnp_wheel_step(1, "MOD WHEEL", "FULL UP", 0, &lo, &hi)))
        msg = "MOD WHEEL NOT CHANGED";
    else if (!msg && !smk_wcal_mod(&c, rlo, rhi, lo))
        msg = "MOD: TOO LITTLE TRAVEL";
    wcal = c;                                            /* (what was taught: the pitch wheel even if the mod was not) */
    wcal_gen++;
    if (msg)
        ui_message(msg);
}
/* PLAY's pressure: each track's, the hardest of its pads held, for its sound's AFTERTOUCH (P_AT, voice.c); the hardest
 * of all as channel aftertouch on its MIDI channel (on a change, at most every 10 ms; 0 when let go) */
static uint8_t lnp_pp_at, lnp_pp_ch = 0xFFu;           /* what was sent, on which channel */
static uint32_t lnp_pp_at_t;
/* (1.0, Jim's Elite 2026-12-09: LEAD ROBOT's "wah" on a pad hit) a pad's pressure as the sounds take it: over the
 * pad's rest (its baseline), nothing in the hit's first 40 ms (the strike itself, not a press), then rising to it in
 * ~120 ms at most, falling at once. The HAL's pad_press (absolute, the hit's tail in it) stays for TEST */
static uint8_t lnp_pp_v[SMK_NPAD];
static uint16_t lnp_pp_on;                               /* the pads on, as seen here */
static uint32_t lnp_pp_t0[SMK_NPAD], lnp_pp_lt;
UI_SMALL static void lnp_smk_ppoll(void)
{
    uint32_t p, dt = fm1_ms - lnp_pp_lt < 1000u ? fm1_ms - lnp_pp_lt : 1000u, up = dt * 127u / 120u + 1u;
    lnp_pp_lt = fm1_ms;
    for (p = 0; p < SMK_NPAD; p++) {
        uint32_t r = fm1_in.pad_raw[p] > fm1_in.pad_base[p] ? fm1_in.pad_raw[p] - fm1_in.pad_base[p] : 0u, g;
        if (!(fm1_in.pad_st[p] & 0x80u)) {
            lnp_pp_on = (uint16_t)(lnp_pp_on & ~(1u << p)), lnp_pp_v[p] = 0;
            continue;
        }
        if (!((lnp_pp_on >> p) & 1u))
            lnp_pp_on = (uint16_t)(lnp_pp_on | 1u << p), lnp_pp_t0[p] = fm1_ms;
#if LNP_TEST
        if ((smk_t_pon >> p) & 1u) {                     /* (TEST's pad: its pressure as set) */
            lnp_pp_v[p] = fm1_in.pad_press[p];
            continue;
        }
#endif
        g = fm1_ms - lnp_pp_t0[p] < 40u ? 0u : r <= 0x200u ? r >> 4 : (r - 0x200u) / 4u + 32u > 127u ? 127u : (r - 0x200u) / 4u + 32u;
        lnp_pp_v[p] = (uint8_t)(g <= lnp_pp_v[p] ? g : lnp_pp_v[p] + up < g ? lnp_pp_v[p] + up : g);
    }
}
UI_SMALL static void lnp_smk_pressure(void)
{
    uint32_t p, a = 0, ch = 0xFFu, t;
    uint8_t at[NTRK] = {0};
    for (p = 0; p < SMK_NPAD; p++)
        if (lnp_pp_note[p] && !((lnp_pp_drum >> p) & 1u)) {
            t = lnp_pp_trk[p] % NTRK;
            if (lnp_pp_v[p] > at[t])
                at[t] = lnp_pp_v[p];
            if (lnp_pp_v[p] > a)
                a = lnp_pp_v[p], ch = trk_midi_ch(t);
        }
    for (t = 0; t < NTRK; t++)
        perf_at[t] = at[t];
    if (a == lnp_pp_at || (a && fm1_ms - lnp_pp_at_t < 10u))
        return;
    if (!a)
        ch = lnp_pp_ch;                                  /* (let go: 0 where it went) */
    lnp_pp_at = (uint8_t)a, lnp_pp_at_t = fm1_ms, lnp_pp_ch = (uint8_t)ch;
    if (ch <= 15u)
        lnp_ui_midi(0x0Du | (0xD0u | ch) << 8 | a << 16);
}
UI_SMALL static void lnp_smk_play_leds(void)         /* the track's colour: the roots full, the rest dim; held white */
{
    const track_t *t = &trk[song.sel % NTRK];
    const uint8_t *col = LNP_SMK_PAL[song.sel % NTRK];
    uint32_t p, r = lnp_pp_root(t) % 12u;
    for (p = 0; p < SMK_NPAD; p++) {
        if (fm1_in.pad_st[p] & 0x80u)
            padled_set(p, 200, 200, 200);
        else if (is_drum(t))
            lnp_smk_dim(p, col, 2u);
        else
            lnp_smk_dim(p, col, scale_up(t, lnp_pp_root(t), LNP_PP_DEG(p)) % 12u == r ? 0u : 3u);
    }
}

/* SOUNDS (KNOB BANK + FADER BANK, after PLAY; Jim 2026-12-08): pad n the song's sound n (top row 1-8, bottom 9-16) into
 * the selected track, as the STAGE layer's keys (lnp_snd_pick: heard at once; Show left or another part or song: the
 * part's own again). Lit: a sound the track can take dim in its colour, the one it plays full, the rest off */
UI_SMALL static void lnp_smk_snd_leds(void)
{
    const lnp_song_t *s = lnp_cur != LNP_NONE ? lnp_song(lnp_cur) : 0;
    uint8_t col[3];
    uint32_t p, dr = is_drum(TSEL) != 0, cur = dr ? lnp_drum_snd : lnp_tsnd[song.sel % NPART], k;
    lnp_smk_565(LNP_SCOL[lnp_cur != LNP_NONE ? lnp_song_col(lnp_cur) : 0u], col);   /* (1.1, Jim: the song's colour) */
    for (p = 0; p < SMK_NPAD; p++) {
        k = s ? lnp_snd_kind(s, p) : LNP_SND_EMPTY;
        if (k == LNP_SND_EMPTY || dr != (k == LNP_SND_DRUM))
            padled_set(p, 0, 0, 0);
        else
            lnp_smk_dim(p, col, p == cur ? 0u : 3u);
    }
}
/* (1.1, Jim 2026-12-11) SONG + TRACKS: the top row the set's songs in their colours (as STAGE without parts), the
 * bottom the tracks T1 T2 T3 DR (a tap selects, held LNP_SMK_HOLD ms mutes or unmutes) and the selected track's sound
 * - and + (lnp_snd_step: ENTRY BAR waits for the 1); 15 and 16 the song before and after in the set (lnp_step, Jim
 * 2026-12-12) */
#define LNP_SMK_HOLD 500u
static uint32_t lnp_smk_t0[NTRK];
static uint8_t lnp_smk_hm;                               /* (a track pad held long: its mute done) */
UI_SMALL static void lnp_smk_st_leds(void)
{
    int32_t at = lnp_at(lnp_cur, lnp_spos), q = lnp_cue != LNP_NONE ? lnp_at(lnp_cue, lnp_qpos) : -1;
    uint32_t p, b0 = at > 0 ? (uint32_t)at / 8u * 8u : 0u, beat = (lnp_six() & 3u) < 2u;
    uint8_t c[3];
    for (p = 0; p < 8u; p++) {
        uint32_t i = b0 + p;
        if (i >= lnp_set.n) {
            padled_set(p, 0, 0, 0);
            continue;
        }
        lnp_smk_565(LNP_SCOL[lnp_song_col(lnp_set.slot[i])], c);
        lnp_smk_dim(p, c, (int32_t)i == q ? (beat ? 0u : 4u) : (int32_t)i == at ? 0u : 3u);
    }
    for (p = 0; p < NTRK; p++)                           /* the tracks: selected full, muted barely */
        lnp_smk_dim(8u + p, LNP_SMK_PAL[p], trk[p].p[P_MUTE] ? 5u : p == song.sel ? 0u : 2u);
    lnp_smk_565(LNP_SCOL[lnp_cur != LNP_NONE ? lnp_song_col(lnp_cur) : 0u], c);
    for (p = 12u; p < 14u; p++)                          /* (1.2: off when the track has no other sound) */
        if (lnp_snd_other())
            lnp_smk_dim(p, c, fm1_in.pad_st[p] & 0x80u ? 0u : 3u);
        else
            padled_set(p, 0, 0, 0);
    for (p = 14u; p < 16u; p++) {                        /* (the song before / after: its colour, none at the end) */
        int32_t j = at + (p == 14u ? -1 : 1);
        if (at < 0 || j < 0 || j >= (int32_t)lnp_set.n)
            padled_set(p, 0, 0, 0);
        else
            lnp_smk_565(LNP_SCOL[lnp_song_col(lnp_set.slot[j])], c),
                lnp_smk_dim(p, c, fm1_in.pad_st[p] & 0x80u ? 0u : 3u);
    }
}
UI_SMALL static void lnp_smk_st_poll(uint32_t hits)
{
    uint32_t p;
    for (p = 0; p < SMK_NPAD; p++) {
        uint32_t i = p - 8u, dn = (fm1_in.pad_st[p] & 0x80u) != 0;
        if (LNP_SMK_TOP(p)) {
            if ((hits >> p) & 1u) {
                int32_t at = lnp_at(lnp_cur, lnp_spos);
                if (!lnp_set.n)
                    ui_message("THE SET IS EMPTY");
                else
                    lnp_set_go((at > 0 ? (uint32_t)at / 8u * 8u : 0u) + p);
            }
            continue;
        }
        if (i >= NTRK) {
            if ((hits >> p) & 1u)
                p < 14u ? lnp_snd_step(p == 12u ? -1 : 1) : lnp_song_dir(p == 14u ? -1 : 1);   /* (1.1.2: as EDIT / GLO) */
            continue;
        }
        if ((hits >> p) & 1u) {
            lnp_smk_held |= (uint16_t)(1u << p);
            lnp_smk_t0[i] = fm1_ms;
            lnp_smk_hm &= (uint8_t)~(1u << i);
        }
        if (!((lnp_smk_held >> p) & 1u))
            continue;
        if (dn && !((lnp_smk_hm >> i) & 1u) && fm1_ms - lnp_smk_t0[i] >= LNP_SMK_HOLD) {
            trk[i].p[P_MUTE] = (int16_t)!trk[i].p[P_MUTE];   /* (held: its mute) */
            lnp_smk_hm |= (uint8_t)(1u << i);
            ui_message(trk[i].p[P_MUTE] ? "TRACK MUTED" : "TRACK ON");
            ui.force = 1;
        }
        if (!dn) {
            lnp_smk_held &= (uint16_t)~(1u << p);
            if (!((lnp_smk_hm >> i) & 1u))
                track_select(i);                         /* (a tap: selected) */
            ui.force = 1;
        }
    }
}
UI_SMALL static void lnp_smk_sound(uint32_t p)
{
    uint32_t k;
    if (lnp_snd_pick(p))
        return;
    k = lnp_cur == LNP_NONE ? LNP_SND_EMPTY : lnp_snd_kind(lnp_song(lnp_cur), p);   /* (0.9, Jim: what to do, said) */
    ui_message(lnp_cur == LNP_NONE ? "NO SONG LOADED" : k == LNP_SND_EMPTY ? "EMPTY SLOT" :
               k == LNP_SND_DRUM ? "DRUM SOUND: SELECT DR" : "SELECT T1, T2 OR T3");
}

/* ui_leds (ui_input.c) hands over its picture: one byte per id, buttons 0..18, the note keys LED_KEY(k) */
UI_SMALL static void lnp_smk_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl)
{
    const uint8_t *col = LNP_SMK_PAL[song.sel % NTRK];
    uint32_t c, w;
    if (lnp_ctl) {                                       /* (2.0) the receiver's lights (lnp_ctl.c) */
        lnp_ctl_leds();
        return;
    }
    for (c = 0; c < SMK_NLED; c++)                 /* the buttons: on, a glow (1.0.1, the lights' rule: a software */
        fm1_led[c] = (uint8_t)(nl[c] ? 1u : dl[c] || bl[c] ? 2u : 0u);   /* one, in the scan: GLO > SETUP 2 LIGHTS */
    smk_glow = (uint8_t)(lights_lvl ? lights_lvl : 1u);   /* its ticks, smk_input.h), off */
    c = panel.btn[B_PLAY];                         /* (1.2.3: PLAY's mid level, the clock's; lnp_seq.c lnp_pled_blk) */
    if (lnp_pled == 3u && c < SMK_NLED)
        fm1_led[c] = 3u;
    smk_mid = (uint8_t)(smk_glow + 2u);
    fm1_led[SMK_BTN_FADER_BANK] = lnp_fbank;       /* (lit: the faders' bank B) */
    smk_pad_piano = 0, smk_pad_grid = 0, smk_pad_drums = 0, smk_pad_steps = 0, smk_pad_daw = 0;
    if (lnp_smk_play == 1u && layer_now() == LY_PLAY && !ui.menu) {   /* (a layer held: its pads, as before) */
        smk_pad_daw = 1;
        lnp_smk_play_leds();
        return;
    }
    if (lnp_smk_stage == 2u) {
        lnp_smk_snd_leds();
        return;
    }
    if (lnp_smk_stage == 3u) {
        lnp_smk_st_leds();
        return;
    }
    if (lnp_smk_stage) {
        lnp_smk_stage_leds();
        return;
    }
    for (w = 0; w < SMK_NPAD; w++) {               /* the pads: the white keys, lit / glowing / backlit as the FM-1's */
        uint32_t id = LED_KEY(SMK_WHITE_NOTE[w]), p = SMK_PAD_OF_WHITE(w);
        if (nl[id])
            padled_set(p, col[0], col[1], col[2]);
        else if (dl[id])
            padled_set(p, (uint8_t)(col[0] >> 3), (uint8_t)(col[1] >> 3), (uint8_t)(col[2] >> 3));
        else if (bl[id])
            padled_set(p, 10, 10, 10);
        else
            padled_set(p, 0, 0, 0);
    }
}

/* a stage pad down / up (lnp_smk_poll) */
UI_SMALL static void lnp_smk_press(uint32_t p)
{
    uint32_t i, other;
    if (LNP_SMK_TOP(p) && !lnp_parts_on) {               /* (0.7: the parts hidden) the set's place, 8 a row */
        int32_t at = lnp_at(lnp_cur, lnp_spos);
        lnp_set_go((at > 0 ? (uint32_t)at / 8u * 8u : 0u) + p);
        return;
    }
    if (LNP_SMK_TOP(p)) {                                /* a part: as a STAGE-layer key (QUANT: on its bar) */
        if (lnp_cur == LNP_NONE)
            ui_message("NO SONG");
        else if (p < lnp_scn_count())
            lnp_scene_go(p);
        else
            ui_message("NO SUCH PART");
        return;
    }
    i = p - 8u;
    if (i < NTRK) {
        other = lnp_smk_held & 0x0F00u & ~(1u << p);
        if (lnp_show && other) {                         /* SHOW: a track held + this one: its mute */
            trk[i].p[P_MUTE] = (int16_t)!trk[i].p[P_MUTE];
            lnp_smk_muted = (uint8_t)(trk[i].p[P_MUTE] ? lnp_smk_muted | 1u << i : lnp_smk_muted & ~(1u << i));
            ui_message(trk[i].p[P_MUTE] ? "TRACK MUTED" : "TRACK ON");
        } else {
            track_select(i);
        }
        ui.force = 1;
    } else if (p == LNP_SP_PUNCH) {
        lnp_punch_hold(1);
    } else if (p == LNP_SP_DROP) {
        lnp_drop_hold(1);
    } else if (p == LNP_SP_LATCH) {
        lnp_latch_tgl();
    } else if (p == LNP_SP_END && lnp_show) {
        if (song.playing)
            lnp_end_tgl();
        else
            lnp_step(1);                                 /* (stopped: the next song) */
    }
}
UI_SMALL static void lnp_smk_release(uint32_t p)
{
    if (p == LNP_SP_PUNCH && !(lnp_sbtn & 1u))           /* (FX still held in SHOW: its PUNCH goes on) */
        lnp_punch_hold(0);
    else if (p == LNP_SP_DROP && !(lnp_sbtn & 2u))
        lnp_drop_hold(0);
}

/* the pedal jack (fm1_in.pedal, 0..1023): a footswitch, its rest read at power-on, so either polarity. REH: a press
 * steps to the next part. SHOW: let go before 1 s the next part, held 1 s the next song */
#define LNP_SMK_PED_TH 300u                              /* away from the rest by this: down */
#define LNP_SMK_PED_DEB 25u                              /* ms the new state must hold */
static uint16_t lnp_smk_ped0;
static uint8_t lnp_smk_ped_ok, lnp_smk_ped_dn, lnp_smk_ped_long;
static uint32_t lnp_smk_ped_t, lnp_smk_ped_chg;
UI_SMALL static void lnp_smk_pedal(void)
{
    uint32_t v = fm1_in.pedal, dn;
    if (!lnp_smk_ped_ok) {
        if (fm1_ms < 500u)                               /* (the analog cycle settled) */
            return;
        lnp_smk_ped0 = (uint16_t)v, lnp_smk_ped_ok = 1;
        return;
    }
    dn = (v > lnp_smk_ped0 ? v - lnp_smk_ped0 : lnp_smk_ped0 - v) > LNP_SMK_PED_TH;
    if (dn == lnp_smk_ped_dn) {
        lnp_smk_ped_chg = fm1_ms;
        if (dn && lnp_show && !lnp_smk_ped_long && fm1_ms - lnp_smk_ped_t >= 1000u) {
            lnp_smk_ped_long = 1;
            lnp_step(1);                                 /* held 1 s in SHOW: the next song */
        }
        return;
    }
    if (fm1_ms - lnp_smk_ped_chg < LNP_SMK_PED_DEB)
        return;
    lnp_smk_ped_dn = (uint8_t)dn;
    if (dn) {
        lnp_smk_ped_t = fm1_ms, lnp_smk_ped_long = 0;
        if (!lnp_show)
            lnp_scene_step(1);
    } else if (lnp_show && !lnp_smk_ped_long) {
        lnp_scene_step(1);
    }
}

/* ------------------------------------------------------------------ the faders (step c, Jim 2026-12-06) ---
 * 2 banks (FADER BANK) x 4 faders, each a destination and a track (or a CC / a parameter), global for the unit, kept
 * in the setlist object's last 12 bytes (lnp_fad[], fad[]): per slot a code 1..31 (0: the factory's) in bits 0-4 and
 * a 7-bit argument (the CC, the P_* parameter), its bits 0-2 in bits 5-7 and bits 3-6 in fad[8 + slot / 2] (low
 * nibble: the even slot). Codes: 1 OFF, 2..6 FILTER SPACE DUST PUNCH MASTER, 7..10 KNOB 1-4, 11 CC, then per track
 * (SEL T1 T2 T3 DR) 12 LEVEL, 17 REV, 22 DLY, 27 SOUND PARAM. PICKUP: after a song, part, track, page or bank change a
 * fader does nothing until it reaches the value it drives (the message says which way); a dead band of 3 / 127 (the
 * ends always reachable) */
enum { LNP_FD_OFF, LNP_FD_LEVEL, LNP_FD_FILTER, LNP_FD_SPACE, LNP_FD_DUST, LNP_FD_PUNCH, LNP_FD_MASTER, LNP_FD_REV,
       LNP_FD_DLY, LNP_FD_K1, LNP_FD_K2, LNP_FD_K3, LNP_FD_K4, LNP_FD_PARAM, LNP_FD_CC };
_Static_assert(LNP_FD_CC + 1u == LNP_FD_N, "lnp_song.c LNP_FD_N: the destinations");
static const char *const LNP_FDN[LNP_FD_N] = {"OFF", "LEVEL", "FILTER", "SPACE", "DUST", "PUNCH", "MASTER", "REV",
                                              "DLY", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "PARAM", "CC"};
static const char *const LNP_FTN[NTRK + 1u] = {"SEL", "T1", "T2", "T3", "DR"};
#define LNP_FD_TRK(d) ((d) == LNP_FD_LEVEL || (d) == LNP_FD_REV || (d) == LNP_FD_DLY || (d) == LNP_FD_PARAM)
#define LNP_FD_DB 3                                      /* the dead band, and how near counts as caught */
_Static_assert(NTRK + 1u == 5u && LNP_FD_CPRM == 27u, "lnp_song.c: the codes' tracks");
static uint8_t lnp_fsel, lnp_fcaught, lnp_fok, lnp_fbtn;
static uint8_t lnp_fcombo;                               /* (1.2) FADER BANK held: 1 KNOB BANK just before, 2 the mode done */
static uint32_t lnp_kb_t;                                /* KNOB BANK last seen down (fm1_ms | 1; 0 never) */
#define LNP_BANK_TOL 150u
static uint8_t lnp_fprev[4], lnp_flast[4];
static uint32_t lnp_fsig, lnp_fmsg, lnp_fquiet;            /* (quiet: until then nothing read; TEST's fader let go) */

static uint32_t lnp_fd_code(uint32_t i)
{
    static const uint8_t F[8] = {13, 14, 15, 16, 2, 3, 4, 5};   /* A: LEVEL T1-T3 DR; B: FILTER SPACE DUST PUNCH */
    uint32_t c = LNP_FD_CODE(lnp_fad, i);
    return c ? c : F[i & 7u];
}
static uint32_t lnp_fd_dest(uint32_t i)
{
    static const uint8_t D[4] = {LNP_FD_LEVEL, LNP_FD_REV, LNP_FD_DLY, LNP_FD_PARAM};
    uint32_t c = lnp_fd_code(i);
    return c >= 12u ? D[(c - 12u) / 5u] : c == 11u ? LNP_FD_CC : c >= 7u ? c + 2u : c - 1u;
}
static uint32_t lnp_fd_trk(uint32_t i)                   /* 0 SEL, 1..4 T1 T2 T3 DR */
{
    uint32_t c = lnp_fd_code(i);
    return c >= 12u ? (c - 12u) % 5u : 0u;
}
static uint32_t lnp_fd_arg(uint32_t i) { return LNP_FD_ARG(lnp_fad, i); }
/* SOUND PARAM: what a fader may drive. Not a list of names (a mode, a wave), not a short range, not the steps' LEN
 * (lnp_bk.c checks the same, rc 2); the engine's E1..E8 by the engine's own description at the time */
static int lnp_fd_pok_id(uint32_t id) { return LNP_FD_POK(id); }
static const param_desc_t *lnp_fd_pdesc(uint32_t i)
{
    uint32_t id = lnp_fd_arg(i), t = lnp_fd_trk(i);
    const param_desc_t *d;
    if (!lnp_fd_pok_id(id))
        return 0;
    d = track_desc(&trk[(t ? t - 1u : song.sel) % NTRK], id);
    return d && d->label && !d->names && d->max - d->min >= 16 ? d : 0;
}
static void lnp_fd_store(uint32_t i, uint32_t d, uint32_t t, uint32_t a)
{
    static const uint8_t C[LNP_FD_N] = {1, 12, 2, 3, 4, 5, 6, 17, 22, 7, 8, 9, 10, 27, 11};
    uint32_t c = C[d] + (LNP_FD_TRK(d) ? t % 5u : 0u), h = 8u + i / 2u, sh = 4u * (i & 1u);
    a &= 127u;
    lnp_fad[i] = (uint8_t)(c | (a & 7u) << 5);
    lnp_fad[h] = (uint8_t)((lnp_fad[h] & ~(15u << sh)) | (a >> 3) << sh);
    lnp_fcaught = 0;
    lnp_set_touch();                                     /* (kept with the set, as the remote's map) */
}
static uint32_t lnp_fd_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    for (; b; b >>= 2)
        if (x >= r + b)
            x -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
    return r;
}
/* what a slot drives: its value now, 0..127 (-1: none to catch), and its description for a KNOB / PARAM */
static int16_t *lnp_fd_ptr(uint32_t i, const param_desc_t **dp)
{
    uint32_t d = lnp_fd_dest(i), t = lnp_fd_trk(i), id;
    track_t *tr = &trk[(t ? t - 1u : song.sel) % NTRK];
    const page_t *pg = cur_page();
    int16_t *vp = 0;
    *dp = 0;
    if (d == LNP_FD_PARAM) {
        id = lnp_fd_arg(i);
        if (!(*dp = lnp_fd_pdesc(i)))
            return 0;
        return &tr->p[id];
    }
    if (d < LNP_FD_K1 || d > LNP_FD_K4 || ui.home || lnp_stage || ui.menu || LNP_PAGE(pg) ||
        (pg->scope != SC_TRACK && pg->scope != SC_ENGINE) || (is_drum(TSEL) && !page_for_drum(pg)))
        return 0;                                        /* (KNOB n: a sound's page only, as its knob there) */
    *dp = page_desc(pg, d - LNP_FD_K1, &vp);
    return *dp && vp && (*dp)->max != (*dp)->min ? vp : 0;
}
static int32_t lnp_fd_get(uint32_t i)
{
    uint32_t d = lnp_fd_dest(i), t = lnp_fd_trk(i);
    const track_t *tr = &trk[(t ? t - 1u : song.sel) % NTRK];
    const param_desc_t *pd;
    int16_t *vp;
    switch (d) {
    case LNP_FD_LEVEL: return tr->p[P_LEVEL];
    case LNP_FD_REV: return tr->p[P_REV];
    case LNP_FD_DLY: return tr->p[P_DLY];
    case LNP_FD_FILTER: return song.g[G_FILT] + 64;
    case LNP_FD_SPACE: return fx_space;
    case LNP_FD_DUST: return song.g[G_DUST];
    case LNP_FD_PUNCH: return lnp_pdepth;
    case LNP_FD_MASTER:
        if (ed_master)
            return (int32_t)(ed_master - 1u) * 127 / 126;
        return (int32_t)(lnp_fd_isqrt(song.master_q12 << 8) * 127u / 1023u);
    case LNP_FD_CC: case LNP_FD_OFF: return -1;
    default:
        if (!(vp = lnp_fd_ptr(i, &pd)))
            return -1;
        return (*vp - pd->min) * 127 / (pd->max - pd->min);
    }
}
static void lnp_fd_set(uint32_t i, uint32_t v)
{
    uint32_t d = lnp_fd_dest(i), t = lnp_fd_trk(i);
    track_t *tr = &trk[(t ? t - 1u : song.sel) % NTRK];
    const param_desc_t *pd;
    int16_t *vp;
    char b[24];
    b[0] = 0;
    switch (d) {
    case LNP_FD_OFF: return;
    case LNP_FD_LEVEL: tr->p[P_LEVEL] = (int16_t)v; break;
    case LNP_FD_REV: tr->p[P_REV] = (int16_t)v; break;
    case LNP_FD_DLY: tr->p[P_DLY] = (int16_t)v; break;
    case LNP_FD_FILTER: song.g[G_FILT] = (int16_t)((int32_t)v - 64); break;
    case LNP_FD_SPACE: fx_space = (uint8_t)v; break;
    case LNP_FD_DUST: song.g[G_DUST] = (int16_t)v; break;
    case LNP_FD_PUNCH: lnp_pdepth = (uint8_t)v; break;
    case LNP_FD_MASTER:                                  /* (as the editor's LIVE page: until MASTER turns) */
        ed_master_k = 0xFFFFu;
        ed_master = (uint8_t)(1u + v * 126u / 127u);
        break;
    case LNP_FD_CC:
        if (lnp_cch >= 1u && lnp_cch <= 16u)
            lnp_ui_midi(0x0Bu | (0xB0u | (lnp_cch - 1u)) << 8 | (uint32_t)lnp_fd_arg(i) << 16 | v << 24);
        str_cpy(b, "CC ", sizeof b), fmt_int(b + 3, lnp_fd_arg(i));
        break;
    default:
        if (!(vp = lnp_fd_ptr(i, &pd)))
            return;
        *vp = (int16_t)(pd->min + (int32_t)v * (pd->max - pd->min) / 127);
        str_cpy(b, pd->label, sizeof b);
        break;
    }
    if (!b[0]) {
        str_cpy(b, LNP_FD_TRK(d) ? LNP_FTN[t] : "", sizeof b);
        if (b[0])
            str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), LNP_FDN[d], sizeof b - str_len(b));
    }
    str_cpy(b + str_len(b), " ", 2);
    fmt_int(b + str_len(b), (int32_t)v * 100 / 127);
    str_cpy(b + str_len(b), "%", 2);
    ui_message(b);
}
UI_SMALL static void lnp_faders(void)
{
    uint32_t f, sig, kb, fb, e;
    if (!lnp_fok) {                                      /* (the analog cycle settled: where the faders are) */
        if (fm1_ms < 500u)
            return;
        lnp_fok = 1, lnp_fsig = ~0u;
    }
    if (lnp_fquiet) {                                    /* (then every fader caught again where it is) */
        if ((int32_t)(fm1_ms - lnp_fquiet) < 0)
            return;
        lnp_fquiet = 0, lnp_fsig = ~0u;
    }
    kb = (fm1_in.buttons >> SMK_BTN_KNOB_BANK) & 1u, fb = (fm1_in.buttons >> SMK_BTN_FADER_BANK) & 1u;
    /* (1.2, Jim on the Elite: the two together were easy to miss) KNOB BANK + FADER BANK in any order: KNOB BANK down
     * at any time FADER BANK is held, or let go less than LNP_BANK_TOL ms before it went down, is the pads' mode (once
     * a hold); FADER BANK alone toggles the faders' bank when let go, only if it made no pads' mode */
    if (kb)
        lnp_kb_t = fm1_ms | 1u;
    e = fb & ~lnp_fbtn;
    if (e)
        lnp_fcombo = (uint8_t)(lnp_kb_t && fm1_ms - lnp_kb_t < LNP_BANK_TOL ? 1u : 0u);
    if (fb && kb)
        e = 1u;
    if (fb && e && lnp_fcombo != 2u && (kb || lnp_fcombo == 1u)) {   /* KNOB BANK + FADER BANK: STAGE -> PLAY -> SOUNDS */
        static const char *const M[4] = {"PADS: STAGE", "PADS: PLAY", "PADS: SOUNDS", "PADS: SONG+TRACKS"};
        lnp_fcombo = 2u;
        lnp_smk_play = (uint8_t)((lnp_smk_play + 1u) % 4u);   /* (1.1: SONG + TRACKS) */
        ui_message(M[lnp_smk_play]);
        lnp_set_touch();                                 /* (0.7: remembered, the setlist's ext[6]) */
        ui.force = 1;
    } else if (!fb && lnp_fbtn && lnp_fcombo != 2u) {    /* FADER BANK let go, alone: A <-> B */
        lnp_fbank ^= 1u;
        ui_message(lnp_fbank ? "FADERS B" : "FADERS A");
        ui.force = 1;
    }
    lnp_fbtn = (uint8_t)fb;
    {   /* (0.9.1, Jim 2026-12-09) < and > (over OCTAVE- / +): on STAGE and in Show the previous / next song, elsewhere
         * the page (a SELECT step); BUTTON MAP: SONGS, PAGES or OFF instead, and a function taught to them wins */
        static uint8_t lr0;
        uint32_t lr = (fm1_in.buttons >> SMK_BTN_LEFT) & 3u, m = LNP_R0_LR(lnp_set.rsv[0]), b;
        e = lr & ~(uint32_t)lr0;
        lr0 = (uint8_t)lr;
        for (b = 0; b < 2u && !ui.menu && m != 3u; b++) {
            if (!((e >> b) & 1u) || panel_btn_of(SMK_BTN_LEFT + b) != NB)
                continue;
            if (m == 1u || (m == 0u && (lnp_stage || lnp_show))) {
                lnp_song_dir(b ? 1 : -1);                /* (1.1.2: < > as GLOBE / BT, one side whichever) */
                lnp_show_list = 0;
            } else {
                fm1_irq_off();
                lnp_rsteps[EN_SELECT] = (int16_t)(lnp_rsteps[EN_SELECT] + (b ? 1 : -1));
                fm1_irq_on();
            }
        }
    }
    sig = lnp_cur ^ (uint32_t)lnp_scene << 8 ^ (uint32_t)song.sel << 12 ^ (uint32_t)lnp_fbank << 15 ^
          (uint32_t)lnp_show << 16 ^ (uint32_t)lnp_stage << 17 ^ (uint32_t)ui.home << 18 ^ (uint32_t)ui.page << 20;
    if (sig != lnp_fsig) {                               /* a new context: every fader caught again */
        lnp_fsig = sig, lnp_fcaught = 0;
        for (f = 0; f < 4u; f++)
            lnp_fprev[f] = lnp_flast[f] = fm1_in.fader[f];
    }
    for (f = 0; f < 4u; f++) {
        uint32_t v = fm1_in.fader[f], prev = lnp_fprev[f], i = lnp_fbank * 4u + f;
        int32_t cur;
        if (v == prev)
            continue;
        lnp_fprev[f] = (uint8_t)v;
        if (!ui.home && !lnp_stage && !ui.menu && cur_page()->graph == GR_LFAD && lnp_fsel != i)
            lnp_fsel = (uint8_t)i, ui.force = 1;         /* (on GLO > FADERS a fader picks its slot) */
        if (!((lnp_fcaught >> f) & 1u)) {
            cur = lnp_fd_get(i);
            if (cur >= 0 && clamp((int32_t)v - cur, -LNP_FD_DB, LNP_FD_DB) != (int32_t)v - cur &&
                ((int32_t)prev < cur) == ((int32_t)v < cur)) {
                if (fm1_ms - lnp_fmsg > 300u) {          /* (not caught yet: which way) */
                    char b[24];
                    b[0] = (char)('A' + lnp_fbank), b[1] = (char)('1' + f), b[2] = 0;
                    str_cpy(b + 2, (int32_t)v < cur ? ": UP TO " : ": DOWN TO ", sizeof b - 2);
                    fmt_int(b + str_len(b), cur * 100 / 127);
                    str_cpy(b + str_len(b), "%", 2);
                    ui_message(b);
                    lnp_fmsg = fm1_ms;
                }
                continue;
            }
            lnp_fcaught |= (uint8_t)(1u << f);
            lnp_flast[f] = (uint8_t)prev;
        }
        if (v != 0u && v != 127u && clamp((int32_t)v - lnp_flast[f], -(LNP_FD_DB - 1), LNP_FD_DB - 1) ==
                                        (int32_t)v - lnp_flast[f])
            continue;                                    /* (the dead band) */
        lnp_flast[f] = (uint8_t)v;
        lnp_fd_set(i, v);
    }
}

/* GLO > FADERS: the 8 slots, KNOB 1 the slot, 2 the destination, 3 the track (or the CC), 4 the parameter */
UI_SMALL static void lnp_graph_fad(void)
{
    uint32_t i, top = lnp_fsel >= 7u ? lnp_fsel - 6u : 0u;
    for (i = top; i < top + 7u && i < 8u; i++) {
        char b[16];
        int32_t y = 4 + (int32_t)(i - top) * 17;
        uint32_t d = lnp_fd_dest(i), sel = i == lnp_fsel;
        if (sel)
            cv_rect(0, y - 1, 240, 17, C_AMB);
        b[0] = (char)('A' + i / 4u), b[1] = (char)('1' + i % 4u), b[2] = 0;
        cv_text(14, y, &FONT_S, b, sel ? C_BLACK : i / 4u == lnp_fbank ? C_HI : C_GRAY);
        cv_text(50, y, &FONT_S, LNP_FDN[d], sel ? C_BLACK : d == LNP_FD_OFF ? C_DIM : C_HI);
        if (LNP_FD_TRK(d))
            cv_text(130, y, &FONT_S, LNP_FTN[lnp_fd_trk(i)], sel ? C_BLACK : C_GRAY);
        if (d == LNP_FD_CC)
            fmt_int(b, lnp_fd_arg(i)), cv_text(130, y, &FONT_S, b, sel ? C_BLACK : C_GRAY);
        if (d == LNP_FD_PARAM && lnp_fd_pdesc(i))
            cv_text(170, y, &FONT_S, lnp_fd_pdesc(i)->label, sel ? C_BLACK : C_GRAY);
    }
}
UI_SMALL static void lnp_cols_fad(void)
{
    char v[8];
    uint32_t i = lnp_fsel, d = lnp_fd_dest(i);
    v[0] = (char)('A' + i / 4u), v[1] = (char)('1' + i % 4u), v[2] = 0;
    draw_column(0, "FADER", v, "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "DEST", LNP_FDN[d], "", VAL(1u), -1, ICON_AUTO);
    if (d == LNP_FD_CC)
        fmt_int(v, lnp_fd_arg(i)), draw_column(2, "CC", v, "", VAL(2u), -1, ICON_AUTO);
    else
        draw_column(2, "TRACK", LNP_FD_TRK(d) ? LNP_FTN[lnp_fd_trk(i)] : "--", "", LNP_FD_TRK(d) ? VAL(2u) : C_DIM, -1,
                    ICON_AUTO);
    draw_column(3, "PARAM", d == LNP_FD_PARAM && lnp_fd_pdesc(i) ? lnp_fd_pdesc(i)->label : "--", "",
                d == LNP_FD_PARAM ? VAL(3u) : C_DIM, -1, ICON_AUTO);
}
UI_SMALL static void lnp_knob_fad(uint32_t slot, int32_t steps)
{
    uint32_t i = lnp_fsel, d = lnp_fd_dest(i), t = lnp_fd_trk(i), a = lnp_fd_arg(i);
    if (lnp_show)
        return;                                          /* (SHOW: nothing edited) */
    if (slot == 0u) {
        lnp_fsel = (uint8_t)clamp((int32_t)lnp_fsel + steps, 0, 7);
        return;
    }
    if (slot == 1u) {
        d = (uint32_t)clamp((int32_t)d + (steps > 0 ? 1 : -1), 0, LNP_FD_N - 1);
        if (d == LNP_FD_PARAM && !lnp_fd_pok_id(a))
            a = P_E0;                                    /* (the engine's first: its main one) */
    } else if (slot == 2u && d == LNP_FD_CC) {
        a = (uint32_t)clamp((int32_t)a + accel(EN_K1 + 2u, steps, 127), 0, 127);
    } else if (slot == 2u && LNP_FD_TRK(d)) {
        t = (uint32_t)clamp((int32_t)t + (steps > 0 ? 1 : -1), 0, NTRK);
    } else if (slot == 3u && d == LNP_FD_PARAM) {
        int32_t n = (int32_t)a, s1 = steps > 0 ? 1 : -1;
        do
            n += s1;
        while (n >= 0 && n < (int32_t)P_COUNT && !lnp_fd_pok_id((uint32_t)n));
        if (n < 0 || n >= (int32_t)P_COUNT)
            return;
        a = (uint32_t)n;
    } else {
        return;
    }
    lnp_fd_store(i, d, t, a);
}

/* the PUNCH pad's pressure: while it holds the effect (not FX held in SHOW) the depth goes from a third of PUNCH
 * DEPTH (touched) to all of it (pressed hard) [the curve to tune on the unit]; else PUNCH DEPTH as it is */
#define LNP_SMK_PFLOOR 48u
UI_SMALL static void lnp_smk_pwet(void)
{
    uint32_t w = lnp_pdepth;
    if (((lnp_smk_held >> LNP_SP_PUNCH) & 1u) && !(lnp_sbtn & 1u))
        w = w * (LNP_SMK_PFLOOR + lnp_pp_v[LNP_SP_PUNCH]) / (LNP_SMK_PFLOOR + 127u);   /* (1.0: as the sounds' pressure) */
    lnp_pwet = (uint8_t)w;
}

/* EDIT > PRESSURE: the sound's AFTERTOUCH (P_AT, lnp_core.h; after Felucca 1.8): KNOB 1 SENS (OFF, 1 firm .. 10 light),
 * KNOB 2 where it goes, KNOB 3 how much and which way; the pads' pressure in PLAY, its MIDI the channel aftertouch */
static const char *const LNP_ATN[LNP_AT_NDST] = {"OFF", "PITCH", "FILTER", "SHAPE", "VIBRATO"};
UI_SMALL static void lnp_graph_at(void)
{
    uint32_t v = (uint32_t)TSEL->p[P_AT], on = LNP_AT_SENS(v) && LNP_AT_DST(v) && LNP_AT_AMT(v);
    static const char *const W[LNP_AT_NDST] = {"", "THE PITCH BENDS", "THE FILTER MOVES", "THE TONE CHANGES", "IT VIBRATES"};
    cv_text(14, 4, &FONT_S, "THIS SOUND, PRESSED HARDER:", C_HI);
    cv_text(14, 22, &FONT_S, on ? W[LNP_AT_DST(v) % LNP_AT_NDST] : "IT STAYS AS IT IS", on ? C_HI : C_DIM);
    cv_text(14, 44, &FONT_S, "PADS IN PLAY: KNOB BANK + FADER BANK", C_GRAY);
    cv_text(14, 62, &FONT_S, "MIDI OUT: CHANNEL AFTERTOUCH", C_GRAY);
}
UI_SMALL static void lnp_cols_at(void)
{
    char v[8];
    uint32_t p = (uint32_t)TSEL->p[P_AT], s = LNP_AT_SENS(p), d = LNP_AT_DST(p) % LNP_AT_NDST;
    int32_t a = LNP_AT_AMT(p);
    if (s)
        fmt_int(v, (int32_t)s);
    else
        str_cpy(v, "OFF", sizeof v);
    draw_column(0, "SENS", v, "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "DEST", LNP_ATN[d], "", s ? VAL(1u) : C_DIM, -1, ICON_AUTO);
    v[0] = a > 0 ? '+' : 0, fmt_int(v + (a > 0), a);
    draw_column(2, "AMOUNT", v, "", s && d ? VAL(2u) : C_DIM, -1, ICON_AUTO);
    draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
}
UI_SMALL static void lnp_knob_at(uint32_t slot, int32_t steps)
{
    uint32_t p = (uint32_t)TSEL->p[P_AT], s = LNP_AT_SENS(p), d = LNP_AT_DST(p) % LNP_AT_NDST;
    int32_t a = LNP_AT_AMT(p);
    if (lnp_show || is_drum(TSEL))
        return;                                          /* (SHOW: nothing edited; the drums: their pads are the lanes) */
    if (slot == 0u)
        s = (uint32_t)clamp((int32_t)s + (steps > 0 ? 1 : -1), 0, 10);
    else if (slot == 1u)
        d = (uint32_t)clamp((int32_t)d + (steps > 0 ? 1 : -1), 0, LNP_AT_NDST - 1);
    else if (slot == 2u)
        a = clamp(a + accel(EN_K1 + 2u, steps, 127), -64, 63);
    else
        return;
    TSEL->p[P_AT] = LNP_AT_PACK(s, d, a);
}

/* the main loop, every frame: the stage pads, the pedal, the faders (next: the pressure) */
UI_SMALL static void lnp_smk_poll(void)
{
    uint32_t st = (lnp_stage || lnp_show) && !lnp_smk_play, hits, p, f;
    if (lnp_ctl_want != lnp_ctl && !lnp_show)
        lnp_ctl_set(lnp_ctl_want);                       /* (2.0: BUTTON MAP > MODE, the setlist at power-on) */
    if (lnp_ctl) {
        lnp_ctl_poll();
        return;
    }
    if (lnp_smk_play >= 2u && !ui.menu && layer_now() == LY_PLAY)
        st = lnp_smk_play;                               /* SOUNDS, 1.1 SONG + TRACKS (a layer held, the menu: their
                                                          * pads, as before) */
    lnp_smk_pedal();
    lnp_faders();
    lnp_smk_ppoll();                                     /* (1.0: the pads' pressure, without the hit) */
    lnp_smk_pwet();
    lnp_smk_pressure();
    if (!lnp_show && lnp_smk_muted) {                    /* SHOW over: the tracks it muted, back */
        for (p = 0; p < NTRK; p++)
            if ((lnp_smk_muted >> p) & 1u)
                trk[p].p[P_MUTE] = 0;
        lnp_smk_muted = 0;
    }
    if (st != lnp_smk_stage) {
        for (p = 0; lnp_smk_stage == 1u && p < SMK_NPAD; p++)   /* (what was held lets go) */
            if ((lnp_smk_held >> p) & 1u)
                lnp_smk_release(p);
        lnp_smk_held = 0;
        f = irq_save();
        smk_pad_pick = st ? 0xFFFFu : 0u;
        smk_pick_hits = 0;
        irq_restore(f);
        lnp_smk_stage = (uint8_t)st;
        ui.force = 1;
    }
    if (!st)
        return;
    f = irq_save();
    hits = smk_pick_hits;
    smk_pick_hits = 0;
    irq_restore(f);
    if (st == 3u) {
        lnp_smk_st_poll(hits);
        return;
    }
    for (p = 0; p < SMK_NPAD; p++) {
        if (st == 2u) {
            if ((hits >> p) & 1u)
                lnp_smk_sound(p);
            continue;
        }
        if ((hits >> p) & 1u) {
            lnp_smk_press(p);
            lnp_smk_held |= (uint16_t)(1u << p);
        }
        if (((lnp_smk_held >> p) & 1u) && !(fm1_in.pad_st[p] & 0x80u)) {   /* (a tap within a frame: down, up) */
            lnp_smk_held &= (uint16_t)~(1u << p);
            lnp_smk_release(p);
        }
    }
}
