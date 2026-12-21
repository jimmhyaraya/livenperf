#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""census_i18n.mjs's logs: what a language breaks that English does not.
  python3 check_i18n.py census-dir...
- a text past the screen's edge, over another text, or past the box it stands in, where the English one is not
- English words left on the screen in every language (not in the catalogue): listed, not a failure"""
import collections, json, re, sys

H = [14, 14, 15, 22]
KEEP = set("""PRESET PRESETS SHOW STAGE GLO TAP PUNCH LATCH FILTER SPACE DUST DATA RETURN ENTER PLAY HOME FOCUS LIVEnPERF VIBE GROOVE
GRID LANGUAGE INDEX English Italiano Deutsch""".split())
CODES = ["en", "de", "es", "fr", "it", "ja", "ko", "pt", "ru", "zh"]


def parse(log):
    T, B = [], []
    for l in log.split("\n"):
        c = l.split("\t")
        if c[0] in "TR" and len(c) >= 9:
            x, y, w, f, al = map(int, c[1:6])
            sc = 2 if f & 256 else 1
            x0 = x if al == 0 else x - w // 2 if al == 1 else x - w
            T.append((x0, y, x0 + w, y + H[f & 3] * sc, c[7], c[8], c[0]))
        elif c[0] in "BF" and len(c) >= 6:
            x, y, w, h = map(int, c[1:5])
            B.append((x, y, x + w, y + h))
    return T, B


def faults(T, B):
    out = set()
    for i, t in enumerate(T):
        if t[0] < 0 or t[2] > 480:
            out.add((i, "edge", max(-t[0], t[2] - 480)))
        cx, cy = (t[0] + t[2]) // 2, (t[1] + t[3]) // 2
        for b in B:                                 # (the smallest box round its middle)
            if b[0] <= cx < b[2] and b[1] <= cy < b[3] and 40 <= b[2] - b[0] < 470 and b[3] - b[1] >= 14 and (t[0] < b[0] or t[2] > b[2]):
                out.add((i, "box", max(b[0] - t[0], t[2] - b[2])))
        for j in range(i + 1, len(T)):
            u = T[j]
            if (u[:4] == t[:4] and u[4] == t[4]):
                continue
            ox, oy = min(t[2], u[2]) - max(t[0], u[0]), min(t[3], u[3]) - max(t[1], u[1])
            if ox > 1 and oy > 3:
                out.add((i, "over " + str(j), ox))
    return out


def main():
    scr = collections.defaultdict(dict)
    for d in sys.argv[1:]:
        for l in open(f"{d}/log.jsonl", errors="replace"):
            try:
                r = json.loads(l)
            except ValueError:
                continue
            scr[d + "/" + r["screen"]][r["lang"]] = r
    bad, left, n = collections.OrderedDict(), collections.Counter(), 0
    for s, by in scr.items():
        if 0 not in by:
            continue
        T0, B0 = parse(by[0]["log"])
        base = {(i, k) for i, k, _ in faults(T0, B0)}
        for g, r in by.items():
            if not g:
                continue
            n += 1
            T, B = parse(r["log"])
            for i, k, px in faults(T, B):
                if (i, k) in base:
                    continue
                key = (CODES[g], k.split()[0], T[i][4], T[int(k.split()[1])][4] if " " in k else "")
                if key not in bad or bad[key][0] < px:
                    bad[key] = (px, T[i][5], s, r["path"])
            if len(by) == len(CODES) and g == 2:
                for t in T:
                    if t[6] == "T" and t[4] == t[5] and re.search(r"[A-Za-z]{4}", t[4]) and t[4] not in KEEP:
                        left[t[4]] += 1
    print(f"{len(scr)} screens, {n} in a language, {len(bad)} faults")
    for (c, k, en, o), (px, t, s, p) in sorted(bad.items(), key=lambda x: (x[0][1], x[0][2], x[0][0])):
        print(f"  {c} {k} {px} px: {en!r} -> {t!r}" + (f" over {o!r}" if o else "") + f"   [{s.split('/')[-1]}: {p}]")
    print("left in English:", " | ".join(k for k, _ in left.most_common()))
    return 1 if bad else 0


sys.exit(main())
