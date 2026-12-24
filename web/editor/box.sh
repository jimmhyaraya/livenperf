#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF's editor on board: the same one as the site's, packed for the instrument that serves it over Wi-Fi and for the VIBE's window.
#   sh web/editor/box.sh OUT      -> OUT/box (its files and their .gz) and OUT/vibe
# Needs node and esbuild: ESBUILD=its main.js, or it is fetched (npm) once to a folder outside the repository.
set -e
OUT=$(mkdir -p "${1:?where to put it}" && cd "$1" && pwd); cd "$(dirname "$0")"
if [ -z "$ESBUILD" ]; then
  D="${TMPDIR:-/tmp}/lnp-esbuild-0.25.5"; ESBUILD="$D/node_modules/esbuild/lib/main.js"
  [ -f "$ESBUILD" ] || npm install --prefix "$D" --no-save --no-audit --no-fund esbuild@0.25.5 >&2
fi
node tools/onboard.mjs box "$OUT/box" "$ESBUILD"
node tools/onboard.mjs vibe "$OUT/vibe" "$ESBUILD"
