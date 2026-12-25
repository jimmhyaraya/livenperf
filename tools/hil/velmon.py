#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF velocity monitor: what velocities the keys and pads of an SMK-37 give as a person plays (LIVEnPERF 0.9,
Jim 2026-12-08: "two velocities, soft or loud").

  python3 tools/hil/velmon.py                 listen 60 s (Ctrl+C ends sooner), then a summary
  python3 tools/hil/velmon.py --seconds 120 --port Felucca

Read only: it opens the unit's MIDI OUTPUT as an input and listens; it sends nothing to the unit and writes nothing.
The unit sends a played key's note on its track's MIDI channel (GLO > MIDI: a track set to OFF sends nothing).
Each note on prints its velocity; at the end: how many, min / median / max, how many over 110 (where LIVEnPERF 0.8
brightens the sound in one step: the accent), and a histogram in bands of 8. A summary goes to tools/hil/out/."""
import argparse
import os
import re
import statistics
import sys
import time

PORT_RE = re.compile(r"LIVEnPERF|Felucca|FM-1|SMK", re.I)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seconds", type=float, default=60.0)
    ap.add_argument("--port", help="part of the unit's MIDI port name (default: Felucca / FM-1 / SMK)")
    a = ap.parse_args(argv)
    try:
        import mido
    except ImportError:
        print("needs mido and python-rtmidi: pip3 install -r tools/hil/requirements.txt")
        return 2
    ins = mido.get_input_names()
    pick = [n for n in ins if (a.port.lower() in n.lower() if a.port else PORT_RE.search(n))]
    if not pick:
        print("unit not found. MIDI inputs: %s" % ins)
        return 2
    vels, notes = [], {}
    print("listening on %s for %.0f s: play the keys / pads (Ctrl+C ends)" % (pick[0], a.seconds))
    t0 = time.time()
    warned = False
    with mido.open_input(pick[0]) as inp:
        try:
            while time.time() - t0 < a.seconds:
                for m in inp.iter_pending():
                    if m.type == "note_on" and m.velocity > 0:
                        vels.append(m.velocity)
                        notes[m.note] = notes.get(m.note, 0) + 1
                        print("%5.1f s  ch %2d  note %3d  vel %3d  %s%s" % (time.time() - t0, m.channel + 1, m.note,
                              m.velocity, "#" * (m.velocity // 4), "  (over 110)" if m.velocity > 110 else ""))
                if not vels and not warned and time.time() - t0 > 10:
                    print("(no notes yet: is the track's MIDI channel OFF? GLO > MIDI)")
                    warned = True
                time.sleep(0.002)
        except KeyboardInterrupt:
            pass
    if not vels:
        print("no notes heard")
        return 1
    over = sum(v > 110 for v in vels)
    lines = ["%d notes: velocity min %d, median %d, max %d; over 110: %d (%.0f %%); 127: %d" % (
        len(vels), min(vels), statistics.median(vels), max(vels), over, 100.0 * over / len(vels),
        sum(v == 127 for v in vels))]
    for b in range(0, 128, 8):
        n = sum(b <= v < b + 8 for v in vels)
        lines.append("  %3d-%3d %4d %s" % (b, b + 7, n, "#" * (n * 60 // max(1, len(vels)))))
    print("\n".join(lines))
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "velmon-%s.txt" % time.strftime("%Y%m%d-%H%M%S"))
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\nvelocities: " + " ".join(map(str, vels)) + "\n")
    print("saved %s" % path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
