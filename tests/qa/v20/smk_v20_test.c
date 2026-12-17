/* QA LIVEnPERF 2.0 "La pantalla principal muestra sonidos" on the SMK-37 Pro / Elite (BOARD_SMK37=1).
 * The SMK harness as it is (tests/qa/smk_test.c: frame, press, knob, pad_on / pad_tap, fader, key_on, go_show, the
 * text probe in gfx.c cv_text), its own main renamed; the 2.0 cases in smk_v20_test_cases.h:
 *   1. TX  no text drawn, no tip, no GLO help, no BUTTON MAP, no K5-K8 column, no message and no fader / pad name
 *          says T1 / T2 / T3 (or TRACK 1..3)                                         (measurable today)
 *   2. SN  pads SOUNDS = the song's list of sounds (order, colours, the drums out); a pad picks, the keys play it
 *   3. ST  STAGE pads SOUND-, SOUND+, STOP >, DRUMS; nothing else moves
 *   4. FD  each fader drives what its label says (QF-01), SHOW keeps nothing (QF-05)  (labels: today; sound: contract)
 *   5. SL  K4 / SELECT walk the sounds; LA: 4 sounds with LATCH: 3 at most, the oldest cut
 * 2..5 need Core's contract (lnp_play_place, lnp_place_of, the chosen sound in lnp_view.h): built only with
 * -DQA_V20_CONTRACT=1 (run_smk_v20.sh finds it in firmware/src); without it each prints "PENDIENTE CONTRATO: <case>".
 * Built by tests/qa/v20/run_smk_v20.sh on a copy of the tree: -DBOARD_SMK37=1 -DLNP_VIEW=1 [-DQA_V20_CONTRACT=1].
 * Usage: smk_v20_test [all|quick] ; "FAIL <ID> ...", "T123 ..." (each T1-T3 text found), "SUMMARY ..." */
#include "../smk_test.c"                                /* (its main renamed qa_smk_main in the copy by run_smk_v20.sh) */

#include "smk_v20_test_cases.h"

int main(int argc, char **argv)
{
    const char *m = argc > 1 ? argv[1] : "all";
    unsigned i;
    setvbuf(stdout, 0, _IOLBF, 0);
    v20_all(!strcmp(m, "quick"));
    for (i = 0; i < qa_nid; i++)
        printf("COUNT %s %u\n", qa_ids[i], qa_idn[i]);
    printf("SUMMARY v20 %s contract=%d fails=%d\n", m, QA_V20_CONTRACT, fails);
    return 0;
}
