#pragma once

#include "nu2api/nucore/nuvuvectype.h"

#ifdef __cplusplus
/* Every compiland has its own copy of this setter, behind its copies of the small float, angle and matrix helpers:
 * a unit puts the macro after the helpers that it defines itself. */
#define SAGA_DEFINE_VUVEC_SET()                                                                                                            \
    static void VuVecSet(VuVec *output, f32 x, f32 y, f32 z, f32 w) {                                                                      \
        output->x = x;                                                                                                                     \
        output->y = y;                                                                                                                     \
        output->z = z;                                                                                                                     \
        output->w = w;                                                                                                                     \
    }                                                                                                                                      \
                                                                                                                                           \
    inline VuVec::VuVec(f32 x, f32 y, f32 z, f32 w) {                                                                                      \
        VuVecSet(this, x, y, z, w);                                                                                                        \
    }

// Instantiate the shared constants only in a compiland that owns a native copy.
#define SAGA_DEFINE_VUVEC_CONSTANTS()                                                                                                      \
    __declspec(align(16)) static const VuVec VuVec_X(1, 0, 0, 1);                                                                          \
    __declspec(align(16)) static const VuVec VuVec_Y(0, 1, 0, 1);                                                                          \
    __declspec(align(16)) static const VuVec VuVec_Z(0, 0, 1, 1);                                                                          \
    __declspec(align(16)) static const VuVec VuVec_Up(0, 1, 0, 1);                                                                         \
    __declspec(align(16)) static const VuVec VuVec_Down(0, -1, 0, 1);                                                                      \
    __declspec(align(16)) static const VuVec VuVec_Zero(0, 0, 0, 1);
#endif
