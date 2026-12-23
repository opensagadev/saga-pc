#pragma once

#include "nu2api/nucore/common.h"

typedef struct CHARACTER_CONTEXT_INFO_s { // size 0x10
    const char *name;                     // 0x0
    i32 action;                           // 0x4

    union { // size 0x8
        u64 flags;

        struct {                          // size 0x8
            u64 : 15;                     // 0x8:0
            u64 cannot_be_targeted : 1;   // 0x8:15
            u64 : 10;                     // 0x8:16
            u64 always_invulnerable : 1;  // 0x8:26
            u64 variant_invulnerable : 1; // 0x8:27
            u64 : 36;                     // 0x8:28
        };
    }; // 0x8
} CHARACTER_CONTEXT_INFO;

#ifdef __cplusplus
extern "C" {
#endif
    extern CHARACTER_CONTEXT_INFO *CInfo;
#ifdef __cplusplus
}
#endif
