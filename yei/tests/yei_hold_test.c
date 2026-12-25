/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF Yei Edition 0.5: HOLD only with the ARP (HOLD-B); built with -DYEI_HOLD_SOLO=1, 0.2's HOLD without the ARP (the Juno-106's HOLD) and < / > held = the next / previous synth, on
 * the host with the real audio path (mix_block, events_block, seq.c, the voices) as tests/yei_arp_test.c builds it:
 *   HOLD-1  HOLD on (the pad), the ARP off: a chord let go sounds on; HOLD off ends it (every synth, J-MINI mono)
 *   HOLD-2  a new chord: played after every key was let go it replaces the held one; a key played while others are
 *           down joins it (the ARP latch's rule: arp_phys); a key down when HOLD goes off sounds on until let go;
 *           keys down when HOLD goes on are held
 *   HOLD-3  ARP on with HOLD's notes: they become the latched arp chord (their own voices end); ARP off (0.4): the
 *           latched chord goes, HOLD stays on and holds the next chord; HOLD off then: nothing
 *   HOLD-4  a preset load (the same synth, another synth) with HOLD's notes: they sound on the new preset (or end
 *           cleanly on an engine switch); MIDI IN notes held; All Notes Off / All Sound Off end them
 *   HOLD-5  a fuzz (keys, MIDI IN, HOLD, ARP, preset loads, All Notes Off, BPM): while HOLD holds without the ARP every
 *           voice gated is a held note or a note down; at the end nothing left sounding
 *   HOLD-6  (0.3) OCT+ / OCT- with HOLD on move the held chord: without the ARP it sounds again an octave up / down (the
 *           old pitches ended), with the ARP the arpeggio plays the moved notes; a key still down when OCT moves it,
 *           let go, leaves the moved note held; HOLD off: nothing left (every synth)
 *   SYN-1   < / > held 0.6 s: J-106 -> J-MINI -> J-PRO -> J-FISA -> J-C80 -> J-CZ1 -> J-B3 -> J-106 (and back), the first preset of each,
 *           the name shown; a tap steps one preset on its release, a hold steps none before its jump
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_hold_test tests/yei_hold_test.c -lm
 *   (build/gen as tests/yei_render.sh makes it) */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"

static int nfail;
static char msg[256];
static void ck(int ok, const char *id, const char *what)
{
    printf("yei hold: %-6s %-100s %s\n", id, what, ok ? "ok" : "FAIL");
    if (!ok)
        nfail++;
}
#define CK(ok, id, ...) do { snprintf(msg, sizeof msg, __VA_ARGS__); ck((ok), id, msg); } while (0)

static uint32_t ygates(void)
{
    uint32_t p, i, g = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            g += trk[p].v[i].gate != 0;
    return g;
}
static uint32_t yactives(void)
{
    uint32_t p, i, g = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            g += trk[p].v[i].active != 0;
    return g;
}
/* the notes gated on the selected track (distinct notes: UNISON's voices count once) */
static uint32_t ynotes(void)
{
    uint8_t on[128];
    uint32_t i, n = 0;
    memset(on, 0, sizeof on);
    for (i = 0; i < NVOICE; i++)
        if (TSEL->v[i].gate && !on[TSEL->v[i].note & 0x7Fu]) {
            on[TSEL->v[i].note & 0x7Fu] = 1;
            n++;
        }
    return n;
}
static uint32_t max_gate;
static void yblocks(uint32_t nb)
{
    static int32_t o[2 * CTL];
    uint32_t b, g;
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        host_ticks += CTL * 1000000u / FS;
        if (b % 2u == 0u)
            fm1_ms += 1u;
        if ((g = ynotes()) > max_gate)
            max_gate = g;
    }
}
static void yrun_ms(uint32_t ms) { yblocks((uint32_t)((uint64_t)ms * FS / 1000u / CTL) + 1u); }
static void ykey(uint32_t k, int down)
{
    if (down)
        fm1_in.notes |= 1u << k;
    else
        fm1_in.notes &= ~(1u << k);
    yblocks(2);
}
static void ymidi(uint32_t pkt) { midi_in_q[mi_w++ % MQ] = pkt; }
static void midi_on(uint32_t n) { ymidi(0x09u | 0x90u << 8 | n << 16 | 100u << 24); }
static void midi_off(uint32_t n) { ymidi(0x08u | 0x80u << 8 | n << 16); }
static void midi_cc(uint32_t c, uint32_t v) { ymidi(0x0Bu | 0xB0u << 8 | c << 16 | v << 24); }

