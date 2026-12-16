QA of lnp-host with the SMK-37 as its controller (LIVEnPERF 2.0), without hardware
=================================================================================

qa_host.c compiles the whole of targets/linux/lnp_linux.c (unchanged, its main renamed) with fakeseq.h in place of
alsa-lib: an ALSA sequencer with devices that plug in and out, subscriptions, announcements and every message the host
sends recorded per device. The SMK is the real controller firmware, firmware/src/lnp_ctl.c, in tests/lnp_ctl_peer (a
process of its own). The host runs the VIBE target (lnp_ctlh.c, the pads, the faders, the editor) as on the Orange Pi.

  SMK (lnp_ctl.c)  <->  "SMK" client 20  <->  lnp-host: midi_poll / midi_send / lnp_route.h  <->  the firmware
                        "EDITOR" 24, "KBD2" 28 (hardware), "SOFT" 130 (software: must never be joined)

Checked: what the SMK shows (texts, button lights, pad colours, screen lines) is what the host sent and did; each
SysEx kind reaches only its own port; nothing keeps sounding once everything is let go (RMS of the WAV, on T2 WARM PAD,
which sustains, so a lost note-off shows); no crash and no sanitizer report.

Run:  VIBE_SDK=<vibe-fm-sdk checkout> sh targets/linux/tests/qa/run.sh [x86|a64|asan|tsan] [scenario|all]
      (generators first, as in .github/workflows/linux.yml; a64: CC_A64=<aarch64-linux-musl cc>, qemu-aarch64)
      QA_REALTIME=1: real-time pacing instead of --fast.  QA_TRACE=1: every frame the host sends the SMK.

Scenarios: handshake, keys, buttons, songs, pads, unplug, editor, editor2, two-smk, burst, burst2, mode, idle-flash,
save-held, garbage, silent, storm, rate, sxpieces, latency.

ThreadSanitizer (CI: run.sh tsan with QA_REALTIME=1, the flows truly in parallel): a race not listed in
tsan-known.supp fails the run; each line there names its owner (the VIBE SDK, Port, the Linux image).

Known failures (QA_KNOWN in run.sh; reported to the owners, 16-dic-2026; take each out when it is fixed):
  editor   (L2, after 1.4.3's v_sx_q in livenperf.c, which fixed editor2: two or ten GETs in one pass, a reply each)
           200 editor requests in one pass: v_sx_q (4 KB) fills, as the host takes one SysEx per pass (~66 a
           second); 124 replies of 200, and the SMK's frames wait behind the editor's for seconds (1 frame in 2 s).
  sxpieces a long SysEx in pieces (ALSA's rawmidi bridge, ~256 bytes an event): lnp-host hands each piece on as a
           SysEx of its own, so a cut one is taken in part (a backup DATA shorter than sent, a 1.5 KB or a 5 KB
           SysEx answered from its first piece). Joined per sender in the Linux image's PR 29 (7eb3c39).
Fixed: burst2 (L1, more than ~250 MIDI messages in one pass left notes sounding): vq 4096 in livenperf.c (PR 36).
