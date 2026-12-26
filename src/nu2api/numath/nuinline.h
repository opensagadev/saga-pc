#pragma once

#include "legoapi/render/fx/game_deb.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/numath/nuang.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/nuvec4.h"

/* The inline helpers of the SDK headers. Each compiland keeps its own copy of the ones it uses, in this order and in
 * front of the functions of the other headers, so a unit includes this header first. */
#ifdef __cplusplus

/* Error report, warning and debug message, empty in the release build. Most calls vanish with their
 * text there, others keep pushing the values. The texts are lost: a call gives __FUNCTION__ or only the conversions. */
static void NuError(const char *format, ...) {
}

static void NuWarning(const char *format, ...) {
}

static void NuDebugMsg(const char *format, ...) {
}

static inline void NuMtxLookAtD3DInline(NUMTX *view, NUVEC *eye, NUVEC *target, NUVEC *up) {
    NuMtxLookAtD3D(view, eye, target, up);
}

static inline void NuMtxGetPerspectiveInline(NUMTX *matrix, f32 *fov, f32 *aspect, f32 *near_z, f32 *far_z) {
    NuMtxGetPerspectiveD3D(matrix, fov, aspect, near_z, far_z);
}

static inline i32 NuRndrIsScreenGrabbing(void) {
    return NuRndrDoingScreenGrab;
}

static inline f32 NuFabs(f32 f) {
    f32 rv;

    *(i32 *)&rv = *(i32 *)&f & 0x7fffffff;
    return rv;
}

/* 0 when either operand is 0. */
static inline f32 NuFdiv(f32 a, f32 b) {
    if (a == 0.0f || b == 0.0f) {
        return 0.0f;
    }
    return a / b;
}

/* Signed difference of two 16-bit angles, in -0x8000..0x7fff. */
static inline i32 NuAngDifference(i32 from, i32 to) {
    i32 difference = (from - to) & 0xffff;
    if (difference >= 0x8000) {
        difference -= 0x10000;
    }
    return difference;
}

/* NuASin polynomial; this unit carries its own instance. */
static inline i16 NuASinInline(f32 sin) {
    f32 abs;
    f32 sqrt;
    f32 reduced;
    f32 upper_sign;
    f32 sign;
    f32 base;

    abs = NuFabs(sin);
    sqrt = NuFsqrt(1.0f - sin * sin);

    reduced = MIN(sqrt, abs);

    upper_sign = MAX(MIN((abs - 0.70710677f) * 3.40282e+38f, 1.0f), -1.0f);

    sign = MIN(sin * 3.40282e+38f, 1.0f);
    sign = MAX(sign, -1.0f);

    base = upper_sign * sign + sign;

    return ((f64)(NEG_3_OVER_40 * POW2(upper_sign * sign * reduced) * POW3(upper_sign * sign * reduced)) +
            (base * 0.785398f + (-1.0f * (upper_sign * sign * reduced)) +
             (f64)(NEG_1_OVER_6 * (upper_sign * sign * reduced) * POW2(upper_sign * sign * reduced))) +
            (f64)(NEG_5_OVER_112 * POW3(upper_sign * sign * reduced) * POW4(upper_sign * sign * reduced)) +
            (f64)(NEG_35_OVER_1152 * POW4(upper_sign * sign * reduced) * POW5(upper_sign * sign * reduced))) *
           10430.4f;
}

static inline i16 NuACosInline(f32 cos) {
    return 0x4000 - NuASinInline(cos);
}

static inline void NuMtxSetRotationXYInline(NUMTX *matrix, NUANG x, NUANG y) {
    NUANGVEC angles;
    angles.x = x;
    angles.y = y;
    NuMtxSetRotationXYVU0(matrix, &angles);
}

static inline void NuVecZero(NUVEC *v) {
    v->x = v->y = v->z = 0.0f;
}

/* Mirrors a matrix through the z plane on both sides (the legacy animation curves are left-handed). */
static inline void NuMtxFlipZ(NUMTX *matrix) {
    matrix->m02 = -matrix->m02;
    matrix->m12 = -matrix->m12;
    matrix->m20 = -matrix->m20;
    matrix->m21 = -matrix->m21;
    matrix->m23 = -matrix->m23;
    matrix->m32 = -matrix->m32;
}

