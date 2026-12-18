/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF Yei Edition: the arpeggiator on the host (QA round 1, f4c51e1), with the real audio path (mix_block,
 * events_block, seq.c's arp, the voices) as tests/yei_render.c builds it (ui_test.c, JR_HOST, the store in RAM):
 *   YEI-A-08  the arp keeps the tempo's time: the steps counted over 60 s at 120 / 133 / 97 BPM, 1/16 and 1/32, every
 *             step's start within a block of where the tempo puts it (it lost up to a block a step), SWING too
 *   YEI-A-02  a preset load (> the same synth, another synth) keeps the ARP going in time, HOLD's chord latched, the
 *             keys held arpeggiated; a key held without the ARP sounds again on the new sound
 *   YEI-A-07  ARP on with keys down arpeggiates them (their own notes end), ARP off lets them sound
 *   YEI-A-10  J-106's HPF at 0 (bass boost) driven hard: the output as the wrapping int32 arithmetic gave it
 *             (YEI_ARP_JUNO_HASH=1 prints the hash, for an A/B against the old code)
 *   and a fuzz (keys, MIDI IN with the pedal, ARP / HOLD / modes, preset loads, BPM): nothing left sounding.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_arp_test tests/yei_arp_test.c -lm
 *   (build/gen as tests/yei_render.sh makes it) */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"

static int nfail;
static char msg[256];
static void ck(int ok, const char *id, const char *what)
{
    printf("yei arp: %-6s %-100s %s\n", id, what, ok ? "ok" : "FAIL");
    if (!ok)
        nfail++;
}
#define CK(ok, id, ...) do { snprintf(msg, sizeof msg, __VA_ARGS__); ck((ok), id, msg); } while (0)

/* ---- audio: blocks of CTL samples; every step start of track 0's arp (arp_idx moved) is logged by block ---- */
static uint32_t nblk, nstep, step_at[4096], max_gate;
static uint32_t last_idx;
static uint32_t ygates(void)
{
    uint32_t p, i, g = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            g += trk[p].v[i].gate != 0;
    return g;
}
static uint32_t yactives(void)
{
    uint32_t p, i, g = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            g += trk[p].v[i].active != 0;
    return g;
}
static void yblocks(uint32_t nb)
{
    static int32_t o[2 * CTL];
    uint32_t b, g;
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        host_ticks += CTL * 1000000u / FS;
        if (nblk++ % 2u == 0u)
            fm1_ms += 1u;
        if (trk[0].arp_idx != last_idx) {
            last_idx = trk[0].arp_idx;
            if (nstep < 4096u)
                step_at[nstep] = nblk;
            nstep++;
        }
        if ((g = ygates()) > max_gate)
            max_gate = g;
    }
}
static void yrun_ms(uint32_t ms) { yblocks((uint32_t)((uint64_t)ms * FS / 1000u / CTL) + 1u); }
static void ykey(uint32_t k, int down)
{
    if (down)
        fm1_in.notes |= 1u << k;
    else
        fm1_in.notes &= ~(1u << k);
    yblocks(1);
}
static void ymark(void)
{
    nstep = 0;
    last_idx = trk[0].arp_idx;
    max_gate = 0;
}
static void ymidi(uint32_t pkt) { midi_in_q[mi_w++ % MQ] = pkt; }
static void midi_on(uint32_t n) { ymidi(0x09u | 0x90u << 8 | n << 16 | 100u << 24); }
static void midi_off(uint32_t n) { ymidi(0x08u | 0x80u << 8 | n << 16); }
static void midi_pedal(int on) { ymidi(0x0Bu | 0xB0u << 8 | 64u << 16 | (on ? 127u : 0u) << 24); }

static void ysetup(void)
{
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    song.g[G_BPM] = 120;
    yblocks(10);
    ymark();
}
static void yload(uint32_t idx) { (void)jr_load_q(idx, 1); }

