/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp-ping: a Launchkey MK4's round trip, and how many lights and texts a second it takes before it falls behind; the
 * same measurement as targets/linux/web/ping.html, without Chrome (same questions, load and limits), so the two compare.
 *   lnp-ping [--out FILE] [--sim US,MS]      --sim: a made-up keyboard, US microseconds a message and MS to answer
 * The way is lnp-host's: the ALSA sequencer, straight out, waiting on its poll descriptor. The question is a setting
 * asked on channel 8, which Novation's guide says is answered on channel 7. Not in it: the keyboard's own key scanning.
 * lnp-host must not run meanwhile (the command lnp-latency sees to it). */
#define _GNU_SOURCE
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if LNP_ALSA
#include <alsa/asoundlib.h>
#endif

#define LOAD 600
static const int STEPS[] = { 150, 300, 600, 1200, 2400, 4800 };
#define NSTEP ((int)(sizeof STEPS / sizeof STEPS[0]))
static double sim_per = -1, sim_rt;                       /* s; < 0: a real one */
static double sim_end, sim_ans;                           /* when the made-up one is free; when its answer comes (0: none) */

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
static void nap(double s)
{
    struct timespec t = { (time_t)s, (long)((s - (double)(time_t)s) * 1e9) };
    if (s > 0)
        nanosleep(&t, 0);
}

/* ---- the way there and back ---- */
#if LNP_ALSA
static snd_seq_t *seq;
static snd_midi_event_t *enc, *dec;
static int port, dc = -1, dp = -1;
static int dev_open(void)                                 /* the "DAW" port of a client "Launchkey ...", else its second */
{
    snd_seq_client_info_t *ci;
    snd_seq_port_info_t *pi;
    if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, 0) < 0)
        return -1;
    snd_seq_nonblock(seq, 1);
    snd_seq_set_client_name(seq, "lnp-ping");
    port = snd_seq_create_simple_port(seq, "ping", SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE | SND_SEQ_PORT_CAP_READ,
                                      SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    snd_midi_event_new(256, &enc);
    snd_midi_event_new(256, &dec);
    snd_midi_event_no_status(dec, 1);
    snd_seq_client_info_alloca(&ci);
    snd_seq_port_info_alloca(&pi);
    snd_seq_client_info_set_client(ci, -1);
    while (dc < 0 && snd_seq_query_next_client(seq, ci) >= 0) {
        int c = snd_seq_client_info_get_client(ci), n = 0;
        if (strncmp(snd_seq_client_info_get_name(ci), "Launchkey", 9))
            continue;
        snd_seq_port_info_set_client(pi, c);
        snd_seq_port_info_set_port(pi, -1);
        while (snd_seq_query_next_port(seq, pi) >= 0)
            if (n++ == 1 || strstr(snd_seq_port_info_get_name(pi), "DAW"))
                dc = c, dp = snd_seq_port_info_get_port(pi);
        if (dc >= 0)
            printf("%s, port %d\n", snd_seq_client_info_get_name(ci), dp);
    }
    if (port < 0 || dc < 0 || snd_seq_connect_from(seq, port, dc, dp) < 0)
        return -1;
    /* (written to without a subscription, as lnp-host does; one to it keeps its output open between messages) */
    return snd_seq_connect_to(seq, port, dc, dp) < 0 ? -1 : 0;
}
static void put(const uint8_t *b, int n)
{
    snd_seq_event_t ev;
    snd_seq_ev_clear(&ev);
    if (b[0] == 0xF0)
        snd_seq_ev_set_sysex(&ev, (unsigned)n, (void *)b);
    else if (snd_midi_event_encode(enc, b, n, &ev) <= 0)
        return;
    snd_seq_ev_set_source(&ev, port);
    snd_seq_ev_set_dest(&ev, (unsigned char)dc, (unsigned char)dp);
    snd_seq_ev_set_direct(&ev);
    snd_seq_event_output_direct(seq, &ev);                /* (no room: lost, as in lnp-host; then a question is, too) */
}
static int answer(double until)                           /* 1: it came before `until` */
{
    struct pollfd f[4];
    int n = snd_seq_poll_descriptors(seq, f, 4, POLLIN);
    for (;;) {
        snd_seq_event_t *ev;
        double left;
        while (snd_seq_event_input(seq, &ev) >= 0 && ev) {
            uint8_t b[256];
            if (ev->type != SND_SEQ_EVENT_SYSEX && snd_midi_event_decode(dec, b, sizeof b, ev) >= 3 && b[0] == 0xB6 && b[1] == 0x1D)
                return 1;
        }
        left = until - now();
        if (left <= 0)
            return 0;
        {
            struct timespec t = { (time_t)left, (long)((left - (double)(time_t)left) * 1e9) };
            ppoll(f, (nfds_t)n, &t, 0);
        }
    }
}
#else
static int dev_open(void) { return -1; }
static void put(const uint8_t *b, int n) { (void)b, (void)n; }
static int answer(double until) { (void)until; return 0; }
#endif
static void send_b(const uint8_t *b, int n)
{
    if (sim_per >= 0) {
        double t = now();
        sim_end = (sim_end > t ? sim_end : t) + sim_per;
        if (b[0] == 0xB7)
            sim_ans = sim_end + sim_rt;
    } else
        put(b, n);
}
static void send3(int a, int b, int c)
{
    uint8_t m[3] = { (uint8_t)a, (uint8_t)b, (uint8_t)c };
    send_b(m, 3);
}
static int came(double until)
{
    double t;
    if (sim_per < 0)
        return answer(until);
    t = sim_ans && sim_ans < until ? sim_ans : until;
    nap(t - now());
    if (!sim_ans || sim_ans > now())
        return 0;
    sim_ans = 0;
    return 1;
}

