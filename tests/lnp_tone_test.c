/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.6 (QA, TONE-01): the track's FILTER (TONE) to the right is a high-pass; at its low cutoffs it kept a fixed
 * value after a sound, and the track's last block cut it to 0: a tick after every note. Every TONE 1..63, four notes: once
 * the sound is over, no step over 6 LSB between two samples; and a note played again anywhere in the tail starts without
 * a step larger than from silence. Exit status: the number of failed checks. */
#include "editor_host.c"

static int fails;
static void check(int ok, const char *what)
{
    printf("tone: %-100s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int32_t last;
static int32_t blk(void)                                /* a block: its largest step */
{
    static int32_t o[2u * CTL];
    int32_t d, m = 0;
    uint32_t i;
    mix_block(o, CTL);
    for (i = 0; i < CTL; i++)
        d = o[2u * i] - last, d = d < 0 ? -d : d, m = d > m ? d : m, last = o[2u * i];
    return m;
}
static track_t *start(int32_t tone)
{
    track_t *t = TSEL;
    uint32_t i;
    host_preset(t, 0, 5);
    t->p[P_E0] = 3, t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = 0, t->p[P_E4] = 127, t->p[P_E5] = t->p[P_E6] = 0;
    t->p[P_ED_FX] = t->p[P_ED_FLT] = t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 10;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_VOICE] = V_POLY, t->p[P_LEVEL] = 100, t->p[P_PAN] = 0, t->p[P_TFLT] = (int16_t)tone;
    for (i = 0; i < 400u; i++)
        blk();
    return t;
}
int main(void)
{
    static const uint8_t NOTE[4] = { 36, 45, 52, 60 };
    int32_t tone, worst = 0, wt = 0, over = 0, ot = 0;
    uint32_t k, i, g;
    char s[120];
    host_tracks_init();
    for (tone = 1; tone <= 63; tone++)
        for (k = 0; k < 4u; k++) {
            track_t *t = start(tone);
            trk_note_on(t, NOTE[k], 110);
            for (i = 0; i < 200u; i++)
                blk();
            trk_note_off(t, NOTE[k]);
            for (i = 0; i < 700u; i++) {
                int32_t d = blk();
                if (t->tail <= 8u && d > worst)         /* (the voices over, the track's last blocks and after) */
                    worst = d, wt = tone;
            }
        }
    sprintf(s, "after the sound, the largest step: %ld (TONE %ld)", (long)worst, (long)wt);
    check(worst <= 6, s);
    for (tone = 1; tone <= 40; tone += 13) {
        int32_t in = 0, rest = 0;
        for (g = 1; g < 260u; g += 7u) {
            track_t *t = start(tone);
            int32_t m = 0, d;
            uint32_t vend = 0, full;
            trk_note_on(t, 36, 110);
            for (i = 0; i < 200u; i++)
                blk();
            full = t->tail;
            trk_note_off(t, 36);
            for (i = 0; i < 400u && (i < g || !vend); i++) {   /* (g blocks after its last voice) */
                blk();
                if (!vend && t->tail && t->tail < full)
                    vend = 1, i = 0;
            }
            trk_note_on(t, 36, 110);
            for (i = 0; i < 60u; i++)
                d = blk(), m = d > m ? d : m;
            if (g < 170u)
                in = m > in ? m : in;                   /* in the tail (160 blocks) */
            else
                rest = m > rest ? m : rest;             /* from silence, at any phase */
        }
        if (in - rest > over)
            over = in - rest, ot = tone;
    }
    sprintf(s, "a note again in the tail: its step at most %ld over one from silence (TONE %ld)", (long)over, (long)ot);
    check(over <= 12, s);
    return fails;
}
