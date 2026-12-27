/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF songs and setlist (firmware/src/lnp_song.c) on the editor harness's RAM flash (tests/editor_host.c):
 *   - a song keeps every track's sound, BPM, swing, key, scale and time; loading it brings them back
 *   - 27 songs in 9 banks, each save touching only its bank; every flash access inside USR4's old area
 *   - the setlist survives a power cycle; an erased song leaves the set
 *   - a song asked for while playing waits for STOP (CUE)
 *   - the pages: random knobs on SETLIST / SONG / SONGS and the stage screen keep every value in range */
#define LNP_PARTS_KEEP 1                      /* (1.1: the parts gone from the unit; their code tested) */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_song: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }

static void set_sound(uint32_t t, uint32_t eng, uint32_t preset)
{
    set_engine_of(&trk[t], eng);
    apply_preset_to(&trk[t], preset);
    trk[t].engine = trk[t].eng_req;
}

static void press(uint32_t b)                            /* a button tapped (down a few frames, then up) */
{
    fm1_in.buttons |= 1u << panel.btn[b];
    edges_btn |= 1u << panel.btn[b];
    frames(3);
    fm1_in.buttons &= ~(1u << panel.btn[b]);
    frames(3);
}
static void hold_home(uint32_t ms)
{
    uint32_t t0 = fm1_ms;
    fm1_in.buttons |= 1u << panel.btn[B_HOME];
    edges_btn |= 1u << panel.btn[B_HOME];
    while (fm1_ms - t0 < ms)
        frames(1);
    fm1_in.buttons &= ~(1u << panel.btn[B_HOME]);
    frames(3);
}

static void hold_btn(uint32_t b, int down)
{
    if (down) {
        fm1_in.buttons |= 1u << panel.btn[b];
        edges_btn |= 1u << panel.btn[b];
    } else {
        fm1_in.buttons &= ~(1u << panel.btn[b]);
    }
}

/* a part page's knob; on the NEW row SAVE makes the part first (Jim 2026-12-04: no knob makes one) */
static void scn_knob(uint32_t g, uint32_t slot, int32_t steps)
{
    if (slot && lnp_scn_sel >= lnp_scn_count())
        lnp_level_down(GR_LSCN);
    lnp_knob(g, slot, steps);
}
static void snd_to(void)                                 /* SOUNDS: TO (KNOB 4's, SAVE), 1.4.1: PUT ON, SAVE on the
                                                          * selected track's row (a drum sound: DR) */
{
    lnp_act_run = 1;
    lnp_knob(GR_LSND, 1, 1);
    lnp_act_run = 0;
    if (lnp_pon_src)                                     /* (the page under STAGE in these tests: lnp_pon_on says 0) */
        lnp_pon_save();
}
static void wheel(int32_t d)                              /* a PRESETS detent, then past the wheel's pause */
{
    encs[panel.enc[EN_PRESET]] += d;
    frames(2);
    fm1_ms += 200;
}
#define PED(cc, v) (fm1_ms += 200, lnp_on_show_msg(0xB0u, 15u, (uint32_t)(cc), (uint32_t)(v)), frames(2),          \
                        lnp_on_show_msg(0xB0u, 15u, (uint32_t)(cc), 0u), frames(2))   /* a pedal pressed, let go */
static void open_page(uint8_t graph)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph) {
            open_family(PAGES[i].fam);
            ui.page = (uint8_t)i;
            ui.fam_last[PAGES[i].fam] = (uint8_t)i;
            page_entered();
            ui.force = 1;
        }
    frames(2);
}

/* (1.0.1, Jim 2026-12-10) TAP: the line through the burst's taps, by the song's figure; the 1 at its first tap */
static uint32_t tap_series(uint32_t t0, const int32_t *iv, uint32_t n)   /* taps at t0, then iv[i] ms apart */
{
    uint32_t i, t = t0;
    lnp_tap(t);
    for (i = 0; i < n; i++)
        lnp_tap(t += (uint32_t)iv[i]);
    return t;
}
static void t_tap(void)
{
    static int32_t ob[2u * 64u];
    static const int32_t EVEN[2] = {500, 500}, JIT[7] = {560, 440, 545, 470, 560, 440, 520},   /* (QA: +-60 ms in 8) */
                         CHG[7] = {500, 500, 500, 400, 400, 400, 400}, DOT[3] = {600, 600, 600}, E8[6] = {250, 250, 250,
                                                                                                     250, 250, 250};
    uint32_t uu = BEAT_U, t;
    song.playing = 0, lnp_bg = 0, lnp_w1 = 0, lnp_tpq = 0, song.g[G_SYNC] = 0;
    lnp_sig_now = 0, lnp_set.rsv[0] &= (uint8_t)~LNP_R0_TAP8;
    frames(1);
    CHECK(lnp_tapu == 4u && lnp_bar_e == 8u, "TAP: 4/4, a beat a tap");
    lnp_tap(100000u);
    lnp_tap(100500u);
    CHECK(!lnp_tpq && !lnp_bg, "TAP: two taps stopped, no clock: nothing");
    lnp_tap(101000u);
    CHECK(song.g[G_BPM] == 120 && lnp_tpq == 3u, "TAP: the third: 120 BPM, the clock asked to start (%d, %u)", song.g[G_BPM],
          lnp_tpq);
    CHECK(lnp_tph + 2000u >= 2u * uu && lnp_tph <= 2u * uu + uu / 10u, "TAP: the third tap is beat 3 of the bar (%u)",
          (unsigned)(lnp_tph * 100u / uu));
    mix_block(ob, CTL);
    CHECK(lnp_bg && !song.playing, "TAP: the background clock runs");
    lnp_tpq = 0;
    t = tap_series(110000u, JIT, 7);
    CHECK(song.g[G_BPM] >= 118 && song.g[G_BPM] <= 122, "TAP: 8 taps +-60 ms around 500: the line, 120 (%d)", song.g[G_BPM]);
    CHECK(lnp_tpq == 2u, "TAP: the clock running: the bar's phase asked");
    t = tap_series(120000u, CHG, 7);
    CHECK(song.g[G_BPM] >= 148 && song.g[G_BPM] <= 152, "TAP: 500 ms then 400 ms: off the line, 150 from the new taps (%d)",
          song.g[G_BPM]);
    CHECK(lnp_tph + uu / 20u >= 3u * uu && lnp_tph <= 3u * uu + uu / 10u, "TAP: 8 taps: the count goes on (tap 8: beat 4, %u)",
          (unsigned)(lnp_tph * 100u / uu));
    lnp_tpq = 0;
    lnp_tap(t + 2500u);
    CHECK(lnp_tpq == 1u && song.g[G_BPM] >= 148, "TAP: a tap alone after a pause: the pulse only, the tempo kept");
    lnp_sig_now = 4;                                    /* 6/8: a dotted beat a tap, BPM in beats */
    frames(1);
    tap_series(130000u, DOT, 3);
    CHECK(lnp_tapu == 6u && song.g[G_BPM] == 150, "TAP: 6/8, dotted beats 600 ms apart: 150 BPM (%d)", song.g[G_BPM]);
    CHECK(lnp_tph % (3u * uu) + uu / 20u >= 3u * uu / 2u && lnp_tph % (3u * uu) <= 3u * uu / 2u + uu / 10u,
          "TAP: 6/8, the 4th tap: bar 2's second dotted beat (%u)", (unsigned)(lnp_tph * 100u / uu));
    lnp_set.rsv[0] |= LNP_R0_TAP8;                      /* TAP 8THS: eighths 250 ms apart, 120 */
    frames(1);
    tap_series(140000u, E8, 3);
    CHECK(lnp_tapu == 2u && song.g[G_BPM] == 120 && lnp_ci_c == 1u, "TAP 8THS: 6/8 by eighths: 120 (%d), the count-in too",
          song.g[G_BPM]);
    lnp_set.rsv[0] &= (uint8_t)~LNP_R0_TAP8;
    lnp_sig_now = 5;                                    /* 7/8: eighths */
    frames(1);
    tap_series(150000u, E8, 6);
    CHECK(lnp_tapu == 2u && lnp_bar_e == 7u && song.g[G_BPM] == 120, "TAP: 7/8, eighths 250 ms apart: 120 (%d)",
          song.g[G_BPM]);
    CHECK(lnp_tph % (7u * uu / 2u) >= 3u * uu - uu / 20u && lnp_tph % (7u * uu / 2u) <= 3u * uu + uu / 10u,
          "TAP: 7/8, the 7th tap is the bar's last eighth (%u)", (unsigned)(lnp_tph * 100u / uu));
    lnp_sig_now = 7;                                    /* 8/4, 5/8: added after the others */
    frames(1);
    CHECK(lnp_tapu == 4u && lnp_bar_e == 16u && !strcmp(LNP_SIG[7], "8/4") && !strcmp(LNP_SIG[8], "5/8"),
          "TAP: 8/4, a beat a tap, 16 eighths");
    lnp_sig_now = 8;
    frames(1);
    CHECK(lnp_tapu == 2u && lnp_bar_e == 5u, "TAP: 5/8, eighths");
    song.g[G_SYNC] = 1, mclk.alive = 1, mclk.last_ms = fm1_ms;
    lnp_tpq = 0;
    lnp_tap(160000u);
    CHECK(!lnp_tpq && !strcmp(ui.msg, "EXT CLOCK"), "TAP with an external clock: EXT CLOCK, nothing asked");
    song.g[G_SYNC] = 0, mclk.alive = 0;
    lnp_sig_now = 0;
    frames(1);
    lnp_bgx = 1;
    mix_block(ob, CTL);
    CHECK(!lnp_bg, "TAP: a song loaded, the clock off");
    lnp_tpq = 0, lnp_bgev = 0;
    {   /* (1.0.1, Jim: LINK with the parts hidden) PART LINK is on the song's level then, its LNK 1-3 the song's */
        uint8_t po = lnp_parts_on;
        lnp_parts_on = 0;
        lnp_open_graph(GR_LSCNL);
        CHECK(cur_page()->graph == GR_LSCNL && lnp_level(cur_page()) == 2u, "LINK, the parts hidden: on the song's level");
        lnp_parts_on = 1;
        CHECK(lnp_level(cur_page()) == 3u, "LINK, the parts shown: on the parts' level");
        lnp_parts_on = po;
        lnp_stage = 1;
        frames(2);
    }
}