static const struct { const char *name; uint32_t preset; } SYN[5] = {
    {"J-106", 0u}, {"J-MINI", YEI_GM * YEI_GSIZE}, {"J-PRO", YEI_GP * YEI_GSIZE},
    {"J-FISA", YEI_GO * YEI_GSIZE}, {"J-C80", YEI_GE * YEI_GSIZE},
};

static void ysetup(void)
{
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    song.g[G_BPM] = 120;
    yblocks(10);
}
static void yload(uint32_t idx) { (void)jr_load_q(idx, 1); }
static int ypoly(void) { return trk_vmode(TSEL) == V_POLY; }
/* n notes held: as many gated (a MONO / LEGATO / UNISON voice: one note) */
static int yheard(uint32_t n) { return ynotes() == (ypoly() ? n : n ? 1u : 0u); }

/* everything let go (keys, MIDI, HOLD, ARP): nothing sounds, no state left */
static int yquiet(const char *id, const char *what)
{
    uint32_t p, n, g1, g2, a, bad = 0;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    midi_cc(64, 0);
    for (n = 0; n < 128u; n++) {
        midi_off(n);
        if (n % 16u == 15u)
            yblocks(1);
    }
    for (p = 0; p < NPART; p++)
        trk[p].p[P_AHOLD] = 0;
    yrun_ms(2000);
    g1 = ygates();
    for (p = 0; p < NPART; p++)
        bad |= trk[p].nheld | trk[p].arp_note | trk[p].arp_phys;
    for (p = 0; p < NPART; p++)
        trk[p].p[P_AMODE] = 0;
    yrun_ms(12000);
    for (n = 0; n < 60u && yactives(); n++)
        yrun_ms(1000);
    g2 = ygates();
    a = yactives();
    if (what)
        CK(!g1 && !bad && !g2 && !a, id, "%s: let go, nothing left (gates %u / %u, active %u, state %u)", what, g1, g2, a,
           bad);
    return !g1 && !bad && !g2 && !a;
}

/* ---------------------------------------------------------------- HOLD-1 --- */
/* Yei 0.3: HOLD is the NOTE REPEAT button's (jr106.c jr_hold_btn, through jr_seq_guard as ui_input runs it) */
static void yhold_btn(void)
{
    uint32_t pr = 1u << panel.btn[B_LFO];
    (void)jr_seq_guard(&pr);
}
static void t_hold_sustains(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        int was;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        was = t->p[P_AHOLD];
        yhold_btn();                                    /* (Yei 0.3: NOTE REPEAT, HOLD on every synth) */
        CK(!was && t->p[P_AHOLD] == 1, "HOLD-1", "%s: NOTE REPEAT turns HOLD on", SYN[s].name);
        t->p[P_AHOLD] = 1;
        ykey(0, 1);
        ykey(4, 1);
        ykey(7, 1);
        yrun_ms(100);
        ykey(0, 0);
        ykey(4, 0);
        ykey(7, 0);
        yrun_ms(1500);
        CK(yheard(3) && t->nheld == 3u && !t->arp_phys, "HOLD-1", "%s: HOLD, no ARP: a chord of 3 let go sounds on "
           "(notes %u, held %u)", SYN[s].name, ynotes(), t->nheld);
        yhold_btn();
        yrun_ms(300);
        CK(!t->p[P_AHOLD] && !ygates() && !t->nheld, "HOLD-1", "%s: NOTE REPEAT again: HOLD off, the chord ends (gates %u)",
           SYN[s].name, ygates());
        yquiet("HOLD-1", SYN[s].name);
    }
}

