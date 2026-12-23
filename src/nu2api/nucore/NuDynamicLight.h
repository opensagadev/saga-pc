#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nucore/nuvuvectype.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/numath/numtx.h"

#ifdef __cplusplus
extern "C" {
#endif
    struct PC_SPECIAL_SHADOW_LIGHT *NuDynamicLightCreate(void);
    void NuDynamicLightAddRenderScene(NURNDRLIGHTRECORD *records, i32 index, i32 scene_id);
#ifdef __cplusplus
}
#endif
typedef struct NuDynamicLight NuDynamicLight;
typedef struct VuMtx VuMtx;

struct __declspec(align(16)) VuMtx { // size 0x40

    NUMTX matrix; // 0x00
#ifdef __cplusplus
    VuMtx() {
    }

    VuMtx(const NUMTX *other);

    VuMtx(const NUMTX &other) : matrix(other) {
    }

    VuMtx &Set(const NUMTX *other);
    VuMtx &operator=(const NUMTX &other);
    VuMtx &operator=(const VuMtx &other);
    void SetTranslation(const VuVec &translation);

    VuVec &GetRow(i32 row) {
        return reinterpret_cast<VuVec *>(&matrix)[row];
    }

    VuVec &operator[](i32 row) {
        return GetRow(row);
    }

    VuMtx operator*(const VuMtx &other) const;
    VuVec fun_005c1eb0(i32 column) const;
    void SetScale(const VuVec &scale);
#endif
};

#ifdef __cplusplus

inline void NUVEC4::SetXYZW(f32 new_x, f32 new_y, f32 new_z, f32 new_w) {
    x = new_x;
    y = new_y;
    z = new_z;
    w = new_w;
}

static void MtxLookAtD3D(NUMTX *view, NUVEC *eye, NUVEC *target, NUVEC *up) {
    NuMtxLookAtD3D(view, eye, target, up);
}

/* Unit-length copy of a direction, as a point (w = 1). */
static void Vec4NormaliseXYZ(NUVEC4 &destination, NUVEC4 &source) {
    NuVecNorm(&destination.xyz, &source.xyz);
    destination.w = 1.0f;
}

inline void PC_SPECIAL_SHADOW_LIGHT::LookAt(NUVEC *eye, NUVEC *target, NUVEC *up) {
    light_direction4.SetXYZW(target->x - eye->x, target->y - eye->y, target->z - eye->z, 0.0f);
    Vec4NormaliseXYZ(light_direction4, light_direction4);
    light_position.SetXYZW(eye->x, eye->y, eye->z, 1.0f);
    light_position.w = 1.0f;
    MtxLookAtD3D(&view, eye, target, up);
}

struct NuDynamicLight { // size 0x710
    void resetGeometry();
    NURNDRLIGHTRECORD render_sets[2]; // 0x000
    u8 unknown_700[0xc];              // 0x700
    i32 render_set_count;             // 0x70c
};

#endif
