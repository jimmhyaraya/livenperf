#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF 2.7.2 (2026-12-28, on the Pro): a switch tested by an #if before felucca.c defines it is 0 there, unsaid: the
# firmware was built without its OTHER DATA FOUND screen, and the host tests, which define it first, passed. The firmware
# as tools/build.py compiles it, preprocessed for each board: no such #if but the ones known, and the screen wired in.
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d) r=0
trap 'rm -rf "$T"' EXIT
OK='LNP_SEQ_UI|JE_OLD_LAW|LNP_ELITE|LNP_GH_ALL'                     # (0 undefined, and 0 by default)
for d in "" "-DBOARD_SMK37=1" "-DBOARD_SMK37=1 -DLNP_TEST=1" "-DLNP_TEST=1"; do
    ${CC:-gcc} -E -Wundef -ffreestanding $d -DJE_TAB_RAM=1 -DUI_MS_TICKS=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
        firmware/src/felucca.c > "$T/o" 2> "$T/e" || { echo "undef: FAIL: not preprocessed ($d)"; tail -5 "$T/e"; r=1; continue; }
    if grep "is not defined" "$T/e" | grep -Ev "[\"'‘]($OK)[\"'’]"; then
        echo "undef: FAIL: tested before it is defined, so 0 ($d)"; r=1
    fi
    n=$(grep -c "st_foreign == 1u" "$T/o")
    case $d in *SMK37*) [ "$n" -ge 2 ] || { echo "undef: FAIL: OTHER DATA FOUND not wired ($d: $n)"; r=1; };; esac
done
[ $r = 0 ] && echo "undef: all ok"
exit $r
