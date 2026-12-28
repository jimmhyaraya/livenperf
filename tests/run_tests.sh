#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Host tests (no hardware). Run from the repo root after ./build.sh:
#   tests/run_tests.sh
#
# Regression suite (tests/regress.c, tests/target_budget.py; details at the top of regress.c):
#   golden renders  every engine x preset, the drum kit, voice modes, FX sends, a 4-track mix: one hash
#                   each in tests/golden.txt. A change of the sound fails with the list of renders.
#   health          clipping, DC, peak level, voices free after the release, silence at the end.
#   CPU             cost / sample per preset and mix, relative to the idle + drums mix (tests/cpu_baseline.txt,
#                   +25 %; counted by the kernel or under callgrind, else timed at +35 %), ns printed;
#                   target: loop instructions of the render functions in build/felucca.dis
#                   (tests/target_budget.txt, +10 %; exact, static).
#   voices          the budget of 8, steal fades, MONO / LEGATO / UNISON keep their note, the VOICE cap,
#                   no hanging notes on any MIDI / key routing.
# FM6 (tests/fm6_test.c): the 6-operator FM engine (firmware/src/eng_fm6.c, shared/engines/je_dx7*.c, fm6_bank.c): the 32
#                   algorithms' carriers, the operator envelopes ending the voice, retrigger, DC / clipping, the
#                   eight macros, the patch formats (packed, SysEx), the 6-voice cap, the patch bank on a
#                   simulated NOR; demos in build/fm6_demo/.
# After an intended change of the sound: GOLDEN_UPDATE=1 sh tests/run_tests.sh, review the diff
# of tests/golden.txt, commit it with the change. After an intended change of the cost (or a new
# compiler): BUDGET_UPDATE=1 (rewrites cpu_baseline.txt and target_budget.txt). VERBOSE=1: every render.
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
# SHARD=i SHARDS=n (LIVEnPERF 2.6, release-check's four jobs): every n-th test from the i-th; all is built, none is left out over the n
nrun=0
run() {
    nrun=$((nrun + 1))
    if [ -n "$SHARD" ] && [ $((nrun % SHARDS)) -ne "$SHARD" ]; then return 0; fi
    echo "== $1"; local what="$1"; shift; "$@" || { fail=1; echo "== FAILED: $what"; }
}
# an ASan + UBSan build: if it does not build, the suite fails (was skipped quietly, Auditor M3 2026-12-16)
san_build() { "$@" && return 0; echo "== the build failed: $*"; fail=1; return 1; }

[ -f build/felucca.fwsc ] || { echo "run ./build.sh first"; exit 1; }
# the generated headers the FM6 engine needs (tools/build.py generate() makes them too; no Pillow needed)
mkdir -p build/gen
[ build/gen/felucca_tables.h -nt tools/gen_tables.py ] || python3 tools/gen_tables.py build/gen/felucca_tables.h
[ build/gen/felucca_fm6.h -nt tools/gen_fm6_patches.py ] || python3 tools/gen_fm6_patches.py build/gen/felucca_fm6.h

$CC -o "$OUT/flash_wait_test" tests/flash_wait_test.c
run "flash: a slow part waited out, a stuck one reset (hal/fm1_flash_wait.h, from felucca-bsp)" "$OUT/flash_wait_test"
$CC -o "$OUT/storage_test" tests/storage_test.c
run "flash storage (A/B, torn writes)" "$OUT/storage_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_song_test" tests/lnp_song_test.c -lm
run "LIVEnPERF: songs, setlist, CUE, stage screen, the song pages fuzzed" "$OUT/lnp_song_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_atun_test" tests/lnp_atun_test.c -lm
run "LIVEnPERF: the quick start (factory banks MYGIRLS, MYATUN, MYMILA; EDIT held = PRESETS: filters, USE (SEND TO), FAV, EDIT, SAVE, NAME, ERASE, NEW)" "$OUT/lnp_atun_test"
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_fbank_${b%%:*}" tests/lnp_fbank_test.c -lm; then
        run "LIVEnPERF 2.3 (${b%%:*}): a first installation's 3 banks (MYGIRLS, MYATUN, MYMILA: in order, drums on with a groove, no sound shared); an upgrade keeps the owner's banks" "$OUT/lnp_fbank_${b%%:*}"
    fi
done
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_dtw_${b%%:*}" tests/lnp_dtw_test.c -lm; then
        run "LIVEnPERF 2.4 (${b%%:*}): TUNE/DECAY per bank (rows kept in the settings, named by the banks, drafts, 27 banks, the backup)" "$OUT/lnp_dtw_${b%%:*}"
    fi
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_ukit_${b%%:*}" tests/lnp_ukit_test.c -lm; then
        run "LIVEnPERF 2.5 (${b%%:*}): the user's drum kits (each drum FROM a kit, TUNE, DECAY, LEVEL; the kits' list, names, Program Change)" "$OUT/lnp_ukit_${b%%:*}"
    fi
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_ukui_${b%%:*}" tests/lnp_ukui_test.c -lm; then
        run "LIVEnPERF 2.5 (${b%%:*}): the user's kits on the screen (copy, edit, drop, save, name, delete; the power cut at each write of a delete; the questions)" "$OUT/lnp_ukui_${b%%:*}"
    fi
done
for b in fm1: smk:-DBOARD_SMK37=1; do
    if $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_rest25_${b%%:*}" tests/lnp_rest25_test.c -lm; then
        run "LIVEnPERF 2.5 (${b%%:*}): a whole backup restored: 27 banks, 16 user kits, the tunings; its order; cut after each object" "$OUT/lnp_rest25_${b%%:*}"
    else run "LIVEnPERF 2.5 (${b%%:*}): a whole backup restored, build" false; fi
done
run "LIVEnPERF 2.5: the FM-1's backup into an SMK-37 and back: every bank sounds the same" \
    sh -c "'$OUT/lnp_rest25_fm1' make '$OUT/r25f' && '$OUT/lnp_rest25_smk' take '$OUT/r25f' && '$OUT/lnp_rest25_smk' make '$OUT/r25s' && '$OUT/lnp_rest25_fm1' take '$OUT/r25s'"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_bk_test" tests/lnp_bk_test.c -lm
run "LIVEnPERF: the setlist and the songs through the editor's backup (40..51, 52.. USER, 96 NAMES)" "$OUT/lnp_bk_test"
$CC -O2 -w -DLNP_PROF=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_prof_test" tests/lnp_prof_test.c -lm
run "LIVEnPERF, a measuring build (LNP_PROF): the counters after STATS' values, the USB audio's switches by STATS_CLR's byte" "$OUT/lnp_prof_test"
$CC -O2 -w -DLNP_SWITCH=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_switch_test" tests/lnp_prof_test.c -lm
run "LIVEnPERF, the switches' build (LNP_SWITCH): what STATS adds" "$OUT/lnp_switch_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_rmt_test" tests/lnp_rmt_test.c -lm
run "LIVEnPERF: the MIDI remote (buttons, knobs, LEARN with its channel, kept with the setlist)" "$OUT/lnp_rmt_test"
$CC -O2 -w -DLNP_TEST=1 -DLNP_BL=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_test_test" tests/lnp_test_test.c -lm
run "LIVEnPERF: the hardware tests' build, cmd 98 TEST (LNP_TEST=1; never a release)" "$OUT/lnp_test_test"
$CC -O2 -w -DBOARD_SMK37=1 -DLNP_TEST=1 -DLNP_BL=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_test_smk" tests/lnp_test_test.c -lm
run "LIVEnPERF 2.2: the hardware tests' build on the SMK-37 Pro, cmd 98 TEST with its LEDs and pads (sub 13)" "$OUT/lnp_test_smk"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_load_test" tests/lnp_load_test.c -lm
run "LIVEnPERF: render load of the heaviest show against SLOOP's reference, scene changes by half buffer (host ratios)" "$OUT/lnp_load_test" q
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_show_test" tests/lnp_show_test.c -lm
run "LIVEnPERF: a whole set in SHOW (pedal, PC, scenes, STOP / PLAY), then the Show channel fuzzed: no flash write" "$OUT/lnp_show_test"
$CC -O2 -Wall -Wno-unused-function -Ifirmware/src -o "$OUT/lnp_ctl_test" tests/lnp_ctl_test.c
run "LIVEnPERF 2.0: the SMK-37 as a MIDI controller (what each control sends, the receiver's lights and text, NO HOST, SYNTH again)" "$OUT/lnp_ctl_test"
if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
    -DLNP_WAVE=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_pads_test" tests/lnp_pads_test.c -lm; then
    run "LIVEnPERF 2.0: the pads' four modes and the faders on a port (STAGE, SOUNDS, PLAY, SONG+TRACKS, pickup), ASan + UBSan" "$OUT/lnp_pads_test"
