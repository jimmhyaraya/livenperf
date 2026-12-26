#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# A release's /install/ and /emu/ in one go, from Core's final folders; writes docs/, publishes nothing (that is the PR's merge, Jim's).
#   sh web/installer/prepare.sh 2.4 <packages dir> <emulator dir> "release/v2.4 <sha>, CI run <id>" [note key | -]
# Checks the packages against their SHA256SUMS (.txt), points packages.json at them, runs the installer's suite (~5 min),
# builds docs/install, copies the emulator and the controller's test page (docs/sdk), then checks what docs/ serves against the sources.
set -e
[ $# -ge 4 ] || { sed -n 3,6p "$0"; exit 2; }
VER=$1; PKG=$(cd "$2" && pwd); EMU=$(cd "$3" && pwd); SOURCE=$4; NOTE=${5:-}
cd "$(dirname "$0")/../.."
(cd "$PKG" && grep -v -- "-test" "$(ls SHA256SUMS.txt SHA256SUMS 2>/dev/null | head -1)" | grep "fwsc$" | sha256sum -c -)
SHA=$(echo "$SOURCE" | sed -n 's/^[^ ]* \([0-9a-f]*\).*/\1/p')
case "$(basename "$EMU")" in *"$SHA"*) ;; *) echo "prepare: the emulator folder is not of $SHA"; exit 1 ;; esac
if [ -f "$PKG/LEEME.txt" ] && ! grep -q "$SHA" "$PKG/LEEME.txt"; then echo "prepare: the packages' LEEME.txt does not name $SHA"; exit 1; fi
if ! grep -qF "<small>v$VER · build" "$EMU/index.html"; then   # (Core's folders of a candidate say v2.3.2-RC4: not for the site)
  echo "prepare: the emulator says $(grep -o '<small>v[^<]*' "$EMU/index.html" | cut -c8-), not v$VER"; exit 1; fi
node web/installer/test/emurel.mjs "$EMU/livenperf.wasm" "$VER"
python3 web/installer/bump.py "$VER" "$PKG" "$SOURCE" ${NOTE:+"$NOTE"}
sh web/installer/publish.sh "$PKG"
for f in index.html worklet.js livenperf.wasm; do cp "$EMU/$f" docs/emu/$f; cmp "$EMU/$f" docs/emu/$f; done
# the controller's test page (/sdk/) and its protocol, as that commit has them (2.4 on); the page's Protocol link is web/sdk/PROTOCOL.md on GitHub
git cat-file -e "$SHA^{commit}" 2>/dev/null || { echo "prepare: $SHA is not in this clone (git fetch the release branch)"; exit 1; }
if git cat-file -e "$SHA:web/sdk/index.html" 2>/dev/null; then
  mkdir -p web/sdk docs/sdk
  for f in index.html PROTOCOL.md; do git show "$SHA:web/sdk/$f" > web/sdk/$f; done
  cp web/sdk/index.html docs/sdk/index.html
fi
python3 - <<'PY'
import hashlib, json
m = json.load(open("docs/install/manifest.json"))
for k, p in m["models"].items():
    d = open("docs/install/firmware/" + p["file"], "rb").read()
    assert len(d) == p["size"] and hashlib.sha256(d).hexdigest() == p["sha256"], k
print("prepare: docs/install", m["version"], "and docs/emu ready; commit, push, PR")
PY
