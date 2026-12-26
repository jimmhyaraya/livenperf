#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Los casos de procesador de la 2.6 (FM-1, SMK-37 Pro o Elite): unos 3 minutos.

  medicion_26.py --jim-dijo-si [--veces 2] [--salida medicion-26]
  medicion_26.py --jim-dijo-si --tono               la carga con TONE movido en la parte y en la bateria, y el FILTER de GLO
  medicion_26.py --emulador livenperf.wasm          prueba el guion (el emulador no mide CPU: sale 0)

  1 aislado   J-106 con 3 s de silencio antes de cada acorde, para que no se sume la cola del sonido anterior
  2 bateria   J-106 y J-8 E-PIANO con el banco tocando, solos y con PUNCH; la medida incluye apretarlo y soltarlo
  3 partes    J-OBX en 1, 2 y 3 partes, 5 notas cada una, sin y con el banco tocando; las 8 voces se reparten entre las
              partes, asi que ahi given_up sube por diseno y no cuenta como falla
SUENA y cambia el sonido vivo de las partes; no escribe presets ni bancos. Para el grupo 3 enciende MULTI (canales 1, 2 y 3:
objeto 40, un bit) y al final deja ese objeto con sus bytes de antes, guardados tambien en SALIDA-obj40.bin.
FALLA: late o shed."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cpu_motores import BLOQUE_US, CC_EFECTO, CC_PUNCH, NFX, SET, Equipo, s14, v14  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

TRACK, TRACK_DUMP, TRACK_PARAM, P_MUTE = 27, 29, 31, 40                 # (editor.c ED_TRACK, ED_TRACK_PARAM; core.h)
P_TFLT, G_FILT, BATERIA = 50, 29, 3                             # (core.h: TONE de una pista, FILTER de GLO, la pista de bateria)
RMT = bytes([0x7E, 1, 0])                                 # (el mapa remoto en el objeto 40: OK, CONTROL = PLAY, modo 0)
OCHO = [48, 52, 55, 59, 62, 65, 69, 72]
PARTES = [[48, 52, 55, 59, 62], [60, 64, 67, 71, 74], [36, 43, 47, 50, 53]]
PUNCH = {"LOOP 8": 1, "STUTTER": 4, "GATE": 13, "KILL MID": 17, "REWIND": 19, "AUTO-PAN": 22, "FADE OUT": 26}


def nucleo1(s):
    """lo que el segundo nucleo trabaja y lo que el primero lo espera, en % del bloque"""
    return {k: round(s.get(k + "_q8", 0) / 2.56, 1) for k in ("c1_busy", "c1_wait")}


