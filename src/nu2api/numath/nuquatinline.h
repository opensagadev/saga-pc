#pragma once

#include "nu2api/numath/nuquat.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/nuvec4.h"
#include <xmmintrin.h>

#ifdef __cplusplus
/* SSE quaternion helpers of the joint players. */
static void AnimQuatNegate(__m128 *quat) {
    *quat = _mm_sub_ps(_mm_setzero_ps(), *quat);
}

static f32 AnimQuatDot(const __m128 *a, const __m128 *b) {
    __m128 products = _mm_mul_ps(*a, *b);
    products = _mm_add_ps(_mm_shuffle_ps(products, products, 0x4e), products);
    products = _mm_add_ss(_mm_shuffle_ps(products, products, 0xb1), products);
    return products.m128_f32[0];
}

/* Flips quat onto the hemisphere of reference, so the blend takes the short way. */
static void AnimQuatAlign(const __m128 *reference, __m128 *quat) {
    if (AnimQuatDot(reference, quat) < 0.0f) {
        AnimQuatNegate(quat);
    }
}

static void AnimQuatLerp(__m128 *out, const __m128 *a, const __m128 *b, f32 fraction) {
    *out = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(*b, *a), _mm_load1_ps(&fraction)), *a);
}

static void AnimQuatNormalise(__m128 *out, const __m128 *quat) {
    __m128 products = _mm_mul_ps(*quat, *quat);
    products = _mm_add_ps(_mm_shuffle_ps(products, products, 0x4e), products);
    products = _mm_add_ps(_mm_shuffle_ps(products, products, 0xb1), products);
    *out = _mm_mul_ps(_mm_rsqrt_ps(products), *quat);
}

extern "C" {

    static void NuQuatMulAligned(NUQUAT *out, const NUQUAT *parent, const NUQUAT *rotation) {
        __m128 p = _mm_load_ps(&parent->x);
        __m128 q = _mm_load_ps(&rotation->x);
        __m128 a = _mm_mul_ps(q, p);
        q = _mm_shuffle_ps(q, q, 0x1b);
        __m128 b = _mm_mul_ps(q, p);
        q = _mm_shuffle_ps(q, q, 0xb1);
        __m128 c = _mm_mul_ps(q, p);
        a = _mm_sub_ps(_mm_setzero_ps(), a);
        q = _mm_shuffle_ps(q, q, 0x1b);
        __m128 d = _mm_mul_ps(q, p);
        c = _mm_shuffle_ps(c, c, 0x36);
        d = _mm_shuffle_ps(d, d, 0x6c);
        b = _mm_shuffle_ps(b, b, 0xb4);
        __m128 t0 = _mm_unpacklo_ps(b, c);
        __m128 t1 = _mm_unpacklo_ps(d, a);
        b = _mm_unpackhi_ps(b, c);
        d = _mm_unpackhi_ps(d, a);
        c = _mm_movelh_ps(b, d);
        a = _mm_movelh_ps(t0, t1);
        a = _mm_add_ps(a, _mm_movehl_ps(t1, t0));
        a = _mm_add_ps(a, c);
        d = _mm_movehl_ps(d, b);
        _mm_store_ps(&out->x, _mm_sub_ps(a, d));
    }
}
#endif
