#pragma once

#include "nu2api/nucore/nuvuvectype.h"
#include "nu2api/numath/numtx.h"

typedef struct VuMtx VuMtx;

struct __declspec(align(16)) VuMtx { // size 0x40

    NUMTX matrix; // 0x00
#ifdef __cplusplus
    VuMtx();

    NUMTX *GetMtx();

    VuMtx(const NUMTX *other);

    VuMtx(const NUMTX &other);

    VuMtx &Set(const NUMTX *other);
    VuMtx &operator=(const NUMTX &other);
    VuMtx &operator=(const VuMtx &other);
    void SetTranslation(const VuVec &translation);

    VuVec &GetRow(i32 row);

    VuVec &operator[](i32 row);

    VuMtx operator*(const VuMtx &other) const;
    VuVec GetColumn(i32 column) const;
    void SetScale(const VuVec &scale);
#endif
};
