#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El pasaje para comparar un nucleo contra dos, o una version contra otra: lo toca y lo graba por el audio USB.

  pasaje_nucleos.py --jim-dijo-si --salida A1                 LIVEnPERF: A1.wav y A1.json (2 min 55 s)
  pasaje_nucleos.py --jim-dijo-si --yei --salida Y1           Yei Edition (2 min 51 s). Con --serie /dev/cu.X suma sus contadores
  pasaje_nucleos.py --emulador livenperf.wasm --salida E1     lo mismo en el simulador; --corrida MS corre la fase de los LFO
  pasaje_nucleos.py --lista [--yei]                           los tramos y sus sonidos, sin tocar nada
      --sonido         el otro pasaje: 10 sonidos, acordes de 4, 5 y 6 notas solos, sin pedal, bateria ni robo de voces, para
                       juzgar el sonido aparte de la carga (LIVEnPERF y Yei, 2 min 52 s)
      --pausa 3000     ms de mas entre cargar el primer sonido y su primer acorde: LIVEnPERF guarda el cambio de sonido antes
                       de 1 s si llevaba 3 s callado, y sin la pausa el borrado puede caer sobre ese acorde
      --solo 1,3       solo esos sonidos        --port TEXTO   --audio N

Por cada sonido, unos 29 s (21 en la Yei, que va sin bateria): 1) acordes de 4, 5, 6 y 8 notas solos; 2) los mismos con bateria; 3) pedal de sustain y 14 notas
seguidas, para que haya robo de voces, con bateria; 4) un acorde de 8 con cambio de sonido mientras suena, dos veces.
SUENA y cambia el sonido vivo de la parte 1. No escribe presets ni bancos, y no usa PLAY: la bateria son notas del canal 10.
No tocar el teclado ni MASTER entre las grabaciones que se van a comparar. Se comparan con compara_nucleos.py."""
import argparse
import json
import os
import sys
import time
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as L  # noqa: E402

# (sonido, motor, al que cambia, motor). El J-106 primero: es el primero que se reparte
LNP = [("HARD STAB", 14, "CHORUS PAD", 14), ("REED KEYS", 14, "WIDE STRNG", 14), ("INIT", 14, "HOUSE CHRD", 14),
       ("E-PIANO", 27, "STRINGS", 27), ("MELLOW KEY", 28, "POLY STRGS", 28), ("ANTHEM", 22, "HARD STAB", 14)]
YEI = [("Brass III", 13, "Organ I", 13), ("Piano I", 13, "Brass", 13), ("Strings III", 13, "Brass+Strings", 13),
       ("Synth Pad", 13, "E Piano I", 13), ("Grand Pad", 20, "Strings", 20), ("Wide Pad", 19, "Poly Strings", 19),
       ("Full Organ", 17, "Reed", 17), ("Soft Keys", 20, "Brass III", 13)]
YEI_NUM = {(13, "Brass III"): 19, (13, "Organ I"): 8, (13, "Piano I"): 7, (13, "Brass"): 0, (13, "Strings III"): 21,
           (13, "Brass+Strings"): 5, (13, "Synth Pad"): 47, (13, "E Piano I"): 14, (20, "Grand Pad"): 8, (20, "Strings"): 16,
           (19, "Wide Pad"): 13, (19, "Poly Strings"): 16, (17, "Full Organ"): 0, (17, "Reed"): 12, (20, "Soft Keys"): 35}
#          (en el orden de 0.7.x; NAMES no los da todos en una respuesta)
# notas elegidas para que cada una conserve armonicos propios, tambien contra los suboctavas de las otras: asi se nota si falta
ACORDES = [[45, 55, 59, 70], [51, 54, 57, 60, 74], [46, 50, 55, 60, 64, 73], [45, 51, 54, 62, 68, 72, 82, 86]]
# todas sus notas conservan la fundamental y otros armonicos propios
SONIDO = [[57, 60, 63, 66], [55, 58, 68, 76], [55, 58, 64, 68, 73], [54, 64, 72, 75, 81], [45, 49, 55, 63, 66, 72], [52, 61, 69, 75, 79, 84]]
LNP_SONIDO = [(n, 14) for n in ("HARD STAB", "REED KEYS", "INIT", "CHORUS PAD", "HOUSE CHRD", "WIDE STRNG", "RAIN PLUCK")] + [
    ("E-PIANO", 27), ("MELLOW KEY", 28), ("ANTHEM", 22)]
YEI_SONIDO = [(n, 13) for n in ("Brass III", "Organ I", "Piano I", "Brass", "Strings III", "Brass+Strings", "E Piano I")] + [
    ("Grand Pad", 20), ("Wide Pad", 19), ("Full Organ", 17)]
ESCALA = [40, 47, 54, 57, 61, 63, 68, 70, 74, 77, 79, 83, 84, 88]
GRANDES = [[44, 47, 50, 53, 61, 71, 75, 85], [45, 51, 54, 62, 68, 72, 82, 86]]
BOMBO, CAJA, CERRADO, ABIERTO = 36, 38, 42, 46
PEDAL = 64


def bateria(t0, t1):
    """120 por minuto: corcheas"""
    ev = []
    for i, t in enumerate(range(t0, t1, 250)):
        for n in ([BOMBO] if i % 4 == 0 else [CAJA] if i % 4 == 2 else []) + [ABIERTO if i % 8 == 7 else CERRADO]:
            ev += [(t, "on", n, 100, 9), (t + 60, "off", n, 0, 9)]
    return ev


def tramos(lista, con_bateria, solo=None, pausa=0):
    """-> (eventos [(ms, tipo, ...)], tramos [{nombre, ini, fin}], notas [{n, ini, fin, tramo}], duracion)"""
    ev, tr, notas, t = [], [], [], 1500

    def nota(n, a, b, tramo, fin=None):
        ev.extend([(a, "on", n, 100, 0), (b, "off", n, 0, 0)])
        notas.append({"n": n, "ini": a, "fin": fin or b, "tramo": tramo})

    for k, (s1, e1, s2, e2) in enumerate(lista):
        if solo and k + 1 not in solo:
            continue
        ev.append((t, "preset", e1, s1))
        t += 700 + pausa
        pausa = 0
        for bat in (False, True) if con_bateria else (False,):
            nom, a = "%d %s, acordes%s" % (k + 1, s1, " con bateria" if bat else ""), t
            for c in ACORDES:
                for n in c:
                    nota(n, t, t + 1300, nom)
                t += 1800
            if bat:
                ev += bateria(a, t)
            t += 700
            tr.append({"nombre": nom, "ini": a, "fin": t})
        nom, a = "%d %s, pedal y robo de voces" % (k + 1, s1), t
        ev.append((t, "cc", PEDAL, 127, 0))
        for i, n in enumerate(ESCALA):
            nota(n, t + 250 * i, t + 250 * i + 200, nom, fin=a + 250 * len(ESCALA) + 1000)
        t += 250 * len(ESCALA) + 1000
        ev.append((t, "cc", PEDAL, 0, 0))
        if con_bateria:
            ev += bateria(a, t)
        t += 1500
        tr.append({"nombre": nom, "ini": a, "fin": t})
        nom, a = "%d %s, cambio a %s" % (k + 1, s1, s2), t
        for j, c in enumerate(GRANDES):
            for n in c:
                nota(n, t, t + 1800, nom, fin=t + 1000)   # (despues del cambio, la nota puede seguir o no: no se exige)
            ev.append((t + 1000, "preset", *((e2, s2) if j == 0 else (e1, s1))))
            t += 2300
        if con_bateria:
            ev += bateria(a, t)
        t += 1800
        tr.append({"nombre": nom, "ini": a, "fin": t})
    ev.sort(key=lambda x: (x[0], {"off": 0, "cc": 1, "preset": 2, "on": 3}[x[1]]))
    return ev, tr, notas, t + 500


def tramos_sonido(lista, solo=None, pausa=0):
    """lo mismo que tramos(), con el pasaje --sonido: cada acorde se apaga antes del siguiente"""
    ev, tr, notas, t = [], [], [], 1500
    for k, (s, e) in enumerate(lista):
        if solo and k + 1 not in solo:
            continue
        ev.append((t, "preset", e, s))
        t += 900 + pausa
        pausa = 0
        a, nom = t, "%d %s, solo sonido" % (k + 1, s)
        for c in SONIDO:
            for n in c:
                ev.extend([(t, "on", n, 100, 0), (t + 1300, "off", n, 0, 0)])
                notas.append({"n": n, "ini": t, "fin": t + 1300, "tramo": nom})
            t += 2700
        tr.append({"nombre": nom, "ini": a, "fin": t})
    ev.sort(key=lambda x: (x[0], {"off": 0, "preset": 2, "on": 3}[x[1]]))
    return ev, tr, notas, t + 500


class Uno:
    """un teclado o el simulador, con lo justo"""

    def __init__(self, a):
        from cpu_motores import Equipo
        from targets import FS, PORT_RE, EmuTarget, FM1Target
        self.real = not a.emulador
        self.t = EmuTarget(a.emulador) if a.emulador else FM1Target(a.port)
        self.q, self.fs, self.y = Equipo(self.t, 1, 8), FS, None
        self.relleno = 0 if a.yei else 1                    # (la Yei no hace caso de la orden con un byte de mas)
        self.cuentas, self.trozos, self.faltas, self.reloj, self.n = [], [], 0, [], 0
        if a.serie:
            from medicion_yei import Yei
            self.t.close()
            self.y = Yei(a.port or "Felucca", a.serie, 1)
            self.t.inp, self.t.out = self.y.i, self.y.o
        if self.real:
            import sounddevice as sd
            dev = a.audio
            if dev is None:
                v = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"])]
                if len(v) != 1:
                    raise SystemExit("entradas de audio que podrian ser el teclado: %s. Elegir con --audio" % v)
                dev = v[0]
            self.fs = int(sd.query_devices(dev)["default_samplerate"])
            self.st = sd.InputStream(device=dev, channels=2, dtype="int16", samplerate=self.fs, callback=self.llega)

    def llega(self, x, n, _t, estado):
        self.faltas += bool(estado)
        self.trozos.append(x.copy())
        self.n += n
        self.reloj.append((self.n, time.perf_counter()))

    def contadores(self, limpia=False):
        if self.y:
            s = self.y.status()
            return {k: s[k] for k in ("audio_late", "voices_shed", "voices_given_up")}
        s = self.t.stats(clear=limpia)
        if not s:
            return None
        return {k: s.get(k) for k in ("late", "shed", "given_up", "cpu_pct", "audio_max_us", "c1_state", "c1_timeouts",
                                      "c1_busy_q8", "c1_wait_q8", "erases", "crashes")}

    def crudo(self, b):
        """sin esperar respuesta: el tiempo manda"""
        if self.real:
            self.t.out.send(self.t.mido.Message.from_bytes(list(b)))
        elif b[0] == 0xF0:
            self.t._call({"op": "sysex", "data": list(b)})
        else:
            self.t._call({"op": "midi", "st": b[0], "d1": b[1], "d2": b[2]})

    def toca(self, ev, dur):
        if self.real:
            self.st.start()
            time.sleep(0.5)
        t0, ahora, reales, n0 = time.perf_counter(), 0, [], self.n
        for e in ev + [(dur, "fin")]:
            if self.real:
                while True:
                    r = t0 + e[0] / 1000 - time.perf_counter()
                    if r <= 0:
                        break
                    time.sleep(r - 0.002 if r > 0.003 else 0)
            elif e[0] > ahora:
                self.trozos.append(self.t.record(e[0] - ahora))
                ahora = e[0]
            if e[1] == "on":
                self.crudo([0x90 | e[4], e[2], e[3]])
            elif e[1] == "off":
                self.crudo([0x80 | e[4], e[2], 0])
            elif e[1] == "cc":
                self.crudo([0xB0 | e[4], e[2], e[3]])
            elif e[1] == "cuenta":
                self.cuentas.append(self.contadores())     # (en silencio, al final del tramo; no corre las horas que siguen)
            elif e[1] == "preset":
                self.crudo(L.frame(8, bytes([e[2], e[3]] + [0] * self.relleno)))   # (el 0: sin el, un pedido igual a la ultima respuesta se descarta)
            if self.real:
                reales.append(round((time.perf_counter() - t0) * 1000 - e[0], 1))
        if self.real:
            self.st.stop()
        x = np.concatenate(self.trozos)
        return x, n0 / self.fs * 1000, reales


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--yei", action="store_true")
    a.add_argument("--sonido", action="store_true")
    a.add_argument("--serie")
    a.add_argument("--port")
    a.add_argument("--audio", type=int)
    a.add_argument("--solo")
    a.add_argument("--pausa", type=int, default=0)
    a.add_argument("--corrida", type=int, default=0)
    a.add_argument("--lista", action="store_true")
    a.add_argument("--salida", default="pasaje")
    o = a.parse_args()
    lista = (YEI_SONIDO if o.yei else LNP_SONIDO) if o.sonido else YEI if o.yei else LNP

    def arma(v):
        return tramos_sonido(v, solo, o.pausa) if o.sonido else tramos(v, not o.yei, solo, o.pausa)

    solo = {int(x) for x in o.solo.split(",")} if o.solo else None
    if o.lista:
        ev, tr, notas, dur = arma(lista)
        for x in tr:
            print("%6.1f a %6.1f s  %s" % (x["ini"] / 1000, x["fin"] / 1000, x["nombre"]))
        return print("%d notas, %d s" % (len(notas), dur / 1000))
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    u = Uno(o)
    info = u.q.pide(1)
    if not info:
        raise SystemExit("el teclado no contesta")
    if o.yei:
        num = [sum(((YEI_NUM[e, n], e) for n, e in zip(x[::2], x[1::2])), ()) for x in lista]
        for x in lista:
            for e in {x[1], x[-1]}:
                if u.q.pide(10, bytes([e]), 1.0) is None:
                    raise SystemExit("el motor %d no contesta: no parece la Yei Edition" % e)
    else:
        tabla = {e: [n.strip().upper() for n in ns] for e, ns in u.q.motores()}
        falta = [s for x in lista for s, e in zip(x[::2], x[1::2]) if s not in tabla.get(e, [])]
        if falta:
            raise SystemExit("esta version no tiene %s: cambiar la lista LNP" % falta)
        num = [sum(((tabla[e].index(n), e) for n, e in zip(x[::2], x[1::2])), ()) for x in lista]
    if o.yei:                                               # (cada sonido entra de verdad, con la misma orden de la toma)
        for x in num:
            for n, e in zip(x[::2], x[1::2]):
                u.q.pide(8, bytes([e, n ^ 1]), 1.0)
                r = u.q.pide(8, bytes([e, n] + [0] * u.relleno), 1.0)
                if r is None or list(r[:2]) != [e, n]:
                    raise SystemExit("el sonido %d del motor %d no entra: contesta %s" % (n, e, r and list(r)))
                time.sleep(0.3 if u.real else 0)
    ev, _, _, dur = arma(num)           # (los mismos tiempos, con numeros para el equipo y nombres para leer)
    _, tr, notas, _ = arma(lista)
    if not o.yei and u.t.stats() and (u.t.stats()["playing"] or u.t.stats()["show"]):
        raise SystemExit("detener la musica y salir de SHOW")
    u.q.pide(27, bytes([0]))                                # (la parte 1)
    kit = u.q.pide(29, bytes([3])) if not o.yei else None   # (la bateria: tiene que ser la misma en las dos)
    if o.emulador and o.corrida:
        u.t.wait(o.corrida)
    elif u.real:
        time.sleep(6)                                       # (guarda solo tras 3 s sin voces: que lo haga antes, no dentro de la toma)
    antes = u.contadores(limpia=True)
    ev = sorted(ev + [(x["fin"] - 450, "cuenta") for x in tr], key=lambda e: e[0]) if antes else ev   # (los tramos parten y acaban igual)
    print("tocando %d s" % (dur / 1000), flush=True)
    try:
        x, desfase, reales = u.toca(ev, dur)
    finally:
        for c in (0, 9):
            for n in (64, 123):
                u.crudo([0xB0 | c, n, 0])
    despues = u.contadores()
    with wave.open(o.salida + ".wav", "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(u.fs)
        f.writeframes(np.ascontiguousarray(x).astype("<i2").tobytes())
    t0 = u.reloj[0][1] if u.reloj else 0
    with open(o.salida + ".json", "w", encoding="utf-8") as f:
        json.dump({"info": bytes(info[:bytes(info).index(0)]).decode("ascii", "replace"), "rel": info[-1], "yei": o.yei, "fs": u.fs,
                   "desfase_ms": desfase, "tramos": tr, "notas": notas, "eventos": [e[:2] for e in ev if e[1] != "cuenta"], "cuentas": u.cuentas,
                   "bateria": bytes(kit).hex() if kit else None, "contadores_antes": antes, "contadores": despues,
                   "cortes_captura": u.faltas, "atraso_max_ms": max(reales) if reales else 0,
                   "reloj": [[n, round(q - t0, 4)] for n, q in u.reloj[::200]]}, f)
    print("%s.wav: %.1f s a %d Hz, pico %.1f %%, cortes de captura %d, atraso mayor del Mac %.1f ms" % (
        o.salida, len(x) / u.fs, u.fs, np.abs(x.astype(int)).max() / 327.68, u.faltas, max(reales) if reales else 0))
    print("contadores:", despues if despues else "no contesta STATS (en la Yei, usar --serie)")
    if len(u.cuentas) == len(tr) and all(u.cuentas):
        v = antes or {}
        for x, c in zip(tr, u.cuentas):                     # (lo que subio cada contador en cada tramo)
            d = {k: c[k] - (v.get(k) or 0) for k in ("late", "shed", "given_up", "c1_timeouts", "erases", "audio_late", "voices_shed",
                                                     "voices_given_up") if c.get(k) is not None}
            print("  %-46s %s" % (x["nombre"], "  ".join("%s %d" % z for z in d.items() if z[1]) or "nada"))
            v = c
    u.t.close()


if __name__ == "__main__":
    main()
