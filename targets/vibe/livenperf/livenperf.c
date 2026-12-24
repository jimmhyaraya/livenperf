/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE (VIBE FM SDK: the browser Playground, the VIBE FM plugin, the VIBE Box / a Linux host).
 * Copyright (C) 2026 jimmhy araya. Based on SLOOP (isod89) and Felucca (Leo Kuroshita, Hugelton Instruments), GPL-3.0.
 *
 * Version 0.1 (the "adapter" stage of /mnt/project-files/livenperf/vibe/plan-port-vibe-es.txt): the whole firmware
 * runs as the browser emulator runs it (targets/host/lnp_host.c, as the emulator's web/emu/livenperf_web.c; included below: the simulated FM-1, its 1 MiB flash
 * in RAM, the main loop driven by the audio clock), and this file is the hardware contract on the VIBE side:
 *   - audio: the engine renders at 44.1 kHz (FS) and is resampled to the host's rate;
 *   - input: VIBE buttons / encoders as FM-1 labels / roles, MIDI as the FM-1's MIDI input, VIBE keys as FM-1 keys;
 *   - display: the FM-1's 240 x 240 picture at (0, 0), unscaled, and the VIBE's own panel beside / below it;
 *   - storage: the flash image as one file (vibe_store), written outside the audio.
 * Two flows (VIBE_PARALLEL_AUDIO): the audio flow owns the firmware (it runs the main loop between blocks, as the
 * emulator does); the event flow only queues; the draw flow only reads the picture. */
#ifndef V_UI_FLOW
#define V_UI_FLOW 1                     /* 1: the FM-1's main loop (inputs, UI, saving) in the control flow, the audio flow
                                         * renders only, as the FM-1's audio ISR; 0: all in the audio flow (0.1) */
#endif
#if V_UI_FLOW
#define WEB_UI_EXTERN
#endif
#ifndef LNP_VERSION
#define LNP_VERSION "2.3"             /* (INFO, the splash: the VIBE port's own; a release passes -DLNP_VERSION) */
#endif
#ifndef LNP_V21
#define LNP_V21 1                 /* (2.1, Jim 2026-12-18: presets first) PRESET, BANK, BANK LIST on the port's screens (the core 2.1, a6de79f) */
#endif
#ifndef LNP_V22
#define LNP_V22 1                 /* (2.2, Jim 2026-12-18) STAGE read at 1 m (UX ux/lectura-1m 15), four lists */
#endif
#ifndef LNP_V23
#define LNP_V23 1                 /* (2.3, the core claude/v23) the drums: GROOVE loads, OFF / KEYS, four pages, a kit TUNED */
#endif
#if LNP_V23 && !defined(LNP_TCH_HIDE)
#define LNP_TCH_HIDE 1            /* (2.3, QA V23-02) GLO > PLAYER CH hidden with MULTI OFF, as the FM-1's; v_glo.c titles by
                                   * lnp_glo_idx */
#endif
#if LNP_V21
#define VT(old, new) new          /* (2.1) the port's words: SOUND > PRESET, SONG > BANK, SETLIST > BANK LIST */
#else
#define VT(old, new) old
#endif
#define LNP_AT 1                  /* (2.0-A) a MIDI keyboard's pressure (channel or poly) plays the sound's AFTERTOUCH */
#define LNP_PADS 1                /* (2.0) the pads' four modes (lnp_pads.c), the VIBE's 4 x 4 */
#define LNP_FADERS 1              /* (2.0) a device's faders: GLO > FADERS */
#define LNP_GH_ALL 1              /* (2.0) a help line for every GLO knob (lnp_glo_help): the VIBE draws one under each row */
#define LNP_NO_BATT 1             /* (2.0) no battery nor USB in the FM-1 picture's header: not a VIBE's (UX Expert) */
static void v_col_hook(unsigned int c, const char *lb, const char *val, const char *un, unsigned int vc);   /* (v_glo.c) */
#define LNP_COL_HOOK(c, lb, val, un, vc) v_col_hook((c), (lb), (val), (un), (vc))   /* (the core's columns, for GLO) */
#define LNP_PANEL_SHORT 0         /* (2.7) the synths' panels with their long names (v_page.c vp_panel) */
#define LNP_BOARD_ID 2            /* INFO's board byte: the editor reads BK_GET in 192 B pieces (frames <= 256 B) */
#define RING_PUBLISH() __atomic_thread_fence(__ATOMIC_RELEASE)   /* (A3) the two flows may run on two cores (Orange Pi) */
#define LNP_VIEW 1                      /* (2.0-A A5) the page model, lnp_view (firmware/src/lnp_view.h) */
#define LNP_GD_FM1 0                    /* (the FM-1's welcome GUIDE names FM-1 buttons: not on VIBE) */
#define LNP_MT 1                        /* (2.0, lnp_mt.h) the audio and control flows may run in parallel: one lock */
/* (Auditor 2 M9) the core's MIDI out (usb.c midi_out_event: notes, CC, clock, START / STOP) to the VIBE's MIDI out,
 * from the audio flow as the core makes it; with a core that has no LNP_MIDI_OUT_HOOK nothing goes (as before) */
int vibe_midi_send(unsigned char st, unsigned char d1, unsigned char d2);
static void v_mout(unsigned int p)
{
    unsigned int cin = p & 15u, st = (p >> 8) & 0xFFu;
    if ((cin >= 8u && cin <= 0xEu) || (cin == 0xFu && st >= 0xF8u))
        vibe_midi_send((unsigned char)st, (unsigned char)((p >> 16) & 127u), (unsigned char)((p >> 24) & 127u));
}
#define LNP_MIDI_OUT_HOOK(p) v_mout(p)
/* (2.4, as the FM-1's audio.c AUDIO_REST) an automatic write not before no voice has sounded for 3 s: not in a rest between
 * notes, that touch no control when they come by MIDI (v_loop looks for them, each frame) */
#define V_REST 3000u
static int v_rested(void);
#define AUDIO_OUT_QUIET() v_rested()
#include "../../host/lnp_host.c"
#include "lnp_mt.h"
static uint32_t v_voice_ms;                        /* a voice last seen sounding */
static int v_rested(void)
{
    return fm1_ms - v_voice_ms >= V_REST;
}
/* the control flow's lock: the SDK sends events from inside an event (FOCUS' stand-ins, vf_event; a note from a key),
 * and LNP_MT_LOCK is not reentrant: only the outermost step takes it (one control flow: a plain depth count) */
static uint32_t v_mt_depth;
#define V_MT_ENTER() do { if (!v_mt_depth++) LNP_MT_LOCK(); } while (0)
#define V_MT_LEAVE() do { if (!--v_mt_depth) LNP_MT_UNLOCK(); } while (0)
#include "vibe.h"
#include "vibe_gfx.h"
#include "vibe_splash.h"
#include "../../i18n/lnp_i18n.c"                   /* (i18n) the screen's languages: LNP_LANG 2, all of them */

static int vg_event(const vibe_event *e);   /* (v_glo.c) */

VIBE_PARALLEL_AUDIO

void abort(void) { __builtin_trap(); }   /* (the harness's assert paths: never taken) */

/* ---- the event queue: event flow -> audio flow (one writer, one reader) ---- */
typedef struct { uint8_t kind, id; int16_t v; uint8_t m[3]; } vq_ev;
enum { VQ_BTN, VQ_ENC, VQ_KEY, VQ_MIDI, VQ_TAP, VQ_PARAM, VQ_PAD };
static int vo_on(void);                            /* (v_sounds.c: PUT ON) */
static int vk_on(void);                            /* (v_name.c: a name under edit) */
static uint8_t v_trl;                              /* the controller heard is one that a host translates (HELLO's model 3) */
static int v_left_on(void);                        /* ... now: its knobs are v_left's */
static int vw_list_on(void);                       /* (v_show.c: SHOW's SETLIST) */
static int16_t vw_lscroll;   /* VQ_TAP: press, released v ms later */
#define VQ_N 4096u                                 /* (QA L1) a DAW's panic sends up to 2048 note-offs at once */
static vq_ev vq[VQ_N];
static volatile uint32_t vq_w, vq_r;
/* (QA L1) a note-off never lost: one that finds the queue full waits here, as a bit (channel x 128 + note), and the
 * audio flow sends it once the queue before it is applied; a note-on for that note meanwhile is dropped (it would
 * sound before its own earlier note's end) */
static volatile uint32_t vq_off[16u * 128u / 32u];
static volatile uint32_t vq_off_any;
static void v_apply(vq_ev e);
static void vq_put(uint8_t kind, uint8_t id, int16_t v, const uint8_t *m)
{
#if V_UI_FLOW
    if (kind != VQ_MIDI) {                       /* the main loop's inputs: applied here, in the control flow */
        vq_ev e;
        e.kind = kind, e.id = id, e.v = v, e.m[0] = e.m[1] = e.m[2] = 0;
        v_apply(e);
        return;
    }
#endif
    uint32_t w = vq_w;
    if (kind == VQ_MIDI && m && (m[0] & 0xE0u) == 0x80u) {    /* a note on / off: the pending note-off rule (QA L1) */
        uint32_t k = (uint32_t)(m[0] & 15u) << 7 | (m[1] & 127u);
        int off = (m[0] & 0xF0u) == 0x80u || !m[2];
        if (off && w - __atomic_load_n(&vq_r, __ATOMIC_ACQUIRE) >= VQ_N) {
            __atomic_fetch_or(&vq_off[k >> 5], 1u << (k & 31u), __ATOMIC_RELEASE);
            __atomic_store_n(&vq_off_any, 1u, __ATOMIC_RELEASE);
            return;
        }
        if (!off && (__atomic_load_n(&vq_off[k >> 5], __ATOMIC_ACQUIRE) >> (k & 31u) & 1u))
            return;                              /* its earlier note's end still waits: this one is lost, not stuck */
    }
    if (w - __atomic_load_n(&vq_r, __ATOMIC_ACQUIRE) >= VQ_N)
        return;                                  /* full: dropped (a burst of 4096 events inside one block; never a note-off) */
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
    case VB_PLAY: return B_PLAY; case VB_REC: return B_REC;   /* (STOP: v_event, only while playing) */
    case VB_OCT_DOWN: return B_OCTDN; case VB_OCT_UP: return B_OCTUP;
    default: return -1;
    }
}
#ifndef V_LIST_SWAP
#define V_LIST_SWAP 0                              /* (2.1) 1: swap A/B on the lists here (core before a886ffd); 0: the core swaps them (lnp_lists_wheel) */
#endif
#if LNP_V21
static uint8_t v_view;                             /* (below: the native view drawn last) */
static int v_in_lists(void)                        /* (2.1) PRESETS, BANKS, BANK LIST: the level of the lists */
{
    const page_t *pg = cur_page();
    return !lnp_stage && !ui.home && !ui.menu && pg->fam == FAM_SAVE &&
           (pg->graph == GR_BROWSE || pg->graph == GR_LLIB || pg->graph == GR_LSET ||
            (pg->graph == GR_LSND && lnp_level(pg) == 1u));   /* (2.2: BANK PRESETS, the first list) */
}
static void v_list_msg(void)                       /* (2.1, UX: a message of one list not left on another) */
{
    static uint32_t last = 0xFFFFFFFFu;
    uint32_t now = (uint32_t)v_view << 16 | (lnp_stage ? 0xFEu : (uint32_t)ui.page);
    if (last != 0xFFFFFFFFu && last != now && (v_in_lists() || lnp_show) &&   /* (UX: in SHOW too, STAGE and the lists) */
        !(lnp_msg_once && str_eq(ui.msg, lnp_msg_once)))   /* (UX 2.5: PUT IN BANK left, "NOT PUT IN BANK": the core's to end) */
        ui.msg_t = 0, ui.msg[0] = 0, ui.force = 1;
    last = now;
}
#endif
static int8_t ve_role(uint32_t ve)                /* VIBE encoder -> FM-1 encoder role (EN_*), -1 = none */
{
    switch (ve) {
    case VE_1: return EN_K1; case VE_2: return EN_K2; case VE_3: return EN_K3; case VE_4: return EN_K4;
#if LNP_V21 && V_LIST_SWAP                         /* (2.1, the coordinator 2026-12-18 14:42, UX: in the lists B, the
                                                    * presets' wheel, walks the rows, A the tabs: the core's roles crossed) */
    case VE_A: return v_in_lists() ? EN_SELECT : EN_PRESET;
    case VE_B: return v_in_lists() ? EN_PRESET : EN_SELECT;
#else
    /* (2.7) SHOW: the core's PRESETS is the preset's volume and its SELECT the presets; here B is the preset in both
     * modes (a knob keeps its use, Jim 2026-12-21; the Launchkey's second too, v_left) and A, SHOW's spare one, the volume */
    case VE_A: return lnp_show ? EN_SELECT : EN_PRESET; case VE_B: return lnp_show ? EN_PRESET : EN_SELECT;
#endif
    case VE_DATA: return EN_ALGO;                   /* (Jim 2026-12-15: levels left, pages right, as the SMK) */
    default: return -1;
    }
}

