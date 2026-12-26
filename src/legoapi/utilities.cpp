#include <new>
#include "gamelib/util/Utilities.h"
#include "globals.h"
#include "legoapi/actions/character/transform.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/config/cheat.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/cutscenes/cutscenes.h"
#include "legoapi/gizmos/transport/grapples.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/objects/gameobjects.h"
#include "legoapi/items/objects/objectsall.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/core/render.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/fx/edsplines.h"
#include "legoapi/render/fx/game_deb.h"
#include "legoapi/render/light/shadow.h"
#include "legoapi/render/light/surfaces.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nu3d/nuspline.h"
#include "nu2api/nu3d/nutexanm.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nuanim3.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuquat.h"
#include "nu2api/numath/nurand.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"

#include <stdlib.h>
#include "legoapi/menus/core/text.h"
#include "legoapi/menus/screens/gamestatus_lsw.h"
#include "nu2api/nucore/nuvuvec.h"

static f32 UtilitiesFabs(f32 value);

extern "C" void fun_0054f960() {
}

/* Empty on PC: its print is compiled out. */
extern "C" void NuTexAnimScriptMissing(char *path, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

static __inline f32 UtilitiesFabs(f32 value) {
    u32 bits = *(u32 *)&value & 0x7fffffff;
    return *(f32 *)&bits;
}

/* The SDK's inline NuFdiv: a quotient that is 0 when either operand is 0. */
static f32 UtilitiesFdiv(f32 a, f32 b) {
    if (a == 0.0f || b == 0.0f) {
        return 0.0f;
    }
    return a / b;
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static void ReflectionCopyMatrix(NUMTX *result, NUMTX *source) {
    result->m00 = source->m00;
    result->m01 = source->m01;
    result->m02 = source->m02;
    result->m03 = source->m03;
    result->m10 = source->m10;
    result->m11 = source->m11;
    result->m12 = source->m12;
    result->m13 = source->m13;
    result->m20 = source->m20;
    result->m21 = source->m21;
    result->m22 = source->m22;
    result->m23 = source->m23;
    result->m30 = source->m30;
    result->m31 = source->m31;
    result->m32 = source->m32;
    result->m33 = source->m33;
}

NUVEC v100 = {1.0f, 0.0f, 0.0f};
NUVEC v010 = {0.0f, 1.0f, 0.0f};
NUVEC v001 = {0.0f, 0.0f, 1.0f};
NUVEC GizmoBlowupUnitScale = {1.0f, 1.0f, 1.0f};
u32 LAYER_HOVERIGNORE = 0xffffffffu;
u64 CharacterMaskAll = ~(u64)0;
extern "C" f32 dat_00802530[2] = {0.00762f, 0.9f};
NURAND GAMERAND = {0x1f3ad27f};
i32 qseed = 0x3039;
i32 dco_id = -1;
f32 dco_reflectcoord = 2000000.0f;

i32 qrand(void) {
    qseed = qseed * 0x24cd + 1 & 0xffff;

    return qseed;
}

i32 getqseed(void) {
    return qseed;
}

void ResetSeeds(void) {
    // The PC runtime uses srand.
    srand(0);
    qseed = 0x3039;
    GAMERAND.value = 0x1f3ad27f;
    NuRandSeed(0);
    DebrisSetSeed(0);
    NuRandSetSeed(NULL, 0);
    NuPartSetSeed(0);
}

f32 SeekLinearF(f32 current, f32 target, f32 step) {
    if (current > target) {
        current -= step;
        if (current < target) {
            current = target;
        }
    } else if (current < target) {
        current += step;
        if (current > target) {
            current = target;
        }
    }
    return current;
}

f32 SeekValF(f32 current, f32 target, f32 rate) {
    f32 blend;

    blend = rate * FRAMETIME;
    if (blend > 1.0f) {
        blend = 1.0f;
    }
    return current + (target - current) * blend;
}

void SeekVec(NUVEC *result, NUVEC *current, NUVEC *target, f32 rate) {
    f32 blend;

    blend = rate * FRAMETIME;
    if (blend > 1.0f) {
        blend = 1.0f;
    }
    result->x = current->x + (target->x - current->x) * blend;
    result->y = current->y + (target->y - current->y) * blend;
    result->z = current->z + (target->z - current->z) * blend;
}

extern "C" void CapVec(NUVEC *input, f32 maximum, NUVEC *output) {
    f32 length_squared = input->x * input->x + input->y * input->y + input->z * input->z;
    if (length_squared > maximum * maximum) {
        f32 factor = maximum / NuFsqrt(length_squared);
        output->x *= factor;
        output->y *= factor;
        output->z *= factor;
    }
}

i32 SphereSphereOverlap(NUVEC *a, f32 radius_a, NUVEC *b, f32 radius_b) {
    f32 x = b->x - a->x;
    f32 y = b->y - a->y;
    f32 z = b->z - a->z;
    f32 radius = radius_a + radius_b;
    return x * x + y * y + z * z <= radius * radius;
}

i32 SphereSphereOverlapScaleY(NUVEC *position_a, f32 radius_a, f32 y_radius_a, NUVEC *position_b, f32 radius_b, f32 y_radius_b) {
    f32 dx = position_b->x - position_a->x;
    f32 dz = position_b->z - position_a->z;
    f32 dy = position_b->y - position_a->y;
    f32 radius;
    if (radius_a != y_radius_a || radius_b != y_radius_b) {
        dy *= (radius_a + radius_b) / (y_radius_a + y_radius_b);
    }
    radius = radius_a + radius_b;
    return dx * dx + dy * dy + dz * dz <= radius * radius;
}

i32 OnOrInsidePlane(NUVEC *point, NUVEC *plane_point, NUVEC *plane_normal, NUVEC *corrected_point, f32 normal_offset, f32 *distance_out) {
    NUVEC test_point;
    f32 distance;
    f32 correction;
    if (normal_offset == 0.0f) {
        test_point = *point;
    } else {
        NuVecScale(&test_point, plane_normal, normal_offset);
        NuVecAdd(&test_point, &test_point, point);
    }
    distance = (f32)(((f64)test_point.x - (f64)plane_point->x) * (f64)plane_normal->x +
                     ((f64)test_point.y - (f64)plane_point->y) * (f64)plane_normal->y +
                     ((f64)test_point.z - (f64)plane_point->z) * (f64)plane_normal->z);
    if (distance_out != NULL) {
        *distance_out = distance;
    }
    if (distance <= 0.0f) {
        if (corrected_point != NULL) {
            correction = (f32)(-((f64)distance - 0.5));
            NuVecScale(corrected_point, plane_normal, correction);
            NuVecAdd(corrected_point, corrected_point, point);
        }
        return 1;
    }
    return 0;
}

extern "C" i32 OnOrOutsidePlane(NUVEC *point, NUVEC *plane_point, NUVEC *normal) {
    return (point->y - plane_point->y) * normal->y + (point->x - plane_point->x) * normal->x + (point->z - plane_point->z) * normal->z >=
           0.0;
}

u16 temp_xrot = 0;
u16 temp_zrot = 0;

void FindAnglesZX(NUVEC *normal, u16 *x_rotation, u16 *z_rotation) {
    u16 x_angle = (u16)NuAtan2D(normal->z, normal->y);
    NUVEC rotated;
    u16 z_angle;

    if (x_rotation != NULL) {
        *x_rotation = x_angle;
    }
    temp_zrot = x_angle;
    NuVecRotateX(&rotated, normal, 0 - x_angle);
    z_angle = (u16)NuAtan2D(rotated.x, rotated.y);
    if (z_rotation != NULL) {
        *z_rotation = (u16)-z_angle;
    }
    temp_xrot = (u16)-z_angle;
}

i32 i_temp_xrot = 0;
u16 temp_yrot = 0;

void FindAnglesXY(NUVEC *direction, u16 *x_rotation, u16 *y_rotation) {
    f32 horizontal_squared;
    temp_yrot = (u16)NuAtan2D(direction->x, direction->z);
    if (y_rotation) {
        *y_rotation = temp_yrot;
    }
    horizontal_squared = direction->x * direction->x + direction->z * direction->z;
    i_temp_xrot = -NuAtan2D(direction->y, NuFsqrt(horizontal_squared));
    temp_zrot = (u16)i_temp_xrot;
    if (x_rotation) {
        *x_rotation = temp_zrot;
    }
}

void GetRotationAngles(NUVEC *direction, u16 *x_rotation, u16 *y_rotation) {
    NUVEC rotated;
    NUVEC copy = *direction;
    u16 y_angle = (u16)-NuAtan2D(copy.z, copy.x);
    NuVecRotateY(&rotated, &copy, -y_angle);
    *x_rotation = (u16)-NuAtan2D(rotated.x, rotated.y);
    *y_rotation = y_angle;
}

i32 RotDiff(u16 current, u16 target) {
    i32 difference = target - current;

    if (difference > 0x8000) {
        difference -= 0x10000;
    } else if (difference < -0x8000) {
        difference += 0x10000;
    }
    return difference;
}

u16 SeekRot(u16 current, u16 target, f32 rate) {
    f32 blend;
    i32 difference;
    i32 angle;

    blend = rate * FRAMETIME;
    if (blend > 1.0f) {
        blend = 1.0f;
    }
    difference = target - current;
    if (difference > 0x8000) {
        difference -= 0x10000;
    } else if (difference < -0x8000) {
        difference += 0x10000;
    }
    angle = (i32)((f32)current + (f32)difference * blend);
    return (u16)angle;
}

u16 TurnRot(u16 current, u16 target, i32 speed, i32 *difference_out) {
    i32 step;
    i32 difference;
    if (target == current) {
        return target;
    }
    step = (i32)(speed * FRAMETIME);
    difference = target - current;
    if (difference > 0x8000) {
        difference -= 0x10000;
    } else if (difference < -0x8000) {
        difference += 0x10000;
    }
    if (difference_out != NULL) {
        *difference_out = difference;
    }
    if (difference > 0) {
        if (difference <= step) {
            return target;
        }
        return (u16)(current + step);
    }
    if (difference >= -step) {
        return target;
    }
    return (u16)(current - step);
}

f32 PushingTowardsAngle(u16 input_angle, u16 direction) {
    NUVEC input;
    NUVEC target;
    NuVecRotateY(&input, &v001, input_angle);
    NuVecRotateY(&target, &v001, direction);
    return input.x * target.x + input.z * target.z;
}

extern "C" void AnglesBetweenPoints(NUVEC *from, NUVEC *to, u16 *vertical, u16 *horizontal) {
    f32 x = to->x - from->x;
    f32 y = to->y - from->y;
    f32 z = to->z - from->z;
    *vertical = NuAtan2D(y, NuFsqrt(x * x + z * z));
    *horizontal = NuAtan2D(x, z);
}

void CalculateInterceptVector(NUVEC *origin, NUVEC *target, NUVEC *velocity, f32 speed, NUVEC *direction, NUVEC *intercept) {
    NUVEC prediction = *target;
    i32 i;
    for (i = 0; i < 3; ++i) {
        f32 distance;
        f32 time;
        NuVecSub(direction, &prediction, origin);
        distance = NuVecMag(direction);
        time = UtilitiesFdiv(distance, speed);
        NuVecAddScale(&prediction, target, velocity, time);
    }
    NuVecSub(direction, &prediction, origin);
    if (intercept != NULL) {
        *intercept = prediction;
    }
}

void RotateGameMatrix(NUMTX *matrix, i32 order, u16 x, u16 y, u16 z) {
    switch (order) {
        case 0:
            if (x != 0) {
                NuMtxRotateX(matrix, x);
            }
            if (y != 0) {
                NuMtxRotateY(matrix, y);
            }
            if (z != 0) {
                NuMtxRotateZ(matrix, z);
            }
            break;
        case 1:
            if (y != 0) {
                NuMtxRotateY(matrix, y);
            }
            if (x != 0) {
                NuMtxRotateX(matrix, x);
            }
            if (z != 0) {
                NuMtxRotateZ(matrix, z);
            }
            break;
        case 2:
            if (y != 0) {
                NuMtxRotateY(matrix, y);
            }
            if (z != 0) {
                NuMtxRotateZ(matrix, z);
            }
            if (x != 0) {
                NuMtxRotateX(matrix, x);
            }
            break;
        case 3:
            if (z != 0) {
                NuMtxRotateZ(matrix, z);
            }
            if (x != 0) {
                NuMtxRotateX(matrix, x);
            }
            if (y != 0) {
                NuMtxRotateY(matrix, y);
            }
            break;
    }
}

i32 (*MatrixReflection_CanOverrideFn)(void) = 0;

i32 MatrixReflection(NUMTX *matrix, i32 axis, f32 plane, f32 override_plane, NUMTX *result) {
    switch (axis) {
        case 1:
            *result = *matrix;
            result->m00 = -result->m00;
            result->m10 = -result->m10;
            result->m20 = -result->m20;
            result->m30 = plane - (result->m30 - plane);
            return 1;
        case 2:
            if ((f64)override_plane != 2000000.0 && (MatrixReflection_CanOverrideFn == NULL || MatrixReflection_CanOverrideFn() != 0)) {
                plane = override_plane;
            }
            *result = *matrix;
            result->m01 = -result->m01;
            result->m11 = -result->m11;
            result->m21 = -result->m21;
            result->m31 = plane - (result->m31 - plane);
            return 1;
        case 3:
            *result = *matrix;
            result->m02 = -result->m02;
            result->m12 = -result->m12;
            result->m22 = -result->m22;
            result->m32 = plane - (result->m32 - plane);
            return 1;
        default:
            return 0;
    }
}

i32 MatrixReflectionVU0_AXISY(NUMTX *matrix, f32 plane, f32 override_plane, NUMTX *result) {
    if ((f64)override_plane != 2000000.0 && (MatrixReflection_CanOverrideFn == NULL || MatrixReflection_CanOverrideFn() != 0)) {
        plane = override_plane;
    }
    ReflectionCopyMatrix(result, matrix);
    result->m01 = -result->m01;
    result->m11 = -result->m11;
    result->m21 = -result->m21;
    result->m31 = plane - (result->m31 - plane);
    return 1;
}

extern "C" void InterpolateRotationMatrix(NUMTX *result, NUMTX *first, NUMTX *second, float fraction) {
    SeekVec(NUMTX_GET_ROW_VEC(result, 0), NUMTX_GET_ROW_VEC(first, 0), NUMTX_GET_ROW_VEC(second, 0), fraction);
    SeekVec(NUMTX_GET_ROW_VEC(result, 1), NUMTX_GET_ROW_VEC(first, 1), NUMTX_GET_ROW_VEC(second, 1), fraction);
    SeekVec(NUMTX_GET_ROW_VEC(result, 2), NUMTX_GET_ROW_VEC(first, 2), NUMTX_GET_ROW_VEC(second, 2), fraction);
    NuVecNorm(NUMTX_GET_ROW_VEC(result, 0), NUMTX_GET_ROW_VEC(result, 0));
    NuVecNorm(NUMTX_GET_ROW_VEC(result, 1), NUMTX_GET_ROW_VEC(result, 1));
    NuVecNorm(NUMTX_GET_ROW_VEC(result, 2), NUMTX_GET_ROW_VEC(result, 2));
}

void QuatInterpolateRotationMatrix(NUMTX *out, NUMTX *left, NUMTX *right, f32 fraction) {
    NUQUAT a;
    NUQUAT b;
    NUQUAT value;
    NuMtxToQuat(right, &b);
    NuMtxToQuat(left, &a);
    NuQuatSlerp(&value, &a, &b, fraction);
    NuQuatToMtx(&value, out);
}

f32 GameShadow(GAMEOBJECT *object, NUVEC *position, f32 probe, i32 mask) {
    i32 handles[16];
    i32 handle_count = 0;
    i32 i;
    f32 height;

    if (object != NULL) {
        WORLDINFO *world = WorldInfo_CurrentlyActive();
        if (object->level_object_index != -1) {
            handles[handle_count++] = object->level_object_index;
        }
        if (world != NULL && world->shadow_platform_list != NULL && VehicleArea == 0 &&
            (object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
            CHARPLATFORMSYS_s *list = world->shadow_platform_list;
            for (i = 0; i < list->platform_count; ++i) {
                if (list->platforms[i].object != NULL) {
                    handles[handle_count++] = list->platforms[i].object->level_object_index;
                }
            }
        }
        for (i = 0; i < handle_count; ++i) {
            PlatOnOff(handles[i], 0);
        }
        if (LAYER_HOVERIGNORE != 0xffffffffu && object->character_data->game_character->hover_height == 0.0f) {
            mask &= (i32)~LAYER_HOVERIGNORE;
        }
    }

    height = NewShadowEx(position, 0.0f, probe, probe, mask);
    if (object != NULL && object->level_object_index != -1) {
        PlatOnOff(object->level_object_index, 1);
    }
    for (i = 0; i < handle_count; ++i) {
        PlatOnOff(handles[i], 1);
    }
    return height;
}

f32 BlobShadowFade(NUVEC *position, f32 fade_start, f32 fade_end, f32 alpha) {
    NUVEC delta;
    f32 distance_squared;
    if (alpha <= 0.0f) {
        return 0.0f;
    }
    NuVecSub(&delta, position, &pNuCam->mtx.translation);
    distance_squared = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
    if (distance_squared < fade_end * fade_end) {
        if (distance_squared > fade_start * fade_start) {
            return (1.0f - (NuFsqrt(distance_squared) - fade_start) / (fade_end - fade_start)) * alpha;
        }
        return alpha;
    }
    return 0.0f;
}

static void SplinePointAngles(NUGSPLINE *spline, i32 index, i32 looping, u16 *pitch, u16 *angle) {
    NUVEC *current;
    NUVEC *previous;
    NUVEC *next;
    i32 previous_index;
    i32 next_index;
    f32 dx;
    f32 dy;
    f32 dz;

    if (pitch == NULL && angle == NULL) {
        return;
    }
    dx = dy = dz = 0.0f;
    current = &spline->pts[index];
    previous = NULL;
    previous_index = index - 1;
    if (previous_index < 0 && looping) {
        previous = &spline->pts[spline->length - 1];
    } else if (previous_index >= 0) {
        previous = &spline->pts[previous_index];
    }
    if (previous != NULL) {
        dx += current->x - previous->x;
        dy += current->y - previous->y;
        dz += current->z - previous->z;
    }
    next = NULL;
    next_index = index + 1;
    if (next_index >= spline->length && looping) {
        next = spline->pts;
    } else if (next_index < spline->length) {
        next = &spline->pts[next_index];
    }
    if (next != NULL) {
        dx += next->x - current->x;
        dy += next->y - current->y;
        dz += next->z - current->z;
    }
    if (pitch != NULL) {
        *pitch = NuAtan2D(dy, NuFsqrt(dx * dx + dz * dz));
    }
    if (angle != NULL) {
        *angle = NuAtan2D(dx, dz);
    }
}

void PointAlongSpline(NUGSPLINE *spline, f32 along, NUVEC *position, u16 *angle, u16 *pitch, i32 looping) {
    u32 extent;
    u32 fixed;
    i32 index;
    i32 next_index;
    NUVEC *current;
    NUVEC *next;
    f32 fraction;
    u16 next_angle;
    u16 next_pitch;

    if (angle != NULL) {
        *angle = 0;
    }
    if (pitch != NULL) {
        *pitch = 0;
    }
    if (spline == NULL) {
        return;
    }
    if (along > 1.0f) {
        along = 1.0f;
    } else if (along < 0.0f) {
        along = 0.0f;
    }

    if (looping) {
        extent = (u32)spline->length << 16;
    } else {
        extent = (u32)(spline->length - 1) << 16;
    }
    fixed = (u32)(i32)((f32)extent * along);
    index = (i32)(fixed >> 16);
    current = &spline->pts[index];
    *position = *current;
    SplinePointAngles(spline, index, looping, pitch, angle);
    next_index = index + 1;
    if (next_index >= spline->length) {
        if (!looping) {
            return;
        }
        next_index = 0;
    } else if (next_index < 0) {
        return;
    }
    fixed &= 0xffff;
    if (fixed == 0) {
        return;
    }

    next = &spline->pts[next_index];
    fraction = fixed * (1.0f / 65536.0f);
    position->x += (next->x - current->x) * fraction;
    position->y += (next->y - current->y) * fraction;
    position->z += (next->z - current->z) * fraction;
    SplinePointAngles(spline, next_index, looping, pitch != NULL ? &next_pitch : NULL, angle != NULL ? &next_angle : NULL);
    if (angle != NULL) {
        *angle += (i32)(RotDiff(*angle, next_angle) * fraction);
    }
    if (pitch != NULL) {
        *pitch += (i32)(RotDiff(*pitch, next_pitch) * fraction);
    }
}

extern "C" f32 SplineLength(NUGSPLINE *spline, i32 closed) {
    i32 segment_count;
    i32 segment;
    f32 length;
    NUVEC *previous;
    if (spline == NULL) {
        return 0.0f;
    }
    if (spline->length < 2) {
        return 0.0f;
    }
    segment_count = closed ? spline->length : spline->length - 1;
    length = 0.0f;
    previous = spline->pts;
    for (segment = 0; segment < segment_count; ++segment) {
        NUVEC *next = &spline->pts[segment == spline->length - 1 ? 0 : segment + 1];
        NUVEC difference;
        NuVecSub(&difference, next, previous);
        length += NuVecMag(&difference);
        previous = next;
    }
    return length;
}

i32 StreamingInsideLineXZ(f32 x, f32 z, f32 x0, f32 z0, f32 x1, f32 z1) {
    return (x - x0) * (z1 - z0) + (z - z0) * (x0 - x1) >= 0.0f;
}

extern "C" i32 LineCrossedXZ(f32 ax, f32 az, f32 bx, f32 bz, f32 cx, f32 cz, f32 dx, f32 dz) {
    i32 result;
    if (!((bx - cx) * (dz - cz) + (bz - cz) * (cx - dx) >= 0.0f) && (ax - cx) * (dz - cz) + (az - cz) * (cx - dx) >= 0.0f) {
        result = 1;
        if ((bx - ax) * (cz - az) + (bz - az) * (ax - cx) >= 0.0f && (bx - dx) * (az - dz) + (bz - dz) * (dx - ax) >= 0.0f) {
            result = 2;
        }
    } else {
        result = 0;
    }
    return result;
}

extern "C" f32 RatioAlongLineXZ(NUVEC *point, NUVEC *start, NUVEC *end) {
    f32 dx = end->x - start->x;
    f32 dz = end->z - start->z;
    u16 angle = (u16)-NuAtan2D(dx, dz);
    f32 sine = NuTrigTable[angle >> 1];
    f32 cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    f32 along = (point->z - start->z) * cosine - (point->x - start->x) * sine;
    f32 length;
    if (along <= 0.0f) {
        return 0.0f;
    }
    length = dz * cosine - dx * sine;
    if (along >= length) {
        return 1.0f;
    }
    return along / length;
}

extern "C" f32 DistanceToLineXZ(NUVEC *position, NUVEC *first, NUVEC *second) {
    u16 angle;

    union {
        f32 value;
        u32 bits;
    } result, absolute;

    angle = (u16)-NuAtan2D(second->x - first->x, second->z - first->z);
    result.value =
        NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff] * (position->x - first->x) + NuTrigTable[angle >> 1] * (position->z - first->z);
    absolute.bits = result.bits & 0x7fffffffu;
    return absolute.value;
}

extern "C" f32 RatioBetweenEdgesXZ(NUVEC *point, NUVEC *edge_a0, NUVEC *edge_a1, NUVEC *edge_b0, NUVEC *edge_b1) {
    f32 distance_a = DistanceToLineXZ(point, edge_a0, edge_a1);
    f32 distance_b = DistanceToLineXZ(point, edge_b0, edge_b1);
    return distance_a / (distance_a + distance_b);
}

i32 LineIntersectXY(NUVEC *a, NUVEC *b, NUVEC *c, NUVEC *d, NUVEC *first, NUVEC *second) {
    f32 t_numerator = (d->x - c->x) * (a->y - c->y) - (d->y - c->y) * (a->x - c->x);
    f32 t_denominator = (d->y - c->y) * (b->x - a->x) - (d->x - c->x) * (b->y - a->y);
    f32 u_numerator = (b->x - a->x) * (a->y - c->y) - (b->y - a->y) * (a->x - c->x);
    f32 u_denominator = (d->y - c->y) * (b->x - a->x) - (d->x - c->x) * (b->y - a->y);
    f32 t;
    f32 u;

    if (t_numerator == 0.0f && t_denominator == 0.0f && u_numerator == 0.0f && u_denominator == 0.0f) {
        return 0;
    }
    if (t_denominator == 0.0f || u_denominator == 0.0f) {
        return 0;
    }
    t = t_numerator / t_denominator;
    u = u_numerator / u_denominator;
    if (first != NULL) {
        first->x = (b->x - a->x) * t + a->x;
        first->y = (b->y - a->y) * t + a->y;
    }
    if (second != NULL) {
        second->x = (d->x - c->x) * u + c->x;
        second->y = (d->y - c->y) * u + c->y;
    }
    return t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f;
}

i32 XZLinesIntersect(NUVEC *a, NUVEC *b, NUVEC *c, NUVEC *d, float *first, float *second) {
    i32 angle;
    NUVEC ac;
    NUVEC bc;
    NUVEC ca;
    NUVEC da;
    NUVEC direction;
    NuVecSub(&direction, b, a);
    angle = NuAtan2D(direction.x, direction.z);
    NuVecSub(&ca, c, a);
    NuVecRotateY(&ca, &ca, -angle);
    NuVecSub(&da, d, a);
    NuVecRotateY(&da, &da, -angle);
    if (NuFsign(ca.x) != NuFsign(da.x)) {
        NuVecSub(&direction, d, c);
        angle = NuAtan2D(direction.x, direction.z);
        NuVecSub(&ac, a, c);
        NuVecRotateY(&ac, &ac, -angle);
        NuVecSub(&bc, b, c);
        NuVecRotateY(&bc, &bc, -angle);
        if (NuFsign(ac.x) != NuFsign(bc.x)) {
            if (first != NULL) {
                *first = UtilitiesFabs(ac.x) / (UtilitiesFabs(ac.x) + UtilitiesFabs(bc.x));
            }
            if (second != NULL) {
                *second = UtilitiesFabs(ca.x) / (UtilitiesFabs(ca.x) + UtilitiesFabs(da.x));
            }
            return 1;
        }
    }
    return 0;
}

/* Original source name unknown. XZ distance from a point, given in the segment's
   rotated frame, to the segment from start to end; also returns the fraction
   along the segment. */
static f32 XZPointToSegment(NUVEC *point, f32 *fraction, NUVEC *start, NUVEC *end, f32 length) {
    if (point->z < 0.0f) {
        *fraction = 0.0f;
        return NuVecXZDist(start, point, NULL);
    }
    if (point->z > length) {
        *fraction = 1.0f;
        return NuVecXZDist(end, point, NULL);
    }
    *fraction = point->z / length;
    return UtilitiesFabs(point->x);
}

f32 XZLinesClosest(NUVEC *a, NUVEC *b, NUVEC *c, NUVEC *d, f32 *first, f32 *second) {
    i32 angle;
    f32 ab_length;
    f32 cd_length;
    f32 closest;
    f32 distance;
    f32 fraction;
    NUVEC direction;
    NUVEC ca;
    NUVEC da;
    NUVEC ac;
    NUVEC bc;
    closest = 1000000000.0f;
    NuVecSub(&direction, b, a);
    angle = NuAtan2D(direction.x, direction.z);
    NuVecSub(&ca, c, a);
    NuVecRotateY(&ca, &ca, -angle);
    NuVecSub(&da, d, a);
    NuVecRotateY(&da, &da, -angle);
    NuVecSub(&direction, d, c);
    angle = NuAtan2D(direction.x, direction.z);
    NuVecSub(&ac, a, c);
    NuVecRotateY(&ac, &ac, -angle);
    NuVecSub(&bc, b, c);
    NuVecRotateY(&bc, &bc, -angle);

    if (NuFsign(ca.x) != NuFsign(da.x) && NuFsign(ac.x) != NuFsign(bc.x)) {
        *first = UtilitiesFabs(ac.x) / (UtilitiesFabs(ac.x) + UtilitiesFabs(bc.x));
        *second = UtilitiesFabs(ca.x) / (UtilitiesFabs(ca.x) + UtilitiesFabs(da.x));
        return 0.0f;
    }

    ab_length = NuVecXZDist(b, a, NULL);
    cd_length = NuVecXZDist(d, c, NULL);

    distance = XZPointToSegment(&ca, &fraction, a, b, ab_length);
    if (distance < closest) {
        closest = distance;
        *first = fraction;
        *second = 0.0f;
    }
    distance = XZPointToSegment(&da, &fraction, a, b, ab_length);
    if (distance < closest) {
        closest = distance;
        *first = fraction;
        *second = 1.0f;
    }
    distance = XZPointToSegment(&ac, &fraction, c, d, cd_length);
    if (distance < closest) {
        closest = distance;
        *second = fraction;
        *first = 0.0f;
    }
    distance = XZPointToSegment(&bc, &fraction, c, d, cd_length);
    if (distance < closest) {
        closest = distance;
        *second = fraction;
        *first = 1.0f;
    }
    return closest;
}

i32 LineIntersectSphere(NUVEC *origin, NUVEC *direction, NUVEC *center, f32 radius_squared, f32 *distance_squared) {
    NUVEC delta;
    f32 projection;
    f32 point_squared;
    f32 projection_squared;
    f32 distance;
    delta.x = center->x - origin->x;
    delta.y = center->y - origin->y;
    delta.z = center->z - origin->z;
    projection = direction->x * delta.x + direction->y * delta.y + direction->z * delta.z;
    if (projection < 0.0f) {
        return 0;
    }
    point_squared = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
    projection_squared = projection * projection;
    distance = point_squared - projection_squared;
    if (distance <= radius_squared) {
        if (distance_squared != NULL) {
            *distance_squared = distance;
        }
        return 1;
    }
    return 0;
}

i32 LineIntersectCircle(NUVEC *origin, NUVEC *direction, NUVEC *center, f32 radius_squared) {
    NUVEC delta;
    f32 projection;
    f32 point_squared;
    f32 projection_squared;
    f32 distance;
    delta.x = center->x - origin->x;
    delta.z = center->z - origin->z;
    projection = direction->x * delta.x + direction->z * delta.z;
    if (projection < 0.0f) {
        return 0;
    }
    point_squared = delta.x * delta.x + delta.z * delta.z;
    projection_squared = projection * projection;
    distance = point_squared - projection_squared;
    if (distance <= radius_squared) {
        return 1;
    }
    return 0;
}

void MoveSplinePosition(SPLINEPOS *position, f32 distance) {
    i32 points;
    NUVEC offset;
    NUVEC *current;
    NUVEC *next;
    f32 fraction;

    if (position == NULL || position->spline == NULL || position->spline->length <= 1) {
        return;
    }
    if (position->looping) {
        points = position->spline->length + 1;
    } else {
        points = position->spline->length;
    }
    if (position->segment >= points - 1) {
        return;
    }

    if (distance >= 0.0f) {
        if (distance > 0.0f) {
            do {
                position->segment_distance += distance;
                if (!(position->segment_distance >= position->segment_length)) {
                    current = (NUVEC *)((u8 *)(position->spline)->pts + position->segment * (position->spline)->pt_size);
                    next = (NUVEC *)((u8 *)(position->spline)->pts +
                                     ((position->segment + 1) % position->spline->length) * (position->spline)->pt_size);
                    NuVecSub(&offset, next, current);
                    fraction = position->segment_length != 0.0f ? position->segment_distance / position->segment_length : 0.0f;
                    NuVecScale(&offset, &offset, fraction);
                    NuVecAdd(&position->position, current, &offset);
                    break;
                }
                distance = position->segment_distance - position->segment_length;
                position->segment++;
                if (position->segment >= points - 1) {
                    if (!position->looping) {
                        position->finished = 1;
                        position->position = *((NUVEC *)((u8 *)(position->spline)->pts + position->segment * (position->spline)->pt_size));
                        position->segment--;
                        position->along = 1.0f;
                        position->segment_distance = position->segment_length;
                        return;
                    }
                    position->segment = 0;
                }
                current = (NUVEC *)((u8 *)(position->spline)->pts + position->segment * (position->spline)->pt_size);
                next = (NUVEC *)((u8 *)(position->spline)->pts +
                                 ((position->segment + 1) % position->spline->length) * (position->spline)->pt_size);
                position->segment_distance = 0.0f;
                position->segment_length = NuVecDist(next, current, &offset);
                if (distance == 0.0f) {
                    position->position = *current;
                }
            } while (distance > 0.0f);
        }
    } else if (position->segment >= 0 && distance < 0.0f) {
        do {
            position->segment_distance += distance;
            if (!(position->segment_distance < 0.0f)) {
                current = (NUVEC *)((u8 *)(position->spline)->pts + position->segment * (position->spline)->pt_size);
                next = (NUVEC *)((u8 *)(position->spline)->pts +
                                 ((position->segment + 1) % position->spline->length) * (position->spline)->pt_size);
                NuVecSub(&offset, next, current);
                fraction = position->segment_length != 0.0f ? position->segment_distance / position->segment_length : 0.0f;
                NuVecScale(&offset, &offset, fraction);
                NuVecAdd(&position->position, current, &offset);
                break;
            }
            distance = position->segment_distance;
            position->segment--;
            if (position->segment < 0) {
                if (!position->looping) {
                    position->finished = 1;
                    position->position = *((NUVEC *)((u8 *)(position->spline)->pts + 0 * (position->spline)->pt_size));
                    position->segment++;
                    position->along = 0.0f;
                    position->segment_distance = 0.0f;
                    return;
                }
                position->segment = (i16)(points - 2);
            }
            current = (NUVEC *)((u8 *)(position->spline)->pts + position->segment * (position->spline)->pt_size);
            next = (NUVEC *)((u8 *)(position->spline)->pts +
                             ((position->segment + 1) % position->spline->length) * (position->spline)->pt_size);
            position->segment_length = NuVecDist(next, current, &offset);
            position->segment_distance = position->segment_length;
            if (distance == 0.0f) {
                position->position = *next;
            }
        } while (distance < 0.0f);
    }
    fraction = position->segment_distance / position->segment_length;
    position->along = (fraction + position->segment) / (points - 1);
}

void GetNearestSplinePos(NUVEC *origin, SPLINEPOS *result, NUGSPLINE *spline, i32 looping, i16 first_point, i16 last_point) {
    f32 nearest = 1000000000.0f;
    i32 logical_count;
    i32 index;
    i32 stride;
    NUVEC *point;
    NUVEC *current;
    NUVEC *next;
    NUVEC offset;

    if (result == NULL) {
        return;
    }
    memset(result, 0, sizeof(*result));
    if (origin == NULL || spline == NULL || spline->length <= 1) {
        return;
    }
    result->spline = spline;
    result->looping = (i8)looping;
    logical_count = result->looping ? spline->length + 1 : spline->length;
    if (first_point >= 0) {
        index = first_point;
        if (index >= logical_count) {
            return;
        }
    } else {
        index = 0;
    }
    if (last_point < 0) {
        last_point = spline->length;
    } else if (last_point > spline->length) {
        last_point = spline->length;
    }
    point = (NUVEC *)((u8 *)(spline)->pts + index * (spline)->pt_size);
    do {
        f32 distance = NuVecDistSqr(origin, point, &offset);
        if (distance < nearest) {
            nearest = distance;
            result->segment = (i16)index;
        }
        point = (NUVEC *)((u8 *)point + result->spline->pt_size);
        index++;
    } while (index < last_point);

    spline = result->spline;
    stride = spline->pt_size;
    current = (NUVEC *)((u8 *)spline->pts + result->segment * stride);
    next = (NUVEC *)((u8 *)spline->pts + ((result->segment + 1) % spline->length) * stride);
    result->segment_distance = 0.0f;
    result->segment_length = NuVecDist(next, current, &offset);
    result->position = *current;
    nearest = result->segment_distance / result->segment_length;
    result->along = (nearest + result->segment) / (logical_count - 1);
}

extern "C" void EvaluateSplineXZIntersection(NUGSPLINE *first, i32 first_looping, SPLINEPOS *first_position, NUGSPLINE *second,
                                             i32 second_looping, SPLINEPOS *second_position) {
    f32 closest = 1000000000.0f;
    i32 first_count;
    i32 second_count;
    i32 i;
    i32 j;
    i32 first_segment;
    i32 second_segment;
    NUVEC *first_start;
    NUVEC *first_end;
    NUVEC *second_start;
    NUVEC *second_end;
    f32 distance;
    f32 first_fraction;
    f32 second_fraction;
    NUVEC direction;

    memset(first_position, 0, sizeof(*first_position));
    memset(second_position, 0, sizeof(*second_position));
    first_position->spline = first;
    first_position->looping = (i8)first_looping;
    second_position->spline = second;
    second_position->looping = (i8)second_looping;
    if (first == NULL || second == NULL || first->length == 0 || second->length == 0) {
        return;
    }
    first_count = first->length;
    if (first_looping) {
        first_count++;
    }
    second_count = second->length;
    if (second_looping) {
        second_count++;
    }
    for (i = 0; i < first_count - 1; ++i) {
        first_segment = i % first->length;
        first_start = &first->pts[first_segment];
        first_end = &first->pts[(i + 1) % first->length];
        /* Includes the wraparound segment of the second spline even
         * without looping, and only stops this inner scan at an intersection. */
        for (j = 0; j < second_count; ++j) {
            second_segment = j % second->length;
            second_start = &second->pts[second_segment];
            second_end = &second->pts[(j + 1) % second->length];
            distance = XZLinesClosest(first_start, first_end, second_start, second_end, &first_fraction, &second_fraction);
            if (distance < closest) {
                closest = distance;
                first_position->segment = (i16)first_segment;
                first_position->segment_distance = first_fraction;
                second_position->segment = (i16)second_segment;
                second_position->segment_distance = second_fraction;
                if (distance == 0.0f) {
                    break;
                }
            }
        }
    }
    first_start = &first->pts[first_position->segment];
    first_end = &first->pts[(first_position->segment + 1) % first->length];
    first_position->segment_length = NuVecDist(first_end, first_start, &direction);
    first_position->segment_distance *= first_position->segment_length;
    MoveSplinePosition(first_position, 0.00001f);
    second_start = &second->pts[second_position->segment];
    second_end = &second->pts[(second_position->segment + 1) % second->length];
    second_position->segment_length = NuVecDist(second_end, second_start, &direction);
    second_position->segment_distance *= second_position->segment_length;
    MoveSplinePosition(second_position, 0.00001f);
}

i32 OutSideSplineArea(NUVEC *position, NUGSPLINE *spline, NUVEC *edge_end, NUVEC *edge_start, i32 inside) {
    f32 best = 1000000000.0f;
    i32 closest_index;
    i32 count;
    i32 i;
    NUVEC closest;

    if (position == NULL || spline == NULL) {
        return 0;
    }
    {
        NUVEC ray_start;
        NUVEC ray_end;
        NUVEC end;
        f32 start_y;
        f32 end_y;
        i32 intersections;
        i32 odd;
        ray_end = *position;
        ray_start = *position;
        start_y = ray_start.y;
        ray_start.y = -ray_start.z;
        ray_start.z = start_y;
        ray_end.z = ray_end.y;
        ray_end.y = 100000.0f;
        end = spline->pts[0];
        end_y = end.y;
        end.y = -end.z;
        end.z = end_y;
        intersections = 0;
        for (i = 1; i < spline->length; ++i) {
            NUVEC start = end;
            f32 next_y;
            end = spline->pts[i];
            next_y = end.y;
            end.y = -end.z;
            end.z = next_y;
            intersections += LineIntersectXY(&ray_start, &ray_end, &start, &end, NULL, NULL);
        }
        odd = intersections & 1;
        if (inside == 0) {
            if (odd != 0) {
                return 0;
            }
        } else if (odd == 0) {
            return 0;
        }
    }
    closest_index = 0;
    closest = spline->pts[0];
    count = spline->length;
    for (i = 0; i < count - 1; ++i) {
        NUVEC point = spline->pts[i];
        NUVEC delta;
        f32 distance;
        delta.x = point.x - position->x;
        delta.z = point.z - position->z;
        distance = delta.x * delta.x + delta.z * delta.z;
        if (distance < best) {
            closest = point;
            closest_index = i;
            best = distance;
        }
    }
    {
        NUVEC next_point;
        NUVEC previous_point;
        NUVEC start_point;
        i32 previous;
        i32 next;
        NUVEC to_next;
        NUVEC to_previous;
        f32 next_distance;
        f32 previous_distance;
        if (closest_index == 0) {
            next = closest_index + 1;
            previous = count - 2;
        } else if (closest_index == count - 2) {
            next = 0;
            previous = count - 3;
        } else {
            next = closest_index + 1;
            previous = closest_index - 1;
        }
        next_point = spline->pts[next];
        previous_point = spline->pts[previous];
        to_next.x = next_point.x - position->x;
        to_next.z = next_point.z - position->z;
        to_previous.x = previous_point.x - position->x;
        to_previous.z = previous_point.z - position->z;
        next_distance = to_next.x * to_next.x + to_next.z * to_next.z;
        previous_distance = to_previous.x * to_previous.x + to_previous.z * to_previous.z;
        if (next_distance < previous_distance) {
            start_point = closest;
            closest = next_point;
        } else {
            start_point = previous_point;
        }
        if (edge_end != NULL) {
            *edge_end = closest;
        }
        if (edge_start != NULL) {
            *edge_start = start_point;
        }
    }
    return 1;
}

void VecRotateAxis(NUVEC *vector, u16 angle, NUVEC *axis) {
    f32 cosine;
    f32 sine;
    NUVEC result;
    NuVecNorm(axis, axis);
    cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    sine = NuTrigTable[angle >> 1];
    result.x = 0.0f;
    result.x += ((1.0f - cosine) * axis->x * axis->x + cosine) * vector->x;
    result.x += ((1.0f - cosine) * axis->x * axis->y - axis->z * sine) * vector->y;
    result.x += ((1.0f - cosine) * axis->x * axis->z + axis->y * sine) * vector->z;
    result.y = 0.0f;
    result.y += ((1.0f - cosine) * axis->x * axis->y + axis->z * sine) * vector->x;
    result.y += ((1.0f - cosine) * axis->y * axis->y + cosine) * vector->y;
    result.y += ((1.0f - cosine) * axis->y * axis->z - axis->x * sine) * vector->z;
    result.z = 0.0f;
    result.z += ((1.0f - cosine) * axis->x * axis->z - axis->y * sine) * vector->x;
    result.z += ((1.0f - cosine) * axis->y * axis->z + axis->x * sine) * vector->y;
    result.z += ((1.0f - cosine) * axis->z * axis->z + cosine) * vector->z;
    vector->x = result.x;
    vector->y = result.y;
    vector->z = result.z;
}

/* PC animation constructors call the shared game allocator out of line. */
void *GameBufferAlloc(VARIPTR *buf, VARIPTR *end, u32 size) {
    void *ptr = NULL;

    if (buf != NULL && end != NULL && buf->addr + size < end->addr) {
        ptr = (void *)((buf->addr + 3) & ~3u);
        buf->addr = ((buf->addr + 3) & ~3u) + size;
    }
    if (ptr != NULL) {
        memset(ptr, 0, size);
    }
    return ptr;
}

void EvalAnim(nuhspecial_s *special, f32 frame, NUMTX *matrix, i32 update) {
    NUINSTANIM *instance_animation;
    ANI3_HEADER *animation;
    NUGSCN *scene;
    NUMTX *instance_matrix;

    if (special == NULL || matrix == NULL) {
        return;
    }
    instance_animation = (NUINSTANIM *)NuSpecialGetInstAnim(special);
    if (instance_animation != NULL) {
        scene = special->scene;
        animation = (ANI3_HEADER *)scene->instance_animation_data[instance_animation->animation_index];
        if (animation == NULL) {
            return;
        }
        NuAnimData2CalcMatrix(animation, 0, frame, matrix);
        if (update != 0) {
            instance_matrix = NuSpecialGetInstanceMtx(special);
            if (instance_matrix != NULL) {
                matrix->m30 += instance_matrix->m30;
                matrix->m31 += instance_matrix->m31;
                matrix->m32 += instance_matrix->m32;
            }
        }
    } else if (update != 0) {
        instance_matrix = NuSpecialGetInstanceMtx(special);
        if (instance_matrix != NULL) {
            *matrix = *instance_matrix;
        }
    }
}

void EvalAnim2(nuhspecial_s *special, f32 frame) {
    NUINSTANIM *instance_animation;
    ANI3_HEADER *animation;
    NUGSCN *scene;
    NUMTX *instance_matrix;
    i32 animation_index;

    instance_animation = (NUINSTANIM *)NuSpecialGetInstAnim(special);
    if (instance_animation == NULL) {
        return;
    }
    scene = special->scene;
    animation = (ANI3_HEADER *)scene->instance_animation_data[instance_animation->animation_index];
    if (animation == NULL || instance_animation->prev_eval_time == frame) {
        return;
    }
    instance_matrix = NuSpecialGetInstanceMtx(special);
    NuAnimData2CalcMatrix(animation, 0, frame, &instance_animation->matrix);
    instance_animation->prev_eval_time = frame;
    animation_index = instance_animation - scene->instance_animations;
    scene->instance_animation_matrices[animation_index] = instance_animation->matrix;
    instance_animation->matrix.m30 += instance_matrix->m30;
    instance_animation->matrix.m31 += instance_matrix->m31;
    instance_animation->matrix.m32 += instance_matrix->m32;
    NuSpecialUpdate(special);
}

extern "C" f32 NuSpecialGetAnimPos(nuhspecial_s *special) {
    f32 end_frame;
    f32 position = 0.0f;
    NUINSTANIM *animation = (NUINSTANIM *)NuSpecialGetInstAnim(special);
    if (animation != NULL && special->scene->instance_animation_data[animation->animation_index] != NULL) {
        end_frame = NuSpecialGetAnimEndFrame(special);
        position = (animation->ltime - 1.0f) / (end_frame - 1.0f);
        if (position < 0.0f) {
            position = 0.0f;
        } else if (position > 1.0f) {
            position = 1.0f;
        }
    }
    return position;
}

void SaveSceneObjectAnimTFactors(NUGSCN *scene) {
    NUINSTANCE *instance;
    i32 count;

    if (scene == NULL || scene->display_list != NULL) {
        return;
    }
    count = scene->num_instances;
    instance = scene->instances + count;
    if (count == 0) {
        return;
    }
    do {
        NUINSTANIM *animation;
        --instance;
        --count;
        animation = instance->animation;
        if (animation != NULL) {
            animation->fparam1 = animation->tfactor;
        }
    } while (count != 0);
}

extern "C" void DrawRectRGBA(f32 x, f32 y, f32 width, f32 height, i32 colour, NUMTL *material, i32 alignment, f32 scale) {
    i32 rect_width;
    i32 rect_height;
    width *= scale;
    height *= scale;
    rect_width = width * 10240.0 * 0.5;
    rect_height = height * 3584.0 * 0.5;
    if ((alignment & 5) == 4) {
        y += height;
    } else if ((alignment & 5) == 0) {
        y += height * 0.5;
    }
    alignment &= TEXT_ALIGN_LEFT | TEXT_ALIGN_RIGHT;
    if (alignment == TEXT_ALIGN_RIGHT) {
        x -= width;
    } else if (alignment == 0) {
        x -= width * 0.5;
    }
    NuRndrRect2di(((x + 1.0) * 0.5 * 10240.0), ((2.0 - (y + 1.0)) * 0.5 * 3584.0), rect_width, rect_height, colour, material);
}

extern "C" {
    char MiniBuffer[0x4000] = {0};
    // Includes the utility WORD at +0x10000.
    CONFIG_BUFFER ConfigBuffer = {0};
    NUVEC v000 = {0};
    OPTIONSSAVE *Game_OptionsSave = 0;
    APIDEBRISSYS *perm_debrissys = 0;
}
char **TexAnimScriptTable = 0;

void InitTexAnimScripts(char **table) {
    char path[0x40];
    char **entry;
    TexAnimScriptTable = table;
    if (table == NULL) {
        return;
    }
    for (entry = table; *entry != NULL; ++entry) {
        permbuffer_ptr.addr = (permbuffer_ptr.addr + 3) & ~3u;
        NuStrCpy(path, "stuff\\ats\\");
        NuStrCat(path, *entry);
        NuStrCat(path, ".ats");
        if (NuTexAnimProgReadScript(path, &permbuffer_ptr, permbuffer_end, (i32)DEFAULTFPS) == NULL) {
            NuTexAnimScriptMissing(path);
        }
    }
    permbuffer_ptr.addr = (permbuffer_ptr.addr + 15) & ~15u;
}

u32 texanimbits = 0;

void SetTexAnimSignals() {
    NuTexAnimSetSignals(texanimbits);
}

i32 Draw3DObject(WORLDINFO *world, i32 object_index, NUVEC *position, u16 x_rotation, u16 y_rotation, u16 z_rotation, float scale_x,
                 float scale_y, float scale_z, i32 rotate_order) {
    if (object_index == -1) {
        return 1;
    }
    if (world == NULL) {
        world = WorldInfo_CurrentlyActive();
    }
    if (world == NULL) {
        return 1;
    }
    if (world->level_objects[object_index].active != 0 && (scale_x != 0.0f || scale_y != 0.0f || scale_z != 0.0f)) {
        NUVEC scale = {scale_x, scale_y, scale_z};
        NUMTX matrix;
        NuMtxSetScale(&matrix, &scale);
        RotateGameMatrix(&matrix, rotate_order, x_rotation, y_rotation, z_rotation);
        NuMtxTranslate(&matrix, position);
        return NuSpecialDrawAt(&world->level_objects[object_index].special, &matrix);
    }
    return 0;
}

i32 Draw3DObjectMtx(WORLDINFO *world, i32 object_id, NUMTX *matrix) {
    if (object_id == -1) {
        return 1;
    }
    if (world == NULL) {
        world = WorldInfo_CurrentlyActive();
        if (world == NULL) {
            return 1;
        }
    }
    if (world->level_objects[object_id].active != 0) {
        return NuSpecialDrawAt(&world->level_objects[object_id].special, matrix);
    }
    return 0;
}

i32 DrawPanel3DObject(f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, u16 rotate_x, u16 rotate_y, u16 rotate_z,
                      nuhspecial_s *special, i32 rotate_order, f32 alpha) {
    if (alpha > 0.0f && special != NULL && NuSpecialExistsFn(special) != 0 && (scale_x != 0.0f || scale_y != 0.0f || scale_z != 0.0f)) {
        NUVEC scale = {scale_x, scale_y, scale_z};
        NUMTX matrix;
        NuMtxSetScale(&matrix, &scale);
        RotateGameMatrix(&matrix, rotate_order, rotate_x, rotate_y, rotate_z);
        matrix.translation.x = x * PANEL3DMULX;
        matrix.translation.y = y * PANEL3DMULY;
        matrix.translation.z = z;
        NuMtxMulVU0(&matrix, &matrix, NuCameraGetMtx());
        NuSpecialDrawAtAlpha(special, &matrix, alpha);
    }
    return 0;
}

i32 DrawPanel3DObjectNoAlpha(f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, u16 rotate_x, u16 rotate_y, u16 rotate_z,
                             nuhspecial_s *special, i32 rotate_order) {
    if (special != NULL && NuSpecialExistsFn(special) != 0 && (scale_x != 0.0f || scale_y != 0.0f || scale_z != 0.0f)) {
        NUVEC scale = {scale_x, scale_y, scale_z};
        NUMTX matrix;
        NuMtxSetScale(&matrix, &scale);
        RotateGameMatrix(&matrix, rotate_order, rotate_x, rotate_y, rotate_z);
        matrix.translation.x = x * PANEL3DMULX;
        matrix.translation.y = y * PANEL3DMULY;
        matrix.translation.z = z;
        NuMtxMulVU0(&matrix, &matrix, NuCameraGetMtx());
        NuSpecialDrawAt(special, &matrix);
    }
    return 0;
}

i32 DrawPanel3DObjectMtx(nuhspecial_s *special, NUMTX *matrix, f32 alpha) {
    if (!(alpha <= 0.0f) && special != NULL && NuSpecialExistsFn(special) != 0) {
        NuMtxMulVU0(matrix, matrix, NuCameraGetMtx());
        NuSpecialDrawAtAlpha(special, matrix, alpha);
    }
    return 0;
}

i32 DrawPanel3DObjectMtxNoAlpha(nuhspecial_s *special, NUMTX *matrix) {
    if (special == NULL || NuSpecialExistsFn(special) == 0) {
        return 0;
    }
    NuMtxMulVU0(matrix, matrix, NuCameraGetMtx());
    return NuSpecialDrawAt(special, matrix);
}

PLAYERCHARACTERCONFIG *dco_gcdata = 0;
CHARACTER_MODEL_LAYERS *dco_cmodel = 0;
i32 dco_wearinghat = 0;
i32 dco_reflectaxis = 0;
u16 dco_prerotatez = 0;
i32 dco_locatorposonly = 0;
void (*DisguiseAdjustFn)(i32, i32, NUVEC *, NUVEC *) = 0;
NUMTL *SolidMtl = 0;
NUMTL *ZipUpLineMaterial = 0;

void DrawObjectOnCharacter(WORLDINFO *world, GAMEOBJECT *object, i32 object_id, nuhspecial_s *special, i32 locator, i32 second_locator,
                           NUMTX *joints, i32 reflect, u32 layers, NUMTX *rotation, NUVEC *translation, f32 alpha, f32 scale) {
    i32 position_only = dco_locatorposonly;
    u16 rotate_z;
    i32 id;
    i32 axis;
    i32 hat;
    i32 use_alpha;
    f32 plane;
    CHARACTER_MODEL_LAYERS *model;
    NUMTX matrix;
    NUMTX reflected;
    NUVEC adjustment;
    NUVEC offset;
    dco_locatorposonly = 0;
    rotate_z = dco_prerotatez;
    dco_prerotatez = 0;
    if (object != NULL) {
        id = object->id;
        plane = object->reflection_height;
        model = object->character_model;
        hat = object->helmet;
        axis = object->reflection_enabled;
    } else {
        id = dco_id;
        if (id == -1 || dco_gcdata == NULL || (model = dco_cmodel) == NULL) {
            return;
        }
        hat = dco_wearinghat;
        plane = dco_reflectcoord;
        axis = dco_reflectaxis;
    }
    dco_id = -1;
    dco_reflectcoord = 2000000.0f;
    dco_gcdata = NULL;
    dco_cmodel = NULL;
    dco_wearinghat = 0;
    dco_reflectaxis = 0;
    if (world == NULL) {
        world = WorldInfo_CurrentlyActive();
    }
    if (object_id != -1) {
        if (!world->level_objects[object_id].active) {
            return;
        }
    } else if (special == NULL || !NuSpecialExistsFn(special)) {
        return;
    }
    if (locator == -1 || model->points_of_interest[locator] == NULL) {
        return;
    }
    if (position_only) {
        NuMtxSetTranslation(&matrix, &joints[locator].translation);
    } else {
        matrix = joints[locator];
    }
    if (second_locator != -1 && model->points_of_interest[second_locator] != NULL) {
        NUVEC position = matrix.translation;
        if (!position_only) {
            NUMTX first = matrix;
            NUMTX second = joints[second_locator];
            first.m30 = first.m31 = first.m32 = 0.0f;
            second.m30 = second.m31 = second.m32 = 0.0f;
            QuatInterpolateRotationMatrix(&matrix, &first, &second, 0.5f);
        }
        matrix.m30 = (f64)(position.x + joints[second_locator].m30) * 0.5;
        matrix.m31 = (f64)(position.y + joints[second_locator].m31) * 0.5;
        matrix.m32 = (f64)(position.z + joints[second_locator].m32) * 0.5;
    }
    if (rotate_z != 0) {
        NuMtxPreRotateZ(&matrix, rotate_z);
    }
    if (object_id != -1 && object_id == CutSceneSys->object_id && DisguiseAdjustFn != NULL) {
        DisguiseAdjustFn(id, hat, &adjustment, &offset);
        if (adjustment.x != 1.0f || adjustment.y != 1.0f || adjustment.z != 1.0f) {
            NuMtxPreScale(&matrix, &adjustment);
        }
        if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f) {
            NuMtxPreTranslate(&matrix, &offset);
        }
    }
    if (rotation != NULL) {
        NUVEC position = matrix.translation;
        NuMtxMulR(&matrix, rotation, &matrix);
        matrix.translation = position;
    }
    if (translation != NULL) {
        NuMtxTranslate(&matrix, translation);
    }
    use_alpha = 0;
    if (object_id != -1) {
        special = &world->level_objects[object_id].special;
        if (ObjTabList != NULL) {
            use_alpha = ObjTabList[object_id].use_alpha;
        }
    }
    if (scale != 1.0f) {
        NuMtxPreScaleU(&matrix, scale);
    }
    if (use_alpha) {
        NuSpecialDrawAtAlpha(special, &matrix, alpha);
    } else {
        NuSpecialDrawAt(special, &matrix);
    }
    if (reflect && MatrixReflection(&matrix, axis, plane, world->current_level->reflection_y, &reflected)) {
        NuRndrStartReflectionRender(0);
        if (use_alpha) {
            NuSpecialDrawAtAlpha(special, &reflected, alpha);
        } else {
            NuSpecialDrawAt(special, &reflected);
        }
        NuRndrEndReflectionRender();
    }
}

void CreateUsefulMaterials(void) {
    SolidMtl = NuMtlCreate(1);
    SolidMtl->attribs.word &= 0xffff3fffu;
    SolidMtl->attribs.word &= 0xfffffff0u;
    SolidMtl->attribs.word |= 0x40000u;
    NuMtlUpdate(SolidMtl);
    ZipUpLineMaterial = NuMtlCreate3D(1);
    ZipUpLineMaterial->attribs.word &= 0xffff3fffu;
    ZipUpLineMaterial->attribs.word &= 0xfffffff0u;
    ZipUpLineMaterial->attribs.word |= 0x40000u;
    NuMtlUpdate(ZipUpLineMaterial);
}

void IncreaseScore(u32 *total, u64 amount, i32 apply_multiplier) {
    u64 score;
    if (apply_multiplier != 0 && BonusArea == 0) {
        if (Cheats_CheckFlags(CHEAT_SCORE_X2) != 0) {
            amount *= 2;
        }
        if (Cheats_CheckFlags(CHEAT_SCORE_X4) != 0) {
            amount *= 4;
        }
        if (Cheats_CheckFlags(CHEAT_SCORE_X6) != 0) {
            amount *= 6;
        }
        if (Cheats_CheckFlags(CHEAT_SCORE_X8) != 0) {
            amount *= 8;
        }
        if (Cheats_CheckFlags(CHEAT_SCORE_X10) != 0) {
            amount *= 10;
        }
    }
    score = *total;
    score += amount;
    if (score > 4000000000ULL) {
        score = 4000000000ULL;
    }
    *total = (u32)score;
}

static void UtilitiesMtxSetIdentity(NUMTX *matrix) {
    ReflectionCopyMatrix(matrix, &ANI3_EVAL_IDENTITY_MATRIX);
}

f32 FindReflectionNoPlatforms(NUVEC *position) {
    f32 height;
    i32 material;
    NewTerrPlatformsOff();
    height = NewShadowEx(position, 0.0f, 5.0f, 5.0f, -1);
    if (height != 2000000.0) {
        material = ShadowInfo();
        if ((u32)material <= 31u && (TerSurface[material].flags & TERSURFACE_REFLECTIVE) != 0) {
            return height;
        }
    }
    return 2000000.0f;
}

void InitSplinePosition(SPLINEPOS *position, NUGSPLINE *spline, f32 distance, i32 looping) {
    NUVEC offset;
    NUVEC *first;
    NUVEC *second;

    if (position == NULL) {
        return;
    }
    memset(position, 0, sizeof(*position));
    if (spline == NULL || spline->length <= 1) {
        return;
    }
    position->spline = spline;
    position->looping = (i8)looping;
    first = (NUVEC *)((u8 *)(spline)->pts + 0 * (spline)->pt_size);
    second = (NUVEC *)((u8 *)(spline)->pts + 1 * (spline)->pt_size);
    position->segment_length = NuVecDist(second, first, &offset);
    if (distance > 0.0f) {
        MoveSplinePosition(position, distance);
    } else {
        position->position = *first;
        position->along = 0.0f;
    }
}

void SetAnimFrame(struct nuhspecial_s *special, f32 frame) {
    NUMTX matrix;
    NUINSTANIM *instance_animation;
    f32 **animation;
    NUMTX *instance_matrix;
    f32 end_frame;
    if (NuSpecialExistsFn(special) == 0) {
        return;
    }
    UtilitiesMtxSetIdentity(&matrix);
    instance_animation = (NUINSTANIM *)NuSpecialGetInstAnim(special);
    if (instance_animation == NULL) {
        return;
    }
    if (special->scene->instance_animation_data[instance_animation->animation_index] == NULL) {
        return;
    }
    animation = (f32 **)&special->scene->instance_animation_data[instance_animation->animation_index];
    end_frame = **animation;
    if ((f64)frame == 1000000000.0) {
        frame = end_frame;
    }
    if (!(frame >= 1.0f && frame <= end_frame)) {
        return;
    }
    if (*animation != NULL) {
        NuAnimData2CalcMatrix((ANI3_HEADER *)*animation, 0, frame, &matrix);
    }
    instance_animation->matrix = matrix;
    instance_matrix = NuSpecialGetInstanceMtx(special);
    instance_animation->matrix.m30 = instance_matrix->m30;
    instance_animation->matrix.m31 = instance_matrix->m31;
    instance_animation->matrix.m32 = instance_matrix->m32;
    instance_animation->ltime = frame;
}
