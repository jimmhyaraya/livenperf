#!/bin/sh
# What is only in RAM is kept when lnp-host ends (the power button), a note held or not; a disk that fails is tried again,
# one that is slow holds no note back; SHOW keeps nothing. The disk is a made-up one: fsync delayed or failing (LD_PRELOAD).
#   sh targets/linux/tests/store.sh [build/linux/lnp-host]
set -e
BIN="${1:-build/linux/lnp-host}"
O="${KEEP:-$(mktemp -d)}"; [ -n "$KEEP" ] || trap 'rm -rf "$O"' EXIT
cat > "$O/f.c" <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int fsync(int fd)                                        /* SHIM_MS: how long; SHIM_FAIL: flash.bin's first N fail; SHIM_LOG */
{
    static int n;
    char l[64], p[1200];
    ssize_t k;
    snprintf(l, sizeof l, "/proc/self/fd/%d", fd);
    k = readlink(l, p, sizeof p - 1), p[k > 0 ? k : 0] = 0;
    if (strstr(p, "flash.bin")) {
        const char *ms = getenv("SHIM_MS"), *f = getenv("SHIM_FAIL"), *g = getenv("SHIM_LOG");
        int bad = f && n++ < atoi(f);
        FILE *o = g ? fopen(g, "a") : 0;
        if (ms)
            usleep((useconds_t)atoi(ms) * 1000u);
        if (o)
            fprintf(o, "%s\n", bad ? "failed" : "ok"), fclose(o);
        if (bad)
            return errno = EIO, -1;
    }
    return ((int (*)(int))dlsym(RTLD_NEXT, "fsync"))(fd);
}
C
${HOSTCC:-cc} -shared -fPIC -o "$O/f.so" "$O/f.c" -ldl
F=0
say() { if [ "$1" = 0 ]; then echo "ok   $2"; else echo "FAIL $2"; F=$((F + 1)); fi; }
host() { D="$1"; S="$2"; shift 2; LD_PRELOAD="$O/f.so" "$BIN" --data "$O/$D" --audio none --no-rt --seconds "$S" --script "$O/s" "$@" > "$O/log" 2>&1; }
# two pictures the same, the header's beat apart
same() { python3 - "$O/$1.ppm" "$O/$2.ppm" <<'P'
import sys
def rd(f):
    b = open(f, 'rb').read(); return b[len(b) - 480 * 320 * 3:][480 * 3 * 38:]
sys.exit(0 if rd(sys.argv[1]) == rd(sys.argv[2]) else 1)
P
}
b() { echo "$1 btn $2 1"; echo "$(($1 + 50)) btn $2 0"; }
b 2500 RETURN > "$O/s"; host base 60 --fast             # (the quick start closed)
# kept WHAT SECONDS "the edit's lines" "the lines to its page": ended after SECONDS and started again, it is as if it had
# been left alone 80 s, and not as it was before
kept() {
    for x in now left; do
        rm -rf "$O/d"; cp -r "$O/base" "$O/d"; echo "$3" > "$O/s"
        host d "$([ $x = now ] && echo "$2" || echo 80)" --fast
        { echo "$4"; echo "7000 shot $O/$x.ppm"; } > "$O/s"; host d 8 --fast
    done
    rm -rf "$O/d"; cp -r "$O/base" "$O/d"; { echo "$4"; echo "7000 shot $O/was.ppm"; } > "$O/s"; host d 8 --fast
    r=0; same now was && r=1; same now left || r=1; say $r "$1"
}
kept "a setting, ended 1 s later" 5 "4000 enc E4 1" ""
kept "one stored, another 6 s later, ended 12 s after it" 22 "4000 enc E4 1
10000 enc E4 1" ""
G="$(b 4000 K6; b 4500 K6; echo 5000 touch 130 54)"
kept "the GRID, ended 0.5 s later" 6 "$G
5500 enc E3 -1" "$G"
kept "the GRID, ended while it plays" 7 "$G
5500 enc E3 -1
$(b 5600 PLAY)" "$G"
kept "a bank's NAME and SIG, ended 0.5 s later" 5 "$(b 3000 ENTER; echo 3400 touch 128 54; b 4000 F2)
4300 enc E1 2
4400 enc E2 1
4500 enc E3 1" ""
# (left alone it would not be written at all: compared with the same without the note)
rm -rf "$O/d"; cp -r "$O/base" "$O/d"; { echo "3000 midi 90 3c 64"; echo "4000 enc E4 1"; } > "$O/s"; host d 64 --fast
echo "7000 shot $O/n.ppm" > "$O/s"; host d 8 --fast
rm -rf "$O/d"; cp -r "$O/base" "$O/d"; echo "4000 enc E4 1" > "$O/s"; host d 64 --fast; echo "7000 shot $O/m.ppm" > "$O/s"; host d 8 --fast
r=0; same n m || r=1; say $r "a setting under a note that never ends, ended a minute later"
# SHOW writes nothing
for x in d e; do
    rm -rf "$O/$x"; cp -r "$O/base" "$O/$x"; { echo "3000 btn RETURN 1"; echo "6300 btn RETURN 0"; [ $x = d ] || echo "12000 enc E4 1"; echo "12900 shot $O/$x.ppm"; } > "$O/s"
    host $x 13 --fast
