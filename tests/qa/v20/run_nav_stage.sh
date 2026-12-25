#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA 2.0 "La pantalla principal muestra sonidos": tests/qa/v20/nav_stage_test.c on the FM-1 (host, real firmware).
#   1. walk   every screen reached from STAGE (parts hidden, then shown; SHOW's too): no text names T1 / T2 / T3 or
#             TRACK 1..3. Found today: tests/qa/v20/nav_stage_known.txt (V20-T123), each required once Core drops it.
#   2. stage  STAGE (rehearsal) and SHOW with the list of sounds. The contract's checks (SELECT = the sounds,
#             ALGORITHM = tempo, the drums' strip and MUTED, a key plays the sound chosen) only when firmware/src
#             defines lnp_play_place and lnp_place_of (-DQA_V20_CONTRACT=1); otherwise "PENDIENTE CONTRATO: ..."
#             and they pass. The pick, HOME / SAVE levels, LATCH shown and SHOW's flash run always.
# Exit 0 when every failure found is in nav_stage_known.txt.
#   QUICK=1    hidden depth 3, shown depth 2 (~2 min, for CI); default: DEPTH=10 PDEPTH=8 NODES=1200 (~26 min: 1200 + 1082 screens)
#   CONTRACT=0|1  force the contract's checks off / on (default: detected)
#   ASAN=1     -fsanitize=address,undefined (slower)
#   OUT=dir    reports (default /tmp/qa-nav-stage): {stage,stagep,hidden,parts}/violations.txt, t123.txt, nodes.txt
# The walk: the FM-1 only (tests/qa/nav_fm1_test.c's FM-1 edges and encoders). The stage checks: the FM-1 and the
# SMK-37 (-DBOARD_SMK37=1, its HAL's inputs: fm1_in.pressed / released / enc_steps, the guide closed first; SMK=0: not).
# (needs build/gen: python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()")
set -e
cd "$(dirname "$0")/../../.."
OUT=${OUT:-/tmp/qa-nav-stage}
DEPTH=${DEPTH:-10}
PDEPTH=${PDEPTH:-8}
NODES=${NODES:-1200}
if [ -n "$QUICK" ] && [ "$QUICK" != 0 ]; then DEPTH=3; PDEPTH=2; fi
[ -d build/gen ] || python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()" >/dev/null
# the contract: defined (not only named in a comment) in firmware/src
if [ -z "$CONTRACT" ]; then
    CONTRACT=0
    if grep -Eq '^[A-Za-z_][A-Za-z0-9_ ]*[ *]lnp_play_place *\(' firmware/src/*.c firmware/src/*.h 2>/dev/null &&
       grep -Eq '^[A-Za-z_][A-Za-z0-9_ ]*[ *]lnp_place_of *\(' firmware/src/*.c firmware/src/*.h 2>/dev/null; then
        CONTRACT=1
    fi
fi
echo "nav_stage: contract (lnp_play_place, lnp_place_of) $( [ "$CONTRACT" = 1 ] && echo present || echo 'absent: PENDIENTE CONTRATO')"
# 2.1's (the presets first: SAVE / HOME, the PRESETS knob; lnp_lists_pg in firmware/src); CONTRACT21=0|1 forces it
if [ -z "$CONTRACT21" ]; then
    CONTRACT21=0
    grep -Eq 'lnp_lists_pg|lnp_lists_wheel' firmware/src/*.h 2>/dev/null && CONTRACT21=1
fi
CF="-O1 -w"
[ -n "$ASAN" ] && CF="-O1 -g -w -fsanitize=address,undefined -fno-sanitize=shift-base -fno-omit-frame-pointer"
CF="$CF -DQA_V21_CONTRACT=$CONTRACT21"
mkdir -p "$OUT"
BIN="$OUT/nav_stage_test"
# shellcheck disable=SC2086
cc $CF -DQA_V20_CONTRACT=$CONTRACT -I build/gen -I firmware/src -I firmware/hal -I tests -o "$BIN" \
    tests/qa/v20/nav_stage_test.c -lm
KNOWN="$(pwd)/tests/qa/v20/nav_stage_known.txt"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
rc=0
"$BIN" stage -o "$OUT/stage" -k "$KNOWN" | grep -v "^CUT " || true
"$BIN" stage -p -o "$OUT/stagep" -k "$KNOWN" | grep -v "^CUT \|^PENDIENTE" || true
# the SMK-37: the stage checks only (its HAL's inputs: fm1_in.pressed / enc_steps, K3 SELECT, K4 ALGORITHM)
if [ "${SMK:-1}" != 0 ]; then
    # shellcheck disable=SC2086
    cc $CF -DBOARD_SMK37=1 -DQA_V20_CONTRACT=$CONTRACT -I build/gen -I firmware/src -I firmware/hal -I tests \
        -o "$BIN.smk" tests/qa/v20/nav_stage_test.c -lm
    echo "== SMK-37"
    "$BIN.smk" stage -o "$OUT/stage_smk" -k "$KNOWN" | grep -v "^CUT \|^PENDIENTE" || true
fi
"$BIN" walk -d "$DEPTH" -n "$NODES" -o "$OUT/hidden" -k "$KNOWN" | grep -v "^CUT " | grep -v "^NEW T123" | grep -v "^    " || true
"$BIN" walk -p -d "$PDEPTH" -n "$NODES" -o "$OUT/parts" -k "$KNOWN" | grep -v "^CUT " | grep -v "^NEW T123" | grep -v "^    " || true
DIRS="stage stagep hidden parts"
[ "${SMK:-1}" != 0 ] && DIRS="$DIRS stage_smk"
for d in $DIRS; do
    [ -f "$OUT/$d/violations.txt" ] || { echo "nav_stage: $d did not finish"; rc=1; continue; }
    if grep -q '^NEW' "$OUT/$d/violations.txt"; then rc=1; grep -A2 '^NEW' "$OUT/$d/violations.txt" | head -60; fi
done
t=$(cat "$OUT/hidden/t123.txt" "$OUT/parts/t123.txt" 2>/dev/null | cut -f2 | sort -u | wc -l)
k=$(grep -c "	T123	" "$KNOWN" 2>/dev/null || true)
echo "nav_stage: T1-T3 on screen: $t distinct screen|text ($k known); inventory $OUT/{hidden,parts}/t123.txt"
[ $rc -eq 0 ] && echo "nav_stage: ok (no new failures)" || echo "nav_stage: NEW failures, see $OUT/*/violations.txt"
exit $rc
