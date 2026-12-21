# LIVEnPERF OS: which sound card to play on (sourced by S90livenperf and lnp-latency)

# The first USB card that can play. A MIDI keyboard is a "USB-Audio" card too, with no sound in it (no pcm*p).
usb_card() {
	for n in $(sed -n 's/^ *\([0-9]*\) \[\([^ ]*\) *\]: USB-Audio.*/\1/p' "${ASOUND:-/proc/asound}/cards" 2>/dev/null); do
		for d in "${ASOUND:-/proc/asound}/card$n"/pcm*p; do
			[ -e "$d" ] && { echo "$n"; return; }
		done
	done
}

# Waits for one: a USB interface first; after 5 s without one, the I2S module (LNPI2S).
find_card() {
	waited=0
	while :; do
		c=$(usb_card)
		[ -z "$c" ] && [ "$waited" -ge 5 ] && \
			c=$(sed -n 's/^ *\([0-9]*\) \[LNPI2S *\]:.*/\1/p' "${ASOUND:-/proc/asound}/cards" 2>/dev/null | head -1)
		[ -n "$c" ] && { echo "$c"; return; }
		sleep 1; waited=$((waited + 1))
	done
}