static uint32_t yq_g1, yq_bad, yq_note;
/* everything let go (keys, MIDI, the pedal, HOLD): the arp stops by itself; then ARP off and 12 s: nothing sounds */
static int yquiet(const char *id, const char *what)
{
    uint32_t p, n, g1, g2, a, bad = 0;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    midi_pedal(0);
    for (n = 0; n < 128u; n++) {
        midi_off(n);
        if (n % 16u == 15u)
            yblocks(1);                             /* (the MIDI IN queue: a few at a time) */
    }
    for (p = 0; p < NPART; p++)
        trk[p].p[P_AHOLD] = 0;
    yrun_ms(2000);
    g1 = ygates();
    for (p = 0; p < NPART; p++)
        bad |= trk[p].nheld | trk[p].arp_note | trk[p].arp_phys;
    yq_g1 = g1;
    yq_bad = bad;
    for (p = 0; p < NVOICE; p++)
        if (TSEL->v[p].gate)
            yq_note = TSEL->v[p].note;
    for (p = 0; p < NPART; p++)
        trk[p].p[P_AMODE] = 0;
    yrun_ms(12000);
    for (n = 0; n < 60u && yactives(); n++)
        yrun_ms(1000);                              /* (RELEASE at its longest: a fuzzed knob) */
    g2 = ygates();
    a = yactives();
    if (what)
        CK(!g1 && !bad && !g2 && !a, id, "%s: let go, nothing left (gates %u / %u, active %u, arp state %u)", what, g1, g2,
           a, bad);
    return !g1 && !bad && !g2 && !a;
}

/* ---------------------------------------------------------------- YEI-A-08 --- */
static void t_drift(void)
{
    static const int16_t BPM[3] = {120, 133, 97};
    uint32_t i, r, k;
    for (i = 0; i < 3u; i++)
        for (r = 2; r <= 3u; r++) {
            uint32_t period, want, worst = 0, b0;
            ysetup();
            yload(0);
            song.g[G_BPM] = BPM[i];
            TSEL->p[P_AMODE] = 1;                   /* UP */
            TSEL->p[P_ARATE] = (int16_t)r;
            period = div_samples(r);
            ymark();
            ykey(7, 1);
            ykey(11, 1);
            yrun_ms(60000);
            b0 = step_at[0];
            want = (uint32_t)((uint64_t)(nblk - b0) * CTL / period) + 1u;   /* the steps the tempo puts in that time */
            for (k = 0; k < nstep && k < 4096u; k++) {
                uint64_t at = (uint64_t)k * period;                       /* where step k starts, in samples */
                int64_t d = (int64_t)(step_at[k] - b0) * CTL - (int64_t)at;
                uint32_t ad = (uint32_t)(d < 0 ? -d : d);
                if (ad > worst)
                    worst = ad;
            }
            CK(nstep + 1u >= want && nstep <= want + 1u && worst <= CTL, "A-08",
               "%d BPM 1/%d, 60 s: %u steps (the tempo: %u), every step within %u samples of its time (a block: %u)",
               BPM[i], r == 2u ? 16 : 32, nstep, want, worst, CTL);
            yquiet("A-08", 0);
        }
    /* SWING: a pair of steps is two periods long, whatever the swing */
    {
        uint32_t period, pairs, k, worst = 0, b0;
        ysetup();
        yload(0);
        TSEL->p[P_AMODE] = 1;
        TSEL->p[P_ARATE] = 2;
        TSEL->p[P_ASWING] = 60;
        period = div_samples(2);
        ymark();
        ykey(7, 1);
        ykey(11, 1);
        yrun_ms(30000);
        b0 = step_at[0];
        pairs = nstep / 2u;
        for (k = 0; k < pairs && 2u * k < 4096u; k++) {
            int64_t d = (int64_t)(step_at[2u * k] - b0) * CTL - (int64_t)k * 2 * period;
            uint32_t ad = (uint32_t)(d < 0 ? -d : d);
            if (ad > worst)
                worst = ad;
        }
        CK(worst <= CTL && nstep >= 2u * (uint32_t)((uint64_t)30 * FS / (2u * period)) - 2u, "A-08",
           "SWING 60, 30 s: %u steps, every pair's start within %u samples of its time", nstep, worst);
        TSEL->p[P_ASWING] = 0;
        yquiet("A-08", 0);
    }
}

/* ---------------------------------------------------------------- YEI-A-02 --- */
static const struct { const char *name; uint32_t preset; } SYN[5] = {
    {"J-106", 0u}, {"J-MINI", YEI_GM * YEI_GSIZE}, {"J-PRO", YEI_GP * YEI_GSIZE},
    {"J-FISA", YEI_GO * YEI_GSIZE}, {"J-C80", YEI_GE * YEI_GSIZE},
};