/* ---- the load: what LIVEnPERF sends, in its proportion (16 pads, 15 buttons, three lines and "show"), dim ---- */
static int rate, li;                                      /* messages a second asked for, 0 none */
static double l_t0, l_n;
static void one(void)
{
    static const uint8_t DR[16] = { 36, 37, 38, 39, 44, 45, 46, 47, 40, 41, 42, 43, 48, 49, 50, 51 };
    static const uint8_t BT[15] = { 0x33, 0x34, 0x73, 0x75, 0x6A, 0x6B, 0x76, 0x68, 0x4A, 0x4D, 0x4B, 0x4C, 0x67, 0x66, 0x69 };
    static const uint8_t DIM[8] = { 7, 11, 15, 23, 31, 39, 47, 55 };
    int k = li % 35, p = li / 35;
    li++;
    if (k < 16)
        send3(0x99, DR[k], DIM[((p >> 3) + k) & 7]);
    else if (k < 31)
        send3(0xB0, BT[k - 16], 1 + (p >> 3 & 1));
    else {
        uint8_t m[40] = { 0xF0, 0x00, 0x20, 0x29, 0x02, 0x14, 6, 0x20, (uint8_t)(k - 31) };
        int n = 9;
        if (k < 34)
            n += snprintf((char *)m + 9, 20, "LINE %d %06d", k - 30, p % 1000000);
        else
            m[6] = 4, m[8] = 0x7F;
        m[n++] = 0xF7;
        send_b(m, n);
    }
}
static void load(int r) { rate = r, l_t0 = now(), l_n = 0; }
static double load_end(void)
{
    double r = l_n / (now() - l_t0);
    rate = 0;
    return r;
}
static void pump(void)                                    /* what is due: every 2 ms or more often */
{
    double w = rate ? (now() - l_t0) * rate : 0;
    w = w < l_n + rate * 0.1 ? w : l_n + rate * 0.1;
    while (l_n < w)
        one(), l_n++;
}
static int wait_ans(double until, int want)               /* the load goes on; want 0: only the time passes */
{
    double t;
    while ((t = now()) < until) {
        double s = rate && t + 0.002 < until ? t + 0.002 : until;
        pump();
        if (want ? came(s) : (nap(s - now()), 0))
            return 1;
    }
    return 0;
}
static double ping(double max)                            /* ms, -1 lost */
{
    double t = now();
    sim_ans = 0;
    send3(0xB7, 0x1D, 0);
    return wait_ans(t + max, 1) ? (now() - t) * 1e3 : -1;
}
static void settle(void)
{
    int i, ok = 0;
    wait_ans(now() + 0.3, 0);
    for (i = 0; i < 60 && ok < 5; i++) {
        double t = ping(1);
        ok = t >= 0 && t < 20 ? ok + 1 : 0;
        wait_ans(now() + 0.02, 0);
    }
}

typedef struct { int n, lost; double med, p99, max, end; } stat_t;   /* end: the last third's median */
static int cmp(const void *a, const void *b) { double x = *(const double *)a - *(const double *)b; return (x > 0) - (x < 0); }
static double med_of(const double *a, int n, double q, int *lost)
{
    double b[600];
    int i, k = 0;
    for (i = 0; i < n; i++)
        if (a[i] >= 0)
            b[k++] = a[i];
    if (lost)
        *lost = n - k;
    qsort(b, (size_t)k, sizeof b[0], cmp);
    i = (int)(q * k);
    return k ? b[i < k ? i : k - 1] : -1;
}
static stat_t stat_of(const double *a, int n)
{
    stat_t s;
    int k = (n + 2) / 3;
    s.n = n;
    s.med = med_of(a, n, 0.5, &s.lost), s.p99 = med_of(a, n, 0.99, 0), s.max = med_of(a, n, 1, 0);
    s.end = med_of(a + n - k, k, 0.5, 0);
    return s;
}
static double A[600];
static stat_t series(int n)
{
    int i, gone = 0;
    for (i = 0; i < n && gone < 10; i++) {
        A[i] = ping(0.5);
        gone = A[i] < 0 ? gone + 1 : 0;
        wait_ans(now() + 0.001 + (rand() % 7000) * 1e-6, 0);
    }
    return stat_of(A, i);
}
static void say(FILE *f, const char *t, stat_t s)
{
    fprintf(f, "%s: %d questions, median %.2f, 99%% %.2f, worst %.2f ms, no answer %d", t, s.n, s.med, s.p99, s.max, s.lost);
}
static const char *mark(double v, double good, double bad) { return v <= good ? "GOOD  " : v <= bad ? "SO-SO " : "BAD   "; }

