#include "legoapi/render/core/terrain.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nugeom.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d/nuobject.h"
#include "nu2api/numath/nuang.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/nuvec4.h"
#include "nu2api/nuobject.h"

const char dat_00761580[2] = "\n";

static void (*NuFadeObjGlobalSetLightsFn)(void) = 0;
static void (*NuFadeObjSetLightsFn)(void) = 0;
static i32 NuFadeMaxDataPC = 0;
static i32 NuFadeMaxGroupsPC = 0;
i16 *NuFadeData = 0;
PC_NUFADEGROUP *NuFadeObjGroup = 0;
PC_NUFADEGROUP *NuFadeObjCurGrp = 0;

i32 NuFadeObjWave;
i32 NuFadeObjDataIndex;
i32 NuFadeObjDir;
i32 NuFadeObjDir2;

void fun_00545530(void) {
}

void NuFadeObjInit(void) {
    i32 group;
    i32 i;
    i16 *platform;
    void *terrain;
    NuFadeObjDir = 0;
    NuFadeObjDir2 = 0;
    NuFadeObjWave = 0;
    NuFadeObjDataIndex = 0;
    terrain = TerrainGetCur();
    for (group = 0; group < NuFadeMaxGroupsPC; ++group) {
        if (NuFadeObjGroup[group].active) {
            TerrainSetCur(NuFadeObjGroup[group].terrain);
            platform = NuFadeObjGroup[group].platforms;
            for (i = 0; i < NuFadeObjGroup[group].count; ++i, ++platform) {
                if (*platform != -1) {
                    DeletePlatinst(*platform);
                }
            }
            NuFadeObjGroup[group].active = 0;
        }
    }
    TerrainSetCur(terrain);
}

void NuFadeObjSet_SetLightsFn(void (*global_lights)(void), void (*object_lights)(void)) {
    NuFadeObjGlobalSetLightsFn = global_lights;
    NuFadeObjSetLightsFn = object_lights;
}

PC_NUFADEGROUP *NuFadeObjAllocateGrp(void) {
    i32 index;
    for (index = 0; index < NuFadeMaxGroupsPC; ++index) {
        if (!NuFadeObjGroup[index].active) {
            NuFadeObjGroup[index].active = 1;
            return &NuFadeObjGroup[index];
        }
    }
    return NULL;
}

void NuFadeObjFreeGrp(PC_NUFADEGROUP *group) {
    group->active = 0;
}

i16 *NuFadeObjAllocData(i32 count) {
    if (NuFadeObjDataIndex + count < NuFadeMaxDataPC) {
        NuFadeObjDataIndex += count;
        return &NuFadeData[NuFadeObjDataIndex - count];
    }
    return NULL;
}

i32 NuFadeSetFxCodeMtls(NUGEOM *geometry, u8 *codes) {
    i32 count = 1;
    while (geometry != NULL) {
        geometry = geometry->next;
        ++count;
    }
    return count;
}

NUVEC NuFadeObjGetAngleTerrainValues(NUVEC *position) {
    NUVEC values;
    values.y = NewShadow(position, 0.0f, 5.0f, 0);
    values.x = (f32)NuAtan2D(ShadNorm.z, ShadNorm.y);
    values.z = (f32)-NuAtan2D(ShadNorm.x, NuFsqrt(ShadNorm.y * ShadNorm.y + ShadNorm.z * ShadNorm.z));
    return values;
}

void NuFadeObjAngleTerrain(NUMTX *matrix) {
    NUVEC4 position;
    NUVEC4 angles;
    matrix->m31 = NewShadow(&matrix->translation, 0.0f, 5.0f, 0);
    angles.x = (f32)NuAtan2D(ShadNorm.z, ShadNorm.y);
    angles.z = (f32)-NuAtan2D(ShadNorm.x, NuFsqrt(ShadNorm.y * ShadNorm.y + ShadNorm.z * ShadNorm.z));
    position.x = matrix->m30;
    position.y = matrix->m31;
    position.z = matrix->m32;
    matrix->m30 = matrix->m31 = matrix->m32 = 0.0f;
    NuMtxRotateZ(matrix, (NUANG)angles.z);
    NuMtxRotateX(matrix, (NUANG)angles.x);
    matrix->m30 = position.x;
    matrix->m31 = position.y;
    matrix->m32 = position.z;
}

