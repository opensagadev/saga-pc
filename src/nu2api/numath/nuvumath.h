#pragma once

/* The vector and matrix classes' inline members and the helpers behind them. Like nuinline.h, a compiland keeps its own
 * copy of the ones it uses, in this order. */

#include "nu2api/nucore/NuDynamicLight.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/nuinline.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"

#ifdef __cplusplus
static inline f32 VuVecDot(const VuVec &a, const VuVec &b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline f32 VuVecLengthSq(const VuVec &v) {
    return v.x * v.x + v.y * v.y + v.z * v.z;
}

static inline f32 VuVecLength(const VuVec &v) {
    return NuFsqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

/* Component-wise |v|. */
static inline void NuVec4AbsEach(NUVEC4 *out, const NUVEC4 *in) {
    out->x = NuFabs(in->x);
    out->y = NuFabs(in->y);
    out->z = NuFabs(in->z);
    out->w = NuFabs(in->w);
}

static inline void NuVecMinInline(NUVEC *result, const NUVEC *a, const NUVEC *b) {
    NuVecMin(result, a, b);
}

static inline void NuVecMaxInline(NUVEC *result, const NUVEC *a, const NUVEC *b) {
    NuVecMax(result, a, b);
}

static inline void NuMtxCopyElements(NUMTX *destination, const NUMTX *source);

static inline void NuMtxSetIdentityInline(VuMtx *matrix) {
    NuMtxCopyElements((NUMTX *)matrix, &ANI3_EVAL_IDENTITY_MATRIX);
}

static inline void NuMtxSetIdentityInline(NUMTX *matrix) {
    NuMtxCopyElements(matrix, &ANI3_EVAL_IDENTITY_MATRIX);
}

static inline void NuMtxCopyElements(NUMTX *destination, const NUMTX *source) {
    destination->m00 = source->m00;
    destination->m01 = source->m01;
    destination->m02 = source->m02;
    destination->m03 = source->m03;
    destination->m10 = source->m10;
    destination->m11 = source->m11;
    destination->m12 = source->m12;
    destination->m13 = source->m13;
    destination->m20 = source->m20;
    destination->m21 = source->m21;
    destination->m22 = source->m22;
    destination->m23 = source->m23;
    destination->m30 = source->m30;
    destination->m31 = source->m31;
    destination->m32 = source->m32;
    destination->m33 = source->m33;
}

/* The same for references. */
static inline void NuMtxCopyRef(NUMTX &destination, const NUMTX &source) {
    destination.m00 = source.m00;
    destination.m01 = source.m01;
    destination.m02 = source.m02;
    destination.m03 = source.m03;
    destination.m10 = source.m10;
    destination.m11 = source.m11;
    destination.m12 = source.m12;
    destination.m13 = source.m13;
    destination.m20 = source.m20;
    destination.m21 = source.m21;
    destination.m22 = source.m22;
    destination.m23 = source.m23;
    destination.m30 = source.m30;
    destination.m31 = source.m31;
    destination.m32 = source.m32;
    destination.m33 = source.m33;
}

static inline void NuVecMtxTransformInline(NUVEC *result, const NUVEC *v, const NUMTX *matrix) {
    NuVecMtxTransform(result, v, matrix);
}

static inline void NuVec4MtxTransformInline(NUVEC4 *out, const NUVEC *point, const NUMTX *matrix) {
    out->x = (point->x * matrix->m00) + (point->y * matrix->m10) + (point->z * matrix->m20) + matrix->m30;
    out->y = (point->x * matrix->m01) + (point->y * matrix->m11) + (point->z * matrix->m21) + matrix->m31;
    out->z = (point->x * matrix->m02) + (point->y * matrix->m12) + (point->z * matrix->m22) + matrix->m32;
    out->w = (point->x * matrix->m03) + (point->y * matrix->m13) + (point->z * matrix->m23) + matrix->m33;
}

static inline void NuVecMtxRotateInline(NUVEC *result, const NUVEC *v, const NUMTX *matrix) {
    f32 x = matrix->m00 * v->x + matrix->m10 * v->y + matrix->m20 * v->z;
    f32 y = matrix->m01 * v->x + matrix->m11 * v->y + matrix->m21 * v->z;
    result->z = matrix->m02 * v->x + matrix->m12 * v->y + matrix->m22 * v->z;
    result->x = x;
    result->y = y;
}

/* Rotates a direction by the matrix's 3x3 part. */
static inline void VuMtxRotateVec(VuVec &result, const VuVec &v, const VuMtx &matrix) {
    f32 x = (v.x * matrix.matrix.m00) + (v.y * matrix.matrix.m10) + (v.z * matrix.matrix.m20);
    f32 y = (v.x * matrix.matrix.m01) + (v.y * matrix.matrix.m11) + (v.z * matrix.matrix.m21);
    result.z = (v.x * matrix.matrix.m02) + (v.y * matrix.matrix.m12) + (v.z * matrix.matrix.m22);
    result.x = x;
    result.y = y;
}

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
    NuVec4Copy(&matrix.matrix.rows[3], &translation);
    matrix.matrix.m33 = 1.0f;
}

/* result = a * b over the 3x4 affine part; the result's last column is 0 0 0 1. */
static inline void VuMtxMul(const VuMtx &a, const VuMtx &b, VuMtx &result) {
    __declspec(align(16)) NUMTX product;
    product.m00 =
        (a.matrix.m00 * b.matrix.m00) + (a.matrix.m01 * b.matrix.m10) + (a.matrix.m02 * b.matrix.m20) + (a.matrix.m03 * b.matrix.m30);
    product.m01 =
        (a.matrix.m00 * b.matrix.m01) + (a.matrix.m01 * b.matrix.m11) + (a.matrix.m02 * b.matrix.m21) + (a.matrix.m03 * b.matrix.m31);
    product.m02 =
        (a.matrix.m00 * b.matrix.m02) + (a.matrix.m01 * b.matrix.m12) + (a.matrix.m02 * b.matrix.m22) + (a.matrix.m03 * b.matrix.m32);
    product.m03 = 0.0f;
    product.m10 =
        (a.matrix.m10 * b.matrix.m00) + (a.matrix.m11 * b.matrix.m10) + (a.matrix.m12 * b.matrix.m20) + (a.matrix.m13 * b.matrix.m30);
    product.m11 =
        (a.matrix.m10 * b.matrix.m01) + (a.matrix.m11 * b.matrix.m11) + (a.matrix.m12 * b.matrix.m21) + (a.matrix.m13 * b.matrix.m31);
    product.m12 =
        (a.matrix.m10 * b.matrix.m02) + (a.matrix.m11 * b.matrix.m12) + (a.matrix.m12 * b.matrix.m22) + (a.matrix.m13 * b.matrix.m32);
    product.m13 = 0.0f;
    product.m20 =
        (a.matrix.m20 * b.matrix.m00) + (a.matrix.m21 * b.matrix.m10) + (a.matrix.m22 * b.matrix.m20) + (a.matrix.m23 * b.matrix.m30);
    product.m21 =
        (a.matrix.m20 * b.matrix.m01) + (a.matrix.m21 * b.matrix.m11) + (a.matrix.m22 * b.matrix.m21) + (a.matrix.m23 * b.matrix.m31);
    product.m22 =
        (a.matrix.m20 * b.matrix.m02) + (a.matrix.m21 * b.matrix.m12) + (a.matrix.m22 * b.matrix.m22) + (a.matrix.m23 * b.matrix.m32);
    product.m23 = 0.0f;
    product.m30 =
        (a.matrix.m30 * b.matrix.m00) + (a.matrix.m31 * b.matrix.m10) + (a.matrix.m32 * b.matrix.m20) + (a.matrix.m33 * b.matrix.m30);
    product.m31 =
        (a.matrix.m30 * b.matrix.m01) + (a.matrix.m31 * b.matrix.m11) + (a.matrix.m32 * b.matrix.m21) + (a.matrix.m33 * b.matrix.m31);
    product.m32 =
        (a.matrix.m30 * b.matrix.m02) + (a.matrix.m31 * b.matrix.m12) + (a.matrix.m32 * b.matrix.m22) + (a.matrix.m33 * b.matrix.m32);
    product.m33 = 1.0f;
    NuMtxCopyElements(&result.matrix, &product);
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

inline VuVec::VuVec(const VuVec *v) {
    x = v->x;
    y = v->y;
    z = v->z;
    w = v->w;
}

inline VuVec::VuVec(const NUVEC4 &v) {
    x = v.x;
    y = v.y;
    z = v.z;
    w = v.w;
}

inline VuVec &VuVec::SetPoint(const NUVEC *v) {
    f32 new_y = v->y;
    f32 new_z = v->z;
    x = v->x;
    y = new_y;
    z = new_z;
    w = 1.0f;
    return *this;
}

inline VuVec &VuVec::Set(const VuVec &v) {
    SetXYZW(v.x, v.y, v.z, v.w);
    return *this;
}

inline f32 VuVec::Length() {
    return VuVecLength(*this);
}

inline f32 VuVec::LengthSq() const {
    return VuVecLengthSq(*this);
}

inline void VuVec::Cross(const VuVec &a, const VuVec &b) {
    NuVec4CrossXYZ(&xyz, a, b);
}

inline f32 VuVec::Dot(const VuVec &other) const {
    return VuVecDot(*this, other);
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

inline f32 &VuVec::operator[](i32 index) {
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

inline VuVec &VuVec::operator=(const VuVec &other) {
    NuVec4Copy(this, &other);
    return *this;
}

inline VuVec VuVec::operator-() const {
    VuVec result;
    NuVecNegInline(&result.xyz, &xyz);
    result.w = 1.0f;
    return result;
}

inline VuVec &VuVec::operator*=(f32 scale) {
    NuVecScaleInline(xyz, xyz, scale);
    return *this;
}

inline VuVec &VuVec::operator/=(f32 scale) {
    return *this *= 1.0f / scale;
}

inline VuVec VuVec::operator*(f32 scale) const {
    VuVec product;
    NuVecScaleInline(product.xyz, xyz, scale);
    return product;
}

inline VuVec VuVec::operator*(i32 scale) const {
    VuVec product;
    NuVecScaleInline(product.xyz, xyz, scale);
    return product;
}

inline VuVec &VuVec::operator+=(const VuVec &other) {
    NuVecAddInline(xyz, xyz, other.xyz);
    return *this;
}

inline VuVec &VuVec::operator-=(const VuVec &other) {
    NuVecSubInline(xyz, xyz, other.xyz);
    return *this;
}

inline VuVec VuVec::operator+(const VuVec &other) const {
    VuVec sum;
    NuVecAddInline(sum.xyz, xyz, other.xyz);
    return sum;
}

inline VuVec VuVec::operator-(const VuVec &other) const {
    VuVec difference;
    NuVecSubInline(difference.xyz, xyz, other.xyz);
    return difference;
}

inline VuMtx::VuMtx() {
}

inline NUMTX *VuMtx::GetMtx() {
    return &matrix;
}

inline VuMtx &VuMtx::Set(const NUMTX *other) {
    NuMtxCopyElements(&matrix, other);
    return *this;
}

/* Extracts the top three entries of a matrix column as a direction. */
inline VuVec VuMtx::GetColumn(i32 column) const {
    const f32 *elements = &matrix.m00;
    const i32 row_width = sizeof(matrix.rows[0]) / sizeof(f32);
    return VuVec(elements[column], elements[column + row_width], elements[column + 2 * row_width], 0.0f);
}

inline VuMtx &VuMtx::operator=(const NUMTX &other) {
    NuMtxCopyElements(&matrix, &other);
    return *this;
}

inline VuMtx::VuMtx(const NUMTX &other) : matrix(other) {
}

inline void VuVec::Transform(VuVec *out, const struct numtx_s *matrix) const {
    NuVecMtxTransform(&out->xyz, &xyz, matrix);
}

inline VuMtx &VuMtx::operator=(const VuMtx &other) {
    NuMtxCopyElements(&matrix, &other.matrix);
    return *this;
}

inline void VuMtx::SetTranslation(const VuVec &translation) {
    VuMtxSetTranslation(*this, translation);
}

inline VuVec &VuMtx::GetRow(i32 row) {
    return reinterpret_cast<VuVec *>(&matrix)[row];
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

inline VuVec operator*(f32 scale, const VuVec &v) {
    VuVec result;
    result.x = v.x * scale;
    result.y = v.y * scale;
    result.z = v.z * scale;
    return result;
}
#endif
