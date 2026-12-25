#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.5: the unit's language (GLO > LANGUAGE) over USB-MIDI, without the web editor.

  fm1_lang_upload.py info                    what the unit has: code, length, CRC, chosen or not
  fm1_lang_upload.py load FILE.lnplang       sends it; the one there is replaced (tools/lang_pack.py makes the file)
      --stop-at PERCENT                      stops there and says so: to cut the power in the middle (tests)
      --force                                sends a file whose CRC is wrong too: the unit must refuse it (tests)
  fm1_lang_upload.py erase                   none: English only

It writes to the unit's flash: only with the playing stopped and outside SHOW (the unit refuses otherwise). After load,
the length and the CRC read back are compared with the file's. Protocol: web/editor/PROTOCOL.txt 11 (cmd 102).
Needs mido (and a backend such as python-rtmidi).
"""
import argparse
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from fm1_sample_upload import Link, pack7  # noqa: E402

CMD = 102
RC = {1: "not a request", 2: "the erase failed", 3: "playing: stop it first", 4: "the write failed",
      5: "out of order", 6: "in SHOW: leave it first", 7: "the CRC is wrong", 8: "not a language file it reads"}
STATE = {0: "none", 1: "good", 2: "DAMAGED"}


def n7(b):
    return sum(v << (7 * i) for i, v in enumerate(b))


def to7(v, n):
    return [v >> (7 * i) & 127 for i in range(n)]


def info(link):
    r = link.req(CMD, [0])
    d = {"state": r[1], "chosen": r[2], "room": r[3] * 1024, "texts": n7(r[4:9])}
    if r[1] == 1:
        e = r.index(0, 9)
        d["code"] = bytes(r[9:e]).decode()
        d["len"], d["crc"], d["made_for"] = n7(r[e + 1:e + 4]), n7(r[e + 4:e + 9]), n7(r[e + 9:e + 14])
    return d


def show(d):
    print(f"language: {STATE.get(d['state'], d['state'])}, {'chosen' if d['chosen'] else 'English shown'}; "
          f"room {d['room']} B, the firmware's texts {d['texts']:08X}")
    if d["state"] == 1:
        print(f"  {d['code']}: {d['len']} B, CRC {d['crc']:08X}, made for the texts {d['made_for']:08X}"
              + ("" if d["made_for"] == d["texts"] else " (another version's: some text stays English)"))


def check(rc, what):
    if rc:
        sys.exit(f"{what}: refused, rc {rc} ({RC.get(rc, '?')})")


def load(link, b, stop):
    check(link.req(CMD, [1], 5)[1], "BEGIN")
    for off in range(256, len(b), 256):
        if stop is not None and off * 100 >= stop * len(b):
            print(f"stopped at {off} of {len(b)} B, no END sent: the unit has no language now")
            return False
        check(link.req(CMD, [2] + to7(off, 3) + pack7(b[off:off + 256]), 5)[4], f"WRITE {off}")
    check(link.req(CMD, [3] + pack7(b[:256]), 5)[1], "END")
    return True


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", choices=("info", "load", "erase"))
    ap.add_argument("file", nargs="?", type=Path)
    ap.add_argument("--stop-at", type=float)
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args()
    b = b""
    if a.cmd == "load":
        if not a.file:
            ap.error("load needs a file")
        b = a.file.read_bytes()
        if len(b) < 256 or b[:4] != b"LLNG":
            sys.exit(f"{a.file}: not a language file")
        n, crc = struct.unpack_from("<II", b, 8)
        if (n != len(b) or crc != zlib.crc32(b[64:])) and not a.force:
            sys.exit(f"{a.file}: damaged (its length or its CRC)")
    link = Link()
    try:
        d = info(link)
    except TimeoutError:
        sys.exit("no answer to cmd 102: this firmware has no loadable language (2.5 and later)")
    if a.cmd == "erase":
        check(link.req(CMD, [4], 5)[1], "erase")
        d = info(link)
    elif a.cmd == "load":
        if len(b) > d["room"]:
            sys.exit(f"{a.file}: {len(b)} B, the unit has room for {d['room']}")
        if not load(link, b, a.stop_at):
            return
        d = info(link)
        if (d.get("len"), d.get("crc")) != struct.unpack_from("<II", b, 8):
            show(d)
            sys.exit("read back: not what was sent")
    show(d)


if __name__ == "__main__":
    main()