/* ---- the audio flow's state ---- */
static float v_sr = 48000.0f, v_step = 44100.0f / 48000.0f, v_pos;
static float v_hist_l[2], v_hist_r[2];            /* the last two 44.1 kHz samples, for the linear interpolation */
static uint32_t v_labels;                         /* FM-1 labels held */
static float v_enc_acc[NE];                       /* fractional detents, per role */
static volatile uint32_t v_flash_dirty_at, v_flash_writes;
static uint32_t v_img_at;                          /* the image last given to the store (vibe_frames) */
static uint32_t v_rel_label[NB];                  /* a tap's release time (fm1_ms), 0 none */
static void v_rel_poll(void)
{
    uint32_t b, ch = 0;
    for (b = 0; b < NB; b++)
        if (v_rel_label[b] && (int32_t)(fm1_ms - v_rel_label[b]) >= 0)
            v_rel_label[b] = 0, v_labels &= ~(1u << b), ch = 1;
    if (ch)
        web_buttons(v_labels);
}

/* (2.5, QA) the VIBE's own pads as the GRID's steps, as lnp_seq.c lnp_ctlh_pad has a controller's: a bounce is no second
 * change (lnp_bounce), and a hit in the very block of the last one's release is one more (keyboard_block compares levels,
 * once a block: v_again, below, lets the key go first; the core's lnp_ctlh_hit is the audio flow's, this one the control
 * flow's). k: the key of pad n, v: 0 let go. 0: a bounce, not to be played */
static volatile uint32_t v_again_keys;
static int v_grid_hit(uint32_t n, uint32_t k, uint32_t v)
{
    static lnp_bnc_t bn[16];
    if (!v)
        bn[n].off = fm1_ms | 1u;
    else if (kb_grid && lnp_bounce(&bn[n], v))
        return 0;
    else if (kb_grid)                              /* (before the key goes down: a block in between finds it up) */
        __atomic_fetch_or(&v_again_keys, 1u << k, __ATOMIC_RELEASE);
    return 1;
}
static void v_again(void)                          /* the audio flow, before its blocks: a step key hit again, let go first */
{
    uint32_t m = __atomic_exchange_n(&v_again_keys, 0u, __ATOMIC_ACQUIRE) & kb_prev, k;
    for (k = 0; m; k++, m >>= 1)
        if ((m & 1u) && kb_kind[k] == KS_UI)
            key_up(k), kb_prev &= ~(1u << k);
}

static void v_apply(vq_ev e)
{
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
        } else if (e.kind == VQ_PAD) {             /* (2.0) a pad: its mode's, else the white key it stands for (2.5: */
            static uint8_t pk[16];                 /* on the GRID in reading order, the top row steps 1-8, as its lights */
            uint32_t n = e.id & 15u;               /* and lnp_seq.c lnp_ctlh_pad); pk: the key it pressed + 1, let go */
            if (e.v) {                             /* the same, whatever the page is by then */
                if (!lnp_pad_in(e.id, (uint32_t)e.v)) {
                    uint32_t k = LNP_PAD_WHITE[(kb_grid ? n ^ 8u : n) & 15u];
                    if (k < 27u && v_grid_hit(n, k, (uint32_t)e.v))
                        fm1_in.notes |= 1u << k, pk[n] = (uint8_t)(k + 1u);
                }
            } else {
                (void)lnp_pad_in(e.id, 0);
                (void)v_grid_hit(n, 0, 0);
                if (pk[n])
                    fm1_in.notes &= ~(1u << (pk[n] - 1u)), pk[n] = 0;
            }
        } else if (e.kind == VQ_MIDI) {
            web_midi(e.m[0], e.m[1], e.m[2]);
        } else if (e.kind == VQ_TAP) {
            v_labels |= 1u << e.id;
            v_rel_label[e.id] = fm1_ms + (uint32_t)e.v;
            web_buttons(v_labels);
        } else if (e.kind == VQ_PARAM && e.id == 0) {
            song.g[G_BPM] = (int16_t)clamp(e.v, GP[G_BPM].min, GP[G_BPM].max);
            lnp_gen++;
        }
}
/* (QA L1) the core's own MIDI ring (usb.c, MQ = 64) is read once a block: a burst fed into it at once overflows it,
 * and a lost note ends every held note (seq.c, midi_in_lost). So a block feeds it at most what fits, keeping room
 * (the clock, the SMK's own); the rest waits in the queue for the next block (2.7 ms: ~20 000 messages a second) */
#define VQ_ROOM 8u
static int vq_fits(void) { return MQ - (mi_w - mi_r) > VQ_ROOM; }
static void vq_drain(void)                         /* the audio flow: MIDI (and, with V_UI_FLOW 0, everything) */
{
    uint32_t i;
    while (vq_r != __atomic_load_n(&vq_w, __ATOMIC_ACQUIRE)) {
        if (vq[vq_r % VQ_N].kind == VQ_MIDI && !vq_fits())
            return;
        v_apply(vq[vq_r % VQ_N]);
        __atomic_store_n(&vq_r, vq_r + 1u, __ATOMIC_RELEASE);
    }
    if (!__atomic_load_n(&vq_off_any, __ATOMIC_ACQUIRE))
        return;
    __atomic_store_n(&vq_off_any, 0u, __ATOMIC_RELEASE);
    for (i = 0; i < 16u * 128u / 32u; i++) {        /* the pending note-offs, after all that came before them */
        uint32_t b = __atomic_load_n(&vq_off[i], __ATOMIC_ACQUIRE);
        while (b) {
            uint32_t j = (uint32_t)__builtin_ctz(b), k = i << 5 | j;
            if (!vq_fits()) {                     /* the rest next block */
                __atomic_store_n(&vq_off_any, 1u, __ATOMIC_RELEASE);
                return;
            }
            __atomic_fetch_and(&vq_off[i], ~(1u << j), __ATOMIC_RELEASE);
            b &= ~(1u << j);
            web_midi(0x80u | k >> 7, k & 127u, 0u);
        }
    }
}

/* the main loop, in the control flow (V_UI_FLOW): a frame every 15 ms of device time, the inputs in between;
 * from every event and every draw (a plugin with its window closed still sends events) */
/* the web editor's SysEx (web/editor/PROTOCOL.txt), as the FM-1 takes it over USB: in through VIBE_EV_SYSEX, the
 * replies out frame by frame (vibe_midi_send_sysex: up to 256 bytes a frame; a longer one goes in pieces, below) */
static uint32_t v_sx_dropped;
#define V_SX_PIECES 0x7Eu                          /* (Auditor 2 M1) a long reply's piece: the editor's protocol has no 126 */
#define V_SX_PIECE 248u                            /* (8 bytes around it: 256 a piece) */
static uint8_t v_sx_q[4096];                       /* frames still to go: the SDK takes one SysEx at a time, until */
static uint32_t v_sx_qn;                           /* the host has taken it (vibe_midi_send_sysex -1 meanwhile) */
static uint8_t v_ed_page;                          /* the last one to ask was our Editor page (SDK 16: VIBE FM VST, the emulator) */
static uint32_t v_ed_ms;                           /* when it last took something */
static uint32_t v_sx_page(uint32_t i)              /* the editor's frames from i on, as one message to it: its length, 0 none, */
{                                                  /* 0xFFFFFFFF: it has not taken the last one yet */
    uint32_t n = 0, j;
    while (i + n + 4u < v_sx_qn && v_sx_q[i + n + 2u] == 0x46u) {
        for (j = i + n; j < v_sx_qn && v_sx_q[j] != 0xF7u; j++)
            ;
        n = j + 1u - i;
    }
    if (n && vibe_editor_post(v_sx_q + i, (int)n) < 0) {
        if (fm1_ms - v_ed_ms < 1000u)
            return 0xFFFFFFFFu;
        v_ed_page = 0;                             /* (closed: these go nowhere, and hold nobody else's back) */
        return n;
    }
    v_ed_ms = fm1_ms;
    return n;
}
static void v_sx_flush(void)
{
    uint32_t i = 0, j;
    while (i < v_sx_qn) {
        if (v_ed_page && (j = v_sx_page(i)) != 0u) {
            if (j == 0xFFFFFFFFu)
                break;
            i += j;
            continue;
        }
        for (j = i + 1u; j < v_sx_qn && v_sx_q[j] != 0xF7u; j++)
            ;
        if (vibe_midi_send_sysex(v_sx_q + i, (int)(j - i + 1u)) < 0)
            break;                                 /* (the slot is busy: the rest waits for the next pass) */
        i = j + 1u;
    }
    if (i) {
        memmove(v_sx_q, v_sx_q + i, v_sx_qn - i);
        v_sx_qn -= i;
    }
}
/* (2.6, UX) a controller's TEXT 2, the screen's name, on ENV's and LFO's pages (2.7: a synth's panel): the title drawn here (vp_title: "ENV TO", J-CZ1's
 * "ENV DCW"), not the core's PAGES name; the frame's length in q, 0: not one of them */
static const char *vp_title(const page_t *pg);
static const char *vp_rtitle(uint32_t row);
static int vp_prow(const page_t *pg);
static uint32_t v_sx_title(uint8_t *q, const uint8_t *f, uint32_t n)
{
    static const uint8_t H[6] = {0xF0u, 0x7Du, 0x4Cu, 0x50u, 5u, 2u};
    const page_t *pg = cur_page();
    uint32_t l = pg->fam == FAM_ENV || pg->fam == FAM_LFO || vp_prow(pg) >= 0 ? str_len(pg->title) : 0u;
    if (!l || n != l + 7u || memcmp(f, H, sizeof H) || memcmp(f + 6, pg->title, l))
        return 0;
    memcpy(q, H, sizeof H);
    str_cpy((char *)q + 6, vp_prow(pg) >= 0 && !is_drum(TSEL) ? vp_rtitle((uint32_t)vp_prow(pg)) : vp_title(pg), 21);
    l = str_len((char *)q + 6);
    q[6u + l] = 0xF7u;
    return l + 7u;
}
static void v_sx_send(uint32_t n)
{
    const uint8_t *o = web_sysex_out();
    uint32_t i = 0, j;
    while (i < n) {
        if (o[i] != 0xF0u) {
            i++;
            continue;
        }
        for (j = i + 1u; j < n && o[j] != 0xF7u; j++)
            ;
        if (j >= n)
            break;                                 /* (no end: not sent) */
        if (j - i + 1u <= 256u && v_sx_qn + (j - i + 1u) <= sizeof v_sx_q) {
            uint8_t t[32];
            uint32_t l = v_sx_title(t, o + i, j - i + 1u);
            if (l && v_sx_qn + l <= sizeof v_sx_q)
                memcpy(v_sx_q + v_sx_qn, t, l), v_sx_qn += l;
            else
                memcpy(v_sx_q + v_sx_qn, o + i, j - i + 1u), v_sx_qn += j - i + 1u;
        } else if (j - i + 1u > 256u && j - i >= 4u) {   /* (Auditor 2 M1) longer than the SDK's 256: in pieces */
            /* F0 h0 h1 h2 7E seq last <up to 249 bytes of what followed the header> F7; the editor joins them into
             * F0 h0 h1 h2 <the bytes> F7 (web/editor/PROTOCOL.txt, "VIBE: long replies in pieces") */
            uint32_t a = i + 4u, len = j - a, np = (len + V_SX_PIECE - 1u) / V_SX_PIECE, k;
            if (v_sx_qn + len + np * 8u > sizeof v_sx_q || np > 127u) {
                v_sx_dropped++, lnp_sx_drops++;   /* (QA VBF-SX-3: in STATS too) */
            } else {
                for (k = 0; k < np; k++) {
                    uint32_t c = len - k * V_SX_PIECE < V_SX_PIECE ? len - k * V_SX_PIECE : V_SX_PIECE;
                    uint8_t *q = v_sx_q + v_sx_qn;
                    q[0] = 0xF0u, q[1] = o[i + 1u], q[2] = o[i + 2u], q[3] = o[i + 3u];
                    q[4] = V_SX_PIECES, q[5] = (uint8_t)k, q[6] = k + 1u == np;
                    memcpy(q + 7, o + a + k * V_SX_PIECE, c);
                    q[7u + c] = 0xF7u;
                    v_sx_qn += c + 8u;
                }
            }
        } else {
            v_sx_dropped++, lnp_sx_drops++;   /* (QA VBF-SX-3: in STATS too) */
        }
        i = j + 1u;
    }
    v_sx_flush();
}
static void v_par_sync(void);
static uint8_t v_img_say;                          /* (below, v_save_now) */
static void v_loop(void)
{
#if V_UI_FLOW
    if (!web_ui_ready)
        return;
    if (v_img_say && !lnp_show)                    /* (in SHOW it waits: nothing to be done there) */
        v_img_say = 0, ui_message("SAVE ERROR");
    v_rel_poll();
    v_sx_flush();                                  /* (what the SDK could not take yet) */
    if (fm1_ms - web_last_frame >= 15u) {
        web_last_frame = fm1_ms;
        if (!audio_quiet())
            v_voice_ms = fm1_ms;
        web_frame();
        v_par_sync();
        v_sx_send(web_sysex_idle());               /* (WATCH's pushes) */
    } else {
        web_btn_merge();
        ui_input();
    }
#endif
}

