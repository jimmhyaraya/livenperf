/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7.2: the boot screen of a build whose flash is full (tools/build.py: FELUCCA_LOGO_TEXT=1): the wordmark as
 * text and no picture in it, so that the build gets the picture's bytes back. */
#define LEN_MAIN len_main
#include "len_test.c"
static int splash_lit(int y0, int y1)
{
    int x, y, n = 0;
    for (y = y0; y < y1; y++)
        for (x = 0; x < 240; x++)
            n += screen[y * 240 + x] != 0;
    return n;
}
int main(int ac, char **av)
{
    int i, bad = 0;
    for (i = 0; i < 240 * 240; i++)
        screen[i] = 0xFFFF;
    sloop_splash();
    bad |= splash_lit(0, 80) != 0 || splash_lit(120, 187) != 0;          /* nothing left of what was there */
    bad |= splash_lit(80, 120) < 300;                                    /* the name */
    bad |= splash_lit(187, 240) < 200;                                   /* who made it, the version */
    if (ac > 1) {
        FILE *f = fopen(av[1], "wb");
        fprintf(f, "P6 240 240 255\n");
        for (i = 0; i < 240 * 240; i++) {
            unsigned v = (screen[i] >> 8 | screen[i] << 8) & 0xFFFFu;
            fputc((v >> 11) << 3, f), fputc((v >> 5 & 63) << 2, f), fputc((v & 31) << 3, f);
        }
        fclose(f);
    }
    printf("splash as text: %s\n", bad ? "FAILED" : "ok");
    return bad;
}
