/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: an SMK-37 controller heard by a unit (lnp_ctlh.c), the real firmware on the editor harness's RAM flash.
 * Built twice by run_tests.sh: with the pads' modes and the faders' table (LNP_PADS, LNP_FADERS: the VIBE) and without
 * (the FM-1 as it ships: the pads are its white keys). Channel 16 messages go in through usb.c (midi_in_event), its
 * SysEx through ed_service, what goes back is read from the SysEx ring frame by frame.
 *   1. no HELLO: channel 16 is not the controller's
 *   2. its HELLO: SMK CONTROLLER, ours back once (version 1, model 0), then PADS, BUTTONS, STATE, the five TEXT fields;
 *      its HELLO again: not answered (no ping-pong)
 *   3. a button (PLAY) as the panel's: the transport, PLAY lit in BUTTONS, STATE's PLAY flag
 *   4. a knob: steps to the page's (SELECT: the page; KNOB 1 on HOME: TEXT 5 its parameter and value)
 *   5. MASTER relative: ed_master, the message, TEXT 5 (2.4: VALUE before it, KNOB 1's too)
 *   6. < >: away from STAGE a page (SELECT -1)
 *   7. the pads: PLAY's note (LNP_PADS) or the white key F3 (keyboard_block), let go; CC 92 the pads' mode
 *   8. the faders (LNP_FADERS): A1 seen, then caught; the pedal down and up
 *   9. 5 s without HELLO: SMK CONTROLLER GONE, channel 16 nobody's again, the white keys let go
 *  10. the TRS jack's HELLO (midi_uart.c): hosted, nothing answered there */
#define LNP_ATUN 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_ctlh: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint8_t fr[64][80];                               /* the frames back, by arrival (F0 .. F7) */
static uint32_t frn[64], nfr, nby;
static uint8_t cur[80];
static uint32_t ncur;
static void drain(void)
{
    while (so_r != so_w) {
        uint32_t pkt = sx_out_q[so_r % SXQ], cin = pkt & 15u, k, nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        so_r++;
        for (k = 0; k < nb; k++) {
            uint8_t b = (uint8_t)(pkt >> (8u * (k + 1u)));
            if (b == 0xF0u)
                ncur = 0;
            if (ncur < sizeof cur)
                cur[ncur++] = b;
            if (b == 0xF7u && nfr < 64u) {
                memcpy(fr[nfr], cur, ncur), frn[nfr++] = ncur, nby += ncur;
            }
        }
    }
}
static void frames(uint32_t n)                          /* (the matrix's debounce as fm1_input.h: held over MIDI = closed) */
{
    while (n--) {
        uint32_t old = fm1_in.buttons;
        fm1_in.buttons = fm1_remote_btn;
        edges_btn |= fm1_in.buttons & ~old;
        ui_frame();
        lnp_poll();
        drain();
    }
}
static void clear(void) { nfr = 0, nby = 0; }
static int last(uint32_t cmd)                            /* the last frame of cmd back, -1 none */
{
    int i;
    for (i = (int)nfr - 1; i >= 0; i--)
        if (frn[i] >= 6u && fr[i][1] == 0x7Du && fr[i][2] == 0x4Cu && fr[i][3] == 0x50u && fr[i][4] == cmd)
            return i;
    return -1;
}
static int count(uint32_t cmd)
{
    uint32_t i;
    int n = 0;
    for (i = 0; i < nfr; i++)
        n += frn[i] >= 6u && fr[i][4] == cmd;
    return n;
}
static int text(uint32_t f, const char *want)            /* a TEXT f back, as want (0: any, not empty) */
{
    int i;
    for (i = (int)nfr - 1; i >= 0; i--)
        if (frn[i] >= 7u && fr[i][4] == 5u && fr[i][5] == f) {
            if (!want)
                return frn[i] > 7u;
            return frn[i] == 7u + strlen(want) && !memcmp(fr[i] + 6, want, strlen(want));
        }
    return 0;
}
static void m3(uint32_t st, uint32_t d1, uint32_t d2) { midi_in_event((st >> 4) | st << 8 | d1 << 16 | d2 << 24); }
static uint32_t hello_t;
static void hello(void)
{
    hello_t = fm1_ms;
    static const uint8_t H[] = {0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01};   /* (an SMK Pro's) */
    ed_inject(H, sizeof H);
    drain();
}
static void cc(uint32_t n, uint32_t v) { m3(0xBFu, n, v); }

int main(void)
{
    uint32_t i, p0;
    int f;
    harness_init();
    frames(3);
    /* 1 */
    CHECK(!lnp_ctlh_on && !lnp_ctlh_msg(0xB0u, 15u, 102u + B_PLAY, 127u), "no HELLO: channel 16 not taken");
    /* 2 */
    clear();
    hello();
    frames(1);
    CHECK(lnp_ctlh_on && !strcmp(ui.msg, "SMK CONTROLLER"), "HELLO: connected (%s)", ui.msg);
    lnp_msrc = 1;
    CHECK(lnp_ctlh_on == 1u && !lnp_ctlh_msg(0xB0u, 15u, 89u, 64u), "hosted by USB: channel 16 by TRS not taken");
    lnp_msrc = 0;
    frames(40);
    f = last(7u);
    CHECK(f >= 0 && frn[f] == 9u && fr[f][5] == 1u && fr[f][6] == 0u && fr[f][7] == 1u,
          "HELLO: ours back (version 1, model 0, 2.4 flags: relative knobs wanted, Auditor M-4)");
    CHECK(count(7u) == 1, "HELLO: once (%d)", count(7u));
    CHECK((f = last(2u)) >= 0 && frn[f] == 6u + 48u, "PADS: 16 colours back");
    CHECK((f = last(4u)) >= 0 && frn[f] == 6u + NB + 1u, "BUTTONS: 15 lights back");
    CHECK((f = last(6u)) >= 0 && frn[f] == 14u && ((uint32_t)fr[f][5] << 7 | fr[f][6]) == (uint32_t)song.g[G_BPM],
          "STATE: the BPM (%d)", song.g[G_BPM]);
    CHECK(text(2u, 0) && text(4u, 0) && text(1u, 0), "TEXT: the screen, the sound in the list (2.0), the sound");
    CHECK(!text(5u, 0), "TEXT 5: not before a control moves");
    for (i = 0; i < nfr; i++)
        CHECK(frn[i] <= 64u && fr[i][frn[i] - 1u] == 0xF7u, "a frame whole (%u bytes)", frn[i]);
    clear();
    hello();                                             /* (its reply to ours, or its every 2 s) */
    frames(5);
    CHECK(count(7u) == 0, "its HELLO again: not answered (%d)", count(7u));
    clear();
    frames(150);                                         /* (2.4 s: all again once, at most 30 a second) */
    CHECK(count(2u) >= 1 && count(4u) >= 1 && count(6u) >= 1, "every 2 s: all again");
    CHECK(nfr <= 150u * 16u * 30u / 1000u + 2u, "at most 30 a second (%u in 2.4 s)", nfr);
    hello();
    /* 3 */
    CHECK(!song.playing, "stopped");
    cc(102u + B_PLAY, 127u);
    frames(2);
    cc(102u + B_PLAY, 0u);
    clear();
    frames(60);                                          /* (a second: PLAY's light goes with the beat) */
    CHECK(song.playing, "PLAY over channel 16: playing");
    {                                                    /* (BUTTONS from ui_leds' picture: the harness has no LED map,
                                                          * so PLAY's place is given here) */
        uint8_t nl[LED_BUF] = {0}, dl[LED_BUF] = {0}, bl[LED_BUF] = {0}, q = led_pos[panel.btn[B_PLAY]], pl = lnp_pled;
        lnp_pled = 0;                                    /* (a light as ui_leds drew it; the beat's below) */
        led_pos[panel.btn[B_PLAY]] = 3u << 3 | 2u;
        nl[3] = 4u;
        lnp_ctlh_leds(nl, dl, bl);
        f = lnp_ctlh_lvl[B_PLAY] == 3u;
        nl[3] = 0, dl[3] = 4u;
        lnp_ctlh_leds(nl, dl, bl);
        f &= lnp_ctlh_lvl[B_PLAY] == 2u;
        dl[3] = 0, bl[3] = 4u;
        lnp_ctlh_leds(nl, dl, bl);
        f &= lnp_ctlh_lvl[B_PLAY] == 1u;
        bl[3] = 0;
        lnp_ctlh_leds(nl, dl, bl);
        f &= lnp_ctlh_lvl[B_PLAY] == 0u;
        led_pos[panel.btn[B_PLAY]] = q;
        CHECK(f, "BUTTONS: PLAY's three levels and off");
        lnp_pled = 2u;                                   /* (the beat, between two samples: a level that holds) */
        lnp_ctlh_leds(nl, dl, bl);
        f = lnp_ctlh_lvl[B_PLAY] == 4u;
        song.playing = 0, lnp_pled = 3u;
        lnp_ctlh_leds(nl, dl, bl);
        f &= lnp_ctlh_lvl[B_PLAY] == 4u;
        song.playing = 1;
        lnp_pled = pl;
        CHECK(f, "BUTTONS: PLAY with the beat: the SMK's even blink, playing or stopped");
    }
    f = last(6u);
    CHECK(f >= 0 && (fr[f][10] & 1u), "STATE: PLAY");
    cc(102u + B_PLAY, 127u);
    frames(2);
    cc(102u + B_PLAY, 0u);
    frames(6);
    CHECK(!song.playing, "PLAY again: stopped");
    /* 4 */
    lnp_stage = 0, lnp_show = 0;
    ui.home = 1;
    frames(3);
    clear();
    cc(116u, 3u);                                        /* (KNOB 1 +3) */
    frames(4);
    CHECK(text(5u, 0), "KNOB 1 on HOME: TEXT 5 its parameter");
    {                                                    /* (2.4) VALUE before it: KNOB 1 = id 4, its label, in range */
        int16_t *vp = 0;
        const param_desc_t *d = home_param(0, &vp);
        f = last(10u);
        CHECK(f >= 0 && fr[f][5] == 4u && d && d->label && !strncmp((const char *)fr[f] + 8, d->label, strlen(d->label)) &&
              fr[f][8 + strlen(d->label)] == '|' && last(10u) < last(5u),
              "KNOB 1: VALUE, id 4, \"%s|...\", before TEXT 5", d && d->label ? d->label : "?");
        CHECK(f >= 0 && vp && fr[f][6] == (uint8_t)((*vp - d->min) * 127 / (d->max - d->min)) && fr[f][7] == (d->min < 0 && d->max > 0),
              "KNOB 1: VALUE in its range (%u)", f >= 0 ? fr[f][6] : 0);
        CHECK(count(10u) == 1, "VALUE once for one turn (%d)", count(10u));
    }
    ui.home = 0;
    frames(2);
    p0 = ui.page;
    cc(86u, 1u);                                         /* (PAGES +1: SELECT) */
    frames(3);
    CHECK(ui.page != p0, "PAGES +1: another page (%u)", ui.page);
    /* 5 */
    ed_master = 0;
    clear();
    cc(89u, 127u);                                       /* (MASTER -1) */
    frames(3);
    CHECK(ed_master != 0u && !strncmp(ui.msg, "MASTER ", 7), "MASTER: the level the controller's (%u, %s)", ed_master,
          ui.msg);
    CHECK(text(5u, 0), "MASTER: TEXT 5");
    f = last(10u);
    CHECK(f >= 0 && fr[f][5] == 0u && fr[f][7] == 0u && !strncmp((const char *)fr[f] + 8, "MASTER|", 7) &&
          !strncmp((const char *)fr[f] + 15, ui.msg + 7, strlen(ui.msg + 7)), "MASTER: VALUE, id 0, \"MASTER|n%%\"");
    /* 6 */
    p0 = ui.page;
    cc(90u, 127u), cc(90u, 0u);
    frames(3);
    CHECK(ui.page != p0, "< away from STAGE: a page (%u -> %u)", p0, ui.page);
    /* 7 */
#if LNP_PADS
    lnp_smk_play = 1;
    ui.home = 1;
    song.sel = 0;
    frames(3);
    m3(0x9Fu, 36u, 100u);
    frames(1);
    CHECK(lnp_pp_note[8] != 0u, "pad 0 in PLAY: a note");
    m3(0xAFu, 36u, 90u);
    frames(1);
    CHECK(lnp_pp_v[8] == 90u, "pad 0's pressure (%u)", lnp_pp_v[8]);
    m3(0x8Fu, 36u, 0u);
    frames(1);
    CHECK(lnp_pp_note[8] == 0u, "pad 0 let go");
    lnp_smk_play = 0;
    frames(2);
#endif
    m3(0x9Fu, 36u, 100u);
    frames(1);
    CHECK((lnp_ctlh_kb & 1u) && (kb_prev & 1u), "pad 0, no mode: the white key F3 down (%x)", lnp_ctlh_kb);
    m3(0x8Fu, 36u, 0u);
    frames(1);
    CHECK(!(lnp_ctlh_kb & 1u) && !(kb_prev & 1u), "pad 0 let go: F3 up");
#if LNP_PADS
    p0 = lnp_smk_play;
    cc(92u, 127u), cc(92u, 0u);
    frames(2);
    CHECK(lnp_smk_play == (p0 + 1u) % LNP_PADS_N, "CC 92: the pads' next mode (%u)", lnp_smk_play);
    lnp_smk_play = 0;
#endif
    /* 8 */
#if LNP_FADERS
    cc(41u, 10u);
    frames(2);
    CHECK(lnp_fknown & 1u, "A1: seen");
#endif
    lnp_ctlh_pdn = 0;
    cc(23u, 127u);
    frames(2);
    CHECK(lnp_ctlh_pdn, "the pedal down");
    cc(23u, 0u);
    frames(2);
    CHECK(!lnp_ctlh_pdn, "the pedal up");
    /* 9 */
    m3(0x9Fu, 36u, 100u);
    frames(1);
    for (i = 0; i < 400u && lnp_ctlh_on; i++)
        frames(1);
    CHECK(!lnp_ctlh_on && !strcmp(ui.msg, "SMK CONTROLLER GONE"), "5 s without HELLO: gone (%u frames, %s)", i, ui.msg);
    CHECK(fm1_ms - hello_t >= LNP_CH_HOST, "not before 5 s (%u ms)", fm1_ms - hello_t);
    frames(1);
    CHECK(!lnp_ctlh_kb && !(kb_prev & 1u), "gone: the white key it held let go");
    CHECK(!lnp_ctlh_msg(0xB0u, 15u, 102u + B_PLAY, 127u), "gone: channel 16 not taken");
    /* 10 */
    clear();
    {
        static const uint8_t T[] = {0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x02, 0xF7};
        for (i = 0; i < sizeof T; i++)
            um_byte(T[i]);
    }
    frames(2);
    CHECK(lnp_ctlh_on, "the TRS jack's HELLO: hosted");
    CHECK(count(7u) == 0, "the TRS jack's HELLO: nothing answered");
    lnp_msrc = 0;                                        /* (QA, 16-dic: channel 16 only from the input of the HELLO) */
    CHECK(lnp_ctlh_on == 2u && !lnp_ctlh_msg(0xB0u, 15u, 89u, 64u), "hosted by TRS: channel 16 by USB not taken");
    lnp_msrc = 1;
    CHECK(lnp_ctlh_msg(0xB0u, 15u, 89u, 64u), "hosted by TRS: channel 16 by TRS taken");
    lnp_msrc = 0;
    {
        static const uint8_t X[] = {0xF0, 0x7D, 0x4C, 0x50, 0x06, 0x01, 0x02, 0xF7};
        uint32_t t = lnp_um_hello;                     /* (a count) */
        for (i = 0; i < sizeof X; i++)
            um_byte(X[i]);
        CHECK(lnp_um_hello == t, "another SysEx on the jack: not a HELLO");
    }
    {                                                    /* (2.4, QA M1-R) STAGE's KNOB 4, one step: its message's VALUE
                                                          * with words, none after it without (it showed "0%") */
        uint8_t st0 = lnp_stage;
        int g;
        lnp_stage = 1;
        frames(3);
        fm1_ms += 2000u;
        hello();
        frames(2);
        clear();
        cc(119u, 1u);
        frames(3);
        g = last(10u);
        CHECK(g >= 0 && fr[g][5] == 7u && fr[g][8 + 5] == '|' && fr[g][8 + 6] && fr[g][8 + 6] != 0xF7u,
              "STAGE KNOB 4: VALUE \"PUNCH|words\" (%d)", g);
        f = count(10u);
        for (i = 0; i < 20u; i++)
            fm1_ms += 50u, frames(1);
        hello();
        CHECK(count(10u) == f, "STAGE KNOB 4: no VALUE without words after it (%d -> %d)", f, count(10u));
        lnp_stage = st0;
        frames(2);
    }
    if (fails)
        return 1;
    printf("lnp_ctlh: ok (%s)\n", LNP_PADS ? "pads, faders" : "the white keys");
    return 0;
}
