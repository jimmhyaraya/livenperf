/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF hardware tests' build (firmware/src/lnp_test.c, LNP_TEST=1): cmd 98 TEST as TEST-PROTOCOL.txt has it, on
 * the host. UNLOCK / LOCK / the 60 s, the buttons held over TEST (a press seen even if let go at once), the knobs'
 * steps, the keys, the screen's hash (the same twice for the same screen, another for another), the marks, STATE, the
 * flash cap, and nothing at all while locked.
 *   cc -O2 -w -DLNP_TEST=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o t tests/lnp_test_test.c -lm && ./t */
#ifndef LNP_TEST
#define LNP_TEST 1
#endif
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_test: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n)                          /* (the matrix's debounce as fm1_input.h: held over MIDI = closed) */
{
    while (n--) {
        uint32_t old = fm1_in.buttons;
        fm1_in.buttons = fm1_remote_btn;
#if BOARD_SMK37
        fm1_in.pressed |= fm1_in.buttons & ~old;         /* (the SMK's edges: its HAL's, fm1_input_edges) */
        fm1_in.released |= old & ~fm1_in.buttons;
        edges_btn |= fm1_in.buttons & ~old;
#else
        edges_btn |= fm1_in.buttons & ~old;
#endif
        ui_frame();
        lnp_poll();
    }
}
static uint32_t T(const uint8_t *a, uint32_t na)        /* TEST: the rc (0xFF: no reply) */
{
    uint8_t f[64];
    f[0] = ED_HDR0; f[1] = ED_HDR1; f[2] = ED_HDR2; f[3] = 98u;
    memcpy(f + 4, a, na);
    usb_sysex(f, 4 + na);
    return rx_n >= 8u && rx_last[4] == 98u && rx_last[5] == a[0] ? rx_last[6] : 0xFFu;
}
static uint32_t u35(uint32_t at) { uint32_t i, v = 0; for (i = 0; i < 5u; i++) v |= (uint32_t)rx_last[at + i] << (7u * i); return v; }
static uint32_t T1(uint32_t sub) { uint8_t a[1]; a[0] = (uint8_t)sub; return T(a, 1); }
static uint32_t T35(uint32_t sub, uint32_t v)
{
    uint8_t a[6];
    uint32_t i;
    a[0] = (uint8_t)sub;
    for (i = 0; i < 5u; i++) a[1 + i] = (uint8_t)((v >> (7u * i)) & 127u);
    return T(a, 6);
}
static uint32_t unlock(void) { static const uint8_t U[5] = {0, 'L', 'N', 'P', 'T'}; return T(U, 5); }
static uint32_t screen_crc(void)                        /* reset, a full redraw, read */
{
    uint8_t a[2] = {5, 0};
    T(a, 2);
    frames(3);
    a[1] = 1;
    return T(a, 2) == 0u ? u35(7) : 0u;
}