int main(void)
{
    int16_t keep[NTRK][P_COUNT];
    uint8_t eng[NTRK];
    uint32_t i, k, before;
    char why[160];
    harness_init();
    lnp_parts_on = 1;                                  /* (0.7: the parts hidden by default; these test them) */
    frames(5);

    /* a song: the tracks as they are */
    set_sound(0, 2, 3);
    set_sound(1, 5, 1);
    trk[2].p[P_LEVEL] = 77;
    trk[0].p[P_ROOT] = 2;
    trk[1].p[P_ROOT] = 2;
    trk[2].p[P_ROOT] = 2;
    trk[0].p[P_SCALE] = 2;
    trk[1].p[P_SCALE] = 2;
    trk[2].p[P_SCALE] = 2;
    TDRUM->p[P_E0] = 3;
    song.g[G_BPM] = 128;
    song.g[G_SWING] = 20;
    lnp_sig_now = 4;
    for (k = 0; k < NTRK; k++) {
        memcpy(keep[k], trk[k].p, sizeof keep[k]);
        eng[k] = trk[k].eng_req;
    }
    before = fl_bad;
    CHECK(lnp_put(4, 1) == 0, "save song 5");
    CHECK(lnp_used(4) && !lnp_used(3) && !lnp_used(5), "only song 5 is used");

    /* something else, then the song back */
    set_sound(0, 7, 0);
    set_sound(1, 0, 0);
    trk[2].p[P_LEVEL] = 10;
    TDRUM->p[P_E0] = 0;
    song.g[G_BPM] = 90;
    song.g[G_SWING] = 0;
    lnp_sig_now = 0;
    for (k = 0; k < NPART; k++)
        trk[k].p[P_ROOT] = 0;
    lnp_go(4);
    frames(30);                                          /* (the engine switch fades) */
    for (k = 0; k < NPART; k++) {
        CHECK(trk[k].eng_req == eng[k], "track %u engine %u, want %u", k, trk[k].eng_req, eng[k]);
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept(i) || i == P_LEVEL || i == P_PAN || i == P_MUTE)
                CHECK(trk[k].p[i] == keep[k][i], "track %u p[%u] = %d, want %d", k, i, trk[k].p[i], keep[k][i]);
    }
    CHECK(TDRUM->p[P_E0] == 3, "the drum kit back (%d)", TDRUM->p[P_E0]);
    CHECK(song.g[G_BPM] == 128 && song.g[G_SWING] == 20, "BPM %d swing %d", song.g[G_BPM], song.g[G_SWING]);
    CHECK(lnp_sig_now == 4 && lnp_cur == 4, "time %u, current %u", lnp_sig_now, lnp_cur);
    CHECK(params_check(why, sizeof why), "after a load: %s", why);

    /* every slot, each in its bank; the other songs untouched */
    for (k = 0; k < LNP_SONGS; k++) {
        song.g[G_BPM] = (int16_t)(60 + k);
        CHECK(lnp_put(k, 1) == 0, "save song %u", k + 1);
    }
    for (k = 0; k < LNP_SONGS; k++)
        CHECK(lnp_used(k) && lnp_song(k)->bpm == (int16_t)(60 + k), "song %u bpm %d", k + 1, lnp_song(k)->bpm);
    CHECK(fl_bad == before, "a flash access outside the store ranges");
    for (i = 0x97000u; i < 0xE7000u; i += 0x1000u)       /* (nothing below USR4's old area: projects, samples, presets) */
        if (i < 0xDC000u || i >= 0xE0000u) {
            uint32_t j, w = 0;
            for (j = 0; j < 0x1000u; j++)
                w |= nor[i + j] != 0xFFu;
            if (i >= 0xA0000u && i < 0xDC000u)
                CHECK(!w, "sector %05X (user samples) written", i);
        }

    /* the setlist: the saves added them (lnp_set_add is the page's); through a power cycle */
    lnp_set.n = 0;
    lnp_set.slot[lnp_set.n++] = 4;
    lnp_set.slot[lnp_set.n++] = 26;
    lnp_set.slot[lnp_set.n++] = 0;
    lnp_set_touch();
    fm1_ms += 2000;
    lnp_poll();
    CHECK(!lnp_set_dirty, "setlist saved when quiet");
    memset(&lnp_set, 0, sizeof lnp_set);
    lnp_boot();
    CHECK(lnp_set.n == 3 && lnp_set.slot[0] == 4 && lnp_set.slot[1] == 26 && lnp_set.slot[2] == 0, "setlist after boot: %u",
          lnp_set.n);
    CHECK(lnp_used(26) && lnp_song(26)->bpm == 86, "songs after boot");

    /* an erased song leaves the set */
    CHECK(lnp_put(26, 0) == 0 && !lnp_used(26), "erase song 27");
    lnp_set_clean();
    CHECK(lnp_set.n == 2 && lnp_set.slot[1] == 0, "the set without it");

    /* CUE: while playing a song waits; at STOP it loads */
    lnp_load_now(4);
    song.playing = 1;
    lnp_go(0);
    frames(3);
    CHECK(lnp_cur == 4 && lnp_cue == 0, "cued while playing (cur %u cue %u)", lnp_cur, lnp_cue);
    song.playing = 0;
    frames(3);
    CHECK(lnp_cur == 0 && lnp_cue == LNP_NONE, "loaded at stop (cur %u)", lnp_cur);

    /* a name: edited in NAME (KNOB 2 position, KNOB 3 letter, as PART NAME), saved by itself 1.5 s later, stopped
     * (Jim O1 O2), kept by a later SAVE of the song; SONG's BPM too; all spaces: not named, shown as its slot */
    {
        char b[13];
        int16_t bpm0;
        open_page(GR_LNAME);
        lnp_knob(GR_LNAME, 5, 1);                        /* DEL x 12: empty */
        for (i = 0; i < 12u; i++)
            lnp_knob(GR_LNAME, 5, 1);
        lnp_knob(GR_LNAME, 2, 13);                       /* M */
        lnp_knob(GR_LNAME, 1, 1);
        lnp_knob(GR_LNAME, 2, 1);                        /* A */
        lnp_knob(GR_LNAME, 1, 1);
        lnp_knob(GR_LNAME, 2, 25);                       /* Y */
        lnp_knob(GR_LNAME, 1, 1);
        lnp_knob(GR_LNAME, 2, 15);                       /* O */
        frames(1);
        CHECK(lnp_hdr_t0 != 0, "NAME: a change waits to be saved");
        fm1_ms += 1600;
        frames(1);
        lnp_name(lnp_cur, b);
        CHECK(!strcmp(b, "MAYO") && !lnp_hdr_t0, "NAME saved by itself: \"%s\"", b);
        CHECK(lnp_put(lnp_cur, 1) == 0, "save again");
        lnp_name(lnp_cur, b);
        CHECK(!strcmp(b, "MAYO"), "name kept by SAVE: \"%s\"", b);
        open_page(GR_LSONG);
        bpm0 = song.g[G_BPM];
        lnp_knob(GR_LSONG, 0, 3);
        fm1_ms += 1600;
        frames(1);
        CHECK(lnp_song(lnp_cur)->bpm == song.g[G_BPM] && song.g[G_BPM] != bpm0, "SONG: the BPM saved by itself (%d)",
              lnp_song(lnp_cur)->bpm);
        CHECK(!lnp_unsaved(), "SONG: saved by itself, nothing unsaved (QA QW-V20-E10)");
        lnp_knob(GR_LSONG, 0, -3);
        fm1_ms += 1600;
        frames(1);
        open_page(GR_LNAME);
        lnp_knob(GR_LNAME, 1, -20);
        for (i = 0; i < 13u; i++)
            lnp_knob(GR_LNAME, 5, 1);
        fm1_ms += 1600;
        frames(1);
        lnp_name(lnp_cur, b);
        CHECK(b[0] == 'B' && strlen(b) == 3u, "a name of spaces: shown as the slot (\"%s\", 2.1: B01)", b);
        lnp_knob(GR_LNAME, 1, -20);
        lnp_knob(GR_LNAME, 2, 13);                       /* M */
        lnp_knob(GR_LNAME, 1, 1);
        lnp_knob(GR_LNAME, 2, 1);                        /* A */
        lnp_knob(GR_LNAME, 1, 1);
        lnp_knob(GR_LNAME, 2, 25);                       /* Y */
        lnp_knob(GR_LNAME, 1, 1);
        lnp_knob(GR_LNAME, 2, 15);                       /* O */
        fm1_ms += 1600;
        frames(1);
        lnp_name(lnp_cur, b);
        CHECK(!strcmp(b, "MAYO"), "named again: \"%s\"", b);
    }

    /* the stage: EDIT / GLO walk the set */
    lnp_stage = 1;
    lnp_step(-1);
    CHECK(lnp_cur == 4, "stage: previous (%u)", lnp_cur);
    lnp_step(1);
    CHECK(lnp_cur == 0, "stage: next (%u)", lnp_cur);
    lnp_step(1);
    CHECK(lnp_cur == 0 && strcmp(ui.msg, "LAST BANK") == 0 && ui.msg_t > 80u, "stage: the end of the set stays, said long "
          "enough to read (%u, %s)", lnp_cur, ui.msg);
    {
        uint8_t n0 = lnp_set.n;
        lnp_set.n = 0;
        ui.msg[0] = 0;
        lnp_step(1);
        CHECK(strcmp(ui.msg, "THE LIST IS EMPTY") == 0, "stage: no set, said (%s)", ui.msg);
        lnp_set.n = n0;
    }
    {   /* the song loaded taken out of the set (QA 16-dic): SONG > goes to the one now at its place */
        lnp_set_t keep = lnp_set;
        uint32_t x = 1;
        while (x < LNP_SONGS && (x == 4u || !lnp_used(x)))
            x++;
        CHECK(x < LNP_SONGS, "out of the set: a third song");
        lnp_set.n = 0;
        lnp_set.slot[lnp_set.n++] = 4;
        lnp_set.slot[lnp_set.n++] = 0;
        lnp_set.slot[lnp_set.n++] = (uint8_t)x;
        lnp_want = 1;
        lnp_load_now(0);
        CHECK(lnp_at(lnp_cur, lnp_spos) == 1, "out of the set: loaded at place 2 (%d)", (int)lnp_at(lnp_cur, lnp_spos));
        lnp_set.slot[1] = lnp_set.slot[2], lnp_set.n = 2;   /* (lnp_knob_set's REMOVE) */
        CHECK(lnp_cur == 0 && lnp_at(lnp_cur, lnp_spos) < 0, "out of the set: still loaded, no place");
        lnp_step(1);
        CHECK(lnp_cur == x && lnp_at(lnp_cur, lnp_spos) == 1, "out of the set: SONG > the song now at its place (%u)",
              lnp_cur);
        lnp_set = keep;
        lnp_want = 0;
        lnp_load_now(lnp_set.slot[0]);
    }
    {   /* a song twice in the set: GLO / EDIT go by place (QA, Jim's set [S1,S1,S2,S3,S2] 2026-12-06) */
        lnp_set_t keep = lnp_set;
        uint8_t pl[4];
        lnp_set.n = 0;
        lnp_set.slot[lnp_set.n++] = 4;
        lnp_set.slot[lnp_set.n++] = 4;
        lnp_set.slot[lnp_set.n++] = 0;
        lnp_set.slot[lnp_set.n++] = 4;
        lnp_want = 0;
        lnp_load_now(4);
        for (i = 0; i < 3u; i++) {
            lnp_step(1);
            pl[i] = (uint8_t)lnp_at(lnp_cur, lnp_spos);
        }
        CHECK(pl[0] == 1 && pl[1] == 2 && pl[2] == 3 && lnp_cur == 4, "stage: the same song twice, GLO goes on by "
              "place (%u %u %u)", pl[0], pl[1], pl[2]);
        lnp_step(1);
        CHECK(lnp_spos == 3 && strcmp(ui.msg, "LAST BANK") == 0, "stage: the last place, said (%u)", lnp_spos);
        lnp_step(-1);
        lnp_step(-1);
        CHECK(lnp_spos == 1 && lnp_cur == 4, "stage: EDIT back by place too (%u)", lnp_spos);
        song.playing = 1;
        lnp_step(1);
        CHECK(lnp_cue == 0 && lnp_qpos == 2, "stage: playing, GLO cues the next place (cue %u at %u)", lnp_cue, lnp_qpos);
        lnp_step(1);
        CHECK(lnp_cue == 4 && lnp_qpos == 3 && lnp_cur == 4, "stage: playing, the same song at a later place waits (cue "
              "%u at %u)", lnp_cue, lnp_qpos);
        lnp_step(-1);
        lnp_step(-1);
        CHECK(lnp_cue == LNP_NONE && lnp_spos == 1, "stage: back to the place playing, nothing waits (cue %u)", lnp_cue);
        lnp_step(1);
        lnp_step(1);
        song.playing = 0;
        lnp_load_now(lnp_cue);
        CHECK(lnp_cur == 4 && lnp_spos == 3 && lnp_cue == LNP_NONE, "stage: the cue loaded, at its place (%u)", lnp_spos);
        lnp_set = keep;
        lnp_load_now(0);
    }
    frames(2);
    lnp_stage = 0;

    /* the pages, turned at random (GO buttons too): values in range, the set clean */
    srand(7);
    for (i = 0; i < 6000u; i++) {
        static const uint8_t G[4] = {GR_LSET, GR_LSONG, GR_LLIB, GR_LNAME};
        if (i % 200u == 0u)
            open_page(G[(i / 200u) % 4u]);
        encs[panel.enc[EN_K1 + (uint32_t)rand() % 4u]] += (rand() % 7) - 3;
        if (rand() % 50 == 0)
            song.playing ^= 1u;
        if (rand() % 300 == 0) {
            lnp_stage = 1;
            frames(1);
            lnp_stage_tap(rand() % 2 ? LY_ERASE : LY_MIX);
            lnp_stage = 0;
        }
        frames(1);
        if (!params_check(why, sizeof why)) {
            CHECK(0, "fuzz %u: %s", i, why);
            break;
        }
        for (k = 0; k < lnp_set.n; k++)
            if (lnp_set.slot[k] >= LNP_SONGS || !lnp_used(lnp_set.slot[k])) {
                CHECK(0, "fuzz %u: set position %u holds %u", i, k, lnp_set.slot[k]);
                break;
            }
        CHECK(song.g[G_BPM] >= GP[G_BPM].min && song.g[G_BPM] <= GP[G_BPM].max && lnp_sig_now < LNP_NSIG &&
              lnp_pos <= lnp_set.n + 1u && lnp_slot < LNP_SONGS, "fuzz %u: page state", i);
    }
    CHECK(fl_bad == before, "a flash access outside the store ranges (fuzz)");

    /* Show: HOME held 3 s; the stage controls only; nothing written; kept through a power cycle */
    song.playing = 0;
    frames(5);
    lnp_set.n = 0;
    lnp_set_add(4);
    lnp_set_add(0);
    lnp_load_now(4);
    {                                                    /* RF-11: unsaved changes before Show */
        int16_t lv = trk[0].p[P_LEVEL];
        CHECK(!lnp_unsaved(), "a song just loaded: nothing unsaved");
        {                                                /* every engine, saved and loaded back: nothing unsaved */
            uint32_t e, t1, bad = 0;
            for (e = 0; e < NENGINES; e++) {
                for (t1 = 0; t1 < 3u; t1++)
                    set_sound(t1, eng_live(e + t1), (e * 3u + t1) % ENGINES[eng_live(e + t1)]->npresets);   /* (1.1) */
                lnp_put(6, 1);
                lnp_load_now(6);
                frames(3);
                if (lnp_unsaved())
                    bad |= 1u << e;
            }
            CHECK(!bad, "save + load of every engine: nothing unsaved (engines %x)", bad);
            lnp_put(6, 0);
            lnp_load_now(4);
        }
        trk[0].p[P_LEVEL] = (int16_t)(lv - 9);
        CHECK(lnp_unsaved(), "a level changed: unsaved");
        hold_home(3200);
        CHECK(lnp_ask && !lnp_show, "HOME held 3 s, unsaved: asked, still rehearsal");
        press(B_HOME);
        CHECK(!lnp_ask && !lnp_show && trk[0].p[P_LEVEL] == lv - 9, "HOME: cancelled, the change kept");
        hold_home(3200);
        press(B_EDIT);
        CHECK(!lnp_ask && lnp_show && trk[0].p[P_LEVEL] == lv, "EDIT: discarded, Show (%d, was %d)", trk[0].p[P_LEVEL], lv);
        hold_home(3200);
        CHECK(!lnp_show, "back to rehearsal");
        trk[0].p[P_LEVEL] = (int16_t)(lv - 9);
        hold_home(3200);
        press(B_GLO);
        CHECK(!lnp_ask && lnp_show && !lnp_unsaved() && lnp_cur == 4, "GLO: saved, Show, the same song");
        hold_home(3200);
        trk[0].p[P_LEVEL] = (int16_t)(lv - 5);           /* (1.4.3, QA A6) SAVE on NOT SAVED: saved, Show, as GLO */
        hold_home(3200);
        CHECK(lnp_ask && !lnp_show, "A6: asked again");
        press(B_SAVE);
        CHECK(!lnp_ask && lnp_show && !lnp_unsaved() && lnp_cur == 4, "A6: SAVE: saved, Show, the same song (%s)", ui.msg);
        hold_home(3200);
        trk[0].p[P_LEVEL] = lv;
        lnp_put(4, 1);
        CHECK(!lnp_show && !lnp_unsaved(), "rehearsal again, the song as it was");
        {   /* (1.4.4, QA QF-04) rehearsal, edits not saved: a song picked by the pedal, a PC, < > or a pad asks first;
             * (1.4.5) SETLIST's GO and SAVE on a row of SETLIST too */
            int32_t at = lnp_at(lnp_cur, lnp_spos), d;
            uint32_t c0 = lnp_cur, k;
            CHECK(lnp_set.n >= 2u && at >= 0, "QF-04: a set, the song in it (%u, at %d)", lnp_set.n, at);
            d = at + 1 < (int32_t)lnp_set.n ? 1 : -1;
            for (k = 0; k < 5u; k++) {                   /* SONG+ (lnp_step), PART# hidden / a pad (lnp_set_go), PC,
                                                          * SETLIST's GO (KNOB 4), SAVE on its row (lnp_level_down) */
                trk[0].p[P_LEVEL] = (int16_t)(lv - 7);
                ui.msg[0] = 0, lnp_nsv = 0;
                if (k == 0)
                    lnp_step(d);
                else if (k == 1)
                    lnp_set_go((uint32_t)(at + d));
                else if (k == 2)
                    lnp_mq[lnp_mq_w % LNP_MQ] = 0x8000u | (uint32_t)(at + d), lnp_mq_w++;
                else if (k == 3)
                    lnp_pos = (uint8_t)(at + d), lnp_knob_set(3u, 1);
                else
                    lnp_pos = (uint8_t)(at + d), lnp_level_down(GR_LSET);
                frames(3);
                CHECK(lnp_cur == c0 && lnp_cue == LNP_NONE && trk[0].p[P_LEVEL] == lv - 7 &&
                          !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"), "QF-04 (%u): asked, nothing loaded (%s)", k, ui.msg);
                fm1_ms += 3600;                          /* (its 3.5 s over, 2.3.1 (was 2 s): asks again) */
                if (k == 0)
                    lnp_step(d);
                else if (k == 1)
                    lnp_set_go((uint32_t)(at + d));
                else if (k == 2)
                    lnp_mq[lnp_mq_w % LNP_MQ] = 0x8000u | (uint32_t)(at + d), lnp_mq_w++;
                else if (k == 3)
                    lnp_pos = (uint8_t)(at + d), lnp_knob_set(3u, 1);
                else
                    lnp_pos = (uint8_t)(at + d), lnp_level_down(GR_LSET);
                frames(3);
                CHECK(lnp_cur == c0 && lnp_nsv, "QF-04 (%u): 2 s later: asked again", k);
                if (k == 3)
                    fm1_ms += 500;                       /* (2.2, Auditor L4 of 2.1: KNOB 4's answer a detent after a
                                                          * rest, as the bank wheel's; the same turn does not answer) */
                if (k == 0)
                    lnp_step(d);
                else if (k == 1)
                    lnp_set_go((uint32_t)(at + d));
                else if (k == 2)
                    lnp_mq[lnp_mq_w % LNP_MQ] = 0x8000u | (uint32_t)(at + d), lnp_mq_w++;
                else if (k == 3)
                    lnp_pos = (uint8_t)(at + d), lnp_knob_set(3u, 1);
                else
                    lnp_pos = (uint8_t)(at + d), lnp_level_down(GR_LSET);
                frames(3);
                CHECK(lnp_cur == lnp_set.slot[at + d] && lnp_at(lnp_cur, lnp_spos) == at + d,
                      "QF-04 (%u): again within 2 s: the song (%u)", k, lnp_cur);
                lnp_want = (uint8_t)at;
                lnp_load_now(c0);
                frames(3);
            }
            lnp_show = 1;                                /* (Show: never asked) */
            trk[0].p[P_LEVEL] = (int16_t)(lv - 7);
            lnp_step(d);
            frames(3);
            CHECK(lnp_cur == lnp_set.slot[at + d], "QF-04: Show: the song at once (%u)", lnp_cur);
            lnp_show = 0;
            lnp_want = (uint8_t)at;
            lnp_load_now(c0);
            frames(3);
            CHECK(lnp_cur == c0 && !lnp_unsaved(), "QF-04: back on the song, as saved");
            {   /* (1.4.4, the coordinator) a tempo tapped alone: the song goes at once */
                int16_t b0 = song.g[G_BPM];
                song.g[G_BPM] = (int16_t)(b0 + 6);
                CHECK(lnp_unsaved(), "QF-04: the tempo moved: unsaved");
                ui.msg[0] = 0, lnp_nsv = 0;
                lnp_step(d);
                frames(3);
                CHECK(lnp_cur == lnp_set.slot[at + d] && strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"),
                      "QF-04: only the tempo: not asked (%u, %s)", lnp_cur, ui.msg);
                lnp_want = (uint8_t)at;
                lnp_load_now(c0);
                frames(3);
                CHECK(lnp_cur == c0 && !lnp_unsaved(), "QF-04: back, as saved (%d)", song.g[G_BPM]);
            }
        }
        /* (1.4.4, QA QF-05: the faders' Show values given back) in 2.0: lnp_pads.c, tests/lnp_pads_test.c */
    }
    {                                                    /* 0.7: the parts hidden (Jim 2026-12-08) */
        uint32_t i, sn = LNP_SNDS, w;
        const lnp_song_t *s4 = lnp_song(4);
        lnp_load_now(4);
        frames(3);
        lnp_scn[1] = lnp_scn[0];                         /* (a second part, hidden) */
        lnp_scn[1].used = LNP_SCN_USED;
        lnp_parts_on = 0;
        CHECK(lnp_scn_count() == 1u, "hidden: one part (%u)", lnp_scn_count());
        for (i = 0; i < NPAGES && PAGES[i].graph != GR_LSCN; i++)
            ;
        CHECK(i < NPAGES && lnp_level(&PAGES[i]) == LNP_LV_OFF, "hidden: PARTS walked by nobody");
        for (i = 0; i < NPAGES && PAGES[i].graph != GR_LSCN2; i++)
            ;
        CHECK(i < NPAGES && lnp_level(&PAGES[i]) == 2u, "hidden: the drums on the song's level");
        track_select(0);
        lnp_level_down(GR_LSONG);
        CHECK(cur_page()->graph == GR_LSND && lnp_pick_lv() == 1u,   /* (2.1: PLACES, the bank's level, was 3 of 4; */
              "hidden: SAVE on BANK opens BANK PRESETS, pick 1 (%u)", lnp_pick_lv());   /* 2.2: the lists' 1/4) */
        lnp_home_tap();
        CHECK(lnp_stage, "hidden: HOME on BANK PRESETS, STAGE (2.2; 2.1 the lists, the song's page before)");
        lnp_stage = 0;
        for (w = 0; w < LNP_SNDS; w++)                   /* (a synth sound T1 does not play) */
            if (s4->snd[w].kind == LNP_SND_PART && w != lnp_tsnd[0]) {
                sn = w;
                break;
            }
        {
            int pk = sn < LNP_SNDS && lnp_snd_pick(sn);
            frames(3);
            CHECK(pk && lnp_place == sn && lnp_tsnd[lnp_place_trk(sn) % NPART] == sn,
                  "hidden: sound %u chosen, on a player (%d, %u)", sn, pk, lnp_place);
            CHECK(!lnp_unsaved(), "hidden: another sound chosen: navigation, not unsaved (2.0, coordinator)");
        }
        lnp_put(4, 1);
        CHECK(lnp_scn[0].snd[0] == sn, "hidden: SAVE keeps what T1 plays as the song's (%u)", lnp_scn[0].snd[0]);
        lnp_set_save();
        lnp_load_now(0);
        lnp_load_now(4);
        frames(3);
        CHECK(lnp_place == sn && lnp_place_trk(sn) < NPART && lnp_scn_count() == 1u,
              "hidden: loaded again, sound %u chosen (%u, on %u)", sn, lnp_place, lnp_place_trk(sn));
        lnp_spos = 0, lnp_cue = LNP_NONE;
        lnp_scene_step(1);                               /* (ENV / LFO, the pedal's PART+: the next song) */
        CHECK(lnp_cur == 0u || lnp_cue == 0u, "hidden: the next part is the set's next song (cur %u cue %u)", lnp_cur, lnp_cue);
        lnp_load_now(4);
        lnp_parts_on = 1;
        CHECK(lnp_scn_count() == 2u, "shown again: the hidden part is there");
        memset(&lnp_scn[1], 0, sizeof lnp_scn[1]);
        lnp_set_save();
    }
#if !BOARD_SMK37
    {                                                    /* 1.0 (DevOps): an SMK's set through an FM-1 keeps its pads */
        lnp_setobj_t *o = (lnp_setobj_t *)(uintptr_t)lnp_setobj_xip;   /* mode and KEY VELOCITY (ext[6], ext[7]): */
        CHECK(o != 0, "the setlist object there");       /* (the host's flash is RAM: as an SMK wrote it) */
        if (o)
            o->ext[6] = 0xA2u, o->ext[7] = 0xC1u;
        lnp_set_save();
        CHECK(lnp_setobj_xip && lnp_setobj_xip->ext[6] == 0xA2u && lnp_setobj_xip->ext[7] == 0xC1u,
              "FM-1: the SMK's ext[6..7] kept on a save (%x %x)", lnp_setobj_xip ? lnp_setobj_xip->ext[6] : 0u,
              lnp_setobj_xip ? lnp_setobj_xip->ext[7] : 0u);
    }
#endif
    {                                                    /* 0.7: 16 sounds a song, 8..16 by reference (Jim 2026-12-08) */
        const lnp_song_t *s4;
        uint32_t e = 0, pi = 2, u0;
        char nm[16];
        lnp_load_now(4);
        frames(3);
        track_select(0);
        for (e = 0; e < NENGINES && (ENGINES[e]->npresets < 3u || e == trk[0].eng_req); e++)
            ;
        set_engine_of(TSEL, e);
        apply_preset_to(TSEL, pi);
        frames(2);
        CHECK(lnp_put_snd(8, 0) == 0, "STORE into sound 9: done");
        s4 = lnp_song(4);
        CHECK(s4->snd[8].kind == LNP_SND_PART && !s4->snd[8].user && s4->snd[8].engine == e && s4->snd[8].preset == pi &&
              lnp_snd_kind(s4, 8) == LNP_SND_PART, "sound 9: a reference to engine %u preset %u (%u %u %u)", e, pi,
              s4->snd[8].kind, s4->snd[8].engine, s4->snd[8].preset);
        lnp_snd_label(nm, 4, 8);
        CHECK(!strncmp(nm, ENGINES[e]->presets[pi].name, 8), "sound 9 named as its preset (%s)", nm);
        CHECK(lnp_snd_kind(s4, 9) == LNP_SND_EMPTY && lnp_snd_kind(s4, 15) == LNP_SND_EMPTY, "sounds 10, 16: empty");
        lnp_snd_pick(0);
        frames(2);
        u0 = trk[0].eng_req;
        CHECK(lnp_snd_pick(8) && trk[0].eng_req == e && trk[0].preset == pi && lnp_tsnd[0] == 8u,
              "sound 9 onto T1: engine %u preset %u (was %u)", trk[0].eng_req, trk[0].preset, u0);
        lnp_scn[0].snd[1] = 8;
        lnp_scene_apply(0, 1);
        frames(2);
        CHECK(trk[1].eng_req == e && trk[1].preset == pi && lnp_tsnd[1] == 8u, "a part with sound 9 on T2: loaded");
        CHECK(lnp_put_snd(8, LNP_NONE) == 0 && lnp_snd_kind(lnp_song(4), 8) == LNP_SND_EMPTY, "CLEAR sound 9: empty");
        track_select(0);
        CHECK(up_store(5, "MYPAD") == 0 && up_load_to(TSEL, 5) == 0 && user_of(TSEL) == 5u, "a user sound (slot 6) on T1");
        CHECK(lnp_put_snd(9, 0) == 0 && lnp_su(&lnp_song(4)->snd[9]) == 6u &&
              lnp_snd_kind(lnp_song(4), 9) == LNP_SND_PART, "STORE into sound 10: a reference to user sound 6");
        lnp_snd_label(nm, 4, 9);
        CHECK(!strncmp(nm, "MYPAD", 5), "sound 10 named as the user sound (%s)", nm);
        CHECK(up_put(5, 0, 0) == 0 && lnp_snd_kind(lnp_song(4), 9) == LNP_SND_EMPTY, "the user sound erased: sound 10 empty");
        lnp_snd_label(nm, 4, 9);
        CHECK(!strcmp(nm, "EMPTY"), "and shown as EMPTY (%s) (2.0, coordinator on QA QW-V20-E9, E19: was --)", nm);
        CHECK(!lnp_snd_pick(9), "an erased reference: nothing loaded");
        lnp_load_now(4);
        frames(3);
        {                                                /* (1.4.1) BROWSE: KNOB 1 plays the row (kept when left) */
            uint32_t e0, u0;
            track_select(0);
            CHECK(up_store(2, "UA") == 0, "1.1: a user sound in slot 3");
            e0 = trk[0].eng_req, u0 = trk[0].user;
            open_page(GR_BROWSE);
            frames(2);
            lnp_brw_knob(1, 1);                          /* TYPE: USER (2.1: ALL USER .. FAV) */
            frames(2);
            CHECK(lnp_btype == 2u && lnp_bok(LNP_BO + 2u), "1.4.1: BROWSE, TYPE USER: U03 shown (%u)", lnp_btype);
            while (lnp_bsel < LNP_BO + 2u && lnp_bnext((int32_t)lnp_bsel, 1) <= LNP_BO + 2u)
                lnp_brw_knob(0, 1);
            frames(2);
            CHECK(lnp_bsel == LNP_BO + 2u && user_of(TSEL) == 2u, "1.4.1: KNOB 1 onto U03: it plays (user %u)", trk[0].user);
            open_page(GR_LSND);
            frames(2);
            CHECK(trk[0].user == u0 && trk[0].eng_req == e0, "1.4.1 (2.1, QA N21-02: replaces \"kept when left\"): "
                  "BROWSE left but by its SAVE: the sound before it back (user %u eng %u, was %u %u)", trk[0].user,
                  trk[0].eng_req, (unsigned)u0, (unsigned)e0);
            open_page(GR_BROWSE);                        /* (the row's sound on the track again, as the test goes on) */
            frames(2);
            while (lnp_bsel != LNP_BO + 2u && lnp_bnext((int32_t)lnp_bsel, 1) <= LNP_BO + 2u)
                lnp_brw_knob(0, 1);
            frames(2);
            lnp_bun_take();                              /* (kept: what a SAVE there keeps) */
            open_page(GR_LSND);
            frames(2);
            CHECK(user_of(TSEL) == 2u, "1.4.1: U03 kept (a SAVE's keep: lnp_bun_take) (user %u)", trk[0].user);
            {                                            /* (1.1) TO: another song's sound (SEND TO, the track's sound) */
                uint32_t k2, n0;
                char v[8], nm[13];
                for (k2 = 0; k2 < LNP_SONGS && (k2 == lnp_cur || !lnp_used(k2)); k2++)
                    ;
                CHECK(k2 < LNP_SONGS, "1.1: another song there (%u)", (unsigned)k2);
                song.playing = 0;
                lnp_ldest = (uint16_t)(k2 * LNP_SNDS + 2u);
                lnp_ldst_txt(v);
                lnp_name(k2, nm);
                CHECK(strlen(v) >= 3u && !strcmp(v + strlen(v) - 2u, "03") && v[0] == nm[0], "1.1: TO says %s (%s)", v, nm);
                open_page(GR_BROWSE);
                frames(2);
                CHECK(lnp_ldst() / LNP_SNDS == lnp_cur, "1.2.3: BROWSE entered: TO on the song's sound again (%u)", lnp_ldst());
                lnp_ldest = (uint16_t)(k2 * LNP_SNDS + 2u); /* (1.2.3: turned there on the page) */
                lnp_lconf = 0;
                lnp_lib_store(), lnp_lib_store();
                CHECK(lnp_song(k2)->snd[2].kind == LNP_SND_PART && lnp_su(&lnp_song(k2)->snd[2]) == 3u &&
                      !strncmp(ui.msg, "STORED IN ", 10),
                      "1.1: TO into another song's sound 3: U03, linked (%s)", ui.msg);
                lnp_ldest = (uint16_t)(k2 * LNP_SNDS + 10u);
                lnp_lib_store(), lnp_lib_store();
                CHECK(lnp_su(&lnp_song(k2)->snd[10]) == 3u,
                      "1.1: and into its sound 11: a reference to the slot");
                lnp_ldest = (uint16_t)(k2 * LNP_SNDS + 15u);
                for (n0 = 0; n0 < 3u; n0++)
                    lnp_ldst_knob(1);
                CHECK(lnp_ldst() >= LNP_LDST_USER || lnp_ldst() / LNP_SNDS != k2, "1.1: KNOB on: past the song's 16");
                lnp_ldest = 0xFFFFu;
            }
            up_put(2, 0, 0);
            lnp_load_now(4);
            frames(3);
        }
    }
    hold_home(1500);
    CHECK(!lnp_show, "HOME held 1.5 s: still rehearsal");
    hold_home(3200);
    CHECK(lnp_show && lnp_stage, "HOME held 3 s: Show (2.7.x, Jim: a preset edited, up_put behind PRESETS, not asked)");
    {
        uint32_t w = fl_erases + fl_progs, k1, bpm;
        int16_t lvl = trk[0].p[P_LEVEL], e0 = trk[0].p[P_E0];
        for (k1 = 0; k1 < 40u; k1++) {                   /* KNOB 1: the STAGE's FILTER, not the sound (ALGORITHM and
                                                          * PRESETS: the track and its sound, Jim 2026-12-05) */
            encs[panel.enc[EN_K1]] += 3;
            frames(1);
        }
        CHECK(trk[0].p[P_LEVEL] == lvl && trk[0].p[P_E0] == e0 && song.sel == 0, "Show: the knobs change nothing");
        press(B_GLO);
        CHECK(lnp_cur == 0, "Show: GLO, the next song (%u)", lnp_cur);
        press(B_EDIT);
        CHECK(lnp_cur == 4, "Show: EDIT, the previous song (%u)", lnp_cur);
        press(B_PLAY);
        frames(10);
        CHECK(song.playing, "Show: PLAY plays");
        press(B_GLO);
        CHECK(lnp_cur == 4 && lnp_cue == 0, "Show: playing, GLO cues (cur %u cue %u)", lnp_cur, lnp_cue);
        press(B_GLO);
        CHECK(lnp_cur == 0 && lnp_cue == LNP_NONE, "Show: GLO again loads it at once (cur %u)", lnp_cur);
        bpm = (uint32_t)song.g[G_BPM];
        for (k1 = 0; k1 < 4u; k1++) {                    /* REC: tap tempo, 500 ms apart: 120 */
            uint32_t t0 = fm1_ms;
            press(B_REC);
            while (fm1_ms - t0 < 500u)
                frames(1);
        }
        CHECK(song.g[G_BPM] * 4 >= 115 * lnp_tapu && song.g[G_BPM] * 4 <= 122 * lnp_tapu,   /* (1.0.1: in the song's figure) */
              "Show: REC taps ~120 BPM (the harness: 16 ms frames) (%d, was %u, figure %u)", song.g[G_BPM], bpm, lnp_tapu);
        press(B_PLAY);
        frames(10);
        press(B_SAVE);
        press(B_FX);
        press(B_SEQ);
        CHECK(lnp_show && !ui.menu, "Show: the other buttons are locked");
        press(B_HOME);
        CHECK(lnp_show_list, "Show: HOME shows the setlist");
        press(B_HOME);
        CHECK(!lnp_show_list, "Show: HOME again, the stage");
        for (k1 = 0; k1 < 300u; k1++)
            frames(1);
        CHECK(fl_erases + fl_progs == w, "Show: no flash write (%u)", fl_erases + fl_progs - w);
    }
    memset(&lnp_set, 0, sizeof lnp_set);
    lnp_show = 0;
    lnp_boot();
    CHECK(lnp_show && lnp_cur == 4, "power cycle in Show: Show again, the set's first song (show %u cur %u)", lnp_show,
          lnp_cur);
    hold_home(3200);
    CHECK(!lnp_show && lnp_stage, "HOME held 3 s in Show: rehearsal, on STAGE");
    lnp_boot();
    CHECK(!lnp_show && lnp_stage && lnp_cur == 4, "power cycle in rehearsal: rehearsal, STAGE on the set's first song (%u)",
          lnp_cur);
    {                                                    /* UX v0.2 level A: the sequencer out of the interface */
        uint32_t k1, bpm;
        static const uint8_t held[3] = {B_SEQ, B_EDIT, B_SAVE};
        open_page(GR_TRK);
        {
            int16_t len0 = TSEL->p[P_SLEN];
            for (k1 = 0; k1 < 20u; k1++) {
                encs[panel.enc[EN_K3]] += 2;
                frames(1);
            }
            CHECK(TSEL->p[P_SLEN] == len0, "TRACKS: KNOB 3 leaves the pattern's length alone (%d, was %d)", TSEL->p[P_SLEN], len0);
        }
        press(B_SEQ);                                    /* (nav) SEQ: GROOVES, then the drum GRID, and back */
        CHECK(!lnp_stage && !ui.home && cur_page()->graph == GR_LGRV, "SEQ tapped: GROOVES");
        press(B_SEQ);
        CHECK(on_drum_page() && drum_page == 0u && grid_keys_on(), "GROOVES, SEQ again: the drum GRID");
        press(B_SEQ);
        CHECK(on_drum_page() && drum_page == 1u, "GRID, SEQ again: KIT (2.3, UX D7: the next page, round; 2.2: GROOVES)");
        press(B_SEQ);
        press(B_HOME);                                   /* (2.1, Jim 2026-12-18: HOME back where SEQ opened them; 2.0: */
        CHECK(!lnp_stage && cur_page()->scope == SC_TRK, "GRID, HOME: back on TRACKS (MIX), where SEQ was tapped");   /* the
                                                         * tree, PARTS) */
        press(B_SEQ);
        press(B_HOME);
        CHECK(!lnp_stage && cur_page()->scope == SC_TRK, "GROOVES, HOME: back on TRACKS (MIX), where SEQ was tapped");
        open_page(GR_LSCN);
        press(B_SEQ);
        press(B_HOME);
        CHECK(!lnp_stage && cur_page()->graph == GR_LSCN, "GROOVES from PARTS, HOME: PARTS");
        lnp_open_graph(GR_LSCN2);
        press(B_SAVE);
        press(B_HOME);
        CHECK(!lnp_stage && cur_page()->graph == GR_LSCN2, "GROOVE by the tree (DRUMS > SAVE), HOME: back on DRUMS, where "
              "they were opened (2.3, UX D6; 2.2: up, PARTS)");
        go_home();
        for (k1 = 0; k1 < 3u; k1++) {
            hold_btn(held[k1], 1);
            frames(60);
            CHECK(layer_now() == LY_PLAY && ui.layer == LY_PLAY && ly_lock == LY_PLAY,
                  "button %u held: no layer (steps, erase, sections), the keys play", held[k1]);
            hold_btn(held[k1], 0);
            frames(5);
        }
        hold_btn(B_GLO, 1);
        frames(5);
        CHECK(layer_now() == LY_PLAY, "GLO held: no layer (SLOOP's mute / solo gone, Jim 2026-12-04)");
        hold_btn(B_GLO, 0);
        frames(30);
        open_page(GR_TRK);
        press(B_SAVE);
        CHECK(!ui.home && cur_page()->graph == GR_LSCN, "SAVE from TRACKS (MIX, the song's level): PARTS");
        press(B_SAVE);
        press(B_HOME);
        CHECK(cur_page()->graph == GR_LSCN, "SOUNDS, HOME: PARTS (the tree, not where it came from)");
        open_page(GR_TRK);
        press(B_EDIT);
        CHECK(!ui.home && (cur_page()->fam == FAM_EDIT || on_drum_page()), "TRACKS, EDIT: the track's sound");
        press(B_HOME);
        CHECK(cur_page()->scope == SC_TRK, "EDIT, HOME: back on TRACKS (2.1, where EDIT was tapped; the tree, SOUNDS, "
                                           "before)");
        open_page(GR_LSND);
        press(B_EDIT);
        press(B_HOME);
        CHECK(cur_page()->graph == GR_LSND, "SOUNDS > EDIT, HOME: SOUNDS");
        press(B_EDIT);
        press(B_SAVE);
        press(B_SAVE);
        CHECK(strcmp(ui.msg, "HOLD SAVE TO SAVE") == 0, "EDIT, SAVE: how to save (%s)", ui.msg);
        go_home();
        lnp_stage = 1;
        lnp_pos = 0;
        press(B_SAVE);                                   /* (2.2: the parts shown here, BANK PRESETS is SOUNDS below */
        CHECK(!lnp_stage && cur_page()->graph == GR_LLIB, "STAGE, SAVE: BANKS (2.2, parts shown; 2.1 PRESETS, the SETLIST "
              "before)");                                /* them: the lists BANKS 1/3, ALL PRESETS, BANK ORDER) */
        encs[panel.enc[EN_PRESET]] += 2, frames(2), fm1_ms += 200;   /* (the banks' wheel: BANK ORDER; 2.1, the wheels
                                                          * swapped on the lists, lnp_stage.c lnp_lists_wheel) */
        CHECK(cur_page()->graph == GR_LSET && lnp_pos < lnp_set.n && lnp_set.slot[lnp_pos] == lnp_cur,
              "the banks' wheel +2: BANK ORDER, on the song loaded (pos %u)", (unsigned)lnp_pos);
        press(B_HOME);
        press(B_SAVE);
        CHECK(cur_page()->graph == GR_LLIB, "STAGE, SAVE again: BANKS, not the page last shown (2.2)");
        open_page(GR_LSET);
        press(B_SAVE);
        CHECK(cur_page()->graph == GR_LSET, "BANK LIST, SAVE: LOAD, the list stays (2.1; SONG before)");
        open_page(GR_LSONG);
        press(B_SAVE);
        CHECK(cur_page()->graph == GR_LSCN && lnp_scn_sel == lnp_scene, "SONG, SAVE: its PARTS");
        open_page(GR_LSET);                              /* (nav) SAVE tapped: LOAD (2.1) */
        lnp_pos = 0;
        press(B_SAVE);
        CHECK(cur_page()->graph == GR_LSET && lnp_cur == lnp_set.slot[0], "BANK LIST, SAVE: LOAD, the list stays (%u)",
              (unsigned)cur_page()->graph);
        open_page(GR_LSONG);
        bpm = song.g[G_BPM];
        for (k1 = 0; k1 < 12u; k1++) {
            encs[panel.enc[EN_PRESET]] += 1;
            frames(2);
            CHECK((!ui.home && lnp_level(cur_page()) == 2u) || cur_page()->scope == SC_TRK || ui.home,
                  "SONG: SELECT stays on the song's pages, MIX the last (2.0, QA QF-51; 1.x: no MIX) (%u)",
                  (unsigned)cur_page()->graph);
        }
        CHECK((cur_page()->scope == SC_TRK || ui.home) && song.g[G_BPM] == bpm,
              "SONG: SELECT ends on MIX, the tempo untouched (2.0, QA QF-51; 1.x: on NAME)");
        encs[panel.enc[EN_PRESET]] -= 1;
        frames(2);
        CHECK(cur_page()->graph == GR_LNAME && !ui.home, "MIX, SELECT back: NAME (%u)", (unsigned)cur_page()->graph);
        encs[panel.enc[EN_PRESET]] -= 1;
        frames(2);
        CHECK(cur_page()->graph == GR_LSONG, "NAME, SELECT back: SONG (%u)", (unsigned)cur_page()->graph);
        {                                                /* SONG KNOB 2: the song's SWING; NAME KNOB 1: its SIG */
            int16_t sw = song.g[G_SWING];
            uint8_t sg = lnp_sig_now;
            lnp_knob(GR_LSONG, 1, 5);
            CHECK(song.g[G_SWING] == (int16_t)clamp(sw + 5, GP[G_SWING].min, GP[G_SWING].max), "SONG KNOB 2: SWING");
            song.g[G_SWING] = sw;
            lnp_knob(GR_LNAME, 0, 1);
            CHECK(lnp_sig_now == (sg + 1u < LNP_NSIG ? sg + 1u : sg), "NAME KNOB 1: the time signature");
            lnp_sig_now = sg;
        }
        {                                                /* SETLIST + NEW SONG (SAVE): a copy, in the set, its NAME */
            uint32_t used0 = 0, used1 = 0, q, n0 = lnp_set.n, c0 = lnp_cur;
            for (q = 0; q < LNP_SONGS; q++)
                used0 += lnp_used(q);
            if (lnp_scn_count() > 1u)
                lnp_scene_apply(1, 1);                   /* (Jim N4: the song before on its PART 2) */
            open_page(GR_LSET);
            lnp_knob(GR_LSET, 0, 40);                    /* (the last row) */
            CHECK(lnp_pos == lnp_set.n && !lnp_spk, "SETLIST: the last row is ADD SONG, one row (%u)", (unsigned)lnp_pos);
            song.playing = 0;
            press(B_SAVE);                               /* (1.2.1, Jim: SAVE on ADD SONG, the songs to pick from) */
            CHECK(lnp_spk && cur_page()->graph == GR_LSET && lnp_set.n == n0, "1.2.1 ADD SONG, SAVE: the picker, nothing added");
            {
                uint32_t k = lnp_addk, j;
                for (j = 0; j < lnp_set.n && lnp_set.slot[j] != k; j++)
                    ;
                CHECK(k == 0xFFu || (lnp_used(k) && j == lnp_set.n), "1.2.1 picker: on the first song not in the set (%u)", k);
            }
            lnp_knob(GR_LSET, 0, -40);
            CHECK(lnp_addk == 0xFFu, "1.2.1 picker: NEW SONG first (%u)", (unsigned)lnp_addk);
            press(B_SAVE);
            for (q = 0; q < LNP_SONGS; q++)
                used1 += lnp_used(q);
            CHECK(used1 == used0 + 1u && lnp_set.n == n0 + 1u && lnp_set.slot[n0] == lnp_cur && lnp_cur != c0 &&
                  cur_page()->graph == GR_LNAME, "NEW SONG: one more song (%u -> %u), at the set's end, NAME (%u)",
                  (unsigned)used0, (unsigned)used1, (unsigned)cur_page()->graph);
            {                                            /* (Jim O3 O9) no name yet (its slot shown); parts unnamed */
                char nb[13], sl[13];
                lnp_name(lnp_cur, nb);
                lnp_slot_label(sl, lnp_cur);
                lnp_nm_sync();
                CHECK(!strcmp(nb, sl) && lnp_nm[0] == ' ' && !lnp_scn_name(0, sl), "NEW SONG: no name (%s), parts unnamed",
                      nb);
            }
            CHECK(lnp_scene == 0u && lnp_scn_sel == 0u, "NEW SONG: on its first part (Jim N4: %u %u)", (unsigned)lnp_scene,
                  (unsigned)lnp_scn_sel);
            {                                            /* (1.2.3, Jim) named, ENTER: saved, back on the setlist, on it */
                char nb[13];
                lnp_knob(GR_LNAME, 2, 26);               /* (the first letter: Z) */
                lnp_level_down(GR_LNAME);
                frames(2);
                lnp_name(lnp_cur, nb);
                CHECK(cur_page()->graph == GR_LSET && !lnp_spk && lnp_pos == n0 && lnp_set.slot[lnp_pos] == lnp_cur &&
                      !strcmp(ui.msg, "BANK SAVED") && nb[0] == 'Z' && !lnp_hdr_t0,
                      "1.2.3 NEW SONG named, ENTER: SONG SAVED, the setlist on it (%s, row %u, %s)", ui.msg, lnp_pos, nb);
                open_page(GR_LNAME);
                lnp_level_down(GR_LNAME);
                frames(2);
                CHECK(cur_page()->graph == (lnp_parts_on ? GR_LSCN : GR_LSND), "1.2.3: a song's NAME later, ENTER: a level down, as before (%u)",
                      (unsigned)cur_page()->graph);
            }
            lnp_set.n = (uint8_t)n0;                     /* (the set as it was: the tests below count on it) */
            lnp_put(lnp_cur, 0);
            lnp_load_now(c0);
        }
        {                                                /* (Jim O8) STAGE, no song: SAVE makes one, NAME */
            uint32_t n0 = lnp_set.n, c0 = lnp_cur;
            lnp_cur = LNP_NONE;
            lnp_stage = 1;
            song.playing = 0;
            press(B_SAVE);                               /* (1.2.1: the picker on NEW SONG, SAVE again makes it) */
            CHECK(lnp_cur == LNP_NONE && lnp_spk && lnp_addk == 0xFFu && cur_page()->graph == GR_LSET && lnp_set.n == n0,
                  "1.2.1 STAGE, no song, SAVE: the picker on NEW SONG (%u %u)", lnp_spk, lnp_addk);
            press(B_SAVE);
            CHECK(lnp_cur != LNP_NONE && lnp_set.n == n0 + 1u && cur_page()->graph == GR_LNAME && !lnp_spk,
                  "STAGE, no song, SAVE twice: a new song, NAME (%u)", (unsigned)cur_page()->graph);
            lnp_set.n = (uint8_t)n0;
            if (lnp_cur != LNP_NONE)
                lnp_put(lnp_cur, 0);
            lnp_load_now(c0);
        }
        {                                                /* SOUNDS KNOB 3: the LEVEL of the track that plays the sound */
            uint32_t n = lnp_tsnd[0];
            int16_t l0 = trk[0].p[P_LEVEL];
            open_page(GR_LSND);
            lnp_snd_sel = (uint8_t)n;
            lnp_knob(GR_LSND, 2, -3);
            CHECK(n < LNP_SND && trk[0].p[P_LEVEL] == (int16_t)clamp(l0 - 3, TP[P_LEVEL].min, TP[P_LEVEL].max),
                  "SOUNDS KNOB 3: the sound's LEVEL on track 1 (%d -> %d)", l0, trk[0].p[P_LEVEL]);
            trk[0].p[P_LEVEL] = l0;
            n = lnp_drum_snd;                            /* (the drums: what drums.c plays, GLO > DRUMS LVL) */
            l0 = song.g[G_DRLVL];
            lnp_snd_sel = (uint8_t)n;
            lnp_knob(GR_LSND, 2, -3);
            CHECK(n == LNP_PL_DRUM && song.g[G_DRLVL] == (int16_t)(l0 - 3), "SOUNDS KNOB 3 on the drum sound: DRUMS LVL (%d -> %d)",
                  l0, song.g[G_DRLVL]);
            song.g[G_DRLVL] = l0;
            lnp_drlink();
        }
        {                                                /* the STAGE knobs (batch 4): FILTER, SPACE, DUST, PUNCH */
            uint8_t pf = lnp_pfx;
            lnp_stage_knob(0, -10);
            lnp_stage_knob(1, 5);
            lnp_stage_knob(2, 3);
            CHECK(song.g[G_FILT] < 0 && fx_space > 0 && song.g[G_DUST] > 0 && strncmp(ui.msg, "DUST", 4) == 0,
                  "STAGE knobs: FILTER LP, SPACE, DUST (%d %u %d)", song.g[G_FILT], fx_space, song.g[G_DUST]);
            lnp_stage_knob(3, 1);
            CHECK(lnp_pfx == (pf + 1u) % PUNCH_NFX && strncmp(ui.msg, "PUNCH ", 6) == 0, "STAGE KNOB 4: the next punch-in (%s)",
                  ui.msg);
            lnp_load_now(lnp_cur);
            CHECK(song.g[G_FILT] == 0 && fx_space == 0 && song.g[G_DUST] == 0, "a song loaded: the STAGE knobs clean");
            lnp_pfx = pf;
            song.g[G_DRREV] = 33;                        /* the drums' REV: KIT (G_) and FX (DR) (the track's) linked */
            lnp_drlink();
            CHECK(trk[TRK_DRUM].p[P_REV] == 33, "drums REV: KIT -> the drum sound (%d)", trk[TRK_DRUM].p[P_REV]);
            trk[TRK_DRUM].p[P_DLY] = 21;
            lnp_drlink();
            CHECK(song.g[G_DRDLY] == 21, "drums DLY: FX (DR) -> what drums.c plays (%d)", song.g[G_DRDLY]);
            {                                            /* the pedal's PUNCH: held, the effect; let go, the mix */
                uint32_t c = lnp_ped[LNP_PA_PUNCH];
                CHECK(c != LNP_PED_OFF, "PUNCH: a pedal by default (%u)", c);
                lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7 | 127u), lnp_mq_w++;
                lnp_midi_poll();
                CHECK(punch.req == (int8_t)lnp_pfx, "PUNCH held: the STAGE's effect (%d)", punch.req);
                lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7), lnp_mq_w++;
                lnp_midi_poll();
                CHECK(punch.req == -1, "PUNCH let go: the mix back (%d)", punch.req);
            }
        }
        open_page(GR_LSCN);
        press(B_SAVE);
        CHECK(cur_page()->graph == GR_LSND, "SCENES, SAVE: SOUNDS");
        press(B_HOME);
        CHECK(cur_page()->graph == GR_LSCN, "SOUNDS, HOME: SCENES");
        press(B_HOME);
        CHECK(cur_page()->graph == GR_LSONG, "SCENES, HOME: SONG");
        press(B_HOME);
        CHECK(cur_page()->graph == GR_LLIB, "SONG, HOME: BANKS (2.2; 2.1 the lists' last page)");
        press(B_HOME);
        CHECK(lnp_stage, "SETLIST, HOME: STAGE");
        press(B_HOME);
        CHECK(lnp_stage && (strcmp(ui.msg, "HOLD 3 S: SHOW") == 0 || strstr(ui.msg, "HOLD 3S:SHOW")), "STAGE, HOME: the top, it stays (%s)", ui.msg);
        {   /* (1.4.3, QA QW-E2) SETLIST's REMOVE armed, HOME, back: KNOB 4 on ENTER, one SAVE removes nothing */
            uint32_t n0 = lnp_set.n;
            lnp_pos = 1;
            press(B_SAVE);
            encs[panel.enc[EN_PRESET]] += 2, frames(2), fm1_ms += 200;   /* (2.2: BANKS first, BANK ORDER 2 on) */
            CHECK(!lnp_stage && cur_page()->graph == GR_LSET && n0 >= 2u, "E2: STAGE, SAVE: SETLIST (%u songs)", (unsigned)n0);
            encs[panel.enc[EN_K4]] += 1;                 /* (2.1: BANK LIST's KNOB 4 is LOAD, REMOVE) */
            frames(2);
            press(B_SAVE);
            CHECK(ui.arm && lnp_set.n == n0 && strstr(ui.msg, "REMOVE"), "E2: REMOVE, SAVE: asked (%s)", ui.msg);
            press(B_HOME);
            CHECK(lnp_stage && !ui.arm && (!ui.msg_t || !strstr(ui.msg, "AGAIN")), "E2: HOME: STAGE, not armed (%s)", ui.msg);
            press(B_SAVE);
            encs[panel.enc[EN_PRESET]] += 2, frames(2), fm1_ms += 200;   /* (2.2) */
            CHECK(cur_page()->graph == GR_LSET && !lnp_act && !ui.arm, "E2: SETLIST again: KNOB 4 on LOAD (%u)",
                  (unsigned)lnp_act);
            press(B_SAVE);                               /* (2.1: BANK LIST's SAVE loads, the list stays) */
            CHECK(lnp_set.n == n0 && cur_page()->graph == GR_LSET && lnp_cur == lnp_set.slot[lnp_pos],
                  "E2: one SAVE: the song loaded, none removed (%u)", (unsigned)lnp_set.n);
            /* QW-E3: SONGS' ERASE armed, HOME, back by another way: no question left in the bar */
            go_home();
            lnp_stage = 1;
            press(B_SAVE);                               /* (2.1: the lists' last page, BANK LIST) */
            encs[panel.enc[EN_PRESET]] -= 1, frames(2), fm1_ms += 200;   /* (the banks' wheel: the lists' pages, 2.1) */
            CHECK(cur_page()->graph == GR_LLIB, "E3: PRESETS: SONGS (%u)", (unsigned)cur_page()->graph);
            encs[panel.enc[EN_K4]] += 3;
            frames(2);
            press(B_SAVE);
            CHECK(ui.arm && strstr(ui.msg, "ERASE"), "E3: ERASE, SAVE: asked (%s)", ui.msg);
            press(B_HOME);
            press(B_SAVE);                               /* (2.1: the lists' last page, BANKS) */
            CHECK(cur_page()->graph == GR_LLIB && !ui.arm && (!ui.msg_t || !strstr(ui.msg, "AGAIN")),
                  "E3: SONGS again: no old question (%s)", ui.msg);
            go_home();
            lnp_stage = 1;
        }
        {   /* (1.4.3, QA navigation NV-01, A1-A3) the question names its row; HOME, STAGE, another row, its time: not armed */
            uint32_t n0 = lnp_set.n, a;
            char q[24];
            lnp_pos = 1;
            open_page(GR_LSET);                          /* SETLIST (2.1: SAVE opens the lists' last page) */
            lnp_pos = 1;
            encs[panel.enc[EN_K4]] += 1;                 /* (2.1: LOAD, REMOVE) */
            frames(2);
            press(B_SAVE);
            str_cpy(q, "SAVE AGAIN: REMOVE ", sizeof q);
            lnp_slot_label(q + 19, lnp_set.slot[1]);
            CHECK(ui.arm && !strcmp(ui.msg, q), "A3: REMOVE asks, naming the song (%s)", ui.msg);
            lnp_stage = 1, frames(2);                    /* (STAGE by any way, not HOME) */
            CHECK(!ui.arm && !lnp_act, "A1: STAGE: not armed, KNOB 4 on ENTER (%u)", (unsigned)lnp_act);
            lnp_pos = 0;
            press(B_SAVE);
            press(B_SAVE);
            CHECK(lnp_set.n == n0, "NV-01: SAVE, SAVE from STAGE: the song loaded entered, not removed (%u)", (unsigned)lnp_set.n);
            open_page(GR_LSET);
            lnp_pos = 1;
            encs[panel.enc[EN_K4]] += 1;                 /* (2.1: LOAD, REMOVE) */
            frames(2);
            a = lnp_act;
            press(B_SAVE);
            CHECK(ui.arm, "A1: REMOVE armed again");
            lnp_pos = 0, frames(2);                      /* (another row: asked again, KNOB 4 kept, as SONGS) */
            CHECK(!ui.arm && lnp_act == a, "A1: another row: not armed, KNOB 4 kept (%u)", (unsigned)lnp_act);
            press(B_SAVE);
            CHECK(ui.arm && lnp_set.n == n0, "A1: SAVE: asks again, on that row");
            {
                uint32_t t0 = fm1_ms;
                while (ui.arm && fm1_ms - t0 < 8000u)    /* (2.3.1: 3.5 s, was 2.5 s) */
                    fm1_ms += 20, frames(1);
            }
            CHECK(!ui.arm && !lnp_act && lnp_set.n == n0, "A2: not answered: gone, KNOB 4 on ENTER (%u)", (unsigned)lnp_act);
            go_home();
            lnp_stage = 1;
        }
        lnp_stage = 0;
        go_home();
        press(B_HOME);
        CHECK(!lnp_stage && cur_page()->graph == GR_LLIB, "MIX (TRACKS), HOME: BANKS (2.2; 2.1 the lists' last page; %u %u)", (unsigned)lnp_stage, (unsigned)cur_page()->graph);
        open_family(FAM_GLO);
        press(B_HOME);
        CHECK(lnp_stage, "GLO, HOME: STAGE");
        lnp_stage = 0;
        {
            uint32_t g_tap;
            open_page(GR_LSONG);
            press(B_HOME);
            g_tap = lnp_stage ? 0xFFFFu : cur_page()->graph;   /* (2.3, QA v23: HOME let go before SHOW's 3 s is a */
            open_page(GR_LSONG);                         /* tap: a level up, as this one) */
            hold_home(1500);
            CHECK(!ui.menu && !lnp_show && (lnp_stage ? 0xFFFFu : cur_page()->graph) == g_tap && g_tap != GR_LSONG,
                  "HOME held 1.5 s: no menu (SHOW only, at 3 s), a tap: a level up (%x)", g_tap);
        }
        open_page(GR_LSETUP);                            /* (1.0, Jim 2026-12-09: no SLOOP menu; SAVE runs KNOB 4's
                                                          * CALIB, the calibration: not run here, it waits for the
                                                          * panel) */
        CHECK(lnp_acts() && LNP_AN[lnp_acts()->a[0] >> 3][0] == 'C' && !ui.menu, "GLO > SETUP: KNOB 4 CALIB, no menu");
        press(B_SAVE);                                   /* (QA C20-1: one SAVE only arms it; the second is not pressed) */
        CHECK(!ui.menu && cur_page()->graph == GR_LSETUP && strstr(ui.msg, "CALIB"), "SETUP, SAVE once: asks again (%s)", ui.msg);
        ui.arm = 0;
        encs[panel.enc[EN_PRESET]] += 1;
        frames(2);
        CHECK(cur_page()->graph == GR_LSET2, "SETUP, SELECT: SETUP 2 (LIGHTS, OUTPUT, LOWCUT, USB)");
        {
            uint8_t m0 = fx_mono, u0 = usb_full;
            uint32_t l0 = settings.lowcut;
            encs[panel.enc[EN_K2]] += 1, frames(2);
            encs[panel.enc[EN_K3]] += 1, frames(2);
            encs[panel.enc[EN_K4]] += 1, frames(2);
            CHECK(fx_mono && settings.lowcut && fx_lowcut && usb_full, "SETUP 2: MONO, LOWCUT ON, USB FULL");
            encs[panel.enc[EN_K2]] -= 1, frames(2);
            encs[panel.enc[EN_K3]] -= 1, frames(2);
            encs[panel.enc[EN_K4]] -= 1, frames(2);
            CHECK(!fx_mono && !settings.lowcut && !usb_full, "SETUP 2: STEREO, LOWCUT OFF, USB MASTER again");
            fx_mono = m0, usb_full = u0, settings.lowcut = l0, fx_lowcut = (uint8_t)(l0 != 0);
        }
        encs[panel.enc[EN_PRESET]] += 1;
        frames(2);
        CHECK(cur_page()->graph == GR_LUSB, "SETUP 2, SELECT: USB (2.7, Jim: 44.1 unless chosen)");
        {
            uint32_t w0 = lights_word(), a, b, c, d;
            lights_from_word(w0 & ~(3u << 28)), a = usb_rate;            /* (2.6.2's settings: 44.1) */
            encs[panel.enc[EN_K1]] += 1, frames(2), b = usb_rate;
            CHECK(!strcmp(ui.msg, "TURN OFF AND ON"), "USB RATE: a turn says when it counts (%s)", ui.msg);
            settings_later = 0, lnp_knob(GR_LUSB, 0, -1);
            CHECK(settings_later && usb_rate == 1u, "USB RATE: a turn is saved with the settings (%u)", usb_rate);
            lnp_knob(GR_LUSB, 0, 1);
            encs[panel.enc[EN_K1]] += 1, frames(2), c = usb_rate;
            lights_from_word(lights_word());
            CHECK(a == 1u && b == 2u && c == 0u && usb_rate == 0u, "USB RATE: 44.1, 48, AUTO, kept (%u %u %u %u)", a, b, c, usb_rate);
            encs[panel.enc[EN_K1]] -= 1, frames(2), d = usb_rate;
            encs[panel.enc[EN_K1]] -= 1, frames(2);
            CHECK(d == 2u && usb_rate == 1u, "USB RATE: back to 48, 44.1 (%u %u)", d, usb_rate);
            lights_from_word(w0);
        }
        press(B_HOME);
        lnp_stage = 1;
        press(B_GLO);
        CHECK(!lnp_stage && cur_fam() == FAM_GLO, "STAGE in rehearsal, GLO: the unit's pages (GLOBAL)");
        lnp_stage = 1;
        press(B_ENV);
        CHECK(!lnp_stage && cur_fam() == FAM_ENV, "STAGE in rehearsal, ENV: the sound's ENV (the parts: Show's)");
        {                                                /* SAVE does, the knobs pick (Jim 2026-12-04) */
            uint32_t n0, sn;
            lnp_stage = 0;
            open_page(GR_LSCN);
            n0 = lnp_scn_count();
            lnp_scn_sel = (uint8_t)n0;                   /* the NEW row */
            encs[panel.enc[EN_K2]] += 3;
            frames(2);
            CHECK(lnp_scn_count() == n0, "PARTS, NEW: a knob makes no part (%u)", lnp_scn_count());
            press(B_SAVE);
            CHECK(lnp_scn_count() == n0 + 1u && cur_page()->graph == GR_LSCN && strcmp(ui.msg, "PART ADDED") == 0,
                  "PARTS, NEW, SAVE: the part made, still on PARTS (%u, %s)", lnp_scn_count(), ui.msg);
            open_page(GR_LSND);
            CHECK(lnp_act == 0, "SOUNDS: ACTION starts on ENTER");
            sn = lnp_snd_sel;
            encs[panel.enc[EN_K3]] += 2;                 /* (STORE's knob before: nothing now) */
            frames(2);
            CHECK(ui.arm == 0, "SOUNDS: KNOB 3 arms nothing");
            encs[panel.enc[EN_K4]] += 2;
            frames(2);
            CHECK(lnp_act == 2u, "SOUNDS: KNOB 4 picks the ACTION, STORE (%u)", lnp_act);
            press(B_SAVE);
            {
                char q[24] = "AGAIN: STORE PLACE ";              /* (1.4.3, QA A3: the question names the sound; 2.1 */
                fmt_int(q + 19, (int32_t)lnp_snd_sel + 1);       /* its PLACE) */
                CHECK(strcmp(ui.msg, q) == 0 && cur_page()->graph == GR_LSND, "STORE: SAVE once asks, naming it (%s)", ui.msg);
            }
            press(B_SAVE);
            CHECK(strcmp(ui.msg, "PRESET STORED") == 0 && lnp_act == 0, "STORE: SAVE again stores, ACTION back to ENTER (%s)",
                  ui.msg);
            {   /* (1.4.3, QA QF-02) STORE asked on T1, ALGORITHM (the track) turned: no, nothing stored on the next SAVE */
                uint32_t sel0 = song.sel;
                encs[panel.enc[EN_K4]] += 2;
                frames(2);
                press(B_SAVE);
                CHECK(ui.arm && lnp_act == 2u, "QF-02: STORE asked");
                encs[panel.enc[EN_ALGO]] += 1;
                frames(2);
                CHECK(!ui.arm && lnp_act == 2u, "QF-02: ALGORITHM turned: not armed, KNOB 4 kept (sel %u, was %u)",
                      (unsigned)song.sel, (unsigned)sel0);
                ui.msg[0] = 0;
                press(B_SAVE);
                CHECK(ui.arm && strcmp(ui.msg, "PRESET STORED"), "QF-02: SAVE asks again, nothing stored (%s)", ui.msg);
                encs[panel.enc[EN_ALGO]] -= 1;
                frames(2);
                CHECK(!ui.arm && song.sel == sel0, "QF-02: back on its track, not armed");
                lnp_act = 0;
            }
            lnp_snd_sel = (uint8_t)sn;
            open_page(GR_LSET);
            lnp_pos = lnp_set.n;                         /* the ADD row */
            n0 = lnp_set.n;
            encs[panel.enc[EN_K2]] += 1;
            frames(2);
            CHECK(lnp_set.n == n0 && !lnp_spk, "SETLIST, ADD: KNOB 2 does nothing (1.2.1)");
            press(B_SAVE);
            CHECK(lnp_set.n == n0 && lnp_spk, "1.2.1 SETLIST, ADD, SAVE: the picker (%s)", ui.msg);
            {
                ui.msg[0] = 0;
                press(B_HOME);
                CHECK(!lnp_spk && !lnp_stage && cur_page()->graph == GR_LSET && lnp_pos == n0 && lnp_set.n == n0,
                      "1.2.1 picker, HOME: the setlist's ADD row, nothing added");
                press(B_SAVE);
                lnp_addk = lnp_set.slot[0];              /* (a song in the set: marked, not barred) */
                CHECK(lnp_in_set(lnp_addk), "1.2.1 picker: a song in the list, IN LIST");
                press(B_SAVE);
                CHECK(lnp_set.n == n0 + 1u && lnp_set.slot[n0] == lnp_set.slot[0] && !lnp_spk && lnp_pos == n0 &&
                          strcmp(ui.msg, "ADDED TO THE LIST") == 0,
                      "1.2.1 picker, SAVE: added at the end (twice is fine), the setlist on it (%s %u)", ui.msg, lnp_pos);
                press(B_SAVE);
                encs[panel.enc[EN_PRESET]] += 1;         /* (2.1: the lists' pages, the banks' wheel) */
                frames(2);
                CHECK(!lnp_spk, "1.2.1 picker, the banks' wheel: out of it");
                open_page(GR_LSET);
            }
            lnp_pos = (uint8_t)n0;
            encs[panel.enc[EN_K4]] += 1;                 /* (2.1: LOAD, REMOVE) */
            frames(2);
            press(B_SAVE);
            press(B_SAVE);
            CHECK(lnp_set.n == n0, "SETLIST: ACTION REMOVE, SAVE twice: out of the set (%s)", ui.msg);
            CHECK(lnp_set.n >= 2u, "SETLIST: two songs (%u)", (unsigned)lnp_set.n);
            {                                            /* (1.2.1) KNOB 2 on a row: nothing (no CHANGE) */
                uint8_t was = lnp_set.slot[0];
                uint32_t a;
                lnp_pos = 0;
                encs[panel.enc[EN_K2]] += 1;
                frames(2);
                CHECK(lnp_set.slot[0] == was, "1.2.1 SETLIST, KNOB 2 on a row: nothing");
                for (a = 0; a < lnp_acts()->n && (lnp_acts()->a[a] >> 3) != LA_CHANGE; a++)
                    ;
                CHECK(a == lnp_acts()->n, "1.2.1 SETLIST: no CHANGE in KNOB 4");
            }
            lnp_stage = 1;
        }
        {                                                /* REC held 1 s on STAGE: still sound (Jim: no MUTE on the tap) */
            uint32_t r, t0;
            lnp_mute = 0;
            for (r = 0; r < 2u; r++) {
                t0 = fm1_ms;
                hold_btn(B_REC, 1);
                while (fm1_ms - t0 < 1100u)
                    frames(1);
                hold_btn(B_REC, 0);
                frames(3);
                CHECK(!lnp_mute && lnp_stage, "STAGE, REC held 1 s: no MUTE (the tap's button never silences)");
            }
        }
        lnp_stage = 0;
        open_page(GR_LSONG);
        press(B_SAVE);
        CHECK(cur_page()->graph == GR_LSCN, "SONG, SAVE: SCENES");
        open_page(GR_LSND);
        press(B_SAVE);
        CHECK(cur_page()->fam == FAM_EDIT || on_drum_page() || strncmp(ui.msg, "SELECT", 6) == 0 ||
              strncmp(ui.msg, "DRUM SOUND", 10) == 0, "SOUNDS, SAVE: the sound's EDIT pages (%s, sel %u)", ui.msg, song.sel);
        if (cur_page()->fam == FAM_EDIT || on_drum_page()) {
            press(B_HOME);
            CHECK(cur_page()->graph == GR_LSND, "the sound's EDIT pages, HOME: back to SOUNDS");
        }
        {                                                /* (A) SOUNDS: SAVE on a sound no track holds */
            uint32_t n, o;
            go_home();
            song.sel = 0;
            for (n = 0; n < LNP_SND; n++)
                if (lnp_song(lnp_cur)->snd[n].kind == LNP_SND_PART && lnp_tsnd[0] != n && lnp_tsnd[1] != n && lnp_tsnd[2] != n)
                    break;
            if (n < LNP_SND) {
                open_page(GR_LSND);
                lnp_snd_sel = (uint8_t)n;
                press(B_SAVE);
                CHECK(lnp_place == n && lnp_tsnd[song.sel] == n && cur_page()->fam == FAM_EDIT,
                      "SOUNDS, SAVE on a sound no player holds: chosen, its EDIT pages (2.0; place %u, sel %u, fam %u)",
                      (unsigned)lnp_place, (unsigned)song.sel, (unsigned)cur_page()->fam);
                press(B_HOME);
                CHECK(cur_page()->graph == GR_LSND, "and HOME: back to SOUNDS");
            }
            song.sel = TRK_DRUM;
            for (n = 0; n < LNP_SND && lnp_song(lnp_cur)->snd[n].kind != LNP_SND_PART; n++)
                ;
            for (o = 0; o < 3u && lnp_tsnd[o] != n; o++)
                ;
            if (n < LNP_SND && o >= 3u) {
                lnp_snd_sel = (uint8_t)n;
                press(B_SAVE);
                CHECK(!strstr(ui.msg, "T1"), "a synth sound, the drums selected: no T1-T3 said (%s)", ui.msg);
            }
            if (lnp_nsounds() >= 2u) {                   /* (2.0, UX) MIX: a row per sound + DRUMS; KNOB 1 the row */
                int16_t dl;
                lnp_play_place(lnp_place_of(0));
                open_page(GR_TRK);
                encs[panel.enc[EN_K1]] += 2;
                frames(3);
                CHECK(lnp_list_pos(lnp_place) == 1u && lnp_tsnd[song.sel] == lnp_place && !lnp_mix_dr,
                      "MIX, KNOB 1: the song's next sound, chosen and on the keys (%u)", lnp_list_pos(lnp_place));
                for (o = 0; o < LNP_SNDS; o++)
                    lnp_mix_knob(0, 1);
                CHECK(lnp_mix_dr && lnp_list_pos(lnp_place) + 1u == lnp_nsounds() && song.sel < NPART,
                      "MIX, KNOB 1 past the last sound: DRUMS, the keys keep the sound (%u)", lnp_list_pos(lnp_place));
                dl = song.g[G_DRLVL];
                tracks_edit(1, -3);
                CHECK(song.g[G_DRLVL] < dl && trk[song.sel].p[P_LEVEL] != song.g[G_DRLVL] - 1000,
                      "MIX on DRUMS, KNOB 2: the drums' level (%d, was %d)", song.g[G_DRLVL], dl);
                song.g[G_DRLVL] = dl;
                lnp_mix_knob(0, -1);
                CHECK(!lnp_mix_dr && lnp_list_pos(lnp_place) + 1u == lnp_nsounds(), "MIX, KNOB 1 back: the last sound");
                lnp_play_place(lnp_place_of(1));
                CHECK(!lnp_mix_dr, "a sound chosen elsewhere: MIX's cursor on it");
            }
            open_page(GR_LSCN);                          /* SCENES KNOB 4: track 3 selected, heard */
            lnp_scn_sel = lnp_scene;
            scn_knob(GR_LSCN, 3, 1);
            CHECK(song.sel == 2u, "SCENES, KNOB 4: track 3 selected (%u)", song.sel);
            fx_mono = 1;                                 /* OUTPUT MONO: kept with the set */
            frames(2);
            CHECK(lnp_set.rsv[2] & 2u, "OUTPUT MONO: with the set");
            fx_mono = 0;
            frames(2);
            CHECK(!(lnp_set.rsv[2] & 2u), "OUTPUT STEREO: with the set");
            {                                            /* PAT events: a note, a tie of 2, a rest of 3, a note */
                track_t *t = &trk[0];
                uint32_t k;
                uint8_t seen[7], sp = arp_plen[0], sv[ARP_PATN];
                int16_t pr = t->p[P_APROB], oc = t->p[P_AOCT];
                memcpy(sv, arp_pat[0], ARP_PATN);
                arp_plen[0] = 4;
                arp_pat[0][0] = 60, arp_pat[0][1] = 0x82, arp_pat[0][2] = 0xC3, arp_pat[0][3] = 62;
                CHECK(arp_psteps(0) == 7u, "PAT: 4 events, 7 steps (%u)", arp_psteps(0));
                t->p[P_APROB] = 127, t->p[P_AOCT] = 1;
                arp_end(t);
                t->arp_idx = 0xFFFFFFFFu;
                for (k = 0; k < 7u; k++) {
                    arp_pat_step(t, 0, 1000);
                    seen[k] = t->arp_note;
                }
                CHECK(seen[0] == 60 && seen[1] == 60 && seen[2] == 60 && !seen[3] && !seen[4] && !seen[5] && seen[6] == 62,
                      "PAT: the note held over its tie, silent over the rest (%u %u %u %u %u %u %u)", seen[0], seen[1],
                      seen[2], seen[3], seen[4], seen[5], seen[6]);
                arp_pat_step(t, 0, 1000);
                CHECK(t->arp_note == 60, "PAT: round again (%u)", t->arp_note);
                arp_end(t);
                arp_plen[0] = 0;                         /* recording: OCT- three times, one rest of 3; OCT+ a tie */
                arp_prec = 1;
                arp_pat_ev(0xC0u), arp_pat_ev(0xC0u), arp_pat_ev(0xC0u), arp_pat_ev(0x80u);
                CHECK(arp_plen[0] == 2u && arp_pat[0][0] == 0xC3u && arp_pat[0][1] == 0x81u, "PAT REC: runs, one event each");
                arp_pat[0][1] = 0x80u | 61u;
                CHECK(!arp_pat_ev(0x80u) || arp_psteps(0) <= ARP_PSTEPS, "PAT REC: 64 steps at most");
                arp_prec = 0;
                memcpy(arp_pat[0], sv, ARP_PATN);
                arp_plen[0] = sp;
                t->p[P_APROB] = pr, t->p[P_AOCT] = oc;
            }
        }
        open_page(GR_LGRV);
        press(B_SAVE);
        CHECK(!on_drum_page() && cur_page()->graph == GR_LGRV && !strcmp(ui.msg, "HOLD SAVE TO SAVE"),
              "GROOVE, SAVE tapped, no action: HOLD SAVE TO SAVE (2.3, UX D5; 2.2: the drum GRID, ENTER)");
        {                                                /* SAVE held 1 s: the song saved, no page change */
            uint32_t t0 = fm1_ms, w = fl_erases + fl_progs;
            open_page(GR_LSONG);
            hold_btn(B_SAVE, 1);
            while (fm1_ms - t0 < 1200u)
                frames(1);
            hold_btn(B_SAVE, 0);
            frames(3);
            CHECK(fl_erases + fl_progs > w && strcmp(ui.msg, "BANK SAVED") == 0, "SAVE held 1 s: BANK SAVED (%s)", ui.msg);
            CHECK(cur_page()->graph == GR_LSONG, "SAVE held: the page stays");
        }
        {   /* (1.4.3, VB-01) a sound edited, not stored: SAVE held says so; every preset as loaded: not edited */
            uint32_t t0 = fm1_ms, e, k, bad = 0, s0 = song.sel;
            track_t *t = &trk[0];
            int16_t keep[P_COUNT];
            uint32_t ke = t->eng_req, kp = t->preset;
            uint16_t ku = t->user;
            memcpy(keep, t->p, sizeof keep);
            for (e = 0; e < NENGINES; e++)
                for (k = 0; k < ENGINES[e]->npresets; k++) {
                    set_engine_of(t, e);
                    t->engine = t->eng_req;              /* (2.3: the engine as the audio takes it before the next
                                                          * action, as felucca_init does: arp_is_sounds reads it, the
                                                          * arp now the sound's, lnp_snd_edited) */
                    apply_preset_to(t, k);
                    if (eng_live(e) == e && lnp_snd_edited(0))
                        bad++, printf("  edited as loaded: engine %u preset %u\n", (unsigned)e, (unsigned)k);
                }
            CHECK(!bad, "1.4.3: every factory sound as loaded: not edited (%u)", (unsigned)bad);
            t->p[P_ATK] = (int16_t)(t->p[P_ATK] == 20 ? 21 : 20);
            CHECK(lnp_snd_edited(0), "1.4.3: ATTACK turned: edited");
            song.sel = 0;
            for (k = 0; k < UP_SLOTS && up_used(k); k++)
                ;
            if (k < UP_SLOTS && !up_store(k, "EDITED")) {
                up_load(k);
                CHECK(!lnp_snd_edited(0), "1.4.3: stored into USER and loaded: not edited");
                t->p[P_ATK] = (int16_t)(t->p[P_ATK] == 20 ? 21 : 20);
                CHECK(lnp_snd_edited(0), "1.4.3: the USER sound turned: edited");
                up_put(k, 0, 0);
            }
            song.sel = (uint8_t)s0;
            open_page(GR_LSONG);
            hold_btn(B_SAVE, 1);
            while (fm1_ms - t0 < 1200u)
                frames(1);
            hold_btn(B_SAVE, 0);
            frames(3);
            CHECK(!strcmp(ui.msg, "BANK SAVED"), "1.4.3: SAVE held, a sound edited: BANK SAVED first (%s)", ui.msg);
            ui.msg_t = 1, frames(2);                     /* (2.3.1, UX guardado-2.3.1 A: then what was left out) */
            CHECK(!strncmp(ui.msg, "NOT SAVED: ", 11), "1.4.3: SAVE held, a sound edited: said (%s)", ui.msg);   /* (2.1,
                                                          * QA M21-18: was SAVED:PRESET NOT STORED, no space; 2.2, NF-03:
                                                          * SAVED: EDIT NOT STORED, now PRESET as Show, LOST) */
            set_engine_of(t, ke);
            apply_preset_to(t, kp);
            fm1_irq_off();
            memcpy(t->p, keep, sizeof keep);
            fm1_irq_on();
            t->user = ku;
        }
        {                                                /* robustness 2: no flash erase under the music */
            uint32_t t0, w = fl_erases + fl_progs;
            song.playing = 1;
            t0 = fm1_ms;
            hold_btn(B_SAVE, 1);
            while (fm1_ms - t0 < 1200u)
                frames(1);
            hold_btn(B_SAVE, 0);
            frames(3);
            CHECK(fl_erases + fl_progs == w && strcmp(ui.msg, "STOP TO SAVE") == 0, "playing: SAVE held, STOP TO SAVE (%s)",
                  ui.msg);
            open_page(GR_LLIB);
            lnp_knob(GR_LLIB, 3, 1);
            lnp_knob(GR_LLIB, 3, 1);
            CHECK(fl_erases + fl_progs == w && strcmp(ui.msg, "STOP TO SAVE") == 0, "playing: SONGS SAVE, STOP TO SAVE (%s)",
                  ui.msg);
            lnp_show_enter();
            CHECK(fl_erases + fl_progs == w && (lnp_set.rsv[0] & LNP_R0_SHOW), "playing: Show entered, the mode in RAM, no write");
            frames(3);
            CHECK(fl_erases + fl_progs == w, "playing: still no write");
            song.playing = 0;
            frames(3);
            CHECK(fl_erases + fl_progs == w, "1.4.4 (QA QF-10): stopped in Show: still no write (Show never writes)");
            lnp_show_exit();
            frames(3);
            CHECK(fl_erases + fl_progs == w && !(lnp_set.rsv[0] & LNP_R0_SHOW),
                  "1.4.4 (QF-10): Show left: rehearsal, as the flash has it: nothing written");
            lnp_show_enter();                            /* (stopped: the transition itself writes the mode, as before) */
            frames(3);
            CHECK(fl_erases + fl_progs > w, "stopped: Show entered: the mode saved");
            w = fl_erases + fl_progs;
            lnp_show_exit();
            frames(3);
            CHECK(fl_erases + fl_progs > w, "stopped: Show left: the mode saved");
            open_page(GR_LSONG);
        }
        {   /* (2.1, spec-nav-2.1, replaces 1.x's levels walked by the wheel) the levels' wheel (EN_PRESET): on STAGE the
             * next / previous bank in BANK LIST's order, STAGE stays; in the three lists their pages (2.1, the wheels
             * swapped there: the rows on the presets' wheel, EN_SELECT, as KNOB 1); anywhere else (2.5, Jim) the
             * pages, the presets' wheel nothing: tests/lnp_select_test.c has every screen */
            uint32_t w = fl_erases + fl_progs, k;
            uint8_t c0, p0;
            go_home();
            song.sel = 0;
            song.playing = 0;
            lnp_stage = 1;
            frames(2);
            c0 = lnp_cur;
            wheel(1);
            fm1_ms += 500, frames(2);
            CHECK(lnp_stage && !ui.menu, "wheel: STAGE, down: STAGE stays (2.1: no levels walked)");
            CHECK(lnp_cur != c0 || lnp_set.n < 2u || strstr(ui.msg, "NOT SAVED"),
                  "wheel: STAGE, down: the next bank (or NOT SAVED asked) (%u -> %u, %s)", (unsigned)c0, (unsigned)lnp_cur, ui.msg);
            if (lnp_cur != c0) {
                wheel(-1);
                fm1_ms += 500, frames(2);
                CHECK(lnp_stage && lnp_cur == c0, "wheel: STAGE, up: the bank before, STAGE stays (%u)", (unsigned)lnp_cur);
            }
            CHECK(fl_erases + fl_progs == w, "wheel: STAGE: nothing written");
            lnp_stage = 0;
            open_page(GR_LSET);
            lnp_pos = 0, frames(2);
            p0 = lnp_set.n;
            encs[panel.enc[EN_SELECT]] += 1, frames(2), fm1_ms += 200;   /* (2.1, the coordinator: the wheels swapped on
                                                          * the lists: the presets' wheel the rows, the banks' the pages) */
            CHECK(!lnp_stage && cur_page()->graph == GR_LSET && (lnp_pos == 1u || p0 < 2u),
                  "presets' wheel: BANK LIST, down: the next row, as KNOB 1 (%u)", (unsigned)lnp_pos);
            encs[panel.enc[EN_SELECT]] -= 1, frames(2), fm1_ms += 200;
            CHECK(cur_page()->graph == GR_LSET && lnp_pos == 0u, "presets' wheel: BANK LIST, up: the row before (%u)",
                  (unsigned)lnp_pos);
            wheel(-1);
            CHECK(!lnp_stage && cur_page()->graph == GR_BROWSE, "banks' wheel: BANK ORDER, up: ALL PRESETS (2.2; %u)",
                  (unsigned)cur_page()->graph);
            wheel(1);
            CHECK(cur_page()->graph == GR_LSET && fl_erases + fl_progs == w, "banks' wheel: ALL PRESETS, down: BANK ORDER (%u)",
                  (unsigned)cur_page()->graph);
            open_page(GR_LSND);
            k = ui.page;
            wheel(1);
            wheel(-1);
            CHECK(ui.page == k && !lnp_stage, "wheel: BANK PRESETS, a page on and back");
            open_page(GR_LGRV);
            wheel(-1);
            CHECK(cur_page()->graph == GR_LGRV, "wheel: GROOVES, up: nothing, the first");
            wheel(1);
            CHECK(on_drum_page() && !drum_page, "wheel: GROOVE, down: GRID (2.5; 2.1 nothing)");
            lnp_drums_open(1);
            wheel(1);
            CHECK(on_drum_page() && drum_page == 1u, "wheel: the GRID, down: KIT (2.5; 2.1 nothing)");
            wheel(-1);
            CHECK(on_drum_page() && !drum_page, "wheel: KIT, up: the GRID (2.5)");
            open_family(FAM_GLO);
            k = ui.page;
            wheel(1);
            CHECK(ui.page != k && cur_page()->fam == FAM_GLO, "wheel: GLO, its next page (2.3, UX's GLO review 5.1 A: was "
                  "nothing)");
            CHECK(fl_erases + fl_progs == w, "wheel: nothing written");
            go_home();
            lnp_stage = 0;
        }
        {                                                /* REC held 1 s: no MUTE */
            uint32_t r, t0;
            lnp_mute = 0;
            for (r = 0; r < 2u; r++) {
                t0 = fm1_ms;
                hold_btn(B_REC, 1);
                while (fm1_ms - t0 < 1200u)
                    frames(1);
                hold_btn(B_REC, 0);
                frames(3);
                CHECK(!lnp_mute, "REC held 1 s: no mute (%u)", lnp_mute);
            }
        }
        {                                                /* EDIT + OCT-: the sound as saved, the octave left alone */
            int32_t oc = song.octave;
            open_page(GR_TRK);
            song.sel = 0;
            hold_btn(B_EDIT, 1);
            frames(3);
            press(B_OCTDN);
            hold_btn(B_EDIT, 0);
            frames(3);
            CHECK(strcmp(ui.msg, "PRESET AS SAVED") == 0 || strcmp(ui.msg, "NOT SAVED YET") == 0, "EDIT + OCT-: %s", ui.msg);
            CHECK(song.octave == oc, "EDIT + OCT-: the octave left alone");
        }
        open_page(GR_TRK);
        song.rec = 0;
        REC_WAIT_SET(0);
        bpm = (uint32_t)song.g[G_BPM];
        for (k1 = 0; k1 < 4u; k1++) {                    /* REC: tap tempo, 400 ms apart: 150 */
            uint32_t t0 = fm1_ms;
            press(B_REC);
            while (fm1_ms - t0 < 400u)
                frames(1);
        }
        CHECK(!song.rec && !rec_wait, "rehearsal: REC records nothing");
        CHECK(song.g[G_BPM] * 4 >= 143 * lnp_tapu && song.g[G_BPM] * 4 <= 155 * lnp_tapu,
              "rehearsal: REC taps ~150 BPM (%d, was %u, figure %u)", song.g[G_BPM], bpm, lnp_tapu);
        song.sel = TRK_DRUM;
        open_page(GR_TRK);
        press(B_EDIT);
        CHECK(on_drum_page() && drum_page == 1u, "drum track, EDIT: the drums on KIT (%u)", drum_page);
        {   /* (1.4.3, QA QF-06) Show from a drum page: STAGE over the tracks, not over KIT; out of Show, STAGE */
            uint32_t a = lnp_unsaved();
            hold_home(3200);
            if (lnp_ask)
                press(B_EDIT);                           /* (discarded: Show) */
            CHECK(lnp_show && lnp_stage && !on_drum_page(), "QF-06: Show from KIT: not on the drums (%u, unsaved %u)",
                  (unsigned)drum_page, (unsigned)a);
            hold_home(3200);
            CHECK(!lnp_show && lnp_stage && !on_drum_page(), "QF-06: out of Show: STAGE, not the drums (%u)", drum_page);
            song.sel = TRK_DRUM;
            open_page(GR_TRK);
            press(B_EDIT);
            CHECK(on_drum_page() && drum_page == 1u, "QF-06: EDIT again: KIT (%u)", drum_page);
        }
        press(B_EDIT);                                   /* (2.0, QA QF-50: EDIT on the drums' pages, the chosen sound's) */
        CHECK(!on_drum_page() && song.sel < NPART && cur_page()->fam == FAM_EDIT,
              "QF-50: KIT, EDIT: the chosen sound's EDIT (%u, fam %u)", (unsigned)song.sel, (unsigned)cur_page()->fam);
        song.sel = TRK_DRUM;
        open_page(GR_TRK);
        press(B_EDIT);
        CHECK(on_drum_page() && drum_page == 1u, "drum track, EDIT: KIT again (%u)", drum_page);
        for (k1 = 0; k1 < 10u; k1++) {
            encs[panel.enc[EN_PRESET]] -= 1;
            frames(2);
        }
        CHECK(!on_drum_page() && cur_page()->graph == GR_LGRV, "SELECT back from KIT: GRID, then GROOVE (2.0: siblings)");
        {
            char ti[12];
            uint32_t kk, nn;
            lnp_foot_title(cur_page(), ti, &kk, &nn);
            CHECK(!strcmp(ti, "GROOVE") && kk == 1u && nn == 4u, "GROOVE 1/4 (%s %u/%u)", ti, kk, nn);
            encs[panel.enc[EN_PRESET]] += 1;
            frames(2);
            lnp_foot_title(cur_page(), ti, &kk, &nn);
            CHECK(on_drum_page() && !drum_page && !strcmp(ti, "GRID") && kk == 2u, "GROOVE, SELECT: GRID 2/4 (%s %u)", ti, kk);
            encs[panel.enc[EN_PRESET]] += 1;
            frames(2);
            encs[panel.enc[EN_PRESET]] += 1;
            frames(2);
            lnp_foot_title(cur_page(), ti, &kk, &nn);
            CHECK(on_drum_page() && drum_page == 2u && !strcmp(ti, "DRUM") && kk == 4u, "then KIT, DRUM 4/4 (%s %u)", ti, kk);
            encs[panel.enc[EN_PRESET]] += 1;
            frames(2);
            CHECK(drum_page == 2u, "DRUM, SELECT on: nothing after it");
        }
        drum_page = 1;
        go_home();                                       /* (review R2-1) EDIT on DR from STAGE in rehearsal: KIT */
        lnp_stage = 1;
        song.sel = TRK_DRUM;
        drum_page = 0;
        press(B_EDIT);
        CHECK(!lnp_stage && on_drum_page() && drum_page == 1u, "DR selected, STAGE, EDIT: KIT (%u, stage %u)", drum_page,
              (unsigned)lnp_stage);
        press(B_HOME);
        CHECK(lnp_stage, "KIT opened from STAGE, HOME: STAGE at once (Jim O4)");
        press(B_FX);                                     /* (review C1-5) DR, FX: its first page with something (FILTER) */
        CHECK(!lnp_stage && cur_page()->fam == FAM_FX && page_for_drum(cur_page()), "DR, FX: a drum page (%s)",
              cur_page()->title);
        press(B_HOME);
        CHECK(lnp_stage, "DR, FX from STAGE, HOME: STAGE");
        track_select(0);
        press(B_ENV);
        CHECK(!lnp_stage && cur_page()->fam == FAM_ENV, "STAGE, ENV: the sound's ENV page (%s stage %u fam %u home %u sel %u)", cur_page()->title, (unsigned)lnp_stage, (unsigned)cur_page()->fam, (unsigned)ui.home, (unsigned)song.sel);
        encs[panel.enc[EN_PRESET]] += 1;
        frames(2);
        press(B_HOME);
        CHECK(lnp_stage, "ENV from STAGE, SELECT, HOME: STAGE (Jim O4)");
        lnp_stage = 0;                                   /* (open_page opens by the family button: not from STAGE here) */
        open_page(GR_LSND);
        press(B_SAVE);
        press(B_HOME);
        CHECK(!lnp_stage && cur_page()->graph == GR_LSND, "a sound's page from SOUNDS, HOME: SOUNDS (the tree) (%s %u %s)", cur_page()->title, (unsigned)lnp_stage, ui.msg);
        open_page(GR_LSND);                              /* (review B1) EDIT on DR from a song page: KIT, not the GRID */
        song.sel = TRK_DRUM;
        drum_page = 0;
        press(B_EDIT);
        CHECK(on_drum_page() && drum_page == 1u, "DR selected, SOUNDS, EDIT: KIT (%u)", drum_page);
        {                                                /* (1.2.3, Jim on the Elite) K2 at the tree's bottom: the kit
                                                          * stays. A detent counted after the wheel's read waits */
            int16_t kit = TDRUM->p[P_E0], bpm = song.g[G_BPM], ff = song.g[G_FXFADE];
            uint32_t i;
            wheel(1);                                    /* (2.7: after DRUM the drums' FX, one sequence; 2.5: DRUM the
                                                          * last, four detents stayed on it) */
            CHECK(on_drum_page() && drum_page == 2u && TDRUM->p[P_E0] == kit, "K2 on KIT: DRUM (2.5)");
            wheel(-1);
            enc_hold = 0;
            lnp_lvl_wheel();
            encs[panel.enc[EN_PRESET]] += 1;             /* (the scan's ISR, between the two reads) */
            drum_screen_input(0, 0, 0);
            CHECK(TDRUM->p[P_E0] == kit && on_drum_page() && drum_page == 1u, "K2 back on DRUM KIT: the kit as it "
                  "was (%d -> %d), still KIT", kit, TDRUM->p[P_E0]);
            enc_hold = 0;
            encs[panel.enc[EN_PRESET]] = 0;
            frames(2);
            open_page(GR_LSND);
            song.sel = 0;
            frames(2);
            hold_btn(B_SCL, 1);
            frames(3);
            for (i = 0; i < 3u; i++)
                encs[panel.enc[EN_SELECT]] += 1, frames(2);
            CHECK(song.g[G_BPM] == bpm, "K3 with SEL held: no tempo (%d -> %d)", bpm, song.g[G_BPM]);
            hold_btn(B_SCL, 0);
            frames(3);
            fm1_ms += 2000;
            hold_btn(B_FX, 1);
            frames(3);
            for (i = 0; i < 3u; i++)
                encs[panel.enc[EN_SELECT]] += 1, frames(2);
            CHECK(song.g[G_FXFADE] == ff && song.g[G_BPM] == bpm, "K3 with FX held: no FADE, no tempo (%d -> %d)", ff,
                  song.g[G_FXFADE]);
            hold_btn(B_FX, 0);
            frames(3);
            fm1_ms += 2000;
            frames(2);
        }
        go_home();
        {                                                /* review round 2: Jim N8 (USER SAVE: the sound's name), N9 */
            char fn[16], un[16];
            uint32_t sl = UP_SLOTS - 1u;
            track_select(0);
            song.playing = 0;
            lnp_foot_name(0, fn);
            up_ui(2, sl);
            up_name(sl, un);
            CHECK(up_used(sl) && !strcmp(un, fn), "N8: USER SAVE names the preset as the sound (%s / %s)", un, fn);
            up_ui(1, sl);
            open_page(GR_LSET);
            lnp_slot = (uint8_t)((lnp_cur + 1u) % LNP_SONGS);
            encs[panel.enc[EN_PRESET]] -= 2;             /* (2.1: BANKS is before BANK LIST; the banks' wheel; 2.2: ALL
                                                          * PRESETS between) */
            frames(2);
            CHECK(cur_page()->graph == GR_LLIB && lnp_slot == lnp_cur, "N9: SONGS opens on the song loaded (%u, %u)",
                  (unsigned)lnp_slot, (unsigned)lnp_cur);
            go_home();
        }
        {                                                /* long review round 2 (Jim N1 N3 N5 N6 N7) */
            int16_t b0;
            uint32_t pf;
            track_select(0);
            open_page(GR_LSND);
            b0 = song.g[G_BPM];
            encs[panel.enc[EN_SELECT]] += 1;
            frames(2);
            CHECK(song.g[G_BPM] == b0 && cur_page()->graph == GR_LSND,
                  "N1: SELECT on SOUNDS: no tempo (2.1: the parts shown, SOUNDS alone on its level, BROWSE gone to the lists; %d -> %d, %u)",
                  b0, song.g[G_BPM], (unsigned)cur_page()->graph);
            open_page(GR_BROWSE);                        /* (2.1: PRESETS, the lists' first page) */
            {                                            /* UX Expert (Jim 2026-12-05; 1.4.1: BROWSE) beside SOUNDS */
                uint32_t k, n, gq;
                k = page_pos(&n);
                CHECK(k == 2u && n == 3u, "UX: BROWSE is ALL PRESETS 2/3 (2.2, the parts shown: BANK PRESETS is SOUNDS "
                      "below them; %u/%u)", (unsigned)k, (unsigned)n);
                song.playing = 0;
                lnp_snd_sel = lnp_tsnd[0];               /* (the track's own sound: stored back where it is) */
                lnp_save_tap();
                CHECK(cur_page()->graph == GR_BROWSE && lnp_pon_on() == LNP_PON_BRW, "UX: BROWSE, USE: PUT ON (1.4.1)");
                lnp_pon_row = LNP_PON_NPL;               /* OTHER SONG... (2.0: after the 16 places) */
                lnp_save_tap();
                CHECK(cur_page()->graph == GR_BROWSE && lnp_usub_on() == 1u, "UX: PUT ON, OTHER PLACE...: SEND TO");
                lnp_save_tap();
                CHECK(cur_page()->graph == GR_BROWSE && lnp_lconf, "UX: SEND TO, SAVE once (taken): asks again");
                lnp_save_tap();
                CHECK(cur_page()->graph == GR_LSND && !strcmp(ui.msg, "PRESET STORED"),
                      "UX: SEND TO, SAVE twice: stored, back on SOUNDS (%s)", ui.msg);
                open_page(GR_BROWSE);
                press(B_HOME);
                CHECK(lnp_stage, "UX: HOME from BROWSE: STAGE (2.1: PRESETS is level 1; was PARTS)");
                lnp_stage = 0;
                {   /* (1.4.3, QA QW-E4) HOME out of BROWSE: the track's sound as it was, the song not "unsaved"; PUT ON keeps */
                    track_t *t = &trk[0];
                    int16_t p0[P_COUNT];
                    uint32_t e0, r0, u0;
                    int un0;
                    open_page(GR_LSND);
                    t->p[P_ATK] = (int16_t)(t->p[P_ATK] == 20 ? 21 : 20);   /* (an edit not stored: given back too) */
                    e0 = t->eng_req, r0 = t->preset, u0 = t->user, un0 = lnp_unsaved();
                    memcpy(p0, t->p, sizeof p0);
                    open_page(GR_BROWSE);
                    lnp_brw_knob(0, 3);
                    frames(2);
                    CHECK(t->eng_req != e0 || t->preset != r0 || t->user != u0, "E4: BROWSE, KNOB 1: another sound heard");
                    press(B_HOME);
                    CHECK(lnp_stage && t->eng_req == e0 && t->preset == r0 && t->user == u0 &&
                              !memcmp(t->p, p0, sizeof p0) && lnp_unsaved() == un0,
                          "E4: HOME: the sound as it was, its edit too, unsaved as before (%u %u %u, %d)",
                          (unsigned)t->eng_req, (unsigned)t->preset, (unsigned)t->user, lnp_unsaved());
                    lnp_stage = 0;
                    open_page(GR_BROWSE);
                    lnp_brw_knob(0, 3);
                    frames(2);
                    e0 = t->eng_req, r0 = t->preset, u0 = t->user;
                    lnp_snd_sel = lnp_tsnd[0];
                    lnp_save_tap();                      /* USE: PUT ON, on T1 */
                    lnp_pon_row = 0;
                    lnp_save_tap();
                    if (lnp_pon_on())
                        lnp_save_tap();                  /* (a place taken: SAVE again) */
                    frames(2);
                    if (!lnp_stage && !ui.home && cur_page()->graph == GR_BROWSE)
                        press(B_HOME);
                    CHECK(t->eng_req == e0 && t->preset == r0 && t->user == u0, "E4: PUT ON, then HOME: the sound kept (%s)",
                          ui.msg);
                }
                open_page(GR_LSCN2);
                lnp_scn_sel = lnp_scene;
                gq = lnp_scn_groove(&lnp_scn[lnp_scn_sel]);
                lnp_save_tap();
                CHECK(cur_page()->graph == GR_LGRV && lnp_grv_sel == gq,   /* (2.3, UX D1: OFF / KEYS: none, 2.2: 1) */
                      "UX: SAVE on PART DRUMS: GROOVES on the part's groove (%u, %u)", (unsigned)lnp_grv_sel, (unsigned)gq);
            }
            open_page(GR_LGRV);
            lnp_seq_tap();
            frames(2);
            CHECK(on_drum_page() && is_drum(TSEL), "N3: GROOVES, SEQ: the GRID, on DR");
            {                                            /* (review C2-3) the title: the bank's groove (2.3, UX D2: the
                                                          * one in the steps; 2.2 set lnp_groove_now alone) */
                char gt[24];
                uint8_t d0 = lnp_scn[lnp_dscn()].drum;
                lnp_scn[lnp_dscn()].drum = 1u;           /* (KEYS) */
                lnp_grid_title(gt);
                CHECK(!strcmp(gt, "GRV --"), "C2-3: no groove (KEYS), GRID says GRV -- (%s)", gt);
                lnp_scn[lnp_dscn()].drum = 1u << 1 | 1u;
                lnp_grid_title(gt);
                CHECK(!strncmp(gt, "GRV 1/", 6) || strstr(gt, "EDITED"), "C2-3: groove 1, its name (%s)", gt);
                lnp_scn[lnp_dscn()].drum = d0;
            }
            press(B_HOME);
            frames(2);
            CHECK(!on_drum_page() && song.sel == 0u, "N3: out of the GRID, the track before it (T%u)", song.sel + 1u);
            go_home();
            open_page(GR_TRK);
            lnp_stage = 0;
            press(B_FX);
            pf = ui.page;
            encs[panel.enc[EN_PRESET]] += 1;
            frames(2);
            CHECK(ui.page != pf && cur_page()->fam == FAM_FX, "N6: SELECT, the next FX page");
            go_home();
            open_page(GR_TRK);
            lnp_stage = 0;
            press(B_FX);
            CHECK(ui.page == pf, "N6: FX opens on its first page again (%s)", cur_page()->title);
            go_home();
            for (pf = 0; pf < NPAGES && PAGES[pf].id[0] != P_FTYPE; pf++)
                ;
            CHECK(pf < NPAGES && PAGES[pf].id[1] == 0xFFu && PAGES[pf].id[2] == 0xFFu && PAGES[pf].id[3] == 0xFFu,
                  "N7: EDIT > FILTER, the TYPE only (CUT RES KTR on EDIT 2)");
            go_home();                                   /* (N5's menu: gone in 1.0, SETUP 2 instead) */
        }
        song.sel = 0;
        lnp_show_enter();
        hold_btn(B_GLO, 1);
        frames(5);
        CHECK(layer_now() == LY_PLAY, "Show: GLO held, no layer under the stage controls");
        hold_btn(B_GLO, 0);
        frames(5);
        if (lnp_cur != LNP_NONE && lnp_tsnd[0] < LNP_SND) {   /* (UX Expert, Jim 2026-12-05) what Show does does not stay */
            uint8_t t0 = lnp_tsnd[0], p0 = lnp_place, s0;
            int16_t b0 = song.g[G_BPM];
            uint32_t w = fl_erases + fl_progs;
            song.playing = 0;
            ui.msg[0] = 0;
            wheel(1);                                    /* (2.7, Jim 2026-12-25: the banks' wheel says the bank first) */
            CHECK(lnp_show && lnp_place == p0 && !strncmp(ui.msg, "BANK ", 5), "Show: the banks' wheel, its first detent "
                  "says the bank (%u, was %u; %s)", (unsigned)lnp_place, (unsigned)p0, ui.msg);
            fm1_ms += 2500;                              /* (past the time its next detents change the bank) */
            frames(2);
            encs[panel.enc[EN_SELECT]] += 1;             /* (2.0: the presets' wheel walks the song's sounds) */
            frames(2);
            fm1_ms += 200;
            CHECK(lnp_show && (lnp_nsounds() < 2u || lnp_place != p0) && lnp_tsnd[song.sel] == lnp_place &&
                  strcmp(ui.msg, "SHOW LOCK") != 0, "Show: PRESETS steps to the next sound (%u, was %u; %s)",
                  (unsigned)lnp_place, (unsigned)p0, ui.msg);
            encs[panel.enc[EN_SELECT]] -= 1;
            frames(2);
            fm1_ms += 200;
            CHECK(lnp_place == p0, "Show: and back (%u)", (unsigned)lnp_place);
            s0 = song.sel;
            {                                            /* (2.7, Jim 2026-12-25: the tempo again, as 2.0; the volumes
                                                          * under SAVE's shift: lnp_showvol_test, lnp_wheels_test) */
                int16_t d0 = song.g[G_DRLVL];
                fm1_ms += 1000;
                encs[panel.enc[EN_ALGO]] -= 1;
                frames(2);
                CHECK(song.g[G_DRLVL] == d0 && song.g[G_BPM] == b0 - 1 && song.sel == s0 && strcmp(ui.msg, "SHOW LOCK") != 0,
                      "Show: ALGORITHM, the tempo (2.7; the drums %d -> %d, the tempo %d -> %d)", d0, song.g[G_DRLVL], b0,
                      song.g[G_BPM]);
                fm1_ms += 1000;
                encs[panel.enc[EN_ALGO]] += 1;
                frames(2);
                CHECK(song.g[G_BPM] == b0, "Show: ALGORITHM back (%d, was %d)", song.g[G_BPM], b0);
            }
            CHECK(song.sel == s0 && fl_erases + fl_progs == w, "Show: the sound kept, nothing written");
            hold_btn(B_FX, 1);                           /* (UX Expert, Jim 2026-12-05) FX held: PUNCH */
            frames(2);
            CHECK(lnp_pon && punch.req == (int8_t)lnp_pfx && strcmp(ui.msg, "SHOW LOCK") != 0, "Show: FX held, PUNCH");
            hold_btn(B_FX, 0);
            frames(2);
            CHECK(!lnp_pon && punch.req == -1, "Show: FX let go, PUNCH off");
            hold_btn(B_SCL, 1);
            frames(2);
            CHECK(lnp_drop, "Show: SEL held, DROP");
            hold_btn(B_SCL, 0);
            frames(2);
            CHECK(!lnp_drop, "Show: SEL let go (stopped), DROP off");
            press(B_ARP);
            CHECK(lnp_latch && ((lnp_latch >> 8) & 3u) == s0, "Show: ARP, LATCH on the chosen sound's player");
            encs[panel.enc[EN_ALGO]] += 1;
            frames(2);
            CHECK(lnp_latch && ((lnp_latch >> 8) & 3u) == s0 && song.sel == s0, "Show: ALGORITHM (2.7: the drums' volume), LATCH stays");
            encs[panel.enc[EN_ALGO]] -= 1;
            frames(2);
            press(B_ARP);
            CHECK(!lnp_latch, "Show: ARP again, LATCH off");
            press(B_ARP);
            hold_btn(B_FX, 1);
            frames(2);
            CHECK(fl_erases + fl_progs == w, "Show: PUNCH, LATCH, nothing written");
            lnp_scene_go(lnp_scene);
            CHECK(lnp_tsnd[0] == t0, "Show: the part asked again puts its sounds back (%u, %u)", lnp_tsnd[0], t0);
            lnp_snd_step(1);
            song.g[G_BPM] = (int16_t)(lnp_song(lnp_cur)->bpm + 7);
            fx_space = 90;
            lnp_show_exit();
            hold_btn(B_FX, 0);
            CHECK(!lnp_latch && !lnp_pon, "Show left: LATCH and FX's PUNCH let go");
            CHECK(lnp_tsnd[0] == t0 && song.g[G_BPM] == lnp_song(lnp_cur)->bpm && !fx_space,
                  "Show left: the song's tempo, its part, the STAGE knobs clean (%u, %d)", lnp_tsnd[0], song.g[G_BPM]);
        } else {
            CHECK(0, "Show: a song with a sound on T1 to test with");
            lnp_show_exit();
        }
        frames(5);
    }
    song.playing = 0;
    frames(5);
    {                                                    /* phase 3: the song's sounds and its scenes */
        uint32_t k1, e1;
        const lnp_song_t *s12;
        go_home();
        song.sel = 0;
        set_sound(0, ENGI_TINE, 2);                      /* (1.1: was DIGITAL, retired) */
        set_sound(1, 3, 1);
        set_sound(2, 0, 4);
        lnp_cur = LNP_NONE;                              /* (a new song, from scratch) */
        lnp_scn_default(lnp_scn);
        lnp_tsnd[0] = 0, lnp_tsnd[1] = 1, lnp_tsnd[2] = 2;
        lnp_slot = 12;
        lnp_knob(GR_LLIB, 3, 1);
        lnp_knob(GR_LLIB, 3, 1);
        s12 = lnp_song(12);
        CHECK(lnp_used(12) && lnp_cur == 12 && lnp_scn_count() == 1 && s12->snd[0].engine == ENGI_TINE &&
              s12->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM, "a new song: sounds 1..3 from the tracks, its own drums, one scene");
        set_sound(0, 5, 0);                              /* STORE: track 1's new sound as sound 5 */
        lnp_snd_sel = 4;
        lnp_knob(GR_LSND, 5, 1);
        lnp_knob(GR_LSND, 5, 1);
        s12 = lnp_song(12);
        CHECK(s12->snd[4].kind == LNP_SND_PART && s12->snd[4].engine == 5 && lnp_tsnd[0] == 4 && s12->snd[0].engine == ENGI_TINE,
              "SOUNDS > STORE: sound 5 = track 1's, sound 1 kept (tsnd %u)", lnp_tsnd[0]);
        lnp_snd_sel = 0;                                 /* TO: sound 1 back into track 1 */
        snd_to();
        CHECK(trk[0].eng_req == ENGI_TINE && lnp_tsnd[0] == 0, "SOUNDS > TO: sound 1 into track 1 (%u)", trk[0].eng_req);
        {                                                /* (1.4.1, Jim: before, KNOB 2 the TRACK, 0.9) KNOB 2: nothing */
            open_page(GR_LSND);
            track_select(0);
            frames(2);
            encs[panel.enc[EN_K2]] += 1;
            frames(3);
            CHECK(song.sel == 0u, "SOUNDS, KNOB 2: T1 still (%u)", song.sel);
            encs[panel.enc[EN_K2]] -= 1;
            frames(3);
        }
        {                                                /* SOUNDS, KNOB 1: heard while browsing, given back */
            open_page(GR_LSND);
            song.sel = 0;
            set_sound(0, ENGI_DCO, 0);                            /* (track 1 edited, not stored) */
            lnp_snd_sel = 1;
            lnp_knob(GR_LSND, 0, -1);
            CHECK(trk[0].eng_req == ENGI_TINE && lnp_pv.on, "SOUNDS, KNOB 1: sound 1 heard on track 1 (%u)", trk[0].eng_req);
            lnp_knob(GR_LSND, 0, 4);
            CHECK(trk[0].eng_req == 5 && lnp_tsnd[0] == 0, "KNOB 1: sound 5 heard, the track's sound still 1");
            lnp_knob(GR_LSND, 0, -1);                    /* sound 4: empty in 2.0 (the drums: the song's own, no place) */
            CHECK(lnp_snd_kind(lnp_song(lnp_cur), 3) == LNP_SND_EMPTY && song.sel == 0u && trk[0].eng_req == 5,
                  "2.0: KNOB 1 on sound 4 (empty, the drums out of the list): nothing new heard (sel %u, eng %u)",
                  song.sel, trk[0].eng_req);
            lnp_knob(GR_LSND, 0, 1);                     /* and back on sound 5 */
            CHECK(song.sel == 0u && trk[0].eng_req == 5, "KNOB 1 on a synth sound: the keys on track 1 again");
            lnp_knob(GR_LSND, 0, -1);
            lnp_pv_end(1);                               /* (2.0: no drum sound to browse onto, given back as 1.4 did) */
            go_home();
            lnp_poll();
            CHECK(song.sel == 0u && !lnp_pv_osel && trk[0].eng_req == ENGI_DCO,
                  "SOUNDS left on an empty sound: the keys on track 1, its own sound");
            open_page(GR_LSND);
            lnp_knob(GR_LSND, 0, 1);
            lnp_knob(GR_LSND, 0, 2);                     /* sound 7, empty: nothing heard, then STORE */
            lnp_knob(GR_LSND, 5, 1);
            lnp_knob(GR_LSND, 5, 1);
            s12 = lnp_song(12);
            CHECK(s12->snd[6].kind == LNP_SND_PART && s12->snd[6].engine == ENGI_DCO && trk[0].eng_req == ENGI_DCO && !lnp_pv.on,
                  "STORE while browsing: what the track had (eng %u), the track given back (%u)", s12->snd[6].engine,
                  trk[0].eng_req);
            lnp_knob(GR_LSND, 0, -6);
            CHECK(trk[0].eng_req == ENGI_TINE, "KNOB 1 back on sound 1: heard");
            go_home();
            lnp_poll();
            CHECK(trk[0].eng_req == ENGI_TINE && lnp_tsnd[0] == 0 && !lnp_pv.on,   /* (1.2, Jim on the Elite; before: */
                  "SOUNDS left: sound 1, heard, stays on track 1 (%u, tsnd %u)", trk[0].eng_req, lnp_tsnd[0]);   /* given back) */
            open_page(GR_LSND);
            lnp_knob(GR_LSND, 0, 4);
            lnp_knob(GR_LSND, 1, 1);
            CHECK(song.sel == 0u && trk[0].eng_req == 5 && lnp_tsnd[0] == 0 && lnp_pv.on,
                  "1.4.1: KNOB 2: T1 still selected, sound 5 heard on it, not put (%u, tsnd %u)", trk[0].eng_req, lnp_tsnd[0]);
            lnp_knob(GR_LSND, 1, -1);
            lnp_knob(GR_LSND, 0, -4);
            go_home();
            lnp_poll();
            open_page(GR_LSND);
            lnp_knob(GR_LSND, 0, 4);
            snd_to();
            go_home();
            lnp_poll();
            CHECK(trk[0].eng_req == 5 && lnp_tsnd[0] == 4, "TO after browsing: kept (%u, tsnd %u)", trk[0].eng_req,
                  lnp_tsnd[0]);
            open_page(GR_LSND);                          /* (0.9, Jim) KNOB 1 to sound 1, SAVE: its EDIT, sound 1 kept */
            lnp_knob(GR_LSND, 0, -4);
            CHECK(lnp_pv.on && trk[0].eng_req == ENGI_TINE && lnp_tsnd[0] == 4, "KNOB 1: sound 1 heard on track 1");
            lnp_save_tap();
            lnp_poll();
            CHECK(cur_fam() == FAM_EDIT && song.sel == 0u && trk[0].eng_req == ENGI_TINE && lnp_tsnd[0] == 0 && !lnp_pv.on,
                  "SOUNDS, SAVE on the sound browsed: its EDIT pages, on track 1 (fam %u, eng %u, tsnd %u, %s)",
                  (unsigned)cur_fam(), trk[0].eng_req, lnp_tsnd[0], ui.msg);
            open_page(GR_LSND);                          /* (as before: sound 7 cleared, sound 1 on track 1) */
            lnp_knob(GR_LSND, 0, -4);
            snd_to();
            lnp_knob(GR_LSND, 0, 6);
            lnp_knob(GR_LSND, 3, 1);
            lnp_knob(GR_LSND, 3, 1);
            s12 = lnp_song(12);
            CHECK(s12->snd[6].kind == LNP_SND_EMPTY && trk[0].eng_req == ENGI_TINE && lnp_tsnd[0] == 0 && !lnp_pv.on,
                  "back as it was (kind %u, eng %u)", s12->snd[6].kind, trk[0].eng_req);
            song.sel = 0;                                /* INIT (batch 3: TOOLS gone, an action of SOUNDS) */
            lnp_knob(GR_LSND, 6, 1);                     /* (2.1, QA F21-03: INIT is the row's, place 7 here, empty: */
            CHECK(!strcmp(ui.msg, "EMPTY PLACE") && !ui.arm, "SOUNDS > INIT on an empty place: said, not asked (%s)",
                  ui.msg);                               /* said, no question; then on place 1, track 1's, as before) */
            lnp_knob(GR_LSND, 0, -6);
            lnp_knob(GR_LSND, 6, 1);
            CHECK(strstr(ui.msg, "INIT") != 0 && trk[0].eng_req == ENGI_TINE, "SOUNDS > INIT: SAVE once asks (%s)", ui.msg);
            lnp_knob(GR_LSND, 6, 1);
            CHECK(strcmp(ui.msg, "PRESET INIT") == 0 && trk[0].eng_req == ENGI_TINE && !lnp_pv.on, "SOUNDS > INIT: SAVE again inits (%s)",
                  ui.msg);
            snd_to();                     /* (sound 1 back on track 1) */
            lnp_snd_sel = 0;
            CHECK(lnp_put_snd(8, 0) == 0 && lnp_snd_kind(lnp_song(12), 8) == LNP_SND_PART &&
                  lnp_snd_kind(lnp_song(12), 5) == LNP_SND_EMPTY, "(0.9) sound 9 a reference, sound 6 free");
            open_page(GR_LSND);                          /* SAVE on a reference: a copy into the first free of 1-7 */
            lnp_knob(GR_LSND, 0, 8);
            lnp_save_tap();
            lnp_poll();
            CHECK(cur_fam() == FAM_EDIT && lnp_place == 8u && lnp_tsnd[song.sel] == 8u &&
                  lnp_snd_kind(lnp_song(12), 5) == LNP_SND_EMPTY && lnp_snd_kind(lnp_song(12), 8) == LNP_SND_PART,
                  "2.0: SOUNDS, SAVE on sound 9 (a reference): sound 9 itself edited, no copy (16 equal places; tsnd %u)",
                  lnp_tsnd[song.sel]);
            open_page(GR_LSND);
            lnp_knob(GR_LSND, 0, -8);
            snd_to();
            CHECK(lnp_tsnd[0] == 0 && lnp_put_snd(5, LNP_NONE) == 0 && lnp_put_snd(8, LNP_NONE) == 0 &&
                  lnp_snd_kind(lnp_song(12), 5) == LNP_SND_EMPTY && lnp_snd_kind(lnp_song(12), 8) == LNP_SND_EMPTY,
                  "and back as it was (tsnd %u)", lnp_tsnd[0]);
            lnp_snd_sel = 0;
        }
        scn_knob(GR_LSCN, 0, 1);                         /* SCENES: NEW, track 1 plays sound 5, track 2 nothing */
        CHECK(lnp_scn_sel == 1 && lnp_scn_count() == 1, "SCENES: the NEW row");
        scn_knob(GR_LSCN, 1, 3);
        CHECK(lnp_scn_count() == 2 && lnp_scn[1].snd[0] == 4 && lnp_scene == 1 && trk[0].eng_req == 5,
              "scene 2 made: track 1 on sound 5, heard (count %u, snd %u, eng %u)", lnp_scn_count(), lnp_scn[1].snd[0],
              trk[0].eng_req);
        scn_knob(GR_LSCN, 2, -5);
        CHECK(lnp_scn[1].snd[1] == LNP_NONE && trk[1].p[P_MUTE], "scene 2: track 2 silent");
        scn_knob(GR_LSCN2, 1, -1);
        CHECK(!lnp_scn[1].drum && TDRUM->p[P_MUTE], "scene 2: the drums off");
        CHECK(lnp_scn_poly(1) <= 3u, "the poly count");
        frames(120);
        CHECK(!lnp_set_dirty, "the scenes saved 1.5 s after the last change");
        CHECK(!lnp_unsaved(), "a scene switched: nothing unsaved");
        lnp_boot();                                      /* power cycle */
        lnp_load_now(12);
        CHECK(lnp_scn_count() == 2 && lnp_scene == 0 && trk[0].eng_req == ENGI_TINE && !trk[1].p[P_MUTE] && !TDRUM->p[P_MUTE],
              "power cycle: 2 scenes, scene 1 loaded (eng %u)", trk[0].eng_req);
        lnp_scene_step(1);
        CHECK(lnp_scene == 1 && trk[0].eng_req == 5 && trk[1].p[P_MUTE] && TDRUM->p[P_MUTE], "next scene");
        {   /* 1.1 (Jim 2026-12-11): a song's sound is its preset (or USER sound) as it is: an edit not kept, the mix and
             * the arp the song's; ENTRY ON THE 1 (1.2): the sound at once, its arp on the 1 */
            const lnp_song_t *sg;
            uint32_t k, m = LNP_SNDS, bar = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG], was, sc = lnp_scene, pm;
            int16_t rel, pan;
            lnp_scene_go(0);
            track_select(0);
            lnp_load_now(lnp_cur);
            rel = trk[0].p[P_REL], pan = trk[0].p[P_PAN];
            trk[0].p[P_REL] = (int16_t)(rel > 60 ? rel - 9 : rel + 9);
            CHECK(!lnp_unsaved(), "a song's sound: an edit of RELEASE not unsaved");
            trk[0].p[P_PAN] = (int16_t)(pan + 2);
            CHECK(lnp_unsaved(), "its PAN (the mix): unsaved");
            CHECK(lnp_put(lnp_cur, 1) != 2, "saved");
            lnp_load_now(lnp_cur);
            CHECK(trk[0].p[P_REL] == rel && trk[0].p[P_PAN] == pan + 2, "loaded: RELEASE its preset's (%d %d), PAN the song's",
                  trk[0].p[P_REL], rel);
            trk[0].p[P_PAN] = pan;
            CHECK(lnp_put(lnp_cur, 1) != 2, "saved back");
            trk[0].p[P_ARATE] = (int16_t)(trk[0].p[P_ARATE] > 3 ? trk[0].p[P_ARATE] - 2 : trk[0].p[P_ARATE] + 2);
            CHECK(!lnp_unsaved(), "C (Jim 2026-12-12): the arp is the sound's: an edit of RATE not unsaved");
            trk[0].p[P_AMODE] = AM_UP;                   /* (an arp turned on by hand: SLOOP 2.7 would keep it) */
            lnp_load_now(lnp_cur);
            CHECK(arp_is_sounds(&trk[0]) && trk[0].p[P_AMODE] != AM_UP, "C: loaded: the sound's own arp (MODE %d)",
                  trk[0].p[P_AMODE]);
            sg = lnp_song(lnp_cur);
            was = lnp_tsnd[0];
            for (k = 0; k < LNP_SNDS && m == LNP_SNDS; k++)
                if (k != was && lnp_snd_kind(sg, k) == LNP_SND_PART)
                    m = k;
            CHECK(m < LNP_SNDS && was < LNP_SNDS, "ENTRY: another synth sound (%u, %u)", m, was);
            lnp_entm = (uint16_t)(1u << m);
            transport_req = 1;
            frames(2);
            for (k = 0; k < 400u && lnp_six() % bar != 5u; k++)
                frames(1);
            lnp_snd_pick(m);
            pm = lnp_place_trk(m) % NPART;               /* (2.0: on a free player, the contract's 2) */
            CHECK(lnp_place == m && lnp_tsnd[pm] == m && song.sel == pm && strncmp(ui.msg, "PRESET ", 7) == 0,
                  "1.2 (Jim): ENTRY ON THE 1, playing: the sound changed at once (%u on %u, %s)", lnp_place, pm, ui.msg);
            {                                            /* (1.2) its arp: a chord mid-bar starts on the next 1 */
                uint32_t on = 0, at = 0, k2, s0;
                trk[pm].p[P_AMODE] = AM_UP, trk[pm].p[P_ARATE] = 6;
                frames(2);
                for (k = 0; k < 400u && lnp_six() % bar != 5u; k++)
                    frames(1);
                s0 = lnp_six();
                input_on(&trk[pm], 60, 100);
                input_on(&trk[pm], 64, 100);
                for (k2 = 0; k2 < 20000u && !on; k2++) {
                    audio_blocks(1);
                    if (trk[pm].arp_note)
                        on = 1, at = lnp_six();
                    if (!(k2 % 22u))
                        lnp_poll(), fm1_ms += 16;
                }
                CHECK(on && at >= (s0 / bar + 1u) * bar && at < (s0 / bar + 1u) * bar + 4u,   /* (its grid's first step from
                                                         * the 1: on it in x/4; in 7/8 a quarter's grid may land after) */
                      "1.2: ENTRY ON THE 1: the arp's first note from the 1, none before (%u, at %u, bar %u)", on, at, bar);
                input_off(&trk[pm], 60), input_off(&trk[pm], 64);
                frames(4);
                for (k = 0; k < 20000u && lnp_six() % bar != 1u; k++)
                    audio_blocks(1);
                input_on(&trk[pm], 60, 100);
                for (k2 = 0, on = 0; k2 < 300u && !on; k2++)
                    audio_blocks(1), on = trk[pm].arp_note != 0, at = lnp_six();
                CHECK(on && at % bar <= 2u, "1.2: a chord an eighth after the 1 at most: the arp on it, now (%u)", at % bar);
                input_off(&trk[pm], 60);
                lnp_entm = 0;
                frames(4);
                for (k = 0; k < 400u && lnp_six() % bar != 5u; k++)
                    frames(1);
                input_on(&trk[pm], 60, 100);
                for (k2 = 0, on = 0; k2 < 300u && !on; k2++)
                    audio_blocks(1), on = trk[pm].arp_note != 0, at = lnp_six();
                CHECK(on && at % bar >= 5u && at % bar <= 7u, "1.2: ENTRY NOW: the arp at once (%u)", at % bar);
                input_off(&trk[pm], 60);
                trk[pm].p[P_AMODE] = 0;
            }
            if (lnp_snd_pick(was)) {                     /* (2.7.x, Jim: the arp turned above is an edit: said first) */
                fm1_ms += 600;
                lnp_snd_pick(was);
            }
            CHECK(lnp_place == was && lnp_tsnd[song.sel % NPART] == was, "ENTRY NOW: at once");
            transport_req = 2;
            frames(30);
            CHECK(!song.playing && !transport_req, "stopped");
            lnp_bg = 0, lnp_w1 = 0;                      /* (the background clock STOP leaves: off, as before) */
            lnp_scene_go(sc);
        }
        {   /* 1.1.2 (Jim on the Elite): GLO > KEY VELOCITY's curve drawn again when CURVE, MIN or MAX change */
            uint32_t g0 = lnp_sig(), c0 = vel_curve, m0 = vel_max;
            vel_curve = (uint8_t)((c0 + 1u) % VC_N);
            CHECK(lnp_sig() != g0, "1.1.2: VELO: another CURVE, the graph drawn again");
            vel_curve = (uint8_t)c0, vel_max = (uint8_t)(m0 > 64u ? m0 - 1u : m0 + 1u);
            CHECK(lnp_sig() != g0, "1.1.2: VELO: another MAX, the graph drawn again");
            vel_max = (uint8_t)m0;
        }
        {   /* 1.2 (Jim 2026-12-12): GLO > KEY VELOCITY a curve per engine: the page opens on the selected track's engine,
             * KNOB 4 steps through the engines (never a retired one) and DRUMS; the graph drawn again */
            uint32_t s0 = song.sel, e, g0, seen = 0, ok = 1, drums = 0, h0 = ui.home, st0 = lnp_stage, m0 = ui.menu;
            song.sel = 0;
            ui.home = 0, lnp_stage = 0, ui.menu = 0;
            open_page(GR_LVEL);
            frames(2);
            CHECK(vel_ed == vel_eng(TSEL) && vel_ed < NENGINES, "1.2 VELO: opens on T1's engine (%u)", vel_ed);
            g0 = lnp_sig();
            for (e = 0; e < VEL_NE + 2u; e++) {
                encs[panel.enc[EN_K4]] += 1;
                frames(1);
                ok &= vel_ed >= NENGINES || !ENG_HIDDEN(vel_ed);
                drums |= vel_ed == VEL_DRUMS;
                seen |= 1u << (vel_ed % 32u);
            }
            CHECK(ok && drums && lnp_sig() != g0, "1.2 VELO: KNOB 4 steps the engines, no retired one, and DRUMS (%08x)", seen);
            vel_ed = (uint8_t)vel_eng(TSEL);
            song.sel = (uint8_t)s0;
            ui.home = (uint8_t)h0, lnp_stage = (uint8_t)st0, ui.menu = (uint8_t)m0;
            frames(2);
        }
        {   /* 1.1.1 (the Elite's MY ATUN of 1.0.1): a song's reference to a retired engine's preset (DIGITAL had 22, its
             * place now 1): SOUNDS names the sound it is now, never reads past the engine's presets */
            static lnp_csong_t sb[LNP_PER_BANK];          /* (1.4.1: the bank as stored, lnp_song4.h) */
            uint32_t k = lnp_cur, b = k / LNP_PER_BANK, e = ENGI_DIGITAL, p = 21;
            lnp_plc_t *pl;
            char nm[9];
            memcpy(sb, lnp_bank_xip[b], sizeof sb);
            if (sb[k % LNP_PER_BANK].ver == LNP_VER5) {  /* (2.0: the song saved as v5 by now) */
                lnp_pl5_t *p5 = &((lnp_c5song_t *)sb)[k % LNP_PER_BANK].pl[LNP_SND];
                memset(p5, 0, sizeof *p5);
                p5->f = 1u, p5->rhi = (uint8_t)ENGI_DIGITAL, p5->rlo = 21, p5->level = 0xFFu, p5->pan = LNP_PAN_OWN;
                pl = 0;
            } else {
                pl = &sb[k % LNP_PER_BANK].plc[LNP_SND];
                memset(pl, 0, sizeof *pl);
                pl->kind = LNP_SND_PART, pl->engine = ENGI_DIGITAL, pl->preset = 21, pl->level = LNP_LV_OWN,
                pl->pan = LNP_PAN_OWN;
            }
            (void)pl;
            CHECK(!lnp_st_save(OBJ_SONG0 + b, sb, sizeof sb), "1.1.1: a reference to DIGITAL's 22nd stored");
            lnp_bank_find(b);
            lnp_fac_live(&e, &p);
            lnp_snd_label(nm, k, LNP_SND);
            CHECK(lnp_snd_kind(lnp_song(k), LNP_SND) == LNP_SND_PART && !strncmp(nm, ENGINES[e]->presets[p].name, 8),
                  "1.1.1: SOUNDS names it as the sound it is now (%s)", nm);
            open_page(GR_LSND);
            frames(4);
            lnp_load_now(k);
        }
        {   /* 1.1 (Auditor A1): a SAMPLE sound without its set plays TINE EP; a save then keeps the SAMPLE sound */
            const lnp_song_t *sg;
            lnp_snd_t keep;
            uint32_t n, j;
            lnp_load_now(lnp_cur);
            track_select(0);
            n = lnp_tsnd[0];
            sg = lnp_song(lnp_cur);
            CHECK(n < LNP_SND && sg, "A1: track 1 on an editable sound (%u)", n);
            keep = sg->snd[n];
            set_engine_of(&trk[0], ENGI_SAMPLE);
            apply_preset_to(&trk[0], 0);
            CHECK(lnp_put(lnp_cur, 1) != 2 && lnp_song(lnp_cur)->snd[n].engine == ENGI_SAMPLE, "A1: a SAMPLE sound saved");
            lnp_smp_fb_on = 1;
            lnp_load_now(lnp_cur);
            lnp_smp_fb();
            CHECK(trk[0].eng_req == ENGI_FM6 && !trk[0].preset, "A1: no set: TINE EP (eng %u)", trk[0].eng_req);
            CHECK(!lnp_unsaved(), "A1: TINE EP in its place: nothing unsaved");
            CHECK(lnp_put(lnp_cur, 1) != 2 && lnp_song(lnp_cur)->snd[n].engine == ENGI_SAMPLE, "A1: saved: still the SAMPLE sound");
            apply_preset_to(&trk[0], 1);
            lnp_smp_fb();
            CHECK(lnp_unsaved(), "A1: another FM6 sound picked: unsaved");
            CHECK(lnp_put(lnp_cur, 1) != 2 && lnp_song(lnp_cur)->snd[n].engine == ENGI_FM6, "A1: saved: that one");
            lnp_smp_fb_on = 0;
            set_engine_of(&trk[0], keep.engine);         /* (the sound back as it was) */
            apply_preset_to(&trk[0], keep.preset);
            trk[0].user = keep.user;
            for (j = 0; j < P_COUNT; j++)
                trk[0].p[j] = keep.p[j];
            CHECK(lnp_put(lnp_cur, 1) != 2 && !memcmp(lnp_song(lnp_cur)->snd[n].p, keep.p, sizeof keep.p), "A1: put back");
            lnp_load_now(lnp_cur);
        }
        {                                                /* v0.3 (Jim): QUANT, FILL, COUNT IN, END, DROP */
            uint32_t k, at, bar, col1 = lnp_scn[1].col, c, fills = 0;
            lnp_scene_go(0);
            bar = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG];  /* (sixteenths) */
            lnp_scn[1].col |= 0x80u;                     /* PART 2: FILL */
            lnp_quant = 1;
            transport_req = 1;
            frames(2);
            CHECK(song.playing && !ci_on, "QUANT: PLAY (COUNT IN OFF: at once)");
            for (k = 0; k < 400u && lnp_six() % bar != 5u; k++)
                frames(1);
            lnp_scene_step(1);
            CHECK(lnp_scene == 0 && lnp_qscn == 1u && lnp_qat % bar == 0u && lnp_qat > lnp_six() && lnp_fill_s != LNP_S_NONE &&
                  lnp_fill_e == lnp_qat, "QUANT 1 BAR: PART+ waits for the bar (%u, now %u), its fill armed", lnp_qat,
                  lnp_six());
            {                                            /* C3-1: CUED: the band's words (no name: PART 2) */
                char nm[8], w[16] = "CUED: ";
                char sv[sizeof lnp_scn[1].name];
                memcpy(sv, lnp_scn[1].name, sizeof sv);
                if (!lnp_scn_name(1, nm))
                    str_cpy(nm, "PART 2", sizeof nm);
                str_cpy(w + 6, nm, sizeof w - 6);
                CHECK(strcmp(ui.msg, w) == 0, "QUANT: the part waiting said as on the band (%s)", ui.msg);
                memset(lnp_scn[1].name, ' ', sizeof sv);
                lnp_scene_step(-1), lnp_scene_step(1);
                CHECK(strcmp(ui.msg, "CUED: PART 2") == 0, "QUANT: a part with no name: CUED: PART 2 (%s)", ui.msg);
                memcpy(lnp_scn[1].name, sv, sizeof sv);
            }
            at = lnp_qat;
            for (k = 0; k < 400u && lnp_scene == 0u; k++) {
                if (lnp_six() + 4u >= at && lnp_dmask() != 0xFFFFu)
                    fills++;
                frames(1);
            }
            CHECK(lnp_scene == 1u && lnp_six() + 1u >= at && lnp_six() <= at + 1u && lnp_qscn == LNP_NONE,
                  "QUANT: PART 2 on its bar (at %u, now %u)", at, lnp_six());
            CHECK(fills > 0u && lnp_fill_s == LNP_S_NONE, "FILL: the last beat the fill's (%u frames), then done", fills);
            for (k = 0; k < 400u && lnp_six() % bar != 3u; k++)
                frames(1);
            lnp_scene_step(-1);
            CHECK(lnp_qscn == 0u && lnp_scene == 1u, "PART-: PART 1 waits (%u)", lnp_qscn);
            lnp_scene_step(1);
            CHECK(lnp_qscn == LNP_NONE && lnp_scene == 1u, "then PART+: the one playing, nothing waits (%u)", lnp_qscn);
            lnp_quant = 0;
            lnp_scene_step(-1);
            CHECK(lnp_scene == 0u, "QUANT NOW: at once");
            lnp_quant = 2;
            lnp_scene_step(1);
            CHECK(lnp_qscn == LNP_NONE || lnp_qat % (2u * bar) == 0u, "QUANT 2 BARS: on a 2-bar phrase (%u)", lnp_qat);
            lnp_quant = 1;
            lnp_qscn = LNP_NONE;
            for (k = 0; k < LNP_SONGS && (k == lnp_cur || !lnp_used(k)); k++)
                ;
            if (k < LNP_SONGS) {                         /* a song, on the bar: it loads there and the music goes on */
                uint32_t q = k, was = lnp_cur;
                lnp_show = 1;
                lnp_go(q);
                at = lnp_qat;
                CHECK(lnp_qsong && lnp_cue == q && lnp_cur == was, "QUANT: a song asked for waits for the bar");
                for (k = 0; k < 400u && lnp_cur != q; k++)
                    frames(1);
                CHECK(lnp_cur == q && song.playing && lnp_six() + 1u >= at && lnp_six() <= at + 1u && !lnp_qsong,
                      "QUANT: the song on its bar, still playing (at %u, now %u)", at, lnp_six());
                lnp_show = 0;
                lnp_load_now(was);
                lnp_quant = 0;
                lnp_scene_go(1);
            }
            lnp_quant = 0;
            lnp_qpoll();
            c = lnp_ped[LNP_PA_DROP];
            CHECK(lnp_ped[LNP_PA_END] == 31u && c == 85u, "END, DROP: CC 31, 85 by default (%u %u)", lnp_ped[LNP_PA_END], c);
            lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7 | 127u), lnp_mq_w++;
            lnp_midi_poll();
            CHECK(lnp_drop && lnp_dmask() == 0u, "DROP held: the drums' steps silent");
            for (k = 0; k < 400u && lnp_six() % bar != 6u; k++)
                frames(1);
            lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7), lnp_mq_w++;
            lnp_midi_poll();
            at = lnp_drop_s;
            CHECK(lnp_drop && at % bar == 0u && at > lnp_six(), "DROP let go: back on the one (%u)", at);
            for (k = 0; k < 400u && lnp_drop; k++)
                frames(1);
            CHECK(!lnp_drop && lnp_six() >= at && lnp_six() <= at + 2u, "DROP: the drums back on the one (%u, %u)", at,
                  lnp_six());
            for (k = 0; k < 400u && lnp_six() % bar != 2u; k++)
                frames(1);
            lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(lnp_ped[LNP_PA_END] << 7 | 127u), lnp_mq_w++;
            lnp_midi_poll();
            at = lnp_end_s;
            CHECK(at % bar == 0u && at > lnp_six(), "END: on the next one (%u)", at);
            for (k = 0; k < 400u && song.playing; k++)
                frames(1);
            CHECK(!song.playing && lnp_six() >= at && lnp_six() <= at + 2u && lnp_end_s == LNP_S_NONE,
                  "END: stopped on the one (%u, %u)", at, lnp_six());
            lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(lnp_ped[LNP_PA_END] << 7), lnp_mq_w++;
            lnp_midi_poll();
            lnp_cin = 1;
            frames(1);
            transport_req = 1;
            frames(3);
            CHECK(!song.playing && ci_on, "COUNT IN: clicks first");
            for (k = 0; k < 600u && !song.playing; k++)
                frames(1);
            at = (uint32_t)(240000u / (uint32_t)song.g[G_BPM] / 16u) * LNP_SIGE[lnp_sig_now % LNP_NSIG] / 8u;
            CHECK(song.playing && k + 4u >= at && k <= at + 4u, "COUNT IN: a bar, then PLAY (%u frames, a bar %u)", k, at);
            transport_req = 2;
            frames(2);
            lnp_cin = 0;
            lnp_quant = 3;
            lnp_cin = 1;
            lnp_set_save();
            lnp_quant = 0, lnp_cin = 0, lnp_ped[LNP_PA_END] = 7;
            lnp_boot();
            CHECK(lnp_quant == 3u && lnp_cin == 1u && lnp_ped[LNP_PA_END] == 31u, "QUANT, COUNT IN, END: kept with the set");
            lnp_quant = 0, lnp_cin = 0;
            frames(1);
            lnp_scn[1].col = (uint8_t)col1;
            lnp_set_save();
            lnp_load_now(12);
            lnp_scene_step(1);
        }
        {                                                /* a reset that is not a power-on: the song and scene back */
            lnp_poll();
            lnp_warm = 1;
            lnp_boot();
            CHECK(lnp_resumed && lnp_cur == 12 && lnp_scene == 1 && trk[0].eng_req == 5 && trk[1].p[P_MUTE],
                  "reset: song 13 scene 2 again (cur %u scene %u)", lnp_cur, lnp_scene);
            lnp_boot();                                  /* reset again before 10 s: the usual boot */
            CHECK(!lnp_resumed && lnp_scene == 0, "a second reset within 10 s: not resumed again");
            lnp_load_now(12);
            lnp_scene_step(1);
            lnp_poll();
            lnp_warm = 0;
            lnp_boot();                                  /* power-on: forgotten */
            CHECK(!lnp_resumed && lnp_scene == 0, "power-on: not resumed");
            lnp_load_now(12);
            lnp_scene_step(1);
        }
        {                                                /* 6.3: each sound its own PAT notes, saved with the song */
            song.sel = 0;
            arp_plen[0] = 0;
            lnp_knob(GR_LPAT, 0, 1);
            CHECK(arp_prec == 1u, "ARP PAT: REC on, track 1");
            arp_pat[0][0] = 67, arp_pat[0][1] = 71, arp_pat[0][2] = 74, arp_plen[0] = 3;
            lnp_knob(GR_LPAT, 4, 1);
            CHECK(arp_plen[0] == 2u, "ARP PAT: UNDO drops the last note");
            lnp_knob(GR_LPAT, 1, 1);
            CHECK(trk[0].p[P_AMODE] == AM_PAT, "ARP PAT: MODE PAT");
            lnp_knob(GR_LPAT, 0, -1);
            CHECK(lnp_unsaved(), "PAT notes changed: the song unsaved");
            lnp_put(12, 1);
            s12 = lnp_song(12);
            {                                            /* (1.2.3, Jim 2026-12-13) the song keeps no notes: the bank's */
                const lnp_patrec_t *pr = s12->pref[4] ? lnp_patrec(s12->pref[4] - 1u) : 0;
                CHECK(s12->ver == LNP_VER5 && pr && pr->len == 2u && pr->ev[1] == 71u && !s12->pref[0],
                      "the song: sound 5 points at a bank pattern of its 2 notes (P%02u), none kept in the song; sound 1 "
                      "none", s12->pref[4]);
            }
            lnp_scene_step(-1);
            CHECK(arp_plen[0] == 0u, "scene 1: sound 1 on track 1, its (no) notes");
            lnp_scene_step(1);
            CHECK(arp_plen[0] == 2u && arp_pat[0][0] == 67u && arp_pat[0][1] == 71u, "scene 2: sound 5's notes back");
            lnp_boot();
            lnp_load_now(12);
            lnp_scene_step(1);
            CHECK(arp_plen[0] == 2u && arp_pat[0][1] == 71u, "power cycle: the PAT notes kept");
            lnp_knob(GR_LPAT, 5, 1);
            lnp_knob(GR_LPAT, 5, 1);
            CHECK(arp_plen[0] == 0u, "ARP PAT: CLEAR (twice)");
            trk[0].p[P_AMODE] = 0;
            lnp_put(12, 1);
            CHECK(!lnp_song(12)->pref[4], "CLEAR saved: sound 5 without a pattern");
            /* (1.2.3's "an older song's own notes dropped": 2.0's working record has no pat[] / plen[] left) */
            {                                            /* (1.2.3, QA C30-1) USED counts a sound once; a PAT on a track
                                                          * without a song's sound: not kept, said */
                uint32_t p, u;
                uint8_t ts = lnp_tsnd[1];
                arp_pat[0][0] = 60, arp_pat[0][1] = 62, arp_plen[0] = 2, trk[0].p[P_AMODE] = AM_PAT;
                lnp_put(12, 1);
                p = lnp_song(12)->pref[4];
                u = p ? lnp_pbk_used(p - 1u) : 99u;
                CHECK(p && u == 1u, "C30-1: a bank pattern one sound uses: USED 1 (P%02u, %u)", p, u);
                lnp_tsnd[1] = LNP_NONE, arp_pat[1][0] = 50, arp_plen[1] = 1, lnp_pmsg[0] = 0;
                lnp_put(12, 1);
                CHECK(!strstr(lnp_pmsg, "T2"), "2.0: a player without a sound: not kept, no T2 named (%s)", lnp_pmsg);
                lnp_tsnd[1] = ts, arp_plen[1] = 0, arp_plen[0] = 0, trk[0].p[P_AMODE] = 0, lnp_pmsg[0] = 0;
                lnp_put(12, 1);
                CHECK(!lnp_song(12)->pref[4], "C30-1: put back, sound 5 without a pattern");
            }
            {                                            /* (Jim 2026-12-13: 24 x 64 kept) a full pattern */
                uint32_t L[65], c = 0, k, m;
                for (k = 0; k < ARP_PATN; k++)
                    arp_pat[0][k] = (uint8_t)(48u + k % 24u);
                arp_plen[0] = (uint8_t)ARP_PATN;
                m = lnp_on_arp_list(&trk[0], L, &c);
                CHECK(m <= 64u && c <= 64u, "a pattern of %u notes: the arp's list within its 64 (%u)", (unsigned)ARP_PATN, m);
                CHECK(lnp_pat_put(LNP_NPAT - 1u, arp_pat[0], ARP_PATN, LNP_NPAT - 1u) == 0 && lnp_patrec(LNP_NPAT - 1u) &&
                          lnp_patrec(LNP_NPAT - 1u)->len == ARP_PATN && lnp_patrec(LNP_NPAT - 1u)->ev[ARP_PATN - 1u] == arp_pat[0][ARP_PATN - 1u],
                      "P24: %u events kept", (unsigned)ARP_PATN);
                lnp_pat_put(LNP_NPAT - 1u, 0, 0, LNP_NPAT);
                arp_plen[0] = 0;
            }
            {                                            /* (2.0) a chain: P23 then P24 (NEXT, byte 10), back to P23 */
                static lnp_pbank_t cb;
                track_t *t = &trk[0];
                const uint8_t a[2] = {60, 0x81}, c[2] = {64, 0xC1};
                uint8_t seen[5], sp = arp_plen[0], spr = arp_pref[0], sv[ARP_PATN];
                int16_t pr = t->p[P_APROB], oc = t->p[P_AOCT];
                uint32_t k;
                memcpy(sv, arp_pat[0], ARP_PATN);
                CHECK(!lnp_pat_put(22, a, 2, 22) && !lnp_pat_put(23, c, 2, 23), "chain: P23, P24 stored");
                memcpy(&cb, lnp_pbank_xip, sizeof cb);
                ((uint8_t *)&cb.p[22])[10] = 24, cb.p[23].next = 23;     /* (P24 back to P23: the chain's end) */
                CHECK(!lnp_st_save(OBJ_PATS, &cb, sizeof cb), "chain: the bank with NEXT stored");
                lnp_pbank_find();
                memcpy(arp_pat[0], a, 2), arp_plen[0] = 2, arp_pref[0] = 23, arp_pgen++;
                CHECK(lnp_pch_tot(0) == 4u, "chain: P23 2 steps + P24 2 (%u)", lnp_pch_tot(0));
                t->p[P_APROB] = 127, t->p[P_AOCT] = 1;
                arp_end(t);
                t->arp_idx = 0xFFFFFFFFu;
                for (k = 0; k < 5u; k++) {
                    arp_pat_step(t, 0, 1000);
                    seen[k] = t->arp_note;
                }
                CHECK(seen[0] == 60 && seen[1] == 60 && seen[2] == 64 && !seen[3] && seen[4] == 60,
                      "chain: P23's note, its tie, P24's note, its rest, P23 again (%u %u %u %u %u)", seen[0], seen[1],
                      seen[2], seen[3], seen[4]);
                arp_end(t);
                CHECK(!lnp_pat_put(22, a, 2, 22) && lnp_patrec(22)->next == 24u, "chain: P23 stored again, its NEXT kept");
                memcpy(&cb, lnp_pbank_xip, sizeof cb);
                cb.p[23].next = 24;                      /* (a loop on itself, and P24 -> P23 -> P24: each once) */
                lnp_st_save(OBJ_PATS, &cb, sizeof cb), lnp_pbank_find();
                CHECK(lnp_pch_tot(0) == 4u, "chain: a loop ends it (%u)", lnp_pch_tot(0));
                cb.p[22].next = 99;
                lnp_st_save(OBJ_PATS, &cb, sizeof cb), lnp_pbank_find();
                CHECK(lnp_pch_tot(0) == 2u, "chain: NEXT 99 read as none (%u)", lnp_pch_tot(0));
                cb.p[22].next = 24, cb.p[23].next = 0;
                lnp_st_save(OBJ_PATS, &cb, sizeof cb), lnp_pbank_find();
                lnp_pat_put(23, 0, 0, LNP_NPAT);
                CHECK(lnp_patrec(22)->next == 0u && lnp_pch_tot(0) == 2u, "chain: P24 deleted, P23 ends there");
                arp_pref[0] = 0, arp_pgen++;
                CHECK(lnp_pch_tot(0) == 2u, "chain: a sound's own pattern, no chain");
                lnp_pat_put(22, 0, 0, LNP_NPAT);
                memcpy(arp_pat[0], sv, ARP_PATN);
                arp_plen[0] = sp, arp_pref[0] = spr, arp_pgen++;
                t->p[P_APROB] = pr, t->p[P_AOCT] = oc;
            }
            lnp_scene_step(-1);
        }
        {                                                /* 7.2: a user groove, from the drum steps */
            uint32_t k;
            uint8_t dr0 = lnp_scn[lnp_scene].drum, sc0 = lnp_scene;
            lnp_scene_apply(lnp_scene, 1);               /* (2.3: the steps as the part has them, nothing EDITED) */
            lnp_knob(GR_LGRV, 0, -40);                   /* (2.3, UX D1: KNOB 1 loads at once: OFF, KEYS, ROCK; 2.2: */
            lnp_knob(GR_LGRV, 0, 2);                     /* the cursor, then LOAD, SAVE twice) */
            CHECK(lnp_groove_now == 1u && (TDRUM->dstep[0].on[0] & 1u) && lnp_scn_groove(&lnp_scn[lnp_scene]) == 1u,
                  "2.3: GROOVE: KNOB 1 on ROCK, the song's groove (the part playing), into the drum steps at once");
            dstep_set(&TDRUM->dstep[1], 13, LV_SOFT, 0);  /* (as the GRID does) a shaker on step 2 */
            CHECK(lnp_grv_edited(), "2.3: the shaker: ROCK EDITED");
            lnp_gst = 0;
            lnp_act_run = 1, lnp_knob(GR_LGRV, 2, 1), lnp_act_run = 0;   /* STORE into USER 1 (empty: at once; 2.2: a cursor on it) */
            CHECK((TDRUM->dstep[1].on[1] & (1u << 5)) && lnp_groove_now == LNP_NGROOVE + 1u && !lnp_grv_edited() &&
                      lnp_scn_groove(&lnp_scn[lnp_scene]) == LNP_NGROOVE + 1u && !strcmp(ui.msg, "STORED IN USER 1"),
                  "2.3: STORE: the drum steps as they are (the shaker), the part on USER 1 (%s)", ui.msg);
            lnp_scn[sc0].drum = dr0;                     /* (the part's drums as they were) */
            CHECK(lnp_ugr(0) == 16u && lnp_pbank_xip && lnp_pbank_xip->gh[0].ok == LNP_LGR_OK, "USER 1 saved (16 steps), in the bank");
            {
                uint32_t cell[DRUM_LANES][4], div = 0, len = lnp_groove_cells(LNP_NGROOVE + 1u, cell, &div);
                CHECK(len == 16u && div == 2u && LNP_CELL(cell, 0, 0) == 1u && LNP_CELL(cell, 13, 1) == 2u && LNP_CELL(cell, 2, 4) == 1u,
                      "USER 1: the kick, the soft shaker, the snare as played");
                CHECK(lnp_pbank_xip->gh[0].nl == lnp_lgr_rows() && lnp_lgr_rows() >= 4u, "USER 1: every sound with a hit kept (%u rows)",
                      (unsigned)lnp_lgr_rows());
            }
            lnp_scn_sel = 1;
            scn_knob(GR_LSCN2, 1, -40);
            scn_knob(GR_LSCN2, 1, 1 + (int32_t)LNP_NGROOVE + 1);   /* OFF -> KEYS -> .. USER 1 */
            CHECK(lnp_scn_groove(&lnp_scn[1]) == LNP_NGROOVE + 1u && (TDRUM->dstep[1].on[1] & (1u << 5)),
                  "scene 2: DRUMS USER 1, written (shaker on step 2)");
            frames(120);
            lnp_boot();
            CHECK(lnp_ugr(0) == 16u, "power cycle: USER 1 kept");
            lnp_load_now(12);
            lnp_gst = 0;                                 /* (2.3: CLEAR's USER on KNOB 2) */
            lnp_knob(GR_LGRV, 3, 1);
            lnp_knob(GR_LGRV, 3, 1);
            CHECK(!lnp_ugr(0), "USER 1 cleared");
            {   /* 0.9 (Jim 2026-12-08): the GRID's LEN, 1-4 pages (OCT+), a groove of 64 steps, the 16 sounds; full */
                uint32_t cell[DRUM_LANES][4], div = 0, j, l, full = 0;
                static track_t keep;                              /* (the drums as they were, after) */
                uint8_t gn = lnp_groove_now, gl = lnp_grv_ld;
                keep = *TDRUM;
                lnp_groove_put(1);
                CHECK(trk_len(TDRUM) == 16u, "ROCK: 16 steps");
                lnp_grid_len();
                CHECK(trk_len(TDRUM) == 32u && !strcmp(ui.msg, "LEN 2 PAGES"), "OCT+: LEN 2 pages (%s)", ui.msg);
                lnp_grid_len();
                lnp_grid_len();
                CHECK(trk_len(TDRUM) == 64u, "OCT+ twice more: 4 pages");
                dstep_set(&TDRUM->dstep[50], 9, LV_HARD, 0);
                lnp_grid_len();
                CHECK(trk_len(TDRUM) == 16u && dstep_has(&TDRUM->dstep[50], 9), "OCT+ after 4: 1 page, page 4 kept hidden");
                lnp_grid_len();
                lnp_grid_len();
                lnp_grid_len();
                CHECK(lnp_ugr_save(1, 0) == 0 && lnp_ugr(1) == 64u, "USER 2: 64 steps saved");
                CHECK(lnp_groove_cells(LNP_NGROOVE + 2u, cell, &div) == 64u && LNP_CELL(cell, 9, 50) == 3u && LNP_CELL(cell, 0, 0) == 1u,
                      "USER 2: step 51's hard hit (lane 9), the kick");
                lnp_groove_put(0);
                lnp_groove_put(LNP_NGROOVE + 2u);
                CHECK(trk_len(TDRUM) == 64u && dstep_has(&TDRUM->dstep[50], 9) && dstep_lvl(&TDRUM->dstep[50], 9) == LV_HARD,
                      "USER 2 into the steps: 64, the hit on 51");
                for (l = 0; l < DRUM_LANES; l++)                    /* every sound on the first step */
                    dstep_set(&TDRUM->dstep[0], l, LV_NORM, 0);
                for (j = 0; j < LNP_UGR; j++)
                    full |= j != 1u && lnp_ugr_save(j, 0) == 4;
                CHECK(full && lnp_ugr(1) == 64u && lnp_lgr_rows() <= LNP_LGR_ROWS, "8 grooves of 16 sounds: GROOVES FULL, USER 2 kept (%u rows)",
                      (unsigned)lnp_lgr_rows());
                for (j = 0; j < LNP_UGR; j++)
                    lnp_ugr_save(j, 1);
                CHECK(!lnp_ugr(1) && !lnp_ugr(7) && !lnp_lgr_rows(), "all cleared");
                lnp_groove_put(0);
                lnp_drec = (uint8_t)(1u << TRK_DRUM);            /* the GRID's REC: a hit played is written */
                song.playing = 1;
                drum_input(6, LV_NORM, 0, 1);
                for (j = 0, l = 0; j < NSTEP; j++)
                    l |= dstep_has(&TDRUM->dstep[j], 6);
                song.playing = 0;
                CHECK(l, "GRID REC: the hit recorded into the steps");
                lnp_poll();
                CHECK(!lnp_drec, "GRID REC: off once off the GRID");
                *TDRUM = keep;
                lnp_groove_now = gn, lnp_grv_ld = gl;
            }
            open_page(GR_LGRV);                          /* (2.3, UX D1) KNOB 1 loads, GROOVE left: it stays (2.2: heard */
            {                                            /* only, given back on leaving) */
                uint8_t d0 = lnp_scn[lnp_dscn()].drum;
                lnp_scene_apply(lnp_scene, 1);
                lnp_knob(GR_LGRV, 0, -40);
                lnp_knob(GR_LGRV, 0, 4);                 /* OFF, KEYS, ROCK, ROCK 2, POP */
                CHECK(lnp_groove_now == 3u && lnp_scn_groove(&lnp_scn[lnp_dscn()]) == 3u, "GROOVE, KNOB 1: POP loaded (%u)",
                      lnp_groove_now);
                go_home();
                lnp_poll();
                CHECK(lnp_groove_now == 3u && lnp_scn_groove(&lnp_scn[lnp_dscn()]) == 3u, "GROOVE left: POP stays");
                lnp_scn[lnp_dscn()].drum = d0;
            }
            for (k = 0; k < 2u; k++)
                CHECK(lnp_scn[k].used == LNP_SCN_USED || k, "the scenes untouched");
            lnp_scn_sel = 1;
            scn_knob(GR_LSCN2, 1, -40);
            frames(120);
        }
        {                                                /* 6.4: SCN LINK */
            lnp_scn_sel = 0;
            scn_knob(GR_LSCNL, 1, 1);
            CHECK(lnp_link == 0u, "LINK: one track alone links nothing");
            scn_knob(GR_LSCNL, 2, 1);
            CHECK(lnp_link == 3u && lnp_scn_link(&lnp_scn[0]) == 3u, "LINK 1 + LINK 2: tracks 1 and 2 (%u)", lnp_link);
            scn_knob(GR_LSCN2, 2, 1);
            CHECK((lnp_scn[0].dry & 7u) == 7u && lnp_link == 3u, "FX DRY keeps the links");
            scn_knob(GR_LSCN2, 2, -1);
            lnp_scene_step(1);
            CHECK(lnp_link == 0u, "scene 2: no links");
            lnp_scene_step(-1);
            CHECK(lnp_link == 3u, "back to scene 1: linked");
            scn_knob(GR_LSCNL, 1, -1);
            scn_knob(GR_LSCNL, 2, -1);
            CHECK(lnp_link == 0u && !(lnp_scn[0].dry >> 3), "LINK off");
        }
        {                                                /* 7.1: a built-in groove a scene */
            lnp_scene_step(1);
            lnp_scn_sel = 1;
            scn_knob(GR_LSCN2, 1, 2);                    /* OFF -> KEYS -> ROCK */
            CHECK(lnp_scn_groove(&lnp_scn[1]) == 1u && !TDRUM->p[P_MUTE], "SCENES 2: DRUMS ROCK, the drums on");
            CHECK((TDRUM->dstep[0].on[0] & 1u) && (TDRUM->dstep[4].on[0] & 4u) && (TDRUM->dstep[2].on[0] & 16u) &&
                  !(TDRUM->dstep[1].on[0] | TDRUM->dstep[1].on[1]) && TDRUM->p[P_SLEN] == 16 && TDRUM->p[P_SDIV] == 2,
                  "ROCK written: kick 1, snare 5, hat 3, step 2 empty");
            lnp_scene_step(-1);
            CHECK(lnp_groove_now == 0u && !(TDRUM->dstep[0].on[0] | TDRUM->dstep[4].on[0]), "scene 1 (KEYS): the steps emptied");
            scn_knob(GR_LSCN2, 1, 30);
            CHECK(lnp_scn_groove(&lnp_scn[1]) == LNP_NGALL, "the last groove: USER 8 (%u)", lnp_scn_groove(&lnp_scn[1]));
            scn_knob(GR_LSCN2, 1, -40);
            CHECK(lnp_scn[1].drum == 0u && TDRUM->p[P_MUTE], "DRUMS all the way down: OFF");
            scn_knob(GR_LSCN2, 1, 1);
            scn_knob(GR_LSCN2, 1, 6);                    /* KEYS -> FUNK (6) */
            frames(120);
            lnp_boot();
            lnp_load_now(12);
            lnp_scene_step(1);
            CHECK(lnp_scn_groove(&lnp_scn[1]) == 6u && lnp_groove_now == 6u, "power cycle: scene 2 keeps FUNK");
            {                                            /* playing: a scene change keeps the time */
                uint32_t a0, b0;
                int16_t bpm = song.g[G_BPM];
                lnp_scene_step(-1);
                lnp_scn_sel = 0;
                scn_knob(GR_LSCN2, 1, 2);                /* scene 1: ROCK; scene 2: FUNK */
                song.playing = 1;
                frames(30);
                a0 = TDRUM->seq_abs;
                lnp_scene_step(1);
                frames(1);
                b0 = TDRUM->seq_abs;
                frames(30);
                CHECK(song.playing && song.g[G_BPM] == bpm && lnp_groove_now == 6u && b0 >= a0 && b0 - a0 <= 2u &&
                      TDRUM->seq_abs > b0 && TDRUM->seq_idx == TDRUM->seq_abs % 16u,
                      "playing, scene 2: FUNK goes on from the same place in the bar (%u -> %u -> %u)", a0, b0, TDRUM->seq_abs);
                lnp_scene_step(-1);                      /* a tail: track 2 rings out into a scene without it */
                frames(2);
                trk[1].p[P_REL] = 100;
                trk[1].p[P_PAN] += 3;                    /* (1.1: the mix is the song's, an edit of RELEASE not) */
                trk_note_on(&trk[1], 60, 100);
                frames(2);
                lnp_scene_step(1);                       /* (rehearsal, PAN edited: NOT SAVED, held back) */
                CHECK(lnp_scene == 0 && strcmp(ui.msg, "NOT SAVED: AGAIN TO GO") == 0,
                      "rehearsal, an edit not saved: the scene change waits (%s)", ui.msg);
                lnp_scene_step(1);                       /* again: scene 2, track 2 silent */
                frames(1);
                CHECK(lnp_ringing(1) && !trk[1].p[P_MUTE] && (lnp_hush & 2u), "scene change: track 2's tail rings on");
                trk_note_on(&trk[1], 64, 100);
                {
                    uint32_t i, n64 = 0;
                    for (i = 0; i < NVOICE; i++) n64 |= trk[1].v[i].active && trk[1].v[i].note == 64;
                    CHECK(!n64, "a ringing-out track takes no new note");
                }
                frames(600);
                CHECK(!lnp_ringing(1) && trk[1].p[P_MUTE] && !(lnp_hush & 2u), "its tail over: muted");
                {   /* (2.2, Auditor L2 of 2.1) the parts' NOT SAVED is keyed as a bank's: the pedal's PART- asks, the
                     * same pedal again goes; another control's question is not its answer, it asks its own */
                    uint32_t c = lnp_ped[LNP_PA_SCND], j;
                    trk[0].p[P_PAN] += 2;                /* (an edit not saved) */
                    CHECK(lnp_scene == 1 && lnp_unsaved() && c != LNP_PED_OFF && c < 128u, "L2: scene 2, an edit (%u, scene %u, unsaved %d, playing %d)", c, lnp_scene, lnp_unsaved(), song.playing);
                    for (j = 0; j < 2u; j++) {
                        fm1_ms += 300;
                        ui.msg[0] = 0;
                        lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7 | 127u), lnp_mq_w++;
                        frames(1);
                        lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7), lnp_mq_w++;
                        frames(1);
                        CHECK(j ? lnp_scene == 0 && strcmp(ui.msg, "NOT SAVED: AGAIN TO GO") :
                              lnp_scene == 1 && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"),
                              "L2: the pedal's PART- %s (scene %u, %s)", j ? "again: goes" : "asks", lnp_scene, ui.msg);
                    }
                    lnp_scene_go(1);
                    trk[0].p[P_PAN] += 2;
                    fm1_ms += 300;
                    lnp_nsv_ask(LNP_NS_KNOB(EN_PRESET) << 16 | 0x8000u | lnp_cur);   /* (the levels' wheel asked) */
                    fm1_ms += 300;
                    ui.msg[0] = 0;
                    lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7 | 127u), lnp_mq_w++;
                    frames(1);
                    lnp_mq[lnp_mq_w % LNP_MQ] = (uint16_t)(c << 7), lnp_mq_w++;
                    frames(1);
                    CHECK(lnp_scene == 1 && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"), "L2: within 2 s of another "
                          "control's question the pedal asks its own (scene %u, %s)", lnp_scene, ui.msg);
                    lnp_scene_go(1);
                }
                song.playing = 0;
                frames(5);
                lnp_scn_sel = 0;
                scn_knob(GR_LSCN2, 1, -1);
                lnp_scn_sel = 1;
            }
            scn_knob(GR_LSCN2, 1, -40);
            frames(120);
            lnp_scene_step(-1);
        }
        lnp_scene_step(1);
        CHECK(lnp_scene == 1, "no scene after the last");
        lnp_show_enter();
        e1 = fl_erases + fl_progs;
        {                                                /* (2.7, Jim 2026-12-23) the presets' wheel in Show: the preset's
                                                          * volume (2.0: the song's sounds; they are the banks' wheel's) */
            uint8_t p0 = lnp_place;
            int16_t l0 = trk[song.sel].p[P_LEVEL];
            ui.msg[0] = 0;
            press(B_SAVE);                               /* (2.7, Jim 2026-12-25: under SAVE's shift, the fourth wheel) */
            encs[panel.enc[EN_ALGO]] -= 1;
            frames(2);
            CHECK(lnp_place == p0 && trk[song.sel].p[P_LEVEL] == l0 - 1 && strcmp(ui.msg, "SHOW LOCK") != 0,
                  "2.7: Show: SAVE, ALGORITHM, the preset's volume (%d -> %d, the preset %u -> %u)", l0,
                  trk[song.sel].p[P_LEVEL], (unsigned)p0, (unsigned)lnp_place);
            encs[panel.enc[EN_ALGO]] += 1;
            frames(2);
            CHECK(trk[song.sel].p[P_LEVEL] == l0, "2.7: Show: ALGORITHM back (%d, was %d)", trk[song.sel].p[P_LEVEL], l0);
            fm1_ms += 4000;                              /* (the shift over by itself) */
            frames(3);
        }
        press(B_ENV);
        CHECK(lnp_scene == 0 && trk[0].eng_req == ENGI_TINE, "Show: ENV, the previous scene");
        press(B_LFO);
        CHECK(lnp_scene == 1, "Show: LFO, the next scene");
        {                                                /* (2.0, UX) SEQ in Show: the drums muted, again: on (the
                                                          * STAGE layer of 1.x: its button gone) */
            int m0 = lnp_drums_muted();
            press(B_SEQ);
            CHECK(lnp_drums_muted() != m0 && !lnp_pick, "2.0: Show: SEQ, the drums muted");
            press(B_SEQ);
            CHECK(lnp_drums_muted() == m0, "2.0: Show: SEQ again, the drums as they were");
        }
        CHECK(fl_erases + fl_progs == e1, "Show: scenes, no flash write");
        lnp_show_exit();
        frames(5);
        lnp_scn_sel = 1;
        scn_knob(GR_LSCN2, 3, 1);
        scn_knob(GR_LSCN2, 3, 1);
        CHECK(lnp_scn_count() == 1 && lnp_scene == 0, "SCENES 2 > ERASE: scene 2 gone");
        song.sel = 0;
    }
    {                                                    /* scenes: their arpeggiator, FX and name (phase 3, v2) */
        lnp_scn_t rd[LNP_SCN];
        lnp_snd_t cap;
        char nb[8];
        int16_t a0, d0 = 40;
        uint32_t t1;
        lnp_scn_sel = 0;
        for (t1 = 0; t1 < 3u; t1++)
            trk[t1].p[P_DLY] = d0;
        a0 = trk[0].p[P_AMODE];
        scn_knob(GR_LSCN3, 1, 2);                        /* ARP 1: SND -> OFF -> UP */
        CHECK(lnp_scn[0].arp[0] == 2 && trk[0].p[P_AMODE] == 1, "SCENES 3: ARP 1 UP on track 1 (%d)", trk[0].p[P_AMODE]);
        scn_knob(GR_LSCN2, 2, 1);                        /* FX: DRY */
        CHECK(trk[0].p[P_DLY] == 0 && trk[1].p[P_DLY] == 0 && trk[2].p[P_REV] == 0, "SCENES 2: FX DRY, the sends at 0");
        lnp_snd_from(&cap, 0);
        CHECK(cap.p[P_AMODE] == a0 && cap.p[P_DLY] == d0, "a scene's arp / FX never saved into the sound");
        scn_knob(GR_LSCN3, 1, -5);
        scn_knob(GR_LSCN2, 2, -1);
        CHECK(trk[0].p[P_AMODE] == a0 && trk[0].p[P_DLY] == d0 && trk[2].p[P_DLY] == d0,
              "SND again: the track's own arp and sends back");
        scn_knob(GR_LSCNN, 2, 1);                        /* the name: "A", then "AB", a space at 2: "A" again */
        scn_knob(GR_LSCNN, 1, 1);
        scn_knob(GR_LSCNN, 2, 2);
        CHECK(lnp_scn_name(0, nb) == 2 && strcmp(nb, "AB") == 0, "SCN NAME: AB (%s)", nb);
        scn_knob(GR_LSCNN, 2, -2);
        CHECK(lnp_scn_name(0, nb) == 1 && strcmp(nb, "A") == 0, "SCN NAME: a space at the end drops out (%s)", nb);
        CHECK(lnp_scn_col(0) == 0 && lnp_scn_col(1) == 1, "phase 6: each scene its own colour by default");
        scn_knob(GR_LSCNN, 3, 1);                        /* COLOR: blue -> green */
        CHECK(lnp_scn[0].col == 2 && lnp_scn_col(0) == 1, "SCN NAME > COLOR: the next one (%u)", (unsigned)lnp_scn[0].col);
        scn_knob(GR_LSCN3, 2, 1);                        /* ARP 2: OFF, kept with the setlist */
        lnp_set_save();
        lnp_scn_read(lnp_cur, rd);
        CHECK(rd[0].name[0] == 'A' && rd[0].arp[1] == 1 && !rd[0].dry && rd[0].col == 2,
              "the scene's name, colour and arp saved with the setlist");
        lnp_scene_step(0);
        CHECK(strcmp(ui.msg, "PART A") == 0, "said by its name (%s)", ui.msg);
        scn_knob(GR_LSCN3, 2, -1);
        lnp_sn_pos = 0;
        scn_knob(GR_LSCNN, 2, -1);
        scn_knob(GR_LSCNN, 3, -1);
        CHECK(lnp_scn_name(0, nb) == 0 && lnp_scn_col(0) == 0, "name and colour back");
        lnp_set_save();
    }
    {                                                    /* phase 4: the Show channel (GLO > MIDI 4) */
        static int32_t ob[2u * 64u];
        int16_t bpm0;
        uint32_t i0, sig0;
#define LNP_MIN(st, d1, d2) do { midi_in_q[mi_w % MQ] = ((st) >> 4) | (uint32_t)(st) << 8 | (uint32_t)(d1) << 16 | \
                                 (uint32_t)(d2) << 24; mi_w++; mix_block(ob, CTL); frames(3); } while (0)
        mi_r = mi_w;
        lnp_knob(GR_LMCH, 2, 5), lnp_knob(GR_LMIDI, 0, 1);   /* PEDAL CH 5 (SAME + 5), PC ON (0.5) */
        CHECK(lnp_mch == 5 && lnp_pedset == 6u && !lnp_mpc_off, "MIDI CHANNELS: PEDAL CH 5, PC ON");
        CHECK(lnp_set.n >= 2u, "the set has two songs (%u)", (unsigned)lnp_set.n);
        song.playing = 0;
        if (lnp_any_snd_edited()) {                      /* (2.1, V21-04: a preset edited and not stored asks NOT SAVED
                                                          * at a bank change, as an unsaved bank: the phases before left
                                                          * some; the bank loaded again, as stored) */
            for (i0 = 0; i0 < NPART; i0++)
                if (lnp_snd_edited(i0))
                    printf("lnp_song: (phase 4: track %u's preset edited, not stored: the bank loaded again)\n", (unsigned)i0);
            lnp_load_now(lnp_cur);
            frames(3);
        }
        CHECK(!lnp_any_snd_edited() && !lnp_unsaved(), "phase 4: no edit waiting (V21-04)");
        LNP_MIN(0xC4u, 1, 0);                            /* PC 1 on channel 5: the set's song 2 */
        CHECK(lnp_cur == lnp_set.slot[1], "PC 1: the set's song 2 (%u)", (unsigned)lnp_cur);
        LNP_MIN(0xC3u, 0, 0);                            /* another channel: nothing */
        CHECK(lnp_cur == lnp_set.slot[1], "PC on another channel: not the set's");
        LNP_MIN(0xB4u, 20, 127);                         /* CC 20: the previous song */
        CHECK(lnp_cur == lnp_set.slot[0], "CC 20: the previous song");
        LNP_MIN(0xB4u, 20, 0);                           /* (let go) */
        LNP_MIN(0xB4u, 21, 0);                           /* (a release: nothing) */
        CHECK(lnp_cur == lnp_set.slot[0], "CC 21 at 0: nothing");
        LNP_MIN(0xB4u, 21, 127);
        CHECK(lnp_cur == lnp_set.slot[1], "CC 21: the next song");
        LNP_MIN(0xB4u, 21, 0);                           /* (let go) */
        LNP_MIN(0xB4u, 20, 127);                         /* (robustness 1: a press acts once) */
        LNP_MIN(0xB4u, 20, 127);                         /* 127 again at once (a bounce, Jim 2026-12-05: LNP_PED_DEB) */
        CHECK(lnp_cur == lnp_set.slot[0], "CC 20 sent twice at once: one step back (%u)", (unsigned)lnp_cur);
        LNP_MIN(0xB4u, 20, 0);
        LNP_MIN(0xB4u, 21, 127);
        LNP_MIN(0xB4u, 21, 127);
        LNP_MIN(0xB4u, 21, 0);
        CHECK(lnp_cur == lnp_set.slot[1], "CC 21 twice then 0: one step on");
        LNP_MIN(0xB4u, 21, 0);
        lnp_scn_sel = 1;                                 /* a second scene, then CC 23 / 22 / 25 */
        scn_knob(GR_LSCN, 1, 1);
        lnp_scene_apply(0, 0);
        LNP_MIN(0xB4u, 23, 127);
        CHECK(lnp_scene == 1, "CC 23: the next scene (scene %u of %u, msg %s, playing %u)", (unsigned)lnp_scene, (unsigned)lnp_scn_count(), ui.msg, (unsigned)song.playing);
        LNP_MIN(0xB4u, 22, 127);
        CHECK(lnp_scene == 0, "CC 22: the previous scene");
        LNP_MIN(0xB4u, 25, 1);
        CHECK(lnp_scene == 1, "CC 25 = 1: scene 2");
        LNP_MIN(0xB4u, 25, 7);
        CHECK(lnp_scene == 1 && strcmp(ui.msg, "NO SUCH PART") == 0, "CC 25 = 7: no scene 8");
        bpm0 = song.g[G_BPM];
        for (i0 = 0; i0 < 3u; i0++) {                    /* CC 24: tap tempo, ~113 BPM (500 ms + the frames) */
            LNP_MIN(0xB4u, 24, 127);
            LNP_MIN(0xB4u, 24, 0);                       /* (let go: the next press counts) */
            fm1_ms += 436u;                              /* (+ 6 frames: 532 ms) */
        }
        CHECK(song.g[G_BPM] * 4 >= 105 * lnp_tapu && song.g[G_BPM] * 4 <= 120 * lnp_tapu, "CC 24: tap tempo (%d, was %d)",
              song.g[G_BPM], bpm0);
        lnp_knob(GR_LMIDI, 0, -1);                       /* PC OFF: the tracks' again */
        LNP_MIN(0xC4u, 0, 0);
        CHECK(lnp_cur == lnp_set.slot[1], "PC OFF: the set does not move");
        lnp_knob(GR_LMIDI, 0, 1);
        song.playing = 1;
        CHECK(!lnp_unsaved(), "the tempo tapped: momentary until SAVE, not unsaved (2.0, QA QW-V20-E28, the coordinator)");
        LNP_MIN(0xC4u, 0, 0);                            /* (1.4.4, the coordinator: a tapped tempo alone does not ask) */
        CHECK(lnp_cur == lnp_set.slot[1] && lnp_cue == lnp_set.slot[0], "PC while playing, the tempo tapped: CUE at once");
        song.playing = 0;
        frames(2);
        lnp_knob(GR_LMCH, 2, -17);
        CHECK(!lnp_mch, "SHOW CH OFF");
        song.g[G_BPM] = bpm0;
        song.g[G_SYNC] = 1;                              /* an external clock: tap does nothing, says so */
        mclk.alive = 1;
        mclk.last_ms = fm1_ms;
        tap_tempo();
        tap_tempo();
        CHECK(song.g[G_BPM] == bpm0 && strcmp(ui.msg, "EXT CLOCK") == 0, "tap with an external clock: EXT CLOCK");
        song.g[G_SYNC] = 0;
        mclk.alive = 0;
        {                                                /* phase 8: the pedal (GLO > MIDI 5) */
            uint32_t a0, s0;
            for (a0 = 0; a0 < LNP_PA; a0++)
                CHECK(lnp_ped[a0] == (a0 == LNP_PA_DROP ? 85u : a0 == LNP_PA_STOP ? 80u : a0 == LNP_PA_MALL ? LNP_PED_OFF : 20u + a0), "MIDI 5: action %u on CC %u by default (DROP 85, 0.5; STOP 80, MUTE OFF, 2.0)", (unsigned)a0, (unsigned)lnp_ped[a0]);
            lnp_knob(GR_LMCH, 2, 6);   /* (PEDAL 5: from OFF, 0.5) */
            song.playing = 0;
            song.sel = 0;
            lnp_play_place(0);
            CHECK(lnp_place == 0u && lnp_tsnd[song.sel] == 0, "sound 1 chosen");
            LNP_MIN(0xB4u, 27, 127);                     /* CC 27: SND + (2.0: the song's sounds) */
            CHECK(lnp_place != 0 && lnp_place < LNP_SNDS, "CC 27: the next sound (%u)", (unsigned)lnp_place);
            s0 = lnp_place;
            LNP_MIN(0xB4u, 26, 127);                     /* CC 26: SND - */
            CHECK(lnp_place == 0, "CC 26: back to sound 1 (from %u)", (unsigned)s0);
            song.sel = 0;
            lnp_knob(GR_LPED, 0, (int32_t)LNP_PA_LATCH); /* LATCH: LEARN a NOTE */
            CHECK(lnp_pact == LNP_PA_LATCH, "MIDI 5: ACTION LATCH");
            lnp_knob(GR_LPED, 3, 1);
            CHECK(lnp_plearn, "LEARN waits for a press");
            LNP_MIN(0x94u, 36, 100);
            CHECK(!lnp_plearn && lnp_ped[LNP_PA_LATCH] == 0x80u + 36u, "LEARN: LATCH on NOTE 36 (%02X)",
                  (unsigned)lnp_ped[LNP_PA_LATCH]);
            CHECK(!lnp_latch, "the learning press does nothing else");
            LNP_MIN(0x84u, 36, 0);
            fm1_ms += 200;                               /* (a person's next press: past LNP_PED_DEB) */
            LNP_MIN(0x94u, 36, 100);                     /* NOTE 36: LATCH on, armed (1.4.2: nothing sounds yet) */
            CHECK(lnp_latch && !trk[0].nheld && !lnp_ringing(0), "NOTE 36: LATCH on, armed, track 1 silent");
            LNP_MIN(0x84u, 36, 0);
            CHECK(lnp_latch, "the note-off: still latched");
            input_on(&trk[0], 64u, 100u);                /* a key played: it goes on sounding after it is let go */
            input_off(&trk[0], 64u);
            mix_block(ob, CTL), mix_block(ob, CTL);
            CHECK(trk[0].nheld + lnp_ringing(0) > 0, "LATCH: the key let go goes on sounding");
            input_on(&trk[0], 64u, 100u);                /* the same key again: let go */
            input_off(&trk[0], 64u);
            {
                uint32_t q;
                for (q = 0; q < 44100u * 3u / CTL; q++)
                    mix_block(ob, CTL);
            }
            CHECK(!trk[0].nheld && !lnp_ringing(0), "LATCH: the same key again lets it go");
            input_on(&trk[0], 67u, 100u);                /* held again: LATCH off lets it go */
            input_off(&trk[0], 67u);
            fm1_ms += 200;
            LNP_MIN(0x94u, 36, 100);
            CHECK(!lnp_latch && strcmp(ui.msg, "LATCH OFF") == 0, "NOTE 36 again: LATCH off");
            {
                uint32_t q;
                for (q = 0; q < 44100u * 3u / CTL; q++)
                    mix_block(ob, CTL);
            }
            CHECK(!trk[0].nheld && !lnp_ringing(0), "LATCH off: what it held ends");
            lnp_knob(GR_LPED, 3, 1);                     /* LEARN the same note for MUTE (2.0: action 15, the master;
                                                          * the 10th, DRUMS, the drums' mute): LATCH lets it go */
            lnp_knob(GR_LPED, 0, (int32_t)(LNP_PA_MALL - LNP_PA_LATCH));
            CHECK(!lnp_plearn && lnp_pact == LNP_PA_MALL, "another action: LEARN off (%u)", lnp_pact);
            lnp_knob(GR_LPED, 3, 1);
            LNP_MIN(0x94u, 36, 100);
            CHECK(lnp_ped[LNP_PA_MALL] == 0x80u + 36u && lnp_ped[LNP_PA_LATCH] == LNP_PED_OFF,
                  "one action a pedal: MUTE takes NOTE 36, LATCH OFF");
            LNP_MIN(0x94u, 36, 100);
            CHECK(lnp_mute && strcmp(ui.msg, "MUTED") == 0, "NOTE 36: MUTED");
            LNP_MIN(0x84u, 36, 0);                       /* (let go: the next press counts) */
            {
                int32_t pk = 0, j;
                for (j = 0; j < 4; j++)
                    mix_block(ob, CTL);
                for (j = 0; j < 128; j++)
                    pk = ob[j] > pk ? ob[j] : -ob[j] > pk ? -ob[j] : pk;
                CHECK(pk < 64, "MUTED: silence, the DC blocker's tail at most (peak %d)", (int)pk);
            }
            fm1_ms += 200;
            LNP_MIN(0x94u, 36, 100);
            CHECK(!lnp_mute, "NOTE 36 again: the sound back");
            {                                            /* (2.0) DRUMS, the 10th: the drums' mute, not the master */
                int dm = lnp_drums_muted();
                fm1_ms += 200;
                LNP_MIN(0xB4u, lnp_ped[LNP_PA_MUTE], 127);
                CHECK(lnp_drums_muted() == !dm && !lnp_mute, "pedal DRUMS: the drums' mute (%d), the master on",
                      lnp_drums_muted());
                LNP_MIN(0xB4u, lnp_ped[LNP_PA_MUTE], 0);
                fm1_ms += 200;
                LNP_MIN(0xB4u, lnp_ped[LNP_PA_MUTE], 127);
                LNP_MIN(0xB4u, lnp_ped[LNP_PA_MUTE], 0);
                CHECK(lnp_drums_muted() == dm, "pedal DRUMS again: back");
            }
            lnp_ped[LNP_PA_MALL] = LNP_PED_OFF, lnp_ped_sync();   /* (CODE below: on DRUMS, NOTE 36 free again) */
            lnp_knob(GR_LPED, 0, -(int32_t)(LNP_PA_MALL - LNP_PA_MUTE));
            song.playing = 1;                            /* TAP: the transport onto the beat (4/4: a tap a beat) */
            sig0 = lnp_sig_now, lnp_sig_now = 0;
            fm1_ms += 3000;                              /* (a new burst: a tap alone moves the pulse only) */
            frames(1);
            clk_beat = 9, clk_pos = BEAT_U * 3u / 4u;
            LNP_MIN(0xB4u, 24, 127);
            mix_block(ob, CTL);                          /* (the audio side takes TAP's ask) */
            CHECK(clk_beat == 10u && clk_pos < BEAT_U / 4u, "TAP late in a beat: on to the next (%u, %u)", (unsigned)clk_beat,
                  (unsigned)(clk_pos * 100u / BEAT_U));
            LNP_MIN(0xB4u, 24, 0);                       /* (let go) */
            fm1_ms += 200;                               /* (past the pedal's debounce) */
            clk_pos = BEAT_U / 5u;
            LNP_MIN(0xB4u, 24, 127);
            mix_block(ob, CTL);
            CHECK(clk_beat == 10u && clk_pos < BEAT_U / 5u, "TAP early in a beat: back to it (%u, %u, %s)", (unsigned)clk_beat, (unsigned)(clk_pos * 100u / BEAT_U), ui.msg);
            lnp_sig_now = sig0;
            song.playing = 0;
            frames(2);
            knob_accel_off = 1;                          /* (0.5: CODE, one knob: OFF, C0..127, N1..127) */
            lnp_knob(GR_LPED, 1, -300);                  /* MUTE: NOTE 36 -> OFF */
            CHECK(lnp_ped[LNP_PA_MUTE] == LNP_PED_OFF, "CODE OFF");
            lnp_knob(GR_LPED, 1, 1);                     /* -> its factory CC */
            CHECK(lnp_ped[LNP_PA_MUTE] == 29u, "CODE from OFF: CC 29, its factory one");
            lnp_ped[LNP_PA_PUNCH] = 30u, lnp_ped[LNP_PA_END] = 31u, lnp_ped_sync();
            lnp_knob(GR_LPED, 1, 1);
            CHECK(lnp_ped[LNP_PA_MUTE] == 32u, "CODE: 30, 31 PUNCH's and END's: skipped, CC 32 (%u)", lnp_ped[LNP_PA_MUTE]);
            lnp_knob(GR_LPED, 1, -1);
            CHECK(lnp_ped[LNP_PA_MUTE] == 29u, "CODE back: past them, CC 29");
            lnp_knob(GR_LPED, 1, 1);
            lnp_knob(GR_LPED, 1, 127 - 32 + 36 - 2);     /* (DROP's 85, STOP's 86 skipped: two steps fewer) */
            CHECK(lnp_ped[LNP_PA_MUTE] == 0x80u + 36u, "CODE: past C127, N36 (%02X)", (unsigned)lnp_ped[LNP_PA_MUTE]);
            lnp_knob(GR_LPED, 1, -(127 - 32 + 36 - 2));
            CHECK(lnp_ped[LNP_PA_MUTE] == 32u, "CODE: back to CC 32 (%u)", lnp_ped[LNP_PA_MUTE]);
            knob_accel_off = 0;
            lnp_set_save();                              /* kept with the setlist, through a power cycle */
            memset(lnp_ped, 0, sizeof lnp_ped);
            lnp_boot();
            CHECK(lnp_ped[LNP_PA_MUTE] == 32u && lnp_ped[LNP_PA_LATCH] == LNP_PED_OFF && lnp_ped[LNP_PA_TAP] == 24u,
                  "the map after a power cycle");
            lnp_knob(GR_LMCH, 2, -17);
        }
