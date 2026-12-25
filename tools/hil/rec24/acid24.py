#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El pitido de ACID (--lista corta), a velocidad 60, 100 y 127.

  acid24.py ANTES DESPUES      dos carpetas con NNN-v-acid-*.wav o .s16 (grabaciones, o REF/ref)

Notas sueltas 60 y 65: dB de lo que cae en los armonicos de la nota sobre todo lo demas. Bajo 9 dB hay un sonido ajeno; se dice
su frecuencia. El pitido es el mismo en las dos notas. Acorde: lo mismo con los armonicos de sus 4 notas (menos fino)."""
import glob
import os
import sys

import numpy as np

from nivel24 import lee

VEL, QUE = (60, 100, 127), (("DO4", (60,), 0.0), ("FA4", (65,), 1.1), ("acorde", (48, 55, 60, 64), 2.2))


def mide(f):
    fs, x = lee(f)
    x = x.mean(1)
    out = []
    for k in range(3):
        for _, notas, a in QUE:
            t = 0.3 + 3.3 * k + a + 0.06
            y = x[int(t * fs):int((t + 0.70) * fs)]
            e = np.abs(np.fft.rfft((y - y.mean()) * np.hanning(len(y)))) ** 2
            h = np.fft.rfftfreq(len(y), 1 / fs)
            en = np.zeros(len(h), bool)
            for n in notas:
                f0 = 440 * 2 ** ((n - 69) / 12)
                en |= np.abs(h - f0 * np.maximum(np.round(h / f0), 1)) < 8
            en, r = en | (h < 20), h >= 20
            fuera = np.where(en, 0, e)
            out.append((10 * np.log10(max(e[en & r].sum(), 1e-12) / max(fuera.sum(), 1e-12)), h[fuera.argmax()]))
    return out


def main(a):
    if len(a) != 2:
        raise SystemExit(__doc__)
    v = [{os.path.basename(f)[:3]: f for e in ("wav", "s16") for f in glob.glob(os.path.join(d, "*-v-acid-*." + e))} for d in a]
    for c in sorted(set(v[0]) & set(v[1])):
        print(os.path.basename(v[0][c]).rsplit(".", 1)[0])
        p, q = mide(v[0][c]), mide(v[1][c])
        for k, vel in enumerate(VEL):
            t = "    vel %3d" % vel
            for j, (que, _, _) in enumerate(QUE):
                (a0, f0), (a1, f1) = p[3 * k + j], q[3 * k + j]
                t += "  %s %5.1f -> %5.1f dB%s" % (que, a0, a1, " (ajeno en %.0f -> %.0f Hz)" % (f0, f1) if min(a0, a1) < 9 else "")
            print(t)


if __name__ == "__main__":
    main(sys.argv[1:])
