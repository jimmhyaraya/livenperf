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
    plughw; after 5 s without one it uses the I2S module (below), and without either it keeps waiting.
  - The I2S audio module: DAC PCM5102A (out) and ADC PCM1808 (in) on I2S0 of the H616's audio hub, the ALSA card
    "LNPI2S" (playback and capture, 48 kHz, I2S, the SoC the clock master, MCLK 256 fs for the ADC). The H616's I2S
    is not in mainline Linux (not even 7.4): the image carries Armbian's audio hub driver
    (board/opi-zero2w/patches/linux, GPL-2.0, taken from Armbian's sunxi-6.12 patches). [check] DMA DRQ 3 and the
    card's name on the board. The input is LINE IN only (PCM1808): no mic preamp, no phantom power.
  - A backport to 6.12.3 of the ALSA fix for two USB MIDI ports with the same name (Novation Launchkey MK4: MIDI and DAW;
    patches/linux/0002, in stable since 6.12.31). Names only; lnp-host does not depend on it.
  - DIN MIDI on UART2 (serial-midi, 31250 baud): an ALSA raw MIDI port that the sequencer sees like a USB one.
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
    image). No network, no Wi-Fi (unless built in: "Wi-Fi", below).
  - Tools for the first tests: aplay, speaker-test, amidi, aconnect, aseqdump, evtest.

