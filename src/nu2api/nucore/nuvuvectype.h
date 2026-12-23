#pragma once

#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/nuvec4.h"

typedef struct VuVec VuVec;
#ifdef __cplusplus
static void VuVecSet(VuVec *output, f32 x, f32 y, f32 z, f32 w);
#endif

struct __declspec(align(16)) VuVec { // size 0x10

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
        VuVecSet(this, x, y, z, w);
    }

    VuVec(const VuVec *v);

    VuVec(const NUVEC4 &v);

    VuVec &operator=(const VuVec &other);
    f32 Length();
    void SetOrigin();
    void SetUnitX();
    void SetUnitY();
    void SetUnitZ();
    f32 &Component(i32 index);
    VuVec DividedBy(f32 value) const;
    f32 Dot(const VuVec &other) const;
    VuVec &operator+=(const VuVec &other);
    VuVec operator+(const VuVec &other) const;
    VuVec operator-(const VuVec &other) const;
    VuVec operator*(f32 scale) const;
#endif
};

#ifdef __cplusplus
static void VuVecSet(VuVec *output, f32 x, f32 y, f32 z, f32 w) {
    output->x = x;
    output->y = y;
    output->z = z;
    output->w = w;
}

#endif
