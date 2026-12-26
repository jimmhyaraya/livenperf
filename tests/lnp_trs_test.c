/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF: the TRS MIDI input against the three faults Felucca fixed in its own input path
 * (hugelton/Felucca #264, #258 and #269), reproduced on SLOOP's code as LIVEnPERF runs it.
 *
 * The model of the FM-1 here, in 0.1 ms ticks:
 *   - the wire: 31250 baud, a byte every 0.32 ms, landing in the 128-byte DMA ring (um_ring) in order;
 *   - TIMER5 polls the ring every 0.5 ms (uart_midi_poll -> um_drain), but not while a half buffer renders:
 *     the poll waits for the render's end (main.c fm1_timer5_irq);
 *   - the audio ISR renders a half buffer (256 frames, 5.8 ms) as 8 blocks of CTL; the MIDI queue is read
 *     at each block (seq.c events_block), with fm1_ms as it is then. A render takes RENDER_MS of the half.
 *
 *  #264 (Felucca: a stale DMA count replayed old bytes as other controllers). SLOOP reads the ring by its
 *       content, never by HRXCNT: a long random stream of notes, CCs, Program Changes, pressure, bends and
 *       realtime, polled at random late moments, must come out exactly as sent, packet for packet.
 *       After an overrun (more than 128 bytes unread, e.g. the flash erased with interrupts off), what
 *       follows the next status byte is read right again.
 *  #258 (Felucca: under CC traffic, clock pulses took late timestamps, the tempo wobbled 119..124).
 *       120 BPM from TRS with CCs saturating the line, renders of 4.5 ms: the BPM shown stays 120,
 *       no pulse is lost, the transport follows the pulses.
 *  #269 (Felucca: the sequencer drifted ~109 ms in 20 minutes on an external clock).
 *       20 minutes at 120 and at 97 BPM (pulses jittered by +-1 ms): the transport's position against
 *       the pulses sent may lag by the input's latency, but it must not grow (< 2 ms over the run). */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_trs: FAIL " __VA_ARGS__); printf("\n"); fails++; } \
                           else { printf("lnp_trs: ok   " __VA_ARGS__); printf("\n"); } } while (0)

static uint32_t rs_ = 12345u;
static uint32_t rnd(uint32_t n) { rs_ = rs_ * 1664525u + 1013904223u; return (rs_ >> 8) % n; }

/* ---- the wire and the ring ---- */
#define WQ (1u << 20)
static uint8_t wire[WQ];
static uint32_t wire_w, wire_r, dma_w;
static void send(uint32_t b) { wire[wire_w++ % WQ] = (uint8_t)b; }
static void dma_byte(void)                               /* one byte off the wire into the ring */
{
    if (wire_r != wire_w) {
        um_ring[dma_w] = wire[wire_r++ % WQ];
        dma_w = (dma_w + 1u) & (UM_RING - 1u);
    }
}
static void ring_reset(void)
{
    uint32_t i;
    memset(&um, 0, sizeof um);
    for (i = 0; i < UM_RING; i++)
        um_ring[i] = UM_EMPTY;
    dma_w = 0;
    wire_r = wire_w = 0;
    mi_r = mi_w;
}

/* ---- #264: the ring read by content ---- */
static void test_ring(void)
{
    static uint32_t want[200000];
    uint32_t nw = 0, got = 0, bad = 0, k, rs = 0, t, last_poll = 0, maxgap = 0;
    ring_reset();
    /* a random stream: channel messages (running status at times), realtime between any two bytes */
    for (k = 0; k < 60000u; k++) {
        uint32_t ch = rnd(16), kind = rnd(7), st, d1 = rnd(128), d2 = rnd(128), n;
        st = (kind == 0 ? 0x90u : kind == 1 ? 0x80u : kind == 2 ? 0xB0u : kind == 3 ? 0xC0u : kind == 4 ? 0xD0u
              : kind == 5 ? 0xE0u : 0xA0u) | ch;
        n = um_len(st);
        if (st != rs || rnd(4) == 0) {
            send(st);
            rs = st;
        }
        if (rnd(9) == 0)
            send(0xFEu);                                 /* active sensing (a merger sends it): ignored */
        send(d1);
        if (n == 2u)
            send(d2);
        want[nw++] = 0x10u | (st >> 4) | st << 8 | d1 << 16 | (n == 2u ? d2 : 0u) << 24;   /* (2.3, QA M23-02: cable 1, TRS) */
        if (nw >= 200000u)
            break;
    }
    /* time: a byte every 3.2 ticks; polls every 5 ticks, but late at random (a render: up to 6 ms; at times 30 ms) */
    for (t = 0; wire_r != wire_w || got < nw; t++) {
        uint32_t due = t % 5u == 0u, late = rnd(1000) < 3u ? 300u : 60u;
        if ((t * 10u) / 32u != ((t + 1u) * 10u) / 32u)
            dma_byte();
        if (due && (t - last_poll >= late || rnd(4) == 0)) {
            if (t - last_poll > maxgap)
                maxgap = t - last_poll;
            last_poll = t;
            um_drain();
            while (mi_r != mi_w) {
                uint32_t p = midi_in_q[mi_r++ % MQ];
                if ((p & 15u) == 0xFu)
                    continue;
                if (got < nw && p != want[got] && bad++ < 3u)
                    printf("  [%u] got %08x want %08x\n", got, p, want[got]);
                got++;
            }
        }
        if (t > 100000000u)
            break;
    }
    CHECK(got == nw && !bad && um.drops == 0,
          "#264: %u messages polled late at random (up to %.1f ms), read by content: %u wrong, %u lost", nw,
          maxgap / 10.0, bad, nw - (got < nw ? got : nw));

    /* an overrun: 200 bytes of notes land with no poll (the flash erased, interrupts off) */
    ring_reset();
    midi_in_lost = 0;
    for (k = 0; k < 67u; k++)
        send(0x90u), send(40u + k % 20u), send(100u);
    for (k = 0; k < 201u; k++)
        dma_byte();
    um_drain();
    while (mi_r != mi_w)
        mi_r++;
    CHECK(midi_in_lost && um.lost, "#264: an overrun is seen: the MIDI notes held end (seq.c), the reader resyncs");
    midi_in_lost = 0;
    for (k = 0; k < 16u; k++)                            /* (8 ms idle) */
        um_drain();
    send(0x91u), send(60u), send(90u), send(0x81u), send(60u), send(0u);
    while (wire_r != wire_w)
        dma_byte();
    for (k = 0; k < 16u; k++)                            /* (8 ms of polls: the reader finds where the DMA is) */
        um_drain();
    {
        uint32_t ok = 0, p;
        while (mi_r != mi_w) {
            p = midi_in_q[mi_r++ % MQ];
            ok |= (p == (0x19u | 0x91u << 8 | 60u << 16 | 90u << 24)) << 0;   /* (2.3: cable 1) */
            ok |= (p == (0x18u | 0x81u << 8 | 60u << 16)) << 1;
        }
        CHECK(ok == 3u, "#264: after an overrun of the ring (200 bytes unread) the next messages come within 8 ms, in order");
    }
}

/* ---- #258 / #269: the external clock through the whole input path ---- */
#define RENDER_T 45u                                     /* ticks of a half spent rendering (4.5 ms) */
static double half_t;                                    /* the next half buffer, in ticks */
static int32_t outb[CTL * 2];

static uint64_t our_pos(void) { return (uint64_t)clk_beat * BEAT_U + clk_pos; }

/* one 0.1 ms tick: the wire, TIMER5, the audio ISR */
static uint32_t tick_n, render_end;
static void tick(void)
{
    uint32_t i;
    if ((tick_n * 10u) / 32u != ((tick_n + 1u) * 10u) / 32u)
        dma_byte();
    if (tick_n % 10u == 0u)
        fm1_ms++;
    if (tick_n >= (uint32_t)half_t) {                    /* a half buffer: its blocks read the queue first */
        for (i = 0; i < HALF_FRAMES / CTL; i++)
            mix_block(outb, CTL);
        half_t += HALF_FRAMES * 10000.0 / FS;
        render_end = tick_n + RENDER_T;
    }
    if (tick_n % 5u == 2u && tick_n >= render_end)       /* 2 kHz, never inside a render (main.c) */
        um_drain();
    tick_n++;
}

static void clock_setup(uint32_t bpm)
{
    ring_reset();
    lnp_mute = 1;                                        /* (silent: the clock is what is measured) */
    song.g[G_SYNC] = 2;                                  /* TRS */
    song.g[G_BPM] = 100;                                 /* (ours, until the clock says) */
    lnp_cin = 0;
    tick_n = 0;
    half_t = 0;
    render_end = 0;
    fm1_ms = 1000;
    (void)bpm;
}

/* bpm for the given minutes: pulses at their exact times (+-1 ms jitter if asked), CCs filling the line if asked.
 * The lag of our position behind the master's, sampled each pulse: its range in the first minute and the last. */
static void clock_run(uint32_t bpm, double minutes, int jitter, int cc_flood, double *lag0, double *lag1,
                      int16_t *bpm_lo, int16_t *bpm_hi, uint32_t *pulses_seen)
{
    double pulse_t = 24.0 * 0.0 + 50.0, iv = 600000.0 / (bpm * 24.0);   /* ticks */
    uint32_t pulses = (uint32_t)(minutes * bpm * 24.0), i = 0, end = (uint32_t)(pulse_t + pulses * iv + 50.0);
    double mn0 = 1e9, mx0 = -1e9, mn1 = 1e9, mx1 = -1e9;
    uint32_t start_tick = 0;
    *bpm_lo = 999, *bpm_hi = -1;
    send(0xFAu);                                         /* START */
    while (tick_n < end) {
        uint32_t at = (uint32_t)(pulse_t + i * iv);
        if (jitter)
            at = (uint32_t)((int32_t)at + (int32_t)rnd(21) - 10);
        if (i < pulses && tick_n >= at) {
            if (!i)
                start_tick = tick_n;
            send(0xF8u);
            i++;
        }
        if (cc_flood && wire_w - wire_r < 4u) {          /* the line kept full: CCs on the SHOW channel's neighbour */
            send(0xB0u | 14u), send(rnd(120)), send(rnd(128));
        }
        tick();
        if (i > 24u * 8u && song.playing && i < pulses) {   /* (after 8 beats: the tempo settled) */
            /* the master's position now: pulses since the first, in units; ours: the transport's */
            double master = (tick_n - start_tick) / iv * MCLK_PULSE_U, lag = (master - (double)our_pos()) /
                            (FS * (double)bpm / 1000.0);   /* ms */
            double sec = (tick_n - start_tick) / 10000.0;
            if (song.g[G_BPM] < *bpm_lo) *bpm_lo = song.g[G_BPM];
            if (song.g[G_BPM] > *bpm_hi) *bpm_hi = song.g[G_BPM];
            if (sec < 60.0) {
                if (lag < mn0) mn0 = lag;
                if (lag > mx0) mx0 = lag;
            } else if (sec > minutes * 60.0 - 60.0) {
                if (lag < mn1) mn1 = lag;
                if (lag > mx1) mx1 = lag;
            }
        }
    }
    lag0[0] = mn0, lag0[1] = mx0, lag1[0] = mn1, lag1[1] = mx1;
    *pulses_seen = mclk.pos / MCLK_PULSE_U + (mclk.have ? 1u : 0u);   /* (modulo 2^32 / MCLK_PULSE_U: see below) */
    send(0xFCu);                                         /* STOP */
    for (i = 0; i < 400u; i++)
        tick();
}

static void test_clock(uint32_t bpm, double minutes, int jitter, int flood, const char *what)
{
    double l0[2], l1[2];
    int16_t lo, hi;
    uint32_t seen, sent = (uint32_t)(minutes * bpm * 24.0);
    uint32_t sent_u = sent - 1u;                         /* (pos wraps at 2^32 units, 10.8 min at 120: wrap-safe in seq.c) */
    clock_setup(bpm);
    clock_run(bpm, minutes, jitter, flood, l0, l1, &lo, &hi, &seen);
    CHECK(lo == (int16_t)bpm && hi == (int16_t)bpm, "%s: the BPM shown stays %u (%d..%d)", what, bpm, lo, hi);
    CHECK(mclk.have && mclk.pos == sent_u * MCLK_PULSE_U && um.drops == 0,
          "%s: every pulse counted (%u sent), nothing dropped (%u)", what, sent, um.drops);
    (void)seen;
    CHECK(l0[1] < 15.0 && l1[1] < 15.0 && l0[0] > -15.0 && l1[0] > -15.0,
          "%s: behind the master by %.1f..%.1f ms (first minute), %.1f..%.1f ms (last)", what, l0[0], l0[1], l1[0], l1[1]);
    CHECK((l1[0] + l1[1]) / 2.0 - (l0[0] + l0[1]) / 2.0 < 2.0 && (l1[0] + l1[1]) / 2.0 - (l0[0] + l0[1]) / 2.0 > -2.0,
          "%s: no drift over %.0f min (%+.2f ms)", what, minutes, (l1[0] + l1[1]) / 2.0 - (l0[0] + l0[1]) / 2.0);
}

int main(void)
{
    harness_init();
    test_ring();
    test_clock(120, 3.0, 0, 1, "#258 120 BPM, CCs filling the line, 4.5 ms renders");
    test_clock(120, 20.0, 1, 0, "#269 120 BPM, 20 min, +-1 ms");
    test_clock(97, 20.0, 1, 0, "#269 97 BPM, 20 min, +-1 ms");
    printf(fails ? "lnp_trs: FAILED\n" : "lnp_trs: ok\n");
    return fails != 0;
}
