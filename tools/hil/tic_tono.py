#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El tic que deja TONE a la izquierda cuando la nota termina de apagarse (RUIDO-03): el salto aislado mas grande de la cola.

  tic_tono.py --jim-dijo-si [--preset "9:TINE EP"] [--tono 0,-20,-40,-63]     por el audio USB
  tic_tono.py --emulador livenperf.wasm ...                                  la referencia digital
SUENA y cambia el sonido vivo; no guarda audio (con --graba CARPETA, un WAV por caso), solo escribe cifras. Un salto es aislado si pasa 8 veces a todo lo que hay de
1 a 15 ms antes y despues. dBFS del salto de una muestra a la otra; "ninguno" si no hay sobre 2 pasos de 16 bits.
Cola: cuanto dura sin llegar a 0 cuando ya no pasa de 2 pasos (-84 dBFS), y ahi el tono mas fuerte entre 250 Hz y 8 kHz. Es para
comparar dos versiones: un filtro que deja un pitido alarga esa cola y le pone su frecuencia de corte (QA, 956abb94: DRY PLUCK
con TONE -40, 1.470 Hz a -98 dBFS). En --preset el motor se puede omitir: VELVET PAD."""
import argparse
import os
import threading
import wave

import numpy as np

from cpu_motores import SET, Equipo, s14, v14
from medicion_26 import G_FILT, P_TFLT, TRACK, TRACK_PARAM
from targets import FS, EmuTarget, FM1Target, TargetError

NOTAS = [36, 43, 48]


def salto(m):
    """(indice, tamano) del salto aislado mas grande"""
    d = np.abs(np.diff(m.astype(np.int64)))
    for i in np.argsort(d)[::-1][:4000]:
        if d[i] <= 2:
            break
        cerca = np.concatenate([d[max(0, i - 660):max(0, i - 44)], d[i + 44:i + 660]])
        if len(cerca) > 600 and d[i] > 8 * max(1, cerca.max()):
            return int(i), int(d[i])
    return None


def cola(m):
    """segundos sin llegar a 0 con 2 pasos o menos, y Hz y dBFS del tono mas fuerte ahi"""
    N = FS // 10
    z = [m[i:i + N].astype(float) for i in range(0, len(m) - N, N)]
    z = [x for x in z if 0 < np.abs(x).max() <= 2]
    if not z:
        return 0.0, 0, -180.0
    S = sum(np.abs(np.fft.rfft((x - x.mean()) * np.hanning(N))) ** 2 for x in z) / len(z)
    k = 25 + int(np.argmax(S[25:800]))
    return len(z) / 10, k * 10, 10 * np.log10(S[k - 2:k + 3].sum() * 16 / 3 / N ** 2 / 32768 ** 2 + 1e-18)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--preset", default="14:DRY PLUCK,9:TINE EP,22:ANTHEM")
    a.add_argument("--tono", default="0,-20,-40,-63")
    a.add_argument("--graba", metavar="CARPETA")
    a.add_argument("--entera", action="store_true", help="graba desde antes de tocar: el instante de soltar queda dentro")
    o = a.parse_args()
    if o.entera and o.emulador:                             # (el puente pierde audio al recibir MIDI: daria saltos falsos)
        raise SystemExit("--entera es solo por USB")
    if o.graba:
        os.makedirs(o.graba, exist_ok=True)
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    q = Equipo(t, 1, 8)
    ns = {e: [x.strip().upper() for x in n] for e, n in q.motores() if n}

    def pone(cmd, x, v):
        b = q.pide(cmd, bytes(x) + v14(v))
        if b is None or s14(b, 2) != v:
            raise TargetError("filtro: pedido %d, quedo %s" % (v, b and s14(b, 2)))

    try:
        q.pide(TRACK, bytes([0]))
        pone(SET, (1, G_FILT), 0)
        for x in o.preset.split(","):
            n = x.split(":")[-1].strip().upper()
            e = x.split(":")[0] if ":" in x else next((e for e in ns if n in ns[e]), None)
            if e is None or n not in ns[int(e)]:
                print("NO ESTA:", x)
                continue
            for tono in map(int, o.tono.split(",")):
                q.carga(int(e), ns[int(e)].index(n.strip().upper()))
                pone(TRACK_PARAM, (0, P_TFLT), tono)
                t.wait(1500)
                partes, hilo = [], None
                if o.entera:
                    hilo = threading.Thread(target=lambda: partes.append(t.record(8000)))
                    hilo.start()
                    t.wait(1000)
                for k in NOTAS:
                    t.midi(0x90, k, 110)
                t.wait(600)
                for k in NOTAS:
                    t.midi(0x80, k, 0)
                if hilo:
                    hilo.join()
                r = (partes[0] if partes else None) if hilo else t.record(6000)
                if r is None:
                    raise SystemExit("sin audio USB")
                r = np.asarray(r)
                if o.graba:
                    with wave.open(os.path.join(o.graba, "%s_%d.wav" % (n.replace(" ", "-"), tono)), "wb") as f:
                        f.setnchannels(2)
                        f.setsampwidth(2)
                        f.setframerate(FS)
                        f.writeframes(np.ascontiguousarray(r).astype("<i2").tobytes())
                if o.entera:                                # (tambien el paso mas grande, aislado o no, y sus muestras)
                    d = np.abs(np.diff(r.astype(np.int64), axis=0))
                    i, c = np.unravel_index(int(np.argmax(d)), d.shape)
                    print("  paso mayor %.1f dBFS en la muestra %d (%.3f s), canal %d; suena desde %d; %s" % (
                        20 * np.log10(max(1, d[i, c]) / 32768), i, i / FS, c, int(np.argmax(np.abs(r).max(1) > 2)),
                        r[max(0, i - 20):i + 21, c].tolist()), flush=True)
                s = [salto(r[:, c]) for c in (0, 1)]
                s = max((x for x in s if x), key=lambda x: x[1], default=None)
                fin = np.abs(r[-8820:]).max()
                print("%-12s TONE %4d  %s  al final %d pasos  cola %.1f s, %5d Hz %6.1f dBFS" % ((
                    n, tono, "salto %6.1f dBFS a los %.2f s" % (20 * np.log10(s[1] / 32768), s[0] / 44100) if s else
                    "salto ninguno                ", fin) + cola(r[:, 0])), flush=True)
        pone(TRACK_PARAM, (0, P_TFLT), 0)
    finally:
        for k in NOTAS:
            t.midi(0x80, k, 0)
        t.close()


if __name__ == "__main__":
    main()
