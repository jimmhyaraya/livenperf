#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA TOCAR EN VIVO (STAGE en REH y SHOW): compila tests/qa/show_test.c para FM-1 y SMK-37 con ASan + UBSan y corre
# los escenarios dirigidos, la matriz control x estado y el fuzz (SHOW y REH).
# Sale 0 si no hay ninguna violacion fuera de la lista KNOWN[] de show_test.c (las ya reportadas).
#   SEEDS=200 STEPS=3000 tests/qa/run_show.sh     fuzz completo (por defecto 20 semillas x 3000 acciones)
#   BOARDS="fm1" tests/qa/run_show.sh             solo una placa
#   MATRIX=0 tests/qa/run_show.sh                 sin la matriz (rapido)
#   OUT=dir tests/qa/run_show.sh                  binarios e informes en dir (por defecto: informes en /tmp/qa-show,
#                                                 binarios en /tmp/qa-show/bin); QA_SHOW_DIR=dir solo los informes
# Usa como mucho 1 proceso pesado a la vez (las celdas de la matriz se hacen en fork, en serie).
set -u
cd "$(dirname "$0")/../.." || exit 2
QA_SHOW_DIR=${QA_SHOW_DIR:-${OUT:-/tmp/qa-show}}
export QA_SHOW_DIR                                     # (show_test.c: fuzz_ids_*.txt, matrix.tsv)
D=$QA_SHOW_DIR
OUT=${OUT:-$D/bin}
SEEDS=${SEEDS:-20}
STEPS=${STEPS:-3000}
BOARDS=${BOARDS:-"fm1 smk"}
MATRIX=${MATRIX:-1}
CC=${CC:-gcc}
mkdir -p "$OUT" "$D"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all"
fail=0
for b in $BOARDS; do
    case $b in
        smk) def="-DBOARD_SMK37=1" ;;
        *) def="" ;;
    esac
    bin="$OUT/show_test_$b"
    echo "== $b: compilando"
    # shellcheck disable=SC2086
    if ! $CC $SAN -w $def -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$bin" tests/qa/show_test.c -lm; then
        echo "FALLA: no compila ($b)"
        fail=1
        continue
    fi
    echo "== $b: dirigidos"
    "$bin" directed > "$D/directed_$b.out" 2>&1
    rc=$?
    if [ $rc -ne 0 ] || grep -q "NUEVA\|X_CRASH\|ERROR: AddressSanitizer\|runtime error" "$D/directed_$b.out"; then
        echo "FALLA: dirigidos ($b), ver $D/directed_$b.out"
        grep "NUEVA\|X_CRASH\|AddressSanitizer\|runtime error" "$D/directed_$b.out" | head -20
        fail=1
    fi
    if [ "$MATRIX" != 0 ]; then
    echo "== $b: matriz"
    "$bin" matrix 0 5 "$D/matrix_$b.tsv" > "$D/matrix_$b.out" 2>&1 || {
        echo "FALLA: matriz ($b), ver $D/matrix_$b.out"
        grep "NUEVA\|X_CRASH" "$D/matrix_$b.out" | head -20
        fail=1
    }
    tail -n 1 "$D/matrix_$b.out"
    fi
    for m in show reh; do
        echo "== $b: fuzz $m, $SEEDS semillas x $STEPS acciones"
        "$bin" fuzz $m 0 "$SEEDS" "$STEPS" > "$D/fuzz_${b}_$m.out" 2>&1 || {
            echo "FALLA: fuzz $m ($b), ver $D/fuzz_${b}_$m.out"
            grep "NUEVA\|X_CRASH\|replay" "$D/fuzz_${b}_$m.out" | head -20
            fail=1
        }
        tail -n 1 "$D/fuzz_${b}_$m.out"
    done
done
if [ $fail -eq 0 ]; then
    echo "run_show: OK (solo violaciones conocidas; informe en /tmp/qa-show/informe.txt)"
else
    echo "run_show: HAY VIOLACIONES NUEVAS"
fi
exit $fail
