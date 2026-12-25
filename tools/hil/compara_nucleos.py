#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compara grabaciones del mismo pasaje (pasaje_nucleos.py) y dice, con la hora, que tiene la nueva que no tiene la buena.

  compara_nucleos.py --buenas A1 A2 A3 --nuevas B1 B2        nombres sin extension: usa el .wav y el .json de cada una
      --tabla SALIDA.csv     ademas, todo en una tabla
  compara_nucleos.py --quietos B1 B2                         sin comparar: cada vez que el audio se queda quieto con sonido
                             alrededor (la reserva USB se vacio), para ponerlo al lado de la cuenta de late

  CLIC           un salto de una muestra que en ninguna de las buenas esta a esa hora
  HUECO          el sonido se apaga o se queda quieto entre 1 y 60 ms, y vuelve
  AUDIO PERDIDO  la grabacion nueva queda corrida: faltan (o sobran) 9 ms o mas. Menos que eso no se distingue
                 de los 5,8 ms con que el teclado lee el MIDI; el corte mismo sale como CLIC
  NIVEL          mas de 3 dB (6 en una sola banda) de diferencia por 0,3 s o mas, ya descontado un cambio de MASTER
  NOTA FALTA / NOTA CORTADA   los armonicos propios de esa nota caen 10 dB o mas, entera o desde esa hora. Si no tiene propios que
                 se oigan, se mira por todos los suyos, con 4,5 dB («en armonicos que comparte»): la hora es segura, pero
                 la nota puede ser otra del mismo acorde
  nota de mas    al reves: suena en la nueva y no en las buenas. No es falla: puede ser la polifonia que se gano

