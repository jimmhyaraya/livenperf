/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * LIVEnPERF on VIBE, Port C: the VIBE's media (SDK 13, vibe_media_*) – what the FM-1 cannot do with files:
 *   (1) the full backup to a file and a restore from one: the web editor's file (web/editor/js/backup.js, version 2,
 *       kind "full"), so a VIBE's backup opens in the editor and goes onto an FM-1, and the other way round;
 *   (2) a WAV / AIFF from the card or a stick into USR1..USR3: mono, 22,050 Hz, silence trimmed, peak-normalised,
 *       IMA ADPCM, the slot's header – the editor's slotImage (web/editor/js/samples.js), byte for byte;
 *   (3) a DX7 bank (.syx: 32 voices; single voices; raw banks) into the FM6 engine's bank B1..B27 (backup object 8) –
 *       the editor's FM6.parseSysex / unpack / sanitize / pack (web/editor/js/fm6.js).
 * Everything goes through the firmware's own editor door (editor.c ed_service, by web_sysex: BK_LIST / BK_GET / BK_PUT,
 * SMP_BEGIN / WRITE / END / ERASE, SMP_INFO, INFO), as the web editor does over USB: the same checks (lengths, CRCs,
 * magics, "stop the song first", "not in SHOW"), the same flash, nothing of the core touched.
 * Runs in the control flow only: v_media_poll() from vibe_on_draw, and on VIBE_EV_MEDIA / READY (the plugin with its
 * window closed does not draw). Never from vibe_on_audio. No heap: static buffers (~0.9 MB, most of it a WAV's samples).
 * Included by livenperf.c (__has_include); every name here starts vm_ / v_media_.
 *
 * The screen (MEDIA) is UX Expert's design, still to come: this file gives it v_media_backup / _restore / _wav / _dx7,
 * vm_st (what is happening, how far, what went wrong) and the media browser's lists (v_media_sources / _list).
 */
#include "vibe.h"

/* ---------------------------------------------------------------- status, for the screen and the log --- */
enum { VM_IDLE, VM_BACKUP, VM_RESTORE, VM_WAV, VM_DX7 };
enum {
    VM_OK, VM_E_NOMEDIA, VM_E_NOWRITE, VM_E_GONE, VM_E_BADFILE, VM_E_PLAYING, VM_E_SHOW, VM_E_REFUSED, VM_E_FLASH,
    VM_E_NOSLOT, VM_E_EMPTY, VM_E_CHANGED, VM_E_BUSY, VM_E_NODEVICE, VM_E_CANCEL, VM_E_DAMAGED
};
static const char *const VM_ERR[] = { "OK", "NO MEDIA HERE", "NOWHERE TO WRITE", "FILE OR STICK GONE", "NOT A VALID FILE",
    VT("STOP THE SONG FIRST", "STOP THE BANK FIRST"), "LEAVE SHOW FIRST", "REFUSED: OTHER VERSION", "FLASH ERROR", "NO SUCH SLOT", "NO AUDIO",
    "CHANGED WHILE READING", "BUSY", "NOT READY", "CANCELLED", "BACKUP DAMAGED: NOTHING WRITTEN" };
typedef struct {
    uint8_t job, busy, err, cut;           /* job: VM_*; busy 1 while it runs; err VM_E_* when it ended; cut: a WAV too long */
    uint16_t permille;                     /* how far, 0..1000 */
    uint16_t written, skipped, failed;     /* restore: objects; DX7: voices written / found / with a bad checksum */
    uint16_t seconds10;                    /* WAV: tenths of a second in the slot */
    char path[VIBE_MEDIA_PATH];            /* backup: the file written; else the file read */
    char what[40];                         /* the step now ("READING", "WRITING USR1"...) */
} vm_status_t;
static vm_status_t vm_st;

static void vm_log(const char *a, const char *b)
{
    char m[300];
    int n = 0;
    while (a && *a && n < 120)
        m[n++] = *a++;
    while (b && *b && n < 298)
        m[n++] = *b++;
    m[n] = 0;
    vibe_log(m);
}
static void vm_logn(const char *a, uint32_t v)
{
    char t[16];
    int i = 15;
    t[i] = 0;
    do
        t[--i] = (char)('0' + v % 10u);
    while ((v /= 10u) && i);
    vm_log(a, t + i);
}
static int vm_scpy(char *d, const char *s, int max)
{
    int n = 0;
    while (s && s[n] && n < max - 1) {
        d[n] = s[n];
        n++;
    }
    d[n] = 0;
    return n;
}
static int vm_scat(char *d, const char *s, int max)
{
    int n = 0;
    while (d[n])
        n++;
    return n + vm_scpy(d + n, s, max - n);
}
static void vm_what(const char *s, int k)                 /* k >= 0: a slot or bank number after it */
{
    int n = vm_scpy(vm_st.what, s, sizeof vm_st.what);
    if (k >= 0 && n < (int)sizeof vm_st.what - 3) {
        if (k >= 10)
            vm_st.what[n++] = (char)('0' + k / 10);
        vm_st.what[n++] = (char)('0' + k % 10);
        vm_st.what[n] = 0;
    }
}

/* ---------------------------------------------------------------- CRC-32 (zlib), base64 ---------------- */
static uint32_t vm_crct[256];
static uint32_t vm_crc(uint32_t c, const uint8_t *p, uint32_t n)   /* c: ~0 at the start; ~ at the end */
{
    uint32_t i, k;
    if (!vm_crct[1])
        for (i = 0; i < 256u; i++) {
            uint32_t x = i;
            for (k = 0; k < 8u; k++)
                x = (x >> 1) ^ (x & 1u ? 0xEDB88320u : 0u);
            vm_crct[i] = x;
        }
    for (i = 0; i < n; i++)
        c = vm_crct[(c ^ p[i]) & 255u] ^ (c >> 8);
    return c;
}
static const char VM_B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int vm_b64v(uint8_t c)
{
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
         : c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* ---------------------------------------------------------------- the editor door, from inside --------- */
/* one request (F0 7D 46 4C cmd args F7) through web_sysex, as the FM-1 takes it over USB; the reply's args (after its
 * cmd) or 0 when none came. Pushes (WATCH) in the same answer are passed over. */
static uint8_t vm_q[1024];
static uint32_t vm_qn;
static void vm_q_begin(uint32_t cmd)
{
    vm_q[0] = 0xF0u;
    vm_q[1] = 0x7Du;
    vm_q[2] = 0x46u;
    vm_q[3] = 0x4Cu;
    vm_q[4] = (uint8_t)cmd;
    vm_qn = 5;
}
static void vm_q_b(uint32_t b) { vm_q[vm_qn++] = (uint8_t)(b & 127u); }
static void vm_q_u35(uint32_t v)
{
    uint32_t k;
    for (k = 0; k < 5u; k++, v >>= 7)
        vm_q_b(v);
}
static void vm_q_pack7(const uint8_t *d, uint32_t n)
{
    uint32_t i, hi = 0;
    for (i = 0; i < n; i++) {
        uint32_t j = i % 7u;
        if (!j) {
            hi = vm_qn;
            vm_q[vm_qn++] = 0;
        }
        vm_q[hi] |= (uint8_t)(((d[i] >> 7) & 1u) << j);
        vm_q[vm_qn++] = d[i] & 127u;
    }
}
static const uint8_t *vm_rq(uint32_t *na)
{
    const uint8_t *o;
    uint32_t n, i = 0, j;
    vm_q[vm_qn++] = 0xF7u;
    if (vm_qn > 1024u)
        return 0;
    memcpy(web_sysex_buf(), vm_q, vm_qn);
    V_MT_ENTER();                                  /* (lnp_mt.h: only the door's own step holds the core) */
    n = web_sysex(vm_qn);
    V_MT_LEAVE();
    o = web_sysex_out();
    while (i < n) {
        if (o[i] != 0xF0u) {
            i++;
            continue;
        }
        for (j = i + 1u; j < n && o[j] != 0xF7u; j++)
            ;
        if (j >= n)
            break;
        if (j - i >= 5u && o[i + 1] == 0x7Du && o[i + 2] == 0x46u && o[i + 3] == 0x4Cu && o[i + 4] == vm_q[4]) {
            *na = j - i - 5u;
            return o + i + 5u;
        }
        i = j + 1u;
    }
    return 0;
}
static uint32_t vm_u35(const uint8_t *a)
{
    return (uint32_t)a[0] | (uint32_t)a[1] << 7 | (uint32_t)a[2] << 14 | (uint32_t)a[3] << 21 | (uint32_t)a[4] << 28;
}
static uint32_t vm_unpack7(const uint8_t *a, uint32_t n, uint8_t *out)
{
    uint32_t i, o = 0, hi = 0;
    for (i = 0; i < n; i++) {
        uint32_t j = i % 8u;
        if (!j)
            hi = a[i];
        else
            out[o++] = (uint8_t)(a[i] | (((hi >> (j - 1u)) & 1u) << 7));
    }
    return o;
}
static uint32_t vm_rc_err(uint32_t rc)             /* BK_PUT / SMP_* rc -> VM_E_* */
{
    return rc == 3u ? VM_E_PLAYING : rc == 6u ? VM_E_SHOW : rc == 2u ? VM_E_REFUSED : rc == 4u ? VM_E_BUSY : VM_E_FLASH;
}

/* BK_LIST: the unit's objects (id, length, CRC) */
typedef struct { uint8_t id, have; uint32_t len, crc; } vm_obj_t;
static vm_obj_t vm_list[64];
static uint32_t vm_nlist;
static int vm_bk_list(void)                        /* 1 ok */
{
    uint32_t na, i, n;
    const uint8_t *a;
    vm_q_begin(34u);
    a = vm_rq(&na);
    vm_nlist = 0;
    if (!a || na < 2u || a[0])
        return 0;
    n = a[1];
    for (i = 0; i < n && 2u + i * 11u + 11u <= na && vm_nlist < 64u; i++) {
        const uint8_t *p = a + 2u + i * 11u;
        vm_list[vm_nlist].id = p[0];
        vm_list[vm_nlist].len = vm_u35(p + 1);
        vm_list[vm_nlist].crc = vm_u35(p + 6);
        vm_list[vm_nlist].have = 1;
        vm_nlist++;
    }
    return 1;
}
static const vm_obj_t *vm_listed(uint32_t id)
{
    uint32_t i;
    for (i = 0; i < vm_nlist; i++)
        if (vm_list[i].id == id)
            return &vm_list[i];
    return 0;
}
/* BK_GET of n (<= 256) bytes at off -> out; returns the bytes, or -1 (rc 5: the snapshot is gone) / -2 */
static int vm_bk_get(uint32_t id, uint32_t off, uint32_t n, uint8_t *out)
{
    uint32_t na;
    const uint8_t *a;
    vm_q_begin(35u);
    vm_q_b(id);
    vm_q_u35(off);
    vm_q_b(n);
    vm_q_b(n >> 7);
    a = vm_rq(&na);
    if (!a || na < 9u)
        return -2;
    if (a[1])
        return a[1] == 5u ? -1 : -2;
    return (int)vm_unpack7(a + 9, na - 9u, out);
}
static uint32_t vm_bk_put(uint32_t op, uint32_t id, uint32_t a1, uint32_t a2, const uint8_t *d, uint32_t n)   /* rc */
{
    uint32_t na;
    const uint8_t *a;
    vm_q_begin(36u);
    vm_q_b(op);
    vm_q_b(id);
    if (op == 0u) {
        vm_q_u35(a1);                              /* length, CRC */
        vm_q_u35(a2);
    } else if (op == 1u) {
        vm_q_u35(a1);                              /* offset, data */
        vm_q_pack7(d, n);
    }
    a = vm_rq(&na);
    return a && na >= 3u ? a[2] : 99u;
}
static uint32_t vm_smp(uint32_t cmd, uint32_t k, uint32_t off, const uint8_t *d, uint32_t n)   /* rc (99: no answer) */
{
    uint32_t na;
    const uint8_t *a;
    vm_q_begin(cmd);
    vm_q_b(k);
    if (cmd == 12u) {                              /* SMP_WRITE: offset 3 x 7 bit */
        vm_q_b(off);
        vm_q_b(off >> 7);
        vm_q_b(off >> 14);
    }
    if (d)
        vm_q_pack7(d, n);
    a = vm_rq(&na);
    if (!a)
        return 99u;
    return cmd == 12u ? (na >= 5u ? a[4] : 99u) : (na >= 2u ? a[1] : 99u);
}
/* SMP_INFO: how many slots and each one's room in bytes (LIVEnPERF 1.1: KiB per slot; 0 = no such slot) */
static uint32_t vm_slots, vm_slot_room[4], vm_slot_nz[4];
static char vm_slot_name[4][9];                    /* what each slot holds now (its header's name; nz 0: empty) */
static int vm_smp_info(void)
{
    uint32_t na, i, k, p;
    const uint8_t *a;
    vm_q_begin(15u);
    a = vm_rq(&na);
    vm_slots = 0;
    if (!a || na < 2u)
        return 0;
    vm_slots = a[0] > 4u ? 4u : a[0];
    for (k = 0, p = 2; k < a[0] && p < na; k++) {    /* per slot: zones, name (0-ended), data KiB */
        uint32_t c = 0;
        if (k < 4u)
            vm_slot_nz[k] = a[p];
        p++;
        while (p < na && a[p]) {
            if (k < 4u && c < 8u)
                vm_slot_name[k][c++] = (char)a[p];
            p++;
        }
        if (k < 4u)
            vm_slot_name[k][c] = 0;
        p += 2u;
    }
    for (i = 0; i < vm_slots; i++)
        vm_slot_room[i] = p + i < na ? (uint32_t)a[p + i] * 1024u : (uint32_t)a[1] * 1024u;
    return 1;
}
/* INFO: the version string, song_ver, set_ver (as backup.js keeps them) */
static char vm_fwver[48];
static uint32_t vm_songver, vm_setver;
static int vm_info(void)
{
    uint32_t na, p = 0, ne, k;
    const uint8_t *a;
    vm_q_begin(1u);
    a = vm_rq(&na);
    vm_fwver[0] = 0;
    vm_songver = vm_setver = 0;
    if (!a)
        return 0;
    while (p < na && a[p] && p < sizeof vm_fwver - 1u) {
        vm_fwver[p] = (char)a[p];
        p++;
    }
    vm_fwver[p] = 0;
    while (p < na && a[p])
        p++;
    p++;
    if (p + 5u > na)
        return 1;
    ne = a[p];
    p += 5u;                                       /* engines, pcount, gcount, nstep, pe0 */
    for (k = 0; k < ne && p < na; k++) {
        while (p < na && a[p])
            p++;
        p++;
    }
    p += 2u;                                       /* ntrk, proto */
    if (p + 3u <= na) {                            /* lnp, songVer, setVer */
        vm_songver = a[p + 1];
        vm_setver = a[p + 2];
    }
    return 1;
}

/* ---------------------------------------------------------------- reading a file, a window at a time ---- */
static char vm_path[VIBE_MEDIA_PATH];
static uint8_t vm_win[65536];
static uint64_t vm_woff, vm_size;                  /* the window holds [vm_woff, vm_woff + vm_wn) */
static uint32_t vm_wn, vm_wfill;                   /* vm_wfill: a fill in progress up to this many bytes */
static uint64_t vm_wfill_at;
static int vm_gone;
/* (Jim 2026-12-19) RECORD SAMPLE: a take from the audio input, kept in RAM as a whole WAV file (44-byte header, 16-bit
 * mono at the host's rate) and read by the WAV chain below as if from a drive: a path that starts with VR_MEMP */
#define VR_MEMP '\001'
#define VR_MAXF 384000u                            /* 8 s at 48 kHz (a slot keeps about 7.4 s at 22,050 Hz) */
static uint8_t vr_img[44u + 2u * VR_MAXF];
static uint32_t vr_size;                           /* the image's bytes, set when a take ends */
/* the bytes [off, off + n) (n <= the window), or 0: not here yet (come back) – vm_gone set when the file is gone.
 * At the end of the file fewer: *got */
static const uint8_t *vm_at(uint64_t off, uint32_t n, uint32_t *got)
{
    if (vm_path[0] == VR_MEMP) {                   /* (a take in RAM: all here) */
        *got = off >= vr_size ? 0u : (uint32_t)(vr_size - off < n ? vr_size - off : n);
        return vr_img + (off < vr_size ? off : 0u);
    }
    if (off >= vm_woff && off + n <= vm_woff + vm_wn) {
        *got = n;
        return vm_win + (off - vm_woff);
    }
    if (off >= vm_woff && vm_woff + vm_wn >= vm_size && off <= vm_woff + vm_wn) {   /* the end is in the window */
        *got = (uint32_t)(vm_woff + vm_wn - off);
        return vm_win + (off - vm_woff);
    }
    if (!vm_wfill || vm_wfill_at != off) {          /* a new window from off */
        vm_wfill = sizeof vm_win;
        vm_wfill_at = off;
        vm_woff = off;
        vm_wn = 0;
    }
    while (vm_wn < vm_wfill && vm_woff + vm_wn < vm_size) {
        int r = vibe_media_read(vm_path, vm_woff + vm_wn, vm_win + vm_wn, (int)(vm_wfill - vm_wn));
        if (r == VIBE_MEDIA_PENDING)
            return 0;
        if (r < 0) {
            vm_gone = 1;
            return 0;
        }
        if (r == 0) {
            vm_size = vm_woff + vm_wn;             /* (shorter than stat said) */
            break;
        }
        vm_wn += (uint32_t)r;
    }
    vm_wfill = 0;
    return vm_at(off, n, got);
}
static int vm_open(const char *path)               /* 1 open, 0 not yet, -1 gone / a folder */
{
    uint64_t b = 0;
    int64_t t = 0;
    int r;
    if (path != vm_path)
        vm_scpy(vm_path, path, sizeof vm_path);
    if (vm_path[0] == VR_MEMP) {
        vm_size = vr_size;
        vm_woff = vm_wn = vm_wfill = 0;
        vm_gone = 0;
        return vr_size > 44u ? 1 : -1;
    }
    r = vibe_media_stat(vm_path, &b, &t);
    if (r == VIBE_MEDIA_PENDING)
        return 0;
    if (r != 1)
        return -1;
    vm_size = b;
    vm_woff = vm_wn = vm_wfill = 0;
    vm_gone = 0;
    return 1;
}

/* ---------------------------------------------------------------- writing a file ---------------------- */
static uint8_t vm_out[24576];
static uint32_t vm_on;
static int vm_wh;
static int vm_put(const void *d, uint32_t n)
{
    if (vm_on + n > sizeof vm_out)
        return 0;
    memcpy(vm_out + vm_on, d, n);
    vm_on += n;
    return 1;
}
static void vm_puts(const char *s) { vm_put(s, (uint32_t)strlen(s)); }
static void vm_putn(uint32_t v)
{
    char t[12];
    int i = 11;
    t[i] = 0;
    do
        t[--i] = (char)('0' + v % 10u);
    while ((v /= 10u) && i);
    vm_puts(t + i);
}
static int vm_flush(int all)                       /* 1 = drained enough, 0 = the host is busy, -1 = failed */
{
    while (vm_on && (all || vm_on > sizeof vm_out / 2u)) {
        uint32_t n = vm_on > 8192u ? 8192u : vm_on;
        int r = vibe_media_append(vm_wh, vm_out, (int)n);
        if (r == VIBE_MEDIA_PENDING)
            return 0;
        if (r < 0)
            return -1;
        memmove(vm_out, vm_out + n, vm_on - n);
        vm_on -= n;
    }
    return 1;
}

/* ---------------------------------------------------------------- the job ----------------------------- */
static uint32_t vm_step, vm_i, vm_j;               /* the job's step and counters */
static uint8_t vm_stop;                            /* (FILES: Back) stop after the object being written */
static uint32_t vm_written_ev;                     /* 1 = waiting for VIBE_MEDIA_EV_WRITTEN of vm_wh */
static uint32_t vm_nend;                           /* jobs ended (FILES: one that starts and ends between two frames) */
static int vm_wclose;                              /* (Auditor 2 M7) a write handle to close in v_media_poll, out of the lock */
static void vm_end(uint32_t err)
{
    vm_nend++;
    if (vm_wh) {                                   /* (closing may sync the file: never under the core's lock) */
        if (vm_wclose)
            vibe_media_close(vm_wclose, 0);
        vm_wclose = vm_wh;
        vm_wh = 0;
    }
    vm_st.err = (uint8_t)err;
    vm_st.busy = 0;
    vm_written_ev = 0;
    vm_st.what[0] = 0;
    if (err)
        vm_log("media: failed: ", VM_ERR[err]);
    else
        vm_log("media: done ", vm_st.path);
    ui.force = 1;
}
static int vm_start(uint32_t job)
{
    if (vm_st.busy || !web_booted)
        return 0;
    memset(&vm_st, 0, sizeof vm_st);
    vm_st.job = (uint8_t)job;
    vm_st.busy = 1;
    vm_step = vm_i = vm_j = vm_stop = 0;
    vm_on = 0;
    vm_wh = 0;
    return 1;
}
static void v_media_cancel(void)
{
    if (vm_st.busy)
        vm_end(VM_E_CANCEL);
}

/* ===================================================================== (1) the backup ===================== */
/* backup.js GROUPS: what a full backup holds (everything BK_LIST names among these), and the restore's groups */
static const uint8_t VM_G_SONGS[] = { 100, 51, 41, 42, 43, 44, 45, 46, 47, 48, 49, 99, 40 };   /* (2.5: the user's kits
                                                    * first; the tunings after the banks that name them) */
static const uint8_t VM_G_SOUNDS[] = { 6, 7, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 8, 9, 50 };
static const uint8_t VM_G_SAMPLES[] = { 32, 33, 34 };
static const uint8_t VM_G_GLOBAL[] = { 11, 10, 1, 96, 97 };   /* (97: GLO > VELO, Core PR #39; listed only where known) */
enum { VM_GR_SOUNDS = 1, VM_GR_SONGS = 2, VM_GR_GLOBAL = 4, VM_GR_SAMPLES = 8 };   /* backup.js ORDER, as bits */
#define VM_GR_DEFAULT (VM_GR_SOUNDS | VM_GR_SONGS | VM_GR_SAMPLES)   /* (the editor: the global settings off) */
static int vm_in(const uint8_t *a, uint32_t n, uint32_t id)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (a[i] == id)
            return 1;
    return 0;
}
static int vm_backup_id(uint32_t id)
{
    return vm_in(VM_G_SONGS, sizeof VM_G_SONGS, id) || vm_in(VM_G_SOUNDS, sizeof VM_G_SOUNDS, id) ||
           vm_in(VM_G_SAMPLES, sizeof VM_G_SAMPLES, id) || vm_in(VM_G_GLOBAL, sizeof VM_G_GLOBAL, id);
}
static uint8_t vm_b64c[3];                         /* base64: the bytes waiting for a group of three */
static uint32_t vm_b64n;
static void vm_b64_put(const uint8_t *d, uint32_t n, int last)
{
    uint32_t i;
    char q[4];
    for (i = 0; i < n || (last && vm_b64n); ) {
        if (i < n)
            vm_b64c[vm_b64n++] = d[i++];
        if (vm_b64n == 3u || (last && i >= n && vm_b64n)) {
            uint32_t k = vm_b64n, v = (uint32_t)vm_b64c[0] << 16 | (k > 1u ? (uint32_t)vm_b64c[1] << 8 : 0u) |
                                     (k > 2u ? vm_b64c[2] : 0u);
            q[0] = VM_B64[v >> 18];
            q[1] = VM_B64[(v >> 12) & 63u];
            q[2] = k > 1u ? VM_B64[(v >> 6) & 63u] : '=';
            q[3] = k > 2u ? VM_B64[v & 63u] : '=';
            vm_put(q, 4);
            vm_b64n = 0;
        }
    }
}
static uint32_t vm_bk_total, vm_bk_done, vm_bk_crc, vm_bk_obj;
static uint8_t vm_chunk[512];
static int v_media_backup(void)
{
    if (!vm_start(VM_BACKUP))
        return 0;
    vm_log("media: backup", "");
    return 1;
}
static void vm_backup_step(void)
{
    int r;
    if (vm_step == 0) {                            /* INFO, BK_LIST (the snapshot) */
        uint32_t i, k = 0;
        if (!vm_info() || !vm_bk_list()) {
            vm_end(VM_E_NODEVICE);
            return;
        }
        for (i = 0; i < vm_nlist; i++)             /* only what a full backup holds, in BK_LIST's order */
            if (vm_backup_id(vm_list[i].id))
                vm_list[k++] = vm_list[i];
        vm_nlist = k;
        vm_bk_total = 1;
        for (i = 0; i < vm_nlist; i++)
            vm_bk_total += vm_list[i].len;
        vm_bk_done = 0;
        vm_what("BACKUP", -1);
        vm_step = 1;
    }
    if (vm_step == 1) {                            /* the file */
        vm_wh = vibe_media_create("livenperf-backup.json", vm_st.path, sizeof vm_st.path);
        if (vm_wh == VIBE_MEDIA_PENDING) {
            vm_wh = 0;
            return;
        }
        if (vm_wh <= 0) {
            vm_wh = 0;
            vm_end(VM_E_NOWRITE);
            return;
        }
        vm_log("media: create ", vm_st.path);
        /* (2.0, QA VBF-FILES-1, coordinator: a backup with 2.0 songs says so in its format, so a VIBE 0.2 / 1.4.x
         * refuses the whole file, "NOT A VALID FILE", instead of writing part of it over its own songs) */
        vm_puts(vm_songver >= 5u ? "{\"format\":\"livenperf-backup-v5\"" : "{\"format\":\"livenperf-backup\"");
        vm_puts(",\"version\":2,\"kind\":\"full\",\"firmware\":\"");
        {
            uint32_t i;                            /* (the version string: printable ASCII, quotes and \ left out) */
            for (i = 0; vm_fwver[i]; i++)
                if (vm_fwver[i] >= 32 && vm_fwver[i] < 127 && vm_fwver[i] != '"' && vm_fwver[i] != '\\')
                    vm_put(&vm_fwver[i], 1);
        }
        vm_puts("\",\"songVer\":");
        vm_putn(vm_songver);
        vm_puts(",\"setVer\":");
        vm_putn(vm_setver);
        vm_puts(",\"livenperf\":\"" LNP_VERSION "\"");   /* (QA VBF-FILES-15: whose backup it is, FILES shows it) */
        vm_puts(",\"date\":null,\"from\":\"VIBE\",\"objects\":[");
        vm_i = 0;
        vm_j = 0;
        vm_step = 2;
    }
    while (vm_step == 2) {                         /* the objects, 16 reads a call at most */
        int k;
        r = vm_flush(0);
        if (r < 0) {
            vm_end(VM_E_GONE);
            return;
        }
        if (!r)
            return;
        for (k = 0; k < 16 && vm_on < sizeof vm_out / 2u; k++) {
            const vm_obj_t *o;
            if (vm_i >= vm_nlist) {
                vm_puts("]}");
                vm_step = 3;
                break;
            }
            o = &vm_list[vm_i];
            if (vm_j == 0u) {                      /* an object's start */
                if (vm_i)
                    vm_puts(",");
                vm_puts("{\"id\":");
                vm_putn(o->id);
                vm_puts(",\"len\":");
                vm_putn(o->len);
                vm_puts(",\"crc\":");
                vm_putn(o->crc);
                vm_puts(",\"data\":\"");
                vm_b64n = 0;
                vm_bk_crc = ~0u;
            }
            if (vm_j < o->len) {
                uint32_t n = o->len - vm_j > 256u ? 256u : o->len - vm_j;
                int got = vm_bk_get(o->id, vm_j, n, vm_chunk);
                if (got != (int)n) {
                    vm_end(got == -1 ? VM_E_CHANGED : VM_E_NODEVICE);
                    return;
                }
                vm_bk_crc = vm_crc(vm_bk_crc, vm_chunk, n);
                vm_b64_put(vm_chunk, n, 0);
                vm_j += n;
                vm_bk_done += n;
                vm_st.permille = (uint16_t)((uint64_t)vm_bk_done * 1000u / vm_bk_total);
            }
            if (vm_j >= o->len) {                  /* its end: the CRC as listed */
                vm_b64_put(0, 0, 1);
                vm_puts("\"}");
                if (~vm_bk_crc != o->crc) {
                    vm_end(VM_E_CHANGED);
                    return;
                }
                vm_i++;
                vm_j = 0;
            }
        }
    }
    if (vm_step == 3) {                            /* all out, closed; done when the host says it is written */
        r = vm_flush(1);
        if (r < 0) {
            vm_end(VM_E_GONE);
            return;
        }
        if (!r)
            return;
        vibe_media_close(vm_wh, 1);
        vm_written_ev = (uint32_t)vm_wh;
        vm_wh = 0;
        vm_st.permille = 1000;
        vm_logn("media: backup objects ", vm_nlist);
        vm_step = 4;                               /* (VIBE_MEDIA_EV_WRITTEN ends it) */
    }
}

/* ===================================================================== (1b) the restore =================== */
/* pass 1 reads the file once and notes where each object's data is (a JSON scanner that keeps nothing but that);
 * pass 2 writes them back in the editor's order, decoding the base64 from the file as it goes */
typedef struct { uint8_t have; uint32_t len, crc; uint64_t off, n64; } vm_ix_t;
static vm_ix_t vm_ix[128];
static struct {
    uint64_t pos;
    uint8_t depth, instr, esc, inkey, expect_key, objs_depth;
    uint8_t ctype[8];                              /* '{' or '[' per depth */
    char key[8][12];
    char sv[40];                                   /* a short string being read (a key, "format") */
    uint32_t svn, num, innum, numlen;
    uint8_t fmt_ok, ver_ok, ver_new;               /* ver_new: a version above ours (QA VBF-FILES-17) */
    char fw[24], from[8], lv[8];                   /* the file's "firmware", "from", "livenperf" (FILES shows them) */
    uint32_t sver, five;                           /* "songVer"; the format says v5 (QA VBF-FILES-15) */
    int cur_id;
    uint32_t cur_len, cur_crc;
    uint64_t data_off;
    uint8_t has_len, has_crc, has_data;
} vm_js;
static void vm_js_value_end(void)                  /* a scalar ended at the current depth */
{
    int d = vm_js.depth;
    const char *k = vm_js.key[d < 8 ? d : 7];
    if (d == 1 && !strcmp(k, "version") && vm_js.innum)
        vm_js.ver_ok = vm_js.num >= 1u && vm_js.num <= 2u;   /* (QA VBF-FILES-15: a newer one is told, not guessed) */
    if (d == 1 && !strcmp(k, "version") && vm_js.innum)
        vm_js.ver_new = vm_js.num > 2u;
    if (d == 1 && !strcmp(k, "songVer") && vm_js.innum)
        vm_js.sver = vm_js.num;
    if (d == 3 && vm_js.objs_depth == 2 && vm_js.innum) {
        if (!strcmp(k, "id"))
            vm_js.cur_id = vm_js.num < 128u ? (int)vm_js.num : -1;
        else if (!strcmp(k, "len"))
            vm_js.cur_len = vm_js.num, vm_js.has_len = 1;
        else if (!strcmp(k, "crc"))
            vm_js.cur_crc = vm_js.num, vm_js.has_crc = 1;
    }
    vm_js.innum = 0;
}
static int vm_js_feed(const uint8_t *p, uint32_t n)   /* 0 ok, -1 not this file */
{
    uint32_t i;
    for (i = 0; i < n; i++, vm_js.pos++) {
        uint8_t c = p[i];
        int d = vm_js.depth;
        if (vm_js.instr) {
            if (vm_js.esc) {
                vm_js.esc = 0;
                continue;
            }
            if (c == '\\') {
                vm_js.esc = 1;
                continue;
            }
            if (c != '"') {
                if (vm_js.svn < sizeof vm_js.sv - 1u)
                    vm_js.sv[vm_js.svn++] = (char)c;
                continue;
            }
            vm_js.instr = 0;
            vm_js.sv[vm_js.svn] = 0;
            if (vm_js.inkey) {
                vm_scpy(vm_js.key[d < 8 ? d : 7], vm_js.sv, 12);
                vm_js.inkey = 0;
            } else {
                const char *k = vm_js.key[d < 8 ? d : 7];
                if (d == 1 && !strcmp(k, "format"))
                    vm_js.fmt_ok = !strcmp(vm_js.sv, "livenperf-backup") || !strcmp(vm_js.sv, "livenperf-backup-v5");
                if (d == 1 && !strcmp(k, "format"))
                    vm_js.five = !strcmp(vm_js.sv, "livenperf-backup-v5");
                if (d == 1 && !strcmp(k, "livenperf"))
                    vm_scpy(vm_js.lv, vm_js.sv, sizeof vm_js.lv);
                if (d == 1 && !strcmp(k, "firmware"))
                    vm_scpy(vm_js.fw, vm_js.sv, sizeof vm_js.fw);
                if (d == 1 && !strcmp(k, "from"))
                    vm_scpy(vm_js.from, vm_js.sv, sizeof vm_js.from);
                if (d == 3 && vm_js.objs_depth == 2 && !strcmp(k, "data")) {
                    vm_js.has_data = 1;            /* (data_off noted at its opening quote) */
                    vm_ix[0].n64 = vm_js.pos - vm_js.data_off;   /* (kept for the object's end below) */
                }
            }
            continue;
        }
        if (vm_js.innum && !(c >= '0' && c <= '9'))
            vm_js_value_end();
        switch (c) {
        case '"':
            vm_js.instr = 1;
            vm_js.svn = 0;
            vm_js.inkey = d >= 1 && d <= 8 && vm_js.ctype[d - 1] == '{' && vm_js.expect_key;
            if (!vm_js.inkey && d == 3 && vm_js.objs_depth == 2 && !strcmp(vm_js.key[3], "data"))
                vm_js.data_off = vm_js.pos + 1u;
            vm_js.expect_key = 0;
            break;
        case '{':
        case '[':
            if (d >= 7)
                return -1;                         /* (Auditor 2: key[d + 1] stays in its 8; a backup goes 4 deep) */
            if (d == 0 && c != '{')
                return -1;
            if (c == '[' && d == 1 && !strcmp(vm_js.key[1], "objects"))
                vm_js.objs_depth = 2;
            vm_js.ctype[d] = c;
            vm_js.depth++;
            if (c == '{') {
                vm_js.expect_key = 1;
                vm_js.key[d + 1][0] = 0;
                if (d + 1 == 3 && vm_js.objs_depth == 2) {   /* an object of "objects" */
                    vm_js.cur_id = -1;
                    vm_js.has_len = vm_js.has_crc = vm_js.has_data = 0;
                }
            }
            break;
        case '}':
        case ']':
            if (!d)
                return -1;
            if (d == 3 && c == '}' && vm_js.objs_depth == 2) {   /* an object of "objects" ends */
                if (vm_js.cur_id >= 0 && vm_js.has_len && vm_js.has_crc && vm_js.has_data) {
                    vm_ix_t *x = &vm_ix[vm_js.cur_id];
                    x->have = 1;
                    x->len = vm_js.cur_len;
                    x->crc = vm_js.cur_crc;
                    x->off = vm_js.data_off;
                    x->n64 = vm_ix[0].n64;
                }
            }
            if (d == 2 && c == ']' && vm_js.objs_depth == 2)
                vm_js.objs_depth = 1;              /* (one "objects" only) */
            vm_js.depth--;
            break;
        case ',':
            if (d >= 1 && vm_js.ctype[d - 1] == '{')
                vm_js.expect_key = 1;
            break;
        default:
            if (c >= '0' && c <= '9') {
                if (!vm_js.innum) {
                    vm_js.innum = 1;
                    vm_js.num = 0;
                }
                vm_js.num = vm_js.num * 10u + (uint32_t)(c - '0');
            }
            break;
        }
    }
    return 0;
}
/* the restore's plan: the ids in the editor's order (backup.js ORDER: sounds, songs, global, samples) */
static uint8_t vm_plan[64], vm_nplan;
static uint32_t vm_groups;
static void vm_plan_add(const uint8_t *ids, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (vm_ix[ids[i]].have && vm_nplan < sizeof vm_plan)
            vm_plan[vm_nplan++] = ids[i];
}
static uint8_t vm_rs_prep, vm_rs_ready;
static char vm_smpname[3][9];                      /* the file's USR1..3 names (FILES' SAMPLES row) */
static int v_media_restore_commit(const char *path, uint32_t groups);
static int v_media_restore(const char *path, uint32_t groups)
{
    if (!vm_start(VM_RESTORE))
        return 0;
    vm_scpy(vm_st.path, path, sizeof vm_st.path);
    vm_groups = groups ? groups : VM_GR_DEFAULT;
    vm_rs_prep = 0;
    vm_rs_ready = 0;
    vm_log("media: restore ", path);
    return 1;
}
static int v_media_restore_prep(const char *path)  /* (FILES) the file's index and its samples' names, nothing written */
{
    if (!v_media_restore(path, 0))
        return 0;
    vm_rs_prep = 1;
    return 1;
}
static int v_media_restore_commit(const char *path, uint32_t groups)   /* the index read before: write */
{
    if (!vm_rs_ready || !vm_start(VM_RESTORE))
        return 0;
    vm_scpy(vm_st.path, path, sizeof vm_st.path);
    vm_scpy(vm_path, path, sizeof vm_path);
    vm_groups = groups ? groups : VM_GR_DEFAULT;
    vm_rs_prep = 0;
    vm_step = 2;
    vm_log("media: restore ", path);
    return 1;
}
/* decoding an object's base64 from the file: up to max bytes into out (0 = not here yet; -1 gone / bad) */
static uint64_t vm_dpos;                           /* the next base64 character in the file */
static uint32_t vm_dacc, vm_dbits;
static int vm_b64_read(uint64_t end, uint8_t *out, uint32_t max)
{
    uint32_t o = 0, got, i;
    const uint8_t *p;
    while (o < max && vm_dpos < end) {
        uint32_t want = (uint32_t)(end - vm_dpos > 4096u ? 4096u : end - vm_dpos);
        p = vm_at(vm_dpos, want, &got);
        if (!p)
            return vm_gone ? -1 : (int)o;
        if (!got)
            return -1;
        for (i = 0; i < got && o < max; i++) {
            int v = vm_b64v(p[i]);
            if (v < 0) {
                if (p[i] == '=')
                    continue;
                return -1;
            }
            vm_dacc = vm_dacc << 6 | (uint32_t)v;
            vm_dbits += 6u;
            if (vm_dbits >= 8u) {
                vm_dbits -= 8u;
                out[o++] = (uint8_t)(vm_dacc >> vm_dbits);
            }
        }
        vm_dpos += i;
    }
    if (o < max && vm_dpos >= end)
        return -1;                                 /* (Auditor 2 B3) the object's base64 ended short: a bad file, not "later" */
    return (int)o;
}
static uint8_t vm_obj[4096];                       /* an object's next piece (and a sample's header) */
static uint32_t vm_objn, vm_rs_id, vm_rs_pos, vm_rs_songs_failed;
static uint8_t vm_hdr[512];
static uint32_t vm_rs_conv;                        /* skipped: the web editor would convert them */
static void vm_rs_skip(uint32_t id, const char *why)
{
    vm_st.skipped++;
    if (why[13] == 'o')                            /* ("media: skip (older ..." / "(other ...") */
        vm_rs_conv++;
    vm_logn(why, id);
}
/* (QA VBF-FILES-2 / -5, coordinator 17-dic: "validate the whole file before writing; nothing written if anything fails")
 * Pass 2, before the first write: every planned object read again, its CRC against the file's, and what the unit's own
 * commit would refuse checked the same way (the core's own checks, called read-only on a copy): the song banks
 * (lnp_bk_bank_ok, after lnp_bk_gone_songs as the commit does), the setlist, a USER bank, the FM6 bank, the SYN kits, a
 * sample's header, zones and data CRC (ed_smp_end's). Objects bigger than the buffer: CRC only (and a sample's header) */
#define VM_VBUF 16384u
static uint8_t vm_vbuf[VM_VBUF];
/* (QA VBF-FILES-13) an object is read whole into RAM before its BEGIN: a drive pulled while it is read leaves the unit's
 * object as it was; once it is begun nothing comes from the drive (a sample slot, the biggest: SMP_USER_SIZE) */
#define VM_STG SMP_USER_SIZE
static uint8_t vm_stg[VM_STG];
static uint32_t vm_ld;
static uint32_t vm_vq, vm_vpos, vm_vcrc, vm_vdcrc, vm_checked;
static uint32_t vm_song_bank_len(void)
{
    uint32_t bank = 0, k;
    for (k = 41; k <= 49u; k++) {
        const vm_obj_t *s = vm_listed(k);
        if (s && s->len)
            bank = s->len;
    }
    return bank;
}
static int vm_obj_ok(uint32_t id, uint32_t n)       /* 1: the unit would take it (vm_vbuf holds it whole, n <= VM_VBUF) */
{
    const vm_obj_t *u = vm_listed(id);
    if (id >= 41u && id <= 49u) {
        uint32_t bank = vm_song_bank_len();
        int ok;
        if (!u || (bank && n != bank) || n != LNP_BANK_LEN)
            return 1;                              /* (skipped in the writing: another layout) */
        lnp_bk_gone_songs((lnp_csong_t *)(void *)vm_vbuf, n);
        ok = lnp_bk_bank_ok((const lnp_csong_t *)(const void *)vm_vbuf, n);
        lnp_bk_gone = 0;
        return ok;
    }
    if (id == 40u) {
        memset(vm_vbuf + n, 0, VM_VBUF - n);
        return lnp_bk_set_ok((const lnp_setobj_t *)(const void *)vm_vbuf, n);
    }
    if (id >= LNP_BK_UB0 && id < LNP_BK_UB0 + UP_NBANK) {
        const up_bank_t *ub = (const up_bank_t *)(const void *)vm_vbuf;
        const up_crec_t *r = ub->r;
        uint32_t k;
        if (!u || (u->len && u->len != n) || n != sizeof *ub)
            return 1;
        if (!up_bank_ok(ub, (int)n))
            return 0;
        lnp_bk_gone_user((up_bank_t *)(void *)vm_vbuf, n);
        lnp_bk_gone = 0;
        for (k = 0; k < UP_PER_BANK; k++, r++)
            if (r->used && (!up_cvalid(r) || !lnp_bk_txt(r->name, sizeof r->name)))
                return 0;
        return 1;
    }
    if (id == 100u)                                /* (2.5) the user's kits, the banks' tunings: lnp_bk.c's own rule */
        return n == LNP_UKT_BLK && lnp_ukt_ok(vm_vbuf);
    if (id == 99u) {
        uint32_t mg;
        memcpy(&mg, vm_vbuf, 4);
        return n == LNP_DTW_BLK && mg == LNP_DTW_MAGIC;
    }
    if (id == 8u)                                  /* (editor.c ed_bk_commit: another length refused too) */
        return n == sizeof(fm6_bank_t) && fm6_bank_valid((const fm6_bank_t *)(const void *)vm_vbuf);
    if (id == 9u)
        return n == sizeof(dsu_bank_t) && dsu_valid((const dsu_bank_t *)(const void *)vm_vbuf);
    return 1;
}
static int vm_smp_hdr_ok(uint32_t k, const smp_user_hdr_t *h, uint32_t n)
{
    uint32_t i;
    if (n < SMP_USER_DATA || h->magic != SMP_USER_MAGIC || h->version != 1 || !h->nz || h->nz > 16u ||
        h->data_len > SMP_USER_LEN(k) - SMP_USER_DATA || h->data_len > n - SMP_USER_DATA)
        return 0;
    for (i = 0; i < h->nz; i++)
        if (!smp_zone_ok(&h->zone[i], h->data_len))
            return 0;
    return 1;
}
static int vm_check_step(void)                     /* 1: done, all good; 0: more later; -1: ended (vm_end called) */
{
    int t;
    for (t = 0; t < 16; t++) {
        uint32_t id, want, at;
        const vm_ix_t *x;
        int n, smp;
        uint8_t *dst;
        if (vm_stop) {
            vm_end(VM_E_CANCEL);
            return -1;
        }
        if (vm_vq >= vm_nplan)
            return 1;
        id = vm_plan[vm_vq];
        x = &vm_ix[id];
        smp = id >= 32u && id <= 34u;
        if (!x->len || !x->have || (smp && (id - 32u >= vm_slots || !vm_slot_room[id - 32u] || x->len > vm_slot_room[id - 32u]))) {
            vm_vq++, vm_vpos = 0;                  /* (nothing to write, or skipped in the writing) */
            continue;
        }
        if (!vm_vpos) {
            vm_dpos = x->off;
            vm_dacc = vm_dbits = 0;
            vm_vcrc = vm_vdcrc = ~0u;
        }
        at = vm_vpos < VM_VBUF ? vm_vpos : VM_VBUF;   /* (past the buffer: read into its last 4 KB, CRC only) */
        if (at > VM_VBUF - 4096u)
            at = VM_VBUF - 4096u;
        dst = vm_vbuf + (x->len <= VM_VBUF ? vm_vpos : (vm_vpos < VM_VBUF - 4096u ? vm_vpos : VM_VBUF - 4096u));
        want = x->len - vm_vpos > 4096u ? 4096u : x->len - vm_vpos;
        n = vm_b64_read(x->off + x->n64, dst, want);
        if (n < 0) {
            vm_end(vm_gone ? VM_E_GONE : VM_E_DAMAGED);
            return -1;
        }
        if (!n)
            return 0;                              /* (not here yet) */
        vm_vcrc = vm_crc(vm_vcrc, dst, (uint32_t)n);
        if (smp) {                                 /* the sample's data CRC (the header's), from +512 */
            uint32_t a = vm_vpos, b = vm_vpos + (uint32_t)n;
            if (b > SMP_USER_DATA) {
                uint32_t s0 = a > SMP_USER_DATA ? a : SMP_USER_DATA;
                const smp_user_hdr_t *h = (const smp_user_hdr_t *)(const void *)vm_vbuf;
                uint32_t e = SMP_USER_DATA + h->data_len;
                if (s0 < e)
                    vm_vdcrc = vm_crc(vm_vdcrc, dst + (s0 - a), (b < e ? b : e) - s0);
            }
        }
        vm_vpos += (uint32_t)n;
        (void)at;
        if (vm_vpos < x->len)
            continue;
        if (~vm_vcrc != x->crc) {
            vm_logn("media: check: CRC ", id);
            vm_end(VM_E_DAMAGED);
            return -1;
        }
        if (smp) {
            const smp_user_hdr_t *h = (const smp_user_hdr_t *)(const void *)vm_vbuf;
            if (!vm_smp_hdr_ok(id - 32u, h, x->len) || ~vm_vdcrc != h->crc) {
                vm_logn("media: check: sample ", id);
                vm_end(VM_E_DAMAGED);
                return -1;
            }
        } else if (x->len <= VM_VBUF && !vm_obj_ok(id, x->len)) {
            vm_logn("media: check: refused ", id);
            vm_end(VM_E_DAMAGED);
            return -1;
        }
        vm_vq++, vm_vpos = 0;
    }
    return 0;
}
static void vm_restore_step(void)
{
    uint32_t got, i;
    const uint8_t *p;
    if (vm_step == 0) {                            /* open */
        int r = vm_open(vm_st.path);
        if (!r)
            return;
        if (r < 0) {
            vm_end(VM_E_GONE);
            return;
        }
        memset(vm_ix, 0, sizeof vm_ix);
        memset(&vm_js, 0, sizeof vm_js);
        vm_what("READING", -1);
        vm_step = 1;
    }
    if (vm_step == 1) {                            /* pass 1: the index */
        int k;
        for (k = 0; k < 16; k++) {
            if (vm_js.pos >= vm_size) {
                if (!vm_js.fmt_ok || !vm_js.ver_ok || vm_js.depth) {
                    vm_end(vm_js.fmt_ok && vm_js.ver_new && !vm_js.depth ? VM_E_REFUSED : VM_E_BADFILE);   /* (a newer version: told; none or 0: not one, QA VBF-FILES-17) */
                    return;
                }
                vm_step = vm_rs_prep ? 20u : 2u;
                vm_i = 32;
                memset(vm_smpname, 0, sizeof vm_smpname);
                break;
            }
            p = vm_at(vm_js.pos, (uint32_t)(vm_size - vm_js.pos > 4096u ? 4096u : vm_size - vm_js.pos), &got);
            if (!p) {
                if (vm_gone)
                    vm_end(VM_E_GONE);
                return;
            }
            if (!got || vm_js_feed(p, got) < 0) {
                vm_end(VM_E_BADFILE);
                return;
            }
            vm_st.permille = (uint16_t)(vm_js.pos * 100u / (vm_size ? vm_size : 1u));
        }
    }
    while (vm_step == 20) {                        /* (FILES) the samples' names: their headers' bytes 8..15 */
        uint8_t h[16];
        int n;
        if (vm_stop) {
            vm_end(VM_E_CANCEL);
            return;
        }
        if (vm_i > 34u) {
            vm_rs_ready = 1;
            vm_st.permille = 1000;
            vm_end(VM_OK);
            return;
        }
        if (vm_ix[vm_i].have && vm_ix[vm_i].len >= 16u) {
            vm_dpos = vm_ix[vm_i].off;
            vm_dacc = vm_dbits = 0;
            n = vm_b64_read(vm_ix[vm_i].off + vm_ix[vm_i].n64, h, 16);
            if (n < 0) {
                vm_end(vm_gone ? VM_E_GONE : VM_E_BADFILE);
                return;
            }
            if (n < 16)
                return;                            /* (not here yet) */
            for (n = 0; n < 8 && h[8 + n] >= 32u && h[8 + n] < 127u; n++)
                vm_smpname[vm_i - 32u][n] = (char)h[8 + n];
        }
        vm_i++;
    }
    if (vm_step == 2) {                            /* the plan, against what this unit has */
        if (!vm_bk_list() || !vm_smp_info()) {
            vm_end(VM_E_NODEVICE);
            return;
        }
        vm_nplan = 0;
        if (vm_groups & VM_GR_SOUNDS)
            vm_plan_add(VM_G_SOUNDS, sizeof VM_G_SOUNDS);
        if (vm_groups & VM_GR_SONGS)
            vm_plan_add(VM_G_SONGS, sizeof VM_G_SONGS);
        if (vm_groups & VM_GR_GLOBAL)
            vm_plan_add(VM_G_GLOBAL, sizeof VM_G_GLOBAL);
        if (vm_groups & VM_GR_SAMPLES)
            vm_plan_add(VM_G_SAMPLES, sizeof VM_G_SAMPLES);
        vm_rs_songs_failed = 0;
        vm_rs_conv = 0;
        vm_checked = vm_vq = vm_vpos = 0;
        vm_what("CHECKING", -1);
        vm_i = 0;
        vm_step = 3;
        vm_logn("media: restore objects ", vm_nplan);
    }
    while (vm_step == 3 || vm_step == 4 || vm_step == 5) {
        const vm_ix_t *x;
        const vm_obj_t *u;
        uint32_t id, rc;
        if (vm_step == 3) {                        /* the next object: may it go? */
            if (vm_stop && vm_i < vm_nplan) {
                vm_end(VM_E_CANCEL);
                return;
            }
            if (vm_i >= vm_nplan) {
                vm_st.permille = 1000;
                vm_end(VM_OK);
                return;
            }
            if (!vm_i) {                           /* (QA VBF-FILES-4: any object short of its data, the whole file
                                                    * refused before anything is written) */
                uint32_t q;
                for (q = 0; q < vm_nplan; q++) {
                    const vm_ix_t *z = &vm_ix[vm_plan[q]];
                    if (z->len && z->n64 < (uint64_t)(z->len / 3u) * 4u + (z->len % 3u ? z->len % 3u + 1u : 0u)) {
                        vm_end(VM_E_BADFILE);
                        return;
                    }
                }
                if (!vm_checked) {                 /* (QA VBF-FILES-2 / -5) the whole file checked first */
                    int r = vm_check_step();
                    if (r < 0)
                        return;
                    if (!r)
                        return;                    /* (on at the next call; vm_i still 0) */
                    vm_checked = 1;
                    vm_what("WRITING", -1);
                }
            }
            vm_st.permille = (uint16_t)(100u + vm_i * 900u / vm_nplan);
            id = vm_rs_id = vm_plan[vm_i++];
            x = &vm_ix[id];
            u = vm_listed(id);
            if (id == 6u || id == 7u) {            /* 0.9's USER banks: a 1.0+ unit refuses them (the editor converts) */
                if (x->len)
                    vm_rs_skip(id, "media: skip (older file: the web editor converts it) ");
                continue;
            }
            if (id >= 52u && id <= 61u) {          /* the USER banks: in this unit's layout only */
                if (!u) {
                    if (x->len)
                        vm_rs_skip(id, "media: skip (no such bank here) ");
                    continue;
                }
                if (u->len && x->len && u->len != x->len) {
                    vm_rs_skip(id, "media: skip (other layout: the web editor converts it) ");
                    continue;
                }
                if (!x->len && (!vm_ix[id].have || !u->len))
                    continue;                      /* (not in the file, or empty on both sides) */
            }
            if (id >= 41u && id <= 49u) {          /* the song banks: this unit's layout; an empty one as zeros */
                uint32_t bank = 0, k;
                for (k = 41; k <= 49u; k++) {
                    const vm_obj_t *s = vm_listed(k);
                    if (s && s->len)
                        bank = s->len;
                }
                if (!u) {
                    if (x->len)
                        vm_rs_skip(id, "media: skip (no such song bank here) ");
                    continue;
                }
                if (x->len && bank && x->len != bank) {
                    vm_rs_skip(id, "media: skip (other song layout: the web editor converts it) ");
                    vm_rs_songs_failed = 1;
                    continue;
                }
                if (!x->len && !bank)
                    continue;                      /* (nothing saved on either side) */
            }
            if (id == 40u && (!x->len || vm_rs_songs_failed)) {   /* the setlist: never one without its songs */
                if (vm_rs_songs_failed)
                    vm_rs_skip(id, "media: skip (its songs were not written) ");
                continue;
            }
            if ((id == 51u || id == 8u || id == 9u || id == 50u || (id >= 1u && id <= 11u) || id == 96u || id == 97u) && !x->len)
                continue;                          /* (none in the file: the unit's stays) */
            if (id >= 32u && id <= 34u) {          /* a sample slot */
                uint32_t k = id - 32u;
                if (k >= vm_slots || !vm_slot_room[k]) {
                    if (x->len)
                        vm_rs_skip(id, "media: skip (no such sample slot here) ");
                    continue;
                }
                if (x->len > vm_slot_room[k]) {
                    vm_rs_skip(id, "media: skip (too long for this slot) ");
                    continue;
                }
                if (!x->len) {
                    rc = vm_smp(14u, k, 0, 0, 0);
                    if (rc) {
                        vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
                        return;
                    }
                    vm_st.written++;
                    continue;
                }
            }
            vm_dpos = x->off;
            vm_dacc = vm_dbits = 0;
            vm_rs_pos = vm_ld = 0;
            vm_what("WRITING", -1);
            vm_step = 4;
            if (((id >= 41u && id <= 49u) || (id >= 52u && id <= 61u)) && !x->len) {
                /* an empty bank: the unit's length of zeros (QA VBF-FILES-6: a USER bank the file lists empty empties
                 * the unit's, as the editor's backup.js does) */
                vm_step = 5;
            }
        }
        id = vm_rs_id;
        x = &vm_ix[id];
        if (vm_step == 5) {                        /* an empty song / USER bank: written as zeros */
            uint32_t bank = 0, k, crc = ~0u;
            for (k = 41; k <= 49u; k++) {
                const vm_obj_t *s = vm_listed(k);
                if (s && s->len)
                    bank = s->len;
            }
            if (id >= 52u) {
                const vm_obj_t *s = vm_listed(id);
                bank = s ? s->len : 0u;
            }
            {   /* (QA VBF-FILES-6 re-test) a 1.4 USER bank (UPB3, 4 + 42 x 90 B) is its magic and 42 empty records,
                 * as the editor's encodeUpBank3([]); zeros alone are refused */
                int up3 = id >= 52u && bank == 4u + 42u * 90u;
                for (k = 0; k < bank; k += 256u) {
                    memset(vm_obj, 0, 256);
                    if (!k && up3)
                        vm_obj[0] = 0x55, vm_obj[1] = 0x50, vm_obj[2] = 0x42, vm_obj[3] = 0x33;
                    crc = vm_crc(crc, vm_obj, bank - k > 256u ? 256u : bank - k);
                }
                rc = vm_bk_put(0, id, bank, ~crc, 0, 0);
                for (k = 0; !rc && k < bank; k += 256u) {
                    memset(vm_obj, 0, 256);
                    if (!k && up3)
                        vm_obj[0] = 0x55, vm_obj[1] = 0x50, vm_obj[2] = 0x42, vm_obj[3] = 0x33;
                    rc = vm_bk_put(1, id, k, 0, vm_obj, bank - k > 256u ? 256u : bank - k);
                }
            }
            if (!rc)
                rc = vm_bk_put(2, id, 0, 0, 0, 0);
            if (rc == 3u || rc == 6u || rc == 99u) {
                vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
                return;
            }
            if (rc) {
                vm_st.failed++;
                if (id <= 49u)
                    vm_rs_songs_failed = 1;
                vm_logn("media: refused ", id);
            } else
                vm_st.written++;
            vm_step = 3;
            continue;
        }
        if (vm_step == 4) {                        /* an object from the file, 8 pieces a call */
            int smp = id >= 32u && id <= 34u, k;
            if (vm_stop) {                         /* (Auditor 2 B3) Back stops it here too */
                if (!smp && vm_rs_pos)
                    vm_bk_put(3, id, 0, 0, 0, 0);
                vm_end(VM_E_CANCEL);
                return;
            }
            if (vm_rs_pos == 0u && ((smp && x->len < 512u) || x->n64 < (uint64_t)(x->len / 3u) * 4u + (x->len % 3u ? x->len % 3u + 1u : 0u))) {
                vm_end(VM_E_BADFILE);              /* (Auditor 2 B3) short data: refused before SMP_BEGIN empties the slot */
                return;
            }
            if (vm_rs_pos == 0u && x->len <= VM_STG && vm_ld < x->len) {   /* (QA VBF-FILES-13) read it all first */
                int t;
                for (t = 0; t < 16 && vm_ld < x->len; t++) {
                    int n = vm_b64_read(x->off + x->n64, vm_stg + vm_ld, x->len - vm_ld > 4096u ? 4096u : x->len - vm_ld);
                    if (n < 0) {
                        vm_end(vm_gone ? VM_E_GONE : VM_E_BADFILE);   /* (nothing begun: the unit's stays) */
                        return;
                    }
                    if (!n)
                        return;                    /* (not here yet) */
                    vm_ld += (uint32_t)n;
                }
                if (vm_ld < x->len)
                    return;
            }
            if (vm_rs_pos == 0u) {
                rc = smp ? vm_smp(11u, id - 32u, 0, 0, 0) : vm_bk_put(0, id, x->len, x->crc, 0, 0);
                if (rc) {
                    if (rc == 3u || rc == 6u || rc == 99u) {
                        vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
                        return;
                    }
                    vm_st.skipped++;               /* (rc 5 / 1: this firmware does not know it) */
                    vm_logn("media: not here ", id);
                    vm_step = 3;
                    continue;
                }
            }
            for (k = 0; k < 8 && vm_rs_pos < x->len; k++) {
                uint32_t want = x->len - vm_rs_pos > 256u ? 256u : x->len - vm_rs_pos;
                int n;
                if (smp && vm_rs_pos < 512u)
                    want = 512u - vm_rs_pos;       /* (a sample: its header first, kept for SMP_END) */
                if (x->len <= VM_STG)               /* (staged: from RAM) */
                    memcpy(vm_obj, vm_stg + vm_rs_pos, want), n = (int)want;
                else
                    n = vm_b64_read(x->off + x->n64, vm_obj, want);
                if (n < 0) {
                    if (!smp)
                        vm_bk_put(3, id, 0, 0, 0, 0);
                    vm_end(vm_gone ? VM_E_GONE : VM_E_BADFILE);
                    return;
                }
                if ((uint32_t)n < want) {          /* (not here yet: what came is kept as decoded state) */
                    if (n) {                       /* the decoder moved: put the bytes back by rewinding */
                        /* (simplest: never take a partial piece – rewind to the piece's start) */
                    }
                    vm_dpos = x->off + (uint64_t)((vm_rs_pos / 3u) * 4u);
                    vm_dacc = vm_dbits = 0;
                    if (vm_rs_pos % 3u) {          /* (the piece did not start on a group: re-read to it) */
                        uint8_t t[3];
                        int m = vm_b64_read(x->off + x->n64, t, vm_rs_pos % 3u);
                        if (m != (int)(vm_rs_pos % 3u)) {
                            vm_dpos = x->off + (uint64_t)((vm_rs_pos / 3u) * 4u);   /* (retry from the group) */
                            vm_dacc = vm_dbits = 0;
                            vm_rs_pos -= vm_rs_pos % 3u;
                        }
                    }
                    return;
                }
                if (smp && vm_rs_pos < 512u) {
                    memcpy(vm_hdr + vm_rs_pos, vm_obj, (uint32_t)n);
                    vm_rs_pos += (uint32_t)n;
                    continue;
                }
                rc = smp ? vm_smp(12u, id - 32u, vm_rs_pos, vm_obj, (uint32_t)n)
                         : vm_bk_put(1, id, vm_rs_pos, 0, vm_obj, (uint32_t)n);
                if (rc) {
                    if (!smp)
                        vm_bk_put(3, id, 0, 0, 0, 0);
                    vm_end(rc == 99u ? VM_E_NODEVICE : smp && rc == 4u ? VM_E_BUSY : VM_E_FLASH);
                    return;
                }
                vm_rs_pos += (uint32_t)n;
            }
            if (vm_rs_pos < x->len)
                return;                            /* (on at the next call) */
            rc = smp ? vm_smp(13u, id - 32u, 0, vm_hdr, 480u) : vm_bk_put(2, id, 0, 0, 0, 0);
            if (rc == 99u || (!smp && (rc == 3u || rc == 6u))) {   /* (QA VBF-FILES-5: SMP_END's 3 is its CRC, a
                                                    * refused object, not "playing") */
                vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
                return;
            }
            if (rc) {
                vm_st.failed++;
                if (id >= 41u && id <= 49u)
                    vm_rs_songs_failed = 1;
                vm_logn("media: refused ", id);
            } else {
                vm_st.written++;
                vm_logn("media: restored ", id);
            }
            vm_step = 3;
            return;                                /* (one object a call: the screen keeps moving) */
        }
    }
    (void)i;
}

/* ===================================================================== (2) a WAV / AIFF into USR1..3 ======= */
#define VM_RATE 22050u
#define VM_SLOT 0x14000u
#define VM_MAXS (2u * (VM_SLOT - 512u))            /* the most samples a slot takes */
static float vm_y[VM_MAXS];                        /* the sound at 22,050 Hz, trimmed (pass 2) */
static uint8_t vm_img[VM_SLOT];                    /* the slot: header, 0xFF, ADPCM from 512 */
static struct {
    uint32_t slot, root, loop, room;
    uint32_t fmt, ch, sr, bits, bps, le, aiff;     /* fmt: 1 PCM, 3 float */
    uint64_t data, nfr;                            /* the frames' offset, how many */
    uint64_t f;                                    /* the next frame to read */
    /* the resampler (samples.js resample: a moving average over k, then linear interpolation) */
    uint32_t k;
    double step, p, ring[64];                      /* ring: the last input frames, by index & 63 */
    uint64_t yi;                                   /* outputs given */
    uint32_t pass;                                 /* 1 the peak, 2 trim and keep */
    double pk, th;
    uint64_t a, b, kept;                           /* first / last+1 above the threshold; samples kept in vm_y */
    uint32_t len, dlen, wpos, F;                   /* F: the fade at a cut end (441 samples), 0 none */
    uint64_t tlen;                                 /* trimmed length (pass 2) */
    uint8_t prep, ready;                           /* prep: stop after the analysis (FILES shows it first) */
    uint64_t est;                                  /* outputs expected (the envelope's scale) */
    uint8_t env[440];                              /* the sound's outline, 440 columns, 0..255 of its peak (pass 1) */
    char name[12];
    uint8_t notrim;                                /* (RECORD SAMPLE by bars: the take as it is, its length the loop's) */
} vm_w;
static int vm_isdigit(char c) { return c >= '0' && c <= '9'; }
static uint32_t vm_root_from_name(const char *s)   /* samples.js rootFromName: "C#3", "Bb-1" -> MIDI; else 60 */
{
    int i;
    for (i = 0; s[i]; i++) {
        static const int8_t NOTE[7] = { 9, 11, 0, 2, 4, 5, 7 };   /* A..G */
        int j = i + 1, acc = 0, n;
        char c = s[i];
        if (c < 'A' || c > 'G')
            continue;
        if (i && ((s[i - 1] >= 'A' && s[i - 1] <= 'Z') || (s[i - 1] >= 'a' && s[i - 1] <= 'z')))
            continue;
        if (s[j] == '#')
            acc = 1, j++;
        else if (s[j] == 'b')
            acc = -1, j++;
        n = 1;
        if (s[j] == '-')
            n = -1, j++;
        if (!vm_isdigit(s[j]) || vm_isdigit(s[j + 1]))
            continue;
        n = NOTE[c - 'A'] + acc + (n * (s[j] - '0') + 1) * 12;
        return n < 0 ? 0u : n > 127 ? 127u : (uint32_t)n;
    }
    return 60;
}
static const char *vm_base(const char *path)       /* the file's name, without folders */
{
    const char *b = path, *s;
    for (s = path; *s; s++)
        if (*s == '/')
            b = s + 1;
    return b;
}
/* root: 0..127, or -1 = from the file's name (as the editor does); loop: 0 one shot, 1 loop */
static int v_media_wav(const char *path, int slot, int root, int loop)
{
    char stem[256];
    int n, i, o = 0;
    if (slot < 0 || slot > 2 || !vm_start(VM_WAV))
        return 0;
    vm_scpy(vm_st.path, path, sizeof vm_st.path);
    memset(&vm_w, 0, sizeof vm_w);
    vm_w.slot = (uint32_t)slot;
    vm_w.loop = loop ? 1u : 0u;
    n = vm_scpy(stem, vm_base(path), sizeof stem);
    for (i = n - 1; i > 0; i--)                    /* (the extension off: the last dot) */
        if (stem[i] == '.') {
            stem[i] = 0;
            break;
        }
    vm_w.root = root >= 0 && root < 128 ? (uint32_t)root : vm_root_from_name(stem);
    for (i = 0; stem[i] && o < 8; i++) {           /* app.js: upper case, A-Z 0-9 only, 8, else "SAMPLE" */
        char c = stem[i];
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 32);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            vm_w.name[o++] = c;
    }
    vm_w.name[o] = 0;
    if (!o)
        vm_scpy(vm_w.name, "SAMPLE", sizeof vm_w.name);
    vm_log("media: wav ", path);
    return 1;
}
/* FILES: analyse first (the outline, the trimmed length), write when SAVE says so */
static int v_media_wav_prep(const char *path)
{
    if (!v_media_wav(path, 0, -1, 0))
        return 0;
    vm_w.prep = 1;
    return 1;
}
static int v_media_wav_commit(int slot, int root, int loop)
{
    char p[VIBE_MEDIA_PATH];
    if (!vm_w.ready || slot < 0 || slot > 2)
        return 0;
    vm_scpy(p, vm_st.path, sizeof p);
    if (!vm_start(VM_WAV))
        return 0;
    vm_scpy(vm_st.path, p, sizeof vm_st.path);
    vm_w.slot = (uint32_t)slot;
    vm_w.root = (uint32_t)(root < 0 ? 0 : root > 127 ? 127 : root);
    vm_w.loop = loop ? 1u : 0u;
    vm_w.prep = 0;
    vm_step = 10;
    vm_log("media: wav to slot ", p);
    return 1;
}
static uint32_t vm_le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t vm_le32(const uint8_t *p) { return vm_le16(p) | vm_le16(p + 2) << 16; }
static uint32_t vm_be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t vm_be32(const uint8_t *p) { return vm_be16(p) << 16 | vm_be16(p + 2); }
static int vm_id4(const uint8_t *p, const char *s) { return p[0] == s[0] && p[1] == s[1] && p[2] == s[2] && p[3] == s[3]; }
static double vm_pow2(int e)
{
    double r = 1.0;
    while (e > 0)
        r *= 2.0, e--;
    while (e < 0)
        r *= 0.5, e++;
    return r;
}
static double vm_round(double v) { return v < 0 ? -(double)(int64_t)(-v + 0.5) : (double)(int64_t)(v + 0.5); }
static uint32_t vm_rate(double v)                  /* (Auditor 2 M3, item 5) an AIFF's rate: 0 (refused) out of 1 kHz..384 kHz */
{
    return v >= 1000.0 && v <= 384000.0 ? (uint32_t)vm_round(v) : 0u;
}
static uint32_t vm_pyround(double v)               /* Python's round: halves to even */
{
    uint32_t f = (uint32_t)v;
    double r = v - f;
    return r > 0.5 ? f + 1u : r < 0.5 ? f : (f & 1u ? f + 1u : f);
}
/* the header: chunks, at most 64 of them; 1 = known, 0 = not yet, -1 not a file we take */
static uint64_t vm_hpos;
static int vm_wav_header(void)
{
    uint32_t got;
    const uint8_t *p;
    int k;
    if (!vm_hpos) {
        p = vm_at(0, 12, &got);
        if (!p)
            return vm_gone ? -1 : 0;
        if (got < 12u)
            return -1;
        if (vm_id4(p, "RIFF") && vm_id4(p + 8, "WAVE"))
            vm_w.aiff = 0;
        else if (vm_id4(p, "FORM") && (vm_id4(p + 8, "AIFF") || vm_id4(p + 8, "AIFC")))
            vm_w.aiff = vm_id4(p + 8, "AIFC") ? 2u : 1u;
        else
            return -1;
        vm_hpos = 12;
    }
    for (k = 0; k < 64 && vm_hpos + 8u <= vm_size; k++) {
        uint32_t n;
        p = vm_at(vm_hpos, 48, &got);              /* (the chunk's header and the start of its body) */
        if (!p)
            return vm_gone ? -1 : 0;
        if (got < 8u)
            break;
        n = vm_w.aiff ? vm_be32(p + 4) : vm_le32(p + 4);
        if (!vm_w.aiff && vm_id4(p, "fmt ") && got >= 24u) {
            uint32_t tag = vm_le16(p + 8);
            vm_w.ch = vm_le16(p + 10);
            vm_w.sr = vm_le32(p + 12);
            vm_w.bits = vm_le16(p + 22);
            if (tag == 0xFFFEu && got >= 34u)
                tag = vm_le16(p + 32);
            vm_w.fmt = tag;
            vm_w.le = 1;
        } else if (!vm_w.aiff && vm_id4(p, "data")) {
            vm_w.data = vm_hpos + 8u;
            vm_w.nfr = (vm_size < vm_hpos + 8u + n ? vm_size - vm_hpos - 8u : n);   /* (bytes, frames below) */
        } else if (vm_w.aiff && vm_id4(p, "COMM") && got >= 26u) {
            uint32_t e = vm_be16(p + 16) & 0x7FFFu;
            double m = (double)vm_be32(p + 18) * 4294967296.0 + (double)vm_be32(p + 22);
            vm_w.ch = vm_be16(p + 8);
            vm_w.nfr = vm_be32(p + 10);            /* (frames, here) */
            vm_w.bits = vm_be16(p + 14);
            vm_w.sr = vm_rate(m * vm_pow2((int)e - 16383 - 63));
            vm_w.fmt = 1;
            vm_w.le = 0;
            if (vm_w.aiff == 2u && n >= 22u && got >= 30u) {
                if (vm_id4(p + 26, "sowt"))
                    vm_w.le = 1;
                else if (!vm_id4(p + 26, "NONE"))
                    return -1;                     /* (compressed AIFF-C) */
            }
        } else if (vm_w.aiff && vm_id4(p, "SSND") && got >= 12u) {
            vm_w.data = vm_hpos + 16u + vm_be32(p + 8);
        }
        vm_hpos += 8u + (uint64_t)n + (n & 1u);    /* (Auditor 2 M2: in 64 bits, a size near 4 GB wrapped to no step) */
    }
    if (vm_hpos + 8u <= vm_size && k == 64)
        return 0;                                  /* (more chunks: on at the next call) */
    if (!vm_w.ch || vm_w.sr < 1000u || vm_w.sr > 384000u || !vm_w.data || !vm_w.bits)   /* (Auditor 2 M3: 1 kHz..384 kHz) */
        return -1;
    vm_w.bps = (vm_w.bits + 7u) >> 3;              /* (QA VBF-FILES-8: 12 / 20 bit WAV in 16 / 24 bit words) */
    if (!(vm_w.fmt == 1u || vm_w.fmt == 3u) || !vm_w.bps || vm_w.bps > 4u || (vm_w.fmt == 3u && vm_w.bps != 4u))
        return -1;                                 /* (64-bit float WAV: left out) */
    if (vm_w.aiff) {                               /* frames: COMM's, as many as the file holds */
        uint64_t have = vm_size > vm_w.data ? (vm_size - vm_w.data) / (vm_w.bps * vm_w.ch) : 0u;
        if (have < vm_w.nfr)
            vm_w.nfr = have;
    } else
        vm_w.nfr /= (uint64_t)vm_w.bps * vm_w.ch;
    return vm_w.nfr >= 2u ? 1 : -1;
}
static double vm_frame(const uint8_t *q)           /* one frame, mixed to mono, -1..1 */
{
    double acc = 0;
    uint32_t c, b = vm_w.bps;
    for (c = 0; c < vm_w.ch; c++, q += b) {
        double s;
        if (vm_w.fmt == 3u) {
            union { uint32_t u; float f; } u;
            u.u = vm_le32(q);
            s = u.f;
            if (s != s)                            /* (Auditor 2 M4) NaN: silence; past +-8: cut (no UB downstream) */
                s = 0;
            else if (s > 8.0)
                s = 8.0;
            else if (s < -8.0)
                s = -8.0;
        } else if (b == 1u)
            s = vm_w.aiff ? (double)(int8_t)q[0] / 128.0 : ((double)q[0] - 128.0) / 128.0;
        else if (b == 2u)
            s = (double)(int16_t)(vm_w.le ? vm_le16(q) : vm_be16(q)) / 32768.0;
        else if (b == 3u) {
            int32_t v = vm_w.le ? (int32_t)((uint32_t)q[0] << 8 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 24)
                                : (int32_t)((uint32_t)q[2] << 8 | (uint32_t)q[1] << 16 | (uint32_t)q[0] << 24);
            s = (double)(v >> 8) / 8388608.0;
        } else
            s = (double)(int32_t)(vm_w.le ? vm_le32(q) : vm_be32(q)) / 2147483648.0;
        acc += s;
    }
    return acc / vm_w.ch;
}
/* one output sample at 22,050 Hz -> the pass's work */
static void vm_emit(double v)
{
    double a = v < 0 ? -v : v;
    if (vm_w.pass == 1u) {
        uint64_t c = vm_w.est ? vm_w.yi * 440u / vm_w.est : 0u;
        if (a > vm_w.pk)
            vm_w.pk = a;
        if (c < 440u) {                            /* (the outline: the column's peak, scaled at the end) */
            uint32_t q = a >= 1.0 ? 255u : (uint32_t)(a * 255.0);
            if (q > vm_w.env[c])
                vm_w.env[c] = (uint8_t)q;
        }
    } else {
        if (a >= vm_w.th) {
            if (vm_w.a == (uint64_t)-1)
                vm_w.a = vm_w.yi;
            vm_w.b = vm_w.yi + 1u;
        }
        if (vm_w.a != (uint64_t)-1 && vm_w.kept < VM_MAXS && vm_w.kept < vm_w.room)
            vm_y[vm_w.kept++] = (float)v;
    }
    vm_w.yi++;
}
/* y[i] (the moving average of x[i .. i+k-1], cut at the end) as soon as x[i+k-1] is in; the linear interpolation
 * between y[i] and y[i+1] when both are: samples.js resample, streamed */