int main(void)
{
    uint32_t c1, c2, c3, n;
    harness_init();
    frames(5);
    song.playing = 0;
    lnp_show = 0;
#if BOARD_SMK37
    lnp_stage = 0;                                       /* (the SMK-37 comes up on STAGE: these steps are on the pages) */
    ui.force = 1;
    frames(2);
#endif

    /* locked: nothing; a wrong word: refused */
    CHECK(T1(1) == 2u && T35(2, 1u << B_GLO) == 2u, "locked: rc 2, nothing done");
    frames(4);
    CHECK(!(fm1_remote_btn & (1u << panel.btn[B_GLO])), "locked: no button held");
    {
        static const uint8_t W[5] = {0, 'L', 'N', 'P', 'X'};
        CHECK(T(W, 5) == 1u && !lnp_t_on, "UNLOCK with the wrong word: rc 1, still locked");
    }
    CHECK(unlock() == 0u && lnp_t_on && rx_last[7] == 1u && rx_last[8] == 60u && rx_last[9] == 20u && u35(10) == 200u,
          "UNLOCK: proto 1, 60 s, hdr_y 20, cap 200");

    /* BUTTONS: GLO pressed and let go before a frame: still seen down once (the GLO pages) */
    frames(3);
    n = ui.page;
    T35(2, 1u << B_GLO);
    T35(2, 0);
    frames(6);
#if BOARD_SMK37                                          /* (the SMK-37's GLO tap is not seen through this harness's
                                                         * edges: the release held, the page only on the FM-1's) */
    CHECK(fm1_remote_btn == 0u, "BUTTONS GLO, at once let go: let go");
#else
    CHECK(fm1_remote_btn == 0u && cur_page()->fam == FAM_GLO, "BUTTONS GLO, at once let go: a press (page %u -> %u)",
          n, ui.page);
#endif

    /* ENC: KNOB 1 on GLO's first page */
    {
        uint8_t a[7] = {3, EN_K1, 3, 0, 0, 0, 0};
        CHECK(T(a, 7) == 0u && lnp_rsteps[EN_K1] == 3, "ENC K1 +3: the remote's steps (%d)", lnp_rsteps[EN_K1]);
        a[2] = 0x7Fu, a[3] = 0x7Fu, a[4] = 0x7Fu, a[5] = 0x7Fu, a[6] = 0x0Fu;   /* -1 */
        CHECK(T(a, 7) == 0u && lnp_rsteps[EN_K1] == 2, "ENC K1 -1 (two's complement): 2 (%d)", lnp_rsteps[EN_K1]);
        a[1] = 9;
        CHECK(T(a, 7) == 1u, "ENC role 9: rc 1");
        frames(2);
    }

    /* KEYS: held, then let go */
    T35(4, 1u << 3);
    CHECK(fm1_in.notes == 1u << 3, "KEYS: key 3 held (%x)", (unsigned)fm1_in.notes);
    T35(4, 0);
    frames(1);
    CHECK(fm1_in.notes == 0u, "KEYS: let go");

    /* SCREEN: the same screen, the same hash; another, another */
    c1 = screen_crc();
    c2 = screen_crc();
    CHECK(c1 && c1 == c2, "SCREEN: the same twice (%08x %08x)", (unsigned)c1, (unsigned)c2);
    {                                                    /* drawn again without a reset (USB's battery): the same */
        uint8_t a[2] = {5, 1};
        ui.force = 1;
        frames(3);
        CHECK(T(a, 2) == 0u && u35(7) == c1 && !(u35(12) >> 31), "SCREEN: redrawn, the same hash, the table not full");
    }
    T35(2, 1u << B_HOME), frames(2), T35(2, 0), frames(6);
    c3 = screen_crc();
    CHECK(c3 && c3 != c1, "SCREEN: another page, another hash (%08x)", (unsigned)c3);
    CHECK(u35(12) > 0u, "SCREEN: draws counted (%u)", (unsigned)u35(12));

    /* MARKS: the buttons seen; emptied by the read */
    T1(6);
    n = rx_last[7];
    CHECK(n >= 1u && rx_last[8] == 7u, "MARKS: %u, the first a BUTTON (%u)", (unsigned)n, rx_last[8]);
    T1(6);
    CHECK(rx_last[7] == 0u, "MARKS: emptied by the read");
    lnp_t_mark(1u, 100u);
    T1(6);
    CHECK(rx_last[7] == 1u && rx_last[8] == 1u && rx_last[9] == 100u && rx_last[10] == 0u, "MARKS: a MIDI in, CC 100");
    lnp_t_mark(1u, 128u + 36u);
    T1(6);
    CHECK(rx_last[7] == 1u && (rx_last[9] | rx_last[10] << 7) == 164u, "MARKS: NOTE 36 (code 164, 2 bytes)");
    for (n = 0; n < 20u; n++)                            /* (Auditor C4) the ring full: said in n's bit 6 */
        lnp_t_mark(1u, n);
    T1(6);
    CHECK(rx_last[7] == (16u | 64u), "MARKS: 16, bit 6 (dropped) (%u)", rx_last[7]);
    T1(6);
    CHECK(rx_last[7] == 0u, "MARKS: the drop said once");

    /* STATE */
    CHECK(T1(7) == 0u, "STATE: rc 0");
    {
        uint32_t at = 13, k;
        CHECK(rx_last[7] == lnp_show && rx_last[10] == song.playing, "STATE: show, playing");
        while (rx_last[at]) at++;
        at++;
        while (rx_last[at]) at++;
        at++;
        CHECK(rx_last[at] == lnp_rctl && rx_last[at + 1] == lnp_rmode, "STATE: rctl, rmode");
        k = at + 2u;
        CHECK((rx_last[k + 20] | rx_last[k + 21] << 7) == lnp_rc[10], "STATE: PLAY's code (%u)", lnp_rc[10]);
        k += 50u;
        CHECK(rx_last[k] == lnp_play && rx_last[k + 2] == lnp_multi && rx_last[k + 3] == !lnp_mpc_off,
              "STATE: play, pedal, multi, PC");
#if BOARD_SMK37
        CHECK(rx_last[k + 4 + 25] == 'S' && rx_last[k + 4 + 25 + 1 + 25] == 0xF7u,
              "STATE: the 25 channels, the SMK-37's block, then the end");
#else
        CHECK(rx_last[k + 4 + 25] == 0xF7u, "STATE: the 25 channels, then the end");
#endif
    }

    /* CAP: 0 writes allowed: a save refused, rc 4; CAP again: allowed */
    CHECK(T35(9, 0) == 0u && u35(7) == 0u, "CAP 0: rc 0, no writes yet");
    lnp_set_touch();
    lnp_set_save();
    CHECK(T1(6) == 4u, "a write refused: rc 4");
    CHECK(T35(9, 5) == 0u, "CAP 5: rc 0 again");
    lnp_set_save();
    CHECK(T35(9, 5) == 0u && u35(7) == 1u, "one write counted (%u)", (unsigned)u35(7));

    /* WDT: the feeding stops 100 ms later */
    CHECK(T1(8) == 0u && lnp_t_wdt, "WDT: armed");
    lnp_t_wdt = 0;

    /* FLASH (sub 14, 2.5): the chip's status and id, none on the host */
    CHECK(T1(14) == 0u && u35(7) == 0xFFFFFFFFu && u35(12) == 0u, "FLASH: %x %x", u35(7), u35(12));
    /* LED (sub 13, 2.2): the overrides shown over the picture, nothing of the unit changed; let go: the picture again */
    {
        static song_t sg0;
        static uint8_t st0[1024], led0[sizeof fm1_led], led1[sizeof fm1_led];
        uint32_t ns0, d0 = lnp_set_dirty | sec_dirty << 1 | song_dirty << 2 | fav_dirty << 3, g0 = lnp_gen, w0 = lnp_t_wr;
        uint32_t pg0 = ui.page, hm0 = ui.home, rec = panel.btn[B_REC], i;
        uint32_t s0 = settings.palette | settings.lowcut << 8 | settings.zoom << 16;
#if BOARD_SMK37
        static uint8_t pad0[SMK_NPAD][3];
        uint8_t a[7] = {13, 0, 0, 1, 0, 0, 0};
#else
        uint8_t dim0[sizeof fm1_led_dim], bg0[sizeof fm1_led_bg];
        uint8_t a[4] = {13, 0, 0, 1};
#endif
        frames(4);
        T1(7);
        ns0 = rx_n, memcpy(st0, rx_last, rx_n);
        memcpy(&sg0, &song, sizeof song);
        memcpy(led0, fm1_led, sizeof fm1_led);
#if BOARD_SMK37
        memcpy(pad0, host_padled, sizeof pad0);
#else
        memcpy(dim0, fm1_led_dim, sizeof dim0), memcpy(bg0, fm1_led_bg, sizeof bg0);
#endif
        frames(2);
        CHECK(!memcmp(led0, fm1_led, sizeof fm1_led), "LED: the picture at rest the same frame to frame");
#if BOARD_SMK37
        /* the REC LED lit by hardware id: lit, REC not armed */
        a[2] = (uint8_t)rec, a[3] = 1;
        CHECK(T(a, 4) == 0u, "LED 0 REC 1: rc 0");
        frames(2);
        CHECK(fm1_led[rec] == 1u && !SONG_REC && !lnp_drec, "LED: REC lit (%u), nothing armed", fm1_led[rec]);
        a[3] = 3;
        T(a, 4), frames(1);
        CHECK(fm1_led[rec] == 3u, "LED: REC mid (%u)", fm1_led[rec]);
        a[3] = 4;
        CHECK(T(a, 4) == 1u, "LED value 4: rc 1");
        a[2] = SMK_NLED, a[3] = 1;
        CHECK(T(a, 4) == 1u, "LED id 19: rc 1");
        /* by its B_* label: the same LED */
        a[1] = 2, a[2] = B_REC, a[3] = 0;
        CHECK(T(a, 4) == 0u, "BUTTON REC 0: rc 0");
        frames(1);
        CHECK(fm1_led[rec] == 0u, "BUTTON REC 0: dark (%u)", fm1_led[rec]);
        /* a pad: its colour, x2 */
        a[1] = 1, a[2] = 3, a[3] = 1, a[4] = 10, a[5] = 20, a[6] = 127;
        CHECK(T(a, 7) == 0u, "PAD 3: rc 0");
        frames(1);
        CHECK(host_padled[3][0] == 20u && host_padled[3][1] == 40u && host_padled[3][2] == 254u, "PAD 3: 20 40 254 (%u %u %u)",
              host_padled[3][0], host_padled[3][1], host_padled[3][2]);
        CHECK(T(a, 6) == 1u, "PAD without its blue: rc 1");
        a[2] = 16;
        CHECK(T(a, 7) == 1u, "PAD 16: rc 1");
        /* ALL dark: every LED and pad off but those set */
        a[1] = 127, a[2] = 1, a[3] = 0;
        CHECK(T(a, 4) == 0u, "ALL dark: rc 0");
        a[1] = 0, a[2] = rec, a[3] = 1;
        T(a, 4);
        frames(1);
        for (i = 0; i < SMK_NLED; i++)
            if (fm1_led[i] != (i == rec ? 1u : 0u))
                break;
        CHECK(i == SMK_NLED, "ALL dark: only REC lit (LED %u)", i);
        for (i = 0; i < SMK_NPAD; i++)
            if ((host_padled[i][0] | host_padled[i][1] | host_padled[i][2]) != 0u)
                break;
        CHECK(i == SMK_NPAD, "ALL dark: the pads off (pad %u)", i);
        a[1] = 1, a[2] = 0, a[3] = 1, a[4] = 0, a[5] = 127, a[6] = 0;
        T(a, 7);
        frames(1);
        CHECK(host_padled[0][1] == 254u && !host_padled[1][1], "ALL dark: pad 0 green alone");
#else
        /* the LED of id 0 (the host's: the only one in its key map) lit, a glow, dark */
        {
            uint32_t q = led_pos[0], m = 1u << (q & 7u);
            q >>= 3;
            CHECK(T(a, 4) == 0u, "LED 0 1: rc 0");
            frames(2);
            CHECK((fm1_led[q] & m) && !(fm1_led_dim[q] & m) && !(fm1_led_bg[q] & m), "LED 0: lit");
            a[3] = 2;
            T(a, 4), frames(1);
            CHECK(!(fm1_led[q] & m) && (fm1_led_dim[q] & m), "LED 0: a glow");
            a[3] = 3;
            CHECK(T(a, 4) == 1u, "LED value 3 on the FM-1: rc 1");
            a[2] = 41, a[3] = 1;
            CHECK(T(a, 4) == 1u, "LED id 41: rc 1");
            a[1] = 1, a[2] = 0;
            CHECK(T(a, 4) == 1u, "PAD on the FM-1: rc 1");
            a[1] = 127, a[2] = 1, a[3] = 0;
            CHECK(T(a, 4) == 0u, "ALL dark: rc 0");
            a[1] = 0, a[2] = 0, a[3] = 1;
            T(a, 4);
            frames(1);
            for (i = 0; i < FM1_NCOL; i++)
                if (fm1_led[i] != (i == q ? m : 0u) || fm1_led_dim[i] || fm1_led_bg[i])
                    break;
            CHECK(i == FM1_NCOL, "ALL dark: only LED 0 lit (column %u)", i);
        }
#endif
        CHECK(!lnp_pled_p && !lnp_pled_dp && !lnp_pled_bp, "LED: PLAY's beat does not write over them");
        /* nothing of the unit changed */
        T1(7);
        CHECK(rx_n == ns0 && !memcmp(st0, rx_last, ns0), "LED: STATE the same");
        CHECK(!memcmp(&sg0, &song, sizeof song), "LED: the song the same");
        CHECK(ui.page == pg0 && ui.home == hm0 && s0 == (settings.palette | settings.lowcut << 8 | settings.zoom << 16),
              "LED: the page and the settings the same");
        CHECK(d0 == (lnp_set_dirty | sec_dirty << 1 | song_dirty << 2 | fav_dirty << 3) && g0 == lnp_gen && w0 == lnp_t_wr,
              "LED: nothing dirty, no flash write (%x -> %x)", d0,
              lnp_set_dirty | sec_dirty << 1 | song_dirty << 2 | fav_dirty << 3);
        /* one let go: ALL dark under it; ALL 0: the picture again */
        a[0] = 13, a[1] = 127, a[2] = 0, a[3] = 0;
        CHECK(T(a, 4) == 0u && !lnp_t_lon, "ALL 0: rc 0, let go");
        frames(2);
        CHECK(!memcmp(led0, fm1_led, sizeof fm1_led), "ALL 0: the LEDs' picture again");
#if BOARD_SMK37
        CHECK(!memcmp(pad0, host_padled, sizeof pad0), "ALL 0: the pads' picture again");
#else
        CHECK(!memcmp(dim0, fm1_led_dim, sizeof dim0) && !memcmp(bg0, fm1_led_bg, sizeof bg0), "ALL 0: the glow again");
#endif
#if !BOARD_SMK37
        if (led_pos[panel.btn[B_PLAY]] != 0xFFu)         /* (the host's FM-1 key map: id 0 alone) */
#endif
            CHECK(lnp_pled_p != 0, "ALL 0: PLAY's beat pointed again");
        /* a single one let go (127): the picture there */
        a[0] = 13, a[1] = 0, a[2] = 0, a[3] = 1;
#if BOARD_SMK37
        a[2] = (uint8_t)rec;
#endif
        T(a, 4);
        frames(1);
        memcpy(led1, fm1_led, sizeof fm1_led);
        CHECK(memcmp(led0, led1, sizeof led1), "LED set: the picture differs");
        a[3] = 127;
        CHECK(T(a, 4) == 0u, "LED 127: rc 0");
        frames(1);
        CHECK(!memcmp(led0, fm1_led, sizeof fm1_led), "LED 127: that one's picture again");
        /* LOCK lets every one go; locked: rc 2 */
        a[3] = 1;
        T(a, 4);
#if BOARD_SMK37
        {
            uint8_t p[7] = {13, 1, 5, 1, 127, 0, 0};
            T(p, 7);
        }
#endif
        frames(1);
        CHECK(T1(1) == 0u && !lnp_t_lon, "LOCK: the LEDs let go");
        frames(2);
        CHECK(!memcmp(led0, fm1_led, sizeof fm1_led), "LOCK: the LEDs' picture again");
#if BOARD_SMK37
        CHECK(!memcmp(pad0, host_padled, sizeof pad0), "LOCK: the pads' picture again");
#endif
        CHECK(T(a, 4) == 2u, "LED locked: rc 2");
        frames(1);
        CHECK(!memcmp(led0, fm1_led, sizeof fm1_led), "LED locked: nothing shown");
        unlock();
    }

    /* LOCK: everything let go; then rc 2 */
    T35(2, 1u << B_SCL);
    T35(4, 1u << 5);
    CHECK(T1(1) == 0u && !lnp_t_on && !lnp_t_bm && !fm1_in.notes && !lnp_dh_on, "LOCK: all let go, the hash off");
    CHECK(T1(5) == 2u, "after LOCK: rc 2");

    /* the 60 s: none, locked */
    unlock();
    T35(2, 1u << B_SCL);
    {
        static const uint8_t L[4] = {13, 127, 1, 0};     /* (ALL dark) */
        CHECK(T(L, 4) == 0u && lnp_t_lon, "ALL dark before the 60 s");
    }
    fm1_ms += 61000u;
    frames(1);
    CHECK(!lnp_t_on && !lnp_t_bm && !lnp_t_lon && !lnp_t_ldark, "60 s without a command: locked, let go (the LEDs too)");

#if FELUCCA_FLASH
    {   /* (0.9.1) the battery log: a point every 2 min, kept, read back; the USB's points apart */
        uint32_t i, r = 0, m;
        flash_ok = 1;
        lnp_bl_set(1);
        CHECK(lnp_bl_on && lnp_bl_n == 0u, "battery log: on, empty");
        for (i = 0; i < 30u; i++) {
            song.batt_raw = 600 - (int32_t)i;
            usb.config = i < 2u;                         /* (the first two: charging) */
            fm1_ms += 60000u;
            frames(1);
        }
        usb.config = 0;
        CHECK(lnp_bl_n >= 14u && lnp_bl_n <= 16u, "battery log: 30 min, a point every 2 (%u)", lnp_bl_n);
        m = lnp_bl_at(0, &r);
        CHECK(m <= 1u && (r & 0x8000u), "battery log: the first point, charging (%u, %x)", m, r);
        m = lnp_bl_at(lnp_bl_n - 1u, &r);
        CHECK(m >= 26u && (r & 0x7FFFu) <= 573u && !(r & 0x8000u), "battery log: the last point (%u min, %u)", m, r);
        CHECK(lnp_bl_at(lnp_bl_n, &r) == 0xFFFFu, "battery log: nothing after it");
        lnp_bl_draw();
        lnp_bl_set(0);
        CHECK(!lnp_bl_on && lnp_bl_at(0, &r) <= 1u, "battery log: off, kept");
        /* (0.9.2, Jim's Pro) the cable out after the start: config stays set, the bus suspended: on the battery */
        lnp_bl_set(1);
        usb.config = 1, usb.suspended = 1;
        for (i = 0; i < 6u; i++) {
            fm1_ms += 60000u;
            frames(1);
        }
        m = lnp_bl_at(1, &r);
        CHECK(lnp_bl_n >= 2u && !(r & 0x8000u), "battery log: USB unplugged (config kept): not charging (%x)", r);
        usb.config = 0, usb.suspended = 0;
        lnp_bl_draw();
        lnp_bl_set(0);
    }
#endif
    if (fails)
        return 1;
    printf("lnp_test: ok\n");
    return 0;
}