PC_NUFADEGROUP *NuFadeObjCreateMtx(nuhspecial_s *source, NUMTX *matrices, i16 count, f32 near_distance, f32 far_distance, i32 flags) {
    PC_NUFADEGROUP *group;
    NUMTX *matrix = matrices;
    i16 *platform;
    i32 i;
    f32 min_x;
    f32 max_x;
    f32 min_y;
    f32 max_y;
    f32 min_z;
    f32 max_z;
    group = NuFadeObjAllocateGrp();
    if (NuFadeObjDataIndex + count < NuFadeMaxDataPC) {
        NuFadeObjDataIndex += count;
        platform = &NuFadeData[NuFadeObjDataIndex - count];
    } else {
        platform = NULL;
    }
    if (group != NULL && matrices != NULL && platform != NULL) {
        group->matrices = matrices;
        group->platforms = platform;
        group->scene = source->scene;
        group->special = source->display_special;
        group->instance_index = (i16)source->display_special->instance_ix;
        group->terrain = TerrainGetCur();
        group->count = count;
        group->flags = (i16)flags;
        group->near_distance = near_distance;
        group->far_distance = far_distance;
        group->cull_distance_squared = far_distance * far_distance;
        group->fade_range = group->far_distance - group->near_distance;
        min_x = min_y = min_z = 10000000.0f;
        max_x = max_y = max_z = -10000000.0f;
        for (i = 0; i < count; ++i, ++matrix, ++platform) {
            *platform = -1;
            if (matrix->m30 < min_x) {
                min_x = matrix->m30;
            }
            if (matrix->m31 < min_y) {
                min_y = matrix->m31;
            }
            if (matrix->m32 < min_z) {
                min_z = matrix->m32;
            }
            if (matrix->m30 > max_x) {
                max_x = matrix->m30;
            }
            if (matrix->m31 > max_y && matrix->m31 < 2000000.0) {
                max_y = matrix->m31;
            }
            if (matrix->m32 > max_z) {
                max_z = matrix->m32;
            }
        }
        group->centre.x = (max_x + min_x) * 0.5;
        group->centre.y = (max_y + min_y) * 0.5;
        group->centre.z = (max_z + min_z) * 0.5;
        group->radius_squared = ((max_x - min_x) * 0.5) * ((max_x - min_x) * 0.5) + ((max_y - min_y) * 0.5) * ((max_y - min_y) * 0.5) +
                                ((max_z - min_z) * 0.5) * ((max_z - min_z) * 0.5) + 1.0;
        group->cull_distance_squared += group->radius_squared;
        return group;
    }
    group->active = 0;
    return NULL;
}

f32 dat_00802018[4] = {0.25f, 0.75f, 0.375f, 1.0f};
i32 NuFadeObjEnabled = 1;