/* The light setters keep the PC lighting state and the pixel shader constants in step. */
static inline void NuSetDirectionalLights(NUVEC *direction0, NUVEC *colour0, NUVEC *direction1, NUVEC *colour1, NUVEC *direction2,
                                          NUVEC *colour2) {
    PCGlobalLightingState.direction[0] = *direction0;
    PCGlobalLightingState.direction[1] = *direction1;
    PCGlobalLightingState.direction[2] = *direction2;
    PCGlobalLightingState.intensity[0] = *colour0;
    PCGlobalLightingState.intensity[1] = *colour1;
    PCGlobalLightingState.intensity[2] = *colour2;
    NuRndrSetDirectionalLightsPS(direction0, colour0, direction1, colour1, direction2, colour2);
}

static inline i32 NuSetAmbientLight(NUVEC *ambient) {
    PCGlobalLightingState.ambient = *ambient;
    return NuRndrSetAmbientLightPS(ambient);
}

static inline void NuSetSpecularLight(const NUVEC *direction, const NUVEC4 *intensity) {
    if (direction != NULL) {
        PCGlobalLightingState.specular_direction = *direction;
        PCGlobalLightingState.specular_direction_missing = 0;
    } else {
        PCGlobalLightingState.specular_direction_missing = 1;
    }
    if (intensity != NULL) {
        PCGlobalLightingState.specular_intensity = *intensity;
        PCGlobalLightingState.specular_intensity_present = 1;
    } else {
        PCGlobalLightingState.specular_intensity_present = 0;
    }
    NuRndrSetSpecularLightPS(direction, intensity);
}

static inline void NuVec4Abs(NUVEC4 *destination, NUVEC4 *source) {
    NU_FABS_STORE(destination->x, source->x);
    NU_FABS_STORE(destination->y, source->y);
    NU_FABS_STORE(destination->z, source->z);
    NU_FABS_STORE(destination->w, source->w);
}

static inline void NuVec4Copy(NUVEC4 *destination, const NUVEC4 *source) {
    destination->x = source->x;
    destination->y = source->y;
    destination->z = source->z;
    destination->w = source->w;
}

SAGA_DEFINE_VUVEC_SET()

static inline void NuVec4SetOrigin(NUVEC4 &origin) {
    origin.x = 0.0f;
    origin.y = 0.0f;
    origin.z = 0.0f;
    origin.w = 1.0f;
}

static inline void NuVecAddInline(NUVEC &sum, const NUVEC &a, const NUVEC &b) {
    sum.x = a.x + b.x;
    sum.y = a.y + b.y;
    sum.z = a.z + b.z;
}

static inline void NuVecSubInline(NUVEC &difference, const NUVEC &a, const NUVEC &b) {
    difference.x = a.x - b.x;
    difference.y = a.y - b.y;
    difference.z = a.z - b.z;
}

static inline void NuVecScaleInline(NUVEC &product, const NUVEC &v, f32 scale) {
    product.x = v.x * scale;
    product.y = v.y * scale;
    product.z = v.z * scale;
}

static inline void NuVecNegInline(NUVEC *destination, const NUVEC *source) {
    destination->x = -source->x;
    destination->y = -source->y;
    destination->z = -source->z;
}

/* Unit-length copy of a direction, as a point (w = 1). */
static inline void NuVec4NormaliseXYZ(NUVEC4 &destination, NUVEC4 &source) {
    NuVecNorm(&destination.xyz, &source.xyz);
    destination.w = 1.0f;
}

static inline void NuVec4CrossXYZ(NUVEC *dst, const NUVEC4 &a, const NUVEC4 &b) {
    NuVecCross(dst, &a.xyz, &b.xyz);
}

static inline void NuMtxCopyInline(NUMTX *destination, const NUMTX *source) {
    NuVec4Copy(&destination->rows[0], &source->rows[0]);
    NuVec4Copy(&destination->rows[1], &source->rows[1]);
    NuVec4Copy(&destination->rows[2], &source->rows[2]);
    NuVec4Copy(&destination->rows[3], &source->rows[3]);
}

