#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
# LIVEnPERF Yei Edition: the panel framework on the host (tests/yei_render.c): its checks, and its screens as PNGs.
#   tests/yei_render.sh [OUTDIR]       (default build/yei; needs Pillow for the PNGs, else the PPMs stay)
# Generates what it needs in build/gen (the fonts with Jr-106's faces, the logos, the yei_*.c list), so it runs on a
# fresh checkout without the JieLi toolchain.
set -e
cd "$(dirname "$0")/.."
OUT="${1:-build/yei}"
mkdir -p build/gen build/host "$OUT"
export FELUCCA_JUNO=1
[ -f build/gen/ui_fonts.h ] && grep -q "aafont_t AF_R " build/gen/ui_fonts.h || python3 tools/gen_aa_font.py build/gen/ui_fonts.h --preset inter-tight
[ -f build/gen/ui_icons.h ] || python3 tools/gen_aa_icons.py build/gen/ui_icons.h
[ -f build/gen/ui_keycaps.h ] || python3 tools/gen_aa_keycaps.py build/gen/ui_keycaps.h
[ -f build/gen/ui_palettes.h ] || python3 tools/gen_ui_palettes.py build/gen/ui_palettes.h
[ -f build/gen/felucca_tables.h ] || python3 tools/gen_tables.py build/gen/felucca_tables.h
[ -f build/gen/felucca_fm6.h ] || python3 tools/gen_fm6_patches.py build/gen/felucca_fm6.h
[ -f build/gen/felucca_samples.h ] || python3 tools/gen_samples.py build/gen/felucca_samples.h
python3 tools/gen_jr_logo.py build/gen/jr_logo.h build/gen/yei_logos.h
python3 tools/gen_yei_files.py build/gen/yei_files.h
${CC:-cc} -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_render tests/yei_render.c -lm
rc=0
build/host/yei_render "$OUT" || rc=1
if python3 -c "import PIL" 2>/dev/null; then
    python3 - "$OUT" <<'PY'
import sys, glob, os
from PIL import Image
d = sys.argv[1]
for p in sorted(glob.glob(os.path.join(d, "*.ppm"))):
    im = Image.open(p)
    im.resize((480, 480), Image.NEAREST).save(p[:-4] + ".png")
    os.remove(p)
print("yei: PNGs (2x) in", d)
PY
fi
exit $rc
