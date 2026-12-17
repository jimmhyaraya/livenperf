#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA 2.0 DATOS: cada canción con su batería, lo que la canción guarda de sus 16 lugares, respaldo FM-1 <-> SMK,
# 1.4.x <-> 2.0 y (cuando exista) el contrato del formato v5. Ver README-datos.txt.
#   tests/qa/v20/run_datos.sh            todo (ASan + UBSan)
#   QUICK=1 tests/qa/v20/run_datos.sh    rápido (< 2 min): sin sanitizers, menos cortes de energía v5
#   NO144=1 ...                          sin la base 1.4.4 (git archive v1.4.4)
#   FORCE_V5_DRYRUN=1 ...                autocontrol de la parte 2 sobre v4 (debe fallar con V5_DRUM_OUT)
# Sale 0 si toda FALLA está en datos_known.txt. Nada se escribe en hardware: la flash es un arreglo en RAM.
set -u
cd "$(dirname "$0")/../../.." || exit 2
ROOT=$(pwd)
OUT=${OUT:-/tmp/qa-datos}
QUICK=${QUICK:-0}
CC=${CC:-gcc}
KNOWN=tests/qa/v20/datos_known.txt
SRC=tests/qa/v20/datos_test.c
mkdir -p "$OUT/run" "$OUT/o144"
LOG="$OUT/datos.log"
: > "$LOG"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}
if [ "$QUICK" != 0 ]; then
    FL="-O1 -g"
else
    FL="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all"
fi
INC="-w -Ibuild/gen -Ifirmware/src -Ifirmware/hal"
[ -f build/gen/felucca_samples.h ] || python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()" >/dev/null 2>&1
fail=0
log() { echo "$*"; echo "$*" >> "$LOG"; }
run() {   # run NAME CMD...: its output into the log, a crash or a sanitizer report is a failure
    n=$1; shift
    "$@" > "$OUT/run/$n.out" 2>&1
    rc=$?
    cat "$OUT/run/$n.out" >> "$LOG"
    if grep -q "AddressSanitizer\|runtime error\|^datos: " "$OUT/run/$n.out" || [ $rc -gt 1 ]; then
        log "FALLA X_CRASH $n (rc $rc): ver $OUT/run/$n.out"
        grep "AddressSanitizer\|runtime error\|^datos: " "$OUT/run/$n.out" | head -5
        fail=1
    fi
    grep "^datos_test " "$OUT/run/$n.out" | sed "s/^/  [$n] /"
}
same() {  # same WHAT A B: two fingerprints equal
    if cmp -s "$2" "$3"; then
        log "OK $1"
    else
        log "FALLA $1: $2 != $3"
        diff "$2" "$3" | head -8 | tee -a "$LOG"
        fail=1
    fi
}

