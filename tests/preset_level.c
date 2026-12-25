/* SPDX-License-Identifier: GPL-3.0-only */
/* Every factory preset plays a phrase that fits it (a bass line, held chords, comping or a melody),
 * 4.75 s each, through the whole mix (sends, master), for tools/level_presets.py.
 *   argv[1]: a WAV of them all, argv[2]: the list (engine preset role name), argv[3]: mono int32 raw,
 *   argv[4] (LIVEnPERF 1.2, tools/velocity_engines.py): every note at this velocity (0: as the phrase has it),
 *   argv[5] "quiet" (1.2): MASTER 12 dB down, so the master's limiter never acts: a preset's own level, which the
 *   limiter hid (its trim climbed to the top of the table and it sat on the limiter at any velocity)
 *   cc -O2 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/preset_level.c -lm -o build/host/preset_level */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <unistd.h>

enum { R_BASS, R_HELD, R_COMP, R_MELODY, R_ONE, R_LOOP };
static int has(const char *n, const char *w) { return strstr(n, w) != 0; }
static int role_of(const char *n)
{
    if (!strcmp(n, "INIT"))                            /* (LIVEnPERF 1.2, Jim: PHASE's INIT pressed the limiter with a
                                                        * chord) an engine as it starts is played in chords too */
        return R_HELD;
    if (!strcmp(n, "SNAP FUNK"))                       /* (J-MINI, 2.6) a bass without the word */
        return R_BASS;
    if (!strcmp(n, "OPEN SWEEP") || !strcmp(n, "RANDOM") || !strcmp(n, "LOW MIST"))   /* (2.6, J-OBX: chords held; chords, struck) */
        return R_HELD;
    if (!strcmp(n, "ARENA BRS") || !strcmp(n, "MELLOW KEY") || !strcmp(n, "ARENA STAB"))
        return R_COMP;
    if (has(n, "BASS") || has(n, "808") || has(n, "ACID") || has(n, "REESE") || has(n, "WOBBLE") || has(n, "SUB") || has(n, "BOOM") ||
        has(n, "FRETLESS"))
        return R_BASS;
    if (!strcmp(n, "RAIN PLUCK"))
        return R_MELODY;
    if (!strcmp(n, "WAH CHORD") || !strcmp(n, "BELL MOD") || !strcmp(n, "HARD STAB") || !strcmp(n, "HOUSE CHRD") || !strcmp(n, "EPIC CHORD"))   /* (2.6: a key a note) */
        return R_COMP;
    if (has(n, "PAD") || has(n, "STR") || has(n, "CHOIR") || has(n, "OOH") || has(n, "ORGAN") || has(n, "ORGN") || has(n, "GOSPEL") ||
        has(n, "B3") || has(n, "CLOUD") || has(n, "HAZE") || has(n, "ATMOS") || has(n, "ENSEMBLE") || has(n, "DRONE") ||
        has(n, "SHIMMER") || has(n, "OCEAN") || has(n, "RISER") || has(n, "WIND") || has(n, "HISS") || has(n, "VINYL") ||
        has(n, "RAIN") || has(n, "BOWL") || has(n, "BOW") || has(n, "TANPURA") || has(n, "PIPE TONE") || has(n, "STATIC SEA") ||
        has(n, "SLOW SWEEP") || has(n, "PALE AIR") || has(n, "SLOW DAWN"))
        return R_HELD;
    if ((has(n, "STAB") && !has(n, "HORN") && !has(n, "STRING")) || has(n, "CHORD"))
        return R_ONE;                                  /* TRIO stabs: one key plays the chord */
    if (has(n, "RHODES") || has(n, "WURLI") || has(n, "CLAV") || has(n, "KEYS") || has(n, "STAB") || has(n, "PNO") || has(n, "PIANO") ||
        has(n, "VIBES") || has(n, "BRASS") || has(n, "HORN") || has(n, "ACCORDION") || has(n, "POLY"))
        return R_COMP;
    return R_MELODY;
}

typedef struct { uint8_t step, note, len; } ev_t;   /* 1/16 steps at 100 BPM */
static const ev_t BASS[] = {{0, 36, 3}, {4, 36, 1}, {6, 43, 2}, {8, 41, 3}, {12, 39, 2}, {14, 38, 2},
                            {16, 36, 3}, {20, 36, 1}, {22, 43, 2}, {24, 46, 3}, {28, 43, 4}};
static const ev_t MELODY[] = {{0, 72, 2}, {2, 75, 2}, {4, 77, 3}, {8, 79, 2}, {10, 77, 2}, {12, 75, 4},
                              {16, 72, 2}, {18, 70, 2}, {20, 72, 3}, {24, 67, 4}, {28, 70, 2}, {30, 72, 2}};
