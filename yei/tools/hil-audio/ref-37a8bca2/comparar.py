#!/usr/bin/env python3
"""Compara las grabaciones del teclado con la referencia. Necesita python3, numpy y analiza_audio.py.
  comparar.py ANALIZA_AUDIO.py GRABACIONES REFERENCIA INFORME [CSV]
    GRABACIONES  carpeta con NNN-loquesea.wav      REFERENCIA  la SALIDA de hacer-referencia.sh (ref/ y casos/)
    INFORME      carpeta nueva: NNN.txt y NNN.json por caso, y resumen.txt
    CSV          (si hay) los eventos con su instante real; si no, los del guion
Por que no analiza_audio.py --ref a secas: el alinea el primer sonido con la primera nota, y un preset de ataque lento
(J-106 2) sale hasta 100 ms corrido. Aqui el desfase sale de correlacionar la envolvente con la del render, y se le pasa
con --desfase. Ademas mira el nivel en tramos de 100 ms cada 50 ms: NIVEL = 6 dB o mas durante 150 ms o mas, ya igualada
la ganancia, y solo si se ve con la rejilla corrida 0, 12, 25 y 37 ms (un golpe seco en el borde de un tramo daba falsos)."""
import concurrent.futures
import importlib.util
import os
import re
import subprocess
import sys

import numpy as np

UMBRAL = 6.0


def db(a):
    return 20 * np.log10(np.maximum(a, 1e-7))


def env(x, fs, paso):                       # RMS por tramos de paso segundos, en la rejilla exacta de tiempo
    c = np.concatenate([[0.0], np.cumsum((x ** 2).mean(1))])
    i = np.round(np.arange(int(len(x) / fs / paso) + 1) * paso * fs).astype(int)
    i = i[i <= len(x)]
    return np.sqrt(np.maximum(np.diff(c[i]), 0) / np.diff(i))


def desfase(a, b):                          # envolventes de 1 ms -> cuantos ms va a detras de b (hasta 3 s)
    def f(e):
        d = np.maximum(db(e), max(db(e.max()) - 40, -65))
        return d - d.min()
    a, b = f(a), f(b)
    n = 1 << int(np.ceil(np.log2(len(a) + len(b))))
    r = np.fft.irfft(np.fft.rfft(a, n) * np.conj(np.fft.rfft(b, n)), n)
    lag = np.arange(-3000, 3001)
    return int(lag[np.argmax(r[lag])])


def nivel(x, fs, y, fy, ms):                # la grabacion ya corrida; lo que se ve con las cuatro rejillas
    k = int(round(abs(ms) * (fs if ms >= 0 else fy) / 1000))
    x, y = (x[k:], y) if ms >= 0 else (x, y[k:])
    R = [tramos(x[int(fs * o / 1000):], fs, y[int(fy * o / 1000):], fy, o) for o in (0, 12, 25, 37)]
    g, T = R[0]
    if g is None:
        return None, []
    T = [t for t in T if all(any(a < t[1] and b > t[0] for a, b, _ in q[1]) for q in R[1:])]
    return g, ["    [2] %8.1f ms  NIVEL           %+.1f dB contra el render durante %d ms" % (a + ms, d, b - a) for a, b, d in T]


def tramos(x, fs, y, fy, o):                # (desde, hasta, dB) de 100 ms cada 50 ms
    a, b = [np.sqrt((e[:-1] ** 2 + e[1:] ** 2) / 2) for e in (env(x, fs, 0.05), env(y, fy, 0.05))]
    n = min(len(a), len(b))
    a, b = db(a[:n]), db(b[:n])
    v = b > -45
    if v.sum() < 3:
        return None, []
    g = float(np.median(a[v] - b[v]))
    d, out, i = a - g - b, [], 0
    mal = (np.abs(d) >= UMBRAL) & (v | (a - g > -45))
    while i < n:
        j = i
        while j < n and mal[j]:
            j += 1
        if j - i >= 2:
            out.append((i * 50 + o, (j + 1) * 50 + o, float(np.median(d[i:j]))))
        i = max(j, i + 1)
    return g, out


def caso(t):
    an, wav, cid, ref, evs, inf = t
    s = importlib.util.spec_from_file_location("analiza_audio", an)
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    x, fs, _ = m.lee_audio(wav)
    x = x - x.mean(0)
    y, fy, _ = m.lee_audio(os.path.join(ref, "ref", cid + ".s16"))
    ms = desfase(env(x, fs, 0.001), env(y, fy, 0.001))
    g, N = nivel(x, fs, y, fy, ms)
    r = subprocess.run([sys.executable, an, wav, "--eventos", evs, "--ref", os.path.join(ref, "ref"), "--grabacion",
                        "--desfase", str(ms), "--json", os.path.join(inf, cid + ".json")],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    L = [q for q in r.stdout.splitlines() if not q.startswith("TOTAL")] + N
    if g is None:
        L.append("    [2] NIVEL: el render casi no suena; escuchar")
        N = N + ["?"]
    dist = bool(N) or any("DISTINTO-DEL-RENDER" in q for q in L)
    cab = "%s desfase %d ms, ganancia %s dB%s" % (cid, ms, "?" if g is None else "%.1f" % g, "  DIFERENTE" if dist else "")
    with open(os.path.join(inf, cid + ".txt"), "w", encoding="utf-8") as f:
        f.write("\n".join([cab] + L) + "\n")
    return cid, dist, r.returncode, "\n".join([cab] + L), g


def main(a):
    if len(a) not in (4, 5):
        raise SystemExit(__doc__)
    an, gra, ref, inf = [os.path.abspath(q) for q in a[:4]]
    evs = os.path.abspath(a[4]) if len(a) == 5 else os.path.join(ref, "casos")
    os.makedirs(inf, exist_ok=True)
    W = sorted(f for f in os.listdir(gra) if re.match(r"\d{3}\D.*\.wav$", f, re.I))
    hay = {f[:3] for f in W}
    falta = sorted(f[:3] for f in os.listdir(os.path.join(ref, "casos")) if f[:3] not in hay)
    T = [(an, os.path.join(gra, f), f[:3], ref, evs, inf) for f in W]
    with concurrent.futures.ProcessPoolExecutor() as ex:
        R = list(ex.map(caso, T))
    D = [r[0] for r in R if r[1]]
    G = [r[4] for r in R if r[4] is not None]
    med = float(np.median(G)) if G else 0.0
    raro = ["%s (%+.1f)" % (r[0], r[4] - med) for r in R if r[4] is not None and abs(r[4] - med) > 2]
    E = [r[0] for r in R if r[2]]
    fin = ["TOTAL %d grabaciones, sin grabar %d: %s" % (len(R), len(falta), " ".join(falta) or "-"),
           "DIFERENTES del render: %d: %s" % (len(D), " ".join(D) or "-"),
           "ganancia mediana %.1f dB; casos a mas de 2 dB de ella: %s" % (med, " ".join(raro) or "-"),
           "el analizador fallo en: %s" % (" ".join(E) or "-")]
    with open(os.path.join(inf, "resumen.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(fin + [""] + [r[3] for r in R]) + "\n")
    print("\n".join(fin))
    return 1 if E else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