fi
# LIVEnPERF 2.7 (Jim and UX, 2026-12-25): the pads' ENGINE mode, 23 engines, every pad on every factory preset: the sound
# as it was after RESET, a tap back, a preset change, Show; no NOT SAVED; SAVE held keeps it; and away from STAGE and Show
# the pads are the screen's (a switch a pad; GROOVE the drums; BANK PRESETS its presets), ASan + UBSan
for b in pads: "smk:-DBOARD_SMK37=1"; do
    f="${b#*:}"
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
        ${f:--DLNP_PADS=1 -DLNP_FADERS=1} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_eg_${b%%:*}" tests/lnp_eg_test.c -lm; then
        run "LIVEnPERF 2.7 (${b%%:*}): the pads' ENGINE mode, momentary, every factory preset; the pads by the screen" "$OUT/lnp_eg_${b%%:*}"
    fi
done
if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_ring_test" tests/lnp_ring_test.c -lm; then
    run "LIVEnPERF 2.0 (QA QF-43): LATCH stays on its player, STOP > ends it with that player, not the chosen one's, ASan + UBSan" "$OUT/lnp_ring_test"
fi
for v in "" "-DLNP_PADS=1 -DLNP_FADERS=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w $v \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_ctlh_test" tests/lnp_ctlh_test.c -lm; then
        run "LIVEnPERF 2.0: an SMK-37 controller heard (HELLO, channel 16, the lights / text / state back, gone, TRS) $v" "$OUT/lnp_ctlh_test"
    fi
done
for v in "" "-DLNP_PADS=1 -DLNP_FADERS=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w $v \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_anyctl_test" tests/lnp_anyctl_test.c -lm; then
        run "LIVEnPERF: any controller's 16 pads and 8 faders (channel 16), the mod wheel (CC 1) $v" "$OUT/lnp_anyctl_test"
    fi
done
$CC -O2 -Wall -Wno-unused-function -Ifirmware/src -o "$OUT/lnp_ctl_peer" tests/lnp_ctl_peer.c
for v in "" "-DLNP_PADS=1 -DLNP_FADERS=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w $v \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_ctl_e2e_test" tests/lnp_ctl_e2e_test.c -lm; then
        run "LIVEnPERF 2.0: the SMK-37 controller and a receiver end to end (two firmwares in step: keys, PLAY, knobs, pads, pedal, SYNTH again and the cable out let go of what they held) $v" \
            "$OUT/lnp_ctl_e2e_test" "$OUT/lnp_ctl_peer"
    fi
