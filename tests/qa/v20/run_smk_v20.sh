#!/bin/sh
# QA SMK-37, LIVEnPERF 2.0 "la pantalla principal muestra sonidos" (tests/qa/v20/smk_v20_test.c; README-smk.txt).
# As tests/qa/run_smk.sh: a copy of the tree in $QA_SMK20_DIR (default /tmp/qa-smk20) with the two probes (gfx.c cv_text,
# editor_host.c fm1_wdt_feed), -DBOARD_SMK37=1 -DLNP_VIEW=1. Core's contract (lnp_play_place AND lnp_place_of in
# firmware/src) found: -DQA_V20_CONTRACT=1 and the cases SN ST SL LA FD-2 run; else they print "PENDIENTE CONTRATO".
# Exit 0 when every failure is in smk_v20_known.txt; a known one that no longer fails is said (take it out: it is
# then required).
#   tests/qa/v20/run_smk_v20.sh                  every screen of every track, K5-K8 turned on each page (~1-2 min)
#   QUICK=1 tests/qa/v20/run_smk_v20.sh          a synth track and the drums, no K5-K8 turns (< 1 min)
#   QA_V20_DEFS="-DQA_V20_CHOSEN()=..."          the contract's names if Core's differ (see the cases' head)
#   QA_V20_FAKE_CONTRACT=1 ...                   the detector's own check: a stand-in contract put in the COPY
#                                                (smk_v20_fake_contract.h, never in firmware/src); the contract's
#                                                cases build and run; informative, its exit is not CI's
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
W=${QA_SMK20_DIR:-/tmp/qa-smk20}
T=$W/tree
mkdir -p "$W"
rm -rf "$T"
mkdir -p "$T/tests/qa/v20"
cp -r "$ROOT/firmware" "$T/firmware"
cp "$ROOT"/tests/*.c "$ROOT"/tests/*.h "$T/tests/" 2>/dev/null
cp "$ROOT"/tests/qa/smk_* "$T/tests/qa/"
cp "$ROOT"/tests/qa/v20/smk_v20_* "$T/tests/qa/v20/"
[ -f "$ROOT/build/gen/felucca_font.h" ] ||
    (cd "$ROOT" && python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()" > /dev/null) || exit 2
# the probes (instrumentation only: nothing the firmware does changes)
sed -i 's|^static void fm1_wdt_feed(void) {}|static void fm1_wdt_feed(void) { qa_wdt(); }|' "$T/tests/editor_host.c"
sed -i 's|^    s = lnp_names(s);                                  /\* (LIVEnPERF 1.1: GLO > SETUP NAMES) \*/|    s = lnp_names(s); qa_text(s);|' "$T/firmware/src/gfx.c"
grep -q 'qa_wdt()' "$T/tests/editor_host.c" || { echo "run_smk_v20: probe fm1_wdt_feed not placed"; exit 2; }
grep -q 'qa_text(s)' "$T/firmware/src/gfx.c" || { echo "run_smk_v20: probe cv_text not placed"; exit 2; }
# the SMK harness reused as it is, its main renamed in the copy (smk_v20_test.c has its own)
sed -i 's|^int main(int argc, char \*\*argv)$|int qa_smk_main(int argc, char **argv)|' "$T/tests/qa/smk_test.c"
grep -q '^int qa_smk_main' "$T/tests/qa/smk_test.c" || { echo "run_smk_v20: smk_test.c's main not renamed"; exit 2; }
if [ "${QA_V20_FAKE_CONTRACT:-0}" = 1 ]; then
    cat "$ROOT/tests/qa/v20/smk_v20_fake_contract.h" >> "$T/firmware/src/lnp_pads.c"
    echo "run_smk_v20: FAKE CONTRACT in the copy ($T/firmware/src/lnp_pads.c): informative run, not CI"
