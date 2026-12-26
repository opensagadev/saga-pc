#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/numath/nuinline.h"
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
    VuMtx();

    NUMTX *GetMtx();

    VuMtx(const NUMTX *other);

    VuMtx(const NUMTX &other);

    VuMtx &Set(const NUMTX *other);
    VuMtx &operator=(const NUMTX &other);
    VuMtx &operator=(const VuMtx &other);
    void SetTranslation(const VuVec &translation);

    VuVec &GetRow(i32 row) {
        return reinterpret_cast<VuVec *>(&matrix)[row];
    }

    VuVec &operator[](i32 row);

    VuMtx operator*(const VuMtx &other) const;
    VuVec GetColumn(i32 column) const;
    void SetScale(const VuVec &scale);
#endif
};

#ifdef __cplusplus

inline void VuVec::SetXYZW(f32 new_x, f32 new_y, f32 new_z, f32 new_w) {
    x = new_x;
    y = new_y;
    z = new_z;
    w = new_w;
}

inline void VuVec::NormaliseXYZ() {
    NuVec4NormaliseXYZ(*this, *this);
    w = 1.0f;
}

inline VuVec &VuVec::SetPoint(const NUVEC &v) {
    f32 new_y = v.y;
    f32 new_z = v.z;
    x = v.x;
    y = new_y;
    z = new_z;
    w = 1.0f;
    return *this;
}

inline void PC_SPECIAL_SHADOW_LIGHT::LookAt(NUVEC *eye, NUVEC *target, NUVEC *up) {
    light_direction4.SetXYZW(target->x - eye->x, target->y - eye->y, target->z - eye->z, 0.0f);
    light_direction4.NormaliseXYZ();
    light_position.SetPoint(*eye);
    light_position.w = 1.0f;
    NuMtxLookAtD3DInline(&view, eye, target, up);
}

struct NuDynamicLight { // size 0x710
    void resetGeometry();
    NURNDRLIGHTRECORD render_sets[2]; // 0x000
    u8 unknown_700[0xc];              // 0x700
    i32 render_set_count;             // 0x70c
};

#endif