#undef LNP_MIN
    }
    {                                                    /* USR4 out of the lists: its flash holds the songs */
        int32_t k1, seen4 = 0;
        for (k1 = 0; k1 < (int32_t)DRUM_KITS; k1++) {
            int16_t a = lnp_kit_step(k1, 1), b = lnp_kit_step(k1, -1);
            if (LNP_KIT_OFF((uint32_t)a) || LNP_KIT_OFF((uint32_t)b))
                seen4 = 1;
        }
        CHECK(!seen4, "the kit knobs never reach USR4 nor USR3+4");
        CHECK(lnp_kit_step(DRUM_USR + 2, 1) == (int16_t)(DRUM_USR + 2), "(2.5) no SYN edited: USR3 the last");
        (void)dsu_kit(0), dsu.k[0].crush ^= 1u;
        CHECK(lnp_kit_step(DRUM_USR + 2, 1) == (int16_t)DRUM_SYN && lnp_kit_step(DRUM_SYN, -1) == (int16_t)(DRUM_USR + 2),
              "SYN1 edited: USR3 <-> SYN1, one detent");
        dsu.k[0].crush ^= 1u;
        CHECK(strcmp(SMP_ALL_NAMES[ENG_SAMPLE.edit[0].max], "USR3") == 0, "SAMPLE > SET ends at USR3 (%s)",
              SMP_ALL_NAMES[ENG_SAMPLE.edit[0].max]);
    }
    {                                                    /* Jim 2026-12-05: in Show the whole pedal map acts, whatever the
                                                          * screen has locked (the setlist shown, the STAGE layer open) */
        uint32_t a, w, sc0, c0;
        int32_t tries;
        song.playing = 0;
        frames(3);
        go_home();
        lnp_stage = 0;
        for (tries = 0; lnp_cur != LNP_NONE && lnp_scn_count() < 2u && tries < 3; tries++) {
            lnp_scn_sel = (uint8_t)lnp_scn_count();      /* (a second part to step to) */
            lnp_level_down(GR_LSCN);
            frames(2);
        }
        for (a = 0; a < LNP_PA; a++)
            lnp_ped[a] = (uint8_t)(20u + a);             /* CC 20 .. 31, DROP its default 85 (0.5) */
        lnp_ped[LNP_PA_DROP] = 85u;
        lnp_ped_sync();
        lnp_pedset = 17u, lnp_rmt_sync();               /* (the PEDAL channel 16, 0.5) */
        lnp_mpc_off = 0;
        lnp_show_enter();
        frames(3);
        CHECK(lnp_show && lnp_cur != LNP_NONE && lnp_set.n >= 2u && lnp_scn_count() >= 2u, "pedals in Show: a set, parts");
        w = fl_erases + fl_progs;
        for (tries = 0; tries < 2; tries++) {            /* plain, then with the screen locked */
            lnp_show_list = (uint8_t)tries;
            c0 = lnp_cur;
            PED(20 + LNP_PA_SONGU, 127);
            CHECK(lnp_cur != c0, "pedals in Show (%d): SONG+", tries);
            PED(20 + LNP_PA_SONGD, 127);
            CHECK(lnp_cur == c0, "pedals in Show (%d): SONG-", tries);
            sc0 = lnp_scene;
            PED(20 + LNP_PA_SCNU, 127);
            CHECK(lnp_scene != sc0, "pedals in Show (%d): PART+", tries);
            PED(20 + LNP_PA_SCND, 127);
            CHECK(lnp_scene == sc0, "pedals in Show (%d): PART-", tries);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCN, 1u);   /* (PART#: a CC by its value, no release) */
            frames(2);
            CHECK(lnp_scene == 1u, "pedals in Show (%d): PART# 2", tries);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCN, 0u);
            frames(2);
            CHECK(lnp_scene == 0u, "pedals in Show (%d): PART# 1", tries);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCN, 1u), frames(2);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCN, 127u), frames(2);   /* (2.0.1, MAN-3: a momentary pedal) */
            CHECK(lnp_scene == 1u, "pedals in Show (%d): PART# 127 (a pedal's press) not a place", tries);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCN, 0u), frames(2);
            CHECK(lnp_scene == 1u, "pedals in Show (%d): PART# 0 after 127 (its release) not place 1", tries);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCN, 0u), frames(2);
            CHECK(lnp_scene == 0u, "pedals in Show (%d): PART# 0 again: place 1", tries);
            song.sel = 0;
            sc0 = lnp_place;                             /* (2.0: the song's sounds, lnp_sound_step) */
            PED(20 + LNP_PA_SNDU, 127);
            CHECK(lnp_place != sc0 || lnp_nsounds() < 2u, "pedals in Show (%d): SND+ (%u, %u)", tries, sc0, lnp_place);
            PED(20 + LNP_PA_SNDD, 127);
            CHECK(lnp_place == sc0, "pedals in Show (%d): SND-", tries);
            PED(20 + LNP_PA_TAP, 127);
            PED(20 + LNP_PA_TAP, 127);                   /* (no crash, no lock; the tempo has its own test) */
            PED(20 + LNP_PA_LATCH, 127);
            CHECK(lnp_latch != 0u, "pedals in Show (%d): LATCH on", tries);
            PED(20 + LNP_PA_LATCH, 127);
            CHECK(!lnp_latch, "pedals in Show (%d): LATCH off", tries);
            {                                            /* (2.0: the pedal's MUTE, the drums') */
                int m0 = lnp_drums_muted();
                PED(20 + LNP_PA_MUTE, 127);
                CHECK(lnp_drums_muted() != m0, "pedals in Show (%d): DRUMS (MUTE)", tries);
                PED(20 + LNP_PA_MUTE, 127);
                CHECK(lnp_drums_muted() == m0, "pedals in Show (%d): DRUMS again", tries);
            }
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_PUNCH, 127u);
            frames(2);
            CHECK(lnp_pon, "pedals in Show (%d): PUNCH held", tries);
            CHECK(!lnp_pon_on() && lnp_pon, "pedals in Show (%d): PUT ON's check leaves PUNCH held", tries);   /* (1.4.2,
                                                          * Port Developer: PUT ON's state was lnp_pon too; a knob or
                                                          * HOME on STAGE cleared PUNCH's, its release then lost) */
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_PUNCH, 0u);
            frames(2);
            CHECK(!lnp_pon, "pedals in Show (%d): PUNCH let go", tries);
            lnp_on_show_msg(0xB0u, 15u, 85u, 127u);
            frames(2);
            CHECK(lnp_drop, "pedals in Show (%d): DROP held", tries);
            lnp_on_show_msg(0xB0u, 15u, 85u, 0u);
            frames(2);
            CHECK(!lnp_drop, "pedals in Show (%d): DROP let go (stopped)", tries);
            song.playing = 1;
            PED(20 + LNP_PA_END, 127);
            CHECK(lnp_end_s != LNP_S_NONE, "pedals in Show (%d): END armed", tries);
            PED(20 + LNP_PA_END, 127);
            song.playing = 0;
            lnp_end_s = LNP_S_NONE;
            frames(2);
            lnp_on_show_msg(0xC0u, 15u, 1u, 0u);         /* PC 2: the set's second song */
            frames(2);
            CHECK(lnp_cur == lnp_set.slot[1], "pedals in Show (%d): PC 2", tries);
            lnp_on_show_msg(0xC0u, 15u, 0u, 0u);
            frames(2);
        }
        {                                                /* (Jim 2026-12-05) a pedal that sends 127 only, a bounce */
            c0 = lnp_cur;
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);   /* (sent twice: one press) */
            frames(2);
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGD, 127u);
            frames(2);
            CHECK(lnp_cur == c0, "pedals, 127 only: SONG+ twice in 1 ms steps once, SONG- back (%u, %u)", lnp_cur, c0);
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
            frames(2);
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGD, 127u);
            frames(2);
            CHECK(lnp_cur == c0, "pedals, 127 only: every press acts");
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 0u);    /* (2.0, QA MIDI M1: a value between 0 and 127 */
            frames(2);                                   /* presses as it crosses 64, from a release) */
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 64u);   /* (a toggle's 127, then its 0: one step) */
            frames(2);
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 0u);
            frames(2);
            CHECK(lnp_cur != c0, "pedals: a release does nothing");
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGD, 1u);
            frames(2);
            CHECK(lnp_cur != c0, "pedals: value 1 under 64, no press (2.0, coordinator, QA MIDI M1; was a press)");
            fm1_ms += 2200;                              /* (rested: not a knob) */
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGD, 127u);
            frames(2);
            CHECK(lnp_cur == c0, "pedals: then 127, a press");
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_PUNCH, 127u);
            frames(2);
            CHECK(lnp_pon, "pedals, 127 only: PUNCH on");
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_PUNCH, 127u);
            frames(2);
            CHECK(!lnp_pon, "pedals, 127 only: PUNCH's next press off");
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 85u, 127u);
            frames(2);
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 85u, 127u);
            frames(2);
            CHECK(!lnp_drop, "pedals, 127 only: DROP on, off");
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 85u, 0u);   /* (a release with nothing held: nothing) */
            frames(2);
            CHECK(!lnp_drop, "pedals: DROP's release alone, nothing");
        }
        {                                                /* (Jim 2026-12-05) a controller that sends all its CCs again */
            uint32_t k, sn0;                             /* on a preset change: nothing steps */
            for (k = 0; k < 2u; k++) {                   /* stopped, then playing (END, TAP) */
                song.playing = k;
                c0 = lnp_cur, sc0 = lnp_scene, sn0 = lnp_tsnd[0];
                fm1_ms += 200;
                for (a = 0; a < 64u; a++)                /* CC 0 .. 63 at 127, within the same ms (USB) */
                    lnp_on_show_msg(0xB0u, 15u, a, 127u);
                frames(3);
                CHECK(lnp_cur == c0 && lnp_scene == sc0 && lnp_tsnd[0] == sn0 && !lnp_latch && !lnp_mute && !lnp_pon &&
                          !lnp_drop && lnp_end_s == LNP_S_NONE && !lnp_tpq,
                      "burst (%u): CC 0..63 at once, nothing acts", (unsigned)k);
                CHECK(strcmp(ui.msg, "MIDI BURST IGNORED") == 0, "burst (%u): said (%s)", (unsigned)k, ui.msg);
                fm1_ms += 200;
                for (a = 0; a < 40u; a++) {              /* one a ms (DIN at 31250 baud), the UI looking between */
                    lnp_on_show_msg(0xB0u, 15u, a, a & 1u ? 0u : 100u);
                    fm1_ms++;
                    if (!(a % 5u))
                        lnp_poll();
                }
                frames(3);
                CHECK(lnp_cur == c0 && lnp_scene == sc0 && lnp_tsnd[0] == sn0 && !lnp_latch && !lnp_mute && !lnp_pon &&
                          !lnp_drop && lnp_end_s == LNP_S_NONE,
                      "burst (%u): CC 0..39 over 40 ms, nothing acts", (unsigned)k);
                fm1_ms += 200;                           /* the mapped ones only: SONG+, PART+, MUTE, END */
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SCNU, 127u);
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_MUTE, 127u);
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_END, 127u);
                frames(3);
                CHECK(lnp_cur == c0 && lnp_scene == sc0 && !lnp_mute && lnp_end_s == LNP_S_NONE,
                      "burst (%u): four pedals' CCs at once, nothing acts", (unsigned)k);
            }
            song.playing = 0;
            frames(2);
            {                                            /* (0.5) the Show channel shared with the keys or the remote */
                uint8_t ct = lnp_rctl;                   /* (CTRL on the PEDAL's channel, 16): CCs the map does not */
                int16_t oth = song.g[G_CHOTH];           /* use never drop a press, nor a keyboard's volume / sustain */
                lnp_rctl = 17u, lnp_rmt_sync();
                fm1_ms += 200;
                lnp_on_show_msg(0xB0u, 15u, 12u, 90u);
                lnp_on_show_msg(0xB0u, 15u, 13u, 90u);
                lnp_on_show_msg(0xB0u, 15u, 64u, 127u);
                fm1_ms += 5;
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
                frames(3);
                CHECK(lnp_cur != c0 && lnp_rshare, "burst: shared channel, CC 12, 13, 64, then SONG+: SONG+ acts");
                PED(20 + LNP_PA_SONGD, 127);
                CHECK(lnp_cur == c0, "burst: and SONG- back");
                lnp_rctl = 0, song.g[G_CHOTH] = 1;       /* the Show channel its own: the rule as before */
                frames(2);
                CHECK(!lnp_rshare, "burst: the Show channel not shared");
                fm1_ms += 200;                           /* two CCs the map does not use, 5 ms before a press: the */
                lnp_on_show_msg(0xB0u, 15u, 12u, 90u);   /* press dropped */
                lnp_on_show_msg(0xB0u, 15u, 13u, 90u);
                fm1_ms += 5;
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
                frames(3);
                CHECK(lnp_cur == c0, "burst: CC 12 and 13, then SONG+ 5 ms later: dropped");
                fm1_ms += 200;
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
                fm1_ms += 10;                            /* (and 10 ms after it) */
                lnp_on_show_msg(0xB0u, 15u, 12u, 91u);
                lnp_on_show_msg(0xB0u, 15u, 13u, 91u);
                frames(3);
                CHECK(lnp_cur == c0, "burst: SONG+, then CC 12 and 13 10 ms later: dropped");
                fm1_ms += 200;                           /* the music's CCs and notes: never */
                lnp_on_show_msg(0xB0u, 15u, 7u, 90u);
                lnp_on_show_msg(0xB0u, 15u, 64u, 127u);
                lnp_on_show_msg(0x90u, 15u, 60u, 100u);
                lnp_on_show_msg(0x90u, 15u, 64u, 100u);
                fm1_ms += 5;
                lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
                frames(3);
                CHECK(lnp_cur != c0, "burst: CC 7, sustain and a chord, then SONG+: SONG+ acts");
                PED(20 + LNP_PA_SONGD, 127);
                lnp_rctl = ct, song.g[G_CHOTH] = oth;
                frames(2);
            }
            {                                            /* (Auditor B3) an expression pedal on the Show channel: CC 7 */
                uint32_t e;                              /* every 5 ms around a press; the press acts, once */
                fm1_ms += 200;
                for (e = 0; e < 40u; e++) {
                    lnp_on_show_msg(0xB0u, 15u, 7u, 40u + e);
                    if (e == 20u)
                        lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
                    fm1_ms += 5;
                    if (!(e % 3u))
                        lnp_poll();
                }
                frames(3);
                CHECK(lnp_cur != c0, "burst: an expression pedal's CC 7 moving, SONG+ acts");
                PED(20 + LNP_PA_SONGD, 127);
                CHECK(lnp_cur == c0, "burst: and SONG- back");
            }
            fm1_ms += 200;
            lnp_on_show_msg(0xB0u, 15u, 12u, 92u);
            fm1_ms += 30;                                /* 30 ms apart: a press */
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_SONGU, 127u);
            frames(3);
            CHECK(lnp_cur != c0, "burst: CC 12 30 ms before SONG+: SONG+ acts");
            PED(20 + LNP_PA_SONGD, 127);
            CHECK(lnp_cur == c0, "burst: then a single press acts (SONG-)");
            fm1_ms += 200;                               /* PUNCH held, then a burst of 0s: let go (its release kept) */
            lnp_on_show_msg(0xB0u, 15u, 20u + LNP_PA_PUNCH, 127u);
            frames(3);
            CHECK(lnp_pon, "burst: PUNCH held");
            fm1_ms += 500;
            for (a = 0; a < 64u; a++)
                lnp_on_show_msg(0xB0u, 15u, a, 0u);
            frames(3);
            CHECK(!lnp_pon && !lnp_mute && lnp_cur == c0, "burst of 0s: PUNCH let go, nothing else");
            fm1_ms += 200;                               /* PC 2 with the CCs: the song (PC is not filtered) */
            lnp_on_show_msg(0xC0u, 15u, 1u, 0u);
            for (a = 0; a < 64u; a++)
                lnp_on_show_msg(0xB0u, 15u, a, 127u);
            frames(3);
            CHECK(lnp_cur == lnp_set.slot[1] && !lnp_mute && !lnp_latch, "burst with PC 2: the song, nothing else");
            lnp_on_show_msg(0xC0u, 15u, 0u, 0u);
            frames(3);
        }
        CHECK(fl_erases + fl_progs == w, "pedals in Show: nothing written");
        lnp_show_list = 0;
        lnp_show_exit();
        frames(3);
    }
    {                                                    /* QA C11-2: a part giving a track an empty sound (a song
                                                         * of the web editor's) is not an edit: still saved */
        uint32_t k = LNP_SONGS - 1u;
        lnp_show = 0;
        song.playing = 0;
        CHECK(lnp_put(k, 1) == 0, "C11-2: a song saved");
        lnp_load_now(k);
        lnp_scn[0].snd[0] = 0, lnp_scn[0].snd[1] = LNP_NONE, lnp_scn[0].snd[2] = LNP_NONE;
        lnp_scn[1] = lnp_scn[0];
        lnp_scn[1].used = LNP_SCN_USED, lnp_scn[1].snd[1] = 1;
        lnp_set_touch();
        lnp_set_save();
        CHECK(lnp_put_snd(1, LNP_NONE) == 0 && lnp_song(k)->snd[1].kind == LNP_SND_EMPTY, "C11-2: sound 2 empty");
        lnp_load_now(k);
        CHECK(!lnp_unsaved() && lnp_tsnd[1] == LNP_NONE, "C11-2: loaded, saved");
        lnp_show_enter();
        lnp_scene_step(1);
        lnp_show_exit();
        CHECK(lnp_scene == 1 && lnp_tsnd[1] == 1 && !lnp_unsaved(), "C11-2: part 2 in SHOW, back: still saved");
        lnp_scene_step(-1);
        lnp_scene_step(1);
        CHECK(lnp_scene == 1 && !lnp_unsaved(), "C11-2: part 1 and 2 again in rehearsal: still saved");
        trk[1].p[P_LEVEL] = (int16_t)(trk[1].p[P_LEVEL] > 50 ? 20 : 90);
        CHECK(lnp_unsaved(), "C11-2: the adopted sound edited: unsaved");
    }
    {                                                    /* QA C15-1: STORE from a track into a sound another track
                                                         * plays: both play what was stored, and after a restart too */
        uint32_t k = LNP_SONGS - 2u;
        int16_t v;
        lnp_show = 0;
        song.playing = 0;
        set_sound(0, 2, 3);
        set_sound(2, 5, 1);
        CHECK(lnp_put(k, 1) == 0, "C15-1: a song saved");
        lnp_load_now(k);
        lnp_scn[0].snd[0] = 0, lnp_scn[0].snd[1] = LNP_NONE, lnp_scn[0].snd[2] = 2;
        lnp_set_touch();
        lnp_set_save();
        lnp_load_now(k);
        CHECK(lnp_tsnd[0] == 0 && lnp_tsnd[2] == 2, "C15-1: T1 plays sound 1, T3 sound 3");
        track_select(2);
        set_sound(2, 4, 2);                              /* (T3: another sound, as LIBRARY's KNOB 1 gives it) */
        v = trk[2].p[P_E0 + 1u];
        lnp_snd_sel = 0;
        ui.arm = 0;
        lnp_knob_snd(5, 1), lnp_knob_snd(5, 1);          /* (STORE: SAVE twice) */
        CHECK(lnp_song(k)->snd[0].engine == 4u && lnp_tsnd[2] == 0 && trk[0].eng_req == 4u && trk[0].p[P_E0 + 1u] == v,
              "C15-1: stored into sound 1: T3 holds it, T1 plays it as stored (engine %u, E2 %d / %d)",
              (unsigned)trk[0].eng_req, trk[0].p[P_E0 + 1u], v);
        lnp_load_now(k);
        CHECK(lnp_tsnd[0] == 0 && trk[0].eng_req == 4u && trk[0].p[P_E0 + 1u] == v,
              "C15-1: loaded again (as after a restart): T1 the same");
    }
    {                                                    /* Jim J1, J3, J4 (QA's criteria, 2026-12-06) */
        char a[12], b[12];
        const char *u;
        uint32_t v, same = 0;
        for (v = 1; v < 128u; v++) {                     /* J1: LFO RATE, every step a value of its own */
            param_format(&TP[P_LRATE], (int32_t)v - 1, a, &u);
            param_format(&TP[P_LRATE], (int32_t)v, b, &u);
            same += strcmp(a, b) == 0;
        }
        param_format(&TP[P_LRATE], 0, a, &u);
        param_format(&TP[P_LRATE], 127, b, &u);
        CHECK(!same && strcmp(a, ".050") == 0 && strcmp(b, "40.0") == 0, "J1: LFO RATE, each step seen (%u alike; %s .. %s)",
              same, a, b);
        lnp_pct1(a, 1);
        lnp_pct1(b, 127);
        CHECK(strcmp(a, "0.8") == 0 && strcmp(b, "100.0") == 0, "J1: percent with a decimal, 0 before the point (%s %s)", a, b);
        lnp_stage = 0;
        song.sel = TRK_DRUM;
        studio_open(SC_DRUM);
        drum_page = 0;
        ui.msg[0] = 0;
        press(B_ENV);                                    /* (2.0, QA QF-50: was "DRUMS: NO ENV", Jim J3; now the */
        CHECK(!on_drum_page() && song.sel < NPART && cur_page()->fam == FAM_ENV,   /* chosen sound's, the contract's 3) */
              "QF-50: GRID, ENV: the chosen sound's ENV (%u, fam %u)", (unsigned)song.sel, (unsigned)cur_page()->fam);
        song.sel = TRK_DRUM;
        studio_open(SC_DRUM);
        drum_page = 1;
        press(B_LFO);
        CHECK(!on_drum_page() && song.sel < NPART && cur_page()->fam == FAM_LFO,
              "QF-50: KIT, LFO: the chosen sound's LFO (%u, fam %u)", (unsigned)song.sel, (unsigned)cur_page()->fam);
        song.sel = 0;
        go_home();
        arp_plen[0] = 0;
        ui.msg[0] = 0;
        lnp_knob_pat(4, 1);
        CHECK(strcmp(ui.msg, "PAT EMPTY") == 0, "J4: PAT, UNDO with nothing: said (2.3.1: PAT EMPTY) (%s)", ui.msg);
        {   /* (Jim 2026-12-06) no song: the wheel says how to make one. (2.1: the wheel walks BANK LIST on STAGE, no
             * levels: none in the list, it says so; SAVE opens BANK LIST's picker on NEW SONG, as 2.0's wheel did) */
            uint32_t c0 = lnp_cur, n0 = lnp_set.n;
            lnp_cur = LNP_NONE;
            go_home();
            lnp_stage = 1;
            lnp_set.n = 0;
            ui.msg[0] = 0;
            fm1_ms += 500;
            wheel(1);
            CHECK(lnp_stage && lnp_cur == LNP_NONE && strcmp(ui.msg, "NO BANK: SAVE=NEW BANK") == 0,
                  "no song: the wheel on STAGE says how to make one, STAGE stays (%s)", ui.msg);
            lnp_set.n = (uint8_t)n0;
            press(B_SAVE);
            CHECK(cur_page()->graph == GR_LSET, "no song: SAVE: SETLIST (%u)", (unsigned)cur_page()->graph);
            CHECK(lnp_pos == lnp_set.n && lnp_spk && lnp_addk == 0xFFu, "no song: SETLIST's picker on NEW SONG, so SAVE makes it (row %u of %u)", lnp_pos, lnp_set.n);
            lnp_cur = (uint8_t)c0;
        }
    }
    {   /* (Jim 2026-12-12) a page without a graph: the 2 x 2 until a knob turns, then that knob alone, large */
        static uint16_t g4[240 * 124];
        uint8_t e0 = trk[0].eng_req;
        lnp_stage = 0;
        song.sel = 0;
        host_preset(&trk[0], 0, 0);                      /* (ANALOG, engine 0) */
        open_family(FAM_EDIT);
        frames(2);
        while (lnp_panel_row(cur_page()) >= 0 || page_id(cur_page(), 3) == 0xFFu) {   /* (2.7: EDIT's first pages are the
                                                         * panel's rows; the first page after with four knobs: VOICE) */
            open_family(FAM_EDIT);
            frames(2);
        }
        CHECK(big_page(cur_page()) && lnp_fk == 0xFFu && !lnp_focus_draw(), "knob view: an EDIT page, the 2 x 2 first");
        memcpy(g4, screen + 240 * Y_GRAPH, sizeof g4);
        encs[panel.enc[EN_K3]] += 1;
        frames(2);
        CHECK(lnp_fk == 2u && memcmp(g4, screen + 240 * Y_GRAPH, sizeof g4), "knob view: KNOB 3 turned, it alone (%u)", lnp_fk);
        ui.hot_t = 0;
        frames(2);
        CHECK(lnp_fk == 2u, "knob view: it stays after the white is gone");
        encs[panel.enc[EN_K1]] += 1;
        frames(2);
        CHECK(lnp_fk == 0u, "knob view: KNOB 1, it alone (%s)", ui.big_v[0]);   /* (2.7: the wave's shape was EDIT 1's
                                                         * WAVE, now a knob of the panel) */
        encs[panel.enc[EN_PRESET]] += 1;
        frames(2);
        CHECK(lnp_fk == 0xFFu, "knob view: another page, the 2 x 2 again");
        encs[panel.enc[EN_PRESET]] -= 1;
        frames(2);
        trk[0].eng_req = e0;
        go_home();
    }
    {   /* (1.2.2, Jim 2026-12-12) EDIT > FX, HOME: back on EDIT; each FX page says whose its values are */
        uint32_t pe, i, n = 0, px;
        static const char *const W[][2] = {{"FX", "PRESET"}, {"FILTER", "BANK"}, {"SLICER", "PRESET"}, {"INSERT", "PRESET"},
                                           {"INSERT 2", "PRESET"}, {"DLY", "GLOBAL"}, {"REV/CHO", "GLOBAL"}};
        lnp_stage = 0, lnp_from_stg = 0, lnp_uedit = 0;
        song.sel = 0;
        open_family(FAM_EDIT);
        frames(2);
        pe = ui.page;
        open_family(FAM_FX);
        frames(2);
        open_family(FAM_FX);                             /* (FX again: the next FX page) */
        frames(2);
        CHECK(cur_page()->fam == FAM_FX && lnp_fx_back == pe + 1u, "1.2.2: EDIT > FX > FX: EDIT kept to go back to (%u)", lnp_fx_back);
        lnp_home_tap();
        frames(2);
        CHECK(ui.page == pe && !lnp_stage && !ui.home, "1.2.2: EDIT > FX, HOME: back on EDIT (page %u, %s)", ui.page, cur_page()->title);
        lnp_home_tap();
        frames(2);
        CHECK(!lnp_stage && (ui.home || cur_page()->scope == SC_TRK),
              "1.2.2: and HOME again: where EDIT was opened, MIX (2.1; was up a level, SOUNDS) (%s)", cur_page()->title);
        open_family(FAM_FX);
        frames(2);
        lnp_home_tap();
        frames(2);
        CHECK(!lnp_stage && (ui.home || cur_page()->scope == SC_TRK),
              "1.2.2: FX from MIX, HOME: MIX again (2.1; was FX from SOUNDS, up a level) (%s)", cur_page()->title);
        lnp_from_stg = 0;
        lnp_stage = 1;
        open_family(FAM_EDIT);
        frames(2);
        open_family(FAM_FX);
        frames(2);
        lnp_home_tap();
        frames(2);
        lnp_home_tap();
        frames(2);
        CHECK(lnp_stage, "1.2.2: STAGE > EDIT > FX, HOME, HOME: back on STAGE");
        lnp_stage = 0;
        for (i = 0; i < NPAGES; i++) {
            uint32_t k, x, y;
            if (PAGES[i].fam != FAM_FX || !page_shown(&PAGES[i]))
                continue;
            ui.page = (uint8_t)i, ui.home = 0;
            page_entered();
            ui.force = 1;
            frames(2);
            for (k = 0; k < NELEM(W) && !str_eq(W[k][0], PAGES[i].title); k++)
                ;
            for (px = 0, y = Y_GRAPH + H_GRAPH - 14; y < Y_GRAPH + H_GRAPH; y++)
                for (x = PAGES[i].graph == GR_FX ? 156u : 196u; x < (PAGES[i].graph == GR_FX ? 200u : 240u); x++)
                    px += screen[y * 240 + x] != 0;
            CHECK(k < NELEM(W) && str_eq(lnp_fx_whose(), W[k][1]) && px, "1.2.2: FX page %s says %s (%s, %u px)", PAGES[i].title,
                  k < NELEM(W) ? W[k][1] : "?", lnp_fx_whose(), px);
            n++;
        }
        CHECK(n == NELEM(W), "1.2.2: the FX pages, all tagged (%u)", n);
        go_home();
    }
    {   /* (1.2.3, Jim 2026-12-12) the setlist's level: its pages told apart in the footer. (2.1: three pages, their own
         * names whatever NAMES says: PRESETS 1/3, BANKS 2/3, BANK LIST 3/3; 2.2, Jim: BANKS, ALL PRESETS, BANK ORDER,
         * the parts shown here: BANK PRESETS is SOUNDS below them, not a list) */
        char ti[20];
        uint32_t k = 0, n = 0, g;
        static const uint8_t G[3] = {GR_LLIB, GR_BROWSE, GR_LSET};
        static const char *const T[3] = {"BANKS", "ALL PRESETS", "BANK ORDER"};
        lnp_stage = 0;
        for (g = 0; g < 3u; g++) {
            open_page(G[g]);
            str_cpy(ti, cur_page()->title, 10);
            lnp_foot_title(cur_page(), ti, &k, &n);
            k = page_pos(&n);
            CHECK(str_eq(ti, T[g]) && k == g + 1u && n == 3u, "1.2.3: the lists' page %u says %s %u/%u (%s)", g + 1u, T[g], k, n, ti);
        }
        go_home();
    }
    {   /* (1.2.3, Jim 2026-12-12) TO turned fast: a song at a time (its sound 1), then USER */
        uint32_t g, g2, n = 0, u;
        open_page(GR_BROWSE);
        lnp_usub = 1, lnp_usub_pg = (uint8_t)ui.page;     /* (1.4.1: SEND TO, KNOB 1) */
        for (g = 0; g < LNP_SONGS && !lnp_used(g); g++)
            ;
        for (g2 = g + 1u; g2 < LNP_SONGS && !lnp_used(g2); g2++)
            ;
        CHECK(g2 < LNP_SONGS, "1.2.3 TO: two songs to walk (%u %u)", g, g2);
        lnp_ldest = (uint16_t)(g * LNP_SNDS + 5u);
        fm1_ms += 1000;
        lnp_on_knob(0, 1), fm1_ms += 10, lnp_on_knob(0, 1), fm1_ms += 10, lnp_on_knob(0, 1);
        CHECK(lnp_ldst() == g2 * LNP_SNDS, "1.2.3 TO fast: the next song's sound 1 (%u, %u)", lnp_ldst(), g2 * LNP_SNDS);
        fm1_ms += 1000;
        lnp_on_knob(0, 1);
        CHECK(lnp_ldst() == g2 * LNP_SNDS + 1u, "1.2.3 TO slow: one at a time (%u)", lnp_ldst());
        for (fm1_ms += 1000, u = 0; u < 40u && lnp_ldst() < LNP_LDST_USER; u++, n++)
            fm1_ms += 10, lnp_on_knob(0, 1);
        CHECK(lnp_ldst() >= LNP_LDST_USER && n < 2u + LNP_SONGS, "1.2.3 TO fast: then USER (%u turns)", n);
        fm1_ms += 1000;
        lnp_ldest = (uint16_t)(g2 * LNP_SNDS + 7u);
        lnp_on_knob(0, -1), fm1_ms += 10, lnp_on_knob(0, -1), fm1_ms += 10, lnp_on_knob(0, -1);
        CHECK(lnp_ldst() == g2 * LNP_SNDS, "1.2.3 TO fast back: the song's sound 1 first (%u)", lnp_ldst());
        fm1_ms += 10, lnp_on_knob(0, -1);
        CHECK(lnp_ldst() < g2 * LNP_SNDS && lnp_ldst() % LNP_SNDS == 0u, "1.2.3 TO fast back: the song before (%u)", lnp_ldst());
        open_page(GR_LSND);
        open_page(GR_BROWSE);
        CHECK(lnp_ldst() / LNP_SNDS == lnp_cur, "1.2.3 BROWSE entered again: TO on the song's sound (%u)", lnp_ldst());
        go_home();
    }
    {   /* (1.2.3, Jim on the Elite) the background clock on: no autosave (its write stopped the lights a moment) */
        uint32_t h0, bg0 = lnp_bg, pl0 = song.playing;
        int16_t b0 = song.g[G_BPM];
        song.playing = 0, lnp_bg = 1;
        song.g[G_BPM] = (int16_t)(b0 == 120 ? 121 : 120);
        fm1_ms += 60000u;
        ui_input_ms = fm1_ms - 10000u, autosave_ms = fm1_ms - 60000u, autosave_checked = 0;
        h0 = autosave_hash;
        autosave_tick();
        CHECK(autosave_hash == h0, "1.2.3: the background clock on, no autosave 10 s untouched");
        ui_input_ms = fm1_ms - LNP_BG_IDLE, autosave_checked = 0;
        autosave_tick();
        CHECK(autosave_hash != h0, "1.2.3: the background clock on, 30 s untouched: the autosave (it never ends alone)");
        h0 = autosave_hash;
        song.g[G_BPM]++;
        ui_input_ms = fm1_ms - 10000u, autosave_ms = fm1_ms - 60000u, autosave_checked = 0;
        lnp_bg = 0, autosave_checked = 0;
        autosave_tick();
        CHECK(autosave_hash != h0, "1.2.3: the clock off, the autosave as before");
        song.g[G_BPM] = b0, lnp_bg = (uint8_t)bg0, song.playing = pl0;
    }
    {   /* (1.2.3, Jim on the Elite; his card) PLAY's light from the clock, each audio block: each beat a quarter of it,
         * the 1 full, the others a glow, where it is heard; after a TAP's move, dark till a beat starts */
        uint32_t bg0 = lnp_bg, pl0 = song.playing, cb0 = clk_beat, cp0 = clk_pos, bar = 8u * (BEAT_U / 2u),
                 lat = HALF_FRAMES * 3u / 2u * (uint32_t)song.g[G_BPM] % bar, k, st[16];
        lnp_bar_e = 8, lnp_tapu = 4, lnp_bg = 1, song.playing = 0, lnp_pled_hold = 0;
        ui_leds();                                       /* (where the light is) */
        for (k = 0; k < 16u; k++) {                      /* (a bar in sixteenths, each a block, as heard) */
            clk_beat = 8, clk_pos = (k * (BEAT_U / 4u) + lat) % bar;
            lnp_pled_blk();
            st[k] = lnp_pled;
        }
        CHECK(st[0] == 3u && st[4] == 2u && st[8] == 2u && st[12] == 2u && st[1] == 1u && st[15] == 1u,
              "1.2.3 PLAY's light, stopped (the clock on): the 1 mid, the beats low, dark between (%u %u %u %u)", st[0], st[1], st[4], st[12]);
        song.playing = 1;
        for (k = 0; k < 16u; k++) {
            clk_beat = 8, clk_pos = (k * (BEAT_U / 4u) + lat) % bar;
            lnp_pled_blk();
            st[k] = lnp_pled;
        }
        CHECK(st[0] == 4u && st[4] == 3u && st[8] == 3u && st[12] == 3u && st[1] == 1u && st[5] == 1u && st[15] == 1u,
              "1.2.3 PLAY's light, playing: the 1 full, the beats mid, a quarter each (%u %u %u %u %u)", st[0], st[1], st[4], st[5], st[12]);
        {
            static uint8_t lit[2], dim[2], bk[2];       /* (the FM-1's bytes; the host has no LED map: these) */
            uint8_t *p0 = lnp_pled_p, *d0 = lnp_pled_dp, *k0 = lnp_pled_bp, b0 = lnp_pled_bit;
            lnp_pled_p = &lit[1], lnp_pled_dp = &dim[1], lnp_pled_bp = &bk[1], lnp_pled_bit = 4u;
            lit[1] = dim[1] = bk[1] = 0x01u;
            clk_beat = 8, clk_pos = lat % bar;
            lnp_pled_blk();
            CHECK(lit[1] == 0x05u && dim[1] == 0x01u && bk[1] == 0x01u, "1.2.3 PLAY's light: the 1 full on the LED at once (%02x %02x %02x)", lit[1], dim[1], bk[1]);
            clk_pos = (4u * (BEAT_U / 4u) + lat) % bar;
            lnp_pled_blk();
            CHECK(lit[1] == 0x01u && dim[1] == 0x05u && bk[1] == 0x01u, "1.2.3 PLAY's light: a beat, mid (%02x %02x %02x)", lit[1], dim[1], bk[1]);
            song.playing = 0;
            lnp_pled_blk();
            CHECK(lit[1] == 0x01u && dim[1] == 0x01u && bk[1] == 0x05u, "1.2.3 PLAY's light, stopped: a beat, low (%02x %02x %02x)", lit[1], dim[1], bk[1]);
            clk_pos = (5u * (BEAT_U / 4u) + lat) % bar;
            lnp_pled_blk();
            CHECK(lit[1] == 0x01u && dim[1] == 0x01u && bk[1] == 0x01u, "1.2.3 PLAY's light: dark between (%02x %02x %02x)", lit[1], dim[1], bk[1]);
            song.playing = 1;
            lnp_pled_bp = k0;
            lnp_pled_p = p0, lnp_pled_dp = d0, lnp_pled_bit = b0;
        }
        lnp_pled_hold = 2;                               /* (a TAP moved the clock into a beat's quarter) */
        clk_pos = (4u * (BEAT_U / 4u) + BEAT_U / 16u + lat) % bar;
        lnp_pled_blk();
        k = lnp_pled;
        clk_pos = (6u * (BEAT_U / 4u) + lat) % bar;
        lnp_pled_blk();
        clk_pos = (8u * (BEAT_U / 4u) + lat) % bar;
        lnp_pled_blk();
        CHECK(k == 1u && lnp_pled == 3u && !lnp_pled_hold, "1.2.3 PLAY's light: after a TAP's move, dark till the next beat (%u %u)", k, lnp_pled);
        lnp_bg = 0, song.playing = 0;
        lnp_pled_blk();
        CHECK(lnp_pled == 0u, "1.2.3 PLAY's light: no clock, the UI's own");
        lnp_bg = (uint8_t)bg0, song.playing = pl0, clk_beat = cb0, clk_pos = cp0;
    }
    {   /* (1.1.3, Jim on the Elite) the beat's dots: stopped, the background clock's beat, dimmer; no clock, none */
        uint32_t n, b, bg0 = lnp_bg, pl0 = song.playing;
        lnp_tapu = 4, lnp_bar_e = 8, lnp_bg = 1, song.playing = 0;
        b = lnp_beat_now(&n);
        CHECK(b < 4u && n == 4u && lnp_beat_col(b, b) != C_WHITE && lnp_beat_col(b, b) != C_AMB &&
              lnp_beat_col(b ^ 1u, b) == C_LINE, "beat dots: stopped, the background clock: shown, dimmer (beat %u)", (unsigned)b);
        song.playing = 1;
        b = lnp_beat_now(&n);
        CHECK(b < 4u && n == 4u && lnp_beat_col(b, b) == (b ? C_WHITE : C_AMB) && lnp_beat_col(b ^ 1u, b) == C_DIM,
              "beat dots: playing: as before (beat %u)", (unsigned)b);
        song.playing = 0, lnp_bg = 0;
        CHECK(lnp_beat_now(&n) == 0xFFu, "beat dots: stopped, no clock: none");
        {   /* (1.2.1, Jim: the dots after PLAY's light) only the beat moved: its strip alone, the screen as a full draw */
            static uint16_t a[240 * 240], c[240 * 240];
            uint32_t t0 = lnp_tips, st0 = lnp_stage, b0;
            lnp_tips = 0, lnp_stage = 1, lnp_bg = 1, lnp_tapu = 4, lnp_bar_e = 8;
            ui.msg_t = 0;                                /* (2.0, UX: a message goes over the beat's row: none here) */
            ui.force = 1;
            lnp_stage_draw();
            memcpy(c, screen, sizeof c);
            b0 = lnp_beat_now(&n);
            clk_beat++;
            ui.force = 0;
            lnp_stage_draw();
            memcpy(a, screen, sizeof a);
            CHECK(lnp_beat_now(&n) != b0 && memcmp(a, c, sizeof a) &&
                      !memcmp(a, c, 240u * LNP_SY_DOTS * 2u) &&   /* (2.0: the strip at LNP_SY_DOTS, 16 rows) */
                      !memcmp(a + 240 * (LNP_SY_DOTS + 16), c + 240 * (LNP_SY_DOTS + 16), 240u * (224u - LNP_SY_DOTS) * 2u),
                  "1.2.1 beat dots: the beat moved, only their strip drawn (%u -> %u)", (unsigned)b0, (unsigned)lnp_beat_now(&n));
            ui.force = 1;
            lnp_stage_draw();
            CHECK(!memcmp(a, screen, sizeof a), "1.2.1 beat dots: the strip as a full draw has it");
            clk_beat--;
            lnp_tips = (uint8_t)t0, lnp_stage = (uint8_t)st0;
        }
        lnp_bg = (uint8_t)bg0, song.playing = (uint8_t)pl0;
    }
    {   /* (1.0, Jim 2026-12-09) TIPS: on STAGE, rehearsal, stopped, after 20 s untouched, one every 8 s in turn; off in
         * GLO > SETUP KNOB 3, kept with the set (rsv[0] with its mark; Show's bit 0 as before) */
        uint8_t r0 = lnp_set.rsv[0], t0 = lnp_tips;
        const char *a, *b2;
        song.playing = 0, lnp_show = 0, transport_req = 0;
        lnp_tips = 1, lnp_tip_on = 0;
        CHECK(lnp_cur != LNP_NONE, "tips: a song loaded");
        ui_input_ms = fm1_ms;
        fm1_ms += 19000;
        CHECK(lnp_tip() == 0, "tips: not before 20 s untouched");
        fm1_ms += 2000;
        a = lnp_tip();
        fm1_ms += 7000;
        CHECK(a && lnp_tip() == a, "tips: one shown, for 8 s (%s)", a ? a : "-");
        fm1_ms += 1500;
        b2 = lnp_tip();
        CHECK(b2 && b2 != a && b2 == LNP_TIPS[(lnp_tip_i) % LNP_NTIP] && LNP_NTIP == 15u, "tips: then the next, of the FM-1's 15 (2.5: SELECT: THE PAGES; 2.0: SELECT: SOUND first; 2.1: A BANK CAN BE A SONG; ALGO: BPM, SEQ: THE DRUMS) (%s)",
              b2 ? b2 : "-");
        song.playing = 1;
        CHECK(lnp_tip() == 0, "tips: none while playing");
        song.playing = 0;
        ui_input_ms = fm1_ms;
        CHECK(lnp_tip() == 0, "tips: a control touched: gone");
        fm1_ms += 21000;
        CHECK(lnp_tip() != 0, "tips: back after 20 s");
        open_page(GR_LSETUP);
        encs[panel.enc[EN_K3]] -= 1;
        frames(2);
        CHECK(!lnp_tips && (lnp_set.rsv[0] & (LNP_R0_MK | LNP_R0_TIPOFF)) == (LNP_R0_MK | LNP_R0_TIPOFF) && lnp_tip() == 0,
              "tips: SETUP KNOB 3 turns them off, with the set (rsv0 %02x)", lnp_set.rsv[0]);
        lnp_set.rsv[0] = 0;

        {
            lnp_set.rsv[0] = LNP_R0_MK | LNP_R0_TIPOFF | LNP_R0_SHOW;
            lnp_mode_save();
            CHECK((lnp_set.rsv[0] & (LNP_R0_MK | LNP_R0_TIPOFF)) == (LNP_R0_MK | LNP_R0_TIPOFF) && !(lnp_set.rsv[0] & LNP_R0_SHOW),
                  "tips: the mode written with the set keeps them (rsv0 %02x)", lnp_set.rsv[0]);
        }
        encs[panel.enc[EN_K3]] += 1;
        frames(2);
        CHECK(lnp_tips && !(lnp_set.rsv[0] & LNP_R0_TIPOFF), "tips: on again");
        {   /* (1.2.3, Jim) a unit as new (lnp_atun): STAGE says the way to every sound where the tips go, at once and
             * held, never while playing; LIBRARY opened: gone for good, with the set */
            uint8_t st0 = lnp_stage;
            uint32_t k;
            lnp_set.rsv[2] |= LNP_R2_ALLS;
            open_page(GR_LSND);
            lnp_stage = 1;
            ui_input_ms = fm1_ms;
            CHECK(lnp_tip() && strcmp(lnp_tip(), LNP_TIP_ALLS) == 0, "ALL SOUNDS line: on STAGE at once, a control just "
                  "touched (%s)", lnp_tip() ? lnp_tip() : "-");
            fm1_ms += 30000;
            CHECK(lnp_tip() && strcmp(lnp_tip(), LNP_TIP_ALLS) == 0, "ALL SOUNDS line: held, the tips wait");
            song.playing = 1;
            CHECK(lnp_tip() == 0, "ALL SOUNDS line: none while playing (the beat's dots there)");
            song.playing = 0;
            ui.force = 1;
            frames(2);
            for (k = 0; k < 8u; k++) {                   /* (the line under it: not the same help twice) */
                fm1_ms += 4000;
                ui.force = 1;
                frames(1);
            }
            lnp_set_dirty = 0;
            lnp_stage = 0;
            open_page(GR_BROWSE);
            frames(2);
            CHECK(!(lnp_set.rsv[2] & LNP_R2_ALLS) && !lnp_set_dirty, "ALL SOUNDS line: LIBRARY opened, gone; no write of "
                  "its own (2.1, QA N21-05: kept with the set's next write) (%02x)", lnp_set.rsv[2]);
            open_page(GR_LSND);
            lnp_stage = 1;
            ui_input_ms = fm1_ms;
            CHECK(lnp_tip() == 0, "ALL SOUNDS line: back on STAGE, gone (the tips after 20 s again)");
            lnp_stage = st0;
        }
        {   /* (1.2.3, Jim) the FM-1's GUIDE: one screen; HOME: again at the next power-on, SAVE: never again */
            uint8_t st0 = lnp_stage;
            int16_t bpm = song.g[G_BPM];
            lnp_set.rsv[0] = LNP_R0_MK;
            lnp_stage = 1;
            lnp_gd = 1;
            ui.force = 1;
            frames(2);
            encs[panel.enc[EN_SELECT]] += 3;
            frames(2);
            CHECK(lnp_gd == 1u && song.g[G_BPM] == bpm, "GUIDE (FM-1): shown, the knobs read and dropped");
            press(B_HOME);
            CHECK(!lnp_gd && (lnp_set.rsv[0] & (LNP_R0_MK | LNP_R0_GDONE)) == LNP_R0_MK, "GUIDE: HOME out, again at the "
                  "next power-on (%02x)", lnp_set.rsv[0]);
            lnp_gd = 1;                                  /* (after 1.3, Jim 2026-12-13) PLAY: out as HOME, and it plays */
            frames(2);
            press(B_PLAY);
            frames(4);
            CHECK(!lnp_gd && (lnp_set.rsv[0] & (LNP_R0_MK | LNP_R0_GDONE)) == LNP_R0_MK && song.playing,
                  "GUIDE: PLAY out (again at the next power-on), and it plays (%02x, playing %u)", lnp_set.rsv[0],
                  song.playing);
            press(B_PLAY);
            frames(4);
            if (song.playing) {                          /* (a background clock: the second PLAY waited for the 1) */
                press(B_PLAY);
                frames(4);
            }
            lnp_gd = 1;
            frames(2);
            press(B_SAVE);
            CHECK(!lnp_gd && (lnp_set.rsv[0] & LNP_R0_GDONE) && lnp_stage, "GUIDE (FM-1): SAVE, its one screen seen: never "
                  "again, on STAGE (%02x)", lnp_set.rsv[0]);
            frames(2);
            lnp_stage = st0;
            open_page(GR_LSETUP);                        /* (where the next ones start) */
        }
        lnp_set.rsv[0] = r0, lnp_tips = t0;
        {   /* 1.1 (Jim 2026-12-11): SETUP KNOB 2 NAMES, SONGS or BANKS. 2.1 (Jim 2026-12-18): gone, the texts say BANK
             * themselves; the side record still holds NAMES' 4 bytes, written as BANKS, an older one's read and left */
            side_rec_t sr;
            encs[panel.enc[EN_K2]] += 1;
            frames(2);
            CHECK(lnp_banks == 0, "NAMES (2.1): SETUP KNOB 2 sets nothing (%u %u)", lnp_banks, cur_page()->graph);
            CHECK(strcmp(lnp_names("LAST SONG"), "LAST SONG") == 0 && strcmp(lnp_names("BANK LIST: B01 BANKS"), "BANK LIST: B01 BANKS") == 0,
                  "NAMES (2.1): a text drawn as it is (%s)", lnp_names("LAST SONG"));
            side_fill(&sr);
            CHECK(sr.lnx[0] == LNX_MK && sr.lnx[1] == 1u, "NAMES (2.1): the side record says BANKS (%02x %02x)", sr.lnx[0], sr.lnx[1]);
            sr.lnx[1] = 0;
            side_take(&sr);
            memset(sr.lnx, 0xFF, sizeof sr.lnx);
            side_take(&sr);
            CHECK(lnp_banks == 0, "NAMES (2.1): an older record (SONGS, none): read and left");
            encs[panel.enc[EN_K2]] -= 1;
            frames(2);
            CHECK(lnp_banks == 0, "NAMES (2.1): KNOB 2 back: nothing");
        }
        ui.page = 0;
        open_family(FAM_HOME);
        lnp_stage = 1;
        frames(2);
        {   /* 1.2.1 (Jim 2026-12-12): SAVE on STAGE and HOME from the song's level open the banks' list on the song
             * loaded. (2.1, replaces 1.2.1's NAMES = BANKS order: the lists are PRESETS 1/3, BANKS 2/3, BANK LIST 3/3
             * whatever NAMES says; SAVE on STAGE and HOME from level 2 open the one last shown) */
            uint32_t n, k, sl0 = lnp_slot;
            CHECK(lnp_cur != LNP_NONE, "1.2.1 BANKS: a song loaded");
            lnp_stage = 0;
            open_page(GR_LLIB);
            go_home();
            lnp_stage = 1;
            frames(2);
            lnp_slot = (uint8_t)((lnp_cur + 1u) % LNP_SONGS);
            lnp_save_tap();
            frames(2);
            k = page_pos(&n);
            CHECK(!lnp_stage && cur_page()->graph == GR_LLIB && lnp_slot == lnp_cur && k == 1u && n == 3u,
                  "1.2.1 BANKS: SAVE on STAGE opens the banks' list on the song loaded, 1/3 (2.2, the parts shown; %u %u/%u)",
                  cur_page()->graph, k, n);
            lnp_page_step(2);
            k = page_pos(&n);
            CHECK(cur_page()->graph == GR_LSET && k == 3u, "1.2.1 BANKS: SELECT on: the setlist, 3/3 (%u/%u)", k, n);
            lnp_page_step(-1);
            lnp_page_step(-1);
            CHECK(cur_page()->graph == GR_LLIB, "1.2.1 BANKS: SELECT back: the banks' list");
            lnp_open_graph(GR_LSONG);
            lnp_home_tap();
            frames(2);
            CHECK(cur_page()->graph == GR_LLIB, "1.2.1 BANKS: HOME from the song's level: the banks' list (last shown)");
            lnp_page_step(1);
            lnp_stage = 1;
            frames(2);
            lnp_save_tap();
            frames(2);
            k = page_pos(&n);
            CHECK(cur_page()->graph == GR_LLIB && k == 1u, "1.2.1 SONGS: SAVE on STAGE opens BANKS, not the page last "
                  "shown (2.2; %u/%u)", k, n);
            lnp_slot = (uint8_t)sl0;
            ui.page = 0;
            open_family(FAM_HOME);
            lnp_stage = 1;
            frames(2);
        }
    }
    {   /* GLO > DEVICE SETUP, FACTORY (Jim 2026-12-06): SAVE twice, stopped and out of Show; every object of the store
         * erased (only its own copies: a sector it does not own stays, the radio's calibration), the samples kept, a
         * reset; the next power-on as a new unit. ACTION first: CALIB (1.0: the menu gone; not run here) */
        uint32_t o, c, fo = 0, sc0, sc1, nset = lnp_set.n, w0;
        panel_t pk;
        st_hdr_t h;
        song.playing = 0, lnp_show = 0, transport_req = 0;
        open_page(GR_LSETUP);
        CHECK(lnp_act == 0 && lnp_set.n && lnp_cur != LNP_NONE, "SETUP: ACTION starts on CALIB (a set, a song)");
        encs[panel.enc[EN_K4]] += 1;
        frames(2);
        CHECK(lnp_act == 1u, "SETUP: KNOB 4 picks FACTORY (%u)", lnp_act);
        song.playing = 1;
        press(B_SAVE);
        CHECK(strcmp(ui.msg, "STOP FIRST") == 0 && !lnp_fac_t, "FACTORY playing: refused (%s)", ui.msg);
        song.playing = 0;
        encs[panel.enc[EN_K4]] += 1;
        frames(2);
        for (o = 0; o < OBJ_COUNT && !fo; o++)           /* a copy the store does not hold: a mark there */
            for (c = 0; c < 2u && !fo; c++)
                if (st_head(o, c, &h))
                    fo = st_sector(o, c);
        CHECK(fo != 0, "a copy not written yet");
        nor[fo] = 0x55, nor[fo + 1] = 0xAA, nor[fo + 2] = 0xAA, nor[fo + 3] = 0x55;
        sc0 = st_crc32(nor + 0xA0000u, 0xDB000u - 0xA0000u);
        press(B_SAVE);
        CHECK(strcmp(ui.msg, "HOLD SAVE 3S: ERASE ALL") == 0 && !lnp_fac_t, "FACTORY: SAVE once asks for SAVE held (%s)", ui.msg);
        flash_ok = 0;                                    /* (a part not known: nothing erased, said; Auditor F2) */
        w0 = fl_erases;
        lnp_fac_t = fm1_ms | 1u;
        fm1_ms += 200;
        frames(2);
        CHECK(!lnp_rebooted && fl_erases == w0 && strcmp(ui.msg, "UNKNOWN FLASH: NO SAVES") == 0,
              "FACTORY, a flash not known: nothing erased (%s)", ui.msg);
        flash_ok = 1;
        settings.palette = 3, settings.lowcut = 1, settings.magic = SETTINGS_MAGIC;
        panel.btn[0] ^= 1u, panel.btn[1] ^= 1u;          /* (a calibrated map: kept) */
        open_page(GR_LSETUP);
        encs[panel.enc[EN_K4]] += 1;
        frames(2);
        press(B_SAVE);
        press(B_SAVE);
        CHECK(!lnp_fac_t && ui.arm == 0xDEu, "1.4.3 FACTORY (QA A7): SAVE twice erases nothing, still armed (%s)", ui.msg);
        encs[panel.enc[EN_K1]] += 1;                     /* (1.4.3, QA QF-03) another knob: no */
        frames(2);
        CHECK(!ui.arm && lnp_act == 1u, "QF-03: KNOB 1 turned: not armed, KNOB 4 kept (%x)", ui.arm);
        encs[panel.enc[EN_K1]] -= 1;
        frames(2);
        press(B_SAVE);
        CHECK(!lnp_fac_t && ui.arm == 0xDEu, "QF-03: SAVE asks again (%s)", ui.msg);
        {   /* (1.4.4, Auditor N1) armed stopped, then PLAY, SAVE held 3 s: nothing erased, STOP FIRST */
            uint32_t t0 = fm1_ms, w = fl_erases;
            song.playing = 1;
            hold_btn(B_SAVE, 1);
            while (fm1_ms - t0 < 3300u)
                frames(1);
            hold_btn(B_SAVE, 0);
            CHECK(!lnp_fac_t && fl_erases == w && !ui.arm && !strcmp(ui.msg, "STOP FIRST"),
                  "N1: playing, SAVE held 3 s: nothing erased (%s)", ui.msg);
            song.playing = 0, transport_req = 0;
            frames(2);
            press(B_SAVE);
            CHECK(!lnp_fac_t && ui.arm == 0xDEu, "N1: stopped, SAVE: asks again (%s)", ui.msg);
        }
        {
            uint32_t t0 = fm1_ms;
            hold_btn(B_SAVE, 1);
            while (fm1_ms - t0 < 1500u)
                frames(1);
            CHECK(!lnp_fac_t && lnp_fac_hold && strcmp(ui.msg, "BANK SAVED") && strncmp(ui.msg, "SAVED", 5),
                  "1.4.3 FACTORY: SAVE held 1.5 s: not yet, no song saved, the bar (%s)", ui.msg);
            while (fm1_ms - t0 < 3200u && !lnp_fac_t)
                frames(1);
            hold_btn(B_SAVE, 0);
            for (fo = 0, o = 0; o < OBJ_COUNT && !fo; o++)   /* (the 3 s: the settings written meanwhile; the mark on a */
                for (c = 0; c < 2u && !fo; c++)              /* copy still not written, before the erase) */
                    if (st_head(o, c, &h))
                        fo = st_sector(o, c);
            CHECK(fo != 0, "a copy not written yet (after the hold)");
            nor[fo] = 0x55, nor[fo + 1] = 0xAA, nor[fo + 2] = 0xAA, nor[fo + 3] = 0x55;
        }
        CHECK(strcmp(ui.msg, "ERASING: KEEP POWER ON") == 0 && lnp_fac_t && !lnp_rebooted, "FACTORY: SAVE held 3 s (%s)", ui.msg);
        fm1_ms += 200;
        frames(2);
        CHECK(lnp_rebooted == 1, "FACTORY: then a reset");
        for (o = 0, c = 0; o < OBJ_COUNT; o++)
            c += st_current(o, &h) >= 0;
        CHECK(c == 0, "FACTORY: no object left (%u)", c);
        sc1 = st_crc32(nor + 0xA0000u, 0xDB000u - 0xA0000u);   /* (0.9: 0xDB000, the pattern bank's copy B, a store) */
        CHECK(nor[fo] == 0x55 && nor[fo + 1] == 0xAA && nor[fo + 3] == 0x55, "FACTORY: a sector not the store's: kept");
        CHECK(sc0 == sc1, "FACTORY: the user samples kept");
        CHECK(settings.magic == 0 && lnp_rst.magic == LNP_FAC_MAGIC, "FACTORY: the theme, LOW CUT as new (Auditor F1) (%x %x)", (unsigned)settings.magic, (unsigned)lnp_rst.magic);
        memset(proj_slot, 0xA5, sizeof proj_slot[0]);    /* (as RAM after a reset: what the boot must not take) */
        lnp_rebooted = 0;
        pk = panel;
        persist_boot();
        settings_init();
        panel_init();
        lnp_boot();
        {
            persist_t q;
            CHECK(st_load(OBJ_SETTINGS, &q, sizeof q) >= (int)PERSIST_SIZE_V22 && !memcmp(&q.panel, &pk, sizeof pk) &&
                      q.palette == settings.palette && settings.palette != 3u && !settings.lowcut && !lnp_rst.magic,
                  "after it: the settings stored as new, the panel's map kept (palette %u)", (unsigned)settings.palette);
        }
        {                                                /* 1.0: 0.9's USER 1-32 (SLOOP's banks) brought over once */
            static up_bank1_t ob[2];
            static const uint8_t SL[4] = {0, 15, 16, 31};
            uint32_t i, ok = 1;
            char nm[13];
            memset(ob, 0, sizeof ob);
            for (i = 0; i < 2u; i++)
                ob[i].magic = UP_BANK1_MAGIC, ob[i].rsize = sizeof(up_rec1_t), ob[i].nslot = 16;
            for (i = 0; i < 4u; i++) {
                up_rec_t *r = &ob[SL[i] / 16u].r[SL[i] % 16u].r;
                r->used = UP_USED, r->ver = 1, r->engine = 1, r->np = P_COUNT;
                r->name[0] = 'U', r->name[1] = (char)('A' + i);
                r->p[0] = (int16_t)(100 + i);
                ob[SL[i] / 16u].r[SL[i] % 16u].note[0] = 60;
            }
            ob[0].r[3].r.used = UP_USED, ob[0].r[3].r.ver = 1, ob[0].r[3].r.np = 3;   /* (not whole: left out) */
            CHECK(st_save(OBJ_UPRESET0, &ob[0], sizeof ob[0]) == 0 && st_save(OBJ_UPRESET0 + 1, &ob[1], sizeof ob[1]) == 0,
                  "1.0: 0.9's two user banks stored");
            up_boot();
            for (i = 0; i < 4u; i++) {
                up_name(SL[i], nm);
                ok &= up_used(SL[i]) && nm[0] == 'U' && nm[1] == (char)('A' + i) && !nm[2] && up_crec(SL[i])->p[0] == 100 + (int)i &&
                      up_crec(SL[i])->ver == UP_VER;
            }
            CHECK(ok && !up_used(1) && !up_used(3) && !up_used(17) && !up_used(32), "1.0: USER 1, 16, 17, 32 brought over as they were");
            CHECK(up_bank_xip[0] && !up_bank_xip[1], "1.4: into bank 1 (42 a bank)");
            up_put(0, 0, 0);
            up_put(31, 0, 0);
            up_boot();
            CHECK(!up_used(0) && !up_used(31) && up_used(15), "1.0: once (erased slots stay erased at the next boot)");
            up_put(15, 0, 0), up_put(16, 0, 0);
        }
        {   /* (1.4, Jim 2026-12-13) 1.0 .. 1.3's banks (24 records of 160 B, no header) into 1.4's (42 of 90 B), once, slot
             * k still slot k: the values as they were (P_AT, past 8 bits, too), a factory sound's name its kind; a cut
             * after some banks: the rest at the next power-on. And every value but P_AT fits 8 bits */
            static up_bank2_t ob[UP_NBANK];
            static const uint16_t SL[8] = {1, 23, 24, 41, 42, 100, 125, 143};
            int16_t want[8][P_NALL], v[P_NALL];           /* (2.6: an engine's own values too) */
            uint32_t i, j, b, ok = 1, e;
            for (e = 0; e < NENGINES + 1u; e++)          /* (NENGINES: the common parameters) */
                for (j = e < NENGINES ? P_E0 : 0u; j < (e < NENGINES ? P_COUNT : P_E0); j++) {
                    const param_desc_t *d = e < NENGINES ? &ENGINES[e]->edit[j - P_E0] : &TP[j];
                    if (j != UP_ATI && (d->min < -128 || d->max > 127)) {
                        CHECK(0, "1.4: %s parameter %u (%d..%d) fits 8 bits", e < NENGINES ? ENGINES[e]->name : "common",
                              (unsigned)j, d->min, d->max);
                        ok = 0;
                    }
                }
            CHECK(ok, "1.4: every parameter's range in 8 bits but P_AT's");
            memset(ob, 0, sizeof ob);
            for (i = 0; i < 8u; i++) {
                up_rec_t *r = &ob[SL[i] / 24u].r[SL[i] % 24u];
                r->used = UP_USED, r->ver = 2, r->engine = (uint8_t)(i % 2u ? 0u : 2u + i), r->np = P_COUNT;
                {
                    const char *nm0 = i == 1u ? "SUB BASS" : i == 3u ? "Sub Bass" : i == 5u ? "WARM PAD" : "OLD";
                    memcpy(r->name, nm0, strlen(nm0));
                }
                for (j = 0; j < P_COUNT; j++)
                    r->p[j] = (int16_t)(ENGINES[r->engine]->edit[0].min + (int32_t)(i * 7u + j) % 5);
                for (j = 0; j < P_E0; j++)
                    r->p[j] = (int16_t)(TP[j].min + (int32_t)(i * 3u + j) % 3);
                r->p[P_AT] = (int16_t)(i % 2u ? -3000 - (int32_t)i : 4133 + (int32_t)i * 100);
                up_values(r, want[i]);
                for (j = 0; j < up_xn(r->engine); j++)   /* (2.6: their places in the record: nothing of the sound's) */
                    want[i][up_xat(r->engine, j)] = up_desc(r->engine, up_xat(r->engine, j))->def;
            }
            ob[2].r[5].used = UP_USED, ob[2].r[5].ver = 2, ob[2].r[5].np = 3;   /* (not whole: left out) */
            for (b = 0; b < UP_NBANK; b++) {
                st_erase(st_sector(OBJ_UB0 + b, 0)), st_erase(st_sector(OBJ_UB0 + b, 1));
                if (b < 6u)
                    CHECK(st_save(OBJ_UB0 + b, &ob[b], sizeof ob[b]) == 0, "1.4: 1.3's bank %u stored", (unsigned)b + 1u);
                up_bank_find(b);
            }
            for (j = 0; j < 2u; j++) {                   /* (j 1: a cut after bank 2 was written) */
                up_boot();
                ok = 1;
                for (i = 0; i < 8u; i++) {
                    up_cvalues(up_crec(SL[i]), v);
                    ok &= up_used(SL[i]) && !memcmp(v, want[i], sizeof v);
                    if (!up_used(SL[i]) || memcmp(v, want[i], sizeof v))
                        printf("  slot %u: used %d, P_AT %d / %d\n", (unsigned)SL[i], up_used(SL[i]), v[P_AT], want[i][P_AT]);
                }
                CHECK(ok && up_kind(24) == 0u && up_kind(41) == 1u + BK_BASS && up_kind(100) == 1u + BK_PAD && up_kind(1) == 0u &&
                          up_kind(23) == 1u + BK_BASS,
                      "1.4: U2, U24, U25, U42, U43, U101, U126, U144 as they were; SUB BASS a bass, WARM PAD a pad, OLD unknown");
                for (i = ok = 0; i < UP_SLOTS; i++)
                    ok += (uint32_t)up_used(i);
                CHECK(ok == 8u && up_bank_xip[0] && up_bank_xip[3] && !up_bank_xip[4] && UP_SLOTS == 504u,
                      "1.4: nothing else (%u), banks 1..4 written, 504 slots (2.7)", (unsigned)ok);
                if (!j) {
                    st_erase(st_sector(OBJ_UB0 + 3, 0)), st_erase(st_sector(OBJ_UB0 + 3, 1));
                    st_erase(st_sector(OBJ_UB0 + 2, 0)), st_erase(st_sector(OBJ_UB0 + 2, 1));
                    st_save(OBJ_UB0 + 3, &ob[3], sizeof ob[3]);   /* (bank 3 not yet: 1.3's 3 and 4 still there) */
                    up_bank_find(2), up_bank_find(3);
                    CHECK(!up_used(100) && !up_used(125) && up_used(42), "1.4: a cut before bank 3 (U85..) was written: U101 not there yet");
                }
            }
            up_put(100, 0, 0);
            up_boot();
            CHECK(!up_used(100) && up_used(125), "1.4: once (an erased slot stays erased at the next power-on)");
            {
                up_rec_t r;
                up_get(24, &r);
                r.name[0] = 'Z';
                CHECK(up_put(UP_SLOTS - 1u, &r, UP_KIND_KEEP) == 0 && up_used(UP_SLOTS - 1u) &&
                          up_crec(UP_SLOTS - 1u)->name[0] == 'Z' && up_crec(UP_SLOTS - 1u)->kind == 0u &&
                          up_put(200, &r, 1u + BK_LEAD) == 0 && up_crec(200)->kind == 1u + BK_LEAD,
                      "1.4.1: U546 (bank 13, where 1.4's song bank 7 was) and U201 stored, a kind given");
                up_cvalues(up_crec(UP_SLOTS - 1u), v);
                CHECK(!memcmp(v, want[2], sizeof v) && up_used(24) && up_used(143), "1.4: as U25's, the rest kept");
            }
            for (i = 0; i < UP_SLOTS; i++)
                if (up_used(i))
                    up_put(i, 0, 0);
        }
        {   /* (1.4, Jim 2026-12-13) songs compact: 1.0 .. 1.3's 9 banks of 3 (1,280 B) into 7 of 4 (784 B) at power-on,
             * once, song k still song k: the values as they were (P_AT past 8 bits too), a 0.5 song (np 71) by count, a
             * v1 song without PAT notes; a cut after some banks: the rest at the next power-on. Song banks 8, 9's sectors
             * are USER's banks 7, 8 then, the songs untouched */
            static lnp_song2_t ob[LNP_OBANKS][3];
            static const uint8_t SK[5] = {0, 3, 13, 21, 26};
            uint32_t i, j, b, n, ok = 1;
            memset(ob, 0, sizeof ob);
            for (i = 0; i < 5u; i++) {
                lnp_song2_t *s = &ob[SK[i] / 3u][SK[i] % 3u];
                s->used = LNP_USED, s->ver = i == 1u ? 1u : 2u, s->np = (uint8_t)(i == 2u ? P_COUNT - 1u : P_COUNT);
                s->name[0] = 'O', s->name[1] = (char)('A' + i), s->bpm = (int16_t)(90 + i), s->root = (uint8_t)i;
                for (n = 0; n < LNP_SND; n++) {
                    s->snd[n].kind = n == 6u ? LNP_SND_DRUM : LNP_SND_PART, s->snd[n].engine = (uint8_t)((i + n) % 9u);
                    s->snd[n].name[0] = (char)('a' + n), s->snd[n].user = (uint8_t)(n == 2u ? 7u : 0u);
                    s->snd[n].preset = (uint8_t)(n == 2u ? 5u : n);   /* (0.x editors: a user sound's preset left) */
                    for (j = 0; j < UP_PMAX; j++)
                        s->snd[n].p[j] = (int16_t)((int32_t)((i * 5u + n * 3u + j) % 200u) - 100);
                    s->snd[n].p[P_LEVEL] = (int16_t)(40u + i + n), s->snd[n].p[P_PAN] = (int16_t)n - 3;   /* (in range: */
                    s->snd[n].p[P_MUTE] = n == 1u;               /* 1.4.1 keeps the mix of a synth sound alone) */
                    if (s->np == P_COUNT)
                        s->snd[n].p[P_AT] = (int16_t)(-3000 - (int32_t)(i * 10u + n));
                }
                s->snd[6].p[s->np - 8u] = 2;             /* (the kit: P_E0, by count) */
                if (i == 0u)                             /* (two drums, another kit) */
                    s->snd[5].kind = LNP_SND_DRUM, s->snd[5].p[P_E0] = 5;
                if (i == 2u)
                    s->snd[0].p[P_AMODE] = LNP_AM_PAT, s->snd[0].p[P_AORDER] = 2;
                s->pat[0][0] = 60, s->plen[0] = 1, s->ref[1].kind = LNP_REF_FAC, s->ref[1].a = 1, s->ref[1].b = 2;
                s->ref[2].kind = LNP_REF_USR, s->ref[2].a = 9, s->ref[2].b = 3;
            }
            for (b = 0; b < LNP_OBANKS; b++) {
                st_erase(st_sector(OBJ_SONG0 + b, 0)), st_erase(st_sector(OBJ_SONG0 + b, 1));
                if (b == 0u || b == 1u || b == 4u || b == 7u || b == 8u)
                    CHECK(st_save(OBJ_SONG0 + b, ob[b], sizeof ob[b]) == 0, "1.4: 1.3's song bank %u stored", (unsigned)b + 1u);
            }
            up_bank_find(6), up_bank_find(7);            /* (as at power-on: those sectors hold 1.3's songs, no USER bank) */
            CHECK(!up_bank_xip[6] && !up_bank_xip[7] && st_sector(OBJ_UB0 + 6u, 0) == st_sector(OBJ_SONG0 + 7u, 0) &&
                      st_sector(OBJ_UB0 + 7u, 1) == st_sector(OBJ_SONG0 + 8u, 1), "1.4: USER's banks 7, 8 in song banks 8, 9's sectors");
            lnp_song_conv();                             /* (1.4's step, then the power went after its bank 3 was written) */
            for (b = 3; b < LNP_OBANKS; b++) {
                st_erase(st_sector(OBJ_SONG0 + b, 0)), st_erase(st_sector(OBJ_SONG0 + b, 1));
                if (b == 4u || b == 7u || b == 8u)
                    st_save(OBJ_SONG0 + b, ob[b], sizeof ob[b]);
            }
            for (j = 0; j < 2u; j++) {                   /* (j 1: 1.4.1's step cut after its bank 1) */
                lnp_song_conv(), lnp_song_conv4();
                for (b = 0, ok = 1; b < LNP_BANKS; b++)
                    lnp_bank_find(b), ok &= lnp_bank_xip[b] != 0;
                CHECK(ok && lnp_song_v4(), "1.4.1: both song banks written, 14 songs each");
                for (i = 0, ok = 1; i < 5u; i++) {
                    const lnp_song2_t *o = &ob[SK[i] / 3u][SK[i] % 3u];
                    const lnp_song_t *s = lnp_song(SK[i]);
                    int good = lnp_used(SK[i]) && s->bpm == o->bpm && s->root == o->root && s->name[1] == o->name[1] &&
                               (i == 1u ? !s->snd[8].kind : s->snd[8].kind == LNP_SND_PART && s->snd[8].preset == 2u &&
                                s->snd[8].engine == 1u && !s->snd[8].user && lnp_su(&s->snd[9]) == 10u);   /* (2.0: 8..16 alike) */
                    uint32_t dn = !i ? 5u : 6u;          /* (song 1: place 5's drums kept, place 6's kit lost as in v4) */
                    for (n = 0; n < LNP_SND; n++) {
                        const lnp_snd2_t *d = &o->snd[n];
                        if (d->kind == LNP_SND_DRUM) {   /* (2.0: the drum place empty, the drums the song's own) */
                            good &= s->snd[n].kind == LNP_SND_EMPTY;
                            continue;
                        }
                        good &= s->snd[n].kind == d->kind && LNP_SP(&s->snd[n], P_LEVEL) == d->p[P_LEVEL] &&
                                LNP_SP(&s->snd[n], P_PAN) == d->p[P_PAN] && LNP_SP(&s->snd[n], P_MUTE) == d->p[P_MUTE];
                        if (d->kind == LNP_SND_PART) {
                            good &= (d->user || s->snd[n].engine == d->engine) && lnp_su(&s->snd[n]) == d->user &&
                                    s->snd[n].preset == (d->user ? 0u : d->preset) && !s->snd[n].name[0] &&
                                    LNP_SP(&s->snd[n], P_AMODE) == (d->p[P_AMODE] == LNP_AM_PAT ? LNP_AM_PAT : 0) &&
                                    LNP_SP(&s->snd[n], P_AORDER) == (d->p[P_AMODE] == LNP_AM_PAT ? d->p[P_AORDER] : 0);
                            continue;
                        }
                    }
                    {                                    /* (2.0) the song's drums: the kept place's kit, mix, values */
                        const lnp_snd_t *dr = &s->snd[LNP_PL_DRUM];
                        const lnp_snd2_t *d = &o->snd[dn];
                        good &= dr->kind == LNP_SND_DRUM && LNP_SP(dr, P_E0) == d->p[o->np - 8u] &&
                                LNP_SP(dr, P_LEVEL) == d->p[P_LEVEL] && LNP_SP(dr, P_PAN) == d->p[P_PAN] &&
                                LNP_SP(dr, P_MUTE) == d->p[P_MUTE];
                        for (b = 0; b < P_E0; b++) {
                            int32_t w = o->np == P_COUNT ? d->p[b] : b < P_AT ? d->p[b] : TP[P_AT].def;
                            if (b == P_LEVEL || b == P_PAN || b == P_MUTE || LNP_SP(dr, b) == w)
                                continue;
                            if (good)
                                printf("  song %u drums value %u: %d, want %d\n", (unsigned)SK[i], (unsigned)b,
                                       (int)LNP_SP(dr, b), (int)w);
                            good = 0;
                        }
                    }
                    if (!good)
                        printf("  song %u not as it was\n", (unsigned)SK[i]);
                    ok &= good;
                }
                for (i = n = 0; i < LNP_SONGS; i++)
                    n += lnp_used(i) != 0;
                CHECK(ok && n == 5u, "1.4.1: songs 1, 4, 14, 22, 27 as they were (a 0.5 one by count, a v1 one without "
                      "references; U8; the mix, a PAT arpeggiator; one drums record, two kits), nothing else (%u)", (unsigned)n);
                if (!j) {                                /* (bank 1 written, then the power went: bank 2 1.4's still) */
                    static lnp_song_t z[LNP_PER_BANK3];
                    st_erase(st_sector(OBJ_SONG0 + 1, 0)), st_erase(st_sector(OBJ_SONG0 + 1, 1));
                    st_save(OBJ_SONG0 + 1, z, LNP_BANK3_LEN);   /* (1.4's songs 5..8: none) */
                    lnp_bank_find(1);
                    CHECK(!lnp_song_v4() && !lnp_bank_xip[1] && lnp_used(13) && !lnp_used(21), "1.4.1: a cut after bank 1");
                }
            }
            lnp_put(13, 0);
            lnp_song_conv(), lnp_song_conv4();
            CHECK(!lnp_used(13) && lnp_used(21), "1.4: once (a song erased stays erased at the next power-on)");
            {
                lnp_song_t *w = lnp_wget(3);
                lnp_su_set(&w->snd[3], 300);
                CHECK(lnp_wput(3) == 0 && lnp_su(&lnp_song(3)->snd[3]) == 300u && lnp_used(3) &&
                          lnp_csong(3)->ver == LNP_VER5 && lnp_song(3)->snd[LNP_PL_DRUM].p[P_E0] == 2,
                      "1.4.1: U300 in a song, saved (2.0: as v5, its drums kept)");
            }
            {
                up_rec_t r;
                memset(&r, 0, sizeof r);
                r.used = UP_USED, r.ver = UP_VER, r.engine = 0, r.np = P_COUNT;
                memcpy(r.name, "LAST", 4);
                for (i = 0; i < P_COUNT; i++)
                    r.p[i] = i < P_E0 ? TP[i].def : ENGINES[0]->edit[i - P_E0].def;
                up_hi = (uint8_t)lnp_song_v4();          /* (as lnp_boot) */
                for (b = UP_NBANK3; b < UP_NBANK; b++)
                    up_bank_find(b);
                CHECK(up_hi && up_put(UP_SLOTS - 1u, &r, 0) == 0 && up_put(UP_SLOTS - 43u, &r, 0) == 0 &&
                          up_put(UP_NBANK3 * UP_PER_BANK, &r, 0) == 0 && up_used(UP_SLOTS - 1u) &&
                          up_used(UP_SLOTS - 43u) && up_used(UP_NBANK3 * UP_PER_BANK),
                      "1.4.1: U337, U504, U546 stored (1.4's song banks 3, 6, 7's sectors)");
                lnp_song_conv(), lnp_song_conv4();
                for (b = 0; b < LNP_BANKS; b++)
                    lnp_bank_find(b);
                CHECK(lnp_used(21) && lnp_used(26) && lnp_song(26)->bpm == 94 && up_used(UP_SLOTS - 1u),
                      "1.4.1: songs 22, 27 still there, U546 too");
                up_put(UP_SLOTS - 1u, 0, 0), up_put(UP_SLOTS - 43u, 0, 0), up_put(UP_NBANK3 * UP_PER_BANK, 0, 0);
            }
            for (i = 0; i < LNP_SONGS; i++)
                if (lnp_used(i))
                    lnp_put(i, 0);
        }
        panel.btn[0] ^= 1u, panel.btn[1] ^= 1u;
        for (o = 0, c = 0; o < LNP_SONGS; o++)
            c += lnp_used(o) != 0;
        CHECK(lnp_set.n == 0 && lnp_cur == LNP_NONE && c == 0 && nset, "after it: no set, no song (%u, %u)", lnp_set.n, c);
    }
    t_tap();
    {   /* 1.1 (Jim 2026-12-11): the factory sample sets out of the program. A set plays from the user slot that holds
         * its example (docs/samples/examples) by its name; a song's SAMPLE sound without it: FM6 TINE EP, said */
        static lnp_song_t sg;
        FILE *f = fopen("docs/samples/examples/piano.bin", "rb");
        uint8_t img[SMP_USER_SIZE];
        size_t n = f ? fread(img, 1, sizeof img, f) : 0;
        track_t *t = &trk[1];
        uint32_t e_smp = 0, k;
        if (f)
            fclose(f);
        for (k = 0; k < NENGINES; k++)
            if (ENGINES[k] == &ENG_SAMPLE)
                e_smp = k;
        for (k = 0; k < LNP_SMP_SLOTS; k++)
            memset(nor + SMP_USER_OFF(k), 0xFF, SMP_USER_LEN(k)), smp_user_scan(k);
        CHECK(smp_res(0) == SMP_NALL && smp_res(SMP_NSETS + 1u) == SMP_NSETS + 1u, "1.1: PIANO not installed, USR2 as is");
        memset(&sg, 0, sizeof sg);
        sg.used = LNP_USED, sg.ver = LNP_VER5, sg.np = P_COUNT;
        sg.snd[LNP_SND].kind = LNP_SND_PART, sg.snd[LNP_SND].engine = (uint8_t)e_smp, sg.snd[LNP_SND].preset = 0;   /* GRAND PNO */
        sg.snd[LNP_SND].p[P_LEVEL] = LNP_LV5_OWN, sg.snd[LNP_SND].p[P_PAN] = LNP_PAN_OWN;   /* (SET PIANO; as 1.4's 8th) */
        lnp_smp_fb_on = 1;
        ui.msg[0] = 0;
        lnp_snd_to(t, &sg, LNP_SND, 1);
        CHECK(t->eng_req == e_smp && t->p[P_E0] == 0, "1.1: the song's GRAND PNO loads as SAMPLE PIANO");
        frames(2);
        CHECK(t->eng_req == ENGI_FM6 && !strncmp(ui.msg, "PIANO NOT INSTALLED", 19),
              "1.1: without PIANO in a slot it plays FM6 TINE EP and says so (%u, %s)", t->eng_req, ui.msg);
        {   /* 2.0.1 (QA VIBE VBF-SCR-17): BROWSE's USE on it: the warning, not TINE EP put on (or sent to) the song */
            uint8_t s0 = song.sel;
            song.sel = (uint8_t)(t - trk);
            ui.msg[0] = 0;
            lnp_brw_act(LA_USE);
            CHECK(!lnp_pon_on() && !lnp_usub_on() && !strcmp(ui.msg, "SAMPLES NOT INSTALLED"),
                  "2.0.1: USE on a sound without its samples: the warning only (%s)", ui.msg);
            song.sel = s0;
        }
        {   /* 1.2 (Jim, Elite): SOUND + onto that sound says the warning at once, never its name first */
            static lnp_csong_t sb[LNP_PER_BANK];
            static lnp_song_t w;
            const lnp_csong_t *xb = lnp_bank_xip[0];
            uint8_t c0 = lnp_cur, s0 = song.sel, t0 = lnp_tsnd[1];
            w = sg, w.name[0] = 'S';
            lnp_w_c5((lnp_c5song_t *)&sb[0], &w), lnp_sc_gone();
            lnp_bank_xip[0] = sb, lnp_cur = 0, song.sel = 1;
            trk[1].p[P_E0] = 0, set_engine_of(&trk[1], ENGI_FM6);
            frames(2);
            ui.msg[0] = 0;
            CHECK(lnp_snd_pick(LNP_SND) && !strncmp(ui.msg, "PIANO NOT INSTALLED", 19) && t->eng_req == ENGI_FM6,
                  "1.2: SOUND + onto GRAND PNO without PIANO: the warning at once (%s)", ui.msg);
            w.snd[LNP_SND + 1u] = w.snd[LNP_SND];        /* (Jim on the Elite) */
            w.snd[LNP_SND + 1u].engine = ENGI_FM6, w.snd[LNP_SND + 1u].preset = 1;
            lnp_w_c5((lnp_c5song_t *)&sb[0], &w), lnp_sc_gone();
            lnp_tsnd[1] = (uint8_t)(LNP_SND + 1u);
            lnp_snd_step(-1);
            CHECK(lnp_tsnd[1] == LNP_SND + 1u && !strncmp(ui.msg, "NO OTHER PRESET", 15),
                  "1.2: SOUND - passes GRAND PNO without its set: no other sound (tsnd %u, %s)", lnp_tsnd[1], ui.msg);
            w.snd[LNP_SND + 2u] = w.snd[LNP_SND + 1u];
            lnp_w_c5((lnp_c5song_t *)&sb[0], &w), lnp_sc_gone();
            lnp_snd_step(-1);
            CHECK(lnp_tsnd[1] == LNP_SND + 2u, "1.2: SOUND - from 10: 11, past 9 (tsnd %u)", lnp_tsnd[1]);
            lnp_bank_xip[0] = xb, lnp_sc_gone(), lnp_cur = c0, song.sel = s0, lnp_tsnd[1] = t0;
        }
        CHECK(n > 512u && n <= SMP_USER_LEN(1), "1.1: the PIANO example fits a slot (%u B)", (unsigned)n);
        memcpy(nor + SMP_USER_OFF(1), img, n);           /* the example in USR2, as the installer writes it */
        smp_user_scan(1);
        CHECK(smp_res(0) == SMP_NSETS + 1u, "1.1: PIANO found in USR2 by its name (%u)", smp_res(0));
        ui.msg[0] = 0;
        lnp_snd_to(t, &sg, LNP_SND, 1);
        frames(2);
        CHECK(t->eng_req == e_smp && !ui.msg[0], "1.1: with PIANO installed the sound stays SAMPLE, nothing said");
        {
            voice_t v;
            memset(&v, 0, sizeof v);
            v.note = 60;
            sample_note_on(t, &v);
            CHECK(v.s[4] >= 0x8000 && ((v.s[4] >> 5) & 3) == 1 && !v.s[6], "1.1: a note plays USR2's zone");
            t->p[P_E0] = 2;                              /* VIBES: not installed, silent (no fallback for the knob) */
            sample_note_on(t, &v);
            CHECK(v.s[6] == 1, "1.1: a set not installed: silent");
        }
        {   /* 2.7 (Jim): SLICE's BREAK out of the program, an example: without it each of its presets plays TINE EP and says
             * so, a save keeps the SLICE sound, SOUND -/+ passes it; with it in a slot it plays */
            uint32_t pi, bad = 0;
            FILE *g = fopen("docs/samples/examples/break.bin", "rb");
            n = g ? fread(img, 1, sizeof img, g) : 0;
            if (g)
                fclose(g);
            memset(nor + SMP_USER_OFF(1), 0xFF, SMP_USER_LEN(1)), smp_user_scan(1);
            sg.snd[LNP_SND].engine = ENGI_SLICE;
            for (pi = 0; pi < ENG_SLICE.npresets; pi++) {
                lnp_snd_t d;
                sg.snd[LNP_SND].preset = (uint8_t)pi;
                ui.msg[0] = 0;
                lnp_snd_to(t, &sg, LNP_SND, 1);
                bad += t->eng_req != ENGI_SLICE || !lnp_snd_noset(&sg, LNP_SND);
                frames(2);
                bad += t->eng_req != ENGI_FM6 || strncmp(ui.msg, "BREAK NOT INSTALLED", 19) != 0;
                d = sg.snd[LNP_SND];
                lnp_smp_cap = 1, lnp_snd_from(&d, (uint32_t)(t - trk)), lnp_smp_cap = 0;
                bad += d.engine != ENGI_SLICE || d.preset != pi;
            }
            CHECK(!bad, "2.7: SLICE without BREAK: TINE EP, BREAK NOT INSTALLED, a save keeps SLICE (%u wrong of %u)", bad, pi);
            CHECK(n > 512u && n <= SMP_USER_LEN(1), "2.7: the BREAK example fits a slot (%u B)", (unsigned)n);
            memcpy(nor + SMP_USER_OFF(1), img, n), smp_user_scan(1);
            for (bad = pi = 0; pi < ENG_SLICE.npresets; pi++) {
                sg.snd[LNP_SND].preset = (uint8_t)pi;
                ui.msg[0] = 0;
                lnp_snd_to(t, &sg, LNP_SND, 1);
                frames(2);
                bad += t->eng_req != ENGI_SLICE || ui.msg[0] || lnp_snd_noset(&sg, LNP_SND);
            }
            CHECK(!bad, "2.7: with BREAK in USR2 all of SLICE's presets play as SLICE (%u not)", bad);
        }
        memset(nor + SMP_USER_OFF(1), 0xFF, SMP_USER_LEN(1)), smp_user_scan(1);
        lnp_smp_fb_on = 0;
    }
    {   /* (1.4.3, QA VB-06) the faders' codes (setlist object, fad[]) read back the destination they were given, the
         * same table as the web editor's format.js (fadCode): 1 OFF, 2..6 FILTER..MASTER, 7..10 KNOB 1-4, 11 CC,
         * 12/17/22/27 + track LEVEL / REV / DLY / SOUND PARAM; the factory's bank B (2..5) is FILTER SPACE DUST PUNCH */
        static const uint8_t WEB[15] = {1, 12, 2, 3, 4, 5, 6, 17, 22, 7, 8, 9, 10, 27, 11};
        static const uint8_t TRK[15] = {0, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0};
        uint32_t d, t, bad = 0;
        for (d = 0; d < LNP_FD_N; d++)
            for (t = 0; t < (TRK[d] ? 5u : 1u); t++) {
                uint32_t c = LNP_FD_ENC(d, t);
                if (c != WEB[d] + t || LNP_FD_DEST(c) != d || c > 31u)
                    bad++, printf("  fader dest %u track %u: code %u, read back %u\n", (unsigned)d, (unsigned)t,
                                  (unsigned)c, (unsigned)LNP_FD_DEST(c));
            }
        CHECK(!bad, "1.4.3: a fader's destination survives its code (FILTER is not LEVEL; MASTER, PUNCH reachable)");
        CHECK(LNP_FD_DEST(2u) == 2u && LNP_FD_DEST(5u) == 5u && LNP_FD_DEST(6u) == 6u && LNP_FD_DEST(1u) == 0u,
              "1.4.3: bank B from the factory: FILTER SPACE DUST PUNCH");
    }
    printf("lnp_song: %s (%u songs, set of %u, %u erases)\n", fails ? "FAILED" : "ok", (unsigned)LNP_SONGS,
           (unsigned)lnp_set.n, (unsigned)fl_erases);
    return fails ? 1 : 0;
}
