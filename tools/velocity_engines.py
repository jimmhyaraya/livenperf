#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF 1.2: how loud every factory preset plays at each velocity, grouped by engine, for GLO > KEY VELOCITY's
factory curve per engine. Renders tests/preset_level.c at fixed velocities and measures BS.1770 loudness
(tools/level_presets.py lufs).

  cc -O2 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/preset_level.c -lm -o build/host/preset_level
  tools/velocity_engines.py build/host/preset_level build/host/velocity.json
Needs numpy and scipy."""
import json
import os
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_presets import SEG, lufs   # noqa: E402

VELS = [10, 20, 40, 60, 80, 100, 127]


def main(exe, out):
    tmp = Path(out).parent
    res = {}
    for v in VELS:
        txt, raw = tmp / f"_v{v}.txt", tmp / f"_v{v}.raw"
        subprocess.run([exe, os.devnull, str(txt), str(raw), str(v)], check=True)
        rows = [l.split(None, 3) for l in txt.read_text().splitlines()]
        d = np.fromfile(raw, np.int32).astype(float) / 32768.0
        for i, (e, p, role, name) in enumerate(rows):
            L = lufs(d[i * SEG:(i + 1) * SEG])
            res.setdefault(f"{e}.{p}", {"engine": int(e), "preset": int(p), "name": name, "role": int(role), "lufs": {}})
            res[f"{e}.{p}"]["lufs"][v] = None if L is None else round(float(L), 2)
        raw.unlink()
        txt.unlink()
    Path(out).write_text(json.dumps(list(res.values()), indent=1))
    print(f"{len(res)} presets x {len(VELS)} velocities -> {out}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
