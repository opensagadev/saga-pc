#pragma once

/* The level editor's VuVec and VuMtx helpers. */

#include "editor/edcommon.h"
#include "editor/edvubase.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nucore/NuDynamicLight.h"
#include "nu2api/nucore/vuvecset.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/nustencilshadows_PC.h"

#ifdef __cplusplus
/* VuVec assignment copies the four floats one by one. */
inline VuVec &VuVec::operator=(const VuVec &other) {
    VuVecCopy(*this, other);
    return *this;
}

/* The origin as a point: 0 0 0 1. */
static inline void VuVecSetOrigin(VuVec &v) {
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 0.0f;
    v.w = 1.0f;
}

static inline void VuVecAdd(VuVec &sum, const VuVec &a, const VuVec &b) {
    sum.x = a.x + b.x;
    sum.y = a.y + b.y;
    sum.z = a.z + b.z;
}

static inline void VuVecSub(VuVec &difference, const VuVec &a, const VuVec &b) {
    difference.x = a.x - b.x;
    difference.y = a.y - b.y;
    difference.z = a.z - b.z;
}

static inline void VuVecScale(VuVec &product, const VuVec &a, f32 scale) {
    product.x = a.x * scale;
    product.y = a.y * scale;
    product.z = a.z * scale;
}

inline VuVec VuVec::operator+(const VuVec &other) const {
    VuVec sum;
    VuVecAdd(sum, *this, other);
    return sum;
}

inline VuVec VuVec::operator-(const VuVec &other) const {
    VuVec difference;
    VuVecSub(difference, *this, other);
    return difference;
}

inline VuVec VuVec::operator*(f32 scale) const {
    VuVec product;
    VuVecScale(product, *this, scale);
    return product;
}

inline VuVec &VuVec::operator+=(const VuVec &other) {
    VuVecAdd(*this, *this, other);
    return *this;
}

/* Unit-length copy of a direction, as a point (w = 1). */
static inline void VuVecNormalise(VuVec &destination, VuVec &source) {
    NuVecNorm(&destination.xyz, &source.xyz);
    destination.w = 1.0f;
}

