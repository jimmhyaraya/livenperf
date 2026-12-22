/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * LIVEnPERF Yei Edition for the VIBE FM SDK: the SMK-37's firmware (web/emu-yei/yei_web.c: its sources and a simulated
 * keyboard round them) behind the SDK's four functions, with screens of its own for the 480 x 320 display (v_ui.c).
 * One file for every host of the SDK. Nothing of the SMK-37's firmware changes for it.
 *   - two flows (VIBE_PARALLEL_AUDIO): vibe_on_audio is the keyboard's audio interrupt and its clock, 44.1 kHz -> the
 *     host's rate; its main loop (inputs, settings, saving) runs in the control flow, from every event and every draw.
 *     On the keyboard the interrupt never runs beside the main loop; one short lock keeps that here (V_ENTER): held for
 *     a block by the audio, for one step of the main loop by the control flow, never for a drawing or a file;
 *   - the preset store, the settings and the last sound live in FL_DATA of the simulated flash, kept 4 KB a file. */
#define YEI_HOST_LOOP 1
#define EXPORT(n) static
#include "../../../web/emu-yei/yei_web.c"
#include "../../../firmware/src/uac_fir.h"
#include "vibe.h"
#include "vibe_gfx.h"

VIBE_PARALLEL_AUDIO

/* ---- the lock ---- */
static int v_lock;                                 /* 0 free, 1 held */
static void v_take(void)
{
    while (__atomic_exchange_n(&v_lock, 1, __ATOMIC_ACQUIRE))
        while (__atomic_load_n(&v_lock, __ATOMIC_RELAXED))
            ;
}
static void v_give(void) { __atomic_store_n(&v_lock, 0, __ATOMIC_RELEASE); }
/* the control flow's: the SDK sends an event from inside another (FOCUS), only the outermost takes it */
static uint32_t v_depth;
#define V_ENTER() do { if (!v_depth++) v_take(); } while (0)
#define V_LEAVE() do { if (!--v_depth) v_give(); } while (0)

/* ---- MIDI: control flow -> audio flow (under the lock on both sides) ----
 * The keyboard's own ring takes a USB packet's worth; a DAW's panic is 2048 note-offs at once */
#define V_MQ 4096u
static uint8_t v_mq[V_MQ][3];
static uint32_t v_mq_w, v_mq_r;
static void v_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st < 0x80u || st >= 0xF0u)
        return;
    if (v_mq_w - v_mq_r >= V_MQ) {                 /* (never seen: everything let go rather than a note left on) */
        v_mq_r = v_mq_w;
        panic_req = (1u << NTRK) - 1u;
    }
    v_mq[v_mq_w % V_MQ][0] = (uint8_t)st, v_mq[v_mq_w % V_MQ][1] = (uint8_t)d1, v_mq[v_mq_w % V_MQ][2] = (uint8_t)d2;
    v_mq_w++;
}
static void v_midi_go(void)
{
    while (v_mq_r != v_mq_w && MQ - (mi_w - mi_r) > 8u) {
        const uint8_t *m = v_mq[v_mq_r++ % V_MQ];
        web_midi(m[0], m[1], m[2]);
    }
}

