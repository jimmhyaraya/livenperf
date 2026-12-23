#!/bin/sh
# fw-host: other firmwares as .wasm, and one that fails on purpose (fw-bad), in two flows and in one.
#   VIBE_SDK=<sdk> ZIG=<zig 0.13> sh targets/linux/tests/fw.sh [build/linux/fw-host] [runner]
set -e
cd "$(dirname "$0")/../../.."
BIN="${1:-build/linux/fw-host}"; RUN="$2"; SDK="${VIBE_SDK:?}"; ZIG="${ZIG:-zig}"
O="$(mktemp -d)"; trap 'rm -rf "$O"' EXIT
fail() { echo "fw: FAIL $*"; [ -f "$O/log" ] && tail -15 "$O/log"; exit 1; }
wasm() {                                             # <folder> <out> [flags]: as the SDK's tools/build.sh
  d="$1"; o="$2"; shift 2; rm -rf "$O/o"; mkdir -p "$O/o"
  for f in "$d"/*.c "$SDK"/sdk/src/vibe_sdk.c "$SDK"/sdk/src/vibe_font.c; do
    "$ZIG" cc -target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -w "$@" \
      -I"$SDK/sdk/include" -I"$SDK/sdk/src" -c -o "$O/o/$(basename "$f" .c).o" "$f"
  done
  "$ZIG" wasm-ld --no-entry --export-dynamic --export=__heap_base --export=__data_end --shared-memory --max-memory=67108864 \
    -z stack-size=262144 -o "$o" "$O"/o/*.o
}
run() {                                              # <wasm> <seconds> <script line...>: the exit code in $rc
  w="$1"; s="$2"; shift 2; printf '%s\n' "$@" > "$O/s.txt"; rc=0
  timeout 60 $RUN "$BIN" --fw "$w" --data "$O/d" --audio none --seconds "$s" --script "$O/s.txt" --wav "$O/w.wav" $X > "$O/log" 2>&1 || rc=$?
}
has() { grep -q "$1" "$O/log" || fail "$w: no \"$1\""; }

# the SDK's examples and its reference firmware: they start, sound, draw
for e in hello example-synth example-seq example-grid example-media example-stage; do
  wasm "$SDK/examples/$e" "$O/$e.wasm"
  X="--fast --no-rt"; run "$O/$e.wasm" 3 "500 midi 90 3c 64" "2900 shot $O/$e.ppm"
  [ $rc = 0 ] || fail "$e: exit $rc"; has "2 flow"; [ -s "$O/$e.ppm" ] || fail "$e: no picture"
done
cp "$SDK/firmwares/obervave.wasm" "$O/"; X="--fast --no-rt"
run "$O/obervave.wasm" 4 "500 midi 90 3c 64"; [ $rc = 0 ] || fail "obervave: exit $rc"; has "peak 0\.[1-9]"; has "compiled in"
run "$O/obervave.wasm" 1; ! grep -q "compiled in" "$O/log" || fail "compiled twice"

# a controller's buttons, knobs and pads as the SDK's, its lights and screen back (lnp_vibe_ctl.h): a Launchkey and an SMK-37
B="$O/obervave.wasm"
X="--fast --no-rt --ctlr launchkey-mk4 --ctlr-log $O/dev.txt"
run "$B" 6 "2000 shot $O/c0.ppm" "2100 dev 1 b0 4d 7f" "2200 dev 1 b0 4d 00" "2600 shot $O/c1.ppm" "2700 dev 1 bf 59 44" "3000 shot $O/c2.ppm" \
  "3100 dev 1 b0 6b 7f" "3200 dev 1 b0 6b 00" "3300 dev 1 99 28 64" "3400 dev 1 99 28 00" "3800 shot $O/c3.ppm"
[ $rc = 0 ] || fail "with a Launchkey: exit $rc"
for i in 0 1 2; do ! cmp -s "$O/c$i.ppm" "$O/c$((i + 1)).ppm" || fail "the Launchkey's control $((i + 1)) does nothing"; done
grep -q "4f 42 45 52 56 41 56 45" "$O/dev.txt" || fail "no OBERVAVE on its screen"; grep -q "1 b3 4d 7f" "$O/dev.txt" || fail "its SAVE button is not lit while down"
X="--no-rt --ctlr launchkey-mk4"; run "$B" 9 "1000 dev 1 b0 4a 7f"; [ $rc = 77 ] || fail "its HOME held: exit $rc"
S="f0 7d 4c 50 07 01 01 f7"; X="--fast --no-rt --midi-log $O/m.txt"
run "$B" 5 "1000 sysex $S" "3000 sysex $S" "3100 midi bf 59 41"; [ $rc = 0 ] || fail "with an SMK: exit $rc"
for c in 02 04 05 06 07 0c 0a; do grep -q "f0 7d 4c 50 $c" "$O/m.txt" || fail "nothing sent to the SMK: $c"; done
[ "$(grep -c "f0 7d 4c 50 07" "$O/m.txt")" = 1 ] || fail "the SMK's HELLO answered more than once"
run "$B" 3 "500 sysex $S" "600 midi bf 59 41" "700 midi bf 59 41" "1500 midi 90 3c 64"; has "peak 0\.000"   # (the volume at 0)
pk() { run "$B" 3 "1500 midi 90 3c 64"; sed -n 's/.*peak \([0-9.]*\).*/\1/p' "$O/log"; }   # (it starts at LIVEnPERF's MASTER)
X="--fast --no-rt"; p1="$(pk)"; printf '\100' > "$O/master"; export LNP_MASTER="$O/master"; p2="$(pk)"; unset LNP_MASTER
awk "BEGIN { exit !($p2 > $p1 * 0.2 && $p2 < $p1 * 0.3) }" || fail "at half MASTER: $p2, at all of it $p1"
export LNP_MASTER="$O/none"; p2="$(pk)"; unset LNP_MASTER   # (never moved: 87 of 127, LIVEnPERF's 700 of 1023)
awk "BEGIN { exit !($p2 > $p1 * 0.4 && $p2 < $p1 * 0.75) }" || fail "with no master.cfg: $p2, at all of it $p1"
run "$B" 5 "1000 down 20 20" "2000 move 30 25"; [ $rc = 77 ] && has "^lnp-host: 3\.0 s" || fail "its corner held: exit $rc"
run "$B" 5 "1000 down 20 20" "2000 up 20 20" "2100 down 200 20" ; [ $rc = 0 ] || fail "its corner tapped: exit $rc"
run "$B" 5 "1000 down 20 20" "2000 move 120 25"; [ $rc = 0 ] || fail "slid out of its corner: exit $rc"

