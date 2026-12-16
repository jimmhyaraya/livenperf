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
    VM_E_NOSLOT, VM_E_EMPTY, VM_E_CHANGED, VM_E_BUSY, VM_E_NODEVICE, VM_E_CANCEL
};
static const char *const VM_ERR[] = { "OK", "NO MEDIA HERE", "NOWHERE TO WRITE", "FILE OR STICK GONE", "NOT A VALID FILE",
    "STOP THE SONG FIRST", "LEAVE SHOW FIRST", "REFUSED: OTHER VERSION", "FLASH ERROR", "NO SUCH SLOT", "NO AUDIO",
    "CHANGED WHILE READING", "BUSY", "NOT READY", "CANCELLED" };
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
    n = web_sysex(vm_qn);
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
static uint32_t vm_slots, vm_slot_room[4];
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
        p++;
        while (p < na && a[p])
            p++;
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
/* the bytes [off, off + n) (n <= the window), or 0: not here yet (come back) – vm_gone set when the file is gone.
 * At the end of the file fewer: *got */
static const uint8_t *vm_at(uint64_t off, uint32_t n, uint32_t *got)
{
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
static uint32_t vm_written_ev;                     /* 1 = waiting for VIBE_MEDIA_EV_WRITTEN of vm_wh */
static void vm_end(uint32_t err)
{
    if (vm_wh) {
        vibe_media_close(vm_wh, 0);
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
    vm_step = vm_i = vm_j = 0;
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
static const uint8_t VM_G_SONGS[] = { 51, 41, 42, 43, 44, 45, 46, 47, 48, 49, 40 };
static const uint8_t VM_G_SOUNDS[] = { 6, 7, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 8, 9, 50 };
static const uint8_t VM_G_SAMPLES[] = { 32, 33, 34 };
static const uint8_t VM_G_GLOBAL[] = { 11, 10, 1, 96 };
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
        vm_puts("{\"format\":\"livenperf-backup\",\"version\":2,\"kind\":\"full\",\"firmware\":\"");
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
    uint8_t fmt_ok, ver_ok;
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
        vm_js.ver_ok = vm_js.num >= 1u;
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
                    vm_js.fmt_ok = !strcmp(vm_js.sv, "livenperf-backup");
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
            if (d >= 8)
                return -1;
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
static int v_media_restore(const char *path, uint32_t groups)
{
    if (!vm_start(VM_RESTORE))
        return 0;
    vm_scpy(vm_st.path, path, sizeof vm_st.path);
    vm_groups = groups ? groups : VM_GR_DEFAULT;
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
    return (int)o;
}
static uint8_t vm_obj[4096];                       /* an object's next piece (and a sample's header) */
static uint32_t vm_objn, vm_rs_id, vm_rs_pos, vm_rs_songs_failed;
static uint8_t vm_hdr[512];
static void vm_rs_skip(uint32_t id, const char *why)
{
    vm_st.skipped++;
    vm_logn(why, id);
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
                    vm_end(VM_E_BADFILE);
                    return;
                }
                vm_step = 2;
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
        vm_i = 0;
        vm_step = 3;
        vm_logn("media: restore objects ", vm_nplan);
    }
    while (vm_step == 3 || vm_step == 4 || vm_step == 5) {
        const vm_ix_t *x;
        const vm_obj_t *u;
        uint32_t id, rc;
        if (vm_step == 3) {                        /* the next object: may it go? */
            if (vm_i >= vm_nplan) {
                vm_st.permille = 1000;
                vm_end(VM_OK);
                return;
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
                if (!x->len)
                    continue;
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
            if ((id == 51u || id == 8u || id == 9u || id == 50u || (id >= 1u && id <= 11u) || id == 96u) && !x->len)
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
            vm_rs_pos = 0;
            vm_what("WRITING", -1);
            vm_step = 4;
            if (id >= 41u && id <= 49u && !x->len) {   /* an empty bank: the unit's length of zeros */
                vm_step = 5;
            }
        }
        id = vm_rs_id;
        x = &vm_ix[id];
        if (vm_step == 5) {                        /* an empty song bank: written as zeros */
            uint32_t bank = 0, k, crc = ~0u;
            for (k = 41; k <= 49u; k++) {
                const vm_obj_t *s = vm_listed(k);
                if (s && s->len)
                    bank = s->len;
            }
            memset(vm_obj, 0, 256);
            for (k = 0; k < bank; k += 256u)
                crc = vm_crc(crc, vm_obj, bank - k > 256u ? 256u : bank - k);
            rc = vm_bk_put(0, id, bank, ~crc, 0, 0);
            for (k = 0; !rc && k < bank; k += 256u)
                rc = vm_bk_put(1, id, k, 0, vm_obj, bank - k > 256u ? 256u : bank - k);
            if (!rc)
                rc = vm_bk_put(2, id, 0, 0, 0, 0);
            if (rc == 3u || rc == 6u || rc == 99u) {
                vm_end(rc == 99u ? VM_E_NODEVICE : vm_rc_err(rc));
                return;
            }
            if (rc) {
                vm_st.failed++;
                vm_rs_songs_failed = 1;
                vm_logn("media: refused ", id);
            } else
                vm_st.written++;
            vm_step = 3;
            continue;
        }
        if (vm_step == 4) {                        /* an object from the file, 8 pieces a call */
            int smp = id >= 32u && id <= 34u, k;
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
            if (rc == 3u || rc == 6u || rc == 99u) {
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
    uint32_t len, dlen, wpos;
    char name[12];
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
            vm_w.sr = (uint32_t)vm_round(m * vm_pow2((int)e - 16383 - 63));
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
        vm_hpos += 8u + n + (n & 1u);
    }
    if (vm_hpos + 8u <= vm_size && k == 64)
        return 0;                                  /* (more chunks: on at the next call) */
    if (!vm_w.ch || !vm_w.sr || !vm_w.data || !vm_w.bits)
        return -1;
    vm_w.bps = vm_w.aiff ? (vm_w.bits + 7u) >> 3 : vm_w.bits >> 3;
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
        if (a > vm_w.pk)
            vm_w.pk = a;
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
        vm_w.th = vm_w.pk * 0.001;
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
static void vm_build_slot(void)                    /* vm_y[0 .. len) -> vm_img (samples.js slotImage / buildSlot) */
{
    uint32_t n = vm_w.len, i, dl = (n + 1u) >> 1;
    int32_t pred = 0, idx = 0;
    double pk = 1e-9;
    uint8_t *h = vm_img, *d = vm_img + 512;
    for (i = 0; i < n; i++) {
        double a = vm_y[i] < 0 ? -(double)vm_y[i] : (double)vm_y[i];
        if (a > pk)
            pk = a;
    }
    memset(vm_img, 0xFF, sizeof vm_img);
    memset(h, 0, 480);
    for (i = 0; i < n; i++) {
        double v = (double)vm_y[i] / pk * 30000.0;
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
        vm_w.room = 2u * (vm_slot_room[vm_w.slot] - 512u);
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
        {                                          /* trimmed [a, b), cut to the slot (fade 441 samples) */
            uint64_t len = vm_w.a == (uint64_t)-1 ? 0u : vm_w.b - vm_w.a;
            uint32_t max = vm_w.room < VM_MAXS ? vm_w.room : VM_MAXS, i, F;
            if (len < 2u) {
                vm_end(VM_E_EMPTY);
                return;
            }
            vm_st.cut = len > max;
            if (len > max) {
                len = max;
                F = max < 441u ? max : 441u;
                for (i = 0; i < F; i++)
                    vm_y[len - 1u - i] *= (float)((double)i / F);
            }
            vm_w.len = (uint32_t)len;
            vm_st.seconds10 = (uint16_t)(len * 10u / VM_RATE);
        }
        vm_build_slot();
        vm_w.wpos = 0;
        vm_what("WRITING USR", (int)vm_w.slot + 1);
        vm_step = 4;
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
static struct { uint32_t first, slot, count; } vm_x;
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
    vm_log("media: dx7 ", path);
    return 1;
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
        vm_what("WRITING FM6 BANK", -1);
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
        vm_st.permille = 1000;
        vm_end(VM_OK);
    }
}

/* ===================================================================== the browser's lists ============== */
/* for the MEDIA page (UX): the sources ("<key>\t<flags>\t<label>\n") and a folder's entries ("d\t\t<name>\n",
 * "f\t<bytes>\t<name>\n"), as the host gives them; VIBE_MEDIA_PENDING: ask again at the next frame */
static int v_media_sources(char *out, int max) { return vibe_media_sources(out, max); }
static int v_media_list(const char *folder, int skip, char *out, int max) { return vibe_media_list(folder, skip, out, max); }

/* ===================================================================== a self-test (wasmtest) =========== */
#ifndef V_MEDIA_SELFTEST
#define V_MEDIA_SELFTEST 0
#endif
#if V_MEDIA_SELFTEST
/* built with -DV_MEDIA_SELFTEST=1 only (targets/vibe/tests/media_test.sh): backup A, a WAV into USR1, a DX7 bank into
 * B1.., backup B, restore A, backup C (C = A: the restore put everything back). Logs "media: ..." lines. */
static uint32_t vm_t_step, vm_t_wait;
static char vm_t_src[64], vm_t_a[VIBE_MEDIA_PATH];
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
    if (!asked) {                                  /* (the first call asks for VIBE_EV_MEDIA) */
        char t[8];
        asked = 1;
        vibe_media_sources(t, sizeof t);
    }
#if V_MEDIA_SELFTEST
    vm_selftest();
#endif
    vm_work();
}
static int v_media_event(const vibe_event *e)
{
    if (e->type != VIBE_EV_MEDIA)
        return 0;
    if (e->id == VIBE_MEDIA_EV_WRITTEN && vm_written_ev && (uint32_t)e->value == vm_written_ev) {
        vm_written_ev = 0;
        vm_st.busy = 1;                            /* (vm_end below reports it) */
        if (e->down)
            vm_end(VM_OK);
        else
            vm_end(VM_E_GONE);
        return 1;
    }
    if (e->id == VIBE_MEDIA_EV_SOURCES && !e->down && vm_st.busy)
        vm_work();                                 /* (a stick pulled: the next read says -1) */
    if (e->id == VIBE_MEDIA_EV_READY)
        vm_work();                                 /* (also when the host does not draw: the plugin, closed) */
    return 1;
}