/* ---- the four functions ---- */
static void v_touch(const vibe_event *e);
static int vn_on(void), vr_on(void);              /* (v_sounds.c, v_drum.c) */
static uint8_t v_rs_g, v_rs_dn;                    /* (QA D-1) the page STAGE opened (its graph), RETURN held */
static uint32_t v_rs_t;
static uint8_t v_prt;                              /* (QA VB-20/35) RETURN pressed in SHOW's PICK: PICK closed at once, the
                                                    * core never sees it (its tap would open the SETLIST); 3 s = the mode */
static uint32_t v_prt_t;
static uint32_t v_home_held(void)                  /* the 3 s bar: the core's HOME, or that RETURN */
{
    uint32_t r = lnp_home_held(), t;
    if (v_prt == 1u) {
        t = (fm1_ms - v_prt_t) / 3u;
        if (t > r)
            r = t > 1000u ? 1000u : t;
    }
    return r;
}
static uint8_t v_saved[sizeof nor];               /* the image as last written to the store (the draw flow's) */
static uint8_t v_img_bad;                          /* (Auditor) the store did not take it (or lnp-host's disk said so later): */
static uint8_t v_img_say;                          /* written again, changed or not; SAVE ERROR to be said (v_loop) */
static uint32_t v_img_n;                           /* the times in a row */
static void v_img_failed(void)
{
    v_img_bad = 1;
    if (!(v_img_n++ % 6u))                         /* (tried each 5 s: said each 30) */
        v_img_say = 1;
}
/* MASTER, as a controller's endless knob or a fader left it (ed_master; there is no pot here whose place says it): kept 2 s
 * after its last move, and at the switch-off. As the SMK-37's own: under 10 % it is not, and under 25 % it is 25 %: the next
 * start would be all but silent, with nothing to see why */
#define V_MST(pct) (1u + (pct) * 126u / 100u)
static uint8_t v_mst_kept, v_mst_was;
static uint32_t v_mst_t;
static void v_mst_keep(int now)
{
    uint8_t v;
    uint32_t t;
    int busy;
    V_MT_ENTER();                                  /* (all are the audio flow's to write; the store, out of the lock) */
    v = ed_master, t = fm1_ms, busy = lnp_show || song.playing;
    V_MT_LEAVE();
    if (v != v_mst_was)
        v_mst_was = v, v_mst_t = t;
    if (v < V_MST(10u) || (!now && (busy || t - v_mst_t < 2000u)))   /* (as the SMK: nothing written in SHOW or playing) */
        return;
    v = v < V_MST(25u) ? (uint8_t)V_MST(25u) : v;
    if (v == v_mst_kept)
        return;
    if (vibe_store_write("master.cfg", &v, 1) >= 0)
        v_mst_kept = v;
    else
        v_mst_t = t;                               /* (not taken: again in 2 s) */
}
static void v_save_now(void)                       /* (only the control flow writes nor: read out of the lock is safe) */
{
    if (!v_img_bad && !memcmp(v_saved, nor, sizeof nor))
        return;
    memcpy(v_saved, nor, sizeof nor);
    if (!v_img_bad)
        v_img_n = 0;
    v_img_bad = 0;
    if (vibe_store_write("flash.bin", v_saved, (int)sizeof v_saved) < 0)
        v_img_failed();
}

/* the host's parameters: tempo and the show mode (what the hosts need to take it as native, touch on), then the
 * mixer of SDK 11 (fixed ids: a mixer controller, a profile's faders or the DAW move the tracks T1 T2 T3 DR) */
static const char *const V_ONOFF[2] = {"OFF", "ON"};
#define V_NPAR 14
enum { VP_TEMPO, VP_SHOW, VP_MIX };                /* VP_MIX + 3 t: level, pan, mute of track t */
static const vibe_param V_PARAMS[V_NPAR] = {
    {"tempo", "Tempo", 40, 300, 100, "BPM", 0, 0},
    {"show_mode", "Show mode", 0, 1, 0, "", 2, 0},
    {"mix_1_level", "Sound A Level", 0, 1, 104.0f / 127.0f, "", 0, 0}, {"mix_1_pan", "Sound A Pan", -1, 1, 0, "", 0, 0},
    {"mix_1_mute", "Sound A Mute", 0, 1, 0, "", 2, V_ONOFF},
    {"mix_2_level", "Sound B Level", 0, 1, 104.0f / 127.0f, "", 0, 0}, {"mix_2_pan", "Sound B Pan", -1, 1, 0, "", 0, 0},
    {"mix_2_mute", "Sound B Mute", 0, 1, 0, "", 2, V_ONOFF},
    {"mix_3_level", "Sound C Level", 0, 1, 104.0f / 127.0f, "", 0, 0}, {"mix_3_pan", "Sound C Pan", -1, 1, 0, "", 0, 0},
    {"mix_3_mute", "Sound C Mute", 0, 1, 0, "", 2, V_ONOFF},
    {"mix_4_level", "Drums Level", 0, 1, 104.0f / 127.0f, "", 0, 0}, {"mix_4_pan", "Drums Pan", -1, 1, 0, "", 0, 0},
    {"mix_4_mute", "Drums Mute", 0, 1, 0, "", 2, V_ONOFF}};
static const char *const V_GROUPS[V_NPAR] = {"Stage", "Stage", "Mix", "Mix", "Mix", "Mix", "Mix", "Mix",
                                             "Mix", "Mix", "Mix", "Mix", "Mix", "Mix"};
static float v_par_seen[V_NPAR];                   /* what the host was last told (the control flow's) */

static int16_t *v_lvl(uint32_t t) { return t == TRK_DRUM ? &song.g[G_DRLVL] : &trk[t].p[P_LEVEL]; }
static float v_par_now(int i)                      /* the firmware's value of parameter i */
{
    uint32_t t, w;
    if (i == VP_TEMPO) return (float)song.g[G_BPM];
    if (i == VP_SHOW) return lnp_show ? 1.0f : 0.0f;
    t = (uint32_t)(i - VP_MIX) / 3u, w = (uint32_t)(i - VP_MIX) % 3u;
    if (w == 0u) return (float)*v_lvl(t) / 127.0f;
    if (w == 1u) return trk[t].p[P_PAN] < 0 ? (float)trk[t].p[P_PAN] / 64.0f : (float)trk[t].p[P_PAN] / 63.0f;
    return trk[t].p[P_MUTE] ? 1.0f : 0.0f;
}
static void v_par_from_host(int i, float v)        /* (the control flow: the main loop's side, as the editor's ED_TRACK_MIX) */
{
    uint32_t t, w;
    if (i < 0 || i >= V_NPAR || i == VP_SHOW)
        return;                                    /* (the show mode is reported, not set: HOME held is the way in) */
    v_par_seen[i] = v;
    if (i == VP_TEMPO) {
        song.g[G_BPM] = (int16_t)clamp((int32_t)(v + 0.5f), GP[G_BPM].min, GP[G_BPM].max);
        lnp_gen++;
        return;
    }
    t = (uint32_t)(i - VP_MIX) / 3u, w = (uint32_t)(i - VP_MIX) % 3u;
    if (w == 0u)
        *v_lvl(t) = (int16_t)clamp((int32_t)(v * 127.0f + 0.5f), 0, 127);
    else if (w == 1u)
        trk[t].p[P_PAN] = (int16_t)clamp((int32_t)(v < 0 ? v * 64.0f - 0.5f : v * 63.0f + 0.5f), -64, 63);
    else
        trk[t].p[P_MUTE] = (int16_t)(v >= 0.5f);
    ui.force = 1;
}
static void v_par_sync(void)                       /* the panel's own changes go back to the host (a frame's work) */
{
    int i;
    for (i = 0; i < V_NPAR; i++) {
        float v = v_par_now(i), d = v - v_par_seen[i];
        if (d > 0.004f || d < -0.004f) {
            v_par_seen[i] = v;
            vibe_param_set(i, v);
        }
    }
}

static volatile int v_help;                        /* HOME (the VIBE's): what every control does; 2: the first start's quick start */
/* DIN MIDI OUT (Jim 2026-12-19, the Orange Pi box): OUT, OUT+THRU (MIDI IN on top) or THRU (MIDI IN alone). The host
 * does it, port by port: lnp-host has a DIN port (it answers "din" for lnp-host.caps) and reads midi-thru.cfg, which
 * this writes. The SDK's hosts have no DIN and no thru: there the key is not shown. GLO > MIDI pages, F5 (v_glo.c). */
static uint8_t v_din, v_thru;
static uint8_t v_fws;                              /* the host has a list of other firmwares (lnp-host in the box): GLO > INFO, F6 */
static uint8_t v_web;                              /* the host has the editor and a Wi-Fi for it (lnp-web in the box): GLO > WI-FI */
static uint8_t v_ped, v_pedal;                     /* a Launchkey's pedal: 0 the next bank (as the SMK's), 1 the sustain (pedal.cfg) */
static const char *const V_PEDAL_N[2] = {"NEXT BANK", "SUSTAIN"};
static void v_pedal_set(uint32_t m)
{
    v_pedal = (uint8_t)(m & 1u);
    vibe_store_write("pedal.cfg", &v_pedal, 1);
}
static const char *const V_THRU_N[3] = {"OUT", "OUT+THRU", "THRU"};
static void v_thru_set(uint32_t m)
{
    v_thru = (uint8_t)(m % 3u);
    vibe_store_write("midi-thru.cfg", &v_thru, 1);
}
void vibe_on_init(float sample_rate)
{
    int n;
    {
        char c[16] = {0};
        int i;
        n = vibe_store_read("lnp-host.caps", c, (int)sizeof c - 1);      /* "din,ped", "-,ped,fw", "-" */
        v_din = n >= 3 && c[0] == 'd' && c[1] == 'i' && c[2] == 'n';
        for (i = 0; i + 2 < n; i++)
            if (c[i] == 'p' && c[i + 1] == 'e' && c[i + 2] == 'd')
                v_ped = 1;
        for (i = 0; i + 2 < n; i++)
            if (c[i] == ',' && c[i + 1] == 'f' && c[i + 2] == 'w')
                v_fws = 1;
        for (i = 0; i + 2 < n; i++)
            if (c[i] == 'w' && c[i + 1] == 'e' && c[i + 2] == 'b')
                v_web = 1;
        if (vibe_store_read("master.cfg", &v_mst_kept, 1) != 1 || v_mst_kept < V_MST(25u) || v_mst_kept > 127u)
            v_mst_kept = 0;
        ed_master = v_mst_was = v_mst_kept;
        if (vibe_store_read("pedal.cfg", &v_pedal, 1) != 1 || v_pedal > 1u)
            v_pedal = 0;
        if (vibe_store_read("midi-thru.cfg", &v_thru, 1) != 1 || v_thru > 2u)
            v_thru = 0;
    }
    v_sr = sample_rate > 8000.0f ? sample_rate : 48000.0f;
    LG_BOOT();
    v_step = (float)FS / v_sr;
    n = vibe_store_read("flash.bin", nor, (int)sizeof nor);
    if (n != (int)sizeof nor)
        web_nor_erase(), v_help = 2;              /* a first start: an empty flash (MY ATUN), and the quick start */
    memcpy(v_saved, nor, sizeof nor);
    web_boot();
    web_master_poll();                             /* (Auditor) MASTER as kept from the first note, not from the logo's end */
    v_flash_writes = web_flash_writes_count();
    vibe_params(V_PARAMS, V_NPAR);                     /* (hosts take a firmware with parameters in groups as native: touch on) */
    vibe_param_groups(V_GROUPS);
    vibe_label(VB_K1, "SEL"), vibe_label(VB_K2, "ENV"), vibe_label(VB_K3, "LFO");
    vibe_label(VB_K4, "ARP"), vibe_label(VB_K5, "FX"), vibe_label(VB_K6, "SEQ");
    vibe_label(VB_ENTER, "SAVE"), vibe_label(VB_RETURN, "HOME");
    vibe_log("LIVEnPERF VIBE started");
}