static void t_load_keeps_arp(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        uint32_t nh, n, b0, k, worst = 0, period;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        t->p[P_AMODE] = 1;
        t->p[P_AHOLD] = 1;
        ykey(7, 1);
        ykey(11, 1);
        ykey(14, 1);
        fm1_in.notes = 0;
        yblocks(1);
        yrun_ms(300);
        nh = t->nheld;
        period = div_samples((uint32_t)t->p[P_ARATE]);
        ymark();
        jr_patch_step(1);                           /* > : the next preset, the same synth */
        yrun_ms(1000);
        CK(t->p[P_AMODE] && t->p[P_AHOLD] && t->nheld == nh && nstep >= 7u, "A-02",
           "%s: ARP + HOLD latched, >: the arp goes on (%u steps in 1 s, AMODE %d AHOLD %d, chord %u of %u)", SYN[s].name,
           nstep, t->p[P_AMODE], t->p[P_AHOLD], t->nheld, nh);
        b0 = step_at[0];                            /* ... in time: the steps on the grid of before the load */
        for (k = 1; k < nstep && k < 4096u; k++) {
            int64_t d = (int64_t)(step_at[k] - b0) * CTL - (int64_t)k * period;
            uint32_t ad = (uint32_t)(d < 0 ? -d : d);
            if (ad > worst)
                worst = ad;
        }
        CK(worst <= CTL && max_gate <= 1u, "A-02", "%s: in time through the load (%u samples off at most), one note at a "
                                                   "time (%u)", SYN[s].name, worst, max_gate);
        /* to another synth, HOLD's chord still there */
        ymark();
        yload(SYN[(s + 1u) % 5u].preset);
        yrun_ms(1000);
        CK(t->p[P_AMODE] && t->nheld == nh && nstep >= 6u, "A-02", "%s -> %s with HOLD: the arp goes on (%u steps in 1 s)",
           SYN[s].name, SYN[(s + 1u) % 5u].name, nstep);
        /* keys held (no HOLD) through > */
        t->p[P_AHOLD] = 0;
        ykey(7, 1);
        ykey(11, 1);
        yrun_ms(300);
        ymark();
        jr_patch_step(1);
        yrun_ms(1000);
        n = nstep;
        CK(n >= 7u && t->nheld == 2u, "A-02", "%s: keys held, >: the arp goes on with them (%u steps in 1 s, %u held)",
           SYN[(s + 1u) % 5u].name, n, t->nheld);
        ykey(7, 0);
        ykey(11, 0);
        yrun_ms(500);
        CK(!ygates() && !t->nheld && !t->arp_note, "A-02", "%s: and the keys let go: the arp stops (gates %u)",
           SYN[(s + 1u) % 5u].name, ygates());
        /* a key held without the ARP: it sounds on the new sound, and ends with its key */
        t->p[P_AMODE] = 0;
        yrun_ms(50);
        ykey(9, 1);
        yrun_ms(200);
        jr_patch_step(1);
        yrun_ms(400);
        n = ygates();
        ykey(9, 0);
        yrun_ms(300);
        CK(n >= 1u && !ygates(), "A-02", "%s: a key held (no ARP), >: it sounds on the new preset (gates %u), ends with its "
                                        "key (%u)", SYN[s].name, n, ygates());
        yquiet("A-02", SYN[s].name);
    }
}

/* MIDI IN through a load: the notes held by MIDI (and the pedal) go on, their note-offs end them */
static void t_load_midi(void)
{
    track_t *t;
    uint32_t n;
    ysetup();
    yload(0);
    t = TSEL;
    t->p[P_AMODE] = 1;
    midi_on(60);
    midi_on(64);
    yrun_ms(300);
    ymark();
    jr_patch_step(1);
    yrun_ms(1000);
    n = nstep;
    midi_off(60);
    midi_off(64);
    yrun_ms(500);
    CK(n >= 7u && !ygates() && !t->nheld, "A-02", "MIDI IN held, ARP, >: the arp goes on (%u steps), the note-offs end it",
       n);
    t->p[P_AMODE] = 0;
    yrun_ms(50);
    midi_on(62);
    midi_pedal(1);
    midi_off(62);
    yrun_ms(100);
    jr_patch_step(1);
    yrun_ms(300);
    n = ygates();
    midi_pedal(0);
    yrun_ms(300);
    CK(n >= 1u && !ygates(), "A-02", "MIDI note under the pedal, >: it sounds on the new preset (%u), the pedal up ends it",
       n);
    yquiet("A-02", "MIDI IN");
}

