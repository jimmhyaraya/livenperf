/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* fw_menu.c: fw-menu, the list of the other firmwares (LNP-HOST.txt "Other firmwares"). A firmware like any other for
 * lnp_linux.c (the screen, touch, a controller by lnp_vibe_ctl.h), in C and with no .wasm: it shows $LNP_FW_DIR, writes the id
 * chosen into $LNP_FW_RUN and ends; the service does the rest.
 *   turn DATA, A or the first knob, or tap a row; DATA pushed, ENTER, F6 or a second tap: it runs
 *   RETURN, HOME, F1 or the first row: LIVEnPERF     F3 twice: it is erased     F5: the sticks are read again (exit 75)
 * What the service has to say (one that stopped, what was copied) comes in $LNP_FW_SAY, a line, once. */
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

#define MAX 1024                                       /* (64 MB of them at most: firmware.sh) */
#define ROWS 6
static struct { char id[32]; int kb; } fw[MAX];       /* [0]: LIVEnPERF */
static int n = 1, sel, top, over;                     /* over: 1 chosen, its last picture still to come; 2 that one drawn */
static int code, ask;                                  /* how it ends; F3 asked */
static char say[72];                                   /* the line under the list */
static int bad;                                        /* it is a warning */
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
static void name(char *o, int i)
{
    int k;
    strcpy(o, fw[i].id);
    for (k = 0; o[k]; k++)
        o[k] = o[k] >= 'a' && o[k] <= 'z' ? (char)(o[k] - 32) : o[k];
}
static void end(int c) { over = 1, code = c; }         /* (after one more picture: it stays on the screen meanwhile) */
static void done(int run)
{
    const char *p = getenv("LNP_FW_RUN");
    FILE *f;
    if (over)
        return;
    if (run && (f = fopen(p ? p : "/run/livenperf.fw", "w"))) {
        fprintf(f, "%s\n", fw[run].id);
        fclose(f);
    }
    end(0);
}
static void said(void)
{
    const char *p = getenv("LNP_FW_SAY");
    FILE *f = p ? fopen(p, "r") : 0;
    if (!f)
        return;
    if (fgets(say, sizeof say, f))
        say[strcspn(say, "\r\n")] = 0;
    fclose(f);
    remove(p);
    bad = say[0] == '!';                               /* ("!": a warning) */
    memmove(say, say + bad, sizeof say - 1);
}
static void erase(void)
{
    const char *dir = getenv("LNP_FW_DIR");
    char p[1100], b[32];
    if (!sel)
        return;
    name(b, sel);
    if (!ask) {
        ask = bad = 1;
        snprintf(say, sizeof say, "DELETE AGAIN: ERASE %.31s", b);
        return;
    }
    ask = 0;
    snprintf(p, sizeof p, "%s/%s.wasm", dir ? dir : "/data/firmwares", fw[sel].id);
    bad = remove(p) != 0;
    snprintf(say, sizeof say, bad ? "NOT ERASED: %.31s" : "ERASED: %.31s", b);
    if (bad)
        return;
    memmove(fw + sel, fw + sel + 1, (size_t)(n - sel - 1) * sizeof fw[0]);
    n--, sel = sel >= n ? n - 1 : sel;
}
static void move(int d) { sel += d; sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel; }
void vibe_on_init(float sr)
{
    (void)sr;
    scan();
    said();
    sel = n > 1;
    vibe_label(VB_F1, "BACK"), vibe_label(VB_F3, "DELETE"), vibe_label(VB_F5, "USB"), vibe_label(VB_F6, "RUN");
}
void vibe_on_event(const vibe_event *e)
{
    int del = (e->type == VIBE_EV_BUTTON && e->id == VB_F3) ||
              (e->type == VIBE_EV_TOUCH && VIBE_TOUCH_Y(e) >= 282 && VIBE_TOUCH_X(e) / 80 == 2);
    if (over)
        return;
    if (ask && !del && (e->type == VIBE_EV_ENCODER || (e->type == VIBE_EV_BUTTON && e->down) ||
                        (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN)))
        ask = 0, say[0] = 0;                           /* (anything else is a no) */
    if (e->type == VIBE_EV_ENCODER && (e->id == VE_DATA || e->id == VE_A || e->id == VE_1)) {
        int d;
        turn += e->value, d = (int)turn, turn -= (float)d;
        move(d);
    } else if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN) {
        int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e), r = (y - 44) / 34 + top;
        if (y >= 282)
            x < 80 ? done(0) : x >= 400 ? (sel ? done(sel) : (void)0) : x >= 320 ? end(75) : del ? erase() : (void)0;
        else if (y >= 44 && r < n && r < top + ROWS) {
            if (r == sel)
                done(r);
            sel = r;
        }
    } else if (e->type == VIBE_EV_BUTTON && e->down) {
        switch (e->id) {
        case VB_F6: case VB_ENTER: case VB_DATA_PUSH: done(sel); break;
        case VB_F1: case VB_RETURN: case VB_HOME: done(0); break;
        case VB_F3: erase(); break;
        case VB_F5: end(75); break;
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
void vibe_on_draw(uint16_t *fb)
{
    static const char *const K[6] = { "BACK", "", "DELETE", "", "READ USB", "RUN" };
    const char *back = fw_host_ctlr() == 2 ? "TO COME BACK: HOLD MENU 1 S" : fw_host_ctlr() ? "TO COME BACK: HOLD HOME 1 S" : "TO COME BACK: HOLD THE TOP LEFT CORNER 2 S";
    char b[48];
    int i;
    (void)fb;
    vg_clear(0x000000);
    if (over) {                                        /* (compiling one for the first time takes its seconds) */
        if (code == 75)
            strcpy(b, "READING USB");
        else if (sel && getenv("LNP_FW_RUN") && !access(getenv("LNP_FW_RUN"), F_OK))
            strcpy(b, "OPENING "), name(b + 8, sel);
        else
            strcpy(b, "BACK TO LIVEnPERF");
        vg_text(b, 240, 120, vg_text_width(b, VG_BIG) < 460 ? VG_BIG : VG_MED, 0xFFFFFF, VG_CENTER);
        if (b[0] == 'O') {
            vg_text("THE FIRST TIME TAKES LONGER", 240, 160, VG_MED, 0xB0B0B0, VG_CENTER);
            vg_text(back, 240, 200, VG_MED, 0xFFC618, VG_CENTER);
        }
        if (over++ == 1)
            fw_host_stop(code);
        return;
    }
    vg_text("FIRMWARES", 16, 12, VG_BOLD, 0xFFC618, VG_LEFT);
    vg_text(back, 464, 11, VG_MED, 0xFFFFFF, VG_RIGHT);
    top = sel < top ? sel : sel >= top + ROWS ? sel - ROWS + 1 : top;
    for (i = top; i < n && i < top + ROWS; i++) {
        int y = 44 + (i - top) * 34, on = i == sel;
        if (on)
            vg_rect(0, y, 480, 33, 0xFFC618);
        if (i)
            name(b, i);
        else
            strcpy(b, "BACK TO LIVEnPERF");
        vg_text(b, 20, y + 6, VG_MED, on ? 0x000000 : 0xFFFFFF, VG_LEFT);
        if (!i)
            continue;
        vg_itoa(fw[i].kb, b), strcat(b, " KB");
        vg_text(b, 464, y + 8, VG_SMALL, on ? 0x000000 : 0x909090, VG_RIGHT);
    }
    if (n == 1) {
        vg_text("NONE YET. PUT .WASM OR .ZIP FILES IN A FOLDER NAMED", 240, 130, VG_SMALL, 0x909090, VG_CENTER);
        vg_text("\"FIRMWARES\" ON A USB STICK, THEN PRESS READ USB", 240, 152, VG_SMALL, 0x909090, VG_CENTER);
    }
    vg_text(say, 240, 257, VG_MED, bad ? 0xFF5040 : 0x40E060, VG_CENTER);
    for (i = 0; i < 6; i++)
        if (K[i][0]) {
            int off = !sel && (i == 2 || i == 5);      /* (no firmware chosen: nothing to run or erase) */
            vg_round(i * 80 + 3, 286, 74, 30, 4, off ? 0x101010 : 0x282828);
            vg_text(K[i], i * 80 + 40, 294, VG_SMALL, off ? 0x505050 : 0xFFFFFF, VG_CENTER);
        }
    if (sel)
        name(b, sel);
    else
        strcpy(b, "LIVEnPERF");
    vibe_link_page(b);
    vibe_led_button(VB_F1, 0xFFFFFF, 0.5f), vibe_led_button(VB_F5, 0xFFFFFF, 0.5f), vibe_led_button(VB_F3, 0xFFFFFF, sel ? 0.5f : 0.0f), vibe_led_button(VB_F6, 0xFFC618, sel ? 1.0f : 0.0f);
}

/* lnp_wasm.h, with no .wasm behind it */
void *vibe_wasm_leds(void), *vibe_wasm_labels(void), *vibe_wasm_link(void);
int fw_open(const char *path, const char *cache, int workers) { (void)path, (void)cache, (void)workers; return 0; }
const char *fw_why(void) { return ""; }
int fw_flows(void) { return 1; }
int fw_close(void) { return 0; }
void fw_look(vc_look *k)
{
    memcpy(k, vibe_wasm_leds(), offsetof(vc_look, label));
    memcpy(k->label, vibe_wasm_labels(), sizeof k->label);
    memcpy(k->page, (const char *)vibe_wasm_link() + 4, sizeof *k - offsetof(vc_look, page));
}
