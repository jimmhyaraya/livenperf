#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""S24-R1 con las teclas y los audifonos: lo que oye el musico cuando el equipo guarda un ajuste justo antes de su nota.

  teclas24.py graba --salida CARPETA [--modelo elite] [--mic N] [--ciclos 30] [--port TEXTO] [--audio N]
      --midi               las notas las manda el Mac por USB, sin que nadie toque: compara lo que llega por USB con lo que sale por el audifono
  teclas24.py analiza CARPETA
  teclas24.py prueba CARPETA           fabrica una grabacion con fallas puestas, para probar analiza

Exige la version -test (reinicia al final sin guardar lo demas). ESCRIBE en el teclado: un ajuste por ciclo, GLO > MIDI > CH3, 5 y de
vuelta a 3. El audifono, apoyado en el microfono del Mac: graba el golpe de la tecla y el sonido que sale, en la misma pista. El Mac hace
tres tics antes de cada nota y la persona toca donde iria el cuarto. En cada ciclo, una nota cae mientras guarda y otra, de control, no.
Los WAV son del cuarto donde se graba: no salen del Mac, y mic.wav se borra al terminar el analisis."""
import argparse
import json
import os
import subprocess
import sys
import time
import wave

import numpy as np

TIC, ENTRE = 0.4, 1.9                                       # entre tics; de la nota que cae al guardar a la de control
US = (1 << 32) // 24 + 1                                    # (la vuelta del reloj del equipo)


def plan(n):
    """[(segundo, 'P' prueba o 'C' control)] y los segundos en que cambia el ajuste"""
    v, cambios, t = [(3.0, "C")], [3.6], 3.0
    for k in range(n):
        t += 3.15 + 0.1 * (k * 4 % 9)                       # (la pausa que oye el equipo: unos 0,3 s menos; de 2,85 a 3,65)
        v += [(t, "P"), (t + ENTRE, "C")]
        t += ENTRE
        if k + 1 < n:
            cambios.append(t + 0.6)
    if len(cambios) % 2:                                    # (que termine como empezo)
        cambios.append(t + 0.6)
    return v, cambios


def pon_wav(f, fs, x):
    with wave.open(f, "wb") as w:
        w.setnchannels(x.shape[1]), w.setsampwidth(2), w.setframerate(fs)
        w.writeframes(x.astype("<i2").tobytes())


def tics(f, v, fs=22050):
    x = np.zeros((int((v[-1][0] + 1) * fs), 1))
    s = np.sin(2 * np.pi * 4000 * np.arange(int(0.015 * fs)) / fs) * 9000
    for t, _ in v:
        for k in (3, 2, 1):
            a = int((t - k * TIC) * fs)
            x[a:a + len(s), 0] = s
    pon_wav(f, fs, x)


class Entrada:
    """una entrada de audio, con la hora de cada bloque en el reloj comun de CoreAudio"""

    def __init__(self, sd, dev, can):
        self.b, self.h, self.n, self.fallas = [], [], 0, 0
        self.fs = int(sd.query_devices(dev)["default_samplerate"])

        def cb(x, n, t, estado):
            self.fallas += bool(estado)
            self.h.append((self.n, t.inputBufferAdcTime))
            self.b.append(x.copy())
            self.n += n
        self.st = sd.InputStream(device=dev, channels=can, dtype="int16", samplerate=self.fs, callback=cb)



def graba(a):
    import graba24 as G
    import sounddevice as sd
    G.TOPE = 2 * a.ciclos + 20                              # (los ajustes, y algun autoguardado)
    os.makedirs(a.salida, exist_ok=True)
    e = G.Teclado(a)
    t = e.t
    info, _ = G.revisa(t, a.modelo)
    if t.test(12) is None:
        raise G.Alto("hace falta la version -test")
    mic = a.mic
    if mic is None:
        q = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] and k != e.dev and
             any(s in d["name"].lower() for s in ("macbook", "built-in", "integrado"))]
        if len(q) != 1:
            raise G.Alto("microfonos posibles: %s. Elegir con --mic" % q)
        mic = q[0]
    antes = G.respaldo(t, os.path.join(a.salida, "respaldo"))
    v, cambios = plan(a.ciclos)
    tics(os.path.join(a.salida, "tics.wav"), v)
    marcas, error, E = [], None, []
    try:
        G.tope0(t, abrir=True)
        c = G.C.guardado(*e.lee_presets())[0]
        e.a_stage()
        e.prepara(c)
        G.marcas(t)
        E = [Entrada(sd, e.dev, 2), Entrada(sd, mic, 1)]
        for q in E:
            q.st.start()
        p = None if a.midi else subprocess.Popen(["afplay", os.path.join(a.salida, "tics.wav")])
        t0 = time.perf_counter()
        # (leer las marcas solo 1,2 s despues de cada nota de control o de la primera: ahi no se guarda nada)
        cosas = [(s, "cambio", 5 if k % 2 == 0 else 3) for k, s in enumerate(cambios)]
        golpes, dif_reloj = [], None
        if a.midi:                                          # (la hora de CoreAudio y la de perf_counter, juntas)
            dif_reloj = float(np.median([E[0].st.time - time.perf_counter() for _ in range(21)]))
            cosas += [q for s, _ in v for q in ((s, "nota", 1), (s + 0.2, "nota", 0))]
        cosas += [(s + 1.2, "lee", 0) for s, q in v if q == "P"] + [(v[-1][0] + 3, "lee", 0)]
        # (el ultimo cambio tiene que alcanzar a guardarse antes del reinicio: 3 s sin voces y 5 s desde la anterior. Elite, 22-dic: CH3
        # quedo en 5)
        cosas += [(v[-1][0] + 9, "lee", 0)]
        for s, k, x in sorted(cosas):
            time.sleep(max(0, t0 + s - time.perf_counter()))
            if k == "cambio":
                e.manda("global", ["CH3", x])
            elif k == "nota":
                t.midi(0x90 if x else 0x80, 60, 100 * x)
                if x:
                    golpes.append(time.perf_counter() + dif_reloj)
            else:
                marcas += G.marcas(t, (5, 6, 8, 9, 10))
                G.tope0(t)
        if p:
            p.wait()
        for q in E:
            q.st.stop(), q.st.close()
        pon_wav(os.path.join(a.salida, "usb.wav"), E[0].fs, np.concatenate(E[0].b))
        pon_wav(os.path.join(a.salida, "mic.wav"), E[1].fs, np.concatenate(E[1].b))
        with open(os.path.join(a.salida, "registro.json"), "w") as f:
            json.dump({"info": info["text"], "plan": v, "hora_usb": E[0].h, "hora_mic": E[1].h, "marcas": marcas, "golpes": golpes,
                       "fallas": [q.fallas for q in E]}, f, indent=1)
    except (Exception, KeyboardInterrupt) as x:
        error = x
    finally:
        ok = (t.test(9, G.L.u35(0)) or [1])[0] == 0
        if not ok:
            t.test(0, b"LNPT")
            ok = (t.test(9, G.L.u35(0)) or [1])[0] == 0
        if not ok or (t.test(8) or [1])[0] not in (0, 4):
            print("NO SE PUDO REINICIAR: apagar el teclado con su interruptor, y encenderlo")
    volvio = t.reopen()
    dif = G.compara(antes, G.objetos(t)) if volvio else None
    for _ in range(5):
        if not dif:
            break
        time.sleep(3)
        dif = G.compara(antes, G.objetos(t))
    print("el equipo no volvio solo" if dif is None else "objetos distintos: %s" % dif if dif else "todos los objetos, iguales a los de antes")
    if error:
        raise G.Alto("se detuvo: %s" % (error or type(error).__name__))
    analiza(a.salida)


# ---- analisis
def lee(f):
    w = wave.open(f)
    return w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()).mean(1) / 32768


def banda(x, fs, a, b):
    q = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / fs)
    q[(f < a) | (f > b)] = 0
    return np.fft.irfft(q, len(x))


def rms(x, fs, paso=0.002, w=0.01):
    s = np.concatenate([[0], np.cumsum(x ** 2)])
    i = np.arange(0, len(x) - int(w * fs), int(paso * fs))
    return np.sqrt((s[i + int(w * fs)] - s[i]) / int(w * fs) + 1e-14)


def nota_de(x, fs, ini, fin):                               # la frecuencia que mas suena entre las dos horas
    y = x[int(ini * fs):int(fin * fs)] * np.hanning(int(fin * fs) - int(ini * fs))
    q = np.abs(np.fft.rfft(y, 1 << 17))
    f = np.fft.rfftfreq(1 << 17, 1 / fs)
    q[(f < 100) | (f > 2500)] = 0
    return f[q.argmax()]


def tono(x, fs, f0, desde, hasta):
    """la hora en que empieza el sonido y queda: 50 ms seguidos sobre el umbral, en la banda de la nota"""
    a = int(desde * fs)
    y = x[a:int((hasta + 0.35) * fs)]
    r = rms(banda(y, fs, f0 * 0.9, f0 * 1.1), fs)
    u = max(r.max() * 0.2, np.median(r[:50]) * 4)
    s = r > u
    for k in range(len(r) - 25):
        if s[k:k + 25].all():
            return desde + k * 0.002 + 0.005
    return None


def golpe(x, fs, desde, hasta):
    """el golpe de la tecla: lo primero que sube sobre el ruido, en agudos (la nota tiene poco alli)"""
    y = banda(x[int(desde * fs):int(hasta * fs)], fs, 5000, 12000)
    r = rms(y, fs, 0.001, 0.003)
    u = max(np.median(r[:100]) * 6, r.max() * 0.15)
    k = np.flatnonzero(r > u)
    return desde + k[0] * 0.001 + 0.002 if len(k) else None


def analiza(d, borra=True):
    reg = json.load(open(os.path.join(d, "registro.json")))
    (fu, u), (fm, m) = lee(os.path.join(d, "usb.wav")), lee(os.path.join(d, "mic.wav"))
    # la hora comun es la de CoreAudio. El microfono corre parejo; al USB le faltan muestras en cada escritura: bloque a bloque
    hm, hu = [np.array(reg[k], float) for k in ("hora_mic", "hora_usb")]
    t00 = hu[0, 1]
    dt = float(np.median(hm[:, 1] - hm[:, 0] / fm)) - t00
    hora = lambda s: float(np.interp(s * fu, hu[:, 0], hu[:, 1])) - t00
    us, ant, vuelta = [], None, 0                           # el reloj del equipo, sin sus vueltas
    for tipo, cod, k in reg["marcas"]:
        if ant is not None and k < ant - US // 2:
            vuelta += US
        us.append((tipo, cod, (k + vuelta) / 1e6))
        ant = k
    r = rms(u, fu)
    s = np.flatnonzero((r[25:] > 1e-3) & (np.lib.stride_tricks.sliding_window_view(r, 25)[:-1].max(1) < 1e-3)) + 25
    crudo = [k * 0.002 for k in s]
    ini = [hora(k) for k in crudo]                          # las notas, segun el USB (50 ms de silencio antes)
    if not ini:
        raise SystemExit("no hay notas en usb.wav")
    # cada nota del plan con la suya: el atraso de afplay y de la persona es casi el mismo en todas
    P = reg["plan"]
    des = max(np.arange(-1, 3, 0.02), key=lambda q: sum(min(abs(i - p - q) for i in ini) < 0.35 for p, _ in P))
    f0 = nota_de(u, fu, crudo[0], crudo[0] + 0.25)
    des = min(ini, key=lambda i: abs(i - P[0][0] - des)) - P[0][0]
    corre = 0.0                                             # (lo que el USB se fue adelantando, si CoreAudio no lo conto)
    filas = []
    for k, (p, que) in enumerate(P):
        c = [i for i in ini if abs(i - p - des - corre) < 0.6]
        if not c:
            filas.append((k, que, None, None, None))
            continue
        if que == "C":
            corre = c[0] - p - des
        a, b = p + des - 0.4, p + des + 0.5
        gol = reg["golpes"][k] - t00 - dt if reg.get("golpes") else golpe(m, fm, a - dt, b - dt)
        ton = tono(m, fm, f0, a - dt, b - dt)
        filas.append((k, que, c[0], gol and gol + dt, ton and ton + dt))
    C = [q for q in filas if q[1] == "C" and q[2] is not None and q[3] and q[4]]
    if len(C) < 5:
        raise SystemExit("solo %d notas de control con golpe y sonido: acercar el audifono al microfono, o subir el volumen" % len(C))
    bm, bu = np.median([q[4] - q[3] for q in C]), np.median([q[2] - q[3] for q in C])
    # las marcas 8 (tecla) y 9 (sale su primera muestra) y las escrituras, en la misma hora: la recta sale de las de control
    T, so, es, ab = [q[2] for q in us if q[0] == 8], [q[2] for q in us if q[0] == 9], [], {}
    for tipo, cod, k in us:
        if tipo == 5:
            ab[cod] = k
        elif tipo == 6 and cod in ab:
            es.append((ab.pop(cod), k))
    recta = None
    if len(T) >= 5:
        g = [q[3] for q in C]
        o = max((x - y for x in g for y in T), key=lambda q: sum(min(abs(x - y - q) for y in T) < 0.02 for x in g))
        par = [(min(T, key=lambda y: abs(x - y - o)), x) for x in g]
        par = [q for q in par if abs(q[1] - q[0] - o) < 0.05]
        if len(par) >= 5:
            recta = np.polyfit(*zip(*par), 1)
    print("(el golpe, aqui: el envio de la nota por MIDI)\n" if reg.get("golpes") else "", end="")
    print("control: el sonido sale por el audifono a %.0f ms del golpe (de %.0f a %.0f); por USB, a %.0f" % (
        bm * 1000, min(q[4] - q[3] for q in C) * 1000, max(q[4] - q[3] for q in C) * 1000, bu * 1000))
    T3 = {"P": [], "C": []}
    for k, que, i, g, o in filas:
        if i is None or not g or not o:
            print("%2d %s  sin datos" % (k, "guarda " if que == "P" else "control"))
            continue
        z = [q for q in C if q[0] > k][:1] or C[-1:]        # por USB, contra las notas de control vecinas: la que sigue
        z += [q for q in C if q[0] < k][-1:] if que == "C" else []
        dm, du, w = (o - g - bm) * 1000, (i - g - np.mean([q[2] - q[3] for q in z])) * 1000, ""
        if recta is not None:
            q = [np.polyval(recta, y) for y in T]
            j = int(np.argmin([abs(y - g) for y in q]))
            if abs(q[j] - g) < 0.4:
                w = "  tecla vista %+.0f ms" % ((q[j] - g) * 1000)
                s = [y for y in so if 0 <= y - T[j] < 0.5]
                w += ", al sonido %.0f ms" % ((s[0] - T[j]) * 1000) if s else ""
            z = [(np.polyval(recta, x), np.polyval(recta, y)) for x, y in es]
            z = [(x, y) for x, y in z if x - 0.4 < g < y + 0.4]
            if z:
                w += "; guarda de %+.0f a %+.0f ms del golpe" % ((z[0][0] - g) * 1000, (z[0][1] - g) * 1000)
        T3[que].append((dm, du))
        print("%2d %s  audifono %+4.0f ms%s  USB %+4.0f ms%s" % (k, "guarda " if que == "P" else "control", dm, " <--" if dm > 25 else "    ",
                                                                du, " <--" if du > 25 else "    ") + w)
    for que, t in (("P", "notas tras la pausa con guardado"), ("C", "notas de control")):
        if T3[que]:
            q = np.array(T3[que])
            print("%s: %d; tarde o mudas en el audifono %d (maximo %.0f ms), por USB %d (maximo %.0f ms)" % (
                t, len(q), (q[:, 0] > 25).sum(), q[:, 0].max(), (q[:, 1] > 25).sum(), q[:, 1].max()))
    print("escrituras: %d%s" % (len(es), ", de %.0f a %.0f ms" % (min(y - x for x, y in es) * 1000, max(y - x for x, y in es) * 1000) if es else ""))
    if borra:
        os.remove(os.path.join(d, "mic.wav"))
    return T3


def prueba(d):
    """notas de verdad del simulador no hacen falta: un tono con armonicos, un golpe de ruido, y fallas puestas"""
    az, fs = np.random.default_rng(3), 48000
    os.makedirs(d, exist_ok=True)
    P, cambios = plan(12)
    n = int((P[-1][0] + 4) * fs)
    U, M, dt = np.zeros(n), az.normal(0, 3e-4, n), 0.137
    marcas, puesto, escr = [], [], []
    tt = np.arange(int(0.25 * fs)) / fs
    nt = sum(np.sin(2 * np.pi * 262 * h * tt) / h ** 2 for h in (1, 2, 3)) * np.exp(-tt * 3) * np.minimum(1, (0.25 - tt) / 0.03) * 0.2
    for k, (p, que) in enumerate(P):
        g = p + 0.3 + az.normal(0, 0.03)
        fu = fa = 0.0                                       # lo que se pierde por USB y por el audifono
        if que == "P":
            fu = (0, 0.24, 0.24)[k // 2 % 3]
            fa = (0, 0, 0.09)[k // 2 % 3]
            if fu:
                marcas += [(5, 0, g - 0.01), (6, 0, g + 0.033)]
        puesto.append((que, fa * 1000, fu * 1000))
        escr += [int((g + 0.03) * fs)] if fu else []
        for x, o, f, a in ((U, g + 0.02, fu, 1.0), (M, g + 0.009 - dt, fa, 0.05)):
            i, j = int(o * fs), int((o + f) * fs)
            y = nt * a
            x[i:i + len(y)] += y
            x[i:j] -= y[:j - i]
        i = int((g - dt) * fs)
        M[i:i + 700] += az.normal(0, 0.02, 700) * np.exp(-np.arange(700) / 200)
        marcas += [(8, 5, g + 0.002), (9, 5, g + 0.008)]
    marcas = [(q, c, int((s + 170) * 1.00002e6) % US) for q, c, s in sorted(marcas, key=lambda q: q[2])]
    U = np.delete(U, np.concatenate([np.arange(q, q + 816) for q in escr]))     # (17 ms perdidos en cada escritura)
    pon_wav(os.path.join(d, "usb.wav"), fs, np.stack([U, U], 1) * 32767)
    hu = [[q, 500 + q / fs] for q in range(0, len(U), 480)]
    hm = [[q, 500 + dt + q / fs] for q in range(0, n, 480)]
    pon_wav(os.path.join(d, "mic.wav"), fs, M[:, None] * 32767)
    json.dump({"plan": P, "hora_usb": hu, "hora_mic": hm, "marcas": marcas}, open(os.path.join(d, "registro.json"), "w"))
    r = analiza(d)
    for que in "PC":
        for (a, b), (_, x, y) in zip(r[que], [q for q in puesto if q[0] == que]):
            if abs(a - x) > 15 or abs(b - y) > 15:
                print("MAL:", que, "medido %.0f / %.0f, puesto %.0f / %.0f" % (a, b, x, y))
    print("medidas %d de %d notas" % (len(r["P"]) + len(r["C"]), len(P)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(dest="orden", required=True)
    g = s.add_parser("graba")
    g.add_argument("--salida", required=True)
    g.add_argument("--modelo", choices=("fm1", "pro", "elite"))
    g.add_argument("--port")
    g.add_argument("--audio", type=int)
    g.add_argument("--mic", type=int)
    g.add_argument("--midi", action="store_true")
    g.add_argument("--ciclos", type=int, default=30)
    for k in ("analiza", "prueba"):
        s.add_parser(k).add_argument("carpeta")
    a = p.parse_args()
    if a.orden != "graba":
        analiza(a.carpeta) if a.orden == "analiza" else prueba(a.carpeta)
        return 0
    try:
        graba(a)
    except RuntimeError as x:
        print("ALTO: %s" % x, file=sys.stderr)
        return 2
    except Exception as x:
        if type(x).__name__ not in ("Alto", "Toco", "TargetError"):
            raise
        print("ALTO: %s" % x, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
