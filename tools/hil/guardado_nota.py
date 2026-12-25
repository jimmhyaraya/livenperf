#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""S261-1: una nota tocada mientras LIVEnPERF guarda solo el cambio de sonido, detenido. ¿Sale cortada, o tarde y entera?

  guardado_nota.py --jim-dijo-si --salida G262        unos 3 min 30 s: G262.wav y G262.json
  guardado_nota.py --emulador livenperf.wasm          prueba el guion
  guardado_nota.py --analiza G262                     vuelve a leer una toma ya grabada

Serie A, 20 tomas: otro sonido y, entre 250 y 1580 ms despues, un acorde de 4 notas sostenido 1,5 s: el borrado (hasta 1 s despues
del cambio) cae antes, durante o al empezar el acorde. Serie B, 10 tomas: 3 s entre el sonido y el acorde: es la referencia.
Entre tomas, 4,2 s de silencio, para que el equipo pueda guardar.
Por toma: retraso del sonido contra la serie B del mismo sonido, hueco mas largo dentro de la nota (nivel 30 dB bajo el de la nota)
y salto (la segunda diferencia mas grande, en veces la de la serie B del mismo sonido). borrados y tardios: contadores de la toma.
SUENA y cambia el sonido vivo de la parte 1. No escribe presets ni bancos."""
import argparse
import json
import os
import sys
import time
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pasaje_nucleos as PN  # noqa: E402

SONIDOS = [("CHORUS PAD", 14), ("WIDE STRNG", 14)]          # (sostenidos: un corte se ve)
ACORDE, DURA, CALLA = [55, 58, 68, 76], 1500, 4200


def eventos(num):
    ev, tomas, t = [], [], 1000
    for k in range(30):
        s, e = num[k % 2]
        espera = 250 + 70 * k if k < 20 else 3000
        ev.append((t, "preset", e, s))
        a = t + espera
        for n in ACORDE:
            ev += [(a, "on", n, 100, 0), (a + DURA, "off", n, 0, 0)]
        t = a + DURA + CALLA
        ev.append((t - 300, "cuenta"))
        tomas.append({"serie": "A" if k < 20 else "B", "sonido": k % 2, "espera": espera, "nota": a})
    return sorted(ev, key=lambda x: x[0]), tomas, t


def mide(x, fs, desfase, tomas):
    """agrega a cada toma inicio, hueco y salto"""
    y = np.asarray(x, float).mean(axis=1)
    v = max(1, fs // 500)                                   # 2 ms
    for z in tomas:
        i = int((z["nota"] + desfase) * fs / 1000)
        s = y[i:i + int((DURA + 250) * fs / 1000)]
        r = np.sqrt((s[:len(s) // v * v].reshape(-1, v) ** 2).mean(axis=1) + 1e-9)
        cuerpo = np.median(r[len(r) // 4: len(r) * 3 // 4])
        sobre = np.flatnonzero(r > cuerpo * 0.1)
        z["inicio"] = int(sobre[0]) * 2 if len(sobre) else None
        if not len(sobre):
            z["hueco"], z["salto_abs"] = DURA, 0.0
            continue
        fin = int((DURA - 40) / 2)
        q = r[sobre[0]:max(fin, sobre[0] + 1)] < cuerpo * 10 ** (-30 / 20)
        largo = mayor = 0
        for b in q:
            largo = largo + 1 if b else 0
            mayor = max(mayor, largo)
        z["hueco"] = mayor * 2
        d = np.abs(np.diff(s[(sobre[0] + 10) * v: fin * v], 2))   # (sin los 20 ms del ataque)
        z["salto_abs"] = float(d.max()) if len(d) else 0.0
    for s in (0, 1):
        b = [z for z in tomas if z["serie"] == "B" and z["sonido"] == s and z["inicio"] is not None]
        ini, sal = (np.median([z["inicio"] for z in b]), np.median([z["salto_abs"] for z in b])) if b else (0, 1)
        for z in tomas:
            if z["sonido"] == s:
                z["retraso"] = None if z["inicio"] is None else float(z["inicio"] - ini)
                z["salto"] = round(z["salto_abs"] / max(sal, 1e-6), 2)
    return tomas


def informe(tomas):
    print("toma serie espera  retraso ms  hueco ms  salto x  borrados  tardios")
    for k, z in enumerate(tomas):
        print("%4d   %s   %5d   %9s  %8d  %7.2f  %8s  %7s" % (
            k + 1, z["serie"], z["espera"], "SIN SONIDO" if z["retraso"] is None else "%.0f" % z["retraso"], z["hueco"], z["salto"],
            z.get("erases", "-"), z.get("late", "-")))
    for s in "AB":
        v = [z for z in tomas if z["serie"] == s]
        print("serie %s: %d tomas, %d con hueco de 4 ms o mas, %d con salto de 3 veces o mas, retraso mayor %.0f ms, %s borrados" % (
            s, len(v), sum(z["hueco"] >= 4 for z in v), sum(z["salto"] >= 3 for z in v),
            max([z["retraso"] for z in v if z["retraso"] is not None] or [0]), sum(z.get("erases") or 0 for z in v)))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--audio", type=int)
    a.add_argument("--analiza")
    a.add_argument("--salida", default="guardado")
    o = a.parse_args()
    o.yei, o.serie = False, None
    if o.analiza:
        d = json.load(open(o.analiza + ".json", encoding="utf-8"))
        with wave.open(o.analiza + ".wav") as f:
            x = np.frombuffer(f.readframes(f.getnframes()), "<i2").reshape(-1, 2)
        return informe(mide(x, d["fs"], d["desfase_ms"], d["tomas"]))
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    u = PN.Uno(o)
    info = u.q.pide(1)
    if not info:
        raise SystemExit("el teclado no contesta")
    s = u.t.stats()
    if s and (s["playing"] or s["show"]):
        raise SystemExit("detener la musica y salir de SHOW")
    tabla = {e: [n.strip().upper() for n in ns] for e, ns in u.q.motores()}
    ev, tomas, dur = eventos([(tabla[e].index(n), e) for n, e in SONIDOS])
    u.q.pide(27, bytes([0]))
    if u.real:
        time.sleep(6)
    antes = u.contadores(limpia=True)
    print("tocando %d s" % (dur / 1000), flush=True)
    try:
        x, desfase, reales = u.toca(ev, dur)
    finally:
        u.crudo([0xB0, 123, 0])
    for z, c, b in zip(tomas, u.cuentas, [antes] + u.cuentas[:-1]):
        if c and b:
            z["erases"], z["late"] = c["erases"] - b["erases"], c["late"] - b["late"]
    mide(x, u.fs, desfase, tomas)
    with wave.open(o.salida + ".wav", "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(u.fs)
        f.writeframes(np.ascontiguousarray(x).astype("<i2").tobytes())
    with open(o.salida + ".json", "w", encoding="utf-8") as f:
        json.dump({"fs": u.fs, "desfase_ms": desfase, "tomas": tomas, "contadores": u.contadores(), "cortes_captura": u.faltas,
                   "atraso_max_ms": max(reales) if reales else 0}, f)
    print("cortes de captura %d, atraso mayor del Mac %.1f ms" % (u.faltas, max(reales) if reales else 0))
    informe(tomas)
    u.t.close()


if __name__ == "__main__":
    main()
