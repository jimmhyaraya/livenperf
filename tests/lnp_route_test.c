/* lnp_route_test.c: targets/linux/lnp_route.h, where lnp-host sends the controller's and the editor's SysEx back */
#include <stdio.h>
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
    lnp_route_in(&r, pads, sizeof pads, 20, 0);
    lnp_route_in(&r, hello, sizeof hello, -1, 0);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_NONE);
    /* the SMK (20:0) says HELLO, the editor speaks from 24:1 */
    lnp_route_in(&r, hello, sizeof hello, 20, 0);
    lnp_route_in(&r, set, sizeof set, 24, 1);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_ONE && to.c == 20 && to.p == 0);
    CHECK(lnp_route_out(&r, hello, sizeof hello, &to) == LNP_RT_ONE && to.c == 20 && to.p == 0);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_ONE && to.c == 24 && to.p == 1);   /* never to the SMK */
    CHECK(lnp_route_out(&r, note, 3, &to) == LNP_RT_ALL);
    CHECK(lnp_route_out(&r, note, 0, &to) == LNP_RT_ALL);
    /* a short or foreign SysEx is not ours */
    CHECK(lnp_route_out(&r, set, 4, &to) == LNP_RT_ALL);
    /* the controller moves to another port (unplugged, back on 28:0) */
    lnp_route_in(&r, hello, sizeof hello, 28, 0);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_ONE && to.c == 28);
    /* ports go away: another port of the same client leaves both alone, the port itself or its client forget */
    lnp_route_gone(&r, 28, 1);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_ONE && to.c == 28);
    lnp_route_gone(&r, 28, 0);
    CHECK(lnp_route_out(&r, pads, sizeof pads, &to) == LNP_RT_NONE);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_ONE && to.c == 24);
    lnp_route_gone(&r, 24, -1);
    CHECK(lnp_route_out(&r, set, sizeof set, &to) == LNP_RT_NONE);
    printf("lnp_route: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
