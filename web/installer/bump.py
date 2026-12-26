# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF's web installer: point packages.json at a new release's packages (does not publish).
#   python3 web/installer/bump.py 1.4.2 /mnt/project-files/livenperf/paquetes/v1.4.2 "release/v1.4.2 <sha>, CI run <id>"
# Reads each model's normal package (never -test) under its CI name (the identity "<model>_567XYZ" is
# assumed from the version: the package is compressed, confirm it on the unit) and writes version, product, file, src, size and SHA-256. Notes and warnings are kept.
# Then: sh web/installer/publish.sh <pkg dir> (runs test/install.cjs against them), only with Jim's OK.
import hashlib, json, os, re, sys

ver, src, source = sys.argv[1], sys.argv[2], sys.argv[3]
x, y, z = (ver.split(".") + ["0", "0"])[:3]
tag = f"_567{x}{y}{z}"
here = os.path.dirname(os.path.abspath(__file__))
path = os.path.join(here, "packages.json")
m = json.load(open(path))
CI = {"fm1": f"livenperf-fm1-{ver}.fwsc" if os.path.exists(os.path.join(src, f"livenperf-fm1-{ver}.fwsc")) else f"felucca-{ver}.fwsc",   # (2.1: the hub's name)
      "pro": f"livenperf-smk37-{ver}.fwsc", "elite": f"livenperf-smk37-elite-{ver}.fwsc"}
OUT = {"fm1": f"livenperf-fm1-{ver}.fwsc", "pro": f"livenperf-smk37-pro-{ver}.fwsc", "elite": f"livenperf-smk37-elite-{ver}.fwsc"}
for key, p in m["models"].items():
    raw = open(os.path.join(src, CI[key]), "rb").read()
    product = p["name"] + tag
    p.update(product=product, file=OUT[key], src=CI[key], size=len(raw), sha256=hashlib.sha256(raw).hexdigest())
    print(f"  {key}: {CI[key]} {len(raw)} B {p['sha256'][:8]} {product}")
m["version"], m["source"] = ver, f"{source} (normal packages, never -test)"
open(path, "w").write(json.dumps(m, indent=1, ensure_ascii=False) + "\n")
print(f"packages.json -> {ver}")
