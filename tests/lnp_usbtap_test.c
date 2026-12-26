/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: the USB audio's copy of a block (fx.c fx_tap: usb.c uac_tap) at the end of post_out, on whichever core has
 * it. What a computer records is every block once, in order, bit for bit what mix_block gives (the master, or USB AUDIO =
 * FULL's), and taken before mix_block returns; nothing with no recording. CORES=2 CHAOS=n: on a thread, slow and erratic;
 * CPU1_POST=2: by turns; CPU1_TIMEOUT_AT=n: a lost job, its block copied here, once */
#define SPLIT_LIB
#include "mix_split_test.c"
static int32_t got[2u * CTL];
static uint32_t taps;
static void tap(const int32_t *o, uint32_t n) { memcpy(got, o, 8u * n); taps++; }
int main(void)
{
    uint32_t s, full, b, bad = 0, many = 0, loud = 0, off = 0;
    static int32_t o[2u * CTL];
    cpu1_host_mode();
    for (full = 0; full < 2u; full++)
        for (s = 0; s < NSCENE; s++) {
            scene_setup(s);
            fx_tap = 0, usb_full_now = 0;
            mix_block(o, CTL);                          /* (a block due from here on) */
            for (b = 0; b < BLOCKS; b++) {
                if (b % 8u == 0)                        /* (a half: audio.c) */
                    fx_tap = b / 200u % 4u == 3u ? 0 : tap, usb_full_now = fx_tap && full;
                scene_block(s, b);
                punch.req = (int8_t)(b % 60u < 30u ? b / 60u % (PX_FADE + 1u) : -1);
                taps = 0;
                mix_block(o, CTL);
                if (!fx_tap) { off += taps; continue; }
                many += taps != 1u;
                bad += memcmp(got, full ? usb_out : o, sizeof o) != 0;
                loud += got[9] != 0;
            }
        }
    printf("usb tap: %u blocks not what was heard, %u not once, %u with no recording; %u with sound\n", bad, many, off, loud);
    printf("the USB audio's copy after the master: %s\n", bad || many || off || loud < 1000u ? "FAIL" : "PASS");
    return bad || many || off || loud < 1000u;
}
