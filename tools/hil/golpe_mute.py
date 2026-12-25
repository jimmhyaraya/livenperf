#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""SV26-08: la primera nota despues de quitar MUTE, ¿sale con un golpe?

  golpe_mute.py --jim-dijo-si --salida M263       1 min 50 s: M263.wav y M263.json
  golpe_mute.py --jim-dijo-si --cambio --salida C263
                                                  3 min: 24 veces DRIVE 60, otra vez el sonido con TONE -40, y dos notas: la
                                                  primera contra la segunda. En la mitad, la nota de antes paso por MUTE
  golpe_mute.py --jim-dijo-si --tone 0            solo deja TONE de la parte 1 ahi, sin tocar
  golpe_mute.py --emulador livenperf.wasm         prueba el guion
  golpe_mute.py --analiza M263                    vuelve a leer una toma ya grabada

Tres casos en la parte 1: DRIVE 60, TONE a la izquierda (-40) con DRIVE 60, y J-B3 con el rotary rapido. En cada uno, 10 notas,
alternadas: N, sin MUTE antes; y M, una nota, MUTE a los 500 ms, se suelta con MUTE puesto, 900 ms, se quita MUTE y suena la nota.
Se compara el mayor salto entre muestras seguidas, y el mayor nivel, de los primeros 30 ms del sonido: M contra N del mismo caso.
Golpe: el mayor de las M pasa el doble del mayor de las N. SUENA y cambia el sonido vivo de la parte 1; MUTE termina en 0,
y TONE donde estaba (cargar otro sonido no lo mueve: con TONE puesto, lo que se mida despues lleva un filtro mas).
No escribe presets ni bancos."""
import argparse
import json
import os
import sys
import time
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as L  # noqa: E402
import pasaje_nucleos as PN  # noqa: E402
from cpu_motores import s14, v14  # noqa: E402

DUMP, TRACK_PARAM = 29, 31                                 # (editor.c)
P_ATK, P_DIST, P_CHOR, P_DLY, P_REV, P_MUTE, P_TFLT, P_E7 = 1, 33, 34, 35, 36, 40, 50, 71   # (core.h)
#        nombre, motor, sonido, parametros
CASOS = [("DRIVE 60", 14, "INIT", {P_DIST: 60, P_TFLT: 0}), ("TONE -40 y DRIVE 60", 14, "INIT", {P_DIST: 60, P_TFLT: -40}),
         ("J-B3, rotary rapido", 7, "GOSPEL", {P_E7: 2, P_DIST: 0, P_TFLT: 0})]
NOTA, PRIMEROS = 48, 30
SECO = {P_CHOR: 0, P_DLY: 0, P_REV: 0, P_MUTE: 0}


class Uno(PN.Uno):
    """mas el evento "param" (parte 1)"""

    def crudo(self, b):
        super().crudo(L.frame(TRACK_PARAM, bytes([0, b[1]]) + v14(b[2] - 8192)) if b[0] == 0xBF else b)


def eventos(num):
    ev, notas, t = [], [], 1000

    def pon(a, k, v):
        ev.append((a, "cc", k, v + 8192, 15))               # (canal 16 aqui adentro: Uno.crudo lo manda como TRACK_PARAM)

    for c, (_, e, _, par) in enumerate(CASOS):
        ev.append((t, "preset", e, num[c]))
        for i, (k, v) in enumerate({**SECO, **par}.items()):
            pon(t + 300 + 20 * i, k, v)
        t += 1500
        for k in range(10):
            if k % 2:
                ev += [(t, "on", NOTA, 100, 0), (t + 700, "off", NOTA, 0, 0)]
                pon(t + 500, P_MUTE, 1)
                pon(t + 1600, P_MUTE, 0)
                t += 1700
            ev += [(t, "on", NOTA, 100, 0), (t + 400, "off", NOTA, 0, 0)]
            notas.append({"caso": c, "tras_mute": k % 2, "ini": t})
            t += 2200
    return sorted(ev, key=lambda x: x[0]), notas, t


def cambios(num):
    """la primera nota (tras_mute 1) y la segunda (0) despues de cargar el sonido y mover TONE; caso 0 y 1: antes, sin y con MUTE"""
    ev, notas, t = [], [], 1000
    for k in range(24):
        for c in (0, 1):
            ev.append((t, "preset", CASOS[c][1], num[c]))
            for i, (p, v) in enumerate({**SECO, **CASOS[c][3]}.items()):
                ev.append((t + 300 + 20 * i, "cc", p, v + 8192, 15))
            t += 1500
            if not c:
                ev += [(t, "on", NOTA, 100, 0), (t + 700, "off", NOTA, 0, 0)]
                if k % 2:
                    ev += [(t + 500, "cc", P_MUTE, 1 + 8192, 15), (t + 1600, "cc", P_MUTE, 8192, 15)]
                t += 1700
                continue
            for n in (1, 0):
                ev += [(t, "on", NOTA, 100, 0), (t + 400, "off", NOTA, 0, 0)]
                notas.append({"caso": k % 2, "tras_mute": n, "ini": t})
                t += 1400
    return sorted(ev, key=lambda x: x[0]), notas, t


def mide(x, fs, desfase, notas):
    y = np.asarray(x, float)
    for z in notas:
        i = int((z["ini"] + desfase - 5) * fs / 1000)
        s = y[i:i + fs * 400 // 1000]
        lleno = np.abs(s).max() if len(s) else 0
        z["pico"] = float(lleno)
        ya = np.flatnonzero(np.abs(s).max(axis=1) > max(lleno * 0.02, 20)) if lleno > 100 else []
        if not len(ya):
            z["salto"] = z["nivel"] = None                  # (no sono)
            continue
        q = s[max(ya[0] - 2, 0): ya[0] + fs * PRIMEROS // 1000]
        z["salto"], z["nivel"], z["espera"] = float(np.abs(np.diff(q, axis=0)).max()), float(np.abs(q).max()), round(ya[0] * 1000 / fs - 5, 1)
    return notas


def informe(notas, cambio=False):
    nombres = ["antes, nota sin MUTE", "antes, nota con MUTE"] if cambio else [x[0] for x in CASOS]
    print("caso                    nota        salto (cada una)                     nivel en 30 ms")
    mal = 0
    for c, x in enumerate(nombres):
        r = {}
        for m in (0, 1):
            v = [z for z in notas if z["caso"] == c and z["tras_mute"] == m]
            r[m] = [[z[k] for z in v if z[k] is not None] for k in ("salto", "nivel")]
            print("%-22s  %-10s  %-36s %s" % (x if not m else "", ("primera" if m else "segunda") if cambio else "tras MUTE" if m else "sin MUTE", " ".join("%.0f" % a for a in r[m][0]),
                                             " ".join("%.0f" % a for a in r[m][1])))
            if len(r[m][0]) < len(v):
                print("      %d notas no sonaron" % (len(v) - len(r[m][0])))
        if all(r[0]) and all(r[1]):
            s, n = max(r[1][0]) / max(r[0][0]), max(r[1][1]) / max(r[0][1])
            mal += s > 2 or n > 2
            print("      %s: salto x%.2f, nivel x%.2f  %s" % ("primera contra segunda" if cambio else "tras MUTE contra sin MUTE", s, n, "GOLPE" if s > 2 or n > 2 else "sin golpe"))
    return mal


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--audio", type=int)
    a.add_argument("--cambio", action="store_true")
    a.add_argument("--tone", type=int)
    a.add_argument("--analiza")
    a.add_argument("--salida", default="golpe-mute")
    o = a.parse_args()
    o.yei, o.serie = False, None
    if o.analiza:
        d = json.load(open(o.analiza + ".json", encoding="utf-8"))
        with wave.open(o.analiza + ".wav") as f:
            x = np.frombuffer(f.readframes(f.getnframes()), "<i2").reshape(-1, 2)
        return informe(mide(x, d["fs"], d["desfase_ms"], d["notas"]), d.get("cambio"))
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    u = Uno(o)
    if not u.q.pide(1):
        raise SystemExit("el teclado no contesta")
    s = u.t.stats()
    if s and (s["playing"] or s["show"]):
        raise SystemExit("detener la musica y salir de SHOW")
    b = u.q.pide(2, bytes([0, P_TFLT]))
    tono = s14(b, 2)
    if o.tone is not None:
        u.q.pide(TRACK_PARAM, bytes([0, P_TFLT]) + v14(o.tone))
        return print("TONE de la parte 1: %d -> %d" % (tono, s14(u.q.pide(2, bytes([0, P_TFLT])), 2)))
    tabla = {e: [n.strip().upper() for n in ns] for e, ns in u.q.motores()}
    for _, e, n, _ in CASOS:
        if n not in tabla.get(e, []):
            raise SystemExit("esta version no tiene %s en el motor %d: %s" % (n, e, tabla.get(e)))
    ev, notas, dur = (cambios if o.cambio else eventos)([tabla[e].index(n) for _, e, n, _ in CASOS])
    u.q.pide(27, bytes([0]))
    for k in (P_DIST, P_TFLT, P_MUTE):                      # (que el equipo tome cada parametro, antes de grabar)
        b = u.q.pide(TRACK_PARAM, bytes([0, k]) + v14(0))
        if b is None or b[:2] != bytes([0, k]):
            raise SystemExit("el parametro %d no entra: %s" % (k, b))
    if u.real:
        time.sleep(6)
    print("tocando %d s" % (dur / 1000), flush=True)
    try:
        x, desfase, reales = u.toca(ev, dur)
    finally:
        u.crudo([0xB0, 123, 0])
        for k, v in ((P_MUTE, 0), (P_TFLT, tono)):
            u.q.pide(TRACK_PARAM, bytes([0, k]) + v14(v))
    mide(x, u.fs, desfase, notas)
    with wave.open(o.salida + ".wav", "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(u.fs)
        f.writeframes(np.ascontiguousarray(x).astype("<i2").tobytes())
    with open(o.salida + ".json", "w", encoding="utf-8") as f:
        json.dump({"fs": u.fs, "desfase_ms": desfase, "notas": notas, "cambio": o.cambio, "cortes_captura": u.faltas}, f)
    print("cortes de captura %d, atraso mayor del Mac %.1f ms" % (u.faltas, max(reales) if reales else 0))
    informe(notas, o.cambio)
    u.t.close()


if __name__ == "__main__":
    main()
