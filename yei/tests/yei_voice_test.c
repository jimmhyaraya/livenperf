/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: a voice's joins and ends, on every preset of the eleven synths, through the real panel, MIDI and mix
 * (jr_load_q, midi_in_q, mix_block). A click is what a join adds to the sound: the bursts over 4 kHz (RMS of 32 samples)
 * and the largest second difference right at it, against the sound's own (its attack from silence, 60 ms before).
 *   LOAD     a preset, a synth: four notes held, the next preset (of the list; of another synth) loaded: the old sound goes
 *            on whole and fades (voice.c snd_old). Its keys go up meanwhile, so nothing else sounds in the window. A load
 *            half written when the audio interrupts it: not heard, sample for sample
 *   FADE     notes played during that fade: never lost, a short one as long as it was held, all on the new sound; a run of
 *            loads lands on the last
 *   AGAIN    the same note 20 ms after its release and while held; more notes than voices; UNISON played staccato
 *   END      no voice falls from its held level in one block (REL 0, GATE); CC 120 neither, and it ends them all; notes of
 *            one part taking another's voices: the budget kept
 *   J-PRO    no DC in the synced sounds; J-CZ1 (its new engine) neither. J-B3: eight loud notes through the rotary
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_voice_test tests/yei_voice_test.c -lm
 * STEP=n: every n-th preset (the sanitizers' run); VERBOSE=1: every case over its limit */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"
#include <sys/wait.h>

static int vfails, verbose;
#define CHK(ok, ...) do { printf("yei voice: "); printf(__VA_ARGS__); printf("  %s\n", (ok) ? "ok" : "FAIL"); vfails += !(ok); } while (0)

#define MAXN (FS * 2)
static int32_t o[2 * CTL];
static float L[MAXN], H[MAXN], S[MAXN];                /* the left channel, over 4 kHz; left less right */
static uint32_t nx, nblk;
static void blk(void)
{
    static double z1, z2, b0, a1, a2;
    uint32_t i;
    if (b0 == 0) {                                      /* a 2-pole high-pass, 4 kHz */
        double w = tan(3.14159265358979 * 4000 / FS), n = 1 / (1 + sqrt(2) * w + w * w);
        b0 = n;
        a1 = 2 * (w * w - 1) * n;
        a2 = (1 - sqrt(2) * w + w * w) * n;
    }
    mix_block(o, CTL);
    host_ticks += CTL * 1000000u / FS;
    if (nblk++ % 2u == 0u)
        fm1_ms += 1u;
    for (i = 0; i < CTL; i++) {
        double x = o[2 * i], y = b0 * x + z1;
        z1 = -2 * b0 * x - a1 * y + z2;
        z2 = b0 * x - a2 * y;
        if (nx < MAXN) {
            L[nx] = (float)x;
            S[nx] = (float)(o[2 * i] - o[2 * i + 1]);
            H[nx++] = (float)y;
        }
    }
}
static void run(uint32_t n) { while (n--) blk(); }
#define MS(x) ((uint32_t)((x) * FS / 1000 / CTL))
static double hf(int a, int b)                          /* the loudest 32 samples over 4 kHz of a .. b */
{
    double m = 0;
    int i, k;
    a = a < 0 ? 0 : a;
    b = b > (int)nx ? (int)nx : b;
    for (i = a; i + 32 <= b; i += 8) {
        double e = 0;
        for (k = 0; k < 32; k++)
            e += (double)H[i + k] * H[i + k];
        m = e > m ? e : m;
    }
    return sqrt(m / 32);
}
static double d2(int a, int b)                          /* the largest second difference of a .. b */
{
    double m = 0;
    int i;
    a = a < 0 ? 0 : a;
    b = b > (int)nx ? (int)nx : b;
    for (i = a; i + 2 < b; i++) {
        double d = fabs(L[i + 2] - 2 * L[i + 1] + L[i]);
        m = d > m ? d : m;
    }
    return m;
}
static void md(uint32_t st, uint32_t a, uint32_t b) { midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | a << 16 | b << 24; }
static void on(uint32_t n) { md(0x90, n, 100); }
static void off(uint32_t n) { md(0x80, n, 0); }
static uint32_t sounding(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[0].v[i].active != 0;
    return n;
}
static uint32_t sounding_all(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active != 0;
    return n;
}
static void quiet(void)
{
    uint32_t i;
    run(12);
    midi_silence_track(0);
    for (i = 0; i < 3000u && sounding(); i++)
        blk();
    run(MS(60));
}
static int uni;
static void dry(void)                                   /* the sends off (they smear a click), J-106's chorus too */
{
    trk[0].p[P_REV] = trk[0].p[P_DLY] = trk[0].p[P_CHOR] = 0;
    if (uni)
        trk[0].p[P_VOICE] = V_UNISON;
}
static void sound(uint32_t idx) { jr_load_q(idx, 1); dry(); }
static void rec(void) { nx = 0; run(4); }              /* (some silence first: an attack counts whole) */

/* the presets: JR_NLIST lists (the synths), YEI_NPRESET numbers with holes */
static int is_preset(uint32_t i)
{
    char n[17];
    return i < YEI_NPRESET && i / YEI_GSIZE != YEI_GU && jr_name_of(i, n);
}
static uint32_t next_preset(uint32_t i)                 /* the next of its list */
{
    uint32_t l = jr_list_of(i), k = i;
    do
        k = (k + 1u) % YEI_NPRESET;
    while (!is_preset(k) || jr_list_of(k) != l);
    return k;
}
static uint32_t other_synth(uint32_t i)                 /* one of the next synth's */
{
    uint32_t l = jr_list_of(i), k;
    do
        l = (l + 1u) % JR_NLIST;
    while (l == JR_LUSER || !jr_list_len(l));           /* (a list may be empty: J-BEAT's) */
    k = jr_list_at(l, i * 7u % jr_list_len(l));
    return is_preset(k) ? k : jr_list_at(l, 0);
}

/* per synth: cases, how many over the limit, the worst ratio */
typedef struct { uint32_t n, bad; double worst; uint32_t at; } tally_t;
static tally_t T[8][JR_NLIST + 1];
static void add(uint32_t k, uint32_t idx, double v, double ref, double floor_, double lim)
{
    double x = v / (ref > floor_ ? ref : floor_);
    tally_t *t = &T[k][jr_list_of(idx) % (JR_NLIST + 1u)];
    t->n++;
    if (x > lim) {
        t->bad++;
        if (verbose)
            printf("    case %u preset %u: %.0f against %.0f (x%.2f)\n", (unsigned)k, (unsigned)idx, v, ref, x);
    }
    if (x > t->worst) {
        t->worst = x;
        t->at = idx;
    }
}
static void verdict(uint32_t k, const char *what, double lim)
{
    uint32_t l, n = 0, bad = 0;
    double w = 0;
    char b[24], wl[24] = "-";
    for (l = 0; l <= JR_NLIST; l++) {
        n += T[k][l].n;
        bad += T[k][l].bad;
        if (T[k][l].worst > w) {
            w = T[k][l].worst;
            jr_label(T[k][l].at, b);
            snprintf(wl, sizeof wl, "%s %.10s", ENGINES[eng_idx(YEI_GROUPS[T[k][l].at / YEI_GSIZE].engi)]->name, b);
        }
    }
    CHK(!bad && n, "%-66s %4u of %4u over x%.1f, worst x%.1f (%s)", what, (unsigned)bad, (unsigned)n, lim, w, wl);
}

static const uint8_t CH[4] = {48, 55, 60, 64}, C8[10] = {40, 47, 52, 56, 59, 64, 68, 71, 76, 80};
enum { K_PRE, K_SYN, K_WAIT, K_AGAIN, K_STEAL, K_UNI, K_END, K_CUT };

static void t_load(uint32_t idx, uint32_t idx2, uint32_t kind)
{
    uint32_t i, e;
    double h, d;
    quiet();
    sound(idx);
    run(MS(30));
    for (i = 0; i < 4u; i++)
        on(CH[i]);
    run(MS(150));
    rec();
    run(MS(80));
    h = hf(200, (int)nx);
    d = d2(200, (int)nx);
    if (h < 8 && d < 32)
        return;                                         /* (it has faded by itself: nothing to cut) */
    e = nx;
    sound(idx2);
    run(1);
    for (i = 0; i < 4u; i++)
        off(CH[i]);
    run(MS(20));
    add(kind, idx, hf((int)e - 32, (int)nx), h, 40, 2);
    add(kind, idx, d2((int)e - 3, (int)nx), d, 100, 2);
}

/* (QA Y06-01) keys pressed during the fade: they enter together when it ends, two on one voice in a mono or UNISON
 * preset; nothing of the old sound with them: as those keys after the new one alone, from silence. Over the limit it is
 * tried again, up to 4 times, a few blocks later: the free-running oscillators and LFO (0.6.4) start elsewhere, so two
 * edges may fall together once by chance; a click of the change is there every time (the smallest try counts) */
static double wait_try(uint32_t idx, uint32_t idx2, uint32_t late)
{
    uint32_t i, k;
    double d[2], h[2], x = 0, y = 0, a;
    for (k = 0; k < 2u; k++) {
        quiet();
        sound(k ? idx : idx2);
        run(MS(30) + late);
        if (k) {
            for (i = 0; i < 4u; i++)
                on(CH[i]);
            run(MS(150));
            rec();
            run(MS(80));
            h[1] = hf(200, (int)nx), d[1] = d2(200, (int)nx);
            sound(idx2);
            for (i = 0; i < 4u; i++)
                off(CH[i]);
        } else
            rec();
        run(1);
        trk[0].lfo_ph = 0;                              /* (QA Y63-02) a free LFO from the same place both times: an S&H */
        for (i = 0; i < 4u; i++)                        /* step in one window alone read as a click */
            on(CH[i] + 1u);
        i = k ? nx : 0;
        run(MS(20));
        if (!k)
            h[0] = hf(0, (int)nx), d[0] = d2(0, (int)nx);
        else {
            a = h[0] > h[1] ? h[0] : h[1];
            x = hf((int)i, (int)nx) / (a > 40 ? a : 40);
            a = d[0] > d[1] ? d[0] : d[1];
            y = d2((int)i, (int)nx) / (a > 120 ? a : 120);
        }
    }
    return x > y ? x : y;
}
static void t_wait(uint32_t idx, uint32_t idx2)
{
    uint32_t n;
    double x = 1e9, a;
    for (n = 0; n < 4u && x > 2.5; n++) {
        a = wait_try(idx, idx2, 11u * n);
        x = a < x ? a : x;
    }
    add(K_WAIT, idx, x, 1, 0, 2.5);
}

/* the second difference right at a join, the smaller of two tries a block apart: a wave's own edge may fall on one of
 * them by chance, a click is there both times */
static double join_(uint32_t e) { return d2((int)e - 4, (int)e + 3); }
static double more(double r, int a, int b) { double x = d2(a, b); return x > r ? x : r; }   /* (the sound's own, on) */
static double least(double a, double b) { return a < b ? a : b; }
static void t_again(uint32_t idx)
{
    uint32_t i, k, e, e2;
    double r, r2, j[4] = {1e9, 1e9, 1e9, 1e9};
    quiet();
    sound(idx);
    run(MS(30));
    rec();
    on(60);
    run(MS(200));
    r = d2(0, (int)nx);
    for (k = 0; k < 2u; k++) {
        off(60);
        run(MS(20) + k);
        e = nx;
        on(60);                                         /* 20 ms after its key */
        run(MS(60) + k);
        e2 = nx;
        on(60);                                         /* .. and while held */
        run(MS(60));
        j[0] = least(j[0], join_(e));
        j[1] = least(j[1], join_(e2));
        r = more(r, (int)e2 + 40, (int)nx);
    }
    add(K_AGAIN, idx, j[0], r, 120, 2);
    add(K_AGAIN, idx, j[1], r, 120, 2);
    for (i = 0, r = 0; i < 2u; i++) {                   /* more notes than voices */
        quiet();
        rec();
        on(C8[8u + i]);
        run(MS(80));
        r2 = d2(0, (int)nx);
        r = r2 > r ? r2 : r;
    }
    for (k = 0; k < 2u; k++) {
        quiet();
        rec();
        for (i = 0; i < 8u; i++)
            on(C8[i]);
        run(MS(120) + k);
        r2 = d2(0, (int)nx);
        r = r2 > r ? r2 : r;
        e = nx;
        on(C8[8]);
        run(MS(30) + k);
        e2 = nx;
        on(C8[9]);
        run(MS(30));
        r = more(r, (int)e2 + 40, (int)nx);
        j[2] = least(j[2], join_(e));
        j[3] = least(j[3], join_(e2));
    }
    add(K_STEAL, idx, j[2], r, 120, 2);
    add(K_STEAL, idx, j[3], r, 120, 2);
    if (jr_list_of(idx) && !ENGINES[trk[0].engine]->oneshot) {   /* (J-106 has no UNISON, hits neither) */
        static const uint8_t U[3] = {52, 55, 48};
        uni = 1;
        dry();
        for (i = 0, r = 0; i < 3u; i++) {
            quiet();
            rec();
            on(U[i]);
            run(MS(150));
            r2 = d2(0, (int)nx);
            r = r2 > r ? r2 : r;
            off(U[i]);
        }
        j[0] = j[1] = 1e9;
        for (k = 0; k < 2u; k++) {
            quiet();
            rec();
            on(52);
            run(MS(150));
            off(52);
            run(MS(15) + k);
            e = nx;
            on(55);
            run(MS(150));
            off(55);
            run(MS(15) + k);
            e2 = nx;
            on(48);
            run(MS(20));
            j[0] = least(j[0], join_(e));
            j[1] = least(j[1], join_(e2));
        }
        add(K_UNI, idx, j[0], r, 150, 2);
        add(K_UNI, idx, j[1], r, 150, 2);
        uni = 0;
    }
}

/* a voice's fall in one block, of its held level: from the key's release, from CC 120 (100: all of it at once) */
static uint32_t cut_on;                                 /* voices still there 9 ms after CC 120 */
static void t_end(uint32_t idx)
{
    uint32_t k, i, b;
    if (ENGINES[eng_idx(YEI_GROUPS[idx / YEI_GSIZE].engi)]->oneshot)
        return;
    for (k = 0; k < 2u; k++) {
        double w = 0;
        int32_t held, last;
        quiet();
        sound(idx);
        run(MS(30));
        on(60);
        run(MS(150));
        for (i = 0; i < NVOICE && !(trk[0].v[i].active && trk[0].v[i].note == 60u); i++)
            ;
        held = last = i < NVOICE ? trk[0].v[i].env_out : 0;
        if (held < 1000)
            continue;                                   /* (it has faded by itself) */
        if (k)
            md(0xB0, 120, 0);
        else
            off(60);
        if (k || !ENGINES[trk[0].engine]->ownenv)       /* (FM6: its operators' own levels end it) */
            for (b = 0; b < 12u; b++) {
                int32_t a;
                blk();
                a = trk[0].v[i].active ? trk[0].v[i].env_out : 0;
                w = last - a > w ? last - a : w;
                last = a;
            }
        add(k ? K_CUT : K_END, idx, 100.0 * w / held, 1, 1, 60);
        cut_on += k && sounding();
    }
}

/* ---- the load's fade, one synth to each other ---- */
static uint32_t first_of(uint32_t l) { return jr_list_at(l, 0); }
#define NOT_A_SYNTH(l) ((l) == JR_LUSER || !jr_list_len(l))      /* (J-BEAT's list is empty) */
static void t_fade(void)
{
    uint32_t l, at, bad_lost = 0, bad_len = 0, bad_eng = 0, bad_stuck = 0, bad_held = 0, bad_late = 0, n = 0, i, b;
    for (l = 0; l < JR_NLIST; l++)
        for (at = 0; at < 7u; at++) {                   /* a short note `at` blocks after the load, 3 blocks long */
            uint32_t from, to, start = 0, len = 0, gate_was = 0;
            if (NOT_A_SYNTH(l))
                continue;
            from = first_of(l);
            to = at & 1u ? next_preset(from) : other_synth(from);
            quiet();
            sound(from);
            run(MS(30));
            on(48);
            on(60);
            run(MS(100));
            sound(to);
            for (b = 0; b < 40u; b++) {
                uint32_t g = 0;
                if (b == at)
                    on(67);
                if (b == at + 3u)
                    off(67);
                if (b == at + 1u)
                    on(72);
                blk();
                for (i = 0; i < NVOICE; i++)
                    if (trk[0].v[i].active && trk[0].v[i].gate && trk[0].v[i].note == 67u)
                        g = 1;
                if (g && !start)
                    start = b + 1u, bad_eng += trk[0].engine != trk[0].eng_req;
                len += g;
                gate_was = g;
            }
            n++;
            if (trk_vmode(&trk[0]) == V_POLY && trk[0].p[P_VOICE] == V_POLY) {
                bad_lost += !start;
                bad_late += start && start > at + 1u + 8u;
                bad_len += start && (len < 2u || len > 4u);
                for (i = 0; i < NVOICE && !(trk[0].v[i].active && trk[0].v[i].note == 72u); i++)
                    ;
                bad_held += i == NVOICE && !ENGINES[trk[0].engine]->oneshot && trk[0].p[P_SUS] > 0;
            }
            if (verbose && trk[0].p[P_VOICE] == V_POLY && (!start || len < 2u || len > 4u))
                printf("    fade: preset %u -> %u, block %u: starts %u, %u blocks\n", (unsigned)from, (unsigned)to, (unsigned)at, (unsigned)start, (unsigned)len);
            bad_stuck += gate_was;
            off(72);
            off(48);
            off(60);
            run(4);
            for (i = 0; i < NVOICE; i++)
                bad_stuck += trk[0].v[i].active && trk[0].v[i].gate;
        }
    CHK(!bad_lost && !bad_eng && !bad_late, "a short note 0 .. 6 blocks after a load (%u cases): %u lost, %u on the old synth, %u later than 8 blocks",
        (unsigned)n, (unsigned)bad_lost, (unsigned)bad_eng, (unsigned)bad_late);
    CHK(!bad_len && !bad_stuck && !bad_held, ".. it lasts as long as its key (a block less, one more): %u wrong; a held one sounds on: %u not; nothing left held: %u",
        (unsigned)bad_len, (unsigned)bad_held, (unsigned)bad_stuck);
}
static void t_run_of_loads(void)
{
    static int16_t want[P_COUNT];
    uint32_t l, k, i, gap, bad = 0, silent = 0, n = 0;
    for (l = 0; l < JR_NLIST; l++)
        for (gap = 0; gap < 4u; gap++) {                /* a load every 0 .. 3 blocks, a key held */
            uint32_t idx, last = 0;
            if (NOT_A_SYNTH(l))
                continue;
            quiet();
            idx = first_of(l);
            sound(idx);
            run(MS(20));
            on(60);
            run(MS(60));
            for (k = 0; k < 9u; k++) {
                last = idx = k % 3u == 2u ? other_synth(idx) : next_preset(idx);
                sound(idx);
                memcpy(want, trk[0].p, sizeof want);
                run(gap);
            }
            run(20);
            n++;
            bad += trk[0].engine != eng_idx(YEI_GROUPS[last / YEI_GSIZE].engi) || trk[0].xf_on ||
                   memcmp(want, trk[0].p, sizeof want) || jr_cur(&trk[0]) != last;
            for (i = 0; i < NVOICE && !trk[0].v[i].active; i++)
                ;
            silent += i == NVOICE;
            off(60);
        }
    CHK(!bad && !silent, "nine loads in a row, 0 .. 3 blocks apart (%u runs): the last one plays, whole: %u not; the key held sounds: %u not",
        (unsigned)n, (unsigned)bad, (unsigned)silent);
}
/* the voice budget: eight notes on a part, then eight on another take them: two more than the budget at most (those given
 * up fading out, 3 ms), then the budget; nothing left once the keys are up */
static void t_budget(void)
{
    uint32_t l, m, i, b, w = 0, late = 0, stuck = 0, n = 0;
    for (l = 0; l < JR_NLIST; l++)
        for (m = 0; m < JR_NLIST; m++) {
            uint32_t x;
            if (NOT_A_SYNTH(l) || NOT_A_SYNTH(m))
                continue;
            quiet();
            for (i = 0; i < 2u; i++) {
                song.sel = (uint8_t)i;
                jr_load_q(first_of(i ? m : l), 1);
                trk[i].p[P_VOICE] = V_POLY;
                trk[i].p[P_AMODE] = trk[i].p[P_MUTE] = 0;
            }
            song.sel = 0;
            run(20);
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], C8[i], 100);
            run(40);
            for (b = 0; b < 40u; b++) {
                if (b % 2u == 0u && b < 16u)
                    trk_note_on(&trk[1], C8[b / 2u] + 1u, 100);
                blk();
                x = sounding_all();
                w = x > w ? x : w;
                late += b > 20u && x > NVOICE;
            }
            for (i = 0; i < 8u; i++) {
                trk_note_off(&trk[0], C8[i]);
                trk_note_off(&trk[1], C8[i] + 1u);
            }
            for (b = 0; b < 40000u && sounding_all(); b++)
                blk();
            stuck += sounding_all() != 0;
            n++;
        }
    CHK(w <= NVOICE + 2u && !late && !stuck, "eight notes on a part, eight on another (%u pairs of synths): %u voices at most, over the budget later: %u, left sounding: %u",
        (unsigned)n, (unsigned)w, (unsigned)late, (unsigned)stuck);
}
/* the audio interrupts a load half written: what sounds is the old sound, exactly (two processes, the same start) */
static void t_half(void)
{
    uint32_t l, bad = 0, n = 0;
    for (l = 0; l < JR_NLIST; l++) {
        uint32_t idx, h[2], w, i, b;
        if (NOT_A_SYNTH(l))
            continue;
        idx = first_of(l);
        quiet();
        sound(idx);
        run(MS(30));
        for (i = 0; i < 4u; i++)
            on(CH[i]);
        run(MS(60));
        fflush(stdout);
        for (w = 0; w < 2u; w++) {
            int fd[2], st;
            if (pipe(fd))
                exit(2);
            if (!fork()) {
                uint32_t x = 2166136261u;
                track_t *t = &trk[0];
                if (w) {                                /* (as ui.c apply_preset_rec, the audio in the middle of it) */
                    load_begin(t, UNDO_SOUND);
                    for (i = 0; i < P_COUNT; i++)
                        if (!param_kept(i) && i < P_E0)
                            t->p[i] = TP[i].def;
                    t->p[P_ATK] = 90;
                    t->p[P_SUS] = 20;
                    t->p[P_ED_FLT] = -40;
                    t->p[P_LEVEL] = 40;
                    for (i = 0; i < 8u; i++)
                        t->p[P_E0 + i] = ENGINES[t->engine]->edit[i].max;
                }
                for (b = 0; b < 10u; b++) {
                    blk();
                    for (i = 0; i < 2u * CTL; i++)
                        x = (x ^ (uint32_t)o[i]) * 16777619u;
                }
                if (write(fd[1], &x, 4) != 4)
                    _exit(2);
                _exit(0);
            }
            close(fd[1]);
            if (read(fd[0], &h[w], 4) != 4)
                exit(2);
            close(fd[0]);
            wait(&st);
        }
        n++;
        bad += h[0] != h[1];
    }
    CHK(!bad, "a load half written when the audio comes: %u of %u synths heard it (10 blocks, sample for sample)", (unsigned)bad, (unsigned)n);
}

