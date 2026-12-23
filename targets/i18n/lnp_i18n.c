/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on the Orange Pi box (lnp-host, Orange Pi): the screen's languages (Jim, 2026-12-21). targets/i18n/README.txt.
 *
 * The firmware and the native pages stay in English inside: every comparison of texts, every fixed position and every
 * MIDI / SysEx text is as it was. A text is translated where it is DRAWN: this file stands in front of the SDK's
 * vg_text, vg_text_width and vg_controls, looks the English text up (exact, else by pattern: "BANK %d", "NEXT: %s")
 * and draws the language's. A text that is not in the table stays in English. No file and no allocation while drawing:
 * a hash, and a cache for the patterns.
 *   VR(name)       a preset's, bank's, kit's name: the person's own word, never translated (lnp_name does it itself)
 *   LGC(ctx, s)    s in a context, for an English word with two meanings (key "s@ctx" in the catalogue)
 * LNP_LANG 2 (the default, the Orange Pi box and the VIBE: Jim): every language. 1: only those in the Latin and Cyrillic
 * alphabets. 0: all of this is nothing, the code compiles as before. */
#ifndef LNP_LANG
#define LNP_LANG 2
#endif

#if !LNP_LANG
#define VR(s) (s)
#define LGC(ctx, s) (s)
#define LG_FRAME(fb) ((void)0)
#define LG_BOOT() ((void)0)
#define LG_HELP 96
#define lg_fit(h, room) ((void)0)
#else
#include "vibe_font.h"
#include "lnp_i18n_data.h"               /* generated: tools/gen_i18n.py */

static uint8_t lg_lang;                  /* 0 = English */
static uint8_t lg_off;                   /* this frame stays in English (the LANGUAGE page: the way back for who reads no other) */
static uint8_t lg_dirty;                 /* the choice is not written yet */
static uint16_t *lg_fb;                  /* the picture vibe_on_draw got */
static uint32_t lg_hash(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}
/* the names of this frame: where they are and what they say (a buffer used again for a word of the UI is no name) */
static struct { const char *p; uint32_t h; } lg_nm[64];
static uint32_t lg_nmn;
static const char *VR(const char *s)
{
    uint32_t i = lg_nmn++ & 63u;
    lg_nm[i].p = s, lg_nm[i].h = lg_hash(s);
    return s;
}
static int lg_is_name(const char *s)
{
    uint32_t i, n = lg_nmn < 64u ? lg_nmn : 64u;
    for (i = 0; i < n; i++)
        if (lg_nm[i].p == s)
            if (lg_nm[i].h == lg_hash(s))
                return 1;
    return 0;
}
#define LG_FRAME(fb) (lg_fb = (fb), lg_nmn = 0, lg_off = 0)
#define lnp_name(slot, buf) (lnp_name(slot, buf), (void)VR(buf))   /* (every bank's name the port asks of the core) */
#define up_name(u, buf) (up_name(u, buf), (void)VR(buf))              /* (a USER preset's) */
#define trk_short_name(t, buf) (trk_short_name(t, buf), (void)VR(buf))
#define lnp_groove_name(g, buf) (lnp_groove_name(g, buf), LGN(buf))
#define lnp_snd_label(buf, s, n) (lnp_snd_label(buf, s, n), LGN(buf))   /* (a place's: a name, or the core's EMPTY) */
static void LGN(const char *b) { if (!str_eq(b, "EMPTY") && !str_eq(b, "--")) (void)VR(b); }

#define LG_OUT 192u                      /* a translated text, bytes (UTF-8) */
#define LG_KEY 96u                       /* the longest English text a pattern is tried on */
typedef struct { uint32_t h; char k[LG_KEY], v[LG_OUT]; } lg_ce;
static lg_ce lg_cache[512];