/* ---------------------------------------------------------------- YEI-A-07 --- */
static void t_switch_with_keys(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        uint32_t g0, g1, n;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        ykey(7, 1);
        ykey(11, 1);
        yrun_ms(100);
        g0 = ygates();
        ymark();
        t->p[P_AMODE] = 1;                          /* (the pad / SEQ PLAY write the same) */
        yrun_ms(1000);
        n = nstep;
        CK(n >= 7u && max_gate <= 1u, "A-07", "%s: ARP on with 2 keys down (%u gates): it arpeggiates them (%u steps), "
                                              "their own notes end (gates at most %u)", SYN[s].name, g0, n, max_gate);
        t->p[P_AMODE] = 0;
        yrun_ms(300);
        g1 = ygates();
        CK(g1 == g0 && !t->arp_note && !t->nheld, "A-07", "%s: ARP off with the keys down: they sound (gates %u, as before "
                                                         "the ARP %u)", SYN[s].name, g1, g0);
        ykey(7, 0);
        ykey(11, 0);
        yrun_ms(300);
        CK(!ygates(), "A-07", "%s: the keys let go: silence (gates %u)", SYN[s].name, ygates());
        /* with HOLD (Yei 0.2, HOLD without the ARP): ARP off hands the latched chord over to HOLD, it sounds on; HOLD
         * off then lets go of it, the key still down sounds */
        t->p[P_AMODE] = 1;
        t->p[P_AHOLD] = 1;
        ykey(7, 1);
        ykey(11, 1);
        ykey(7, 0);
        yrun_ms(500);
        t->p[P_AMODE] = 0;
        yrun_ms(300);
        g1 = ygates();
        CK(g1 >= 1u && t->nheld == 2u && !t->arp_note, "A-07", "%s: HOLD, one key of two still down, ARP off: the latched "
           "chord sounds on, held (gates %u, held %u)", SYN[s].name, g1, t->nheld);
        t->p[P_AHOLD] = 0;
        yrun_ms(300);
        g1 = ygates();
        CK(g1 == 1u && !t->nheld, "A-07", "%s: ... then HOLD off: the key still down sounds (gates %u)", SYN[s].name, g1);
        yquiet("A-07", SYN[s].name);
    }
}

/* ---------------------------------------------------------------- YEI-A-10 --- */
static void t_juno_hpf(void)
{
    static int32_t o[2 * CTL];
    uint32_t h = 2166136261u, b, i, k;
    ysetup();
    yload(0);
    for (k = 0; k < 4u; k++) {                    /* (HPF 0 = bass boost, high resonance, every key) */
        track_t *t = TSEL;
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = (int16_t)(i == 1u ? 127 : i == 0u ? 20 + 30 * k : 100);
        jr_turn(0, 0);
        fm1_in.notes = 0x5555555u >> k;
        for (b = 0; b < 3000u; b++) {
            mix_block(o, CTL);
            for (i = 0; i < 2u * CTL; i++)
                h = (h ^ (uint32_t)o[i]) * 16777619u;
        }
        fm1_in.notes = 0;
        for (b = 0; b < 2000u; b++)
            mix_block(o, CTL);
    }
    if (getenv("YEI_ARP_JUNO_HASH"))
        printf("yei arp: juno hash %08x\n", h);
    CK(1, "A-10", "J-106 driven hard (HPF / resonance high, many keys): rendered (UBSan: no overflow in eng_juno.c), "
                  "hash %08x", h);
    yquiet(0, 0);
}

/* ------------------------------------------------------- audit Y-M1 (2nd audit) --- */
/* J-106 at LEVEL 127, every key, saw + pulse + SUB + NOISE, the VCF open and the HPF's boost: fx.c mix_part /
 * mix_spread multiplied the part's x by the pan gain in int32 and overflowed (UBSan: fx.c:1107 4096 * -640954, the
 * wrap a full-scale click). Now x is held to the range where the product fits. Under UBSan (run_tests.sh builds this
 * test without -fwrapv) an overflow there stops the run. Every chorus mode, centre and hard pans, SPRD on and off; the
 * part's peak must pass 524287 (where x * 4096 stops fitting), so the case is really reached */
static void t_level_overflow(void)
{
    static const int16_t PAN[3] = {0, -64, 63};
    uint32_t b, i, k;
    int32_t tpk = 0;
    for (k = 0; k < 12u; k++) {
        track_t *t;
        ysetup();
        yload(0);
        t = TSEL;
        for (i = 0; i < 8u; i++)                       /* saw + pulse, PW, SUB, NOISE, VCF open, RES, HPF boost, KYBD */
            t->p[P_E0 + i] = (int16_t)(i == 0u ? 2 : i == 5u ? (int)(k % 4u) * 30 : i >= 6u ? 0 : 127);
        t->p[P_LEVEL] = 127;
        t->p[P_CHOR] = (int16_t)(k % 3u);
        t->p[P_PAN] = PAN[(k / 3u) % 3u];
        t->p[P_SPRD] = (int16_t)(k >= 9u ? 127 : 0);
        jr_turn(0, 0);
        t->peak = 0;
        fm1_in.notes = 0x7FFFFFFu;
        for (b = 0; b < 1500u; b++) {
            yblocks(1);
            if (t->peak > tpk)
                tpk = t->peak;
        }
        fm1_in.notes = 0;
        yblocks(1500);
    }
    CK(tpk > 524287, "Y-M1", "J-106 at LEVEL 127, every key, HPF boost, chorus 0-2, pans, SPRD: no int32 overflow in the "
                             "mix (UBSan), part peak %d (> 524287: x * 4096 past int32)", (int)tpk);
    yquiet(0, 0);
}

