#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.5: a language pack (firmware/src/lnp_lang.h says the format) from the catalogue and a translation.

  lang_pack.py es [-o es.lnplang] [--unit fm1|smk]     builds, prints its size and what does not fit
  lang_pack.py --check                                  every lang/xx.tsv

lang/catalog.tsv: the English text (%d a number, %s a name, %t another text of the table; "TEXT@ctx" a second meaning),
the pixels it has on the FM-1 / SMK-37 ("-": not one of theirs), where it shows.
lang/xx.tsv: the same English text, its translation: %1 %2 .. the arguments in the English order, {SAVE} {KNOB 2} the
control as printed on the unit, variants from long to short after " | " (each unit takes the first that fits)."""
import argparse
import re
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LANG = ROOT / "lang"
FONTS = ROOT / "assets" / "fonts"
BTN = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"]
MAX = 0x8000


def fnv(bs):
    h = 2166136261
    for b in bs:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def key_bytes(en):
    """the bytes lnp_lang.h lng_id hashes: %d and digits one 0x01, a last %s / %t the '*'"""
    en = en.strip(" ")
    m = re.match(r"^(.* )%[st]$", en, re.S)
    star = bool(m)
    if star:
        en = m.group(1)
    if "%s" in en or "%t" in en:
        return None                                     # (only at the end: the device cannot find it elsewhere)
    en = re.sub(r"%d|[0-9]+", "\x01", en)
    return en.encode("latin-1") + (b"*" if star else b"")


def bdf(path):
    lines = path.read_text(errors="replace").splitlines()
    w, h, _, fy = map(int, next(l for l in lines if l.startswith("FONTBOUNDINGBOX")).split()[1:5])
    out, i = {}, 0
    while i < len(lines):
        if lines[i].startswith("ENCODING"):
            code = int(lines[i].split()[1])
            while not lines[i].startswith("BBX"):
                i += 1
            bw, bh, bx, by = map(int, lines[i].split()[1:5])
            while not lines[i].startswith("BITMAP"):
                i += 1
            top, nb = h + fy - by - bh, (bw + 7) // 8 * 8
            rows = [0] * h
            for r in range(bh):
                v = int(lines[i + 1 + r], 16) >> (nb - bw)
                if 0 <= top + r < h:
                    rows[top + r] = v << max(0, w - bx - bw) if bx >= 0 else v >> -bx
            out[code] = (w, rows)
            i += bh
        i += 1
    return out


def tsv(path):
    rows = []
    for ln in path.read_text(encoding="utf-8").splitlines():
        if ln and not ln.startswith("#"):
            rows.append(ln.split("\t"))
    return rows


def build(name, code, pairs, wide=None):
    """pairs: [(english, translation)], one variant each. -> (bytes, notes)"""
    small, large = bdf(FONTS / "lnp-8x16.bdf"), bdf(FONTS / "lnp-16x32b.bdf")
    notes, chars = [], {}
    for _, t in pairs:
        for c in re.sub(r"\{[^}]*\}|%[0-9dst]", "", t):
            u = c.upper()
            if len(u) == 1 and ord(u) > 126:
                chars[u] = chars.get(u, 0) + 1
    font = wide or small
    cell = 16 if wide else 8
    lost = sorted(c for c in chars if ord(c) not in font)
    if lost:
        notes.append("no letter for " + "".join(lost))
    order = sorted((c for c in chars if ord(c) in font), key=lambda c: (cell == 16 or ord(c) not in large, c))
    idx = {c: i for i, c in enumerate(order)}
    nl = 0 if cell == 16 else sum(ord(c) in large for c in order)

    def enc(t):
        out, i, nth, nd = bytearray(), 0, 0, 0
        while i < len(t):
            m = re.match(r"\{([^}]*)\}", t[i:])
            if m:
                k = m.group(1)
                if re.fullmatch(r"KNOB [1-4]", k):
                    out.append(8 + int(k[5]) - 1)
                else:
                    out.append(0x10 + BTN.index(k))
                i += len(m.group(0))
                continue
            m = re.match(r"%([dst]|[1-9])", t[i:])
            if m:
                a = args[int(m.group(1)) - 1] if m.group(1).isdigit() else args[nth]
                nth += 1
                out.append(a)
                i += 2
                continue
            u = t[i].upper() if len(t[i].upper()) == 1 else t[i]
            if 32 <= ord(u) < 127:
                out.append(ord(u))
            elif u in idx:
                out += bytes((0x80 | idx[u] >> 7, 0x80 | idx[u] & 127))
            else:
                out.append(ord("?"))
            i += 1
        return bytes(out) + b"\0"

    ent, pool, at = {}, bytearray(), {}
    for en, t in pairs:
        kb = key_bytes(en)
        if kb is None:
            notes.append(f"not at the end, left out: {en}")
            continue
        args, nd = [], 0
        for a in re.findall(r"%[dst]|[0-9]+", en):
            if a in ("%s", "%t"):
                args.append(5 if a == "%s" else 6)
            else:
                nd += 1
                if a == "%d":
                    args.append(nd)
        k, e = fnv(kb), enc(t)
        if k in ent and ent[k][1] != e:
            notes.append(f"two translations of one key: {en!r} / {ent[k][0]!r}")
            continue
        ent[k] = (en, e)
    for k in sorted(ent, key=lambda k: -len(ent[k][1])):     # (the longest first: a text that ends another shares it)
        e = ent[k][1]
        j = pool.find(e)
        if j < 0:
            j = len(pool)
            pool += e
        at[k] = j
    keys = sorted(ent)
    o_at = 64 + 4 * len(keys)
    o_str = o_at + 2 * len(keys)
    if len(pool) % 2:
        pool += b"\0"
    o_gs = o_str + len(pool)
    gs = b"".join(b"".join(struct.pack(">H" if cell == 16 else ">B", r) for r in font[ord(c)][1]) for c in order)
    gl = b"".join(b"".join(struct.pack(">H", r) for r in large[ord(c)][1]) for c in order[:nl])
    body = struct.pack(f"<{len(keys)}I", *keys) + struct.pack(f"<{len(keys)}H", *(at[k] for k in keys)) + bytes(pool) + gs + gl
    ln = 64 + len(body)
    head = struct.pack("<IHHIIHHHH4s12sIIIIII", 0x474E4C4C, 1, 64, ln, zlib.crc32(body), len(keys), len(order), nl, cell,
                       code.encode(), name.encode()[:11], o_at, o_str, o_gs, o_gs + len(gs), 0, 0)
    size = {"texts": len(keys), "index": 6 * len(keys), "strings": len(pool), "letters": len(order), "letters_B": len(gs) + len(gl),
            "total": ln}
    return head + body, notes, size


if __name__ == "__main__":
    pass
