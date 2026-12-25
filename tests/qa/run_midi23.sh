#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA MIDI 2.3: tests/qa/midi23_test.c (includes tests/qa/midi20_test.c) for FM-1 and SMK-37 with ASan + UBSan.
# Prints OK / HALLAZGO / INFO per check and a RESUMEN line per board. Also runs the 2.0 set (all20) unless V20=0.
#   tests/qa/run_midi23.sh            (from the repo root, after the build/gen headers exist: tools/build.py generate)
#   OUT=/tmp/qa-midi23 BOARDS="fm1 smk" V20=1 tests/qa/run_midi23.sh
set -u
cd "$(dirname "$0")/../.." || exit 2
OUT=${OUT:-/tmp/qa-midi23}
BOARDS=${BOARDS:-"fm1 smk"}
V20=${V20:-1}
CC=${CC:-gcc}
mkdir -p "$OUT"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all"
fail=0
sed -e 's/^int main(int argc, char \*\*argv)$/int qa_midi20_main(int argc, char **argv)/' \
    -e "s|^#include \"../editor_host.c\"|#include \"$(pwd)/tests/editor_host.c\"|" tests/qa/midi20_test.c > "$OUT/midi20_lib.c"
grep -q '^int qa_midi20_main' "$OUT/midi20_lib.c" || { echo "FALLA: midi20_test.c sin main"; exit 2; }
for b in $BOARDS; do
    case $b in smk) def="-DBOARD_SMK37=1" ;; *) def="" ;; esac
    # shellcheck disable=SC2086
    $CC $SAN -w $def -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests/qa -I"$OUT" -o "$OUT/midi23_$b" tests/qa/midi23_test.c -lm || { echo "FALLA: no compila ($b)"; fail=1; continue; }
    "$OUT/midi23_$b" v23 > "$OUT/v23_$b.out" 2>&1 || { echo "FALLA: termino con error ($b), ver $OUT/v23_$b.out"; fail=1; }
    grep -q "runtime error\|AddressSanitizer" "$OUT/v23_$b.out" && { echo "FALLA: sanitizer ($b)"; fail=1; }
    tail -n 1 "$OUT/v23_$b.out"
    grep "^HALLAZGO" "$OUT/v23_$b.out"
    if [ "$V20" = 1 ]; then
        "$OUT/midi23_$b" all20 > "$OUT/v20_$b.out" 2>&1 || fail=1
        tail -n 1 "$OUT/v20_$b.out"   # (2.0's: 14 known design findings, qa/midi-2.0/retest-b59bbde-es.txt)
    fi
done
exit $fail
