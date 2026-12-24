/* SPDX-License-Identifier: GPL-3.0-only
 * lnp-web: the editor on the box itself (LNP-HOST.txt, "The editor on the box"). Copyright (C) 2026 jimmhy araya.
 *
 * A program of its own, beside lnp-host, so that nothing that comes from a network is read in the program that makes the
 * sound: if this one fails, the music goes on. Two processes:
 *   the parent (root)    talks to lnp-host (a Unix socket, one packet a message), runs the network's script, and passes
 *                        on only whole frames of the editor's protocol (F0 7D 46 4C ... F7), notes and CCs (not channel 16);
 *   the child (nobody)   exists only while the Wi-Fi is on: the web server and the WebSocket. It has the editor's files
 *                        in memory, an empty root folder, and no way out but a socket pair to the parent.
 * Off until lnp-host says so (GLO > WI-FI), off when it says so (SHOW), when it ends, and when this ends.
 *
 * Packets with lnp-host, the first byte what they are:
 *   to it    'H' hello; 'N' <the network's state, lines k=v; ask= the last 'U' or 'D' it is the answer of>; 'S' <a frame>; 'G' the editor went (its pushes have no reader)
 *   from it  'I' <model>\t<version>; 'U' up, 'D' down (the second byte: its number); 'S' <a frame>
 * The WebSocket (/ws): binary = one frame, or a note or CC of 3 bytes; text = JSON (web/editor: openBox). Built with nothing but libc. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <sched.h>
#include <grp.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/prctl.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#define FRAME_MAX 1024                                /* the firmware takes no longer one (livenperf.c) */
#define PKT_MAX   (FRAME_MAX + 1)

static struct { const char *sock, *www, *hook, *keep, *bind, *cores, *pin; int port, uid, verbose; } opt = {
    .sock = "/run/lnp-web.sock", .www = "/usr/share/livenperf/editor", .hook = "/usr/lib/livenperf/wifi",
    .keep = "/data/livenperf/net", .bind = 0, .cores = "0-2", .port = 80, .uid = 65534 };