#define V_HSW_SET(i) (v_help_sw[((unsigned)(i) >> 5) & 3u] |= 1u << ((unsigned)(i) & 31u))
static uint32_t v_help_sw[4];                       /* (VB-08) the buttons whose release the help swallows */
static const char *const V_HELP[] = {
#if LNP_V21                                        /* (2.1, UX: the quick start's words; ENTER, not the FM-1's SAVE) */
    "ENCODERS 1-4", "the page's knobs 1-4", "A", "the bank \xC2\xB7 SHOW: preset volume \xC2\xB7 else: the pages",
    "B", "the preset \xC2\xB7 lists: the rows", "DATA", "tempo \xC2\xB7 SHOW: drums volume \xC2\xB7 else: KNOB 1",
    "K1-K6", "SEL ENV LFO ARP FX: edit the preset \xC2\xB7 SEQ: drums", "RETURN", "back (held 3 s: SHOW / REH)",
    "DATA PUSH / ENTER", "STAGE: bank presets \xC2\xB7 else down (held: store)", "ENTER held", "FOCUS: DATA walks, ENTER presses",
    "PLAY  STOP  REC  OCT", "transport; REC: TAP; OCT: octave", "F1-F6", "the row on screen",
    "TOUCH", "rows, tabs, tracks; pick: up; ENTER value: ENTER"};
#else
    "ENCODERS 1-4", "the page's knobs 1-4", "A", VT("levels: STAGE, SETLIST, SONG, SOUNDS", "STAGE: the bank; lists: the tabs"),
    "B", VT("STAGE: the sound; elsewhere: pages", "STAGE: the preset; lists: rows; else pages"), "DATA", "STAGE: tempo; elsewhere: KNOB 1",
    "K1-K6", VT("SEL ENV LFO ARP FX: sound; SEQ: drums", "SEL ENV LFO ARP FX: preset; SEQ: drums"), "RETURN", "up a level (held 3 s: SHOW / REH)",
    "DATA PUSH / ENTER", VT("SAVE: one level down (DATA held: store)", "SAVE: down; STAGE: the lists (held: store)"), "ENTER held", "FOCUS: DATA walks, ENTER presses",
    "PLAY  STOP  REC  OCT", "transport; REC: TAP; OCT: octave", "F1-F6", "the row on screen",
    "TOUCH", "rows, tabs, tracks; pick: up; SAVE value: SAVE"};
#endif   /* (QA TRANSVERSAL-13: fits its row; Marketing's
                                                    * 2.0 audit: DATA and B as the core has them, RETURN by its name) */
/* (Jim 2026-12-16, in REAPER: "which one is ENTER?") the first start's one screen: the way down, up and around. Any
 * control closes it (that press does nothing else); the HOME help above has it all again */
static const char *const V_QUICK[] = {
#if LNP_V21                                        /* (2.1, UX: the most used first; what ENTER gives, not "down") */
    "B", "the preset \xC2\xB7 lists: the rows", "DATA PUSH / ENTER", "on STAGE: bank presets, banks, all presets",
    "A", "the bank \xC2\xB7 SHOW: preset volume \xC2\xB7 else: the pages", "RETURN", "back (held 3 s: SHOW / REH)",
    "DATA", "tempo \xC2\xB7 SHOW: drums volume \xC2\xB7 else: KNOB 1", "K1-K6", "SEL ENV LFO ARP FX: edit the preset \xC2\xB7 SEQ: drums",
    "PLAY", "the bank plays", "DATA PUSH held", "store the bank",
    "F1-F6 / TOUCH", "the row on screen, rows and tabs", "HOME", "every control, any time",
    "", "ANY BUTTON OR KNOB: START"};
#else
    "DATA PUSH / ENTER", VT("SAVE: one level down (DATA held: store)", "SAVE: down; STAGE: the lists (held: store)"), "RETURN", "up a level (held 3 s: SHOW / REH)",
    "A", VT("levels: STAGE, SETLIST, SONG, SOUNDS", "STAGE: the bank; lists: the tabs"), "B", VT("STAGE: the sound; elsewhere: pages", "STAGE: the preset; lists: rows; else pages"),
    "DATA", "STAGE: tempo; elsewhere: KNOB 1", "K1-K6", VT("SEL ENV LFO ARP FX: sound; SEQ: drums", "SEL ENV LFO ARP FX: preset; SEQ: drums"),
    "PLAY", VT("the song plays", "the bank plays"), "F1-F6 / TOUCH", "the row on screen, rows and tabs",
    "HOME", "every control, any time", "", "ANY BUTTON OR KNOB: START"};
#endif
static int vs_fkey(const vibe_event *e);          /* (v_stage.c) */
static int vu_event(const vibe_event *e);          /* (Port A, v_user.c) */
/* The left knobs of a controller that a host translates (lnp-host --ctlr: a Launchkey; targets/linux/lnp_ctlr.h), its
 * second to fourth: channel 16's CC 93, 94, 95, 1..63 up, 127..65 down. One use each, whatever the screen (Jim,
 * 2026-12-21: a knob that changes its use confuses; the pages are the buttons'): the second chooses (the preset on STAGE
 * and in SHOW, the row on the lists, SHOW's open list looked along; nothing elsewhere), the third is the volume of the
 * preset that sounds, the fourth the drums'. Never by GLO > FADERS. CC 96: its seventh, KNOB 3, and on GROOVE, where
 * KNOB 3 is nobody's, the tempo. 1: taken. An SMK-37 sends 86-89 as ever */
static int v_left_on(void) { return v_trl && lnp_ctlh_on; }
static uint8_t v_pairs;                            /* it has ARP and SEL, ENV and LFO on one button each (v_fn heard) */
static const char *v_pair_to(int next)             /* the family after / before this one on that button, or 0 */
{
    uint32_t f = cur_page()->fam;
    if (!v_pairs || !v_left_on())
        return 0;
    return next ? (f == FAM_ARP ? "SEL" : f == FAM_ENV ? "LFO" : 0) : f == FAM_SCL ? "ARP" : f == FAM_LFO ? "ENV" : 0;
}
/* (2.7) SHOW's volume just turned (the core's lnp_vol_view: the unit's knob, a fader, v_left): said as v_left's, large on
 * STAGE and in words on a controller */
static void v_show_vol(void)
{
    char b[24];
    int32_t sv;
    uint32_t w = lnp_vol_on();
    if (!w)
        return;
    lnp_vol_t = 0;
    str_cpy(b, w == 2u ? "DRUMS VOL " : "PRESET VOL ", sizeof b);
    fmt_int(b + str_len(b), clamp(lnp_vol_get(w == 2u, &sv), 0, 127) * 100 / 127);
    str_cpy(b + str_len(b), "%", 2);
    ui_message(b);
    ui.force = 1;
}
/* (2.7) a controller's KNOB 1-4 on a synth's panel: TEXT 5 and VALUE with the names and values the screen shows (the
 * core's have the value's short label, and none for a switch or a dial over several values). v_pt: its touch, taken
 * from the core; the value moves a pass later: looked at for 1.5 s, sent when its text changes */
static uint32_t v_pt, v_pt_said;
static void v_panel_say(void)
{
    uint32_t t = lnp_ctlh_touch, c, g;
    int row = vp_prow(cur_page());
    const char *sec, *nm;
    char b[21], v[14], n[26];
    int16_t *vp;
    const param_desc_t *d;
    const synsw_t *sw;
    int32_t r;
    int bi;
    if (row < 0 || lnp_stage || lnp_show || ui.home || ui.menu || is_drum(TSEL)) {
        v_pt = 0;
        return;
    }
    if (t && t >> 24 >= EN_K1 && t >> 24 <= EN_K1 + 3u)
        v_pt = t, lnp_ctlh_touch = 0;
    if (!v_pt || LNP_CH_AGO(v_pt) > 1500u) {
        v_pt = 0;
        return;
    }
    c = (v_pt >> 24) - EN_K1;
    if (!(nm = lnp_panel_name((uint32_t)row * 4u + c, &sec)))
        return;
    r = lnp_panel_val(cur_page(), c, v, 1);
    d = page_desc(cur_page(), c, &vp);
    bi = r >= 0 && d && d->min < 0;
    if ((sw = lnp_panel_sw(cur_page(), c, &g)) != 0 && sw->n) {
        const char *old;
        r = ENGINES[TSEL->eng_req % NENGINES]->sw->v(TSEL->p, g, -1, &old) * 1000 / ((1 << sw->n) - 1);
    } else if (r < 0 && d && vp) {
        r = d->max > d->min ? (*vp - d->min) * 1000 / (d->max - d->min) : 0;
    }
    str_cpy(n, sec, 13);                          /* "VCF FREQ"; too long for its line: "CUTOFF" */
    str_cpy(n + str_len(n), " ", 2);
    str_cpy(n + str_len(n), nm, 12);
    if (str_eq(sec, nm) || str_len(n) > 12u || str_len(n) + 1u + str_len(v) > 20u)
        str_cpy(n, nm, 13);
    str_cpy(b, n, sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), v, sizeof b - str_len(b));
    if (str_eq(b, lnp_ctlh_msg5) && v_pt == v_pt_said)
        return;
    v_pt_said = v_pt;
    str_cpy(lnp_ctlh_msg5, b, sizeof lnp_ctlh_msg5);
    lnp_ctlh_m5d = 1;
    lnp_ctlh_val(EN_K1 + c + 1u, bi ? r - 500 : r, bi ? -500 : 0, bi ? 500 : 1000, n, v);
}
static void v_event(const vibe_event *e);
static int v_left(uint8_t *m)
{
    uint32_t k = m[1] - 93u;
    int32_t n = m[2] < 64u ? m[2] : (int32_t)m[2] - 128;
    track_t *t = k == 2u ? TDRUM : TSEL;
    char b[24];
    if (m[0] != 0xBFu || k > 3u || !lnp_ctlh_on)
        return 0;
    if (k == 3u && !vr_on())
        return m[1] = 118u, 0;
    if (!n || v_help) {
        v_help = n && v_help == 2 ? 0 : v_help;
        return 1;
    }
    if (!k) {
        vibe_event e;
        memset(&e, 0, sizeof e);
        e.type = VIBE_EV_ENCODER, e.id = VE_B, e.value = (float)n;
        if (vw_list_on() || (!ui.menu && (lnp_stage || lnp_show || (v_in_lists() && !vk_on() && !vo_on()))))
            v_event(&e);
        return 1;
    }
    if (k == 3u) {
        lnp_on_touch(0, 1);
        lnp_tempo_step(accel(EN_K3, n, 200));
        str_cpy(b, "BPM ", sizeof b);
        fmt_int(b + 4, song.g[G_BPM]);
        goto say;
    }
    if (k == 1u && is_drum(t)) {                  /* (the drums in the keys: the preset is the chosen one's) */
        uint32_t i = lnp_place_trk(lnp_place);
        if (i == LNP_NONE)
            return 1;
        t = &trk[i];
    }
    lnp_on_touch(0, 1);                           /* (a no to a question, as a fader) */
    if (lnp_show) {                               /* (2.7) SHOW's own volumes: the layer with it, all given back at its end */
        lnp_vol_sync();
        if (lnp_vol_knob(k == 2u, accel(k == 2u ? EN_ALGO : EN_SELECT, n, 64))) {
            v_show_vol();
            ui.msg_t = UI_MSG_T * 4 / 3;
            goto said;
        }
    }
    lnp_fsv_keep(&t->p[P_LEVEL]);                 /* (SHOW: given back at its end) */
    t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] + accel(k == 2u ? EN_ALGO : EN_SELECT, n, 64), 0, 127);
    str_cpy(b, k == 2u ? "DRUMS VOL " : "PRESET VOL ", sizeof b);
    fmt_int(b + str_len(b), t->p[P_LEVEL] * 100 / 127);
    str_cpy(b + str_len(b), "%", 2);
say:
    ui_message(b);
    ui.msg_t = UI_MSG_T * 4 / 3;                  /* (2 s, as on the controller's screen) */