static int lg_eq(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static const char *lg_exact(const char *s, uint32_t h)     /* 0: not in this language's table */
{
    uint32_t i;
    for (i = h & (LG_HN - 1u); LG_HT[i]; i = (i + 1u) & (LG_HN - 1u))
        if (lg_eq(LG_K[LG_HT[i] - 1u], s))
            return LG_T[lg_lang - 1u][LG_HT[i] - 1u];
    return 0;
}

/* patterns: in the English one byte 1 = a number, 2 = any text (a name: as it is), 3 = a text of the table; in the
 * translation byte 0x10 + n = what the n-th of them matched */
typedef struct { const char *p; uint8_t n, k; } lg_cap;
static int lg_num(char c) { return (c >= '0' && c <= '9') || c == '.'; }
static int lg_match(const char *p, const char *s, lg_cap *c, uint32_t n)
{
    for (; *p; p++) {
        if (*p >= 1 && *p <= 3) {
            const char *e = s;
            if (n >= 8u)
                return 0;
            c[n].p = s, c[n].k = (uint8_t)*p;
            if (*p == 1) {
                if (*e == '-' || *e == '+')
                    e++;
                if (!lg_num(*e))
                    return 0;
                while (lg_num(*e))
                    e++;
                c[n].n = (uint8_t)(e - s);
                s = e, n++;
                continue;
            }
            if (!*e)
                return 0;
            if (!p[1]) {
                while (*e)
                    e++;
                c[n].n = (uint8_t)(e - s);
                return (int)n + 1;
            }
            for (e = s + 1; *e; e++) {             /* the shortest that lets the rest match */
                int r;
                if (p[1] > 3 && *e != p[1])
                    continue;
                c[n].n = (uint8_t)(e - s);
                r = lg_match(p + 1, e, c, n + 1u);
                if (r)
                    return r;
            }
            return 0;
        }
        if (*p != *s)
            return 0;
        s++;
    }
    return *s ? 0 : (int)n + 1;                    /* (matched: n captures + 1) */
}
static int lg_tr(const char *s, char *out, uint32_t max, uint32_t depth);
static int lg_pat(const char *s, char *out, uint32_t max, uint32_t depth)
{
    uint32_t i;
    for (i = 0; i < LG_NP; i++) {                  /* (generated: the most literal first) */
        lg_cap c[8];
        const char *t = LG_PT[lg_lang - 1u][i], *p = LG_PK[i];
        uint32_t o = 0;
        int r;
        if (!t || ((uint8_t)*p > 3u && *p != *s))
            continue;
        r = lg_match(p, s, c, 0);
        if (!r)
            continue;
        for (; *t && o + 4u < max; t++) {
            uint32_t q = (uint8_t)*t - 0x10u, j;
            if (q < 8u) {
                if (c[q].k == 3u && depth < 3u && c[q].n < LG_KEY) {
                    char w[LG_KEY], tw[LG_OUT];
                    for (j = 0; j < c[q].n; j++)
                        w[j] = c[q].p[j];
                    w[j] = 0;
                    if (lg_tr(w, tw, sizeof tw, depth + 1u)) {
                        for (j = 0; tw[j] && o + 4u < max; j++)
                            out[o++] = tw[j];
                        continue;
                    }
                }
                for (j = 0; j < c[q].n && o + 4u < max; j++)
                    out[o++] = c[q].p[j];
            } else {
                out[o++] = *t;
            }
        }
        while (o && ((uint8_t)out[o - 1u] & 0xC0u) == 0x80u && *t)   /* (cut: never half a character) */
            o--;
        out[o] = 0;
        return 1;
    }
    return 0;
}
static int lg_tr(const char *s, char *out, uint32_t max, uint32_t depth)
{
    const char *t = lg_exact(s, lg_hash(s));
    uint32_t o = 0;
    if (!t)
        return lg_pat(s, out, max, depth);
    while (t[o] && o + 1u < max)
        out[o] = t[o], o++;
    out[o] = 0;
    return 1;
}
static const char *lg_text(const char *s)          /* the text to draw for s */
{
    uint32_t h, n = 0;
    const char *t;
    lg_ce *e;
    if (!lg_lang || lg_off || !s || !*s || !s[1] || lg_is_name(s))   /* (one letter, a digit: a key's name, a note) */
        return s;
    h = lg_hash(s);
    t = lg_exact(s, h);
    if (t)
        return t;
    while (s[n])
        if (++n >= LG_KEY)
            return s;
    e = &lg_cache[(h ^ h >> 9) & 511u];
    if (e->h != h || !lg_eq(e->k, s)) {
        uint32_t i;
        e->h = h;
        if (!lg_pat(s, e->v, sizeof e->v, 0))
            for (i = 0; i <= n; i++)
                e->v[i] = s[i];
        for (i = 0; i <= n; i++)
            e->k[i] = s[i];
    }
    return e->v;
}
static const char *lg_ctx(const char *key, const char *s)  /* LGC: "s@ctx", else s as usual */
{
    const char *t = lg_lang && !lg_off ? lg_exact(key, lg_hash(key)) : 0;
    return t ? VR(t) : s;
}
#define LGC(ctx, s) lg_ctx(s "@" ctx, s)

/* ---- drawing: ASCII with the SDK's own letters, the others from lnp_i18n_data.h ---- */
static uint32_t lg_next(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    if (p[0] >= 0xE0u && p[1] && p[2])
        return *s += 3, (p[0] & 15u) << 12 | (p[1] & 63u) << 6 | (p[2] & 63u);
    if (p[0] >= 0xC0u && p[1])
        return *s += 2, (p[0] & 31u) << 6 | (p[1] & 63u);
    return *s += 1, p[0];
}
static const vf_glyph *lg_find(const vf_glyph *g, uint32_t n, uint32_t cp)
{
    uint32_t a = 0, b = n;
    while (a < b) {
        uint32_t m = (a + b) / 2u;
        if (g[m].cp < cp)
            a = m + 1u;
        else
            b = m;
    }
    return a < n && g[a].cp == cp ? &g[a] : 0;
}
static const vf_glyph *lg_glyph(uint32_t f, uint32_t cp, const uint8_t **bits)
{
    const vf_font *sf = &vf_fonts[f];
    const vf_glyph *g;
    uint32_t i;
    *bits = vf_bits;
    if (cp >= 32u && cp - 32u < sf->count && sf->g[cp - 32u].cp == cp)
        return &sf->g[cp - 32u];
    if (f < 4u) {
        const lg_face *x = &LG_FACE[lg_lang ? LG_LANG[lg_lang].face : 0][f];
        *bits = LG_BITS;
        if ((g = lg_find(x->g, x->n, cp)) != 0)
            return g;
        if ((g = lg_find(LG_FACE[0][f].g, LG_FACE[0][f].n, cp)) != 0)
            return g;
        *bits = vf_bits;
    }
    for (i = 0; i < sf->count; i++)
        if (sf->g[i].cp == cp)
            return &sf->g[i];
    return cp == '?' ? &sf->g[0] : lg_glyph(f, '?', bits);
}
static int lg_ascii(const char *s)
{
    while (*s)
        if ((uint8_t)*s++ >= 0x80u)
            return 0;
    return 1;
}
static int lg_raw_width(const char *t, int font)
{
    int w = 0;
    const uint8_t *b;
    if (lg_ascii(t))
        return vg_text_width(t, font);
    while (*t)
        w += lg_glyph((uint32_t)font & 0xFFu, lg_next(&t), &b)->adv;
    return font & VG_X2 ? w * 2 : w;
}
static int lg_raw_text(const char *t, int x, int y, int font, uint32_t c, int align)
{
    int w, sc = font & VG_X2 ? 2 : 1;
    if (lg_ascii(t) || !lg_fb)
        return vg_text(t, x, y, font, c, align);
    w = lg_raw_width(t, font);
    x -= align == VG_CENTER ? w / 2 : align == VG_RIGHT ? w : 0;
    while (*t) {
        const uint8_t *b;
        const vf_glyph *g = lg_glyph((uint32_t)font & 0xFFu, lg_next(&t), &b);
        int i, j, k = 0;
        b += g->off;
        for (j = 0; j < g->h * sc; j++)
            for (i = 0; i < g->w * sc; i++) {
                int px = x + g->x * sc + i, py = y + g->y * sc + j, v, a, r, gr, bl;
                uint16_t d;
                k = j / sc * g->w + i / sc;
                v = b[k >> 1] >> ((k & 1) * 4) & 15;
                if (!v || (unsigned)px >= VIBE_SCREEN_W || (unsigned)py >= VIBE_SCREEN_H)
                    continue;
                d = lg_fb[py * VIBE_SCREEN_W + px], a = v * 256 / 15;
                r = (d >> 11) << 3, gr = (d >> 5 & 63) << 2, bl = (d & 31) << 3;
                r += ((int)(c >> 16 & 255u) - r) * a >> 8;
                gr += ((int)(c >> 8 & 255u) - gr) * a >> 8;
                bl += ((int)(c & 255u) - bl) * a >> 8;
                lg_fb[py * VIBE_SCREEN_W + px] = VIBE_RGB(r, gr, bl);
            }
        x += g->adv * sc;
    }
    return w;
}
#ifdef LG_LOG                             /* the census (targets/i18n/tests): every text and box of a frame, as drawn */
static char lg_log[1 << 18];
static uint32_t lg_logn;
static void lg_log_s(const char *s) { while (*s && lg_logn + 1u < sizeof lg_log) lg_log[lg_logn++] = *s++; }
static void lg_log_i(int v) { char b[16]; lg_log_s(vg_itoa(v, b)); lg_log_s("\t"); }
static void lg_log_text(const char *en, const char *t, int x, int y, int font, uint32_t c, int al, int w, int raw)
{
    lg_log_s(raw ? "R\t" : "T\t"), lg_log_i(x), lg_log_i(y), lg_log_i(w), lg_log_i(font), lg_log_i(al);
    lg_log_i((int)c), lg_log_s(en), lg_log_s("\t"), lg_log_s(t), lg_log_s("\n");
}
static void lg_log_box(const char *k, int x, int y, int w, int h, uint32_t c)
{
    lg_log_s(k), lg_log_i(x), lg_log_i(y), lg_log_i(w), lg_log_i(h), lg_log_i((int)c), lg_log_s("\n");
}
static void lg_rect(int x, int y, int w, int h, uint32_t c) { lg_log_box("B\t", x, y, w, h, c), vg_rect(x, y, w, h, c); }
static void lg_round(int x, int y, int w, int h, int r, uint32_t c) { lg_log_box("B\t", x, y, w, h, c), vg_round(x, y, w, h, r, c); }
static void lg_frame(int x, int y, int w, int h, int t, uint32_t c) { lg_log_box("F\t", x, y, w, h, c), vg_frame(x, y, w, h, t, c); }
__attribute__((export_name("lg_log_ptr"))) uint32_t lg_log_ptr(void) { return (uint32_t)(uintptr_t)lg_log; }
__attribute__((export_name("lg_log_take"))) uint32_t lg_log_take(void) { uint32_t n = lg_logn; lg_logn = 0; return n; }
static uint8_t lg_ctl_auto;
__attribute__((export_name("lg_test_ctl"))) void lg_test_ctl(uint32_t on) { extern uint8_t lnp_i18n_ctl; lg_ctl_auto = on == 255u; lnp_i18n_ctl = (uint8_t)(on == 255u ? 0u : on); ui.force = 1; }
__attribute__((export_name("lg_test_lang"))) uint32_t lg_test_lang(uint32_t l) { lg_lang = (uint8_t)(l < LG_NLANG ? l : 0); memset(lg_cache, 0, sizeof lg_cache); ui.force = 1; return LG_NLANG; }
#endif

/* (UX) a controller plays the panel; the host says which (lnp_linux.c). 1: the SMK-37, 2: the Launchkey. KNOB 1-4 are its
 * K5-K8, and the words are its label's (LG_BTN): RETURN and HOME the first, DATA PUSH, ENTER and SAVE as a button the
 * second (SAVE stays the verb: SAVE FAILED, SAVE THE BANK); the guide and the help are its
 * own (LG_GUIDE). Changed in what is drawn, after the translation: the texts stay the VIBE's, one translation each. */
uint8_t lnp_i18n_ctl;
/* the two buttons back and in, as each controller has them printed (UX: one table, whatever the text): the SMK-37, the
 * Launchkey; alone, the VIBE's RETURN and ENTER / DATA PUSH as written */
static const char *const LG_BTN[2][2] = {{"PATCH", "PARA"}, {"MENU", "ENTER"}};
static uint8_t lg_vibe;                            /* drawing the VIBE's own guide: its keys */
static int lg_at(const char *s, const char *w)     /* s starts with w, as a whole word */
{
    uint32_t i;
    for (i = 0; w[i]; i++)
        if (s[i] != w[i])
            return 0;
    return !((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9'));
}
static int lg_keyed(const char *s)                 /* an English text that names the VIBE's keys (a bank's name may say ENTER) */
{
    static const char *const K[] = {"ENTER", "RETURN", "DATA PUSH", "HOLD RETURN", "HOLD DATA PUSH", "EDIT IT, HOLD DATA PUSH",
                                    "NO PRESETS IN THIS BANK: ENTER", "HOME", "HOLD HOME", "KEEP THE DRIVE IN", "GRID, BPM, NAME", "NOT SAVED: HOLD DATA PUSH", "PRESET: ENTER"};
    uint32_t i;
    for (i = 0; i < sizeof K / sizeof K[0]; i++)
        if (lg_at(s, K[i]))
            return 1;
    return 0;
}
static int lg_saved(const char *s)                 /* .. or SAVE as a button, the core's words */
{
    return lg_at(s, "SAVE AGAIN") || lg_at(s, "HOLD SAVE") || lg_at(s, "SAVE held") || (lg_at(s, "SAVE") && s[4] == ':') ||
           lg_at(s, "NO BANK: BANKS > SAVE");
}
static const char *lg_say(const char *s)           /* s as the screen says it: the language's, the controller's words */
{
    static const char *const W[5] = {"DATA PUSH", "ENTER", "RETURN", "HOME", "SAVE"};   /* two buttons: LG_BTN's */
    static char o[LG_OUT];
    const char *t;
    uint32_t i, k, n = 0, hit = 0, key;                /* key: 1 the VIBE's keys, 2 SAVE too */
    if (lnp_i18n_ctl && !lg_vibe && !lg_is_name(s)) {
        static const char *const X[][2] = {        /* (UX: the few the rule alone would say badly) */
            {"RETURN: OUT  DATA: SAVE", "RETURN: OUT  DATA PUSH: STORE"}, {"REC OR DATA PUSH: RECORD", "REC: RECORD"},
            {"HOLD DATA PUSH: SAVE", "HOLD DATA PUSH TO SAVE"}, {"HOLD SAVE TO SAVE", "HOLD DATA PUSH TO SAVE"},
            {"GROOVE'S KNOB 1: PICK ONE", "GROOVE: KNOB 1 PICKS ONE"}};
        for (i = 0; i < 5u; i++)
            if ((i < 2u || !lg_lang) && lg_eq(s, X[i][0])) {
                s = X[i][1];                       /* (the last three: only the English; the languages say them well) */
                break;
            }
    }
    t = lg_text(s);
    if (!lnp_i18n_ctl || lg_vibe || lg_is_name(s))
        return t;
    key = lg_saved(s) ? 2u : lg_keyed(s) ? 1u : 0u;
    for (i = 0; t[i] && n + 6u < sizeof o;) {
        int in = i && ((t[i - 1u] >= 'A' && t[i - 1u] <= 'Z') || (t[i - 1u] >= 'a' && t[i - 1u] <= 'z'));
        if (!in && t[i] == 'K' && t[i + 1u] == 'N' && t[i + 2u] == 'O' && t[i + 3u] == 'B' && t[i + 4u] == ' ' &&
            t[i + 5u] >= '1' && t[i + 5u] <= '4' && !lg_num(t[i + 6u])) {
            o[n++] = 'K', o[n++] = (char)(t[i + 5u] + 4), i += 6u, hit = 1;
            continue;
        }
        for (k = 0; k < 5u && !(key && !in && (k < 4u || key == 2u) && lg_at(t + i, W[k])); k++)
            ;
        if (k < 5u) {
            const char *b = LG_BTN[lnp_i18n_ctl == 2u][k != 2u && k != 3u];
            memcpy(o + n, b, 5), n += (uint32_t)str_len(b), i += (uint32_t)str_len(W[k]), hit = 1;
            continue;
        }
        o[n++] = t[i++];
    }
    o[n] = 0;
    return hit && !t[i] ? o : t;
}
static int lg_draw(const char *s, int x, int y, int font, uint32_t c, int align)
{
    const char *t;
    int w;
#ifdef LG_LOG
    int raw = lg_is_name(s);
#endif
    t = lg_say(s);
    w = lg_raw_text(t, x, y, font, c, align);
#ifdef LG_LOG
    lg_log_text(s, t, x, y, font, c, align, w, raw);
#endif
    return w;
}
static int lg_width(const char *s, int font) { return lg_raw_width(lg_say(s), font); }

/* a help line (v_glo.c): h becomes the language's text, cut at a whole letter with ".." where it is too long */
#define LG_HELP 192
static void lg_fit(char *h, int room)
{
    const char *t = lg_say(h);
    uint32_t i, n;
    if (t == h || lg_eq(t, h))
        return;
    for (i = 0; t[i] && i + 1u < LG_HELP; i++)
        h[i] = t[i];
    h[i] = 0;
    while (i && lg_raw_width(h, VG_SMALL) > room) {
        n = i >= 2u && h[i - 1u] == '.' && h[i - 2u] == '.' ? i - 2u : i;
        do
            n--;
        while (n && ((uint8_t)h[n] & 0xC0u) == 0x80u);
        h[n] = '.', h[n + 1u] = '.', h[n + 2u] = 0, i = n + 2u;
        if (n < 2u)
            break;
    }
    (void)VR(h);
}

/* the SDK's HOME overview with the rows translated (its own words too); the same layout, a description that does not
 * fit in the small letter */
static void lg_controls(const char *title, const char *const *rows, int n)
{
    static const char *const LG_GUIDE[] = {        /* (UX) a Launchkey's quick start.. */
        "SELECT", "the preset \xC2\xB7 lists: the rows", "ENTER", "STAGE: bank presets \xC2\xB7 else down (held: store)",
        "BANK", "the bank, from any screen", "PAGE", "the pages \xC2\xB7 lists: the tabs", "MENU", "back (held 3 s: SHOW / REH)",
        "K5-K8", "the four values on screen", "K3  K4", "the preset's volume \xC2\xB7 the drums' volume",
        "EDIT", "the preset, as SEL ENV LFO ARP FX \xC2\xB7 again: next page", "SEQ", "the drums \xC2\xB7 again: next page",
        "PLAY  REC", "play, stop \xC2\xB7 tap the tempo",
        "", "ANY BUTTON OR KNOB: START"};
    static const char *const LG_HELPK[] = {        /* ..and its help */
        "K1-K4", "master \xC2\xB7 select \xC2\xB7 preset volume \xC2\xB7 drums volume", "K5-K8", "the four values on screen",
        "BANK", "the bank, from any screen", "PAGE", "the pages \xC2\xB7 lists: the tabs",
        "EDIT", "the preset, as SEL ENV LFO ARP FX \xC2\xB7 again: next page", "SEQ", "the drums \xC2\xB7 again: next page",
        "GLO", "on the screen, or EDIT held + FX: the settings", "ENTER", "STAGE: bank presets \xC2\xB7 else down (held: store)",
        "MENU", "back (held 3 s: SHOW / REH)", "PLAY  REC  PADS", "play, stop \xC2\xB7 tap the tempo \xC2\xB7 what the pads do",
        "IN SHOW", "FX: PUNCH \xC2\xB7 ENV: DROP \xC2\xB7 ARP: LATCH"};
    int tw, i, nw = 0, per = 11, two, w, lk = lnp_i18n_ctl == 2u;
    if (lk)                                        /* (the title says which of the two the caller shows) */
        rows = lg_eq(title, "LIVEnPERF QUICK START") ? LG_GUIDE : LG_HELPK, n = 11;
    two = n > per, w = two ? 226 : 460;
    for (i = 0; lk && i < n; i++)
        if (!lg_eq(rows[2 * i], "IN SHOW"))
            (void)VR(rows[2 * i]);                 /* (ENTER, EDIT: printed on the label, not words) */
#ifndef LG_LOG
    if (!lg_lang && !lk) {
        vg_controls(title, rows, n);
        return;
    }
#endif
    lg_vibe = lnp_i18n_ctl == 1u;                  /* (an SMK-37: these are the VIBE's keys still) */
    vg_clear(0x0B1220);
    tw = lg_draw("CONTROLS", 10, 8, VG_MED, 0xFF6A1A, VG_LEFT);
    lg_draw(title, 22 + tw, 10, VG_SMALL, 0xE6EAF2, VG_LEFT);
    lg_draw(lk ? "HOME: back" : "HOME / \xE2\x86\xA9 back", 470, 10, VG_SMALL, 0x5B6577, VG_RIGHT);
    vg_rect(0, 31, VIBE_SCREEN_W, 1, 0xFF6A1A);
    for (i = 0; i < n && i < 2 * per; i++) {
        int k = lg_width(rows[2 * i], VG_SMALL);
        nw = k > nw ? k : nw;
    }
    nw += 14;
    nw = nw > w / 2 ? w / 2 : nw;
    for (i = 0; i < n && i < 2 * per; i++) {
        int x = 10 + i / per * 234, y = 40 + i % per * 25, f = VG_BOLD;
        if (lg_width(rows[2 * i + 1], f) > w - nw - 12)
            f = VG_SMALL;
        vg_round(x, y, w, 22, 3, 0x18223A);
        lg_draw(rows[2 * i], x + 7, y + 4, VG_SMALL, 0x8A93A6, VG_LEFT);
        lg_draw(rows[2 * i + 1], x + 7 + nw, y + 4, f, 0xE6EAF2, VG_LEFT);
    }
    lg_vibe = 0;
}

/* ---- the choice: kept in its own file (lang.cfg: the language's code), never in the flash image ---- */
static void lg_set(uint32_t l)
{
    l = l < LG_NLANG ? l : 0;
    lg_lang = (uint8_t)l;
    memset(lg_cache, 0, sizeof lg_cache);
    lg_dirty = 1;
}
static void lg_store(void)                         /* (when the page is left or the knob rests: a write, not a step) */
{
    if (lg_dirty)
        vibe_store_write("lang.cfg", LG_LANG[lg_lang].code, (int)str_len(LG_LANG[lg_lang].code));
    lg_dirty = 0;
}
static void lg_boot(void)                          /* vibe_on_init */
{
    char b[8];
    uint32_t i;
    int n = vibe_store_read("lang.cfg", b, (int)sizeof b - 1);
    b[n > 0 ? n : 0] = 0;
    for (i = 0; i < LG_NLANG; i++)
        if (lg_eq(b, LG_LANG[i].code))
            lg_lang = (uint8_t)i;
}
#define LG_BOOT() lg_boot()

#define vg_text lg_draw
#define vg_text_width lg_width
#define vg_controls lg_controls
#ifdef LG_LOG
#define vg_rect lg_rect
#define vg_round lg_round
#define vg_frame lg_frame
#endif
#endif
