#pragma once

#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nu3d/nuprimcs.h"
#include "nu2api/nustencilshadows_PC.h"

/* The inline part of the original's nuprim.h: a compiland keeps its own copy of the ones it uses, in this order. */
#ifdef __cplusplus

/* Empty in the release build. */
static inline void NuPrimCheckVertex(void) {
}

static inline void NuPrimSetColour(i32 colour) {
    if (NuPrimNeedsOverbrightening != 0) {
        NuPrimStreamBufferPointer->vertex_ptr->colour =
            ((colour & 0xff) << 16) + ((colour >> 16) & 0xff) + (colour & 0xff00) + (colour & 0xff000000);
    } else {
        NuPrimStreamBufferPointer->vertex_ptr->colour =
            ((colour & 0xfe) << 15) + ((colour >> 1) & 0x7f00) + ((colour >> 17) & 0x7f) + (colour & 0xff000000);
    }
}

static inline void NuPrimSetVertexUV(f32 u, f32 v) {
    NULGTVERTEX *vertex = NuPrimStreamBufferPointer->vertex_ptr;
    NuPrimCheckVertex();
    vertex->u = u;
    vertex->v = v;
}

/* Writes the position of the current vertex and moves on to the next one. */
static inline void NuPrimAddVertexXYZ(f32 x, f32 y, f32 z) {
    NuPrimStreamBufferPointer->vertex_ptr->x = x;
    NuPrimStreamBufferPointer->vertex_ptr->y = y;
    NuPrimStreamBufferPointer->vertex_ptr->z = z;
    NuPrimStreamBufferPointer->void_ptr = NuPrimStreamBufferPointer->vertex_ptr + 1;
    ++NuPrimVertexCount;
}

/* The coordinate system stack. */
static inline void NuPrimPushCoordinateSystem(i32 system) {
    ++NuPrimCSPos;
    NuPrimSetCoordinateSystem(system);
}

static inline void NuPrimPopCoordinateSystem(void) {
    --NuPrimCSPos;
    NuPrimSetCoordinateSystem(NuPrimCoordSystemStack[NuPrimCSPos]);
}
#endif