static double vm_yv(uint64_t i)
{
    double s = 0;
    uint64_t j, e = i + vm_w.k < vm_w.nfr ? i + vm_w.k : vm_w.nfr;
    if (vm_w.k <= 1u)
        return vm_w.ring[i & 63u];
    for (j = i; j < e; j++)
        s += vm_w.ring[j & 63u];
    return s / vm_w.k;
}
static void vm_resample_to(uint64_t have)          /* x[0 .. have) are in (the last 64 in the ring) */
{
    for (;;) {
        double fl;
        uint64_t i;
        if (vm_w.p >= (double)(vm_w.nfr - 1u))
            return;                                /* (while p < x.length - 1) */
        i = (uint64_t)vm_w.p;
        fl = vm_w.p - (double)i;
        if (i + 1u + (vm_w.k > 1u ? vm_w.k - 1u : 0u) >= have && have < vm_w.nfr)
            return;                                /* (y[i+1] needs x up to i + k) */
        if (vm_w.sr == VM_RATE)
            vm_emit(vm_w.ring[i & 63u]);           /* (sr === to: x as it is) */
        else
            vm_emit(vm_yv(i) * (1.0 - fl) + vm_yv(i + 1u) * fl);
        if (vm_w.sr == VM_RATE)
            vm_w.p += 1.0;
        else
            vm_w.p += vm_w.step;
    }
}
static void vm_pass_begin(uint32_t pass)
{
    vm_w.pass = pass;
    vm_w.f = 0;
    vm_w.p = 0;
    vm_w.yi = 0;
    if (pass == 2u) {
        vm_w.th = vm_w.notrim ? -1.0 : vm_w.pk * 0.001;
        vm_w.a = (uint64_t)-1;
        vm_w.b = 0;
        vm_w.kept = 0;
    }
}
static int vm_pass_step(void)                      /* 1 the pass is done, 0 on at the next call, -1 gone */
{
    uint32_t fb = vm_w.bps * vm_w.ch, got, n, i;
    int k;
    for (k = 0; k < 8; k++) {
        const uint8_t *q;
        if (vm_w.f >= vm_w.nfr) {
            if (vm_w.sr == VM_RATE) {              /* (sr === to: every sample, the last one too) */
                while (vm_w.yi < vm_w.nfr)
                    vm_emit(vm_w.ring[vm_w.yi & 63u]);
            } else
                vm_resample_to(vm_w.nfr);
            return 1;
        }
        n = (uint32_t)((vm_w.nfr - vm_w.f) * fb > 32768u ? 32768u / fb : vm_w.nfr - vm_w.f);
        q = vm_at(vm_w.data + vm_w.f * fb, n * fb, &got);
        if (!q)
            return vm_gone ? -1 : 0;
        n = got / fb;
        if (!n)
            return -1;
        for (i = 0; i < n; i++) {
            vm_w.ring[(vm_w.f + i) & 63u] = vm_frame(q + i * fb);
            if (vm_w.sr == VM_RATE) {
                vm_emit(vm_w.ring[(vm_w.f + i) & 63u]);
            } else if (((vm_w.f + i + 1u) & 31u) == 0u)
                vm_resample_to(vm_w.f + i + 1u);   /* (every 32 frames: the ring keeps 64) */
        }
        vm_w.f += n;
        if (vm_w.sr != VM_RATE)
            vm_resample_to(vm_w.f);
        if (vm_w.pass == 2u && vm_w.sr == VM_RATE)
            ;
    }
    return 0;
}
/* IMA ADPCM, 4 bit, low nibble first, from 0 / 0 (samples.js imaEncode, loop start 0) */
static const int16_t VM_IMA_STEP[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50,
    55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
    598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767 };
