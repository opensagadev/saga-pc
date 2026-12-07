#pragma once

#include "nu2api/numath/nuvec.h"

// MATCH-EXCEPTION: VC8 omits compiland and namespace qualifiers from local COFF names; the map needs unit prefixes.
#ifndef SAGA_VUVEC_LOCAL
#define SAGA_VUVEC_LOCAL(name) name
#endif

typedef struct VuVec VuVec;
#ifdef __cplusplus
static void SAGA_VUVEC_LOCAL(VuVecSet)(VuVec *output, f32 x, f32 y, f32 z, f32 w);
#endif

struct VuVec { // size 0x10

    union { // size 0xc

        struct {   // size 0xc
            f32 x; // 0x0
            f32 y; // 0x4
            f32 z; // 0x8
        };

        NUVEC xyz;
    }; // 0x0

    f32 w; // 0xc
#ifdef __cplusplus
    VuVec() {
    }

    VuVec(f32 x, f32 y, f32 z, f32 w) {
        SAGA_VUVEC_LOCAL(VuVecSet)(this, x, y, z, w);
    }

    f32 Length();
    void SetOrigin();
    void SetUnitX();
    void SetUnitY();
    void SetUnitZ();
    f32 &Component(i32 index);
    VuVec DividedBy(f32 value) const;
    f32 Dot(const VuVec &other) const;
#endif
};

#ifdef __cplusplus
static void SAGA_VUVEC_LOCAL(VuVecSet)(VuVec *output, f32 x, f32 y, f32 z, f32 w) {
    output->x = x;
    output->y = y;
    output->z = z;
    output->w = w;
}

#endif