static char model[32] = "LIVEnPERF", version[16] = "";
static volatile sig_atomic_t quit;
static void on_sig(int s) { (void)s; quit = 1; }
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static void wlog(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void wlog(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    fputs("lnp-web: ", stderr);
    vfprintf(stderr, f, a);
    fputc('\n', stderr);
    va_end(a);
}
static int editor_frame(const uint8_t *b, int n)       /* a whole frame of the editor's, and nothing else */
{
    int i;
    if (n < 6 || n > FRAME_MAX || b[0] != 0xF0 || b[1] != 0x7D || b[2] != 0x46 || b[3] != 0x4C || b[n - 1] != 0xF7)
        return 0;
    for (i = 1; i < n - 1; i++)
        if (b[i] & 0x80)
            return 0;
    return 1;
}

static int note_msg(const uint8_t *b, int n)           /* the page's own keys: a note or a CC, not on the controller's channel 16 */
{
    int st = b[0] & 0xF0;
    return n == 3 && (st == 0x80 || st == 0x90 || st == 0xB0) && (b[0] & 15) != 15 && !((b[1] | b[2]) & 0x80);
}

/* ================================================================ the files ====================================== */
typedef struct { char *path, *type, tag[20]; uint8_t *d; size_t n; int gz; } file;
static file *files;
static int nfiles;
static const char *type_of(const char *p)
{
    static const char *const T[][2] = {
        {".html", "text/html; charset=utf-8"}, {".js", "text/javascript; charset=utf-8"}, {".mjs", "text/javascript; charset=utf-8"},
        {".css", "text/css; charset=utf-8"}, {".json", "application/json"}, {".svg", "image/svg+xml"}, {".png", "image/png"},
        {".jpg", "image/jpeg"}, {".webp", "image/webp"}, {".woff2", "font/woff2"}, {".woff", "font/woff"},
        {".wasm", "application/wasm"}, {".txt", "text/plain; charset=utf-8"}, {".ico", "image/x-icon"} };
    const char *e = strrchr(p, '.');
    size_t i;
    for (i = 0; e && i < sizeof T / sizeof *T; i++)
        if (!strcmp(e, T[i][0]))
            return T[i][1];
    return "application/octet-stream";
}
static long load_dir(const char *root, const char *rel, int deep)   /* bytes taken, -1: too much */
{
    char p[1024];
    DIR *d;
    struct dirent *e;
    long sum = 0;
    snprintf(p, sizeof p, "%s%s", root, rel);
    if (deep > 6 || !(d = opendir(p)))
        return 0;
    while ((e = readdir(d))) {
        char r[1024];
        struct stat st;
        if (e->d_name[0] == '.' || snprintf(r, sizeof r, "%s/%s", rel, e->d_name) >= (int)sizeof r ||
            snprintf(p, sizeof p, "%s%s", root, r) >= (int)sizeof p || lstat(p, &st))
            continue;
        if (S_ISDIR(st.st_mode)) {
            long k = load_dir(root, r, deep + 1);
            if (k < 0 || (sum += k) < 0) {
                closedir(d);
                return -1;
            }
        } else if (S_ISREG(st.st_mode)) {
            size_t l = strlen(r), i;
            uint64_t h = 1469598103934665603ull;
            FILE *f = fopen(p, "rb");
            file *q;
            if (!f)
                continue;
            if (nfiles >= 2000 || st.st_size > 16 << 20 || (sum += (long)st.st_size) > 32 << 20 ||
                !(q = realloc(files, (size_t)(nfiles + 1) * sizeof *files))) {
                fclose(f), closedir(d);
                return -1;
            }
            files = q, q = files + nfiles;
            memset(q, 0, sizeof *q);
            q->n = (size_t)st.st_size;
            q->d = malloc(q->n + 1);
            if (!q->d || fread(q->d, 1, q->n, f) != q->n) {
                free(q->d), fclose(f);
                continue;
            }
            fclose(f);
            q->gz = l > 3 && !strcmp(r + l - 3, ".gz");
            if (q->gz)
                r[l - 3] = 0;
            for (i = 0; i < q->n; i++)
                h = (h ^ q->d[i]) * 1099511628211ull;
            snprintf(q->tag, sizeof q->tag, "\"%016llx\"", (unsigned long long)h);
            q->path = strdup(r), q->type = (char *)type_of(r);
            for (i = 0; i < (size_t)nfiles && strcmp(files[i].path, r); i++) {}
            if (i < (size_t)nfiles) {                  /* (x and x.gz: the small one) */
                file t = files[i];
                if (q->gz)
                    files[i] = *q, *q = t;
                free(q->d), free(q->path);
            } else
                nfiles++;
        }
    }
    closedir(d);
    return sum;
}
static const file *file_of(const char *path)
{
    int i;
    const char *p = !strcmp(path, "/") ? "/index.html" : path;
    for (i = 0; i < nfiles; i++)
        if (!strcmp(files[i].path, p))
            return files + i;
    return 0;
}

/* ================================================================ SHA-1 and base64: the WebSocket's handshake ==== */
static void sha1(const uint8_t *m, size_t n, uint8_t out[20])
{
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u}, w[80];
    uint8_t b[192] = {0};                              /* (the key and its GUID: 60 bytes) */
    size_t blocks = (n + 9 + 63) / 64, k;
    int i;
    if (n + 9 > sizeof b)
        return;
    memcpy(b, m, n);
    b[n] = 0x80;
    for (i = 0; i < 8; i++)
        b[blocks * 64 - 1 - (size_t)i] = (uint8_t)((uint64_t)n * 8 >> (8 * i));
    for (k = 0; k < blocks; k++) {
        uint32_t a = h[0], c = h[1], d = h[2], e = h[3], f = h[4];
        for (i = 0; i < 80; i++) {
            const uint8_t *q = b + k * 64 + i * 4;
            w[i] = i < 16 ? (uint32_t)q[0] << 24 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 8 | q[3] : 0;
            if (i >= 16) {
                uint32_t x = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
                w[i] = x << 1 | x >> 31;
            }
        }
        for (i = 0; i < 80; i++) {
            uint32_t g = i < 20 ? ((c & d) | (~c & e)) + 0x5A827999u : i < 40 ? (c ^ d ^ e) + 0x6ED9EBA1u :
                         i < 60 ? ((c & d) | (c & e) | (d & e)) + 0x8F1BBCDCu : (c ^ d ^ e) + 0xCA62C1D6u;
            uint32_t t = (a << 5 | a >> 27) + g + f + w[i];
            f = e, e = d, d = c << 30 | c >> 2, c = a, a = t;
        }
        h[0] += a, h[1] += c, h[2] += d, h[3] += e, h[4] += f;
    }
    for (i = 0; i < 20; i++)
        out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}
static void b64(const uint8_t *d, int n, char *o)
{
    static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int i;
    for (i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        *o++ = A[v >> 18], *o++ = A[v >> 12 & 63], *o++ = i + 1 < n ? A[v >> 6 & 63] : '=', *o++ = i + 2 < n ? A[v & 63] : '=';
    }
    *o = 0;
}

/* ================================================================ the child: the server ========================== */
#define NCONN 24
#define IN_MAX 8192
#define OUT_MAX (256 << 10)                            /* waiting for a slow phone: over it, it is let go */
enum { C_FREE = 0, C_HTTP, C_WS };
typedef struct {
    int fd, kind, ok, closing, keep;                   /* ok: the PIN was right; closing: when all is sent */
    uint8_t in[IN_MAX], *out;
    int nin;
    size_t nout, at, cap;
    const uint8_t *body;                               /* a file's, after out */
    size_t nbody;
    double heard, pinged, born;
} conn;
static conn cs[NCONN];
static int pfd = -1, editor = -1;                      /* to the parent; whose the editor is */
static char pin[8];
static int pin_bad, pin_locks;
static double pin_till;