/* ---------------------------------------------------------------- HOLD-2 --- */
static uint32_t knote(uint32_t k) { return kb_map(TSEL, k); }
static int yholds(uint32_t k)
{
    uint32_t i, x = knote(k);
    for (i = 0; i < TSEL->nheld; i++)
        if (TSEL->held[i] == x)
            return 1;
    return 0;
}
static void t_replace_add(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        t->p[P_AHOLD] = 1;
        ykey(0, 1);
        ykey(4, 1);
        ykey(0, 0);
        ykey(4, 0);
        yrun_ms(200);
        ykey(9, 1);                                     /* every key up before: replaces */
        yrun_ms(50);
        ykey(9, 0);
        yrun_ms(500);
        CK(yheard(1) && t->nheld == 1u && yholds(9), "HOLD-2", "%s: a key after all were let go replaces the chord "
           "(notes %u, held %u)", SYN[s].name, ynotes(), t->nheld);
        ykey(2, 1);                                     /* replaces again, then 5 and 7 while 2 is down: added */
        ykey(5, 1);
        ykey(2, 0);
        ykey(7, 1);                                     /* (5 still down: added too) */
        ykey(5, 0);
        ykey(7, 0);
        yrun_ms(500);
        CK(yheard(3) && t->nheld == 3u && yholds(2) && yholds(5) && yholds(7) && !yholds(9), "HOLD-2",
           "%s: keys played while another is down join the chord (notes %u, held %u)", SYN[s].name, ynotes(), t->nheld);
        ykey(11, 1);                                    /* HOLD off with a key down: it sounds on, the rest ends */
        yrun_ms(50);
        t->p[P_AHOLD] = 0;
        yrun_ms(500);
        CK(yheard(1) && !t->nheld, "HOLD-2", "%s: HOLD off with a key down: only it sounds (notes %u)", SYN[s].name,
           ynotes());
        ykey(11, 0);
        yrun_ms(500);
        CK(!ygates(), "HOLD-2", "%s: ... let go: silence (gates %u)", SYN[s].name, ygates());
        ykey(3, 1);                                     /* keys down when HOLD goes on are held */
        ykey(8, 1);
        yrun_ms(50);
        t->p[P_AHOLD] = 1;
        yrun_ms(50);
        ykey(3, 0);
        ykey(8, 0);
        yrun_ms(500);
        CK(yheard(2) && t->nheld == 2u, "HOLD-2", "%s: keys down when HOLD goes on are held (notes %u, held %u)",
           SYN[s].name, ynotes(), t->nheld);
        if (!ypoly()) {                                 /* MONO / LEGATO: the new note after a replace is the one heard */
            uint32_t i, ok = 0;
            ykey(12, 1);
            ykey(12, 0);
            yrun_ms(300);
            for (i = 0; i < NVOICE; i++)
                ok |= t->v[i].gate && t->v[i].note == knote(12);
            CK(ok && t->mono_note == knote(12) && t->nmono == 1u, "HOLD-2", "%s (mono): the new note replaces the held "
               "one (mono stack %u)", SYN[s].name, t->nmono);
        }
        yquiet("HOLD-2", SYN[s].name);
    }
}

/* ---------------------------------------------------------------- HOLD-3 --- */
static void t_arp_handover(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        t->p[P_AHOLD] = 1;
        ykey(0, 1);
        ykey(4, 1);
        ykey(7, 1);
        ykey(0, 0);
        ykey(4, 0);
        ykey(7, 0);
        yrun_ms(200);
        t->p[P_AMODE] = 1;                              /* UP */
        yblocks(1);
        max_gate = 0;
        yrun_ms(1500);
        CK(t->nheld == 3u && max_gate <= 1u && t->arp_idx >= 4u, "HOLD-3", "%s: ARP on: HOLD's chord is the latched "
           "arpeggio (held %u, at most %u note at a time, %u steps)", SYN[s].name, t->nheld, max_gate, t->arp_idx);
        ykey(2, 1);                                     /* the arp latch: a new chord replaces it */
        ykey(2, 0);
        yrun_ms(300);
        CK(t->nheld == 1u, "HOLD-3", "%s: ARP + HOLD: a new key replaces the latched chord (held %u)", SYN[s].name,
           t->nheld);
        ykey(5, 1);
        ykey(9, 1);
        ykey(5, 0);
        ykey(9, 0);
        yrun_ms(300);
        t->p[P_AMODE] = 0;
        yrun_ms(500);
        CK(!ygates() && !t->nheld && !t->arp_note && t->p[P_AHOLD], "HOLD-3", "%s: ARP off with HOLD (0.4): the latched "
           "chord goes, HOLD stays on (gates %u, held %u)", SYN[s].name, ygates(), t->nheld);
        ykey(4, 1);                                     /* .. and holds the next chord played */
        ykey(7, 1);
        ykey(4, 0);
        ykey(7, 0);
        yrun_ms(300);
        CK(yheard(2) && t->nheld == 2u, "HOLD-3", "%s: then a chord: held (notes %u, held %u)", SYN[s].name, ynotes(),
           t->nheld);
        t->p[P_AHOLD] = 0;
        yrun_ms(500);
        CK(!ygates() && !t->nheld, "HOLD-3", "%s: then HOLD off: silence (gates %u)", SYN[s].name, ygates());
        yquiet("HOLD-3", SYN[s].name);
    }
}

