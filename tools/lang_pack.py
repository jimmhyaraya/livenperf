#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.5: a language pack (firmware/src/lnp_lang.h says the format) from the catalogue and a translation.

  lang_pack.py es [-o es.lnplang] [--unit fm1|smk|both]   builds it, prints its size and what to look at
  lang_pack.py --check [--unit ...]                       every lang/fm1/xx.tsv; nothing written

One pack serves both units (both: the narrower of the two for each text). Exit code 1 on an error.
lang/fm1/catalog.tsv: English text, px, units, context (its header says the rest). A text added or changed there:
--check says the new LNG_CAT for lnp_lang.h, and the firmware's texts it does not have yet (lang/fm1/not_texts.txt: those
left out on purpose: names, buttons, English words, texts never on the screen).
lang/fm1/xx.tsv: first line "#! es ESPAÑOL" (code, the language's own name); then English text, translation: %1 %2 ..
the arguments in the English order, {SAVE} {KNOB 2} the control as printed on the unit, variants from long to short
between " | " (the first that fits is the one in the pack); "=": it stays in English.
lang/xx.tsv, where it is there: the TRAWUN's translation of the same language (tools/gen_i18n.py). A text without a row
in lang/fm1/xx.tsv takes its variant from there, if one fits: one list for both, here only what these screens need."""
import argparse
import re
import struct
import sys
import unicodedata
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LANG = ROOT / "lang" / "fm1"
SHARED = ROOT / "lang"
KNOWN = LANG / "not_texts.txt"
SRC = ROOT / "firmware" / "src" / "lnp_lang.h"
FONTS = ROOT / "assets" / "fonts"
BTN = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"]
MAX = 0x8000
MAXTEXT = 95                                            # lnp_lang.h LNG_BUF, its 0 left out
WBTN = {"HOME": 5, "GLO": 5, "SEL": 5, "ENV": 5, "LFO": 8, "PLAY": 8, "REC": 7, "OCT-": 7, "OCT+": 7}   # letters, the
#                                                         longest name a unit prints (the others 4, KNOB n 6)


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


def build(name, code, pairs, wide=None, cat=0):
    """pairs: [(english, translation)], one variant each. -> (bytes, notes, sizes); a note that starts "error:" is one"""
    small, large = bdf(FONTS / "lnp-8x16.bdf"), bdf(FONTS / "lnp-16x32b.bdf")
    notes, chars = [], {}
    font = wide or small
    cell = 16 if wide else 8
    pairs = [(en, unicodedata.normalize("NFC", t)) for en, t in pairs]
    name = unicodedata.normalize("NFC", name)
    for t in [name] + [t for _, t in pairs]:
        for c in re.sub(r"\{[^}]*\}|%[0-9dst]", "", t):
            u = c.upper()
            if len(u) == 1 and ord(u) > 126:
                chars[u] = chars.get(u, 0) + 1
    plain = {}                                          # (a letter the font lacks: the same without its accent)
    for c in sorted(c for c in chars if ord(c) not in font):
        b = "".join(x for x in unicodedata.normalize("NFKD", c) if not unicodedata.combining(x)).upper()
        if b and all(32 <= ord(x) < 127 or ord(x) in font for x in b):
            plain[c] = b
            chars.update((x, 1) for x in b if ord(x) > 126 and x not in chars)
    if plain:
        notes.append("without their accent, not in the font: " + " ".join(f"{c}={b}" for c, b in plain.items()))
    lost = sorted(c for c in chars if ord(c) not in font and c not in plain)
    if lost:
        notes.append("error: no letter in the font for " + " ".join(lost))
    order = sorted((c for c in chars if ord(c) in font), key=lambda c: (cell == 16 or ord(c) not in large, c))
    idx = {c: i for i, c in enumerate(order)}
    nl = 0 if cell == 16 else sum(ord(c) in large for c in order)

    def enc(t, args=()):
        t = "".join(plain.get(c.upper(), c) for c in t)
        out, i, nth = bytearray(), 0, 0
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
            notes.append(f"error: %s / %t only at the end, left out: {en}")
            continue
        args, nd = [], 0
        for a in re.findall(r"%[dst]|[0-9]+", en):
            if a in ("%s", "%t"):
                args.append(5 if a == "%s" else 6)
            else:
                nd += 1
                if a == "%d":
                    args.append(nd)
        k, e = fnv(kb), enc(t, args)
        if k in ent and ent[k][1] != e:
            notes.append(f"error: two translations of one key: {en!r} / {ent[k][0]!r}")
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
    if ln > MAX:
        notes.append(f"error: {ln} bytes, {MAX} at most")
    nm = enc(name)
    if len(nm) > 16:
        notes.append(f"error: the language's name is too long: {name}")
    head = struct.pack("<IHHIIHHHH4s16sIIIII", 0x474E4C4C, 1, 64, ln, zlib.crc32(body), len(keys), len(order), nl, cell,
                       code.encode(), nm[:15], o_at, o_str, o_gs, o_gs + len(gs), cat)
    size = {"texts": len(keys), "index": 6 * len(keys), "strings": len(pool), "letters": len(order), "letters_B": len(gs) + len(gl),
            "total": ln}
    return head + body, notes, size


def catalog():
    """{english: (px, units, context, the digits of each %d, a name's letters)}, errors"""
    cat, err, keys = {}, [], {}
    for r in tsv(LANG / "catalog.tsv"):
        if len(r) != 4 or not r[1].isdigit() or r[2] not in ("fm1", "smk", "both"):
            err.append(f"catalog.tsv: not key, px, units, context: {r[0]!r}")
            continue
        en, px, units, ctx = r
        kb = key_bytes(en)
        if kb is None:
            err.append(f"catalog.tsv: %s / %t only at the end, after a space: {en!r}")
        elif not any(b >= 0x41 for b in kb):
            err.append(f"catalog.tsv: no letter, never looked up: {en!r}")
        elif len(re.findall(r"%d", en)) > 4:
            err.append(f"catalog.tsv: more than 4 numbers: {en!r}")
        elif fnv(kb) in keys:
            err.append(f"catalog.tsv: {en!r} and {keys[fnv(kb)]!r}: one key")
        else:
            keys[fnv(kb)] = en
        n, s = re.search(r"\bn=([\d,]+)", ctx), re.search(r"\bs=(\d+)", ctx)
        cat[en] = (int(px), units, ctx, [int(x) for x in n.group(1).split(",")] if n else [], int(s.group(1)) if s else 12)
    return cat, err


def cat_id(cat):
    """lnp_lang.h LNG_CAT: the texts, in any order"""
    return zlib.crc32("\n".join(sorted(cat)).encode())


def fits(t, en, unit_row):
    """t's first variant that fits (written as lang/xx.tsv has it: %d %s in order too), None"""
    px, _, _, dig, ns = unit_row
    for v in (x.strip() for x in t.split(" | ")):
        i = iter(range(1, 9))
        if not re.search(r"%[1-9]", v):
            v = re.sub(r"%[dst]", lambda m: f"%{next(i)}", v)
        try:
            if width(v, en, dig, ns)[0] <= px:
                return v
        except ValueError:
            pass
    return None


def width(t, en, dig, ns):
    """t's px with its longest arguments and button names; ValueError: a placeholder that is not right"""
    args = re.findall(r"%[dst]", en)
    nd, w = 0, []
    for a in args:
        w.append((dig[nd] if nd < len(dig) else 2) if a == "%d" else ns)
        nd += a == "%d"
    px, used = 0, []
    for m in re.finditer(r"\{([^}]*)\}|%([1-9])|(.)", t, re.S):
        b, a, c = m.groups()
        if b is not None:
            if b not in BTN and not re.fullmatch(r"KNOB [1-4]", b):
                raise ValueError(f"no control {{{b}}}")
            px += 8 * (6 if b[:4] == "KNOB" else WBTN.get(b, 4))
        elif a:
            if int(a) > len(args):
                raise ValueError(f"%{a}: the English has {len(args)}")
            used.append(int(a))
            px += 8 * w[int(a) - 1]
        elif c in "{}" or (c == "%" and re.match(r"[dst]", t[m.end():])):
            raise ValueError(f"{c!r} alone")
        elif not unicodedata.combining(c):
            px += 16 if unicodedata.east_asian_width(c) in "WF" else 8
    if len(set(used)) != len(used):
        raise ValueError("an argument twice")
    return px, sorted(set(range(1, len(args) + 1)) - set(used))


def load(code, cat, unit):
    """lang/fm1/<code>.tsv -> name, pairs (the variant that fits), errors, notes"""
    path, err, notes, pairs, seen = LANG / f"{code}.tsv", [], [], [], set()
    if not path.exists():
        return code, [], [f"no {path}"], []
    m = re.match(r"#!\s*(\S+)\s+(.+)", path.read_text(encoding="utf-8").splitlines()[0])
    if not m or m.group(1) != code or len(code.encode()) > 3:
        err.append(f'its first line is not "#! {code} NAME"')
    load.name = name = m.group(2).strip() if m else code
    for r in tsv(path):
        if len(r) != 2 or not r[1].strip():
            err.append(f"not key, translation: {r[0]!r}")
            continue
        en, t = r
        if en not in cat:
            err.append(f"not in the catalogue: {en!r}")
            continue
        if en in seen:
            err.append(f"twice: {en!r}")
            continue
        seen.add(en)
        if t.strip() == "=":
            continue
        px, units, _, dig, ns = cat[en]
        if unit != "both" and units not in (unit, "both"):
            continue
        best, got = None, []
        for v in (x.strip() for x in t.split(" | ")):
            try:
                w, miss = width(v, en, dig, ns)
            except ValueError as e:
                err.append(f"{en!r}: {e}: {v!r}")
                continue
            got.append(w)
            if w <= px and best is None:
                best = v
                if miss:
                    notes.append(f"{en!r}: does not say %{miss[0]}: {v!r}")
        if best is None:
            err.append(f"{en!r}: does not fit {px} px (its shortest {min(got)}): {t!r}" if got else f"{en!r}: no variant")
            continue
        n = len(best.encode()) + 12 * len(re.findall(r"%[1-9]", best))
        if n > MAXTEXT:
            err.append(f"{en!r}: {n} bytes drawn, {MAXTEXT} at most")
        pairs.append((en, best))
    n = 0
    for r in tsv(SHARED / f"{code}.tsv") if (SHARED / f"{code}.tsv").exists() else []:
        if len(r) > 1 and r[0] in cat and r[0] not in seen and (unit == "both" or cat[r[0]][1] in (unit, "both")):
            v = fits(r[1], r[0], cat[r[0]])
            if v:
                pairs.append((r[0], v))
                n += 1
            else:
                notes.append(f"{r[0]!r}: lang/{code}.tsv has none that fits: {r[1]!r}")
    if n:
        notes.append(f"{n} texts from lang/{code}.tsv")
    return name, pairs, err, notes


def expect(path, pairs):
    """English, the FM-1's, the SMK-37's; a letter as <hi lo>, its number in the pack (build's order)"""
    large = bdf(FONTS / "lnp-16x32b.bdf")
    ls = {c for _, t in pairs for c in re.sub(r"\{[^}]*\}", "", t).upper() if ord(c) > 126} | {
        c for c in load.name.upper() if ord(c) > 126}
    idx = {c: i for i, c in enumerate(sorted(ls, key=lambda c: (ord(c) not in large, c)))}
    prt = {"HOME": "PATCH", "SAVE": "PARA", "EDIT": "BT", "GLO": "GLOBE", "SEL": "SCALE", "ENV": "CHORD", "LFO": "NOTE REP",
           "PLAY": "SEQ PLAY", "REC": "SEQ REC", "OCT-": "OCTAVE-", "OCT+": "OCTAVE+"}
    key = {fnv(key_bytes(en)): en for en, _ in pairs}
    out = []
    for en, t in pairs:
        args, n = [], 10

        def arg(m):
            nonlocal n
            n += 1
            args.append(str(n) if m.group(0) == "%d" else "ZQX" if m.group(0) == "%s" else "ZQ XY")
            return args[-1]

        e = re.sub(r"%[dst]", arg, en)
        if fnv(key_bytes(e)) in key and key[fnv(key_bytes(e))] != en:
            continue
        r = []
        for smk in (0, 1):
            b = lambda m: ("K" + str(int(m.group(1)[5]) + 4) if smk else m.group(1)) if m.group(1)[:4] == "KNOB" else \
                prt.get(m.group(1), m.group(1)) if smk else m.group(1)
            v = re.sub(r"%([1-9])", lambda m: args[int(m.group(1)) - 1], t)
            v = re.sub(r"\{([^}]*)\}", b, v).upper()
            r.append("".join(f"<{0x80 | idx[c] >> 7:02X}{0x80 | idx[c] & 127:02X}>" if c in idx else c for c in v))
        out.append("\t".join([e] + r))
    path.write_text("\n".join(out) + "\n")


def unlisted(cat):
    """the firmware's texts in capitals (3 letters or more) that are not in the catalogue, nor a part of one of its texts
    ("BANK PLAYS " of "BANK PLAYS %s"), nor in lang/fm1/not_texts.txt: {text: file:line}"""
    keys = {fnv(key_bytes(k)) for k in cat if key_bytes(k)}
    parts = "\n".join(re.sub("%d|[0-9]+", "0", k) for k in cat)
    known = set(KNOWN.read_text(encoding="utf-8").splitlines()) if KNOWN.exists() else set()
    out = {}
    for f in sorted((ROOT / "firmware" / "src").glob("*.[ch]")):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), f.read_text(errors="replace"), flags=re.S)
        for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', s):
            x = m[1]
            if re.search(r"[a-z\\]", x) or len(re.findall("[A-Z]", x)) < 3 or x in known or x in out or fnv(key_bytes(x)) in keys:
                continue
            if x != x.strip() and re.sub("[0-9]+", "0", x.strip()) in parts:
                continue
            out[x] = f"{f.name}:{s.count(chr(10), 0, m.start()) + 1}"
    return out


def main():
    ap = argparse.ArgumentParser(description="LIVEnPERF language packs: lang/fm1/catalog.tsv + lang/fm1/xx.tsv")
    ap.add_argument("code", nargs="?", help="the language: es")
    ap.add_argument("-o", "--out", type=Path, help="the pack (default: <code>.lnplang here)")
    ap.add_argument("--unit", choices=("fm1", "smk", "both"), default="both")
    ap.add_argument("--expect", type=Path, help="write each text with its arguments set and what the FM-1 and the SMK-37 "
                    "must draw (tests/lnp_lang_test.c)")
    ap.add_argument("--check", action="store_true", help="every lang/fm1/xx.tsv (or the one named), nothing written")
    a = ap.parse_args()
    if not a.code and not a.check:
        ap.error("a language, or --check")
    cat, bad = catalog()
    for e in bad:
        print("error:", e)
    want, has = cat_id(cat), int(re.search(r"#define LNG_CAT 0x([0-9A-Fa-f]+)u", SRC.read_text()).group(1), 16)
    if want != has:
        bad.append("cat")
        print(f"error: lnp_lang.h: #define LNG_CAT 0x{want:08X}u (it has 0x{has:08X})")
    if a.check:
        for x, at in unlisted(cat).items():
            print(f"note: {at}: {x!r} is not in the catalogue: it stays in English (add it, or to not_texts.txt)")
    codes = [a.code] if a.code else sorted(p.stem for p in LANG.glob("*.tsv") if p.stem != "catalog")
    for code in codes:
        name, pairs, err, notes = load(code, cat, a.unit)
        pack, more, size = build(name, code, pairs, cat=want) if pairs else (b"", [], {"total": 0})
        err += [n[7:] for n in more if n.startswith("error: ")]
        notes += [n for n in more if not n.startswith("error: ")]
        for e in err:
            print(f"error: {code}: {e}")
        for n in notes:
            print(f"note: {code}: {n}")
        bad += err
        of = sum(a.unit == "both" or c[1] in (a.unit, "both") for c in cat.values())
        print(f"{code} {name}: {len(pairs)} of {of} texts, {size['total']} of {MAX} bytes",
              " ".join(f"{k}={v}" for k, v in size.items() if k not in ("total", "texts")))
        if not a.check and not bad:
            out = a.out or Path(f"{code}.lnplang")
            out.write_bytes(pack)
            if a.expect:
                expect(a.expect, pairs)
            print(out)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