done
# LIVEnPERF 2.0: one LIVEnPERF on every platform. The same songs, USER sounds, setlist and favourites made on each
# (the FM-1, the SMK-37 Pro: its own firmware on the host, tests/smk_host_hw.h; the VIBE's capabilities), moved through the
# editor's backup to each: they load and sound as that unit's own. Then the SMK's USER sounds past the FM-1's slots
xp_ok=1
for p in fm1: "smk:-DBOARD_SMK37=1" "vibe:-DLNP_AT=1 -DLNP_PADS=1 -DLNP_FADERS=1 -DLNP_GH_ALL=1 -DLNP_NO_BATT=1 -DLNP_BOARD_ID=2 -DLNP_VIEW=1"; do
    n=${p%%:*}
    san_build $CC -O1 -w ${p#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_xplat_$n" tests/lnp_xplat_test.c -lm || xp_ok=0
done
xplat() {
    for n in fm1 smk vibe; do "$OUT/lnp_xplat_$n" make "$OUT/xp_$n.bk" "$OUT/xp_$n.fp" >/dev/null || return 1; done
    for s in fm1 smk vibe; do
        for d in fm1 smk vibe; do
            "$OUT/lnp_xplat_$d" take "$OUT/xp_$s.bk" "$OUT/xp_$s-$d.fp" >/dev/null || { echo "lnp_xplat: $s -> $d"; return 1; }
        done
    done
    for s in fm1 smk vibe; do
        for d in fm1 smk vibe; do
            cmp -s "$OUT/xp_$d-$d.fp" "$OUT/xp_$s-$d.fp" || { echo "lnp_xplat: $s -> $d not as $d's own"; diff "$OUT/xp_$d-$d.fp" "$OUT/xp_$s-$d.fp" | head; return 1; }
        done
    done
    XP_HIGH=1 "$OUT/lnp_xplat_smk" make "$OUT/xp_h.bk" "$OUT/xp_h.fp" >/dev/null || return 1
    "$OUT/lnp_xplat_smk" take "$OUT/xp_h.bk" "$OUT/xp_h-smk.fp" >/dev/null || return 1   # (2.0.1: against the SMK's own
    # load of it, as the moves above: the make's players are where its edits left them, 2.0.1 SCR-3 lnp_player_for)
    sed '/^song 5/,$d; /^ sound /d' "$OUT/xp_h-smk.fp" > "$OUT/xp_h.head"   # (the SMK plays velocity its own way: voice.c LNP_VEL_SMK)
    for d in fm1 vibe; do
        "$OUT/lnp_xplat_$d" take "$OUT/xp_h.bk" "$OUT/xp_h-$d.fp" | grep -v "left out\| ok$\|: control " && return 1
        sed '/^song 5/,$d; /^ sound /d' "$OUT/xp_h-$d.fp" | cmp -s - "$OUT/xp_h.head" || { echo "lnp_xplat: the SMK's U601 on $d"; return 1; }
        grep -q "^song 5 " "$OUT/xp_h-$d.fp" || { echo "lnp_xplat: song 5 on $d"; return 1; }
    done
    XP_CTL=1 "$OUT/lnp_xplat_smk" make "$OUT/xp_c.bk" "$OUT/xp_c.fp" >/dev/null || return 1   # (the SMK in MODE CONTROL)
    for d in fm1 smk vibe; do
        "$OUT/lnp_xplat_$d" take "$OUT/xp_c.bk" "$OUT/xp_c-$d.fp" > "$OUT/xp_c-$d.out" || { echo "lnp_xplat: the SMK in CONTROL on $d"; cat "$OUT/xp_c-$d.out"; return 1; }
    done
    grep -q "control 1" "$OUT/xp_c-smk.out" && grep -q "control 0" "$OUT/xp_c-fm1.out" && grep -q "control 0" "$OUT/xp_c-vibe.out" ||
        { echo "lnp_xplat: MODE CONTROL not kept on the SMK, or taken elsewhere"; return 1; }
    echo "lnp_xplat: ok (3 x 3 moves as each unit's own; the SMK's U601 on the FM-1 and the VIBE: all taken, plays as a USER sound gone; the SMK in CONTROL restored on all three, CONTROL kept on the SMK only)"
}
[ $xp_ok = 1 ] && run "LIVEnPERF 2.0: songs, USER sounds, the setlist and the favourites moved between the FM-1, the SMK-37 and the VIBE through the editor's backup" xplat
for v in "" "-DLNP_PADS=1 -DLNP_FADERS=1 -DLNP_GH_ALL=1"; do
    $CC -O1 -w $v -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_gloh_test" tests/lnp_gloh_test.c -lm
    run "LIVEnPERF 2.0: GLO's help in one table (lnp_glo_help): every page drawn as before, a knob's lines, the columns a port reads $v" "$OUT/lnp_gloh_test"
done
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_trs_test" tests/lnp_trs_test.c -lm
run "LIVEnPERF: TRS MIDI IN against Felucca #264 / #258 / #269 (ring by content, clock under CCs, 20 min drift) and an overrun" "$OUT/lnp_trs_test"
if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_show_san" tests/lnp_show_test.c -lm; then
    run "the same under ASan + UBSan" "$OUT/lnp_show_san"
fi
# Felucca #265 (ported): signed DSP arithmetic and FM6's phase wrap, under strict UBSan with nothing left out
if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -w -Ibuild/gen -Ifirmware/src \
    -o "$OUT/lnp_signed_test" tests/lnp_signed_test.c -lm; then
    run "signed DSP arithmetic (Felucca #265), strict ASan + UBSan" env ASAN_OPTIONS=detect_leaks=0 "$OUT/lnp_signed_test"
fi
# Felucca #321 (TRIO retrigger) and Felucca-Engines #4 (LOFI tone filter), which SLOOP carries its own way
if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w -Ibuild/gen \
    -Ifirmware/src -DLNP_CHIP=1 -o "$OUT/lnp_upstream_test" tests/lnp_upstream_test.c -lm; then
    run "TRIO retrigger keeps its filter, LOFI's WAVE under a note: no overflow (ASan + UBSan)" \
        env ASAN_OPTIONS=detect_leaks=0 "$OUT/lnp_upstream_test"
fi

# LIVEnPERF 1.1: LOFI + TRIO = CHIP (TRIO's sounds sample for sample), DIGITAL / GRAIN retired (nearest sounds)
$CC -O2 -Wall -Wno-unused-function -o "$OUT/lnp_vel_test" tests/lnp_vel_test.c
run "1.1 GLO > VELO: the curves, MIN / MAX, FIXED, the side record's bytes" "$OUT/lnp_vel_test"
$CC -O2 -Wall -Wno-unused-function -DBOARD_SMK37=1 -o "$OUT/lnp_vel_smk" tests/lnp_vel_test.c
run "1.2 GLO > VELO on the SMK-37: HARD from the factory, a MIN per engine" "$OUT/lnp_vel_smk"
$CC -O1 -g -w -DLNP_CHIP=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_chip_test" tests/lnp_chip_test.c -lm
run "LIVEnPERF 1.1: CHIP plays TRIO's sounds as they were; retired engines' sounds to the nearest; none offered" \
    "$OUT/lnp_chip_test"
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_pro27_${b%%:*}" tests/lnp_pro27_test.c -lm &&
    run "LIVEnPERF 2.7 (${b%%:*}): J-PRO's new controls through the voice (A's level, NOISE, A's FREQUENCY, CUTOFF past 10, B's KEYBOARD, the LFO's SHAPE switches, WHEEL-MOD by the wheel, SOURCE MIX, the vibrato off A; 300 at random bounded)" "$OUT/lnp_pro27_${b%%:*}"
done
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/lnp_xpack_test" tests/lnp_xpack_test.c -lm
run "LIVEnPERF 2.7: an engine's own values packed in a USER record (J-PRO: every value at its ends, 20000 at random, the layout by the spec, records of 2.6 as 2.6 read them, damaged records in range)" "$OUT/lnp_xpack_test"
$CC -O1 -g -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_nochip_test" tests/lnp_nochip_test.c -lm
run "LIVEnPERF 2.7: CHIP and OPS4 retired: their sounds to the nearest, the bank's numbers kept, offered nowhere" \
    "$OUT/lnp_nochip_test"

$CC -o "$OUT/recovery_test" tests/recovery_test.c
run "application USB recovery and boot-loop guard" "$OUT/recovery_test"

$CC -o "$OUT/arranger_test" tests/arranger_test.c
run "song order, timing, repeats and missing scenes" "$OUT/arranger_test"
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/song_audio_test" tests/song_audio_test.c -lm
run "song: four simultaneous tracks, scene transition and stop" "$OUT/song_audio_test" "$OUT/song-demo.wav"
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/song_ui_test" tests/song_ui_test.c -lm
run "song screen: commands, load (OCT+ twice), display bounds" "$OUT/song_ui_test" "$OUT/song-screen.ppm"
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/song_arm_test" tests/song_arm_test.c -lm
run "song screen: a confirmation left unconfirmed asks again weeks later (no load / replace on one press)" "$OUT/song_arm_test"

$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/studio_drums_test" tests/studio_drums_test.c -lm
run "drum lanes, kit audio, metronome, record arm, free take" "$OUT/studio_drums_test" "$OUT/drum-styles.wav"
# LNP_SEQ_UI=1 (LIVEnPERF): seq2 and ui_pages drive SLOOP's sequencer through its interface (SEQ / EDIT / SAVE held,
# REC recording), which LIVEnPERF leaves out (UX v0.2 level A, Jim's decision); the sequencer's code is the same, tested
# here as SLOOP had it. The LIVEnPERF interface: tests/lnp_song_test.c
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/seq2_test" tests/seq2_test.c -lm
run "sequencer 2.0: no drift, ratchets, roll, erase / undo, ghost / hard, chords, mute / solo, nudge, locks" "$OUT/seq2_test"
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/hold_rec_test" tests/hold_rec_test.c -lm
run "2.8.3: a note held under others (live, recorded, overdubbed), MIDI in overflow" "$OUT/hold_rec_test"
# LNP_SEQ_UI=1: SLOOP's melodic steps (LIVEnPERF plays none)
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/len_test" tests/len_test.c -lm
run "2.8.3: SEQ > NOTES, LEN under later notes, MONO / STEP FULL, shorter, delete" "$OUT/len_test"
# LIVEnPERF 2.7.2: the boot screen without its picture (a -test build whose flash is full, tools/build.py)
$CC -O2 -w -DLNP_SEQ_UI=1 -DFELUCCA_LOGO_TEXT=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_splash_text_test" tests/lnp_splash_text_test.c -lm
run "LIVEnPERF: the boot screen as text, when the picture does not fit" "$OUT/lnp_splash_text_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/drum_steal_test" tests/drum_steal_test.c -lm
run "2.8.3: drum voices on a busy beat, every kit: no kick cut by another sound" "$OUT/drum_steal_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/chop_attack_test" tests/chop_attack_test.c -lm
run "2.8.3: a sample played again starts from silence with its ATK (POLY same note, MONO, LEGATO, UNISON), no click" "$OUT/chop_attack_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fade_noise_test" tests/fade_noise_test.c -lm
run "SLOOP Pro #4: a note fading out keeps 16-bit resolution (DAC, MASTER 2048, USB FULL, 808 SLIDE): no 16 LSB floor" "$OUT/fade_noise_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/knob_walk_test" tests/knob_walk_test.c -lm
run "every page, HOME, REC READY: a knob turned alone changes one value (sloop-pro #6: REC READY K3 not K2 too)" "$OUT/knob_walk_test" "$OUT"
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/knob_walk_seq" tests/knob_walk_test.c -lm
run "the same with SLOOP's interface (LNP_SEQ_UI=1): REC READY, the count-in, a free take" "$OUT/knob_walk_seq" "$OUT"

$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_beat_test" tests/shared_beat_test.c -lm
run "LIVEnPERF 2.6: J-BEAT, the shared drums: the J Edition's samples; 808 and VINTAGE play them (TUNE, DECAY, LEVEL, choke, re-strike, user kits)" "$OUT/shared_beat_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/drumkit_test" tests/drumkit_test.c -lm
run "synthesised drum kits: every kit x sound bounded, audible, finite, levels, cost" "$OUT/drumkit_test" "$OUT/drum-kits.wav" "$OUT/drum-kits.txt"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/userkit_test" tests/userkit_test.c -lm
run "user drum kits (KIT USR1..USR3): a user slot's sounds on the drum lanes" "$OUT/userkit_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/dsyn_test" tests/dsyn_test.c -lm
run "SYN1..SYN4 drum kits and the editor's DRUM SYNTH commands (v10)" "$OUT/dsyn_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/font_test" tests/font_test.c
run "the screen font at 1 bit a pixel: every glyph, the same pixels as 2.5" "$OUT/font_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/punch_test" tests/punch_test.c -lm
run "punch-in FX: 27 effects (11 on the black keys), bounded, dry after release, FX-held keys" "$OUT/punch_test" "$OUT/punch-fx.wav"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/lnp_dly_test" tests/lnp_dly_test.c -lm
run "LIVEnPERF 1.4.3: the delay's time changed (the BPM 131 -> 141, TIME): faded, no jump in the echoes" "$OUT/lnp_dly_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_ramp_test" tests/lnp_ramp_test.c -lm
run "LIVEnPERF 2.2: no click when a control moves (levels, sends, SPACE, MASTER, MUTE, DUST, FILTER, PUNCH, a scene / bank change)" "$OUT/lnp_ramp_test"
# (2.7) with CHIP and OPS4 built in: its steps are read after every engine has played, and what they left decides
# them (the held note's 0 .. 50, the tail's 156 .. 203); the TONE filter under test is the same code either way
$CC -O2 -w -DLNP_CHIP=1 -DLNP_OPS4=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_tone_test" tests/lnp_tone_test.c -lm
run "LIVEnPERF 2.6: TONE to the right, no tick after a sound" "$OUT/lnp_tone_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_unmute_test" tests/lnp_unmute_test.c -lm
run "LIVEnPERF 2.7: no thump on the first note after MUTE (TONE to the left, DRIVE, J-B3 and J-FISA with the rotary)" "$OUT/lnp_unmute_test"
# LIVEnPERF 2.6: J-OBX, the engine shared with the J Edition (shared/engines/je_obx.c)
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_obx_test" tests/shared_obx_test.c -lm
run "LIVEnPERF 2.6: J-OBX: the J Edition's samples, bounded, no clicks, a USER sound stored whole" "$OUT/shared_obx_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_106_test" tests/shared_106_test.c -lm
run "LIVEnPERF 2.6: J-106, the engine shared with the J Edition: its samples, bounds, no click, 2.5's sounds converted" "$OUT/shared_106_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_106_old_test" tests/shared_106_old_test.c -lm
run "LIVEnPERF 2.6: J-106 as the J Edition builds it (JE_OLD_LAW 1): its own samples, every law" "$OUT/shared_106_old_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_snd24_test" tests/lnp_snd24_test.c -lm
run "LIVEnPERF 2.4: no click in a note repeated, a preset's tails, INSERT CHOR, PUNCH's LOOP, REWIND, ECHO, FREEZE, DRIVE turned, a preset's first note" "$OUT/lnp_snd24_test"
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    $CC -O2 -w ${b#*:} -DLNP_OPS4=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_voz25_${b%%:*}" tests/lnp_voz25_test.c -lm
    run "LIVEnPERF 2.5 (${b%%:*}): OPS4's INDEX, POLYMOD's DC, WHEEL's click in a voice given up, VOICE's TALK / VOWL jumps" "$OUT/lnp_voz25_${b%%:*}"
done
$CC -O2 -w -DLNP_WAVE=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_lad25_test" tests/lnp_lad25_test.c -lm
run "LIVEnPERF 2.5: no whistle from the ladder's resonance as CUT opens (LADDER, POLYMOD, ACID, WAVE, SUPERSAW, LA)" "$OUT/lnp_lad25_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_blade_test" tests/shared_blade_test.c -lm
run "2.6: J-C80 shared: the J Edition's samples, its values' ends, no click, 2.5's sounds converted, stored and loaded, SLOW" "$OUT/shared_blade_test"
for b in fm1: "smk:-DBOARD_SMK37=1" "old:-DPRO_TEST_OLD"; do
    $CC -O2 -w ${b#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_pro_${b%%:*}" tests/shared_pro_test.c -lm
    run "LIVEnPERF 2.6 (${b%%:*}): J-PRO, the shared engine: the J Edition's samples, its figures, no clicks, sounds of before, the stores" "$OUT/shared_pro_${b%%:*}"
done
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    $CC -O2 -w ${b#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_fx25_${b%%:*}" tests/lnp_fx25_test.c -lm
    run "LIVEnPERF 2.5: no click in LOWCUT, MONO, INSERT's knobs, MUTE, a hot FILTER, PUNCH ECHO as the BPM moves, an effect after a loop (${b%%:*})" "$OUT/lnp_fx25_${b%%:*}"
done
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_rotary25_test" tests/lnp_rotary25_test.c -lm
run "LIVEnPERF 2.5: WHEEL's rotary: left and right, OFF a brake (not over another sound), no click" "$OUT/lnp_rotary25_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_organ_test" tests/shared_organ_test.c -lm
run "LIVEnPERF 2.6: the shared organ: the J Edition's samples, no click, 2.5's combo sounds on J-FISA" "$OUT/shared_organ_test"
$CC -O2 -w -D'ORG_LAW(t)=(t)->p[P_LPHASE]' -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_organ_old" tests/shared_organ_test.c -lm
run "the shared organ as the J Edition builds it: its sounds saved before 0.6.5 too" "$OUT/shared_organ_old"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_cz1_test" tests/shared_cz1_test.c -lm
run "LIVEnPERF 2.6: the shared J-CZ1: the J Edition's samples, no click, the sounds of before in range and level" "$OUT/shared_cz1_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_phase25_test" tests/lnp_phase25_test.c -lm
run "LIVEnPERF 2.5: no click in PHASE from its bend (a note let go, repeated, given up; attack and release)" "$OUT/lnp_phase25_test"
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all \
    -o "$OUT/lnp_flusb25_test" tests/lnp_flusb25_test.c
run "LIVEnPERF 2.5: the USB audio stream goes on while the flash erases or programs (hal/lnp_flash_usb.h)" "$OUT/lnp_flusb25_test"
$CC -O1 -w -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
    -o "$OUT/lnp_ovf24_test" tests/lnp_ovf24_test.c -lm
for s in 0 1 2 3; do "$OUT/lnp_ovf24_test" $s 4 > "$OUT/lnp_ovf24_$s.log" 2>&1 & done; wait
run "LIVEnPERF 2.4: no sum past 32 bits in the render: every preset at full, every INSERT, FX and PUNCH (4 shards)" \
    sh -c "cat '$OUT'/lnp_ovf24_[0-3].log; ! grep -L '^lnp_ovf24: .* 0 failed\$' '$OUT'/lnp_ovf24_[0-3].log | grep ."
run "LIVEnPERF 2.4: an automatic write never while a voice sounds" sh tests/lnp_aq24.sh
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_stuck_test" tests/lnp_stuck_test.c -lm
run "LIVEnPERF 1.4.3: no note left sounding (LATCH off with a key held, a sound changed under the ARP and the pedal, a note again on another track)" "$OUT/lnp_stuck_test"
# LIVEnPERF 2.7: GLO > PLAY > NOTES (SAFE / NORMAL / MAX): the limits on 1..3 parts, the page, the setting; MAX sounds as with no limits
for b in "" "-DBOARD_SMK37=1"; do
    $CC -O2 -w $b -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_notes_test" tests/lnp_notes_test.c -lm
    $CC -O2 -w $b -DLNP_LOAD=0 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_notes_off" tests/lnp_notes_test.c -lm
    run "LIVEnPERF 2.7: SAFE / NORMAL / MAX, the notes at once by engine $b" "$OUT/lnp_notes_test"
    run "LIVEnPERF 2.7: MAX sounds as the core with no limits $b" sh -c "[ \"\$($OUT/lnp_notes_test hash)\" = \"\$($OUT/lnp_notes_off hash)\" ]"
done
$CC -O2 -w -Ibuild/gen -Ifirmware/src -DLNP_TEXTURE=1 -DLNP_SEQ_UI=1 -o "$OUT/fx251_test" tests/fx251_test.c -lm
run "after Felucca 1.4 / 1.5: INSERT, filter TYPE, ENV SYNC, LFO 2, drum mutes, MIDI LEARN" "$OUT/fx251_test"

$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/ui_pages_test" tests/ui_pages_test.c -lm
run "live UI: pages, layers (punch, steps, erase, roll, key, mix), holds, drums, REC, fuzz" "$OUT/ui_pages_test" "$OUT"
# no divide by 0 (the FM-1 runs with the div0 trap off, hal/fm1_irq.h: a real one would give a wrong value
# silently): the UI fuzz, the sequencer, the projects and a minute of random live use, with UBSan
UBSAN="${CC_UB:-cc} -O1 -w -fsanitize=integer-divide-by-zero -fno-sanitize-recover=integer-divide-by-zero -Ibuild/gen -Ifirmware/src -Ifirmware/hal"
$UBSAN -DLNP_SEQ_UI=1 -o "$OUT/ui_pages_ub" tests/ui_pages_test.c -lm && $UBSAN -DLNP_SEQ_UI=1 -o "$OUT/seq2_ub" tests/seq2_test.c -lm &&
    $UBSAN -DLNP_SEQ_UI=1 -o "$OUT/project_ub" tests/project_test.c -lm && $UBSAN -o "$OUT/soak_ub" tests/soak_test.c -lm || fail=1
mkdir -p "$OUT/ub"
run "no divide by zero (UBSan): UI fuzz, sequencer, projects, a minute of live use" \
    sh -c "{ '$OUT/ui_pages_ub' '$OUT/ub' > '$OUT/ub.log' || { grep -v 'ok *$' '$OUT/ub.log' | tail -20; false; }; } && '$OUT/seq2_ub' >/dev/null && '$OUT/project_ub' >/dev/null && '$OUT/soak_ub' 1 >/dev/null && echo 'no divide by zero'"

# the second core's host double (tests/cpu1_host.c, firmware/src/cpu1.h): inline, a thread, a slow thread, a lost
# job; and the thread under ThreadSanitizer (the render's shared state shows up here once it uses core 1)
$CC -w -Ifirmware/src -o "$OUT/cpu1_test" tests/cpu1_test.c
run "second core, host double: inline, deferred to the wait (CORES=1)" env CORES=1 "$OUT/cpu1_test"
run "second core, host double: a thread (CORES=2)" env CORES=2 "$OUT/cpu1_test"
run "second core, host double: a thread with random delays (CORES=2 CHAOS=7)" env CORES=2 CHAOS=7 "$OUT/cpu1_test"
run "second core, host double: a lost job, the hold and the fallback (CPU1_TIMEOUT_AT=777)" env CORES=2 CPU1_TIMEOUT_AT=777 "$OUT/cpu1_test"
TSAN="${CC_UB:-cc} -O1 -g -w -fsanitize=thread -Ifirmware/src"
if $TSAN -o "$OUT/cpu1_tsan" tests/cpu1_test.c 2>/dev/null; then
    run "second core, host double under ThreadSanitizer (CORES=2 CHAOS=3)" env CORES=2 CHAOS=3 "$OUT/cpu1_tsan"
else
    echo "(cpu1 under TSan: this compiler has no ThreadSanitizer, skipped)"
fi

$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/soak_test" tests/soak_test.c -lm
run "soak: ${SOAK_MIN:-10} minutes of random live use (bounded, no hanging voices, idle after stop)" "$OUT/soak_test" "${SOAK_MIN:-10}"
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/soak_seq" tests/soak_test.c -lm
run "soak with SLOOP's interface (LNP_SEQ_UI=1): 3 minutes, recording and free takes too" "$OUT/soak_seq" 3
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/stress_test" tests/stress_test.c -lm
run "stress (2.4): FONT_L (2.0: its own 16x32, S's cell at 2x), hard random use of every 2.4 addition, clean stop" "$OUT/stress_test" "${STRESS_FRAMES:-40000}"
# the same under AddressSanitizer + UBSan: any read or write out of bounds stops it (left shifts of negative values
# are left out: the DSP's two's complement idiom, as every compiler builds it; signed overflow is checked since #265)
ASAN="${CC_UB:-cc} -O1 -g -w -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Ibuild/gen -Ifirmware/src -Ifirmware/hal"
if $ASAN -o "$OUT/stress_asan" tests/stress_test.c -lm 2>/dev/null; then
    run "stress under ASan + UBSan (no access out of bounds)" "$OUT/stress_asan" "${STRESS_ASAN_FRAMES:-15000}" 7
else
    echo "(stress under ASan: this compiler has no AddressSanitizer, skipped)"
fi

# VINTAGE (P_VINT, shared/engines/je_vint.h): every engine, the USER record, the two cores
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_vint_test" tests/lnp_vint_test.c -lm
run "VINTAGE: every engine's page and sound, small, kept in a USER sound's record as it was, the same over the two cores" env CORES=2 "$OUT/lnp_vint_test"
$CC -o "$OUT/upreset_test" tests/upreset_test.c
run "user presets (UP_PUT parser, bank round trip, versions)" "$OUT/upreset_test"

$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/tab_ram_test" tests/tab_ram_test.c
run "LIVEnPERF 2.6: the tables rebuilt in RAM at boot" "$OUT/tab_ram_test"
$CC -o "$OUT/midi_uart_test" tests/midi_uart_test.c
run "TRS MIDI parser" "$OUT/midi_uart_test"
$CC -Ifirmware/hal -o "$OUT/encoder_test" tests/encoder_test.c
run "knobs: one click = one step (slow, fast, pauses, bounce)" "$OUT/encoder_test"
HALF=$(sed -n 's/^#define HALF_FRAMES \([0-9]*\).*/\1/p' firmware/src/core.h)
$CC -DT_CDC=1 -DHALF_FRAMES=$HALF -o "$OUT/uac_test" tests/uac_test.c -lm
run "USB audio input: descriptors (with CDC), ring and packets" "$OUT/uac_test"
$CC -DT_CDC=0 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_nocdc" tests/uac_test.c -lm
run "USB audio input: descriptors (without CDC), ring and packets" "$OUT/uac_test_nocdc"
$CC -DT_CDC=2 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_seroff" tests/uac_test.c -lm
run "USB audio input: descriptors (CDC built in, menu USB SERIAL OFF), ring and packets" "$OUT/uac_test_seroff"
run "USB SERIAL OFF: the descriptors of a build without CDC, byte for byte" \
    sh -c "[ \"\$(UAC_DUMP=1 '$OUT/uac_test_seroff' | tail -n 2)\" = \"\$(UAC_DUMP=1 '$OUT/uac_test_nocdc' | tail -n 2)\" ] && echo same"
$CC -DT_CDC=2 -DT_RATE=1 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_441" tests/uac_test.c -lm
run "USB audio input, menu USB RATE 44.1 (2.7): descriptors, ring and packets" "$OUT/uac_test_441"
$CC -DT_CDC=1 -DT_RATE=2 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_48" tests/uac_test.c -lm
run "USB audio input, menu USB RATE 48 (2.7): descriptors, ring and packets" "$OUT/uac_test_48"
$CC -w -DT_CDC=0 -DFELUCCA_UAC_48K=0 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_no48" tests/uac_test.c -lm
run "USB RATE 44.1: the descriptors of a build without 48 kHz (SLOOP 2.4), byte for byte" \
    sh -c "[ \"\$(UAC_DUMP=1 '$OUT/uac_test_441' | tail -n 2)\" = \"\$(UAC_DUMP=1 '$OUT/uac_test_no48' | tail -n 2)\" ] && echo same"
uac_in_app() { ${CC%% *} -E -Ibuild/gen -Ifirmware/hal -Ifirmware/src firmware/src/felucca.c 2>/dev/null | grep -q uac_service; }
run "USB audio input: built into the firmware (FELUCCA_UAC set before usb.c)" uac_in_app

$CC -o "$OUT/ota_test" tests/ota_test.c
run "M-UPGRADE entry" "$OUT/ota_test" build/felucca.fwsc

head -c 200000 build/felucca.bin > "$OUT/old_app.bin"
python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
$CC -o "$OUT/ldr_test" tests/ldr_test.c
# (LIVEnPERF 2.5: a package as before it, the app area used to its end)
python3 -c "import sys; sys.path.insert(0, 'tools'); import fm1pkg_make as m; m.LNG_SIZE = 0; m.BOARDS['fm1'] = (0x93000, 0x8DFBC, 'FM-1_900'); m.main()" \
    "$OUT/old_app.bin" build/loader/ota.bin "$OUT/full.fwsc" >/dev/null
run "update loader: other app -> this build; (2.5) a language pack kept, never half another firmware" \
    "$OUT/ldr_test" "$OUT/old.fwsc" build/felucca.fwsc "$OUT/full.fwsc"

$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/hostsim" tests/hostsim.c -lm
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/scale_test" tests/scale_test.c -lm
run "scales: white-key mapping and note lifecycle" "$OUT/scale_test"
run "DSP render (ANALOG preset 0)" "$OUT/hostsim" 0 0 1 "$OUT/render.wav"
mkdir -p build/tracks_demo
run "TRACKS: 4-track pattern, live recording (lengths, swing), voice budget, engine switch, cost" env TRACKS=build/tracks_demo "$OUT/hostsim" 0 0 1 "$OUT/tracks.wav"
# LNP_SEQ_UI=1: a project from an older SLOOP (FUN1..FUN5) is read only there (LIVEnPERF: its defaults)
$CC -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -o "$OUT/project_test" tests/project_test.c -lm
run "project formats (FUN4 / FUN3 / FUN2 / FUN1 -> FUN5), capture / apply, autosave" "$OUT/project_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/slicer_test" tests/slicer_test.c -lm
mkdir -p build/slicer_demo
run "SLICER: no clicks, timing, sync with the sequencer, STUT, cost, demos" "$OUT/slicer_test" build/slicer_demo
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fm6_test" tests/fm6_test.c -lm
mkdir -p build/fm6_demo
run "FM6: algorithms, envelopes, retrigger, DC, clipping, macros, patch formats, voices, the bank, demos" "$OUT/fm6_test" build/fm6_demo
# LIVEnPERF 2.6: J-DX7, shared with the J Edition: its samples, no clicks, 2.5's sounds, storage, PTCH
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_dx7_test" tests/shared_dx7_test.c -lm
run "J-DX7: the J Edition's samples, values and keys without clicks, sounds of before 2.6, storage, PTCH and OPS" "$OUT/shared_dx7_test"
$CC -O2 -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_dx7_smk" tests/shared_dx7_test.c -lm
run "J-DX7 on the SMK-37 Pro" "$OUT/shared_dx7_smk"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/noise_clock_test" tests/noise_clock_test.c -lm
run "NOISE LFSR: the clock follows the keys past the sample rate (NZ ARCADE, clipper-fm1 #10)" "$OUT/noise_clock_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/sample_pitch_test" tests/sample_pitch_test.c -lm
run "SAMPLE: the pitch follows the keys to the top of the keyboard (up to the decode bound)" "$OUT/sample_pitch_test"
# (GRAIN's release test: GRAIN retired in LIVEnPERF 1.1)
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/phys_tune_test" tests/phys_tune_test.c -lm
run "PHYS: every pitched preset in tune (+-5 cents; a curved bridge +-20), notes 28..100" "$OUT/phys_tune_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/ladder_iv_test" tests/ladder_iv_test.c -lm
run "LADDER: WAV2's oscillator 2 interval (0, +7, +12, -12, +19, +24 semitones; 0..3 as before)" "$OUT/ladder_iv_test"
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    $CC -O2 -w ${b#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_mini_${b%%:*}" tests/shared_mini_test.c -lm
    run "LIVEnPERF 2.6 (${b%%:*}): J-MINI, the engine shared with the J Edition: its samples, no click, 2.5's sounds converted, a USER sound kept" "$OUT/shared_mini_${b%%:*}"
done
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_mini_old_test" tests/shared_mini_old_test.c -lm
run "LIVEnPERF 2.6: the shared J-MINI as the J Edition builds it (JE_OLD_LAW 1): its samples, every mark" "$OUT/shared_mini_old_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/unison_level_test" tests/unison_level_test.c -lm
run "UNISON: every engine spreads its voices' phases (no stack of voices in phase over POLY)" "$OUT/unison_level_test"
run "the editor protocol and the other inputs (USB / TRS MIDI, damaged flash) fuzzed under ASan + UBSan, and its reproducers" sh tests/editor_fuzz.sh "${EDFZ_N:-2000}" 1
# LIVEnPERF on the SMK-37 Pro (BOARD_SMK37): the flash map never reaches the head, BTIF / USRTRIM, USR, key_mac (DevOps)
$CC -O2 -DBOARD_SMK37=1 -Ifirmware/hal -Ifirmware/src -o "$OUT/smk_flash_test" tests/smk_flash_test.c
run "SMK-37 Pro flash map: allow-lists never reach the head, BTIF/USRTRIM, key_mac; songs in 0xC2000-0xD5FFF; (1.4) USR2" "$OUT/smk_flash_test"
$CC -O2 -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_ldr_net_test" tests/smk_ldr_net_test.c
run "SMK-37 (1.4): the update loader never reaches the stock USR resources under USR2" "$OUT/smk_ldr_net_test"
$CC -O2 -o "$OUT/smk_words_test" tests/smk_words_test.c
run "SMK-37: the hints name its printed buttons (HOLD BT FOR SOUNDS), the words stay words" "$OUT/smk_words_test"
$CC -O2 -o "$OUT/lnp_batt_test" tests/lnp_batt_test.c
run "SMK-37: the time left on the battery (its measured discharge), USB, the warnings once each" "$OUT/lnp_batt_test"
$CC -O2 -DBOARD_SMK37=0 -o "$OUT/lnp_batt_fm1" tests/lnp_batt_test.c
run "FM-1: the time left on the battery (its measured discharge, 1.0.1), USB, the warnings once each" "$OUT/lnp_batt_fm1"
# LIVEnPERF 2.5 (from the Yei Edition's player's reports): the SMK-37's function pads, one press = one hit; its volume kept
$CC -O1 -w -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_padfn_test" tests/lnp_padfn_test.c -lm
run "LIVEnPERF 2.5 (smk): a function pad: one press, one hit (tremble, bounce, spring back; soft to hard); the notes as they were; TAP's time" "$OUT/lnp_padfn_test"
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w -DBOARD_SMK37=1 \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_vol25_test" tests/lnp_vol25_test.c -lm
run "LIVEnPERF 2.5 (smk): the volume kept over a power-off: written once, still and quiet, never in SHOW nor at nothing" "$OUT/lnp_vol25_test"
$CC -O2 -DBOARD_SMK37=1 -Ifirmware/hal -Ifirmware/src -o "$OUT/ldr_mirror_test" tests/ldr_mirror_test.c
run "SMK update loader: an older app's update record copied to the stock 016 place (0xBEF00)" "$OUT/ldr_mirror_test"
$CC -O2 -w -DLNP_VEL_SMK=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/vel_curve" tests/vel_curve.c -lm
run "SMK velocity (0.9): no preset brightens in one step over 110, the level follows the velocity" "$OUT/vel_curve"
$CC -O2 -w -DLNP_WAVE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/regress" tests/regress.c -lm
# the CPU budget: counted by the kernel on macOS; elsewhere under callgrind when valgrind is there (exact, ~45 s;
# SKIP_CPU_VALGRIND=1 to time instead, which is only a rough check)
if [ -z "$SKIP_CPU_VALGRIND" ] && command -v valgrind >/dev/null 2>&1; then export CPU_VALGRIND=1; fi
run "regression: golden renders, health, voices, CPU budget" "$OUT/regress" tests/golden.txt tests/cpu_baseline.txt
# SLOOP's step sequencer (song/4track_mix, slicer/song_gate_stut): rendered only with LNP_SEQ_UI=1 (CPU timed here)
$CC -O2 -w -DLNP_SEQ_UI=1 -DLNP_WAVE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/regress_seq" tests/regress.c -lm
run "regression with SLOOP's sequencer (LNP_SEQ_UI=1): the same golden file, its 2 song renders too" \
    env -u CPU_VALGRIND SKIP_CPU_VALGRIND=1 "$OUT/regress_seq" tests/golden.txt tests/cpu_baseline.txt
# SLICE (tests/slice_test.c; LIVEnPERF after 1.2.3: built by default): a user-style loop (tests/slice_loop.py) as a
# slot image (fm1_sample_upload.py build), and BREAK, the example docs/samples/examples/break.bin (2.7: no more built in)
python3 tools/gen_waves.py build/genwav >/dev/null &&   # (a test input only: since 1.3 no package has its sounds)
    python3 tests/slice_loop.py "$OUT/slice_loop" >/dev/null &&
    python3 tools/fm1_sample_upload.py build LOOP "$OUT/slice_loop" "$OUT/slice_loop.wav" >/dev/null || fail=1
# (2.4.1) LNP_SEQ_UI=1: the demos are SLOOP's sequences. Without its sequencer no slice played and their peak was only the
# reverb's tail of the test before, gone with the presets' REVERB
$CC -O2 -w -DLNP_SEQ_UI=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/slice_test" tests/slice_test.c -lm
mkdir -p build/slice_demo
run "SLICE: BREAK from its slot, AUTO onsets, REV, keys, ONE / GATE / LOOP, demos" "$OUT/slice_test" "$OUT/slice_loop" build/slice_demo
# (after 1.3, Jim 2026-12-13) nothing of the Hügelton Sample Pack (gen_waves.py) in a package
run "samples: CC0 only (no gen_waves.py in the build; the GM kit and BREAK from samples-cc0/KIT)" sh tests/cc0_only.sh

# TARGET_BUDGET_WARN=1 (LIVEnPERF's CI, Jim's decision 2026-12-03): reported, not a failure. JieLi's toolchain
# as fm1-build installs it inlines less than the one the budgets were taken with (SLOOP 2.8.5); to be looked at
# before installing
if [ -n "$TARGET_BUDGET_WARN" ]; then
    echo "== regression: target cost of the render loops (a warning only: TARGET_BUDGET_WARN)"
    python3 tests/target_budget.py build/felucca.dis tests/target_budget.txt || echo "target cost: OVER BUDGET (warning)"
else
run "LIVEnPERF 2.7: the bytes that put the mixing code where a measured build has it (tools/build.py LNP_PIN)" python3 tests/lnp_pin_test.py
run "regression: target cost of the render loops" python3 tests/target_budget.py \
    build/felucca.dis tests/target_budget.txt
fi
# the render split over the two cores (fx.c mix_units): the golden renders and tests/mix_split_test.c (three
# FORMANT, FM6 or PHYS parts, S&H LFOs, mutes, the drums through the SLICER and the FILTER, the metronome: every
# split of the units against none) under every mode of the host double of core 1, and under ThreadSanitizer
for k in 0 1; do $CC -O2 -w -Ibuild/gen -Ifirmware/src -DLNP_TEXTURE=1 -DLNP_SEQ_UI=1 -DLNP_FXLATE=$k -o "$OUT/lnp_fxlate$k" tests/lnp_fxlate_test.c -lm; done
"$OUT/lnp_fxlate0" "$OUT/fxlate0.bin" && "$OUT/lnp_fxlate1" "$OUT/fxlate1.bin" || fail=1
run "LIVEnPERF 2.7: the buses, DUST, PUNCH and the master on the second core: the same sound, one block late" "$OUT/lnp_fxlate1" CMP "$OUT/fxlate0.bin" "$OUT/fxlate1.bin"
rm -f "$OUT/fxlate0.bin" "$OUT/fxlate1.bin"
for b in 0 1; do
    $CC -O2 -w $([ $b = 1 ] && echo -DBOARD_SMK37=1) -DFRZ_STEP=100000u -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_freeze0" tests/lnp_freeze_test.c -lm
    $CC -O2 -w $([ $b = 1 ] && echo -DBOARD_SMK37=1) -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_freeze1" tests/lnp_freeze_test.c -lm
    run "LIVEnPERF 2.7: FREEZE's reverb halved a piece a block: the same sound as at once (board $b)" "$OUT/lnp_freeze1" $("$OUT/lnp_freeze0")
done
run "the render split over the two cores: every mode of the second core's host double (tests/cpu1_modes.sh)" sh tests/cpu1_modes.sh

run "installer CLI (fm1_install.py) against a simulated FM-1" python3 tests/install_test.py
run "the offline editor (one file, nothing next to it); the offline site (sw.js, manifest)" python3 tests/site_test.py

if command -v node >/dev/null 2>&1; then
    run "web pages: editor protocol, samples, packages, update protocol" node web/test_web.mjs
    rm -rf "$OUT/pwa-site" && python3 web/make_site.py build/felucca.fwsc 2.7 "$OUT/pwa-site" >/dev/null &&
        run "the site without internet in Chromium (skipped without Playwright)" node tests/pwa_test.mjs "$OUT/pwa-site"
else
    echo "== skip web tests (no node)"
fi

# the browser audio preview (web editor): the same engines in WASM as on the host, when it is built
# (python3 tools/build_preview.py: Emscripten, or clang + wasm-ld)
if [ -f build/preview/sloop-preview.wasm ]; then
    run "the editor's audio preview: WASM == host, all 12 engines" sh tests/run_preview_tests.sh
fi
# LIVEnPERF 2.0-A A5: the page's model a port reads (lnp_view.h), LNP_VIEW 1 as the VIBE builds it, ASan + UBSan
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_view_test" tests/lnp_view_test.c -lm
run "LIVEnPERF 2.0-A: the page's model for a port (lnp_view: columns, title k/n, footer, rows, header)" "$OUT/lnp_view_test"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/lnp_drumfx_test" tests/lnp_drumfx_test.c -lm
run "LIVEnPERF 2.6.3: FX pressed on the drums' pages: FILTER, SLICER and INSERT move the drums, not the preset" "$OUT/lnp_drumfx_test"
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    $CC -O1 -w ${b#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/lnp_wheels_${b%%:*}" tests/lnp_wheels_test.c -lm
    run "LIVEnPERF 2.7 (${b%%:*}): the wheels: a preset's pages one sequence, Show's shift, the fourth wheel the intensity of what is seen" \
        "$OUT/lnp_wheels_${b%%:*}"
done
# LIVEnPERF 2.1 (Jim 2026-12-18, the presets first): the navigation, FM-1 and SMK-37 (the same code), ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_nav21_${b%%:*}" tests/lnp_nav21_test.c -lm &&
    run "LIVEnPERF 2.1 (${b%%:*}): PRESETS BANKS BANK LIST, PLACES first; SAVE / HOME; the levels' knob: banks on STAGE, rows in the lists" "$OUT/lnp_nav21_${b%%:*}"
done
# LIVEnPERF 2.3 (UX's GLO review, the coordinator 2026-12-19): GLO, FM-1 and SMK-37, ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_glo23_${b%%:*}" tests/lnp_glo23_test.c -lm &&
    run "LIVEnPERF 2.3 (${b%%:*}): GLO: SELECT, PRESETS walk its pages and edit nothing, ALGORITHM nothing; SAVE held nothing; PLAYER CH only with MULTI, GLO k/n; CLICK OFF/ON; the SMK: MODE CONTROL asked, < > and the pads nothing" "$OUT/lnp_glo23_${b%%:*}"
done
# LIVEnPERF 2.5 (Jim 2026-12-22): SELECT turns the pages on every screen that has more than one, ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_select_${b%%:*}" tests/lnp_select_test.c -lm &&
    run "LIVEnPERF 2.5 (${b%%:*}): SELECT and PRESETS turn the pages on every screen, no wrap, nothing edited; a preset's pages and the drums' one sequence" "$OUT/lnp_select_${b%%:*}"
done
# LIVEnPERF 2.7 (Jim 2026-12-23): a synth's panel on the pages, from the list both firmwares read, ASan + UBSan
for b in short:-DLNP_PANEL_SHORT=1 long:-DLNP_PANEL_SHORT=0; do   # (the FM-1's short names; the list's own, as the SMK-37 shows)
    pw=   # (after 2.7: neither board has WAVE)
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} $pw \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_panel_${b%%:*}" tests/lnp_panel_test.c -lm &&
    run "LIVEnPERF 2.7 (${b%%:*} names): the J-106's panel on the pages: its rows, the knobs' values, SELECT and EDIT, no value lost" "$OUT/lnp_panel_${b%%:*}"
done
# LIVEnPERF 2.7 (Jim 2026-12-23): SHOW's volumes by knob, FM-1 and SMK-37, ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_showvol_${b%%:*}" tests/lnp_showvol_test.c -lm &&
    run "LIVEnPERF 2.7 (${b%%:*}): SHOW's shift (SAVE): ALGORITHM the preset's volume, PRESETS the drums', given back leaving Show" "$OUT/lnp_showvol_${b%%:*}"
done
# LIVEnPERF 2.7.x (Jim on the FM-1): a preset edited and left: said as it is left, no mark, Show not held; ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_leave_${b%%:*}" tests/lnp_leave_test.c -lm &&
    run "LIVEnPERF 2.7.x (${b%%:*}): a preset edited and left: said first, its edit gone, no red mark, Show at once; SAVE held on a preset's page: that preset, every engine's knobs" "$OUT/lnp_leave_${b%%:*}"
done
# LIVEnPERF 2.7.2: another firmware's data asked about (ASan + UBSan); a late half; J-MINI's accent on the SMK-37
for b in "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_foreign_${b%%:*}" tests/lnp_foreign_test.c -lm &&
    run "LIVEnPERF 2.7.2 (${b%%:*}): another edition's data in the store: asked, not a byte written before the answer" "$OUT/lnp_foreign_${b%%:*}"
done
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    $CC -O2 -w -DUI_MS_TICKS=1 ${b#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_bootmsg_${b%%:*}" tests/lnp_bootmsg_test.c -lm
    run "LIVEnPERF 2.7.2 (${b%%:*}): a notice made at power-on is shown its whole time after the splash" "$OUT/lnp_bootmsg_${b%%:*}"
done
run "LIVEnPERF 2.7.2: no switch tested before felucca.c defines it, both boards; the SMK-37's OTHER DATA FOUND wired in" sh tests/undef.sh
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_late_test" tests/lnp_late_test.c -lm
run "LIVEnPERF 2.7.2: a half buffer past its deadline does not lose the next one" "$OUT/lnp_late_test"
$CC -O2 -w -DBOARD_SMK37=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_mini_vel" tests/lnp_mini_vel_test.c -lm
run "LIVEnPERF 2.7.2 (SMK-37): J-MINI's tone does not jump between two keys struck nearly the same" "$OUT/lnp_mini_vel"
# LIVEnPERF 2.6 (Jim on the Pro): the red mark only for what was edited, FM-1 and SMK-37, ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_red26_${b%%:*}" tests/lnp_red26_test.c -lm &&
    run "LIVEnPERF 2.6 (${b%%:*}): nothing edited, no red mark: a retired engine's preset chosen, DRUMS muted (kept on GROOVE only); STAGE's red line; the drums' LEVEL on GROOVE" "$OUT/lnp_red26_${b%%:*}"
done
# LIVEnPERF 2.6: J-8, the engine shared with the J Edition, FM-1 and SMK-37, ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/shared_ju8_${b%%:*}" tests/shared_ju8_test.c -lm &&
    run "LIVEnPERF 2.6 (${b%%:*}): J-8: the J Edition's sound, every value over its range, no click, stored and loaded, its pages" "$OUT/shared_ju8_${b%%:*}"
done
# LIVEnPERF 2.5 (Jim 2026-12-21): a language loaded with the web editor, FM-1 and SMK-37, ASan + UBSan
run "LIVEnPERF 2.5: the languages' tables (keys, widths, letters, the pack's size, LNG_CAT)" python3 tools/lang_pack.py --check
for l in es pt it fr de ru; do python3 tools/lang_pack.py $l -o "$OUT/$l.lnplang" --expect "$OUT/$l.exp" > /dev/null || fail=1; done
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_lang_${b%%:*}" tests/lnp_lang_test.c -lm &&
    run "LIVEnPERF 2.5 (${b%%:*}): GLO > LANGUAGE, the editor's cmd 102 (cut, damaged, out of order, PLAY, SHOW: refused, only its own flash written), every text, names as they are; es pt it fr de ru" \
        sh -c 'for l in es pt it fr de ru; do "$0" "$1/$l.lnplang" "$1/$l.exp" || exit 1; done' "$OUT/lnp_lang_${b%%:*}" "$OUT"
done
$CC -o "$OUT/lnp_mwheel_test" tests/lnp_mwheel_test.c
run "LIVEnPERF 2.7: the SMK-37's mod wheel at rest is 0, after a false reading or a push against its stop" "$OUT/lnp_mwheel_test"
# LIVEnPERF 2.6.3 (QA): a value that is a list of names, a name a detent, on both panels
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    $CC -O1 -w ${b#*:} -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_names_${b%%:*}" tests/lnp_names_test.c -lm &&
    run "LIVEnPERF 2.6.3 (${b%%:*}): a value that is a list of names: a name a detent, up and down, on every engine" "$OUT/lnp_names_${b%%:*}"
done
# LIVEnPERF 2.2 (ux/lectura-1m, Jim 2026-12-18): STAGE read at 1 m, FM-1 and SMK-37, ASan + UBSan, nothing cut
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_stage22_${b%%:*}" tests/lnp_stage22_test.c -lm &&
    run "LIVEnPERF 2.2 (${b%%:*}): STAGE at 1 m: the bank in its colour, the amber band, the knobs, the bank line, no bulb, SHOW" "$OUT/lnp_stage22_${b%%:*}"
done
# LIVEnPERF 2.3.1 (Jim; UX guardado-2.3.1): SAVE held saves what is on the screen (a preset's page: the preset, then
# the bank), says what and where in two messages, asks over a USER sound other banks play; the messages' times
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_231s_${b%%:*}" tests/lnp_231s_test.c -lm &&
    run "LIVEnPERF 2.3.1 (${b%%:*}): SAVE held: the preset on its pages (U01 new or its own, asked over other banks), else the bank; two messages; their times" "$OUT/lnp_231s_${b%%:*}"
done
# LIVEnPERF 2.4 (Jim 2026-12-21: one 2.4): SAVE held's answers kept while SAVE is down (GLO, STOP TO SAVE, the store
# question with its yes), not another message; a knob under a notice of what was not kept; every USER groove full and
# the GRID emptied; the SMK's PARA on ALL PRESETS opens PUT IN BANK
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_24_${b%%:*}" tests/lnp_24_test.c -lm &&
    run "LIVEnPERF 2.4 (${b%%:*}): SAVE held's answers kept, a knob under a notice, USER grooves full + GRID emptied, PUT IN" "$OUT/lnp_24_${b%%:*}"
done
# LIVEnPERF 2.4 (QA Web G-1): SAVE held while ALL PRESETS lets a preset be heard: the bank as it was, never the one heard
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_save24_${b%%:*}" tests/lnp_save24_test.c -lm &&
    run "LIVEnPERF 2.4 (${b%%:*}): SAVE held on ALL PRESETS stores the bank, not the preset heard; a USER's EDIT from there it alone" "$OUT/lnp_save24_${b%%:*}"
done
# LIVEnPERF 2.3 (UX bateria-propuesta-2.3): the drums' branch, FM-1 and SMK-37, ASan + UBSan: GROOVE's KNOB 1 loads (OFF,
# KEYS, the grooves), the GRID the bank's groove or what to do, EDITED and SAVE held into a USER, NOT SAVED before the
# groove changes, KNOB 4 STORE / CLEAR, HOME back where the drums were opened (four ways), SEQ round the four pages
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_drum23_${b%%:*}" tests/lnp_drum23_test.c -lm &&
    run "LIVEnPERF 2.3 (${b%%:*}): the drums: GROOVE loads, GRID, EDITED + SAVE held into a USER, NOT SAVED, STORE / CLEAR, HOME's origins, SEQ round" "$OUT/lnp_drum23_${b%%:*}"
done
# LIVEnPERF 2.3 (QA matriz v23, second pass): the bank's header saved once, not at every knob step (M2), ASan + UBSan
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_qa23b_${b%%:*}" tests/lnp_qa23b_test.c -lm &&
    run "LIVEnPERF 2.3 (${b%%:*}): QA v23 b: the bank's header written once after a burst of knob steps" "$OUT/lnp_qa23b_${b%%:*}"
done
# LIVEnPERF 2.3 (QA on 2.2, matriz v23), FM-1 and SMK-37, ASan + UBSan: BANK PRESETS' KNOB 1 / presets' wheel over a
# preset edited (NOT SAVED, the end stop nothing), ARP's edits the preset's, SAVE held on the GRID (a USER), a bank's
# own drum level at power-on, ENGINE's RESET pad asked (SMK), ERASE LOADED named, NEW BANK's HOME keeps its name
for b in fm1: "smk:-DBOARD_SMK37=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_qa23a_${b%%:*}" tests/lnp_qa23a_test.c -lm; then
        run "LIVEnPERF 2.3 (${b%%:*}): QA 2.2's lost edits: BANK PRESETS asks NOT SAVED, ARP edited, GRID SAVE, drum level at power-on, RESET pad, ERASE LOADED, NEW BANK's HOME" "$OUT/lnp_qa23a_${b%%:*}"
    fi
done
# LIVEnPERF 2.3.1 (the coordinator's list, the Auditor's notes on 2.3), FM-1 and SMK-37, ASan + UBSan: MIDI CC 120 turns
# LATCH off and ends its arpeggio (123 keeps it), a channel's panic ends that channel's notes only and what its tracks
# sent to MIDI OUT; GLO's CLICK / TUNE / DUCK written ~2 s after the touch (not playing); backup 98 answers once written,
# CLICK 0 / 2 only; LNP_SEQ_UI=1: SLOOP's menu closed in the COUNT IN, WAIT 1 or SHOW writes nothing then
for b in fm1: "smk:-DBOARD_SMK37=1" "seq:-DLNP_SEQ_UI=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w ${b#*:} \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_231a_${b%%:*}" tests/lnp_231a_test.c -lm; then
        run "LIVEnPERF 2.3.1 (${b%%:*}): CC 120 and LATCH, a channel's panic its own, GLO written in ~2 s, backup 98 once written, the menu's write" "$OUT/lnp_231a_${b%%:*}"
    fi
done
# LIVEnPERF 2.0 (Jim 2026-12-17): FM6's algorithm drawn on the unit (the ALG cell, the knob's large view), ASan + UBSan
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_alg_test" tests/lnp_alg_test.c -lm
run "LIVEnPERF 2.0: FM6's algorithm drawn (32 layouts, carriers below, modulators above, its box; the EDIT 1 cell)" "$OUT/lnp_alg_test"
# LIVEnPERF 2.0 (DevOps, Elite: SysEx lost at rest on STAGE): the battery, the hint, a tip moving send only their strips
for v in "" "-DBOARD_SMK37=1" "-DBOARD_SMK37=1 -DLNP_TEST=1"; do
    $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w $v \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_stage_strip_test" tests/lnp_stage_strip_test.c -lm
    run "LIVEnPERF 2.0: STAGE at rest, strips only, never the whole screen ($v)" "$OUT/lnp_stage_strip_test"
done
# LIVEnPERF 2.0 (QA navigation NV-03, NV-09..NV-14): a question armed is a no to any other button, key or knob, its text
# gone with it; PAT BANK's DELETE one of them; the level wheel from the drums where HOME goes. ASan + UBSan
for v in "" "-DLNP_PADS=1 -DLNP_FADERS=1"; do
    if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w $v \
        -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_arm_test" tests/lnp_arm_test.c -lm; then
        run "LIVEnPERF 2.0: questions armed (SAVE AGAIN) cancelled by any other control; drums' HOME and level wheel; no action called SAVE; NAME's DEL $v" "$OUT/lnp_arm_test"
    fi
done
# LIVEnPERF 2.0 (QA QW-V20-E28, the coordinator): ALGORITHM's or TAP's tempo momentary until SAVE (no red mark, no NOT
# SAVED); SONG > BPM an edit. ASan + UBSan
if san_build $CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -w \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_tempo_test" tests/lnp_tempo_test.c -lm; then
    run "LIVEnPERF 2.0: a tempo moved by ALGORITHM or tapped is momentary until SAVE (no NOT SAVED); SONG > BPM is an edit" "$OUT/lnp_tempo_test"
fi
# LIVEnPERF 2.0: lnp-host (targets/linux) sends the controller's SysEx only to its HELLO's port, the editor's only to
# its request's (lnp_route.h)
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -o "$OUT/lnp_route_test" \
    tests/lnp_route_test.c
run "LIVEnPERF 2.0: lnp-host's SysEx back to its own port (lnp_route: the SMK controller, the editor)" "$OUT/lnp_route_test"

# LIVEnPERF 2.0: the core on two threads (lnp_mt.h, a port whose audio and main flows run in parallel) under
# ThreadSanitizer: no race with the lock; without it, the test must see races (it would not catch them otherwise)
for v in "" -DLNP_MT_SPIN; do                            # (Linux's mutex with priority inheritance; the spin lock)
    gcc -O1 -g -fsanitize=thread -w $v -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_mt_test" tests/lnp_mt_test.c -lm -lpthread
    run "LIVEnPERF 2.0: the core on two threads under TSan (lnp_mt.h): audio and main never race $v" \
        env TSAN_OPTIONS="halt_on_error=1 exitcode=66" "$OUT/lnp_mt_test" 3000
done
gcc -O1 -g -fsanitize=thread -w -DNOLOCK -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/lnp_mt_nolock" tests/lnp_mt_test.c -lm -lpthread
run "the same without the lock: TSan sees the races (the test is able to)" \
    sh -c 'for i in 1 2 3; do env TSAN_OPTIONS="halt_on_error=1 exitcode=66" "$0" 5000 > /dev/null 2>&1 || exit 0; done; exit 1' \
    "$OUT/lnp_mt_nolock"   # (5000 as the CI's vibe.yml: at 3000, under the whole suite's load, TSan missed the races 2
# runs in 2, alone it sees them; at 5000 it still missed them once under load (suite8): up to 3 runs, one that sees them
# is enough: the check is that the test can see a race, TSan's scheduling is not deterministic)

[ $fail -eq 0 ] && echo "ALL HOST TESTS PASSED${SHARD:+ (part $SHARD of $SHARDS, counted from 0; $nrun tests in all)}" || { echo "HOST TESTS FAILED"; exit 1; }
