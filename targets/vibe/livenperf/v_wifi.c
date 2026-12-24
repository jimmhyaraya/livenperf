/* SPDX-License-Identifier: GPL-3.0-only
 * GLO's WI-FI, before LANGUAGE: the editor on the box itself, opened on a phone without a cable. Only on a host that has it
 * (lnp-host with lnp-web: "web" in lnp-host.caps); a VIBE has none and shows no such page.
 * F5 or KNOB 1: on, off. On: two QR codes, 1 the network, 2 the page (its PIN inside); the same in words between them.
 * Off at each start, and off by itself in SHOW: no radio beside a microphone on stage. The host does it: "wifi.run" (never
 * kept) asks, "wifi.state" says how it goes. The core stays on the page before it (as with FILES). Included by v_glo.c. */
#ifndef LNP_VWEB
#ifdef __wasm__
#define LNP_VWEB 0                                  /* (a .wasm's hosts have none) */
#else
#define LNP_VWEB 1
#endif
#endif
#if !LNP_VWEB
#define vwf_on 0
#define vwf_here() 0
#define vwf_open(on) ((void)0)
#define vwf_draw() ((void)0)
#define vwf_event(e) 0
#define vwf_touch(x, y) ((void)0)
#define vwf_flip() ((void)0)
#define vwf_poll() ((void)0)
#define vwf_late() ((void)0)
#define vwf_run 0
#else
#define QR_N 29u                                    /* version 3, level L: 53 bytes, the two texts fit */
#define QR_D 55u
#define QR_E 15u
static uint8_t vwf_on, vwf_run;                     /* the page is open; asked to be on */
static uint8_t vwf_st;                              /* 0 off, 1 on, 2 on its way, 3 the box's program for it is not there */
static uint32_t vwf_ms;
static char vwf_ssid[34], vwf_key[34], vwf_ip[24], vwf_pin[8], vwf_err[24];
static uint32_t vwf_qr[2][QR_N];                    /* a row a word: 1 the dark ones */
static char vwf_qs[2][56];

