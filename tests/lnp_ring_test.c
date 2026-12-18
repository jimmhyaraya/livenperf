/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0 (QA QF-43, coordinator): LATCH stays on the player where it was turned on, and STOP ▶ (lnp_ring_stop)
 * ends it with that player.
 *   1. A chosen, LATCH on, a note played and let go: A goes on sounding.
 *   2. B chosen: B on another player, LATCH still A's, A marked ringing (▶) and still sounding.
 *   3. STOP ▶: A cut, LATCH off, B still the chosen one (its player untouched).
 *   4. LATCH on the chosen one: STOP ▶ leaves it (not the chosen one, contract §2).
 *   6. (2.1, risks R2) Show, a bank change on the bar: an edit forgotten with the bank does not cut a held note. */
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

    /* 5 (2.0.1, QA VBF-SCR-3): B's ATK edited, not STOREd; another sound chosen, then B again: the edit there (B kept
     * its player while another was free); every player holding an edit: the one taken says so */
    {
        uint32_t c = LNP_NONE, d = LNP_NONE, p, atk;
        for (i = 0; i < n; i++)
            if ((p = lnp_place_of(i)) != a && p != b && lnp_place_layer(p) == LNP_NONE && lnp_place_trk(p) == LNP_NONE)
                c == LNP_NONE ? (c = p) : d == LNP_NONE ? (d = p) : 0;
        if (c == LNP_NONE)
            printf("lnp_ring: 5 skipped (no third sound off the players)\n");
        else {
            lnp_play_place(b), blocks(20);
            tb = song.sel;
            atk = (uint32_t)trk[tb].p[P_ATK];
            trk[tb].p[P_ATK] = (int16_t)(atk < 100u ? atk + 10u : atk - 10u);
            CHECK(lnp_snd_edited(tb), "5: B edited");
            lnp_play_place(c), blocks(20);
            CHECK(song.sel != tb, "5: C not on B's edited player (%u)", song.sel);
            lnp_play_place(b), blocks(20);
            CHECK(song.sel == tb && trk[tb].p[P_ATK] != (int16_t)atk, "5: back on B, its edit kept (%d, was %u)",
                  trk[tb].p[P_ATK], atk);
            for (i = 0; i < NPART; i++)
                if (!is_drum(&trk[i]))
                    trk[i].p[P_ATK] = (int16_t)(trk[i].p[P_ATK] < 100 ? trk[i].p[P_ATK] + 7 : trk[i].p[P_ATK] - 7);
            ui.msg[0] = 0;
            lnp_play_place(d != LNP_NONE ? d : c), blocks(2);
            CHECK(str_eq(ui.msg, "LOST: PRESET NOT STORED"), "5: every player edited: the one taken said (%s)", ui.msg);
        }
    }

    /* 6 (2.1, risks R2) Show, playing, QUANT 1 BAR: a bank with the same presets cued and loaded on the bar. The player's
     * edit goes with the bank (lnp_snd_forget: its stored values back) without a panic, so the note held on it is not
     * cut for it (the bank change itself silences the players it leaves, as ever: lnp_scene_apply, cut) */
    {
        uint32_t c, k2, t, w;
        int16_t atk;
        lnp_latch_off();
        for (i = 0; i < NPART; i++)
            input_off(&trk[i], 60), input_off(&trk[i], 64), input_off(&trk[i], 67);
        blocks(400);
        c = lnp_cur;
        lnp_load_now(c), blocks(50);
        for (k2 = 0; k2 < LNP_SONGS && lnp_used(k2); k2++)
            ;
        CHECK(k2 < LNP_SONGS && lnp_put(k2, 1) == 0, "6: the bank copied (%u)", k2);
        lnp_load_now(c), blocks(50);
        lnp_show_enter(), blocks(100);
        lnp_quant = 1;
        transport_req = 1, blocks(100);
        t = song.sel;
        atk = trk[t].p[P_ATK];
        trk[t].p[P_ATK] = (int16_t)(atk < 100 ? atk + 9 : atk - 9);
        blocks(20);
        CHECK(lnp_show && song.playing && t < NPART && lnp_snd_edited(t), "6: Show, playing, player %u edited", t);
        input_on(&trk[t], 60, 100);
        blocks(30);
        CHECK(sounding(&trk[t]) == 1u, "6: the note held (%u)", sounding(&trk[t]));
        lnp_go(k2);
        CHECK(lnp_cur == c && lnp_qsong, "6: the bank cued for the bar (%u, %u)", lnp_cur, lnp_qsong);
        for (w = 0; w < 20000u && lnp_cur == c; w++)
            blocks(1);
        blocks(30);
        CHECK(lnp_cur == k2, "6: the bank loaded on the bar (%u)", lnp_cur);
        CHECK(!lnp_snd_edited(t) && trk[t].p[P_ATK] == atk, "6: the edit gone with the bank (ATK %d, stored %d)",
              trk[t].p[P_ATK], atk);
        CHECK(sounding(&trk[t]) == 1u, "6: the held note not cut by forgetting the edit (%u)", sounding(&trk[t]));
        input_off(&trk[t], 60);
        transport_req = 2, blocks(200);
        lnp_show_exit(), blocks(20);
    }

    if (fails)
        return 1;
    printf("lnp_ring: ok (LATCH on its player, STOP ▶ ends it with that player, not the chosen one's)\n");
    return 0;
}
