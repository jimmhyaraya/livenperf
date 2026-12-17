#!/bin/sh
# QA 2.0 asig: the automatic assignment of sounds to the hidden tracks T1-T3 (host, no hardware). Builds (ASan + UBSan)
# and runs, for the FM-1 and the SMK-37:
#   1. asig_test.c  directed cases: BASE (today's primitives: held keys, LATCH, ARP, song changes, SHOW, STOP, no flash
#                   write in SHOW) always; C1..C12 the contract lnp_play_place / lnp_place_of when firmware/src has it
#                   (-DQA_V20_CONTRACT=1), else "PENDIENTE CONTRATO" (not a failure).
#   2. asig_self*   the harness against asig_mock.h (a reference model of the contract on today's primitives): the
#                   correct model passes, each planted bug (ASIG_MOCK_BUG 1..3) is caught. Proves the cases can tell.
#   3. asig_fuzz.c  seeded fuzz (tests/qa/fuzz_test.c + the 2.0 actions and invariants). BASE: fuzz_test.c's actions
#                   only (the comparison line); with the contract also choose-sound-n, SELECT, LATCH, set songs, SHOW,
#                   pads (ASIG_NEW=1 forces them on today's firmware too).
# Exit 0 when nothing fails but the known findings (asig_known.txt; fuzz_test.c's FUZZ-1..4 counted apart).
#   tests/qa/v20/run_asig.sh                  full: FUZZ_SEQ seeds from FUZZ_FROM (default 40 from 1000), FUZZ_ACT 1500
#   QUICK=1 tests/qa/v20/run_asig.sh          CI (< 3 min): directed + self-test + 8 seeds x 600 per board
#   ASIG_NEW=1 ...                            the new actions on today's firmware too (exploring; not the base line)
# A failing seed: $W/asig_fuzz_fm1 SEED NACT (minimises it), then
#   FUZZ_INLINE=1 FUZZ_TRACE=1 FUZZ_KEEP=i,j,.. $W/asig_fuzz_fm1 SEED NACT (its trace)
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
D=$ROOT/tests/qa/v20
W=${QA_ASIG_DIR:-/tmp/qa-asig/run}
mkdir -p "$W"
[ -f "$ROOT/build/gen/felucca_tables.h" ] || (cd "$ROOT" && python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()") >/dev/null
INC="-I$ROOT/build/gen -I$ROOT/firmware/src -I$ROOT/firmware/hal -I$ROOT/tests -I$D"
SAN="-fsanitize=address,undefined -fno-sanitize=shift-base,signed-integer-overflow -fno-sanitize-recover=all"
KNOWN=$D/asig_known.txt
CON=""
if grep -qs "lnp_play_place" "$ROOT"/firmware/src/*.c "$ROOT"/firmware/src/*.h; then
    CON="-DQA_V20_CONTRACT=1"
    echo "contract: lnp_play_place found in firmware/src: C1..C12 and the new fuzz actions run"
else
    echo "contract: lnp_play_place not in firmware/src: C1..C12 PENDIENTE CONTRATO, the fuzz runs fuzz_test.c's actions"
fi
bad=0
export FUZZ_MIN=${FUZZ_MIN:-0}
known_ok() {  # log: every FAIL line matches a pattern of asig_known.txt (non-comment lines, grep -E)
    pats=$(grep -vE '^[[:space:]]*(#|$)' "$KNOWN" 2>/dev/null | sed 's/^[A-Z0-9-]*[[:space:]]*//')
    [ -n "$pats" ] || return 1
    grep -E "FAIL" "$1" | grep -vE "FAIL \(" | grep -vE "$(echo "$pats" | paste -sd'|' -)" | grep -q . && return 1
    return 0
}
judge() {  # name, exit code: the log $W/name.log judged
    n=$1
    if [ "$2" = 0 ]; then
        echo "ok    $n: $(tail -n 1 "$W/$n.log")"
    elif known_ok "$W/$n.log"; then
        echo "known $n: $(grep -E "FAIL|KNOWN" "$W/$n.log" | grep -vcE "FAIL \(|^      seed") known failure(s) (asig_known.txt), log $W/$n.log"
    else
        echo "FAIL  $n (log $W/$n.log):"; grep -E "FAIL|ERROR|runtime error|Assertion" "$W/$n.log" | head -n 12
        bad=1
    fi
}
crash_known() {  # binary, log, actions: a seed that crashed (sanitizer) whose report matches asig_known.txt -> KNOWN
    for sd in $(grep -oE "seed [0-9]+: FAIL CRASH" "$2" | grep -oE "[0-9]+"); do
        r=$(FUZZ_INLINE=1 "$1" "$sd" "$3" 2>&1 | grep -E "runtime error|ERROR: AddressSanitizer" | head -n 1)
        id=$(grep -vE '^[[:space:]]*(#|$)' "$KNOWN" | while read -r i p; do
                 echo "$r" | grep -qE "$p" && { echo "$i"; break; }; done)
        if [ -n "$id" ]; then
            sed -i "s/seed $sd: FAIL CRASH/seed $sd: KNOWN $id CRASH/" "$2"
            echo "      seed $sd: known $id: $r" >> "$2"
        else
            echo "      seed $sd: $r" >> "$2"
        fi
    done
}
step() {   # name, command...
    n=$1; shift
    "$@" > "$W/$n.log" 2>&1
    judge "$n" $?
}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 2)}
build() {  # out, flags... (in the background, JOBS at a time; built: wait_builds)
    o=$1; shift
    while [ "$(jobs -p | wc -l)" -ge "$JOBS" ]; do sleep 1; done
    rm -f "$W/$o"
    ( cc -O1 -g -w "$@" $INC -o "$W/$o" -lm > "$W/build_$o.log" 2>&1 || echo "build failed" >> "$W/build_$o.log" ) &
}
wait_builds() {
    wait
    for o in "$@"; do
        [ -x "$W/$o" ] || { echo "FAIL  build $o:"; tail -n 20 "$W/build_$o.log"; exit 2; }
    done
}
T=$D/asig_test.c
F=$D/asig_fuzz.c
if [ "${QUICK:-0}" = 1 ]; then
    FR=${FUZZ_FROM:-1000}; FN=${FUZZ_SEQ:-8}; FA=${FUZZ_ACT:-600}
