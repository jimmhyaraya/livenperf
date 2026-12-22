#!/bin/sh
# lnp-host audio input (RECORD SAMPLE), no hardware: ALSA's null output and a capture side that reads a 440 Hz sine
# from a file (asym + file plugin), in step with --fast. GLO > FILES > RECORD SAMPLE, REC 1.6 s, REC.
# Checks: the firmware asked for the input, and the take's WAV on the drive is the sine (peak ~0.3, ~440 Hz).
#   sh targets/linux/tests/rec_input.sh [build/linux/lnp-host]   (needs a build with ALSA=1)
set -e
BIN="${1:-build/linux/lnp-host}"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
python3 - "$OUT" <<'PY'
import math, struct, sys
o = sys.argv[1]
with open(o + '/sine.raw', 'wb') as f:
    f.write(b''.join(struct.pack('<hh', v, v) for v in
            (int(0.3 * 32767 * math.sin(2 * math.pi * 440 * i / 48000)) for i in range(48000 * 15))))
open(o + '/.asoundrc', 'w').write('pcm.lnptest { type asym playback.pcm { type null } capture.pcm { type file '
    'slave.pcm { type null } file "/dev/null" infile "%s/sine.raw" format "raw" } }\n' % o)
lines = ['3700 btn HOME 1', '3760 btn HOME 0', '4000 btn F1 1', '4060 btn F1 0']
lines += ['%d enc B 1' % (4300 + 100 * i) for i in range(10)]
lines += ['5400 enc E1 3', '5600 btn DATA_PUSH 1', '5660 btn DATA_PUSH 0', '6200 btn REC 1', '6260 btn REC 0',
          '7900 btn REC 1', '7960 btn REC 0']
open(o + '/s.txt', 'w').write('\n'.join(lines) + '\n')
PY
# a USB stick (a folder of another file system stands in for it): what is saved is copied there too
ST="$(mktemp -d /dev/shm/lnpstick.XXXX)"; trap 'rm -rf "$OUT" "$ST"' EXIT; mkdir "$OUT/m"; ln -s "$ST" "$OUT/m/GIG"
LNP_TEST_MEDIA="$OUT/m" HOME="$OUT" "$BIN" --data "$OUT/data" --audio lnptest --fast --seconds 12 --script "$OUT/s.txt" --no-rt -v > "$OUT/log" 2>&1 || true
grep -v XDG_RUNTIME "$OUT/log" | grep -iE "input|xruns" || true
grep -q "audio input on (the card's capture)" "$OUT/log" || { echo "rec_input: FAIL the firmware never asked for the input"; exit 1; }
W="$OUT/data/media/VIBE FM/livenperf/rec 1.wav"
[ -s "$W" ] || { echo "rec_input: FAIL no take on the drive"; exit 1; }
python3 - "$W" <<'PY'
import struct, sys
b = open(sys.argv[1], 'rb').read(); n = (len(b) - 44) // 2; s = struct.unpack('<%dh' % n, b[44:])
pk = max(abs(x) for x in s) / 32767; hz = sum(1 for i in range(1, n) if s[i - 1] < 0 <= s[i]) / (n / 48000)
print('rec_input: take %.2f s, peak %.3f, %.1f Hz' % (n / 48000, pk, hz))
sys.exit(0 if 0.25 < pk < 0.35 and 430 < hz < 450 and n > 48000 else 1)
PY
cmp "$W" "$ST/VIBE FM/livenperf/rec 1.wav" || { grep stick "$OUT/log"; echo "rec_input: FAIL no copy on the USB stick"; exit 1; }
# a stick that takes nothing: said, and the take is on the card all the same
rm -rf "$ST/VIBE FM" "$OUT/data"; : > "$ST/VIBE FM"
LNP_TEST_MEDIA="$OUT/m" HOME="$OUT" "$BIN" --data "$OUT/data" --audio lnptest --fast --seconds 12 --script "$OUT/s.txt" --no-rt -v > "$OUT/log" 2>&1 || true
[ -s "$W" ] && grep -q "USB stick: NOT copied: rec 1.wav" "$OUT/log" || { echo "rec_input: FAIL a bad stick"; exit 1; }
# a slow card (1.5 s for every fsync of a saved file), switched off right after the save: the file and its copy are whole,
# the thread that takes the MIDI in did not wait for the card, and a power cut's half file is gone
if command -v cc > /dev/null; then
    cat > "$OUT/slow.c" <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int fsync(int fd)
{
    char l[64], p[1024];
    ssize_t n;
    snprintf(l, sizeof l, "/proc/self/fd/%d", fd);
    n = readlink(l, p, sizeof p - 1);
    p[n < 0 ? 0 : n] = 0;
    if (strstr(p, ".part~"))
        fprintf(stderr, "slow fsync: %s\n", gettid() == getpid() ? "CONTROL FLOW" : "own thread"), usleep(1500000);
    return ((int (*)(int))dlsym(RTLD_NEXT, "fsync"))(fd);
}
C
    cc -shared -fPIC -o "$OUT/slow.so" "$OUT/slow.c" -ldl
    rm -rf "$ST/VIBE FM" "$OUT/data"; mkdir -p "$OUT/data/media/VIBE FM/livenperf"
    : > "$OUT/data/media/VIBE FM/livenperf/rec 7.wav.part~"
    LD_PRELOAD="$OUT/slow.so" LNP_TEST_MEDIA="$OUT/m" HOME="$OUT" "$BIN" --data "$OUT/data" --audio lnptest --fast --seconds 9 --script "$OUT/s.txt" --no-rt -v > "$OUT/log" 2>&1 || true
    grep -q "slow fsync: own thread" "$OUT/log" && ! grep -q "CONTROL FLOW" "$OUT/log" || { tail -5 "$OUT/log"; echo "rec_input: FAIL the card's fsync in the control flow"; exit 1; }
    cmp "$W" "$ST/VIBE FM/livenperf/rec 1.wav" && [ -z "$(find "$OUT/data" "$ST/" -name '*~')" ] || { echo "rec_input: FAIL switched off while it was kept"; exit 1; }
    echo "rec_input: a slow card, switched off at once: $(stat -c %s "$W") bytes on the card and on the stick"
fi
echo "rec_input: PASSED"