int main(int argc, char **argv)
{
    const char *out = 0;
    stat_t r, b, s[2 * NSTEP];
    double real[2 * NSTEP], br, up;
    int i, k, ns = 0, at[2 * NSTEP], ok[2 * NSTEP], best = 0, again = 1;
    FILE *f;
    for (i = 1; i < argc; i++) {
        double us;
        if (!strcmp(argv[i], "--out") && i + 1 < argc)
            out = argv[++i];
        else if (!strcmp(argv[i], "--sim") && i + 1 < argc && sscanf(argv[++i], "%lf,%lf", &us, &sim_rt) == 2)
            sim_per = us * 1e-6, sim_rt *= 1e-3;
        else
            return fprintf(stderr, "usage: lnp-ping [--out FILE] [--sim US,MS]\n"), 2;
    }
    f = out ? fopen(out, "a") : stdout;
    if (!f)
        return perror(out), 2;
    if (sim_per < 0 && dev_open() < 0) {
        fprintf(f, "Launchkey round trip: no Launchkey found\n");
        return 1;
    }
    send3(0x9F, 0x0C, 127), send3(0xB6, 0x1D, 1), send3(0xB6, 0x54, 1);
    wait_ans(now() + 0.3, 0);
    r = series(20);
    if (r.lost == r.n) {
        send3(0x9F, 0x0C, 0);
        fprintf(f, "Launchkey round trip: it answers nothing\n");
        return 1;
    }
    r = series(500);
    for (i = 0; i < NSTEP;) {
        double t0 = now();
        int lost = 0;
        load(STEPS[i]);
        for (k = 0; k < 600 && now() - t0 < 3 && lost < 2; k++) {
            A[k] = ping(1), lost += A[k] < 0;
            wait_ans(now() + 0.005 + (rand() % 4000) * 1e-6, 0);
        }
        real[ns] = load_end(), s[ns] = stat_of(A, k), at[ns] = STEPS[i];
        ok[ns] = !s[ns].lost && k > 5 && s[ns].end <= r.med + 5 && real[ns] >= STEPS[i] * 0.9;
        settle();
        if (ok[ns++])
            best = STEPS[i++], again = 1;
        else if (again)
            again = 0;                                    /* (once more: a hiccup is not the limit) */
        else
            break;
    }
    load(best ? best < LOAD ? best : LOAD : STEPS[0]);
    wait_ans(now() + 0.3, 0);
    b = series(best ? 500 : 60);
    br = load_end();
    settle();
    for (i = 36; i < 52; i++)
        send3(0x99, i, 0);
    send3(0xB6, 0x54, 0), send3(0x9F, 0x0C, 0);
    up = b.med > r.med ? b.med - r.med : 0;
    fprintf(f, "Launchkey round trip%s (targets/linux/lnp_ping.c; not the key scanning):\n", sim_per >= 0 ? ", SIMULATED" : "");
    fprintf(f, "  %sat rest, median               %.2f ms   (good to 3, bad over 8)\n", mark(r.med, 3, 8), r.med);
    fprintf(f, "  %sat rest, 99%%                  %.2f ms   (good to 10, bad over 25)\n", mark(r.p99, 10, 25), r.p99);
    fprintf(f, "  %squestions without an answer   %d of %d\n", mark(r.lost + b.lost, 0, 1), r.lost + b.lost, r.n + b.n);
    fprintf(f, "  %slater with lights and texts   %.2f ms   (good to 2, bad over 10)\n", mark(up, 2, 10), up);
    fprintf(f, "  %swith lights and texts, 99%%    %.2f ms   (good to 10, bad over 25)\n", mark(b.p99, 10, 25), b.p99);
    fprintf(f, "  %slights and texts a second     %s%d   (good from 600, bad under 300; LIVEnPERF's busiest second: 121)\n",
            mark(-best, -600, -300), best == STEPS[NSTEP - 1] ? "over " : "", best);
    say(f, "    at rest", r), fprintf(f, "\n    with %.0f a second", br), say(f, "", b), fputc('\n', f);
    for (i = 0; i < ns; i++) {
        fprintf(f, "      %d a second (sent %.0f)", at[i], real[i]), say(f, "", s[i]);
        fprintf(f, ", at the end %.2f: %s\n", s[i].end, ok[i] ? "keeps up" : "falls behind");
    }
    return out ? fclose(f) != 0 : 0;
}
