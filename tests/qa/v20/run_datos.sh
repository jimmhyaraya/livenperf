#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA 2.0 DATOS: each song's drums, what a song keeps of its 16 places, the song record v5 of the 2.0 contract
# (contrato-2.0-sonidos.txt v2, 6 and 6b), backups FM-1 <-> SMK and 1.4.4 <-> 2.0. See README-datos.txt.
#   tests/qa/v20/run_datos.sh            everything (ASan + UBSan)
#   QUICK=1 tests/qa/v20/run_datos.sh    no sanitizers
#   NO144=1 ...                          without the 1.4.4 base (git archive v1.4.4): the v4 part not measured
# Exits 0 if every FALLA is in datos_known.txt. Nothing is written to hardware: the flash is an array in RAM.
set -u
cd "$(dirname "$0")/../../.." || exit 2
ROOT=$(pwd)
OUT=${OUT:-/tmp/qa-datos}
QUICK=${QUICK:-0}
CC=${CC:-gcc}
KNOWN=tests/qa/v20/datos_known.txt
SRC=tests/qa/v20/datos_test.c
rm -rf "$OUT/run" "$OUT/o20" "$OUT/o144" "$OUT/v4"
mkdir -p "$OUT/run" "$OUT/o20" "$OUT/o144" "$OUT/v4"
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
    if [ -f "$2" ] && [ -f "$3" ] && cmp -s "$2" "$3"; then
        log "OK $1"
    else
        log "FALLA $1: $2 != $3"
        diff "$2" "$3" 2>&1 | head -8 | tee -a "$LOG"
        fail=1
    fi
}
noplace() { sed 's/ place [0-9]*//' "$1" > "$2"; }
nosongs() {   # nosongs IN OUT N...: the .nfp without the blocks of songs N... (and without song 21's drums: SIN
              # BATERIA's v4 drums are the song played before it, 1.4.x's DR_HISTORY: they depend on the order)
    f=$1; o=$2; shift 2
    awk -v drop=" $* " '/^song /{skip = index(drop, " " $2 " ") > 0; s21 = $2 == 21} !skip && !(s21 && /^ drums:/)' "$f" |
        sed 's/ place [0-9]*//' > "$o"
}

# ---- the contract on this tree: format v5 (LNP_VER5 in lnp_song.c)
if ! grep -q 'define[[:space:]]*LNP_VER5[[:space:]]*5u' firmware/src/lnp_song.c; then
    log "PENDIENTE CONTRATO: firmware/src sin LNP_VER5 (formato v5): este script mide la rama 2.0 (claude/v20-sounds)"
    exit 1
fi

# ---- build: this tree (2.0), FM-1 and SMK
for b in fm1 smk; do
    def=""; [ $b = smk ] && def="-DBOARD_SMK37=1"
    # shellcheck disable=SC2086
    $CC $FL $INC $def -o "$OUT/datos_$b" $SRC -lm || { log "FALLA X_BUILD $b"; fail=1; }
done
[ -x "$OUT/datos_fm1" ] && [ -x "$OUT/datos_smk" ] || { log "run_datos: no compila"; exit 1; }

# ---- 1.4.4 (format v4): its own build of this same test (FM-1; the SMK has no 1.4.4 host build)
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

# ---- part 1: each song's drums, the 16 places (2.0: v5 songs), power-on, backups FM-1 <-> SMK
log "== parte 1: batería por canción y 16 lugares (2.0, canciones v5)"
for b in fm1 smk; do
    run today_$b "$OUT/datos_$b" today "$OUT/o20"
done
same "FP_FM1_EQ_SMK (la misma canción hecha en FM-1 y SMK)" "$OUT/o20/fm1.fp" "$OUT/o20/smk.fp"
for b in fm1 smk; do
    run boot_$b "$OUT/datos_$b" boot "$OUT/o20/$b.img" "$OUT/o20/boot_$b.fp" "$OUT/o20/boot_$b.nfp"
    same "REBOOT_$b (guardar, apagar, encender)" "$OUT/o20/$b.fp" "$OUT/o20/boot_$b.fp"
    for d in fm1 smk; do
        run take_$b-$d "$OUT/datos_$d" take "$OUT/o20/$b.bk" "$OUT/o20/take_$b-$d.fp" "$OUT/o20/take_$b-$d.nfp"
        same "BACKUP_$b->$d (respaldo del editor, export / import)" "$OUT/o20/$b.fp" "$OUT/o20/take_$b-$d.fp"
    done
done

