#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF (after 1.3, Jim 2026-12-13): nothing of the Hügelton Sample Pack (tools/gen_waves.py, all rights reserved)
# in a package. No build step runs gen_waves.py, and the GM kit and SLICE's BREAK come from assets/samples-cc0/KIT
# alone. Run from the tree's root.
if grep -l "gen_waves" build.sh tools/build.py tools/gen_*.py | grep -v "tools/gen_waves.py"; then
    echo "cc0_only: gen_waves named in the build (above)"; exit 1
fi
python3 - <<'PY'
import sys
sys.path.insert(0, "tools")
import gen_samples as g
s = g.gm_kit_sources()
bad = {r: p for r, p in s.items() if g.CC0 / "KIT" not in p.parents}
need = {r for _, r, _ in g.BREAK_HITS}
if not s or bad or need - set(s):
    sys.exit(f"cc0_only: GM kit sources not CC0 {bad}, BREAK roles missing {need - set(s)}")
print(f"cc0_only: {len(s)} GM kit roles and the BREAK's {len(need)} from samples-cc0/KIT")
PY
