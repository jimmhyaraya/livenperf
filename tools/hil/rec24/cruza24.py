#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Separa lo que falla solo en el teclado de lo que ya falla en la referencia. Despues de comparar.py:

  cruza24.py ANALIZA_AUDIO.py INFORME REFERENCIA [REFERENCIA...]

Un defecto de severidad 2 o 3 de la grabacion cuenta como "ya en la referencia" si alli hay uno de la misma familia a 40 ms o
menos y no es mas de 4 veces mas fuerte. Escribe INFORME/cruce.txt. Las voces, los LFO y PUNCH caen en otra fase en cada
pasada, y el mismo defecto del motor puede salir en una y no en otra: por eso se le dan varias referencias, hechas con
--corrida distinta. Lo que quede SOLO EN EL TECLADO hay que escucharlo."""
import json
import os
import re
import subprocess
import sys

TOL = 40.0                                          # ms
PUNCH = re.compile(r"-a3-")                         # (LOOP / STUTTER: donde cae el clic depende de la fase del compas)


GOLPE = ("CLIC", "CORTE")                           # (el robo de una voz se ve de una forma o de la otra)


def graves(caso, desde=2):
    d = caso["medidas"].get("desfase_ms", 0.0)
    return [(h["t"] - d, h["clase"].split("-")[0], h["sev"], h["txt"], h.get("valor") or 0) for h in caso["hallazgos"] if h["sev"] >= desde]


def mismo(h, q, suelto):
    """el hallazgo h de la grabacion es el q de la referencia"""
    if not (h[1] == q[1] or h[1] in GOLPE and q[1] in GOLPE):
        return False
    if not suelto and abs(h[0] - q[0]) > TOL:
        return False
    return not h[1] == q[1] == "CLIC" or h[4] <= 4 * q[4]


def main(a):
    if len(a) < 3:
        raise SystemExit(__doc__)
    analiza, inf, refs = a[0], a[1], a[2:]
    grabados = sorted(f[:3] for f in os.listdir(inf) if re.fullmatch(r"\d{3}\.json", f))
    if not grabados:
        raise SystemExit("no hay NNN.json en %s: correr comparar.py antes" % inf)
    base = {c: [] for c in grabados}
    for n, ref in enumerate(refs):
        js = os.path.join(inf, "referencia-%d.json" % (n + 1))
        subprocess.run([sys.executable, analiza] + [os.path.join(ref, "ref", c + ".s16") for c in grabados] +
                       ["--eventos", os.path.join(ref, "casos"), "--grabacion", "--desfase", "0", "--json", js], stdout=subprocess.DEVNULL)
        with open(js) as f:
            for c in json.load(f):
                base[c["caso"][:3]] += graves(c, 1)
    solo, ambos, ya_no, lim = [], [], [], 0
    for c in grabados:
        with open(os.path.join(inf, c + ".json")) as f:
            g = json.load(f)[0]
        hay, r = graves(g), base[c]
        suelto = PUNCH.search(g["caso"]) is not None
        nuevos = [h for h in hay if not any(mismo(h, q, suelto) for q in r)]
        if nuevos:
            solo.append("%s: %d solo en el teclado" % (g["caso"], len(nuevos)))
            solo += ["    [%d] %8.1f ms  %-8s %s" % (s, t, k, x) for t, k, s, x, _ in nuevos]
        elif hay:
            ambos.append("%s (%d)" % (g["caso"], len(hay)))
        elif any(q[2] >= 2 for q in r):
            ya_no.append("%s (%d)" % (g["caso"], sum(q[2] >= 2 for q in r)))
        else:
            lim += 1
    out = ["%d casos: %d limpios en los dos; %d con algo SOLO EN EL TECLADO; %d con lo mismo en los dos; %d solo en la referencia"
           % (len(grabados), lim, sum(not q.startswith(" ") for q in solo), len(ambos), len(ya_no)),
           "", "SOLO EN EL TECLADO (escuchar primero)"] + (solo or ["    ninguno"])
    out += ["", "EN LOS DOS (defecto del motor, no del teclado)"] + ["    " + q for q in ambos or ["ninguno"]]
    out += ["", "SOLO EN LA REFERENCIA"] + ["    " + q for q in ya_no or ["ninguno"]]
    with open(os.path.join(inf, "cruce.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print("\n".join(out))


if __name__ == "__main__":
    main(sys.argv[1:])
