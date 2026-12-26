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
    i32 converted;
    if (NuPrimNeedsOverbrightening != 0) {
        converted = ((colour & 0xff) << 16) + ((colour >> 16) & 0xff) + (colour & 0xff00) + (colour & 0xff000000);
    } else {
        converted = ((colour & 0xfe) << 15) + ((colour >> 1) & 0x7f00) + ((colour >> 17) & 0x7f) + (colour & 0xff000000);
    }
    NuPrimStreamBufferPointer->vertex_ptr->colour = converted;
}

static inline void NuPrimSetVertexUV(f32 u, f32 v) {
    NULGTVERTEX *vertex = NuPrimStreamBufferPointer->vertex_ptr;
    NuPrimCheckVertex();
    vertex->u = u;
    vertex->v = v;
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
