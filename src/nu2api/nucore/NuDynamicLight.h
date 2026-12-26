#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/numath/nuinline.h"
#include "nu2api/nucore/nuvuvectype.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/nucore/nuvumtx.h"

#ifdef __cplusplus
extern "C" {
#endif
    struct PC_SPECIAL_SHADOW_LIGHT *NuDynamicLightCreate(void);
    void NuDynamicLightAddRenderScene(NURNDRLIGHTRECORD *records, i32 index, i32 scene_id);
#ifdef __cplusplus
}
#endif
typedef struct NuDynamicLight NuDynamicLight;

#ifdef __cplusplus

inline VuVec::VuVec() {
}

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

inline void PC_SPECIAL_SHADOW_LIGHT::SetEnabled(i32 enabled) {
    if (enabled != 0 && this->enabled == 0) {
        i32 index;
        for (index = 0; index < render_set_count; ++index) {
            render_sets[index].shadow_lists[0].mtl_last = render_sets[index].shadow_lists[0].first;
            render_sets[index].shadow_lists[1].mtl_last = render_sets[index].shadow_lists[1].first;
        }
    }
    this->enabled = enabled;
}

struct NuDynamicLight { // size 0x710
    void resetGeometry();
    NURNDRLIGHTRECORD render_sets[2]; // 0x000
    u8 unknown_700[0xc];              // 0x700
    i32 render_set_count;             // 0x70c
};

#endif