fi
# the contract detector: Core's names in the firmware's sources (the copy: the fake one too)
CONTRACT=0
if grep -qs 'lnp_play_place' "$T"/firmware/src/*.c "$T"/firmware/src/*.h &&
   grep -qs 'lnp_place_of' "$T"/firmware/src/*.c "$T"/firmware/src/*.h; then
    CONTRACT=1
fi
echo "run_smk_v20: contract (lnp_play_place + lnp_place_of): $([ $CONTRACT = 1 ] && echo FOUND || echo not yet)"
INC="-I$ROOT/build/gen -I$T/firmware/src -I$T/firmware/hal -I$T/tests"
DEF="-DBOARD_SMK37=1 -DLNP_VIEW=1 -DQA_V20_CONTRACT=$CONTRACT ${QA_V20_DEFS:-}"
if ! cc -O1 -g -w $DEF $INC -o "$W/smk_v20_test" "$T/tests/qa/v20/smk_v20_test.c" -lm 2> "$W/build.log"; then
    head -30 "$W/build.log"
    [ $CONTRACT = 1 ] && echo "run_smk_v20: the contract was found but the cases don't build against it: its names" \
        "differ from the expected ones (QA_V20_PLACE_SLOT / QA_V20_PLAY_PLACE / QA_V20_CHOSEN, smk_v20_test_cases.h)"
    exit 2
fi
KNOWN=$(grep -v '^T123|' "$ROOT/tests/qa/v20/smk_v20_known.txt" 2>/dev/null | sed 's/#.*//' | tr -s ' \n' ' ')
MODE=all
[ "${QUICK:-0}" = 1 ] && MODE=quick
QA_SMK20_DIR="$W" "$W/smk_v20_test" $MODE > "$W/cases.log" 2>&1
rc=$?
[ $rc -ne 0 ] && { echo "run_smk_v20: the cases crashed (rc $rc)"; tail -20 "$W/cases.log"; exit 1; }
grep '^PENDIENTE CONTRATO' "$W/cases.log"
bad=0
IDS=$(sed -n 's/^FAIL \([A-Z0-9_-]*\).*/\1/p' "$W/cases.log" | sort -u)
for id in $IDS; do
    case " $KNOWN " in
        *" $id "*) echo "run_smk_v20: known $id ($(grep -c "^FAIL $id " "$W/cases.log"))";;
        *) echo "run_smk_v20: NEW failure $id"; grep -m3 "^FAIL $id " "$W/cases.log"; bad=1;;
    esac
done
[ "${QUICK:-0}" = 1 ] || for id in $KNOWN; do                # (fixed: now required; the full run only)
    case " $(echo $IDS) " in *" $id "*) ;; *) echo "run_smk_v20: known $id no longer fails: take it out of smk_v20_known.txt";; esac
done
# each text naming T1-T3, by itself: one not in the list (a "T123|<ID>|<text>" line) is new even when its ID is known
KT=$(grep '^T123|' "$ROOT/tests/qa/v20/smk_v20_known.txt" 2>/dev/null | cut -d'|' -f2,3 | sort -u)
[ -f "$W/t123.txt" ] && awk -F'\t' '{print $1 "|" $4}' "$W/t123.txt" | sort -u > "$W/t123_ids.txt"
echo "$KT" > "$W/t123_known.txt"
comm -23 "$W/t123_ids.txt" "$W/t123_known.txt" | while IFS= read -r l; do [ -n "$l" ] && echo "run_smk_v20: NEW T1-T3 text $l"; done > "$W/t123_new.txt"
[ "${QUICK:-0}" = 1 ] || comm -13 "$W/t123_ids.txt" "$W/t123_known.txt" | while IFS= read -r l; do [ -n "$l" ] && echo "run_smk_v20: known T1-T3 text gone: $l (take it out)"; done
[ -s "$W/t123_new.txt" ] && { cat "$W/t123_new.txt"; bad=1; }
n=$(grep -c '^T123 ' "$W/cases.log")
echo "run_smk_v20: $n texts naming T1-T3 ($W/t123.txt, the log $W/cases.log)"
grep -h SUMMARY "$W/cases.log"
[ "${QA_V20_FAKE_CONTRACT:-0}" = 1 ] && { echo "run_smk_v20: FAKE CONTRACT run (informative): exit $bad not meaningful"; }
[ $bad = 0 ] && echo "run_smk_v20: ok (only known failures)"
exit $bad
