/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.4.3 (QA firmware QF-07, QF-08, QF-09): no note left sounding for ever.
 *   QF-07: LATCH let go while a key is still down: the latched notes leave the arp when that key goes up.
 *   QF-08: the sustain pedal down, a key played and let go, a sound loaded under the running arp, the pedal up: the
 *          arp lets that note go.
 *   QF-09: the same MIDI note on twice on one channel, another track selected between, two note-offs: nothing left
 *          on the first track. */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_stuck: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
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
static void msg(uint32_t st, uint32_t d1, uint32_t d2)   /* through the TRS parser, as a keyboard's MIDI */
{
    um_byte(st);
    um_byte(d1 & 127u);
    um_byte(d2 & 127u);
    blocks(4);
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
    track_t *t = &trk[0];
    harness_init();
    blocks(200);
    track_select(0);
    blocks(20);

    /* QF-07 */
    t->p[P_AMODE] = 1;                                   /* (UP) */
    blocks(20);
    lnp_latch_tgl();
    CHECK(lnp_latch, "QF-07: LATCH on");
    input_on(t, 60, 100);                                /* A held */
    input_on(t, 64, 100);                                /* B played */
    input_off(t, 64);
    blocks(50);
    CHECK(t->nheld == 2u, "QF-07: A and B in the arp (%u)", (unsigned)t->nheld);
    lnp_latch_tgl();                                     /* LATCH off, A still down */
    blocks(50);
    input_off(t, 60);                                    /* A up */
    blocks(50);
    CHECK(t->nheld == 0u, "QF-07: A let go after LATCH off: nothing left in the arp (%u)", (unsigned)t->nheld);

    /* QF-08 */
    sus_set(t, 1);
    input_on(t, 67, 100);
    input_off(t, 67);                                    /* (waits for the pedal) */
    blocks(50);
    CHECK(t->nheld == 1u, "QF-08: the note in the arp, held by the pedal (%u)", (unsigned)t->nheld);
    apply_preset_to(t, (t->preset + 1u) % ENGINES[t->eng_req % NENGINES]->npresets);   /* (the arp kept) */
    blocks(50);
    sus_set(t, 0);
    blocks(50);
    CHECK(t->nheld == 0u, "QF-08: the pedal up after a sound change: nothing left in the arp (%u)", (unsigned)t->nheld);
    t->p[P_AMODE] = 0;
    blocks(400);

    /* QF-09 */
    msg(0x90u, 76, 100);
    CHECK(sounding(&trk[0]) >= 1u, "QF-09: note 76 on T1");
    track_select(1);
    blocks(20);
    msg(0x90u, 76, 100);
    msg(0x80u, 76, 0);
    msg(0x80u, 76, 0);
    blocks(2000);
    CHECK(sounding(&trk[0]) == 0u && sounding(&trk[1]) == 0u, "QF-09: two note-offs: nothing left (T1 %u, T2 %u)",
          (unsigned)sounding(&trk[0]), (unsigned)sounding(&trk[1]));
    printf("lnp_stuck: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
