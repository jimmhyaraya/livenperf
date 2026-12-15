/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE (VIBE FM SDK: the browser Playground, the VIBE FM plugin, the VIBE Box / a Linux host).
 * Copyright (C) 2026 jimmhy araya. Based on SLOOP (isod89) and Felucca (Leo Kuroshita, Hugelton Instruments), GPL-3.0.
 *
 * Version 0.1 (the "adapter" stage of /mnt/project-files/livenperf/vibe/plan-port-vibe-es.txt): the whole firmware
 * runs as the browser emulator runs it (web/emu/livenperf_web.c, included below: the simulated FM-1, its 1 MiB flash
 * in RAM, the main loop driven by the audio clock), and this file is the hardware contract on the VIBE side:
 *   - audio: the engine renders at 44.1 kHz (FS) and is resampled to the host's rate;
 *   - input: VIBE buttons / encoders as FM-1 labels / roles, MIDI as the FM-1's MIDI input, VIBE keys as FM-1 keys;
 *   - display: the FM-1's 240 x 240 picture at (0, 0), unscaled, and the VIBE's own panel beside / below it;
 *   - storage: the flash image as one file (vibe_store), written outside the audio.
 * Two flows (VIBE_PARALLEL_AUDIO): the audio flow owns the firmware (it runs the main loop between blocks, as the
 * emulator does); the event flow only queues; the draw flow only reads the picture. */
#include "../../../web/emu/livenperf_web.c"
#include "vibe.h"
#include "vibe_gfx.h"

VIBE_PARALLEL_AUDIO

void abort(void) { __builtin_trap(); }   /* (the harness's assert paths: never taken) */

/* ---- the event queue: event flow -> audio flow (one writer, one reader) ---- */
typedef struct { uint8_t kind, id; int16_t v; uint8_t m[3]; } vq_ev;
enum { VQ_BTN, VQ_ENC, VQ_KEY, VQ_MIDI };
#define VQ_N 256u
static vq_ev vq[VQ_N];
static volatile uint32_t vq_w, vq_r;
static void vq_put(uint8_t kind, uint8_t id, int16_t v, const uint8_t *m)
{
    uint32_t w = vq_w;
    if (w - vq_r >= VQ_N)
        return;                                  /* full: dropped (a burst of 256 events inside one block) */
    vq[w % VQ_N].kind = kind, vq[w % VQ_N].id = id, vq[w % VQ_N].v = v;
    if (m)
        vq[w % VQ_N].m[0] = m[0], vq[w % VQ_N].m[1] = m[1], vq[w % VQ_N].m[2] = m[2];
    __atomic_store_n(&vq_w, w + 1u, __ATOMIC_RELEASE);
}

/* ---- the control map (plan section 4; to be confirmed by Jim) ---- */
static int8_t vb_label(uint32_t vb)               /* VIBE button -> FM-1 label (B_*), -1 = none */
{
    switch (vb) {
    case VB_K1: return B_SCL;  case VB_K2: return B_ENV;  case VB_K3: return B_LFO;
    case VB_K4: return B_ARP;  case VB_K5: return B_FX;   case VB_K6: return B_SEQ;
    case VB_RETURN: return B_HOME; case VB_DATA_PUSH: return B_SAVE; case VB_ENTER: return B_SAVE;
    case VB_PLAY: return B_PLAY; case VB_STOP: return B_PLAY; case VB_REC: return B_REC;
    case VB_OCT_DOWN: return B_OCTDN; case VB_OCT_UP: return B_OCTUP;
    case VB_F5: return B_GLO; case VB_F6: return B_EDIT;
    default: return -1;
    }
}
static int8_t ve_role(uint32_t ve)                /* VIBE encoder -> FM-1 encoder role (EN_*), -1 = none */
{
    switch (ve) {
    case VE_1: return EN_K1; case VE_2: return EN_K2; case VE_3: return EN_K3; case VE_4: return EN_K4;
    case VE_A: return EN_SELECT; case VE_B: return EN_PRESET; case VE_DATA: return EN_ALGO;
    default: return -1;
    }
}

/* ---- the audio flow's state ---- */
static float v_sr = 48000.0f, v_step = 44100.0f / 48000.0f, v_pos;
static float v_hist_l[2], v_hist_r[2];            /* the last two 44.1 kHz samples, for the linear interpolation */
static uint32_t v_labels;                         /* FM-1 labels held */
static float v_enc_acc[NE];                       /* fractional detents, per role */
static volatile uint32_t v_flash_dirty_at, v_flash_writes;

static void vq_drain(void)
{
    while (vq_r != __atomic_load_n(&vq_w, __ATOMIC_ACQUIRE)) {
        vq_ev e = vq[vq_r % VQ_N];
        if (e.kind == VQ_BTN) {
            if (e.v)
                v_labels |= 1u << e.id;
            else
                v_labels &= ~(1u << e.id);
            web_buttons(v_labels);
        } else if (e.kind == VQ_ENC) {
            int32_t n;
            v_enc_acc[e.id] += (float)e.v / 256.0f;
            n = (int32_t)v_enc_acc[e.id];
            if (n) {
                v_enc_acc[e.id] -= (float)n;
                web_enc(e.id, n);
            }
        } else if (e.kind == VQ_KEY) {
            if (e.v)
                fm1_in.notes |= 1u << e.id;
            else
                fm1_in.notes &= ~(1u << e.id);
        } else if (e.kind == VQ_MIDI) {
            web_midi(e.m[0], e.m[1], e.m[2]);
        }
        __atomic_store_n(&vq_r, vq_r + 1u, __ATOMIC_RELEASE);
    }
}

