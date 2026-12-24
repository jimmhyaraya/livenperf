#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF's web installer: test it, then copy it to docs/install (GitHub Pages: /install/).
#   sh web/installer/publish.sh [PKG_DIR]
# PKG_DIR holds the release's packages under their CI names (packages.json "src"); default
# /mnt/project-files/livenperf/release/v<version>/. Only the ENABLED models' packages are served, each checked
# against packages.json (size, SHA-256) before it is copied; the others are not published at all.
set -e
cd "$(dirname "$0")"
# FLAVOR=yei: the Yei Edition's own installer (docs/yei/install, /yei/install/): packages-yei.json (SMK-37 Pro and Elite), its own
# title, and the links one level deeper. PKG_DIR: edicion-especial/paquetes/<build>/. The standard test suite is for the FM-1 / standard packages: it is not run here.
FLAVOR=${FLAVOR:-}
if [ "$FLAVOR" = yei ]; then MANIFEST=packages-yei.json; else MANIFEST=packages.json; fi
VERSION=$(python3 -c "import json;print(json.load(open('$MANIFEST'))['version'])")
if [ "$FLAVOR" = yei ]; then
  PKG_DIR=${1:?PKG_DIR of the Yei packages (edicion-especial/paquetes/<build>)}
  OUT=${OUT:-../../docs/yei/install}
else
  PKG_DIR=${1:-/mnt/project-files/livenperf/release/v$VERSION}
  SRC=$(python3 -c "import json;print(json.load(open('packages.json'))['models']['fm1']['src'])")
  [ -f "$PKG_DIR/$SRC" ] || PKG_DIR=/mnt/project-files/livenperf/paquetes/v$VERSION
  OUT=${OUT:-../../docs/install}
  node test/install.cjs "$PKG_DIR"
fi
BUILD=$( { [ "$FLAVOR" = yei ] && cat publish.sh; cat index.html js/*.js ../fm1ota.js ../editor/js/examples.js ../editor/js/proto.js ../editor/js/fm6.js $MANIFEST pick.svg; } | sha256sum | cut -c1-8)
rm -rf "$OUT"
mkdir -p "$OUT/js" "$OUT/firmware"
sed -e "s/@BUILD@/$BUILD/g" index.html > "$OUT/index.html"
for f in js/*.js ../fm1ota.js ../editor/js/examples.js ../editor/js/proto.js ../editor/js/fm6.js; do
  sed -e "s/\(from \"\.\/[a-z0-9]*\.js\)\"/\1?v=$BUILD\"/g" "$f" > "$OUT/js/$(basename "$f")"
done
if [ "$FLAVOR" = yei ]; then
  sed -i -e 's|<title>LIVEnPERF installer</title>|<title>LIVEnPERF Yei Edition installer</title>|' -e 's|<b>LIVEnPERF</b>|<b>LIVEnPERF Yei Edition</b>|' -e 's|href="\.\./editor/"|href="../editor/"|' -e 's|href="\.\./manual/"|href="../manual/"|' "$OUT/index.html"
  # no examples for the Yei (samples and FM6 voices are LIVEnPERF's; the Yei has neither): box hidden and unticked
  sed -i -e 's|id="exOn" checked|id="exOn"|' -e 's|</head>|<style>#exBox{display:none!important}</style></head>|' "$OUT/index.html"
  sed -i -e '/id="note26"/d' "$OUT/index.html"   # (2.6's USER > NAME notice: LIVEnPERF's)
  # the Yei's own wording (the common texts name LIVEnPERF and the FM-1)
  sed -i -e 's|title: "Install LIVEnPERF"|title: "Install LIVEnPERF Yei Edition"|' -e 's|Install or update LIVEnPERF on an M-VAVE FM-1, SMK-37 Pro or SMK-37 Elite|Install or update the LIVEnPERF Yei Edition on an SMK-37 Pro or SMK-37 Elite|' \
    -e 's|LIVEnPERF is new firmware\. Install it|the Yei Edition is new firmware. Install it|' -e 's|`Install LIVEnPERF \${v} on the|`Install the Yei Edition ${v} on the|' \
    -e 's|title: "Instalar LIVEnPERF"|title: "Instalar LIVEnPERF Yei Edition"|' -e 's|Instala o actualiza LIVEnPERF en un M-VAVE FM-1, SMK-37 Pro o SMK-37 Elite|Instala o actualiza la LIVEnPERF Yei Edition en un SMK-37 Pro o SMK-37 Elite|' \
    -e 's|LIVEnPERF es un firmware nuevo\. Inst|la Yei Edition es un firmware nuevo. Inst|' -e 's|`Instalar LIVEnPERF \${v} en el|`Instalar la Yei Edition ${v} en el|' "$OUT/js/installer.js"
  sed -i -e 's|"\.\./samples/examples/"|"../../samples/examples/"|' -e 's|"\.\./fm6/examples/|"../../fm6/examples/|' "$OUT/js/installer.js"
fi
cp pick.svg "$OUT/"; cp $MANIFEST "$OUT/manifest.json"
# (2.3.2, QA M-3) the page reads manifest.json; packages.json stays for pages still cached from 2.3.1 or before, with the
# FM-1 off ("with assistance only"): their loader check refuses the FM-1 2.3.2 loader (ota-FM-1_567232) half way.
# Reloading the page gets the new one. The SMK-37 loaders keep their names: those stay on
python3 - "$MANIFEST" "$OUT/packages.json" "$FLAVOR" <<'PY'
import json, sys
m = json.load(open(sys.argv[1]))
if sys.argv[3] != "yei" and "fm1" in m["models"]:
    m["models"]["fm1"]["enabled"] = False
open(sys.argv[2], "w").write(json.dumps(m, indent=1, ensure_ascii=False) + "\n")
PY
[ -f "$OUT/../fm6/examples/livenperf-fm6.syx" ] || echo "  (no docs/fm6/examples/livenperf-fm6.syx next to it: no FM6 voices offered)"
python3 - "$PKG_DIR" "$OUT" <<'PY'
import hashlib, json, shutil, sys
src, out = sys.argv[1], sys.argv[2]
m = json.load(open("packages-yei.json" if "yei/install" in out else "packages.json"))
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
