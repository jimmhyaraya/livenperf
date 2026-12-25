#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""An update of the Yei Edition keeps what the player stored: an edited J-106 and an edited J-PRO, two J-FAV and the
J-106's BEND are put in the keyboard, the new version is installed (tools/fm1_install.py, apart) and they are read again.
Only the editor's own commands (web/EDITOR_PROTOCOL.md), of the versions from 0.6.7 on.

  paso_yei.py --poner marca.json        WRITES: presets 19 and 330, J-FAV 31 and 32, BEND of J-106. What was there is not kept
  paso_yei.py --comprobar marca.json    only reads; exit code 1 if anything differs
  paso_yei.py --sin-marca               only reads; for a --poner that stopped at BEND: each edited preset is its J-FAV with
                                        another LEVEL (that is how --poner made them), and the settings in hex
"""
import argparse
import json
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import lnp_proto as P  # noqa: E402
from targets import FM1Target, TargetError  # noqa: E402

PRESET, UP_GET, UP_STORE, BL, BG, BP, YGET, YPUT = 8, 17, 19, 65, 66, 67, 86, 87
CASOS = [("J-106", 19, 30), ("J-PRO", 330, 31)]            # (the synth, its preset's number, the J-FAV slot)
ROW1 = 520 - 32                                            # (the settings' end: favorites.factory[16][32], user, filter)


def pide(t, cmd, args=(), espera=3.0):
    f = t.sysex(P.frame(cmd, bytes(args)), cmd, espera)
    if not f:
        raise SystemExit(f"no reply to command {cmd} {list(args)[:4]}")
    return bytes(f)[5:-1]


def b14(v):
    return [v & 127, v >> 7]


def forma(t):
    a = pide(t, 1)
    k = a.index(0)
    return {"version": a[:k].decode(), "neng": a[k + 1], "pc": a[k + 2], "e0": a[k + 5]}


def registro(a, pc, e0, cab):
    """UP_GET's / YEI_GET's record: engine, name, the values before P_E0 and from it, the rest"""
    a = a[cab:]
    if not a[0]:
        return None
    k = a.index(0, 2)
    v = [a[k + 1 + 2 * i] | a[k + 2 + 2 * i] << 7 for i in range(pc)]
    return {"engine": a[1], "name": a[2:k].decode(), "v": v[:e0], "e": v[e0:], "rest": a[k + 1 + 2 * pc:].hex()}


def ajustes(t):
    """the settings, backup object 1"""
    a = pide(t, BL)
    if a[1]:
        raise SystemExit(f"BACKUP_LIST rc {a[1]} (3: stop first)")
    it = {a[3 + 11 * i]: (P.r35(a, 4 + 11 * i), P.r35(a, 9 + 11 * i)) for i in range(a[2])}
    n, crc = it[1]
    d = bytearray()
    while len(d) < n:
        c = min(256, n - len(d))
        r = pide(t, BG, bytes([1]) + P.u35(len(d)) + bytes(b14(c)))
        if r[1]:
            raise SystemExit(f"BACKUP_GET rc {r[1]}")
        d += P.unpack7(r[9:])[:c]
    if P.crc32(bytes(d)) != crc:
        raise SystemExit("the settings: CRC")
    return d


def pon_ajustes(t, d):
    d = bytes(d)

    def rc(a, q):
        if a[2]:
            raise SystemExit(f"BACKUP_PUT {q}: rc {a[2]}")
    rc(pide(t, BP, bytes([0, 1]) + P.u35(len(d)) + P.u35(P.crc32(d))), "begin")
    for o in range(0, len(d), 256):
        rc(pide(t, BP, bytes([1, 1]) + P.u35(o) + P.pack7(d[o:o + 256])), o)
    rc(pide(t, BP, [2, 1], 6.0), "commit")


def foto(t):
    f = forma(t)
    d = ajustes(t)
    r = {"info": f, "bend": d[len(d) - ROW1 + 1], "fila1": bytes(d[len(d) - ROW1:len(d) - ROW1 + 32]).hex()}
    for s, num, k in CASOS:
        r[f"{s} preset {num}"] = registro(pide(t, YGET, b14(num)), f["pc"], f["e0"], 2)
        r[f"{s} J-FAV {k + 1}"] = registro(pide(t, UP_GET, [k]), f["pc"], f["e0"], 1)
    return r


def poner(t):
    f = forma(t)
    if " v0." not in f["version"].replace(" 0.", " v0."):
        raise SystemExit(f"not the Yei Edition: {f}")
    for s, num, k in CASOS:
        # the engine of the synth: the one whose sound its preset takes
        for e in ([13] if s == "J-106" else [x for x in range(f["neng"]) if x != 13]):
            p = t.sysex(P.frame(PRESET, bytes([e, 3])), PRESET, 1.0)
            if not p or bytes(p)[5] != e:
                continue
            time.sleep(0.3)
            a = pide(t, UP_STORE, [k, *("QA " + s).encode(), 0])
            if a[1]:
                raise SystemExit(f"J-FAV {k + 1}: rc {a[1]}")
            time.sleep(0.5)
            g = pide(t, UP_GET, [k])[2:]                    # (engine, name, values ..)
            q = bytearray(g)
            at = q.index(0, 1) + 1                         # (its first value, LEVEL: one it did not have)
            q[at] = 77 if q[at] != 77 else 78
            r = pide(t, YPUT, bytes(b14(num)) + bytes(q))
            if not r[2]:
                print(f"{s}: engine {e}, preset {num} edited, J-FAV {k + 1} stored")
                break
        else:
            raise SystemExit(f"{s}: no engine fits preset {num}")
    d = ajustes(t)
    i = len(d) - ROW1 + 1
    d[i] = 7 if d[i] != 7 else 5                           # (BEND of J-106, semitones)
    try:
        pon_ajustes(t, d)
        print("BEND of J-106:", d[i])
    except SystemExit as e:
        # (up to 0.8.7 an SMK-37 refuses its own settings: ed_bk_panel_valid has the FM-1's 14 buttons and 7 encoders)
        print("BEND of J-106 not set, the rest is:", e)
    time.sleep(3)


def sin_marca(t):
    f, mal = foto(t), 0
    print("now:", f["info"], "| BEND", f["bend"])
    for s, num, k in CASOS:
        p, j = f[f"{s} preset {num}"], f[f"{s} J-FAV {k + 1}"]
        bien = bool(p and j and j["name"] == "QA " + s and p["engine"] == j["engine"] and p["e"] == j["e"]
                    and p["v"][1:] == j["v"][1:] and p["v"][0] in (77, 78) and p["v"][0] != j["v"][0])
        mal += not bien
        print(f"{s}: preset {num} and J-FAV {k + 1} {'kept' if bien else 'NOT kept: %s / %s' % (p, j)}")
    print("settings:", bytes(ajustes(t)).hex())
    print("RESULT:", "all kept" if not mal else f"{mal} differences")
    return mal


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--poner")
    a.add_argument("--comprobar")
    a.add_argument("--sin-marca", action="store_true")
    a.add_argument("--port")
    o = a.parse_args()
    if bool(o.poner) + bool(o.comprobar) + o.sin_marca != 1:
        a.error("--poner, --comprobar or --sin-marca")
    t, mal = FM1Target(o.port), 0
    try:
        if o.sin_marca:
            mal = sin_marca(t)
        elif o.poner:
            poner(t)
            f = foto(t)
            if any(v is None for v in f.values()):
                raise SystemExit("something is not stored: %s" % [k for k, v in f.items() if v is None])
            Path(o.poner).write_text(json.dumps(f, indent=1))
            print("before:", f["info"], "| BEND", f["bend"], "|", {k: v["name"] for k, v in f.items() if "J-" in k})
        else:
            x, f = json.loads(Path(o.comprobar).read_text()), foto(t)
            print("before:", x["info"], "\nnow:   ", f["info"])
            for k in x:
                if k == "info":
                    continue
                u, v = x[k], f[k]
                if isinstance(u, dict) and v:              # (the parameters a version adds come before P_E0, after the old ones)
                    v = dict(v, v=v["v"][:len(u["v"])], e=v["e"][:len(u["e"])])
                mal += u != v
                print(f"{k}: {'kept' if u == v else 'CHANGED %s -> %s' % (u, v)}")
            print("RESULT:", "all kept" if not mal else f"{mal} differences")
    except TargetError as e:
        raise SystemExit(str(e))
    finally:
        t.close()
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