/* ---------------------------------------------------------------- HOLD-4 --- */
static void t_load_midi_panic(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        uint32_t g, h;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        t->p[P_AHOLD] = 1;
        ykey(0, 1);
        ykey(4, 1);
        ykey(0, 0);
        ykey(4, 0);
        yrun_ms(200);
        yload(SYN[s].preset + 1u);                      /* the same synth */
        yrun_ms(500);
        CK(yheard(2) && t->nheld == 2u, "HOLD-4", "%s: a preset load (the same synth): HOLD's chord sounds on the new "
           "one (notes %u)", SYN[s].name, ynotes());
        yload(SYN[(s + 1u) % 5u].preset);               /* another synth (an engine switch) */
        yrun_ms(500);
        g = ynotes();
        h = t->nheld;
        t->p[P_AHOLD] = 0;
        yrun_ms(500);
        CK(!ygates() && !t->nheld, "HOLD-4", "%s -> %s: after the load (notes %u, held %u) HOLD off: silence (gates %u)",
           SYN[s].name, SYN[(s + 1u) % 5u].name, g, h, ygates());
        yload(SYN[s].preset);
        yrun_ms(300);
        t->p[P_AHOLD] = 1;
        midi_on(60);                                    /* MIDI IN */
        midi_on(64);
        yblocks(2);
        midi_off(60);
        midi_off(64);
        yrun_ms(300);
        CK(yheard(2) && t->nheld == 2u, "HOLD-4", "%s: MIDI IN notes held (notes %u)", SYN[s].name, ynotes());
        midi_cc(123, 0);                                /* All Notes Off */
        yrun_ms(300);
        CK(!ygates() && !t->nheld, "HOLD-4", "%s: All Notes Off ends HOLD's notes (gates %u)", SYN[s].name, ygates());
        ykey(2, 1);
        ykey(2, 0);
        midi_on(67);
        midi_off(67);
        yrun_ms(300);
        midi_cc(120, 0);                                /* All Sound Off */
        yrun_ms(300);
        CK(!ygates() && !t->nheld, "HOLD-4", "%s: All Sound Off ends them too (gates %u)", SYN[s].name, ygates());
        yquiet("HOLD-4", SYN[s].name);
    }
}

