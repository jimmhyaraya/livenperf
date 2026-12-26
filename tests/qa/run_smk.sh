#!/bin/sh
# QA SMK-37 (BOARD_SMK37=1): builds tests/qa/smk_test.c on a copy of the tree with two probes (the text drawn: gfx.c
# cv_text; the watchdog feed of the calibration's loops: editor_host.c fm1_wdt_feed), runs the cases, then the fuzz
# with ASan + UBSan. Exit 0 when every failure is in the list of known (confirmed, reported) ones below.
#   tests/qa/run_smk.sh            cases + fuzz (FUZZ_SEQ sequences, default 300, FUZZ_ACT actions each, default 1500)
#   QUICK=1 tests/qa/run_smk.sh    cases only
#   OUT=dir (or QA_SMK_DIR=dir)    the work dir: tree copy, binaries, logs (default /tmp/qa-smk)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
W=${OUT:-${QA_SMK_DIR:-/tmp/qa-smk}}
QA_SMK_DIR=$W; export QA_SMK_DIR                     # (smk_test.c: texts_raw.txt)
T=$W/tree
mkdir -p "$W"
rm -rf "$T"
mkdir -p "$T"
cp -r "$ROOT/firmware" "$T/firmware"
mkdir -p "$T/tests/qa"
cp "$ROOT"/tests/*.c "$ROOT"/tests/*.h "$T/tests/" 2>/dev/null
cp "$ROOT"/tests/qa/smk_* "$T/tests/qa/"
# the probes (instrumentation only: nothing the firmware does changes)
sed -i 's|^static void fm1_wdt_feed(void) {}|static void fm1_wdt_feed(void) { qa_wdt(); }|' "$T/tests/editor_host.c"
sed -i 's|^    s = lnp_names(s);                                  /\* (LIVEnPERF 1.1: GLO > SETUP NAMES) \*/|    s = lnp_names(s); qa_text(s);|' "$T/firmware/src/gfx.c"
grep -q 'qa_wdt()' "$T/tests/editor_host.c" || { echo "run_smk: probe fm1_wdt_feed not placed"; exit 2; }
grep -q 'qa_text(s)' "$T/firmware/src/gfx.c" || { echo "run_smk: probe cv_text not placed"; exit 2; }
INC="-I$ROOT/build/gen -I$T/firmware/src -I$T/firmware/hal -I$T/tests"
V20=0                                                  # (2.0 "sounds": 1.x's T1-T3 pad cases superseded by tests/qa/v20)
grep -qs 'lnp_play_place' "$T"/firmware/src/*.h && V20=1
DEF="-DBOARD_SMK37=1 -DLNP_VIEW=1 -DQA_SMK_V20=$V20"
cc -O1 -g -w $DEF $INC -o "$W/smk_test" "$T/tests/qa/smk_test.c" -lm || exit 2
# known failures (confirmed and reported in /tmp/qa-smk/informe.txt): ids
KNOWN=$(cat "$ROOT/tests/qa/smk_known.txt" 2>/dev/null | sed 's/#.*//' | tr -s ' \n' ' ')
"$W/smk_test" all > "$W/cases.log" 2>&1
rc=$?
[ $rc -ne 0 ] && { echo "run_smk: the cases crashed (rc $rc)"; tail -20 "$W/cases.log"; exit 1; }
LOGS="$W/cases.log"
[ -f "$W/texts_raw.txt" ] && cut -f1 "$W/texts_raw.txt" | sort -u > "$W/texts.txt"   # (every text drawn)
if [ "${QUICK:-0}" != 1 ]; then
    cc -O1 -g -w -fsanitize=address,undefined -fno-sanitize=shift-base -fsanitize-recover=undefined,address -fno-omit-frame-pointer $DEF $INC \
        -o "$W/smk_fuzz" "$T/tests/qa/smk_test.c" -lm || exit 2
    UBSAN_OPTIONS=print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 "$W/smk_fuzz" fuzz "${FUZZ_SEQ:-300}" "${FUZZ_ACT:-1500}" > "$W/fuzz.log" 2>&1
    rc=$?
    [ $rc -ne 0 ] && { echo "run_smk: the fuzz crashed / sanitizer (rc $rc)"; grep -m5 -E "runtime error|ERROR" "$W/fuzz.log"; exit 1; }
    # UBSan / ASan (recovered): each report's own site once (not the frames of its stack), as SMK-UB-<file>:<line>.
    # UBSan: the "file.c:L:C: runtime error" line; ASan: the first frame of the report in a .c/.h (the interceptors,
    # libsanitizer's .cpp, are skipped), the rest of that report's stack is not taken
    { grep -o "[a-z_0-9]*\.[ch]:[0-9]*:[0-9]*: runtime error" "$W/fuzz.log";
      awk '/ERROR: AddressSanitizer/ { want = 1; next }
           want && /^ *#[0-9]+ / && match($0, /in [A-Za-z_0-9]+ [^ ]*\.[ch]:[0-9]+/) {
               t = substr($0, RSTART, RLENGTH); sub(/.*\//, "", t); sub(/^in [A-Za-z_0-9]+ /, "", t); print t; want = 0 }
           want && /^ *$/ { want = 0 }' "$W/fuzz.log" | head -50; } |
        sort -u | while read -r l; do
        echo "FAIL SMK-UB-$(echo "$l" | cut -d: -f1,2 | tr ':. a-z' '___A-Z') $l"; done > "$W/ub.log"
    LOGS="$LOGS $W/fuzz.log $W/ub.log"
fi
bad=0
for id in $(cat $LOGS | sed -n 's/^FAIL \([A-Z0-9_-]*\).*/\1/p' | sort -u); do
    case " $KNOWN " in
        *" $id "*) echo "run_smk: known $id ($(cat $LOGS | grep -c "^FAIL $id "))";;
        *) echo "run_smk: NEW failure $id"; grep -m3 "^FAIL $id " $LOGS; bad=1;;
    esac
done
grep -h SUMMARY $LOGS
[ $bad = 0 ] && echo "run_smk: ok (only known failures)"
exit $bad