else
    FR=${FUZZ_FROM:-1000}; FN=${FUZZ_SEQ:-40}; FA=${FUZZ_ACT:-1500}
fi
# 1. every binary, in parallel
ALL=""
for b in fm1 smk; do
    case $b in fm1) def="" ;; smk) def="-DBOARD_SMK37=1" ;; esac
    build asig_$b $SAN $def $CON "$T"
    build asig_fuzz_$b $SAN $def $CON "$F"
    ALL="$ALL asig_$b asig_fuzz_$b"
done
if [ -z "$CON" ]; then   # (the self-test against the reference model: never with the contract's firmware, it would clash)
    for bug in 0 1 2 3; do
        build asig_self$bug $SAN -DQA_V20_CONTRACT=1 -DASIG_MOCK_MODEL=1 -DASIG_MOCK_BUG=$bug "$T"
        ALL="$ALL asig_self$bug"
    done
    build asig_fuzz_self $SAN -DQA_V20_CONTRACT=1 -DASIG_MOCK_MODEL=1 "$F"
    build asig_fuzz_self3 $SAN -DQA_V20_CONTRACT=1 -DASIG_MOCK_MODEL=1 -DASIG_MOCK_BUG=3 "$F"
    ALL="$ALL asig_fuzz_self asig_fuzz_self3"
fi
wait_builds $ALL
# 2. the directed cases
for b in fm1 smk; do
    step asig_$b "$W/asig_$b"
done
# 3. the self-test
if [ -z "$CON" ]; then
    for bug in 0 1 2 3; do
        if [ $bug = 0 ]; then
            step asig_self0 "$W/asig_self0"
        else                                             # (caught: a contract case C.. fails; BASE ones do not count)
            "$W/asig_self$bug" > "$W/asig_self$bug.log" 2>&1
            c=$(grep -cE "FAIL C[0-9]" "$W/asig_self$bug.log")
            if [ "$c" -gt 0 ]; then echo "ok    asig_self$bug: planted bug caught ($c contract checks)"
            else echo "FAIL  asig_self$bug: the planted bug $bug was not caught (log $W/asig_self$bug.log)"; bad=1; fi
        fi
    done
    "$W/asig_fuzz_self3" seeds 2000 "${SELF_SEQ:-4}" 600 > "$W/asig_fuzz_self3.log" 2>&1 &
    step asig_fuzz_self "$W/asig_fuzz_self" seeds 2000 "${SELF_SEQ:-4}" 600
    wait
    if grep -q "FAIL ASIG" "$W/asig_fuzz_self3.log"; then
        echo "ok    asig_fuzz_self3: planted bug caught ($(grep -c "FAIL ASIG" "$W/asig_fuzz_self3.log") seeds)"
    else
        echo "FAIL  asig_fuzz_self3: a sound doubled on two tracks was not caught (log $W/asig_fuzz_self3.log)"; bad=1
    fi
fi
# 4. the fuzz, both boards at once
( "$W/asig_fuzz_smk" seeds "$FR" "$FN" "$FA" > "$W/asig_fuzz_smk.log" 2>&1; echo $? > "$W/asig_fuzz_smk.rc" ) &
"$W/asig_fuzz_fm1" seeds "$FR" "$FN" "$FA" > "$W/asig_fuzz_fm1.log" 2>&1; echo $? > "$W/asig_fuzz_fm1.rc"
wait
for b in fm1 smk; do
    crash_known "$W/asig_fuzz_$b" "$W/asig_fuzz_$b.log" "$FA"
    judge asig_fuzz_$b "$(cat "$W/asig_fuzz_$b.rc")"
done
for b in fm1 smk; do
    k=$(grep -cE "FUZZ-1 [1-9]|FUZZ-2 [1-9]|FUZZ-3/4 [1-9]" "$W/asig_fuzz_$b.log")
    [ "$k" -gt 0 ] && echo "      asig_fuzz_$b: $k seeds with fuzz_test.c's known findings (FUZZ-1..4)"
    k=$(grep -cE "ASIG-1 [1-9]" "$W/asig_fuzz_$b.log")
    [ "$k" -gt 0 ] && echo "      asig_fuzz_$b: $k seeds with ASIG-1 (asig_known.txt)"
    k=$(grep -oE "PLACE skipped [1-9][0-9]*" "$W/asig_fuzz_$b.log" | wc -l)
    [ "$k" -gt 0 ] && echo "      asig_fuzz_$b: choose-sound actions skipped in $k seeds (PENDIENTE CONTRATO)"
done
[ $bad = 0 ] && echo "run_asig: OK (no new failures)" || echo "run_asig: FAILED"
exit $bad
