/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF's MIDI remote (firmware/src/lnp_rmt.c, lnp_seq.c lnp_on_rmt_msg), MIDI in through seq.c's queue as USB
 * and TRS bring it:
 *   - the factory map: CC 102 + k the buttons (PLAY plays and stops), CC 116 KNOB 1 (steps: ABS with no jump at the
 *     first touch, REL 64, REL 2C), CC 3 / 14 FILTER and DUST as values; any channel (CONTROL ANY)
 *   - CONTROL on a channel: the others ignored; OFF: nothing
 *   - a button that never lets go is let go after 5 s; HOME over MIDI switches the mode only at its let-go (3..5 s)
 *   - LEARN: a NOTE on channel 10 becomes PLAY (that channel only); a standard CC asks SAVE again; CC 64 never; a
 *     code another control has: refused
 *   - the keys of another keyboard pick parts while the STAGE layer picks (lk_q, as the FM-1's keys, from C: C4 part 1)
 *   - kept with the setlist object (power cycle); an object of before (3,772 B) sent by the editor keeps the map
 *   - DROP's factory pedal is CC 85 */
#include <stdint.h>
static uint32_t mo_cap[64], mo_capn;                    /* (2.0) MIDI OUT as sent (usb.c LNP_MIDI_OUT_HOOK) */
#define LNP_MIDI_OUT_HOOK(p) (mo_cap[mo_capn++ % 64u] = (p))
#define LNP_MLAST 1                                     /* (2.0: GLO 4's LAST IN, the FM-1's build too, here) */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_rmt: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n)                          /* (the matrix's debounce as fm1_input.h: held over MIDI = closed) */
{
    while (n--) {
        uint32_t old = fm1_in.buttons;
        fm1_in.buttons = fm1_remote_btn;
        edges_btn |= fm1_in.buttons & ~old;
        ui_frame();
        lnp_poll();
    }
}
static void ed(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint8_t f[700];
    f[0] = ED_HDR0; f[1] = ED_HDR1; f[2] = ED_HDR2; f[3] = (uint8_t)cmd;
    if (na)
        memcpy(f + 4, a, na);
    usb_sysex(f, 4 + na);
}
static void open_page(uint8_t graph)                    /* (lnp_song_test.c's) */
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
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    mi_w++;
    frames(2);
}

