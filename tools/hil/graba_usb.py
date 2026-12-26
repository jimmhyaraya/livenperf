#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""The keyboard's USB audio recorded and thrown away, while another script measures its load (yei_load.py, yei_par.py).

  graba_usb.py --tasa 48000 --segundos 120        says the rate the keyboard really sends and, at the end, what it found"""
import argparse
import sys
import time

import numpy as np
import sounddevice as sd

from corte_27 import Corte, defectos
from targets import PORT_RE


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--tasa", type=int, choices=(44100, 48000), required=True)
    a.add_argument("--segundos", type=float, default=120)
    o = a.parse_args()
    dev = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"])]
    if not dev:
        sys.exit("no USB audio input: %s" % [d["name"] for d in sd.query_devices()])
    mac = {"extra_settings": sd.CoreAudioSettings(change_device_parameters=True)} if sys.platform == "darwin" else {}
    x = []
    with sd.InputStream(device=dev[0], channels=2, dtype="int16", samplerate=o.tasa, callback=lambda d, n, t, s: x.append(d.copy()), **mac):
        print("the keyboard sends %s Hz" % Corte.tasa_real(None, sd.query_devices(dev[0])["name"]), flush=True)
        time.sleep(o.segundos)
    y = np.concatenate(x) if x else np.zeros((0, 2), np.int16)
    print("%d frames (%.1f s)  %s" % (len(y), len(y) / o.tasa, defectos(y)))


if __name__ == "__main__":
    main()