/* ---------------------------------------------------------------- HOLD-5 --- */
static uint32_t yrs = 0x2545F491u;
static uint32_t yrnd(void)
{
    yrs ^= yrs << 13;
    yrs ^= yrs >> 17;
    yrs ^= yrs << 5;
    return yrs;
}
/* HOLD without the ARP: a gated voice of the selected track is a held note or a note down (none orphaned) */
static uint32_t yorphans(void)
{
    uint8_t key[128], vel[128];
    uint32_t i, j, bad = 0;
    track_t *t = TSEL;
    if (!t->p[P_AHOLD] || t->p[P_AMODE] || t->armp || !t->aholdp || t->xf_on || t->eng_req != t->engine)
        return 0;
    keys_down(t, key, vel);
    for (i = 0; i < NVOICE; i++) {
        uint32_t x = t->v[i].note & 0x7Fu;
        if (!t->v[i].gate || key[x])
            continue;
        for (j = 0; j < t->nheld && t->held[j] != x; j++)
            ;
        bad += j == t->nheld;
    }
    return bad;
}
static void t_fuzz(uint32_t iters)
{
    static const uint32_t G[5] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE};
    uint32_t round, it, bad = 0, orph = 0;
    for (round = 0; round < 10u; round++) {
        ysetup();
        yrs = 0x9E3779B9u * (round + 1u) + (getenv("YSEED") ? (uint32_t)atoi(getenv("YSEED")) * 0x85EBCA6Bu : 0u);
        yload(SYN[round % 5u].preset);
        for (it = 0; it < iters; it++) {
            uint32_t r = yrnd(), w = r % 100u;
            if (w < 22)
                fm1_in.notes ^= 1u << ((r >> 8) % 27u);
            else if (w < 40)
                fm1_in.notes &= ~(1u << ((r >> 8) % 27u));   /* (let go more often: every key up happens) */
            else if (w < 52) {
                uint32_t n = 48u + (r >> 8) % 24u;
                if ((r >> 16) & 1u)
                    midi_on(n);
                else
                    midi_off(n);
            } else if (w < 64)
                TSEL->p[P_AHOLD] = (int16_t)((r >> 8) & 1u);
            else if (w < 72)
                TSEL->p[P_AMODE] = (int16_t)((r >> 8) % 3u ? 0 : 1 + (r >> 12) % 14u);
            else if (w < 78)
                yload(G[(r >> 8) % 5u] * YEI_GSIZE + (r >> 12) % yg_count(G[(r >> 8) % 5u]));
            else if (w < 82)
                jr_patch_step((r >> 8) & 1u ? 1 : -1);
            else if (w < 83)
                midi_cc(123, 0);
            else if (w < 84)
                midi_cc(64, (r >> 8) & 1u ? 127u : 0u);
            else if (w < 86)
                yhold_btn();
            else if (w < 87)
                song.g[G_BPM] = (int16_t)(40 + (r >> 8) % 200u);
            else if (w < 90) {                          /* HOLD and ARP switched in the same block */
                TSEL->p[P_AHOLD] = (int16_t)!TSEL->p[P_AHOLD];
                TSEL->p[P_AMODE] = (int16_t)(TSEL->p[P_AMODE] ? 0 : 1);
            } else if (w < 93) {                        /* every key and MIDI note up (a new chord replaces) */
                uint32_t n;
                fm1_in.notes = 0;
                for (n = 48u; n < 72u; n++)
                    midi_off(n);
            } else if (w < 96)                            /* 0.3: OCT- / OCT+ (HOLD's notes move along) */
                song.octave = (int8_t)((int32_t)((r >> 8) % 7u) - 3);
            yblocks(1u + (r >> 24) % 30u);
            orph += yorphans();
        }
        song.octave = 0;
        if (!yquiet(0, 0)) {
            printf("   round %u: gates %u active %u\n", round, ygates(), yactives());
            bad++;
        }
        song.g[G_BPM] = 120;
    }
    CK(!orph, "HOLD-5", "fuzz: with HOLD and no ARP, every gated voice a held note or a note down (orphans %u)", orph);
    CK(!bad, "HOLD-5", "10 rounds x %u events (keys, MIDI IN, HOLD, ARP, loads, < >, All Notes Off, pedal, pads): "
                       "nothing left sounding (rounds failed %u)", iters, bad);
}