done
r=0; cmp -s "$O/d/store/livenperf/flash.bin" "$O/e/store/livenperf/flash.bin" || r=1; if same d e; then r=1; fi
say $r "edited in SHOW and ended there: not written"
# into SHOW before it was written, and ended there: kept, playing or a note held or not; what is touched in SHOW is not
SH="$(echo 14500 btn RETURN 1; echo 17800 btn RETURN 0)"
for w in "" "$(b 3000 PLAY)" "3500 midi 90 3c 64"; do
    for x in d e f; do                                 # d: edited, then SHOW; e: the same and edited there; f: never edited
        rm -rf "$O/$x"; cp -r "$O/base" "$O/$x"
        { [ -z "$w" ] || echo "$w"; [ $x = f ] || { echo "4000 enc E4 1"; echo "14000 enc E4 1"; }; echo "$SH"; [ $x != e ] || echo "19000 enc E4 1"; } | sort -n > "$O/s"
        host $x 20 --fast
        echo "6000 shot $O/s$x.ppm" > "$O/s"; host $x 7 --fast
    done
    r=0; same sd se || r=1; same sd sf && r=1; say $r "edited, into SHOW 0.5 s later${w:+ (${w%%
*})}, ended there: kept; edited in SHOW: not"
done
# the same with GLO's TUNE, another object of the flash (looked at out of SHOW again)
for w in "" "3500 midi 90 3c 64"; do
    for x in d e f; do
        rm -rf "$O/$x"; cp -r "$O/base" "$O/$x"
        { b 3800 F1; [ -z "$w" ] || echo "$w"; [ $x = f ] || { echo "4000 enc E2 1"; echo "10000 enc E2 2"; }; b 10100 F1
          echo "10300 btn RETURN 1"; echo "13500 btn RETURN 0"; [ $x != e ] || { b 14000 F1; echo "14300 enc E2 1"; }; } | sort -n > "$O/s"
        host $x 15 --fast
        { echo "3000 btn RETURN 1"; echo "6300 btn RETURN 0"; b 9000 F1; echo "12500 shot $O/g$x.ppm"; } > "$O/s"; host $x 13 --fast
    done
    r=0; same gd ge || r=1; same gd gf && r=1; say $r "GLO's TUNE, into SHOW${w:+ (a note held)}, ended there: kept; edited in SHOW: not"
done
# the disk fails once: SAVE ERROR, and again by itself, before the end
rm -rf "$O/d" "$O/w"; cp -r "$O/base" "$O/d"
{ echo "4000 enc E4 1"; for t in 8000 8500 9000 9500 10000 10500; do echo "$t shot $O/err$t.ppm"; done; } > "$O/s"
SHIM_FAIL=1 SHIM_LOG="$O/w" host d 25 --fast; r=0; [ "$(tr '\n' ' ' < "$O/w")" = "failed ok " ] || r=1
say $r "a write that fails: tried again, once ($(tr '\n' ' ' < "$O/w"))"
rm -rf "$O/d" "$O/w"; cp -r "$O/base" "$O/d"; echo "4000 enc E4 1" > "$O/s"
SHIM_FAIL=1 SHIM_LOG="$O/w" host d 5 --fast; r=0; [ "$(tail -1 "$O/w")" = ok ] || r=1; say $r "one that fails at the end: again before it ends"
# a disk that hangs and gives no error: it ends all the same, and says so
rm -rf "$O/d"; cp -r "$O/base" "$O/d"; echo "4000 enc E4 1" > "$O/s"
r=0; SHIM_MS=20000 LNP_TEST_STUCK=2 timeout 12 env LD_PRELOAD="$O/f.so" "$BIN" --data "$O/d" --audio none --no-rt --seconds 5 --fast --script "$O/s" > "$O/log" 2>&1 || r=$?
grep -q "NOT SAVED: the disk does not answer" "$O/log" || r=1; say $r "a disk that hangs: it ends, and says NOT SAVED"
# a slow disk (0.6 s a write) while someone plays: every note on its time (in real time: 14 s)
rm -rf "$O/d" "$O/w"; cp -r "$O/base" "$O/d"
{ echo "2000 enc E4 1"; t=6000; while [ $t -lt 13000 ]; do echo "$t midi 90 3c 7f"; echo "$((t + 60)) midi 80 3c 00"; t=$((t + 250)); done; } > "$O/s"
SHIM_MS=600 SHIM_LOG="$O/w" host d 14 --midi-log "$O/m" --wav "$O/w.wav"
grep -q ok "$O/w" || { echo "FAIL nothing was written meanwhile"; F=$((F + 1)); }
r=0; python3 - "$O/w.wav" <<'P' || r=1
import struct, sys
b = open(sys.argv[1], 'rb').read()[44:]; s = struct.unpack('<%dh' % (len(b) // 2), b)[::2]
pk = [max(map(abs, s[i:i + 480]), default=0) for i in range(0, len(s), 480)]                    # 10 ms each
lv = max(pk[600:1300]); late = []
for k in range(28):
    a = 600 + 25 * k; w = pk[a - 2:a + 12]
    rise = max((w[i + 2] / max(w[i], 1) for i in range(len(w) - 2)), default=0)               # an attack near its time
    if rise < 1.5 or max(w) < lv * 0.2: late.append(a * 10)
print('     notes without their attack:', late)
sys.exit(1 if late else 0)
P
say $r "a slow disk while someone plays: every note on its time"
[ $F = 0 ] && echo "store: PASSED" || { echo "store: $F FAILED"; exit 1; }