said:
    ui.force = 1;
    lnp_ctlh_touch = ((fm1_ms | 1u) & 0xFFFFFFu) | 0xFEu << 24;   /* (said on the controller's screen too) */
    return 1;
}
static int v_ctl(const uint8_t *m);               /* (below: it goes in as the VIBE's own controls) */
static int v_fn(const uint8_t *m);                /* (below: a translated controller's buttons) */
static void v_event(const vibe_event *e)
{
#if V_UI_FLOW
    if (e->type == VIBE_EV_SYSEX) {               /* a controller's HELLO: a translated one (3) or an SMK */
        const uint8_t *b = vibe_sysex_in();
        if (b && e->value >= 8.0f && b[0] == 0xF0u && b[1] == 0x7Du && b[2] == 0x4Cu && b[3] == 0x50u && b[4] == 7u)
            v_trl = b[6] == 3u;
    }
#endif
    if (v_help == 2 && e->type == VIBE_EV_SYSEX && !v_trl)
        v_help = 0;                               /* (a controller or the editor speaks: its own guide; the event goes on) */
    if (v_help == 2 && (e->type == VIBE_EV_BUTTON || e->type == VIBE_EV_ENCODER || e->type == VIBE_EV_TOUCH ||
                        e->type == VIBE_EV_STAGE || e->type == VIBE_EV_AREA || e->type == VIBE_EV_PAD)) {
        if (e->type == VIBE_EV_BUTTON && e->down)    /* (the quick start: a press closes it, its release is swallowed) */
            v_help = 0, V_HSW_SET(e->id);
        else if (e->type != VIBE_EV_BUTTON && (e->type != VIBE_EV_TOUCH || e->down))
            v_help = 0;
        return;
    }
    if (e->type == VIBE_EV_BUTTON && e->id == VB_HOME) {
        if (e->down)
            v_help = !v_help;
        return;
    }
    if (v_help && e->type == VIBE_EV_BUTTON && e->down && e->id == VB_RETURN) {
        v_help = 0;
        V_HSW_SET(VB_RETURN);
        return;
    }
    /* (QA VB-08) the help covers the screen: the controls under it do nothing (the keys and MIDI still play). A
     * button pressed while it shows has its release swallowed too, one pressed before it gets its release */
    if (e->type == VIBE_EV_BUTTON && !e->down && (v_help_sw[(e->id >> 5) & 3u] >> (e->id & 31u) & 1u)) {
        v_help_sw[(e->id >> 5) & 3u] &= ~(1u << (e->id & 31u));
        return;
    }
    if (v_help && (e->type == VIBE_EV_BUTTON || e->type == VIBE_EV_ENCODER || e->type == VIBE_EV_TOUCH ||
                   e->type == VIBE_EV_STAGE || e->type == VIBE_EV_AREA || e->type == VIBE_EV_PAD)) {
        if (e->type == VIBE_EV_BUTTON && e->down)
            V_HSW_SET(e->id);
        return;
    }
#if V_UI_FLOW
    if (e->type == VIBE_EV_SYSEX) {
        const uint8_t *b = vibe_sysex_in();
        uint32_t n = (uint32_t)e->value;
        if (b && n >= 3u && n <= 1024u) {
            if (n >= 5u && b[1] == 0x7Du && b[2] == 0x46u && b[3] == 0x4Cu)
                v_ed_page = 0;                     /* (the editor's: its replies back the same way) */
            memcpy(web_sysex_buf(), b, n);
            v_sx_send(web_sysex(n));
        }
        return;
    }
    if (e->type == VIBE_EV_EDITOR_DATA) {          /* our Editor page (the zip's editor/): one of the editor's frames, as by USB */
        const uint8_t *b = vibe_editor_data();
        uint32_t n = (uint32_t)e->value;
        if (n >= 6u && n <= 1024u && b[0] == 0xF0u && b[1] == 0x7Du && b[2] == 0x46u && b[3] == 0x4Cu && b[n - 1u] == 0xF7u) {
            if (!v_ed_page)
                v_ed_page = 1, v_ed_ms = fm1_ms;
            memcpy(web_sysex_buf(), b, n);
            v_sx_send(web_sysex(n));
        }
        return;
    }
#endif
    if (e->type == VIBE_EV_PARAM) {
#if V_UI_FLOW
        v_par_from_host((int)e->id, e->value);
#else
        if (e->id == VP_TEMPO)
            vq_put(VQ_PARAM, 0, (int16_t)e->value, 0);
#endif
        return;
    }
    if (vg_event(e))
        return;                                   /* (GLO's INDEX: KNOB 1, DATA, Back) */
    if (vu_event(e))
        return;                                   /* (Port A) SEND TO's KNOB 2, WHERE */
    if (e->type == VIBE_EV_BUTTON && vs_fkey(e))
        return;
    if (e->type == VIBE_EV_BUTTON && (e->id == VB_MENU || e->id == VB_LEFT || e->id == VB_RIGHT)) {
        /* (Jim 2026-12-16, aliases where the device has them) MENU = GLO (not in SHOW, where GLO is the next song);
         * < > = the pages, by the role the core gives them (as the SMK's < >; on STAGE the presets) */
        if (e->down && e->id == VB_MENU && !lnp_show && !lnp_ask)   /* (QA VB-03: NOT SAVED takes GLO as SAVE) */
            vq_put(VQ_TAP, B_GLO, 80, 0);
        else if (e->down && e->id != VB_MENU)
            vq_put(VQ_ENC, lnp_lists_pages_role(), (int16_t)(e->id == VB_RIGHT ? 256 : -256), 0);
    } else if (e->type == VIBE_EV_BUTTON && e->id == VB_STOP) {   /* STOP stops; it never starts (PLAY toggles, as the unit) */
        if (e->down && song.playing)
            vq_put(VQ_TAP, B_PLAY, 80, 0);
    } else if (e->type == VIBE_EV_BUTTON) {
        int8_t b = vb_label((uint32_t)e->id);
        if (e->id == VB_RETURN && (v_rs_dn || (v_rs_g && e->down && cur_page()->graph == v_rs_g && !lnp_show &&
                                               (v_rs_g == GR_LSND ? vn_on() : vr_on())))) {   /* (QA VB-34: not PUT ON over it) */
            /* (QA D-1) SOUNDS / GROOVES opened from STAGE: RETURN back to STAGE at once, as a sound's page (the core's
             * one exception); held 3 s, the other mode as ever (at the release) */
            if (e->down) {
                v_rs_dn = 1, v_rs_t = fm1_ms;
            } else {
                if (v_rs_dn == 1u)                 /* (held 3 s: the mode changed already, v_held_rel; QA VB-33) */
                    lnp_stage = 1, v_rs_g = 0, ui.force = 1;
                v_rs_dn = 0;
            }
            return;
        }
        if (b >= 0)
            vq_put(VQ_BTN, (uint8_t)b, (int16_t)(e->down ? 1 : 0), 0);
    } else if (e->type == VIBE_EV_ENCODER) {
        int8_t r = ve_role((uint32_t)e->id);
        if ((r == EN_PRESET || r == EN_SELECT) && vw_list_on()) {   /* (coordinator D6: they move SHOW's SETLIST) */
            vw_lscroll = (int16_t)(vw_lscroll + (e->value > 0 ? 1 : e->value < 0 ? -1 : 0));
            ui.force = 1;
            return;
        }
        if (r >= 0) {
            float v = e->value * 256.0f;
            vq_put(VQ_ENC, (uint8_t)r, (int16_t)(v > 32767.0f ? 32767 : v < -32767.0f ? -32767 : v), 0);
        }
    } else if (e->type == VIBE_EV_KEY) {
        int32_t k = (int32_t)e->id + 7;           /* VIBE key 0 = C; FM-1 key 0 = F3: C3 is its key 7 */
        if (k >= 0 && k < 27)
            vq_put(VQ_KEY, (uint8_t)k, (int16_t)(e->down ? 1 : 0), 0);
    } else if (e->type == VIBE_EV_PAD) {
        /* the VIBE's grid from the top left (4 x 4; a 8 x 2 too): its first two rows the pads' top row (LIVEnPERF's
         * numbers 8..15), the next two the bottom (0..7): STAGE's parts above, T1 T2 T3 DR / PUNCH DROP LATCH END below */
        if (e->id < 16) {
            uint32_t n = e->id < 8 ? 8u + (uint32_t)e->id : (uint32_t)e->id - 8u;
            int v = e->down ? (int)(e->value * 127.0f + 0.5f) : 0;
            vq_put(VQ_PAD, (uint8_t)n, (int16_t)(e->down ? (v < 1 ? 1 : v > 127 ? 127 : v) : 0), 0);
        }
    } else if (e->type == VIBE_EV_FADER) {
        if (e->id < 8) {                           /* GLO > FADERS (the main loop's side: here, V_UI_FLOW) */
            float v = e->value * 127.0f + 0.5f;
            lnp_fader_in((uint32_t)e->id, (uint32_t)(v < 0.0f ? 0.0f : v > 127.0f ? 127.0f : v));
        }
    } else if (e->type == VIBE_EV_MIDI) {
        uint8_t m[3] = { e->midi[0], e->midi[1], e->midi[2] };
        if (!v_left(m) && !v_fn(m) && !v_ctl(m))
            vq_put(VQ_MIDI, 0, 0, m);
    } else if (e->type == VIBE_EV_TOUCH) {
        v_touch(e);
    } else if (e->type == VIBE_EV_SAVE) {
        v_save_now();
    }
}

/* 44.1 -> 48 kHz: the polyphase FIR 160 / 147 of the USB audio input (uac_fir.h, usb.c's uac_tap48),
 * in float. Output frame k sits at input time k * 147 / 160; phase ph = (k * 147) % 160 */
#include "../../../firmware/src/uac_fir.h"
#define V_RH 16u                                   /* the input history, written twice: a window never wraps */
static float v_rl[2u * V_RH], v_rr[2u * V_RH];
static uint32_t v_rh, v_ph = UAC_FIR_L;            /* (UAC_FIR_L: take the first input) */
static void v_fir_in(void)
{
    uint32_t s = v_rh++ & (V_RH - 1u);
    web_render(1);
    v_rl[s] = v_rl[s + V_RH] = out_l[0];
    v_rr[s] = v_rr[s + V_RH] = out_r[0];
}
static void v_fir_out(float *l, float *r)
{
    uint32_t j, s;
    float al = 0.0f, ar = 0.0f;
    const float *xl, *xr;
    while (v_ph >= UAC_FIR_L) {
        v_ph -= UAC_FIR_L;
        v_fir_in();
    }
    s = (v_rh - UAC_FIR_N) & (V_RH - 1u);          /* the window: oldest .. newest */
    xl = &v_rl[s], xr = &v_rr[s];
    if (v_ph < UAC_FIR_L / 2u) {
        const int16_t *c = UAC_FIR[v_ph];
        for (j = 0; j < UAC_FIR_N; j++)
            al += (float)c[j] * xl[j], ar += (float)c[j] * xr[j];
    } else {
        const int16_t *c = UAC_FIR[UAC_FIR_L - 1u - v_ph];
        for (j = 0; j < UAC_FIR_N; j++)
            al += (float)c[UAC_FIR_N - 1u - j] * xl[j], ar += (float)c[UAC_FIR_N - 1u - j] * xr[j];
    }
    *l = al * (1.0f / 32768.0f);
    *r = ar * (1.0f / 32768.0f);
    v_ph += UAC_FIR_M;
}