static const uint8_t CHORD[2][4] = {{60, 63, 67, 70}, {58, 62, 65, 68}};   /* Cm7, Bb7sus-ish */
static const uint8_t COMP[] = {0, 3, 6, 10, 12, 16, 19, 22, 26, 28};

static uint8_t held[128];
static uint32_t vfix, quiet;                           /* (1.2) 0: as the phrase has it; MASTER -12 dB */
static uint32_t off_at[128];
static void play(uint32_t note, uint32_t vel, uint32_t off)
{
    trk_note_on(&trk[0], note, vfix ? vfix : vel);
    held[note] = 1;
    off_at[note] = off;
}

int main(int argc, char **argv)
{
    FILE *w = fopen(argv[1], "wb"), *rep = fopen(argv[2], "w"), *raw = fopen(argv[3], "wb");
    uint32_t frames = 0, e, pi, b, n, i;
    const uint32_t step = FS * 60u / 100u / 4u, nb = (FS * 9u / 2u) / CTL, tail = (FS / 4u) / CTL;
    int32_t o[2 * CTL];
    if (!w || !rep || !raw)
        return 1;
    vfix = argc > 4 ? (uint32_t)atoi(argv[4]) : 0u;
    quiet = argc > 5 && !strcmp(argv[5], "quiet");
    wav_hdr(w, 0);
    if (getenv("SETS")) {                                 /* (2.6, SV26-03) SAMPLE's sets are on no factory flash: SETS=piano,.. */
        char sets[120], *q;                               /* puts docs/samples/examples' in the user slots, else it is silence */
        uint32_t k = 0;
        snprintf(sets, sizeof sets, "%s", getenv("SETS"));
        for (q = strtok(sets, ","); q; q = strtok(0, ",")) {
            char path[200];
            snprintf(path, sizeof path, "docs/samples/examples/%s.bin", q);
            if (access(path, R_OK)) {                     /* (else it would measure silence and say nothing) */
                fprintf(stderr, "SETS: no %s\n", path);
                return 1;
            }
            host_example(k++, path);
        }
    }
    for (e = 0; e < NENGINES; e++)
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            const char *name = ENGINES[e]->presets[pi].name;
            int role = ENGINES[e] == &ENG_SLICE ? R_LOOP : role_of(name);   /* (after 1.2.3) SLICE: its slices in
                                                                              * order on 16ths, as a pattern plays them */
            host_tracks_init();
            if (quiet)
                song.master_q12 = 1024;
            song.g[G_BPM] = 100;
            host_preset(&trk[0], e, pi);
            song.sel = 0;
            memset(held, 0, sizeof held);
            for (b = 0; b < FS / CTL; b++)                    /* the last one's sends die out (not kept) */
                mix_block(o, CTL);
            fprintf(rep, "%u %u %d %s\n", e, pi, role, name);
            for (b = 0; b < nb + tail; b++) {
                uint32_t s0 = b * CTL, s1 = s0 + CTL, st;
                for (n = 0; n < 128u; n++)
                    if (held[n] && (off_at[n] < s1 || b >= nb)) {
                        trk_note_off(&trk[0], n);
                        held[n] = 0;
                    }
                for (st = 0; st < 32u && b < nb; st++) {
                    uint32_t at = st * step;
                    if (at < s0 || at >= s1)
                        continue;
                    if (role == R_BASS || role == R_MELODY) {
                        const ev_t *ev = role == R_BASS ? BASS : MELODY;
                        uint32_t ne = role == R_BASS ? sizeof BASS / sizeof BASS[0] : sizeof MELODY / sizeof MELODY[0];
                        for (i = 0; i < ne; i++)
                            if (ev[i].step == st)
                                play(ev[i].note, 100, at + ev[i].len * step - step / 4u);
                    } else if (role == R_LOOP) {
                        play(60u + st % 16u, 100, at + step - step / 4u);
                    } else if (role == R_HELD) {
                        if (st == 0 || st == 16)
                            for (i = 0; i < 4u; i++)
                                play(CHORD[st / 16u][i], 90, at + 15u * step);
                    } else {
                        for (n = 0; n < sizeof COMP; n++)
                            if (COMP[n] == st)
                                for (i = 0; i < (role == R_ONE ? 1u : 4u); i++)
                                    play(CHORD[st / 16u][i], 95, at + 2u * step - step / 3u);
                    }
                }
                mix_block(o, CTL);
                for (i = 0; i < CTL; i++) {
                    int32_t m = (o[2 * i] + o[2 * i + 1]) / 2;
                    wav_put(w, o[2 * i], o[2 * i + 1]);
                    fwrite(&m, 4, 1, raw);
                    frames++;
                }
            }
        }
    fseek(w, 0, SEEK_SET);
    wav_hdr(w, frames);
    fclose(w);
    fclose(rep);
    fclose(raw);
    return 0;
}
