#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/characters/motion/move.h"
#include "legoapi/items/base/apiobject.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"

#ifdef __cplusplus
extern "C" {
#endif
    void GetRotationAngles(NUVEC *, u16 *, u16 *);
    extern i32 dco_id;
    extern f32 dco_reflectcoord;
    extern PLAYERCHARACTERCONFIG *dco_gcdata;
    extern CHARACTER_MODEL_LAYERS *dco_cmodel;
    extern i32 dco_wearinghat;
    extern i32 dco_reflectaxis;
    extern u16 dco_prerotatez;
    i32 MatrixReflection(NUMTX *, i32, f32, f32, NUMTX *);

    void IncreaseScore(u32 *score, u64 amount, i32 apply_multiplier);
    f32 GameShadow(GAMEOBJECT *object, NUVEC *position, f32 probe, i32 mask);
    f32 FindReflectionNoPlatforms(NUVEC *position);
    void FindAnglesZX(NUVEC *, u16 *, u16 *);
    extern i32 i_temp_xrot;
    i32 LineIntersectSphere(NUVEC *, NUVEC *, NUVEC *, f32, f32 *);
    i32 LineIntersectCircle(NUVEC *, NUVEC *, NUVEC *, f32);
    i32 SphereSphereOverlapScaleY(NUVEC *, f32, f32, NUVEC *, f32, f32);
    void FindAnglesXY(NUVEC *, u16 *, u16 *);
    i32 SphereSphereOverlap(NUVEC *, f32, NUVEC *, f32);
    i32 LineIntersectXY(NUVEC *, NUVEC *, NUVEC *, NUVEC *, NUVEC *, NUVEC *);
    void ResetSeeds(void);
    void RotateGameMatrix(NUMTX *matrix, i32 order, u16 x, u16 y, u16 z);
    i32 RotDiff(u16 current, u16 target);
    void MakeThrowVector(NUVEC *, NUVEC *, NUVEC *, NUVEC *, f32, f32);

    extern i32 qseed;
    void CalculateInterceptVector(NUVEC *, NUVEC *, NUVEC *, f32, NUVEC *, NUVEC *);
    void VecRotateAxis(NUVEC *, u16, NUVEC *);

    i32 OnOrInsidePlane(NUVEC *, NUVEC *, NUVEC *, NUVEC *, f32, f32 *);
    void SetAnimFrame(struct nuhspecial_s *special, f32 frame);
    i32 DrawPanel3DObjectMtxNoAlpha(nuhspecial_s *, NUMTX *);
    f32 XZLinesClosest(struct nuvec_s *first_start, struct nuvec_s *first_end, struct nuvec_s *second_start, struct nuvec_s *second_end,
                       f32 *first_fraction, f32 *second_fraction);
    extern char **TexAnimScriptTable;
    i32 MatrixReflectionVU0_AXISY(NUMTX *, f32, f32, NUMTX *);
    extern u64 CharacterMaskAll;
    i32 XZLinesIntersect(NUVEC *a, NUVEC *b, NUVEC *c, NUVEC *d, float *first, float *second);
    void SetTexAnimSignals(void);
    extern u64 CharacterMaskAll;
    void CreateUsefulMaterials(void);
    void InitTexAnimScripts(char **table);
    void SaveSceneObjectAnimTFactors(NUGSCN *scene);
    void SetTexAnimSignals(void);
    i32 Draw3DObject(struct WORLDINFO_s *, i32, struct nuvec_s *, u16, u16, u16, f32, f32, f32, i32);
    void NuTexAnimScriptMissing(char *path, ...);
#ifdef __cplusplus
}
#endif
