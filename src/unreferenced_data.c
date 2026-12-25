// Storage the original executable holds but no recovered code or data refers to: no mapped function reads it and no
// mapped table points into it. Without a reader there is nothing to tell its type, name or owning unit,
// so each range is defined here once, under its original address, with the original bytes, so that the
// mapped and reproduced data numbers cover it. Give a range its real name, type and unit as soon as
// something that uses it is recovered. tools/unmapped.py lists what is still unmapped.
#include "nu2api/nucore/common.h"

// Read-only data (.rdata).

const i32 dat_007514a0[8] = {5, 8, 14, 4, 12, 32, 139, 4};
const char dat_0075e938[2] = "\n";
const i32 dat_0075e95c = 10;
const f32 dat_0075f318 = 1.0f;
const i32 dat_007614cc = 10;
const i32 dat_00761514 = 10;
const i32 dat_00761560 = 10;
const char dat_00761580[2] = "\n";
const char dat_00761590[2] = "\n";
const char dat_007615ac[2] = "\n";
const char dat_007615e4[2] = "\n";
const char dat_00763fa4[2] = "\n";
const char dat_00764120[2] = "\n";
const i32 dat_007656dc[4] = {48, 16, 16, 64};
const i32 dat_00765844 = 0x200;
const i32 dat_0076b17c = 10;
const i32 dat_0076b1b0 = 10;
const i32 dat_0076b6d4 = 0;
const i32 dat_0076d1f8[4] = {16, 128, 128, 48};
const i32 dat_0076f6bc = 0;
const i32 dat_0076f73c = 0;
const i32 dat_00776d44 = 10;
const i32 dat_00776f18 = 0;
const i32 dat_00777030 = 0;
const u32 dat_007e92a0[11] = {0x00001021, 0x08040201, 0x00000010, 0x0000012c, 0x000000fa, 0x00000008,
                              0x00003000, 0x00004000, 0x00005000, 0x00028000, 0x00032000};
const char dat_007e97ac[4] = "o,\x92";
const i32 dat_007ea3b8 = 10;
const char dat_007ea3f0[2] = "\n";

// Initialised data (.data).

char dat_007ef008[2] = "d";
const char *dat_007ef014 = "stuff\\pc_bits.gsc";
f32 dat_007f114c[3] = {3.0f, 1.75f, 0.0f};
i32 dat_007f2370 = -1;
i32 dat_007f3a3c = 1;
i32 dat_007f6458[46] = {0};
i32 dat_007f67e4[15] = {0};
f32 dat_007f9148 = 1.0f;
i32 dat_007f914c = -1;
const char *dat_007fa290 = "bad allocation";
i32 dat_007fabfc[2] = {35, -1};
u32 dat_007fac28[8] = {0x01872a38, 0xc18f0933, 0x3f092173, 0x77e3afbc, 0x76191a02, 0xc9d9e45f, 0x6a95b2bb, 0x47f003c6};
const char *dat_007facc8 = "PickupCoinB";
char dat_007fc15c[3] = "03";
char dat_007fff44[2] = "@";
const char *dat_00800480 = "PC";
char dat_008015a8[2] = "7";
f32 dat_00802018[4] = {0.25f, 0.75f, 0.375f, 1.0f};
i32 dat_00802034 = 1;
i32 dat_008022a8[6] = {4, 1, 0x200, 8, 2, 0x400};
char dat_008033b4[4] = "sgb";
char dat_008033b8[3] = "hm";
char dat_008033bc[8] = "sgbhmrp";
f32 dat_00803648 = 1.0f;
i32 dat_00803808 = -1;
u8 dat_00803a74[4] = {0x01, 0x00, 0x00, 0x00};
char dat_00803a78[8] = "default";
u8 dat_00803a80[4] = {0x00, 0x00, 0x00, 0x00};
u8 dat_00803a84[124] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x43, 0x00, 0x00, 0x00, 0x00};
f32 dat_00805024[3] = {-0.5f, -0.5f, 0.5f};
f32 dat_008065ac[3] = {0.5f, 0.5f, 0.5f};
f32 dat_00806600[12] = {1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
f32 dat_00806640[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
i32 dat_00806ad4[10] = {0, 0, 0, -1, -1, -1, 0, 0, 0, 0};
f32 dat_00806afc = 1.0f;
u32 dat_00806b00[4] = {0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff};
const char *dat_0080e184 = "bad allocation";
char dat_00810350[2] = "\n";
char dat_00810354[2] = "\n";
i32 dat_008264d0[20] = {51, 50, 58, 60, 59, 0, 1, 0, 7, 9, 8, 0, 10, 11, 12, 13, 14, 0, 0, 0};
const i32 *dat_008282b0 = &dat_00777030;
f32 dat_008282b8[4] = {0.0f, 0.0f, 0.01f, 0.1f};
i32 dat_008282c8[3] = {-1, 0, 0};
f32 dat_008282d4[4] = {640.0f, 0.0f, 0.01f, 0.1f};
i32 dat_008282e4 = -1;
f32 dat_008282e8[6] = {1.0f, 0.0f, 0.0f, 480.0f, 0.01f, 0.1f};
i32 dat_00828300[2] = {-1, 0};
f32 dat_00828308[5] = {1.0f, 640.0f, 480.0f, 0.01f, 0.1f};
i32 dat_0082831c = -1;
f32 dat_00828320[2] = {1.0f, 1.0f};

// Zero-initialised storage (.bss).

u32 dat_0082d690[4] = {0xf453a813, 0x97e22ad2, 0x81f64b85, 0x0963ae07};
i32 dat_00854708[7] = {0};
i32 dat_00855e08[2] = {0};
i32 dat_00855ea0 = 0;
i32 dat_00855f98 = 0;
i32 dat_00856c08[2] = {0};
u8 dat_00856c18[0x10] = {0};
i32 dat_00879388 = 0;
u8 dat_0087a628[0x20] = {0};
i32 dat_0087b588 = 0;
i32 dat_0087b5b4[3] = {0};
i32 dat_008805a0 = 0;
i32 dat_00950718 = 0;
i32 dat_00950f8c[2] = {0};
u8 dat_00951a18[0x158] = {0};
i32 dat_00951b84[2] = {0};
i32 dat_00955fe8[2] = {0};
i32 dat_0095de70[7] = {0};
u8 dat_0095e198[0x38] = {0};
u8 dat_0095e668[0x28] = {0};
i32 dat_0097383c[3] = {0};
u8 dat_00973fcc[0x18] = {0};
i32 dat_0097bb50 = 0;
i32 dat_0280d820 = 0;
i32 dat_02854ce0[3] = {0};
i32 dat_028fec00[9] = {0};
i32 dat_02913100 = 0;
u8 dat_02913144[0x2c] = {0};
i32 dat_0291324c = 0;
i32 dat_02913a44[2] = {0};
i32 dat_02973a24 = 0;
i32 dat_02974cc8 = 0;
u8 dat_029759fc[0x1c] = {0};
u8 dat_02975ab8[0x188] = {0};
i32 dat_02975c70 = 0;
u8 dat_02975f18[0x80] = {0};
u8 dat_02976018[0x80] = {0};
i32 dat_0297ad6c[2] = {0};
i32 dat_0297ad78[3] = {0};
i32 dat_0297ad98[2] = {0};
i32 dat_0297bebc = 0;
u8 dat_0297dbcc[0x14] = {0};
i32 dat_029838f8[2] = {0};
u8 dat_029892e4[0x5c] = {0};
u8 dat_0298957c[0x24] = {0};
u8 dat_029896a4[0x2fc] = {0};
i32 dat_029a99d4[3] = {0};
