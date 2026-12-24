#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
#include "externals.h"

/* The vector and matrix classes of the DirectX extension library, only the parts used here. */
struct D3DXVECTOR3 { // size 0xc
    FLOAT x;         // 0x0
    FLOAT y;         // 0x4
    FLOAT z;         // 0x8

    D3DXVECTOR3() {
    }
};

struct D3DXVECTOR4 { // size 0x10
    FLOAT x;         // 0x0
    FLOAT y;         // 0x4
    FLOAT z;         // 0x8
    FLOAT w;         // 0xc

    D3DXVECTOR4(FLOAT fx, FLOAT fy, FLOAT fz, FLOAT fw) {
        x = fx;
        y = fy;
        z = fz;
        w = fw;
    }
};

struct D3DXMATRIX { // size 0x40
    FLOAT m11;      // 0x00
    FLOAT m12;      // 0x04
    FLOAT m13;      // 0x08
    FLOAT m14;      // 0x0c
    FLOAT m21;      // 0x10
    FLOAT m22;      // 0x14
    FLOAT m23;      // 0x18
    FLOAT m24;      // 0x1c
    FLOAT m31;      // 0x20
    FLOAT m32;      // 0x24
    FLOAT m33;      // 0x28
    FLOAT m34;      // 0x2c
    FLOAT m41;      // 0x30
    FLOAT m42;      // 0x34
    FLOAT m43;      // 0x38
    FLOAT m44;      // 0x3c

    D3DXMATRIX() {
    }

    D3DXMATRIX(FLOAT f11, FLOAT f12, FLOAT f13, FLOAT f14, FLOAT f21, FLOAT f22, FLOAT f23, FLOAT f24, FLOAT f31, FLOAT f32, FLOAT f33,
               FLOAT f34, FLOAT f41, FLOAT f42, FLOAT f43, FLOAT f44) {
        m11 = f11;
        m12 = f12;
        m13 = f13;
        m14 = f14;
        m21 = f21;
        m22 = f22;
        m23 = f23;
        m24 = f24;
        m31 = f31;
        m32 = f32;
        m33 = f33;
        m34 = f34;
        m41 = f41;
        m42 = f42;
        m43 = f43;
        m44 = f44;
    }
};
#endif