void NuFadeObjUpdateArray(NUVEC **positions) {
    i32 i;
    i32 g;
    i32 p;
    i32 nearby;
    NUMTX *matrix;
    i16 *platform;
    PC_NUFADEGROUP *group = NuFadeObjGroup;
    void *terrain;
    NuFadeObjWave += 501;
    NuFadeObjDir += 133;
    NuFadeObjDir2 += 377;
    if (NuFadeObjEnabled == 0) {
        return;
    }
    terrain = TerrainGetCur();
    for (g = 0; g < NuFadeMaxGroupsPC; ++g, ++group) {
        if (group->active) {
            if ((group->centre.x - global_camera.mtx.m30) * (group->centre.x - global_camera.mtx.m30) +
                    (group->centre.y - global_camera.mtx.m31) * (group->centre.y - global_camera.mtx.m31) +
                    (group->centre.z - global_camera.mtx.m32) * (group->centre.z - global_camera.mtx.m32) <
                group->cull_distance_squared) {
                group->in_range = 1;
                if (group->flags) {
                    TerrainSetCur(group->terrain);
                    matrix = group->matrices;
                    platform = group->platforms;
                    for (i = 0; i < group->count; ++i, ++matrix, ++platform) {
                        nearby = 0;
                        for (p = 0; p < 8; ++p) {
                            if (positions[p]) {
                                if ((matrix->m30 - positions[p]->x) * (matrix->m30 - positions[p]->x) +
                                        (matrix->m31 - positions[p]->y) * (matrix->m31 - positions[p]->y) +
                                        (matrix->m32 - positions[p]->z) * (matrix->m32 - positions[p]->z) <
                                    4.0) {
                                    nearby = 1;
                                    break;
                                }
                            }
                        }
                        if (nearby) {
                            if (*platform == -1) {
                                *platform = (i16)NewPlatInst(matrix, group->instance_index);
                                PlatInstRotate(*platform, 1);
                            }
                        } else if (*platform != -1) {
                            DeletePlatinst(*platform);
                            *platform = -1;
                        }
                    }
                }
            } else {
                group->in_range = 0;
            }
        }
    }
    TerrainSetCur(terrain);
}

void NuFadeObjUpdate(NUVEC *position) {
    i32 i;
    NUVEC *positions[8];
    for (i = 1; i < 8; ++i) {
        positions[i] = NULL;
    }
    positions[0] = position;
    NuFadeObjUpdateArray(positions);
}

void fun_00545c70(void) {
}

void NuFadeObjDraw(void) {
    i32 i;
    i32 g;
    NUMTX *matrix;
    PC_NUFADEGROUP *group;
    f32 near_squared;
    f32 far_squared;
    f32 distance_squared;
    nuhspecial_s special;
    special.special = NULL;
    if (NuFadeObjEnabled == 0) {
        return;
    }
    group = NuFadeObjGroup;
    for (g = 0; g < NuFadeMaxGroupsPC; ++g, ++group) {
        if (group->active && group->in_range) {
            NuFadeObjCurGrp = group;
            group->drawn = 0;
            matrix = group->matrices;
            near_squared = group->near_distance * group->near_distance;
            far_squared = group->far_distance * group->far_distance;
            if (matrix == NULL) {
                continue;
            }
            for (i = 0; i < group->count; ++i, ++matrix) {
                distance_squared = (matrix->m30 - global_camera.mtx.m30) * (matrix->m30 - global_camera.mtx.m30) +
                                   (matrix->m31 - global_camera.mtx.m31) * (matrix->m31 - global_camera.mtx.m31) +
                                   (matrix->m32 - global_camera.mtx.m32) * (matrix->m32 - global_camera.mtx.m32);
                if (distance_squared < far_squared) {
                    if (distance_squared < near_squared) {
                        matrix->m23 = 0.0f;
                    } else {
                        matrix->m23 = 1.0e-11f;
                    }
                    special.scene = group->scene;
                    special.display_special = group->special;
                    if (NuSpecialDrawAt(&special, matrix)) {
                        group->drawn = 1;
                    }
                }
            }
        }
    }
}

void NuFadeObjSetup(VARIPTR *buffer, VARIPTR end, i32 matrix_count, i32 group_count) {
    NuFadeMaxDataPC = matrix_count;
    NuFadeMaxGroupsPC = group_count;
    buffer->addr = (buffer->addr + 15) & ~15u;
    NuFadeObjGroup = buffer->void_ptr;
    buffer->addr += group_count * sizeof(PC_NUFADEGROUP);
    buffer->addr = (buffer->addr + 15) & ~15u;
    NuFadeData = buffer->void_ptr;
    buffer->addr += matrix_count * sizeof(i16);
}

void fun_00545e00(void) {
}
