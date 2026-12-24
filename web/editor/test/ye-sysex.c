#include "yei_web.c"
static uint8_t sx_o[8192], sx_i[4096]; static uint32_t sx_on, sx_in;
static void ota_wire_send(const uint8_t *p, uint32_t n) { uint32_t i; for (i = 0; i < n && sx_on < sizeof sx_o; i++) sx_o[sx_on++] = p[i]; }
static int ota_frame_get(const uint8_t **p, uint32_t *n) { *p = sx_i + 1; *n = sx_in > 2u ? sx_in - 2u : 0u; return sx_in != 0u; }
static void ota_frame_done(void) {}
static uint32_t so_w, so_r;
#define SXQ 4096u
static void audio_silence(void) {}
static void fl_inval(uint32_t a, uint32_t n) { (void)a; (void)n; }
static int fl_erase4k(uint32_t a, uint32_t *t) { *t = 0; return st_erase(a); }
static int fl_write(uint32_t a, const void *p, uint32_t n) { return st_prog(a, p, n); }
#include "../../firmware/src/editor.c"
EXPORT(web_sysex_buf) uint8_t *web_sysex_buf(void) { return sx_i; }
EXPORT(web_sysex_out) uint8_t *web_sysex_out(void) { return sx_o; }
EXPORT(web_sysex) uint32_t web_sysex(uint32_t n) { sx_in = n; sx_on = 0; if (n >= 6u) ed_handle(sx_i + 1, n - 2u); sx_in = 0; return sx_on; }
