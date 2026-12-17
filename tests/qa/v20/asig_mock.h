/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 (2026-12-17): a REFERENCE MODEL of the contract lnp_play_place / lnp_place_of, written on today's primitives
 * (lnp_snd_on, track_select, panic_req, the track's own KBD HOLD as the per-sound LATCH). It is NOT the firmware's: it
 * exists only to prove the harness (asig_test.c, asig_fuzz.c) can pass against a correct model and fails against a
 * wrong one (ASIG_MOCK_BUG=1: the 4th sound goes to T1 always; =2: the load cuts every track's voices; =3: a
 * sound chosen twice is loaded on a second track). Built by run_asig.sh only as asig_self*, never with a firmware
 * that has the contract (it would clash with the real names). */
#define lnp_play_place asig_mock_play
#define lnp_place_of asig_mock_place_of
#ifndef ASIG_MOCK_BUG
#define ASIG_MOCK_BUG 0
#endif
static uint32_t mk_age[NPART], mk_clock;
static uint32_t asig_mock_place_of(uint32_t i)            /* list place i -> the v4 sound: 1..15 skip the drums' */
{
    uint32_t n, k = 0;
    if (i >= 15u)
        return lnp_drum_snd;
    for (n = 0; n < LNP_SNDS; n++)
        if (n != lnp_drum_snd && k++ == i)
            return n;
    return LNP_NONE;
}
static int mk_busy(uint32_t t)                           /* notes, LATCH (here: the track's HOLD) or ARP */
{
    uint32_t v;
    const track_t *T = &trk[t];
    if (T->p[P_AHOLD] || (T->p[P_AMODE] && (T->nheld || T->arp_phys)))
        return 1;
    for (v = 0; v < NVOICE; v++)
        if (T->v[v].active && T->v[v].gate)
            return 1;
    return 0;
}
static void asig_mock_play(uint32_t i)
{
    uint32_t s = asig_mock_place_of(i), t, best = NPART;
    if (s >= LNP_SNDS || s == lnp_drum_snd)
        return;                                          /* (the drums: their own strip, no synth track) */
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == s && ASIG_MOCK_BUG != 3) {     /* (already on a track: chosen there, not doubled) */
            track_select(t);
            mk_age[t] = ++mk_clock;
            return;
        }
    for (t = 0; t < NPART; t++)                          /* a free one (the least recent of the free) */
        if (!mk_busy(t) && (best == NPART || mk_age[t] < mk_age[best]))
            best = t;
    if (best == NPART)                                   /* none free: the oldest */
        for (t = 0; t < NPART; t++)
            if (best == NPART || mk_age[t] < mk_age[best])
                best = t;
    if (ASIG_MOCK_BUG == 1 && mk_clock >= 3u)
        best = 0;
    t = best;
    trk[t].p[P_AHOLD] = 0;                               /* (the load restarts that track only: its LATCH, ARP, voices) */
    trk[t].p[P_AMODE] = 0;
    panic_req |= (uint8_t)(ASIG_MOCK_BUG == 2 ? (1u << NPART) - 1u : 1u << t);
    lnp_snd_on(t, s);
    track_select(t);
    mk_age[t] = ++mk_clock;
}
#define ASIG_LATCHED(t) (trk[t].p[P_AHOLD] != 0)
#define ASIG_LATCH_ON() do { TSEL->p[P_AHOLD] = 1; } while (0)
#define ASIG_LATCH_OFF_ALL() do { uint32_t t_; for (t_ = 0; t_ < NPART; t_++) trk[t_].p[P_AHOLD] = 0; } while (0)
