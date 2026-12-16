LIVEnPERF OS for the Orange Pi Zero 2W (Buildroot)
===================================================

This is a Buildroot external tree. It builds a microSD image that boots straight into lnp-host
(targets/linux/LNP-HOST.txt), which runs LIVEnPERF without the VIBE host. It uses only public sources: Buildroot
2026.11, the board's mainline support (Linux 6.12.3 and TF-A v2.11 as in Buildroot's own orangepi_zero2w_defconfig;
U-Boot is Buildroot's default 2026.10, because the binman of 2024.10 needs Python's pkg_resources, which current
setuptools no longer ships), and this repository.

STATUS: built by CI, never booted. No hardware has run it yet.

What is in it
  - Kernel with PREEMPT_RT (mainline on arm64 since 6.12), HZ 1000 and the performance CPU governor. isolcpus=3
    reserves core 3, and lnp-host --cpu 3 runs the audio and the control thread there.
  - USB audio and MIDI (snd-usb-audio, ALSA sequencer). The service uses the first "USB-Audio" card it finds, through
    plughw, and waits for one to be plugged in.
  - The 4" SPI display ST7796S through panel-mipi-dbi (/dev/fb0, RGB565). Its start-up commands are in
    /lib/firmware/livenperf,st7796s-480x320.bin, written by board/opi-zero2w/post-build.sh.
  - The FT6336U touch panel (edt-ft5x06, as focaltech,ft6236), a power button (gpio-keys: KEY_POWER held for 2 s
    saves and switches off) and a status LED (heartbeat).
  - Read-only root (ext4, mounted ro): a power cut cannot damage the system. The firmware's files live in /data
    (partition 2, ext4, 256 MB), written as temporary file + fsync + rename.
  - /log (partition 3, FAT, label LNPLOG, 32 MB): report.txt (what the kernel found: sound cards and their rates,
    input devices, framebuffer, MIDI ports, USB, kernel messages), dmesg.txt, and lnp-host.txt (copied every 10 s; a
    line every 5 s with blocks, worst block and xruns). Read it with the card in a Mac or PC (ignore the warning
    about the other partitions).
  - Serial console on ttyS0, 115200 8N1 (pins 8 TX, 10 RX, 6 GND), root login without a password (a development
    image). No network, no Wi-Fi: the Wi-Fi chip (UWE5622) has no mainline driver.
  - Tools for the first tests: aplay, speaker-test, amidi, aconnect, aseqdump, evtest.

Pins (a PROPOSAL, in board/opi-zero2w/dts/allwinner/sun50i-h618-orangepi-zero2w-livenperf.dts; check against the panel's own
pin list before wiring)
  display (SPI1)   23 SCK (PH6), 19 MOSI (PH7), 24 CS (PH5), 18 DC (PH4), 16 RESET (PI14), 12 backlight (PI1),
                   1 or 17 3.3 V, any GND
  touch (I2C1)     5 SCL (PI7), 3 SDA (PI8), 11 INT (PH2), 13 RESET (PH3)
  power button     37 (PI16) to GND          status LED   40 (PI3) through 330 ohm to GND
Pin numbers come from the Orange Pi Zero 2W header table
(https://deepbluembedded.com/orange-pi-zero-2w-pinout-datasheet-schematic/), the functions from Linux's
pinctrl-sun50i-h616.c.

To check on the hardware (marked [check] in the files)
  - ST7796S start-up: MADCTL 0x28 (landscape), inversion on (INVON). If the colours are inverted, remove the 0x21
    command. If the picture is mirrored, change 0x28 (0xE8, 0x68 ...).
  - SPI speed 32 MHz with about 15 cm of cable (spi-max-frequency).
  - Touch orientation: the panel is portrait (320 x 480). Use lnp-host --touch-swap / --touch-inv-x / --touch-inv-y
    through /etc/default/livenperf (LNP_HOST_ARGS="..."). /etc is read-only: mount -o remount,rw / to edit.

Build (Linux, about 1 hour the first time)
  python3 tools/gen_*.py ... (the generators, as in .github/workflows/linux.yml)
  git clone -b 2026.11 https://github.com/buildroot/buildroot /tmp/buildroot
  make -C /tmp/buildroot BR2_EXTERNAL=$PWD/targets/linux/buildroot O=/tmp/br livenperf_opi_zero2w_defconfig
  make -C /tmp/br
  -> /tmp/br/images/sdcard.img      (CI: .github/workflows/linux-image.yml, artifact livenperf-os-opi-zero2w)
  make -C /tmp/br legal-info        -> the sources and licences of everything in the image (GPL)

Writing the card: a SEPARATE microSD. The board's own SPI flash is never touched. To go back, remove the card.

Licences: lnp-host and the firmware are GPL-3.0-only. The VIBE FM SDK glue is Apache-2.0 and its fonts are OFL-1.1.
Linux is GPL-2.0, U-Boot is GPL-2.0+, TF-A is BSD-3-Clause, and BusyBox and alsa-lib/alsa-utils are GPL/LGPL.
legal-info lists them all. The image contains no binary blobs: no SCP firmware (SCP=/dev/null), no Wi-Fi firmware
and no GPU driver. "VIBE FM" is Sven Trogus's trademark: this image is "built with the VIBE FM SDK" and nothing more.