static inline void NuMtxSetRotationXInline(NUMTX *matrix, NUANG angle) {
    f32 cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    f32 sine = NuTrigTable[(angle >> 1) & 0x7fff];
    NuVec4Copy(&matrix->rows[0], &ANI3_EVAL_IDENTITY_MATRIX.rows[0]);
    matrix->m10 = 0.0f;
    matrix->m11 = cosine;
    matrix->m12 = sine;
    matrix->m13 = 0.0f;
    matrix->m20 = 0.0f;
    matrix->m21 = -sine;
    matrix->m22 = cosine;
    matrix->m23 = 0.0f;
    NuVec4Copy(&matrix->rows[3], &ANI3_EVAL_IDENTITY_MATRIX.rows[3]);
}

static inline void NuMtxSetRotationYInline(NUMTX *matrix, NUANG angle) {
    f32 cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    f32 sine = NuTrigTable[(angle >> 1) & 0x7fff];
    matrix->m00 = cosine;
    matrix->m01 = 0.0f;
    matrix->m02 = -sine;
    matrix->m03 = 0.0f;
    NuVec4Copy(&matrix->rows[1], &ANI3_EVAL_IDENTITY_MATRIX.rows[1]);
    matrix->m20 = sine;
    matrix->m21 = 0.0f;
    matrix->m22 = cosine;
    matrix->m23 = 0.0f;
    NuVec4Copy(&matrix->rows[3], &ANI3_EVAL_IDENTITY_MATRIX.rows[3]);
}

static inline void NuMtxRotateXInline(NUMTX *matrix, NUANG angle) {
    f32 cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    f32 sine = NuTrigTable[(angle >> 1) & 0x7fff];
    f32 m01 = matrix->m01;
    f32 m11 = matrix->m11;
    f32 m21 = matrix->m21;
    f32 m31 = matrix->m31;

    matrix->m01 = (m01 * cosine) - (matrix->m02 * sine);
    matrix->m02 = (m01 * sine) + (matrix->m02 * cosine);
    matrix->m11 = (m11 * cosine) - (matrix->m12 * sine);
    matrix->m12 = (m11 * sine) + (matrix->m12 * cosine);
    matrix->m21 = (m21 * cosine) - (matrix->m22 * sine);
    matrix->m22 = (m21 * sine) + (matrix->m22 * cosine);
    matrix->m31 = (m31 * cosine) - (matrix->m32 * sine);
    matrix->m32 = (m31 * sine) + (matrix->m32 * cosine);
}

static inline void NuMtxRotateYInline(NUMTX *matrix, NUANG angle) {
    f32 cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    f32 sine = NuTrigTable[(angle >> 1) & 0x7fff];
    f32 m00 = matrix->m00;
    f32 m10 = matrix->m10;
    f32 m20 = matrix->m20;
    f32 m30 = matrix->m30;

    matrix->m00 = m00 * cosine + matrix->m02 * sine;
    matrix->m02 = matrix->m02 * cosine - m00 * sine;
    matrix->m10 = m10 * cosine + matrix->m12 * sine;
    matrix->m12 = matrix->m12 * cosine - m10 * sine;
    matrix->m20 = m20 * cosine + matrix->m22 * sine;
    matrix->m22 = matrix->m22 * cosine - m20 * sine;
    matrix->m30 = m30 * cosine + matrix->m32 * sine;
    matrix->m32 = matrix->m32 * cosine - m30 * sine;
}

static inline void NuMtxRotateZInline(NUMTX *matrix, NUANG angle) {
    f32 cosine = NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff];
    f32 sine = NuTrigTable[(angle >> 1) & 0x7fff];
    f32 m00 = matrix->m00;
    f32 m10 = matrix->m10;
    f32 m20 = matrix->m20;
    f32 m30 = matrix->m30;

    matrix->m00 = (m00 * cosine) - (matrix->m01 * sine);
    matrix->m01 = (m00 * sine) + (matrix->m01 * cosine);
    matrix->m10 = (m10 * cosine) - (matrix->m11 * sine);
    matrix->m11 = (m10 * sine) + (matrix->m11 * cosine);
    matrix->m20 = (m20 * cosine) - (matrix->m21 * sine);
    matrix->m21 = (m20 * sine) + (matrix->m21 * cosine);
    matrix->m30 = (m30 * cosine) - (matrix->m31 * sine);
    matrix->m31 = (m30 * sine) + (matrix->m31 * cosine);
}
#endif
