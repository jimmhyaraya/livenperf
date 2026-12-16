/* lnp_route_test.c: targets/linux/lnp_route.h, where lnp-host sends the controller's and the editor's SysEx back */
#include <stdio.h>
#include <string.h>
#include "../targets/linux/lnp_route.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    static const uint8_t hello[] = { 0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01, 0xF7 };
    static const uint8_t pads[] = { 0xF0, 0x7D, 0x4C, 0x50, 0x02, 0x00, 0xF7 };          /* receiver -> controller */
    static const uint8_t set[] = { 0xF0, 0x7D, 0x46, 0x4C, 0x03, 0x01, 0x05, 0x10, 0x00, 0xF7 };   /* editor SET */
    static const uint8_t other[] = { 0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7 };               /* identity request */
    static const uint8_t note[] = { 0x90, 60, 100 };
    lnp_route r;
    lnp_rport to = { -1, -1 };
    lnp_route_init(&r);
    /* nobody heard yet: our frames go nowhere, the rest everywhere */
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_NONE);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_NONE);
    CHECK(lnp_route_out(&r, other, sizeof other, &to) == LNP_RT_ALL);
    CHECK(lnp_route_out(&r, note, sizeof note, &to) == LNP_RT_ALL);
    /* a controller frame that is not HELLO does not claim the port; a script's HELLO (no port) neither */
    lnp_route_in(&r, pads, sizeof pads, 20, 0, 1000);
    lnp_route_in(&r, hello, sizeof hello, -1, 0, 1000);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_NONE);
    /* the SMK (20:0) says HELLO, the editor speaks from 24:1 */
    lnp_route_in(&r, hello, sizeof hello, 20, 0, 1000);
    lnp_route_in(&r, set, sizeof set, 24, 1, 1000);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_ONE && to.c == 20 && to.p == 0);
    CHECK(lnp_route_out(&r, hello, sizeof hello, &to) == LNP_RT_ONE && to.c == 20 && to.p == 0);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_ONE && to.c == 24 && to.p == 1);   /* never to the SMK */
    CHECK(lnp_route_out(&r, note, 3, &to) == LNP_RT_ALL);
    CHECK(lnp_route_out(&r, note, 0, &to) == LNP_RT_ALL);
    /* a short or foreign SysEx is not ours */
    CHECK(lnp_route_out(&r, set, 4, &to) == LNP_RT_ALL);
    /* the controller moves to another port (unplugged, back on 28:0) */
    lnp_route_in(&r, hello, sizeof hello, 28, 0, 1000);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_ONE && to.c == 28);
    /* ports go away: another port of the same client leaves both alone, the port itself or its client forget */
    lnp_route_gone(&r, 28, 1);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_ONE && to.c == 28);
    lnp_route_gone(&r, 28, 0);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_NONE);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_ONE && to.c == 24);
    lnp_route_gone(&r, 24, -1);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_NONE);
    {                                                      /* channel 16 while hosted: its own port's only */
        static const uint8_t cc16[] = { 0xBF, 0x6C, 0x7F }, cc1[] = { 0xB0, 0x6C, 0x7F }, clk[] = { 0xF8 };
        lnp_route q;
        lnp_route_init(&q);
        CHECK(lnp_route_ch_ok(&q, cc16, 3, 30, 0, 100));             /* nobody hosted: any port */
        lnp_route_in(&q, hello, sizeof hello, 20, 0, 1000);
        CHECK(lnp_route_ch_ok(&q, cc16, 3, 20, 0, 1500));            /* the SMK's own */
        CHECK(!lnp_route_ch_ok(&q, cc16, 3, 30, 0, 1500));           /* another keyboard's channel 16: dropped */
        CHECK(!lnp_route_ch_ok(&q, cc16, 3, 20, 1, 1500));           /* (another port of the same client too) */
        CHECK(lnp_route_ch_ok(&q, cc1, 3, 30, 0, 1500));             /* other channels: any port */
        CHECK(lnp_route_ch_ok(&q, clk, 1, 30, 0, 1500));             /* the clock */
        CHECK(lnp_route_ch_ok(&q, cc16, 3, -1, 0, 1500));            /* a script's */
        CHECK(lnp_route_ch_ok(&q, cc16, 3, 30, 0, 6000));            /* 5 s without HELLO: nobody's again */
        lnp_route_gone(&q, 20, 0);
        CHECK(lnp_route_ch_ok(&q, cc16, 3, 30, 0, 1500));            /* its port gone: nobody's */
    }
    {                                                      /* a long SysEx in ALSA's pieces, joined per port */
        static lnp_sxjoin j;
        uint8_t big[600];
        int i, k;
        lnp_sxjoin_init(&j);
        big[0] = 0xF0, big[1] = 0x7D, big[2] = 0x46, big[3] = 0x4C;
        for (i = 4; i < 599; i++)
            big[i] = (uint8_t)(i & 0x7F);
        big[599] = 0xF7;
        CHECK(lnp_sxjoin_add(&j, hello, sizeof hello, 20, 0) == (int)sizeof hello);   /* whole: at once */
        CHECK(lnp_sxjoin_add(&j, big, 256, 24, 1) == 0);
        CHECK(lnp_sxjoin_add(&j, big + 256, 100, 30, 0) == 0);                       /* another port's piece: no */
        CHECK(lnp_sxjoin_add(&j, big + 256, 256, 24, 1) == 0);
        k = lnp_sxjoin_add(&j, big + 512, 88, 24, 1);
        CHECK(k == 600 && !memcmp(j.b, big, 600));
        CHECK(lnp_sxjoin_add(&j, big + 512, 88, 24, 1) == 0);                        /* a tail with no start */
        CHECK(lnp_sxjoin_add(&j, big, 256, 24, 1) == 0 && lnp_sxjoin_add(&j, hello, sizeof hello, 20, 0) ==
              (int)sizeof hello);                                                     /* a new start drops the old */
        CHECK(lnp_sxjoin_add(&j, big + 256, 256, 24, 1) == 0);
        for (i = 0; i < 20; i++)
            k = lnp_sxjoin_add(&j, i ? big + 4 : big, 250, 24, 1);                    /* never ends: dropped at 4 KB */
        CHECK(k == 0 && j.n < (int)sizeof j.b);
    }
    printf("lnp_route: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