/* ---------------------------------------------------------------- HOLD-6 --- */
/* the gated notes of the selected track, as a bit set: every one in want[] (n of them) and none other */
static int ygated_only(const uint32_t *want, uint32_t n)
{
    uint32_t i, j, ok = 1, any = 0;
    for (i = 0; i < NVOICE; i++) {
        if (!TSEL->v[i].gate)
            continue;
        any = 1;
        for (j = 0; j < n && want[j] != (TSEL->v[i].note & 0x7Fu); j++)
            ;
        ok &= j < n;
    }
    return ok && any;
}
static int yheld_is(const uint32_t *want, uint32_t n)
{
    uint32_t i, j, ok = TSEL->nheld == n;
    for (i = 0; ok && i < n; i++) {
        for (j = 0; j < TSEL->nheld && TSEL->held[j] != want[i]; j++)
            ;
        ok &= j < TSEL->nheld;
    }
    return ok;
}
static void t_hold_oct(void)
{
    static const uint32_t K[3] = {0u, 4u, 7u};
    uint32_t s, arp, i;
    for (s = 0; s < 5u; s++)
        for (arp = 0; arp < 2u; arp++) {
            track_t *t;
            uint32_t base[3], up[3], dn[3], ok_up, ok_dn, held_up, max_up;
            const char *how = arp ? "ARP UP" : "no ARP";
            ysetup();
            song.octave = 0;
            yblocks(2);
            yload(SYN[s].preset);
            t = TSEL;
            t->p[P_AHOLD] = 1;
            t->p[P_AMODE] = (int16_t)arp;
            yblocks(2);
            for (i = 0; i < 3u; i++) {
                base[i] = knote(K[i]);
                up[i] = base[i] + 12u;
                dn[i] = base[i] - 12u;
                ykey(K[i], 1);
            }
            yrun_ms(100);
            for (i = 0; i < 3u; i++)
                ykey(K[i], 0);
            yrun_ms(600);
            song.octave = 1;                            /* OCT+ */
            yblocks(1);
            held_up = yheld_is(up, 3);
            ok_up = arp ? 1 : ygated_only(up, 3) && yheard(3);
            max_up = 0;
            for (i = 0; i < 40u; i++) {                 /* (the arp: every step a moved note) */
                yrun_ms(25);
                ok_up &= !ynotes() || ygated_only(up, 3);
                max_up |= ynotes() != 0;
            }
            CK(held_up && ok_up && max_up, "HOLD-6", "%s, %s: OCT+ moves the held chord +12, only the new pitches "
               "sound (held %u, notes %u)", SYN[s].name, how, t->nheld, ynotes());
            song.octave = -1;                           /* OCT- twice */
            yblocks(1);
            ok_dn = yheld_is(dn, 3);
            for (i = 0; i < 40u; i++) {
                yrun_ms(25);
                ok_dn &= !ynotes() || ygated_only(dn, 3);
            }
            song.octave = 0;
            yrun_ms(500);
            ok_dn &= yheld_is(base, 3) && (arp || (ygated_only(base, 3) && yheard(3)));
            CK(ok_dn, "HOLD-6", "%s, %s: OCT- moves it down, back at 0 the chord as played (held %u, notes %u)",
               SYN[s].name, how, t->nheld, ynotes());
            {                                           /* QA YEI-H-02: down to the edge and back, the chord whole */
                static const int32_t W[6] = {-1, -2, -3, -4, -3, -2};
                int32_t at = 0, o, k;
                uint32_t want[3], okw = 1;
                for (k = 0; k < 6; k++) {
                    int fits = 1;
                    song.octave = W[k];
                    yrun_ms(60);
                    for (i = 0; i < 3u; i++) {
                        o = (int32_t)base[i] + 12 * W[k];
                        fits &= o >= 0 && o <= 127 && W[k] + 3 >= 0;
                    }
                    if (fits)
                        at = W[k];
                    for (i = 0; i < 3u; i++)
                        want[i] = (uint32_t)((int32_t)base[i] + 12 * at);
                    okw &= yheld_is(want, 3);
                }
                song.octave = 0;
                yrun_ms(300);
                okw &= yheld_is(base, 3);
                CK(okw, "HOLD-6", "%s, %s: OCT down to the edge and back: the chord moves whole or not at all (held %u)",
                   SYN[s].name, how, t->nheld);
            }
            ykey(2, 1);                                 /* a key still down when OCT moves it, then let go */
            yrun_ms(100);
            song.octave = 1;
            yrun_ms(100);
            ykey(2, 0);
            yrun_ms(500);
            {
                uint32_t w = knote(2);                  /* (the octave +1 now: its moved note) */
                CK(yheld_is(&w, 1) && (arp || (ygated_only(&w, 1) && yheard(1))), "HOLD-6", "%s, %s: a key down "
                   "through OCT+, let go: its moved note held (held %u, notes %u)", SYN[s].name, how, t->nheld,
                   ynotes());
            }
            t->p[P_AHOLD] = 0;
            yrun_ms(500);
            CK(arp ? !t->nheld : !ygates() && !t->nheld, "HOLD-6", "%s, %s: HOLD off: the chord ends (gates %u)",
               SYN[s].name, how, ygates());
            song.octave = 0;
            yquiet("HOLD-6", SYN[s].name);
        }
}