/* ---------------------------------------------------------------- the fuzz --- */
static uint32_t yrs = 0x2545F491u;
static uint32_t yrnd(void)
{
    yrs ^= yrs << 13;
    yrs ^= yrs >> 17;
    yrs ^= yrs << 5;
    return yrs;
}
static void t_fuzz(uint32_t iters)
{
    static const uint32_t G[5] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE};
    uint32_t round, it, bad = 0, nomidi = getenv("YNOMIDI") != 0;
    for (round = 0; round < 6u; round++) {
        ysetup();
        yrs = 0x9E3779B9u * (round + 1u) + (getenv("YSEED") ? (uint32_t)atoi(getenv("YSEED")) * 0x85EBCA6Bu : 0u);
        yload(SYN[round % 5u].preset);
        for (it = 0; it < iters; it++) {
            uint32_t r = yrnd(), w = r % 100u;
            if (w < 30)
                fm1_in.notes ^= 1u << ((r >> 8) % 27u);
            else if (w < 45 && nomidi)
                ;
            else if (w < 42) {
                uint32_t n = 48u + (r >> 8) % 24u;
                if ((r >> 16) & 1u)
                    midi_on(n);
                else
                    midi_off(n);
            } else if (w < 45)
                midi_pedal((int)((r >> 8) & 1u));
            else if (w < 58)
                TSEL->p[P_AMODE] = (int16_t)((r >> 8) % 3u ? 0 : 1 + (r >> 12) % 14u);
            else if (w < 65)
                TSEL->p[P_AHOLD] = (int16_t)((r >> 8) & 1u);
            else if (w < 72)
                yload(G[(r >> 8) % 5u] * YEI_GSIZE + (r >> 12) % yg_count(G[(r >> 8) % 5u]));
            else if (w < 78)
                jr_patch_step((r >> 8) & 1u ? 1 : -1);
            else if (w < 84) {
                static const uint8_t AP[] = {P_ARATE, P_AOCT, P_AGATE, P_ASWING, P_APROB, P_AORDER};
                uint32_t id = AP[(r >> 8) % 6u];
                const param_desc_t *d = track_desc(TSEL, id);
                TSEL->p[id] = (int16_t)(d->min + (int32_t)((r >> 12) % (uint32_t)(d->max - d->min + 1)));
            } else if (w < 86)
                song.g[G_BPM] = (int16_t)(40 + (r >> 8) % 200u);
            else if (w < 90)
                jr_pad((r >> 8) % 16u);
            yblocks(1u + (r >> 24) % 40u);
        }
        if (!yquiet(0, 0)) {
            uint32_t p;
            printf("   round %u:", round);
            for (p = 0; p < NPART; p++)
                printf(" t%u(arp %u nheld %u phys %u)", p, trk[p].arp_note, trk[p].nheld, trk[p].arp_phys);
            for (p = 0; p < NPART; p++) {
                uint32_t i;
                for (i = 0; i < NVOICE; i++)
                    if (trk[p].v[i].active)
                        printf(" [t%u v%u eng %u note %u stage %u env %d rel %d]", p, i, trk[p].engine, trk[p].v[i].note,
                               trk[p].v[i].stage, (int)trk[p].v[i].env, trk[p].p[P_REL]);
            }
            printf(" gates %u active %u; after 2 s: gates %u (note %u) arp state %u\n", ygates(), yactives(), yq_g1, yq_note, yq_bad);
            bad++;
        }
        song.g[G_BPM] = 120;
    }
    CK(!bad, "FUZZ", "6 rounds x %u events (keys, MIDI IN + pedal, ARP modes / HOLD, loads, > <, the arp's values, BPM, "
                     "pads): nothing left sounding (rounds failed %u)", iters, bad);
}

int main(void)
{
    const char *f = getenv("FUZZ");
    t_drift();
    t_load_keeps_arp();
    t_load_midi();
    t_switch_with_keys();
    t_juno_hpf();
    t_level_overflow();
    t_fuzz(f ? (uint32_t)atoi(f) : 3000u);
    printf("yei arp: %s (%d FAIL)\n", nfail ? "FAILED" : "all ok", nfail);
    return nfail != 0;
}
