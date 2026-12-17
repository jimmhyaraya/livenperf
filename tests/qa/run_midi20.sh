#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA MIDI 2.0: tests/qa/midi20_test.c para FM-1 y SMK-37 con ASan + UBSan: las pruebas dirigidas (A..L) y el fuzz.
# Imprime OK / HALLAZGO / INFO por caso. Sale 1 si el fuzz encuentra algo o si algo no compila; los HALLAZGO de las
# dirigidas son los ya informados (qa/midi-2.0/informe-midi-2.0-es.txt) y no cambian la salida.
#   SEEDS=8 STEPS=3000 BOARDS="fm1 smk" tests/qa/run_midi20.sh
set -u
cd "$(dirname "$0")/../.." || exit 2
OUT=${OUT:-/tmp/qa-midi20}
SEEDS=${SEEDS:-8}
STEPS=${STEPS:-3000}
BOARDS=${BOARDS:-"fm1 smk"}
CC=${CC:-gcc}
mkdir -p "$OUT"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all"
fail=0
for b in $BOARDS; do
    case $b in smk) def="-DBOARD_SMK37=1" ;; *) def="" ;; esac
    # shellcheck disable=SC2086
    $CC $SAN -w $def -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/midi20_$b" tests/qa/midi20_test.c -lm || { echo "FALLA: no compila ($b)"; fail=1; continue; }
    "$OUT/midi20_$b" > "$OUT/dirigidas_$b.out" 2>&1 || fail=1
    tail -n 1 "$OUT/dirigidas_$b.out"
    "$OUT/midi20_$b" fuzz 0 "$SEEDS" "$STEPS" > "$OUT/fuzz_$b.out" 2>&1 || fail=1
    if grep -q "^HALLAZGO \|runtime error\|AddressSanitizer" "$OUT/fuzz_$b.out"; then
        echo "FALLA: fuzz ($b), ver $OUT/fuzz_$b.out"; fail=1
    else
        echo "fuzz $b: $SEEDS semillas x $STEPS mensajes, ensayo y SHOW: limpio"
    fi
done
exit $fail
