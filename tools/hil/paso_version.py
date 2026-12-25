#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""An update keeps what the user stored: a language, a USER sound, a song and a GLO setting are put in the unit, the new
version is installed (tools/fm1_install.py, apart), and they are read again.

  paso_version.py --poner  marca.json --idioma es.lnplang    WRITES in the unit: song bank 1's first name, USER 42, TUNE,
                                                             the language. What it had there is not kept
  paso_version.py --comprobar marca.json                     only reads; exit code 1 if anything differs
  paso_version.py --limpiar [marca.json]                     after it: TUNE to 0 (the takes' pitch), English again and,
                                                             with the file, what was loaded before (object 0): --poner's
                                                             song has next to no drums, and every load measured after it
                                                             would come out low
  ... --emulador FILE.wasm [--nor-de FILE] [--nor-a FILE]    the same in the emulator, its flash read from / left in a file
"""
import argparse
import base64
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import lnp_proto as P  # noqa: E402
from targets import EmuTarget, FM1Target  # noqa: E402

LANG = 102                                                 # editor_lang.c ED_LANG
UBANK, GLO, SONGS = 52, 98, 41                             # lnp_bk.c
UP_MAGIC, UP_REC, UP_N = b"UPB3", 90, 42
RESTO = {0, 1}                                             # (0 the working state, 1 the settings: each boot may write them)


def lang(t, sub, args=b"", timeout=3.0):
    f = t.sysex(P.frame(LANG, bytes([sub]) + args), LANG, timeout, match=lambda g: g[5] == sub)
    if not f:
        raise SystemExit(f"language: no reply to {sub}")
    return bytes(f)[6:-1]


def lang_info(t):
    a = lang(t, 0)
    return {"estado": a[0], "elegido": a[1], "resto": a[8:].hex()}


def lang_put(t, pack):
    def ok(rc, what):
        if rc:
            raise SystemExit(f"language: {what} rc {rc}")
    ok(lang(t, 1)[0], "BEGIN")
    for off in range(256, len(pack), 256):
        r = lang(t, 2, P.u35(off)[:3] + P.pack7(pack[off:off + 256]))
        ok(r[3], f"WRITE {off}")
    ok(lang(t, 3, P.pack7(pack[:256]))[0], "END")


def objetos(t):
    rc, items = t.bk_list()
    if rc or not items:
        raise SystemExit(f"BK_LIST rc {rc}")
    return {i["id"]: i for i in items}


def poner(t, o):
    it = objetos(t)

    def escribe(obj, data):
        rc = t.bk_write(obj, bytes(data))
        if rc:
            raise SystemExit(f"object {obj}: rc {rc} (3: it is playing, 6: SHOW)")
        print(f"object {obj}: {len(data)} B written")
    if not it.get(SONGS, {}).get("len"):
        raise SystemExit("object 41: no song bank stored")
    vivo = bytes(t.bk_read(it[0]))                         # (what is loaded: the song bank's PUT loads its song)
    b = bytearray(t.bk_read(it[SONGS]))
    at = next((i for i in range(len(b) - 4) if all(65 <= c <= 90 for c in b[i:i + 3])), None)
    if at is None:
        raise SystemExit("object 41: no song name found")
    b[at:at + 3] = b"QA" + (b"Z" if b[at + 2] != 90 else b"Y")
    escribe(SONGS, b)
    b = bytearray(t.bk_read(it[UBANK])) if it[UBANK]["len"] else bytearray(UP_MAGIC + bytes(UP_REC * UP_N))
    k = 4 + (UP_N - 1) * UP_REC                             # (the bank's last: USER 42)
    b[k:k + UP_REC] = bytes([0xA5, 3, 0, 72]) + b"PRUEBA PASO\0" + bytes([4, 0]) + bytes([100]) + bytes(71)
    escribe(UBANK, b)
    b = bytearray(t.bk_read(objetos(t)[GLO]))               # (listed again: the song bank's PUT loads the song)
    b[6] = 3 if b[6] != 3 else 5                           # TUNE
    b[7] = 0
    escribe(GLO, b)
    lang_put(t, Path(o.idioma).read_bytes())
    t.wait(4000)                                           # (the settings' own save)
    return vivo


def limpiar(t, vivo=None):
    r0 = t.bk_write(0, vivo) if vivo else 0
    if vivo:
        t.wait(2000)
        print("what was loaded before:", "back" if not r0 else f"NOT back, rc {r0}")
    b = bytearray(t.bk_read(objetos(t)[GLO]))
    b[6] = b[7] = 0
    rc = t.bk_write(GLO, bytes(b)) or lang(t, 4)[0]
    t.wait(4000)
    b = t.bk_read(objetos(t)[GLO])
    print("TUNE", b[6], "| language", lang_info(t), "| rc", rc)
    return 1 if r0 or rc or b[6] or b[7] else 0


def foto(t):
    it = objetos(t)
    return {"version": t.info()["text"], "idioma": lang_info(t),
            "tune": t.bk_read(it[GLO]).hex(),
            "usuario": t.bk_read(it[UBANK])[-UP_REC:].hex(),
            "objetos": {str(i): [v["len"], v["crc"]] for i, v in it.items() if i not in RESTO}}


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--poner")
    a.add_argument("--comprobar")
    a.add_argument("--limpiar", nargs="?", const=True)
    a.add_argument("--idioma")
    a.add_argument("--port")
    a.add_argument("--emulador")
    a.add_argument("--nor-de")
    a.add_argument("--nor-a")
    o = a.parse_args()
    if bool(o.poner) + bool(o.comprobar) + bool(o.limpiar) != 1 or (o.poner and not o.idioma):
        a.error("--poner with --idioma, or --comprobar, or --limpiar")
    nor = Path(o.nor_de).read_text() if o.nor_de else None
    t = EmuTarget(o.emulador, nor=nor) if o.emulador else FM1Target(o.port)
    mal = 0
    try:
        if o.limpiar:
            mal = limpiar(t, None if o.limpiar is True else base64.b64decode(json.loads(Path(o.limpiar).read_text())["vivo"]))
        elif o.poner:
            vivo = poner(t, o)
            f = dict(foto(t), vivo=base64.b64encode(vivo).decode())
            if f["idioma"]["estado"] != 1 or f["idioma"]["elegido"] != 1:
                raise SystemExit(f"the language is not in: {f['idioma']}")
            Path(o.poner).write_text(json.dumps(f, indent=1))
            print("before:", f["version"], "| language", f["idioma"], "| GLO", f["tune"])
        else:
            antes, f = json.loads(Path(o.comprobar).read_text()), foto(t)
            print("before:", antes["version"], "\nnow:   ", f["version"])
            for k, name in (("idioma", "language"), ("tune", "GLO"), ("usuario", "USER 42")):
                same = antes[k] == f[k]
                mal += not same
                print(f"{name}: {'kept' if same else 'CHANGED ' + str(antes[k]) + ' -> ' + str(f[k])}")
            for i, v in antes["objetos"].items():
                if f["objetos"].get(i) != v:
                    mal += 1
                    print(f"object {i}: CHANGED {v} -> {f['objetos'].get(i)}")
            print(f"songs and the rest: {len(antes['objetos'])} objects compared")
            print("RESULT:", "all kept" if not mal else f"{mal} differences")
        if o.nor_a:
            Path(o.nor_a).write_text(t.nor())
    finally:
        t.close()
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