wasm targets/linux/tests/fw-bad "$O/two.wasm"; wasm targets/linux/tests/fw-bad "$O/one.wasm" -DONE_FLOW
mkdir -p "$O/d/media"; ln -sfn /etc "$O/d/media/link"
for f in two one; do
  F="$O/$f.wasm"; X="--no-rt"
  for p in 1 3 4 5 11 13 14 15 21 23 24 25; do       # it traps, in an event, in the audio, while drawing
    run "$F" 4 "300 midi c0 $(printf %x $p) 00"; [ $rc = 70 ] || fail "$f, $p: exit $rc"; has "the firmware is stopped"
  done
  for p in 2 12 22; do                               # it never comes back
    run "$F" 20 "300 midi c0 $(printf %x $p) 00"; [ $rc = 70 ] || fail "$f, $p: exit $rc"; has "does not come back"
  done
  run "$F" 20 "300 midi c0 24 00"; [ $rc = 70 ] || fail "$f, 36: exit $rc"
  [ "$(cat "$O/d/store/$f/keep.txt")" = second ] || fail "$f: what it wrote before it hung is gone"
  X="--fast --no-rt"
  run "$F" 2 "300 midi c0 1f 00"; [ $rc = 0 ] || fail "$f, 31: exit $rc"; has "let through: 0"
  [ ! -e "$O/escaped.txt" ] && [ ! -e "$O/d/escaped.txt" ] && [ ! -e /tmp/fw-escaped.txt ] || fail "$f: a file outside"
  run "$F" 2 "300 midi c0 1e 00"; [ $rc = 0 ] || fail "$f, NaN: exit $rc"; has "peak 0\."
  run "$F" 2 "300 midi c0 21 00"; [ $rc = 0 ] || fail "$f, flood: exit $rc"; [ "$(wc -l < "$O/log")" -lt 400 ] || fail "$f: the log is full"
  run "$F" 2 "300 midi c0 22 00"; [ $rc = 0 ] || fail "$f, grow: exit $rc"; has "MB grown: [1-6][0-9]*$"
  run "$F" 2 "300 midi c0 23 00"; [ $rc = 0 ] || fail "$f, its queue broken: exit $rc"
  run "$F" 3 "300 midi c0 20 00"; [ $rc = 0 ] || fail "$f, full: exit $rc"; has "MB taken: [56][0-9]$"; rm -f "$O/d/store/$f"/f*
  run "$F" 9 "300 midi c0 25 00"; [ $rc = 77 ] || fail "$f, menu: exit $rc"
  X="--no-rt"; run "$F" 9 "300 btn HOME 1"; [ $rc = 77 ] || fail "$f, HOME held: exit $rc"
  run "$F" 1 "300 btn HOME 1" "500 btn HOME 0"; [ $rc = 0 ] || fail "$f, HOME tapped: exit $rc"
  run "$F" 9 "300 btn SHIFT 1" "350 btn HOME 1"; [ $rc = 77 ] || fail "$f, SHIFT HOME: exit $rc"
