#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF's web installer: test it, then copy it to docs/install (GitHub Pages: /install/).
#   sh web/installer/publish.sh [PKG_DIR]
# PKG_DIR holds the release's packages under their CI names (packages.json "src"); default
# /mnt/project-files/livenperf/release/v<version>/. Only the ENABLED models' packages are served, each checked
# against packages.json (size, SHA-256) before it is copied; the others are not published at all.
set -e
cd "$(dirname "$0")"
VERSION=$(python3 -c "import json;print(json.load(open('packages.json'))['version'])")
PKG_DIR=${1:-/mnt/project-files/livenperf/release/v$VERSION}
SRC=$(python3 -c "import json;print(json.load(open('packages.json'))['models']['fm1']['src'])")
[ -f "$PKG_DIR/$SRC" ] || PKG_DIR=/mnt/project-files/livenperf/paquetes/v$VERSION
OUT=${OUT:-../../docs/install}
node test/install.cjs "$PKG_DIR"
BUILD=$(cat index.html js/*.js ../fm1ota.js ../editor/js/examples.js ../editor/js/proto.js ../editor/js/fm6.js packages.json pick.svg | sha256sum | cut -c1-8)
rm -rf "$OUT"
mkdir -p "$OUT/js" "$OUT/firmware"
sed -e "s/@BUILD@/$BUILD/g" index.html > "$OUT/index.html"
for f in js/*.js ../fm1ota.js ../editor/js/examples.js ../editor/js/proto.js ../editor/js/fm6.js; do
  sed -e "s/\(from \"\.\/[a-z0-9]*\.js\)\"/\1?v=$BUILD\"/g" "$f" > "$OUT/js/$(basename "$f")"
done
cp pick.svg packages.json "$OUT/"
[ -f "$OUT/../fm6/examples/livenperf-fm6.syx" ] || echo "  (no docs/fm6/examples/livenperf-fm6.syx next to it: no FM6 voices offered)"
python3 - "$PKG_DIR" "$OUT" <<'PY'
import hashlib, json, shutil, sys
src, out = sys.argv[1], sys.argv[2]
m = json.load(open("packages.json"))
for key, p in m["models"].items():
    if not p["enabled"]:
        continue
    raw = open(f"{src}/{p['src']}", "rb").read()
    if len(raw) != p["size"] or hashlib.sha256(raw).hexdigest() != p["sha256"]:
        sys.exit(f"{p['src']}: does not match packages.json (size / SHA-256)")
    open(f"{out}/firmware/{p['file']}", "wb").write(raw)
    print(f"  {key}: firmware/{p['file']} ({len(raw)} B, {p['product']})")
PY
echo "installer: $OUT (version $VERSION, build $BUILD)"
