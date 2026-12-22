/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp_latency.h: lnp-host --latency N, how long a key takes to sound, measured inside the program that plays (part of
 * lnp_linux.c; on the board: the command lnp-latency, or LNP_TEST=latency in livenperf.conf). For each Note On:
 *
 *   t_in    the kernel has the note from the USB port (ALSA stamps it; without a stamp, when this program reads it)
 *   t_host  this program hands it to the firmware (after the controller's profile, lnp_ctlr.h, if there is one)
 *   t_play  the first block with its sound is computed
 *   t_dac   that sample leaves for the converter: t_play and what the card still had to play (snd_pcm_delay)
 *   t_adc   the card's own input hears it (only with a cable from LINE OUT to LINE IN: checks t_dac, converters included)
 *
 * NOT in it: the keyboard's own scanning, the USB transfer (a poll of 1 ms at most) and, without the cable, the
 * converter's filter (under 1 ms). --latency N plays the notes itself, from another ALSA client, at random moments of the
 * block; --latency-live N waits for the ones somebody plays. The sound must start at once: the factory's first preset.
 * The control flow arms and collects, the audio flow fills in: handed over by lat.st, release / acquire. */
#define LAT_MAX 1000
#define LAT_TH 300                                        /* a sample over this is sound (-41 dB) */
#define LAT_QUIET 0.150                                   /* silence before a note that counts, seconds */
#define LAT_LOST 1.0
static struct {
    int want, live, n, lost, st;                          /* st 0 idle, 1 armed, 2 sounded, by the audio flow */
    double t_in, t_host, t_play, t_dac, t_adc;            /* t_adc 0: not heard */
    double r[LAT_MAX][5];                                 /* host, play, dac, all, adc: ms */
    double loud, loud_in;                                 /* (the audio flow's: the last loud sample, out and in) */
    double t_next, t_off;                                 /* the notes it plays itself */
    double msg_s, msg_w, tick_s, tick_w;                  /* the controller layer's own time: sum, worst */
    long nmsg, ntick;
    unsigned rnd;
    int nostamp;
    const char *profile;                                  /* the controller's, 0 none */
} lat = { .rnd = 1 };

static void lat_note_in(const uint8_t *b, int n, double t_in)   /* a message for the firmware, about to be handed over */
{
    double t = now_s(), q;
    if (!lat.want || n < 3 || (b[0] & 0xF0) != 0x90 || !b[2] || (b[0] & 15) == 15 || __atomic_load_n(&lat.st, __ATOMIC_ACQUIRE))
        return;
    __atomic_load(&lat.loud, &q, __ATOMIC_RELAXED);
    if (t - q < LAT_QUIET)
        return;                                           /* (something still sounds: not measurable) */
    lat.t_in = t_in > 0 && t_in <= t ? t_in : t, lat.t_host = t, lat.t_adc = 0;
    __atomic_store_n(&lat.st, 1, __ATOMIC_RELEASE);
}
/* the audio flow: a block was computed; queued: frames the card has to play before it (-1: no card) */
static void lat_block(const int16_t *pcm, int frames, long queued)
{
    double t = now_s();
    int i;
    if (!lat.want)
        return;
    for (i = 0; i < 2 * frames && abs(pcm[i]) <= LAT_TH; i++)
        ;
    if (i == 2 * frames)
        return;
    if (__atomic_load_n(&lat.st, __ATOMIC_ACQUIRE) == 1) {
        lat.t_play = t;
        lat.t_dac = t + (double)((queued > 0 ? queued : 0) + i / 2) / opt.rate;
        __atomic_store_n(&lat.st, 2, __ATOMIC_RELEASE);
    }
    __atomic_store(&lat.loud, &t, __ATOMIC_RELAXED);
}
/* the audio flow: n frames read from the card's input, left still in it */
static void lat_input(const int16_t *pcm, int n, long left)
{
    double t = now_s();
    int i;
    if (!lat.want)
        return;
    for (i = 0; i < 2 * n && abs(pcm[i]) <= LAT_TH; i++)
        ;
    if (i == 2 * n)
        return;
    t -= (double)((left > 0 ? left : 0) + n - i / 2) / opt.rate;
    if (__atomic_load_n(&lat.st, __ATOMIC_ACQUIRE) == 2 && t - lat.loud_in > LAT_QUIET && t > lat.t_in) {
        double z = 0;
        __atomic_compare_exchange(&lat.t_adc, &z, &t, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
    }
    lat.loud_in = t;
}
static int lat_cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}
static void lat_line(FILE *f, const char *what, int col, int skip0)
{
    static double v[LAT_MAX];
    double s = 0;
    int i, n = 0;
    for (i = 0; i < lat.n; i++)
        if (!skip0 || lat.r[i][col] > 0)
            s += v[n++] = lat.r[i][col];
    if (!n)
        return;
    qsort(v, (size_t)n, sizeof v[0], lat_cmp);
    fprintf(f, "  %-46s avg %6.2f  median %6.2f  95%% %6.2f  worst %6.2f\n", what, s / n, v[n / 2], v[(n * 95 + 99) / 100 - 1], v[n - 1]);
}
static void lat_report(const char *path)
{
    FILE *f = path ? fopen(path, "a") : stdout;
    int card = strcmp(opt.audio_dev, "none") != 0, i, adc = 0;
    if (!f)
        f = stdout;
    for (i = 0; i < lat.n; i++)
        adc += lat.r[i][4] > 0;
    fprintf(f, "lnp-host latency, %s: %d notes, %d lost, audio %s, %d Hz, %d x %d\n", lat.live ? "played on a keyboard" : "its own notes",
            lat.n, lat.lost, opt.audio_dev, opt.rate, opt.periods, opt.period);
    fprintf(f, "  controller profile: %s; dropouts (xruns): %llu; worst block %.2f ms of %.2f; milliseconds:\n", lat.profile ? lat.profile : "none",
            (unsigned long long)XRUNS(), worst_block_s * 1e3, 1000.0 * opt.period / opt.rate);
    lat_line(f, lat.nostamp ? "note read -> to the firmware" : "note in the kernel -> to the firmware", 0, 0);
    lat_line(f, "to the firmware -> its sound computed", 1, 0);
    lat_line(f, card ? "computed -> out to the converter" : "computed -> its place in the block", 2, 0);
    lat_line(f, card ? "NOTE IN -> SOUND OUT" : "NOTE IN -> SOUND (no card: its queue is missing)", 3, 0);
    if (adc)
        lat_line(f, "note in -> heard on LINE IN (the cable)", 4, 1);
    else if (card)
        fprintf(f, "  nothing heard on the input: no cable from LINE OUT to LINE IN\n");
    if (lat.nmsg)
        fprintf(f, "  the controller layer: a message %.4f ms, worst %.4f; its lights and screen, a pass %.4f ms, worst %.4f\n",
                lat.msg_s / (double)lat.nmsg * 1e3, lat.msg_w * 1e3, lat.ntick ? lat.tick_s / (double)lat.ntick * 1e3 : 0.0, lat.tick_w * 1e3);
    fprintf(f, "  Not included: the keyboard's own scanning and the USB transfer (up to 1 ms).\n");
    if (f != stdout)
        fclose(f);
}
/* the control flow, once a pass: collect, and play the next note (send: how it reaches this program as a keyboard's) */
static void lat_pass(void (*send)(const uint8_t *, int))
{
    double t = now_s(), q;
    uint8_t on[3] = { 0x90, 60, 100 }, off[3] = { 0x80, 60, 0 };
    int st = __atomic_load_n(&lat.st, __ATOMIC_ACQUIRE);
    if (!lat.want)
        return;
    if (st == 2 && t - lat.t_in > 0.120 && lat.n < LAT_MAX) {   /* (time for the cable's way back too) */
        double *r = lat.r[lat.n], a;
        __atomic_load(&lat.t_adc, &a, __ATOMIC_ACQUIRE);
        r[0] = (lat.t_host - lat.t_in) * 1e3, r[1] = (lat.t_play - lat.t_host) * 1e3, r[2] = (lat.t_dac - lat.t_play) * 1e3;
        r[3] = (lat.t_dac - lat.t_in) * 1e3, r[4] = a > 0 ? (a - lat.t_in) * 1e3 : 0;
        lat.n++;
        __atomic_store_n(&lat.st, 0, __ATOMIC_RELEASE);
    } else if (st == 1 && t - lat.t_in > LAT_LOST) {
        lat.lost++;
        __atomic_store_n(&lat.st, 0, __ATOMIC_RELEASE);
    }
    if (lat.t_off > 0 && t >= lat.t_off)
        send(off, 3), lat.t_off = 0;
    if (lat.n + lat.lost >= lat.want) {
        SET_QUIT();
        return;
    }
    __atomic_load(&lat.loud, &q, __ATOMIC_RELAXED);
    if (lat.live || (double)BLOCKS() * opt.period < 2.0 * opt.rate || t - q < LAT_QUIET + 0.05 || t < lat.t_next || st)
        return;
    if (lat.t_next == 0) {                                /* (somewhere in the next 20 ms: every phase of the block) */
        lat.rnd = lat.rnd * 1103515245u + 12345u;
        lat.t_next = t + (double)(lat.rnd >> 16 & 1023u) / 1024.0 * 0.020;
        return;
    }
    send(on, 3), lat.t_off = t + 0.100, lat.t_next = 0;
}
static void lat_layer(double s, int tick)                 /* what the controller layer took */
{
    if (tick)
        lat.tick_s += s, lat.ntick++, lat.tick_w = s > lat.tick_w ? s : lat.tick_w;
    else
        lat.msg_s += s, lat.nmsg++, lat.msg_w = s > lat.msg_w ? s : lat.msg_w;
}
