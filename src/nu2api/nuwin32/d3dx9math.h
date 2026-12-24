#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
#include "externals.h"

/* The vector and matrix classes of the DirectX extension library: members and constructors, without the operators. */
struct D3DXVECTOR2 { // size 0x8
    FLOAT x;         // 0x0
    FLOAT y;         // 0x4

    D3DXVECTOR2() {
    }

    D3DXVECTOR2(const FLOAT *values) {
        x = values[0];
        y = values[1];
    }

    D3DXVECTOR2(FLOAT fx, FLOAT fy) {
        x = fx;
        y = fy;
    }
};

struct D3DXVECTOR3 { // size 0xc
    FLOAT x;         // 0x0
    FLOAT y;         // 0x4
    FLOAT z;         // 0x8

    D3DXVECTOR3() {
    }

    D3DXVECTOR3(const FLOAT *values) {
        x = values[0];
        y = values[1];
        z = values[2];
    }

    D3DXVECTOR3(FLOAT fx, FLOAT fy, FLOAT fz) {
        x = fx;
        y = fy;
        z = fz;
    }
};

struct D3DXVECTOR4 { // size 0x10
    FLOAT x;         // 0x0
    FLOAT y;         // 0x4
    FLOAT z;         // 0x8
    FLOAT w;         // 0xc

    D3DXVECTOR4() {
    }

    D3DXVECTOR4(const FLOAT *values) {
        x = values[0];
        y = values[1];
        z = values[2];
        w = values[3];
    }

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

    D3DXMATRIX(const FLOAT *values) {
        m11 = values[0];
        m12 = values[1];
        m13 = values[2];
        m14 = values[3];
        m21 = values[4];
        m22 = values[5];
        m23 = values[6];
        m24 = values[7];
        m31 = values[8];
        m32 = values[9];
        m33 = values[10];
        m34 = values[11];
        m41 = values[12];
        m42 = values[13];
        m43 = values[14];
        m44 = values[15];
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

struct D3DXQUATERNION { // size 0x10
    FLOAT x;            // 0x0
    FLOAT y;            // 0x4
    FLOAT z;            // 0x8
    FLOAT w;            // 0xc

    D3DXQUATERNION() {
    }

    D3DXQUATERNION(const FLOAT *values) {
        x = values[0];
        y = values[1];
        z = values[2];
        w = values[3];
    }

    D3DXQUATERNION(FLOAT fx, FLOAT fy, FLOAT fz, FLOAT fw) {
        x = fx;
        y = fy;
        z = fz;
        w = fw;
    }
};

struct D3DXPLANE { // size 0x10
    FLOAT a;       // 0x0
    FLOAT b;       // 0x4
    FLOAT c;       // 0x8
    FLOAT d;       // 0xc

    D3DXPLANE() {
    }

    D3DXPLANE(const FLOAT *values) {
        a = values[0];
        b = values[1];
        c = values[2];
        d = values[3];
    }

    D3DXPLANE(FLOAT fa, FLOAT fb, FLOAT fc, FLOAT fd) {
        a = fa;
        b = fb;
        c = fc;
        d = fd;
    }
};

struct D3DXCOLOR { // size 0x10
    FLOAT r;       // 0x0
    FLOAT g;       // 0x4
    FLOAT b;       // 0x8
    FLOAT a;       // 0xc

    D3DXCOLOR() {
    }

    D3DXCOLOR(const FLOAT *values) {
        r = values[0];
        g = values[1];
        b = values[2];
        a = values[3];
    }

    D3DXCOLOR(FLOAT fr, FLOAT fg, FLOAT fb, FLOAT fa) {
        r = fr;
        g = fg;
        b = fb;
        a = fa;
    }
};
#endif
