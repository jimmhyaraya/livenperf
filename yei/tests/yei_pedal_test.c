/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition (JJ, 26-Dec): the PEDAL jack, a footswitch, as the sustain (seq.c ped_block).
 *   D-1  a pedal that closes and one that opens, its rest read at power-on; a glitch under 20 ms and noise are nothing
 *   D-2  every synth: a key let go with it down sounds on, ends as it comes up; one still down stays
 *   D-3  the same note again: starts again, once; it ends with the pedal's up
 *   D-4  MIDI IN's notes too, and MIDI OUT gets CC 64 (127, 0), once each
 *   D-5  another sound with it down: the notes kept go on in it, as a MIDI pedal's; none after it comes up
 *   D-6  a fuzz of keys, MIDI IN, the pedal and sounds: at the end nothing sounds
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_pedal_test tests/yei_pedal_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei pedal: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static uint32_t rnd_ = 7;
static uint32_t rnd(uint32_t n) { rnd_ = rnd_ * 1664525u + 1013904223u; return (rnd_ >> 8) % n; }
static void key(uint32_t k, int dn) { fm1_in.notes = dn ? fm1_in.notes | 1u << k : fm1_in.notes & ~(1u << k); yblocks(3); }
static void ped(uint32_t v, uint32_t n) { while (n--) ped_block(v), yblocks(1); }
static uint32_t pgates(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += TSEL->v[i].active && TSEL->v[i].gate;
    return n;
}

int main(void)
{
    uint32_t i, s, bad, k, w = 0, e;
    ysetup();
    ydir = ".";
    fm1_in.notes = 0;
    kb_boot_hold = 0;
    yload(YEI_GA * YEI_GSIZE), yblocks(60);
    ped(1000, 3);                                       /* D-1: rest high (it closes to ground) */
    ped(20, 10), bad = ped_dn, ped(1000, 30), bad += ped_dn;
    ped(20, 60), bad += !ped_dn, ped(150, 20), bad += !ped_dn, ped(900, 60), bad += ped_dn;
    for (i = 0; i < 400u; i++)
        ped(1000u - rnd(250u), 1), bad += ped_dn;
    CK(!bad, "D-1 down and up, 20 ms, noise and glitches (%u bad)", bad);
    for (s = bad = 0; s < 11u; s++) {                   /* D-2, D-3 */
        if (YG11[s] == YEI_GB)
            continue;
        yload(YG11[s] * YEI_GSIZE + 1u), TSEL->p[P_AMODE] = 0, yblocks(80);
        key(7, 1), ped_set(1), key(7, 0), yblocks(40);
        e = pgates();
        bad += !e;
        key(7, 1), key(7, 0), yblocks(10);
        bad += pgates() > e || !pgates();
        if (TSEL->p[P_VOICE] == V_POLY)
            key(11, 1);
        ped_set(0), yblocks(3);
        k = pgates();
        bad += TSEL->p[P_VOICE] == V_POLY ? !k || k > e : k != 0;
        key(11, 0), bad += pgates() != 0;
        if (bad != w)
            w = bad, printf("  %s\n", jr_pn()->logo);
    }
    CK(!bad, "D-2, D-3 every synth: kept, again, let go; the key still down stays (%u bad)", bad);
    yload(YEI_GA * YEI_GSIZE), yblocks(60);
    midi_note_event(0, 60, 100), yblocks(3), ped_set(1), midi_note_event(0, 60, 0), yblocks(20);
    bad = !pgates(), ped_set(0), yblocks(3), bad += pgates() != 0;
    CK(!bad, "D-4 MIDI IN's notes too (%u bad)", bad);
    for (s = bad = 0; s < 8u; s++) {                    /* D-5 */
        yload((s & 1u ? YEI_GA : YEI_GJ) * YEI_GSIZE), yblocks(60);
        key(3, 1), key(8, 1), ped_set(1), key(3, 0), key(8, 0);
        yload((s & 2u ? YEI_GA : YEI_GP) * YEI_GSIZE + 3u), yblocks(120);
        bad += !pgates();
        ped_set(0), yblocks(5), bad += pgates() != 0;
    }
    CK(!bad, "D-5 another sound with it down (%u bad)", bad);
    for (i = 0; i < 6000u; i++) {                       /* D-6 */
        k = rnd(27u);
        switch (rnd(12u)) {
        case 0: ped_set(!ped_dn); break;
        case 1: if (!rnd(12u)) yload(YG11[rnd(7u)] * YEI_GSIZE + rnd(6u)); break;
        case 2: case 3: midi_note_event(0, 48u + rnd(24u), rnd(2u) * 90u); break;
        default: key(k, !(fm1_in.notes >> k & 1u));
        }
        yblocks(1);
    }
    for (k = 0; k < 27u; k++)
        key(k, 0);
    for (k = 0; k < 128u; k++)
        midi_note_event(0, k, 0);
    ped_set(0), yblocks(10);
    for (k = bad = 0; k < NTRK; k++)
        bad += (ped_at[k][0] | ped_at[k][1] | ped_at[k][2] | ped_at[k][3]) != 0;
    CK(!pgates() && !bad, "D-6 %u random moves: nothing left (%u voices, %u bad)", i, pgates(), bad);
    printf("yei pedal: %s (%d FAIL)\n", cfails ? "FAILED" : "all ok", cfails);
    return cfails != 0;
}
