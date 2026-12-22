# LIVEnPERF OS: other firmwares for the VIBE FM SDK, one at a time in LIVEnPERF's place (sourced by S90livenperf; fw-host,
# targets/linux/LNP-HOST.txt "Other firmwares").
#   $FW_DIR/<id>.wasm      the ones kept on the unit, copied when the list opens from a folder "firmwares" of the sticks and of
#                           the card's LNPLOG partition ($FW_CARD: once, then moved to "firmwares/copied" there)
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
fw_again=0; fw_new=0; fw_bad=""; FW_CARD=""

fw_id() {                                      # a name the SDK takes (a-z 0-9 _ -, 1 to 31), else nothing
	case "$1" in ""|*[!a-z0-9_-]*|????????????????????????????????*) return 1 ;; esac
	echo "$1"
}
fw_menu_here() { command -v "$FW_MENU" > /dev/null && command -v "$FW_HOST" > /dev/null; }
# From the card's FAT partition or a stick into the unit, <id>.wasm or the .zip its author gives: a whole copy, or none (a power
# cut, a stick pulled out: the one before stays); 16 MB each at most (fw-host's limit), 64 MB in all, and never the last
# 144 MB of the disk
fw_put() {                                     # fw_put FILE ID: FILE is kept as ID
	cmp -s "$1" "$FW_DIR/$2.wasm" && return 0
	old=0; [ -f "$FW_DIR/$2.wasm" ] && old=$(fw_size "$FW_DIR/$2.wasm")
	if [ $(($(ls -ln "$FW_DIR" | awk '{s+=$5} END {printf "%d", s}') - old + $(fw_size "$1"))) -gt 67108864 ]; then
		echo "firmwares: $2 NOT copied, 64 MB of them already"; fw_bad="64 MB IS THE MOST"; return 1
	elif [ "$(df -Pk "$FW_DIR" | awk 'NR==2 {print $4}')" -lt 147456 ]; then
		echo "firmwares: $2 NOT copied, the unit is full"; fw_bad="UNIT FULL"; return 1
	elif cp "$1" "$FW_DIR/.new" && sync && mv "$FW_DIR/.new" "$FW_DIR/$2.wasm" && sync; then
		echo "firmwares: $2 copied"; fw_new=$((fw_new + 1))
	else
		rm -f "$FW_DIR/.new"; echo "firmwares: $2 NOT copied"; fw_bad="THE CARD FAILED"; return 1
	fi
}
fw_size() { ls -ln "$1" 2>/dev/null | awk '{print $5}'; }
# fw_take FILE TO: one of the folder's, whole, into TO; nothing: it says why in fw_bad
fw_take() {
	rm -f "$2.e"
	case "$1" in
	*.[zZ][iI][pP])
		z="$(unzip -l "$1" 2>/dev/null | sed -n 's/^ *\([0-9][0-9]*\)  *[0-9-]*  *[0-9:]*  *\(\([A-Za-z0-9_][^][*?\\]*\/\)*[A-Za-z0-9_][^][*?\\/]*\.[wW][aA][sS][mM]\)$/\1 \2/p' | head -n 1)"
		n="${z#* }"; s="${z%% *}"
		[ "$z" ] || { fw_bad="NO FIRMWARE IN A .ZIP"; return 1; }
		[ "$s" -le 16777216 ] || { fw_bad="OVER 16 MB"; return 1; }
		{ unzip -p "$1" "$n" 2>/dev/null || echo > "$2.e"; } | head -c 16777217 > "$2" ;;
	*)	s="$(fw_size "$1")"
		[ "${s:-0}" -le 16777216 ] || { fw_bad="OVER 16 MB"; return 1; }
		head -c 16777217 "$1" > "$2" 2>/dev/null || echo > "$2.e" ;;
	esac
	if [ -e "$2.e" ] || [ "$(fw_size "$2")" != "$s" ]; then rm -f "$2.e"; fw_bad="NOT READ WHOLE"; return 1; fi
}
# one that can never be taken as it is: out of the card's folder too, or its warning came each time the list opens. (No room, a
# read that failed: it stays, for the next time)
fw_aside() {                                   # fw_aside FILE FOLDER [1]
	[ -z "$3" ] || case "$fw_bad" in
	"NO FIRMWARE"*|"OVER 16"*|"A NAME"*|"NOT A "*) k="$2/not-copied/${1##*/}"; i=2
		while [ -e "$k" ]; do k="$2/not-copied/$i-${1##*/}"; i=$((i + 1)); done   # (another of its name there: both stay)
		mkdir -p "$2/not-copied" && mv "$1" "$k" ;;
	esac
}
fw_install() {                                 # fw_install FOLDER [1: what is taken goes to its "copied", what cannot be to "not-copied"]
	[ -d "$1" ] || return 0
	mkdir -p "$FW_DIR"
	for f in "$1"/*.wasm "$1"/*.zip "$1"/*.WASM "$1"/*.ZIP; do
		[ -f "$f" ] || continue
		n="${f##*/}"; t="$FW_TMP/lnp-fw.$$"
		case "$n" in
		._*) continue ;;                      # (a Mac's own)
		esac
		fw_take "$f" "$t" || { echo "firmwares: ${f##*/} NOT copied: $fw_bad"; rm -f "$t"; fw_aside "$f" "$1" "$2"; continue; }
		n="${n##*/}"; id="$(echo "${n%.*}" | tr 'A-Z' 'a-z')"
		if ! fw_id "$id" > /dev/null; then echo "firmwares: name not taken: $id"; fw_bad="A NAME: ONLY A-Z 0-9 _ -"; fw_aside "$f" "$1" "$2"
		elif [ "$(head -c 4 "$t" | od -An -tx1 | tr -d ' \n')" != 0061736d ]; then echo "firmwares: not a .wasm: $id"; fw_bad="NOT A .WASM"; fw_aside "$f" "$1" "$2"
		elif fw_put "$t" "$id" && [ "$2" ]; then mkdir -p "$1/copied" && mv -f "$f" "$1/copied/"; fi
		rm -f "$t"
	done
}
fw_card() { [ -z "$FW_CARD" ] || fw_install "$FW_CARD" 1; return 0; }
# the compiled ones: the newest 64 MB (one gone is compiled again)
fw_tidy() {
	k=0
	for c in $(ls -t "$FW_DATA/fw-cache" 2>/dev/null); do
		k=$((k + $(fw_size "$FW_DATA/fw-cache/$c")))
		[ "$k" -le 67108864 ] || rm -f "$FW_DATA/fw-cache/$c"
	done
}
fw_sticks() {                                  # fw_sticks [1]: what the sticks in now have in their folder "firmwares"
	fw_new=0; fw_bad=""; in=""; has=""         # (1: asked for, READ USB: it says what came of it, whatever it was)
	fw_tidy; fw_card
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
