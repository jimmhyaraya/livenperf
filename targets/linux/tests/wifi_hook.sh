#!/bin/sh
# The box's own network (the image's /usr/lib/livenperf/wifi, which lnp-web runs) with commands that only say what they would do:
# no Wi-Fi, no root.   sh targets/linux/tests/wifi_hook.sh     (SH="busybox sh": the image's shell)
set -e
S="$(cd "$(dirname "$0")/../buildroot/board/opi-zero2w/rootfs-overlay/usr/lib/livenperf" && pwd)/wifi"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/bin" "$T/sys/class/net/lo" "$T/fw" "$T/card" "$T/proc/77" "$T/proc/78"
echo hostapd > "$T/proc/77/comm"; echo sshd > "$T/proc/78/comm"
# modprobe: an adapter (T/usb) or the board's chip (T/chip) brings wlan0
cat > "$T/bin/modprobe" <<X
#!/bin/sh
echo "modprobe \$*" >> $T/log
case "\$1" in
-r) rm -rf $T/sys/class/net/wlan0 ;;
mt7921u) [ ! -f $T/usb ] || mkdir -p $T/sys/class/net/wlan0/phy80211 ;;
sprdwl_ng) [ ! -f $T/bad ] || exit 1; [ ! -f $T/chip ] || mkdir -p $T/sys/class/net/wlan0/phy80211 ;;
esac
X
cat > "$T/bin/hostapd" <<X
#!/bin/sh
echo "hostapd \$*" >> $T/log; cp "\$4" $T/ap.conf; echo 77 > "\$3"; [ ! -f $T/noap ]
X
cat > "$T/bin/udhcpd" <<X
#!/bin/sh
echo "udhcpd \$*" >> $T/log; cp "\$2" $T/dhcp.conf; echo 78 > "$T/run/udhcpd.pid"
X
for c in ip mount umount killall; do printf '#!/bin/sh\necho "%s $*" >> %s/log\n' "$c" "$T" > "$T/bin/$c"; done
printf '#!/bin/sh\n' > "$T/bin/sleep"; chmod +x "$T/bin/"*
w() { LNP_SSID="${N-LIVEnPERF-1A2B}" LNP_KEY="${K-ABCDE23456}" RUN="$T/run" SYS="$T/sys" FW="$T/fw" CARD="$T/card" PROC="$T/proc" PATH="$T/bin:$PATH" ${SH:-sh} "$S" "$1" 2> "$T/err"; }
no() { echo "wifi_hook: FAIL $*"; cat "$T/log" "$T/err"; exit 1; }
want() { : > "$T/log"; got="$(w up)" && [ "$2" = 0 ] || [ "$2" = 1 ] || no "$1: ended badly"; [ "$got" = "$3" ] || no "$1: $got"; [ "${#got}" -le 23 ] || no "$1: too long for the screen"; }
gone() { [ ! -e "$T/run" ] && [ ! -e "$T/sys/class/net/wlan0" ] || no "$1: something left"; }
want "no file of the maker" 1 "WI-FI FILE MISSING"; gone "no file"
echo x > "$T/card/wcnmodem.bin"
want "no radio" 1 "NO WI-FI"; gone "no radio"; grep -q "mount --bind $T/card $T/fw" "$T/log" && grep -q "^umount $T/fw" "$T/log" || no "the card's file"
: > "$T/bad"; want "a driver that does not load" 1 "NO WI-FI"; rm "$T/bad"
: > "$T/chip"; : > "$T/noap"; want "hostapd fails" 1 "WI-FI DID NOT START"; gone "hostapd fails"; rm "$T/noap"
want "the board's chip" 0 "192.168.42.1"; grep -q "sprdwl_ng disable_powersave=1" "$T/log" || no "power save"
grep -qx "ssid=LIVEnPERF-1A2B" "$T/ap.conf" && grep -qx "wpa_passphrase=ABCDE23456" "$T/ap.conf" && grep -qx "wpa=2" "$T/ap.conf" && grep -qx "interface=wlan0" "$T/ap.conf" || no "its settings"
grep -qx "interface wlan0" "$T/dhcp.conf" && ! grep -q "router\|dns" "$T/dhcp.conf" || no "the addresses"      # (no way out: the phone keeps its own)
case "$(ls -l "$T/run/hostapd.conf")" in -rw-------*) ;; *) no "the key can be read by others" ;; esac
: > "$T/log"; w down; gone "down"; grep -q "ip link set wlan0 down" "$T/log" && grep -q "modprobe -r sprdwl_ng" "$T/log" || no "down"
: > "$T/usb"; rm "$T/chip" "$T/card/wcnmodem.bin"
want "a USB adapter" 0 "192.168.42.1"; ! grep -q "modprobe sprdwl_ng\|mount --bind" "$T/log" || no "the board's chip too"; w down
N='A
wpa=0' want "a name of tricks" 1 "NO WI-FI"; K=short want "a short key" 1 "NO WI-FI"; N= K= want "none" 1 "NO WI-FI"
echo "wifi_hook: PASSED"
