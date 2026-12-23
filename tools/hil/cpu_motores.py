#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CPU por motor en el equipo: recorre los motores y presets que el equipo tiene, toca acordes y da el maximo de cada motor.

  cpu_motores.py --jim-dijo-si                 todos los presets de fabrica (~1,2 s cada uno)
  cpu_motores.py --jim-dijo-si --rapido 4      a lo mas 4 presets por motor, repartidos por su tabla
  cpu_motores.py --jim-dijo-si --motor PHASE,WHEEL,SUPERSAW --extremos
                                               y en el preset mas pesado de cada uno, cada perilla del motor al minimo y al maximo,
                                               y al final todas juntas en su lado mas pesado (PEOR JUNTO)
  cpu_motores.py --jim-dijo-si --rapido 1 --punch
                                               los 27 efectos PUNCH sobre el sonido mas pesado, y el efecto mas pesado sobre el
                                               mas pesado de cada motor
  cpu_motores.py --jim-dijo-si --motor ANALOG --girar MIX,DRV
                                               esas perillas girando mientras suena el acorde
  cpu_motores.py --emulador livenperf.wasm     prueba el guion sin equipo (el emulador no mide CPU: sale 0)

Sirve con la version normal, 2.4 o posterior, y con motores nuevos: los pregunta con NAMES hasta que el equipo no contesta mas.
SUENA. No escribe presets ni bancos: cambia el sonido vivo de la pista elegida (editor, PRESET y SET). El equipo puede guardar ese
estado vivo por su cuenta, como al tocar. Al terminar carga el motor y preset de fabrica que habia. Cada medida: acorde de --notas notas, 0,35 s de espera, STATS a cero, 0,6 s midiendo.
  media  el promedio que calcula el equipo (cpu_q8)     pico  el bloque de audio mas lento contra lo que dura un bloque