static inline f32 VuVecDot(const VuVec &a, const VuVec &b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline f32 VuVecLengthSq(const VuVec &v) {
    return VuVecDot(v, v);
}

static inline f32 VuVecLength(const VuVec &v) {
    f32 length_squared = VuVecLengthSq(v);
    return NuFsqrt(length_squared);
}

static inline void VuMtxCopy(VuMtx &destination, const VuMtx &source) {
    destination.matrix.m00 = source.matrix.m00;
    destination.matrix.m01 = source.matrix.m01;
    destination.matrix.m02 = source.matrix.m02;
    destination.matrix.m03 = source.matrix.m03;
    destination.matrix.m10 = source.matrix.m10;
    destination.matrix.m11 = source.matrix.m11;
    destination.matrix.m12 = source.matrix.m12;
    destination.matrix.m13 = source.matrix.m13;
    destination.matrix.m20 = source.matrix.m20;
    destination.matrix.m21 = source.matrix.m21;
    destination.matrix.m22 = source.matrix.m22;
    destination.matrix.m23 = source.matrix.m23;
    destination.matrix.m30 = source.matrix.m30;
    destination.matrix.m31 = source.matrix.m31;
    destination.matrix.m32 = source.matrix.m32;
    destination.matrix.m33 = source.matrix.m33;
}

static inline void VuVecMtxTransform(VuVec &result, VuVec &v, NUMTX *matrix) {
    NuVecMtxTransform(&result.xyz, &v.xyz, matrix);
}

/* Rotates a direction by the matrix's 3x3 part. */
static inline void VuMtxRotateVec(VuVec &result, const VuVec &v, const VuMtx &matrix) {
    f32 x = (v.x * matrix.matrix.m00) + (v.y * matrix.matrix.m10) + (v.z * matrix.matrix.m20);
    f32 y = (v.x * matrix.matrix.m01) + (v.y * matrix.matrix.m11) + (v.z * matrix.matrix.m21);
    result.z = (v.x * matrix.matrix.m02) + (v.y * matrix.matrix.m12) + (v.z * matrix.matrix.m22);
    result.x = x;
    result.y = y;
}

/* A scaling matrix with the vector's components on the diagonal. */
/* Rotates a direction by the transpose of the matrix's 3x3 part. */
static inline void VuMtxInvRotateVec(VuMtx &matrix, VuVec &v, VuVec &result) {
    NuVecInvMtxRotate(&result.xyz, &v.xyz, &matrix.matrix);
}

static inline void VuMtxSetScale(VuMtx &matrix, const VuVec &scale) {
    f32 value;
    matrix.matrix.m00 = scale.x;
    matrix.matrix.m01 = 0.0f;
    matrix.matrix.m02 = 0.0f;
    matrix.matrix.m03 = 0.0f;
    value = scale.y;
    matrix.matrix.m10 = 0.0f;
    matrix.matrix.m11 = value;
    matrix.matrix.m12 = 0.0f;
    matrix.matrix.m13 = 0.0f;
    value = scale.z;
    matrix.matrix.m20 = 0.0f;
    matrix.matrix.m21 = 0.0f;
    matrix.matrix.m22 = value;
    matrix.matrix.m23 = 0.0f;
    value = scale.w;
    matrix.matrix.m30 = 0.0f;
    matrix.matrix.m31 = 0.0f;
    matrix.matrix.m32 = 0.0f;
    matrix.matrix.m33 = value;
}

/* Copies the point into the translation row, then forces its w to 1. */
static inline void VuMtxSetTranslation(VuMtx &matrix, const VuVec &translation) {
    matrix.GetRow(3) = translation;
    matrix.GetRow(3).w = 1.0f;
}

/* result = a * b over the 3x4 affine part; the result's last column is 0 0 0 1. */
static inline void VuMtxMul(const VuMtx &a, const VuMtx &b, VuMtx &result) {
    VuMtx product;
    product.matrix.m00 =
        (a.matrix.m00 * b.matrix.m00) + (a.matrix.m01 * b.matrix.m10) + (a.matrix.m02 * b.matrix.m20) + (a.matrix.m03 * b.matrix.m30);
    product.matrix.m01 =
        (a.matrix.m00 * b.matrix.m01) + (a.matrix.m01 * b.matrix.m11) + (a.matrix.m02 * b.matrix.m21) + (a.matrix.m03 * b.matrix.m31);
    product.matrix.m02 =
        (a.matrix.m00 * b.matrix.m02) + (a.matrix.m01 * b.matrix.m12) + (a.matrix.m02 * b.matrix.m22) + (a.matrix.m03 * b.matrix.m32);
    product.matrix.m03 = 0.0f;
    product.matrix.m10 =
        (a.matrix.m10 * b.matrix.m00) + (a.matrix.m11 * b.matrix.m10) + (a.matrix.m12 * b.matrix.m20) + (a.matrix.m13 * b.matrix.m30);
    product.matrix.m11 =
        (a.matrix.m10 * b.matrix.m01) + (a.matrix.m11 * b.matrix.m11) + (a.matrix.m12 * b.matrix.m21) + (a.matrix.m13 * b.matrix.m31);
    product.matrix.m12 =
        (a.matrix.m10 * b.matrix.m02) + (a.matrix.m11 * b.matrix.m12) + (a.matrix.m12 * b.matrix.m22) + (a.matrix.m13 * b.matrix.m32);
    product.matrix.m13 = 0.0f;
    product.matrix.m20 =
        (a.matrix.m20 * b.matrix.m00) + (a.matrix.m21 * b.matrix.m10) + (a.matrix.m22 * b.matrix.m20) + (a.matrix.m23 * b.matrix.m30);
    product.matrix.m21 =
        (a.matrix.m20 * b.matrix.m01) + (a.matrix.m21 * b.matrix.m11) + (a.matrix.m22 * b.matrix.m21) + (a.matrix.m23 * b.matrix.m31);
    product.matrix.m22 =
        (a.matrix.m20 * b.matrix.m02) + (a.matrix.m21 * b.matrix.m12) + (a.matrix.m22 * b.matrix.m22) + (a.matrix.m23 * b.matrix.m32);
    product.matrix.m23 = 0.0f;
    product.matrix.m30 =
        (a.matrix.m30 * b.matrix.m00) + (a.matrix.m31 * b.matrix.m10) + (a.matrix.m32 * b.matrix.m20) + (a.matrix.m33 * b.matrix.m30);
    product.matrix.m31 =
        (a.matrix.m30 * b.matrix.m01) + (a.matrix.m31 * b.matrix.m11) + (a.matrix.m32 * b.matrix.m21) + (a.matrix.m33 * b.matrix.m31);
    product.matrix.m32 =
        (a.matrix.m30 * b.matrix.m02) + (a.matrix.m31 * b.matrix.m12) + (a.matrix.m32 * b.matrix.m22) + (a.matrix.m33 * b.matrix.m32);
    product.matrix.m33 = 1.0f;
    VuMtxCopy(result, product);
}

inline VuMtx &VuMtx::operator=(const VuMtx &other) {
    VuMtxCopy(*this, other);
    return *this;
}

/* Rotate every row of the matrix about one axis by a 16-bit angle. */
static inline void VuMtxRotateX(VuMtx &matrix, i32 angle) {
    f32 cosine = NuTrigTable[(angle + 0x4000) >> 1 & 0x7fff];
    f32 sine = NuTrigTable[angle >> 1 & 0x7fff];
    f32 y0 = matrix.matrix.m01;
    f32 y1 = matrix.matrix.m11;
    f32 y2 = matrix.matrix.m21;
    f32 y3 = matrix.matrix.m31;
    matrix.matrix.m01 = (y0 * cosine) - (matrix.matrix.m02 * sine);
    matrix.matrix.m02 = (matrix.matrix.m02 * cosine) + (y0 * sine);
    matrix.matrix.m11 = (y1 * cosine) - matrix.matrix.m12 * sine;
    matrix.matrix.m12 = matrix.matrix.m12 * cosine + y1 * sine;
    matrix.matrix.m21 = y2 * cosine - matrix.matrix.m22 * sine;
    matrix.matrix.m22 = matrix.matrix.m22 * cosine + y2 * sine;
    matrix.matrix.m31 = (y3 * cosine) - (matrix.matrix.m32 * sine);
    matrix.matrix.m32 = matrix.matrix.m32 * cosine + y3 * sine;
}

static inline void VuMtxRotateY(VuMtx &matrix, i32 angle) {
    f32 cosine = NuTrigTable[(angle + 0x4000) >> 1 & 0x7fff];
    f32 sine = NuTrigTable[angle >> 1 & 0x7fff];
    f32 x0 = matrix.matrix.m00;
    f32 x1 = matrix.matrix.m10;
    f32 x2 = matrix.matrix.m20;
    f32 x3 = matrix.matrix.m30;
    matrix.matrix.m00 = x0 * cosine + matrix.matrix.m02 * sine;
    matrix.matrix.m02 = matrix.matrix.m02 * cosine - x0 * sine;
    matrix.matrix.m10 = x1 * cosine + matrix.matrix.m12 * sine;
    matrix.matrix.m12 = matrix.matrix.m12 * cosine - x1 * sine;
    matrix.matrix.m20 = x2 * cosine + matrix.matrix.m22 * sine;
    matrix.matrix.m22 = matrix.matrix.m22 * cosine - x2 * sine;
    matrix.matrix.m30 = x3 * cosine + matrix.matrix.m32 * sine;
    matrix.matrix.m32 = matrix.matrix.m32 * cosine - x3 * sine;
}

static inline void VuMtxRotateZ(VuMtx &matrix, i32 angle) {
    f32 cosine = NuTrigTable[(angle + 0x4000) >> 1 & 0x7fff];
    f32 sine = NuTrigTable[angle >> 1 & 0x7fff];
    f32 x0 = matrix.matrix.m00;
    f32 x1 = matrix.matrix.m10;
    f32 x2 = matrix.matrix.m20;
    f32 x3 = matrix.matrix.m30;
    matrix.matrix.m00 = (x0 * cosine) - (matrix.matrix.m01 * sine);
    matrix.matrix.m01 = (x0 * sine) + (matrix.matrix.m01 * cosine);
    matrix.matrix.m10 = x1 * cosine - matrix.matrix.m11 * sine;
    matrix.matrix.m11 = x1 * sine + matrix.matrix.m11 * cosine;
    matrix.matrix.m20 = x2 * cosine - matrix.matrix.m21 * sine;
    matrix.matrix.m21 = x2 * sine + matrix.matrix.m21 * cosine;
    matrix.matrix.m30 = (x3 * cosine) - (matrix.matrix.m31 * sine);
    matrix.matrix.m31 = x3 * sine + matrix.matrix.m31 * cosine;
}

inline void VuVec::SetOrigin() {
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    w = 1.0f;
}

inline void VuVec::SetUnitX() {
    x = 1.0f;
    y = 0.0f;
    z = 0.0f;
    w = 1.0f;
}

inline void VuVec::SetUnitY() {
    x = 0.0f;
    y = 1.0f;
    z = 0.0f;
    w = 1.0f;
}

inline void VuVec::SetUnitZ() {
    x = 0.0f;
    y = 0.0f;
    z = 1.0f;
    w = 1.0f;
}

f32 &VuVec::Component(i32 index) {
    return (&x)[index];
}

inline VuVec VuVec::DividedBy(f32 value) const {
    VuVec result;
    f32 inverse = 1.0f / value;
    result.x = x * inverse;
    result.y = y * inverse;
    result.z = z * inverse;
    return result;
}

inline f32 VuVec::DotPc(const VuVec &other) const {
    return other.x * x + other.y * y + other.z * z;
}

/* A scaling matrix with the vector's components on the diagonal. */
inline void VuMtx::SetScale(const VuVec &scale) {
    VuMtxSetScale(*this, scale);
}

inline VuVec &VuMtx::operator[](i32 row) {
    return GetRow(row);
}

inline VuMtx VuMtx::operator*(const VuMtx &other) const {
    VuMtx product;
    VuMtxMul(*this, other, product);
    return product;
}

extern "C" void fun_006b8500(void) {
}

extern "C" {
    static void EdDrawSetVertexColour(i32 colour) {
        i32 converted;
        if (NuPrimNeedsOverbrightening != 0) {
            converted = ((colour >> 16) & 0xff) + ((colour & 0xff) << 16) + (colour & 0xff00) + (colour & 0xff000000u);
        } else {
            converted = ((colour >> 1) & 0x7f00) + ((colour & 0xfe) << 15) + ((colour >> 17) & 0x7f) + (colour & 0xff000000u);
        }
        NuPrimStreamBufferPointer->vertex_ptr->colour = converted;
    }
}

extern "C" {
    /* Appends a vertex position and moves the stream to the next vertex. */
    static inline void EdDrawAddXYZ(f32 x, f32 y, f32 z) {
        NuPrimStreamBufferPointer->vertex_ptr->x = x;
        NuPrimStreamBufferPointer->vertex_ptr->y = y;
        NuPrimStreamBufferPointer->vertex_ptr->z = z;
        NuPrimStreamBufferPointer->addr += sizeof(NULGTVERTEX);
        NuPrimVertexCount++;
    }
}
#endif