/* ---------------------------------------------------------------- SYN-1 --- */
static void ypoll(int32_t lr)
{
    uint32_t kb = 0, home = BT_NONE, pressed = 0;
    int32_t l = lr;
    (void)jr_poll(&kb, &home, &pressed, &l);
}
static void ybtn(uint32_t b, int down)
{
    if (down)
        fm1_in.buttons |= 1u << b;
    else
        fm1_in.buttons &= ~(1u << b);
}
static uint32_t ysynth(void) { return jr_synth_of(TSEL); }
static void t_synth_jump(void)
{
    /* jr106.c's lists in their order: J-106, every other synth, J-FAV the last (0.6: empty, a stop: the sound kept,
     * it says so). By the list's length, so a synth added to it needs no change here */
    const uint32_t NL = JR_LUSER + 1u;
    uint32_t i, ok = 1, c0, c1, ms;
    char seen[256] = "";
    ysetup();
    yload(0);
    for (i = 0; i < NL; i++) {                          /* > held: forward, round (JR_LBEAT, empty, passed over) */
        uint32_t want = (i + 1u) % NL;
        if (want == JR_LBEAT)
            continue;
        jr_synth_jump(1);
        if (want == JR_LUSER)
            ok &= ysynth() == i && !strcmp(ui.msg, "FAV: HOLD BT");
        else
            ok &= ysynth() == want && jr_cur(TSEL) == jr_synth_first(want) && !ui.msg_t;
        str_cpy(seen + str_len(seen), ui.msg, sizeof seen - str_len(seen));
        str_cpy(seen + str_len(seen), " ", sizeof seen - str_len(seen));
    }
    CK(ok && ysynth() == 0u, "SYN-1", "> held from J-106: %s(the first preset of each, its name)", seen);
    ok = 1;
    seen[0] = 0;
    for (i = 0; i < NL; i++) {                          /* < held: back */
        uint32_t want = (NL - 1u - i) % NL;
        if (want == JR_LBEAT)
            continue;
        jr_synth_jump(-1);
        if (want == JR_LUSER)
            ok &= ysynth() == 0u && !strcmp(ui.msg, "FAV: HOLD BT");
        else
            ok &= ysynth() == want && jr_cur(TSEL) == jr_synth_first(want);
        str_cpy(seen + str_len(seen), ui.msg, sizeof seen - str_len(seen));
        str_cpy(seen + str_len(seen), " ", sizeof seen - str_len(seen));
    }
    CK(ok && ysynth() == 0u, "SYN-1", "< held from J-106: %s", seen);
    CK(jr_synth_first(0) == 0u && jr_synth_first(1) == YEI_GM * YEI_GSIZE, "SYN-1", "J-106's first is A11 (%u), "
       "J-MINI's M11 (%u)", jr_synth_first(0), jr_synth_first(1));
    yload(YEI_GC * YEI_GSIZE + 5u);                     /* a J-106 preset of group C: > held goes to J-MINI */
    jr_synth_jump(1);
    CK(ysynth() == 1u, "SYN-1", "from a C preset (J-106): > held -> J-MINI (%s)", ui.msg);

    /* the button: a tap steps one preset on its release; a hold jumps without stepping first */
    yload(0);
    c0 = jr_cur(TSEL);
    ybtn(3, 1);
    ypoll(1);                                           /* > pressed */
    for (ms = 0; ms < 150u; ms += 10u) {
        fm1_ms += 10u;
        ypoll(0);
    }
    c1 = jr_cur(TSEL);
    ybtn(3, 0);
    ypoll(0);
    CK(c1 == c0 && jr_cur(TSEL) != c0 && ysynth() == 0u, "SYN-1", "> tapped (150 ms): nothing on the press, one "
       "preset on the release (%u -> %u)", c0, jr_cur(TSEL));
    c0 = jr_cur(TSEL);
    ybtn(3, 1);
    ypoll(1);
    for (ms = 0; ms < 590u; ms += 10u) {
        fm1_ms += 10u;
        ypoll(0);
    }
    c1 = jr_cur(TSEL);
    for (; ms < 1500u; ms += 10u) {
        fm1_ms += 10u;
        ypoll(0);
    }
    i = jr_cur(TSEL);
    ybtn(3, 0);
    ypoll(0);
    CK(c1 == c0 && i == jr_synth_first(1) && jr_cur(TSEL) == i && !ui.msg_t, "SYN-1",
       "> held 1.5 s: nothing before 0.6 s, then J-MINI's first preset once, its release nothing (%s)", ui.msg);
    ybtn(2, 1);
    ypoll(-1);
    for (ms = 0; ms < 700u; ms += 10u) {
        fm1_ms += 10u;
        ypoll(0);
    }
    ybtn(2, 0);
    ypoll(0);
    CK(ysynth() == 0u && jr_cur(TSEL) == c0, "SYN-1", "< held 0.7 s from J-MINI: J-106 on the preset it left "
       "(Yei 0.3: each synth's played last, %s)", ui.msg);
    yquiet(0, 0);
}


