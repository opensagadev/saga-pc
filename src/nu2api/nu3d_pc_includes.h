#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nurndrstat.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/nustencilshadows_PC.h"

struct PC_GEOMETRY_BASIS_SOURCE;
struct PC_GEOMETRY_MORPH_WEIGHTS;
struct NUGSCN_s;

#ifdef __cplusplus
extern "C" {
#endif
    void *DisplayListBuildLightPacket(NUGLOBALRNDRSTATE *state);
    void *DisplayListBuildKonstPacket(NUGLOBALRNDRSTATE *state);
    void *DisplayListBuildReflectionPacket(NUGLOBALRNDRSTATE *state);
    void *DisplayListBuildFogPacket(NUGLOBALRNDRSTATE *state);
    void *DisplayListBuildVertexGroupPacket(NUGLOBALRNDRSTATE *);
    void NuVpBuildScalingTemplate(void);

    void NuRndrStateGetTransform(NUMTX *, const NUMTL *);
    void NuRndrStateSetTransform(const NUMTX *);
    void NuRndrInit(VARIPTR *, VARIPTR);
    u8 PcInitializeGeometryBasis(struct PC_GEOMETRY_BASIS_SOURCE *, NUMTX *, struct PC_GEOMETRY_MORPH_WEIGHTS *);
    void NuDisplayListReflection(void *);
    void NuDisplayListDrawGeometry(void *);
    void NuDisplayListMaterial(void *);
    void NuDebrisReleaseVertexBuffers(void);
    void NuDisplayListShadowMaterial(void *data);
    void debris_InitializeD3D(void);
    void fun_00602800(struct NUGSCN_s *scene);
    void PCRebaseNativeScene(struct NUGSCN_s *scene, u32 delta);
#ifdef __cplusplus
}
#endif
