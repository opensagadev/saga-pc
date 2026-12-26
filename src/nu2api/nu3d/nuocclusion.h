#pragma once

#include "nu2api/nucore/common.h"
#include "nu2api/nucore/nuvuvec.h"

#ifdef __cplusplus
/* A guess: the class itself is unknown. The original's order shows that a header has an inline constructor over an array
 * of vectors, because the compiler then writes its array constructor helper into pcbatman.cpp and Transporter.cpp ahead
 * of the first function that could need it. Nothing calls the constructor. */
struct OccluderQuad { // size 0x40

    OccluderQuad() {
    }

    VuVec vertices[4]; // 0x00
};
#endif

#ifdef __cplusplus
extern "C" {
#endif
    i32 NuOcclusionManagerIsEnabled(void);
    void NuOcclusionManagerInit(u32, VARIPTR *, VARIPTR);
    void NuOcclusionManagerBeginFrame(void);
#ifdef __cplusplus
}
#endif

#define OCCLUDER_PRIM_POSITION(source)                                                                                                     \
    do {                                                                                                                                   \
        f32 position_x = (source).x;                                                                                                       \
        f32 position_y = (source).y;                                                                                                       \
        f32 position_z = (source).z;                                                                                                       \
        NuPrimStreamBufferPointer->vertex_ptr->x = position_x;                                                                             \
        NuPrimStreamBufferPointer->vertex_ptr->y = position_y;                                                                             \
        NuPrimStreamBufferPointer->vertex_ptr->z = position_z;                                                                             \
        NuPrimStreamBufferPointer->addr += sizeof(NULGTVERTEX);                                                                            \
        ++NuPrimVertexCount;                                                                                                               \
    } while (0)
