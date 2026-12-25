#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA: the FM-1's navigation and screens in rehearsal (tests/qa/nav_fm1_test.c), parts hidden (the factory default) and
# parts shown. Exit 0 when every failure found is in tests/qa/nav_fm1_known.txt (each with its NAV-n id).
#   DEPTH=n    the walk's depth, parts hidden (default 10); NODES=n at most n screens (default 1200: ~30 min on one
#              core); PDEPTH=n the same, parts shown (default 8, ~1050 screens, ~25 min); QUICK=1: depth 4 (~5 min)
#   ASAN=1     built with -fsanitize=address,undefined (slower: use with QUICK=1)
#   CONTRACT=0|1  2.0's STAGE checks (SELECT the sound, ALGORITHM the tempo) off / on (default: detected)
#   OUT=dir    where the reports go (default /tmp/qa-nav): violations.txt, nodes.txt, edges.tsv, dead.txt, writes.txt
# (needs build/gen: the generated headers, as tests/run_tests.sh)
set -e
cd "$(dirname "$0")/../.."
OUT=${OUT:-/tmp/qa-nav}
DEPTH=${DEPTH:-10}
PDEPTH=${PDEPTH:-8}
NODES=${NODES:-1200}
if [ -n "$QUICK" ]; then DEPTH=4; PDEPTH=4; fi
CF="-O1 -w"
[ -n "$ASAN" ] && CF="-O1 -g -w -fsanitize=address,undefined -fno-omit-frame-pointer"
mkdir -p "$OUT"
BIN="$OUT/nav_fm1_test"
# 2.0's contract (STAGE: SELECT the sounds, ALGORITHM the tempo): defined in firmware/src (as run_nav_stage.sh);
# CONTRACT=0|1 forces it
if [ -z "$CONTRACT" ]; then
    CONTRACT=0
    if grep -Eq '^[A-Za-z_][A-Za-z0-9_ ]*[ *]lnp_play_place *\(' firmware/src/*.c firmware/src/*.h 2>/dev/null &&
       grep -Eq '^[A-Za-z_][A-Za-z0-9_ ]*[ *]lnp_place_of *\(' firmware/src/*.c firmware/src/*.h 2>/dev/null; then
        CONTRACT=1
    fi
fi
echo "nav_fm1: 2.0 contract $( [ "$CONTRACT" = 1 ] && echo 'present: SELECT on STAGE = the sound, ALGORITHM = the tempo' || echo 'absent: SELECT on STAGE = the tempo')"
# 2.1's (the presets first: HOME and the PRESETS knob, lnp_lists_pg in firmware/src); CONTRACT21=0|1 forces it
if [ -z "$CONTRACT21" ]; then
    CONTRACT21=0
    grep -Eq 'lnp_lists_pg|lnp_lists_wheel' firmware/src/*.h 2>/dev/null && CONTRACT21=1
fi
echo "nav_fm1: 2.1 contract $( [ "$CONTRACT21" = 1 ] && echo 'present: HOME back where a page was opened, PRESETS walks no levels' || echo absent)"
# shellcheck disable=SC2086
cc $CF -DQA_V21_CONTRACT=$CONTRACT21 -DQA_V20_CONTRACT=$CONTRACT -I build/gen -I firmware/src -I firmware/hal -I tests -o "$BIN" tests/qa/nav_fm1_test.c -lm
KNOWN="$(pwd)/tests/qa/nav_fm1_known.txt"
rc=0
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
"$BIN" -d "$DEPTH" -n "$NODES" -o "$OUT/hidden" -k "$KNOWN" | grep -v "^CUT " || true
"$BIN" -p -d "$PDEPTH" -n "$NODES" -o "$OUT/parts" -k "$KNOWN" | grep -v "^CUT " || true
if grep -q '^NEW' "$OUT/hidden/violations.txt" "$OUT/parts/violations.txt"; then rc=1; fi
[ $rc -eq 0 ] && echo "nav_fm1: ok (no new failures)" || echo "nav_fm1: NEW failures, see $OUT/*/violations.txt"
exit $rc
