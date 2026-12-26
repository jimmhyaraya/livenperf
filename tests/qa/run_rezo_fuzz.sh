#!/bin/sh
# QA REZO + fuzz (host, no hardware). Builds and runs:
#   1. tests/qa/rezo_test.c: the REZO engine (LNP_CUERPO=1) on FM-1 and SMK-37, under ASan + UBSan (QUICK), the
#      build with LNP_CUERPO=0 (no REZO anywhere) and a flash image with REZO sounds booted on that build.
#   2. tests/qa/fuzz_test.c: random sequences with fixed seeds (buttons, knobs, keys, PLAY/REC, songs, MIDI, the
#      editor's SysEx valid and not), ASan + UBSan, FM-1 and SMK-37 (and FM-1 with REZO).
# Exit 0 when nothing fails but the known (confirmed, reported in /tmp/qa-rezo/informe.txt) findings: the REZO ones
# are KNOWN in rezo_test.c, the fuzz ones (FUZZ-1..4) are counted apart by fuzz_test.c, not as failures.
#   tests/qa/run_rezo_fuzz.sh                 all (fuzz: FUZZ_SEQ seeds from FUZZ_FROM, default 40 from 1000, FUZZ_ACT 1500)
#   QUICK=1 tests/qa/run_rezo_fuzz.sh         the REZO tests only
#   OUT=dir (or QA_REZO_DIR=dir)              the work dir: binaries, logs, rezo.img (default /tmp/qa-rezo/run)
# A failing seed:  $W/fuzz_fm1 SEED NACT  (minimises it: the shortest sequence of actions that fails the same way),
#   then FUZZ_INLINE=1 FUZZ_TRACE=1 FUZZ_KEEP=i,j,.. $W/fuzz_fm1 SEED NACT  (its trace)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
W=${OUT:-${QA_REZO_DIR:-/tmp/qa-rezo/run}}
mkdir -p "$W"
INC="-I$ROOT/build/gen -I$ROOT/firmware/src -I$ROOT/firmware/hal -I$ROOT/tests"
SAN="-fsanitize=address,undefined -fno-sanitize=shift-base,signed-integer-overflow -fno-sanitize-recover=all"
R=$ROOT/tests/qa/rezo_test.c
F=$ROOT/tests/qa/fuzz_test.c
bad=0
step() {   # name, command...
    n=$1; shift
    if "$@" > "$W/$n.log" 2>&1; then
        echo "ok    $n: $(tail -n 1 "$W/$n.log")"
    else
        echo "FAIL  $n (log $W/$n.log):"; grep -E "FAIL|ERROR|runtime error|Assertion" "$W/$n.log" | head -n 8
        bad=1
    fi
}
build() {  # out, flags...
    o=$1; shift
    cc -O1 -g -w "$@" $INC -o "$W/$o" -lm || { echo "FAIL  build $o"; exit 2; }
}
build rezo_fm1 "$R"
build rezo_smk -DBOARD_SMK37=1 "$R"
build rezo_off -DLNP_CUERPO=0 "$R"
build rezo_san $SAN "$R"
step rezo_fm1 "$W/rezo_fm1"
step rezo_smk "$W/rezo_smk"
step rezo_off "$W/rezo_off"
step rezo_san env QUICK=1 "$W/rezo_san" 1234
rm -f "$W/rezo.img"
step rezo_img_make "$W/rezo_fm1" img "$W/rezo.img"
step rezo_img_off "$W/rezo_off" img "$W/rezo.img"
if [ "${QUICK:-0}" != 1 ]; then
    build fuzz_fm1 $SAN "$F"
    build fuzz_smk $SAN -DBOARD_SMK37=1 "$F"
    build fuzz_rezo $SAN -DLNP_CUERPO=1 "$F"
    FR=${FUZZ_FROM:-1000}; FN=${FUZZ_SEQ:-40}; FA=${FUZZ_ACT:-1500}
    export FUZZ_MIN=0
    step fuzz_fm1 "$W/fuzz_fm1" seeds "$FR" "$FN" "$FA"
    step fuzz_smk "$W/fuzz_smk" seeds "$FR" "$FN" "$FA"
    step fuzz_rezo "$W/fuzz_rezo" seeds "$FR" "$(( (FN + 3) / 4 ))" "$FA"
    for b in fm1 smk rezo; do
        k=$(grep -cE "FUZZ-1 [1-9]|FUZZ-2 [1-9]|FUZZ-3/4 [1-9]" "$W/fuzz_$b.log")
        [ "$k" -gt 0 ] && echo "      fuzz_$b: $k seeds with known findings (FUZZ-1..4)"
    done
fi
[ $bad = 0 ] && echo "run_rezo_fuzz: OK (no new failures)" || echo "run_rezo_fuzz: FAILED"
exit $bad
