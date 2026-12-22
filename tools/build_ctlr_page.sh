#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF with a Launchkey 37 MK4 in Chrome, without the box: one .html with the VIBE build and lnp-host's controller
# layer inside (targets/linux/web). Opened from the disk; nothing is loaded from the network.
#   sh tools/build_vibe.sh first; then  ZIG=zig (0.13.0)  sh tools/build_ctlr_page.sh [out.html]
set -e
cd "$(dirname "$0")/.."
ZIG="${ZIG:-zig}"; OUT="${1:-build/vibe/livenperf-launchkey.html}"; D=targets/linux/web
[ -f build/vibe/livenperf.wasm ] || { echo "ctlr page: run tools/build_vibe.sh first"; exit 1; }
export ZIG_LOCAL_CACHE_DIR="$PWD/build/vibe/zig-cache" ZIG_GLOBAL_CACHE_DIR="$PWD/build/vibe/zig-cache"
"$ZIG" cc -target wasm32-wasi -mexec-model=reactor -Os -Wall -Wextra -Werror -Wl,--strip-debug -o build/vibe/ctlr.wasm "$D/ctlr_wasm.c"
python3 - "$D" "$OUT" "$(git describe --always --dirty --exclude "*" 2>/dev/null || echo ?)" <<'P'
import base64, gzip, json, sys
d, out, ver = sys.argv[1:]
z = lambda f: base64.b64encode(gzip.compress(open(f, 'rb').read(), 9, mtime=0)).decode()
s = open(d + '/page.html').read()
js = json.dumps(open(d + '/worklet.js').read()).replace('</', '<\\/')
for k, v in (('@@WASM@@', z('build/vibe/livenperf.wasm')), ('@@CTLR@@', z('build/vibe/ctlr.wasm')), ('@@WORKLET@@', js), ('@@BUILD@@', ver)):
    assert s.count(k) == 1, k
    s = s.replace(k, v)
open(out, 'w').write(s)
print('ctlr page: %s (%d KB)' % (out, len(s) // 1024))
P
