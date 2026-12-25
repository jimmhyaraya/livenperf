#!/bin/sh
# Prepares a clean Mac to measure and record a keyboard: Python 3.12 with its packages, the tools of one commit and the
# published LIVEnPERF package, checked. Writes only in ~/livenperf-work and ~/livenperf-audio (and uv in ~/.local/bin).
# Sends nothing to the keyboard: at the end it only lists the MIDI and audio ports.
#   sh prepara_mac.sh fm1|pro|elite [COMMIT]
set -eu
REPO=https://github.com/jimmhyaraya/livenperf
REF=${2:-claude/project-thread-dd5ggo}
W=$HOME/livenperf-work
VER=2.6.1
case "${1:-}" in
fm1)   N=fm1;          SHA=3800ffe3ee8a89e36c72e533530e56110280e190b87751568992a69e63dedaf1 ;;
pro)   N=smk37;        SHA=66204e299bad0eccc1657d7574a4cc28b5191305294f5d64488862679af28dd2 ;;
elite) N=smk37-elite;  SHA=84e1a5abefd4e0b2053e9ee6dd548422deec64d6d7b9aed0c6e4c058b6f3decf ;;
*) echo "uso: sh prepara_mac.sh fm1|pro|elite [COMMIT]   (el modelo de la etiqueta del teclado)"; exit 2 ;;
esac
mkdir -p "$W/pkg-$VER" "$HOME/livenperf-audio"
PATH=$HOME/.local/bin:$PATH
command -v uv >/dev/null || curl -LsSf https://astral.sh/uv/install.sh | sh
[ -x "$W/venv/bin/python" ] || uv venv -q --python 3.12 "$W/venv"
uv pip install -q --python "$W/venv/bin/python" mido==1.3.3 python-rtmidi==1.5.8 numpy==2.3.5 sounddevice==0.5.6 pyserial==3.5
rm -rf "$W/hil.new" && mkdir "$W/hil.new"
curl -fsSL "$REPO/archive/$REF.tar.gz" | tar xz -C "$W/hil.new" --strip-components 1
rm -rf "$W/hil" && mv "$W/hil.new" "$W/hil"
F=$W/pkg-$VER/livenperf-$N-$VER.fwsc
[ -f "$F" ] || curl -fsSL -o "$F" "$REPO/releases/download/v$VER/livenperf-$N-$VER.fwsc"
S=$( (shasum -a 256 "$F" 2>/dev/null || sha256sum "$F") | cut -d' ' -f1)
[ "$S" = "$SHA" ] || { echo "MAL: $F no es el publicado ($S)"; exit 1; }
echo "OK: herramientas en $W/hil, paquete $VER comprobado"
command -v gh >/dev/null && gh auth status >/dev/null 2>&1 && echo "OK: gh con sesion" ||
    echo "FALTA: gh con sesion (https://cli.github.com y gh auth login); hace falta para bajar las versiones de prueba"
"$W/venv/bin/python" - <<'P' || true
import mido
print("puertos MIDI:", mido.get_input_names())
import sounddevice as sd
print("entradas de audio:", [d["name"] for d in sd.query_devices() if d["max_input_channels"] >= 2])
P
