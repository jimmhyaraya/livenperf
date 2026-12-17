#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only OR MIT
# LIVEnPERF Companion (web): run the tests, then copy the app to docs/app (GitHub Pages: /app/).
#   sh web/app/publish.sh          (OUT=dir to put it elsewhere)
# The web editor's modules (web/editor/js, Web Developer's) are copied as they are into core-BUILD/: one source of
# truth for the formats and the protocol, and a new folder name per build so a phone never mixes two versions.
set -e
cd "$(dirname "$0")"
node --import ./test/register.mjs test/app.mjs
node --import ./test/register.mjs test/emu-perform.mjs   # (PERFORM against the firmware: docs/emu/livenperf.wasm)
[ -f ../../docs/emu-2.0/livenperf.wasm ] && EMU=docs/emu-2.0 node --import ./test/register.mjs test/emu-perform.mjs   # (and the 2.0 preview, when there is one)
CORE="format.js proto.js store.js backup.js mock.js i18n.js soundfile.js glo.js gr-labels.js"
OUT=${OUT:-../../docs/app}
BUILD=$(cat index.html manifest.webmanifest css/*.css js/*.js js/midi/*.js pick.svg ../../docs/manual/index.html ../../docs/manual/es/index.html $(for f in $CORE; do echo ../editor/js/$f; done) | sha256sum | cut -c1-8)
rm -rf "$OUT"
mkdir -p "$OUT/css" "$OUT/js/midi" "$OUT/core-$BUILD"
sed -e "s/@BUILD@/$BUILD/g" -e "s#\"\.\./editor/js/\"#\"./core-$BUILD/\"#" index.html > "$OUT/index.html"
cp css/*.css "$OUT/css/"; cp manifest.webmanifest pick.svg "$OUT/"; cp ../../LICENSING-APP.txt "$OUT/LICENSE.txt"
for f in js/*.js js/midi/*.js; do
  sed -e "s/@BUILD@/$BUILD/g" -e "s/\(from \"\.\.\{0,1\}\/[a-z0-9/]*\.js\)\"/\1?v=$BUILD\"/g" "$f" > "$OUT/$f"
done
for f in $CORE; do                                        # (the app is dual licensed: a GPL-only module never goes in)
  head -3 "../editor/js/$f" | grep -q "GPL-3.0-only OR MIT" || { echo "app: $f is not GPL-3.0-only OR MIT" >&2; exit 1; }
  cp "../editor/js/$f" "$OUT/core-$BUILD/$f"
done
for f in $CORE; do                                        # (every module a core module imports is copied too: else a blank page)
  for d in $(grep -o 'from "\./[a-z0-9-]*\.js"' "../editor/js/$f" | sed 's/from "\.\/\(.*\)"/\1/'); do
    [ -f "$OUT/core-$BUILD/$d" ] || { echo "app: core $f imports $d, not in CORE" >&2; exit 1; }
  done
done
node tools/help-build.mjs ../../docs/manual "$OUT"          # (package 5: the manual's "Every screen" annex, Marketing's)
grep -q "core-$BUILD" "$OUT/index.html"
echo "app: $OUT (build $BUILD)"
# UI=1: the whole app in a real browser as published (test/ui.cjs: 3 demo units x 2 phones + Spanish; ~4 minutes)
[ "${UI:-0}" = 1 ] && NODE_PATH=$(npm root -g) node test/ui.cjs "${UI_OUT:-/tmp/app-ui}"
true
