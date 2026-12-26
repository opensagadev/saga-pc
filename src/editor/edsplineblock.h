#pragma once

/* The point storage of the editor splines. */

#include "editor/edcommon.h"
#include "nu2api/nucore/nucore_includes.h"

#ifdef __cplusplus
/* A block of generated spline points. */
class SplinePointBlock : public CSListLink<SplinePointBlock> { // size 0x18
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);
    SplinePointBlock();
    SplinePointBlock(i32 requested_capacity);
    void Draw();

    virtual ~SplinePointBlock();
    i32 capacity;    // 0x0c
    i32 point_count; // 0x10
    VuVec *points;   // 0x14
};
#endif
