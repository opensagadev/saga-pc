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
    NUMTX *NuRndrGetViewMatrix(void);
    NUMTX *NuRndrGetProjectionMatrix(void);
    NUMTX *NuRndrGetViewProjectionMatrix(void);
    NUVEC4 *NuRndrGetDistanceOrigin(void);
    NUGLOBALRNDRSTATE *NuRndrGetGlobalState(void);
    void NuRndrStateSetFogEnabled(u32 enabled);
    u32 NuRndrStateGetFogEnabled(void);
    void NuRndrStateSetFogState(f32 near_distance, f32 far_distance, u32 colour, f32 density);
    i32 NuRndrStateSetSpecularLight(const NUMTX *matrix, const NUVEC *colour);
    void NuRndrFxSet(f32 height, u32 colour);
    void NuRndrFxApplyHeight(i32 restore);
    void NuDisplayListTransform(void *arg);
    void NuDisplayListTransformTranspose(void *arg);
    void NuDisplayListShadowTransform(void *data);
    void NuDisplayListFaceOnTransform(void *arg);
    void NuDisplayListStreamReset(void);
    void NuDisplayListCheckStreamOverflow(void);
    VARIPTR *NuDisplayListStreamAlign(void);
    i32 *NuDisplayListWriteVertexOffsets(void);
    void NuDisplayListPerfEndEvent(void);
    NUVEC4 *NuDisplayGetHandlerTint(void);
    void *NuDisplayHandlerGetMaterial(void);
    void NuDisplayHandlerSetShadow(f32 shadow);
    void NuVpInitIdentityMatrix(void);
    void NuVpRestore(void);
#ifdef __cplusplus
}
#endif
