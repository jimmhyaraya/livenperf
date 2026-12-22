/* SPDX-License-Identifier: GPL-3.0-only
 * QA (lnp-host): a stand-in for alsa-lib, enough for lnp_linux.c, so its MIDI path (midi_open, seq_connect_all,
 * midi_poll, midi_send, lnp_route.h) runs as on the Orange Pi without /dev/snd: an ALSA sequencer with devices that
 * plug in and out, subscriptions, announcements, SysEx and short messages, and every message the host sends recorded
 * per device. The PCM side is a stub (the tests run --audio none). Linked instead of libasound: no library at all, so
 * the same harness builds for ARM64 (zig cc, musl) and runs under qemu.
 *
 * Fidelity kept where lnp_linux.c depends on it:
 *   - a device's messages reach the host only through a subscription it made (snd_seq_connect_from);
 *   - "to subscribers" reaches only the devices the host subscribed to (snd_seq_connect_to); a direct destination
 *     reaches that device even unsubscribed, as ALSA does; a gone client: -ENOENT;
 *   - subscribing twice is refused (-EBUSY), as ALSA does: no doubled delivery;
 *   - a device unplugged loses its subscriptions; the host hears PORT_EXIT and CLIENT_EXIT on the announce port;
 *   - plugged: CLIENT_START and PORT_START; client ids as ALSA gives USB cards (20, 24, 28 ...) or the test's own.
 * Not modelled: queues, timestamps, ALSA's own SysEx splitting (one event a message, as lnp_linux.c assumes). */
#ifndef QA_FAKESEQ_H
#define QA_FAKESEQ_H
#include <alsa/asoundlib.h>

#define FS_MAXDEV 8
#define FS_LOG (1 << 20)
typedef struct {
    int used, client, port, hardware, readable, writable;
    char name[32];
    int sub_in, sub_out;                  /* host subscribed: device -> host, host -> device */
    uint8_t *log;                         /* what reached it, as MIDI bytes */
    int nlog, lost;
} fs_dev;
static fs_dev fs_devs[FS_MAXDEV];
#define FS_QN 65536
static snd_seq_event_t fs_q[FS_QN];       /* the host's input queue */
static uint8_t *fs_qx[FS_QN];             /* (each SysEx's bytes) */
static int fs_qw, fs_qr, fs_qdrop;
static uint8_t *fs_cur_x;
static int fs_host_client = 128, fs_host_port = -1, fs_announce = 0, fs_open_calls;
static long fs_out_events, fs_out_to_gone, fs_dup_subs;
struct _snd_seq { int dummy; };
static struct _snd_seq fs_seq_obj;