class Medidor:
    def __init__(self, t, canal, salida):
        self.t, self.q, self.filas, self.salida = t, Equipo(t, canal, 8), [], salida
        self.obj40, self.obj0, self.filtrado, self.ajustes = None, None, False, None
        self.tabla = {e: [n.strip().upper() for n in ns] for e, ns in self.q.motores() if ns}

    def busca(self, nombre, motor):
        if nombre not in self.tabla.get(motor, []):
            print("NO ESTA: %s en el motor %d" % (nombre, motor))
            return None
        return motor, self.tabla[motor].index(nombre)

    def parte(self, k):
        self.q.pide(TRACK, bytes([k]))

    def multi(self):
        it = [x for x in self.t.bk_list()[1] if x["id"] == 40][0]
        d = self.t.bk_read(it)
        i = d.rfind(RMT)
        if i < 0 or len(d) - i < 56 or d[i + 53] not in (0, 2):
            print("MULTI: mapa MIDI que no es el de fabrica; se salta el grupo partes")
            return False
        with open(self.salida + "-obj40.bin", "wb") as f:
            f.write(d)
        n = bytearray(d)
        n[i + 54] |= 1
        self.obj0 = self.objeto(0)
        rc = self.t.bk_write(40, bytes(n))
        self.obj40 = d
        self.t.wait(2000)
        return rc == 0 and self.trabajo()

    def trabajo(self):
        """escribir el objeto 40 carga la cancion guardada: el patron de bateria sin guardar se pierde, y todo lo que se mide
        despues sale sin bateria. Se repone el estado de trabajo (objeto 0), que no toca los bancos"""
        rc = self.t.bk_write(0, self.obj0)
        self.t.wait(4000)
        print("estado de trabajo repuesto: rc %d" % rc, flush=True)
        return rc == 0

    def notas(self, ns, v, ch=None):
        for n in ns:
            self.t.midi((0x90 if v else 0x80) | (self.q.ch if ch is None else ch), n, v)

    def toca(self, grupo, caso, partes, sonido, efecto=None, n=8):
        """partes: cuantas partes, cada una con el sonido ya cargado"""
        t = self.t
        ns = [OCHO[:n]] if partes == 1 and grupo != "partes" else PARTES[:partes]
        if efecto is not None:
            self.q.cc(CC_EFECTO, (efecto * 128 + NFX - 1) // NFX)
        t.wait(60)
        t.stats(clear=True)                               # (desde antes del ataque: el pico del acorde cuenta)
        for k, x in enumerate(ns):
            self.notas(x, 100, k if grupo == "partes" else None)
        media = voces = 0
        for i in range(5):
            if efecto is not None and i in (1, 4):
                self.q.cc(CC_PUNCH, 127 if i == 1 else 0)
            t.wait(250)
            s = t.stats()
            if s is None:
                raise TargetError("STATS no responde")
            media, voces = max(media, s["cpu_pct"]), max(voces, s.get("voices", 0))
        for k, x in enumerate(ns):
            self.notas(x, 0, k if grupo == "partes" else None)
        f = {"grupo": grupo, "sonido": sonido, "caso": caso, "pico": round(100 * s.get("audio_max_us", 0) / BLOQUE_US, 1),
             "media": round(media, 1), "voces": voces, "late": s.get("late", 0), "shed": s.get("shed", 0),
             "given_up": s.get("given_up", 0),
             "erases": s.get("erases", 0), **nucleo1(s)}  # (un guardado propio a mitad de la medida tambien da late)
        self.filas.append(f)
        print("%-8s %-12s %-22s pico %5.1f  media %5.1f  voces %d  late %d  shed %d  given_up %d  erases %d  c1 %.1f espera %.1f  %s" % (
            *list(f.values()), "FALLA" if f["late"] or f["shed"] else ""), flush=True)

    def play(self, on):
        if bool((self.t.stats() or {}).get("playing")) != on:
            self.t.remote_button("PLAY")
            self.t.wait(3000)
        if bool((self.t.stats() or {}).get("playing")) != on:
            raise SystemExit("PLAY no respondio")

    def referencia(self, veces):
        """con el banco tocando y sin PUNCH: los pesados que la 2.5.1 ya tenia, los del J-106, en 8 a 4 notas; antes,
        HARD STAB cuatro veces tras 3 s callado, para ver si un late cae con un guardado propio (erases)"""
        x = self.busca("HARD STAB", 14)
        for i in range(4 if x else 0):
            self.q.carga(*x)
            self.t.wait(3000)
            self.toca("ref", "8 notas, vez %d" % (i + 1), 1, "HARD STAB")
        self.play(True)
        for son, e in [("ANTHEM", 22), ("INIT", 14), ("DCO PAD", 14), ("MASTER ACC", 24)] + [(n, 14) for n in self.j106()]:
            x = self.busca(son, e)
            for n in (8, 6, 5, 4) if x else ():
                for i in range(veces):
                    self.q.carga(*x)
                    self.t.wait(700)
                    self.toca("ref", "%d notas, bateria" % n, 1, son, n=n)
        self.play(False)

    def pantalla(self, cual):
        """arriba del todo (STAGE) o en EDIT"""
        for _ in range(4):
            self.t.remote_button("HOME")
            self.t.wait(120)
        if cual == "EDIT":
            self.t.remote_button("EDIT")
            self.t.wait(250)

    def pantallas(self, veces):
        """los mismos acordes con STAGE y con EDIT a la vista, alternados en cada vuelta para que la deriva no cuente;
        ANTHEM (motor sin panel nuevo en la 2.7) es el control"""
        self.play(True)
        for i in range(veces):
            for son, e in [("HARD STAB", 14), ("INIT", 14), ("DCO PAD", 14), ("PULSE HAZE", 14), ("ANTHEM", 22)]:
                x = self.busca(son, e)
                for n in (6, 5, 4) if x else ():
                    for cual in ("STAGE", "EDIT") if i % 2 == 0 else ("EDIT", "STAGE"):
                        self.q.carga(*x)
                        self.pantalla(cual)
                        self.t.wait(1700)                 # (el aviso de un boton dura 1,5 s)
                        self.toca("pant " + cual, "%d notas, vez %d" % (n, i + 1), 1, son, n=n)
        self.play(False)
        self.pantalla("STAGE")
        for son in dict.fromkeys(f["sonido"] for f in self.filas):
            m = {c: [f for f in self.filas if f["sonido"] == son and f["grupo"] == "pant " + c] for c in ("STAGE", "EDIT")}
            print("%-12s" % son + "".join("  %s pico %5.1f shed %d late %d" % (
                c, sum(f["pico"] for f in v) / len(v), sum(f["shed"] for f in v), sum(f["late"] for f in v))
                for c, v in m.items()))

    def ataque(self, veces):
        """el pico de los primeros 100 ms del acorde contra el del resto, sin y con el banco: dice si lo caro es empezar
        las notas o sostenerlas"""
        casos = [("INIT", 14, 5), ("HARD STAB", 14, 4), ("SHARD BELL", 13, 6), ("HARPSI", 27, 6)]
        for tocando in (False, True):
            self.play(tocando)
            for i in range(veces):
                for son, e, n in casos:
                    x = self.busca(son, e)
                    if not x:
                        continue
                    self.q.carga(*x)
                    self.t.wait(1500)                     # (la cola del sonido anterior y el banco: su propio pico)
                    self.t.stats(clear=True)
                    self.t.wait(1000)
                    antes = self.t.stats()               # (STATS_CLR contesta ya en cero)
                    self.t.stats(clear=True)
                    self.notas(OCHO[:n], 100)
                    self.t.wait(100)
                    a = self.t.stats()
                    self.t.stats(clear=True)
                    self.t.wait(1000)
                    b = self.t.stats()
                    self.notas(OCHO[:n], 0)
                    f = {"grupo": "ataque", "sonido": son, "notas": n, "bateria": int(tocando), "vez": i + 1}
                    for k, s in (("antes", antes), ("ataque", a), ("resto", b)):
                        f["pico_" + k] = round(100 * s.get("audio_max_us", 0) / BLOQUE_US, 1)
                        f["shed_" + k] = s.get("shed", 0)
                    f.update(nucleo1(antes))              # (en reposo o con el banco solo)
                    self.filas.append(f)
                    print("  ".join("%s %s" % z for z in f.items()), flush=True)
        self.play(False)
        for son, e, n in casos:
            for d in (0, 1):
                v = [f for f in self.filas if f["sonido"] == son and f["bateria"] == d]
                if v:
                    print("%-10s %d notas, bateria %d: " % (son, n, d) + "  ".join("%s %.1f (max %.1f) shed %d" % (
                        k, sum(f["pico_" + k] for f in v) / len(v), max(f["pico_" + k] for f in v),
                        sum(f["shed_" + k] for f in v)) for k in ("antes", "ataque", "resto")))

    def nucleo(self, cuando):
        """el segundo nucleo: 0 vencimientos no dice nada si esta apagado (c1_state 3 = en marcha, 0 = 2ND CORE OFF)"""
        s = self.t.stats() or {}
        print("segundo nucleo, %s: " % cuando + "  ".join("%s %s" % (k, s.get(k, "?")) for k in (
            "c1_state", "c1_gave_up", "c1_timeouts", "c1_busy_q8", "c1_wait_q8", "stack_c1", "crashes")), flush=True)

    def segundo(self, on):
        """2ND CORE en ON u OFF: el bit 26 de la palabra de luces de los ajustes (panel.c lights_word), que LIVEnPERF no deja
        cambiar en pantalla. Rige desde el bloque siguiente, sin reiniciar: en OFF el segundo nucleo queda en marcha y quieto"""
        d = bytearray(self.ajustes)
        i = len(d) - (20 if self.smk else 4)              # (project.c persist_t: en la SMK-37 van despues las ruedas, 16 bytes)
        d[i + 3] = d[i + 3] & ~4 | (0 if on else 4)
        rc = self.t.bk_write(1, bytes(d))
        self.t.wait(2500)
        if rc:
            raise TargetError("2ND CORE: rc %d" % rc)

    def objeto(self, i):
        return self.t.bk_read([x for x in self.t.bk_list()[1] if x["id"] == i][0])

    def nucleos(self, veces):
        """la bateria sola y el J-106 con el banco, con el segundo nucleo en ON y en OFF, alternados: si dos versiones solo
        se separan en ON, los dos nucleos se estorban; si se separan igual en OFF, es donde quedo el codigo"""
        a = self.objeto(1)
        self.smk = len(a) == 104                          # (los 16 bytes de sus ruedas)
        if len(a) not in (88, 104):
            raise TargetError("ajustes de %d bytes: no son los de esta version" % len(a))
        self.ajustes = a
        for i in range(veces):
            for on in (True, False) if i % 2 == 0 else (False, True):
                g = "2 nucleos" if on else "1 nucleo"
                self.segundo(on)
                self.play(True)
                self.q.carga(14, 0)
                self.t.wait(2500)
                for j in range(4):
                    self.toca(g, "bateria sola", 1, "-", n=0)
                for son in self.tabla[14][:8]:
                    for n in (6, 4, 2):
                        self.q.carga(*self.busca(son, 14))
                        self.t.wait(700)
                        self.toca(g, "%d notas, bateria" % n, 1, son, n=n)
                self.play(False)
        for c in dict.fromkeys(f["caso"] for f in self.filas):
            for g in ("2 nucleos", "1 nucleo"):
                v = [f for f in self.filas if f["caso"] == c and f["grupo"] == g]
                print("%-17s %-9s " % (c, g) + "  ".join("%s %.1f" % (k, sum(f[k] for f in v) / len(v)) for k in (
                    "pico", "media", "c1_busy", "c1_wait")) + "  shed %d  late %d" % (
                    sum(f["shed"] for f in v), sum(f["late"] for f in v)))

    def estado(self):
        """la parte elegida, el motor y el sonido de cada pista y todos los valores de la bateria: lo que PLAY hara sonar"""
        b, d = self.q.pide(TRACK), self.q.pide(TRACK_DUMP, bytes([BATERIA]))
        print("estado: parte elegida %d; pistas (motor, sonido) %s; bateria %s; objetos %s" % (
            b[0] + 1, [(b[2 + 6 * i], b[3 + 6 * i]) for i in range(b[1])], d[1:].hex(),
            " ".join("%d:%08x" % (x["id"], x["crc"]) for x in self.t.bk_list()[1])), flush=True)

    def curva(self, veces):
        """sin bateria, de 1 a 8 notas: si la diferencia entre versiones crece con las notas es de la voz; si es fija, del
        bloque. Con lo ocupado y lo esperado del segundo nucleo"""
        for i in range(veces):
            for son, e in [("INIT", 14), ("SHARD BELL", 13), ("ANTHEM", 22)]:
                x = self.busca(son, e)
                for n in (1, 2, 4, 6, 8) if x else ():
                    self.q.carga(*x)
                    self.t.wait(1200)
                    self.toca("curva", "%d notas, vez %d" % (n, i + 1), 1, son, n=n)
        for k in dict.fromkeys((f["sonido"], f["caso"].split(",")[0]) for f in self.filas):
            v = [f for f in self.filas if (f["sonido"], f["caso"].split(",")[0]) == k]
            print("%-11s %s: " % k + "  ".join("%s %.1f" % (z, sum(f[z] for f in v) / len(v))
                                                 for z in ("pico", "media", "c1_busy", "c1_wait", "shed")))

    def otros(self, veces, nums):
        """todos los sonidos de fabrica de esos motores con el banco tocando, en 6 y 4 notas: para comparar por nombre"""
        self.play(True)
        for e in nums:
            for k, son in enumerate(self.tabla.get(e, [])):
                for n in (6, 4):
                    for i in range(veces):
                        self.q.carga(e, k)
                        self.t.wait(700)
                        self.toca("motor %d" % e, "%d notas, vez %d" % (n, i + 1), 1, son, n=n)
        self.play(False)

    def filtros(self, parte, bateria, glo):
        """TONE de la parte 1, TONE de la bateria y FILTER de GLO, leidos de vuelta"""
        for cmd, a, v in ((TRACK_PARAM, (0, P_TFLT), parte), (TRACK_PARAM, (BATERIA, P_TFLT), bateria), (SET, (1, G_FILT), glo)):
            b = self.q.pide(cmd, bytes(a) + v14(v))
            if b is None or s14(b, 2) != v:
                raise TargetError("filtro %s: pedido %d, quedo %s" % (a, v, b and s14(b, 2)))

    def tono(self, veces):
        """el pasa bajos de RUIDO-03 (4 multiplicaciones de 64 bits por muestra y canal): cada caso contra el mismo en 0"""
        self.parte(0)
        juntos = [(0, 0, 0), (-40, 0, 0), (40, 0, 0), (0, -40, 0), (0, 40, 0), (0, 0, -40), (0, 0, 40),
                  (-40, -40, -40), (40, 40, 40)]
        sones = [("HARD STAB", 14), ("ANTHEM", 22), ("TINE EP", 9)]
        self.filtrado = True
        for tocando in (False, True):
            self.play(tocando)
            for f in juntos if tocando else ():
                self.filtros(*f)
                self.t.wait(700)
                self.toca("bat sola", "TONE %d/%d GLO %d" % f, 1, "-", n=0)
            for son, e in sones:
                x = self.busca(son, e)
                for n in ((8, 4) if tocando else (8,)) if x else ():
                    for f in juntos if tocando else juntos[:3]:
                        for i in range(veces):
                            self.q.carga(*x)
                            self.filtros(*f)              # (el preset repone el TONE de la parte)
                            self.t.wait(700 if tocando else 2500)
                            self.toca("bateria" if tocando else "sin bat", "%d n, TONE %d/%d GLO %d" % ((n,) + f), 1, son, n=n)
        self.play(False)

    def j106(self):
        return [n for n in self.tabla.get(14, []) if n not in ("INIT", "DCO PAD")]

    def epiano(self, veces, casos):
        """E-PIANO (J-8) con la bateria y esos PUNCH, en rondas: la carga justo bajo el tope, donde dos versiones se separan"""
        x = self.busca("E-PIANO", 27)
        if not x or [c for c in casos if c != "sin PUNCH" and c not in PUNCH]:
            raise TargetError("no esta E-PIANO, o el PUNCH no es uno de %s" % list(PUNCH))
        self.play(True)
        for i in range(veces):
            for c in casos:
                self.q.carga(*x)
                self.t.wait(700)
                self.toca("bateria", c, 1, "E-PIANO", PUNCH.get(c))
        self.play(False)
        for c in casos:
            f = [z for z in self.filas if z["caso"] == c]
            print("%-10s %d veces: quitadas %d, tardios %d, pico medio %.1f, maximo %.1f" % (
                c, len(f), sum(z["shed"] for z in f), sum(z["late"] for z in f), sum(z["pico"] for z in f) / len(f), max(z["pico"] for z in f)))

    def corre(self, veces):
        t, q = self.t, self.q
        j106 = [("RAIN PLUCK", 14), ("LOW MIST", 14), ("HARD STAB", 14)]
        reed = [("MASTER ACC", e) for e, ns in self.tabla.items() if "MASTER ACC" in ns]   # (referencia de QA)
        for son, e in j106 + reed:
            x = self.busca(son, e)
            for i in range(veces if x else 0):
                q.carga(*x)
                t.wait(3000)
                self.toca("aislado", "8 notas, vez %d" % (i + 1), 1, son)
        self.play(True)
        for son, e in j106[:1] + [("E-PIANO", 27)]:
            x = self.busca(son, e)
            if not x:
                continue
            for caso, fx in [("sin PUNCH", None)] + list(PUNCH.items()):
                for i in range(veces):
                    q.carga(*x)
                    t.wait(700)
                    self.toca("bateria", caso, 1, son, fx)
        self.play(False)
        if not self.multi():
            return
        for tocando in (False, True):
            self.play(tocando)
            for son in ("OPEN SWEEP", "BELL TONES", "SHINE PAD"):
                x = self.busca(son, 28)
                for n in (1, 2, 3) if x else ():
                    for k in range(n):
                        self.parte(k)
                        t.wait(300)                       # (el mismo pedido dos veces en 250 ms: un eco, no contesta)
                        if not q.carga(*x):
                            raise TargetError("la parte %d no cargo %s" % (k + 1, son))
                        q.pide(TRACK_PARAM, bytes([k, P_MUTE]) + v14(0))
                    for i in range(veces):
                        t.wait(1500)
                        self.toca("partes", "%d x 5 notas%s" % (n, ", bateria" if tocando else ""), n, son)

    def cierra(self):
        for k in range(3):
            for x in PARTES + [OCHO]:
                self.notas(x, 0, k)
        self.parte(0)
        self.q.cc(CC_PUNCH, 0)
        if self.filtrado:
            self.filtros(0, 0, 0)
        if (self.t.stats() or {}).get("playing"):
            self.t.remote_button("PLAY")
        self.q.cc(123, 0)
        self.t.wait(2500)
        if self.obj40:
            rc = self.t.bk_write(40, self.obj40)
            self.t.wait(1500)
            it = [x for x in self.t.bk_list()[1] if x["id"] == 40][0]
            print("objeto 40 repuesto: rc %d, igual al de antes: %s" % (rc, self.t.bk_read(it) == self.obj40))
            self.trabajo()
        if self.ajustes:
            rc = self.t.bk_write(1, self.ajustes)
            self.t.wait(2500)
            print("ajustes repuestos: rc %d, iguales a los de antes: %s" % (rc, self.objeto(1) == self.ajustes))
        s = self.t.stats() or {}
        print("\nfinal: voces %s, playing %s, reinicios %s" % (s.get("voices"), s.get("playing"), s.get("crashes")))
        self.t.close()
        if self.filas:
            with open(self.salida + ".csv", "w", newline="", encoding="utf-8") as f:
                w = csv.DictWriter(f, list(self.filas[0]))
                w.writeheader()
                w.writerows(self.filas)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--veces", type=int, default=2)
    a.add_argument("--referencia", action="store_true", help="solo con bateria y sin PUNCH: los pesados de antes y los del J-106")
    a.add_argument("--tono", action="store_true", help="solo TONE y el FILTER de GLO, unos 7 minutos con --veces 2")
    a.add_argument("--pantallas", action="store_true", help="la carga con STAGE y con EDIT a la vista, unos 5 minutos con --veces 2")
    a.add_argument("--ataque", action="store_true", help="el pico del ataque contra el del sostenido, unos 3 minutos con --veces 6")
    a.add_argument("--curva", action="store_true", help="de 1 a 8 notas sin bateria, unos 2 minutos con --veces 3")
    a.add_argument("--nucleos", action="store_true", help="con el segundo nucleo en ON y en OFF, unos 5 minutos con --veces 2")
    a.add_argument("--motores", metavar="13,27", help="todos los sonidos de esos motores, con bateria, en 6 y 4 notas")
    a.add_argument("--epiano", metavar="CASOS", help="solo E-PIANO con bateria y esos PUNCH: \"sin PUNCH,LOOP 8,KILL MID,AUTO-PAN\"")
    a.add_argument("--salida", default="medicion-26")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    s, i = t.stats(), t.info()
    if not s or not i or s.get("playing") or s.get("show"):
        raise SystemExit("no contesta, esta tocando o en SHOW")
    print("%s, reposo %.1f %%" % (i["text"], s["cpu_pct"]))
    m = Medidor(t, o.canal, o.salida)
    m.estado()
    m.nucleo("al partir")
    try:
        m.epiano(o.veces, o.epiano.split(",")) if o.epiano else m.curva(o.veces) if o.curva else m.nucleos(o.veces) if o.nucleos else m.ataque(o.veces) if o.ataque else m.otros(o.veces, [int(x) for x in o.motores.split(",")]) if o.motores else m.pantallas(o.veces) if o.pantallas else m.tono(o.veces) if o.tono else m.referencia(o.veces) if o.referencia else m.corre(o.veces)
    finally:
        try:
            m.nucleo("al terminar")
        finally:                                          # (si no contesta, igual se callan las notas y se cierra)
            m.cierra()


if __name__ == "__main__":
    main()
