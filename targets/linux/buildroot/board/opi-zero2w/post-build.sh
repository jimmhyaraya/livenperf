#!/bin/sh
# LIVEnPERF OS post-build: boot menu (read-only root, core 3 kept for the audio), /data, the display's start-up file.
set -e
BOARD="$(dirname "$0")"
PARTUUID="$("$HOST_DIR/bin/uuidgen")"
DTB=sun50i-h618-orangepi-zero2w-livenperf
grep -q '^BR2_PACKAGE_UWE5622=y' "$BR2_CONFIG" && DTB=$DTB-wifi          # (the board's own Wi-Fi chip: README.txt, "Wi-Fi")
install -d "$TARGET_DIR/boot/extlinux"
cat > "$TARGET_DIR/boot/extlinux/extlinux.conf" <<EOT
LABEL livenperf
  kernel /boot/Image
  fdt /boot/$DTB.dtb
  append root=PARTUUID=$PARTUUID ro rootwait rootfstype=ext4 console=ttyS0,115200 quiet panic=10 isolcpus=3 irqaffinity=0-2
EOT
sed "s/%PARTUUID%/$PARTUUID/g" "$BOARD/genimage.cfg.in" > "$BINARIES_DIR/genimage.cfg"
# The first files of the LNPLOG partition (FAT, read on a Mac or PC): what it holds, and an example of settings.
mkdir -p "$BINARIES_DIR/lnplog"
cat > "$BINARIES_DIR/lnplog/README.txt" <<'TXT'
LIVEnPERF OS - LNPLOG
This partition is written by the device and read on a Mac or PC.
  report.txt      what the system found at start: sound cards, display, touch, MIDI ports, USB, kernel messages
  dmesg.txt       all kernel messages
  lnp-host.txt    a line every 5 s: blocks, worst block (ms), xruns (audio dropouts)
  temp.txt        every 10 s: seconds since start and the chip temperature (millidegrees)
  latency.txt     how long a key takes to sound (LNP_TEST=latency in livenperf.conf)
  power.txt       the power test: starts by itself, audio cuts, USB drops (LNP_TEST=power in livenperf.conf)
  livenperf.conf  settings read at start (see the example inside)
TXT
cat > "$BINARIES_DIR/lnplog/livenperf.conf" <<'TXT'
# LIVEnPERF OS settings, read at start. Remove the # in front of a line to use it.
# Touch panel turned or mirrored: try combinations of --touch-swap --touch-inv-x --touch-inv-y
#LNP_HOST_ARGS="--touch-swap --touch-inv-y"
# Launchkey MK4: 1 the pads in DAW mode, 2 the buttons' lights by the palette (not by brightness), 3 both (one LNP_HOST_ARGS line only)
#LNP_HOST_ARGS="--ctlr-opt 2"
# Launchkey MK4: its lights at most this bright, 1-100 % (less current; the keyboard keeps it, 100 puts it back)
#LNP_HOST_ARGS="--ctlr-light 40"
# How long a key takes to sound, measured once at the next start (about 2 minutes: 60 notes by itself, then play 20
# notes, one a second, on the keyboard). The result: latency.txt, here.
#LNP_TEST=latency
# The power test, at every start until this line gets its # back: a chord without end, the chip and the lights at their
# most, and power.txt here with what went wrong. Turn the volume down first. A Launchkey's lights stay at 100 %.
#LNP_TEST=power
TXT


grep -q " /data " "$TARGET_DIR/etc/fstab" || echo "/dev/mmcblk0p2	/data	ext4	noatime,nofail,nosuid,nodev,noexec	0	0" >> "$TARGET_DIR/etc/fstab"
grep -q " /log " "$TARGET_DIR/etc/fstab" || echo "/dev/mmcblk0p3	/log	vfat	noatime,nofail,flush,nosuid,nodev,noexec	0	0" >> "$TARGET_DIR/etc/fstab"
install -d "$TARGET_DIR/data" "$TARGET_DIR/media"
# USB sticks: each one mounted under /media (a tmpfs, the root is read-only) by usb-stick, from mdev; first match, so on top
grep -q " /media " "$TARGET_DIR/etc/fstab" || echo "tmpfs	/media	tmpfs	mode=0755,size=64k,nosuid,nodev,noexec	0	0" >> "$TARGET_DIR/etc/fstab"
grep -q usb-stick "$TARGET_DIR/etc/mdev.conf" || {
	{ echo "sd[a-z][0-9]*	root:root 660 */usr/lib/livenperf/usb-stick"; cat "$TARGET_DIR/etc/mdev.conf"; } > "$TARGET_DIR/etc/mdev.new"
	mv "$TARGET_DIR/etc/mdev.new" "$TARGET_DIR/etc/mdev.conf"
}

# panel-mipi-dbi's firmware file: "MIPI DBI" + 7 zero bytes + version 1, then command, count, parameters...
# (command 0, 1 parameter = sleep that many ms). ST7796S, landscape 480 x 320, RGB565. [check on the panel]
install -d "$TARGET_DIR/lib/firmware"
printf 'MIPI DBI\000\000\000\000\000\000\000\001'\
'\001\000\000\001\170'\
'\021\000\000\001\170'\
'\360\001\303\360\001\226'\
'\066\001\050'\
'\072\001\125'\
'\264\001\001'\
'\360\001\074\360\001\151'\
'\041\000'\
'\051\000\000\001\024' > "$TARGET_DIR/lib/firmware/livenperf,st7796s-480x320.bin"