# ---- V5: the firmware's song format
V5=0
if grep -Eq 'LNP_SONG_V5|define[[:space:]]+LNP_VER[[:space:]]+5u?\b|LNP_VER5\b' firmware/src/*.c firmware/src/*.h; then
    V5=1
fi
DRY=""
if [ "${FORCE_V5_DRYRUN:-0}" = 1 ]; then   # (the harness's own check of part 2 on a v4 firmware: it must fail there)
    V5=1; DRY="-DQA_V5_DRYRUN=1"
fi

# ---- build: this tree (2.0), FM-1 and SMK
for b in fm1 smk; do
    def=""; [ $b = smk ] && def="-DBOARD_SMK37=1"
    v5d=""; [ $V5 = 1 ] && v5d="-DQA_V20_CONTRACT_V5=1 $DRY"
    # shellcheck disable=SC2086
    $CC $FL $INC $def $v5d -o "$OUT/datos_$b" $SRC -lm || { log "FALLA X_BUILD $b"; fail=1; }
done
if [ $V5 = 0 ]; then      # (the v5 part kept compiling, not run: PENDIENTE CONTRATO)
    # shellcheck disable=SC2086
    $CC -O0 $INC -fsyntax-only -DQA_V20_CONTRACT_V5=1 -DQA_V5_DRYRUN=1 $SRC || { log "FALLA X_BUILD v5 (dry)"; fail=1; }
fi
[ -x "$OUT/datos_fm1" ] && [ -x "$OUT/datos_smk" ] || { log "run_datos: no compila"; exit 1; }

# ---- part 1: today (v4) on each board, then power-on, backups across
log "== parte 1: batería por canción, mezcla de lugares (formato de hoy)"
for b in fm1 smk; do
    run today_$b "$OUT/datos_$b" today "$OUT"
done
if true; then
    same "FP_FM1_EQ_SMK (la misma canción hecha en FM-1 y SMK)" "$OUT/fm1.fp" "$OUT/smk.fp"
    for b in fm1 smk; do
        run boot_$b "$OUT/datos_$b" boot "$OUT/$b.img" "$OUT/boot_$b.fp" "$OUT/boot_$b.nfp"
        same "REBOOT_$b (guardar, apagar, encender)" "$OUT/$b.fp" "$OUT/boot_$b.fp"
        for d in fm1 smk; do
            run take_$b-$d "$OUT/datos_$d" take "$OUT/$b.bk" "$OUT/take_$b-$d.fp" "$OUT/take_$b-$d.nfp"
            same "BACKUP_$b->$d (respaldo del editor, export / import)" "$OUT/$b.fp" "$OUT/take_$b-$d.fp"
        done
    done
fi

# ---- 1.4.x (v1.4.4, the format v4): its own build of this same test (FM-1; the SMK has no 1.4.4 host build)
H144=""
if [ "${NO144:-0}" = 0 ] && git rev-parse -q --verify v1.4.4 >/dev/null 2>&1; then
    T=$OUT/v144
    if [ ! -x "$OUT/datos_144_fm1" ] || [ "$(cat "$OUT/v144.src" 2>/dev/null)" != "$(git hash-object $SRC)" ]; then
        rm -rf "$T" && mkdir -p "$T/tests/qa/v20"
        git archive v1.4.4 firmware tests tools assets | tar -x -C "$T"
        cp $SRC "$T/tests/qa/v20/"
        (cd "$T" && python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()" >/dev/null 2>&1 &&
            # shellcheck disable=SC2086
            $CC -O1 -g $INC -o "$OUT/datos_144_fm1" tests/qa/v20/datos_test.c -lm) && git hash-object $SRC > "$OUT/v144.src"
    fi
    [ -x "$OUT/datos_144_fm1" ] && H144="$OUT/datos_144_fm1"
fi
if [ -n "$H144" ]; then
    log "== 1.4.4 <-> 2.0"
    run today_144 "$H144" today "$OUT/o144"
    if [ $V5 = 0 ]; then
        same "V144_SAME_AS_20 (1.4.4 hace la misma canción)" "$OUT/fm1.fp" "$OUT/o144/fm1.fp"
        for d in fm1 smk; do
            run up_bk_$d "$OUT/datos_$d" take "$OUT/o144/fm1.bk" "$OUT/up_bk_$d.fp" "$OUT/up_bk_$d.nfp"
            same "BACKUP_144->20_$d (respaldo 1.4.x leído en 2.0)" "$OUT/o144/fm1.fp" "$OUT/up_bk_$d.fp"
        done
        run up_img "$OUT/datos_fm1" boot "$OUT/o144/fm1.img" "$OUT/up_img.fp" "$OUT/up_img.nfp"
        same "UPDATE_144->20 (la flash de 1.4.4, encendida con 2.0)" "$OUT/o144/fm1.fp" "$OUT/up_img.fp"
        run down_bk "$H144" take "$OUT/fm1.bk" "$OUT/down_bk.fp" "$OUT/down_bk.nfp"
        same "BACKUP_20->144 (respaldo 2.0 leído en 1.4.4)" "$OUT/fm1.fp" "$OUT/down_bk.fp"
    fi
else
    log "INFO sin base 1.4.4 (NO144=1, sin la etiqueta v1.4.4 o no compila): 1.4.x <-> 2.0 no medido"
fi

# ---- part 2: the v5 contract
log "== parte 2: contrato v5"
if [ $V5 = 1 ]; then
    if [ -z "$H144" ]; then
        log "FALLA V5_NO_V4_IMAGE: sin la base 1.4.4 no hay flash ni respaldo v4 de partida"
        fail=1
    else
        sed 's/ place [0-9]*//' "$OUT/o144/fm1.nfp" > "$OUT/v4.nfp.cmp"
        # (the flash conversion: the FM-1 only, the 1.4.4 flash image is the FM-1's; the SMK: through the backup)
        QUICK=$QUICK run v5_fm1 "$OUT/datos_fm1" v5 "$OUT/o144/fm1.img" "$OUT/v5_fm1.nfp"
        sed 's/ place [0-9]*//' "$OUT/v5_fm1.nfp" > "$OUT/v5_fm1.nfp.cmp"
        same "V5_NOTHING_LOST_fm1 (v4 -> v5 en el arranque: lista y batería)" "$OUT/v4.nfp.cmp" "$OUT/v5_fm1.nfp.cmp"
        for b in fm1 smk; do
            run v5_take_$b "$OUT/datos_$b" retake "$OUT/o144/fm1.bk" "$OUT/v5_$b.bk" "$OUT/v5_take_$b.fp" "$OUT/v5_take_$b.nfp"
            sed 's/ place [0-9]*//' "$OUT/v5_take_$b.nfp" > "$OUT/v5_take_$b.nfp.cmp"
            same "V5_BACKUP_144->20_$b (respaldo 1.4.x importado en 2.0)" "$OUT/v4.nfp.cmp" "$OUT/v5_take_$b.nfp.cmp"
            run v5_down_$b "$H144" take "$OUT/v5_$b.bk" "$OUT/v5_down_$b.fp" "$OUT/v5_down_$b.nfp"
            sed 's/ pat=[0-9]*//; s/ place [0-9]*//' "$OUT/v5_down_$b.nfp" > "$OUT/v5_down_$b.cmp"
            sed 's/ pat=[0-9]*//; s/ place [0-9]*//' "$OUT/o144/fm1.nfp" > "$OUT/v4.nopat.cmp"
            same "V5_BACKUP_20->144_$b (respaldo 2.0 en 1.4.4: solo el enlace de patrón se pierde)" "$OUT/v4.nopat.cmp" "$OUT/v5_down_$b.cmp"
        done
    fi
