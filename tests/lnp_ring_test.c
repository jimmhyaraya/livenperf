/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0 (QA QF-43, coordinator): LATCH stays on the player where it was turned on, and STOP ▶ (lnp_ring_stop)
 * ends it with that player.
 *   1. A chosen, LATCH on, a note played and let go: A goes on sounding.
 *   2. B chosen: B on another player, LATCH still A's, A marked ringing (▶) and still sounding.
 *   3. STOP ▶: A cut, LATCH off, B still the chosen one (its player untouched).
 *   4. LATCH on the chosen one: STOP ▶ leaves it (not the chosen one, contract §2). */
#define LNP_ATUN 1                                       /* (the factory song MY ATUN, with its sounds) */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_ring: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static int32_t ob[2u * CTL];

static void blocks(uint32_t n)                           /* audio, the UI's frame every ~12 ms */
{
    while (n--) {
        mix_block(ob, CTL);
        fm1_ms += 1;
        if (!(fm1_ms % 12u)) {
            ui_frame();
            lnp_poll();
        }
    }
}
static uint32_t sounding(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate;
    return n;
}

int main(void)
{
    uint32_t i, n, a = LNP_NONE, b = LNP_NONE, ta, tb;
    harness_init();
    for (i = 0; i < 3u; i++)
        ui_frame(), lnp_poll();
    blocks(200);
    n = lnp_nsounds();
    CHECK(n >= 2u, "the test song has 2 sounds or more (%u)", n);
    for (i = 0; i < n && b == LNP_NONE; i++) {           /* two sounds with no LAYER (each on one player) */
        uint32_t p = lnp_place_of(i);
        if (lnp_place_layer(p) != LNP_NONE)
            continue;
        if (a == LNP_NONE)
            a = p;
        else
            b = p;
    }
    CHECK(a != LNP_NONE && b != LNP_NONE, "two sounds without LAYER (%u %u)", a, b);
    if (fails)
        return 1;

    /* 1 */
    lnp_play_place(a);
    blocks(20);
    ta = song.sel;
    lnp_latch_tgl();
    CHECK(lnp_latch && ((lnp_latch >> 8) & 3u) == ta, "1: LATCH on, on A's player %u", ta);
    input_on(&trk[ta], 60, 100);
    blocks(20);
    input_off(&trk[ta], 60);
    blocks(100);
    CHECK(sounding(&trk[ta]) > 0u, "1: A's note held by LATCH (%u)", sounding(&trk[ta]));

    /* 2 */
    lnp_play_place(b);
    blocks(20);
    tb = song.sel;
    CHECK(tb != ta && lnp_place == b, "2: B on another player (%u, A's %u)", tb, ta);
    CHECK(lnp_latch && ((lnp_latch >> 8) & 3u) == ta, "2: LATCH still A's player (%u)", (unsigned)lnp_latch);
    CHECK(lnp_place_ringing(a) && !lnp_place_ringing(b), "2: A marked ringing, B (the chosen one) not");
    CHECK(sounding(&trk[ta]) > 0u, "2: A still sounding (%u)", sounding(&trk[ta]));
    input_on(&trk[tb], 64, 100);                         /* B played and let go: not held */
    blocks(20);
    input_off(&trk[tb], 64);
    blocks(100);
    CHECK(!lnp_trk_rings(tb), "2: B's note let go, B not ringing");

    /* 3 */
    lnp_ring_stop();
    blocks(50);
    CHECK(!lnp_latch, "3: STOP ▶ ended LATCH with A's player (%u)", (unsigned)lnp_latch);
    CHECK(!lnp_place_ringing(a) && !lnp_trk_rings(ta), "3: A not ringing");
    CHECK(sounding(&trk[ta]) == 0u, "3: A silent (%u)", sounding(&trk[ta]));
    CHECK(song.sel == tb && lnp_place == b, "3: B still the chosen one (%u, place %u)", song.sel, lnp_place);

    /* 4 */
    lnp_latch_tgl();
    input_on(&trk[tb], 67, 100);
    blocks(20);
    input_off(&trk[tb], 67);
    blocks(100);
    lnp_ring_stop();
    blocks(50);
    CHECK(lnp_latch && ((lnp_latch >> 8) & 3u) == tb && sounding(&trk[tb]) > 0u,
          "4: STOP ▶ leaves the chosen one's LATCH (%u, %u)", (unsigned)lnp_latch, sounding(&trk[tb]));
    lnp_latch_tgl();
    blocks(400);
    CHECK(!lnp_latch && sounding(&trk[tb]) == 0u, "4: LATCH off, B silent (%u)", sounding(&trk[tb]));

    if (fails)
        return 1;
    printf("lnp_ring: ok (LATCH on its player, STOP ▶ ends it with that player, not the chosen one's)\n");
    return 0;
}