static void v_audio(const float *in, float *ol, float *or_, int frames)
{
    int i;
    (void)in;
    vq_drain();
    v_again();
#if !V_UI_FLOW
    v_rel_poll();
#endif
    if (v_sr == 48000.0f) {                        /* the usual host rate: the FIR */
        for (i = 0; i < frames; i++)
            v_fir_out(&ol[i], &or_[i]);
        return;
    }
    if (v_sr == (float)FS) {                       /* the engine's own rate: as it is */
        web_render((uint32_t)frames);
        for (i = 0; i < frames; i++)
            ol[i] = out_l[i], or_[i] = out_r[i];
        return;
    }
    for (i = 0; i < frames; i++) {                 /* any other rate: linear */
        float f;
        while (v_pos >= 1.0f) {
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
#if __has_include("v_media.c")
static void v_media_audio(float *l, float *r, int n);   /* (Port C, v_media.c: HEAR, added to the output) */
static volatile uint32_t vh_on;                         /* (v_media.c: HEAR playing) */
static void v_rec_audio(float *l, float *r, int frames);   /* (v_media.c: RECORD SAMPLE, the input into RAM; MON) */
#endif
void vibe_on_audio(const float *in, float *ol, float *or_, int frames)
{
    LNP_MT_LOCK();                                /* (lnp_mt.h: the AUDIO side, the block with its MIDI) */
    v_audio(in, ol, or_, frames);
    LNP_MT_UNLOCK();
#if __has_include("v_media.c")
    v_rec_audio(ol, or_, frames);                 /* (off: returns at once) */
    if (__atomic_load_n(&vh_on, __ATOMIC_ACQUIRE)) {   /* (HEAR on top of the mix: kept within -1..+1, rule 4) */
        int i;
        v_media_audio(ol, or_, frames);
        for (i = 0; i < frames; i++) {
            ol[i] = ol[i] > 1.0f ? 1.0f : ol[i] < -1.0f ? -1.0f : ol[i] == ol[i] ? ol[i] : 0.0f;   /* (NaN: 0) */
            or_[i] = or_[i] > 1.0f ? 1.0f : or_[i] < -1.0f ? -1.0f : or_[i] == or_[i] ? or_[i] : 0.0f;
        }
    }
#endif
}

/* ---- the display ---- */
/* the FM-1's picture scaled 4/3 to 320 x 320 (UX variant D), bilinear (V_SMOOTH 1) or nearest (0) */
#ifndef V_SMOOTH
#define V_SMOOTH 1
#endif
#define V_PIC 320u
static uint32_t v_rgb(uint16_t p) { p = (uint16_t)(p << 8 | p >> 8); return p; }   /* (the panel's pixels are byte-swapped) */
static void v_blit_scaled(uint16_t *fb)
{
    uint32_t x, y;
    for (y = 0; y < V_PIC; y++) {
        uint32_t sy = y * 3u, y0 = sy >> 2, fy = sy & 3u, y1 = y0 + 1u < 240u ? y0 + 1u : y0;
        for (x = 0; x < V_PIC; x++) {
            uint32_t sx = x * 3u, x0 = sx >> 2, fx = sx & 3u, x1 = x0 + 1u < 240u ? x0 + 1u : x0;
#if V_SMOOTH
            uint32_t a = v_rgb(screen[y0 * 240u + x0]), b = v_rgb(screen[y0 * 240u + x1]);
            uint32_t c = v_rgb(screen[y1 * 240u + x0]), d = v_rgb(screen[y1 * 240u + x1]);
            uint32_t w00 = (4u - fx) * (4u - fy), w01 = fx * (4u - fy), w10 = (4u - fx) * fy, w11 = fx * fy;
            uint32_t r = ((a >> 11) * w00 + (b >> 11) * w01 + (c >> 11) * w10 + (d >> 11) * w11 + 8u) >> 4;
            uint32_t g = (((a >> 5) & 63u) * w00 + ((b >> 5) & 63u) * w01 + ((c >> 5) & 63u) * w10 + ((d >> 5) & 63u) * w11 + 8u) >> 4;
            uint32_t bl = ((a & 31u) * w00 + (b & 31u) * w01 + (c & 31u) * w10 + (d & 31u) * w11 + 8u) >> 4;
            fb[y * VIBE_SCREEN_W + x] = (uint16_t)(r << 11 | g << 5 | bl);
#else
            fb[y * VIBE_SCREEN_W + x] = (uint16_t)v_rgb(screen[(fy >= 2u ? y1 : y0) * 240u + (fx >= 2u ? x1 : x0)]);
#endif
        }
    }
}
#define V_BG 0x000000
#define V_AMBER 0xF2A33A
#define V_DIM 0x6A5A40
/* ---- the column beside the picture (UX variant D, Jim 2026-12-15): tempo on top, eight touch buttons; the last row
 * is the host's F5 / F6 (HOME / SAVE; in SHOW both HOME: held = back to rehearsal). Each button presses an FM-1
 * label while touched, so SHOW's gestures stay the firmware's own (FX held PUNCH, SEL held DROP, ARP LATCH, REC TAP,
 * GLO / EDIT the next / previous song; HOME held 3 s the other mode) ---- */
typedef struct { const char *cap; uint8_t label; } v_btn;
static const v_btn V_REH[6] = {{"GLO", B_GLO}, {"EDIT", B_EDIT}, {"TAP", B_REC}, {0, 0},
                               {0, 0}, {0, 0}};   /* (Jim 2026-12-16: no HOME SAVE PLAY SHOW, the VIBE has them as keys) */
static const v_btn V_SHOW[6] = {{"PUNCH", B_FX}, {"DROP", B_SCL}, {"LATCH", B_ARP}, {"TAP", B_REC},
                                {VT("< SONG", "< BANK"), B_EDIT}, {VT("SONG >", "BANK >"), B_GLO}};
#define V_COL_X0 324
#define V_COL_X1 401
#define V_BW 73
#define V_BH 56
static const int16_t V_ROW_Y[3] = {68, 130, 192};
static int8_t v_touch_btn = -1;                   /* the button under the finger (0..5), -1 none */
static uint8_t v_touch_label;
static int v_btn_at(int x, int y)
{
    int i;
    for (i = 0; i < 6; i++) {
        int bx = (i & 1) ? V_COL_X1 : V_COL_X0, by = V_ROW_Y[i >> 1];
        if (x >= bx && x < bx + V_BW && y >= by && y < by + V_BH)
            return i;
    }
    return -1;
}
/* the start screen's version, drawn on the picture (2.1: it has none) in the firmware's own font, 1:1 as the
 * picture has it: "V" LNP_VERSION right-aligned on the bottom line (x 425.., y 298), amber */
static void v_splash_ver(uint16_t *fb)
{
    char b[12] = "V";
    uint32_t n, i, r, c, x0;
    str_cpy(b + 1, LNP_VERSION, sizeof b - 1);
    n = (uint32_t)str_len(b);
    for (r = 298; r < 314; r++)
        for (c = 420; c < 480; c++)
            fb[r * 480u + c] = 0;
    x0 = 465u - 8u * (n - 1u);
    for (i = 0; i < n; i++) {
        uint32_t o = ((uint32_t)(uint8_t)b[i] - 32u) * 24u;
        if ((uint8_t)b[i] < 32u || (uint8_t)b[i] > 126u)
            continue;
        for (r = 0; r < 16; r++)
            for (c = 0; c < 12; c++) {
                uint32_t bit = r * 12u + c;
                if (FONT_S_DATA[o + bit / 8u] >> (7u - bit % 8u) & 1u) {
                    uint32_t x = x0 + 8u * i + c, y = 298u + r;
                    if (x < 480u && y < 320u)
                        fb[y * 480u + x] = 0xB384;   /* (176, 112, 32) */
                }
            }
    }
}
static uint32_t v_held;                           /* PUNCH / DROP latched by a tap (the event flow's) */
/* (QA L3) what the native pages read of the audio flow's state, copied under the lock each frame (lnp_mt.h's rule):
 * they draw outside it. lnp_dirty() compares the song with its record, lnp_beat_now() reads the clock (events_block) */
static uint8_t v_sn_dirty, v_sn_qscn = 0xFFu, v_sn_cue = LNP_NONE, v_sn_scene;
static uint32_t v_sn_bt = 0xFFu, v_sn_n, v_sn_ms, v_sn_end_s = LNP_S_NONE;
static void v_snap(void)                          /* (under the lock) */
{
    v_sn_dirty = (uint8_t)(lnp_dirty)();
    v_sn_bt = (lnp_beat_now)(&v_sn_n);
    v_sn_ms = fm1_ms;
    v_sn_qscn = lnp_qscn, v_sn_cue = lnp_cue, v_sn_scene = lnp_scene, v_sn_end_s = lnp_end_s;   /* (the audio's QUANT, END) */
}
#define lnp_dirty() ((int)v_sn_dirty)
#define lnp_qscn v_sn_qscn                        /* (CI TSan: vs_band read them while events_block wrote) */
#define lnp_cue v_sn_cue
#define lnp_scene v_sn_scene
#define lnp_end_s v_sn_end_s
#define lnp_beat_now(n) (*(n) = v_sn_n, v_sn_bt)
#include "v_stage.c"                              /* (2.0-B) the native STAGE / SHOW */
#include "v_page.c"                               /* (2.0-B) the native sound pages */
#include "v_sounds.c"                             /* (2.0-B) the native SOUNDS and PUT ON */
#include "v_name.c"                               /* (2.0-B) NAME with a touch keyboard */
#include "v_song.c"                               /* (2.0-B) SETLIST, SONGS, SONG */
#include "v_glo.c"                                /* (2.0-B) GLO */
#include "v_drum.c"                               /* (2.0-B) the drums, the grooves */
#include "v_show.c"                               /* (Port A) SHOW's PICK and SETLIST, NOT SAVED */
#include "v_user.c"                               /* (Port A) USER's NEW SOUND and SEND TO; the DRUM track on a sound page */
/* the parallel ports (vibe/plan-ports-paralelo-es.txt): each brings its own file; until it is there, nothing */
#if __has_include("v_io.c")
#define V_HAS_IO 1
#include "v_io.c"                                 /* (Port B) FOCUS, rings, button lights: v_io_frame(), v_io_event(e) */
#endif
#if __has_include("v_media.c")
#define V_HAS_MEDIA 1
#include "v_media.c"                              /* (Port C) the VIBE's media: v_media_poll() each frame, v_media_event(e) */
#endif
/* A translated controller's buttons (UX's map for the Launchkey 37, 2026-12-23; targets/linux/lnp_ctlr.h CD_*, CC_DO):
 * CC 97, once as pressed, its value what to do; CC 98 ARP and SEL on one button, CC 99 ENV and LFO, held as they are.
 * 1: taken */
enum { V_CD_BANKP = 1, V_CD_BANKN, V_CD_PAGEP, V_CD_PAGEN, V_CD_PADSP, V_CD_PADSN, V_CD_STOP, V_CD_GLO };
static uint8_t v_glo_due;                          /* GLO asked with EDIT held: opened once EDIT is let go (its tap opens a page) */
static void v_send(uint32_t cc, uint32_t v)        /* as the controller would: the contract's CC */
{
    uint8_t m[3] = {0xBFu, (uint8_t)cc, (uint8_t)v};
    if (!v_ctl(m))
        vq_put(VQ_MIDI, 0, 0, m);
}
static int v_pair_on(void)                         /* a page of a family with a pair: 1 the first (ARP, ENV), 2 the second (SEL, LFO) */
{
    uint32_t f = cur_page()->fam;
    if (lnp_stage || lnp_show || ui.home || ui.menu || vr_on() || on_drum_page())
        return 0;
    return f == FAM_ARP || f == FAM_ENV ? 1 : f == FAM_SCL || f == FAM_LFO ? 2 : 0;
}
static uint32_t v_fam_page(uint32_t fam, int last)  /* its first or last page shown; NPAGES: none */
{
    uint32_t i, r = NPAGES;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_shown(&PAGES[i]) && (last || r == NPAGES))
            r = i;
    return r;
}
static void v_page_by(int d)                       /* the page or the list before / after; a pair's pages as one row, its ends the ends */
{
    int p = v_pair_on();
    uint32_t f = cur_page()->fam, o = f == FAM_ARP ? FAM_SCL : f == FAM_SCL ? FAM_ARP : f == FAM_ENV ? FAM_LFO : FAM_ENV;
    if (lnp_stage || lnp_show || lnp_ask)
        return;
    if (p == (d > 0 ? 1 : 2) && ui.page == v_fam_page(f, d > 0)) {
        uint32_t t = v_fam_page(o, d < 0);
        if (t == NPAGES)
            return;
        open_family(o);
        if (cur_page()->fam == o && ui.page != t)
            ui.page = (uint8_t)t, page_entered();
        ui.force = 1;
        return;
    }
    v_send(d > 0 ? 91u : 90u, 127), v_send(d > 0 ? 91u : 90u, 0);
}
static void v_bank_by(int d)                       /* the bank before / after, whatever the screen: STAGE with it; asked first as ever, */
{                                                  /* and the screen stays while it asks (UX) */
    uint32_t i = d > 0, was, k;
    if (lnp_ask || lnp_kq)
        return;
    lnp_nsv_touch(LNP_NS_CTLH(i));
    was = (uint32_t)lnp_cur | (uint32_t)lnp_spos << 8 | (uint32_t)lnp_cue << 16 | (uint32_t)lnp_qpos << 24;
    lnp_nsv_src = LNP_NS_CTLH(i);
    lnp_song_dir(d);
    lnp_nsv_src = 0;
    lnp_show_list = 0, ui.force = 1;
    if (was == ((uint32_t)lnp_cur | (uint32_t)lnp_spos << 8 | (uint32_t)lnp_cue << 16 | (uint32_t)lnp_qpos << 24))
        return;
    vg_index = 0;
    for (k = 0; k < 8u && !lnp_stage && !lnp_show; k++) {   /* (HOME's way up, each screen left as it leaves it) */
        char b[sizeof ui.msg];
        uint16_t t = (uint16_t)ui.msg_t;
        memcpy(b, ui.msg, sizeof b);
        lnp_home_tap();
        memcpy(ui.msg, b, sizeof b), ui.msg_t = t; /* (what the bank said stays said) */
    }
}
static int v_fn(const uint8_t *m)
{
    static uint8_t dn[2];                          /* the button each of the two pressed + 1: let go the same */
    uint32_t c = m[1];
    if (m[0] != 0xBFu || c < 97u || c > 99u || !lnp_ctlh_on)
        return 0;
    v_pairs = 1;
    if (v_help && (c == 97u || m[2])) {            /* (the quick start: a button closes it; the help stays) */
        v_help = v_help == 2 ? 0 : v_help;
        return 1;
    }
    if (c != 97u) {
        uint32_t k = c - 98u, a = k ? FAM_ENV : FAM_ARP, z = k ? FAM_LFO : FAM_SCL, f = cur_page()->fam, b;
        int p = v_pair_on(), second;
        if (!m[2]) {
            if (dn[k])
                v_send(dn[k] + 101u, 0), dn[k] = 0;
            return 1;
        }
        if (lnp_show || dn[k])                     /* (SHOW has its own there; this one was on its way) */
            return 1;
        second = p && ((f == a && ui.page == v_fam_page(a, 1)) || (f == z && ui.page != v_fam_page(z, 1)));
        b = k ? (second ? 3u : 2u) : second ? 1u : 8u;   /* the contract's order: FX SEL ENV LFO EDIT GLO HOME SAVE ARP */
        dn[k] = (uint8_t)(b + 1u);
        v_send(b + 102u, 127);
        return 1;
    }
    switch (m[2]) {
    case V_CD_BANKP: case V_CD_BANKN: v_bank_by(m[2] == V_CD_BANKN ? 1 : -1); break;
    case V_CD_PAGEP: case V_CD_PAGEN: v_page_by(m[2] == V_CD_PAGEN ? 1 : -1); break;
    case V_CD_PADSP: case V_CD_PADSN: lnp_pads_mode_step(m[2] == V_CD_PADSN ? 1 : -1); break;
    case V_CD_STOP: {
        vibe_event e;
        memset(&e, 0, sizeof e);
        e.type = VIBE_EV_BUTTON, e.id = VB_STOP, e.down = 1, v_event(&e);
        e.down = 0, v_event(&e);
        break;
    }
    case V_CD_GLO: v_glo_due = !lnp_show && !lnp_ask; break;
    default: break;
    }
    return 1;
}
static void v_glo_poll(void)                       /* (v_held_rel) EDIT let go two frames ago: its own tap is done */
{
    static uint8_t n;
    n = v_glo_due && !(fm1_in.buttons & 1u << panel.btn[B_EDIT]) ? (uint8_t)(n + 1u) : 0u;
    if (n < 3u)
        return;
    v_glo_due = 0;
    if (!lnp_show && !lnp_ask)
        vg_index = 0, open_family(FAM_GLO), ui.force = 1;
}
/* The VIBE's own screens (the help, GLO's INDEX, FILES) are drawn over the core's page and take the VIBE's controls: a
 * controller's channel 16 goes to them as those (else its KNOB 1 changed the value of the page under the INDEX, its HOME
 * left GLO and the help could not be closed). A button pressed there has its release there too. 1: taken */
static int v_ctl_over(void)
{
    return v_help || (vg_on() && (vg_index || vm_files_on()));
}
static uint16_t v_ctl_held;                        /* the controller's buttons held as the VIBE's own (CC 102 + bit) */
static int v_ctl(const uint8_t *m)
{
    static const uint8_t BT[14] = { VB_K5, VB_K1, VB_K2, VB_K3, VB_COUNT, VB_F1, VB_RETURN, VB_DATA_PUSH, VB_K4, VB_K6, VB_PLAY, VB_REC,
                                    VB_OCT_DOWN, VB_OCT_UP };   /* the contract's FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT */
    static const uint8_t KN[4] = { VE_1, VE_2, VE_3, VE_4 };
    uint32_t c = m[1], over = (uint32_t)v_ctl_over();
    vibe_event e;
    if (m[0] != 0xBFu || (!lnp_ctlh_on && !(v_ctl_held && m[2] < 64u)))   /* (unplugged: v_held_rel lets them go) */
        return 0;
    memset(&e, 0, sizeof e);
    if (c >= 102u && c < 116u) {
        uint16_t b = (uint16_t)(1u << (c - 102u));
        /* (UX, 23-dec) HOME always as RETURN, the box's own: the core's remote one changes to SHOW only at its let-go, not
         * after 5 s, and is not the answer to its own question (PRESET NOT SAVED: AGAIN for ever) */
        if (m[2] < 64u ? !(v_ctl_held & b) : !over && c != 108u)
            return 0;
        if (c == 106u && !v_help) {               /* (EDIT: the preset's pages, the core's; the INDEX left) */
            vg_index = 0;
            return 0;
        }
        v_ctl_held = (uint16_t)(m[2] < 64u ? v_ctl_held & ~b : v_ctl_held | b);
        if (v_help == 2) {                        /* (the quick start: any button closes it and does nothing else) */
            v_help = m[2] < 64u ? v_help : 0;
            return 1;
        }
        e.type = VIBE_EV_BUTTON, e.id = BT[c - 102u], e.down = m[2] >= 64u;
        if (e.id < VB_COUNT)
            vibe_on_event(&e);
        return 1;
    }
    if ((c == 90u || c == 91u) && vg_on())         /* (GLO: the VIBE's pages, FILES among them) */
        over = 1;
    if (!over || ((c < 86u || c > 91u) && (c < 116u || c > 119u)))
        return 0;
    if (v_help) {
        v_help = v_help == 2 && m[2] ? 0 : v_help;
        return 1;
    }
    if (c == 89u)                                 /* (MASTER: always) */
        return 0;
    if (c >= 116u)
        e.type = VIBE_EV_ENCODER, e.id = KN[c - 116u], e.value = (float)(m[2] < 64u ? m[2] : (int32_t)m[2] - 128);
    else if (c >= 90u && m[2])
        e.type = VIBE_EV_BUTTON, e.id = c == 90u ? VB_LEFT : VB_RIGHT, e.down = 1;
    else
        return c >= 90u;
    vibe_on_event(&e);
    return 1;
}
static void v_touch(const vibe_event *e)          /* a tap acts at once: hosts that take mouse clicks send DOWN only at
                                                   * the release, so nothing here waits for a finger held */
{
    if (vs_touch(e))
        return;
    if (e->id == VIBE_TOUCH_DOWN && v_touch_btn < 0) {
        int i = v_btn_at(VIBE_TOUCH_X(e), VIBE_TOUCH_Y(e));
        const v_btn *bt = lnp_show ? V_SHOW : V_REH;
        if (i < 0 || !bt[i].cap)
            return;
        v_touch_btn = (int8_t)i;
        v_touch_label = bt[i].label;
        if (v_touch_label == B_HOME)
            vq_put(VQ_TAP, B_HOME, 3300, 0);      /* HOME held 3 s: the other mode */
        else if (lnp_show && (v_touch_label == B_FX || v_touch_label == B_SCL)) {
            uint32_t m = 1u << v_touch_label;     /* PUNCH / DROP: on at a tap, off at the next */
            v_held ^= m;
            vq_put(VQ_BTN, v_touch_label, (int16_t)((v_held & m) != 0), 0);
        } else
            vq_put(VQ_TAP, v_touch_label, 80, 0);
    } else if (e->id == VIBE_TOUCH_UP) {
        v_touch_btn = -1;
    }
}
static void v_held_rel(void)                      /* back in rehearsal: PUNCH / DROP let go */
{
    uint32_t c;
    v_glo_poll();
    for (c = 0; !lnp_ctlh_on && v_ctl_held && c < 14u; c++) {   /* (the controller gone with a button down) */
        uint8_t m[3] = {0xBFu, (uint8_t)(102u + c), 0};
        v_ctl(m);
    }
    if (v_prt == 1u && fm1_ms - v_prt_t >= 3000u)     /* (QA VB-35) RETURN held 3 s from PICK: back to REH */
        v_prt = 2, lnp_home_mode();
    if (v_rs_dn == 1u && fm1_ms - v_rs_t >= 3000u) {   /* (QA VB-33) RETURN held 3 s there: the other mode at 3 s */
        v_rs_dn = 2, v_rs_g = 0;
        lnp_home_mode();
    }
    {                                             /* (QA D-1) which page STAGE opened: SOUNDS (F2) or GROOVES */
        static uint8_t from;
        uint32_t g = cur_page()->graph;
        if (lnp_stage)
            from = 1, v_rs_g = 0;
        else if (from && (g == GR_LSND || g == GR_LGRV))
            v_rs_g = (uint8_t)g, from = 0;
        else if (g != v_rs_g || from)          /* (2.3, QA V23-05: any other page between, GLO's first one too, whose
                                                * graph is none, and STAGE no longer opened it) */
            v_rs_g = g == v_rs_g ? v_rs_g : 0, from = 0;
    }
    static uint8_t was_show;
    if (!lnp_show && was_show) {                      /* (QA VB-02) SHOW -> REH: the F keys' holds, and DROP, end */
        vs_frel_all();
        lnp_drop = 0;
    }
    was_show = lnp_show != 0;
    if (!lnp_show && v_held) {                        /* back in rehearsal: PUNCH / DROP let go */
        if (v_held >> B_FX & 1u)
            vq_put(VQ_BTN, B_FX, 0, 0);
        if (v_held >> B_SCL & 1u)
            vq_put(VQ_BTN, B_SCL, 0, 0);
        v_held = 0;
    }
}
static void v_column(void)
{
    char buf[24];
    int i, show = lnp_show != 0;
    const v_btn *bt = show ? V_SHOW : V_REH;
    vg_text(vg_itoa((int)bpm_div(), buf), 400, 0, VG_HUGE, V_AMBER, VG_CENTER);
    vg_text(show ? "SHOW" : "REH", 400, 56, VG_SMALL, show ? 0xE0664A : V_DIM, VG_CENTER);
    for (i = 0; i < 6; i++) {
        int bx = (i & 1) ? V_COL_X1 : V_COL_X0, by = V_ROW_Y[i >> 1];
        int on = v_touch_btn == i;
        if (!bt[i].cap)
            continue;
        if (show && bt[i].label == B_FX) on |= lnp_pon != 0 || (v_held >> B_FX & 1u);
        if (show && bt[i].label == B_SCL) on |= (v_held >> B_SCL & 1u);
        if (show && bt[i].label == B_SCL) on |= lnp_drop != 0;
        if (show && bt[i].label == B_ARP) on |= lnp_latch != 0;
        vg_round(bx, by, V_BW, V_BH, 6, on ? V_AMBER : 0x2A2418);
        vg_text(bt[i].cap, bx + V_BW / 2, by + V_BH / 2 - 9, VG_SMALL, on ? 0x000000 : V_AMBER, VG_CENTER);
    }
}

/* (QA VB-36) GLO > DEVICE SETUP, ERASE ALL: the core erases the flash and asks a reset (the FM-1 restarts, the
 * emulator's page reloads). Here: the erased image stored at once, the host asked to start the firmware afresh, and
 * till then the old RAM frozen (no step, no event, no later store write puts the old song back) */
static uint8_t v_restart;
/* Into SHOW (Auditor): what waited for a rest (settings, GLO, the set, SONG / NAME) into the flash first, since SHOW writes
 * nothing and is where a concert's unit is switched off. In RAM here (the store's write is out of the lock): playing or
 * not. The GRID and a preset are the core's question, NOT SAVED. Entered playing, the flash keeps the mode it had */
static void v_show_poll(void)
{
    static uint8_t was = 1;                        /* (started in SHOW: nothing of before) */
    uint8_t r0 = lnp_set.rsv[0], now = lnp_show;
    if (now && !was && web_ui_ready && !FT_ON) {
        sections_flush();                          /* (it sees which settings have changed) */
        if (settings_later)
            settings_later = 0, song_dirty = 1;
        persist_flush_now();                       /* (and the working project: GLO's values) */
        if (lnp_hdr_t0 && lnp_cur != LNP_NONE)
            (void)lnp_put_hdr(lnp_cur);
        if (lnp_set_dirty) {
            if (lnp_setobj_xip)
                lnp_set.rsv[0] = (uint8_t)((r0 & ~LNP_R0_SHOW) | (lnp_setobj_xip->set.rsv[0] & LNP_R0_SHOW));
            lnp_set_save();
            lnp_set.rsv[0] = r0;
        }
    }
    was = now || !web_ui_ready;
}
static void v_loop_step(void)
{
    if (v_restart)
        return;
    v_panel_say();
    v_loop();
    v_show_vol();
    v_show_poll();
    if (web_rebooted()) {
        v_restart = 1;
        memcpy(v_saved, nor, sizeof nor);
        vibe_store_write("flash.bin", v_saved, (int)sizeof v_saved);
        vibe_store_delete("master.cfg");
        vibe_request(VIBE_REQ_RESTART);
        vibe_log("LIVEnPERF: erased, restart asked");
    }
}
/* The host about to switch off (lnp-host, its audio stopped; Auditor): what is only in RAM, that waits for a rest that will
 * not come, into the flash as the FM-1's before an update, and the flash into the store. A call of its own and not
 * VIBE_EV_SAVE, that a host sends while someone plays. SHOW writes nothing, as ever: only what the flash has */
void lnp_power_off(void)
{
    if (v_restart || !web_ui_ready)
        return;                                    /* (erased, the start waited for: nothing of before comes back) */
    V_MT_ENTER();
    if (!lnp_show && !FT_ON) {
        sections_flush();                          /* (it sees which settings have changed) */
        if (lnp_grv_edited()) {                    /* the GRID, by the core's own rule (lnp_grv_auto: AUTOSAVE OFF, a USER */
            uint32_t was = fm1_in.buttons, r = song.playing;   /* that others play: not): as long after the last edit, */
            fm1_in.buttons = 0, song.playing = 0;  /* stopped, nothing sounding nor held nor asked */
            transport_req = 0, ci_on = 0, lnp_w1 = 0, lnp_ask = 0, ui.arm = 0, lnp_cue = LNP_NONE;
            v_voice_ms = fm1_ms - V_REST, ui_input_ms = fm1_ms - LNP_BG_IDLE, lnp_ga_c = fm1_ms - 1000u;
            lnp_ga_h = lnp_drum_hash(), lnp_ga_t = fm1_ms - LNP_GA_WAIT - 1u;
            lnp_bg = 0;
            lnp_grv_auto();
            fm1_in.buttons = was, song.playing = r;
        }
        if (lnp_hdr_t0 && lnp_cur != LNP_NONE)
            (void)lnp_put_hdr(lnp_cur);            /* (BPM, KEY, NAME: AUTOSAVE's; with it OFF t0 is 0) */
        if (lnp_mode_pend || lnp_set_dirty)
            lnp_mode_pend = 0, lnp_set_save();
        if (settings_later)
            settings_later = 0, song_dirty = 1;
        persist_flush_now();
    }
    V_MT_LEAVE();
    v_mst_keep(1);
    v_save_now();
}
static void v_on_event(const vibe_event *e);
void vibe_on_event(const vibe_event *e)          /* (lnp_mt.h: the core's MAIN side, one step under the lock) */
{
    if (v_restart)
        return;
    if (e->type == VIBE_EV_SAVE && !v_mt_depth) {  /* (Auditor 2 M7) 1 MiB compared, copied and written: out of the lock */
        v_mst_keep(1);
        v_save_now();
        return;
    }
    if (e->type == VIBE_EV_MEDIA && e->id == 101) {   /* lnp-host's own: the disk did not take flash.bin (it writes later) */
        v_img_failed();
        return;
    }
    V_MT_ENTER();
    v_on_event(e);
    V_MT_LEAVE();
}
static void v_on_event(const vibe_event *e)
{
#if V_HAS_IO
    if (v_io_event(e))                            /* (Port B) 1 = taken (FOCUS' DATA / ENTER) */
        return;
#endif
#if V_HAS_MEDIA
    if (v_media_event(e))                         /* (Port C) 1 = taken (VIBE_EV_MEDIA, its own page's keys) */
        return;
#endif
    v_event(e);
    v_loop_step();
}

static void v_pads_leds(void)                     /* (2.0) the pads' colours (lnp_pads.c) onto the VIBE's grid, when changed */
{
    static uint32_t last[16];
    static uint8_t once;
    uint8_t c[LNP_NPAD][3];
    uint32_t p;
    lnp_pads_rgb(c);
    for (p = 0; p < 16u; p++) {
        uint32_t n = p < 8u ? 8u + p : p - 8u, rgb = (uint32_t)c[n][0] << 16 | (uint32_t)c[n][1] << 8 | c[n][2];
        if (once && rgb == last[p])
            continue;
        last[p] = rgb;
        vibe_led_pad((int)p, rgb, rgb ? 1.0f : 0.0f);
    }
    once = 1;
}
/* tests (the screen census, Port A): which drawing the last frame used, 0 = the FM-1's picture; and the page's
 * index in PAGES[] (ui.page) */
static uint8_t v_view;
__attribute__((export_name("lnp_vibe_view"))) uint32_t lnp_vibe_view(void) { return v_view | (uint32_t)ui.page << 8; }

void vibe_on_draw(uint16_t *fb)
{
    uint32_t w;
    LG_FRAME(fb);
    V_MT_ENTER();                                /* (lnp_mt.h) the FM-1's main loop: one step under the lock */
    v_loop_step();
    V_MT_LEAVE();
    if (v_restart) {                              /* (QA VB-36) till the host starts it afresh */
        vg_clear(V_BG);
        vg_text("ERASED", 240, 120, VG_BOLD, 0xFFFFFF, VG_CENTER);
        vg_text("RESTARTING...", 240, 150, VG_BOLD, 0xFFB54A, VG_CENTER);
        vg_text("(IF IT STAYS HERE: LOAD LIVENPERF AGAIN)", 240, 180, VG_SMALL, 0x9AA0AA, VG_CENTER);
        return;
    }
    if (!web_booted || web_boot_ms) {             /* the firmware's own logo time (930 ms): the VIBE start screen */
        memcpy(fb, V_SPLASH, sizeof V_SPLASH);
        v_splash_ver(fb);
        return;
    }
    vg_clear(V_BG);
#if LNP_LANG
#ifdef LG_LOG                                      /* (the census says which one by itself: lg_test_ctl, 255 this one) */
    if (lg_ctl_auto)
#endif
    lnp_i18n_ctl = !lnp_ctlh_on ? 0u : v_left_on() ? 2u : 1u;   /* (i18n: the controller's names in what is drawn) */
#endif
    if (v_help) {
        v_media_poll();                           /* (QA VBF-FILES-14: a job goes on under the guide) */
        if (v_help == 2)
            vg_controls("LIVEnPERF QUICK START", V_QUICK, (int)(sizeof V_QUICK / sizeof V_QUICK[0] / 2));
        else
            vg_controls("LIVEnPERF", V_HELP, (int)(sizeof V_HELP / sizeof V_HELP[0] / 2));
        return;
    }
    V_MT_ENTER();
    if (!vw_list_on())
        vw_lwas = 0;                              /* (SHOW's SETLIST opens at its song again: D6) */
    v_snap();                                     /* (QA L3) */
    v_held_rel();
    {   /* (QA VB-12) a question armed (SAVE AGAIN: ...) is dropped when the screen changes: its second SAVE would do
         * something else there. (Core's 1.4.3 does it in the core; this is the same rule, harmless twice) */
        static uint32_t where;
        static uint8_t was;                       /* (QA VB-12 re-test: a knob disarms it, its words stay: they go too) */
        uint32_t w = ui.page | (uint32_t)(lnp_stage != 0) << 8 | (uint32_t)(lnp_show != 0) << 9 |
                     (uint32_t)(lnp_spk != 0) << 10 | (uint32_t)(ui.home != 0) << 11 | (uint32_t)(ui.menu != 0) << 12;
        if (w != where) {
            if (ui.arm) {
                ui.arm = 0, ui.arm_t = 0;
                if (ui.msg_t)
                    ui.msg_t = 0, ui.force = 1;
            }
            where = w;
        }
        if (was && !ui.arm && ui.msg_t && !memcmp(ui.msg, LNP_AGAIN, str_len(LNP_AGAIN)))
            ui.msg_t = 0, ui.force = 1;
        was = ui.arm;
    }
    v_pads_leds();
    vs_labels();
    if (ui.msg_t) {                               /* (QA VB-23) the core's words for the FM-1's keys, the VIBE's */
        static const char *const FROM[] = {"HOLD 3 S: SHOW", "HOLD SAVE TO SAVE", "DRUM SOUND: SELECT DR",
                                           "SELECT T1, T2 OR T3"};
        static const char *const TO[] = {"HOLD RETURN 3 S: SHOW", "HOLD DATA PUSH: SAVE", "DRUM SOUND: DATA TO DR",
                                         "DATA: T1, T2 OR T3"};
        /* (a controller with HOME and SAVE of its own, the Launchkey: the core's words are right, but for the first) */
        const char *const show = v_left_on() ? "HOLD HOME 3 S: SHOW" : TO[0];
        uint32_t i, n = str_len(ui.msg);
        if (n > 13u && !memcmp(ui.msg, "BATT ", 5) && str_eq(ui.msg + n - 13u, " HOLD 3S:SHOW"))
            str_cpy(ui.msg, show, sizeof ui.msg), ui.force = 1;   /* (no battery on a VIBE) */
        if (v_trl && !memcmp(ui.msg, "SMK CONTROLLER", 14))   /* (not an SMK: a Launchkey; 2.5's core says it so) */
            str_cpy(ui.msg, ui.msg[14] ? "CONTROLLER GONE" : "CONTROLLER ON", sizeof ui.msg), ui.force = 1;
        for (i = 0; i < (v_left_on() ? 1u : NELEM(FROM)); i++)
            if (str_eq(ui.msg, FROM[i]))
                str_cpy(ui.msg, i ? TO[i] : show, sizeof ui.msg), ui.force = 1;
        if (str_eq(ui.msg, "PAGES: SELECT")) {     /* (2.5: A here, an SMK's K2; a Launchkey's are its buttons) */
            str_cpy(ui.msg, lnp_ctlh_on ? "PAGES: K2" : "PAGES: A", sizeof ui.msg), ui.force = 1;
            if (v_left_on())
                ui.msg_t = 0;
        }
    }
    if (ui.msg_t && !vs_msg_ok())                 /* (UX Expert) no FM-1 tip or hint: they name its buttons, not the VIBE's */
        ui.msg_t = 0, ui.force = 1;
    /* (M5, CI TSan) the native pages draw UNDER the lock: they read the core (song, parts, seq) while the audio writes
     * it. Measured: median 0.29 ms, max 0.57 ms a frame (x86), well under a 2.67 ms block; the audio waits at most
     * that once a frame. To check on the Orange Pi (ARM): if a frame gets near a block, snapshot instead */
#if LNP_LANG
    if (lgp_on)
        (void)vg_on();                            /* (out of GLO by any way: LANGUAGE closes, the choice is written) */
#endif
    if (vwf_on)
        (void)vg_on();
    vwf_poll();
    vs_vol = vs_vol_msg(0, 0);
    if (vt_q_on()) {
        vt_q_draw(), v_view = 12;                 /* (2.5) a user's kit's question */
    } else if (vs_on()) {
        vs_draw(), v_view = 1;                    /* (2.0-B) the native STAGE / SHOW */
    } else if (vs_brw_on()) {
        vs_brw_draw(), v_view = 2;                /* (2.0-B) the native BROWSE */
    } else if (vp_on()) {
        vp_draw(), v_view = 3;                    /* (2.0-B) the native sound pages */
    } else if (vg_on()) {
        vg_draw(), v_view = 4;                    /* (2.0-B) GLO */
    } else if (vd_on() || vr_on()) {
        vd_draw(), v_view = 5;                    /* (2.0-B) the drums' GRID, KIT, SOUND; GROOVES */
    } else if (vl_on()) {
        vl_draw(), v_view = 6;                    /* (2.0-B) SETLIST, SONGS, SONG */
    } else if (vk_on()) {
        vk_draw(), v_view = 7;                    /* (2.0-B) NAME, the touch keyboard */
    } else if (vo_on()) {
        vo_draw(), v_view = 8;                    /* (2.0-B) the native PUT ON */
    } else if (vn_on()) {
        vn_draw(), v_view = 9;                    /* (2.0-B) the native SOUNDS */
    } else if (vw_on()) {
        vw_draw(), v_view = 10;                   /* (Port A) PICK, SETLIST in SHOW, NOT SAVED */
    } else if (vu_on()) {
        vu_draw(), v_view = 11;                   /* (Port A) NEW SOUND, SEND TO, the DRUM track on a sound page */
    } else {
        v_blit_scaled(fb), v_view = 0;
        v_column();
    }
    if (vs_vol)                                   /* a volume by a controller's knob: large, clear of the four values */
        vs_vol_msg(1, v_view == 1 ? 214 : 156);
#if LNP_V21
    v_list_msg();                                 /* (the view just drawn: a message of the last one goes) */
#endif
    V_MT_LEAVE();
#if V_HAS_MEDIA
    v_media_poll();                               /* (Port C) its own lock, only on the core's calls (the door, up_*) */
#endif
    V_MT_ENTER();                                /* (the ports' steps that touch the core: FOCUS' keys) */
#if V_HAS_IO
    v_io_frame();                                 /* (Port B, v_io.c) FOCUS, rings, button lights: over every page */
#endif
    V_MT_LEAVE();
    vwf_late();
    v_mst_keep(0);
    /* the flash: a store write a moment after the last change, never from the audio */
    w = web_flash_writes_count();
    if (w != v_flash_writes) {
        v_flash_writes = w;
        v_flash_dirty_at = vibe_frames() ? (uint32_t)vibe_frames() : 1u;
    } else if (v_flash_dirty_at && (uint32_t)vibe_frames() - v_flash_dirty_at > (uint32_t)(v_sr * 2.0f)) {
        v_flash_dirty_at = 0;
        v_save_now();
        v_img_at = (uint32_t)vibe_frames();
    } else if (v_img_bad && !v_flash_dirty_at && (uint32_t)vibe_frames() - v_img_at > (uint32_t)(v_sr * 5.0f)) {
        v_img_at = (uint32_t)vibe_frames();        /* (Auditor) the last one failed: again in 5 s */
        v_save_now();
    }
}