/* the DC of one voice (track_render, before the mix's own DC blocker), % of its RMS, after 100 ms */
static double dc_of(uint32_t idx)
{
    double s = 0, q = 0;
    uint32_t i, b, n = 0;
    quiet();
    sound(idx);
    trk[0].p[P_LD_PIT] = trk[0].p[P_LD_FLT] = 0;
    run(MS(30));
    on(60);
    run(MS(100));
    for (b = 0; b < 700u; b++) {
        track_render(&trk[0], o, CTL);
        for (i = 0; i < CTL; i++, n++) {
            s += o[i];
            q += (double)o[i] * o[i];
        }
    }
    return q / n > 100 ? 100 * fabs(s / n) / sqrt(q / n) : 0;
}

int main(void)
{
    uint32_t i, l, step = getenv("STEP") ? (uint32_t)atoi(getenv("STEP")) : 1u, n = 0, seen[JR_NLIST + 1u];
    verbose = getenv("VERBOSE") != 0;
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    song.master_q12 = 1400;                             /* (under the limiter: it would hide or make steps) */
    run(100);
    memset(seen, 0, sizeof seen);
    for (i = 0; i < YEI_NPRESET; i++) {
        if (!is_preset(i) || seen[jr_list_of(i)]++ % step)
            continue;
        n++;
        t_load(i, next_preset(i), K_PRE);
        t_load(i, other_synth(i), K_SYN);
        t_wait(i, next_preset(i));
        t_again(i);
        t_end(i);
    }
    printf("yei voice: %u presets\n", (unsigned)n);
    verdict(K_PRE, "LOAD: the next preset over four notes", 2);
    verdict(K_SYN, "LOAD: another synth over four notes", 2);
    verdict(K_WAIT, "LOAD: four other notes during the fade, as those alone", 2.5);
    verdict(K_AGAIN, "AGAIN: the same note 20 ms after its key, and while held", 2);
    verdict(K_STEAL, "AGAIN: a ninth and a tenth note", 2);
    verdict(K_UNI, "AGAIN: UNISON, staccato", 2);
    verdict(K_END, "END: % of the held level a voice falls in a block at key up", 60);
    verdict(K_CUT, "END: .. at CC 120", 60);
    CHK(!cut_on, "END: 9 ms after CC 120: %u sounds go on", (unsigned)cut_on);
    quiet();
    t_fade();
    t_run_of_loads();
    t_half();
    t_budget();
    for (l = 0; l < JR_NLIST; l++) {                    /* J-PRO's synced sounds, all of J-CZ1's */
        uint32_t e = l == JR_LUSER || !jr_list_len(l) ? 0 : YEI_GROUPS[first_of(l) / YEI_GSIZE].engi, k, w = 0, m = 0;
        double x, mx = 0;
        if (e != ENGI_POLYMOD && e != ENGI_PHASE)
            continue;
        for (k = 0; k < jr_list_len(l); k += step) {
            uint32_t idx = jr_list_at(l, k);
            x = dc_of(idx);
            m++;
            if (x > mx)
                mx = x, w = idx;
        }
        CHK(mx < 15, "%s: a voice's DC, %u sounds: %.1f %% of its RMS at most (preset %u)", ENGINES[e]->name, (unsigned)m, mx, (unsigned)w);
    }
    {   /* J-B3 / J-FISA: the rotary's pan, (L - R) / (L + R), sweeps slowly: a jump is a product that wrapped */
        static const uint8_t C[3][8] = {{36, 43, 48, 52, 55, 60, 64, 67}, {48, 52, 55, 60, 64, 67, 72, 76},
                                        {24, 36, 43, 48, 60, 72, 84, 96}};
        uint32_t bad = 0, m = 0, k, c;
        double wj = 0, ws = 0;
        for (i = 0; i < YEI_NPRESET; i++) {
            uint32_t e = is_preset(i) ? eng_idx(YEI_GROUPS[i / YEI_GSIZE].engi) : 0;
            if (e != ENGI_TONE && e != ENGI_WHEEL)
                continue;
            for (c = 0; c < 3u; c++) {
                double was = 9, j = 0;
                quiet();
                sound(i);
                run(MS(30));
                nx = 0;
                for (k = 0; k < 8u; k++)
                    md(0x90, C[c][k], 127);
                run(MS(1500));
                m++;
                for (k = 0; k < nx; k++) {
                    double sum = 2 * L[k] - S[k], r = fabs(sum) > 4000 ? S[k] / sum : 9;
                    if (r < 9 && was < 9 && fabs(r - was) > j)
                        j = fabs(r - was);
                    was = r;
                }
                if (e == ENGI_TONE) {                   /* (its cabinet's two microphones are not one signal's two shares: */
                    double pk = 1, st = 0;              /* .. a wrap would be a step as large as the sound) */
                    for (k = 1; k < nx; k++) {
                        pk = fmax(pk, fmax(fabs(L[k]), fabs(S[k])));
                        st = fmax(st, fmax(fabs(L[k] - L[k - 1u]), fabs(S[k] - S[k - 1u])));
                    }
                    ws = fmax(ws, st / pk), j = st > 1.5 * pk ? 1 : 0;
                }
                bad += j > 0.3;
                wj = j > wj ? j : wj;
                if (verbose && j > 0.3)
                    printf("    preset %u, chord %u: the pan jumps by %.2f\n", (unsigned)i, (unsigned)c, j);
            }
        }
        CHK(!bad && m, "J-B3, J-FISA: eight loud notes through the rotary (%u chords): the pan jumps in %u (%.2f at most)",
            (unsigned)m, (unsigned)bad, wj);
    }
    printf("yei voice: %s (%d FAIL)\n", vfails ? "FAILED" : "all ok", vfails);
    return vfails != 0;
}
