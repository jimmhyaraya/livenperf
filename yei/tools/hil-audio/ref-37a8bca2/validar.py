#!/usr/bin/env python3
"""Valida la referencia hecha en otra maquina.
  validar.py ref CARPETA_REF ref.sha256 huella.json     los 244 .s16: bit a bit; el que no, por su huella
  validar.py gen CARPETA_GEN gen.sha256                 las cabeceras del sonido
  validar.py huella CARPETA_REF huella.json             (QA) escribe la huella
Huella: nivel RMS en dBFS de cada canal en tramos de 100 ms, en decimas de dB. Tolerancia cuando un .s16 no es identico:
mismo largo y todo tramo por encima de -60 dBFS a no mas de 0,5 dB (el analizador marca desde 9 dB).
Solo la huella necesita numpy (el mismo que pide analiza_audio.py). Sale con 1 si algo no vale."""
import hashlib
import json
import os
import re
import sys

TRAMO, PISO, TOL = 4410, -600, 5          # muestras; decimas de dBFS; decimas de dB


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def huella(p):
    import numpy as np
    x = np.fromfile(p, "<i2").reshape(-1, 2) / 32768.0
    m = len(x) // TRAMO
    e = np.sqrt((x[:m * TRAMO].reshape(m, TRAMO, 2) ** 2).mean(1))
    return {"n": len(x), "db": [int(v) for v in np.round(200 * np.log10(np.maximum(e, 1e-5))).astype(int).ravel()]}


def lista(p):
    with open(p) as f:
        return [(l.split()[1], l.split()[0]) for l in f if l.strip()]


def main(a):
    if len(a) == 3 and a[0] == "huella":
        r = {f: huella(os.path.join(a[1], f)) for f in sorted(os.listdir(a[1])) if re.match(r"\d{3}-.*\.s16$", f)}
        with open(a[2], "w") as f:
            json.dump(r, f, separators=(",", ":"))
        return 0
    if len(a) == 3 and a[0] == "gen":
        mal = [n for n, s in lista(a[2]) if not os.path.isfile(os.path.join(a[1], n)) or sha(os.path.join(a[1], n)) != s]
        print("validar: cabeceras del sonido: %s" % ("distintas: " + ", ".join(mal) if mal else "identicas"))
        return 1 if mal else 0
    if len(a) != 4 or a[0] != "ref":
        raise SystemExit(__doc__)
    igual, tol, mal, H = 0, [], [], None
    L = lista(a[2])
    for n, s in L:
        p = os.path.join(a[1], n)
        if not os.path.isfile(p):
            mal.append(n + ": falta")
            continue
        if sha(p) == s:
            igual += 1
            continue
        if H is None:
            with open(a[3]) as f:
                H = json.load(f)
        h, r = huella(p), H[n]
        if h["n"] != r["n"]:
            mal.append("%s: largo %d, esperado %d" % (n, h["n"], r["n"]))
            continue
        d = max([abs(max(x, PISO) - max(y, PISO)) for x, y in zip(h["db"], r["db"])] or [0])
        (tol if d <= TOL else mal).append("%s: hasta %.1f dB" % (n, d / 10.0))
    print("validar: %d casos: %d identicos bit a bit, %d dentro de 0,5 dB, %d MAL" % (len(L), igual, len(tol), len(mal)))
    for t in tol:
        print("  tolerado " + t)
    for t in mal:
        print("  MAL " + t)
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
