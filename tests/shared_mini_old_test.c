/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The shared J-MINI (shared/engines/je_mini.c) as the J Edition builds it, JE_OLD_LAW 1: a second copy of it in LIVEnPERF's
 * host, under other names. The same samples as the J Edition 0.6.5's own source (4d823bf6, tests/shared_mini_ref.c): 72
 * voices without the mark, with it, and with it turned under the note. Exit status: the voices that differ, any: 1 */
#define main hostsim_main
#include "hostsim.c"
#undef main
#undef JE_OLD_LAW
#define JE_OLD_LAW 1
#define mini_note_on old_mini_note_on
#define mini_contour old_mini_contour
#define mini_track old_mini_track
#define mini_saw old_mini_saw
#define mini_wave old_mini_wave
#define mini_part old_mini_part
#define mini_render old_mini_render
#define LADDER_IV old_LADDER_IV
#define MINI_IV3 old_MINI_IV3
#define N_LADDER_WAVE old_N_LADDER_WAVE
#define N_LADDER_WAV2 old_N_LADDER_WAV2
#define ladder_shape old_ladder_shape
#define ladder_osc old_ladder_osc
#define lad_gk old_lad_gk
#define lad_tpt old_lad_tpt
#define lad4 old_lad4
#undef MINI_O3
#undef MINI_PW
#undef MINI_TRK
#undef MINI_FATK
#undef MINI_FDEC
#undef MINI_FSUS
#undef MINI_NEW
#undef MINI_O3_V
#undef MINI_TRK_V
#undef MINI_WAS
#undef MINI_ACCENT
#define MINI_O3 P_X0
#define MINI_PW P_X1
#define MINI_TRK P_X2
#define MINI_LAW P_X3
#define MINI_FATK P_X8
#define MINI_FDEC P_X9
#define MINI_FSUS P_X10
#include "../shared/engines/je_mini.c"
#define SETO3(p, x) ((p)[MINI_O3] = (int16_t)((x) + 1 > 0 ? (x) + 1 : 0))
#define SETTRK(p, x) ((p)[MINI_TRK] = (int16_t)((x) + 1 > 0 ? (x) + 1 : 0))
#define SETLAW(p, x) ((p)[MINI_LAW] = (int16_t)(x))
#define DRIVE_ON mini_note_on
#define DRIVE_RENDER ladder_render
#include "shared_mini_drive.h"
/* (2.7) made again with the new glide of a cutoff knob, as shared_mini_test.c's */
static const uint32_t REF[3][NCASE] = {
    {   /* law 0 */
    0x62e2041fu, 0x01812ebbu, 0x2d1617edu, 0xc2dc7d2bu, 0xedc08b91u, 0xcfb2e193u,
    0xe34048e3u, 0x17501559u, 0xc43ff905u, 0x1e9c6699u, 0x16a1e02du, 0x312a0317u,
    0x1e3b19d7u, 0x55e43b33u, 0x8aa389bfu, 0x968a857du, 0x18286395u, 0x6fd9b9b5u,
    0xefb63f6du, 0xcf03ce83u, 0x6f9f2d67u, 0x57d34995u, 0xcce7843fu, 0x7d14399fu,
    0x83e760c5u, 0x1958a48du, 0xbb8fca6du, 0x42fa60f5u, 0x03ba8023u, 0x2b642dafu,
    0xa1333953u, 0xde859d91u, 0xff114ba3u, 0x43c53f43u, 0x6fd0f14fu, 0x05da2f39u,
    0x980ba2efu, 0x24fd1161u, 0x41bed7a5u, 0x94ea10d5u, 0x3efeaf01u, 0x898acbf5u,
    0x36ae7f41u, 0xbcffc301u, 0x66d0ad4bu, 0x53a179f1u, 0xc85d178fu, 0x6028c17bu,
    0x2cbedbd5u, 0x57b15aebu, 0x8b5c8b49u, 0x69aec98du, 0xfd779a0fu, 0x2c5204afu,
    0x054483bbu, 0x4752e245u, 0x6540a2d1u, 0xd49033d3u, 0x77df3eefu, 0xf1cd6cadu,
    0xd59b3e95u, 0x4519386bu, 0x5cf59c39u, 0x01b7af91u, 0x2dd870b9u, 0x2b3e0b27u,
    0xf19a3fb5u, 0x9451defbu, 0xa153325du, 0x7039379bu, 0x27d7468fu, 0xd578d50fu,
    },
    {   /* law 1 */
    0x6c0da8b9u, 0x8e50bd15u, 0xdc9e98afu, 0x0ccb1415u, 0xb9b8c39fu, 0x6487448du,
    0x57548ec7u, 0xec757413u, 0xcda0fda5u, 0x38803e4fu, 0xc66adb69u, 0xce7edea5u,
    0xa9aa9f2du, 0xb10fcbd5u, 0xf7cccb39u, 0xbf3ddadfu, 0xc38fcafdu, 0xa6302265u,
    0x9571a549u, 0x5eb953e3u, 0x5620b81fu, 0x964bd597u, 0x0ef50091u, 0x53ee0cebu,
    0xb9f70f59u, 0xbaa63dafu, 0xc816ef2fu, 0x87aac5d9u, 0x430aa7b9u, 0x4229664bu,
    0xa45af3d9u, 0x1181dac5u, 0x53eec327u, 0x1ee53c5bu, 0xde933891u, 0xee248e91u,
    0xd62946f3u, 0xac13ec51u, 0xe22ff769u, 0xf7fe1873u, 0x1ea4d6d9u, 0x37181c03u,
    0x5b5343f5u, 0x0b3c4761u, 0x4578fbe3u, 0x8a6341bdu, 0x31786187u, 0xb9b93067u,
    0x118bb9b7u, 0xa8d12b45u, 0x0de94053u, 0x3d7daba1u, 0xd90380d9u, 0xcc748545u,
    0x09556e7du, 0xfe7bd875u, 0x25b4e015u, 0x2b27f87fu, 0x6b584a3bu, 0x5f0c2cdbu,
    0xc238fc99u, 0x7de7b14du, 0x4ad4a6f5u, 0x1449c3adu, 0x245e58ddu, 0x5403adc7u,
    0x333c6bc3u, 0x7f163df3u, 0x3a7b7f2bu, 0x49b6b335u, 0x0ef6b1efu, 0xf3ffc331u,
    },
    {   /* law 2 */
    0xba27f727u, 0xe765745fu, 0x1ed389adu, 0x5fc4e569u, 0x1a5a703bu, 0x7b8e8ec1u,
    0x895f9435u, 0x079d39dfu, 0x49ce0429u, 0x64c78715u, 0xbe01ae35u, 0x0c0fc4bdu,
    0x346791d9u, 0x6dd3abddu, 0xf731be03u, 0x75a3f44bu, 0xa343c80du, 0x401da8cfu,
    0x50dc068fu, 0x9cb7f245u, 0x8d743d61u, 0xb07fcc67u, 0x01bf936fu, 0x956f8ad3u,
    0xe8d5743bu, 0x988460d3u, 0x7bc4b305u, 0x4b727ad5u, 0xd68040cbu, 0xce33034du,
    0x0c0c7f1bu, 0x26308cf1u, 0xf64d746bu, 0x62e7ec3bu, 0x5aaf46bbu, 0xacf666bbu,
    0x1d4e1fb3u, 0x5e85dbe3u, 0x8ca5932du, 0x5bc1ed4fu, 0x9e7360e9u, 0x687d5e83u,
    0xeb3c24e9u, 0x3e27b5b5u, 0x55be953fu, 0x70fec07du, 0x14da0a7fu, 0x41f60c6bu,
    0x85d524adu, 0xff482e8fu, 0x8268f507u, 0xdab96b79u, 0x1a533a91u, 0x280c85b1u,
    0x60fcbcefu, 0x0ceff361u, 0x1fbe862du, 0x2a17afcfu, 0x859c1cf1u, 0x8b9feaf3u,
    0x1e2d6b6fu, 0x3d41c057u, 0xaadf11f7u, 0xda3eb973u, 0xc5ce5a6fu, 0x7c55b6afu,
    0xc593004bu, 0xd7b124d5u, 0x15785467u, 0x0f709161u, 0x65d4c02fu, 0x82f4b053u,
    },
};
int main(void)
{
    static const char *const N[3] = {"before 0.6.4", "0.6.4's law", "the mark turned under the note"};
    uint32_t law, k, bad, all = 0;
    for (law = 0; law < 3u; law++) {
        for (k = 0, bad = 0; k < NCASE; k++)
            bad += voice_hash(k, law) != REF[law][k];
        printf("shared_mini_old: %s: %u of %u voices differ %s\n", N[law], (unsigned)bad, NCASE, bad ? "FAIL" : "ok");
        all += bad;
    }
    return all != 0;
}
