#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus

/* Whether two textures carry the same content checksum. */
static inline i32 NuChecksumEqual(const u8 *a, const u8 *b) {
    for (i32 i = 0; i < 16; ++i) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}
#endif
