#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Two trees of the Yei Edition, the same sound? tests/yei_same_test.c in both, their lines compared.
#   sh tests/yei_same.sh <reference yei/> [cases a synth, 400] [synths, "0 1 2 .. 10"]       JOBS=n
# 0 J-106 1 J-MINI 2 J-PRO 3 J-FISA 4 J-C80 5 J-CZ1 6 J-B3 7 J-BEAT 8 J-8 9 J-DX7 10 J-OBX. Both trees need build/gen
# (tests/yei_render.sh). The reference is built with this tree's copy of the test.
set -e
here=$(cd "$(dirname "$0")/.." && pwd); ref=$(cd "$1" && pwd); n=${2:-400}; list=${3:-"0 1 2 3 4 5 6 7 8 9 10"}
o=$(mktemp -d /tmp/yeisameXXXX); half=100
for t in ref here; do
    eval d=\$$t
    v=; grep -q "P_VINT," "$d/firmware/src/core.h" && v=-DSAME_VINT
    (cd "$d" && cp "$here/tests/yei_same_test.c" tests/.yei_same.c &&
        cc -O2 -w $v -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o "$o/$t" tests/.yei_same.c -lm; rm -f tests/.yei_same.c)
done
for s in $list; do c=0; while [ $c -lt "$n" ]; do echo "$s $c"; c=$((c + half)); done; done >"$o/jobs"
for t in ref here; do
    xargs -P"${JOBS:-2}" -L1 sh -c "$o/$t \$0 \$1 $half >$o/$t.\$0.\$1" <"$o/jobs"
done
bad=0
for s in $list; do
    cat $(ls $o/ref.$s.* | sort -t. -k3 -n) >"$o/r$s"; cat $(ls $o/here.$s.* | sort -t. -k3 -n) >"$o/h$s"
    d=$(diff "$o/r$s" "$o/h$s" | grep -c '^>' || true)
    echo "$(head -1 "$o/h$s" | cut -d' ' -f1): $(grep -c sound "$o/h$s") cases, $d different"
    [ "$d" = 0 ] || { bad=1; diff "$o/r$s" "$o/h$s" | head -6; }
done
echo "in $o"; exit $bad