static fs_dev *fs_find(int c)
{
    int i;
    for (i = 0; i < FS_MAXDEV; i++)
        if (fs_devs[i].used && fs_devs[i].client == c)
            return &fs_devs[i];
    return 0;
}
static fs_dev *fs_findp(int c, int p)                 /* a client may have more than one port (fs_plug_port) */
{
    int i;
    for (i = 0; i < FS_MAXDEV; i++)
        if (fs_devs[i].used && fs_devs[i].client == c && fs_devs[i].port == p)
            return &fs_devs[i];
    return 0;
}
static int fs_pipe[2] = {-1, -1};                 /* readable while the queue holds something: poll() wakes, as ALSA's */
static void fs_push(const snd_seq_event_t *e, const uint8_t *x, int n)
{
    if (fs_pipe[0] < 0 && pipe(fs_pipe) == 0) {
        fcntl(fs_pipe[0], F_SETFL, O_NONBLOCK), fcntl(fs_pipe[1], F_SETFL, O_NONBLOCK);
    }
    if (fs_qw == fs_qr && fs_pipe[1] >= 0) {
        char c = 1;
        (void)!write(fs_pipe[1], &c, 1);
    }
    if (fs_qw - fs_qr >= FS_QN) {
        fs_qdrop++;
        return;
    }
    fs_q[fs_qw % FS_QN] = *e;
    free(fs_qx[fs_qw % FS_QN]);
    fs_qx[fs_qw % FS_QN] = 0;
    if (x) {
        fs_qx[fs_qw % FS_QN] = malloc((size_t)n);
        memcpy(fs_qx[fs_qw % FS_QN], x, (size_t)n);
    }
    fs_qw++;
}
static void fs_announce_ev(int type, int c, int p)
{
    snd_seq_event_t e;
    memset(&e, 0, sizeof e);
    if (!fs_announce)
        return;
    e.type = (snd_seq_event_type_t)type;
    e.source.client = SND_SEQ_CLIENT_SYSTEM, e.source.port = SND_SEQ_PORT_SYSTEM_ANNOUNCE;
    e.data.addr.client = (unsigned char)c, e.data.addr.port = (unsigned char)p;
    fs_push(&e, 0, 0);
}
/* the test's side */
static fs_dev *fs_plug_port(const char *name, int client, int port, int hardware)   /* port 0 first */
{
    int i;
    for (i = 0; i < FS_MAXDEV && fs_devs[i].used; i++)
        ;
    if (i == FS_MAXDEV)
        return 0;
    memset(&fs_devs[i], 0, sizeof fs_devs[i]);
    fs_devs[i].used = 1, fs_devs[i].client = client, fs_devs[i].port = port, fs_devs[i].hardware = hardware;
    fs_devs[i].readable = fs_devs[i].writable = 1;
    snprintf(fs_devs[i].name, sizeof fs_devs[i].name, "%s", name);
    fs_devs[i].log = calloc(1, FS_LOG);
    if (port == 0)
        fs_announce_ev(SND_SEQ_EVENT_CLIENT_START, client, 0);
    fs_announce_ev(SND_SEQ_EVENT_PORT_START, client, port);
    return &fs_devs[i];
}
static fs_dev *fs_plug(const char *name, int client, int hardware) { return fs_plug_port(name, client, 0, hardware); }
static void fs_unplug(fs_dev *d)
{
    int c = d->client, p = d->port;
    free(d->log);
    memset(d, 0, sizeof *d);
    fs_announce_ev(SND_SEQ_EVENT_PORT_EXIT, c, p);
    if (!fs_find(c))
        fs_announce_ev(SND_SEQ_EVENT_CLIENT_EXIT, c, -1);
}
static long fs_in_sent, fs_in_unsubscribed;
/* a device sends one SysEx as ALSA's rawmidi bridge hands a long one over: in events of up to `piece` bytes each, the
 * first starting with F0, only the last ending with F7 (or none, as a cut cable) */