Marca: ALTO sobre 85 % de pico; FALLA si hubo bloques tardios (late) o voces quitadas (shed, given_up)."""
import argparse
import csv
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as P  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

GET, SET, DUMP, DESC, PRESET, NAMES = 2, 3, 4, 5, 8, 10
BLOQUE_US = 256 * 1e6 / 44100                             # (audio.c: HALF_FRAMES / FS)
ACORDE = [48, 52, 55, 59, 62, 65, 69, 72, 76, 79]
CC_EFECTO, CC_PUNCH, NFX = 15, 30, 27                      # (los de fabrica: REMOTE PUNCH elige, PEDAL PUNCH mantiene; punch.c)
PRUEBA_E = 8                                              # las 8 perillas del motor: P_E0 .. P_E7


def v14(v):
    v += 8192                                             # (editor.c ed_v)
    return bytes([v & 127, v >> 7])


def s14(a, o):
    return (a[o] | a[o + 1] << 7) - 8192


class Equipo:
    def __init__(self, t, canal, notas):
        self.t, self.ch, self.notas = t, canal - 1, ACORDE[:notas]

    def pide(self, cmd, args=b"", espera=0.6):
        for _ in range(3):
            f = self.t.sysex(P.frame(cmd, args), cmd, espera)
            if f:
                return f[5:-1]
        return None

    def motores(self):
        """[(numero, [presets])] hasta 4 numeros seguidos sin respuesta (NAMES calla pasado el ultimo motor)"""
        r, e, calla = [], 0, 0
        while calla < 4 and e < 64:
            b = self.pide(NAMES, bytes([e]), 0.4)
            if b is None:
                calla += 1
            else:
                calla, p, ns = 0, 2, []
                for _ in range(b[1]):
                    z = b.index(0, p)
                    ns.append(bytes(b[p:z]).decode("ascii", "replace"))
                    p = z + 1
                r.append((e, ns))
            e += 1
        return r

    def carga(self, e, p):
        b = self.pide(PRESET, bytes([e, p]))
        return b is not None and b[0] == e and b[1] == p  # (un motor retirado contesta con el que lo reemplaza)

    def silencio(self):
        for n in self.notas:
            self.t.midi(0x80 | self.ch, n, 0)

    def cc(self, c, v):
        self.t.midi(0xB0 | self.ch, c, v)

    def mide(self, efecto=None, girar=()):
        """efecto: el PUNCH mantenido desde antes de medir; girar: [(perilla, minimo, maximo)] a la vez"""
        for n in self.notas:
            self.t.midi(0x90 | self.ch, n, 100)
        self.t.wait(350)
        if efecto is not None:
            self.cc(CC_EFECTO, (efecto * 128 + NFX - 1) // NFX)
            self.t.wait(60)
            self.cc(CC_PUNCH, 127)
            self.t.wait(250)
        self.t.stats(clear=True)
        media = 0.0
        for v in range(3 if not girar else 8):
            if girar:
                for i in range(12):
                    x = abs((v * 12 + i) % 24 - 12) / 12
                    for k, lo, hi in girar:
                        self.pide(SET, bytes([0, k]) + v14(round(lo + x * (hi - lo))))
            else:
                self.t.wait(200)
            s = self.t.stats()
            if s is None:
                raise TargetError("STATS no responde")
            media = max(media, s["cpu_pct"])
        self.silencio()
        if efecto is not None:
            self.cc(CC_PUNCH, 0)
            self.t.wait(150)
        self.t.wait(60)
        return {"media": round(media, 1), "pico": round(100 * s.get("audio_max_us", 0) / BLOQUE_US, 1), "late": s.get("late", 0),
                "shed": s.get("shed", 0), "given_up": s.get("given_up", 0)}


def marca(m):
    return "FALLA" if m["late"] or m["shed"] or m["given_up"] else "ALTO" if m["pico"] > 85 else ""


def reparte(n, tope):
    if not tope or n <= tope:
        return list(range(n))
    return sorted({round(i * (n - 1) / (tope - 1)) for i in range(tope)}) if tope > 1 else [0]


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true", help="el dueno del equipo sabe que va a sonar")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--notas", type=int, default=8)
    a.add_argument("--rapido", type=int, default=0)
    a.add_argument("--motor", default="", help="numeros o nombres (--nombres), separados por coma")
    a.add_argument("--preset", default="", help="solo los presets con estos nombres, separados por coma")
    a.add_argument("--nombres", default="", help="JSON {numero: nombre} para los motores nuevos")
    a.add_argument("--extremos", action="store_true")
    a.add_argument("--punch", action="store_true", help="usa CC 15 y CC 30 del canal: el mapa MIDI de fabrica")
    a.add_argument("--bateria", action="store_true", help="con el banco tocando (PLAY por CC 112): suma su bateria")
    a.add_argument("--girar", default="", help="etiquetas de las perillas del motor, separadas por coma")
    a.add_argument("--salida", default="cpu-motores")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    if not 1 <= o.notas <= len(ACORDE):
        raise SystemExit("--notas 1..%d" % len(ACORDE))
    nom = {}
    if o.nombres:
        nom.update({int(k): v for k, v in json.loads(o.nombres).items()})
    solo = {x.strip().upper() for x in o.preset.split(",") if x.strip()}
    quiere = {x.strip().upper() for x in o.motor.split(",") if x.strip()}
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    q = Equipo(t, o.canal, o.notas)
    filas, t0 = [], time.time()
    try:
        info = t.info()
        s = t.stats()
        if not info or not s:
            raise SystemExit("no contesta INFO o STATS")
        if s.get("playing") or s.get("show"):
            raise SystemExit("esta tocando o en SHOW: detener y salir de SHOW")
        if o.bateria:
            t.remote_button("PLAY")
            t.wait(4000)
            s = t.stats()
            if not s.get("playing"):
                raise SystemExit("PLAY no partio")
            print("con el banco tocando")
        nr = len(info["raw"][:info["raw"].index(0)]) + 1      # INFO: el texto, NENGINES, P_COUNT, G_COUNT, NSTEP, P_E0, los nombres
        p_e0, z = info["raw"][nr + 4], nr + 5
        for e in range(info["raw"][nr]):
            f = info["raw"].index(0, z)
            nom.setdefault(e, bytes(info["raw"][z:f]).decode("ascii", "replace"))
            z = f + 1
        gira = {x.strip().upper() for x in o.girar.split(",") if x.strip()}
        peores = []
        print("%s, reposo %.1f %%" % (info["text"], s["cpu_pct"]))
        ini = q.pide(DUMP)
        for e, ps in q.motores():
            n = nom.get(e) or "motor %d" % e
            if quiere and str(e) not in quiere and n.upper() not in quiere:
                continue
            peor = None
            for p in reparte(len(ps), o.rapido):
                if solo and ps[p].strip().upper() not in solo:
                    continue
                if not q.carga(e, p):
                    break                                 # (retirado)
                t.wait(120)
                m = dict(motor=e, nombre=n, preset=p, sonido=ps[p], caso="preset", **q.mide())
                filas.append(m)
                if peor is None or (m["pico"], m["media"]) > (peor["pico"], peor["media"]):
                    peor = m
            if o.extremos and peor:
                junto = []
                for k in range(PRUEBA_E):
                    d = q.pide(DESC, bytes([0, p_e0 + k]))
                    if not d:
                        continue
                    lo, hi = s14(d, 3), s14(d, 5)
                    et = bytes(d[9:d.index(0, 9)]).decode("ascii", "replace")
                    lados = []
                    for v in sorted({lo, hi}):
                        q.carga(e, peor["preset"])
                        q.pide(SET, bytes([0, p_e0 + k]) + v14(v))
                        t.wait(120)
                        filas.append(dict(motor=e, nombre=n, preset=peor["preset"], sonido=peor["sonido"], caso="%s=%d" % (et, v),
                                          **q.mide()))
                        lados.append((filas[-1]["pico"], filas[-1]["media"], v))
                    junto.append((k, max(lados)[2]))
                q.carga(e, peor["preset"])
                for k, v in junto:
                    q.pide(SET, bytes([0, p_e0 + k]) + v14(v))
                t.wait(120)
                filas.append(dict(motor=e, nombre=n, preset=peor["preset"], sonido=peor["sonido"], caso="PEOR JUNTO", **q.mide()))
            if peor:
                peores.append(peor)
                if gira:
                    q.carga(e, peor["preset"])
                    g = []
                    for k in range(PRUEBA_E):
                        d = q.pide(DESC, bytes([0, p_e0 + k]))
                        if d and bytes(d[9:d.index(0, 9)]).decode("ascii", "replace").upper() in gira:
                            g.append((p_e0 + k, s14(d, 3), s14(d, 5)))
                    if g:
                        filas.append(dict(motor=e, nombre=n, preset=peor["preset"], sonido=peor["sonido"],
                                          caso="GIRANDO " + "+".join(sorted(gira)), **q.mide(girar=g)))
                w = max((f for f in filas if f["motor"] == e), key=lambda f: (f["pico"], f["media"]))
                print("%2d %-9s pico %5.1f %%  media %5.1f %%  %-12s %-10s %s" % (e, n, w["pico"], w["media"], w["sonido"], w["caso"],
                                                                               marca(w)), flush=True)
        if o.punch and peores:
            def con(b, fx):
                q.carga(b["motor"], b["preset"])
                t.wait(120)
                filas.append(dict(b, caso="PUNCH %d" % (fx + 1), **q.mide(efecto=fx)))
                return filas[-1]
            b = max(peores, key=lambda f: (f["pico"], f["media"]))
            fx = [con(b, i) for i in range(NFX)]
            w = max(range(NFX), key=lambda i: (fx[i]["pico"], fx[i]["media"]))
            print("PUNCH sobre %s %s: el mas pesado es el %d, pico %.1f %%, media %.1f %%" % (b["nombre"], b["sonido"], w + 1,
                                                                                          fx[w]["pico"], fx[w]["media"]))
            for c in peores:
                m = con(c, w)
                print("%2d %-9s con PUNCH %-2d pico %5.1f %%  media %5.1f %%  %s" % (c["motor"], c["nombre"], w + 1, m["pico"],
                                                                                   m["media"], marca(m)), flush=True)
        if ini:
            q.carga(ini[0], ini[1])
    finally:
        q.silencio()
        if o.punch:
            q.cc(CC_PUNCH, 0)
        if o.bateria and (t.stats() or {}).get("playing"):
            t.remote_button("PLAY")
        t.midi(0xB0 | q.ch, 123, 0)
        t.midi(0xB0 | q.ch, 120, 0)
        t.close()
        if filas:
            with open(o.salida + ".csv", "w", newline="", encoding="utf-8") as f:
                w = csv.DictWriter(f, list(filas[0]))
                w.writeheader()
                w.writerows(filas)
    mal = [f for f in filas if marca(f)]
    print("\n%d medidas en %.0f s, %d marcadas; detalle en %s.csv" % (len(filas), time.time() - t0, len(mal), o.salida))
    for f in mal:
        print("  %-5s %s %s (%s): pico %.1f %%, late %d, shed %d" % (marca(f), f["nombre"], f["sonido"], f["caso"], f["pico"], f["late"],
                                                                   f["shed"] + f["given_up"]))


if __name__ == "__main__":
    main()