/* ---- what is kept ---- */
#define V_SEC 4096u
#define V_NSEC ((FL_DATA_HI - FL_DATA_LO) / V_SEC)
static uint8_t v_kept[V_NSEC * V_SEC];             /* the flash as the host has it */
static uint32_t v_wr_seen, v_due;                  /* the flash writes counted at the last look; when to save them (ms | 1), 0 none */
static void v_file(uint32_t i, char *n)            /* "data-07.bin" */
{
    str_cpy(n, "data-00.bin", 12);
    n[5] = (char)('0' + i / 10u), n[6] = (char)('0' + i % 10u);
}
static void v_store_load(void)
{
    uint32_t i;
    char n[12];
    memset(nor, 0xFF, sizeof nor);
    for (i = 0; i < V_NSEC; i++) {
        v_file(i, n);
        if (vibe_store_size(n) == (int)V_SEC)
            vibe_store_read(n, nor + FL_DATA_LO + i * V_SEC, (int)V_SEC);
    }
    memcpy(v_kept, nor + FL_DATA_LO, sizeof v_kept);
}
static void v_store_save(void)                     /* the sectors that changed (never from the audio) */
{
    uint32_t i;
    char n[12];
    for (i = 0; i < V_NSEC; i++) {
        const uint8_t *s = nor + FL_DATA_LO + i * V_SEC;
        if (!memcmp(s, v_kept + i * V_SEC, V_SEC))
            continue;
        v_file(i, n);
        if (vibe_store_write(n, s, (int)V_SEC) == 0)
            memcpy(v_kept + i * V_SEC, s, V_SEC);
        else
            v_due = (fm1_ms + 5000u) | 1u;         /* (not taken: again in 5 s) */
    }
}
static void v_store_poll(void)                     /* each frame: half a second after the last write */
{
    if (web_flash_writes != v_wr_seen) {
        v_wr_seen = web_flash_writes;
        v_due = (fm1_ms + 500u) | 1u;
    }
    if (v_due && (int32_t)(fm1_ms - v_due) >= 0) {
        v_due = 0;
        v_store_save();
    }
}
/* VIBE_EV_SAVE (a DAW keeps its project): the sound with its edits not saved yet, over the preset it came from */
#define V_SES_MAGIC 0x31534559u
typedef struct { uint32_t magic, np, cur; int32_t master; int16_t p[P_COUNT], g[G_COUNT]; } v_session;
static void v_session_save(void)
{
    static v_session s;
    uint32_t i;
    s.magic = V_SES_MAGIC, s.np = P_COUNT, s.cur = jr_cur(TSEL), s.master = smk_master;
    for (i = 0; i < P_COUNT; i++)
        s.p[i] = TSEL->p[i];
    for (i = 0; i < G_COUNT; i++)
        s.g[i] = song.g[i];
    vibe_store_write("session.bin", &s, (int)sizeof s);
}
static void v_session_load(void)                   /* once: the next power-on goes by the store again, as the keyboard does */
{
    static v_session s;
    uint32_t i, e = 0;
    if (vibe_store_read("session.bin", &s, (int)sizeof s) != (int)sizeof s || s.magic != V_SES_MAGIC || s.np != P_COUNT)
        return;
    vibe_store_delete("session.bin");
    if (s.cur >= YEI_NPRESET || (jr_cur(TSEL) != s.cur && !jr_load_q(s.cur, 1)))
        return;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = track_desc(TSEL, i);
        int32_t v = clamp(s.p[i], d->min, d->max);
        if (v != TSEL->p[i])
            TSEL->p[i] = (int16_t)v, e = 1;
    }
    song.g[G_BPM] = (int16_t)clamp(s.g[G_BPM], GP[G_BPM].min, GP[G_BPM].max);
    song.g[G_RTYPE] = s.g[G_RTYPE], song.g[G_RSIZE] = s.g[G_RSIZE], song.g[G_RDAMP] = s.g[G_RDAMP];
    song.g[G_JDTYPE] = s.g[G_JDTYPE], song.g[G_JDTIME] = s.g[G_JDTIME], song.g[G_TUNE] = s.g[G_TUNE];
    smk_master = clamp(s.master, 0, 1023);
    if (e)
        jr_mark_edit(TSEL);
}