static const int8_t VM_IMA_IDX[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static float vm_yf(uint32_t i)                     /* vm_y[i], faded at a cut end as slotImage does (y *= i / F) */
{
    uint32_t n = vm_w.len;
    if (vm_w.F && i + vm_w.F >= n) {
        uint32_t k = n - 1u - i;
        return (float)(vm_y[i] * ((double)k / vm_w.F));
    }
    return vm_y[i];
}
static void vm_wav_fit(void)                       /* the trimmed sound into this slot's room: cut, fade */
{
    uint32_t max = vm_w.room < VM_MAXS ? vm_w.room : VM_MAXS;
    uint64_t len = vm_w.tlen;
    vm_st.cut = len > max;
    vm_w.F = 0;
    if (len > max) {
        len = max;
        vm_w.F = max < 441u ? max : 441u;
    }
    vm_w.len = (uint32_t)len;
    vm_st.seconds10 = (uint16_t)(len * 10u / VM_RATE);
}
/* ---- HEAR (lot 2): the sample screen plays what SAVE would load, from vm_y, at its own pitch. The control flow arms
 * it (vh_len, vh_F, vh_loop, then vh_on), the audio side only reads vm_y and adds it to the output (v_media_audio,
 * called by livenperf.c's vibe_on_audio). vm_y is not written while it plays: a new file is only analysed after the
 * sample screen is left, which stops it. ---- */
static volatile uint32_t vh_on, vh_len, vh_F, vh_loop, vh_gen, vh_out;   /* vh_gen: the control's, a new start each;
                                                    * vh_out: the control asks it to stop (faded by the audio side) */
static double vh_pos;                              /* (the audio side's) */
static volatile float vh_norm = 1.0f;              /* (QA VBF-FILES-11: HEAR at the level SAVE loads, its peak to
                                                    * 30000 / 32768 as vm_build_slot normalises it) */
static float vh_peak_norm(uint32_t len)
{
    double pk = 1e-9;
    uint32_t i;
    for (i = 0; i < len; i++) {
        double a = vm_y[i] < 0 ? -(double)vm_y[i] : (double)vm_y[i];
        if (a > pk)
            pk = a;
    }
    return (float)(30000.0 / 32768.0 / pk);
}
static float vh_amp;                               /* (the audio side's: 3 ms in / out, QA VBF-FILES-10: no click on a
                                                    * stop, a new start or a slot turned while it plays) */
static void v_media_audio(float *l, float *r, int n)   /* (livenperf.c vibe_on_audio, after the host rate) */
{
    static uint32_t seen;                          /* (only the audio side writes it) */
    double step;
    uint32_t len, F, g;
    float sr = v_sr, da;                           /* (livenperf.c: the host's rate) */
    int i;
    if (!__atomic_load_n(&vh_on, __ATOMIC_ACQUIRE) || sr <= 0.0f) {
        vh_amp = 0.0f;
        return;
    }
    g = __atomic_load_n(&vh_gen, __ATOMIC_ACQUIRE);
    if (g != seen && vh_amp <= 0.0f)
        vh_pos = 0.0, seen = g;
    len = vh_len, F = vh_F;
    step = (double)VM_RATE / sr;
    da = 1.0f / (0.003f * sr);
    for (i = 0; i < n; i++) {
        uint32_t k = (uint32_t)vh_pos;
        double f = vh_pos - k, y0, y1, gn = 1.0;
        int down = __atomic_load_n(&vh_out, __ATOMIC_ACQUIRE) || g != seen;
        vh_amp = down ? (vh_amp - da > 0.0f ? vh_amp - da : 0.0f) : (vh_amp + da < 1.0f ? vh_amp + da : 1.0f);
        if (down && vh_amp <= 0.0f) {
            if (g != seen && !__atomic_load_n(&vh_out, __ATOMIC_ACQUIRE)) {
                vh_pos = 0.0, seen = g;            /* (the old one faded out: the new one starts, fading in) */
                continue;
            }
            __atomic_store_n(&vh_on, 0u, __ATOMIC_RELEASE);
            return;
        }
        if (k + 1u >= len) {
            if (!vh_loop || len < 2u) {
                __atomic_store_n(&vh_on, 0u, __ATOMIC_RELEASE);
                vh_amp = 0.0f;
                return;
            }
            vh_pos -= (double)(len - 1u), k = (uint32_t)vh_pos, f = vh_pos - k;
        }
        y0 = vm_y[k], y1 = vm_y[k + 1u];
        if (F && k + F >= len)                     /* (the fade at a cut end, as it will be loaded) */
            gn = (double)(len - 1u - k) / F;
        if (!vh_loop && k + 66u >= len)            /* (ONCE: 3 ms out at the end, no click; the slot keeps its own) */
            gn *= (double)(len - 1u - k) / 66.0;
        y0 = (y0 + (y1 - y0) * f) * gn * vh_amp * vh_norm * 0.5;
        l[i] += (float)y0, r[i] += (float)y0;
        vh_pos += step;
    }
}
static void vh_stop(void) { __atomic_store_n(&vh_out, 1u, __ATOMIC_RELEASE); }   /* (faded out by the audio side) */
static void vh_start(uint32_t room, uint32_t loop)
{
    uint32_t max = room < VM_MAXS ? room : VM_MAXS;
    uint64_t len = vm_w.tlen < VM_MAXS ? vm_w.tlen : VM_MAXS;
    vh_F = 0;
    if (len > max)
        len = max, vh_F = max < 441u ? max : 441u;
    vh_len = (uint32_t)len, vh_loop = loop;
    vh_norm = vh_peak_norm((uint32_t)len);
    __atomic_add_fetch(&vh_gen, 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&vh_out, 0u, __ATOMIC_RELEASE);
    if (len >= 2u)
        __atomic_store_n(&vh_on, 1u, __ATOMIC_RELEASE);
}
static void vm_build_slot(void)                    /* vm_y[0 .. len) -> vm_img (samples.js slotImage / buildSlot) */
{
    uint32_t n = vm_w.len, i, dl = (n + 1u) >> 1;
    int32_t pred = 0, idx = 0;
    double pk = 1e-9;
    uint8_t *h = vm_img, *d = vm_img + 512;
    for (i = 0; i < n; i++) {
        float y = vm_yf(i);
        double a = y < 0 ? -(double)y : (double)y;
        if (a > pk)
            pk = a;
    }
    memset(vm_img, 0xFF, sizeof vm_img);
    memset(h, 0, 480);
    for (i = 0; i < n; i++) {
        double v = (double)vm_yf(i) / pk * 30000.0;
        int32_t s = (int32_t)v, diff, step, vd, code = 0;   /* (Math.trunc, then clamped) */
        if (s > 32767)
            s = 32767;
        if (s < -32768)
            s = -32768;
        step = VM_IMA_STEP[idx];
        diff = s - pred;
        if (diff < 0) {
            code = 8;
            diff = -diff;
        }
        vd = step >> 3;
        if (diff >= step) {
            code |= 4;
            diff -= step;
            vd += step;
        }
        if (diff >= step >> 1) {
            code |= 2;
            diff -= step >> 1;
            vd += step >> 1;
        }
        if (diff >= step >> 2) {
            code |= 1;
            vd += step >> 2;
        }
        pred = code & 8 ? pred - vd : pred + vd;
        if (pred > 32767)
            pred = 32767;
        if (pred < -32768)
            pred = -32768;
        idx += VM_IMA_IDX[code & 7];
        if (idx < 0)
            idx = 0;
        if (idx > 88)
            idx = 88;
        if (i & 1u)
            d[i >> 1] = (uint8_t)(d[i >> 1] | code << 4);
        else
            d[i >> 1] = (uint8_t)code;
    }
    vm_w.dlen = dl;
    h[0] = 'F', h[1] = 'S', h[2] = 'M', h[3] = 'P';   /* 0x504D5346 LE */
    h[4] = 1;
    h[6] = 1;                                      /* one zone */
    for (i = 0; i < 8u && vm_w.name[i]; i++)
        h[8 + i] = (uint8_t)vm_w.name[i];
    {
        uint32_t crc = ~vm_crc(~0u, d, dl), z[5], k, rate = vm_pyround(22050.0 / 44100.0 * 65536.0);
        uint8_t *b = h + 32;
        int16_t r16 = (int16_t)(vm_w.root * 16u);
        h[16] = (uint8_t)dl, h[17] = (uint8_t)(dl >> 8), h[18] = (uint8_t)(dl >> 16), h[19] = (uint8_t)(dl >> 24);
        h[20] = (uint8_t)crc, h[21] = (uint8_t)(crc >> 8), h[22] = (uint8_t)(crc >> 16), h[23] = (uint8_t)(crc >> 24);
        z[0] = 0, z[1] = n, z[2] = 0, z[3] = n - 1u, z[4] = rate;   /* off, n, loop start, loop end, rate */
        for (k = 0; k < 5u; k++)
            b[k * 4u] = (uint8_t)z[k], b[k * 4u + 1u] = (uint8_t)(z[k] >> 8), b[k * 4u + 2u] = (uint8_t)(z[k] >> 16),
            b[k * 4u + 3u] = (uint8_t)(z[k] >> 24);
        b[20] = (uint8_t)r16, b[21] = (uint8_t)((uint16_t)r16 >> 8);
        b[22] = 0, b[23] = 0;                      /* the predictor at the loop start (0) */
        b[24] = 0;                                 /* the step index there */
        b[25] = 0, b[26] = 127;                    /* lo, hi */
        b[27] = vm_w.loop ? 2u : 0u;               /* (the editor's LOOP: 2, played while held, then the rest) */
    }
    for (i = 480; i < 512u; i++)
        h[i] = 0xFF;
}
static void vm_wav_step(void)
{
    int r;
    if (vm_step == 0) {                            /* open; the slot's room */
        r = vm_open(vm_st.path);
        if (!r)
            return;
        if (r < 0) {
            vm_end(VM_E_GONE);
            return;
        }
        if (!vm_smp_info()) {
            vm_end(VM_E_NODEVICE);
            return;
        }
        if (vm_w.slot >= vm_slots || !vm_slot_room[vm_w.slot]) {
            vm_end(VM_E_NOSLOT);
            return;
        }
        vm_w.room = vm_w.prep ? VM_MAXS : 2u * (vm_slot_room[vm_w.slot] - 512u);
        vm_hpos = 0;
        vm_what("READING", -1);
        vm_step = 1;
    }
    if (vm_step == 1) {                            /* the header */
        r = vm_wav_header();
        if (!r)
            return;
        if (r < 0) {
            vm_end(vm_gone ? VM_E_GONE : VM_E_BADFILE);
            return;
        }
        if (vm_w.sr != VM_RATE) {                  /* the resampler's k and step */
            double q = (double)vm_w.sr / VM_RATE;
            vm_w.k = vm_w.sr > VM_RATE ? vm_pyround(q) : 1u;
            if (vm_w.k < 1u)
                vm_w.k = 1;
            if (vm_w.k > 32u)
                vm_w.k = 32;                       /* (768 kHz and up: the ring keeps 64) */
            vm_w.step = q;
        }
        vm_w.est = vm_w.sr == VM_RATE ? vm_w.nfr : (uint64_t)((double)(vm_w.nfr - 1u) / vm_w.step) + 1u;
        memset(vm_w.env, 0, sizeof vm_w.env);
        vm_pass_begin(1);
        vm_step = 2;
    }
    if (vm_step == 2 || vm_step == 3) {            /* pass 1 the peak, pass 2 trim and keep */
        r = vm_pass_step();
        vm_st.permille = (uint16_t)((vm_step - 2u) * 400u + vm_w.f * 400u / vm_w.nfr);
        if (r < 0) {
            vm_end(vm_gone ? VM_E_GONE : VM_E_BADFILE);
            return;
        }
        if (!r)
            return;
        if (vm_step == 2) {
            if (vm_w.pk <= 0) {
                vm_end(VM_E_EMPTY);
                return;
            }
            vm_pass_begin(2);
            vm_step = 3;
            return;
        }
        vm_w.tlen = vm_w.a == (uint64_t)-1 ? 0u : vm_w.b - vm_w.a;   /* trimmed [a, b) */
        if (vm_w.tlen < 2u) {
            vm_end(VM_E_EMPTY);
            return;
        }
        vm_w.ready = 1;
        if (vm_w.prep) {                           /* (FILES: shown first; v_media_wav_commit writes it) */
            vm_w.room = vm_slot_room[vm_w.slot] ? 2u * (vm_slot_room[vm_w.slot] - 512u) : VM_MAXS;
            vm_wav_fit();
            vm_st.permille = 1000;
            vm_end(VM_OK);
            return;
        }
        vm_wav_fit();
        vm_build_slot();
        vm_w.wpos = 0;
        vm_what("WRITING USR", (int)vm_w.slot + 1);
        vm_step = 4;
    }
    if (vm_step == 10) {                           /* (FILES) the analysed sound into the slot picked */
        if (!vm_smp_info()) {
            vm_end(VM_E_NODEVICE);
            return;
        }
        if (vm_w.slot >= vm_slots || !vm_slot_room[vm_w.slot]) {
            vm_end(VM_E_NOSLOT);
            return;
        }
        vm_w.room = 2u * (vm_slot_room[vm_w.slot] - 512u);
        vm_wav_fit();
        vm_build_slot();
        vm_w.wpos = 0;
        vm_what("WRITING USR", (int)vm_w.slot + 1);
        vm_st.permille = 800;
        vm_step = 4;
        return;
    }
    if (vm_step == 4) {                            /* SMP_BEGIN, the data from 512, SMP_END with the header */
        uint32_t rc, k;
        if (!vm_w.wpos) {
            rc = vm_smp(11u, vm_w.slot, 0, 0, 0);
            if (rc) {
                vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
                return;
            }
        }
        for (k = 0; k < 16u && vm_w.wpos < vm_w.dlen; k++) {
            uint32_t n = vm_w.dlen - vm_w.wpos > 256u ? 256u : vm_w.dlen - vm_w.wpos;
            rc = vm_smp(12u, vm_w.slot, 512u + vm_w.wpos, vm_img + 512u + vm_w.wpos, n);
            if (rc) {
                vm_end(rc == 99u ? VM_E_NODEVICE : rc == 4u ? VM_E_BUSY : VM_E_FLASH);
                return;
            }
            vm_w.wpos += n;
        }
        vm_st.permille = (uint16_t)(800u + vm_w.wpos * 200u / (vm_w.dlen ? vm_w.dlen : 1u));
        if (vm_w.wpos < vm_w.dlen)
            return;
        rc = vm_smp(13u, vm_w.slot, 0, vm_img, 480u);
        if (rc) {
            vm_end(rc == 99u ? VM_E_NODEVICE : rc == 6u ? VM_E_BUSY : rc == 2u || rc == 3u || rc == 5u ? VM_E_REFUSED
                                                                                                    : VM_E_FLASH);
            return;
        }
        vm_logn("media: wav samples ", vm_w.len);
        vm_logn("media: wav root ", vm_w.root);
        vm_st.permille = 1000;
        vm_end(VM_OK);
    }
}

/* ===================================================================== (3) a DX7 bank into B1..B27 ======= */
#define VM_FM6_N 27u
#define VM_FM6_OBJ (16u + VM_FM6_N * 128u)
static uint8_t vm_vox[128][128];                   /* the voices found, packed (sanitised) */
static uint32_t vm_nvox, vm_badsum;
static uint8_t vm_bank[VM_FM6_OBJ];
static struct { uint32_t first, slot, count; uint8_t prep, ready, mkuser; uint16_t users; } vm_x;
static uint8_t vm_fm6_max(uint32_t i)              /* fm6.js max(i) */
{
    static const uint8_t OP[21] = { 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14 };
    static const uint8_t VO[19] = { 99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48 };
    return i < 126u ? OP[i % 21u] : i < 145u ? VO[i - 126u] : 126u;
}
static void vm_fm6_sanitize(uint8_t *v)            /* 155 bytes, in place */
{
    uint32_t i;
    for (i = 0; i < 155u; i++)
        v[i] = i >= 145u ? (v[i] < 32u || v[i] > 126u ? 32u : v[i]) : (v[i] > vm_fm6_max(i) ? vm_fm6_max(i) : v[i]);
}
static void vm_fm6_unpack(const uint8_t *b, uint8_t *v)   /* eng_fm6.c fm6_unpack (fm6.js), then sanitize */
{
    uint32_t k, i;
    memset(v, 0, 155);
    for (k = 0; k < 6u; k++) {
        uint32_t o = k * 17u, d = k * 21u;
        for (i = 0; i < 11u; i++)
            v[d + i] = b[o + i] & 127u;
        v[d + 11] = b[o + 11] & 3u, v[d + 12] = b[o + 11] >> 2 & 3u, v[d + 13] = b[o + 12] & 7u;
        v[d + 20] = b[o + 12] >> 3 & 15u, v[d + 14] = b[o + 13] & 3u, v[d + 15] = b[o + 13] >> 2 & 7u;
        v[d + 16] = b[o + 14] & 127u, v[d + 17] = b[o + 15] & 1u, v[d + 18] = b[o + 15] >> 1 & 31u;
        v[d + 19] = b[o + 16] & 127u;
    }
    for (i = 0; i < 9u; i++)
        v[126 + i] = b[102 + i] & 127u;
    v[134] &= 31u;
    v[135] = b[111] & 7u, v[136] = b[111] >> 3 & 1u;
    for (i = 0; i < 4u; i++)
        v[137 + i] = b[112 + i] & 127u;
    v[141] = b[116] & 1u, v[142] = b[116] >> 1 & 7u, v[143] = b[116] >> 4 & 7u, v[144] = b[117] & 127u;
    for (i = 0; i < 10u; i++)
        v[145 + i] = b[118 + i] & 127u;
    vm_fm6_sanitize(v);
}
static void vm_fm6_pack(const uint8_t *v, uint8_t *b)     /* eng_fm6.c fm6_pack (fm6.js) */
{
    uint32_t k, i;
    memset(b, 0, 128);
    for (k = 0; k < 6u; k++) {
        uint32_t o = k * 17u, d = k * 21u;
        for (i = 0; i < 11u; i++)
            b[o + i] = v[d + i] & 127u;
        b[o + 11] = (uint8_t)((v[d + 11] & 3u) | (v[d + 12] & 3u) << 2);
        b[o + 12] = (uint8_t)((v[d + 13] & 7u) | (v[d + 20] & 15u) << 3);
        b[o + 13] = (uint8_t)((v[d + 14] & 3u) | (v[d + 15] & 7u) << 2);
        b[o + 14] = v[d + 16] & 127u;
        b[o + 15] = (uint8_t)((v[d + 17] & 1u) | (v[d + 18] & 31u) << 1);
        b[o + 16] = v[d + 19] & 127u;
    }
    for (i = 0; i < 9u; i++)
        b[102 + i] = v[126 + i] & 127u;
    b[110] &= 31u;
    b[111] = (uint8_t)((v[135] & 7u) | (v[136] & 1u) << 3);
    for (i = 0; i < 4u; i++)
        b[112 + i] = v[137 + i] & 127u;
    b[116] = (uint8_t)((v[141] & 1u) | (v[142] & 7u) << 1 | (v[143] & 7u) << 4);
    b[117] = v[144] & 127u;
    for (i = 0; i < 10u; i++)
        b[118 + i] = v[145 + i] & 127u;
}
static void vm_vox_add_packed(const uint8_t *pk)
{
    uint8_t v[155];
    if (vm_nvox >= 128u)
        return;
    vm_fm6_unpack(pk, v);
    vm_fm6_pack(v, vm_vox[vm_nvox++]);
}
static void vm_vox_add_voice(const uint8_t *v155)
{
    uint8_t v[155];
    if (vm_nvox >= 128u)
        return;
    memcpy(v, v155, 155);
    vm_fm6_sanitize(v);
    vm_fm6_pack(v, vm_vox[vm_nvox++]);
}
static uint8_t vm_cksum(const uint8_t *d, uint32_t n)
{
    uint32_t s = 0, i;
    for (i = 0; i < n; i++)
        s += d[i];
    return (uint8_t)((128u - (s & 127u)) & 127u);
}
static void vm_dx7_parse(const uint8_t *d, uint32_t n)   /* fm6.js parseSysex */
{
    uint32_t i, o, sysex = 0;
    for (i = 0; i < n; i++)
        if (d[i] == 0xF0u)
            sysex = 1;
    if (!n)
        return;
    if (d[0] != 0xF0u && !sysex) {                 /* raw: banks of 4096, a bank without F0, one voice */
        if (n % 4096u == 0u) {
            for (o = 0; o + 128u <= n; o += 128u)
                vm_vox_add_packed(d + o);
        } else if (n >= 4096u + 6u && n <= 4096u + 8u && d[0] == 0x43u) {
            for (o = 5; o + 128u <= 5u + 4096u; o += 128u)
                vm_vox_add_packed(d + o);
        } else if (n == 155u)
            vm_vox_add_voice(d);
        else if (n == 128u)
            vm_vox_add_packed(d);
        return;
    }
    for (i = 0; i < n; i++) {
        uint32_t f, want, s0, e;
        uint8_t tmp[4096];
        if (d[i] != 0xF0u || i + 3u >= n)
            continue;
        f = d[i + 3];
        if (!(d[i + 1] == 0x43u && (d[i + 2] & 0xF0u) == 0u && (f == 0u || f == 9u) && i + 6u <= n))
            continue;
        want = f == 0u ? 155u : 4096u;
        s0 = i + 6u;
        e = s0;
        while (e < n && e < s0 + want && d[e] < 0x80u)
            e++;
        if (e < s0 + want && s0 + want + 1u < n && d[s0 + want + 1u] == 0xF7u) {   /* a byte with bit 7 inside a whole one */
            uint32_t k;
            e = s0 + want;
            for (k = 0; k < want; k++)
                tmp[k] = d[s0 + k] & 0x7Fu;
            vm_badsum++;
        } else {
            memcpy(tmp, d + s0, e - s0);
            if (e - s0 >= want && e < n && d[e] < 0x80u && vm_cksum(tmp, want) != d[e])
                vm_badsum++;
        }
        if (f == 0u) {
            if (e - s0 >= 145u) {
                uint8_t v[155];
                memset(v, 0, sizeof v);
                memcpy(v, tmp, e - s0 > 155u ? 155u : e - s0);
                vm_vox_add_voice(v);
            }
        } else {
            for (o = 0; o + 118u <= e - s0; o += 128u) {   /* whole voices, and one cut in its name */
                uint8_t pk[128];
                memset(pk, 0, sizeof pk);
                memcpy(pk, tmp + o, e - s0 - o > 128u ? 128u : e - s0 - o);
                vm_vox_add_packed(pk);
            }
        }
        i = e - 1u;
    }
}
/* first: the file's first voice to take (0..); slot: B1 = 0 .. B27 = 26; count: how many (0 = as many as fit) */
static int v_media_dx7(const char *path, int first, int slot, int count)
{
    if (first < 0 || slot < 0 || slot >= (int)VM_FM6_N || count < 0 || !vm_start(VM_DX7))
        return 0;
    vm_scpy(vm_st.path, path, sizeof vm_st.path);
    vm_x.first = (uint32_t)first;
    vm_x.slot = (uint32_t)slot;
    vm_x.count = (uint32_t)count;
    vm_x.prep = 0;
    vm_x.mkuser = 0;
    vm_log("media: dx7 ", path);
    return 1;
}
static int v_media_dx7_prep(const char *path)      /* (FILES) the voices and the unit's bank, nothing written */
{
    if (!v_media_dx7(path, 0, 0, 0))
        return 0;
    vm_x.prep = 1;
    vm_x.ready = 0;
    return 1;
}
static int v_media_dx7_commit(int first, int slot, int count, int mkuser)   /* the voices read before */
{
    char p[VIBE_MEDIA_PATH];
    if (!vm_x.ready || first < 0 || slot < 0 || slot >= (int)VM_FM6_N || count < 0 || (uint32_t)first >= vm_nvox)
        return 0;
    vm_scpy(p, vm_st.path, sizeof p);
    if (!vm_start(VM_DX7))
        return 0;
    vm_scpy(vm_st.path, p, sizeof vm_st.path);
    vm_x.first = (uint32_t)first;
    vm_x.slot = (uint32_t)slot;
    vm_x.count = (uint32_t)count;
    vm_x.prep = 0;
    vm_x.mkuser = (uint8_t)(mkuser != 0);
    vm_step = 2;
    vm_log("media: dx7 to bank ", p);
    return 1;
}
/* (Jim 2026-12-16, as the web editor does) a USER sound per voice written: engine FM6, the voice's name, the engine's
 * defaults, ALG..DTUN 0 (the voice as it is), PTCH = B(slot+1); in the first free USER slots. Returns how many. */
static uint32_t vm_fm6_engine(void)
{
    return ENGINES[ENGI_FM6] ? ENGI_FM6 : NENGINES;   /* (by its number: 2.6 calls it J-DX7) */
}
static uint32_t vm_dx7_users_(uint32_t first, uint32_t slot, uint32_t n);
static uint32_t vm_dx7_users(uint32_t first, uint32_t slot, uint32_t n)   /* (under the core's lock: up_put) */
{
    uint32_t m;
    V_MT_ENTER();
    m = vm_dx7_users_(first, slot, n);
    V_MT_LEAVE();
    return m;
}
static uint32_t vm_dx7_users_(uint32_t first, uint32_t slot, uint32_t n)
{
    uint32_t e = vm_fm6_engine(), i, k = 0, made = 0, j;
    if (e >= NENGINES)
        return 0;
    for (i = 0; i < n; i++) {
        up_rec_t r;
        int16_t def[P_NALL];
        while (k < UP_SLOTS && up_used(k))
            k++;
        if (k >= UP_SLOTS)
            break;
        memset(&r, 0, sizeof r);
        r.used = UP_USED;
        r.ver = UP_VER;
        r.engine = (uint8_t)e;
        r.np = P_COUNT;
        for (j = 0; j < 10u; j++)                  /* the voice's name (packed bytes 118..127), trailing blanks off */
            r.name[j] = (char)vm_vox[first + i][118 + j];
        for (j = 10; j > 0 && r.name[j - 1u] == ' '; j--)
            r.name[j - 1u] = 0;
        up_defs(e, def);                           /* (2.6: longer than the record: the engine's own values, up_put's) */
        memcpy(r.p, def, P_COUNT * sizeof r.p[0]);
        for (j = 0; j < 7u; j++)
            r.p[P_E0 + j] = 0;
        r.p[P_E7] = (int16_t)(8u + slot + i);
        if (up_put(k, &r, up_kind_of(e, 0)))
            break;
        made++;
        k++;
    }
    vm_logn("media: dx7 users ", made);
    return made;
}
static void vm_dx7_step(void)
{
    uint32_t got, i, n, used, crc, rc;
    const uint8_t *p;
    int r;
    if (vm_step == 0) {
        r = vm_open(vm_st.path);
        if (!r)
            return;
        if (r < 0 || vm_size > sizeof vm_win) {
            vm_end(r < 0 ? VM_E_GONE : VM_E_BADFILE);   /* (a .syx past 64 KB: not a voice file) */
            return;
        }
        vm_what("READING", -1);
        vm_step = 1;
    }
    if (vm_step == 1) {                            /* the whole file, then its voices */
        p = vm_at(0, (uint32_t)vm_size, &got);
        if (!p) {
            if (vm_gone)
                vm_end(VM_E_GONE);
            return;
        }
        vm_nvox = vm_badsum = 0;
        vm_dx7_parse(p, got);
        vm_st.skipped = (uint16_t)vm_nvox;         /* (found) */
        vm_st.failed = (uint16_t)vm_badsum;
        vm_logn("media: dx7 voices ", vm_nvox);
        if (vm_x.first >= vm_nvox) {
            vm_end(vm_nvox ? VM_E_NOSLOT : VM_E_BADFILE);
            return;
        }
        vm_st.permille = 300;
        vm_step = 2;
    }
    if (vm_step == 2) {                            /* the unit's bank (object 8), the voices over its slots, back */
        const vm_obj_t *o;
        if (!vm_bk_list()) {
            vm_end(VM_E_NODEVICE);
            return;
        }
        o = vm_listed(8);
        memset(vm_bank, 0, sizeof vm_bank);
        if (o && o->len) {
            if (o->len != VM_FM6_OBJ) {
                vm_end(VM_E_REFUSED);              /* (another layout: never overwritten, fm6.js bankUnobj) */
                return;
            }
            for (i = 0; i < o->len; i += 256u) {
                n = o->len - i > 256u ? 256u : o->len - i;
                if (vm_bk_get(8, i, n, vm_bank + i) != (int)n) {
                    vm_end(VM_E_NODEVICE);
                    return;
                }
            }
            if (!(vm_bank[0] == 'F' && vm_bank[1] == 'M' && vm_bank[2] == '6' && vm_bank[3] == 'B' && vm_bank[4] == 1u &&
                  vm_bank[6] == VM_FM6_N)) {
                vm_end(VM_E_REFUSED);
                return;
            }
        } else {
            vm_bank[0] = 'F', vm_bank[1] = 'M', vm_bank[2] = '6', vm_bank[3] = 'B', vm_bank[4] = 1, vm_bank[6] = VM_FM6_N;
        }
        if (vm_x.prep) {                           /* (FILES: the voices and the bank's names are known) */
            vm_x.ready = 1;
            vm_st.permille = 1000;
            vm_end(VM_OK);
            return;
        }
        used = vm_le32(vm_bank + 8);
        n = vm_nvox - vm_x.first;
        if (vm_x.count && vm_x.count < n)
            n = vm_x.count;
        if (n > VM_FM6_N - vm_x.slot)
            n = VM_FM6_N - vm_x.slot;
        for (i = 0; i < n; i++) {
            memcpy(vm_bank + 16u + (vm_x.slot + i) * 128u, vm_vox[vm_x.first + i], 128);
            used |= 1u << (vm_x.slot + i);
        }
        vm_bank[8] = (uint8_t)used, vm_bank[9] = (uint8_t)(used >> 8), vm_bank[10] = (uint8_t)(used >> 16);
        vm_bank[11] = (uint8_t)(used >> 24);
        crc = ~vm_crc(~0u, vm_bank, VM_FM6_OBJ);
        vm_what("WRITING J-DX7 BANK", -1);
        rc = vm_bk_put(0, 8, VM_FM6_OBJ, crc, 0, 0);
        for (i = 0; !rc && i < VM_FM6_OBJ; i += 256u)
            rc = vm_bk_put(1, 8, i, 0, vm_bank + i, VM_FM6_OBJ - i > 256u ? 256u : VM_FM6_OBJ - i);
        if (!rc)
            rc = vm_bk_put(2, 8, 0, 0, 0, 0);
        else
            vm_bk_put(3, 8, 0, 0, 0, 0);
        if (rc) {
            vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
            return;
        }
        vm_st.written = (uint16_t)n;
        vm_logn("media: dx7 written ", n);
        if (vm_x.mkuser)
            vm_x.users = (uint16_t)vm_dx7_users(vm_x.first, vm_x.slot, n);
        vm_st.permille = 1000;
        vm_end(VM_OK);
    }
}

/* ===================================================================== the browser's lists ============== */
/* for the MEDIA page (UX): the sources ("<key>\t<flags>\t<label>\n") and a folder's entries ("d\t\t<name>\n",
 * "f\t<bytes>\t<name>\n"), as the host gives them; VIBE_MEDIA_PENDING: ask again at the next frame */
static int v_media_sources(char *out, int max) { return vibe_media_sources(out, max); }
static int v_media_list(const char *folder, int skip, char *out, int max) { return vibe_media_list(folder, skip, out, max); }

/* ===================================================================== FILES, the page (GLO 12/13) ====== */
/* UX Expert's design approved by Jim 2026-12-16 (ux/n-files, n-picker, n-sample, n-dx7, n-restore, n-progress -1x.png):
 * four tasks; one file picker (CARD / USB / FOLDER on KNOB 2, the folder in the strip, folders and the task's files only,
 * how long a sound is on the right); LOAD SAMPLE (the outline, what does not fit dimmed, USR1-3, ROOT, ONCE / LOOP);
 * LOAD DX7 BANK (the voices, TO B1-B27, ONE / ALL, a USER sound per voice); RESTORE (groups, a backup first); progress
 * (Back: stop after this one). Only in rehearsal with the music stopped. HEAR: later (lot 2). v_glo.c shows the page
 * (vg_pages: "FILES" before INFO) and hands it its keys; the knobs, DATA, Back and the touches come here first. */
enum { VX_TASKS, VX_PICK, VX_SAMPLE, VX_DX7, VX_RESTORE, VX_PROG, VX_REC };
enum { VT_BACKUP, VT_RESTORE, VT_SAMPLE, VT_DX7, VT_REC };
#define VX_NT 5u                                   /* the tasks' rows: RECORD SAMPLE after LOAD SAMPLE */
static const uint8_t VX_ROWT[VX_NT] = {VT_BACKUP, VT_RESTORE, VT_SAMPLE, VT_REC, VT_DX7};
static int vr_busy(void);
static void vr_mon_key(void);
static void vr_open(void), vr_back(void), vr_toggle(void), vr_turn(uint32_t knob, int n), vr_draw(void), vr_poll(void);
static volatile uint32_t vr_mon;
static uint8_t vx_is_open, vx_scr, vx_tsel, vx_task, vx_arm, vx_after;   /* vx_after: the screen a job returns to */
static float vx_acc[5];
static char vx_bar[64];                            /* the white bar (UX: messages), until vx_bar_ms */
static uint32_t vx_bar_ms;
static char vx_q[64];                              /* the screen's question (SAVE AGAIN...): before any notice */
static char vx_file[VIBE_MEDIA_PATH];              /* the file picked */
static int64_t vx_file_mtime;                      /* ... its date (0: not known) */
static void vx_say(const char *a, const char *b)
{
    vx_bar[0] = 0;
    vm_scat(vx_bar, a, sizeof vx_bar);
    vm_scat(vx_bar, b, sizeof vx_bar);
    vx_bar_ms = fm1_ms + 2500u;
    ui.force = 1;
}
static void vx_upper(char *s)
{
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z')
            *s = (char)(*s - 32);
}
static const char *vx_err(uint32_t e)              /* (UX: the messages) */
{
    return e == VM_E_PLAYING ? "STOP THE MUSIC FIRST" : e == VM_E_SHOW ? "LEAVE SHOW FIRST"
         : e == VM_E_NOMEDIA ? "NO CARD OR DRIVE FOUND" : e == VM_E_NOWRITE ? "NO ROOM ON THE CARD"
         : e == VM_E_GONE ? (vx_task == VT_BACKUP ? "WRITE FAILED: CARD FULL OR GONE" : "DRIVE REMOVED: NOTHING CHANGED")
         : e == VM_E_REFUSED ? (vx_task == VT_RESTORE ? "NEWER BACKUP: USE THE WEB EDITOR" : "REFUSED BY THE UNIT")
         : e == VM_E_BADFILE ? (vx_task == VT_SAMPLE || vx_task == VT_REC ? "NOT A WAV OR AIFF FILE" : vx_task == VT_DX7 ? "NOT A DX7 FILE"
                                                                                   : "NOT A LIVENPERF BACKUP")
         : e == VM_E_EMPTY ? VT("NO SOUND IN THIS FILE", "NO PRESET IN THIS FILE") : e == VM_E_CANCEL ? "STOPPED" : VM_ERR[e < 16u ? e : 0];
}
static int vx_open_ok(void) { return vg_on() && !lnp_show; }
static int vm_files_here(void) { return vx_is_open && vx_open_ok(); }   /* FILES is GLO's page now */
static int vm_files_on(void) { return vm_files_here() && !vg_index; }    /* ... and has the screen (not the INDEX) */
static int vm_files_sub(void) { return vm_files_on() && vx_scr != VX_TASKS; }
static void vm_files_open(int on)
{
    vx_is_open = (uint8_t)(on != 0);
    vx_scr = VX_TASKS;
    vx_arm = 0;
    ui.force = 1;
}

/* ---- the picker: sources, a folder's entries (folders, then the task's files) ---- */
typedef struct { char key[48], label[16]; uint8_t usb, w; } vx_src_t;
static vx_src_t vx_src[8];
static uint32_t vx_nsrc, vx_cs;
static uint8_t vx_src_want = 1, vx_list_want;
typedef struct { uint8_t dir; int16_t d10; uint32_t bytes; int64_t mtime; char name[64]; } vx_ent_t;   /* d10: -1 not yet */
static vx_ent_t vx_e[160];
static uint32_t vx_ne, vx_hskip, vx_sel, vx_top;
static char vx_dir[VIBE_MEDIA_PATH];               /* "<key>" or "<key>/<folders>" */
static int vx_depth(void)
{
    int d = 0;
    const char *c;
    for (c = vx_dir; *c; c++)
        d += *c == '/';
    return d;
}
static uint32_t vx_rows(void) { return vx_ne + (vx_depth() > 0 ? 1u : 0u); }
static int vx_ext(const char *n, const char *x)    /* the name ends in ".x" (any case) */
{
    int a = (int)strlen(n), b = (int)strlen(x), i;
    if (a <= b + 1 || n[a - b - 1] != '.')
        return 0;
    for (i = 0; i < b; i++) {
        char c = n[a - b + i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 32);
        if (c != x[i])
            return 0;
    }
    return 1;
}
static int vx_takes(const char *n)
{
    return vx_task == VT_SAMPLE ? vx_ext(n, "wav") || vx_ext(n, "aif") || vx_ext(n, "aiff")
         : vx_task == VT_DX7 ? vx_ext(n, "syx") : vx_ext(n, "json");
}
static char vx_bkdir[VIBE_MEDIA_PATH];             /* the folder the last backup went to (RESTORE opens there) */
static void vx_go_dir(const char *d)
{
    vm_scpy(vx_dir, d, sizeof vx_dir);
    vx_ne = vx_hskip = vx_sel = vx_top = 0;
    vx_list_want = 1;
}
static void vx_pick_open(void)
{
    vx_scr = VX_PICK;
    vx_src_want = 1;
    vx_dir[0] = 0;
    vx_ne = vx_sel = vx_top = 0;
    vx_arm = 0;
    if (vx_task == VT_RESTORE && vx_bkdir[0])
        vx_go_dir(vx_bkdir);
}
static void vx_sources(void)
{
    static char b[1024];
    int r = v_media_sources(b, sizeof b - 1), i = 0;
    if (r == VIBE_MEDIA_PENDING)
        return;
    vx_src_want = 0;
    vx_nsrc = 0;
    if (r <= 0) {
        vx_dir[0] = 0;
        vx_ne = 0;
        return;
    }
    b[r] = 0;
    while (b[i] && vx_nsrc < 8u) {                 /* "<key>\t<flags>\t<label>\n" */
        vx_src_t *s = &vx_src[vx_nsrc];
        int k = 0;
        memset(s, 0, sizeof *s);
        while (b[i] && b[i] != '\t' && b[i] != '\n')
            s->key[k < 47 ? k++ : k] = b[i], i++;
        s->key[k < 47 ? k : 47] = 0;
        if (b[i] == '\t')
            i++;
        while (b[i] && b[i] != '\t' && b[i] != '\n') {
            if (b[i] == 'u')
                s->usb = 1;
            if (b[i] == 'w')
                s->w = 1;
            i++;
        }
        if (b[i] == '\t')
            i++;
        k = 0;
        while (b[i] && b[i] != '\n')
            s->label[k < 15 ? k++ : k] = b[i], i++;
        s->label[k < 15 ? k : 15] = 0;
        if (b[i])
            i++;
        vx_upper(s->label);
        if (s->key[0])
            vx_nsrc++;
    }
    {                                              /* the folder still there? else the first source (a stick first) */
        uint32_t j, n = 0, ok = 0;
        for (j = 0; j < vx_nsrc; j++) {
            n = (uint32_t)strlen(vx_src[j].key);
            if (vx_dir[0] && !strncmp(vx_dir, vx_src[j].key, n) && (vx_dir[n] == '/' || !vx_dir[n]))
                ok = 1, vx_cs = j;
        }
        if (!ok && vx_nsrc) {
            for (vx_cs = 0, j = 0; j < vx_nsrc; j++)
                if (vx_src[j].usb) {
                    vx_cs = j;
                    break;
                }
            vx_go_dir(vx_src[vx_cs].key);
        }
        if (!vx_nsrc)
            vx_dir[0] = 0, vx_ne = 0;
    }
}
static void vx_list(void)
{
    static char b[4096];
    int r, i = 0, lines = 0;
    if (!vx_dir[0])
        return;
    r = v_media_list(vx_dir, (int)vx_hskip, b, sizeof b - 1);
    if (r == VIBE_MEDIA_PENDING)
        return;
    if (r < 0) {                                   /* (gone: back to the sources, the first one) */
        vx_list_want = 0;
        vx_dir[0] = 0;
        vx_src_want = 1;
        return;
    }
    if (r == 0) {
        vx_list_want = 0;
        return;
    }
    b[r] = 0;
    while (b[i]) {
        char t = b[i];
        uint32_t by = 0;
        int k = 0;
        vx_ent_t *e = &vx_e[vx_ne < 160u ? vx_ne : 159u];
        lines++;
        i += 2;                                    /* "d\t" / "f\t" */
        while (b[i] >= '0' && b[i] <= '9')
            by = by * 10u + (uint32_t)(b[i++] - '0');
        if (b[i] == '\t')
            i++;
        e->name[0] = 0;
        while (b[i] && b[i] != '\n') {
            if (k < 63)
                e->name[k++] = b[i];
            i++;
        }
        e->name[k] = 0;
        if (b[i])
            i++;
        if (vx_ne < 160u && (t == 'd' || vx_takes(e->name))) {
            e->dir = t == 'd';
            e->bytes = by;
            e->d10 = -1;
            e->mtime = 0;
            vx_ne++;
        }
    }
    if (!vx_hskip && vx_sel == 0u && vx_depth() > 0) {   /* (in a folder: the cursor on its first file, not BACK) */
        uint32_t j;
        for (j = 0; j < vx_ne; j++)
            if (!vx_e[j].dir) {
                vx_sel = j + 1u;
                break;
            }
    }
    vx_hskip += (uint32_t)lines;
    if (vx_ne >= 160u)
        vx_list_want = 0;
}
/* how long a WAV / AIFF is, from its first 4 KB (-2: not known there); a backup's date (stat) */
static int16_t vx_d10(const uint8_t *p, int n)
{
    uint32_t i = 12, ch = 0, sr = 0, bits = 0, aiff;
    uint64_t frames = 0;
    if (n < 12)
        return -2;
    aiff = vm_id4(p, "FORM");
    if (!aiff && !vm_id4(p, "RIFF"))
        return -2;
    while (i + 8u <= (uint32_t)n) {
        uint32_t m = aiff ? vm_be32(p + i + 4) : vm_le32(p + i + 4);
        if (!aiff && vm_id4(p + i, "fmt ") && i + 24u <= (uint32_t)n) {
            ch = vm_le16(p + i + 10), sr = vm_le32(p + i + 12), bits = vm_le16(p + i + 22);
        } else if (!aiff && vm_id4(p + i, "data")) {
            if (ch && bits >= 8u)
                frames = m / (ch * ((bits + 7u) >> 3));
            break;
        } else if (aiff && vm_id4(p + i, "COMM") && i + 26u <= (uint32_t)n) {
            uint32_t e = vm_be16(p + i + 16) & 0x7FFFu;
            double mm = (double)vm_be32(p + i + 18) * 4294967296.0 + (double)vm_be32(p + i + 22);
            frames = vm_be32(p + i + 10);
            sr = vm_rate(mm * vm_pow2((int)e - 16383 - 63));
            break;
        }
        {                                          /* (Auditor 2 B1/B2) in 64 bits: a size near 4 GB wrapped i back */
            uint64_t nx = (uint64_t)i + 8u + m + (m & 1u);
            if (nx + 8u > (uint64_t)n)
                break;
            i = (uint32_t)nx;
        }
    }
    if (sr < 1000u || sr > 384000u || !frames)
        return -2;
    frames = frames * 10u / sr;
    return (int16_t)(frames > 9999u ? 9999u : frames);
}
static void vx_probe(void)                         /* one visible file a frame: its length or its date */
{
    uint32_t r;
    for (r = vx_top; r < vx_top + 6u && r < vx_rows(); r++) {
        uint32_t k = r - (vx_depth() > 0 ? 1u : 0u);
        vx_ent_t *e;
        char p[VIBE_MEDIA_PATH];
        if (vx_depth() > 0 && r == 0u)
            continue;
        e = &vx_e[k];
        if (e->dir || e->d10 != -1)
            continue;
        vm_scpy(p, vx_dir, sizeof p);
        vm_scat(p, "/", sizeof p);
        vm_scat(p, e->name, sizeof p);
        if (vx_task == VT_SAMPLE) {
            static uint8_t b[4096];
            int n = vibe_media_read(p, 0, b, sizeof b);
            if (n == VIBE_MEDIA_PENDING)
                return;
            e->d10 = n > 0 ? vx_d10(b, n) : -2;
        } else {
            uint64_t by;
            int64_t t = 0;
            int n = vibe_media_stat(p, &by, &t);
            if (n == VIBE_MEDIA_PENDING)
                return;
            e->mtime = n == 1 ? t : 0;
            e->d10 = -2;
        }
        return;
    }
}
static void vx_date(char *o, int64_t t)            /* "16 DEC 15:40" (UTC: the host gives no zone) */
{
    static const char M[] = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";
    int64_t d = t / 86400, sday = t % 86400, y, m, dd;
    int64_t z = d + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    dd = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y = yoe + era * 400 + (m <= 2);
    (void)y;
    o[0] = (char)('0' + dd / 10), o[1] = (char)('0' + dd % 10), o[2] = ' ';
    o[3] = M[(m - 1) * 3], o[4] = M[(m - 1) * 3 + 1], o[5] = M[(m - 1) * 3 + 2], o[6] = ' ';
    o[7] = (char)('0' + sday / 36000), o[8] = (char)('0' + sday / 3600 % 10), o[9] = ':';
    o[10] = (char)('0' + sday % 3600 / 600), o[11] = (char)('0' + sday % 600 / 60), o[12] = 0;
}
static void vx_secs(char *o, uint32_t d10)         /* "12.4 S" */
{
    int n = 0;
    char t[12];
    vg_itoa((int)(d10 / 10u), t);
    n = vm_scpy(o, t, 12);
    o[n++] = '.';
    o[n++] = (char)('0' + d10 % 10u);
    o[n++] = ' ';
    o[n++] = 'S';
    o[n] = 0;
}

/* ---- the screens' state ---- */
static uint32_t vx_slot, vx_root, vx_loop;         /* LOAD SAMPLE */
static uint32_t vx_voice, vx_to, vx_all;           /* LOAD DX7 BANK */
static uint8_t vx_take[4] = {1, 1, 1, 0}, vx_grp;  /* RESTORE: SONGS SOUNDS SAMPLES SETTINGS */
static uint8_t vx_chain;                           /* RESTORE: the backup first, then the restore */
static int32_t vx_used_n = -1;                     /* USED BY, for what the cursor points at (-1: not counted) */
static uint32_t vx_used_key = 0xFFFFFFFFu;
/* how many USER sounds play USR k (an engine's value named "USRk", "USR3+4") or B(k+1) (FM6, PTCH = 8 + k) */
static uint32_t vx_used_(uint32_t what, uint32_t k);
static uint32_t vx_used(uint32_t what, uint32_t k)   /* (under the core's lock: up_get) */
{
    uint32_t n;
    V_MT_ENTER();
    n = vx_used_(what, k);
    V_MT_LEAVE();
    return n;
}
static uint32_t vx_used_(uint32_t what, uint32_t k)   /* what 0: USR k, 1: FM6 slot k */
{
    uint32_t u, n = 0, fm6 = vm_fm6_engine(), i;
    for (u = 0; u < UP_SLOTS; u++) {
        up_rec_t r;
        if (!up_used(u))
            continue;
        up_get(u, &r);
        if (r.engine >= NENGINES || !ENGINES[r.engine])
            continue;
        if (what == 1u) {
            n += r.engine == fm6 && r.p[P_E7] == (int16_t)(8u + k);
            continue;
        }
        for (i = 0; i < 8u; i++) {
            const param_desc_t *d = &ENGINES[r.engine]->edit[i];
            int32_t v = r.p[P_E0 + i];
            const char *nm;
            if (d->fmt != F_ENUM || !d->names || v < d->min || v > d->max)
                continue;
            nm = d->names[v - d->min];
            if (nm && nm[0] == 'U' && nm[1] == 'S' && nm[2] == 'R' &&
                (nm[3] == (char)('1' + k) || (nm[4] == '+' && (k == 2u || k == 3u)))) {
                n++;
                break;
            }
        }
    }
    return n;
}
static uint32_t vx_used_cached(uint32_t what, uint32_t k)
{
    uint32_t key = what << 8 | k;
    if (key != vx_used_key || vx_used_n < 0) {
        vx_used_key = key;
        vx_used_n = (int32_t)vx_used(what, k);
    }
    return (uint32_t)vx_used_n;
}
static void vx_fm6_name(char *o, const uint8_t *pk)   /* a packed voice's name, blanks at the end off */
{
    int j;
    for (j = 0; j < 10; j++)
        o[j] = (char)(pk[118 + j] >= 32u && pk[118 + j] < 127u ? pk[118 + j] : ' ');
    for (j = 10; j > 0 && o[j - 1] == ' '; j--)
        ;
    o[j] = 0;
}
static int vx_bank_used(uint32_t k) { return (int)(vm_le32(vm_bank + 8) >> k & 1u); }
static void vx_note(char *o, uint32_t n)           /* MIDI 48 = "C3" (samples.js rootFromName's octaves) */
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int o8 = (int)(n / 12u) - 1, k = vm_scpy(o, N[n % 12u], 4);
    if (o8 < 0)
        o[k++] = '-', o8 = -o8;
    o[k++] = (char)('0' + o8);
    o[k] = 0;
}
static void vx_job_done(void);

