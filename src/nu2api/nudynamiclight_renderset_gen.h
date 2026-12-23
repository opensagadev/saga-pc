#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nucore/nuvuvectype.h"
#include "nu2api/numath/nuvec4.h"

#ifdef __cplusplus
extern "C" {
#endif
    void PostShadowComputeFrustumCube(const NUCAMERA *, VuVec *, VuVec *);
    i32 PostShadowComputePlanes(const VuVec *, const VuVec *, VuVec *);
    void PostShadowComputeCapsule(const VuVec *, const VuVec *, VuVec *, VuVec *, f32 *);
#ifdef __cplusplus
}
#endif
