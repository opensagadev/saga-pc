#pragma once

/* The level editor's VuVec and VuMtx helpers. */

#include "editor/edcommon.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nucore/NuDynamicLight.h"
#include "nu2api/numath/nuvumath.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/nustencilshadows_PC.h"

#ifdef __cplusplus
// NOLINTNEXTLINE(misc-definitions-in-headers): one file includes this, and the original has one copy
extern "C" void fun_006b8500(void) {
}

extern "C" {
    static void EdDrawSetVertexColour(i32 colour) {
        i32 converted;
        if (NuPrimNeedsOverbrightening != 0) {
            converted = ((colour >> 16) & 0xff) + ((colour & 0xff) << 16) + (colour & 0xff00) + (colour & 0xff000000u);
        } else {
            converted = ((colour >> 1) & 0x7f00) + ((colour & 0xfe) << 15) + ((colour >> 17) & 0x7f) + (colour & 0xff000000u);
        }
        NuPrimStreamBufferPointer->vertex_ptr->colour = converted;
    }
}

extern "C" {
    /* Appends a vertex position and moves the stream to the next vertex. */
    static inline void EdDrawAddXYZ(f32 x, f32 y, f32 z) {
        NuPrimStreamBufferPointer->vertex_ptr->x = x;
        NuPrimStreamBufferPointer->vertex_ptr->y = y;
        NuPrimStreamBufferPointer->vertex_ptr->z = z;
        NuPrimStreamBufferPointer->addr += sizeof(NULGTVERTEX);
        NuPrimVertexCount++;
    }
}
#endif
