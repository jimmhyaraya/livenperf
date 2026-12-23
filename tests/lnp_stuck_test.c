/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.4.3 (QA firmware QF-07, QF-08, QF-09): no note left sounding for ever.
 *   QF-07: LATCH let go while a key is still down: the latched notes leave the arp when that key goes up.
 *   QF-08: the sustain pedal down, a key played and let go, a sound loaded under the running arp, the pedal up: the
 *          arp lets that note go.
 *   QF-09: the same MIDI note on twice on one channel, another track selected between, two note-offs: nothing left
 *          on the first track.
 *   1.4.4 (QA's fuzz, seeds 1029 and 1019): the same MIDI note on twice into the arp, one note-off: the arp empty, no
 *          key counted down; a note mapped to the remote after its note-on went to a track: its note-off ends it there;
 *          the remote taking a note that sounds (mapped, LEARN): the music note ends then. */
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
    track_select(0);
    blocks(20);

    /* 1.4.4: a note on twice into the arp, one off */
    t->p[P_AMODE] = 1;
    blocks(20);
    msg(0x90u, 62, 100);
    msg(0x90u, 62, 90);
    msg(0x80u, 62, 0);
    blocks(50);
    CHECK(t->nheld == 0u && t->arp_phys == 0u, "arp: a note on twice, one off: nothing left (%u notes, %u keys)",
          (unsigned)t->nheld, (unsigned)t->arp_phys);
    msg(0x90u, 64, 100);                                 /* (the next key: the arp plays it, as a new chord) */
    CHECK(t->nheld == 1u && t->arp_phys == 1u, "arp: the next key in (%u, %u)", (unsigned)t->nheld, (unsigned)t->arp_phys);
    msg(0x80u, 64, 0);
    t->p[P_AMODE] = 0;
    blocks(400);

    /* 1.4.4: the remote maps a note while it sounds as music */
    {
        uint8_t keep = lnp_rc[0];
        msg(0x90u, 72, 100);
        CHECK(sounding(t) >= 1u, "remote: note 72 on T1, as music");
        lnp_rc[0] = (uint8_t)(128u + 72u);               /* (FX on note 72, the CONTROL channel = PLAY's) */
        lnp_rmt_sync();
        msg(0x80u, 72, 0);
        blocks(2000);
        CHECK(sounding(t) == 0u, "remote: its note-off ends it on T1 (%u)", (unsigned)sounding(t));
        msg(0x90u, 72, 100);                             /* (a note-on now: the remote's FX) */
        blocks(20);
        CHECK(sounding(t) == 0u, "remote: note 72 now FX's, not music (%u)", (unsigned)sounding(t));
        msg(0x80u, 72, 0);
        blocks(20);
        lnp_rc[0] = keep;
        lnp_rmt_sync();
    }
    /* 1.4.4 (QA fuzz seed 1019 again): the remote takes a note that sounds as music; its note-on again is the remote's
     * (mapped now, or LEARN), the note-off too: the music note ends when the remote takes it */
    {
        uint8_t keep = lnp_rc[0];
        msg(0x90u, 72, 100);
        lnp_rc[0] = (uint8_t)(128u + 72u);
        lnp_rmt_sync();
        msg(0x90u, 72, 90);                              /* (FX now) */
        msg(0x80u, 72, 0);
        blocks(2000);
        CHECK(sounding(t) == 0u, "remote: a note mapped while it sounds, on again then off: nothing left (%u)",
              (unsigned)sounding(t));
        lnp_rc[0] = keep;
        lnp_rmt_sync();
        msg(0x90u, 74, 100);
        lnp_rlrn = 1;                                    /* (LEARN: the next message) */
        msg(0x90u, 74, 90);
        CHECK(lnp_rlrn == (0x8000u | 74u + 128u), "LEARN: note 74 learned (%04x)", (unsigned)lnp_rlrn);
        msg(0x80u, 74, 0);
        lnp_rlrn = 0;
        blocks(2000);
        CHECK(sounding(t) == 0u, "LEARN: a note learned while it sounds: nothing left (%u)", (unsigned)sounding(t));
    }
    /* LIVEnPERF 2.6 (SV26-04): the budget of 8 voices holds with chords on 2 or 3 parts at once, a few blocks apart; then all
     * let go: nothing left. (A voice fading out taken for a new note did not ask for room: 24) */
    {
        uint32_t np, n, k, i, c, top, rs = 7u;
        for (np = 1; np <= 3u; np++) {
            for (top = 0, c = 0; c < 400u; c++) {
                uint32_t lo = 30u + (rs = rs * 1664525u + 1013904223u, rs >> 27), gap = (rs >> 12) % 4u;
                for (i = 0; i < 8u; i++) {
                    for (k = 0; k < np; k++)
                        trk_note_on(&trk[k], lo + i * 5u + k, 100);
                    if (gap && i % gap == 0)
                        blocks(1);
                    n = voices_busy(), top = n > top ? n : top;
                }
                blocks(1 + (rs >> 20) % 9u);
                n = voices_busy(), top = n > top ? n : top;
                for (i = 0; i < 8u; i++)
                    for (k = 0; k < np; k++)
                        trk_note_off(&trk[k], lo + i * 5u + k);
            }
            blocks(6000);
            CHECK(top <= NVOICE, "chords on %u part(s) at once: at most %u voices (%u)", (unsigned)np, (unsigned)NVOICE, (unsigned)top);
            for (n = k = 0; k < np; k++)
                n += sounding(&trk[k]);
            CHECK(n == 0u, "chords on %u part(s): all let go, nothing left (%u)", (unsigned)np, (unsigned)n);
        }
    }
    printf("lnp_stuck: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
