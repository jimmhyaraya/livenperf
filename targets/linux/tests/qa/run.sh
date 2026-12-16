#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# QA of lnp-host with the SMK-37 as its controller (targets/linux/tests/qa/README.txt). No hardware, no /dev/snd.
#   VIBE_SDK=<vibe-fm-sdk checkout> sh targets/linux/tests/qa/run.sh [x86|a64|asan|tsan] [scenario|all]
# Generators first (build/gen), as in .github/workflows/linux.yml. a64: CC_A64 (an aarch64-linux-musl compiler) and
# qemu-aarch64. tsan: a race not in tsan-known.supp fails the run (in real time: QA_REALTIME=1). Known failures (QA_KNOWN, scenario names): reported, they do not fail the run; one that passes is said.
set -e
cd "$(dirname "$0")/../../../.."
SDK="${VIBE_SDK:?set VIBE_SDK}"; MODE="${1:-x86}"; ONLY="${2:-all}"; OUT="${OUT:-build/qa-linux}"
export QA_KNOWN="${QA_KNOWN-editor sxpieces}"
CC=cc; RUN=""; CF="-O2 -ffast-math -g -w"; LIBS="-lm -lpthread"; AI="-I/usr/include"
case "$MODE" in
  a64)  CC="${CC_A64:?set CC_A64}"; RUN="${QEMU:-qemu-aarch64}"; CF="$CF -static"; mkdir -p "$OUT/alsainc"
        cp -r /usr/include/alsa "$OUT/alsainc/"; AI="-I$OUT/alsainc" ;;
  asan) CF="$CF -O1 -fsanitize=address,undefined -fno-omit-frame-pointer"; LIBS="$LIBS -fsanitize=address,undefined"
        export ASAN_OPTIONS="detect_leaks=0:abort_on_error=1" ;;
  tsan) CF="$CF -O1 -fsanitize=thread -fno-omit-frame-pointer"; LIBS="$LIBS -fsanitize=thread"
        mkdir -p "$OUT"; cat targets/linux/tests/tsan.supp targets/linux/tests/qa/tsan-known.supp > "$OUT/tsan.supp"
        export TSAN_OPTIONS="suppressions=$PWD/$OUT/tsan.supp:print_suppressions=1:report_signal_unsafe=0" ;;
esac
B="$OUT/$MODE"; rm -rf "$B"; mkdir -p "$B/obj"
CF="$CF -I$SDK/sdk/include -I$SDK/sdk/src"
$CC $CF -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$B/obj/livenperf.o" targets/vibe/livenperf/livenperf.c
$CC $CF -c -o "$B/obj/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
$CC $CF -c -o "$B/obj/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
$CC $CF $AI -c -o "$B/obj/qa_host.o" targets/linux/tests/qa/qa_host.c
$CC $CF -o "$B/qa_host" "$B"/obj/*.o $LIBS
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o "$B/lnp_ctl_peer" tests/lnp_ctl_peer.c   # (the SMK: native)
st=0
$RUN "$B/qa_host" "$B/lnp_ctl_peer" "$B/out" "$ONLY" > "$B/log" 2>&1 || st=$?
grep -v '^\[fw\]\|^lnp-host: SDK' "$B/log" || true
exit $st
