#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Look at a flash dump taken after an update was cut, and say what state it was left in.

  python3 tools/smk_cut_check.py DUMP.bin [--board smk37|fm1] [--pkg A.fwsc --pkg B.fwsc ...]

It only reads files. It reports:
  - the update record (UPDATA_PARM) where ota.c writes it (SMK 0xBFF00, FM-1 0xE4F00), and any other valid
    record at a 4 KiB boundary - 256 anywhere in the flash;
  - the update loader staged by ota.c (SMK 0xBB000, FM-1 0xE0000): its JLFS head and the FELUCCA-LOADER-1 mark;
  - with --pkg: for each 4 KiB sector of the app area, which package it already equals (how far the loader got).
"""
import argparse
import struct
import sys

BOARDS = {  # app area, staging area, record
    "smk37": (0x4000, 0x9D000, 0xBB000, 0xBFF00),
    "fm1": (0x4000, 0x93000, 0xE0000, 0xE4F00),
}


def _table():
    t = []
    for i in range(256):
        c = i << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else (c << 1)
        t.append(c & 0xFFFF)
    return t


_T = _table()


def crc16(data, crc=0):
    for b in data:
        crc = ((crc << 8) & 0xFFFF) ^ _T[((crc >> 8) ^ b) & 0xFF]
    return crc


def enc(buf, key=0xFFFF):
    out = bytearray(buf)
    for i in range(len(out)):
        out[i] ^= key & 0xFF
        key = ((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xFFFF
    return out


def record(d, off):
    """the update record at off: None if not a valid one, else (identity, loader address)"""
    r = d[off:off + 80]
    if len(r) < 80 or struct.unpack_from("<H", r, 6)[0] != 0x5441:
        return None
    c = struct.unpack_from("<H", r, 0)[0]
    if not c or c != crc16(r[2:80]):
        return None
    ident = bytes(r[8:40]).split(b"\0")[0].decode("latin-1")
    return ident, struct.unpack_from("<I", r, 72)[0]


def flash_bin(path):
    """flash.bin out of a .fwsc (fm1pkg_make.ufw): the logical image, its UFW header and entry list"""
    raw = open(path, "rb").read()
    logical = b"".join(raw[i * 0x30:i * 0x30 + 0x2F] for i in range(20)) + raw[20 * 0x30:]
    hdr = enc(logical[0:0x40])
    n = struct.unpack_from("<H", hdr, 8)[0]
    for i in range(n):
        e = enc(logical[0x40 + i * 0x50:0x40 + (i + 1) * 0x50])
        typ, _, _, _, off, size = struct.unpack_from("<HHHHII", e, 0)
        if typ == 0:
            return logical[off:off + size]
    raise SystemExit(f"{path}: no flash.bin in it")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dump")
    ap.add_argument("--board", default="smk37", choices=sorted(BOARDS))
    ap.add_argument("--pkg", action="append", default=[], help="a .fwsc the app area may hold (old or new)")
    a = ap.parse_args()
    d = open(a.dump, "rb").read()
    lo, hi, stage, rec = BOARDS[a.board]
    print(f"dump {a.dump}: {len(d)} B, board {a.board}")

    r = record(d, rec)
    print(f"record 0x{rec:05X}: " + (f"VALID, identity {r[0]!r}, loader at 0x{r[1]:X}" if r else
                                     "none (erased)" if d[rec:rec + 80] == b"\xff" * 80 else "present but INVALID"))
    others = [(s - 0x100, record(d, s - 0x100)) for s in range(0x2000, len(d) + 1, 0x1000) if s - 0x100 != rec]
    others = [(o, x) for o, x in others if x]
    for o, x in others:
        print(f"  another valid record at 0x{o:05X}: identity {x[0]!r}, loader at 0x{x[1]:X}")

    h = d[stage:stage + 32]
    mark = d.find(b"FELUCCA-LOADER-1", stage, stage + 0x200)
    if h == b"\xff" * 32 and d[stage + 32:stage + 0x200] == b"\xff" * (0x200 - 32):
        print(f"staged loader 0x{stage:05X}: none (erased)")
    else:
        hd = h                                           # (ota.c ota_stage_head writes it plain, not ENC)
        name = bytes(hd[16:32]).split(b"\0")[0].decode("latin-1", "replace")
        ok = struct.unpack_from("<H", hd, 0)[0] == crc16(hd[2:32]) and struct.unpack_from("<I", hd, 4)[0] == stage
        print(f"staged loader 0x{stage:05X}: head {'valid' if ok else 'NOT valid'} ({name!r}), "
              f"{'our loader (FELUCCA-LOADER-1)' if mark >= 0 else 'no FELUCCA-LOADER-1 mark: the official loader, or damaged'}")

    if a.pkg:
        fbs = [(p, flash_bin(p)) for p in a.pkg]
        counts, runs, last = {}, [], None
        for s in range(lo, hi, 0x1000):
            cur = d[s:s + 0x1000]
            eq = tuple(i for i, (_, f) in enumerate(fbs) if f[s:s + 0x1000] == cur)
            key = "+".join(str(i + 1) for i in eq) if eq else "none"
            counts[key] = counts.get(key, 0) + 1
            if key != last:
                runs.append([s, s, key])
                last = key
            runs[-1][1] = s + 0x1000
        for i, (p, f) in enumerate(fbs):
            print(f"package {i + 1}: {p} (flash.bin {len(f)} B)")
        print(f"app area 0x{lo:X}-0x{hi:X}, {(hi - lo) // 0x1000} sectors; equal to: " +
              ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
        for s, e, k in runs:
            print(f"  0x{s:05X}-0x{e:05X}  {k}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
