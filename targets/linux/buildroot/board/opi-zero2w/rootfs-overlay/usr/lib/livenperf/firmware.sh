# LIVEnPERF OS: other firmwares for the VIBE FM SDK, one at a time in LIVEnPERF's place (sourced by S90livenperf; fw-host,
# targets/linux/LNP-HOST.txt "Other firmwares").
#   $FW_DIR/<id>.wasm      the ones kept on the unit, copied from a folder "firmwares": the card's LNPLOG partition at the start,
#                           the sticks when the list opens
#   $FW_RUN                 the one to run now: its id, on /run, so that switching on always starts LIVEnPERF
# Whatever ends one (a failure, HOME held, a cut) starts LIVEnPERF: it is taken off before it runs, and put back only by its own
# restart, three in a row at most. One chosen on the list that fails: the list again, which says so.
FW_DIR="${FW_DIR:-/data/firmwares}"
FW_DATA="${FW_DATA:-/data/vibe}"               # their files: never LIVEnPERF's folder
FW_RUN="${FW_RUN:-/run/livenperf.fw}"
FW_SAY="${FW_SAY:-/run/livenperf.fwsay}"     # a line for the list to show, once ("!" first: a warning)
FW_HOST="${FW_HOST:-fw-host}"
FW_MENU="${FW_MENU:-fw-menu}"               # the list (GLO > INFO, F6): it writes the id chosen into $FW_RUN
FW_MEDIA="${FW_MEDIA:-/media}"
FW_TMP="${FW_TMP:-/tmp}"
export LNP_FW_DIR="$FW_DIR" LNP_FW_RUN="$FW_RUN" LNP_FW_SAY="$FW_SAY"
fw_again=0; fw_new=0; fw_bad=""

fw_id() {                                      # a name the SDK takes (a-z 0-9 _ -, 1 to 31), else nothing
	case "$1" in ""|*[!a-z0-9_-]*|????????????????????????????????*) return 1 ;; esac
	echo "$1"
}
fw_menu_here() { command -v "$FW_MENU" > /dev/null && command -v "$FW_HOST" > /dev/null; }
# From the card's FAT partition or a stick into the unit, <id>.wasm or the .zip its author gives: a whole copy, or none (a power
# cut leaves the one before); 16 MB each at most (fw-host's limit), and never the last 128 MB of the disk
fw_put() {                                     # fw_put FILE ID: FILE is kept as ID
	cmp -s "$1" "$FW_DIR/$2.wasm" && return
	if [ "$(df -Pk "$FW_DIR" | awk 'NR==2 {print $4}')" -lt 147456 ]; then
		echo "firmwares: $2 NOT copied, the unit is full"; fw_bad="UNIT FULL"
	elif cp "$1" "$FW_DIR/.new" && sync && mv "$FW_DIR/.new" "$FW_DIR/$2.wasm" && sync; then
		echo "firmwares: $2 copied"; fw_new=$((fw_new + 1))
	else
		rm -f "$FW_DIR/.new"; echo "firmwares: $2 NOT copied"; fw_bad="THE CARD FAILED"
	fi
}
fw_install() {                                 # fw_install FOLDER
	[ -d "$1" ] || return 0
	mkdir -p "$FW_DIR"
	for f in "$1"/*.wasm "$1"/*.zip "$1"/*.WASM "$1"/*.ZIP; do
		[ -f "$f" ] || continue
		n="${f##*/}"; t="$FW_TMP/lnp-fw.$$"
		case "$n" in
		._*) continue ;;                      # (a Mac's own)
		*.[zZ][iI][pP])
			n="$(unzip -l "$f" 2>/dev/null | awk '{print $NF}' | grep '^[a-z0-9_-]*\.wasm$' | head -n 1)"
			[ "$n" ] || { echo "firmwares: no firmware in ${f##*/}"; fw_bad="NO FIRMWARE IN A .ZIP"; continue; }
			unzip -p "$f" "$n" 2>/dev/null | head -c 16777217 > "$t" ;;
		*) head -c 16777217 "$f" > "$t" ;;
		esac
		id="$(echo "${n%.*}" | tr 'A-Z' 'a-z')"
		if ! fw_id "$id" > /dev/null; then echo "firmwares: name not taken: $id"; fw_bad="A NAME: ONLY A-Z 0-9 _ -"
		elif [ "$(wc -c < "$t")" -gt 16777216 ]; then echo "firmwares: too big: $id"; fw_bad="OVER 16 MB"
		elif [ "$(head -c 4 "$t" | od -An -tx1 | tr -d ' \n')" != 0061736d ]; then echo "firmwares: not a .wasm: $id"; fw_bad="NOT A .WASM"
		else fw_put "$t" "$id"; fi
		rm -f "$t"
	done
}
fw_sticks() {                                  # fw_sticks [1]: what the sticks in now have in their folder "firmwares"
	fw_new=0; fw_bad=""; in=""; has=""         # (1: asked for, READ USB: it says what came of it, whatever it was)
	for d in "$FW_MEDIA"/*/; do [ -d "$d" ] && in=1; done
	for d in "$FW_MEDIA"/*/[fF][iI][rR][mM][wW][aA][rR][eE][sS]; do [ -d "$d" ] && { has=1; fw_install "$d"; }; done
	say=""; [ "$fw_new" -gt 0 ] && say="$fw_new COPIED"
	if [ "$fw_bad" ]; then say="!${say:+$say. }NOT COPIED: $fw_bad"
	elif [ "$say" ] || [ -z "$1" ]; then :
	elif [ -z "$in" ]; then say="!NO USB STICK"
	elif [ -z "$has" ]; then say="!NO FOLDER \"FIRMWARES\" ON THE STICK"
	else say="NOTHING NEW ON THE STICK"; fi
	[ -z "$say" ] || [ -s "$FW_SAY" ] || echo "$say" > "$FW_SAY"   # (one that stopped goes first)
}
fw_up() { cut -d. -f1 /proc/uptime; }
# fw_failed ID CODE SECONDS: it ended by a failure; the list is to say so
fw_failed() {
	case "$2" in 0|77) return 1 ;; 75) [ -f "$FW_RUN" ] && return 1 ;; esac
	n="$(echo "$1" | cut -c1-20 | tr 'a-z' 'A-Z')"
	if [ "$3" -lt 20 ]; then echo "!$n STOPPED: IT DOES NOT RUN HERE"; else echo "!$n STOPPED: IT FAILED"; fi > "$FW_SAY"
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
