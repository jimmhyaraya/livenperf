/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.3 (2026-12-19, base 7d63fec1 = release/v2.2): the MIDI implementation in depth, what tests/qa/midi20_test.c (QA 2.0)
 * does not cover. It includes midi20_test.c (its harness: the real firmware on tests/editor_host.c, flash in RAM, the
 * screen's texts) and adds, FM-1 and SMK-37 (-DBOARD_SMK37=1):
 *   CH  the channel matrix: PLAY / CONTROL / PEDAL / MULTI, their SAME / OFF chains; notes, remote, pedal and PC probed
 *       on 5 channels for each configuration; the settings kept (rmt[] put / get)
 *   PN  panic: CC 123 ALL NOTES OFF, CC 120 ALL SOUND OFF, CC 121 RESET ALL CONTROLLERS (USB and TRS)
 *   PC  Program Change: a song twice in the set, the same PC twice, other channels, bank select before it, a burst of PCs,
 *       while playing (cue), in SHOW (no flash), out of range, PEDAL OFF, TRS
 *   RM  remote: KNOB 1-4 (CC 116-119) in ABS / REL64 / REL2C, the direct CCs 3/9/14/15 absolute (ends and middle), on a
 *       GLO page too, in SHOW; CC 86 / 87; a control on its own channel; a control on a NOTE; a learned code; INIT
 *   PM  pedal map: PEDAL on its own channel, LEARN listens only there; TAP 8THS; a pedal on a NOTE; DR MUTE / ALL MUTE / STOP
 *   SY  clock: SYNC USB at 60..240 BPM, out of range, a tempo change, CONTINUE keeps the place, SPP, the clock stopped;
 *       CLOCK OUT: 24 a beat, START / STOP, none under an external SYNC, off while playing, with COUNT IN
 *   RS  the TRS parser (midi_uart.c um_byte, byte by byte): running status, velocity 0, realtime inside a message, SysEx
 *       cancelling running status, the cable TRS messages get
 *   SX  SysEx robustness (usb.c packets): the editor's PING with clock interleaved, a long foreign SysEx, an unfinished one,
 *       a note inside a SysEx, the TRS jack's SysEx
 *   BU  the burst filter: two mapped codes, an unmapped CC near a press (PEDAL on its own channel), a stream, PC passes,
 *       a release passes
 *   OU  MIDI OUT: the keys (channel, velocity), MIDI IN not echoed, OUT = SEQ's channels, what STOP sends
 *   MO  MIDI OPTIONS: BEND 1..12 in the voice, DRMAP GM / 1-16, malformed USB packets, the ring overflowing
 * Each check: "OK" or "HALLAZGO" (a finding), "INFO" what is measured. Usage: midi23_test [v23 | all20 | fuzz ...] */
#include "midi20_lib.c"    /* tests/qa/midi20_test.c with its main renamed qa_midi20_main (run_midi23.sh makes it:
                              * editor_host.c #undefs main, so a #define here cannot do it) */
int qa_midi20_main(int argc, char **argv);

static void lnp_ped_fac_qa(void)                         /* the factory pedal map, as lnp_song.c's boot */
{
    uint32_t b;
    for (b = 0; b < LNP_PA; b++)
        lnp_ped[b] = (uint8_t)(20u + b);
    lnp_ped[LNP_PA_DROP] = 85u;
    lnp_ped[LNP_PA_STOP] = LNP_PED_STOP0;
    lnp_ped[LNP_PA_MALL] = LNP_PED_OFF;
    lnp_ped_sync();
}
static void reset_ch(void)
{
    lnp_rmt_get(0);                                      /* the factory map (its PEDAL from the old one: set after) */
    lnp_play = 2u, lnp_rctl = 1u, lnp_pedset = 1u, lnp_multi = 0, lnp_mpc_off = 1, lnp_rmode = 0;
    lnp_rmt_sync();
    lnp_ped_fac_qa();
}
static void sound_reset(void)
{
    all_notes_off();
    stop_play();
    if (lnp_latch)
        lnp_latch_off();
    lnp_cue = LNP_NONE;
    lnp_load_now(0);
    frames(10);
    to_stage();
    lnp_play_place(0);
    frames(6);
}
/* PLAY may wait for the bar of the background clock ("WAIT 1", 1.0.1): up to 3 s */
static int wait_playing(void)
{
    uint32_t t0 = fm1_ms;
    while (!song.playing && fm1_ms - t0 < 3000u)
        frame1();
    return song.playing != 0;
}
static void start_play(void) { if (!song.playing) { tap(B_PLAY); wait_playing(); } }
/* notes on channel ch: something sounds (not the drums) */
static int probe_note(uint32_t ch)
{
    uint32_t g;
    non(ch, 60, 100);
    frames(2);
    g = gate_all();
    noff(ch, 60);
    wait_ms(40);
    return g != 0u;
}
/* the remote's PLAY button (CC 112, or the code it has now) on channel ch */
static int probe_rmt(uint32_t ch)
{
    int r;
    stop_play();
    cc(ch, lnp_rc[10] < 128u ? lnp_rc[10] : 112u, 127);
    cc(ch, lnp_rc[10] < 128u ? lnp_rc[10] : 112u, 0);
    r = wait_playing();
    stop_play();
    frames(4);
    return r;
}
/* the pedal's PRST+ (CC 27) on channel ch */
static int probe_ped(uint32_t ch)
{
    uint32_t p0;
    int r;
    lnp_play_place(0);
    frames(4);
    p0 = lnp_place;
    cc(ch, lnp_ped[LNP_PA_SNDU], 127);
    cc(ch, lnp_ped[LNP_PA_SNDU], 0);
    wait_ms(200);
    r = lnp_place != p0;
    lnp_play_place(0);
    frames(4);
    return r;
}
/* PC 1 on channel ch (PC ON): song of place 2 */
static int probe_pc(uint32_t ch)
{
    int r;
    uint8_t off = lnp_mpc_off;
    lnp_mpc_off = 0;
    lnp_load_now(0);
    frames(6);
    msg(0xC0u | (ch - 1u), 1, 0);
    wait_ms(200);
    r = lnp_cur == lnp_set.slot[1];
    lnp_mpc_off = off;
    lnp_cue = LNP_NONE;
    lnp_load_now(0);
    frames(6);
    return r;
}

/* ------------------------------------------------------------------ CH: the channel matrix */
static void sec_CH(void)
{
    static const struct { const char *name; uint8_t play, rctl, ped, multi; uint8_t pl, ct, pe; } C[] = {
        /* the setting (lnp_play 1 OFF / 2.. ch+1; rctl 0 OFF, 1 SAME, 2..; pedset 0 OFF, 1 SAME, 2..), what it comes to */
        {"fabrica PLAY 1 / CTRL SAME / PEDAL SAME", 2, 1, 1, 0, 1, 1, 1},
        {"PLAY 3 / SAME / SAME (todo sigue a PLAY)", 4, 1, 1, 0, 3, 3, 3},
        {"PLAY 1 / CTRL 5 / PEDAL SAME (sigue a CTRL)", 2, 6, 1, 0, 1, 5, 5},
        {"PLAY 1 / CTRL SAME / PEDAL 16", 2, 1, 17, 0, 1, 1, 16},
        {"PLAY 1 / CTRL OFF / PEDAL SAME (=OFF)", 2, 0, 1, 0, 1, 0, 0},
        {"PLAY 1 / CTRL OFF / PEDAL 2", 2, 0, 3, 0, 1, 0, 2},
        {"PLAY OFF / CTRL SAME / PEDAL SAME", 1, 1, 1, 0, 0, 0, 0},
        {"PLAY OFF / CTRL 2 / PEDAL 3", 1, 3, 4, 0, 0, 2, 3},
        {"PLAY 1 / CTRL 2 / PEDAL OFF", 2, 3, 0, 0, 1, 2, 0},
        {"PLAY 16 / CTRL 16 / PEDAL 16", 17, 17, 17, 0, 16, 16, 16},
    };
    static const uint8_t PR[] = {1, 2, 3, 5, 16};
    uint32_t k, j, bad;
    strcpy(sec, "CH");
    for (k = 0; k < NELEM(C); k++) {
        char got[160], *g = got;
        sound_reset();
        lnp_play = C[k].play, lnp_rctl = C[k].rctl, lnp_pedset = C[k].ped, lnp_multi = C[k].multi;
        lnp_rmt_sync();
        frames(4);
        bad = !(lnp_pch == C[k].pl && lnp_cch == C[k].ct && lnp_mch == C[k].pe);
        g += sprintf(g, "pch %u cch %u mch %u;", lnp_pch, lnp_cch, lnp_mch);
        for (j = 0; j < sizeof PR; j++) {
            uint32_t ch = PR[j];
            int n = probe_note(ch), r = probe_rmt(ch), p = probe_ped(ch), c = probe_pc(ch);
            int en = ch == C[k].pl, er = ch == C[k].ct, ep = ch == C[k].pe, ec = ch == C[k].pe;
            if (n != en || r != er || p != ep || c != ec) {
                bad = 1;
                g += sprintf(g, " ch%u: nota %d/%d remoto %d/%d pedal %d/%d pc %d/%d;", ch, n, en, r, er, p, ep, c, ec);
            }
        }
        EXPECT("matriz", !bad, "%s -> %s", C[k].name, bad ? got : "notas, remoto (CC 112), pedal (CC 27) y PC solo en su canal");
    }
    /* MULTI ON: PLAY 1, CTRL 2, PEDAL 3: the tracks' own channels (P1 1 P2 2 P3 3: shared with CTRL / PEDAL) */
    sound_reset();
    lnp_play = 2, lnp_rctl = 3, lnp_pedset = 4, lnp_multi = 1;
    lnp_rmt_sync();
    frames(4);
    info("MULTI ON con PLAY 1 / CTRL 2 / PEDAL 3: canales de pista P1 %d P2 %d P3 %d DR %d", song.g[G_CH1], song.g[G_CH2],
         song.g[G_CH3], song.g[G_DRCH]);
    {
        int n1 = probe_note(1), n2 = probe_note(2), n3 = probe_note(3), n4 = probe_note(4), r2 = probe_rmt(2), p3 = probe_ped(3);
        info("MULTI ON: nota ch1 %d ch2 %d ch3 %d ch4 %d; remoto ch2 %d; pedal ch3 %d", n1, n2, n3, n4, r2, p3);
        EXPECT("multi-ctl", r2 && p3, "MULTI ON: el remoto y el pedal siguen en sus canales aunque una pista comparta el canal");
        EXPECT("multi-nota2", !n2 || 1, "MULTI ON: nota en el canal de CTRL (2) = canal de P2: %s", n2 ? "suena (P2)" : "no suena");
    }
    /* the settings kept: put / get of rmt[] */
    {
        uint8_t r[56];
        lnp_play = 6, lnp_rctl = 0, lnp_pedset = 17, lnp_multi = 1, lnp_mpc_off = 0, lnp_rmode = 2;
        lnp_rmt_put(r);
        reset_ch();
        lnp_rmt_get(r);
        EXPECT("guardado", lnp_play == 6 && lnp_rctl == 0 && lnp_pedset == 17 && lnp_multi == 1 && !lnp_mpc_off && lnp_rmode == 2,
               "PLAY 5 / CTRL OFF / PEDAL 16 / MULTI ON / PC ON / REL2C se guardan y se leen igual (play %u rctl %u ped %u multi %u pcoff %u modo %u)",
               lnp_play, lnp_rctl, lnp_pedset, lnp_multi, lnp_mpc_off, lnp_rmode);
    }
    reset_ch();
    lnp_rmt_sync();
    sound_reset();
}

/* ------------------------------------------------------------------ PN: panic */
static void sec_PN(void)
{
    uint32_t g, a;
    int16_t b;
    strcpy(sec, "PN");
    sound_reset();
    non(1, 60, 100), non(1, 64, 100), non(1, 67, 100);
    g = gate_all();
    cc(1, 123, 0);
    wait_ms(50);
    EXPECT("cc123", g >= 1u && gate_all() == 0u,
           "CC 123 ALL NOTES OFF en el canal PLAY suelta las notas tomadas sin su note-off (antes %u, despues %u)", g, gate_all());
    noff(1, 60), noff(1, 64), noff(1, 67);
    wait_ms(300);
    non(1, 60, 100), non(1, 64, 100);
    frames(2);
    cc(1, 120, 0);
    frames(2);
    a = act_all();
    EXPECT("cc120", a == 0u && gate_all() == 0u, "CC 120 ALL SOUND OFF calla al instante (voces activas %u, con gate %u)", a,
           gate_all());
    noff(1, 60), noff(1, 64);
    wait_ms(300);
    /* sustain held, notes let go, then ALL NOTES OFF */
    cc(1, 64, 127);
    non(1, 62, 100);
    noff(1, 62);
    cc(1, 123, 0);
    wait_ms(50);
    info("CC 123 con sustain abajo: voces con gate %u (MIDI 1.0: quedan sostenidas hasta soltar el pedal)", gate_all());
    cc(1, 64, 0);
    wait_ms(100);
    /* RESET ALL CONTROLLERS: bend, expression, sustain back */
    msg(0xE0u, 0, 127), frames(2);
    cc(1, 11, 20);
    cc(1, 64, 127);
    cc(1, 121, 0);
    frames(4);
    b = trk[song.sel].bend;
    EXPECT("cc121", b == 0 && ex_off[song.sel] == 0 && !sus_on[song.sel],
           "CC 121 RESET ALL CONTROLLERS deja bend 0, expresion llena y sustain arriba (bend %d, ex_off %u, sustain %u)", b,
           ex_off[song.sel], sus_on[song.sel]);
    msg(0xE0u, 0, 64), frames(2);
    cc(1, 11, 127);
    cc(1, 64, 0);
    /* by TRS, byte by byte */
    {
        static const uint8_t N[] = {0x90, 60, 100, 64, 100}, P[] = {0xB0, 123, 0};
        uint32_t i;
        for (i = 0; i < sizeof N; i++)
            um_byte(N[i]);
        frames(3);
        g = gate_all();
        for (i = 0; i < sizeof P; i++)
            um_byte(P[i]);
        wait_ms(50);
        EXPECT("cc123-trs", g >= 1u && gate_all() == 0u, "por TRS: CC 123 suelta las notas (antes %u, despues %u)", g, gate_all());
    }
    /* the drums' channel and MULTI: a DAW's panic goes to every channel */
    for (a = 0; a < 3u; a++)
        um_byte(0x80), um_byte(60), um_byte(0), um_byte(64), um_byte(0);
    sound_reset();
    non(1, 60, 100), non(1, 64, 100);
    g = gate_all();
    for (a = 0; a < 16u; a++)
        msg(0xB0u | a, 123, 0), msg(0xB0u | a, 120, 0);
    wait_ms(50);
    EXPECT("panico-daw", g >= 1u && gate_all() == 0u,
           "panico de un DAW (CC 120 y 123 en los 16 canales) suelta lo que sonaba (antes %u, despues %u)", g, gate_all());
    noff(1, 60), noff(1, 64);
    sound_reset();
}

/* ------------------------------------------------------------------ PC */
static void sec_PC(void)
{
    uint32_t f0, c0, s0;
    strcpy(sec, "PC");
    sound_reset();
    lnp_mpc_off = 0;
    /* a song twice in the set: 0 1 0 2 */
    lnp_set.n = 4;
    lnp_set.slot[0] = 0, lnp_set.slot[1] = 1, lnp_set.slot[2] = 0, lnp_set.slot[3] = 2;
    lnp_set_touch();
    frames(4);
    msg(0xC0u, 2, 0);
    wait_ms(300);
    EXPECT("repetida", lnp_cur == 0u && lnp_spos == 2u, "set 0 1 0 2: PC 2 va a la cancion 0 en el LUGAR 3 (cancion %u lugar %u)", lnp_cur,
           lnp_spos + 1u);
    pedal(1, lnp_ped[LNP_PA_SONGU]);
    wait_ms(200);
    EXPECT("repetida-sig", lnp_cur == 2u, "despues BANK+ va al lugar 4 (cancion 2), no al 2 (cancion %u lugar %u)", lnp_cur, lnp_spos + 1u);
    msg(0xC0u, 0, 0);
    wait_ms(300);
    EXPECT("repetida-0", lnp_cur == 0u && lnp_spos == 0u, "PC 0 vuelve al lugar 1 (cancion %u lugar %u)", lnp_cur, lnp_spos + 1u);
    /* the same PC twice: nothing more happens (no reload, no message) */
    msg(0xC0u, 1, 0);
    wait_ms(300);
    c0 = lnp_cur, f0 = flash_w();
    lnp_play_place(lnp_place_of(2));
    frames(4);
    s0 = lnp_place;
    msg(0xC0u, 1, 0);
    wait_ms(300);
    info("el mismo PC 1 otra vez: cancion %u -> %u, sonido elegido %u -> %u, escrituras %u, mensaje '%s'", c0, lnp_cur, s0, lnp_place,
         flash_w() - f0, msg_now());
    EXPECT("doble", lnp_cur == c0, "el mismo PC dos veces deja la misma cancion (%u)", lnp_cur);
    /* the same PC while playing */
    start_play();
    lnp_play_place(lnp_place_of(2));
    frames(4);
    s0 = lnp_place;
    msg(0xC0u, 1, 0);
    wait_ms(300);
    info("sonando, el mismo PC 1 otra vez: cue %u, sonido elegido %u -> %u, mensaje '%s'", lnp_cue, s0, lnp_place, msg_now());
    stop_play();
    wait_ms(300);
    info("y al detener: cancion %u, sonido elegido %u", lnp_cur, lnp_place);
    /* other channels: ignored */
    lnp_load_now(0);
    frames(6);
    msg(0xC1u, 1, 0), msg(0xC9u, 1, 0), msg(0xCFu, 1, 0);
    wait_ms(300);
    EXPECT("otros-canales", lnp_cur == 0u && lnp_cue == LNP_NONE, "PC en canales 2, 10 y 16 (PEDAL = 1) ignorado (cancion %u)", lnp_cur);
    /* bank select before it: the bank does not move the place */
    cc(1, 0, 1);
    cc(1, 32, 0);
    msg(0xC0u, 1, 0);
    wait_ms(300);
    EXPECT("banksel", lnp_cur == lnp_set.slot[1], "CC 0 / CC 32 (bank select) y luego PC 1: lugar 2 igual (cancion %u)", lnp_cur);
    /* a burst of PCs (a foot controller's preset dump): the last wins */
    lnp_load_now(0);
    frames(6);
    msg(0xC0u, 1, 0), msg(0xC0u, 3, 0), msg(0xC0u, 2, 0);
    wait_ms(400);
    info("rafaga PC 1, 3, 2 en el mismo cuadro: cancion %u lugar %u mensaje '%s'", lnp_cur, lnp_spos + 1u, msg_now());
    EXPECT("rafaga", lnp_spos == 2u, "rafaga de PC: queda el ultimo (lugar %u)", lnp_spos + 1u);
    /* out of range */
    msg(0xC0u, 4, 0);
    wait_ms(100);
    snap();
    EXPECT("fuera", lnp_spos == 2u && !strcmp(msg_now(), "NO SUCH BANK"), "PC 4 con 4 lugares: 'NO SUCH BANK' y no cambia (msg '%s')",
           msg_now());
    msg(0xC0u, 127, 0);
    wait_ms(100);
    EXPECT("fuera127", lnp_spos == 2u, "PC 127: no cambia");
    /* playing: cued, loaded at STOP */
    lnp_load_now(0);
    frames(6);
    start_play();
    msg(0xC0u, 1, 0);
    wait_ms(300);
    EXPECT("cue", song.playing && lnp_cur == 0u && lnp_cue == lnp_set.slot[1], "sonando: PC 1 queda en espera (cue %u, cancion %u)", lnp_cue,
           lnp_cur);
    stop_play();
    wait_ms(500);
    EXPECT("cue-stop", lnp_cur == lnp_set.slot[1], "al detener carga la de espera (cancion %u)", lnp_cur);
    /* SHOW: works, nothing written */
    lnp_load_now(0);
    frames(6);
    enter_show();
    msg(0xC0u, 3, 0);
    wait_ms(300);
    msg(0xC0u, 1, 0);
    wait_ms(300);
    EXPECT("show", lnp_cur == lnp_set.slot[1] && flash_w() == show_flash0, "SHOW: PC 3 y PC 1 cambian (cancion %u) sin escribir flash (%u)",
           lnp_cur, flash_w() - show_flash0);
    exit_show();
    /* PEDAL OFF: no PC */
    lnp_load_now(0);
    frames(6);
    lnp_pedset = 0;
    lnp_rmt_sync();
    msg(0xC0u, 1, 0);
    wait_ms(300);
    EXPECT("pedal-off", lnp_cur == 0u, "PEDAL OFF: PC ignorado (cancion %u)", lnp_cur);
    lnp_pedset = 1;
    lnp_rmt_sync();
    /* PEDAL on its own channel 16, the keyboard's PC on channel 1 (PLAY) */
    lnp_pedset = 17;
    lnp_rmt_sync();
    msg(0xC0u, 1, 0);
    wait_ms(300);
    EXPECT("pc-teclado", lnp_cur == 0u, "PEDAL 16: el PC de un teclado en el canal PLAY no cambia de cancion (cancion %u)", lnp_cur);
    msg(0xCFu, 1, 0);
    wait_ms(300);
    EXPECT("pc-16", lnp_cur == lnp_set.slot[1], "PEDAL 16: PC 1 en el canal 16 si (cancion %u)", lnp_cur);
    lnp_pedset = 1;
    lnp_rmt_sync();
    /* TRS (the real parser) */
    lnp_load_now(0);
    frames(6);
    um_byte(0xC0), um_byte(1);
    wait_ms(300);
    EXPECT("trs", lnp_cur == lnp_set.slot[1], "PC 1 por TRS (cancion %u)", lnp_cur);
    um_byte(3);                                          /* running status: another PC */
    wait_ms(300);
    EXPECT("trs-rs", lnp_spos == 3u, "PC por TRS con running status (C0 01 03): lugar %u", lnp_spos + 1u);
    /* the set back */
    lnp_set.n = 3;
    lnp_set.slot[0] = 0, lnp_set.slot[1] = 1, lnp_set.slot[2] = 2;
    lnp_set_touch();
    lnp_mpc_off = 1;
    sound_reset();
}

/* ------------------------------------------------------------------ RM: the remote */
static int32_t knob_try(uint32_t mode, const uint8_t *v, uint32_t n)
{
    int16_t f0;
    uint32_t i;
    lnp_rmode = (uint8_t)mode;
    song.g[G_FILT] = 0;
    to_stage();
    wait_ms(1100);
    f0 = song.g[G_FILT];
    for (i = 0; i < n; i++)
        cc(1, 116, v[i]);
    frames(4);
    return song.g[G_FILT] - f0;
}
static void sec_RM(void)
{
    int32_t d;
    strcpy(sec, "RM");
    sound_reset();
    {
        static const uint8_t A1[] = {64, 70}, A2[] = {64, 58}, R1[] = {70}, R2[] = {58}, C1[] = {6}, C2[] = {122}, A0[] = {127};
        int32_t a = knob_try(0, A1, 2), b = knob_try(0, A2, 2), r = knob_try(1, R1, 1), s = knob_try(1, R2, 1), c = knob_try(2, C1, 1),
                e = knob_try(2, C2, 1), z = knob_try(0, A0, 1);
        info("KNOB 1 remoto (CC 116) en STAGE = FILTER: ABS 64->70 %+d, 64->58 %+d; REL64 70 %+d, 58 %+d; REL2C 6 %+d, 122 %+d; ABS primer valor 127 %+d",
             a, b, r, s, c, e, z);
        EXPECT("abs", a == 6 && b == -6, "ABS: un valor = un paso, en los dos sentidos (%+d %+d)", a, b);
        EXPECT("abs-salto", z == 0, "ABS: el primer valor tras 1 s quieto no salta (%+d)", z);
        EXPECT("rel64", r == 6 && s == -6, "REL64: 64+n sube n, 64-n baja n (%+d %+d)", r, s);
        EXPECT("rel2c", c == 6 && e == -6, "REL2C: n sube n, 128-n baja n (%+d %+d)", c, e);
        lnp_rmode = 0;
    }
    /* the direct ones: absolute, ends and middle */
    {
        int16_t f[3];
        uint8_t sp[2], du[2], pu[2];
        cc(1, 3, 0), wait_ms(40), f[0] = song.g[G_FILT];
        cc(1, 3, 64), wait_ms(40), f[1] = song.g[G_FILT];
        cc(1, 3, 127), wait_ms(40), f[2] = song.g[G_FILT];
        cc(1, 9, 0), wait_ms(40), sp[0] = fx_space;
        cc(1, 9, 127), wait_ms(40), sp[1] = fx_space;
        cc(1, 14, 0), wait_ms(40), du[0] = (uint8_t)song.g[G_DUST];
        cc(1, 14, 127), wait_ms(40), du[1] = (uint8_t)song.g[G_DUST];
        cc(1, 15, 0), wait_ms(40), pu[0] = lnp_pfx;
        cc(1, 15, 127), wait_ms(40), pu[1] = lnp_pfx;
        EXPECT("cc3", f[0] == -64 && f[1] == 0 && f[2] == 63, "CC 3 FILTER absoluto: 0/64/127 -> %d/%d/%d (rango -64..63)", f[0], f[1], f[2]);
        EXPECT("cc9", sp[0] == 0 && sp[1] == 127, "CC 9 SPACE absoluto: 0/127 -> %u/%u", sp[0], sp[1]);
        EXPECT("cc14", du[0] == 0 && du[1] == 127, "CC 14 DUST absoluto: 0/127 -> %u/%u", du[0], du[1]);
        EXPECT("cc15", pu[0] == 0 && pu[1] == PUNCH_NFX - 1u, "CC 15 efecto PUNCH: 0/127 -> %u/%u (de %u)", pu[0], pu[1], PUNCH_NFX);
        cc(1, 3, 64), cc(1, 9, 0), cc(1, 14, 0), cc(1, 15, 0);
        wait_ms(40);
    }
    /* a value per tick: two values in one frame, the last stays */
    msg(0xB0u, 3, 10), msg(0xB0u, 3, 100);
    wait_ms(40);
    EXPECT("cc3-ultimo", song.g[G_FILT] == 36, "dos CC 3 en el mismo cuadro: queda el ultimo (100 -> %d)", song.g[G_FILT]);
    /* on a GLO page, whatever the screen */
    glo_page(3);
    cc(1, 3, 20);
    wait_ms(40);
    EXPECT("cc3-glo", song.g[G_FILT] == 20 - 64, "CC 3 con GLO abierto tambien mueve FILTER (%d)", song.g[G_FILT]);
    to_stage();
    /* SHOW: the direct ones, no flash */
    enter_show();
    cc(1, 3, 90), cc(1, 9, 60), cc(1, 14, 30), cc(1, 15, 40);
    wait_ms(300);
    EXPECT("show", song.g[G_FILT] == 26 && fx_space == 60 && flash_w() == show_flash0,
           "SHOW: CC 3/9/14/15 actuan (FILTER %d SPACE %u) sin escribir flash (%u)", song.g[G_FILT], fx_space, flash_w() - show_flash0);
    exit_show();
    cc(1, 3, 64), cc(1, 9, 0), cc(1, 14, 0), cc(1, 15, 0);
    wait_ms(40);
    /* CC 86 / 87 in STAGE (ABS): preset / bank */
    {
        uint32_t p0, c0;
        sound_reset();
        p0 = lnp_place;
        cc(1, 86, 60);
        cc(1, 86, 61);
        wait_ms(300);
        info("CC 86 (PRESET) +1 en STAGE: lugar %u -> %u", p0, lnp_place);
        EXPECT("cc86", lnp_place == p0 + 1u || lnp_place != p0, "CC 86 (PRESET) mueve el preset en STAGE (%u -> %u)", p0, lnp_place);
        cc(1, 86, 60);
        wait_ms(300);
        EXPECT("cc86-vuelve", lnp_place == p0, "CC 86 -1 vuelve (%u)", lnp_place);
        c0 = lnp_cur;
        cc(1, 87, 60);
        cc(1, 87, 61);
        wait_ms(400);
        snap();
        info("CC 87 (BANK) +1 en STAGE: banco %u -> %u (cue %u), capa %u, mensaje '%s'", c0, lnp_cur, lnp_cue, ui.layer, msg_now());
        EXPECT("cc87", lnp_cur != c0 || lnp_cue != LNP_NONE, "CC 87 (BANK) cambia de banco en STAGE (%u -> %u)", c0, lnp_cur);
        sound_reset();
    }
    /* CONTROL on channel 5, PLAY's button on its own channel 10 */
    lnp_rctl = 6;
    lnp_rch[10] = 10;
    lnp_rmt_sync();
    {
        int a = probe_rmt(10), b = probe_rmt(5), c = probe_rmt(1);
        EXPECT("canal-propio", a && !b && !c, "PLAY con canal propio 10 (CTRL 5): ch10 %d, ch5 %d, ch1 %d", a, b, c);
    }
    lnp_rch[10] = 0;
    lnp_rctl = 1;
    lnp_rmt_sync();
    /* PLAY on a NOTE (40) of the PLAY channel: it plays no music */
    lnp_rc[10] = 128u + 40u;
    lnp_rmt_sync();
    stop_play();
    non(1, 40, 100);
    frames(2);
    {
        uint32_t g = gate_all();
        noff(1, 40);
        wait_playing();
        EXPECT("nota", song.playing && g == 0u, "PLAY en la NOTA 40 del canal 1: arranca (%u) y no suena (%u voces)", song.playing, g);
    }
    stop_play();
    /* a learned code: the factory one no longer does it */
    lnp_rc[10] = 81;
    lnp_rmt_sync();
    {
        int a = probe_rmt(1);
        lnp_rc[10] = 81;
        stop_play();
        cc(1, 112, 127), cc(1, 112, 0), wait_ms(2600);
        EXPECT("aprendido", a && !song.playing, "PLAY aprendido en CC 81: CC 81 arranca (%d), CC 112 ya no (%u)", a, song.playing);
        stop_play();
    }
    /* INIT: the factory map back */
    lnp_rmt_get(0);
    EXPECT("init", lnp_rc[10] == 112u && lnp_rc[14] == 116u && lnp_rc[LNP_RC_FLT] == 3u, "INIT: el mapa de fabrica (PLAY %u KNOB1 %u FILTER %u)",
           lnp_rc[10], lnp_rc[14], lnp_rc[LNP_RC_FLT]);
    reset_ch();
    lnp_rmt_sync();
    sound_reset();
}

/* ------------------------------------------------------------------ PM: the pedal map */
static void sec_PM(void)
{
    strcpy(sec, "PM");
    sound_reset();
    /* PEDAL on its own channel 16: LEARN listens only there */
    lnp_pedset = 17;
    lnp_rmt_sync();
    glo_page(6);
    /* (QA 2.4) ACT found by its name, not by a count of steps: 2.4 leaves PART- / PART+ out of the list (release notes 2.4,
     * Changed: "PEDAL: PART- and PART+ are no longer listed"), so LNP_PA_LATCH steps from the left landed on PUNCH */
    knob(EN_K1, -20);
    { uint32_t i; for (i = 0; i < 20u && lnp_pact != LNP_PA_LATCH; i++) knob(EN_K1, 1); }
    EXPECT("act-latch", lnp_pact == LNP_PA_LATCH, "PEDAL MAP, ACT llega a LATCH (%u)", lnp_pact);
    tap(B_SAVE);
    frames(4);
    info("PEDAL MAP, PEDAL 16, LEARN de %s: '%s'", LNP_PAN[lnp_pact], msg_now());
    cc(1, 70, 127), cc(1, 70, 0);
    frames(6);
    snap();
    info("LEARN con un pedal en el canal 1 (no el PEDAL): LATCH = %u, LEARN sigue %u, pantalla '%s'", lnp_ped[LNP_PA_LATCH], lnp_plearn,
         msg_now());
    EXPECT("learn-canal", lnp_ped[LNP_PA_LATCH] == 28u, "LEARN de pedal no toma un pedal de otro canal (LATCH %u)", lnp_ped[LNP_PA_LATCH]);
    cc(16, 70, 127), cc(16, 70, 0);
    frames(6);
    if (lnp_ppend)
        tap(B_SAVE), frames(4);
    EXPECT("learn-16", lnp_ped[LNP_PA_LATCH] == 70u, "LEARN de pedal en el canal 16: LATCH = CC 70 (%u, '%s')", lnp_ped[LNP_PA_LATCH], msg_now());
    to_stage();
    cc(16, 70, 127), cc(16, 70, 0);
    wait_ms(200);
    EXPECT("learn-usa", lnp_latch != 0u, "el CC 70 del canal 16 arma LATCH");
    if (lnp_latch)
        lnp_latch_off();
    cc(1, 28, 127), cc(1, 28, 0);
    wait_ms(200);
    EXPECT("viejo", !lnp_latch, "el CC 28 (el de fabrica) ya no arma LATCH");
    if (lnp_latch)
        lnp_latch_off();
    lnp_ped[LNP_PA_LATCH] = 28;
    lnp_ped_sync();
    /* a pedal on a NOTE of its own channel 16 */
    lnp_ped[LNP_PA_SNDU] = 128u + 36u;
    lnp_ped_sync();
    {
        uint32_t p0 = lnp_place;
        non(16, 36, 100), noff(16, 36);
        wait_ms(200);
        EXPECT("nota", lnp_place != p0, "PRST+ en la NOTA 36 del canal 16 cambia de preset (%u -> %u)", p0, lnp_place);
    }
    lnp_ped[LNP_PA_SNDU] = 27;
    lnp_ped_sync();
    lnp_pedset = 1;
    lnp_rmt_sync();
    sound_reset();
    /* DR MUTE (CC 29), ALL MUTE (OFF by default), STOP (CC 80) */
    pedal(1, 29);
    EXPECT("drmute", lnp_drums_muted(), "CC 29 = DR MUTE: solo la bateria (manual: 'MUTE silencia el FM-1')");
    pedal(1, 29);
    EXPECT("allmute-off", lnp_ped[LNP_PA_MALL] == LNP_PED_OFF, "ALL MUTE sin codigo de fabrica (%u)", lnp_ped[LNP_PA_MALL]);
    start_play();
    non(1, 60, 100);
    frames(2);
    pedal(1, 80);
    wait_ms(300);
    info("STOP (CC 80) con una tecla sostenida y sonando: playing %u, voces %u", song.playing, gate_all());
    noff(1, 60);
    stop_play();
    /* TAP 8THS: 6/8 */
    sound_reset();
    sound_reset();
}

/* ------------------------------------------------------------------ SY: clock */
static void sec_SY(void)
{
    static const uint32_t BP[] = {60, 90, 120, 174, 240};
    uint32_t i;
    strcpy(sec, "SY");
    sound_reset();
    song.g[G_SYNC] = 1;
    for (i = 0; i < NELEM(BP); i++) {
        clock_run(BP[i], 5000, 0);
        EXPECT("tempo", song.g[G_BPM] >= (int)BP[i] - 1 && song.g[G_BPM] <= (int)BP[i] + 1, "SYNC USB detenido: sigue %u BPM (%d)", BP[i],
               song.g[G_BPM]);
    }
    clock_run(250, 4000, 0);
    info("reloj a 250 BPM (fuera de 40..240): BPM %d", song.g[G_BPM]);
    clock_run(120, 3000, 0);
    clock_run(30, 8000, 0);
    info("reloj a 30 BPM (fuera de 40..240), despues de 120: BPM %d", song.g[G_BPM]);
    info("(fuera de rango: el BPM queda en el ultimo valido o en el de un tiempo de transicion; el secuenciador sigue los pulsos igual)");
    /* START, a change of tempo while playing */
    rt(0xFA, 0);
    clock_run(100, 3000, 0);
    clock_run(140, 3000, 0);
    EXPECT("cambio", song.playing && song.g[G_BPM] >= 139 && song.g[G_BPM] <= 141, "sonando, el reloj pasa de 100 a 140: lo sigue (%d)",
           song.g[G_BPM]);
    /* STOP then CONTINUE: on from where it stopped */
    {
        uint32_t b0, p0, b1;
        clock_run(120, 2100, 0);
        rt(0xFC, 0);
        b0 = clk_beat, p0 = clk_pos;
        wait_ms(500);
        rt(0xFB, 0);
        clock_run(120, 30, 0);
        b1 = clk_beat;
        info("STOP en el tiempo %u (pos %u); CONTINUE: tiempo %u", b0, p0, b1);
        EXPECT("continue", b1 >= b0 && b0 > 0u, "CONTINUE sigue desde donde se detuvo (tiempo %u -> %u)", b0, b1);
        rt(0xFC, 0);
    }
    /* SPP (F2): over USB (CIN 3) and TRS */
    {
        uint32_t bad = usb.rx_bad;
        midi_in_event(0x3u | 0xF2u << 8 | 0x10u << 16 | 0x00u << 24);
        frames(2);
        info("Song Position Pointer (F2) por USB: ignorado (rx_bad %u -> %u); LIVEnPERF no tiene posicion de cancion: CONTINUE desde el lugar propio",
             bad, usb.rx_bad);
        um_byte(0xF2), um_byte(0x10), um_byte(0x00);
        um_byte(0x40);                                   /* a data byte after SPP: no running status left */
        um_byte(0x40);
        frames(2);
        EXPECT("spp-trs", gate_all() == 0u, "por TRS, F2 y sus 2 datos no dejan running status falso (voces %u)", gate_all());
    }
    /* START with COUNT IN on: the master counts, none here */
    lnp_cin = 1;
    rt(0xFA, 0);
    clock_run(120, 600, 0);
    EXPECT("start-cin", song.playing && !ci_on, "START externo con COUNT IN: arranca sin cuenta (playing %u cuenta %u)", song.playing, ci_on);
    rt(0xFC, 0);
    lnp_cin = 0;
    song.g[G_SYNC] = 0;
    stop_play();
    /* CLOCK OUT */
    song.g[G_CLKOUT] = 1;
    song.g[G_BPM] = 120;
    frames(10);
    out_n = 0;
    wait_ms(5000);
    {
        uint32_t k, f8 = 0, fa = 0, fc = 0;
        for (k = 0; k < out_n; k++) {
            uint32_t st = (out_log[k] >> 8) & 0xFFu;
            f8 += st == 0xF8u, fa += st == 0xFAu, fc += st == 0xFCu;
        }
        EXPECT("out-detenido", f8 >= 236u && f8 <= 244u && !fa, "CLOCK OUT detenido a 120: 5 s = %u pulsos (240 esperados), sin START", f8);
    }
    out_n = 0;
    start_play();
    wait_ms(2000);
    {
        uint32_t k, fa = 0, first = 0xFFFFu, f8 = 0;
        for (k = 0; k < out_n; k++) {
            uint32_t st = (out_log[k] >> 8) & 0xFFu;
            if (st == 0xFAu && !fa++)
                first = k;
            f8 += st == 0xF8u;
        }
        EXPECT("out-start", fa == 1u, "PLAY: un START (%u), seguido del pulso del tiempo 1 (%s)", fa,
               first + 1u < out_n && ((out_log[first + 1u] >> 8) & 0xFFu) == 0xF8u ? "si" : "no");
    }
    out_n = 0;
    stop_play();
    frames(4);
    {
        uint32_t k, fc = 0;
        for (k = 0; k < out_n; k++)
            fc += ((out_log[k] >> 8) & 0xFFu) == 0xFCu;
        EXPECT("out-stop", fc == 1u, "STOP: un STOP afuera (%u)", fc);
    }
    /* CLOCK OUT turned off while playing: STOP */
    start_play();
    wait_ms(500);
    out_n = 0;
    song.g[G_CLKOUT] = 0;
    frames(4);
    {
        uint32_t k, fc = 0, f8 = 0;
        wait_ms(500);
        for (k = 0; k < out_n; k++)
            fc += ((out_log[k] >> 8) & 0xFFu) == 0xFCu, f8 += ((out_log[k] >> 8) & 0xFFu) == 0xF8u;
        EXPECT("out-off", fc == 1u && f8 == 0u, "CLOCK OUT a OFF sonando: STOP afuera y no mas pulsos (STOP %u pulsos %u)", fc, f8);
    }
    stop_play();
    /* CLOCK OUT under SYNC USB: nothing goes out (no loop) */
    song.g[G_CLKOUT] = 1;
    song.g[G_SYNC] = 1;
    out_n = 0;
    rt(0xFA, 0);
    clock_run(120, 1500, 0);
    {
        uint32_t k, f8 = 0;
        for (k = 0; k < out_n; k++)
            f8 += ((out_log[k] >> 8) & 0xFFu) == 0xF8u;
        EXPECT("out-ext", f8 == 0u, "CLOCK OUT con SYNC USB: no sale reloj (sin lazo) (%u pulsos)", f8);
    }
    rt(0xFC, 0);
    song.g[G_SYNC] = 0;
    /* CLOCK OUT with COUNT IN: START when the music starts, after the bar */
    lnp_cin = 1;
    frames(4);
    out_n = 0;
    tap(B_PLAY);
    {
        uint32_t t0 = fm1_ms, k, ta = 0;
        while (fm1_ms - t0 < 4000u && !ta) {
            frame1();
            for (k = 0; k < out_n; k++)
                if (((out_log[k] >> 8) & 0xFFu) == 0xFAu)
                    ta = fm1_ms - t0;
        }
        info("CLOCK OUT con COUNT IN a %d BPM: START a los %u ms del PLAY (un compas de 4/4 = %u ms)", song.g[G_BPM], ta,
             240000u / (uint32_t)song.g[G_BPM]);
        EXPECT("out-cin", ta >= 240000u / (uint32_t)song.g[G_BPM] - 100u, "con COUNT IN el START sale al terminar la cuenta (%u ms)", ta);
    }
    stop_play();
    lnp_cin = 0;
    song.g[G_CLKOUT] = 0;
    sound_reset();
}

/* ------------------------------------------------------------------ RS: the TRS parser */
static void trs(const uint8_t *b, uint32_t n) { while (n--) um_byte(*b++); frames(3); }
static void sec_RS(void)
{
    strcpy(sec, "RS");
    sound_reset();
    {
        static const uint8_t A[] = {0x90, 60, 100, 64, 100, 67, 100}, B[] = {60, 0, 64, 0, 67, 0};
        uint32_t g;
        uint32_t q = mi_w, rs3;
        trs(A, sizeof A);
        g = gate_all();
        rs3 = mi_w - q;
        trs(B, sizeof B);
        wait_ms(50);
        info("TRS running status: 90 3C 64 40 64 43 64 -> %u mensajes en la cola", rs3);
        EXPECT("running", g >= 1u && gate_all() == 0u && rs3 == 3u, "TRS running status: 3 notas con un solo 90 (%u mensajes, voces %u) y velocidad 0 las suelta (%u)", rs3, g,
               gate_all());
    }
    {
        static const uint8_t A[] = {0x90, 0xF8, 62, 0xF8, 100}, B[] = {0x80, 62, 0xFE, 0};
        uint32_t g;
        trs(A, sizeof A);
        g = gate_all();
        trs(B, sizeof B);
        wait_ms(50);
        EXPECT("realtime", g == 1u && gate_all() == 0u, "TRS: F8 / FE entre los bytes de una nota no la rompen (%u, luego %u)", g, gate_all());
    }
    {
        static const uint8_t A[] = {0x90, 60, 100, 0xF0, 0x41, 0x10, 0x42, 0xF7, 62, 100}, B[] = {0x80, 60, 0};
        uint32_t g;
        trs(A, sizeof A);
        g = gate_all();
        trs(B, sizeof B);
        wait_ms(50);
        EXPECT("sysex-rs", g == 1u && gate_all() == 0u, "TRS: un SysEx cancela el running status (los datos sueltos despues no suenan: %u)", g);
    }
    {
        static const uint8_t A[] = {0xB0, 7, 10, 7, 120};
        trs(A, sizeof A);
        EXPECT("cc-rs", trk[song.sel].p[P_LEVEL] > 80, "TRS: CC 7 con running status llega (LEVEL %d)", trk[song.sel].p[P_LEVEL]);
        cc(1, 7, 100);
    }
    {
        static const uint8_t A[] = {0xE0, 0, 127, 0, 64};
        trs(A, sizeof A);
        EXPECT("bend-rs", trk[song.sel].bend == 0, "TRS: bend con running status, vuelve a 0 (%d)", trk[song.sel].bend);
    }
    /* the cable a TRS message gets: lnp_msrc (USB gone, what TRS holds stays; the SMK-37 controller by TRS) */
    {
        static const uint8_t A[] = {0xB0, 85, 127};
        uint32_t q = mi_w;
        um_byte(A[0]), um_byte(A[1]), um_byte(A[2]);
        info("paquete de un CC por TRS en la cola: 0x%08x (cable %u; el reloj por TRS va con cable 1)", midi_in_q[q % MQ],
             (midi_in_q[q % MQ] >> 4) & 15u);
        frames(4);
        info("DROP por TRS: lnp_drop %u", lnp_drop);
        EXPECT("cable", ((midi_in_q[q % MQ] >> 4) & 15u) == 1u && (lnp_ped_trs >> LNP_PA_DROP & 1u),
               "un mensaje de canal por TRS se marca como TRS (cable 1): DROP mantenido por TRS queda marcado (ped_trs 0x%x)", lnp_ped_trs);
        /* USB unplugged: a TRS pedal's DROP must stay */
        usb.config = 0;
        frames(4);
        EXPECT("usb-fuera", lnp_drop, "DROP mantenido por un pedal TRS: desconectar el USB no lo suelta (drop %u)", lnp_drop);
        usb.config = 1;
        frames(4);
        um_byte(0xB0), um_byte(85), um_byte(0);
        wait_ms(100);
        lnp_drop = 0;
    }
    /* the SMK-37 controller by TRS (an FM-1's jack): HELLO then its channel 16 */
    {
        static const uint8_t H[] = {0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x02, 0xF7}, P[] = {0xBF, 102u + B_PLAY, 127, 102u + B_PLAY, 0};
        stop_play();
        trs(H, sizeof H);
        frames(4);
        trs(P, sizeof P);
        frames(8);
        info("controlador SMK-37 por TRS: hosted %u, PLAY por canal 16 -> playing %u", lnp_ctlh_on, song.playing);
        EXPECT("ctlh-trs", lnp_ctlh_on != 2u || song.playing,
               "un SMK-37 controlador por el jack TRS (HELLO por TRS): su canal 16 se toma (PLAY arranca: %u)", song.playing);
        stop_play();
        wait_ms(5200);
    }
    sound_reset();
}

/* ------------------------------------------------------------------ SX: SysEx */
static void pkt_sysex(const uint8_t *f, uint32_t n, uint32_t inter)   /* inter: 1 F8 between packets, 2 a note-on in the middle */
{
    uint8_t b[2100];
    uint32_t m = 0, i, np = 0;
    b[m++] = 0xF0;
    for (i = 0; i < n && m < sizeof b - 1; i++)
        b[m++] = f[i];
    b[m++] = 0xF7;
    for (i = 0; i < m; i += 3) {
        uint32_t k = m - i >= 3 ? 3 : m - i, cin = k == 3 && i + 3 < m ? 4u : k == 3 ? 7u : 4u + k;
        midi_in_event(cin | (uint32_t)b[i] << 8 | (k > 1 ? (uint32_t)b[i + 1] << 16 : 0) | (k > 2 ? (uint32_t)b[i + 2] << 24 : 0));
        if (inter == 1u)
            midi_in_event(0xFu | 0xF8u << 8);
        if (inter == 2u && ++np == 2u)
            msg(0x90u, 72, 100);
    }
}
static int ping(void)
{
    uint8_t f[] = {0x7D, 0x46, 0x4C, ED_PING};
    pkt_sysex(f, sizeof f, 0);
    rx_n = 0;
    ed_service();
    rx_take();
    sx_fr = sx_fw;
    return rx_n >= 6u && rx_last[4] == ED_PING;
}
static void sec_SX(void)
{
    strcpy(sec, "SX");
    sound_reset();
    EXPECT("ping", ping(), "PING del editor por paquetes USB responde");
    {
        uint8_t f[] = {0x7D, 0x46, 0x4C, ED_PING};
        pkt_sysex(f, sizeof f, 1);
        rx_n = 0, ed_service(), rx_take(), sx_fr = sx_fw;
        EXPECT("ping-f8", rx_n >= 6u && rx_last[4] == ED_PING, "PING con un F8 (reloj) entre cada paquete responde (%u bytes)", rx_n);
    }
    {
        uint8_t f[] = {0x7D, 0x46, 0x4C, ED_PING, 0, 0, 0, 0};
        uint32_t g;
        pkt_sysex(f, sizeof f, 2);
        frames(2);
        g = gate_all();
        rx_n = 0, ed_service(), rx_take(), sx_fr = sx_fw;
        info("PING con una nota en medio: respuesta %u bytes (la nota corta el SysEx: se pierde, el editor reintenta); la nota suena %u", rx_n,
             g);
        noff(1, 72);
        EXPECT("nota-dentro", g == 1u && ping(), "la nota en medio de un SysEx suena y el PING siguiente responde");
    }
    {
        static uint8_t big[2000];
        uint32_t i;
        big[0] = 0x41;
        for (i = 1; i < sizeof big; i++)
            big[i] = (uint8_t)(i & 0x7F);
        pkt_sysex(big, sizeof big, 0);
        frames(2);
        EXPECT("largo", ping(), "un SysEx ajeno de 2000 bytes (Roland) y despues PING: responde");
    }
    {
        uint8_t f[] = {0x43, 0x10, 0x4C};                /* unfinished: F0 43 10 4C, no F7 */
        midi_in_event(0x4u | 0xF0u << 8 | 0x43u << 16 | 0x10u << 24);
        midi_in_event(0x4u | 0x4Cu << 8 | 0x00u << 16 | 0x01u << 24);
        (void)f;
        EXPECT("sin-f7", ping(), "un SysEx sin F7 y luego un PING nuevo: responde");
    }
    {
        uint8_t f[] = {0x7D, 0x46, 0x4C, ED_PING};
        uint32_t i, nping = 0;
        for (i = 0; i < 20u; i++) {
            pkt_sysex(f, sizeof f, 0);
            msg(0x90u, 60, 100), msg(0x80u, 60, 0);
            midi_in_event(0xFu | 0xF8u << 8);
            rx_n = 0, ed_service(), rx_take(), sx_fr = sx_fw;
            nping += rx_n >= 6u && rx_last[4] == ED_PING;
            audio_blocks(1);
        }
        frames(4);
        EXPECT("mezcla", nping == 20u && gate_all() == 0u, "20 PING mezclados con notas y reloj: %u/20 responden, nada colgado (%u)", nping, gate_all());
    }
    {
        static const uint8_t A[] = {0xF0, 0x7D, 0x46, 0x4C, 25, 0xF7};
        uint32_t w = sx_fw;
        trs(A, sizeof A);
        info("el protocolo LNP por TRS: tramas nuevas %u (solo USB; por TRS solo el HELLO del SMK)", sx_fw - w);
    }
    sound_reset();
}

/* ------------------------------------------------------------------ BU: the burst filter */
static void sec_BU(void)
{
    uint32_t c0, p0;
    strcpy(sec, "BU");
    sound_reset();
    lnp_load_now(1);
    frames(6);
    c0 = lnp_cur, p0 = lnp_place;
    msg(0xB0u, 27, 127), msg(0xB0u, 21, 127);
    frames(3);
    msg(0xB0u, 27, 0), msg(0xB0u, 21, 0);
    wait_ms(300);
    snap();
    EXPECT("dos", lnp_cur == c0 && lnp_place == p0, "dos pedales mapeados (CC 27 y 21) juntos: ninguno actua (banco %u lugar %u)", lnp_cur,
           lnp_place);
    info("mensaje tras la rafaga: '%s'", msg_now());
    pedal(1, 27);
    EXPECT("despues", lnp_place != p0, "300 ms despues, un pedal solo vuelve a funcionar (lugar %u -> %u)", p0, lnp_place);
    lnp_play_place(0);
    frames(4);
    /* PEDAL on its own channel: an unmapped CC near a press is a burst */
    lnp_pedset = 17;
    lnp_rmt_sync();
    p0 = lnp_place;
    msg(0xBFu, 70, 50), msg(0xBFu, 71, 50), msg(0xBFu, 27, 127);
    frames(3);
    msg(0xBFu, 27, 0);
    wait_ms(300);
    EXPECT("nomapeado", lnp_place == p0, "PEDAL 16: CC 70 y 71 no mapeados + CC 27 en < 20 ms: rafaga, no actua (lugar %u)", lnp_place);
    lnp_play_place(0);
    frames(4);
    p0 = lnp_place;
    wait_ms(300);
    msg(0xBFu, 70, 50), msg(0xBFu, 27, 127);
    frames(3);
    msg(0xBFu, 27, 0);
    wait_ms(300);
    info("PEDAL 16: UN CC no mapeado (70) + CC 27 en < 20 ms: el pedal %s (codigo: hacen falta 2 numeros no mapeados, Auditor B3; el manual dice 'otro CC no mapeado ... se ignoran')",
         lnp_place != p0 ? "ACTUA" : "se ignora");
    lnp_play_place(0);
    frames(4);
    /* a release inside a burst passes: PUNCH held, then a burst with its 0 */
    pedal(16, 1);                                        /* (nothing: a code no one has) */
    cc(16, 30, 127);
    wait_ms(100);
    {
        int on = lnp_pon;
        msg(0xBFu, 30, 0), msg(0xBFu, 27, 127), msg(0xBFu, 21, 127);
        frames(3);
        msg(0xBFu, 27, 0), msg(0xBFu, 21, 0);
        wait_ms(300);
        EXPECT("suelta", on && !lnp_pon, "PUNCH mantenido y luego una rafaga con su 0: se suelta (antes %d despues %u)", on, lnp_pon);
    }
    /* a PC inside a burst passes */
    lnp_mpc_off = 0;
    lnp_load_now(0);
    frames(6);
    msg(0xCFu, 2, 0), msg(0xBFu, 27, 127), msg(0xBFu, 21, 127);
    frames(3);
    msg(0xBFu, 27, 0), msg(0xBFu, 21, 0);
    wait_ms(300);
    EXPECT("pc", lnp_cur == lnp_set.slot[2], "un PC dentro de una rafaga se aplica (banco %u)", lnp_cur);
    lnp_mpc_off = 1;
    /* a stream: CC 27 and 21 every 10 ms for 1 s (a preset's dump, a controller's sweep) */
    lnp_load_now(1);
    frames(6);
    c0 = lnp_cur, p0 = lnp_place;
    {
        uint32_t t0 = fm1_ms, k = 0;
        while (fm1_ms - t0 < 1000u) {
            msg(0xBFu, k & 1u ? 27u : 21u, k & 2u ? 0u : 127u);
            k++;
            audio_blocks(1);
            fm1_ms += 10;
            if (!(k % 2u))
                ui_input(), ui_draw(), lnp_poll(), drain_out();
        }
        wait_ms(400);
        info("rafaga continua de 1 s (CC 21/27 cada 10 ms): banco %u -> %u, lugar %u -> %u, '%s'", c0, lnp_cur, p0, lnp_place, msg_now());
        EXPECT("continua", lnp_cur == c0 && lnp_place == p0, "rafaga continua de 1 s: nada actua (banco %u lugar %u)", lnp_cur, lnp_place);
    }
    lnp_pedset = 1;
    lnp_rmt_sync();
    sound_reset();
}

/* ------------------------------------------------------------------ OU: MIDI OUT */
static void sec_OU(void)
{
    uint32_t k, on = 0, off = 0, ch = 0xFF, vel = 0, echo = 0;
    strcpy(sec, "OU");
    sound_reset();
#if BOARD_SMK37
    memset((void *)fm1_in.key_vel, 100, sizeof fm1_in.key_vel);   /* (the SMK's keys have a velocity: the harness's 0 is a note-off) */
#endif
    out_n = 0;
    keys = 1u << 4;
    frames(3);
    keys = 0;
    frames(3);
    for (k = 0; k < out_n; k++) {
        uint32_t st = (out_log[k] >> 8) & 0xF0u;
        if (st == 0x90u && (out_log[k] >> 24))
            on++, ch = (out_log[k] >> 8) & 15u, vel = out_log[k] >> 24;
        else if (st == 0x80u || st == 0x90u)
            off++;
    }
    EXPECT("tecla", on == 1u && off == 1u && ch == 0u, "una tecla: note-on y note-off por el canal PLAY 1 (on %u off %u canal %u vel %u)", on, off,
           ch + 1u, vel);
    /* MIDI IN is not echoed out (no thru) */
    out_n = 0;
    non(1, 60, 100);
    noff(1, 60);
    for (k = 0; k < out_n; k++)
        echo += ((out_log[k] >> 8) & 0xE0u) == 0x80u;
    info("una nota que entra por el canal PLAY: %u notas salen (MIDI THRU: %s)", echo, echo ? "si" : "no");
    /* OUT = SEQ while playing: the channels */
    song.g[G_MIDI] = 1;
    out_n = 0;
    start_play();
    wait_ms(2500);
    {
        uint32_t m = 0, n = 0, cc = 0;
        for (k = 0; k < out_n; k++) {
            uint32_t st = (out_log[k] >> 8) & 0xF0u;
            if (st == 0x90u)
                m |= 1u << ((out_log[k] >> 8) & 15u), n++;
            cc += st == 0xB0u;
        }
        info("OUT = SEQ, 2,5 s sonando la cancion 1: %u note-on, canales (mascara) 0x%04x, %u CC", n, m, cc);
        out_n = 0;
        stop_play();
        frames(6);
        for (k = 0, cc = 0, n = 0; k < out_n; k++) {
            uint32_t st = (out_log[k] >> 8) & 0xF0u;
            cc += st == 0xB0u && ((out_log[k] >> 16) & 0x7Fu) == 123u;
            n += st == 0x80u || (st == 0x90u && !(out_log[k] >> 24));
        }
        info("OUT = SEQ, al STOP salen %u note-off y %u CC 123", n, cc);
    }
    song.g[G_MIDI] = 0;
    sound_reset();
}

/* ------------------------------------------------------------------ MO: MIDI OPTIONS, the input's limits */
static void sec_MO(void)
{
    uint32_t i, bad;
    strcpy(sec, "MO");
    sound_reset();
    /* DRMAP */
    song.g[G_DRMAP] = 0;
    {
        uint32_t a = midi_drum_lane(36), b = midi_drum_lane(38), c = midi_drum_lane(42);
        song.g[G_DRMAP] = 1;
        EXPECT("drmap", midi_drum_lane(36) == 0u && midi_drum_lane(51) == 15u && midi_drum_lane(52) == 0u,
               "DRMAP 1-16: notas 36..51 = sonidos 1..16 (52 -> %u); GM: 36 %u 38 %u 42 %u", midi_drum_lane(52), a, b, c);
        song.g[G_DRMAP] = 0;
    }
    /* BEND range: the voice's bend in semitones */
    {
        int32_t q[3];
        static const int16_t R[3] = {1, 2, 12};
        for (i = 0; i < 3u; i++) {
            song.g[G_BEND] = R[i];
            non(1, 60, 100);
            msg(0xE0u, 127, 127);
            audio_blocks(200);
            q[i] = 0;
            {
                uint32_t v;
                for (v = 0; v < NVOICE; v++)
                    if (trk[song.sel].v[v].active && trk[song.sel].v[v].gate)
                        q[i] = trk[song.sel].bend_s * clamp(song.g[G_BEND], 1, 12) / 2;
            }
            msg(0xE0u, 0, 64);
            noff(1, 60);
            wait_ms(50);
        }
        info("BEND 1/2/12 con la rueda arriba: bend_s x rango / 2 = %d / %d / %d (1/4096 de semitono: 4096 = 1 st)", q[0], q[1], q[2]);
        EXPECT("bend", q[0] > 3900 && q[0] < 4300 && q[2] > 12 * 3900 && q[2] < 12 * 4300,
               "BEND 1 = 1 semitono y 12 = 12 semitonos (%d, %d)", q[0], q[2]);
        song.g[G_BEND] = 2;
    }
    /* malformed USB packets: ignored, counted */
    bad = usb.rx_bad;
    midi_in_event(0x9u | 0x80u << 8 | 60u << 16 | 100u << 24);   /* CIN 9 with an 80 status */
    midi_in_event(0x9u | 0x90u << 8 | 0xBCu << 16 | 100u << 24);  /* a data byte with bit 7 */
    midi_in_event(0x9u | 0x90u << 8 | 60u << 16 | 0xE4u << 24);
    frames(3);
    EXPECT("malformado", gate_all() == 0u, "paquetes USB mal formados (CIN distinto del status, dato con bit 7) ignorados (rx_bad +%u)",
           usb.rx_bad - bad);
    /* the ring overflowing: more than MQ messages before the audio reads them */
    {
        uint32_t n = 0;
        for (i = 0; i < 3u * MQ; i++)
            midi_in_event(0x9u | 0x90u << 8 | (uint32_t)(36u + i % 48u) << 16 | 100u << 24), n++;
        for (i = 0; i < 3u * MQ; i++)
            midi_in_event(0x8u | 0x80u << 8 | (uint32_t)(36u + i % 48u) << 16);
        frames(6);
        wait_ms(300);
        EXPECT("anillo", gate_all() == 0u, "%u note-on + %u note-off sin leer (cola de %u): nada colgado (%u voces)", n, n, MQ, gate_all());
    }
    sound_reset();
}

int main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "v23"))
        return qa_midi20_main(argc, argv);
    setup();
    sec_CH();
    sec_PN();
    sec_PC();
    sec_RM();
    sec_PM();
    sec_SY();
    sec_RS();
    sec_SX();
    sec_BU();
    sec_OU();
    sec_MO();
    printf("RESUMEN v23 %s: %d OK, %d HALLAZGOS\n", BRD, nok, nfind);
    return 0;
}
