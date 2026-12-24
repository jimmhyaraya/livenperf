#!/bin/sh
# The editor on the box, on a computer: lnp-host without a sound card and lnp-web on this machine's own address, the PIN
# 123456. No Wi-Fi is touched. Then open what it prints.
#   sh targets/linux/tests/web_try.sh <the editor's folder> [port, 8037] [lnp-host's options, e.g. --window]
# (as root the server lets go of root, as on the box; else it stays the user it is)
set -e
WWW="${1:?the folder with the editor}"; PORT="${2:-8037}"; shift; [ $# -gt 0 ] && shift
B="${B:-build/linux}"; T="${T:-$(mktemp -d)}"; mkdir -p "$T"
cat > "$T/net" <<'SH'
#!/bin/sh
[ "$1" = up ] && echo 127.0.0.1
exit 0
SH
chmod +x "$T/net"
# GLO, INDEX, the page before LANGUAGE, F5
[ -f "$T/s.txt" ] || sh "$(dirname "$0")/web_script.sh" > "$T/s.txt"
"$B/lnp-web" --sock "$T/web.sock" --www "$WWW" --hook "$T/net" --keep "$T/net.d" --cores 0-2 --port "$PORT" --pin 123456 2> "$T/web.log" &
W=$!
trap 'kill $W 2>/dev/null; wait $W 2>/dev/null' EXIT INT TERM
echo "http://127.0.0.1:$PORT/#pin=123456   (files: $T)"
"$B/lnp-host" --data "$T/data" --audio none --web "$T/web.sock" --script "$T/s.txt" --no-rt "$@" > "$T/host.log" 2>&1
