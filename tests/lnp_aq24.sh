#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF 2.4: audio.c audio_out_quiet, taken as it is written: an automatic write never goes while a voice sounds (at
# 839c4ade: after 10 s, a hole of 110 ms under the player), and still does under TEXTURE ALWAYS, 10 s after the last one.
# (QA) and with the callers' order, audio_quiet asked first, for one who plays with short rests: never.
set -e
cd "$(dirname "$0")/.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
{
    cat <<'C'
#include <stdint.h>
#include <stdio.h>
static uint32_t fm1_ms;
static volatile uint32_t audio_halves, audio_loud_half;
static volatile uint8_t audio_hold;               /* (2.6.3: no write held here, tests/lnp_hold.sh) */
static uint32_t audio_unheld;
static int voices;
static int audio_quiet(void) { return !voices; }
C
    sed -n '/^#define AUDIO_QUIET_HALVES/p; /^#define AUDIO_QUIET_WAIT/,/^#define AUDIO_OUT_QUIET/p' firmware/src/audio.c
    cat <<'C'
static int fails;
static void check(int ok, const char *m) { printf("aq24: %-80s %s\n", m, ok ? "ok" : "FAIL"); fails += !ok; }
/* ms of loud (or silent) output, asked every 20 ms; the first time it said yes, -1 never */
static long go(uint32_t ms, int loud)
{
    uint32_t t0 = fm1_ms;
    long at = -1;
    for (; fm1_ms - t0 < ms; fm1_ms += 20u) {
        audio_halves += 3u;
        if (loud)
            audio_loud_half = audio_halves;
        audio_voice_look();
        if (audio_out_quiet() && at < 0)
            at = (long)(fm1_ms - t0);
    }
    return at;
}
int main(void)
{
    long a;
    fm1_ms = 5000u;
    voices = 1;
    check(go(600000u, 1) < 0, "a note held 10 minutes: no write");
    voices = 0;
    a = go(30000u, 1);
    check(a >= 9900 && a <= 10100, "then only TEXTURE ALWAYS: a write 10 s later");
    voices = 1, go(3000u, 1), voices = 0;
    a = go(9000u, 0);
    check(a >= 2900 && a < 3200, "a note let go, silence: a write 3 s later, not in the rest before the next note");
    voices = 1, go(9000u, 1), voices = 0, go(5000u, 1), voices = 1;
    check(go(9000u, 1) < 0, "played again within the 10 s: they start again");
    {   /* (DevOps on the Elite) by MIDI, silent rests of 2 s between phrases (dcd89800: a write 300 ms into one) */
        uint32_t t0 = fm1_ms, n = 0;
        for (; fm1_ms - t0 < 120000u; fm1_ms += 20u) {
            voices = (fm1_ms - t0) % 3000u < 1000u;
            audio_halves += 3u;
            if (voices)
                audio_loud_half = audio_halves;
            audio_voice_look();
            n += audio_quiet() && audio_out_quiet();
        }
        check(!n, "played with silent rests of 2 s: no write");
        voices = 0;
    }
    {   /* notes of 600 ms, 400 ms of rest with the tail sounding, asked as project.c does (da0e144d: at 10 s) */
        uint32_t t0 = fm1_ms, n = 0;
        for (; fm1_ms - t0 < 120000u; fm1_ms += 20u) {
            voices = (fm1_ms - t0) % 1000u < 600u;
            audio_halves += 3u, audio_loud_half = audio_halves;
            audio_voice_look();
            n += audio_quiet() && audio_out_quiet();
        }
        check(!n, "played with short rests 2 minutes: no write");
        voices = 0;
        a = go(30000u, 1);
        check(a >= 9000 && a <= 10100, "then left alone: a write 10 s later");
    }
    printf("aq24: %d failed\n", fails);
    return fails;
}
C
} > "$d/t.c"
${CC:-cc} -O1 -Wall -o "$d/t" "$d/t.c"
"$d/t"
