#!/bin/sh
# LIVEnPERF J Edition, QA: los 244 renders de referencia del guion, con la fuente 37a8bca2.
#   sh hacer-referencia.sh REPO [SALIDA]
#     REPO    copia del repositorio en 37a8bca2 (la carpeta que tiene yei/)
#     SALIDA  carpeta nueva o vacia de una corrida anterior (sin poner: ./referencia); unos 360 MB
#   variables: CC (clang, si no gcc), PYTHON (python3), GUION (otro guion JSON), FORZAR=1 (seguir con otra fuente)
# Deja SALIDA/ref/NNN-nombre.s16 y el enlace SALIDA/ref/NNN.s16 (el nombre que busca analiza_audio.py --ref),
# SALIDA/casos/NNN.txt y SALIDA/render.log. No borra nada, y del repo solo escribe en yei/build.
# Vale para macOS (sh, clang, python3 de Xcode) y Linux. No necesita Pillow ni fontTools.
set -eu
COMMIT=37a8bca290e824fcfc0eec802325109a757efbef
di() { echo "hacer-referencia: $*"; }
muere() { echo "hacer-referencia: ERROR: $*" >&2; exit 1; }

[ $# -ge 1 ] && [ $# -le 2 ] || muere "uso: sh hacer-referencia.sh REPO [SALIDA]"
AQUI=$(cd "$(dirname "$0")" && pwd)
[ -d "$1" ] || muere "no existe la carpeta $1"
REPO=$(cd "$1" && pwd)
[ -f "$REPO/yei/firmware/src/core.h" ] || muere "$REPO no tiene yei/firmware/src"
YEI="$REPO/yei"
mkdir -p "${2:-referencia}"
SAL=$(cd "${2:-referencia}" && pwd)
GUION="${GUION:-$AQUI/guion-j-edition.json.gz}"
PY="${PYTHON:-python3}"
command -v "$PY" >/dev/null 2>&1 || muere "falta $PY"
if [ -z "${CC:-}" ]; then
    if command -v clang >/dev/null 2>&1; then CC=clang
    elif command -v gcc >/dev/null 2>&1; then CC=gcc
    else muere "falta clang o gcc (en macOS: xcode-select --install)"; fi
fi

# 1. la fuente: lo que compila tiene que ser lo de 37a8bca2 (HEAD puede ser otro commit si no toca esas carpetas)
if git -C "$REPO" cat-file -e "$COMMIT^{commit}" 2>/dev/null; then
    if git -C "$REPO" diff --quiet "$COMMIT" -- yei/firmware yei/tests yei/tools yei/assets; then
        di "fuente: igual a 37a8bca2"
    elif [ "${FORZAR:-0}" = 1 ]; then
        di "AVISO: la fuente NO es la de 37a8bca2 (FORZAR=1)"
    else
        muere "la fuente no es la de 37a8bca2. Haz: git -C \"$REPO\" worktree add ../lp-37a8bca2 37a8bca2"
    fi
else
    di "AVISO: sin historia de git para comprobar el commit; lo dira la validacion final"
fi

# 2. las cabeceras generadas: las del sonido con las herramientas del repo; las de la pantalla (no suenan, y
#    pedirian Pillow y fontTools) vienen hechas en gen-ui.tgz y van primero en la busqueda
G="$YEI/build/gen"
mkdir -p "$G" "$SAL/gen-ui" "$SAL/casos" "$SAL/ref" "$SAL/log"
tar -xzf "$AQUI/gen-ui.tgz" -C "$SAL/gen-ui"
export FELUCCA_JUNO=1
genera() {      # herramienta cabecera
    if [ -f "$G/$2" ]; then di "gen: $2 ya estaba"
    else ( cd "$YEI" && "$PY" "tools/$1" "$G/$2" ) || muere "$1 fallo"; fi
}
genera gen_tables.py felucca_tables.h
genera gen_fm6_patches.py felucca_fm6.h
genera gen_samples.py felucca_samples.h
genera gen_yei_files.py yei_files.h
"$PY" "$AQUI/validar.py" gen "$G" "$AQUI/gen.sha256" || di "AVISO: sigo; si la validacion final falla, aparta yei/build y repite"

# 3. compilar
BIN="$SAL/refbin"
di "compilo con $CC"
( cd "$YEI" && "$CC" -O1 -w -fwrapv -fno-strict-aliasing -ffp-contract=off -I"$SAL/gen-ui" -Ibuild/gen -Ifirmware/src \
    -Itests -o "$BIN" "$AQUI/ref.c" -lm ) || muere "no compila"

# 4. los casos y los renders, uno por proceso (cada caso parte de un encendido limpio)
"$PY" "$AQUI/hacer_casos.py" "$GUION" "$SAL/casos"
N=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)
di "renderizo (en paralelo: $N)"
export BIN SAL
rc=0
( cd "$SAL/casos" && ls ) | xargs -n 1 -P "$N" sh -c '
    id=${1%.txt}
    read -r nom resto < "$SAL/casos/$1"
    if "$BIN" "$SAL/casos/$1" "$SAL/ref/$nom.s16" > "$SAL/log/$id.log" 2>&1; then
        ln -sf "$nom.s16" "$SAL/ref/$id.s16"
    else
        echo "FALLA $nom" >> "$SAL/log/$id.log"; exit 1
    fi' caso || rc=1
( cd "$SAL/casos" && ls ) | while read -r c; do cat "$SAL/log/${c%.txt}.log"; done > "$SAL/render.log"
[ $rc = 0 ] || { grep -v ' ok$' "$SAL/render.log" >&2 || true; muere "hay casos que fallaron (render.log)"; }

# 5. validar contra la referencia de QA
"$PY" "$AQUI/validar.py" ref "$SAL/ref" "$AQUI/ref.sha256" "$AQUI/huella.json" || muere "la referencia no vale: no compares con ella"
di "listo: --ref \"$SAL/ref\"   --eventos \"$SAL/casos\""
