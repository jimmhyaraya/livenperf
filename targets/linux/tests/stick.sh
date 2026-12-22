#!/bin/sh
# usb-stick (mdev's, for the USB sticks) with commands that only say what they would do: no hardware, no root.
#   sh targets/linux/tests/stick.sh       (SH=busybox-sh PATH=applets: with the image's shell and tools)
set -e
S="$(cd "$(dirname "$0")/../buildroot/board/opi-zero2w/rootfs-overlay/usr/lib/livenperf" && pwd)/usb-stick"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/bin" "$T/media" "$T/run" "$T/sys/class/block/sda/sda1" "$T/sys/class/block/sdb"
cat > "$T/bin/blkid" <<'X'
#!/bin/sh
case "$1" in *sda1) echo "$1: LABEL=\"MY GIG'S 1\" UUID=\"12-34\" TYPE=\"vfat\"" ;; *sdb) echo "$1: LABEL=\"MY GIG'S 1\" UUID=\"1\"" ;; *sdc1) echo "$1: LABEL=\"EFI\" UUID=\"1\"" ;; *) echo "$1: UUID=\"9\"" ;; esac
X
cat > "$T/bin/mount" <<X
#!/bin/sh
echo "mount \$*" >> $T/log
case "\$*" in *vfat*sdd1*|*sde1*) exit 1 ;; esac
X
printf '#!/bin/sh\necho "umount $*" >> %s/log\n' "$T" > "$T/bin/umount"; chmod +x "$T"/bin/*
ev() { ACTION=$1 MDEV=$2 SYS="$T/sys" MEDIA="$T/media" DEV=/dev RUN="$T/run" PATH="$T/bin:$PATH" ${SH:-sh} "$S"; }
no() { echo "stick: FAIL $*"; ls "$T/media"; cat "$T/log"; exit 1; }
: > "$T/log"
ev add sda; [ -s "$T/log" ] && no "a disk with partitions mounted itself"
ev add sda1; [ -d "$T/media/MY_GIG_S_1" ] || no "the label"
grep -q "vfat.*nosuid.*flush /dev/sda1 $T/media/MY_GIG_S_1" "$T/log" || no "how it is mounted"
ev add sda1; [ "$(grep -c sda1 "$T/log")" = 1 ] || no "mounted twice"
ev add sdb; [ -d "$T/media/MY_GIG_S_1-2" ] || no "a second one with the same name (and no partitions)"
ev add sdc1; ls "$T/media" | grep -q EFI && no "a Mac's EFI partition"
ev add sdd1; [ -d "$T/media/USB" ] && grep -q "exfat.*sdd1" "$T/log" || no "exFAT, no label"
ev add sde1; [ -e "$T/media/USB-2" ] && no "a stick of another kind left a folder"
ev remove sda1; [ -e "$T/media/MY_GIG_S_1" ] && no "pulled out"; grep -q "umount -l $T/media/MY_GIG_S_1$" "$T/log" || no "not let go"
ev remove sda; ev remove sde1
echo "stick: PASSED"