/* ---- drawing ---- */
static void vx_head(const char *a, const char *b)  /* "REH  FILES  LOAD SAMPLE", BPM */
{
    char t[16];
    int w, x;
    vs_pick(6, 4, 0, 2);
    vg_rect(40, 11, 14, 14, VS_HI);
    w = vg_text("REH", 64, 10, VG_BOLD, VS_AM, VG_LEFT);
    x = 64 + w + 12;
    x += vg_text("FILES", x, 10, VG_SMALL, VS_MID, VG_LEFT) + 10;
    if (a)
        x += vg_text(a, x, 10, VG_SMALL, VS_MID, VG_LEFT) + 10;
    (void)b;
    fmt_int(t, (int32_t)bpm_div());
    w = vg_text(t, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
    vg_text("BPM", 474 - w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - w - 46, 14, 6, 10, VS_RE);   /* (QA D11) */
    vg_rect(0, 37, 480, 1, VS_SEP);
}
static void vx_strip(const char *l, const char *r) /* the file's strip under the head */
{
    char b[64];
    vg_rect(0, 40, 480, 27, VS_BG2);
    vm_scpy(b, l, sizeof b);
    vx_upper(b);
    vg_text(b, 12, 46, VG_BOLD, VS_HI, VG_LEFT);
    if (r)
        vg_text(r, 468, 46, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static void vx_knob(int c, const char *lb, const char *v, int lit) { vn_knob4(VS_CX[c], lb, v, VS_TCOL[c], lit, c == 3); }
static void vx_meter(int c, uint32_t k, uint32_t n)
{
    vg_rect(VS_CX[c] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[c] + 4, 266, (int)((k + 1u) * 100u / (n ? n : 1u)), 3, VS_TCOL[c]);
}
static void vx_frac(char *o, uint32_t k, uint32_t n)
{
    fmt_int(o, (int32_t)k + 1);
    vm_scat(o, "/", 12);
    fmt_int(o + strlen(o), (int32_t)n);
}
static const vs_key VX_TK[6] = {{"GLO", "EXIT", VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                                {"INDEX", 0, VA_NAME}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key VX_SK[6] = {{"GLO", "EXIT", VA_GLO}, {0, 0, VA_NONE}, {0, 0, VA_NONE},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (HEAR: lot 2, no dead key) */
static const vs_key VX_HK[6] = {{"GLO", "EXIT", VA_GLO}, {"HEAR", 0, VA_NONE}, {0, 0, VA_NONE},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (lot 2: the sample screen) */
static vs_key VX_RK[6] = {{"GLO", "EXIT", VA_GLO}, {"MON", "OFF", VA_NONE}, {0, 0, VA_NONE},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (RECORD: MON, the input heard) */
static const vs_key *vm_files_keys(void)
{
    return vx_scr == VX_TASKS ? VX_TK : vx_scr == VX_REC ? VX_RK : vx_scr == VX_SAMPLE && vm_w.ready ? VX_HK : VX_SK;
}
static void vx_draw_tasks(void)
{
    static const char *const T[VX_NT][2] = {{"BACKUP TO FILE", "EVERYTHING ON THIS VIBE, IN ONE FILE"},
                                        {"RESTORE FROM FILE", VT("SONGS, SOUNDS OR SAMPLES FROM A BACKUP", "BANKS, PRESETS OR SAMPLES FROM A BACKUP")},
                                        {"LOAD SAMPLE", "A WAV OR AIFF INTO USR1, USR2 OR USR3"},
                                        {"RECORD SAMPLE", "FROM THE AUDIO INPUT INTO USR1, USR2 OR USR3"},
                                        {"LOAD DX7 BANK", "VOICES FROM A .SYX BANK INTO J-DX7"}};
    uint32_t k;
    char v[12];
    for (k = 0; k < VX_NT; k++) {
        int y = 72 + (int)k * 29, on = k == vx_tsel;
        if (on)
            vg_rect(0, y, 480, 28, VS_AM);
        vg_text(T[k][0], 16, y + 0, VG_BOLD, on ? 0x000000 : VS_HI, VG_LEFT);
        vg_text(T[k][1], 16, y + 15, VG_SMALL, on ? 0x000000 : VS_MID, VG_LEFT);
        vg_text(">", 466, y + 6, VG_BOLD, on ? 0x000000 : VS_MID, VG_RIGHT);
        if (k + 1u < VX_NT)
            vg_rect(0, y + 28, 480, 1, VS_SEP);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    vx_frac(v, vx_tsel, VX_NT);
    vx_knob(0, "DO", v, 1);
    vx_meter(0, vx_tsel, VX_NT);
    vx_knob(1, "", "", 0);
    vx_knob(2, "", "", 0);
    vx_knob(3, "SAVE", "OPEN", 1);
}
static void vx_draw_pick(void)
{
    static const char *const H[4] = {"RESTORE FROM FILE", "RESTORE", "LOAD SAMPLE", "LOAD DX7 BANK"};
    uint32_t r, n = vx_rows(), j;
    int x = 10;
    char v[24];
    vx_head(H[vx_task], 0);
    vg_rect(0, 40, 480, 27, VS_BG2);           /* the strip: the sources as tabs, the folder, the kind */
    for (j = 0; j < vx_nsrc && j < 3u; j++) {
        const char *l = vx_src[j].usb ? "USB" : vx_src[j].w ? "CARD" : vx_src[j].label;
        int w = vg_text_width(l, VG_BOLD) + 20, on = j == vx_cs;
        vg_rect(x, 43, w, 22, on ? VS_AM : VS_BG2);
        if (!on)
            vg_frame(x, 43, w, 22, 1, VS_SEP);
        vg_text(l, x + w / 2, 46, VG_BOLD, on ? 0x000000 : VS_MID, VG_CENTER);
        x += w + 6;
    }
    {
        const char *f = vx_dir;
        char b[48];
        while (*f && *f != '/')
            f++;
        b[0] = '/';
        b[1] = ' ';
        vm_scpy(b + 2, *f ? f + 1 : "", sizeof b - 2);
        vx_upper(b);
        vg_text(b, x + 6, 46, VG_BOLD, VS_MID, VG_LEFT);
    }
    vg_text(vx_task == VT_SAMPLE ? "WAV AIFF" : vx_task == VT_DX7 ? "SYX" : "JSON", 468, 46, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
    if (!vx_nsrc) {
        vg_text("NO CARD OR DRIVE FOUND", 240, 130, VG_BOLD, VS_MID, VG_CENTER);
    } else if (!n) {
        vg_text(vx_list_want ? "READING" : "NOTHING TO LOAD HERE", 240, 130, VG_BOLD, VS_MID, VG_CENTER);
    }
    if (vx_sel < vx_top)
        vx_top = vx_sel;
    if (vx_sel >= vx_top + 6u)
        vx_top = vx_sel - 5u;
    for (r = vx_top; r < n && r < vx_top + 6u; r++) {
        int y = 72 + (int)(r - vx_top) * 24, on = r == vx_sel;
        uint32_t fg = on ? 0x000000 : VS_HI, dim = on ? 0x000000 : VS_MID;
        char nm[64];
        if (on)
            vg_rect(0, y, 480, 23, VS_AM);
        if (vx_depth() > 0 && r == 0u) {
            vg_text("<", 14, y + 4, VG_BOLD, dim, VG_LEFT);
            vg_text(vx_nsrc ? (vx_src[vx_cs].usb ? "BACK TO USB" : "BACK") : "BACK", 36, y + 4, VG_MED, dim, VG_LEFT);
            continue;
        }
        {
            vx_ent_t *e = &vx_e[r - (vx_depth() > 0 ? 1u : 0u)];
            vm_scpy(nm, e->name, sizeof nm);
            vx_upper(nm);
            if (e->dir)
                vg_text(">", 14, y + 4, VG_BOLD, dim, VG_LEFT);
            vg_text(nm, 36, y + 4, VG_MED, fg, VG_LEFT);
            v[0] = 0;
            if (!e->dir && vx_task == VT_SAMPLE && e->d10 >= 0)
                vx_secs(v, (uint32_t)e->d10);
            else if (!e->dir && e->mtime > 0)
                vx_date(v, e->mtime);
            else if (!e->dir && e->d10 == -2) {
                fmt_int(v, (int32_t)((e->bytes + 1023u) / 1024u));
                vm_scat(v, " KB", sizeof v);
            }
            vg_text(v, 466, y + 4, VG_MED, dim, VG_RIGHT);
        }
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    {
        uint32_t files = 0, k, sel_file = 0;
        for (k = 0; k < vx_ne; k++)
            if (!vx_e[k].dir) {
                if (k + (vx_depth() > 0 ? 1u : 0u) <= vx_sel)
                    sel_file = files;
                files++;
            }
        if (n) {
            vx_frac(v, vx_sel, n);
            vx_knob(0, "FILE", v, 1);
            vx_meter(0, vx_sel, n);
        } else
            vx_knob(0, "FILE", "--", 0);
        (void)sel_file;
        vx_knob(1, "FROM", vx_nsrc ? (vx_src[vx_cs].usb ? "USB" : vx_src[vx_cs].w ? "CARD" : vx_src[vx_cs].label) : "--",
                vx_nsrc > 1u);
        vx_knob(2, "", "", 0);
        vx_knob(3, "SAVE", n ? "USE" : "", n != 0);
    }
}
static void vx_draw_sample(void)
{
    char v[64], t[16];
    uint32_t k, x, cut, lead;
    double total = (double)vm_w.nfr / (vm_w.sr ? vm_w.sr : 1u);
    vx_head(vx_task == VT_REC ? "RECORD SAMPLE" : "LOAD SAMPLE", 0);
    vx_secs(t, (uint32_t)(total * 10.0));
    vx_strip(vm_base(vx_file), t);
    vg_frame(10, 74, 460, 70, 1, VS_SEP);           /* the outline: kept bright, the cut end and the trimmed ends dim */
    lead = vm_w.est ? (uint32_t)(vm_w.a * 440u / vm_w.est) : 0u;
    {
        uint32_t room = vm_slot_room[vx_slot] ? 2u * (vm_slot_room[vx_slot] - 512u) : VM_MAXS, fit;
        fit = (uint32_t)(vm_w.tlen < room ? vm_w.tlen : room);
        cut = vm_w.est ? (uint32_t)((vm_w.a + fit) * 440u / vm_w.est) : 440u;
        for (x = 0; x < 440u; x++) {
            uint32_t pk = vm_w.pk > 0 ? (uint32_t)(vm_w.env[x] / (vm_w.pk * 255.0) * 255.0) : 0u, h = pk * 30u / 255u;
            int in = x >= lead && x < cut;
            if (h)
                vg_rect(20 + (int)x, 109 - (int)h, 1, (int)h * 2, in ? VS_YE : VS_DIM);
        }
        if (cut < 440u)
            vg_rect(20 + (int)cut, 76, 2, 66, VS_RE);
        vm_st.cut = vm_w.tlen > room;
        if (vm_w.tlen > room) {
            vm_scpy(v, "THE END IS CUT: ", sizeof v);
            vx_secs(t, (uint32_t)((uint64_t)room * 10u / VM_RATE));
            t[strlen(t) - 2] = 0;
            vm_scat(v, t, sizeof v);
            vm_scat(v, " OF ", sizeof v);
            vx_secs(t, (uint32_t)(vm_w.tlen * 10u / VM_RATE));
            vm_scat(v, t, sizeof v);
            vm_scat(v, " FIT", sizeof v);
            vg_text(v, 12, 148, VG_BOLD, VS_AM, VG_LEFT);
        } else {
            vx_secs(t, (uint32_t)(vm_w.tlen * 10u / VM_RATE));
            vm_scpy(v, "IT ALL FITS: ", sizeof v);
            vm_scat(v, t, sizeof v);
            vg_text(v, 12, 148, VG_BOLD, VS_MID, VG_LEFT);
        }
    }
    for (k = 0; k < 3u; k++) {                     /* USR1-3 and what they hold */
        int bx = 10 + (int)k * 155, on = k == vx_slot, have = k < vm_slots && vm_slot_room[k];
        vg_rect(bx, 168, 150, 26, VS_BG2);
        vg_frame(bx, 168, 150, 26, 1, on ? VS_AM : VS_SEP);
        vm_scpy(v, "USR", sizeof v);
        v[3] = (char)('1' + k), v[4] = ' ', v[5] = 0;
        vm_scat(v, !have ? "--" : vm_slot_nz[k] ? vm_slot_name[k] : "EMPTY", sizeof v);
        vg_text(v, bx + 8, 173, VG_BOLD, on ? VS_HI : VS_DIM, VG_LEFT);
    }
    if (vx_arm == 1u) {                            /* SAVE once on a slot in use */
        vm_scpy(v, VT("SAVE AGAIN: REPLACE ", "ENTER AGAIN: REPLACE "), sizeof v);
        vm_scat(v, vm_slot_name[vx_slot], sizeof v);
        if (vx_used_cached(0, vx_slot) > 0) {      /* (UX: the count only when something uses it) */
            vm_scat(v, " (USED BY ", sizeof v);
            fmt_int(t, (int32_t)vx_used_cached(0, vx_slot));
            vm_scat(v, t, sizeof v);
            vm_scat(v, vx_used_cached(0, vx_slot) == 1 ? VT(" SOUND)", " PRESET)") : VT(" SOUNDS)", " PRESETS)"), sizeof v);
        }
        vm_scpy(vx_q, v, sizeof vx_q);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    vm_scpy(v, "USR", sizeof v);
    v[3] = (char)('1' + vx_slot), v[4] = 0;
    vx_knob(0, "SLOT", v, 1);
    vx_note(t, vx_root);
    vx_knob(1, "ROOT", t, 1);
    vx_meter(1, vx_root, 128);
    vx_knob(2, "MODE", vx_loop ? "LOOP" : "ONCE", 1);
    vx_knob(3, "SAVE", vx_task == VT_REC ? "SAVE" : "LOAD", 1);   /* (UX: a take is saved, a file loaded) */
}
static void vx_draw_dx7(void)
{
    char v[64], t[16], nm[12];
    uint32_t r, top;
    vx_head("LOAD DX7 BANK", 0);
    fmt_int(t, (int32_t)vm_nvox);
    vm_scat(t, " VOICES", sizeof t);
    vx_strip(vm_base(vx_file), t);
    top = vx_voice < 2u ? 0u : vx_voice - 2u;
    if (top + 5u > vm_nvox)
        top = vm_nvox > 5u ? vm_nvox - 5u : 0u;
    for (r = top; r < vm_nvox && r < top + 5u; r++) {
        int y = 72 + (int)(r - top) * 24, on = r == vx_voice;
        if (on)
            vg_rect(0, y, 480, 23, VS_AM);
        fmt_int(t, (int32_t)r + 1);
        vg_text(t, 30, y + 4, VG_MED, on ? 0x000000 : VS_MID, VG_RIGHT);
        vx_fm6_name(nm, vm_vox[r]);
        vg_text(nm, 46, y + 4, VG_MED, on ? 0x000000 : VS_HI, VG_LEFT);
        if (on || (vx_all && r < VM_FM6_N)) {
            vm_scpy(v, "TO B", sizeof v);
            fmt_int(v + 4, (int32_t)(vx_all ? r : vx_to) + 1);
            vg_text(v, 466, y + 4, VG_MED, on ? 0x000000 : VS_MID, VG_RIGHT);
        }
    }
    vg_rect(0, 194, 480, 1, VS_SEP);
    {                                              /* what B(to) holds now, and who plays it */
        uint32_t k = vx_all ? 0u : vx_to;
        vm_scpy(v, "B", sizeof v);
        fmt_int(v + 1, (int32_t)k + 1);
        vm_scat(v, " NOW: ", sizeof v);
        if (vx_bank_used(k)) {
            vx_fm6_name(nm, vm_bank + 16u + k * 128u);
            vm_scat(v, nm, sizeof v);
            fmt_int(t, (int32_t)vx_used_cached(1, k));
            vm_scat(t, vx_used_cached(1, k) == 1 ? VT(" SOUND", " PRESET") : VT(" SOUNDS", " PRESETS"), sizeof t);
            vg_text("USED BY", 468 - vg_text_width(t, VG_SMALL) - 6, 199, VG_SMALL, VS_MID, VG_RIGHT);
            vg_text(t, 468, 199, VG_SMALL, VS_MID, VG_RIGHT);
        } else
            vm_scat(v, "EMPTY", sizeof v);
        if (vx_all)
            vm_scpy(v, "ALL: THE FIRST 27 VOICES TO B1-B27", sizeof v);
        vg_text(v, 12, 199, VG_SMALL, VS_MID, VG_LEFT);
    }
    if (vx_arm == 2u || vx_arm == 3u) {
        if (vx_arm == 3u)
            vm_scpy(v, VT("SAVE AGAIN: REPLACE B1-B27", "ENTER AGAIN: REPLACE B1-B27"), sizeof v);
        else {
            vx_fm6_name(nm, vm_bank + 16u + vx_to * 128u);
            vm_scpy(v, VT("SAVE AGAIN: REPLACE ", "ENTER AGAIN: REPLACE "), sizeof v);
            vm_scat(v, nm, sizeof v);
            if (vx_used_cached(1, vx_to) > 0) {
                vm_scat(v, " (USED BY ", sizeof v);
                fmt_int(t, (int32_t)vx_used_cached(1, vx_to));
                vm_scat(v, t, sizeof v);
                vm_scat(v, vx_used_cached(1, vx_to) == 1 ? VT(" SOUND)", " PRESET)") : VT(" SOUNDS)", " PRESETS)"), sizeof v);
            }
        }
        vm_scpy(vx_q, v, sizeof vx_q);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    vx_frac(v, vx_voice, vm_nvox);
    vx_knob(0, "VOICE", v, 1);
    vx_meter(0, vx_voice, vm_nvox);
    vm_scpy(v, "B", sizeof v);
    fmt_int(v + 1, (int32_t)vx_to + 1);
    vx_knob(1, "TO", vx_all ? "B1" : v, !vx_all);
    vx_meter(1, vx_all ? 0u : vx_to, VM_FM6_N);
    vx_knob(2, "", "", 0);
    vx_knob(3, "SAVE", vx_all ? "ALL" : "ONE", 1);
}
static int vx_grp_has(uint32_t g)                  /* the file holds something of group g */
{
    static const uint8_t *const G[4] = {VM_G_SONGS, VM_G_SOUNDS, VM_G_SAMPLES, VM_G_GLOBAL};
    static const uint8_t N[4] = {sizeof VM_G_SONGS, sizeof VM_G_SOUNDS, sizeof VM_G_SAMPLES, sizeof VM_G_GLOBAL};
    uint32_t i;
    for (i = 0; i < N[g]; i++)
        if (vm_ix[G[g][i]].have && vm_ix[G[g][i]].len)
            return 1;
    return 0;
}
static void vx_draw_restore(void)
{
    static const char *const G[4] = {VT("SONGS", "BANKS"), VT("SOUNDS", "PRESETS"), "SAMPLES", "SETTINGS"};
    char v[64], t[32];
    uint32_t g;
    vx_head("RESTORE", 0);
    vm_scpy(t, vm_js.from[0] ? vm_js.from : "", sizeof t);   /* (UX: the model it came from and the file's date) */
    {   /* (QA VBF-FILES-15) and the LIVEnPERF it came from: its own word, or what its songs say (v5: 2.0; v4: 1.4) */
        const char *lv = vm_js.lv[0] ? vm_js.lv : vm_js.five || vm_js.sver >= 5u ? "2.0" : vm_js.sver == 4u ? "1.4" : 0;
        if (lv) {
            if (t[0])
                vm_scat(t, " ", sizeof t);
            vm_scat(t, "V", sizeof t);
            vm_scat(t, lv, sizeof t);
        }
    }
    if (vx_file_mtime > 0) {
        char d[16];
        vx_date(d, vx_file_mtime);
        if (t[0])
            vm_scat(t, "  ", sizeof t);
        vm_scat(t, d, sizeof t);
    }
    vx_upper(t);
    vx_strip(vm_base(vx_file), t);
    for (g = 0; g < 4u; g++) {
        int y = 72 + (int)g * 36, on = g == vx_grp, has = vx_grp_has(g), tk = has && vx_take[g];
        uint32_t fg = on ? 0x000000 : has ? VS_HI : VS_DIM, dim = on ? 0x000000 : VS_MID;
        if (on)
            vg_rect(0, y, 480, 35, VS_AM);
        vg_rect(14, y + 10, 14, 14, tk ? (on ? 0x000000 : VS_AM) : (on ? VS_AM : VS_BG2));
        vg_frame(14, y + 10, 14, 14, 1, on ? 0x000000 : VS_MID);
        vg_text(G[g], 40, y + 2, VG_BOLD, fg, VG_LEFT);
        if (!has)
            vm_scpy(v, "NOT IN THIS FILE", sizeof v);
        else if (g == 0u)
            vm_scpy(v, VT("SONGS, SETLIST AND PATTERNS", "BANKS, BANK LIST AND PATTERNS"), sizeof v);
        else if (g == 1u)
            vm_scpy(v, VT("USER SOUNDS, J-DX7 VOICES, KITS", "USER PRESETS, J-DX7 VOICES, KITS"), sizeof v);
        else if (g == 3u)
            vm_scpy(v, "MIDI, PEDAL AND REMOTE MAPS OF THAT UNIT", sizeof v);
        else {
            uint32_t k;
            v[0] = 0;
            for (k = 0; k < 3u; k++)
                if (vm_ix[32u + k].have && vm_ix[32u + k].len) {
                    if (v[0])
                        vm_scat(v, ", ", sizeof v);
                    vm_scat(v, "USR", sizeof v);
                    t[0] = (char)('1' + k), t[1] = ' ', t[2] = 0;
                    vm_scat(v, t, sizeof v);
                    vm_scat(v, vm_smpname[k], sizeof v);
                }
        }
        vg_text(v, 40, y + 19, VG_SMALL, dim, VG_LEFT);
        vg_text(tk ? "ON" : "OFF", 466, y + 10, VG_BOLD, on ? 0x000000 : tk ? VS_HI : VS_DIM, VG_RIGHT);
        if (g < 3u)
            vg_rect(0, y + 35, 480, 1, VS_SEP);
    }
    if (vx_arm == 4u) {
        vm_scpy(vx_q, VT("SAVE AGAIN: RESTORE (A BACKUP OF THIS VIBE COMES FIRST)", "ENTER AGAIN: RESTORE (A BACKUP OF THIS VIBE COMES FIRST)"), sizeof vx_q);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    vx_frac(v, vx_grp, 4);
    vx_knob(0, "GROUP", v, 1);
    vx_meter(0, vx_grp, 4);
    vx_knob(1, "TAKE", vx_grp_has(vx_grp) && vx_take[vx_grp] ? "ON" : "OFF", vx_grp_has(vx_grp));
    vx_knob(2, "", "", 0);
    vx_knob(3, "SAVE", "RESTORE", 1);
}
static uint32_t vx_grp_of(uint32_t id)             /* (FILES' order: SONGS SOUNDS SAMPLES SETTINGS) */
{
    return vm_in(VM_G_SONGS, sizeof VM_G_SONGS, id) ? 0u : vm_in(VM_G_SOUNDS, sizeof VM_G_SOUNDS, id) ? 1u
         : vm_in(VM_G_SAMPLES, sizeof VM_G_SAMPLES, id) ? 2u : 3u;
}
static void vx_draw_prog(void)
{
    static const char *const G[4] = {VT("SONGS", "BANKS"), VT("SOUNDS", "PRESETS"), "SAMPLES", "SETTINGS"};
    char v[40], t[12];
    int y = 76;
    const char *big = vm_st.what[0] ? vm_st.what : "WORKING";
    vx_head(vx_task == VT_BACKUP ? "BACKUP" : vx_task == VT_RESTORE ? "RESTORE" : vx_task == VT_SAMPLE ? "LOAD SAMPLE"
                                                                    : vx_task == VT_REC ? "RECORD SAMPLE" : "LOAD DX7 BANK", 0);
    vx_strip(vx_task == VT_BACKUP || (vx_chain && vm_st.job == VM_BACKUP) ? (vm_st.path[0] ? vm_base(vm_st.path) : "BACKUP")
                                                                          : vm_base(vx_file), 0);
    v[0] = 0;
    if (vm_st.job == VM_RESTORE && vm_step >= 3u) {   /* the groups done, the one now, n OF m */
        uint32_t g, i, at = 0, of = 0, cur = vm_i ? vx_grp_of(vm_plan[vm_i - 1u]) : 0u;
        static const uint8_t ORD[4] = {1, 0, 3, 2};   /* (the order they are written: sounds, songs, settings, samples) */
        for (i = 0; i < 4u; i++) {
            uint32_t left = 0;
            g = ORD[i];
            for (at = 0; at < vm_nplan; at++)
                if (vx_grp_of(vm_plan[at]) == g && at >= (vm_i ? vm_i - 1u : 0u))
                    left++;
            if (g != cur && !left && vx_grp_of(vm_plan[0]) != 4u) {
                int any = 0;
                for (at = 0; at < vm_nplan; at++)
                    any |= vx_grp_of(vm_plan[at]) == g;
                if (any) {
                    vg_text(G[g], 12, y, VG_SMALL, VS_MID, VG_LEFT);
                    vg_text("DONE", 468, y, VG_SMALL, VS_GR, VG_RIGHT);
                    y += 22;
                }
            }
        }
        big = G[cur];
        for (i = 0, at = 0, of = 0; i < vm_nplan; i++)
            if (vx_grp_of(vm_plan[i]) == cur) {
                of++;
                if (i < vm_i)
                    at++;
            }
        fmt_int(v, (int32_t)(at ? at : 1u));
        vm_scat(v, " OF ", sizeof v);
        fmt_int(t, (int32_t)of);
        vm_scat(v, t, sizeof v);
    } else if (vm_st.job == VM_BACKUP && vx_chain) {
        big = "BACKUP FIRST";
    }
    vg_text(big, 12, 120, VG_BIG, VS_HI, VG_LEFT);
    vg_text(v, 468, 120, VG_BIG, VS_HI, VG_RIGHT);
    vg_frame(12, 162, 456, 16, 1, VS_AM);
    vg_rect(14, 164, (int)(vm_st.permille * 452u / 1000u), 12, VS_AM);
    vg_text(vm_st.job == VM_RESTORE || vm_st.job == VM_BACKUP ? "KEEP THE DRIVE IN.  BACK: STOP AFTER THIS ONE"
                                                              : "KEEP THE DRIVE IN.", 240, 190, VG_SMALL, VS_MID, VG_CENTER);
    vg_rect(0, 220, 480, 1, VS_SEP);
    vx_knob(0, "", "", 0);
    vx_knob(1, "", "", 0);
    vx_knob(2, "", "", 0);
    vx_knob(3, "", "", 0);
}
static void vm_files_draw(void)                    /* (v_glo.c vg_draw: the head and strip are vg_head's on TASKS) */
{
    vx_q[0] = 0;
    switch (vx_scr) {
    case VX_TASKS:
        vx_draw_tasks();
        break;
    case VX_PICK:
        vx_draw_pick();
        break;
    case VX_SAMPLE:
        vx_draw_sample();
        break;
    case VX_DX7:
        vx_draw_dx7();
        break;
    case VX_RESTORE:
        vx_draw_restore();
        break;
    case VX_REC:
        vr_draw();
        break;
    default:
        vx_draw_prog();
        break;
    }
    vn_keys_draw(vm_files_keys(), (const char *const[6]){0, 0, 0, 0, 0, 0}, 0u);
    if (vx_scr == VX_REC)
        vr_mon_key();
    if (vx_scr == VX_SAMPLE && vh_on && vs_down != 1) {   /* HEAR lit while it plays (as GLO EXIT, LATCH ON) */
        vg_rect(82, 284, 76, 34, VS_AM);
        vg_text("HEAR", 120, 285, VG_BOLD, 0x000000, VG_CENTER);
        vg_text("ON", 120, 301, VG_SMALL, 0x000000, VG_CENTER);
    }
    if (vx_bar[0] && (int32_t)(vx_bar_ms - fm1_ms) <= 0)
        vx_bar[0] = 0;
    if (vx_q[0] || vx_bar[0]) {                    /* (UX: one place for messages, y 263; the question first) */
        vg_rect(0, 263, 480, 17, 0xFFFFFF);
        vg_text(vx_q[0] ? vx_q : vx_bar, 240, 263, VG_BOLD, 0x000000, VG_CENTER);
    } else if (vx_scr != VX_PROG)
        vn_msg();                                  /* (the core's, as the other native screens; none while a job runs) */
}

/* ---- acting ---- */
static void vx_start(uint32_t ok, uint32_t task)   /* a job asked for: on to the progress screen, or why not */
{
    if (!ok) {
        vx_say(song.playing ? "STOP THE MUSIC FIRST" : "BUSY", "");
        return;
    }
    vx_task = (uint8_t)task;
    vx_after = vx_scr;
    vx_scr = VX_PROG;
}
static void vx_save(void)                          /* SAVE (DATA pushed) */
{
    vh_stop();
    if (song.playing && vx_scr != VX_PICK) {
        vx_say("STOP THE MUSIC FIRST", "");
        return;
    }
    switch (vx_scr) {
    case VX_TASKS:
        vx_task = VX_ROWT[vx_tsel % VX_NT];
        if (vx_task == VT_REC) {
            vr_open();
        } else if (vx_task == VT_BACKUP) {
            vx_chain = 0;
            vx_start((uint32_t)v_media_backup(), VT_BACKUP);
            vx_after = VX_TASKS;
        } else
            vx_pick_open();
        break;
    case VX_PICK: {
        uint32_t back = vx_depth() > 0 ? 1u : 0u;
        vx_ent_t *e;
        if (!vx_rows())
            return;
        if (back && vx_sel == 0u) {                /* up a folder */
            char *c = vx_dir + strlen(vx_dir);
            while (c > vx_dir && *c != '/')
                c--;
            *c = 0;
            vx_go_dir(vx_dir);
            return;
        }
        e = &vx_e[vx_sel - back];
        {
            char p[VIBE_MEDIA_PATH];
            vm_scpy(p, vx_dir, sizeof p);
            vm_scat(p, "/", sizeof p);
            vm_scat(p, e->name, sizeof p);
            if (e->dir) {
                vx_go_dir(p);
                return;
            }
            vm_scpy(vx_file, p, sizeof vx_file);
            vx_file_mtime = e->mtime;
        }
        vx_after = VX_PICK;
        vx_task = vx_task;
        if (vx_task == VT_SAMPLE) {                /* analysed first, then shown */
            if (v_media_wav_prep(vx_file))
                vx_scr = VX_PROG;
        } else if (vx_task == VT_DX7) {
            if (v_media_dx7_prep(vx_file))
                vx_scr = VX_PROG;
        } else if (v_media_restore_prep(vx_file))
            vx_scr = VX_PROG;
        break;
    }
    case VX_REC:
        vr_toggle();
        break;
    case VX_SAMPLE:
        if (vx_arm != 1u && vx_slot < vm_slots && vm_slot_nz[vx_slot]) {
            vx_arm = 1;                            /* (in use: SAVE again) */
            vx_used_n = -1;
            return;
        }
        vx_arm = 0;
        vx_start((uint32_t)v_media_wav_commit((int)vx_slot, (int)vx_root, (int)vx_loop), vx_task == VT_REC ? VT_REC : VT_SAMPLE);
        vx_after = VX_SAMPLE;
        break;
    case VX_DX7:
        if (vx_all && vx_arm != 3u) {
            vx_arm = 3;
            return;
        }
        if (!vx_all && vx_arm != 2u && vx_bank_used(vx_to)) {
            vx_arm = 2;
            vx_used_n = -1;
            return;
        }
        vx_arm = 0;
        vx_start((uint32_t)(vx_all ? v_media_dx7_commit(0, 0, (int)VM_FM6_N, 1)
                                   : v_media_dx7_commit((int)vx_voice, (int)vx_to, 1, 1)), VT_DX7);
        vx_after = VX_DX7;
        break;
    case VX_RESTORE: {
        uint32_t g = 0;
        if (vx_take[0] && vx_grp_has(0))
            g |= VM_GR_SONGS;
        if (vx_take[1] && vx_grp_has(1))
            g |= VM_GR_SOUNDS;
        if (vx_take[2] && vx_grp_has(2))
            g |= VM_GR_SAMPLES;
        if (vx_take[3] && vx_grp_has(3))
            g |= VM_GR_GLOBAL;
        if (!g) {
            vx_say("NOTHING TO RESTORE", "");
            return;
        }
        if (vx_arm != 4u) {
            vx_arm = 4;
            return;
        }
        vx_arm = 0;
        vm_groups = g;
        vx_chain = 1;                              /* (Jim: a backup of this VIBE first) */
        vx_start((uint32_t)v_media_backup(), VT_RESTORE);
        vx_after = VX_TASKS;
        break;
    }
    default:
        break;
    }
}
static void vx_back(void)                          /* Back */
{
    vx_arm = 0;
    switch (vx_scr) {
    case VX_PROG:
        if (vm_st.busy)
            vm_stop = 1, vx_chain = vx_chain ? 2u : 0u;   /* (a backup stops at once; a restore after this object) */
        if (vm_st.busy && vm_st.job == VM_BACKUP)
            v_media_cancel();
        break;
    case VX_PICK:
        if (vx_depth() > 0) {
            char *c = vx_dir + strlen(vx_dir);
            while (c > vx_dir && *c != '/')
                c--;
            *c = 0;
            vx_go_dir(vx_dir);
        } else
            vx_scr = VX_TASKS;
        break;
    case VX_TASKS:
        vm_files_open(0);                          /* (out of FILES: GLO's page before it) */
        break;
    case VX_REC:
        vr_back();
        break;
    default:
        if (vx_task == VT_REC && vx_scr == VX_SAMPLE) {   /* (a take's sample screen: back to RECORD) */
            if (vh_on)
                vh_stop();
            vr_open();
        } else
            vx_scr = VX_PICK;
        break;
    }
}
static void vx_turn(uint32_t knob, int n)          /* knob 0..3 (DATA = 0) */
{
    if (!n)
        return;
    switch (vx_scr) {
    case VX_TASKS:
        if (knob == 0u)
            vx_tsel = (uint8_t)clamp((int32_t)vx_tsel + n, 0, (int32_t)VX_NT - 1);
        break;
    case VX_REC:
        vr_turn(knob, n);
        break;
    case VX_PICK:
        if (knob == 0u && vx_rows())
            vx_sel = (uint32_t)clamp((int32_t)vx_sel + n, 0, (int32_t)vx_rows() - 1);
        else if (knob == 1u && vx_nsrc > 1u) {
            vx_cs = (uint32_t)clamp((int32_t)vx_cs + n, 0, (int32_t)vx_nsrc - 1);
            vx_go_dir(vx_src[vx_cs].key);
        }
        break;
    case VX_SAMPLE:
        vx_arm = 0;
        if (knob == 0u)
            vx_slot = (uint32_t)clamp((int32_t)vx_slot + n, 0, 2);
        else if (knob == 1u)
            vx_root = (uint32_t)clamp((int32_t)vx_root + n, 0, 127);
        else if (knob == 2u)
            vx_loop = n > 0;
        if (vh_on && knob != 1u)                   /* (HEAR follows the slot's room and ONCE / LOOP) */
            vh_start(vm_slot_room[vx_slot] ? 2u * (vm_slot_room[vx_slot] - 512u) : VM_MAXS, vx_loop);
        break;
    case VX_DX7:
        vx_arm = 0;
        if (knob == 0u && vm_nvox)
            vx_voice = (uint32_t)clamp((int32_t)vx_voice + n, 0, (int32_t)vm_nvox - 1);
        else if (knob == 1u)
            vx_to = (uint32_t)clamp((int32_t)vx_to + n, 0, (int32_t)VM_FM6_N - 1);
        else if (knob == 3u)
            vx_all = n > 0;
        vx_used_n = -1;
        break;
    case VX_RESTORE:
        vx_arm = 0;
        if (knob == 0u)
            vx_grp = (uint8_t)clamp((int32_t)vx_grp + n, 0, 3);
        else if (knob == 1u && vx_grp_has(vx_grp))
            vx_take[vx_grp] = n > 0;
        break;
    default:
        break;
    }
    ui.force = 1;
}
static void vm_files_key(int i)                    /* F1-F6 (v_glo.c vg_key hands them here) */
{
    const vs_key *k = vm_files_keys();
    if (i < 0 || i > 5)
        return;
    if (k[i].act == VA_GLO) {
        vg_exit();                                 /* (QA VB-09/VB-10: out of GLO, FILES closed) */
    } else if (vx_scr == VX_TASKS) {
        vg_key(i);                                 /* (<PAGE PAGE> INDEX: GLO's) */
    } else if (vx_scr == VX_REC && i == 1) {      /* MON: the input heard, on / off */
        vr_mon = !vr_mon;
        ui.force = 1;
    } else if (vx_scr == VX_SAMPLE && i == 1 && k[i].cap) {   /* HEAR: on / off */
        if (vh_on)
            vh_stop();
        else
            vh_start(vm_slot_room[vx_slot] ? 2u * (vm_slot_room[vx_slot] - 512u) : VM_MAXS, vx_loop);
        ui.force = 1;
    }
}
static void vm_files_touch(int x, int y)           /* below the strip (the strip is GLO's on TASKS) */
{
    if (y >= 282) {
        vm_files_key(x / 80);
        return;
    }
    if (y >= 220 && y < 280 && x >= VS_CX[3]) {     /* the value that says what SAVE does */
        vx_save();
        return;
    }
    if (vx_scr == VX_TASKS && y >= 72 && y < 72 + (int)VX_NT * 29) {
        uint32_t k = (uint32_t)(y - 72) / 29u;
        if (k == vx_tsel)
            vx_save();
        else
            vx_tsel = (uint8_t)k;
    } else if (vx_scr == VX_PICK && y >= 40 && y < 68 && vx_nsrc) {   /* the tabs */
        if (x < 240) {
            vx_cs = (vx_cs + 1u) % vx_nsrc;
            vx_go_dir(vx_src[vx_cs].key);
        }
    } else if (vx_scr == VX_PICK && y >= 72 && y < 72 + 6 * 24) {
        uint32_t r = vx_top + (uint32_t)(y - 72) / 24u;
        if (r < vx_rows()) {
            if (r == vx_sel)
                vx_save();
            else
                vx_sel = r;
        }
    } else if (vx_scr == VX_SAMPLE && y >= 168 && y < 194) {
        vx_slot = (uint32_t)(x / 160), vx_arm = 0;
        if (vh_on)
            vh_start(vm_slot_room[vx_slot] ? 2u * (vm_slot_room[vx_slot] - 512u) : VM_MAXS, vx_loop);
    } else if (vx_scr == VX_RESTORE && y >= 72 && y < 72 + 4 * 36) {
        uint32_t g = (uint32_t)(y - 72) / 36u;
        if (g == vx_grp && vx_grp_has(g))
            vx_take[g] = !vx_take[g];
        vx_grp = (uint8_t)g, vx_arm = 0;
    } else if (vx_scr == VX_DX7 && y >= 72 && y < 72 + 5 * 24) {
        uint32_t top = vx_voice < 2u ? 0u : vx_voice - 2u, r;
        if (top + 5u > vm_nvox)
            top = vm_nvox > 5u ? vm_nvox - 5u : 0u;
        r = top + (uint32_t)(y - 72) / 24u;
        if (r < vm_nvox)
            vx_voice = r, vx_arm = 0, vx_used_n = -1;
    }
    ui.force = 1;
}
/* the knobs, DATA, Back, F1-F6 and touches while FILES is open (1: taken) */
static int vx_event(const vibe_event *e)
{
    if (!vm_files_on())
        return 0;
    if (e->type == VIBE_EV_ENCODER) {
        int k = e->id == VE_DATA ? 0 : e->id >= VE_1 && e->id <= VE_4 ? (int)(e->id - VE_1) : -1, n;
        if (k < 0)
            return 0;
        vx_acc[k] += e->value;
        n = (int)vx_acc[k];
        vx_acc[k] -= (float)n;
        if (vx_scr != VX_PROG)
            vx_turn((uint32_t)k, n);
        return 1;
    }
    if (e->type == VIBE_EV_BUTTON && (e->id == VB_REC || e->id == VB_STOP) && vx_scr == VX_REC) {
        if (e->down && (e->id == VB_REC || vr_busy()))
            vr_toggle();                           /* (REC records, again or STOP ends: the take's keys) */
        ui.force = 1;
        return 1;
    }
    if (e->type == VIBE_EV_BUTTON && e->id == VB_RETURN && vx_scr == VX_TASKS)
        return 0;                                  /* (on its first screen Back is GLO's, as on any GLO page) */
    if (e->type == VIBE_EV_BUTTON && (e->id == VB_DATA_PUSH || e->id == VB_RETURN)) {
        if (e->down) {
            if (e->id == VB_RETURN)
                vx_back();
            else if (vx_scr != VX_PROG)
                vx_save();
        }
        ui.force = 1;
        return 1;
    }
    if (e->type == VIBE_EV_BUTTON && e->id >= VB_F1 && e->id <= VB_F6) {
        vs_down = e->down ? (int8_t)(e->id - VB_F1) : (int8_t)-1;
        if (e->down)
            vm_files_key((int)(e->id - VB_F1));
        return 1;
    }
    if (e->type == VIBE_EV_TOUCH) {
        int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
        if (e->id == VIBE_TOUCH_UP) {
            vs_down = -1;
            return vx_scr != VX_TASKS || y >= 72;
        }
        if (e->id != VIBE_TOUCH_DOWN)
            return 1;
        if (vx_scr == VX_TASKS && y < 72)
            return 0;                              /* (the strip and the pick: GLO's) */
        if (x < 40 && y < 36) {                    /* (the pick: Back) */
            vx_back();
            return 1;
        }
        vm_files_touch(x, y);
        return 1;
    }
    return 0;
}
/* a job ended: where FILES goes, what it says */
static void vx_job_done(void)
{
    char t[24];
    uint32_t e = vm_st.err;
    if (vx_scr != VX_PROG)
        return;
    if (vm_st.job == VM_BACKUP && vx_chain == 1u && !e) {   /* the backup first: now the restore */
        vx_chain = 0;
        if (!v_media_restore_commit(vx_file, vm_groups)) {
            vx_scr = VX_TASKS;
            vx_say("NOT READY", "");
        }
        return;
    }
    if (vm_st.job == VM_BACKUP && vx_chain) {      /* (the backup before a restore failed or was stopped) */
        vx_chain = 0;
        vx_scr = VX_RESTORE;
        vx_say(e == VM_E_CANCEL ? "STOPPED: NOTHING CHANGED" : vx_err(e), "");
        return;
    }
    vx_chain = 0;
    if (e) {
        vx_scr = vx_after == VX_PROG ? VX_TASKS : vx_after;
        if (vm_st.job == VM_RESTORE && (e == VM_E_GONE || e == VM_E_CANCEL) && vm_i > 1u) {
            static const char *const G[4] = {VT("SONGS", "BANKS"), VT("SOUNDS", "PRESETS"), "SAMPLES", "SETTINGS"};
            vx_say(e == VM_E_GONE ? "DRIVE REMOVED AT " : "STOPPED AT ", G[vx_grp_of(vm_plan[vm_i - 1u])]);
            if (e == VM_E_GONE)                    /* (QA VBF-FILES-13: the way back, the backup made just before) */
                vm_scat(vx_bar, ": AUTO BACKUP KEPT", sizeof vx_bar);
        } else
            vx_say(vx_err(e), "");
        return;
    }
    switch (vx_after) {
    case VX_PICK:                                  /* a file analysed: its screen */
        if (vm_st.job == VM_WAV) {
            vx_scr = VX_SAMPLE;
            vx_slot = 0;
            vx_root = vm_w.root;
            vx_loop = vx_task == VT_REC && vm_w.notrim;   /* (a take by bars: a loop at the tempo) */
            vm_smp_info();
            vx_used_n = -1;
        } else if (vm_st.job == VM_DX7) {
            vx_scr = VX_DX7;
            vx_voice = vx_to = vx_all = 0;
            vx_used_n = -1;
        } else {
            vx_scr = VX_RESTORE;
            vx_grp = 0;
            vx_take[0] = vx_take[1] = vx_take[2] = 1, vx_take[3] = 0;
            if (!vm_js.ver_ok)
                vx_say(vm_js.ver_new ? "NEWER BACKUP: USE THE WEB EDITOR" : "NOT A LIVENPERF BACKUP", "");
        }
        vx_arm = 0;
        return;
    case VX_SAMPLE:
        vm_smp_info();
        vx_scr = VX_SAMPLE;
        vm_scpy(t, "USR", sizeof t);
        t[3] = (char)('1' + vx_slot), t[4] = 0;
        vm_scat(t, vx_task == VT_REC ? " SAVED: " : " LOADED: ", sizeof t);
        vx_say(t, vm_w.name);
        if (vm_st.cut)
            vm_scat(vx_bar, ", THE END CUT", sizeof vx_bar);
        vx_used_n = -1;
        return;
    case VX_DX7: {
        char m[40], nm[12];
        vx_scr = VX_DX7;
        if (vm_st.written == 1u) {                 /* (UX: "B1 LOADED: LNP TEST01", as "USR1 LOADED: ...") */
            m[0] = 'B';
            fmt_int(m + 1, (int32_t)vm_x.slot + 1);
            vm_scat(m, " LOADED: ", sizeof m);
            vx_fm6_name(nm, vm_bank + 16u + vm_x.slot * 128u);
            vx_say(m, nm);
        } else {
            fmt_int(m, (int32_t)vm_st.written);
            vm_scat(m, " VOICES LOADED", sizeof m);
            if (vm_x.mkuser && vm_x.users < vm_st.written) {   /* (QA VBF-FILES-12: USER full, fewer made: said) */
                char t[8];
                vm_scat(m, ", ", sizeof m);
                fmt_int(t, (int32_t)vm_x.users);
                vm_scat(m, t, sizeof m);
                vm_scat(m, " USER", sizeof m);
            }
            vx_say(m, "");
        }
        vx_used_n = -1;
        return;
    }
    default:
        vx_scr = VX_TASKS;
        if (vm_st.job == VM_BACKUP) {
            char *c;
            vx_say("SAVED: ", vm_base(vm_st.path));
            vm_scpy(vx_bkdir, vm_st.path, sizeof vx_bkdir);
            c = vx_bkdir + strlen(vx_bkdir);
            while (c > vx_bkdir && *c != '/')
                c--;
            *c = 0;
        }
        else if (vm_st.job == VM_RESTORE) {
            char m[48];
            vm_scpy(m, "RESTORE DONE", sizeof m);
            if (vm_rs_conv) {
                vm_scat(m, "; SOME NEED THE WEB EDITOR", sizeof m);
            } else if (vm_st.skipped) {
                vm_scat(m, ", SKIPPED ", sizeof m);
                fmt_int(t, (int32_t)vm_st.skipped);
                vm_scat(m, t, sizeof m);
            }
            if (vm_st.failed) {                    /* (QA VBF-FILES-3: what the unit refused, said) */
                vm_scat(m, ", REFUSED ", sizeof m);
                fmt_int(t, (int32_t)vm_st.failed);
                vm_scat(m, t, sizeof m);
            }
            vx_say(m, "");
        }
        return;
    }
}
static void vx_poll(void)                          /* each frame (and on READY): the picker's lists, the jobs' ends */
{
    static uint32_t seen;
    vr_poll();
    if (vh_on && (!vm_files_on() || vx_scr != VX_SAMPLE || vm_st.busy))
        vh_stop();                                 /* (HEAR: only on the sample screen, never during a job) */
    if (vx_is_open && !vx_open_ok() && !vm_st.busy)
        vx_is_open = 0;                            /* (GLO left: FILES closes) */
    if (seen != vm_nend && !vm_st.busy && !vm_written_ev) {
        seen = vm_nend;
        vx_job_done();
        ui.force = 1;
    }
    if (!vm_files_on() || vx_scr != VX_PICK)
        return;
    if (vx_src_want)
        vx_sources();
    else if (vx_list_want)
        vx_list();
    else
        vx_probe();
}

/* ===================================================================== a self-test (wasmtest) =========== */
#ifndef V_MEDIA_SELFTEST
#define V_MEDIA_SELFTEST 0
#endif
#if V_MEDIA_SELFTEST
/* built with -DV_MEDIA_SELFTEST=1 only (targets/vibe/tests/media_test.sh): backup A, a WAV into USR1, a DX7 bank into
 * B1.., backup B, restore A, backup C (C = A: the restore put everything back). Logs "media: ..." lines. */
static uint32_t vm_t_step, vm_t_wait;
static char vm_t_src[64], vm_t_a[VIBE_MEDIA_PATH];
static void vm_t_kit(const char *nm, uint32_t from)   /* (2.5) K1 */
{
    uint32_t i;
    memset(lnp_ukt[0], 0, LNP_UKT_SZ);
    lnp_ukt[0][0] = LNP_UKT_USED, lnp_ukt[0][1] = (uint8_t)from, lnp_ukt[0][2] = LNP_UKT_VER;
    for (i = 0; i < 8u && nm[i]; i++)
        lnp_ukt[0][LNP_UKT_NAME + i] = (uint8_t)nm[i];
    for (i = 0; i < DRUM_LANES; i++)
        lnp_ukt[0][LNP_UKT_DR + 3u * i] = (uint8_t)from;
    lnp_ukt_fix(lnp_ukt[0]);
    settings_save();
}
static void vm_selftest(void)
{
    char buf[512], p[VIBE_MEDIA_PATH];
    if (vm_st.busy || vm_written_ev || !web_booted || ++vm_t_wait < 20u)
        return;
    if (vm_st.err && vm_t_step < 99u) {
        vm_log("media: test stopped: ", VM_ERR[vm_st.err]);
        vm_t_step = 99;
        return;
    }
    switch (vm_t_step) {
    case 0: {                                      /* the stick: the source with 'u' */
        int r = v_media_sources(buf, sizeof buf - 1), i, k = 0;
        if (r == VIBE_MEDIA_PENDING || r <= 0)
            return;
        buf[r] = 0;
        for (i = 0; buf[i]; ) {                    /* each line: key \t flags \t label */
            int s = i, t;
            while (buf[i] && buf[i] != '\t')
                i++;
            t = i + 1;
            if (buf[i] && buf[t] == 'u') {
                for (k = 0; s + k < i && k < 63; k++)
                    vm_t_src[k] = buf[s + k];
                vm_t_src[k] = 0;
            }
            while (buf[i] && buf[i] != '\n')
                i++;
            if (buf[i])
                i++;
        }
        vm_log("media: test stick ", vm_t_src);
        vm_t_step = vm_t_src[0] ? 1u : 99u;
        break;
    }
    case 1:                                        /* state X: a WAV in USR1, the bank's B1.. */
        vm_scpy(p, vm_t_src, sizeof p);
        vm_scat(p, "/test C3.wav", sizeof p);
        v_media_wav(p, 0, -1, 0);
        vm_t_step = 2;
        break;
    case 2:
        vm_scpy(p, vm_t_src, sizeof p);
        vm_scat(p, "/test.syx", sizeof p);
        v_media_dx7(p, 0, 0, 0);
        vm_t_step = 3;
        break;
    case 3:                                        /* backup A */
        vm_t_kit("KITA", 3);
        v_media_backup();
        vm_t_step = 4;
        break;
    case 4:                                        /* state Y: another WAV (cut), voices 6..9 to B4..B7 */
        vm_scpy(vm_t_a, vm_st.path, sizeof vm_t_a);
        vm_scpy(p, vm_t_src, sizeof p);
        vm_scat(p, "/test2 A4.wav", sizeof p);
        v_media_wav(p, 0, -1, 1);
        vm_t_step = 5;
        break;
    case 5:
        vm_scpy(p, vm_t_src, sizeof p);
        vm_scat(p, "/test.syx", sizeof p);
        v_media_dx7(p, 5, 3, 4);
        vm_t_step = 6;
        break;
    case 6:                                        /* backup B, restore A, backup C (= A) */
        vm_t_kit("KITB", 5);
        v_media_backup();
        vm_t_step = 7;
        break;
    case 7:
        v_media_restore(vm_t_a, VM_GR_DEFAULT);
        vm_t_step = 8;
        break;
    case 8:
        v_media_backup();
        vm_t_step = 9;
        break;
    case 9:
        vm_log("media: test end", "");
        vm_t_step = 99;
        break;
    default:
        break;
    }
}
#endif

/* ===================================================================== the hooks (livenperf.c) ========== */
static void vm_work(void)
{
    if (!vm_st.busy)
        return;
    switch (vm_st.job) {
    case VM_BACKUP:
        vm_backup_step();
        break;
    case VM_RESTORE:
        vm_restore_step();
        break;
    case VM_WAV:
        vm_wav_step();
        break;
    case VM_DX7:
        vm_dx7_step();
        break;
    default:
        vm_end(VM_E_BUSY);
        break;
    }
}
static void v_media_poll(void)
{
    static uint8_t asked;
    if (vm_wclose) {
        vibe_media_close(vm_wclose, 0);
        vm_wclose = 0;
    }
    if (!asked) {                                  /* (the first call asks for VIBE_EV_MEDIA) */
        char t[8];
        asked = 1;
        vibe_media_sources(t, sizeof t);
    }
#if V_MEDIA_SELFTEST
    vm_selftest();
#endif
    vm_work();
    vx_poll();
}
/* knobs A and B (the pages) walk GLO's pages through FILES too: the core's walk does not know it (QA, 96a20f5) */
static int vx_pages(const vibe_event *e)
{
    static float acc;
    int n;
    if (e->type != VIBE_EV_ENCODER || vg_index || !vx_open_ok() || vm_st.busy)
        return 0;
    if (e->id != VE_A && e->id != VE_B && !(e->id == VE_DATA && (!vm_files_on() || vx_scr == VX_TASKS)))
        return 0;                                  /* (2.3, QA V23-03: on GLO the left wheels and DATA walk the pages,
                                                    * never edit; inside a FILES task A and B, DATA is its KNOB 1) */
    vg_pages();
    if (vg_fp >= vg_np || !(vg_cp + 1u == vg_fp || vg_cp == vg_fp || vg_cp == vg_fp + 1u))
        return acc = 0.0f, 0;                      /* (away from FILES: the core's own walk) */
    acc += e->value;
    n = (int)acc;
    acc -= (float)n;
    if (n > 0 && vg_cp + 1u < vg_np)
        vg_go(vg_cp + 1u), acc = 0.0f;
    else if (n < 0 && vg_cp > 0u)
        vg_go(vg_cp - 1u), acc = 0.0f;
    return 1;
}
/* the media's step from an event, out of vibe_on_event's lock (lnp_mt.h): the step locks only its core calls
 * itself, so the audio never waits for a file read or a WAV pass (lead, d42f2f8). Nested events keep the lock. */
static void vm_step_free(void)
{
    uint32_t d = v_mt_depth;
    if (d == 1u)
        V_MT_LEAVE();
    vm_work();
    vx_poll();
    if (d == 1u)
        V_MT_ENTER();
}
static int v_media_event(const vibe_event *e)
{
    if (e->type != VIBE_EV_MEDIA)
        return vx_pages(e) || vx_event(e);
    if (e->id == VIBE_MEDIA_EV_WRITTEN && vm_written_ev && (uint32_t)e->value == vm_written_ev) {
        vm_written_ev = 0;
        vm_st.busy = 1;                            /* (vm_end below reports it) */
        if (e->down)
            vm_end(VM_OK);
        else
            vm_end(VM_E_GONE);
        return 1;
    }
    if (e->id == 100) {                            /* lnp-host's own: the copy of what was saved, on the USB stick */
        const char *m = e->down ? "COPIED TO USB" : "USB COPY FAILED, CARD OK";
        if (vm_files_on())
            vx_say(m, "");
        else
            ui_message(m);
        return 1;
    }
    if (e->id == VIBE_MEDIA_EV_SOURCES)
        vx_src_want = 1;                           /* (FILES' tabs) */
    if ((e->id == VIBE_MEDIA_EV_SOURCES && !e->down && vm_st.busy) || e->id == VIBE_MEDIA_EV_READY)
        vm_step_free();                            /* (a stick pulled: the next read says -1; READY: also when the
                                                      host does not draw, the plugin closed) */
    return 1;
}


/* ===================================================================== (5) RECORD SAMPLE (Jim 2026-12-19) ======
 * FILES > RECORD SAMPLE: the audio input into RAM (vr_img, a whole WAV), then the WAV chain above as if loaded from a
 * drive: outline, trim, ROOT, ONCE / LOOP, HEAR, SAVE into USR1-3 (the coordinator, D1-D3: next to LOAD SAMPLE, the take
 * also kept as a WAV in "VIBE FM/livenperf/", a length by bars too). The audio side (v_rec_audio) only copies the chosen
 * input into vr_img and measures it; the control flow starts, stops, and hands the take over (vr_poll). */
enum { VR_OFF, VR_READY, VR_WAIT, VR_REC, VR_END, VR_HELD };
static volatile uint32_t vr_st, vr_n, vr_lim, vr_auto, vr_clip;
static volatile int32_t vr_in = -1;               /* the input: 0.. (IN 1, IN 2, the interface's IN 3..); -1 IN 1 + 2 */
static volatile float vr_pk;                       /* the peak since the screen last read it */
static uint32_t vr_len, vr_take, vr_none;          /* vr_len: 0 FREE, 1 / 2 / 4 bars; vr_none: blocks seen without input */
static int vr_wh;                                  /* the take's WAV being written (handle), its place */
static uint32_t vr_wpos;
static char vr_wpath[VIBE_MEDIA_PATH];
static char vr_wnm[24];                           /* (QA REC-01: the take's WAV asked for again while the host says PENDING) */
static uint32_t vr_wtry;                           /* frames left to ask again (0: not waiting) */
#define VR_PRE 4096u                               /* AUTO: the sound just before it started (up to 50 ms) */
static int16_t vr_pre[VR_PRE];
static uint32_t vr_pw;
static float vr_hx, vr_hy;                         /* a 20 Hz high-pass: no DC in the take */
static int vr_busy(void) { return vr_st == VR_WAIT || vr_st == VR_REC; }
static uint32_t vr_clip_t;                         /* the last CLIP, shown 2 s */
static void vr_mon_key(void)                       /* F2: MON OFF / ON, lit while on (UX) */
{
    VX_RK[1].sub = vr_mon ? "ON" : "OFF";
    if (vr_mon && vs_down != 1) {
        vg_rect(82, 284, 76, 34, VS_AM);
        vg_text("MON", 120, 285, VG_BOLD, 0x000000, VG_CENTER);
        vg_text("ON", 120, 301, VG_SMALL, 0x000000, VG_CENTER);
    }
}
static uint32_t vr_rate(void) { return (uint32_t)(v_sr > 8000.0f ? v_sr : 48000.0f); }
static uint32_t vr_max(void)                       /* the most a take holds: a slot's 7.4 s and a little, or the RAM */
{
    uint32_t m = (uint32_t)((uint64_t)VM_MAXS * vr_rate() / VM_RATE);   /* (UX: what a slot really keeps, ~7.4 s) */
    return m < VR_MAXF ? m : VR_MAXF;
}
static void vr_put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void vr_put32(uint8_t *p, uint32_t v) { vr_put16(p, v & 0xFFFFu), vr_put16(p + 2, v >> 16); }
static void vr_header(uint32_t n)                  /* the RIFF header of n mono 16-bit frames at the host's rate */
{
    uint32_t sr = vr_rate();
    memcpy(vr_img, "RIFF", 4), vr_put32(vr_img + 4, 36u + 2u * n), memcpy(vr_img + 8, "WAVEfmt ", 8);
    vr_put32(vr_img + 16, 16u), vr_put16(vr_img + 20, 1u), vr_put16(vr_img + 22, 1u), vr_put32(vr_img + 24, sr);
    vr_put32(vr_img + 28, sr * 2u), vr_put16(vr_img + 32, 2u), vr_put16(vr_img + 34, 16u);
    memcpy(vr_img + 36, "data", 4), vr_put32(vr_img + 40, 2u * n);
}

/* ---- the audio side (livenperf.c vibe_on_audio, after the mix): nothing but copies and sums ---- */
static void v_rec_audio(float *l, float *r, int frames)
{
    uint32_t st = __atomic_load_n(&vr_st, __ATOMIC_ACQUIRE), n, lim;
    const float *a, *b = 0;
    float pk = vr_pk, R;
    int i, in = vr_in, mon = vr_mon != 0u;
    if (st == VR_OFF || st == VR_HELD)
        return;
    a = vibe_input(in < 0 ? 0 : in);
    if (in < 0)
        b = vibe_input(1);
    if (!a && !b) {
        vr_none++;
        return;
    }
    vr_none = 0;
    R = 1.0f - 6.2831853f * 20.0f / (float)vr_rate();
    n = vr_n, lim = vr_lim;
    for (i = 0; i < frames; i++) {
        float x = (a ? a[i] : 0.0f) + (b ? b[i] : 0.0f), y, m;
        int32_t q;
        if (in < 0 && a && b)
            x *= 0.5f;
        x = x == x ? x : 0.0f;                     /* (NaN: 0) */
        y = x - vr_hx + R * vr_hy;
        vr_hx = x, vr_hy = y;
        m = y < 0.0f ? -y : y;
        if (m > pk)
            pk = m;
        if (m >= 0.999f)
            vr_clip = 1;
        if (mon) {
            l[i] += x, r[i] += x;
            l[i] = l[i] > 1.0f ? 1.0f : l[i] < -1.0f ? -1.0f : l[i];
            r[i] = r[i] > 1.0f ? 1.0f : r[i] < -1.0f ? -1.0f : r[i];
        }
        q = (int32_t)(y * 32767.0f);
        q = q > 32767 ? 32767 : q < -32767 ? -32767 : q;
        if (st == VR_WAIT) {                       /* AUTO: waits for a sound over -34 dB, keeps 50 ms before it */
            vr_pre[vr_pw++ % VR_PRE] = (int16_t)q;
            if (m > 0.02f) {
                uint32_t k = vr_rate() / 20u, j;
                k = k > VR_PRE ? VR_PRE : k > vr_pw ? vr_pw : k;
                for (j = 0; j < k && n < lim; j++, n++) {
                    int16_t v = vr_pre[(vr_pw - k + j) % VR_PRE];
                    vr_img[44u + 2u * n] = (uint8_t)v, vr_img[45u + 2u * n] = (uint8_t)((uint16_t)v >> 8);
                }
                st = VR_REC;
            }
        } else if (st == VR_REC) {
            vr_img[44u + 2u * n] = (uint8_t)q, vr_img[45u + 2u * n] = (uint8_t)((uint16_t)q >> 8);
            if (++n >= lim) {
                st = VR_END;
                break;
            }
        }
    }
    vr_pk = pk;
    __atomic_store_n(&vr_n, n, __ATOMIC_RELEASE);
    if (st != __atomic_load_n(&vr_st, __ATOMIC_ACQUIRE) && (st == VR_REC || st == VR_END))
        __atomic_store_n(&vr_st, st, __ATOMIC_RELEASE);   /* (the control flow sets only READY / WAIT / REC / END) */
}

/* ---- the control flow ---- */
static void vr_open(void)
{
    vibe_request(VIBE_REQ_AUDIO_INPUT);            /* (the browser asks once; the VIBE's host: the interface's inputs) */
    if (vr_st == VR_OFF || vr_st == VR_HELD)
        __atomic_store_n(&vr_st, VR_READY, __ATOMIC_RELEASE);
    vr_pk = 0.0f, vr_clip = 0;
    if (vr_st == VR_READY)
        vr_n = 0;                                  /* (the last take's time not shown as this one's) */
    vx_scr = VX_REC;
    vx_task = VT_REC;
    vx_arm = 0;
    ui.force = 1;
}
static void vr_back(void)
{
    if (vr_busy()) {                               /* (Back during a take: thrown away, never kept by surprise) */
        __atomic_store_n(&vr_st, VR_READY, __ATOMIC_RELEASE);
        vr_n = 0;                                  /* (QA REC-02: the thrown take's time not shown) */
        vx_say("TAKE THROWN AWAY", "");
        return;
    }
    __atomic_store_n(&vr_st, VR_OFF, __ATOMIC_RELEASE);
    vr_mon = 0;
    vx_scr = VX_TASKS;
}
static void vr_toggle(void)                        /* REC, DATA PUSH: record; again (or STOP): the take ends */
{
    uint32_t st = vr_st;
    if (st == VR_WAIT || st == VR_REC) {
        __atomic_store_n(&vr_st, VR_END, __ATOMIC_RELEASE);
        return;
    }
    if (st != VR_READY)
        return;
    if (vr_wh > 0 || vr_wtry) {
        vx_say("SAVING THE LAST TAKE", "");
        return;
    }
    if (vr_none > 8u)
        return;                                    /* (the screen says NO INPUT) */
    {
        uint32_t m = vr_max(), lim = m;
        if (vr_len) {                              /* bars of 4 beats at the bank's tempo */
            uint32_t bpm = bpm_div() ? (uint32_t)bpm_div() : 120u;
            lim = (uint32_t)((uint64_t)vr_rate() * 60u * 4u * vr_len / bpm);
            if (lim > m) {
                vx_say("TOO LONG: FEWER BARS OR FASTER", "");
                return;
            }
        }
        vr_lim = lim;
    }
    vr_n = 0, vr_pw = 0, vr_clip = 0, vr_hx = vr_hy = 0.0f;
    __atomic_store_n(&vr_st, vr_auto ? VR_WAIT : VR_REC, __ATOMIC_RELEASE);
}
static void vr_turn(uint32_t knob, int n)
{
    if (vr_busy())
        return;                                    /* (nothing changes under a take) */
    if (knob == 0u) {
        int c = vibe_input_count(), k = vr_in + n;
        vr_in = k < -1 ? -1 : k > c - 1 ? c - 1 : k;
    } else if (knob == 1u) {
        vr_auto = n > 0;
    } else if (knob == 2u) {
        static const uint8_t L[4] = {0, 1, 2, 4};
        uint32_t i = vr_len == 4u ? 3u : vr_len;
        i = (uint32_t)clamp((int32_t)i + n, 0, 3);
        vr_len = L[i];
    }
    ui.force = 1;
}
static void vr_nofile(int say)                     /* (QA REC-03: no WAV on the drive: the name without .WAV, and said) */
{
    char *d = vx_file;
    while (*d && *d != '.')
        d++;
    *d = 0;
    if (say)
        vx_say("TAKE NOT ON DRIVE: SAVE TO USR", "");
    ui.force = 1;
}
static void vr_poll(void)
{
    uint32_t st = __atomic_load_n(&vr_st, __ATOMIC_ACQUIRE);
    if (vx_scr == VX_REC && !vm_files_on() && !vr_busy())
        __atomic_store_n(&vr_st, VR_OFF, __ATOMIC_RELEASE), vr_mon = 0;   /* (FILES left: the input not watched) */
    if (st == VR_END) {
        uint32_t n = __atomic_load_n(&vr_n, __ATOMIC_ACQUIRE);
        char nm[24];
        if (n < vr_rate() / 20u) {                 /* (under 50 ms: nothing kept) */
            __atomic_store_n(&vr_st, VR_READY, __ATOMIC_RELEASE);
            vx_say("TOO SHORT: NOTHING KEPT", "");
            return;
        }
        __atomic_store_n(&vr_st, VR_HELD, __ATOMIC_RELEASE);   /* (the audio side leaves vr_img alone) */
        vr_header(n);
        vr_size = 44u + 2u * n;
        vr_take++;
        vm_scpy(nm, "rec ", sizeof nm);
        fmt_int(nm + 4, (int32_t)vr_take);
        vm_scat(nm, ".wav", sizeof nm);
        vm_scpy(vr_wnm, nm, sizeof vr_wnm);
        vr_wh = 0, vr_wtry = 400u;                 /* (D2: the take kept as it came; asked below, again while PENDING) */
        vr_wpos = 0;
        vx_file[0] = VR_MEMP, vx_file[1] = '/';
        vm_scpy(vx_file + 2, nm, sizeof vx_file - 2u);
        vx_upper(vx_file + 2);
        vx_file_mtime = 0;
        if (v_media_wav_prep(vx_file)) {
            vm_w.notrim = vr_len != 0u;            /* (D3: a take by bars keeps its length: a loop at the tempo) */
            vx_after = VX_PICK;
            vx_scr = VX_PROG;
        } else {
            __atomic_store_n(&vr_st, VR_READY, __ATOMIC_RELEASE);
            vx_say("BUSY", "");
        }
    }
    if (vr_wtry) {                                 /* the take's WAV: created at the host's pace (about 6 s at most) */
        int h = vibe_media_create(vr_wnm, vr_wpath, sizeof vr_wpath);
        if (h == VIBE_MEDIA_PENDING && --vr_wtry)
            return;
        vr_wtry = 0;
        vr_wh = h > 0 ? h : 0;                     /* (-1: no drive, fine, said by the name; PENDING to the end: said) */
        if (h <= 0)
            vr_nofile(h == VIBE_MEDIA_PENDING);
    }
    if (vr_wh > 0) {                               /* the WAV, a piece each frame (never from the audio side) */
        uint32_t left = vr_size - vr_wpos, k = left > 32768u ? 32768u : left;
        int r = k ? vibe_media_append(vr_wh, vr_img + vr_wpos, (int)k) : 0;
        if (r == 0 && k)
            vr_wpos += k;
        if (r < 0 && r != VIBE_MEDIA_PENDING) {
            vibe_media_close(vr_wh, 0);
            vr_wh = 0;
            vr_nofile(1);
        } else if (vr_wpos >= vr_size) {
            vibe_media_close(vr_wh, 1);
            vr_wh = 0;
        }
    }
}
static float vr_db(float a)                        /* 20 log10 a, for the meter (no libm here): the float's exponent */
{                                                  /* and a parabola for the mantissa, within 0.1 dB */
    union { float f; uint32_t u; } x;
    float m, l2;
    if (!(a > 0.000001f))
        return -120.0f;
    x.f = a;
    l2 = (float)(int32_t)((x.u >> 23) & 0xFFu) - 127.0f;
    x.u = (x.u & 0x007FFFFFu) | 0x3F800000u;
    m = x.f;                                       /* 1..2 */
    l2 += (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;
    return 6.0206f * l2;
}
static void vr_draw(void)
{
    uint32_t st = vr_st, n = vr_n, sr = vr_rate(), lim = vr_busy() ? vr_lim : (vr_len ? 0u : vr_max());
    float pk = vr_pk;
    char t[40], v[24];
    int w;
    vr_pk = pk * 0.85f;                            /* (the meter falls back slowly) */
    vx_head("RECORD SAMPLE", 0);
    if (vr_in < 0)
        vm_scpy(t, "IN 1 + 2", sizeof t);
    else if (vibe_input_name(vr_in) && vibe_input_name(vr_in)[0])
        vm_scpy(t, vibe_input_name(vr_in), sizeof t);
    else
        vm_scpy(t, "IN ", sizeof t), fmt_int(t + 3, (int32_t)vr_in + 1);
    vx_upper(t);
    if (vr_clip)
        vr_clip_t = fm1_ms | 1u, vr_clip = 0;     /* (UX: CLIP held 2 s) */
    if (vr_clip_t && (int32_t)(fm1_ms - vr_clip_t) > 2000)
        vr_clip_t = 0;

    vx_strip(t, "");
    if (vr_clip_t) {
        vg_rect(398, 42, 72, 23, VS_RE);
        vg_text("CLIP", 434, 45, VG_BOLD, 0xFFFFFF, VG_CENTER);
    }
    /* the level: -60..0 dB across 440 px, red over -1 dB */
    vg_frame(18, 84, 444, 30, st == VR_REC ? 2 : 1, st == VR_REC ? VS_RE : VS_SEP);
    {
        float d = vr_db(pk);
        int x = (int)((d + 60.0f) * 440.0f / 60.0f);
        x = x < 0 ? 0 : x > 440 ? 440 : x;
        vg_rect(20, 86, x, 26, VS_GR);           /* (UX: green under -12 dB, amber to -3, red above) */
        if (x > 440 * 48 / 60)
            vg_rect(20 + 440 * 48 / 60, 86, x - 440 * 48 / 60, 26, VS_AM);
        if (x > 440 * 57 / 60)
            vg_rect(20 + 440 * 57 / 60, 86, x - 440 * 57 / 60, 26, VS_RE);
        vg_rect(20 + 440 * 48 / 60, 84, 1, 30, VS_MID);   /* (-12 dB: a good take's top) */
    }
    vg_text("-60", 20, 116, VG_SMALL, VS_DIM, VG_LEFT);
    vg_text("-12", 20 + 440 * 48 / 60, 116, VG_SMALL, VS_DIM, VG_CENTER);
    vg_text("0 DB", 460, 116, VG_SMALL, VS_DIM, VG_RIGHT);
    /* what it does now, the time */
    vm_scpy(t, st == VR_WAIT ? "WAITING FOR A SOUND" : st == VR_REC ? "RECORDING" : vr_wh > 0 || vr_wtry ? "SAVING THE TAKE"
                                                                                               : "REC OR DATA PUSH: RECORD", sizeof t);
    if (vr_none > 8u && !vr_busy()) {              /* (UX: no input, said where RECORDING goes; REC does nothing) */
        vg_text("NO INPUT", 240, 132, VG_BIG, VS_AM, VG_CENTER);
        vg_text("CONNECT OR ALLOW IT", 240, 166, VG_MED, VS_MID, VG_CENTER);
    } else
        vg_text(t, 240, 132, VG_BIG, st == VR_REC ? VS_RE : st == VR_WAIT ? VS_AM : VS_HI, VG_CENTER);   /* (UX: read at 1 m) */
    if (vr_none > 8u && !vr_busy()) {
    } else if (lim) {
        uint32_t ds = (uint32_t)((uint64_t)n * 10u / sr), dl = (uint32_t)((uint64_t)lim * 10u / sr);
        fmt_int(v, (int32_t)(ds / 10u));
        vm_scat(v, ".", sizeof v), fmt_int(v + strlen(v), (int32_t)(ds % 10u));
        vm_scat(v, " / ", sizeof v), fmt_int(v + strlen(v), (int32_t)(dl / 10u));
        vm_scat(v, ".", sizeof v), fmt_int(v + strlen(v), (int32_t)(dl % 10u));
        vm_scat(v, " S", sizeof v);
        w = vg_text(v, 240, 160, VG_BIG, st == VR_REC ? VS_HI : VS_MID, VG_CENTER);
        (void)w;
        vg_rect(20, 196, 440, 4, VS_SEP);
        vg_rect(20, 196, (int)((uint64_t)n * 440u / (lim ? lim : 1u)), 4, st == VR_REC ? VS_RE : VS_AM);
    } else {
        vg_text(vr_len ? "STOPS BY ITSELF AT THE LAST BAR" : "", 240, 166, VG_SMALL, VS_MID, VG_CENTER);
    }
    vg_text(vr_mon ? "MON ON: THE INPUT IS HEARD" : "", 240, 204, VG_SMALL, VS_AM, VG_CENTER);
    vg_rect(0, 220, 480, 1, VS_SEP);
    vx_knob(0, "IN", vr_in < 0 ? "1+2" : (fmt_int(v, (int32_t)vr_in + 1), v), 1);
    vx_knob(1, "START", vr_auto ? "AUTO" : "MANUAL", 1);
    {
        char b[12];
        if (!vr_len)
            vm_scpy(b, "FREE", sizeof b);
        else
            fmt_int(b, (int32_t)vr_len), vm_scat(b, vr_len == 1u ? " BAR" : " BARS", sizeof b);
        vx_knob(2, "LENGTH", b, 1);
    }
    vx_knob(3, "SAVE", vr_busy() ? "STOP" : vr_none > 8u ? "--" : "REC", vr_busy() || vr_none <= 8u);
}