# ---- part 2: v4 on 2.0 (no conversion at power-on, v5 only when saved), 2.0 -> 1.4.4
log "== parte 2: contrato v5 (v4 leído en 2.0, guardado como v5; 2.0 <-> 1.4.4)"
if [ -z "$H144" ]; then
    log "INFO sin base 1.4.4 (NO144=1, sin la etiqueta v1.4.4 o no compila): la parte 2 no medida"
else
    run today_144 "$H144" today "$OUT/o144"
    nosongs "$OUT/o144/fm1.nfp" "$OUT/v4/144.nfp"
    # 1.4.4's flash powered on with 2.0 (FM-1: the flash image is the FM-1's)
    run v4boot_fm1 "$OUT/datos_fm1" v4boot "$OUT/o144/fm1.img" "$OUT/v4"
    nosongs "$OUT/v4/fm1_v4read.nfp" "$OUT/v4/boot_read.nfp"
    same "V4_PLAYS_AS_144_BOOT (la flash de 1.4.4 en 2.0: cada canción suena como en 1.4.4)" "$OUT/v4/144.nfp" "$OUT/v4/boot_read.nfp"
    # (saved as v5: the same, but the song without drums: the record's default drums, contract 6)
    nosongs "$OUT/o144/fm1.nfp" "$OUT/v4/144_nodr.nfp"
    nosongs "$OUT/v4/fm1_v5saved.nfp" "$OUT/v4/v5saved_nodr.nfp"
    same "V5_SAVED_PLAYS_AS_144 (guardadas como v5 en 2.0: suenan igual)" "$OUT/v4/144_nodr.nfp" "$OUT/v4/v5saved_nodr.nfp"
    # 1.4.4's backup restored on 2.0 (FM-1, SMK): kept v4, plays as 1.4.4; its backup back to 1.4.4
    for b in fm1 smk; do
        mkdir -p "$OUT/v4/$b"
        run v4take_$b "$OUT/datos_$b" v4take "$OUT/o144/fm1.bk" "$OUT/v4/$b"
        nosongs "$OUT/v4/$b/${b}_v4read.nfp" "$OUT/v4/$b/read.nfp"
        same "V4_PLAYS_AS_144_BK_$b (respaldo 1.4.4 en 2.0)" "$OUT/v4/144.nfp" "$OUT/v4/$b/read.nfp"
        run v4down_bk_$b "$H144" take "$OUT/v4/$b/${b}_v4take.bk" "$OUT/v4/$b/down.fp" "$OUT/v4/$b/down.nfp"
        same "BACKUP_20V4->144_$b (respaldo 2.0 sin guardar nada: 1.4.4 lo toma igual)" "$OUT/o144/fm1.fp" "$OUT/v4/$b/down.fp"
    done
    # 2.0's flash (2 songs saved as v5, the rest v4) powered on with 1.4.4: v5 empty there, bytes untouched
    mkdir -p "$OUT/v4/down"
    run down_img "$H144" down "$OUT/v4/fm1_v5mix.img" "$OUT/v4/down"
    nosongs "$OUT/o144/fm1.nfp" "$OUT/v4/144_no5.nfp" 3 16
    nosongs "$OUT/v4/down/down.nfp" "$OUT/v4/down_no5.nfp" 3 16
    same "DOWN_V4_SONGS_SAME (1.4.4 con la flash de 2.0: las canciones v4 iguales)" "$OUT/v4/144_no5.nfp" "$OUT/v4/down_no5.nfp"
    if grep -q "^song 3 missing" "$OUT/v4/down/down.nfp" && grep -q "^song 16 missing" "$OUT/v4/down/down.nfp"; then
        log "OK DOWN_V5_SONGS_EMPTY (canciones 3 y 16, guardadas en 2.0, vacías en 1.4.4)"
    else
        log "FALLA DOWN_V5_SONGS_EMPTY: 1.4.4 muestra las canciones v5 3 / 16"; fail=1
    fi
    # 2.0's backup with v5 records restored on 1.4.4: measured (1.4.4 cannot change)
    run down_bk_v5 "$H144" take "$OUT/v4/fm1_v5mix.bk" "$OUT/v4/down/bk5.fp" "$OUT/v4/down/bk5.nfp"
    grep "^INFO 1.4.4 refuses" "$OUT/run/down_bk_v5.out" | sed 's/^/  /'
fi

# ---- part 3: lnp_bk_bank_ok's v5 rules, a malformed record read from flash
log "== parte 3: chequeos v5 (BK_PUT) y registro malformado en flash"
for b in fm1 smk; do
    run checks_$b "$OUT/datos_$b" checks
done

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