else
    for c in V5_CONV_IDEMPOTENT V5_DRUM_OUT_NO_HOLES V5_NOTHING_LOST V5_POWER_CUT V5_BACKUP_144_TO_20 V5_BACKUP_20_TO_144 V5_EXTRAS_USER_PATTERN; do
        log "PENDIENTE CONTRATO $c: firmware/src sin formato v5 (LNP_SONG_V5 / LNP_VER 5)"
    done
fi

# ---- the capacity table
log "== capacidad"
"$OUT/datos_fm1" cap | grep "INFO CAP" | tee -a "$LOG"

# ---- verdict: every FALLA id known?
new=0
ids=$(grep -h "^FALLA " "$LOG" | awk '{print $2}' | sed 's/:$//' | sort -u)
for id in $ids; do
    if grep -q "^$id\b" "$KNOWN"; then
        log "CONOCIDA $id ($(grep -h "^FALLA $id " "$LOG" | wc -l) veces)"
    else
        log "NUEVA $id"
        grep -h "^FALLA $id" "$LOG" | head -3
        new=1
    fi
done
[ $new = 1 ] && fail=1
if [ $fail = 0 ]; then
    log "run_datos: OK (solo fallas conocidas; registro en $LOG)"
else
    log "run_datos: HAY FALLAS NUEVAS (registro en $LOG)"
fi
exit $fail
