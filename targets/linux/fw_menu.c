/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* fw_menu.c: fw-menu, the list of the other firmwares (LNP-HOST.txt "Other firmwares"). A firmware like any other for
 * lnp_linux.c (the screen, touch, a controller by lnp_vibe_ctl.h), in C and with no .wasm: it shows $LNP_FW_DIR, writes the id
 * chosen into $LNP_FW_RUN and ends; the service does the rest.
 *   turn DATA, A or the first knob, or tap a row; DATA pushed, ENTER, F6 or a second tap: it runs
 *   RETURN, HOME, F1 or the first row: LIVEnPERF          F5: the sticks are read again (exit 75) */
#include <dirent.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "vibe.h"
#include "vibe_gfx.h"
#include "lnp_wasm.h"

#define MAX 64
#define ROWS 7
static struct { char id[32]; int kb; } fw[MAX];       /* [0]: LIVEnPERF */
static int n = 1, sel, top, over;
static float turn;
static int by_id(const void *a, const void *b) { return strcmp(((const char *)a), ((const char *)b)); }
static void scan(void)
{
    const char *dir = getenv("LNP_FW_DIR");
    DIR *d = opendir(dir ? dir : "/data/firmwares");
    struct dirent *e;
    while (d && n < MAX && (e = readdir(d))) {
        size_t l = strspn(e->d_name, "abcdefghijklmnopqrstuvwxyz0123456789_-");
        struct stat st;
        if (l < 1 || l > 31 || strcmp(e->d_name + l, ".wasm") || fstatat(dirfd(d), e->d_name, &st, 0) || !S_ISREG(st.st_mode))
            continue;
        memcpy(fw[n].id, e->d_name, l), fw[n].id[l] = 0;
        fw[n++].kb = (int)((st.st_size + 1023) / 1024);
    }
    if (d)
        closedir(d);
    qsort(fw + 1, (size_t)n - 1, sizeof fw[0], by_id);
}
static void done(int run)
{
    const char *p = getenv("LNP_FW_RUN");
    FILE *f;
    if (over)
        return;
    over = 1;
    if (run && (f = fopen(p ? p : "/run/livenperf.fw", "w"))) {
        fprintf(f, "%s\n", fw[run].id);
        fclose(f);
    }
    fw_host_stop(0);
}
static void move(int d) { sel += d; sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel; }
void vibe_on_init(float sr)
{
    (void)sr;
    scan();
    sel = n > 1;
    vibe_label(VB_F1, "BACK"), vibe_label(VB_F5, "USB"), vibe_label(VB_F6, "RUN");
}
void vibe_on_event(const vibe_event *e)
{
    if (e->type == VIBE_EV_ENCODER && (e->id == VE_DATA || e->id == VE_A || e->id == VE_1)) {
        int d;
        turn += e->value, d = (int)turn, turn -= (float)d;
        move(d);
    } else if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN) {
        int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e), r = (y - 44) / 34 + top;
        if (y >= 282)
            x < 80 ? done(0) : x >= 400 ? done(sel) : x >= 320 ? fw_host_stop(75) : (void)0;
        else if (y >= 44 && r < n && r < top + ROWS) {
            if (r == sel)
                done(r);
            sel = r;
        }
    } else if (e->type == VIBE_EV_BUTTON && e->down) {
        switch (e->id) {
        case VB_F6: case VB_ENTER: case VB_DATA_PUSH: case VB_PLAY: done(sel); break;
        case VB_F1: case VB_RETURN: case VB_HOME: done(0); break;
        case VB_F5: fw_host_stop(75); break;
        case VB_LEFT: move(-1); break;
        case VB_RIGHT: move(1); break;
        }
    }
}
void vibe_on_audio(const float *in, float *l, float *r, int frames)
{
    (void)in;
    memset(l, 0, (size_t)frames * 4), memset(r, 0, (size_t)frames * 4);
}
static void name(char *o, int i)
{
    int k;
    strcpy(o, i ? fw[i].id : "LIVEnPERF");
    for (k = 0; i && o[k]; k++)
        o[k] = o[k] >= 'a' && o[k] <= 'z' ? (char)(o[k] - 32) : o[k];
}
void vibe_on_draw(uint16_t *fb)
{
    static const char *const K[6] = { "BACK", "", "", "", "READ USB", "RUN" };
    char b[40];
    int i;
    (void)fb;
    vg_clear(0x000000);
    vg_text("OTHER FIRMWARES", 16, 10, VG_BOLD, 0xFFC618, VG_LEFT);
    vg_text("TO COME BACK: HOLD HOME 1 S", 464, 12, VG_SMALL, 0x909090, VG_RIGHT);
    top = sel < top ? sel : sel >= top + ROWS ? sel - ROWS + 1 : top;
    for (i = top; i < n && i < top + ROWS; i++) {
        int y = 44 + (i - top) * 34, on = i == sel;
        if (on)
            vg_rect(0, y, 480, 33, 0xFFC618);
        name(b, i);
        vg_text(b, 20, y + 6, VG_MED, on ? 0x000000 : 0xFFFFFF, VG_LEFT);
        if (i)
            vg_itoa(fw[i].kb, b), strcat(b, " KB");
        else
            strcpy(b, "BACK");
        vg_text(b, 464, y + 8, VG_SMALL, on ? 0x000000 : 0x909090, VG_RIGHT);
    }
    if (n == 1) {
        vg_text("NONE YET. PUT .WASM OR .ZIP FILES IN A FOLDER NAMED", 240, 130, VG_SMALL, 0x909090, VG_CENTER);
        vg_text("\"FIRMWARES\" ON A USB STICK, THEN PRESS READ USB", 240, 152, VG_SMALL, 0x909090, VG_CENTER);
    }
    for (i = 0; i < 6; i++)
        if (K[i][0]) {
            vg_round(i * 80 + 3, 286, 74, 30, 4, 0x282828);
            vg_text(K[i], i * 80 + 40, 294, VG_SMALL, 0xFFFFFF, VG_CENTER);
        }
    name(b, sel);
    vibe_link_page(b);
    vibe_led_button(VB_F1, 0xFFFFFF, 0.5f), vibe_led_button(VB_F5, 0xFFFFFF, 0.5f), vibe_led_button(VB_F6, 0xFFC618, 1.0f);
}

/* lnp_wasm.h, with no .wasm behind it */
void *vibe_wasm_leds(void), *vibe_wasm_labels(void), *vibe_wasm_link(void);
int fw_open(const char *path, const char *cache, int workers) { (void)path, (void)cache, (void)workers; return 0; }
const char *fw_why(void) { return ""; }
int fw_flows(void) { return 1; }
void fw_close(void) {}
void fw_look(vc_look *k)
{
    memcpy(k, vibe_wasm_leds(), offsetof(vc_look, label));
    memcpy(k->label, vibe_wasm_labels(), sizeof k->label);
    memcpy(k->page, (const char *)vibe_wasm_link() + 4, sizeof *k - offsetof(vc_look, page));
}
