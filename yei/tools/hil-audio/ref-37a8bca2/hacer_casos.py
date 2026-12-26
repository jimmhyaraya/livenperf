#!/usr/bin/env python3
"""guion-j-edition.json -> CARPETA/NNN.txt, un caso por archivo (lo que lee refbin; tambien vale para
analiza_audio.py --eventos).   uso: hacer_casos.py GUION.json[.gz] CARPETA"""
import gzip
import json
import os
import sys


def main(guion, out):
    with (gzip.open if guion.endswith(".gz") else open)(guion, "rt", encoding="utf-8") as f:
        casos = json.load(f)["casos"]
    if not os.path.isdir(out):
        os.makedirs(out)
    for c in casos:
        if c["eventos"][0][1] != "sysex":
            raise SystemExit("caso %s: el primer evento no es el SysEx del sinte" % c["id"])
        motor = c["eventos"][0][2][4]
        with open(os.path.join(out, c["id"] + ".txt"), "w", encoding="ascii", newline="\n") as f:
            f.write("%s-%s %d %d %d\n" % (c["id"], c["nombre"], motor, c["preset"], c["duracion_ms"]))
            for t, k, d in c["eventos"]:
                if k == "sysex":
                    if d[:4] != [0x7D, 0x46, 0x4C, 8]:
                        raise SystemExit("caso %s: SysEx desconocido %s" % (c["id"], d))
                    k, d = "eng", d[4:6]
                f.write("%d %s %s\n" % (t, k, " ".join(map(str, d))))
    print("%d casos en %s" % (len(casos), out))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