/* ---- the four functions ---- */
static uint8_t v_saved[sizeof nor];               /* the image as last written to the store (the draw flow's) */

void vibe_on_init(float sample_rate)
{
    int n;
    v_sr = sample_rate > 8000.0f ? sample_rate : 48000.0f;
    v_step = (float)FS / v_sr;
    n = vibe_store_read("flash.bin", nor, (int)sizeof nor);
    if (n != (int)sizeof nor)
        web_nor_erase();                          /* a first start: an empty flash (the unit's GUIDE / MY ATUN) */
    memcpy(v_saved, nor, sizeof nor);
    web_boot();
    v_flash_writes = web_flash_writes_count();
    vibe_log("LIVEnPERF VIBE started");
}

void vibe_on_event(const vibe_event *e)
{
    if (e->type == VIBE_EV_BUTTON) {
        int8_t b = vb_label((uint32_t)e->id);
        if (b >= 0)
            vq_put(VQ_BTN, (uint8_t)b, (int16_t)(e->down ? 1 : 0), 0);
    } else if (e->type == VIBE_EV_ENCODER) {
        int8_t r = ve_role((uint32_t)e->id);
        if (r >= 0) {
            float v = e->value * 256.0f;
            vq_put(VQ_ENC, (uint8_t)r, (int16_t)(v > 32767.0f ? 32767 : v < -32767.0f ? -32767 : v), 0);
        }
    } else if (e->type == VIBE_EV_KEY) {
        int32_t k = (int32_t)e->id + 7;           /* VIBE key 0 = C; FM-1 key 0 = F3: C3 is its key 7 */
        if (k >= 0 && k < 27)
            vq_put(VQ_KEY, (uint8_t)k, (int16_t)(e->down ? 1 : 0), 0);
    } else if (e->type == VIBE_EV_MIDI) {
        vq_put(VQ_MIDI, 0, 0, e->midi);
    } else if (e->type == VIBE_EV_SAVE) {
        if (memcmp(v_saved, nor, sizeof nor)) {
            memcpy(v_saved, nor, sizeof nor);
            vibe_store_write("flash.bin", v_saved, (int)sizeof v_saved);
        }
    }
}

void vibe_on_audio(const float *in, float *ol, float *or_, int frames)
{
    int i;
    (void)in;
    vq_drain();
    for (i = 0; i < frames; i++) {
        float f;
        while (v_pos >= 1.0f) {                   /* the next 44.1 kHz sample */
            web_render(1);
            v_hist_l[0] = v_hist_l[1], v_hist_r[0] = v_hist_r[1];
            v_hist_l[1] = out_l[0], v_hist_r[1] = out_r[0];
            v_pos -= 1.0f;
        }
        f = v_pos;
        ol[i] = v_hist_l[0] + (v_hist_l[1] - v_hist_l[0]) * f;
        or_[i] = v_hist_r[0] + (v_hist_r[1] - v_hist_r[0]) * f;
        v_pos += v_step;
    }
}

/* ---- the display ---- */
#define V_BG 0x000000
#define V_AMBER 0xF2A33A
#define V_DIM 0x6A5A40
void vibe_on_draw(uint16_t *fb)
{
    uint32_t x, y, w;
    char buf[24];
    vg_clear(V_BG);
    for (y = 0; y < 240u; y++)                    /* the FM-1's picture, unscaled (its pixels are byte-swapped) */
        for (x = 0; x < 240u; x++) {
            uint16_t p = screen[y * 240u + x];
            fb[y * VIBE_SCREEN_W + x] = (uint16_t)(p << 8 | p >> 8);
        }
    vg_text("LIVEnPERF", 360, 12, VG_MED, V_AMBER, VG_CENTER);
    vg_text("VIBE 0.1", 360, 40, VG_SMALL, V_DIM, VG_CENTER);
    vg_text(vg_itoa((int)bpm_div(), buf), 360, 90, VG_HUGE, V_AMBER, VG_CENTER);
    vg_text("BPM", 360, 160, VG_SMALL, V_DIM, VG_CENTER);
    vg_text(lnp_show ? "SHOW" : "REHEARSAL", 120, 252, VG_MED, lnp_show ? 0xE0664A : V_DIM, VG_CENTER);
    /* the soft keys' captions (y 282-320, six fields of 80 px: the host makes them F1-F6) */
    {
        static const char *const CAP[6] = {"", "", "", "", "GLO", "EDIT"};
        for (x = 0; x < 6u; x++)
            vg_text(CAP[x], 40 + 80 * (int)x, 292, VG_SMALL, V_AMBER, VG_CENTER);
    }
    /* the flash: a store write a moment after the last change, never from the audio */
    w = web_flash_writes_count();
    if (w != v_flash_writes) {
        v_flash_writes = w;
        v_flash_dirty_at = vibe_frames() ? (uint32_t)vibe_frames() : 1u;
    } else if (v_flash_dirty_at && (uint32_t)vibe_frames() - v_flash_dirty_at > (uint32_t)(v_sr * 2.0f)) {
        v_flash_dirty_at = 0;
        if (memcmp(v_saved, nor, sizeof nor)) {
            memcpy(v_saved, nor, sizeof nor);
            vibe_store_write("flash.bin", v_saved, (int)sizeof v_saved);
        }
    }
}
