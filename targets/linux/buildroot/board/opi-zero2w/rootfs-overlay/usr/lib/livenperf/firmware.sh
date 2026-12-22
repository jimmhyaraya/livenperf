# LIVEnPERF OS: other firmwares for the VIBE FM SDK, one at a time in LIVEnPERF's place (sourced by S90livenperf; fw-host,
# targets/linux/LNP-HOST.txt "Other firmwares").
#   $FW_DIR/<id>.wasm      the ones kept on the unit, copied from the card's LNPLOG partition (firmwares/) at the start
#   $FW_RUN                 the one to run now: its id, on /run, so that switching on always starts LIVEnPERF
# Whatever ends one (a failure, HOME held, a cut) starts LIVEnPERF: it is taken off before it runs, and put back only by its own
# restart, three in a row at most.
FW_DIR="${FW_DIR:-/data/firmwares}"
FW_DATA="${FW_DATA:-/data/vibe}"               # their files: never LIVEnPERF's folder
FW_RUN="${FW_RUN:-/run/livenperf.fw}"
FW_HOST="${FW_HOST:-fw-host}"
fw_again=0

fw_id() {                                      # a name the SDK takes (a-z 0-9 _ -, 1 to 31), else nothing
	case "$1" in ""|*[!a-z0-9_-]*|????????????????????????????????*) return 1 ;; esac
	echo "$1"
}
# From the FAT partition into the unit: a whole copy, or none (a power cut leaves the one before)
fw_install() {                                 # fw_install LNPLOG/firmwares
	[ -d "$1" ] || return 0
	mkdir -p "$FW_DIR"
	for f in "$1"/*.wasm; do
		[ -f "$f" ] || continue
		id="${f##*/}"; id="${id%.wasm}"
		fw_id "$id" > /dev/null || { echo "firmwares: name not taken: $id"; continue; }
		cmp -s "$f" "$FW_DIR/$id.wasm" && continue
		if cp "$f" "$FW_DIR/.new" && sync && mv "$FW_DIR/.new" "$FW_DIR/$id.wasm" && sync; then
			echo "firmwares: $id copied"
		else
			rm -f "$FW_DIR/.new"; echo "firmwares: $id NOT copied"
		fi
	done
}
fw_next() {                                    # the id to run now, taken off the list; nothing: LIVEnPERF
	[ -f "$FW_RUN" ] || return 1
	id="$(head -c 40 "$FW_RUN" | head -n 1)"; rm -f "$FW_RUN"
	id="$(fw_id "$id")" && [ -f "$FW_DIR/$id.wasm" ] && command -v "$FW_HOST" > /dev/null && echo "$id"
}
# fw_ended ID CODE: 0 = the unit is to be switched off (its caller does it)
fw_ended() {
	case "$2" in
	76) return 0 ;;
	75) fw_again=$((fw_again + 1))
	    if [ "$fw_again" -le 3 ]; then echo "$1" > "$FW_RUN"; else fw_again=0; echo "firmwares: $1 restarts without end"; fi ;;
	*) fw_again=0 ;;
	esac
	return 1
}