static uint32_t held_on(uint32_t k)                      /* voices of track k with their gate on */
{
    uint32_t v, n = 0;
    for (v = 0; v < NVOICE; v++)
        n += trk[k].v[v].active && trk[k].v[v].gate;
    return n;
}
static void note(uint32_t ch, uint32_t n, uint32_t on)
{
    midi((on ? 0x90u : 0x80u) | ch, n, on ? 100u : 0u);
    audio_blocks(4);
}
int main(void)
{
    uint32_t i;
    int16_t f0;
    harness_init();
    frames(5);
    song.playing = 0;
    lnp_show = 0;
    lnp_stage = 0;

    CHECK(lnp_rctl == 1u && lnp_rmode == 0u && lnp_rc[10] == 112u && lnp_rc[LNP_RC_K1] == 116u &&
              lnp_rc[LNP_RC_FLT] == 3u && lnp_rc[LNP_RC_PCH] == 15u && lnp_ron,
          "factory map: CONTROL SAME, ABS, PLAY CC 112, KNOB 1 CC 116, FILTER CC 3, PUNCH CC 15");
    CHECK(lnp_play == 2u && lnp_pedset == 1u && !lnp_multi && lnp_pch == 1u && lnp_cch == 1u && lnp_mch == 1u &&
              song.g[G_ROUTE] == 2 && song.g[G_CHOTH] == 1 && lnp_mpc_off,
          "factory channels: PLAY 1, CTRL and PEDAL SAME (1), MULTI OFF, PC OFF; SLOOP's IN = CH 1, OTHER OFF");
    CHECK(lnp_ped[LNP_PA_DROP] == 85u, "DROP's pedal: CC 85 by default (%u)", lnp_ped[LNP_PA_DROP]);
    CHECK(!strcmp(LNP_RCN[18], "PRESET") && !strcmp(LNP_RCN[19], "BANK") && lnp_rc[18] == 86u && lnp_rc[19] == 87u &&
              lnp_rc[20] == 88u, "2.1, UX: the wheels named PRESET (CC 86) and BANK (CC 87), ALGO CC 88 (%s %u, %s %u)",
          LNP_RCN[18], lnp_rc[18], LNP_RCN[19], lnp_rc[19]);   /* (PAGES and LEVELS before; the codes as they were) */

    /* PLAY over MIDI on CONTROL's channel (SAME: 1); channel 3: nobody's, ignored (Jim 2026-12-05) */
    midi(0xB2u, 112u, 127u);
    midi(0xB2u, 112u, 0u);
    frames(3);
    CHECK(!song.playing && !transport_req, "CC 112 on channel 3: ignored");
    midi(0xB0u, 112u, 127u);
    midi(0xB0u, 112u, 0u);
    frames(3);
    CHECK(song.playing || transport_req, "CC 112 on channel 1: PLAY");
    midi(0xB0u, 112u, 127u);
    midi(0xB0u, 112u, 0u);
    frames(3);
    CHECK(!song.playing, "CC 112 again: STOP");

    /* the direct ones: FILTER all the way down, DUST at 100 */
    midi(0xB0u, 3u, 0u);
    midi(0xB0u, 14u, 127u);
    frames(2);
    CHECK(song.g[G_FILT] == -64 && song.g[G_DUST] == 127, "CC 3 = FILTER -64, CC 14 = DUST 127 (%d %d)",
          song.g[G_FILT], song.g[G_DUST]);
    midi(0xB0u, 3u, 64u);
    frames(2);
    CHECK(song.g[G_FILT] == 0, "CC 3 at 64: FILTER at its middle");

    /* KNOB 1 on the STAGE (FILTER): ABS, the first touch no jump, then the move */
    lnp_stage = 1;
    frames(2);
    f0 = song.g[G_FILT];
    fm1_ms += 2000;
    midi(0xB0u, 116u, 100u);
    frames(2);
    CHECK(song.g[G_FILT] == f0, "KNOB 1 ABS: the first value, no jump (%d %d)", f0, song.g[G_FILT]);
    midi(0xB0u, 116u, 110u);
    frames(2);
    CHECK(song.g[G_FILT] > f0, "KNOB 1 ABS: up 10, FILTER up (%d %d)", f0, song.g[G_FILT]);
    f0 = song.g[G_FILT];
    lnp_rmode = 1;                                       /* REL 64: 62 = two down */
    midi(0xB0u, 116u, 62u);
    frames(2);
    CHECK(song.g[G_FILT] < f0, "KNOB 1 REL 64: down (%d %d)", f0, song.g[G_FILT]);
    f0 = song.g[G_FILT];
    lnp_rmode = 2;                                       /* REL 2C: 3 up */
    midi(0xB0u, 116u, 3u);
    frames(2);
    CHECK(song.g[G_FILT] > f0, "KNOB 1 REL 2C: up (%d %d)", f0, song.g[G_FILT]);
    lnp_rmode = 0;
    lnp_stage = 0;

    /* CONTROL on channel 5: channel 1 ignored; OFF: nothing */
    lnp_rctl = 6;
    frames(1);
    midi(0xB0u, 112u, 127u);
    midi(0xB0u, 112u, 0u);
    frames(3);
    CHECK(!song.playing && !transport_req, "CONTROL 5: CC 112 on channel 1 ignored");
    midi(0xB4u, 112u, 127u);
    midi(0xB4u, 112u, 0u);
    frames(3);
    CHECK(song.playing || transport_req || lnp_w1, "CONTROL 5: CC 112 on channel 5 plays (1.0.1: or waits for the 1)");
    midi(0xB4u, 112u, 127u);
    midi(0xB4u, 112u, 0u);
    frames(3);
    lnp_rctl = 0;
    frames(1);
    midi(0xB4u, 112u, 127u);
    midi(0xB4u, 112u, 0u);
    frames(3);
    CHECK(!song.playing && !transport_req && !lnp_ron, "CONTROL OFF: nothing");
    lnp_rctl = 1;
    frames(1);

    /* R1: a button held, its let-go lost: up after 5 s. HOME held 3.5 s then let go: Show; stuck: no mode */
    midi(0xB0u, 102u, 127u);                             /* FX, never let go */
    frames(2);
    CHECK((remote_lbl & 1u) != 0u, "FX held over MIDI");
    for (i = 0; i < 400u && (remote_lbl & 1u); i++)
        frames(1);
    CHECK(!(remote_lbl & 1u) && i > 250u && i < 400u, "FX let go by itself after 5 s (%u frames)", (unsigned)i);
    frames(5);
    midi(0xB0u, 108u, 127u);                             /* HOME, stuck */
    for (i = 0; i < 400u; i++)
        frames(1);
    CHECK(!lnp_show && !(remote_lbl & (1u << 6)), "HOME stuck: let go at 5 s, the mode unchanged");
    frames(5);
    midi(0xB0u, 108u, 127u);                             /* HOME held 3.5 s, then let go */
    for (i = 0; i < 220u; i++)
        frames(1);
    CHECK(!lnp_show, "HOME over MIDI held 3.5 s: not yet");
    CHECK(strstr(ui.msg, "LET GO: SHOW") != 0, "HOME over MIDI held 3.5 s: LET GO: SHOW (%s)", ui.msg);
    midi(0xB0u, 108u, 0u);
    frames(5);
    CHECK(lnp_show, "HOME over MIDI let go after 3.5 s: Show");
    midi(0xB0u, 102u, 127u);                             /* (Jim 2026-12-06) Show: FX / SEL (PUNCH / DROP) held over */
    midi(0xB0u, 103u, 127u);                             /* MIDI as long as wanted */
    for (i = 0; i < 800u; i++)
        frames(1);
    CHECK((remote_lbl & 3u) == 3u, "Show: FX and SEL held over MIDI 10 s, still held");
    midi(0xB0u, 108u, 127u);
    for (i = 0; i < 220u; i++)
        frames(1);
    midi(0xB0u, 108u, 0u);
    frames(5);
    CHECK(!lnp_show, "and again: rehearsal");
    CHECK((remote_lbl & 3u) == 3u, "Show left: FX and SEL not let go at once (their 5 s from Show left)");
    for (i = 0; i < 400u && (remote_lbl & 3u); i++)
        frames(1);
    CHECK(!(remote_lbl & 3u) && i > 200u && i < 400u, "rehearsal: FX and SEL let go 5 s after Show left (%u frames)",
          (unsigned)i);
    {   /* (2.6, Port) a preset edited, not stored: HOME held over MIDI asks, held again Show, as the unit's own */
        int16_t v0 = TSEL->p[P_DIST];
        uint32_t k;
        TSEL->p[P_DIST] = (int16_t)(v0 > 20 ? v0 - 9 : v0 + 9);
        frames(3);
        for (k = 0; k < 2u; k++) {
            CHECK(!lnp_show, "HOME over MIDI, a preset edited: not in yet (%u)", (unsigned)k);
            midi(0xB0u, 108u, 127u);
            for (i = 0; i < 220u; i++)
                frames(1);
            midi(0xB0u, 108u, 0u);
            frames(5);
            if (!k)
                CHECK(!lnp_show && !strcmp(ui.msg, LNP_SH_TXT), "HOME over MIDI, a preset edited: asked (%s)", ui.msg);
        }
        CHECK(lnp_show, "HOME over MIDI held again: Show");
        midi(0xB0u, 108u, 127u);
        for (i = 0; i < 220u; i++)
            frames(1);
        midi(0xB0u, 108u, 0u);
        frames(5);
        TSEL->p[P_DIST] = v0;
        CHECK(!lnp_show, "and back to rehearsal");
        frames(5);
    }
    /* HW 2026-12-07 (the Elite): HOME over MIDI held 3.4 s while the main loop was held 0.7 s (a flash write) when it
     * came: timed from the messages, Show all the same */
    midi_in_q[mi_w % MQ] = 0xBu | 0xB0u << 8 | 108u << 16 | 127u << 24;
    mi_w++;
    audio_blocks(1);                                     /* (the message taken by the audio side, the UI not run) */
    fm1_ms += 700;
    for (i = 0; i < 170u; i++)
        frames(1);
    midi(0xB0u, 108u, 0u);
    frames(5);
    CHECK(lnp_show, "HOME over MIDI 3.4 s, the first 0.7 s unseen by the main loop: Show");
    midi(0xB0u, 108u, 127u);
    for (i = 0; i < 220u; i++)
        frames(1);
    midi(0xB0u, 108u, 0u);
    frames(5);
    CHECK(!lnp_show, "and back: rehearsal");

    {   /* USB gone while held (App Developer): in Show FX / SEL let go at once, the pedal's PUNCH / DROP too */
        uint8_t c0 = usb.config;
        usb.config = 1;
        midi(0xB0u, 108u, 127u);
        for (i = 0; i < 220u; i++)
            frames(1);
        midi(0xB0u, 108u, 0u);
        frames(5);
        midi(0xB0u, 102u, 127u);
        midi(0xB0u, 103u, 127u);
        frames(5);
        lnp_ped_hi |= 1u << LNP_PA_PUNCH;
        lnp_punch_hold(1);
        CHECK(lnp_show && (remote_lbl & 3u) == 3u && lnp_pon, "Show, USB: FX, SEL and PUNCH held");
        usb.config = 0;
        frames(3);
        CHECK(!(remote_lbl & 3u) && !lnp_pon && !lnp_ped_hi, "USB gone: FX, SEL and PUNCH let go at once");
        usb.config = 1;
        frames(3);
        midi_in_q[mi_w % MQ] = 0x10u | 0xBu | 0xB0u << 8 | 102u << 16 | 127u << 24;   /* FX by TRS (cable 1) */
        mi_w++;
        midi(0xB0u, 103u, 127u);                         /* SEL by USB */
        frames(5);
        usb.config = 0;
        frames(3);
        CHECK((remote_lbl & 3u) == 1u, "USB gone: what TRS holds stays held, what USB held let go (%x; Auditor P2)",
              remote_lbl & 3u);
        midi_in_q[mi_w % MQ] = 0x10u | 0xBu | 0xB0u << 8 | 102u << 16;
        mi_w++;
        frames(5);
        CHECK(!(remote_lbl & 3u), "TRS: its let-go comes");
        usb.config = c0;
        midi(0xB0u, 108u, 127u);
        for (i = 0; i < 220u; i++)
            frames(1);
        midi(0xB0u, 108u, 0u);
        frames(5);
        CHECK(!lnp_show, "back to rehearsal");
    }

    /* the two channels (Jim 2026-12-05): PLAY's notes the selected track; the others nobody's; MULTI: each track its
     * own channel too, PLAY's still the selected one (T1 on PLAY's channel: not T1's) */
    {
        uint32_t k;
        song.playing = 0;
        song.sel = 1;
        note(0, 60, 1);
        CHECK(held_on(1) && !held_on(0), "PLAY 1: a note plays the selected track (T2)");
        note(0, 60, 0);
        note(1, 62, 1);
        note(15, 64, 1);
        CHECK(!held_on(0) && !held_on(1) && !held_on(2), "MULTI OFF: channels 2 and 16 nobody's");
        note(1, 62, 0), note(15, 64, 0);
        lnp_multi = 1, lnp_rmt_sync();
        CHECK(song.g[G_ROUTE] == 0 && song.g[G_CHOTH] == 1, "MULTI: SLOOP's IN = NOTES, OTHER OFF");
        note(1, 62, 1);
        CHECK(held_on(1) == 1u, "MULTI: channel 2, T2's own");
        song.sel = 2;
        note(0, 60, 1);
        CHECK(held_on(2) && !held_on(0), "MULTI: PLAY's channel 1 the selected (T3), not T1 (CH1 = 1)");
        note(15, 64, 1);
        for (k = 0; k < NPART; k++)
            CHECK(held_on(k) <= 1u, "MULTI: channel 16 nobody's (%u: %u)", (unsigned)k, (unsigned)held_on(k));
        note(1, 62, 0), note(0, 60, 0), note(15, 64, 0);
        audio_blocks(200);
        lnp_multi = 0, lnp_rmt_sync();
        song.sel = 0;
        /* TRACK CH: PLAY's, CTRL's and PEDAL's channels skipped; CTRL on 5 */
        lnp_rctl = 6, lnp_pedset = 8u, lnp_rmt_sync();   /* (CTRL 5, PEDAL 7) */
        song.g[G_CH2] = 4;
        lnp_knob_tch(1, 1);
        CHECK(song.g[G_CH2] == 6, "TRACK CH: 4 -> 6, 5 (CTRL's) skipped (%d)", song.g[G_CH2]);
        lnp_knob_tch(1, 1);
        CHECK(song.g[G_CH2] == 8, "TRACK CH: 6 -> 8, 7 (PEDAL's) skipped (%d)", song.g[G_CH2]);
        song.g[G_CH2] = 2;
        song.g[G_CH1] = 3;                               /* (Jim J5) T1 may go back to its factory 1, PLAY's */
        lnp_knob_tch(0, -1);
        lnp_knob_tch(0, -1);
        CHECK(lnp_pch == 1u && song.g[G_CH1] == 1, "TRACK CH: T1 3 -> 1, its factory channel, PLAY's (%d)", song.g[G_CH1]);
        song.g[G_CH2] = 3;
        lnp_knob_tch(1, -1);
        CHECK(song.g[G_CH2] == 2, "TRACK CH: T2 3 -> 2 (%d)", song.g[G_CH2]);
        lnp_knob_tch(1, -1);
        CHECK(song.g[G_CH2] == 0, "TRACK CH: T2 2 -> OFF, PLAY's 1 skipped (not its factory one) (%d)", song.g[G_CH2]);
        song.g[G_CH2] = 2;
        note(4, 60, 1);
        CHECK(!held_on(0) && !held_on(1) && !held_on(2), "CTRL 5: a note there not mapped: nothing");
        note(4, 60, 0);
        /* PC: the PEDAL channel's only, ON: a song; else nothing */
        lnp_mpc_off = 1;
        {
            uint32_t pc0 = pc_req[0];
            midi(0xC0u, 3u, 0u);
            midi(0xC6u, 3u, 0u);
            frames(3);
            CHECK(pc_req[0] == pc0, "PC OFF: nothing on PLAY's or PEDAL's channel");
        }
        lnp_rctl = 1, lnp_pedset = 1u, lnp_rmt_sync();
    }

    /* LEARN on GLO > REMOTE: PLAY = NOTE 36 on channel 10 */
    lnp_open_graph(GR_LRMT);
    frames(2);
    CHECK(cur_page()->graph == GR_LRMT, "GLO > REMOTE open");
    {                                                    /* the list follows KNOB 1 (Jim 2026-12-05: CTRL changed, the */
        uint32_t g0 = graph_signature(), g1, g2;         /* list stayed): its graph redrawn */
        lnp_knob(GR_LRMT, 0, 10);
        g1 = graph_signature();
        lnp_rch[10] = 5u;
        g2 = graph_signature();
        lnp_rch[10] = 0u;
        CHECK(g1 != g0 && g2 != g1, "REMOTE's list redrawn when KNOB 1 picks a control or a channel changes");
        lnp_open_graph(GR_LPED);
        frames(1);
        g0 = graph_signature();
        lnp_ped[0] ^= 1u;
        g1 = graph_signature();
        lnp_ped[0] ^= 1u;
        CHECK(g1 != g0, "MIDI 4's list redrawn when a pedal's code changes");
        lnp_open_graph(GR_LRMT);
        frames(2);
    }
    CHECK(lnp_rsel == 10u, "CTRL: PLAY");
    lnp_knob(GR_LRMT, 3, 1);
    CHECK(lnp_rlrn == 1u, "LEARN on");
    midi(0x99u, 36u, 100u);
    midi(0x89u, 36u, 0u);
    frames(2);
    CHECK(lnp_rc[10] == 112u && lnp_rpend && strstr(ui.msg, "PLAYS"), "LEARN NOTE 36 / 10: a note that plays, asks (%s)",
          ui.msg);
    lnp_act_run = 1;
    lnp_knob(GR_LRMT, 3, 1);                             /* SAVE again: taken */
    lnp_act_run = 0;
    CHECK(lnp_rc[10] == 128u + 36u && lnp_rch[10] == 10u && !lnp_rlrn, "LEARN: PLAY = NOTE 36 / 10 (%u %u)",
          lnp_rc[10], lnp_rch[10]);
    lnp_knob(GR_LRMT, 0, 1);                             /* REC: CC 7 (VOLUME) asks; CC 64 never; NOTE 36 / 10: PLAY's */
    lnp_knob(GR_LRMT, 3, 1);
    midi(0xB0u, 64u, 127u);
    frames(2);
    CHECK(lnp_rc[11] == 113u && strstr(ui.msg, "NOT ALLOWED"), "LEARN CC 64: not allowed (%s)", ui.msg);
    lnp_knob(GR_LRMT, 3, 1);
    midi(0x99u, 36u, 100u);
    frames(2);
    CHECK(lnp_rc[11] == 113u && strstr(ui.msg, "USED BY PLAY"), "LEARN NOTE 36 / 10: used by PLAY (%s)", ui.msg);
    lnp_knob(GR_LRMT, 3, 1);
    midi(0xB0u, 7u, 100u);
    frames(2);
    CHECK(lnp_rc[11] == 113u && lnp_rpend && strstr(ui.msg, "STANDARD"), "LEARN CC 7: asks (%s)", ui.msg);
    lnp_act_run = 1;
    lnp_knob(GR_LRMT, 3, 1);                             /* SAVE again: taken */
    lnp_act_run = 0;
    CHECK(lnp_rc[11] == 7u && lnp_rch[11] == 0u, "LEARN CC 7: taken after SAVE (on CONTROL's channel: SAME)");
    {                                                    /* QA C10-2: a pedal's CC on the same channel, LEARN waiting: */
        uint8_t c0 = lnp_cur;                            /* its name, and the pedal's action not done */
        lnp_knob(GR_LRMT, 3, 1);
        midi(0xB0u, 21u, 127u);
        midi(0xB0u, 21u, 0u);
        frames(2);
        CHECK(lnp_rc[11] == 7u && lnp_cur == c0 && strstr(ui.msg, "USED BY PEDAL BANK+"), "LEARN CC 21: used by the "
              "pedal's BANK+ (2.1, was SONG+), not done (%s)", ui.msg);
        lnp_rlrn = 0;
    }
    {                                                    /* QA C10-1: CODE past the codes taken (and the reserved) */
        uint32_t r0 = lnp_rsel, c0 = lnp_rc[1];
        knob_accel_off = 1;
        lnp_rsel = 1u;                                   /* SEL, CC 103: the buttons' 104..111 (PLAY's 112: a NOTE now) */
        lnp_knob(GR_LRMT, 1, 1);
        CHECK(lnp_rc[1] == 112u, "CODE SEL +1: past ENV..SEQ's, CC 112 (%u)", lnp_rc[1]);
        lnp_knob(GR_LRMT, 1, 1);                         /* (REC's 113: CC 7 now, LEARN above) */
        CHECK(lnp_rc[1] == 113u, "CODE SEL +1: CC 113 (%u)", lnp_rc[1]);
        lnp_knob(GR_LRMT, 1, 1);                         /* 114..119 the buttons' and knobs', 120..127 reserved: N1 */
        CHECK(lnp_rc[1] == 0x81u, "CODE SEL +1: past what is taken and reserved, N1 (%02X)", lnp_rc[1]);
        lnp_knob(GR_LRMT, 1, -1);
        lnp_knob(GR_LRMT, 1, -2);
        CHECK(lnp_rc[1] == 103u, "CODE SEL -2: back, CC 103 (%u)", lnp_rc[1]);
        lnp_rc[1] = (uint8_t)c0, lnp_rsel = (uint8_t)r0;
        lnp_rmt_sync();
        knob_accel_off = 0;
    }
    go_home();
    frames(3);
    midi(0x99u, 36u, 100u);                              /* the pad plays and stops */
    midi(0x89u, 36u, 0u);
    frames(3);
    CHECK(song.playing || transport_req, "NOTE 36 on channel 10: PLAY");
    midi(0x99u, 36u, 100u);
    midi(0x89u, 36u, 0u);
    frames(3);
    CHECK(!song.playing, "NOTE 36 on channel 10 again: STOP");
    midi(0xB0u, 112u, 127u);                             /* (CC 112 is nobody's now) */
    midi(0xB0u, 112u, 0u);
    frames(3);
    CHECK(!song.playing && !transport_req, "CC 112: not PLAY any more");

    /* the keys as the FM-1's while the STAGE layer picks */
    {
        uint32_t w0 = lk_w;
        lnp_kb_pick = 1;                                 /* (the UI sets it each frame: the audio side's look, alone) */
        CHECK(lnp_on_rmt_msg(0x90u, 0u, 62u, 100u) && lnp_on_rmt_msg(0x80u, 0u, 62u, 0u), "a key: taken");
        CHECK(lk_w == w0 + 2u && (lk_q[w0 % LKQ] >> 8) == KB_GRID && ((lk_q[w0 % LKQ] >> 7) & 1u) &&
                  punch_key(lk_q[w0 % LKQ] & 31u) == 1,
              "a key of another keyboard: the STAGE's pick, by its place from C (D4: the second white key, part 2)");
        {                                                /* C4 part 1, C3 folded in too, C5 part 8, D6 the 16th; black */
            static const uint8_t N[6] = {60, 48, 72, 86, 61, 85};   /* C#4 the first black, C#6 the last */
            static const int8_t W[6] = {0, 0, 7, 15, -1, -1};
            uint32_t j;
            for (j = 0; j < 6u; j++) {
                uint32_t w1 = lk_w, k;
                lnp_on_rmt_msg(0x90u, 0u, N[j], 100u);
                lnp_on_rmt_msg(0x80u, 0u, N[j], 0u);
                k = lk_q[w1 % LKQ] & 31u;
                CHECK(lk_w == w1 + 2u && punch_key(k) == W[j] &&
                          (W[j] >= 0 || k == (j == 4u ? PUNCH_BLACK[0] : PUNCH_BLACK[10])),
                      "note %u: the FM-1's key %u", N[j], (unsigned)k);
            }
        }
        lnp_kb_pick = 0;
        lk_r = lk_w;
        /* a note-off follows its note-on, not the mode of then (Auditor R1: a note held as music while the STAGE
         * began to pick stopped as a key, and its voice sounded on) */
        w0 = lk_w;
        CHECK(!lnp_on_rmt_msg(0x90u, 0u, 64u, 100u), "a note as music");
        lnp_kb_pick = 1;
        CHECK(!lnp_on_rmt_msg(0x80u, 0u, 64u, 0u) && lk_w == w0, "its note-off while the STAGE picks: still music");
        CHECK(lnp_on_rmt_msg(0x90u, 0u, 65u, 100u), "a note as a key");
        lnp_kb_pick = 0;
        CHECK(lnp_on_rmt_msg(0x90u, 0u, 65u, 0u) && lk_w == w0 + 2u && !((lk_q[(w0 + 1u) % LKQ] >> 7) & 1u),
              "its note-off (velocity 0) after the STAGE: the key let go, not music");
        CHECK(!lnp_on_rmt_msg(0x80u, 0u, 65u, 0u), "then that note is music again");
        lk_r = lk_w;
    }
    {                                                    /* the same over the queue, with the voices (16 channels) */
        uint32_t c, k, n = 0;
        for (c = 0; c < 16u; c++)
            midi(0x90u | c, 60u, 100u);
        audio_blocks(8);
        lnp_kb_pick = 1;
        for (c = 0; c < 16u; c++) {
            uint32_t st = 0x80u | c;
            midi_in_q[mi_w % MQ] = (st >> 4) | st << 8 | 60u << 16;
            mi_w++;
            audio_blocks(1);
        }
        audio_blocks(2);
        lnp_kb_pick = 0;
        audio_blocks(4u * FS / CTL);
        frames(2);
        for (k = 0; k < NPART; k++)
            for (c = 0; c < NVOICE; c++)
                n += trk[k].v[c].active && trk[k].v[c].gate;
        CHECK(n == 0u, "no voice held after note-offs while the STAGE picked (%u)", (unsigned)n);
        lk_r = lk_w;
    }

    /* a knob's steps on a page that never reads them: held at +-512 (Auditor R3) */
    {
        uint32_t j;
        lnp_rmode = 1u;
        for (j = 0; j < 40u; j++)
            lnp_on_rmt_msg(0xB0u, 0u, 116u, 127u);
        CHECK(lnp_rsteps[3] == 512, "steps held at 512 (%d)", lnp_rsteps[3]);
        lnp_rsteps[3] = 0;
        lnp_rmode = 0u;
    }

    /* PC ON / OFF in rmt[54] bit 1; rsv[2] bit 7 is the AMBER identity's mark (Web Dev 2026-12-05: PC came on) */
    CHECK((lnp_set.rsv[2] & 0x80u) && lnp_mpc_off, "AMBER's mark set at boot, PC still OFF");
    lnp_set_save();
    lnp_boot();
    CHECK(lnp_mpc_off && !(lnp_setobj_xip->rmt[54] & 2u), "PC OFF after a power cycle");
    lnp_mpc_off = 0;
    lnp_set_save();
    lnp_boot();
    CHECK(!lnp_mpc_off && (lnp_setobj_xip->rmt[54] & 2u), "PC ON kept after a power cycle");
    lnp_mpc_off = 1;

    /* kept with the setlist: a power cycle; the editor's object of before keeps the map */
    lnp_set_save();
    memset((void *)lnp_rc, 0, sizeof lnp_rc);
    lnp_boot();
    CHECK(lnp_rc[10] == 128u + 36u && lnp_rch[10] == 10u && lnp_rc[11] == 7u, "the map after a power cycle");
    CHECK(lnp_setobj_len == sizeof(lnp_setobj_t) && lnp_setobj_xip->rmt[0] == LNP_RMT_OK, "stored: 3,828 B, rmt[] ok");
    {
        static lnp_setobj_t o;
        uint8_t a[700];
        uint32_t n = 0, pos, len = LNP_SETOBJ_V4, crc;
        memcpy(&o, lnp_setobj_xip, sizeof o);
        crc = st_crc32(&o, len);
        a[n++] = 0; a[n++] = 40;
        for (i = 0; i < 5; i++) a[n++] = (len >> (7 * i)) & 127u;
        for (i = 0; i < 5; i++) a[n++] = (crc >> (7 * i)) & 127u;
        ed(ED_BK_PUT, a, n);
        CHECK(rx_n >= 9 && rx_last[7] == 0u, "PUT 40 of 3,772 B: begun");
        for (pos = 0; pos < len; pos += 256) {
            uint32_t c = len - pos > 256 ? 256 : len - pos, m = 0, k, w = 0;
            const uint8_t *p = (const uint8_t *)&o + pos;
            a[m++] = 1; a[m++] = 40;
            for (i = 0; i < 5; i++) a[m++] = (pos >> (7 * i)) & 127u;
            for (k = 0; k < c; k += 7) {
                uint32_t q = c - k > 7 ? 7 : c - k, hb = 0, j;
                for (j = 0; j < q; j++) hb |= (uint32_t)(p[k + j] >> 7) << j;
                a[m++] = (uint8_t)hb;
                for (j = 0; j < q; j++) a[m++] = p[k + j] & 127u;
            }
            (void)w;
            ed(ED_BK_PUT, a, m);
        }
        a[0] = 2; a[1] = 40;
        ed(ED_BK_PUT, a, 2);
        CHECK(rx_n >= 9 && rx_last[7] == 0u && lnp_setobj_len == sizeof(lnp_setobj_t) && lnp_rc[10] == 128u + 36u &&
                  lnp_rch[10] == 10u,
              "PUT 40 of 3,772 B (an editor of before): taken, the remote's map kept (rc %u)", rx_last[7]);
    }

    {   /* 2.0, the coordinator 2026-12-17 on QA's MIDI 2.0 test: a generic controller plugged in as it comes */
        uint32_t a, k, v, n, n0, b0, c0;
        char w[28];
        lnp_rmt_get(0);
        for (a = 0; a < LNP_PA; a++)
            lnp_ped[a] = (uint8_t)(20u + a);
        lnp_ped[LNP_PA_DROP] = 85u, lnp_ped[LNP_PA_STOP] = LNP_PED_STOP0, lnp_ped[LNP_PA_MALL] = LNP_PED_OFF;
        lnp_ped_sync();
        lnp_rmt_sync();
        for (a = 0, n = 0; a < LNP_PA; a++)              /* M2 */
            for (k = 0; k < LNP_RC; k++)
                n += lnp_ped[a] != LNP_PED_OFF && lnp_ped[a] == lnp_rc[k] && lnp_mch == lnp_rc_ch(k);
        CHECK(!n && lnp_ped[LNP_PA_STOP] == 80u && lnp_mch == lnp_cch,
              "M2: the factory's pedal and remote share no code on their channel (%u), STOP > on CC 80", n);
        lnp_stage = 1;
        lnp_show = 0;
        frames(2);
        b0 = (uint32_t)song.g[G_BPM];
        fm1_ms += 3000;
        for (k = 0; k < 3u; k++)                         /* M1: a knob on TAP's CC 24 up and down, three times; */
            for (v = 0; v < 256u; v += 8u)               /* on PLAY's CC 112, quick */
                fm1_ms += 20, midi(0xB0u, 24u, v < 128u ? v : 255u - v);
        for (v = 0; v < 128u; v += 8u)
            fm1_ms += 10, midi(0xB0u, 112u, v);
        fm1_ms += 30, midi(0xB0u, 112u, 0u);
        frames(3);
        CHECK(song.g[G_BPM] == (int16_t)b0 && !song.playing && !transport_req,
              "M1: a knob turned on TAP's and on PLAY's CC: no tempo, no PLAY (%d, was %u; %u)", song.g[G_BPM], b0,
              song.playing);
        fm1_ms += 2500;
        for (k = 0; k < 4u; k++) {                       /* (a pedal there still: 127 / 0) */
            midi(0xB0u, 24u, 127u);
            fm1_ms += 20;
            midi(0xB0u, 24u, 0u);
            fm1_ms += 480;
        }
        frames(3);
        CHECK(song.g[G_BPM] >= 95 && song.g[G_BPM] <= 130 && song.g[G_BPM] != (int16_t)b0,
              "M1: a pedal on TAP every ~550 ms (the frames' time too): ~110 BPM (%d)", song.g[G_BPM]);
        song.g[G_BPM] = 100;
        fm1_ms += 2000;
        midi(0xB0u, 88u, 64u);                           /* M3: ALGORITHM over MIDI on STAGE, the tempo: first touch */
        for (k = 1; k <= 4u; k++)
            fm1_ms += 30, midi(0xB0u, 88u, 64u + 4u * k);
        frames(3);
        CHECK(song.g[G_BPM] == 116, "M3: a MIDI knob 16 values in 120 ms: 16 BPM, one a value (%d)", song.g[G_BPM]);
        lnp_drums_mute(0);
        audio_blocks(40);
        memset(pad_lit, 0, sizeof pad_lit);
        midi(0x99u, 38u, 110u);                          /* M5: MULTI OFF, channel 10: the drums */
        n = pad_lit[lane_of_note(38u)];
        CHECK(!lnp_multi && n, "M5: MULTI OFF, NOTE 38 on channel 10: the drums play (lanes %x)", n);
        n0 = 0;
        midi(0x89u, 38u, 0u);
#if LNP_AT
        c0 = song.sel % NTRK;
        perf_at[c0] = 0;
        midi(0xD0u, 100u, 0u);                           /* M6: a keyboard's pressure on PLAY's channel */
        CHECK(perf_at[c0] == 100u, "M6: channel pressure on PLAY's channel: the sound's (%u)", perf_at[c0]);
        midi(0xD0u, 0u, 0u);
#endif
        mo_capn = 0;                                     /* 6: the keys' MIDI OUT on PLAY's channel, any player */
        usb.config = 1;
        track_select(1);                                 /* (the chosen sound on player 2: its channel 2) */
        c0 = song.sel;
        CHECK(c0 == 1u && trk_midi_ch(c0) == 1u, "6: the keys on player 2, its channel 2 (%u, %u)", c0, trk_midi_ch(c0));
        key_down(5);
        audio_blocks(2);
        key_up(5);
        audio_blocks(2);
        for (k = 0, n = 0, v = 0; k < mo_capn && k < 64u; k++)
            if (((mo_cap[k] >> 8) & 0xE0u) == 0x80u)
                n++, v |= 1u << ((mo_cap[k] >> 8) & 15u);
        CHECK(n >= 2u && v == 1u, "6: the keys' notes on / off to MIDI OUT on PLAY's channel only (%u, channels %x)", n, v);
        fm1_ms += 2500;                                  /* 7: GLO 4's LAST IN */
        midi(0xB0u, 21u, 127u);
        midi(0xB0u, 21u, 0u);
        lnp_min_what(w);
        CHECK(!strcmp(w, "C21/1 > BANK+"), "7: LAST IN: %s", w);
        midi(0x99u, 40u, 90u);
        lnp_min_what(w);
        CHECK(!strcmp(w, "N40/10 > DRUMS"), "7: LAST IN: %s", w);
        midi(0x89u, 40u, 0u);
        lnp_mpc_off = 1;                                 /* (QA QW-V20-M3) a PC, PC off: nothing done, said so */
        midi(0xC0u | ((lnp_pch - 1u) & 15u), 5u, 0u);
        lnp_min_what(w);
        CHECK(strstr(w, "PC6/") == w && strstr(w, " > IGNORED"), "M3: LAST IN: a PC with PC off: %s", w);
        lnp_mpc_off = 0;
        lnp_stage = 0;
        open_page(GR_LPED);                              /* M7: the pedal's LEARN, the remote's rules */
        lnp_pact = LNP_PA_SONGU;
        lnp_plearn = 1;
        midi(0xB0u, 64u, 127u);
        CHECK(lnp_ped[LNP_PA_SONGU] == 21u && !strcmp(ui.msg, "RESERVED: NOT ALLOWED"), "M7: CC 64 refused (%u, %s)",
              lnp_ped[LNP_PA_SONGU], ui.msg);
        midi(0xB0u, 64u, 0u);
        lnp_plearn = 1;
        midi(0x90u, 72u, 100u);
        CHECK(lnp_ped[LNP_PA_SONGU] == 21u && lnp_ppend && strstr(ui.msg, "PLAYS:SAVE"),
              "M7: a note the keys play asks SAVE again (%s)", ui.msg);
        midi(0x80u, 72u, 0u);
        lnp_act_run = 1;
        lnp_knob(GR_LPED, 3, 1);
        lnp_act_run = 0;
        CHECK(lnp_ped[LNP_PA_SONGU] == 128u + 72u && !lnp_ppend, "M7: SAVE again: N72 taken (%u)", lnp_ped[LNP_PA_SONGU]);
        lnp_plearn = 1;
        midi(0xB0u, 112u, 127u);
        CHECK(lnp_ped[LNP_PA_SONGU] == 128u + 72u && !strcmp(ui.msg, "USED BY PLAY"), "M7: the remote's PLAY: (%s)",
              ui.msg);
        midi(0xB0u, 112u, 0u);
        lnp_plearn = 1;                                  /* (QA QW-V20-M1) LEARN armed, HOME to STAGE: let go */
        lnp_poll();
        CHECK(lnp_plearn, "M1: LEARN armed on MIDI 5");
        lnp_stage = 1;
        lnp_poll();
        CHECK(!lnp_plearn && !lnp_ppend, "M1: STAGE: LEARN let go (%u %u)", lnp_plearn, lnp_ppend);
        lnp_stage = 0;
        lnp_plearn = 0;
        lnp_ped[LNP_PA_SONGU] = 21u;
        lnp_ped_sync();
    }

    printf("lnp_rmt: %s\n", fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
