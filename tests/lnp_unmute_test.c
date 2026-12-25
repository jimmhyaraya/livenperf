/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7 (QA, SV26-08): a part MUTEd returns from fx.c mix_part_run before its DRIVE, its TONE and the organ's
 * rotary side: their states (dist_hp, dist_lp1, dist_lp2; tflt[].z; je_organ.c xlp) kept the value of that instant, and
 * the first note after the MUTE started from it: a thump. TONE to the left, DRIVE, J-B3 and J-FISA with the rotary, every
 * part: a note, MUTE, the key up while muted, rest, MUTE off, a note. With TONE and DRIVE the largest step of its first
 * blocks, left or right, no larger than the same note's with nothing played before. The organs' attack has steps of its
 * own, 430 .. 2100 as its wheels and rotors stand: theirs is the largest step of left - right, the rotary's side, in
 * its first 8 samples out of silence, the worst of all against the worst from rest (no closer: the rotors again).
 * And MUTE off as the tail still runs, no note: no step either.
 * Exit status: the number of failed checks. */
#include "editor_host.c"

static int fails;
static void check(int ok, const char *what)
{
    printf("unmute: %-100s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int32_t last[2], on;                             /* on: the largest step of left - right in its first 8 samples */
static uint32_t on_n;                                   /* since they were cleared (the samples counted) */
static int32_t blk(void)                                /* a block: its largest step, either side */
{
    static int32_t o[2u * CTL], ls;
    int32_t d, m = 0;
    uint32_t i, c;
    mix_block(o, CTL);
    for (i = 0; i < CTL; i++) {
        for (c = 0; c < 2u; c++)
            d = o[2u * i + c] - last[c], d = d < 0 ? -d : d, m = d > m ? d : m, last[c] = o[2u * i + c];
        d = last[0] - last[1] - ls, ls += d, d = d < 0 ? -d : d;
        if (on_n < 8u && (on_n || d))
            on_n++, on = d > on ? d : on;
    }
    return m;
}
enum { TONE_L, DRIVE, B3, FISA, NCASE };
static const char *const NAME[NCASE] = { "TONE to the left", "DRIVE", "J-B3 with the rotary", "J-FISA with the rotary" };
static track_t *start(uint32_t part, uint32_t c)
{
    track_t *t = &trk[part];
    uint32_t i;
    host_tracks_init();
    song.sel = (uint8_t)part;
    for (i = 0; i < NPART; i++)
        trk[i].p[P_MUTE] = 0, trk[i].p[P_LEVEL] = i == part ? 100 : 0;
    if (c == B3 || c == FISA) {
        host_preset(t, c == B3 ? ENGI_DRAWBAR : ENGI_FISA, 1);   /* GOSPEL, GARAGE ORG */
        t->p[P_E7] = 2;                                 /* ROTR FAST */
        t->p[P_DIST] = 0, t->p[P_TFLT] = 0;
    } else {
        host_preset(t, 0, 5);
        t->p[P_E0] = 3, t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = 0, t->p[P_E4] = 127, t->p[P_E5] = t->p[P_E6] = 0;
        t->p[P_ED_FX] = t->p[P_ED_FLT] = t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 10;
        t->p[P_DIST] = c == DRIVE ? 60 : 0, t->p[P_TFLT] = c == TONE_L ? -40 : 0;
    }
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_VOICE] = V_POLY, t->p[P_LEVEL] = 100, t->p[P_PAN] = 0;
    for (i = 0; i < 400u; i++)
        blk();
    return t;
}
/* before: the note, MUTE at block at, the key up, 1 s, MUTE off, 0.5 s; or the same blocks at rest. Then the note:
 * the largest step of its first 3 blocks (2 ms), *out: of its side's first 8 samples */
static int32_t first(uint32_t part, uint32_t c, int before, uint32_t at, int32_t *out)
{
    track_t *t = start(part, c);
    int32_t m = 0, d;
    uint32_t i;
    if (before)
        trk_note_on(t, 36, 110);
    for (i = 0; i < 200u + at; i++)
        blk();
    t->p[P_MUTE] = (int16_t)before;
    for (i = 0; i < 200u - at; i++)
        blk();
    trk_note_off(t, 36);
    for (i = 0; i < 1400u; i++)
        blk();
    t->p[P_MUTE] = 0;
    for (i = 0; i < 700u; i++)
        blk();
    trk_note_on(t, 48, 60);
    for (on = 0, on_n = 0, i = 0; i < 3u; i++)
        d = blk(), m = d > m ? d : m;
    *out = on;
    trk_note_off(t, 48);
    for (i = 0; i < 700u; i++)                          /* (over before the next one) */
        blk();
    return m;
}
/* the note, MUTE, the key up, MUTE off g blocks later: the largest step of the next 12 blocks */
static int32_t tail(uint32_t c, uint32_t g)
{
    track_t *t = start(0, c);
    int32_t m = 0, d;
    uint32_t i;
    trk_note_on(t, 36, 110);
    for (i = 0; i < 200u; i++)
        blk();
    t->p[P_MUTE] = 1;
    for (i = 0; i < 100u; i++)
        blk();
    trk_note_off(t, 36);
    for (i = 0; i < g; i++)
        blk();
    t->p[P_MUTE] = 0;
    for (i = 0; i < 12u; i++)
        d = blk(), m = d > m ? d : m;
    for (i = 0; i < 700u; i++)
        blk();
    return m;
}
int main(void)
{
    uint32_t c, part, at, g;
    char s[160];
    for (c = 0; c < NCASE; c++) {
        int32_t over = 0, ref = 0, got = 0, sref = 0, sgot = 0, w = 0;
        for (part = 0; part < NPART; part++)
            for (at = 0; at < 7u; at++) {               /* (MUTE at seven places of the low note's wave) */
                int32_t sr, sg, r = first(part, c, 0, at, &sr), m = first(part, c, 1, at, &sg);
                if (m - r > over || (!part && !at))
                    over = m - r, ref = r, got = m;
                sref = sr > sref ? sr : sref, sgot = sg > sgot ? sg : sgot;
            }
        if (c == B3 || c == FISA) {
            sprintf(s, "%s: the first note after MUTE, its side's first steps %ld, from rest %ld (twice at most)", NAME[c],
                    (long)sgot, (long)sref);
            check(sgot <= 2 * sref, s);                 /* (it was 58 and 22 times) */
            continue;
        }
        sprintf(s, "%s: the first note after MUTE, its largest step %ld, from rest %ld (16 over at most)", NAME[c], (long)got,
                (long)ref);
        check(over <= 16, s);
        for (g = 1; g < 120u; g++) {
            int32_t d = tail(c, g);
            w = d > w ? d : w;
        }
        sprintf(s, "%s: MUTE off as the tail runs: the largest step %ld (40 at most)", NAME[c], (long)w);
        check(w <= 40, s);
    }
    printf("unmute: %d failed\n", fails);
    return fails;
}
