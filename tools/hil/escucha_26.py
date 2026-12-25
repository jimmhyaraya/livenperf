#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF 2.6: una pasada de unos 2 minutos para que una persona escuche con audifonos si hay clics, golpes o cortes.

  escucha_26.py --jim-dijo-si                   (o --emulador livenperf.wasm para probar el guion)

SUENA y cambia el sonido vivo; no escribe presets ni bancos. La pantalla muestra el sonido de cada parte."""
import argparse
import time
import wave

import numpy as np

from cpu_motores import BLOQUE_US, CC_EFECTO, CC_PUNCH, DUMP, NFX
from medicion_26 import OCHO, PUNCH, Medidor
from targets import FS, PORT_RE, EmuTarget, FM1Target

A = [[48, 55, 60, 64], [45, 52, 57, 60], [41, 48, 53, 57], [43, 50, 55, 59]]
AGUDAS = [[72], [76], [79], [84], [88], [91], [96]]


def que_hay(r, colas):
    """cada cola en tramos de 0,2 s: nivel, la frecuencia que mas suena y cuanto pesa en el tramo; hasta 1,5 s despues de la cola"""
    N = FS // 5
    for ini, son, k, ms in colas:
        print("cola de %s, acorde %d, a los %.1f s" % (son, k, ini))
        for i in range(ms // 200 + 7):
            z = r[int(ini * FS) + i * N:int(ini * FS) + (i + 1) * N].mean(1)
            if len(z) < N:
                break
            S = np.abs(np.fft.rfft(z * np.hanning(N))) ** 2
            S[:4] = 0
            f = int(np.argmax(S))
            print("   +%.1f s  %7.1f dBFS  %6d Hz  %3d %%" % (
                i * 0.2, 20 * np.log10(np.sqrt((z ** 2).mean()) / 32768 + 1e-9), f * FS // N, 100 * S[max(0, f - 2):f + 3].sum() / (S.sum() + 1e-9)))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--pasos", default="1,2,3,4,5,6,7", help="solo estos pasos; 8: ocho J-106 con chorus, dejando apagar la nota; "
                   "10: TONE a la izquierda; 11: lo mismo, cuatro presets a -40")
    a.add_argument("--graba", metavar="WAV", help="graba lo que suena por el audio USB y dice que hay en cada cola")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    m = Medidor(t, 1, "escucha-26")
    pasos = {int(x) for x in o.pasos.split(",")}
    partes, colas, rec = [], [], None
    if o.graba and o.emulador:                            # (el emulador entrega el audio en cada espera)
        t.wait = lambda ms: partes.append(t.record(ms))
    elif o.graba:
        import sounddevice as sd
        dev = next(k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"]))
        rec = sd.rec(int(180 * FS), samplerate=FS, channels=2, dtype="int16", device=dev)
    t0 = time.time()

    def ahora():
        return sum(len(x) for x in partes) / FS if partes else time.time() - t0

    def cuenta(que):
        """lo que paso desde la cuenta anterior, y que sonaba"""
        s, d = t.stats(), m.q.pide(DUMP) or b"\0\0"
        e, p = d[0], d[1]
        print("     %-10s %s  pico %5.1f  voces %s  late %d  shed %d  erases %d  writes %d" % (
            que, (m.tabla.get(e) or {p: "?"})[p] if p < len(m.tabla.get(e, ())) else "motor %d preset %d" % (e, p),
            100 * s.get("audio_max_us", 0) / BLOQUE_US, s.get("voices"), s.get("late", 0), s.get("shed", 0), s.get("erases", 0), s.get("flash_writes", 0)), flush=True)
        t.stats(clear=True)                               # (con clear responde ya en cero)

    def toca(acordes, ms, cola=500):
        for i, x in enumerate(acordes):
            m.notas(x, 100)
            t.wait(ms)
            m.notas(x, 0)
            colas.append((ahora(), son[0], i + 1, cola))
            t.wait(cola)
            cuenta("acorde %d" % (i + 1))

    son = [""]

    def caso(n, nombre, motor):
        x = m.busca(nombre, motor)
        son[0] = "%d %s" % (n, nombre)
        print("%d  %s" % (n, nombre), flush=True)
        t.wait(1500)
        if x:
            m.q.carga(*x)
        t.wait(1000)
        cuenta("carga")

    try:
        if 1 in pasos:
            caso(1, "RAIN PLUCK", 14)
            toca(A, 900)
        if 2 in pasos:
            caso(2, "LOW MIST", 14)
            toca(A[:2] + [OCHO], 2200, 800)
        if 3 in pasos:
            caso(3, "E-PIANO", 27)
            toca(A, 1300)
        if 4 in pasos:
            caso(4, "SYNC SWEEP", 13)
            toca(AGUDAS, 700, 80)
        if 5 in pasos:
            caso(5, "SHINE PAD", 28)
            toca(A[:2] + [OCHO], 2200, 800)
        if 6 in pasos:
            caso(6, "XMOD BASS", 27)
            toca([[36], [36], [43], [41], [36], [48]], 450, 120)
        if 7 in pasos:
            caso(7, "RAIN PLUCK", 14)
            m.play(True)
            cuenta("PLAY")
            toca(A * 2, 1100, 200)
            for fx in ("GATE", "AUTO-PAN", "KILL MID"):
                print("   PUNCH", fx, flush=True)
                m.q.cc(CC_EFECTO, (PUNCH[fx] * 128 + NFX - 1) // NFX)
                m.notas(A[0], 100)
                t.wait(1500)
                m.q.cc(CC_PUNCH, 127)
                t.wait(2500)
                m.q.cc(CC_PUNCH, 0)
                t.wait(1500)
                m.notas(A[0], 0)
                t.wait(500)
                cuenta(fx)
            m.play(False)
            t.wait(1500)
        if 8 in pasos:                                    # J-106 con chorus: la nota apretada hasta apagarse, y su cola
            for i, nombre in enumerate(("RAIN PLUCK", "WOOD KEYS", "REED KEYS", "HARD STAB", "HOUSE CHRD", "CHORUS PAD", "PULSE HAZE", "LOW MIST")):
                caso(i + 1, nombre, 14)
                toca(A[:2], 3500, 2000)
        if 9 in pasos:
            caso(9, "TINE EP", 9)
            toca(A[:2], 3500, 2000)
        if 10 in pasos:                                   # RUIDO-03: TONE a la izquierda, la nota se suelta y se oye su final
            m.parte(0)
            m.filtrado = True
            for i, (nombre, e, tono) in enumerate((("DRY PLUCK", 14, -63), ("DRY PLUCK", 14, -40), ("TINE EP", 9, -40), ("ANTHEM", 22, -40))):
                caso(i + 1, nombre, e)
                m.filtros(tono, 0, 0)
                print("     TONE %d" % tono, flush=True)
                toca([[36, 43, 48]] * 2, 600, 2500)
        if 11 in pasos:                                   # el pitido de la cola (QA, 956abb94): los presets donde mas se oia
            m.parte(0)
            m.filtrado = True
            for i, nombre in enumerate(("DRY PLUCK", "VELVET PAD", "SLOW SWEEP", "GLASS BOWL")):
                caso(i + 1, nombre, next((e for e, n in m.tabla.items() if nombre in n), 14))
                m.filtros(-40, 0, 0)
                toca([[36, 43, 48]] * 2, 600, 3500)
        x = m.busca("E-PIANO", 27)
        if x:
            m.q.carga(*x)
        if o.graba:
            if rec is not None:
                t.wait(500)
                n = int(ahora() * FS)
                sd.stop()
                r = rec[:n]
            else:
                r = np.concatenate(partes)
            with wave.open(o.graba, "wb") as f:
                f.setnchannels(2)
                f.setsampwidth(2)
                f.setframerate(FS)
                f.writeframes(np.ascontiguousarray(r).astype("<i2").tobytes())
            que_hay(np.asarray(r, float), colas)
    finally:
        m.filas = []
        m.cierra()


if __name__ == "__main__":
    main()