/* ---------------------------------------------------------------- HOLD-B (0.5) --- */
/* Yei 0.5 (JJ, Jim's option B): HOLD only with the ARP. With the ARP off NOTE REPEAT says so and HOLD stays off (a chord
 * let go ends); with the ARP on it latches the arpeggio; the ARP off takes HOLD with it */
static void t_hold_arp_only(void)
{
    uint32_t s;
    for (s = 0; s < 5u; s++) {
        track_t *t;
        ysetup();
        yload(SYN[s].preset);
        t = TSEL;
        t->p[P_AMODE] = 0;
        t->p[P_AHOLD] = 0;
        ui.msg[0] = 0;
        yhold_btn();
        CK(!t->p[P_AHOLD] && strstr(ui.msg, "NO ARP"), "HOLD-B", "%s: ARP off: NOTE REPEAT leaves HOLD off, says "
           "'%s'", SYN[s].name, ui.msg);
        ykey(0, 1);
        ykey(4, 1);
        ykey(7, 1);
        yrun_ms(100);
        ykey(0, 0);
        ykey(4, 0);
        ykey(7, 0);
        yrun_ms(1500);
        CK(!ygates() && !t->nheld, "HOLD-B", "%s: ARP off: a chord let go ends (gates %u, held %u)", SYN[s].name,
           ygates(), t->nheld);
        t->p[P_AMODE] = 1;
        yrun_ms(50);
        yhold_btn();
        CK(t->p[P_AHOLD] == 1, "HOLD-B", "%s: ARP on: NOTE REPEAT turns HOLD on", SYN[s].name);
        ykey(0, 1);
        ykey(4, 1);
        ykey(7, 1);
        yrun_ms(100);
        ykey(0, 0);
        ykey(4, 0);
        ykey(7, 0);
        max_gate = 0;
        yrun_ms(1500);
        CK(max_gate > 0u && t->nheld == 3u, "HOLD-B", "%s: ARP + HOLD: the chord let go arpeggiates on (held %u)",
           SYN[s].name, t->nheld);
        t->p[P_AMODE] = 0;
        yrun_ms(1500);
        CK(!t->p[P_AHOLD] && !ygates() && !t->nheld, "HOLD-B", "%s: ARP off: HOLD off with it, nothing sounds "
           "(gates %u, held %u)", SYN[s].name, ygates(), t->nheld);
        yquiet("HOLD-B", SYN[s].name);
    }
}

int main(void)
{
    const char *f = getenv("FUZZ");
#if YEI_HOLD_SOLO                                       /* (0.2's HOLD without the ARP: -DYEI_HOLD_SOLO=1) */
    t_hold_sustains();
    t_replace_add();
    t_arp_handover();
    t_load_midi_panic();
    t_hold_oct();
#else
    t_hold_arp_only();
#endif
    t_synth_jump();
    t_fuzz(f ? (uint32_t)atoi(f) : 3000u);
    printf("yei hold: %s (%d FAIL)\n", nfail ? "FAILED" : "all ok", nfail);
    return nfail != 0;
}