done

# it hangs before it has begun, compiles without end, a worker of its own does not come back: the unit is not held
M="python3 targets/linux/tests/fw-bad/make.py"
$M start "$O/one.wasm" "$O/st1.wasm"; $M start "$O/two.wasm" "$O/st2.wasm"; $M big 0.08 "$O/big1.wasm"; $M big 1 "$O/big2.wasm"
X="--no-rt"
for f in st1 st2; do run "$O/$f.wasm" 5; [ $rc = 70 ] || fail "a loop in its start section, $f: exit $rc"; has "its start does not come back"; done
LNP_WASM_COMPILE=0.2; export LNP_WASM_COMPILE; run "$O/big1.wasm" 5; unset LNP_WASM_COMPILE
[ $rc = 70 ] || fail "compiled without end: exit $rc"; has "compiling it does not come back"
run "$O/big2.wasm" 5; case $rc in 70|134) ;; *) fail "compiled with all the memory: exit $rc" ;; esac
$RUN "$BIN" --fw "$O/big1.wasm" --data "$O/d2" --audio none --no-rt > "$O/log" 2>&1 & p=$!; sleep 0.4; kill $p; s=0
while kill -0 $p 2> /dev/null && [ $s -lt 30 ]; do sleep 0.1; s=$((s + 1)); done
[ $s -lt 30 ] || { kill -9 $p; fail "SIGTERM is not seen while it compiles"; }
wasm targets/linux/tests/fw-bad "$O/w0.wasm" -DWORKER; $M worker "$O/w0.wasm" "$O/work.wasm"
run "$O/work.wasm" 9 "1000 midi c0 25 00"; [ $rc = 77 ] || fail "a worker that stays: exit $rc"; has "a worker of the firmware does not come back"
X="--fast --no-rt"; run "$O/two.wasm" 4 "300 midi c0 20 00" "2000 midi c0 26 00"; [ $rc = 0 ] || fail "empty files: exit $rc"; has "files made: [0-9]\{1,3\}$"   # (its share is full: empty ones count too); rm -rf "$O/d/store/two"

# files that are no firmware, or a broken one
X="--fast --no-rt"; S=$(wc -c < "$O/hello.wasm")
printf 'no wasm' > "$O/t1.wasm"; : > "$O/t2.wasm"; head -c $((S / 2)) "$O/hello.wasm" > "$O/t3.wasm"; head -c 17000000 /dev/zero > "$O/t4.wasm"
for t in t1 t2 t3 t4 missing; do run "$O/$t.wasm" 1; [ $rc = 70 ] || fail "$t: exit $rc"; has "does not run here"; done
python3 - "$O" "${FUZZ:-150}" <<'P'
import random, sys
o, n = sys.argv[1], int(sys.argv[2]); b = open(o + '/hello.wasm', 'rb').read(); random.seed(7)
for i in range(n):
    c = bytearray(b)
    for _ in range(random.choice((1, 2, 8))): c[random.randrange(8, len(c) if i % 3 else 600)] = random.randrange(256)
    open(f'{o}/z{i}.wasm', 'wb').write(c)
P
for z in "$O"/z*.wasm; do run "$z" 1; case $rc in 0|70|75|77) ;; *) cp "$z" /tmp/fw-crash.wasm; fail "$z (kept as /tmp/fw-crash.wasm): exit $rc" ;; esac; done
echo "fw: PASSED"