Las grabaciones nunca son iguales muestra a muestra (LFO, ruido y reloj cambian). Por eso cada hallazgo tiene que salir contra
TODAS las buenas, y las buenas se comparan antes entre ellas: esa linea dice cuantas falsas alarmas da este equipo hoy.
En el simulador halla 4 de cada 5 notas borradas a proposito, pero en tomas REALES (Elite, 25-dic) midio 253 de 456 y dejo pasar
una de las tres veces en que faltaba el Fa3 de la 2.7.7. Es una ayuda: decide el contador de notas quitadas del teclado (shed).
Solo necesita numpy."""
import argparse
import csv
import json
import os
import wave

import numpy as np

SUELO = 10 ** (-50 / 20)                                   # bajo esto no se busca nada: es silencio
SALTO = 9.0                                                # ms. El teclado lee el MIDI una vez por medio bufer (5,8 ms): dos tomas
#                                                            buenas se corren eso, a un lado y al otro, segun como caiga cada nota
BANDAS = [(60, 200), (200, 500), (500, 1200), (1200, 3000), (3000, 8000)]


def corre_max(x, r):
    """el maximo de x en +-r muestras (van Herk)"""
    w = 2 * r + 1
    n = len(x)
    y = np.concatenate([np.zeros(r, x.dtype), x, np.zeros(r + (-(n + 2 * r)) % w, x.dtype)]).reshape(-1, w)
    a = np.maximum.accumulate(y, 1).ravel()
    b = np.maximum.accumulate(y[:, ::-1], 1)[:, ::-1].ravel()
    return np.maximum(b[:n], a[w - 1:w - 1 + n])


def corre_min(x, r):
    return -corre_max(-x, r) if r else x


def media(x, w):
    c = np.concatenate([[0], np.cumsum(x, dtype=np.float64)])
    i = np.arange(len(x))
    a, b = np.maximum(i - w // 2, 0), np.minimum(i - w // 2 + w, len(x))
    return (c[b] - c[a]) / (b - a)


def db(x):
    return 20 * np.log10(np.maximum(x, 1e-7))


class Toma:
    def __init__(self, ruta):
        ruta = ruta[:-4] if ruta.endswith((".wav", ".json")) else ruta
        self.nombre = os.path.basename(ruta)
        with wave.open(ruta + ".wav") as f:
            if f.getsampwidth() != 2 or f.getnchannels() != 2:
                raise SystemExit("%s: tiene que ser estereo de 16 bits" % ruta)
            self.fs = f.getframerate()
            self.crudo = np.frombuffer(f.readframes(f.getnframes()), "<i2").reshape(-1, 2)
        with open(ruta + ".json", encoding="utf-8") as f:
            self.j = json.load(f)
        x = self.crudo.astype(np.float32) / 32768
        self.x = x - x.mean(0)
        fs = self.fs
        d2 = np.zeros(len(x), np.float32)
        d2[1:-1] = np.abs(np.diff(self.x, 2, axis=0)).max(1)
        self.d2 = d2
        self.d2_cerca = corre_max(d2, int(0.030 * fs))
        e = (self.x ** 2).sum(1) / 2
        self.corto = np.sqrt(np.maximum(media(e, int(0.0012 * fs)), 0))
        self.corto_min = corre_min(self.corto, int(0.030 * fs))
        self.nivel = np.sqrt(np.maximum(media(e, int(0.060 * fs)), 0))
        c, largo = self.crudo, np.zeros(len(x), np.float32)   # (cuanto dura, en muestras, el tramo quieto que pasa por cada una)
        for i, k in junta((c[1:] == c[:-1]).all(1), fs, 1.5 / fs):
            largo[i:k + 2] = k - i + 2
        self.quieto, self.quieto_cerca = largo, corre_max(largo, int(0.040 * fs))
        ms = fs // 1000 if fs % 1000 == 0 else fs / 1000
        k = (np.arange(int(len(x) / ms)) * ms).astype(int)
        h = np.sqrt(np.maximum(media((np.diff(self.x, axis=0, prepend=0) ** 2).sum(1), int(0.003 * fs)), 0))[k]
        fl = np.diff(np.log(h + 1e-4), prepend=np.log(h[0] + 1e-4))
        fl = np.maximum(np.concatenate([fl[2:], [0, 0]]) + fl, 0)
        self.golpes = np.minimum(fl, 1.0)                  # (ataques, uno por ms)

    def bandas(self):
        """dB por banda cada 50 ms, ventana de 100"""
        if not hasattr(self, "_b"):
            n, h = int(0.1 * self.fs), 0.05 * self.fs
            i = (np.arange(int((len(self.x) - n) / h)) * h).astype(int)
            v = np.hanning(n)[None, :, None].astype(np.float32)
            f = np.fft.rfftfreq(n, 1 / self.fs)
            r = np.zeros((len(i), len(BANDAS) + 1))
            for a in range(0, len(i), 200):
                s = (np.abs(np.fft.rfft(self.x[i[a:a + 200, None] + np.arange(n)] * v, axis=1)) ** 2).sum(2)
                r[a:a + 200, 0] = s[:, f > 30].sum(1)
                for k, (lo, hi) in enumerate(BANDAS):
                    r[a:a + 200, k + 1] = s[:, (f >= lo) & (f < hi)].sum(1)
            self._b = 10 * np.log10(r / (n * n * 0.1875) + 1e-12)
        return self._b


def corrida(a, b, tope):
    """cuantos ms hay que correr b para que calce con a, en +-tope; y cuanto calza"""
    n = len(a) + len(b)
    f = 1 << (n - 1).bit_length()
    c = np.fft.irfft(np.fft.rfft(b - b.mean(), f) * np.conj(np.fft.rfft(a - a.mean(), f)), f)
    c = np.concatenate([c[-tope:], c[:tope + 1]])
    c = np.convolve(c, [0.5, 1, 0.5], "same")
    k = int(np.argmax(c))
    return k - tope, c[k] / 2 / (np.sqrt(((a - a.mean()) ** 2).sum() * ((b - b.mean()) ** 2).sum()) + 1e-9)


class Par:
    """la hora de b para cada hora de a, y los saltos del reloj"""

    def __init__(self, a, b):
        if a.fs != b.fs:
            raise SystemExit("%s va a %d Hz y %s a %d: grabarlas igual" % (a.nombre, a.fs, b.nombre, b.fs))
        g, self.calce = corrida(a.golpes, b.golpes, min(20000, len(a.golpes) // 2))
        paso, ancho, t, o = 1000, 6000, [], []
        for i in range(0, len(a.golpes) - ancho, paso):
            j = i + g
            if j < 60 or j + ancho + 60 > len(b.golpes):
                continue
            d, c = corrida(a.golpes[i:i + ancho], b.golpes[j:j + ancho], 60)
            if c > 0.2:
                t.append(i + ancho / 2)
                o.append(g + d)
        self.t, o = np.array(t, float), np.array(o, float)
        if len(o) < 5:
            raise SystemExit("%s y %s no parecen el mismo pasaje" % (a.nombre, b.nombre))
        v = np.concatenate([np.full(3, o[0]), o, np.full(3, o[-1])])
        self.o = np.median(np.lib.stride_tricks.sliding_window_view(v, 7), 1)
        p = 0.0                                            # (deriva de los relojes: recta por los puntos sin los que se apartan)
        for _ in range(4):
            r = self.o - p * self.t
            q = np.abs(r - np.median(r)) < 4
            p = np.polyfit(self.t[q], self.o[q], 1)[0] if q.sum() > 10 else 0.0
        self.saltos = []
        k6 = np.arange(6, len(o) - 6)
        paso6 = np.array([np.median(o[k:k + 6]) - np.median(o[k - 6:k]) for k in k6]) if len(k6) else np.zeros(0)
        paso6 = paso6 - np.median(paso6) if len(k6) else paso6    # (cuanto salta en 6 s, descontada la deriva)
        firme = [max(np.ptp(np.sort(o[k:k + 6])[1:-1]), np.ptp(np.sort(o[k - 6:k])[1:-1])) <= 2.5 for k in k6]
        paso6 = np.where(firme, paso6, 0) if len(k6) else paso6   # (sin ataques claros la hora baila: no se cree)
        while len(paso6) and np.abs(paso6).max() >= SALTO:
            z = int(np.argmax(np.abs(paso6)))
            self.saltos.append((self.t[k6[z]] / 1000, float(paso6[z])))
            paso6[max(0, z - 8):z + 9] = 0
        self.deriva = p * 1e6

    def en_b(self, s):
        """segundos de a -> segundos de b"""
        s = np.asarray(s, float)
        return s + np.interp(s * 1000, self.t, self.o) / 1000

    def en_a(self, s):
        s = np.asarray(s, float)
        return s - np.interp(s * 1000 - self.o[0], self.t, self.o) / 1000


def junta(m, fs, hueco):
    """indices marcados -> [(primero, ultimo)]"""
    i = np.nonzero(m)[0]
    if not len(i):
        return []
    c = np.nonzero(np.diff(i) > hueco * fs)[0]
    return list(zip(i[np.concatenate([[0], c + 1])], i[np.concatenate([c, [len(i) - 1]])]))


def en(v, i):
    return v[np.clip(i, 0, len(v) - 1)]


def clics(b, buenas, pares):
    fs, r = b.fs, int(0.0015 * b.fs)
    pico = b.d2 >= corre_max(b.d2, r) - 1e-12
    c = np.nonzero(pico & (b.d2 > 0.003) & (b.d2 > 0.02 * b.nivel))[0]
    ev = []
    for i in c:
        q = max(float(en(a.d2_cerca, int(p.en_a(i / fs) * fs))) for a, p in zip(buenas, pares))
        if b.d2[i] > 1.8 * q and not (ev and i / fs - ev[-1][0] < 0.03):
            ev.append((i / fs, "CLIC", "%.0f dB sobre las buenas, salto %.1f dBFS" % (db(b.d2[i]) - db(q), db(b.d2[i]))))
    return ev


def huecos(b, buenas, pares):
    fs, ev = b.fs, []
    x = b.crudo
    quieto = b.quieto >= 0.0006 * fs
    cand = quieto | (b.corto < 0.18 * np.minimum(en(b.nivel, np.arange(len(x)) - int(0.05 * fs)), en(b.nivel, np.arange(len(x)) + int(0.05 * fs))))
    fuerte = np.minimum(corre_max(b.nivel[::-1], 1)[::-1], 1)
    cand &= (en(fuerte, np.arange(len(x)) - int(0.05 * fs)) > SUELO) & (en(fuerte, np.arange(len(x)) + int(0.05 * fs)) > SUELO)
    for i, k in junta(cand, fs, 0.0015):
        largo = (k - i + 1) / fs
        if not 0.0006 <= largo <= 0.06:
            continue
        m = float(b.corto[i:k + 1].min())
        q = quieto[i:k + 1].sum() >= 0.0006 * fs
        z = [en(a.corto_min, int(p.en_a((i + k) / 2 / fs) * fs)) for a, p in zip(buenas, pares)]
        if q:                                              # (la Yei calla unos 20 ms al cambiar de sonido, y hay ondas planas)
            q = b.quieto[i:k + 1].max() > 2 * max(float(en(a.quieto_cerca, int(p.en_a((i + k) / 2 / fs) * fs))) for a, p in zip(buenas, pares))
        if q or m < 0.06 * min(z):
            ev.append((i / fs, "HUECO", "%.1f ms, %s" % (largo * 1000 + (0 if q else 1.2), "audio quieto" if q else "%.0f dB bajo las buenas" % (db(min(z)) - db(m)))))
    return ev


def niveles(b, buenas, pares):
    """-> eventos, y la diferencia general de nivel"""
    B, ds = b.bandas(), []
    t = np.arange(len(B)) * 0.05 + 0.05
    for a, p in zip(buenas, pares):
        A = a.bandas()
        u = (p.en_a(t) - 0.05) / 0.05
        A = np.stack([np.interp(u, np.arange(len(A)), A[:, k]) for k in range(A.shape[1])], 1)
        piso = -50
        d = np.where((A > piso - 6) | (B > piso - 6), np.maximum(B, piso - 12) - np.maximum(A, piso - 12), np.nan)
        d -= np.nanmedian(d[:, 0])
        ds.append((d, np.nanmedian((B - A)[A[:, 0] > piso, 0]), A))
    ev = []
    suave = [np.stack([media(np.nan_to_num(d[:, k]), 7) for k in range(d.shape[1])], 1) for d, _, _ in ds]
    s = np.stack(suave)
    menor = np.where((s > 0).all(0), s.min(0), np.where((s < 0).all(0), s.max(0), 0))   # (lo que se cumple contra todas)
    marca = np.zeros(len(B), bool)
    marca |= np.abs(menor[:, 0]) > 3
    peso = np.maximum(B[:, 1:], np.max([A for _, _, A in ds], 0)[:, 1:]) > np.maximum(B[:, :1], ds[0][2][:, :1]) - 20
    banda = (np.abs(menor[:, 1:]) > 6) & peso              # (una banda que aporta, no un resto a -30 dB)
    marca |= banda.any(1)
    for i, k in junta(marca, 20, 0.11):
        if (k - i + 1) * 0.05 < 0.3:
            continue
        z = menor[i:k + 1]
        tot = z[np.argmax(np.abs(z[:, 0])), 0]
        q = int(np.argmax(np.abs(z[:, 1:]).max(0)))
        ban = z[np.argmax(np.abs(z[:, q + 1])), q + 1]
        ev.append((t[i], "NIVEL", "%+.1f dB en total, %+.1f dB entre %d y %d Hz, por %.1f s" % ((tot, ban) + BANDAS[q] + ((k - i + 1) * 0.05,))))
    return ev, float(np.median([g for _, g, _ in ds]))


def f_de(n):
    return 440 * 2 ** ((n - 69) / 12)


def atraso(a):
    """segundos entre la hora del guion y la de la grabacion"""
    g = np.zeros(len(a.golpes))
    for e in a.j["notas"]:
        if int(e["ini"]) < len(g):
            g[int(e["ini"])] = 1
    d, _ = corrida(np.convolve(g, np.ones(5), "same"), a.golpes, 1500)
    return d / 1000


def armonicos(notas, lejos=9.5):
    """de cada nota, sus armonicos, y cuales son propios: ninguna otra que suene a la vez los pisa (tampoco su suboctava, que casi
    todos llevan). 9,5 Hz es lo que separa la ventana de 0,2 s"""
    r = []
    for e in notas:
        g = f_de(e["n"])
        otros = np.array([f_de(o["n"]) / 2 * h for o in notas if o is not e and o["ini"] < e["fin"] + 200 and o["fin"] + 200 > e["ini"]
                          for h in range(1, 25)] or [0.0])
        f = np.array([g * h for h in range(1, 13) if g * h < 6000])
        r.append((f, np.array([np.abs(otros - v).min() > max(lejos, 0.011 * v) for v in f])))
    return r


VN = 0.2


def mide_nota(a, fs_arm, t):
    """nivel (dB) de cada armonico en la ventana que parte en t, y cuanto sobresale de lo que lo rodea"""
    n = int(VN * a.fs)
    i = int(t * a.fs)
    if i < 0 or i + n > len(a.x):
        return None
    c = a.__dict__.setdefault("_espectros", {})            # (las notas de un acorde miran las mismas ventanas)
    if i not in c:
        if len(c) > 200:
            c.clear()
        c[i] = np.abs(np.fft.rfft(a.x[i:i + n] * np.hanning(n)[:, None], 2 * n, axis=0)).max(1) / (n / 4)
    s = c[i]
    paso = a.fs / (2 * n)
    r = []
    for f in fs_arm:
        k, w = int(round(f / paso)), max(1, int(0.005 * f / paso))
        v = s[k - w:k + w + 1].max()
        r.append((v, v / (np.median(s[max(1, k - w - 16):k + w + 17]) + 1e-9)))
    return db(np.array(r))


def cambio(A, B, general):
    """dB que cambia una nota: la mediana de sus armonicos que se oyen en A; nan si ninguno"""
    u = (A[:, 1] > 7) & (A[:, 0] > -68) & (A[:, 0] > A[:, 0].max() - 24)
    return np.median((B - A)[u, 0]) - general if u.any() else np.nan


def notas(b, buenas, pares, atrasos):
    """cada nota por sus armonicos propios, ventana a ventana; si no tiene o no se oyen, por todos los suyos, en promedio de la nota
    y con un limite mas bajo: ahi las otras notas tapan parte de la caida"""
    base = b.j["notas"]
    ev, medidas = [], 0
    b.desvios, b.tapadas, b.sin_medir = [], 0, []
    for e, (fa, propio) in zip(base, armonicos(base)):
        t0 = np.arange(e["ini"] + 30, e["fin"] - 1000 * VN + 60, 100) / 1000
        filas = [[(mide_nota(a, fa, t + l), mide_nota(b, fa, float(p.en_b(t + l)))) for t in t0] for a, p, l in zip(buenas, pares, atrasos)]
        filas = [[z if z[0] is not None and z[1] is not None else None for z in f] for f in filas]
        t = lambda k: float(pares[0].en_b(t0[k] + atrasos[0]))  # noqa: E731
        nn = "%s%d (%d)" % ("C C# D D# E F F# G G# A A# B".split()[e["n"] % 12], e["n"] // 12 - 1, e["n"])
        with np.errstate(all="ignore"):
            c = np.array([[(np.nan, np.nan) if z is None or not propio.any() else (
                cambio(z[0][propio], z[1][propio], b.general), -cambio(z[1][propio], z[0][propio], -b.general)) for z in f] for f in filas], float)
            falta, sobra = np.max(c[:, :, 0], 0), np.min(c[:, :, 1], 0)    # (nan si en alguna de las buenas no se oye)
        q = np.nonzero(~np.isnan(falta))[0]
        hallado = None
        if len(q):
            medidas += 1
            b.desvios.append(float(np.median(c[:, q, 0].mean(0))))   # (contra el promedio de las buenas)
            cae = falta[q] < -10
            k = len(q)
            while k and cae[k - 1]:
                k -= 1
            if cae.mean() >= 0.8:
                hallado = (t(q[0]), "NOTA FALTA", "%s, %.0f dB menos" % (nn, -np.median(falta[q])))
            elif len(q) - k >= CORTE:
                hallado = (t(q[k]) + VN / 2, "NOTA CORTADA", "%s, %.0f dB menos desde aqui" % (nn, -np.median(falta[q[k:]])))
            elif (np.where(np.isnan(sobra), 0, sobra) > 10).mean() >= 0.7:
                hallado = (t(0), "nota de mas", "%s, %.0f dB mas" % (nn, np.nanmedian(sobra)))
        if hallado is None and len(q) < 0.6 * len(t0):       # por todos sus armonicos
            def junto(k0, k1):
                """el cambio contra la buena mas cercana, de la ventana k0 a la k1; None si no se oye en todas"""
                v = []
                for f in filas:
                    z = [w for w in f[k0:k1] if w is not None]
                    if len(z) < 2:
                        return None
                    P = [db(np.sqrt(np.mean([10 ** (w[j][:, 0] / 10) for w in z], 0))) for j in (0, 1)]
                    s = np.median([w[0][:, 1] for w in z], 0)
                    v.append(cambio(np.stack([P[0], s], 1), np.stack([P[1], s], 1), b.general))
                return None if np.isnan(v).any() else max(v)

            n = len(t0)
            v = junto(0, n)
            if v is not None:
                medidas += not len(q)
                b.tapadas += not len(q)
                fin = [(junto(n - m, n), m) for m in (2, n // 2) if n >= 5]
                fin = [(x, m) for x, m in fin if x is not None and x < TAPADA - 2 and (junto(0, n - m) or 0) > x / 2]
                if v < TAPADA and not fin:
                    hallado = (t(0), "NOTA FALTA", "%s, %.0f dB menos en armonicos que comparte" % (nn, -v))
                elif fin:
                    hallado = (t(n - fin[-1][1]) + VN / 2, "NOTA CORTADA", "%s, %.0f dB menos desde aqui en armonicos que comparte" % (nn, -fin[-1][0]))
            elif not len(q):
                b.sin_medir.append(nn)
        if hallado:
            ev.append(hallado)
    return ev, medidas, len(base)


CORTE, TAPADA = 2, -4.5


def compara(b, buenas):
    pares = [Par(a, b) for a in buenas]
    atr = [a.atraso for a in buenas]
    ev, b.general = niveles(b, buenas, pares)
    p = pares[0]
    s = [z for z in p.saltos if all(any(abs(z[0] - y[0]) < 5 and abs(y[1] - z[1]) < 4 for y in o.saltos) for o in pares)]
    ev += [(float(p.en_b(t)), "AUDIO PERDIDO", "%+.0f ms, cerca de esa hora (+-3 s)" % d) for t, d in s]
    h = huecos(b, buenas, pares)
    c = [z for z in clics(b, buenas, pares) if not any(abs(z[0] - y[0]) < 0.02 for y in h)]
    n, med, tot = notas(b, buenas, pares, atr)
    ev = sorted(ev + h + c + n)
    res = {"tapadas": b.tapadas, "sin": b.sin_medir, "calce": min(q.calce for q in pares), "deriva": p.deriva, "general": b.general, "medidas": med, "notas": tot,
           "desvio": tuple(np.percentile(np.abs(b.desvios), (50, 95))) if b.desvios else (0, 0)}
    return ev, res


def tramo(b, buena, p, t):
    g = (float(p.en_a(t)) - buena.atraso) * 1000
    for x in b.j["tramos"]:
        if x["ini"] - 100 <= g < x["fin"]:
            return x["nombre"]
    return "entre tramos"


ORDEN = ("CLIC", "HUECO", "AUDIO PERDIDO", "NIVEL", "NOTA FALTA", "NOTA CORTADA", "nota de mas")


def cuenta(ev):
    return "  ".join("%s %d" % (k.lower(), sum(e[1] == k for e in ev)) for k in ORDEN)


def quietos(b):
    """el audio USB repite el ultimo cuadro cuando el equipo no alcanzo a dar otro: tramos de 0,4 ms o mas, los dos canales iguales"""
    r = []
    for i, k in junta(b.quieto >= 0.0004 * b.fs, b.fs, 0.0015):
        antes, desp = b.crudo[max(0, i - 40):i + 1].astype(int), b.crudo[k:k + 40].astype(int)
        niv = float(b.nivel[i])
        if niv > 10 ** (-45 / 20) and k - i < 0.06 * b.fs and np.ptp(antes, 0).max() > 8:
            r.append((i / b.fs, (k - i + 1) / b.fs * 1000, db(niv), int(np.abs(np.diff(desp, axis=0)).max(initial=0))))
    return r


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--quietos", nargs="+")
    a.add_argument("--buenas", nargs="+")
    a.add_argument("--nuevas", nargs="+")
    a.add_argument("--tabla")
    o = a.parse_args()
    if o.quietos:
        for x in map(Toma, o.quietos):
            x.atraso, v, c = atraso(x), quietos(x), x.j.get("contadores") or {}
            print("%s: %d veces quieto, de ellas %d de 1 ms o mas. late %s, shed %s" % (
                x.nombre, len(v), sum(q[1] >= 1 for q in v), c.get("late", c.get("audio_late", "?")), c.get("shed", c.get("voices_shed", "?"))))
            for t, ms, n, _ in v[:60]:
                g = (t - x.atraso) * 1000
                print("  %d:%06.3f  %.2f ms, nivel %.0f dBFS  [%s]" % (t // 60, t % 60, ms, n, next(
                    (z["nombre"] for z in x.j["tramos"] if z["ini"] - 100 <= g < z["fin"]), "entre tramos")))
        return
    if not o.buenas or not o.nuevas:
        a.error("faltan --buenas y --nuevas, o --quietos")
    A, B = [Toma(x) for x in o.buenas], [Toma(x) for x in o.nuevas]
    guion = A[0].j["eventos"]
    for x in A + B:
        x.atraso = atraso(x)
        if x.j["eventos"] != guion:
            raise SystemExit("%s es otro pasaje" % x.nombre)
        if x.j.get("bateria") != A[0].j.get("bateria"):
            print("OJO: %s tiene otra bateria que %s: los golpes no se pueden comparar" % (x.nombre, A[0].nombre))
        if x.j.get("cortes_captura"):
            print("OJO: %s tiene %d cortes que pueden ser del Mac: repetir esa toma" % (x.nombre, x.j["cortes_captura"]))
        if x.j.get("contadores"):
            print("%s: %s  %s" % (x.nombre, x.j["info"], "  ".join("%s %s" % z for z in x.j["contadores"].items())))
    if len(A) > 1:
        print("\nLas buenas entre ellas (son falsas alarmas):")
        for x in A:
            ev, r = compara(x, [y for y in A if y is not x])
            print("  %s: %s" % (x.nombre, cuenta(ev)))
            print("      nivel de cada nota: la mitad a menos de %.1f dB, 95 de cada 100 a menos de %.1f" % r["desvio"])
    else:
        print("\nOJO: con una sola buena hay mas falsas alarmas. Mejor tres.")
    filas, todas = [], []
    for x in B:
        ev, r = compara(x, A)
        p = Par(A[0], x)
        print("\n%s contra %s" % (x.nombre, ", ".join(y.nombre for y in A)))
        print("  calce %.2f, deriva %.0f por millon, nivel general %+.1f dB, notas medidas %d de %d (%d solo por armonicos que comparten)%s" % (
            r["calce"], r["deriva"], r["general"], r["medidas"], r["notas"], r["tapadas"], "; sin medir: " + ", ".join(r["sin"]) if r["sin"] else ""))
        print("  nivel de cada nota: la mitad a menos de %.1f dB, 95 de cada 100 a menos de %.1f" % r["desvio"])
        print("  " + cuenta(ev))
        z = [(float(p.en_a(t)), t, k, d) for t, k, d in ev]
        todas.append(z)
        for g, t, k, d in z:
            f = {"toma": x.nombre, "minuto": "%d:%06.3f" % (t // 60, t % 60), "que": k, "detalle": d, "tramo": tramo(x, A[0], p, t)}
            filas.append(f)
            print("  %(minuto)s  %(que)-13s %(detalle)s  [%(tramo)s]" % f)
    if len(B) > 1:
        rep = [z for z in todas[0] if z[2] != "nota de mas" and all(any(abs(z[0] - y[0]) < 0.15 and y[2] == z[2] for y in q) for q in todas[1:])]
        print("\nSe repiten en todas las nuevas, a la misma hora: %d" % len(rep))
        for g, t, k, d in rep:
            print("  %d:%06.3f  %s  %s" % (t // 60, t % 60, k, d))
    if o.tabla:
        with open(o.tabla, "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, ["toma", "minuto", "que", "detalle", "tramo"])
            w.writeheader()
            w.writerows(filas)


if __name__ == "__main__":
    main()
