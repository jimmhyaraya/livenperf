#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""S24-R1: la nota que cae mientras el equipo guarda un ajuste, empieza tarde o le falta el audio?

  guardado24.py GRABACION REF [REF2 ...]     (graba24.py graba / ref, --lista guardado; sirve tambien con --lista pausas)
  guardado24.py prueba REF REF2              fabrica las dos fallas con REF2 y cuenta cuantas reconoce

Una linea por pausa de 2,8 s o mas: lo que se perdio (ms), y su clase:
  a tiempo      llega con el retraso de siempre
  FALTA AUDIO   al volver, la nota va por donde iria: sono a su hora y no llego su audio
  TARDE         al volver, la nota recien empieza
  no se decide  se perdio audio, pero no calza bien con ninguna de las dos
El retraso de siempre sale de la nota que sigue, que ya no cae en la escritura. No sirve uno solo por caso: en cada escritura al WAV le
faltan muestras y su reloj se adelanta (Elite, 22-dic: 60 a 70 ms en un caso de 5 escrituras)."""
import glob
import json
import os
import sys

import numpy as np

from nivel24 import lee

US = (1 << 32) // 24 + 1                                    # (la vuelta del reloj del equipo)
CLASES = ("a tiempo", "FALTA AUDIO", "TARDE", "no se decide")


def mejor(p, y, a, b):
    """la mejor correlacion de p en y, empezando entre a y b: (r, posicion). Como la de hueco24, por FFT"""
    a, b = max(a, 0), min(b, len(y) - len(p))
    if b <= a:
        return -2.0, 0
    z = y[a:b + len(p) - 1]
    n = 1 << (len(z) + len(p)).bit_length()
    c = np.fft.irfft(np.fft.rfft(z, n) * np.conj(np.fft.rfft(p, n)), n)[:b - a]
    s = np.concatenate([[0], np.cumsum(z ** 2)])
    r = c / (np.sqrt(np.maximum(s[len(p):len(p) + b - a] - s[:b - a], 0)) * np.linalg.norm(p) + 1e-6)
    return float(r.max()), a + int(r.argmax())


def pone(f, x, fs):
    x = x.mean(1)
    return x if f == fs else np.interp(np.arange(int(len(x) * fs / f)) * f / fs, np.arange(len(x)), x)


def vuelve(x, fs, r, tope=700):
    """ms desde r hasta que el sonido queda: el final del ultimo tramo de 5 ms o mas bajo -60 dBFS"""
    n = fs // 1000
    b = np.abs(x[r:r + tope * n]).reshape(-1, n).max(1) < 1e-3 if len(x) >= r + tope * n else np.ones(1, bool)
    k = [j for j in range(4, len(b)) if b[j - 4:j + 1].all()]
    j = k[-1] + 1 if k else int(np.argmin(b))
    v = r + max(0, j - 1) * n
    s = np.flatnonzero(np.abs(x[v:v + 2 * n]) >= 1e-3)
    return None if k and j >= len(b) else (v + (s[0] if len(s) else n) - r) * 1000 / fs


def clase(x, Y, fs, r, r2, n0, n2, dura):
    """(clase, perdido, edad que calza, r de falta audio, r de tarde). dura: ms que se mantiene la nota; r y r2: envio real de la nota y de la que sigue; n0, n2: el del guion"""
    ms = lambda t: int(t * fs / 1000)
    lat = max((mejor(y[n2 - ms(20):n2 + ms(230)], x, r2 - ms(220), r2 + ms(80)) for y in Y), key=lambda q: q[0])
    lat = (lat[1] - r2) * 1000 / fs + 20
    r += ms(lat - 20)                                       # (soltada, el silencio ya no es una falla)
    d = vuelve(x, fs, r, int(min(700, dura - 10)))
    if d is None:
        return "no se decide", float(dura), 0.0, 0.0, 0.0
    lat = 20.0
    if d - lat < 30:
        return "a tiempo", d - lat, 0.0, 0.0, 0.0
    v, w = r + ms(d) + ms(1), ms(min(120, max(30, dura - d)))                       # (la fase de las voces cambia en cada pasada: contra todas las REF)
    falta = max(mejor(x[v:v + w], y, n0 + ms(d - lat - 7), n0 + ms(d - lat + 9))[0] for y in Y)
    tarde, i = max((mejor(x[v:v + w], y, n0 - ms(3), n0 + ms(12)) for y in Y), key=lambda q: q[0])
    q = "no se decide" if max(falta, tarde) < 0.9 or abs(falta - tarde) < 0.02 else "FALTA AUDIO" if falta > tarde else "TARDE"
    return q, d - lat, (i - n0) * 1000 / fs, falta, tarde


def eventos(ref, c):
    v = [q.split() for q in open(os.path.join(ref, "casos", c + ".txt"), encoding="ascii")][1:]
    return [(float(q[0]), q[1], q[2:]) for q in v]


def pausas(ev):
    """(indice de la nota, el de la siguiente, pausa, hubo cambio de ajuste, ms que se mantiene)"""
    off, cambio, v = None, False, []
    on = [i for i, q in enumerate(ev) if q[1] == "note_on"]
    for i, (t, k, d) in enumerate(ev):
        if k == "note_off":
            off = t
        elif k == "cc" and d == ["0", "0"]:
            cambio = True
        elif k == "note_on":
            s = [j for j in on if j > i]
            if off is not None and t - off >= 2800 and s:
                suelta = next(q[0] for q in ev[i:] if q[1] == "note_off")
                v.append((i, s[0], t - off, cambio, suelta - t))
            cambio = False
    return v


def cuenta(v):
    for cambio in (True, False):
        q = [k for k in v if k[1] == cambio]
        if not q:
            continue
        print("%s: %d pausas" % ("CON un ajuste por guardar" if cambio else "SIN cambiar nada (control)", len(q)))
        for c in CLASES:
            m = [k[3] for k in q if k[2] == c]
            print("  %-13s %3d%s" % (c, len(m), "  perdido: mediana %.0f, maximo %.0f ms" % (np.median(m), max(m)) if m and c != CLASES[0] else ""))


def main(a):
    gra, refs, v, dur = a[0], a[1:], [], []
    for c in json.load(open(os.path.join(gra, "registro.json")))["casos"]:
        fs, x = lee(glob.glob(os.path.join(gra, c["id"] + "-*.wav"))[0])
        x = pone(fs, x, fs)
        Y = [pone(*lee(os.path.join(r, "ref", c["id"] + ".s16")), fs) for r in refs]
        ev, re = eventos(refs[0], c["id"]), c["reales_ms"]
        ms = lambda t: int(t * fs / 1000)
        for i, s, h, cambio, dura in pausas(ev):
            q = clase(x, Y, fs, ms(re[i]), ms(re[s]), ms(ev[i][0]), ms(ev[s][0]), dura)
            v.append((h, cambio) + q[:2])
            print("%s %-24s pausa %4.0f %s %-13s %4.0f ms  (falta %.3f, tarde %.3f)" % (
                c["id"], c["nombre"], h, "ajuste" if cambio else "      ", q[0], q[1], q[3], q[4]))
        ab = {}
        for tipo, cod, us in c.get("marcas", []):
            if tipo == 5:
                ab[cod] = us
            elif tipo == 6 and cod in ab:
                dur.append((cod, (us - ab.pop(cod)) % US / 1000))
    cuenta(v)
    for o in sorted({k for k, _ in dur}):
        m = [q for k, q in dur if k == o]
        print("escrituras del objeto %d: %d, de %.1f a %.1f ms" % (o, len(m), min(m), max(m)))


def prueba(a):
    fs, azar, T = 48000, np.random.default_rng(1), {}
    ms = lambda t: int(t * fs / 1000)
    for f in sorted(glob.glob(os.path.join(a[0], "casos", "*.txt"))):
        c = os.path.basename(f)[:3]
        y, z = [pone(*lee(os.path.join(r, "ref", c + ".s16")), fs) for r in a]
        ev = eventos(a[0], c)
        for i, s, h, _, dura in pausas(ev):
            for falla in CLASES[:3]:
                r, r2 = ms(ev[i][0] + 5), ms(ev[s][0] + 6)
                lat, p = ms(azar.uniform(5, 35)), ms(azar.uniform(40, 270))
                x = np.concatenate([np.zeros(ms(5) + lat), z])
                x[:len(z)] += azar.normal(0, 2e-5, len(z))
                n0 = ms(ev[i][0])
                if falla == "TARDE":
                    x[r + lat + p:r + ms(dura - 50)] = z[n0:n0 + ms(dura - 50) - lat - p]
                if falla != "a tiempo":
                    x[r - ms(100):r + lat + p] = 0
                adel = ms(azar.uniform(0, 90))              # (el reloj del WAV, adelantado por las escrituras de antes)
                x = x[adel:]
                q = clase(x, [y], fs, r, r2, n0, ms(ev[s][0]), dura)
                T[falla, q[0]] = T.get((falla, q[0]), 0) + 1
                if q[0] != falla:
                    print(c, "pausa", h, falla, "->", q[0], "perdido %.0f (puesto %.0f) falta %.3f tarde %.3f" % (q[1], p * 1000 / fs, q[3], q[4]))
    for k in sorted(T):
        print("%-12s reconocida como %-13s %d" % (k + (T[k],)))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    prueba(sys.argv[2:4]) if sys.argv[1] == "prueba" else main(sys.argv[1:])
