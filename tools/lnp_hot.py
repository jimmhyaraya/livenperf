#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.7: which functions a block of audio runs, counted on the host (firmware/lnp_hot.txt, read by
tools/lnp_order.py, which puts them first and together in the image: the common ones, then each engine's own).

Each engine in turn plays three parts of chords with the drums, the slicer, the sends and the master, 600 blocks through
mix_block (tests/mix_split_test.c's "mix" scene with the engine's presets), built with gcc --coverage; a function called
300 times or more is that engine's. Those nearly every engine calls are the common ones.

    python3 tools/lnp_hot.py      (after ./build.sh: it needs build/gen; gcc and gcov)
"""
import collections, json, pathlib, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAIN = r'''
/* (Auditor, 24-Dec) the SMK-37's build of the mix: what the test's file does not bring, empty. Their names are the
 * keyboard's, so the ones a block calls are listed as on the keyboard. */
static int lnp_ctl_keys(void) { return 0; }
static void lnp_ctl_midi(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2) { (void)st, (void)ch, (void)d1, (void)d2; }
static void lnp_on_ext_pad(uint32_t k, uint32_t v) { (void)k, (void)v; }
static int lnp_pad_in(uint32_t n, uint32_t v) { (void)n, (void)v; return 0; }
static void lnp_pad_press(uint32_t n, uint32_t v) { (void)n, (void)v; }
static uint32_t st_crc32(const void *p, uint32_t n) { (void)p, (void)n; return 0; }
int main(int argc, char **argv)
{
    uint32_t e = (uint32_t)atoi(argv[1]), b, k;
    int32_t o[2 * CTL];
    cpu1_host_mode();
    cpu1_units = 0;
    if (e >= NENGINES || ENG_HIDDEN(e) || !ENGINES[e]->npresets)
        return 3;
    scene_setup(3);
    if (atoi(argv[2]))
        TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;    /* (Auditor, 24-Dec) the kit the keyboard starts with, the 808: its own code */
    for (k = 0; k < NPART; k++) {
        host_preset(&trk[k], e, (k * 3) % ENGINES[e]->npresets);
        chords(&trk[k], k, 4, 45 + 7 * k);
    }
    trk[0].p[P_REV] = 60, trk[1].p[P_DLY] = 60, trk[2].p[P_CHOR] = 60;
    for (b = 0; b < 600; b++)
        mix_block(o, CTL);
    printf("%s\n", ENGINES[e]->name);
    return 0;
}
'''
# the target's alone, every block: the audio interrupt and what it calls before the mix
FIRST = ["fm1_alnk0_irq", "audio_block", "audio_gate", "mix_block",
         # (Auditor, 24-Dec) the 10 kHz interrupt nested in the render, about 58 times a half block: the SMK-37's scan of
         # keys, pads and faders, its MIDI OUT and the USB audio. The deadline counts its time (audio.c `all`).
         "fm1_timer5_irq", "fm1_input_tick", "fm1__frame", "smk__analog", "smk__pad", "smk__padq", "smk__key_event",
         "smk_curve", "smo_tick", "uac_service", "sie_rd", "sie_wr"]


def main():
    src = (ROOT / "tests/mix_split_test.c").read_text().replace("int main(int argc, char **argv)", "int main_old(int argc, char **argv)")
    hot, names = collections.defaultdict(dict), {}
    with tempfile.TemporaryDirectory() as tmp:
        c = ROOT / "tests/zz_lnp_hot.c"
        c.write_text(src + MAIN)
        try:
            subprocess.run(["gcc", "-O1", "--coverage", "-w", "-DLNP_TEXTURE=1", "-DLNP_SEQ_UI=1", "-DBOARD_SMK37=1", "-Ibuild/gen", "-Ifirmware/src",
                            "-Ifirmware/hal", "-o", tmp + "/prof", "tests/zz_lnp_hot.c", "-lm"], cwd=ROOT, check=True)
        finally:
            c.unlink()
        for e in range(64):
            for g in pathlib.Path(tmp).glob("*.gcda"):
                g.unlink()
            # (Auditor, 24-Dec) each engine four times: one core and two (the SMK-37's split and its waits), the drum
            # machine's first kit and the 808 the keyboard starts with. A function is the engine's in any of them.
            for cores, kit in (("1", "0"), ("2", "0"), ("1", "1"), ("2", "1")):
                for g in pathlib.Path(tmp).glob("*.gcda"):
                    g.unlink()
                r = subprocess.run([tmp + "/prof", str(e), kit], capture_output=True, text=True, env={"CORES": cores, "PATH": "/usr/bin:/bin"})
                if r.returncode:
                    break
                names[e] = r.stdout.strip()
                g = next(pathlib.Path(tmp).glob("*.gcda"))
                d = json.loads(subprocess.run(["gcov", "--json-format", "--stdout", g.name], cwd=tmp, capture_output=True, text=True, check=True).stdout)
                for f in d["files"]:
                    for x in f["functions"]:
                        if x["execution_count"] >= 300:
                            hot[x["name"]][e] = max(hot[x["name"]].get(e, 0), x["execution_count"])
    ne = len(names)
    common = sorted((n for n, v in hot.items() if len(v) > 1), key=lambda n: (-len(hot[n]), -sum(hot[n].values()), n))
    out = ["# made by tools/lnp_hot.py: the functions a block of audio runs (host count), for tools/lnp_order.py",
           "common: " + " ".join(FIRST + [n for n in common if n not in FIRST])]
    for e in sorted(names, key=lambda e: (names[e] != "J-106", e)):   # (the J-106 next to the common ones: the heaviest measured)
        own = sorted((n for n, v in hot.items() if list(v) == [e]), key=lambda n: -hot[n][e])
        if own:
            out.append(names[e] + ": " + " ".join(own))
    (ROOT / "firmware/lnp_hot.txt").write_text("\n".join(out) + "\n")
    print(f"lnp_hot: {ne} engines, {len(common)} common functions, {len(hot) - len(common)} of one engine")
    return 0


if __name__ == "__main__":
    sys.exit(main())
