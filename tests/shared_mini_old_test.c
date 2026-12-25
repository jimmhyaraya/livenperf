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
static const uint32_t REF[3][NCASE] = {
    {   /* law 0 */
    0x51efaa9fu, 0x8901ba87u, 0x2a67afb3u, 0x2fdb52ebu, 0xfd78d801u, 0xaef6a789u,
    0x4c6b9cafu, 0xa2ed27edu, 0x05f1b877u, 0xac556f27u, 0x4ea6d7c1u, 0xe175094bu,
    0x4f749b0du, 0xa95e3c8bu, 0x6f2b455du, 0x6a517b27u, 0xb7968407u, 0x657fd1b9u,
    0xf4256651u, 0x324cc729u, 0x82e12465u, 0x1c40a4d5u, 0x023e59edu, 0xf06da9abu,
    0x83e760c5u, 0xff68f6a9u, 0x8ea5e4d3u, 0x315e7055u, 0x7cbeb64fu, 0xa7152f9du,
    0x3329016bu, 0xde859d91u, 0xff114ba3u, 0x11c7ecd5u, 0x1aa1fbe9u, 0x409cfb83u,
    0xdf5c56cfu, 0xf9e3cae3u, 0xd1ca85d7u, 0xca8d0f49u, 0x547734e7u, 0x5a6ef6bdu,
    0xeecc35efu, 0x3096d415u, 0x7baca187u, 0xf2bc62fdu, 0xd9a4a055u, 0x2dde7405u,
    0x2c848ec5u, 0xcbf6f429u, 0x1db1fb7du, 0x0bfa5af5u, 0x6d4e3c31u, 0x7b300759u,
    0x13f05a65u, 0x0aab4cefu, 0x69d47095u, 0x6df7e62fu, 0x77df3eefu, 0x11de12b3u,
    0x29608579u, 0x7f343da9u, 0x6d5ce58bu, 0xb11747b1u, 0x124748c3u, 0x96f8ac2bu,
    0xf19a3fb5u, 0xf5b3f52fu, 0x6b0020b9u, 0xd5d040a5u, 0xfd207585u, 0xfefcd5f5u,
    },
    {   /* law 1 */
    0x89fdff41u, 0xf0048d55u, 0x600b546du, 0xae7736d7u, 0x722fb1dfu, 0xec5b446bu,
    0xa1c41cf9u, 0xa3e9802bu, 0xb05245c3u, 0x84411ab5u, 0x760c8c13u, 0xefade8efu,
    0x42c27d8fu, 0xf76ae7d7u, 0xd9f2528du, 0x327eac49u, 0x4cba6ba9u, 0x4c74abd3u,
    0x56adfe37u, 0x5eb953e3u, 0xb616016du, 0x88ed3ee7u, 0x881f2e37u, 0xa81ff885u,
    0xb9f70f59u, 0x1cdd2375u, 0xd4b0b159u, 0xf2180d15u, 0x40fc0783u, 0x08997eadu,
    0xcebb4953u, 0x48114eebu, 0x53eec327u, 0x076e9b0fu, 0x3f12c4dfu, 0xb6aaadc5u,
    0xd0b48057u, 0x548b7943u, 0x9e4d5fcdu, 0x02c1e81fu, 0x90f691b7u, 0x0a9aa9edu,
    0xe3527323u, 0xc73f796bu, 0x9629720du, 0xd34f23d3u, 0x695b9fadu, 0x1ae7284bu,
    0x993d97a3u, 0x47089865u, 0x9bc3fb41u, 0xe95d5dbdu, 0x7b39c9bdu, 0xa6c48053u,
    0x86d612cfu, 0x0480f229u, 0xbe22532du, 0x5606c531u, 0x6b584a3bu, 0x668a5563u,
    0x77b8097bu, 0x9ed2c883u, 0x03422f9fu, 0xffbbb9c1u, 0x5f011cdbu, 0x80dcc60fu,
    0x333c6bc3u, 0x70d9ed7fu, 0xd41e3e49u, 0xd2bd0535u, 0x0d68d3dbu, 0x61ac1159u,
    },
    {   /* law 2 */
    0xb6bb8d07u, 0xb6e6f1e7u, 0x30ceaf03u, 0x9809d58du, 0x78e16f07u, 0x8e4eefc3u,
    0x427a5ad3u, 0x01b9921bu, 0x943d0eadu, 0x83611727u, 0x24afb783u, 0x34e82009u,
    0x91c9f797u, 0x9ec91cd1u, 0xdea8df2fu, 0x92d409ebu, 0xed7950fbu, 0xe7fc850du,
    0x1d57cd53u, 0x19951d31u, 0x96147343u, 0xdb637857u, 0x0727a969u, 0x871bf3cdu,
    0xe8d5743bu, 0x8e64a74bu, 0xdf4297cbu, 0x378a0539u, 0x2f5f7453u, 0x01f7dbe3u,
    0x229b7bf7u, 0x1f5de005u, 0xf64d746bu, 0xb743df91u, 0xc1dc5dd5u, 0xbb4d3f49u,
    0x430ffb77u, 0x44d6795bu, 0xa58a5af1u, 0xc2b909f7u, 0xca368f7bu, 0x69bb431fu,
    0x6e46def1u, 0xb71158f1u, 0x87e878ffu, 0x8e5b3e1fu, 0x083d718du, 0x65ce50afu,
    0xf9f38b29u, 0x9e2f8337u, 0xafc4d0e1u, 0x2ec7c279u, 0xdce3dafbu, 0x5ccc6c3bu,
    0xe5d1282fu, 0xa40eaab9u, 0x66906df1u, 0xe08d1c19u, 0x859c1cf1u, 0x91c4b7efu,
    0x34ac92a3u, 0x4db5ee23u, 0x6bddd533u, 0xbab422efu, 0xf1ef0c65u, 0x1d4c1753u,
    0xc593004bu, 0x09022db7u, 0x6ad7f3b1u, 0x95d566afu, 0xcaebda93u, 0x79941bd9u,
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
