/* Yei Edition: no mix of buttons, knobs, pads, sounds or MIDI opens a Felucca page or quick layer, or takes the keys.
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o yei_reach tests/yei_reach_test.c -lm
 *   ./yei_reach [seed] [steps] */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static uint32_t rs = 1;
static uint32_t rnd(uint32_t n)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return (rs >> 7) % n;
}
int main(int argc, char **argv)
{
    static const uint8_t ST[8] = {0x90, 0x80, 0xB0, 0xC0, 0xE0, 0xFA, 0xFC, 0xFB};
    uint32_t i, n = argc > 2 ? (uint32_t)atoi(argv[2]) : 12000u, last = 0;
    uint32_t home = 0, layer = 0, keys = 0, seq = 0, menu = 0, panel_t = 0;
    rs = (argc > 1 ? (uint32_t)atoi(argv[1]) : 1u) * 2654435761u | 1u;
    ydir = "/tmp";
    ysetup();
    for (i = 0; i < n; i++) {
        uint32_t k = rnd(100), b = rnd(FM1_NBTN), q;
        if (k < 22u) {                                  /* a button down, up to a few at once */
            if (!((fm1_in.buttons >> b) & 1u)) {
                fm1_in.buttons |= 1u << b;
                host_pressed |= 1u << b;
                last = b;
            }
        } else if (k < 50u) {
            fm1_in.buttons &= ~(1u << (rnd(2) ? last : b));
        } else if (k < 53u) {
            fm1_in.buttons = 0;
        } else if (k < 63u) {
            host_enc[rnd(NELEM(host_enc))] += (int32_t)rnd(3) - 1;
        } else if (k < 70u) {
            smk_pad_hits |= 1u << rnd(16);
        } else if (k < 72u) {
            yload(rnd(YEI_NPRESET));
        } else if (k < 76u) {
            uint32_t c = rnd(8), d1 = rnd(128), d2 = rnd(128);
            midi_event(ST[c], 0, d1, d2);
            midi_pc_poll();
        } else if (k < 77u) {
            host_pressed |= 1u << b;                    /* pressed and let go between two passes */
        }
        for (q = rnd(4) ? 1u : rnd(90); q; q--) {       /* one pass, or up to 0.9 s of them (the holds) */
            fm1_ms += 10u;
            host_ticks += 10000u;
            ui_input();
            home += ui.home != 1u;
            layer += ui.ly || ui.layer || ui.lock;
            keys += kb_mask || kb_layer || kb_lock || perf_mask || song.grid == 1u || song.grid == 2u || song.grid == 3u;
            seq += song.rec || song.seq_mode;
            if (ui.menu)
                menu++;
            else if (jr_active())
                panel_t++;
        }
        if (i % 16u == 0u)
            ui_draw();
    }
    printf("  %s R-1 no Felucca page (%u passes)\n", home ? "FAIL" : "ok  ", home);
    printf("  %s R-2 no quick layer (%u)\n", layer ? "FAIL" : "ok  ", layer);
    printf("  %s R-3 the keys are never a layer's or a grid's (%u)\n", keys ? "FAIL" : "ok  ", keys);
    printf("  %s R-4 no recording, no step entry (%u)\n", seq ? "FAIL" : "ok  ", seq);
    printf("  %s R-5 it was used: %u passes on a panel, %u in the menu\n", panel_t && menu ? "ok  " : "FAIL", panel_t, menu);
    puts(home || layer || keys || seq || !panel_t || !menu ? "FAILED" : "all ok");
    return home || layer || keys || seq || !panel_t || !menu;
}
