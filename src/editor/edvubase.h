#pragma once

/* The level editor's small helpers that come before VuVecSet. */

#include "nu2api/nucore/nuvuvec.h"

#ifdef __cplusplus
void EdTrace(...) {
}

void EdMessage(char const *, ...) {
}

/* Absolute value by clearing the sign bit. */
static inline f32 VuFabs(f32 value) {
    u32 bits = *(u32 *)&value & 0x7fffffff;
    return *(f32 *)&bits;
}

/* Signed difference of two 16-bit angles, in -0x8000..0x7fff. */
static inline i32 VuAngleDifference(i32 from, i32 to) {
    i32 difference = (from - to) & 0xffff;
    if (difference >= 0x8000) {
        difference -= 0x10000;
    }
    return difference;
}

static inline void VuVecCopy(VuVec &destination, const VuVec &source) {
    destination.x = source.x;
    destination.y = source.y;
    destination.z = source.z;
    destination.w = source.w;
}
#endif