static void c_free(conn *c)
{
    if (c - cs == editor) {
        editor = -1;
        (void)!send(pfd, "G", 1, MSG_DONTWAIT | MSG_NOSIGNAL);
    }
    close(c->fd);
    free(c->out);
    memset(c, 0, sizeof *c);
}
static int c_put(conn *c, const void *d, size_t n)
{
    if (c->at && c->at == c->nout)
        c->at = c->nout = 0;
    if (c->nout + n > OUT_MAX) {
        c->closing = 2;
        return -1;
    }
    if (c->nout + n > c->cap) {
        size_t k = (c->nout + n + 4095) & ~(size_t)4095;
        uint8_t *q = realloc(c->out, k);
        if (!q) {
            c->closing = 2;
            return -1;
        }
        c->out = q, c->cap = k;
    }
    memcpy(c->out + c->nout, d, n);
    c->nout += n;
    return 0;
}
static void c_flush(conn *c)                           /* what goes now; the rest when it can */
{
    while (c->at < c->nout) {
        ssize_t k = send(c->fd, c->out + c->at, c->nout - c->at, MSG_NOSIGNAL | MSG_DONTWAIT | (c->nbody ? MSG_MORE : 0));
        if (k < 0) {
            if (errno != EAGAIN && errno != EINTR)
                c->closing = 2;
            return;
        }
        c->at += (size_t)k;
        c->heard = c->kind == C_HTTP ? now_s() : c->heard;
    }
    c->at = c->nout = 0;
    while (c->nbody) {
        ssize_t k = send(c->fd, c->body, c->nbody, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (k < 0) {
            if (errno != EAGAIN && errno != EINTR)
                c->closing = 2;
            return;
        }
        c->body += k, c->nbody -= (size_t)k, c->heard = now_s();
    }
    if (c->closing == 1)
        c->closing = 2;
}
static void ws_send(conn *c, int op, const void *d, size_t n)
{
    uint8_t h[4] = { (uint8_t)(0x80 | op), (uint8_t)(n < 126 ? n : 126), (uint8_t)(n >> 8), (uint8_t)n };
    if (n > 65535 || c->closing || c_put(c, h, n < 126 ? 2 : 4) || c_put(c, d, n))
        return;
    c_flush(c);
}
static void ws_text(conn *c, const char *f, ...) __attribute__((format(printf, 2, 3)));
static void ws_text(conn *c, const char *f, ...)
{
    char b[256];
    va_list a;
    int n;
    va_start(a, f);
    n = vsnprintf(b, sizeof b, f, a);
    va_end(a);
    if (n > 0 && n < (int)sizeof b)
        ws_send(c, 1, b, (size_t)n);
}
static void ws_bye(conn *c, const char *why)
{
    static const uint8_t code[2] = {0x03, 0xE8};
    if (c->closing)
        return;
    ws_text(c, "{\"t\":\"bye\",\"why\":\"%s\"}", why);
    ws_send(c, 8, code, 2);
    if (c->closing != 2)
        c->closing = 1;
    if (c - cs == editor) {
        editor = -1;
        (void)!send(pfd, "G", 1, MSG_DONTWAIT | MSG_NOSIGNAL);
    }
    c->ok = 0;
    c_flush(c);
}
static void http(conn *c, int code, const char *what, const char *extra, const char *type, const uint8_t *d, size_t n, int head)
{
    char b[1400];
    int k = snprintf(b, sizeof b,
        "HTTP/1.1 %d %s\r\nContent-Length: %zu\r\nContent-Type: %s\r\nConnection: %s\r\n%s"
        "Cache-Control: no-cache\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
        "Content-Security-Policy: default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; media-src 'self' data: blob:; "
        "font-src 'self' data:; connect-src 'self' ws:; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'\r\n\r\n",
        code, what, n, type, c->keep ? "keep-alive" : "close", extra);
    if (k < 0 || k >= (int)sizeof b || c_put(c, b, (size_t)k))
        return;
    if (!head && n)
        c->body = d, c->nbody = n;
    if (!c->keep)
        c->closing = 1;
    c_flush(c);
}
static void http_err(conn *c, int code, const char *what)
{
    c->keep = 0;
    http(c, code, what, "", "text/plain", (const uint8_t *)what, strlen(what), 0);
}
static char *head_of(char *req, const char *name)      /* a header's value, ended; 0: not there. (req: cut in lines already) */
{
    size_t l = strlen(name);
    char *p = req + strlen(req) + 1;
    while (*p) {
        if (!strncasecmp(p, name, l) && p[l] == ':') {
            p += l + 1;
            while (*p == ' ' || *p == '\t')
                p++;
            return p;
        }
        p += strlen(p) + 1;
    }
    return 0;
}
static int host_ok(const char *h)                      /* an address or our own .local name: another site's name that leads here is not (DNS rebinding) */
{
    char b[64];
    struct in_addr a;
    size_t n = h ? strcspn(h, ":") : 0;
    if (!n || n >= sizeof b)
        return 0;
    memcpy(b, h, n), b[n] = 0;
    return inet_pton(AF_INET, b, &a) == 1 || !strcasecmp(b, "localhost") || !strcasecmp(b, "livenperf.local");
}
static void request(conn *c, char *r, size_t len)      /* a whole head, ended by an empty line */
{
    char *path, *v, *h, *o;
    int head;
    size_t i;
    for (i = 0; i < len; i++)                          /* lines -> strings, an empty one last (a stray 0: a bad one) */
        if (r[i] == 0) {
            http_err(c, 400, "Bad Request");
            return;
        }
    for (i = 0; i + 1 < len; i++)
        if (r[i] == '\r' && r[i + 1] == '\n')
            r[i] = 0, memmove(r + i + 1, r + i + 2, len - i - 2), len--;
    r[len] = 0;
    head = !strncmp(r, "HEAD ", 5);
    path = strchr(r, ' ');
    v = path ? strchr(path + 1, ' ') : 0;
    if (!v || strncmp(v + 1, "HTTP/1.", 7) || path[1] != '/') {
        http_err(c, 400, "Bad Request");
        return;
    }
    if (!head && strncmp(r, "GET ", 4)) {
        http_err(c, 405, "Method Not Allowed");
        return;
    }
    path++;
    o = head_of(r, "Connection");
    c->keep = v[8] == '1' && !(o && strcasestr(o, "close"));
    h = head_of(r, "Host");
    *v = 0;                                            /* (after head_of: it starts from the first string's end) */
    if (!host_ok(h)) {
        http_err(c, 421, "Misdirected Request");
        return;
    }
    if (head_of(r, "Transfer-Encoding") || ((o = head_of(r, "Content-Length")) && strcmp(o, "0"))) {
        http_err(c, 400, "Bad Request");
        return;
    }
    path[strcspn(path, "?#")] = 0;
    if (!strcmp(path, "/ws")) {
        char k[128], b[320];
        uint8_t s[20];
        char *key = head_of(r, "Sec-WebSocket-Key"), *up = head_of(r, "Upgrade"), *or = head_of(r, "Origin");
        if (head || !key || strlen(key) > 60 || !up || strcasecmp(up, "websocket")) {
            http_err(c, 400, "Bad Request");
            return;
        }
        if (!or || strncmp(or, "http://", 7) || strcasecmp(or + 7, h)) {   /* only the page this serves */
            http_err(c, 403, "Forbidden");
            return;
        }
        snprintf(k, sizeof k, "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key);
        sha1((uint8_t *)k, strlen(k), s);
        b64(s, 20, k);
        snprintf(b, sizeof b, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", k);
        c->kind = C_WS, c->heard = c->pinged = c->born = now_s();
        c_put(c, b, strlen(b));
        ws_text(c, "{\"t\":\"hello\",\"proto\":1,\"model\":\"%s\",\"fw\":\"%s\"}", model, version);
        return;
    }
    if (!strcmp(path, "/lnp-box.json")) {
        static char b[128];
        int n = snprintf(b, sizeof b, "{\"box\":1,\"proto\":1,\"model\":\"%s\",\"fw\":\"%s\"}\n", model, version);
        http(c, 200, "OK", "", "application/json", (uint8_t *)b, (size_t)n, head);
        return;
    }
    {
        const file *f = file_of(path);
        char x[96];
        char *m = head_of(r, "If-None-Match");
        if (!f) {
            http(c, 404, "Not Found", "", "text/plain", (const uint8_t *)"Not Found", 9, head);
            return;
        }
        snprintf(x, sizeof x, "ETag: %s\r\n%s", f->tag, f->gz ? "Content-Encoding: gzip\r\n" : "");
        if (m && strstr(m, f->tag)) {
            http(c, 304, "Not Modified", x, f->type, 0, 0, 1);
            return;
        }
        http(c, 200, "OK", x, f->type, f->d, f->n, head);
    }
}
static int j_str(const char *j, const char *k, char *o, size_t n)   /* "k":"v" in a small flat JSON of ours */
{
    char q[24];
    const char *p;
    size_t i = 0;
    snprintf(q, sizeof q, "\"%s\"", k);
    if (!(p = strstr(j, q)))
        return 0;
    p += strlen(q);
    p += strspn(p, " \t:");
    if (*p++ != '"')
        return 0;
    while (*p && *p != '"' && *p != '\\' && i + 1 < n)
        o[i++] = *p++;
    o[i] = 0;
    return *p == '"';
}
static int j_on(const char *j, const char *k)
{
    char q[24];
    const char *p;
    snprintf(q, sizeof q, "\"%s\"", k);
    if (!(p = strstr(j, q)))
        return 0;
    p += strlen(q);
    p += strspn(p, " \t:");
    return *p == '1' || !strncmp(p, "true", 4);
}
static void ws_auth(conn *c, const char *j)
{
    char p[16];
    double t = now_s();
    int i, d = 0;
    if (c->ok)
        return;
    if (t < pin_till) {
        ws_text(c, "{\"t\":\"no\",\"why\":\"wait\",\"s\":%d}", (int)(pin_till - t) + 1);
        return;
    }
    if (!j_str(j, "pin", p, sizeof p))
        p[0] = 0;
    for (i = 0; i < 6; i++)
        d |= (i < (int)strlen(p) ? p[i] : 0) ^ pin[i];
    if (d || strlen(p) != 6) {
        if (++pin_bad >= 5) {                          /* 5 wrong ones, whoever's: 30 s, then a minute, two ... 16 */
            pin_bad = 0;
            pin_till = t + 30 * (1 << (pin_locks < 5 ? pin_locks : 5));
            pin_locks++;
            ws_text(c, "{\"t\":\"no\",\"why\":\"wait\",\"s\":%d}", (int)(pin_till - t));
        } else
            ws_text(c, "{\"t\":\"no\",\"why\":\"pin\",\"s\":0}");
        return;
    }
    pin_bad = 0;
    if (editor >= 0 && !j_on(j, "take")) {
        ws_text(c, "{\"t\":\"no\",\"why\":\"busy\",\"s\":0}");
        return;
    }
    if (editor >= 0)
        ws_bye(cs + editor, "taken");
    editor = (int)(c - cs), c->ok = 1;
    ws_text(c, "{\"t\":\"ok\"}");
}
static void ws_in(conn *c)
{
    while (!c->closing) {
        uint8_t *b = c->in, *m;
        int op, i, h = 6;
        size_t n;
        if (c->nin < 2)
            return;
        op = b[0] & 15, n = b[1] & 127;
        if (n == 126) {
            if (c->nin < 4)
                return;
            n = (size_t)b[2] << 8 | b[3], h = 8;
        }
        if (!(b[0] & 0x80) || (b[0] & 0x70) || !(b[1] & 0x80) || (b[1] & 127) == 127 || n > FRAME_MAX || (op >= 8 && n > 125)) {
            c->closing = 2;                            /* (a message in parts, not masked, too long: not our page) */
            return;
        }
        if (c->nin < h + (int)n)
            return;
        m = b + h;
        for (i = 0; i < (int)n; i++)
            m[i] ^= b[h - 4 + (i & 3)];
        c->heard = now_s();
        if (op == 8) {
            c->closing = 2;
        } else if (op == 9) {
            ws_send(c, 10, m, n);
        } else if (op == 1) {
            char t[256], k[8];
            if (n < sizeof t) {
                memcpy(t, m, n), t[n] = 0;
                if (j_str(t, "t", k, sizeof k)) {
                    if (!strcmp(k, "ping"))
                        ws_text(c, "{\"t\":\"pong\"}");
                    else if (!strcmp(k, "auth"))
                        ws_auth(c, t);
                }
            }
        } else if (op == 2 && c->ok && c - cs == editor && (editor_frame(m, (int)n) || note_msg(m, (int)n))) {
            uint8_t p[PKT_MAX];
            p[0] = 'S', memcpy(p + 1, m, n);
            if (send(pfd, p, n + 1, MSG_NOSIGNAL) < 0)   /* (waits for the box: the page's requests are not lost) */
                return;
        }
        if (c->kind != C_WS)
            return;
        memmove(c->in, c->in + h + n, (size_t)(c->nin - h) - n);
        c->nin -= h + (int)n;
    }
}
static void c_read(conn *c)
{
    ssize_t k = recv(c->fd, c->in + c->nin, (size_t)(IN_MAX - 1 - c->nin), MSG_DONTWAIT);
    if (k == 0 || (k < 0 && errno != EAGAIN && errno != EINTR)) {
        c->closing = 2;
        return;
    }
    if (k < 0)
        return;
    c->nin += (int)k;
    if (c->kind == C_HTTP)
        c->heard = now_s();
    while (c->kind == C_HTTP && !c->closing && !c->nbody) {
        char *e;
        size_t l;
        c->in[c->nin] = 0;
        e = memmem(c->in, (size_t)c->nin, "\r\n\r\n", 4);
        if (!e) {
            if (c->nin >= IN_MAX - 1)
                http_err(c, 431, "Too Large");
            return;
        }
        l = (size_t)(e - (char *)c->in) + 2;
        {
            char r[IN_MAX];
            memcpy(r, c->in, l);
            memmove(c->in, c->in + l + 2, (size_t)c->nin - l - 2);
            c->nin -= (int)l + 2;
            request(c, r, l);
        }
    }
    if (c->kind == C_WS)
        ws_in(c);
}
static void child(int lfd, int uid)
{
    int i, bye = 0;
    struct rlimit rl = {64, 64}, no = {0, 0};
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (!geteuid()) {                                  /* an empty root folder, nobody, no new processes */
        char d[] = "/tmp/lnp-web.XXXXXX";
        if (!mkdtemp(d) || chdir(d) || rmdir(d) || chroot(".") || setgroups(0, 0) || setgid((gid_t)uid) || setuid((uid_t)uid)) {
            wlog("cannot let go of root (%s)", strerror(errno));
            _exit(3);
        }
        setrlimit(RLIMIT_NPROC, &no);
    }
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    setrlimit(RLIMIT_NOFILE, &rl), setrlimit(RLIMIT_CORE, &no);
    for (;;) {
        struct pollfd p[NCONN + 2];
        int who[NCONN + 2], n = 2, r;
        double t;
        p[0].fd = pfd, p[0].events = POLLIN, p[0].revents = 0;
        p[1].fd = bye ? -1 : lfd, p[1].events = POLLIN, p[1].revents = 0;
        for (i = 0; i < NCONN; i++)
            if (cs[i].kind) {
                conn *c = cs + i;
                p[n].fd = c->fd, p[n].revents = 0;
                p[n].events = (short)((c->nbody || c->closing || c->nin >= IN_MAX - 1 ? 0 : POLLIN) | (c->nbody || c->at < c->nout ? POLLOUT : 0));
                who[n++] = i;
            }
        r = poll(p, (nfds_t)n, 500);
        t = now_s();
        if (r < 0 && errno != EINTR)
            _exit(1);
        if (r > 0 && p[0].revents) {
            uint8_t b[PKT_MAX + 64];
            ssize_t k = recv(pfd, b, sizeof b, MSG_DONTWAIT);
            if (k == 0)
                _exit(0);
            if (k > 1 && b[0] == 'S' && editor >= 0)
                ws_send(cs + editor, 2, b + 1, (size_t)k - 1);
            else if (k >= 1 && b[0] == 'D') {          /* off: said to each, then the end */
                for (i = 0; i < NCONN; i++)
                    if (cs[i].kind == C_WS)
                        ws_bye(cs + i, "off");
                bye = 1, close(lfd);
            }
        }
        if (r > 0 && !bye && p[1].revents) {
            int fd = accept4(lfd, 0, 0, SOCK_NONBLOCK | SOCK_CLOEXEC), one = 1, k = -1;
            for (i = 0; i < NCONN; i++)
                if (!cs[i].kind)
                    k = i;
            if (fd >= 0 && k < 0) {                    /* full: the page that has said nothing the longest goes */
                double old = t;
                for (i = 0; i < NCONN; i++)
                    if (i != editor && cs[i].heard < old && !cs[i].nbody)
                        old = cs[i].heard, k = i;
                if (k >= 0)
                    c_free(cs + k);
                for (r = 2; k >= 0 && r < n; r++)
                    if (who[r] == k)
                        p[r].revents = 0;
            }
            if (fd >= 0 && k < 0)
                close(fd);
            else if (fd >= 0) {
                setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
                cs[k].fd = fd, cs[k].kind = C_HTTP, cs[k].heard = cs[k].born = t;
            }
        }
        for (i = 2; i < n; i++) {
            conn *c = cs + who[i];
            if (!c->kind || c->fd != p[i].fd)
                continue;
            if (p[i].revents & (POLLERR | POLLNVAL))
                c->closing = 2;
            if (p[i].revents & POLLOUT) {
                c_flush(c);
                if (!c->nbody && c->kind == C_HTTP && !c->closing && c->nin)
                    c_read(c);                         /* (a request that came while the file went) */
            }
            if (p[i].revents & (POLLIN | POLLHUP) && !c->nbody && c->closing != 2)
                c_read(c);
        }
        for (i = 0, n = 0; i < NCONN; i++) {
            conn *c = cs + i;
            if (!c->kind)
                continue;
            if (c->kind == C_WS && !c->closing) {
                if (t - c->heard > 15)
                    ws_bye(c, "idle");
                else if (!c->ok && t - c->born > 300)
                    ws_bye(c, "idle");
                else if (t - c->pinged > 5)
                    c->pinged = t, ws_send(c, 9, "", 0);
            } else if (t - c->heard > (c->closing ? 3 : 20))
                c->closing = 2;
            if (c->closing == 2)
                c_free(c);
            else
                n++;
        }
        if (bye && (!n || ++bye > 6))
            _exit(0);
    }
}

/* ================================================================ the parent ===================================== */
static int host = -1;
static struct { int on; pid_t kid; int fd; char ssid[33], key[33], pin[8], ip[72], err[48]; } net = { .fd = -1 };
static void rnd(char *o, int n, const char *set)
{
    size_t l = strlen(set);
    while (n > 0) {
        uint8_t b;
        if (getrandom(&b, 1, 0) != 1)
            _exit(4);
        if (b < 256 / l * l)
            *o++ = set[b % l], n--;
    }
    *o = 0;
}
static int word_ok(const char *s, size_t lo, size_t hi)
{
    size_t n = strlen(s);
    return n >= lo && n <= hi && strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == n;
}
static void net_names(void)                            /* the network's name and key: made once, kept (the phone knows them) */
{
    char p[1100], t[1120];
    FILE *f;
    snprintf(p, sizeof p, "%s/ap.txt", opt.keep);
    if ((f = fopen(p, "r"))) {
        if (fscanf(f, "%32s %32s", net.ssid, net.key) != 2)
            net.ssid[0] = 0;
        fclose(f);
    }
    if (word_ok(net.ssid, 1, 32) && word_ok(net.key, 8, 32))
        return;
    strcpy(net.ssid, "LIVEnPERF-");
    rnd(net.ssid + 10, 4, "0123456789ABCDEF");
    rnd(net.key, 10, "abcdefghjkmnpqrstuvwxyz23456789");   /* (no l 1 i o 0: read off a screen) */
    mkdir(opt.keep, 0700);
    snprintf(t, sizeof t, "%s.new", p);
    {
        int fd = open(t, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (fd >= 0) {
            dprintf(fd, "%s %s\n", net.ssid, net.key);
            fsync(fd), close(fd);
            if (rename(t, p))
                unlink(t);
        } else
            wlog("%s not kept (%s)", t, strerror(errno));
    }
}
static uint8_t ask;                                    /* the number of lnp-host's last ask */
static int let_go(void)                                /* while the network is being made: does lnp-host want it off (or is it gone)? */
{
    uint8_t b[2];
    ssize_t k;
    while (host >= 0 && (k = recv(host, b, sizeof b, MSG_DONTWAIT | MSG_PEEK)) >= 0) {
        if (k == 0 || b[0] == 'D')
            return 1;                                  /* (left there: the main loop takes it) */
        (void)!recv(host, b, sizeof b, MSG_DONTWAIT);  /* (a frame for a page that is not there) */
    }
    return 0;
}
static int hook(const char *what, char *out, size_t n)   /* the network's script; its first line of words */
{
    int p[2], st, k;
    size_t l = 0;
    pid_t c;
    int off = !strcmp(what, "down");
    double till = now_s() + 25;
    if (n)
        out[0] = 0;
    if (pipe2(p, O_CLOEXEC))
        return -1;
    if (!(c = fork())) {
        dup2(p[1], 1);
        setpgid(0, 0);
        setenv("LNP_SSID", net.ssid, 1), setenv("LNP_KEY", net.key, 1);
        signal(SIGPIPE, SIG_DFL);
        execl(opt.hook, opt.hook, what, (char *)0);
        _exit(127);
    }
    close(p[1]);
    while (c > 0 && now_s() < till) {
        struct pollfd q = {p[0], POLLIN, 0};
        if (!off && (quit || let_go())) {              /* (SHOW: not a second more of radio) */
            kill(-c, SIGTERM);
            break;
        }
        k = poll(&q, 1, 100);
        if (k > 0) {
            char b[256];
            ssize_t r = read(p[0], b, sizeof b);
            if (r <= 0)
                break;
            for (k = 0; k < r; k++)
                if (l + 1 < n && !memchr(out, '\n', l))
                    out[l++] = b[k], out[l] = 0;
        }
    }
    close(p[0]);
    if (c < 0)
        return -1;
    for (k = 0; k < 100; k++) {
        if (waitpid(c, &st, WNOHANG) == c)
            goto done;
        if (k == 20)
            kill(-c, SIGTERM);
        if (k == 60)
            kill(-c, SIGKILL);
        usleep(50000);
    }
    return -1;
done:
    if (n)
        out[strcspn(out, "\r\n")] = 0;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void say(void)                                  /* the state, for the screen */
{
    char b[256];
    int n;
    if (host < 0)
        return;
    n = snprintf(b, sizeof b, "Nask=%d\nst=%s\nssid=%s\nkey=%s\nip=%s\npin=%s\nerr=%s\n", ask, net.on == 1 ? "on" : net.on ? "wait" : "off",
                 net.ssid, net.key, net.ip, net.pin, net.err);
    (void)!send(host, b, (size_t)n, MSG_NOSIGNAL | MSG_DONTWAIT);
}
static void down(void)
{
    char x[8];
    int k, st;
    if (net.fd >= 0) {
        (void)!send(net.fd, "D", 1, MSG_NOSIGNAL | MSG_DONTWAIT);
        for (k = 0; net.kid > 0 && k < 25; k++) {      /* half a second to say bye */
            if (waitpid(net.kid, &st, WNOHANG) == net.kid) {
                net.kid = 0;
                break;
            }
            usleep(20000);
        }
        close(net.fd), net.fd = -1;
    }
    if (net.kid > 0)
        kill(net.kid, SIGKILL), waitpid(net.kid, &st, 0), net.kid = 0;
    if (net.on)
        hook("down", x, sizeof x);
    net.on = 0, net.pin[0] = net.ip[0] = 0;
    if (host >= 0)
        (void)!send(host, "G", 1, MSG_NOSIGNAL | MSG_DONTWAIT);
}
static void up(void)
{
    char ip[64];
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)opt.port)};
    int l = -1, sp[2], one = 1, k;
    if (net.on == 1) {
        say();
        return;
    }
    net.err[0] = 0, net.on = 2;
    net_names();
    say();
    k = hook("up", ip, sizeof ip);                     /* its line: our address there, or why not */
    if (k || inet_pton(AF_INET, ip, &a.sin_addr) != 1) {
        snprintf(net.err, sizeof net.err, "%.40s", ip[0] && k ? ip : "NO WI-FI");
        goto no;
    }
    snprintf(net.ip, sizeof net.ip, "%s", ip);
    if (opt.port != 80)
        snprintf(net.ip + strlen(net.ip), sizeof net.ip - strlen(net.ip), ":%d", opt.port);
    if (opt.bind && inet_pton(AF_INET, opt.bind, &a.sin_addr) != 1)
        a.sin_addr.s_addr = 0;
    l = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (l < 0 || bind(l, (struct sockaddr *)&a, sizeof a) || listen(l, 16)) {
        wlog("port %d: %s", opt.port, strerror(errno));
        snprintf(net.err, sizeof net.err, "WEB SERVER");
        goto no;
    }
    if (opt.pin)
        snprintf(net.pin, sizeof net.pin, "%.6s", opt.pin);   /* (tests) */
    else
        rnd(net.pin, 6, "0123456789");
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sp)) {
        snprintf(net.err, sizeof net.err, "WEB SERVER");
        goto no;
    }
    if (!(net.kid = fork())) {
        if (host >= 0)
            close(host);
        close(sp[0]);
        signal(SIGTERM, SIG_DFL), signal(SIGINT, SIG_IGN);
        pfd = sp[1];
        memcpy(pin, net.pin, sizeof pin);
        memset(net.key, 0, sizeof net.key);
        child(l, opt.uid);
        _exit(0);
    }
    close(sp[1]), close(l);
    net.fd = sp[0], net.on = 1;
    say();
    return;
no:
    wlog("no network: %s", net.err);
    if (l >= 0)
        close(l);
    net.on = 2, down();
    say();
}
static void cores(void)                                /* never on the sound's core (S90livenperf: 3) */
{
    cpu_set_t s;
    int a, b;
    struct sched_param p = {0};
    CPU_ZERO(&s);
    if (sscanf(opt.cores, "%d-%d", &a, &b) == 2 && a >= 0 && b < CPU_SETSIZE) {
        for (; a <= b; a++)
            CPU_SET(a, &s);
        (void)!sched_setaffinity(0, sizeof s, &s);
    }
    sched_setscheduler(0, SCHED_OTHER, &p);
    (void)!nice(5);
}
int main(int argc, char **argv)
{
    int i;
    long sum;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : 0;
#define ARG(s) (!strcmp(a, s) && v && ++i)
        if (ARG("--sock")) opt.sock = v;
        else if (ARG("--www")) opt.www = v;
        else if (ARG("--hook")) opt.hook = v;
        else if (ARG("--keep")) opt.keep = v;
        else if (ARG("--bind")) opt.bind = v;
        else if (ARG("--port")) opt.port = atoi(v);
        else if (ARG("--cores")) opt.cores = v;
        else if (ARG("--pin")) opt.pin = v;
        else if (!strcmp(a, "-v")) opt.verbose = 1;
        else {
            fputs("lnp-web: the editor on the box (targets/linux/LNP-HOST.txt)\n"
                  "  --sock PATH (/run/lnp-web.sock)  --www DIR  --hook SCRIPT (up, down)  --keep DIR  --cores 0-2  --port 80  -v\n"
                  "  --bind IP  --pin 123456   (tests)\n", stderr);
            return 2;
        }
    }
    signal(SIGPIPE, SIG_IGN);
    {
        struct sigaction s = {.sa_handler = on_sig};   /* (no restart: poll wakes) */
        sigaction(SIGTERM, &s, 0), sigaction(SIGINT, &s, 0);
    }
    cores();
    sum = load_dir(opt.www, "", 0);
    if (sum < 0 || !file_of("/")) {
        wlog("%s: no editor there", opt.www);
        return 1;
    }
    wlog("%d files, %ld KB", nfiles, sum >> 10);
    {
        char x[8];
        hook("down", x, sizeof x);                     /* (one killed before it could: its network off) */
    }
    while (!quit) {
        struct pollfd p[2];
        uint8_t b[PKT_MAX + 64];
        ssize_t k;
        int st;
        if (host < 0) {
            struct sockaddr_un u = {.sun_family = AF_UNIX};
            snprintf(u.sun_path, sizeof u.sun_path, "%s", opt.sock);
            host = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
            if (connect(host, (struct sockaddr *)&u, sizeof u)) {
                close(host), host = -1;
                poll(0, 0, 500);
                continue;
            }
            (void)!send(host, "H", 1, MSG_NOSIGNAL);
            ask = 0;
            net.err[0] = 0;
            say();
        }
        p[0].fd = host, p[0].events = POLLIN, p[0].revents = 0;
        p[1].fd = net.fd, p[1].events = POLLIN, p[1].revents = 0;
        if (poll(p, 2, 1000) < 0)
            continue;
        if (p[0].revents) {
            k = recv(host, b, sizeof b, MSG_DONTWAIT);
            if (k == 0 || (k < 0 && errno != EAGAIN && errno != EINTR)) {   /* lnp-host ended: off */
                close(host), host = -1;
                down();
                continue;
            }
            if (k >= 2 && (b[0] == 'U' || b[0] == 'D'))
                ask = b[1];
            if (k >= 1 && b[0] == 'U')
                up();
            else if (k >= 1 && b[0] == 'D')
                down(), net.err[0] = 0, say();
            else if (k > 1 && b[0] == 'I') {
                char *t;
                size_t j;
                b[k < 60 ? k : 60] = 0;
                for (j = 1; b[j]; j++)
                    if (b[j] == '"' || b[j] == '\\' || (b[j] < ' ' && b[j] != '\t'))
                        b[j] = '.';
                if ((t = strchr((char *)b + 1, '\t')))
                    *t++ = 0, snprintf(version, sizeof version, "%.15s", t);
                snprintf(model, sizeof model, "%.31s", b + 1);
            } else if (k > 1 && b[0] == 'S' && net.fd >= 0 && editor_frame(b + 1, (int)k - 1))
                (void)!send(net.fd, b, (size_t)k, MSG_NOSIGNAL | MSG_DONTWAIT);
        }
        if (net.fd >= 0 && p[1].revents) {
            k = recv(net.fd, b, sizeof b, MSG_DONTWAIT);
            if (k > 1 && b[0] == 'S' && (editor_frame(b + 1, (int)k - 1) || note_msg(b + 1, (int)k - 1)))
                (void)!send(host, b, (size_t)k, MSG_NOSIGNAL);
            else if (k == 1 && b[0] == 'G')
                (void)!send(host, "G", 1, MSG_NOSIGNAL);
            else if (k == 0)
                close(net.fd), net.fd = -1;
        }
        if (net.kid > 0 && waitpid(net.kid, &st, WNOHANG) == net.kid) {   /* the server fell: the radio off with it */
            net.kid = 0;
            wlog("the server ended (%d)", st);
            down();
            snprintf(net.err, sizeof net.err, "WEB SERVER");
            say();
        }
    }
    down();
    return 0;
}
