/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: an SMK-37 controller heard by a unit (lnp_ctlh.c), the real firmware on the editor harness's RAM flash.
 * Built twice by run_tests.sh: with the pads' modes and the faders' table (LNP_PADS, LNP_FADERS: the VIBE) and without
 * (the FM-1 as it ships: the pads are its white keys). Channel 16 messages go in through usb.c (midi_in_event), its
 * SysEx through ed_service, what goes back is read from the SysEx ring frame by frame.
 *   1. no HELLO: channel 16 is not the controller's
 *   2. its HELLO: SMK CONTROLLER, ours back once (version 1, model 0), then PADS, BUTTONS, STATE, the TEXT fields;
 *      its HELLO again: not answered (no ping-pong)
 *   3. a button (PLAY) as the panel's: the transport, PLAY lit in BUTTONS, STATE's PLAY flag
 *   4. a knob: steps to the page's (SELECT: the page; KNOB 1 on HOME: TEXT 5 its parameter and value)
 *   5. MASTER relative: ed_master, the message, TEXT 5 (2.4: VALUE before it, KNOB 1's too)
 *   6. < >: away from STAGE a page (SELECT -1)
 *   7. the pads: PLAY's note (LNP_PADS) or the white key F3 (keyboard_block), let go; CC 92 the pads' mode
 *   8. the faders (LNP_FADERS): A1 seen, then caught; the pedal down and up
 *   9. 5 s without HELLO: SMK CONTROLLER GONE, channel 16 nobody's again, the white keys let go
 *  10. the TRS jack's HELLO (midi_uart.c): hosted, nothing answered there
 *  11. (2.5, Port) another make (HELLO's model 3): CONTROLLER ON / GONE, by USB and by TRS
 *  12. (2.5) STATE's bit 5 NOT SAVED; TEXT 6 the bank cued, empty for none; the pace with one TEXT more
 *  13. (2.5, LNP_FADERS) CC 49..56: a level moved at once from where it is, its ends, VALUE; every step of MASTER and of a
 *      short range moves; OFF nothing, a CC slot from the last sent; a real fader after it is caught again */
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
static uint8_t hello_m = 1;                              /* (an SMK Pro's) */
static void hello(void)
{
    hello_t = fm1_ms;
    uint8_t H[] = {0x7D, 0x4C, 0x50, 0x07, 0x01, hello_m};
    ed_inject(H, sizeof H);
    drain();
}
static void cc(uint32_t n, uint32_t v) { m3(0xBFu, n, v); }

/* 11..13 (2.5, Port) */
static void trs(uint32_t model)
{
    uint8_t T[] = {0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, (uint8_t)model, 0xF7};
    uint32_t i;
    for (i = 0; i < sizeof T; i++)
        um_byte(T[i]);
}
static void gone(void)
{
    uint32_t i;
    for (i = 0; i < 400u && lnp_ctlh_on; i++)
        frames(1);
}
static void stay(uint32_t n)                             /* n frames, the controller there */
{
    while (n--) {
        if (fm1_ms - hello_t >= 1500u)
            hello();
        frames(1);
    }
}
#if LNP_FADERS
static int value(uint32_t id, uint32_t v, const char *t)   /* the last VALUE back */
{
    int f = last(10u);
    return f >= 0 && fr[f][5] == id && fr[f][6] == v && fr[f][7] == 0u && frn[f] == 9u + strlen(t) &&
           !memcmp(fr[f] + 8, t, strlen(t));
}
#endif
static void port25(void)
{
    int f;
    uint32_t i;
    gone();
    hello_m = 3;
    hello();
    frames(1);
    CHECK(lnp_ctlh_on == 1u && !strcmp(ui.msg, "CONTROLLER ON"), "another make: CONTROLLER ON (%s)", ui.msg);
    gone();
    CHECK(!lnp_ctlh_on && !strcmp(ui.msg, "CONTROLLER GONE"), "another make: CONTROLLER GONE (%s)", ui.msg);
    trs(2u);
    frames(1);
    CHECK(lnp_ctlh_on == 2u && !strcmp(ui.msg, "SMK CONTROLLER"), "TRS: an Elite: SMK CONTROLLER (%s)", ui.msg);
    gone();
    CHECK(!strcmp(ui.msg, "SMK CONTROLLER GONE"), "TRS: an Elite gone (%s)", ui.msg);
    trs(3u);
    frames(1);
    CHECK(lnp_ctlh_on == 2u && !strcmp(ui.msg, "CONTROLLER ON"), "TRS: another make: CONTROLLER ON (%s)", ui.msg);
    gone();
    CHECK(!strcmp(ui.msg, "CONTROLLER GONE"), "TRS: another make gone (%s)", ui.msg);
    /* 12 */
    hello();
    lnp_show = 0, lnp_stage = 1;
    stay(80);
    {
        int16_t b0;
        lnp_load_now(0);                                 /* (a bank as it is stored) */
        stay(20);
        b0 = trk[0].p[P_REV];
        clear(), stay(60);
        f = last(6u);
        CHECK(f >= 0 && !lnp_dirty() && !(fr[f][10] & 0x60u), "STATE: saved, bit 5 off");
        trk[0].p[P_REV] = (int16_t)(b0 ? b0 - 1 : 1);
        clear(), stay(60);
        f = last(6u);
        CHECK(f >= 0 && lnp_dirty() && (fr[f][10] & 0x60u) == 0x20u, "STATE: NOT SAVED, bit 5 on");
        lnp_show = 1;
        clear(), stay(60);
        f = last(6u);
        CHECK(f >= 0 && !(fr[f][10] & 0x20u) && fr[f][7] == 1u, "STATE: SHOW, no mark, as the unit's header");
        lnp_show = 0, trk[0].p[P_REV] = b0;
    }
    {
        char nm[21];
        uint32_t n;
        song.playing = 1;                                /* (a bank waits for STOP) */
        lnp_cue = 0, lnp_name(0, nm);
        clear(), stay(60);
        CHECK(nm[0] && text(6u, nm), "TEXT 6: the bank cued (%s)", nm);
        lnp_cue = LNP_NONE;
        clear(), stay(60);
        CHECK(text(6u, ""), "TEXT 6: none cued any more, empty");
        song.playing = 0;
        stay(130);
        clear();
        frames(1), hello(), i = fm1_ms;                  /* (the refresh: ten kinds, 33 ms and a frame each) */
        for (n = 0; n < 60u && !(count(2u) && count(4u) && count(6u) && count(5u) >= 6); n++)
            frames(1);
        CHECK(fm1_ms - i <= 10u * 48u + 16u, "a whole refresh in %u ms, TEXT 6 in it", fm1_ms - i);
        printf("lnp_ctlh: a whole refresh %u ms\n", fm1_ms - i);
    }
    /* 13 */
#if LNP_FADERS
    {
        track_t *t = &trk[song.sel % NTRK];
        const param_desc_t *pd;
        uint32_t k;
        lnp_stage = 0, ui.home = 1;
        for (i = 0; i < sizeof lnp_fad; i++)
            lnp_fad[i] = 0;                              /* (from the factory: A1 PRST LEVEL) */
        stay(100);
        t->p[P_LEVEL] = 40;
        clear();
        cc(49u, 1u), stay(4);
        CHECK(t->p[P_LEVEL] == 41, "CC 49 +1: PRST LEVEL 40 -> 41 at once (%d)", t->p[P_LEVEL]);
        CHECK(value(8u, 41u, "PRST LEVEL|32%") && text(5u, "PRST LEVEL 32%") && count(10u) == 1 && last(10u) < last(5u),
              "CC 49: VALUE, id 8, then TEXT 5, once (%d)", count(10u));
        cc(49u, 126u), cc(49u, 125u), stay(4);
        CHECK(t->p[P_LEVEL] == 36, "CC 49 -2 -3: 36 (%d)", t->p[P_LEVEL]);
        t->p[P_LEVEL] = 90;                              /* (another preset, say) */
        cc(49u, 5u), stay(4);
        CHECK(t->p[P_LEVEL] == 95, "from where it is now: 90 + 5 (%d)", t->p[P_LEVEL]);
        cc(49u, 63u), stay(4);
        CHECK(t->p[P_LEVEL] == 127 && value(8u, 127u, "PRST LEVEL|100%"), "its top: 127 (%d)", t->p[P_LEVEL]);
        clear(), cc(49u, 1u), stay(4);
        CHECK(t->p[P_LEVEL] == 127 && value(8u, 127u, "PRST LEVEL|100%"), "at its top: stays, said");
        cc(49u, 65u), cc(49u, 65u), cc(49u, 65u), stay(4);
        CHECK(t->p[P_LEVEL] == 0, "its bottom: 0 (%d)", t->p[P_LEVEL]);
        /* the real fader of that slot after it: where it was caught is not where the value is */
        t->p[P_LEVEL] = 60;
        cc(41u, 58u), stay(2), cc(41u, 60u), stay(2), cc(41u, 64u), stay(2);
        CHECK(t->p[P_LEVEL] == 64, "CC 41 caught (%d)", t->p[P_LEVEL]);
        cc(49u, 40u), stay(2);
        CHECK(t->p[P_LEVEL] == 104, "CC 49 +40 (%d)", t->p[P_LEVEL]);
        cc(41u, 70u), stay(2);
        CHECK(t->p[P_LEVEL] == 104, "CC 41 after it: caught again first, no jump (%d)", t->p[P_LEVEL]);
        cc(41u, 105u), stay(2);
        CHECK(t->p[P_LEVEL] == 105, "CC 41 past it: caught (%d)", t->p[P_LEVEL]);
        /* B1 FILTER */
        song.g[G_FILT] = 0;
        cc(53u, 127u), stay(4);
        CHECK(song.g[G_FILT] == -1 && value(12u, 63u, "FILTER|49%"), "CC 53 -1: FILTER -1 (%d)", song.g[G_FILT]);
        song.g[G_FILT] = 0;
        /* MASTER: every step moves it, both ways */
        lnp_fd_store(1, LNP_FD_MASTER, 0, 0);
        ed_master = 1;
        for (k = 0; k < 130u && ed_master < 127u; k++) {
            i = ed_master, cc(50u, 1u), stay(1);
            if (ed_master <= i)
                break;
        }
        CHECK(ed_master == 127u, "MASTER up a step at a time: to its top (%u)", ed_master);
        for (k = 0; k < 130u && ed_master > 1u; k++) {
            i = ed_master, cc(50u, 127u), stay(1);
            if (ed_master >= i)
                break;
        }
        CHECK(ed_master == 1u, "MASTER down a step at a time: to its bottom (%u)", ed_master);
        /* PARAM: each one a fader may drive, every step moves it, held in its range */
        for (i = 0; i < P_COUNT; i++) {
            int16_t v0;
            if (!lnp_fd_pok_id(i))
                continue;
            lnp_fd_store(2, LNP_FD_PARAM, 0, i);
            if (!(pd = lnp_fd_pdesc(2)))
                continue;
            v0 = t->p[i], t->p[i] = pd->min;
            for (k = 0; k < 200u && t->p[i] < pd->max; k++) {
                int16_t was = t->p[i];
                if (lnp_fader_rel(2, 1) < 0 || t->p[i] <= was)
                    break;
            }
            CHECK(t->p[i] == pd->max, "PARAM %u %s (%d..%d): up to its top (%d)", i, pd->label, pd->min, pd->max, t->p[i]);
            for (k = 0; k < 200u && t->p[i] > pd->min; k++) {
                int16_t was = t->p[i];
                if (lnp_fader_rel(2, -1) < 0 || t->p[i] >= was)
                    break;
            }
            CHECK(t->p[i] == pd->min, "PARAM %u %s: down to its bottom (%d)", i, pd->label, t->p[i]);
            t->p[i] = v0;
        }
        /* OFF: nothing, nothing said; a CC slot: on from the last value sent */
        lnp_fd_store(3, LNP_FD_OFF, 0, 0);
        stay(130), clear();
        cc(52u, 5u), stay(4);
        CHECK(count(10u) == 0 && !text(5u, 0), "OFF: nothing");
        lnp_fd_store(3, LNP_FD_CC, 0, 20), lnp_flast[3] = 50;
        cc(52u, 5u), stay(4);
        CHECK(lnp_flast[3] == 55u && value(11u, 55u, "CC 20|43%"), "a CC slot: 50 + 5 (%u)", lnp_flast[3]);
        /* SHOW: what it moved goes back when SHOW ends, as a fader's */
        lnp_show = 1, lnp_fsvn = 0, t->p[P_LEVEL] = 70;
        cc(49u, 9u), stay(2);
        CHECK(t->p[P_LEVEL] == 79, "SHOW: moved (%d)", t->p[P_LEVEL]);
        if (lnp_cur != LNP_NONE) {
            lnp_fsv_back();
            CHECK(t->p[P_LEVEL] == 70, "SHOW ends: back (%d)", t->p[P_LEVEL]);
        }
        lnp_show = 0;
        /* gone with steps on their way: not kept for the next controller */
        gone();
        CHECK(!lnp_ctlh_msg(0xB0u, 15u, 49u, 1u) && !lnp_ctlh_frl[0], "gone: CC 49 not taken");
    }
#else
    i = (uint32_t)TSEL->p[P_LEVEL];
    stay(130), clear();
    cc(49u, 5u), stay(4);
    CHECK((uint32_t)TSEL->p[P_LEVEL] == i && count(10u) == 0 && !text(5u, 0), "no faders here: CC 49 nothing");
#endif
}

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
    CHECK(f >= 0 && frn[f] == 9u && fr[f][5] == 1u && fr[f][6] == 0u && fr[f][7] == (LNP_FADERS ? 3u : 1u),
          "HELLO: ours back (version 1, model 0, 2.4 flags: relative knobs wanted, Auditor M-4; 2.5: CC 49..56 taken)");
    CHECK(count(7u) == 1, "HELLO: once (%d)", count(7u));
    CHECK((f = last(2u)) >= 0 && frn[f] == 6u + 48u, "PADS: 16 colours back");
    CHECK((f = last(4u)) >= 0 && frn[f] == 6u + NB + 1u, "BUTTONS: 15 lights back");
    CHECK((f = last(6u)) >= 0 && frn[f] == 14u && ((uint32_t)fr[f][5] << 7 | fr[f][6]) == (uint32_t)song.g[G_BPM],
          "STATE: the BPM (%d)", song.g[G_BPM]);
    CHECK(text(2u, 0) && text(4u, 0) && text(1u, 0), "TEXT: the screen, the sound in the list (2.0), the sound");
    CHECK(text(6u, ""), "(2.5) TEXT 6: no bank cued, empty, told");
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
    cc(86u, 1u);                                         /* (PRESET +1: the pages away from STAGE, as the SMK's K3: 2.7, Jim
                                                          * 2026-12-25, UX definicion-de-controles 4; 2.5: nothing) */
    frames(3);
    CHECK(ui.page != p0, "PRESET +1: another page (%u)", ui.page);
    p0 = ui.page;
    cc(87u, 1u);                                         /* (BANK +1: the pages there, as the SMK's K2) */
    frames(3);
    CHECK(ui.page != p0, "BANK +1: another page (%u)", ui.page);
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
    {                                                    /* (2.5) a step at a time: each one moves it, both ways */
        uint32_t k, n;
        ed_master = 1;
        for (k = 0; k < 130u && ed_master < 127u; k++) {
            n = ed_master, cc(89u, 1u), hello(), frames(1);
            if (ed_master <= n)
                break;
        }
        CHECK(ed_master == 127u, "MASTER up a step at a time: to its top (%u)", ed_master);
        for (k = 0; k < 130u && ed_master > 1u; k++) {
            n = ed_master, cc(89u, 127u), hello(), frames(1);
            if (ed_master >= n)
                break;
        }
        CHECK(ed_master == 1u, "MASTER down a step at a time: to its bottom (%u)", ed_master);
        ed_master = 64;
    }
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
    /* (2.5, Port) DRUMS > GRID: the pads in reading order, the top row (8..15) steps 1-8, the bottom 9-16; let go after
     * the page changed: the same key up. The controller's lights alike */
    {
        uint32_t t0 = song.sel, home0 = ui.home, pg0 = ui.page, gp, i, b;
        song.sel = TRK_DRUM, ui.home = 0;
        for (i = 0; i < NPAGES && !on_drum_page(); i++)
            ui.page = (uint8_t)i;
        drum_page = 0, gp = ui.page;
        frames(3);
        CHECK(grid_keys_on() && kb_grid, "GRID: the keys its steps");
        b = lnp_ctlh_kb;
        m3(0x9Fu, 36u + 8u, 100u);
        frames(1);
        CHECK((lnp_ctlh_kb ^ b) == 1u << LNP_CH_WHITE[0], "GRID: the top left pad is step 1 (%x)", lnp_ctlh_kb ^ b);
        song.sel = 0;                                    /* (off the GRID) */
        frames(2);
        CHECK(!kb_grid, "off the GRID");
        m3(0x8Fu, 36u + 8u, 0u);
        frames(1);
        CHECK(lnp_ctlh_kb == b, "GRID: let go after the page changed: the same key up (%x)", lnp_ctlh_kb);
        song.sel = TRK_DRUM, ui.page = (uint8_t)gp, ui.home = 0, drum_page = 0;
        frames(2);
        CHECK(kb_grid, "GRID again");
        m3(0x9Fu, 36u, 100u);
        frames(1);
        CHECK((lnp_ctlh_kb ^ b) == 1u << LNP_CH_WHITE[8], "GRID: the bottom left pad is step 9 (%x)", lnp_ctlh_kb ^ b);
        m3(0x8Fu, 36u, 0u);
        frames(2);
        {   /* (2.5.1, QA S25-07) a pad that bounces: its step once; let go and pressed inside one audio block: twice */
            uint32_t d, k;
            static const struct { uint8_t v, ms; } BNC[2][6] = {{{100, 8}, {0, 6}, {90, 40}, {0, 10}, {30, 8}, {0, 100}},
                                                               {{100, 120}, {0, 0}, {100, 100}, {0, 100}, {0, 0}, {0, 0}}};
            for (d = 0; d < 2u; d++) {
                uint32_t st = 0, w = 1u + d;
                fm1_ms += 200;
                for (k = 0; k < 6u; k++) {
                    uint32_t h = lk_w;
                    lnp_ctlh_pad(0, BNC[d][k].v);
                    if (BNC[d][k].ms)
                        keyboard_block(), fm1_ms += BNC[d][k].ms;
                    for (; h != lk_w; h++)
                        st += (lk_q[h % LKQ] >> 7) & 1u;
                }
                CHECK(st == w, "GRID, %s: the step %u times (%u)", d ? "end to end" : "a bouncing pad", w, st);
            }
            CHECK(lnp_ctlh_kb == b && !lnp_ctlh_hit, "GRID: all up");
        }
        frames(2);
        song.sel = (uint8_t)t0, ui.home = (uint8_t)home0, ui.page = (uint8_t)pg0;
        frames(3);
    }
    /* 8 */
#if LNP_FADERS
    cc(41u, 10u);
    frames(2);
    CHECK(lnp_fknown & 0x100u, "A1: seen");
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
    port25();
    if (fails)
        return 1;
    printf("lnp_ctlh: ok (%s)\n", LNP_PADS ? "pads, faders" : "the white keys");
    return 0;
}
