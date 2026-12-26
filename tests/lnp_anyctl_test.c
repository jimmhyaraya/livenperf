/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF: any controller's 16 pads and 8 faders on channel 16 (lnp_seq.c lnp_ctlh_any), and a keyboard's mod wheel
 * (CC 1), the real firmware on the editor harness. Built twice by run_tests.sh, as lnp_ctlh_test: with the pads' modes
 * and the faders' table, and without (the FM-1: the white keys, the faders' table as it comes).
 *   1. a pad on channel 16 and the same note on PLAY's channel, both held: the pad its key, the note a note; a panic
 *   2. the 8 faders; the board's own fader still on the same slot does not take it back
 *   3. channel 16 somebody's (PLAY, CONTROL, PEDAL, the drums', LEARN waiting): not the pads', not the faders'
 *   4. CC 1: the pitch moves both ways about the note's and is still with the wheel down; CC 121 */
#define LNP_ATUN 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_anyctl: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static int32_t al[CTL];
static void m3(uint32_t st, uint32_t d1, uint32_t d2) { midi_in_event((st >> 4) | st << 8 | d1 << 16 | d2 << 24); }
static void frames(uint32_t n)
{
    while (n--) {
        events_block(CTL);
        ui_frame();
        lnp_poll();
        fm1_ms += 16u;
    }
}
static uint32_t held(uint32_t note)                      /* voices held at that note, any track */
{
    uint32_t t, i, n = 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < NVOICE; i++)
            n += trk[t].v[i].active && trk[t].v[i].gate && trk[t].v[i].note == note;
    return n;
}
static uint32_t pads(void)                               /* what holds the pads, as a mask by pad */
{
    return lnp_ctlh_pd;
}
int main(void)
{
    uint32_t i, ok;
    harness_init();
    frames(4);
    CHECK(!lnp_ctlh_on, "no HELLO here");
    /* 1 */
    m3(0x90u, 36u, 100u), m3(0x9Fu, 36u, 100u), frames(1);
    CHECK(held(36u) == 1u, "PLAY's note 36 is a note (%u)", held(36u));
    CHECK(pads() == 1u, "channel 16's note 36 is pad 1 (%x)", pads());
#if !LNP_PADS
    CHECK(kb_prev & 1u, "pad 1 is the white key F3");
#endif
    m3(0x9Fu, 36u, 0u), frames(1);
    CHECK(held(36u) == 1u && !pads(), "the pad let go, the note stays");
    m3(0x80u, 36u, 0u), frames(1);
    CHECK(!held(36u), "the note let go");
    m3(0x9Fu, 51u, 100u), m3(0x9Fu, 40u, 100u), frames(1);
    CHECK(pads() == (1u << 15 | 1u << 4), "pads 5 and 16 (%x)", pads());
    m3(0xBFu, 123u, 0u), frames(1);
    CHECK(!pads() && !lnp_ctlh_kb, "ALL NOTES OFF: the pads let go");
    CHECK(!lnp_ctlh_msg(0x90u, 15u, 60u, 100u) && !lnp_ctlh_msg(0xB0u, 15u, 102u, 127u), "only the pads and the faders");
    /* 2 */
#if LNP_FADERS
    for (i = 0; i < 8u; i++) {
        int32_t a, b;
        uint32_t k;
        for (k = 0; k < 4u; k++)
            lnp_fader_in(i, 20u);                        /* (the board's own, still at 20) */
        a = lnp_fd_get(i);
        for (k = 0; k <= 127u; k += 3u)
            m3(0xBFu, 41u + i, k), frames(1), lnp_fader_in(i, 20u);
        m3(0xBFu, 41u + i, 90u), frames(1), lnp_fader_in(i, 20u);
        b = lnp_fd_get(i);
        CHECK(b >= 86 && b <= 92, "fader %u: from %d to 90 (%d)", i + 1u, a, b);
        frames(2), lnp_fader_in(i, 20u);
        CHECK(lnp_fd_get(i) == b, "the board's own, still, does not take slot %u back", i + 1u);
        for (k = 20u; k <= 127u; k += 3u)
            lnp_fader_in(i, k);                          /* (moved: caught, it has the slot) */
        CHECK(lnp_fd_get(i) > 118, "the board's own moved takes slot %u (%d)", i + 1u, lnp_fd_get(i));
    }
#else
    for (i = 0; i < 8u; i++)
        m3(0xBFu, 41u + i, 30u + i);
    frames(3);
    CHECK(TSEL->p[P_LEVEL] == 30, "fader 1 PRESET LEVEL (%d)", TSEL->p[P_LEVEL]);
    CHECK(song.g[G_DRLVL] == 31, "fader 2 DRUMS LEVEL (%d)", song.g[G_DRLVL]);
    CHECK(TSEL->p[P_REV] == 32 && TSEL->p[P_DLY] == 33, "faders 3, 4 REV, DLY (%d %d)", TSEL->p[P_REV], TSEL->p[P_DLY]);
    CHECK(song.g[G_FILT] == 34 - 64, "fader 5 FILTER (%d)", song.g[G_FILT]);
    CHECK(fx_space == 35u && song.g[G_DUST] == 36, "faders 6, 7 SPACE, DUST (%u %d)", fx_space, song.g[G_DUST]);
    CHECK(lnp_pwet == 37u, "fader 8 PUNCH how much (%u)", lnp_pwet);
#endif
    /* 3 */
    for (i = 0; i < 5u; i++) {
        uint8_t p0 = lnp_pch, c0 = lnp_cch, h0 = lnp_mch;
        uint16_t l0 = lnp_rlrn;
        int16_t d0 = song.g[G_DRCH];
        if (i == 0u) lnp_pch = 16u;
        if (i == 1u) lnp_cch = 16u;
        if (i == 2u) lnp_mch = 16u;
        if (i == 3u) song.g[G_DRCH] = 16;
        if (i == 4u) lnp_rlrn = 1u;
        ok = !lnp_ctlh_msg(0x90u, 15u, 36u, 100u) && !lnp_ctlh_msg(0xB0u, 15u, 41u, 100u) && !lnp_ctlh_pd;
        CHECK(ok, "channel 16 somebody's (%u): not taken", i);
        lnp_pch = p0, lnp_cch = c0, lnp_mch = h0, lnp_rlrn = l0, song.g[G_DRCH] = d0;
    }
    CHECK(lnp_ctlh_msg(0x90u, 15u, 36u, 100u) && lnp_ctlh_msg(0x80u, 15u, 36u, 0u), "free again: the pads'");
    /* 4 */
    m3(0x90u, 60u, 100u), frames(1);
    for (i = 0; i < 2u; i++) {
        uint32_t k;
        double lo = 1e9, hi = -1e9;
        voice_t *v = 0;
        m3(0xB0u, 1u, i ? 0u : 127u), frames(1);
        CHECK(lnp_modw[trk_index(TSEL) % NTRK] == (i ? 0u : 127u), "CC 1 heard");
        for (k = 0; k < NVOICE; k++)
            if (TSEL->v[k].active && TSEL->v[k].gate)
                v = &TSEL->v[k];
        CHECK(v != 0, "the note sounds");
        for (k = 0; v && k < 2u * 44100u / 6u / CTL; k++) {   /* two turns of 6 Hz: the first oscillator's step */
            uint32_t p = v->ph[0];
            double c;
            memset(al, 0, sizeof al);
            track_render(TSEL, al, CTL);
            c = 1200.0 * log2((double)(v->ph[0] - p) / CTL / 4294967296.0 * 44100.0 / 261.6256);
            lo = c < lo ? c : lo, hi = c > hi ? c : hi;
        }
        printf("lnp_anyctl: CC 1 at %u: C4 from %.0f to %.0f cents\n", i ? 0u : 127u, lo, hi);
        CHECK(i ? hi - lo < 2.0 : hi > 90.0 && hi < 110.0 && lo < -90.0 && lo > -110.0, "CC 1 %s",
              i ? "down: still" : "up: a semitone either way");
    }
    m3(0xB0u, 1u, 90u), m3(0xB0u, 121u, 0u), frames(1);
    CHECK(!lnp_modw[trk_index(TSEL) % NTRK], "RESET ALL CONTROLLERS: the wheel down");
    {   /* QA PT-1: the wheel up, another track chosen, the wheel down: no track left with it; CC 121 the same */
        uint32_t s0 = song.sel, s1 = s0 ? 0u : 1u, r;
        for (r = 0; r < 2u; r++) {
            song.sel = (uint8_t)s0;
            m3(0xB0u, 1u, 90u), frames(1);
            CHECK(lnp_modw[s0] == 90u, "PT-1: up on track %u", s0 + 1u);
            song.sel = (uint8_t)s1;
            if (r)
                m3(0xB0u, 121u, 0u);
            else
                m3(0xB0u, 1u, 0u);
            frames(1);
            CHECK(!lnp_modw[s0] && !lnp_modw[s1], "PT-1 (%u): down on both (%u %u)", r, lnp_modw[s0], lnp_modw[s1]);
        }
        song.sel = (uint8_t)s0;
        /* PT-2: a pad held, channel 16 given to PLAY: its release still heard, a note of PLAY's not taken */
        CHECK(lnp_ctlh_msg(0x90u, 15u, 38u, 100u) && lnp_ctlh_pd == 4u, "PT-2: a pad held");
        r = lnp_pch, lnp_pch = 16u;
        CHECK(!lnp_ctlh_msg(0x90u, 15u, 40u, 100u) && !lnp_ctlh_msg(0x80u, 15u, 40u, 0u), "PT-2: PLAY's note");
        CHECK(lnp_ctlh_msg(0x80u, 15u, 38u, 0u) && !lnp_ctlh_pd, "PT-2: let go (%x)", lnp_ctlh_pd);
        lnp_pch = (uint8_t)r;
    }
    printf("lnp_anyctl: %s\n", fails ? "FAILED" : LNP_FADERS ? "ok (pads, faders)" : "ok (the FM-1's)");
    return fails != 0;
}
