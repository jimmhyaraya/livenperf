/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF, a measuring build (LNP_PROF=1, firmware/src/cpu1.h; never a release): STATS carries the counters after its
 * own values, three a counter, and last the USB audio's switches as they are; STATS_CLR's byte sets them (1: uac_service
 * not nested in the render, 2: uac_tap without the copy; 4, 8, 16: the 2.7's savings off, cpu1.h), without a byte they stay; nothing is written.
 * Built with -DLNP_PROF=1 (tests/run_tests.sh) */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_prof: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void ed(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint8_t f[16];
    f[0] = ED_HDR0; f[1] = ED_HDR1; f[2] = ED_HDR2; f[3] = (uint8_t)cmd;
    if (na)
        memcpy(f + 4, a, na);
    usb_sysex(f, 4 + na);
}
static uint32_t val(uint32_t i)                          /* (value i of the last reply: 5 x 7 bits, LSB first) */
{
    const uint8_t *p = rx_last + 7u + 5u * i;
    return (uint32_t)p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14 | (uint32_t)p[3] << 21 | (uint32_t)p[4] << 28;
}
int main(void)
{
#if LNP_SWITCH                                          /* (built with LNP_SWITCH=1 alone: its two values) */
    static int32_t o[2u * CTL];
    uint8_t sw = 64u;
    harness_init();
    { uint32_t k; for (k = 0; k < 5u; k++) { ui_frame(); lnp_poll(); } }
    ed(LNP_ED_STATS_CLR, &sw, 1);
    CHECK(rx_n == 8u + 5u * (LNP_ST_N + 2u) && val(LNP_ST_N + 1u) == 64u && !val(LNP_ST_N), "LNP_SWITCH: the switches last");
    mix_block(o, CTL);                                  /* (from here on every block has one due) */
    sw = 0;
    ed(LNP_ED_STATS_CLR, &sw, 1);
    fx_side = 0;
    mix_block(o, CTL), mix_block(o, CTL), mix_block(o, CTL);
    ed(LNP_ED_STATS, 0, 0);
    CHECK(val(LNP_ST_N) == 3u && !val(LNP_ST_N + 1u), "LNP_SWITCH: the blocks core 0 took (%u)", (unsigned)val(LNP_ST_N));
    printf("lnp_prof (LNP_SWITCH): %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
#else
    const uint32_t N = LNP_ST_N + 3u * PF_N + 1u;
    uint32_t w, i;
    uint8_t b;
    harness_init();
    { uint32_t k; for (k = 0; k < 5u; k++) { ui_frame(); lnp_poll(); } }
    w = fl_erases + fl_progs;
    CHECK(LNP_PROF == 1, "built without -DLNP_PROF=1");
    CHECK(N < 128u && 8u + 5u * N < sizeof ed_out, "the reply fits (%u values, %u bytes of %u)", (unsigned)N,
          (unsigned)(8u + 5u * N), (unsigned)sizeof ed_out);
    ed(LNP_ED_STATS, 0, 0);
    CHECK(rx_n == 8u + 5u * N && rx_last[6] == N, "STATS: %u values (%u, %u bytes)", (unsigned)N, rx_last[6], (unsigned)rx_n);
    CHECK(val(N - 1u) == 0u, "the switches off at power on (%u)", (unsigned)val(N - 1u));
    for (i = 0; i < 128u; i++) {
        b = (uint8_t)i;
        ed(LNP_ED_STATS_CLR, &b, 1);
        CHECK(rx_n == 8u + 5u * N && val(N - 1u) == i && lnp_pf_sw == i, "STATS_CLR %u: the switches (%u)", (unsigned)i,
              (unsigned)val(N - 1u));
    }
    ed(LNP_ED_STATS_CLR, 0, 0);
    CHECK(val(N - 1u) == 127u, "STATS_CLR without a byte: the switches stay (%u)", (unsigned)val(N - 1u));
    ed(LNP_ED_STATS, 0, 0);
    CHECK(val(N - 1u) == 127u, "STATS: they stay (%u)", (unsigned)val(N - 1u));
    b = 127u;
    ed(LNP_ED_STATS_CLR, &b, 1);
    CHECK(val(N - 1u) == 127u && lnp_pf_sw == 127u, "a byte with other bits: all seven (%u)", (unsigned)val(N - 1u));
    b = 0;
    ed(LNP_ED_STATS_CLR, &b, 1);
    CHECK(!lnp_pf_sw, "STATS_CLR 0: as 2.6.2");
    lnp_pf[PF_TAP].sum = 5u, lnp_pf[PF_TAP].max = 4u, lnp_pf[PF_TAP].n = 2u;
    ed(LNP_ED_STATS, 0, 0);
    CHECK(val(LNP_ST_N + 3u * PF_TAP) == 5u && val(LNP_ST_N + 3u * PF_TAP + 1u) == 4u && val(LNP_ST_N + 3u * PF_TAP + 2u) == 2u,
          "PF_TAP: sum, longest, count in its place");
    ed(LNP_ED_STATS_CLR, 0, 0);
    CHECK(!val(LNP_ST_N + 3u * PF_TAP) && !lnp_pf[PF_TAP].n, "STATS_CLR: the counters at 0");
    {   /* (DevOps 2026-12-25: DRUMS always 0) fx.c calls its start pf_d: the macros' own variable is another */
        uint32_t pf_d = cpu1_ticks() - 7u;
        PF_ADD(PF_TAP, pf_d);
        pf_d = 9u;
        PF_VAL(PF_TAP, pf_d);
        CHECK(lnp_pf[PF_TAP].sum == 16u && lnp_pf[PF_TAP].max == 9u && lnp_pf[PF_TAP].n == 2u,
              "a start called pf_d: 7 and 9 (%u, %u, %u)", (unsigned)lnp_pf[PF_TAP].sum, (unsigned)lnp_pf[PF_TAP].max,
              (unsigned)lnp_pf[PF_TAP].n);
    }
    CHECK(fl_erases + fl_progs == w, "nothing written");
    printf(fails ? "lnp_prof: FAILED (%d)\n" : "lnp_prof: ok\n", fails);
    return fails != 0;
#endif
}
