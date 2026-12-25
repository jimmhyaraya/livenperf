/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.1 (Jim 2026-12-11): the FM6 example bank's voices (tools/gen_fm6_bank.py) each play a phrase that fits
 * them (preset_level.c's: a bass line, held chords, comping or a melody) on an FM6 part (preset TINE EP's sends, its
 * macros at rest), the patch put in place of its PTCH, for gen_fm6_bank.py's loudness match.
 *   argv[1]: the voices (each: its role 0..4, then the packed 128-byte record), argv[2]: mono int32 raw, 4.75 s each
 *   cc -O2 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/fm6_bank_level.c -lm -o build/host/fm6_bank_level */
#define main hostsim_main
#include "hostsim.c"
#undef main

enum { R_BASS, R_HELD, R_COMP, R_MELODY, R_ONE };
typedef struct { uint8_t step, note, len; } ev_t;   /* 1/16 steps at 100 BPM */
static const ev_t BASS[] = {{0, 36, 3}, {4, 36, 1}, {6, 43, 2}, {8, 41, 3}, {12, 39, 2}, {14, 38, 2},
                            {16, 36, 3}, {20, 36, 1}, {22, 43, 2}, {24, 46, 3}, {28, 43, 4}};
static const ev_t MELODY[] = {{0, 72, 2}, {2, 75, 2}, {4, 77, 3}, {8, 79, 2}, {10, 77, 2}, {12, 75, 4},
                              {16, 72, 2}, {18, 70, 2}, {20, 72, 3}, {24, 67, 4}, {28, 70, 2}, {30, 72, 2}};
static const uint8_t CHORD[2][4] = {{60, 63, 67, 70}, {58, 62, 65, 68}};
static const uint8_t COMP[] = {0, 3, 6, 10, 12, 16, 19, 22, 26, 28};
static uint8_t held[128];
static uint32_t off_at[128];
static void play(uint32_t note, uint32_t vel, uint32_t off)
{
    trk_note_on(&trk[0], note, vel);
    held[note] = 1;
    off_at[note] = off;
}
int main(int argc, char **argv)
{
    FILE *in = argc > 2 ? fopen(argv[1], "rb") : 0, *raw = argc > 2 ? fopen(argv[2], "wb") : 0;
    uint8_t rec[129], v[FP_SIZE + 1u];
    const uint32_t step = FS * 60u / 100u / 4u, nb = (FS * 9u / 2u) / CTL, tail = (FS / 4u) / CTL;
    uint32_t b, n, i;
    int32_t o[2 * CTL];
    if (!in || !raw)
        return 1;
    while (fread(rec, 1, sizeof rec, in) == sizeof rec) {
        int role = rec[0];
        host_tracks_init();
        song.g[G_BPM] = 100;
        host_preset(&trk[0], ENGI_FM6, 0);
        song.sel = 0;
        fm6_unpack(rec + 1, v);
        fm6_set_patch(0, v);
        memset(held, 0, sizeof held);
        for (b = 0; b < FS / CTL; b++)
            mix_block(o, CTL);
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
                    uint32_t ne = role == R_BASS ? NELEM(BASS) : NELEM(MELODY);
                    for (i = 0; i < ne; i++)
                        if (ev[i].step == st)
                            play(ev[i].note, 100, at + ev[i].len * step - step / 4u);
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
                fwrite(&m, 4, 1, raw);
            }
        }
    }
    fclose(in);
    fclose(raw);
    return 0;
}
