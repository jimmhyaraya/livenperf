#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF on VIBE, Port C (v_media.c): the media self-test. Builds the firmware with -DV_MEDIA_SELFTEST=1, runs it in
# the SDK's wasmtest with a "stick" (usb-1: a WAV, a long WAV, a DX7 bank) and a card to write to, then checks the
# backups it wrote against the web editor's own code (media_check.mjs). With PULL=<seconds> the stick is pulled then (no check: it must only fail cleanly).
#   VIBE_SDK=/path/to/vibe-fm-sdk ZIG=zig sh targets/vibe/tests/media_test.sh
set -e
cd "$(dirname "$0")/../../.."
SDK="${VIBE_SDK:?set VIBE_SDK}"; ZIG="${ZIG:-zig}"
T=build/vibe-test; rm -rf "$T"; mkdir -p "$T/obj"
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src"
ZIG_LOCAL_CACHE_DIR="$T/zc" ZIG_GLOBAL_CACHE_DIR="$T/zc" "$ZIG" cc $CF -w -DV_MEDIA_SELFTEST=1 -Itargets/vibe/livenperf/freestanding \
  -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/obj/livenperf.o" targets/vibe/livenperf/livenperf.c
"$ZIG" cc $CF -w -c -o "$T/obj/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
"$ZIG" cc $CF -w -c -o "$T/obj/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
"$ZIG" wasm-ld --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 -o "$T/livenperf.wasm" "$T"/obj/*.o
node targets/vibe/tests/media_gen.mjs "$T/in" > /dev/null
if [ -n "${PULL:-}" ]; then
  STEPS="[{\"t\": $PULL, \"media_remove\": \"usb-1\"}]"; SECS=12
else
  STEPS='[]'; SECS=40
fi
cat > "$T/script.json" <<J
{"seconds": $SECS, "media": {"usb-1": {"dir": "in", "usb": true, "label": "STICK"}, "sd": {"dir": "@out", "write": true, "label": "CARD"}},
 "steps": $STEPS}
J
node "$SDK/tools/wasmtest.mjs" "$T/livenperf.wasm" "$T/script.json" "$T/out" > "$T/result.json"
node -e 'const r=JSON.parse(require("fs").readFileSync(process.argv[1]));for(const l of r.logs)if(/^media:/.test(l))console.log(l);console.log("media counts",JSON.stringify(r.media||{}))' "$T/result.json"
[ -n "${PULL:-}" ] || node targets/vibe/tests/media_check.mjs "$T"
