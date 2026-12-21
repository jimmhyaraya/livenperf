#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The fonts tools/gen_i18n.py draws the languages' letters from (SIL OFL 1.1), into DIR (default ~/fonts). Only to
# change lang/*.tsv: the letters used are committed in targets/i18n/lnp_i18n_data.h, a build needs none of this.
set -e
D="${1:-$HOME/fonts}"; mkdir -p "$D"
for f in robotocondensed/RobotoCondensed notosanssc/NotoSansSC notosansjp/NotoSansJP notosanskr/NotoSansKR; do
  curl -fsSL -o "$D/${f#*/}[wght].ttf" "https://raw.githubusercontent.com/google/fonts/main/ofl/$f%5Bwght%5D.ttf"
  curl -fsSL -o "$D/${f#*/}-OFL.txt" "https://raw.githubusercontent.com/google/fonts/main/ofl/${f%/*}/OFL.txt"
done
