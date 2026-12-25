/* LIVEnPERF J Edition, QA: render de referencia de un caso del guion, con el motor real de la fuente 37a8bca2.
 * uso: refbin NNN.txt salida.s16      (s16 little endian, 44,1 kHz, estereo, sin cabecera)
 * caso: "NNN-nombre motor preset duracion_ms", luego "t_ms tipo a b". Lo escribe hacer_casos.py; lo compila
 * hacer-referencia.sh. Sale con 3 si el motor o el preset cargado no es el del guion. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
/* las secciones del enlazador del teclado (".pool", ".noinit") no existen en macOS: aqui, variables corrientes */
#define section(x) unused
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"

static int32_t ob[2 * CTL];
static FILE *fo;
static uint32_t nblk, tot;

static void blk(void)                                   /* un bloque de audio, y cada 20 el lazo principal */
{
    uint32_t i;
    mix_block(ob, CTL);
    host_ticks += CTL * 1000000u / FS;
    tot += CTL;
    fm1_ms = 100000u + (uint32_t)((uint64_t)tot * 1000u / FS);
    if (nblk++ % 20u == 0u) {
        jr_glide_run();
        ypn_poll();
        midi_pc_poll();
    }
    if (fo)
        for (i = 0; i < 2 * CTL; i++) {
            int32_t v = ob[i] > 32767 ? 32767 : ob[i] < -32768 ? -32768 : ob[i];
            uint8_t s[2];
            s[0] = (uint8_t)((uint32_t)v & 255u);
            s[1] = (uint8_t)((uint32_t)v >> 8 & 255u);
            fwrite(s, 1, 2, fo);
        }
}
static void md(uint32_t st, uint32_t a, uint32_t b)     /* un mensaje MIDI, canal 1, por la cola de USB */
{
    midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | a << 16 | b << 24;
}

int main(int c, char **v)
{
    FILE *f;
    char nm[200], ln[256], k[32];
    uint32_t eng, pre, dur, t;
    int a, b, n, i, rc = 0, visto = 0;
    uint64_t s0;
    if (c != 3 || !(f = fopen(v[1], "r"))) {
        fprintf(stderr, "uso: refbin NNN.txt salida.s16\n");
        return 1;
    }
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
    song.master_q12 = 4096;
    for (i = 0; i < 200; i++)
        blk();
    if (!fgets(ln, 256, f) || sscanf(ln, "%199s %u %u %u", nm, &eng, &pre, &dur) != 4 || !(fo = fopen(v[2], "wb"))) {
        fprintf(stderr, "refbin: caso ilegible o salida imposible: %s\n", v[1]);
        return 1;
    }
    s0 = tot;
    while (fgets(ln, 256, f)) {
        a = b = 0;
        n = sscanf(ln, "%u %31s %d %d", &t, k, &a, &b);
        if (n < 3)
            continue;
        while ((uint64_t)(tot - s0) * 1000u < (uint64_t)t * FS)
            blk();
        if (t >= 250u && !visto) {                      /* el PC (200 ms) ya cargo: el preset, como lo numera la */
            uint32_t cur = jr_cur(TSEL);                /* pantalla (jr_lin: en J-MINI y J-PRO, INIT es el 24) */
            char q[17] = "-";
            int ok = TSEL->eng_req == eng && cur != YEI_NONE && jr_lin(cur) + 1u == pre;
            visto = 1;
            if (cur != YEI_NONE)
                (void)jr_name_of(cur, q);
            printf("%s motor %u preset %u interno %u \"%s\" %s\n", nm, (unsigned)TSEL->eng_req,
                   cur == YEI_NONE ? 0u : (unsigned)jr_lin(cur) + 1u, (unsigned)cur, q, ok ? "ok" : "DISTINTO");
            if (!ok)
                rc = 3;
        }
        if (!strcmp(k, "eng")) {                        /* SysEx 7D 46 4C 08 motor preset (editor.c ED_PRESET) */
            if ((uint32_t)a != TSEL->eng_req)
                set_engine((uint32_t)a);
            apply_preset((uint32_t)b);
        } else if (!strcmp(k, "note_on"))
            md(0x90, (uint32_t)a, (uint32_t)b);
        else if (!strcmp(k, "note_off"))
            md(0x80, (uint32_t)a, 0);
        else if (!strcmp(k, "cc"))
            md(0xB0, (uint32_t)a, (uint32_t)b);
        else if (!strcmp(k, "pc")) {
            md(0xC0, (uint32_t)a, 0);
            blk();
            midi_pc_poll();
        } else if (!strcmp(k, "aftertouch"))
            md(0xD0, (uint32_t)a, 0);
        else if (!strcmp(k, "bend")) {
            uint32_t u = (uint32_t)(a + 8192);
            md(0xE0, u & 127u, u >> 7 & 127u);
        } else {
            fprintf(stderr, "refbin: evento desconocido: %s", ln);
            return 1;
        }
    }
    while ((uint64_t)(tot - s0) * 1000u < (uint64_t)dur * FS)
        blk();
    fclose(f);
    return fclose(fo) ? 1 : rc;
}