/* ---- the sound ---- */
static float v_sr = 48000.0f, v_step, v_pos = 1.0f, v_hl[2], v_hr[2];
/* 44.1 -> 48 kHz: the USB audio input's polyphase FIR 160 / 147 (uac_fir.h, usb.c), in float */
#define V_RH 32u                                   /* the input's history, written twice: a window never wraps */
_Static_assert(UAC_FIR_N <= V_RH, "the FIR's window fits the history");
static float v_rl[2u * V_RH], v_rr[2u * V_RH], v_fc[UAC_FIR_L][UAC_FIR_N];
static uint32_t v_rh, v_ph = UAC_FIR_L;
static void v_fir_init(void)
{
    uint32_t p, j;
    for (p = 0; p < UAC_FIR_L; p++)
        for (j = 0; j < UAC_FIR_N; j++)
            v_fc[p][j] = (float)(p < UAC_FIR_L / 2u ? UAC_FIR[p][j] : UAC_FIR[UAC_FIR_L - 1u - p][UAC_FIR_N - 1u - j]) *
                         (1.0f / 1073741824.0f);
}
static void v_fir_out(float *l, float *r)
{
    const float *c, *xl, *xr;
    float al = 0.0f, ar = 0.0f;
    uint32_t j, s;
    while (v_ph >= UAC_FIR_L) {
        v_ph -= UAC_FIR_L;
        s = v_rh++ & (V_RH - 1u);
        web_render(1);
        v_rl[s] = v_rl[s + V_RH] = out_l[0];
        v_rr[s] = v_rr[s + V_RH] = out_r[0];
    }
    s = (v_rh - UAC_FIR_N) & (V_RH - 1u);          /* oldest .. newest */
    c = v_fc[v_ph], xl = &v_rl[s], xr = &v_rr[s];
    for (j = 0; j < UAC_FIR_N; j++)
        al += c[j] * xl[j], ar += c[j] * xr[j];
    *l = al, *r = ar;
    v_ph += UAC_FIR_M;
}
void vibe_on_audio(const float *in, float *ol, float *or_, int frames)
{
    int i;
    (void)in;
    v_take();
    v_midi_go();
    if (v_sr == 48000.0f) {
        for (i = 0; i < frames; i++)
            v_fir_out(&ol[i], &or_[i]);
    } else if (v_sr == (float)FS) {
        web_render((uint32_t)frames);
        for (i = 0; i < frames; i++)
            ol[i] = out_l[i], or_[i] = out_r[i];
    } else {
        for (i = 0; i < frames; i++) {             /* any other rate: linear */
            while (v_pos >= 1.0f) {
                web_render(1);
                v_hl[0] = v_hl[1], v_hr[0] = v_hr[1];
                v_hl[1] = out_l[0], v_hr[1] = out_r[0];
                v_pos -= 1.0f;
            }
            ol[i] = v_hl[0] + (v_hl[1] - v_hl[0]) * v_pos;
            or_[i] = v_hr[0] + (v_hr[1] - v_hr[0]) * v_pos;
            v_pos += v_step;
        }
    }
    v_give();
}

static uint8_t v_trawun;                           /* the host is LIVEnPERF's own (lnp-host.caps): a Launchkey's knobs */
#include "v_ui.c"

void vibe_on_init(float sample_rate)
{
    int first;
    char caps[16];
    v_sr = sample_rate > 8000.0f ? sample_rate : 48000.0f;
    v_step = (float)FS / v_sr;
    v_fir_init();
    v_store_load();
    first = vibe_store_size("data-00.bin") < 0 && vibe_store_size("started") < 0;
    v_trawun = vibe_store_read("lnp-host.caps", caps, sizeof caps) > 0;   /* (it answers a read, not a size) */
    web_boot();
    if (first || mch_get(1) != MCH_OFF) {          /* one instrument: it hears every MIDI channel until told otherwise */
        uint32_t i;
        if (first)                                 /* (the box has its own VOLUME after this one: this one at its top) */
            mch_set(0, MCH_OMNI), smk_master = 1023;
        for (i = 1; i < NTRK; i++)
            mch_set(i, MCH_OFF);
        midi_route = MIDI_ROUTE_AGAIN;
        vibe_store_write("started", "1", 1);
    }
    v_session_load();
    v_wr_seen = web_flash_writes, v_due = web_flash_writes ? 1u : 0u;
    v_ui_init();
}
