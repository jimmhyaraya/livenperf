#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF's web editor: run its tests, then copy it to docs/editor (GitHub Pages: /editor/).
#   sh web/editor/publish.sh          (OUT=dir to put it elsewhere)
# The files are fetched with ?v=BUILD (a hash of them), so a publish is seen on a plain reload.
set -e
cd "$(dirname "$0")"
node test/jsynths.mjs
node test/layout.mjs
node test/protocol.mjs
node test/viz.mjs
node test/graphs.mjs
node test/rmt54.mjs
node test/ugr24.mjs
node test/kits25.mjs
node test/lang.mjs
node test/usernewer.mjs
node test/gone26.mjs
node test/gone27.mjs
node test/conv27.mjs
node test/pro27.mjs
node test/jpro27.mjs
node test/say27.mjs
node test/ye.mjs
node test/ye8.mjs
node test/vint.mjs
node test/unitsay.mjs
node test/cz27.mjs
OUT=${OUT:-../../docs/editor}
VERSION=$(sed -n 's/^export const EDITOR_VERSION = "\([^"]*\)".*/\1/p' js/app.js)
BUILD=$(cat index.html css/*.css js/*.js pick.svg fonts/*.ttf | sha256sum | cut -c1-8)
rm -rf "$OUT"
mkdir -p "$OUT/css" "$OUT/js"
sed -e "s/@VERSION@/$VERSION/g" -e "s/@BUILD@/$BUILD/g" index.html > "$OUT/index.html"
for f in css/*.css; do sed -e "s/@BUILD@/$BUILD/g" "$f" > "$OUT/$f"; done   # (the fonts are fetched with ?v=BUILD too: theme2.css)
for f in js/*.js; do sed -e "s/\(from \"\.\/[a-z0-9-]*\.js\)\"/\1?v=$BUILD\"/g" "$f" > "$OUT/$f"; done
mkdir -p "$OUT/fonts" && cp fonts/* "$OUT/fonts/"; cp pick.svg privacy.html "$OUT/"
mkdir -p "$OUT/lang" && cp lang/* "$OUT/lang/"
if [ -d packs ]; then mkdir -p "$OUT/packs" && cp packs/*.json "$OUT/packs/"; fi
echo "editor: $OUT (version $VERSION, build $BUILD)"