static void fs_send_pieces(fs_dev *d, const uint8_t *b, int n, int piece)
{
    int i;
    for (i = 0; i < n; i += piece) {
        snd_seq_event_t e;
        int len = n - i < piece ? n - i : piece;
        memset(&e, 0, sizeof e);
        e.source.client = (unsigned char)d->client, e.source.port = (unsigned char)d->port;
        e.dest.client = (unsigned char)fs_host_client, e.dest.port = (unsigned char)fs_host_port;
        e.type = SND_SEQ_EVENT_SYSEX, e.flags = SND_SEQ_EVENT_LENGTH_VARIABLE;
        e.data.ext.len = (unsigned)len;
        fs_in_sent++;
        if (d->sub_in)
            fs_push(&e, b + i, len);
        else
            fs_in_unsubscribed++;
    }
}
/* a device sends bytes (one or more whole messages, full status bytes) */
static void fs_send(fs_dev *d, const uint8_t *b, int n)
{
    int i = 0;
    while (i < n) {
        snd_seq_event_t e;
        int len;
        uint8_t s = b[i];
        memset(&e, 0, sizeof e);
        e.source.client = (unsigned char)d->client, e.source.port = (unsigned char)d->port;
        e.dest.client = (unsigned char)fs_host_client, e.dest.port = (unsigned char)fs_host_port;
        if (s == 0xF0) {
            for (len = 1; i + len < n && b[i + len] != 0xF7; len++)
                ;
            if (i + len < n)
                len++;                                  /* (with its F7; without one: what there is, as a cut cable) */
            e.type = SND_SEQ_EVENT_SYSEX, e.flags = SND_SEQ_EVENT_LENGTH_VARIABLE;
            e.data.ext.len = (unsigned)len;
            fs_in_sent++;
            if (d->sub_in)
                fs_push(&e, b + i, len);
            else
                fs_in_unsubscribed++;
            i += len;
            continue;
        }
        if (s < 0x80) {
            i++;                                        /* (a stray data byte: ALSA's rawmidi parser drops it) */
            continue;
        }
        len = (s & 0xF0) == 0xC0 || (s & 0xF0) == 0xD0 || s == 0xF1 || s == 0xF3 ? 2 : s >= 0xF4 ? 1 : s == 0xF2 ? 3 : 3;
        if (i + len > n)
            break;
        e.data.control.channel = s & 15;
        switch (s & 0xF0) {
        case 0x90: e.type = b[i + 2] ? SND_SEQ_EVENT_NOTEON : SND_SEQ_EVENT_NOTEOFF;
                   e.data.note.channel = s & 15, e.data.note.note = b[i + 1], e.data.note.velocity = b[i + 2]; break;
        case 0x80: e.type = SND_SEQ_EVENT_NOTEOFF;
                   e.data.note.channel = s & 15, e.data.note.note = b[i + 1], e.data.note.velocity = b[i + 2]; break;
        case 0xA0: e.type = SND_SEQ_EVENT_KEYPRESS;
                   e.data.note.channel = s & 15, e.data.note.note = b[i + 1], e.data.note.velocity = b[i + 2]; break;
        case 0xB0: e.type = SND_SEQ_EVENT_CONTROLLER, e.data.control.param = b[i + 1], e.data.control.value = b[i + 2]; break;
        case 0xC0: e.type = SND_SEQ_EVENT_PGMCHANGE, e.data.control.value = b[i + 1]; break;
        case 0xD0: e.type = SND_SEQ_EVENT_CHANPRESS, e.data.control.value = b[i + 1]; break;
        case 0xE0: e.type = SND_SEQ_EVENT_PITCHBEND, e.data.control.value = (b[i + 1] | b[i + 2] << 7) - 8192; break;
        default:
            e.type = s == 0xF8 ? SND_SEQ_EVENT_CLOCK : s == 0xFA ? SND_SEQ_EVENT_START : s == 0xFC ? SND_SEQ_EVENT_STOP :
                     s == 0xFB ? SND_SEQ_EVENT_CONTINUE : s == 0xFE ? SND_SEQ_EVENT_SENSING : SND_SEQ_EVENT_NONE;
            if (s == 0xF2)
                e.type = SND_SEQ_EVENT_SONGPOS, e.data.control.value = b[i + 1] | b[i + 2] << 7;
            break;
        }
        fs_in_sent++;
        if (d->sub_in && e.type != SND_SEQ_EVENT_NONE)
            fs_push(&e, 0, 0);
        else if (!d->sub_in)
            fs_in_unsubscribed++;
        i += len;
    }
}
static void fs_log(fs_dev *d, const uint8_t *b, int n)
{
    if (d->nlog + n > FS_LOG) {
        d->lost += n;
        return;
    }
    memcpy(d->log + d->nlog, b, (size_t)n);
    d->nlog += n;
}

