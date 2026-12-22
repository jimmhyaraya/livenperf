#!/bin/sh
# --latency in real time, no card: every note is heard, with and without a controller's profile, and what the profile
# adds is small (the times themselves depend on the machine: said, not judged). And the image's scripts with a made-up
# /proc/asound: a MIDI keyboard is not taken for the sound card.
#   sh targets/linux/tests/latency.sh [build/linux/lnp-host]
set -e
BIN="${1:-build/linux/lnp-host}"; O="$(mktemp -d)"; trap 'rm -rf "$O"' EXIT
for c in "" "--ctlr launchkey-mk4"; do
    rm -rf "$O/d" "$O/r"
    "$BIN" --data "$O/d" --audio none --no-rt $c --latency 8 --seconds 60 --latency-out "$O/r" > "$O/log" 2>&1
    cat "$O/r"
    grep -q ": 8 notes, 0 lost" "$O/r" || { echo "latency: FAIL notes lost ($c)"; exit 1; }
done
awk '/controller layer: a message/ { for (i = 1; i < NF; i++) if ($i == "message") v = $(i + 1) }
     END { exit !(v != "" && v < 0.5) }' "$O/r" || { echo "latency: FAIL the controller layer takes over 0.5 ms a message"; exit 1; }
P="$(dirname "$BIN")/lnp-ping"
if [ -x "$P" ]; then                                       # a made-up Launchkey: 1.2 ms to answer; then one that takes 450 messages a second
    "$P" --sim 50,1.2 --out "$O/p1" & "$P" --sim 2200,1.2 --out "$O/p2"; wait $!
    grep -q "GOOD  at rest, median  *1\.[2-9]" "$O/p1" && ! grep -q "^  BAD" "$O/p1" && grep -q "lights and texts a second  *\(150\|300\) " "$O/p2" || {
        cat "$O/p1" "$O/p2"; echo "latency: FAIL the round trip"; exit 1; }
    grep "GOOD\|SO-SO\|BAD" "$O/p1"
fi
A="$O/asound"; mkdir -p "$A/card0" "$A/card1/pcm0p"
printf ' 0 [L37            ]: USB-Audio - Launchkey MK4 37\n                      Novation\n 1 [M2             ]: USB-Audio - MiniFuse 2\n 2 [LNPI2S         ]: x - LNPI2S\n' > "$A/cards"
S="$(dirname "$0")/../buildroot/board/opi-zero2w/rootfs-overlay/usr/lib/livenperf/cards.sh"
[ "$(ASOUND="$A" sh -c ". $S; find_card")" = 1 ] || { echo "latency: FAIL the USB card that plays"; exit 1; }
rm -r "$A/card1/pcm0p"
[ "$(ASOUND="$A" sh -c ". $S; find_card")" = 2 ] || { echo "latency: FAIL the I2S module, only a keyboard on USB"; exit 1; }
echo "latency: PASSED"