Pins (a PROPOSAL, in board/opi-zero2w/dts/allwinner/sun50i-h618-orangepi-zero2w-livenperf.dts; check against the panel's own
pin list before wiring)
  display (SPI1)   23 SCK (PH6), 19 MOSI (PH7), 24 CS (PH5), 18 DC (PH4), 16 RESET (PI14), 31 backlight (PI15),
                   1 or 17 3.3 V, any GND
  touch (I2C1)     5 SCL (PI7), 3 SDA (PI8), 11 INT (PH2), 13 RESET (PH3)
  power button     37 (PI16) to GND          status LED   36 (PC12) through 330 ohm to GND
  audio (I2S0)     29 MCLK (PI0) to the ADC's SCKI, 12 BCLK (PI1) and 35 LRCK (PI2) to both chips,
                   40 DOUT (PI3) to the DAC's DIN, 38 DIN (PI4) from the ADC's DOUT  (the Raspberry Pi's I2S pins)
  DIN MIDI (UART2) 15 TX (PI5) MIDI OUT, 22 RX (PI6) MIDI IN through the optocoupler
  DIN THRU select  33 (PI12, gpiochip0 line 268) RESERVED: the hardware THRU's 74HC157, 1 = IN to OUT, 0 = the UART.
                   GLO > MIDI OPTIONS > DIN OUT (F5): OUT, OUT+THRU (the IN merged by lnp-host), THRU. Without the
                   74HC157 (the module prototype) THRU is a copy by lnp-host. [check] line 268 on the board (gpioinfo).
  (2026-12-19: the backlight moved from 12 and the LED from 40 to free the I2S pins.) Still free GPIOs: 7 (PI13),
  21 (PH8, SPI1 MISO, unused by the display), 26 (PH9), 27/28 (PI10/PI9: I2C2 or UART3).
  5 V hold         32 (PI11): high while the system runs, low for good at the end of a power off, after everything is
                   saved. An electronic switch in the box, on while POWER is ON or this pin is high (a pull-down on it),
                   cuts the 5 V of the board, the hub and the keyboard. Needed: with 5 V there the board does not start
                   again from pin 37, and its USB keeps its 5 V after a power off. Nothing on the pin: a power off as before.
  USB-C (OTG)      the same socket that takes the power is a USB MIDI unit, "LIVEnPERF", on a computer (S80usbmidi): the
                   web editor. In the box its data wires go to the rear CHARGE / PC socket.
  USB sticks       FAT and exFAT, mounted by themselves under /media (usr/lib/livenperf/usb-stick, from mdev): read in
                   FILES as USB; what is saved to the card is copied there too, in "VIBE FM/livenperf".
Pin numbers come from the Orange Pi Zero 2W header table
(https://deepbluembedded.com/orange-pi-zero-2w-pinout-datasheet-schematic/), the functions from Linux's
pinctrl-sun50i-h616.c.

To check on the hardware (marked [check] in the files)
  - The computer sees LIVEnPERF at the USB-C, and the editor reads and writes with it. Pin 32 high from the start, low
    at the end of a power off. A stick in and out ten times; a stick pulled out while it plays: no audio cut.
  - ST7796S start-up: MADCTL 0x28 (landscape), inversion on (INVON). If the colours are inverted, remove the 0x21
    command. If the picture is mirrored, change 0x28 (0xE8, 0x68 ...).
  - SPI speed 32 MHz with about 15 cm of cable (spi-max-frequency).
  - Touch orientation: the panel is portrait (320 x 480). Use lnp-host --touch-swap / --touch-inv-x / --touch-inv-y
    in livenperf.conf on the LNPLOG partition (LNP_HOST_ARGS="..."), editable on a Mac or PC.

A Launchkey's round trip, and how many lights and texts a second it takes: lnp-ping (lnp-latency runs it first).
From the key to the sound: the command lnp-latency (serial console), or LNP_TEST=latency in livenperf.conf on LNPLOG:
measured once at the next start, about 2 minutes, in latency.txt there (targets/linux/lnp_latency.h says what it times).

Wi-Fi (NOT in the image unless asked for; never tried on the board)
  For the editor on the box (LNP-HOST.txt, "The editor on the box"): the box makes its own network, 2.4 GHz, WPA2, off at each start.
    sh web/editor/box.sh /tmp/ed && mkdir -p build && cp -r /tmp/ed/box build/editor-box          # the page
    cat targets/linux/buildroot/configs/livenperf_opi_zero2w_defconfig \
        targets/linux/buildroot/board/opi-zero2w/wifi/buildroot.fragment > /tmp/wifi_defconfig
    make -C /tmp/buildroot BR2_EXTERNAL=$PWD/targets/linux/buildroot O=/tmp/br defconfig BR2_DEFCONFIG=/tmp/wifi_defconfig
  It adds hostapd, BusyBox's udhcpd, the kernel's Wi-Fi as modules (loaded only while it is ON), the board file with the chip's
  nodes (wifi/dts) and the driver (package/uwe5622: Armbian's, GPL-2.0, out of tree). The network is made by
  /usr/lib/livenperf/wifi (up, down); 192.168.42.1, no way to the internet.
  The chip needs the maker's CLOSED files, which are not in this repository nor in the image: wcnmodem.bin and
  wifi_2355b001_1ant.ini, copied by the owner into a folder "wifi" on the LNPLOG partition. Without them the screen says WI-FI FILE
  MISSING. No licence to pass them on was found: do not put them in an image for others. The driver's own sources carry a copy of
  that firmware (unisocwcn/fw/*.hex, not used here): legal-info leaves them out, and whoever is given the image is also owed the
  sources without that folder.
  A USB adapter with a MediaTek MT7921U or MT76x2U goes first if there is one: driver in mainline, firmware in linux-firmware
  (choose BR2_PACKAGE_LINUX_FIRMWARE_MEDIATEK_MT7921 and read its licence first).
  Checked without a board: the script (tests/wifi_hook.sh; and with real addresses between two network namespaces), hostapd takes its
  settings, the board file and the driver compile against 6.12.3 with this kernel's settings, the options resolve in Buildroot.
  To check on the board [check]: the driver under PREEMPT_RT; audio cuts and noise in LINE IN with the Wi-Fi on, and when it goes on
  and off; unloading the driver (down) ten times; an iPhone and an Android that keep the network though it has no internet; both QR
  codes read from the 4" screen; range inside the box; the current it takes; the board's antenna.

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