static int qr_fn(uint32_t r, uint32_t c)            /* a module of the pattern itself (version 3), not of the data */
{
    return (r < 9u && c < 9u) || (r < 9u && c >= QR_N - 8u) || (r >= QR_N - 8u && c < 9u) || r == 6u || c == 6u ||
           (r >= 20u && r <= 24u && c >= 20u && c <= 24u);
}
static int qr_mask(uint32_t m, uint32_t r, uint32_t c)
{
    switch (m) {
    case 0: return !((r + c) & 1u);
    case 1: return !(r & 1u);
    case 2: return !(c % 3u);
    case 3: return !((r + c) % 3u);
    case 4: return !((r / 2u + c / 3u) & 1u);
    case 5: return !(r * c % 2u + r * c % 3u);
    case 6: return !((r * c % 2u + r * c % 3u) & 1u);
    default: return !(((r + c) % 2u + r * c % 3u) & 1u);
    }
}
static uint32_t qr_bad(const uint32_t *q)           /* long runs and 2 x 2 blocks: harder to read (ISO 18004's N1, N2, N4) */
{
    uint32_t r, c, k, s = 0, dark = 0;
    for (k = 0; k < 2u; k++)
        for (r = 0; r < QR_N; r++) {
            uint32_t run = 0, was = 2;
            for (c = 0; c < QR_N; c++) {
                uint32_t b = k ? q[c] >> r & 1u : q[r] >> c & 1u;
                run = b == was ? run + 1u : 1u, was = b;
                s += run == 5u ? 3u : run > 5u;
                dark += k ? 0u : b;
                if (!k && r && c && b == (q[r] >> (c - 1u) & 1u) && b == (q[r - 1u] >> c & 1u) && b == (q[r - 1u] >> (c - 1u) & 1u))
                    s += 3u;
            }
        }
    dark = dark * 100u / (QR_N * QR_N);
    return s + (dark > 50u ? dark - 50u : 50u - dark) / 5u * 10u;
}
static uint8_t qr_mul(uint8_t a, uint8_t b)
{
    uint32_t r = 0, x = a;
    for (; b; b >>= 1) {
        if (b & 1u)
            r ^= x;
        x = x << 1 ^ (x & 0x80u ? 0x11Du : 0u);
    }
    return (uint8_t)r;
}
static int qr_make(uint32_t *out, const char *s)
{
    uint8_t d[QR_D + QR_E], g[QR_E + 1u] = {1};
    uint32_t n = str_len(s), i, j, m, best = 0xFFFFFFFFu, bit = 0;
    uint32_t base[QR_N] = {0}, q[QR_N];
    int r, c, up = 1;
    if (n > QR_D - 2u)
        return 0;
    memset(d, 0, sizeof d);
    d[0] = (uint8_t)(0x40u | n >> 4), d[1] = (uint8_t)(n << 4);   /* bytes, how many, them, the end's 0000 */
    for (i = 0; i < n; i++)
        d[1u + i] |= (uint8_t)((uint8_t)s[i] >> 4), d[2u + i] = (uint8_t)((uint8_t)s[i] << 4);
    for (i = n + 2u, j = 0; i < QR_D; i++, j ^= 1u)
        d[i] = j ? 0x11u : 0xECu;
    for (i = 0, j = 1; i < QR_E; i++, j = qr_mul((uint8_t)j, 2u)) {   /* Reed-Solomon: the generator, then the rest */
        uint32_t k;
        for (k = i + 1u; k > 0; k--)
            g[k] = (uint8_t)(g[k] ^ qr_mul(g[k - 1u], (uint8_t)j));
    }
    for (i = 0; i < QR_D; i++) {
        uint8_t f = (uint8_t)(d[i] ^ d[QR_D]);
        memmove(d + QR_D, d + QR_D + 1u, QR_E - 1u), d[QR_D + QR_E - 1u] = 0;
        for (j = 0; j < QR_E; j++)
            d[QR_D + j] ^= qr_mul(g[j + 1u], f);
    }
    for (r = 0; r < 7; r++)                         /* the three corners, the timing, the fourth mark */
        for (c = 0; c < 7; c++)
            if (r == 0 || r == 6 || c == 0 || c == 6 || (r >= 2 && r <= 4 && c >= 2 && c <= 4))
                base[r] |= 1u << c | 1u << (QR_N - 7u + (uint32_t)c), base[QR_N - 7u + (uint32_t)r] |= 1u << c;
    for (i = 8; i < QR_N - 8u; i += 2u)
        base[6] |= 1u << i, base[i] |= 1u << 6;
    for (r = 0; r < 5; r++)
        for (c = 0; c < 5; c++)
            if (r == 0 || r == 4 || c == 0 || c == 4 || (r == 2 && c == 2))
                base[20 + r] |= 1u << (20 + c);
    base[QR_N - 8u] |= 1u << 8;
    for (c = (int)QR_N - 1; c > 0; c -= 2) {        /* the data: two columns at a time, up and down */
        if (c == 6)
            c--;
        for (i = 0; i < QR_N; i++)
            for (j = 0; j < 2u; j++) {
                uint32_t y = up ? QR_N - 1u - i : i, x = (uint32_t)c - j;
                if (qr_fn(y, x))
                    continue;
                if (bit < sizeof d * 8u && d[bit >> 3] >> (7u - (bit & 7u)) & 1u)
                    base[y] |= 1u << x;
                bit++;
            }
        up = !up;
    }
    for (m = 0; m < 8u; m++) {
        uint32_t f = (8u | m) << 10, y, x, p;       /* level L is 01 */
        for (i = 14; i >= 10u; i--)
            if (f >> i & 1u)
                f ^= 0x537u << (i - 10u);
        f = ((8u | m) << 10 | f) ^ 0x5412u;
        for (y = 0; y < QR_N; y++) {
            q[y] = base[y];
            for (x = 0; x < QR_N; x++)
                if (!qr_fn(y, x) && qr_mask(m, y, x))
                    q[y] ^= 1u << x;
        }
        for (i = 0; i < 15u; i++) {
            uint32_t b = f >> i & 1u;               /* (bit 0 the last one) */
            y = i < 6u ? i : i < 8u ? i + 1u : QR_N - 15u + i;                       /* down column 8 */
            x = i < 8u ? QR_N - 1u - i : i < 9u ? 7u : 14u - i;                      /* along row 8 */
            q[y] |= b << 8, q[8] |= b << x;
        }
        if ((p = qr_bad(q)) < best)
            best = p, memcpy(out, q, sizeof q);
    }
    return 1;
}
static void qr_draw(const uint32_t *q, int x, int y)   /* 148 x 148: 4 points a module, its white border of 4 */
{
    uint32_t r, c, e;
    vg_rect(x, y, 148, 148, 0xFFFFFF);
    for (r = 0; r < QR_N; r++)
        for (c = 0; c < QR_N; c = e) {
            uint32_t b = q[r] >> c & 1u;
            for (e = c + 1u; e < QR_N && (q[r] >> e & 1u) == b; e++)
                ;
            if (b)
                vg_rect(x + 16 + (int)c * 4, y + 16 + (int)r * 4, (int)(e - c) * 4, 4, 0x000000);
        }
}
static void vwf_get(const char *t, const char *k, char *o, uint32_t n)   /* "k=v\n" */
{
    uint32_t l = str_len(k), i = 0;
    o[0] = 0;
    while (*t) {
        if (!memcmp(t, k, l) && t[l] == '=') {
            for (t += l + 1u; *t && *t != '\n' && i + 1u < n; t++)
                o[i++] = *t;
            o[i] = 0;
            return;
        }
        while (*t && *t++ != '\n')
            ;
    }
}
static void vwf_read(void)
{
    char b[260], s[8], t[2][56];
    int n = vibe_store_read("wifi.state", b, (int)sizeof b - 8), i;
    if (n < 0) {
        vwf_st = 3, vwf_run = 0;
        return;
    }
    memset(b + n, 0, 8);
    vwf_get(b, "st", s, sizeof s);
    vwf_st = str_eq(s, "on") ? 1 : str_eq(s, "wait") ? 2 : 0;
    vwf_get(b, "ssid", vwf_ssid, sizeof vwf_ssid), vwf_get(b, "key", vwf_key, sizeof vwf_key);
    vwf_get(b, "ip", vwf_ip, sizeof vwf_ip), vwf_get(b, "pin", vwf_pin, sizeof vwf_pin), vwf_get(b, "err", vwf_err, sizeof vwf_err);
    if (vwf_st != 1u)
        return;
    t[0][0] = t[1][0] = 0;
    if (str_len(vwf_ssid) + str_len(vwf_key) <= 32u) {   /* (names and keys of letters, digits, - and _ only: lnp_web.c) */
        str_cpy(t[0], "WIFI:T:WPA;S:", 56), str_cpy(t[0] + str_len(t[0]), vwf_ssid, 34);
        str_cpy(t[0] + str_len(t[0]), ";P:", 4), str_cpy(t[0] + str_len(t[0]), vwf_key, 34), str_cpy(t[0] + str_len(t[0]), ";;", 3);
    }
    str_cpy(t[1], "http://", 8), str_cpy(t[1] + 7, vwf_ip, 24);
    str_cpy(t[1] + str_len(t[1]), "/#pin=", 7), str_cpy(t[1] + str_len(t[1]), vwf_pin, 8);
    for (i = 0; i < 2; i++)
        if (!str_eq(t[i], vwf_qs[i])) {
            str_cpy(vwf_qs[i], t[i], 56);
            if (!qr_make(vwf_qr[i], t[i]))
                memset(vwf_qr[i], 0, sizeof vwf_qr[i]);
        }
}
static void vwf_ask(int on)
{
    uint8_t b = on != 0;
    vwf_run = b;
    vibe_store_write("wifi.run", &b, 1);
    vwf_err[0] = 0, vwf_st = on ? 2 : 0, vwf_ms = fm1_ms, ui.force = 1;
}
static int vwf_here(void) { return v_web; }
static void vwf_poll(void)                          /* each frame, under the core's lock: off in SHOW */
{
    static uint8_t was;
    uint8_t in = lnp_show && !was;
    was = lnp_show != 0;
    if (!v_web)
        return;
    if (lnp_show && (vwf_run || in))                /* (going in: said whatever this page believes) */
        vwf_ask(0);
}
static void vwf_late(void)                          /* and out of the lock (the sound never waits for the codes): how it goes, */
{                                                   /* 4 times a second while it matters */
    if (!v_web)
        return;
    if ((vwf_on || vwf_run) && fm1_ms - vwf_ms >= 250u) {
        uint8_t was = vwf_st;
        vwf_ms = fm1_ms;
        vwf_read();
        if (vwf_run && vwf_st == 0u)                /* (it ended by itself: vwf_err says why) */
            vwf_run = 0;
        if (vwf_st != was)
            ui.force = 1;
    }
}
static void vwf_open(int on)
{
    if (on && !vwf_on)
        vwf_ms = fm1_ms - 250u;
    vwf_on = on != 0;
}
static void vwf_flip(void)
{
    if (vwf_st == 3u)
        return;
    if (!vwf_run && lnp_show) {
        ui_message("WI-FI IS OFF IN SHOW");
        return;
    }
    vwf_ask(!vwf_run);
}
static void vwf_draw(void)
{
    if (vwf_st == 1u) {
        qr_draw(vwf_qr[0], 4, 71);
        qr_draw(vwf_qr[1], 328, 71);
        vg_text("1", 160, 74, VG_BIG, VS_TCOL[0], VG_LEFT);
        vg_text("JOIN THE WI-FI", 176, 80, VG_BOLD, VS_HI, VG_LEFT);
        vg_text(VR(vwf_ssid), 160, 100, VG_MED, VS_AM, VG_LEFT);
        vg_text("PASSWORD", 160, 121, VG_SMALL, VS_MID, VG_LEFT);
        vg_text(VR(vwf_key), 320, 120, VG_MED, VS_HI, VG_RIGHT);
        vg_rect(160, 143, 160, 1, VS_SEP);
        vg_text("2", 160, 148, VG_BIG, VS_TCOL[0], VG_LEFT);
        vg_text("OPEN THE EDITOR", 176, 154, VG_BOLD, VS_HI, VG_LEFT);
        vg_text(VR(vwf_ip), 160, 174, VG_MED, VS_AM, VG_LEFT);
        vg_text("PIN", 160, 199, VG_SMALL, VS_MID, VG_LEFT);
        vg_text(VR(vwf_pin), 320, 192, VG_BIG, VS_HI, VG_RIGHT);
    } else {
        vg_text("THE EDITOR ON YOUR PHONE, NO CABLE", 240, 84, VG_BOLD, VS_MID, VG_CENTER);
        vg_text(vwf_st == 2u ? "STARTING" : vwf_st == 3u ? "NOT READY" : vwf_err[0] ? vwf_err : "WI-FI IS OFF", 240, 116, VG_BIG,
                vwf_err[0] && !vwf_st ? VS_RE : VS_HI, VG_CENTER);
        vg_text("OFF AT EACH START, AND ALWAYS IN SHOW", 240, 160, VG_SMALL, VS_MID, VG_CENTER);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    vn_knob4(VS_CX[0], "WI-FI", vwf_run ? "ON" : "OFF", VS_TCOL[0], 1, 0);
}
static int vwf_event(const vibe_event *e)           /* 1: taken (the core is on another page under it) */
{
    if (!vwf_on || vg_index)
        return 0;
    if (e->type == VIBE_EV_ENCODER) {
        static float acc;
        if (e->id != VE_1)
            return e->id >= VE_1 && e->id <= VE_4;
        acc += e->value;
        if (acc >= 1.0f || acc <= -1.0f) {          /* right on, left off */
            if ((acc > 0) != (vwf_run != 0))
                vwf_flip();
            acc = 0;
        }
        return 1;
    }
    return e->type == VIBE_EV_BUTTON && (e->id == VB_DATA_PUSH || e->id == VB_ENTER);
}
static void vwf_touch(int x, int y)
{
    if (x < 120 && y >= 221 && y < 280)
        vwf_flip();
}
#endif