/* ---- alsa-lib, as lnp_linux.c calls it ---- */
const char *snd_strerror(int e) { return strerror(e < 0 ? -e : e); }
int snd_seq_open(snd_seq_t **s, const char *name, int streams, int mode)
{
    (void)name, (void)streams, (void)mode;
    fs_open_calls++;
    if (getenv("QA_NO_SEQ"))
        return -ENOENT;
    *s = &fs_seq_obj;
    return 0;
}
int snd_seq_set_client_name(snd_seq_t *s, const char *n) { (void)s, (void)n; return 0; }
int snd_seq_client_id(snd_seq_t *s) { (void)s; return fs_host_client; }
int snd_seq_create_simple_port(snd_seq_t *s, const char *n, unsigned int caps, unsigned int type)
{
    (void)s, (void)n, (void)caps, (void)type;
    return fs_host_port = 0;
}
int snd_seq_connect_from(snd_seq_t *s, int my, int c, int p)
{
    fs_dev *d;
    (void)s, (void)my;
    if (c == SND_SEQ_CLIENT_SYSTEM && p == SND_SEQ_PORT_SYSTEM_ANNOUNCE) {
        fs_announce = 1;
        return 0;
    }
    if (!(d = fs_findp(c, p)))
        return -ENOENT;
    if (d->sub_in) {
        fs_dup_subs++;
        return -EBUSY;
    }
    d->sub_in = 1;
    return 0;
}
int snd_seq_connect_to(snd_seq_t *s, int my, int c, int p)
{
    fs_dev *d;
    (void)s, (void)my;
    if (!(d = fs_findp(c, p)))
        return -ENOENT;
    if (d->sub_out) {
        fs_dup_subs++;
        return -EBUSY;
    }
    d->sub_out = 1;
    return 0;
}
struct _snd_seq_client_info { int client; };
struct _snd_seq_port_info { int client, port; unsigned cap, type; const char *name; };
size_t snd_seq_client_info_sizeof(void) { return sizeof(struct _snd_seq_client_info); }
size_t snd_seq_port_info_sizeof(void) { return sizeof(struct _snd_seq_port_info); }
void snd_seq_client_info_set_client(snd_seq_client_info_t *i, int c) { i->client = c; }
int snd_seq_client_info_get_client(const snd_seq_client_info_t *i) { return i->client; }
const char *snd_seq_client_info_get_name(snd_seq_client_info_t *i)   /* (its first port's: these devices have one name) */
{
    fs_dev *d = fs_find(i->client);
    return d ? d->name : "";
}
int snd_seq_query_next_client(snd_seq_t *s, snd_seq_client_info_t *i)
{
    int k, best = 1 << 30;
    (void)s;
    for (k = 0; k < FS_MAXDEV; k++)
        if (fs_devs[k].used && fs_devs[k].client > i->client && fs_devs[k].client < best)
            best = fs_devs[k].client;
    if (i->client < SND_SEQ_CLIENT_SYSTEM && best > SND_SEQ_CLIENT_SYSTEM)
        best = SND_SEQ_CLIENT_SYSTEM;                 /* (the system client is listed too: the host skips it) */
    if (i->client < fs_host_client && best > fs_host_client)
        best = fs_host_client;                         /* (and the host itself) */
    if (best == 1 << 30)
        return -ENOENT;
    i->client = best;
    return 0;
}
void snd_seq_port_info_set_client(snd_seq_port_info_t *i, int c) { i->client = c; }
void snd_seq_port_info_set_port(snd_seq_port_info_t *i, int p) { i->port = p; }
int snd_seq_port_info_get_port(const snd_seq_port_info_t *i) { return i->port; }
unsigned int snd_seq_port_info_get_capability(const snd_seq_port_info_t *i) { return i->cap; }
unsigned int snd_seq_port_info_get_type(const snd_seq_port_info_t *i) { return i->type; }
const char *snd_seq_port_info_get_name(const snd_seq_port_info_t *i) { return i->name ? i->name : ""; }
/* (--latency: no queues here, so no stamps; the host then says "note read") */
int snd_seq_alloc_queue(snd_seq_t *s) { (void)s; return -ENOSYS; }
int snd_seq_get_port_info(snd_seq_t *s, int p, snd_seq_port_info_t *i) { (void)s, (void)p, (void)i; return -ENOSYS; }
int snd_seq_set_port_info(snd_seq_t *s, int p, snd_seq_port_info_t *i) { (void)s, (void)p, (void)i; return -ENOSYS; }
void snd_seq_port_info_set_timestamping(snd_seq_port_info_t *i, int v) { (void)i, (void)v; }
void snd_seq_port_info_set_timestamp_real(snd_seq_port_info_t *i, int v) { (void)i, (void)v; }
void snd_seq_port_info_set_timestamp_queue(snd_seq_port_info_t *i, int q) { (void)i, (void)q; }
int snd_seq_control_queue(snd_seq_t *s, int q, int t, int v, snd_seq_event_t *e) { (void)s, (void)q, (void)t, (void)v, (void)e; return -ENOSYS; }
int snd_seq_drain_output(snd_seq_t *s) { (void)s; return 0; }
size_t snd_seq_queue_status_sizeof(void) { return 16; }
int snd_seq_get_queue_status(snd_seq_t *s, int q, snd_seq_queue_status_t *t) { (void)s, (void)q, (void)t; return -ENOSYS; }
const snd_seq_real_time_t *snd_seq_queue_status_get_real_time(const snd_seq_queue_status_t *t) { static snd_seq_real_time_t z; (void)t; return &z; }
int snd_seq_disconnect_to(snd_seq_t *s, int my, int c, int p)   /* (the DIN port in THRU: the host's MIDI off it) */
{
    fs_dev *d;
    (void)s, (void)my;
    if (!(d = fs_findp(c, p)) || !d->sub_out)
        return -ENOENT;
    d->sub_out = 0;
    return 0;
}
int snd_seq_query_next_port(snd_seq_t *s, snd_seq_port_info_t *i)
{
    fs_dev *d = 0;
    int k;
    (void)s;
    for (k = 0; k < FS_MAXDEV; k++)
        if (fs_devs[k].used && fs_devs[k].client == i->client && fs_devs[k].port > i->port && (!d || fs_devs[k].port < d->port))
            d = &fs_devs[k];
    if (!d)
        return -ENOENT;
    i->port = d->port;
    i->name = d->name;
    i->cap = (d->readable ? SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ : 0) |
             (d->writable ? SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE : 0);
    i->type = SND_SEQ_PORT_TYPE_MIDI_GENERIC | (d->hardware ? SND_SEQ_PORT_TYPE_HARDWARE | SND_SEQ_PORT_TYPE_PORT
                                                            : SND_SEQ_PORT_TYPE_SOFTWARE);
    return 0;
}
static void fs_tick(void);                           /* (the harness: once per pass of the host's control flow) */
int snd_seq_poll_descriptors(snd_seq_t *s, struct pollfd *pf, unsigned int space, short events)
{
    (void)s;
    fs_tick();
    if (fs_pipe[0] < 0 || space < 1)
        return 0;
    pf[0].fd = fs_pipe[0], pf[0].events = events, pf[0].revents = 0;
    return 1;
}
int snd_seq_event_input(snd_seq_t *s, snd_seq_event_t **ev)
{
    static snd_seq_event_t cur;
    (void)s;
    if (fs_qr == fs_qw) {
        char c[64];
        while (fs_pipe[0] >= 0 && read(fs_pipe[0], c, sizeof c) > 0)
            ;
        return -EAGAIN;
    }
    cur = fs_q[fs_qr % FS_QN];
    fs_cur_x = fs_qx[fs_qr % FS_QN];
    if (cur.type == SND_SEQ_EVENT_SYSEX)
        cur.data.ext.ptr = fs_cur_x;
    fs_qr++;
    *ev = &cur;
    return fs_qw - fs_qr;
}
static int fs_bytes(const snd_seq_event_t *e, uint8_t *b, long max)   /* an event as MIDI bytes */
{
    int ch = e->data.control.channel & 15;
    if (e->type == SND_SEQ_EVENT_SYSEX) {
        long n = (long)e->data.ext.len;
        if (n > max)
            return -ENOMEM;
        memcpy(b, e->data.ext.ptr, (size_t)n);
        return (int)n;
    }
    switch (e->type) {
    case SND_SEQ_EVENT_NOTEON: b[0] = (uint8_t)(0x90 | (e->data.note.channel & 15)), b[1] = e->data.note.note, b[2] = e->data.note.velocity; return 3;
    case SND_SEQ_EVENT_NOTEOFF: b[0] = (uint8_t)(0x80 | (e->data.note.channel & 15)), b[1] = e->data.note.note, b[2] = e->data.note.velocity; return 3;
    case SND_SEQ_EVENT_KEYPRESS: b[0] = (uint8_t)(0xA0 | (e->data.note.channel & 15)), b[1] = e->data.note.note, b[2] = e->data.note.velocity; return 3;
    case SND_SEQ_EVENT_CONTROLLER: b[0] = (uint8_t)(0xB0 | ch), b[1] = (uint8_t)e->data.control.param, b[2] = (uint8_t)e->data.control.value; return 3;
    case SND_SEQ_EVENT_PGMCHANGE: b[0] = (uint8_t)(0xC0 | ch), b[1] = (uint8_t)e->data.control.value; return 2;
    case SND_SEQ_EVENT_CHANPRESS: b[0] = (uint8_t)(0xD0 | ch), b[1] = (uint8_t)e->data.control.value; return 2;
    case SND_SEQ_EVENT_PITCHBEND: { int v = e->data.control.value + 8192; b[0] = (uint8_t)(0xE0 | ch), b[1] = (uint8_t)(v & 127), b[2] = (uint8_t)(v >> 7 & 127); return 3; }
    case SND_SEQ_EVENT_SONGPOS: b[0] = 0xF2, b[1] = (uint8_t)(e->data.control.value & 127), b[2] = (uint8_t)(e->data.control.value >> 7 & 127); return 3;
    case SND_SEQ_EVENT_CLOCK: b[0] = 0xF8; return 1;
    case SND_SEQ_EVENT_START: b[0] = 0xFA; return 1;
    case SND_SEQ_EVENT_CONTINUE: b[0] = 0xFB; return 1;
    case SND_SEQ_EVENT_STOP: b[0] = 0xFC; return 1;
    case SND_SEQ_EVENT_SENSING: b[0] = 0xFE; return 1;
    default: return -ENOENT;
    }
}
int snd_seq_event_output_direct(snd_seq_t *s, snd_seq_event_t *ev)
{
    uint8_t b[8192];
    int n = fs_bytes(ev, b, sizeof b), k;
    (void)s;
    if (n <= 0)
        return n;
    fs_out_events++;
    if (ev->dest.client == SND_SEQ_ADDRESS_SUBSCRIBERS) {
        for (k = 0; k < FS_MAXDEV; k++)
            if (fs_devs[k].used && fs_devs[k].sub_out)
                fs_log(&fs_devs[k], b, n);
        return n;
    }
    {
        fs_dev *d = fs_findp(ev->dest.client, ev->dest.port);
        if (!d) {
            fs_out_to_gone++;
            return -ENOENT;
        }
        fs_log(d, b, n);
    }
    return n;
}
/* the MIDI event coder: bytes <-> events, enough for what the firmware sends and what devices send */
struct snd_midi_event { int no_status; };
static struct snd_midi_event fs_coder[2];
static int fs_ncoder;
int snd_midi_event_new(size_t bufsize, snd_midi_event_t **rdev)
{
    (void)bufsize;
    *rdev = &fs_coder[fs_ncoder++ & 1];
    return 0;
}
void snd_midi_event_no_status(snd_midi_event_t *dev, int on) { dev->no_status = on; }
long snd_midi_event_decode(snd_midi_event_t *dev, unsigned char *buf, long count, const snd_seq_event_t *ev)
{
    (void)dev;
    return fs_bytes(ev, buf, count);
}
long snd_midi_event_encode(snd_midi_event_t *dev, const unsigned char *buf, long count, snd_seq_event_t *ev)
{
    /* lnp_linux.c hands one whole short message: build its event the way fs_send does */
    fs_dev tmp;
    int before = fs_qw;
    (void)dev;
    memset(&tmp, 0, sizeof tmp);
    tmp.sub_in = 1, tmp.client = fs_host_client, tmp.port = 0;
    fs_send(&tmp, buf, (int)count);
    fs_in_sent--;
    if (fs_qw == before) {
        ev->type = SND_SEQ_EVENT_NONE;
        return (long)count;
    }
    fs_qw--;                                           /* (taken back out of the input queue) */
    {
        snd_seq_event_t e = fs_q[fs_qw % FS_QN];
        ev->type = e.type, ev->flags = e.flags, ev->data = e.data;
    }
    return (long)count;
}
/* PCM: not on this harness (--audio none) */
int snd_pcm_open(snd_pcm_t **p, const char *n, snd_pcm_stream_t s, int m) { (void)p, (void)n, (void)s, (void)m; return -ENODEV; }
size_t snd_pcm_hw_params_sizeof(void) { return 64; }
size_t snd_pcm_sw_params_sizeof(void) { return 64; }
int snd_pcm_hw_params_any(snd_pcm_t *p, snd_pcm_hw_params_t *h) { (void)p, (void)h; return -ENODEV; }
int snd_pcm_hw_params_set_access(snd_pcm_t *p, snd_pcm_hw_params_t *h, snd_pcm_access_t a) { (void)p, (void)h, (void)a; return -ENODEV; }
int snd_pcm_hw_params_set_format(snd_pcm_t *p, snd_pcm_hw_params_t *h, snd_pcm_format_t f) { (void)p, (void)h, (void)f; return -ENODEV; }
int snd_pcm_hw_params_set_channels(snd_pcm_t *p, snd_pcm_hw_params_t *h, unsigned int c) { (void)p, (void)h, (void)c; return -ENODEV; }
int snd_pcm_hw_params_set_rate_near(snd_pcm_t *p, snd_pcm_hw_params_t *h, unsigned int *v, int *d) { (void)p, (void)h, (void)v, (void)d; return -ENODEV; }
int snd_pcm_hw_params_set_period_size_near(snd_pcm_t *p, snd_pcm_hw_params_t *h, snd_pcm_uframes_t *v, int *d) { (void)p, (void)h, (void)v, (void)d; return -ENODEV; }
int snd_pcm_hw_params_set_buffer_size_near(snd_pcm_t *p, snd_pcm_hw_params_t *h, snd_pcm_uframes_t *v) { (void)p, (void)h, (void)v; return -ENODEV; }
int snd_pcm_hw_params(snd_pcm_t *p, snd_pcm_hw_params_t *h) { (void)p, (void)h; return -ENODEV; }
int snd_pcm_sw_params_current(snd_pcm_t *p, snd_pcm_sw_params_t *s) { (void)p, (void)s; return -ENODEV; }
int snd_pcm_sw_params_set_start_threshold(snd_pcm_t *p, snd_pcm_sw_params_t *s, snd_pcm_uframes_t v) { (void)p, (void)s, (void)v; return -ENODEV; }
int snd_pcm_sw_params(snd_pcm_t *p, snd_pcm_sw_params_t *s) { (void)p, (void)s; return -ENODEV; }
snd_pcm_sframes_t snd_pcm_writei(snd_pcm_t *p, const void *b, snd_pcm_uframes_t n) { (void)p, (void)b, (void)n; return -ENODEV; }
int snd_pcm_recover(snd_pcm_t *p, int e, int s) { (void)p, (void)e, (void)s; return -ENODEV; }
int snd_pcm_drain(snd_pcm_t *p) { (void)p; return 0; }
snd_pcm_sframes_t snd_pcm_readi(snd_pcm_t *p, void *b, snd_pcm_uframes_t n) { (void)p, (void)b, (void)n; return -ENODEV; }
int snd_pcm_hw_params_set_rate(snd_pcm_t *p, snd_pcm_hw_params_t *h, unsigned int v, int d) { (void)p, (void)h, (void)v, (void)d; return -ENODEV; }
int snd_pcm_delay(snd_pcm_t *p, snd_pcm_sframes_t *d) { (void)p; *d = 0; return 0; }
snd_pcm_sframes_t snd_pcm_avail(snd_pcm_t *p) { (void)p; return 0; }
int snd_pcm_link(snd_pcm_t *a, snd_pcm_t *b) { (void)a, (void)b; return -ENODEV; }
int snd_pcm_unlink(snd_pcm_t *p) { (void)p; return 0; }
int snd_pcm_prepare(snd_pcm_t *p) { (void)p; return -ENODEV; }
int snd_pcm_start(snd_pcm_t *p) { (void)p; return -ENODEV; }
int snd_pcm_close(snd_pcm_t *p) { (void)p; return 0; }
#endif
