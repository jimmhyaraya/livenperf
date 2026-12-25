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
        edges_btn |= fm1_in.buttons & ~old;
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
    CHECK(fm1_remote_btn == 0u && cur_page()->fam == FAM_GLO, "BUTTONS GLO, at once let go: a press (page %u -> %u)",
          n, ui.page);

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
        CHECK(rx_last[k + 4 + 25] == 0xF7u, "STATE: the 25 channels, then the end");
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

    /* LOCK: everything let go; then rc 2 */
    T35(2, 1u << B_SCL);
    T35(4, 1u << 5);
    CHECK(T1(1) == 0u && !lnp_t_on && !lnp_t_bm && !fm1_in.notes && !lnp_dh_on, "LOCK: all let go, the hash off");
    CHECK(T1(5) == 2u, "after LOCK: rc 2");

    /* the 60 s: none, locked */
    unlock();
    T35(2, 1u << B_SCL);
    fm1_ms += 61000u;
    frames(1);
    CHECK(!lnp_t_on && !lnp_t_bm, "60 s without a command: locked, let go");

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
