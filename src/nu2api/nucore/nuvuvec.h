#pragma once

#include "nu2api/nucore/nuvuvectype.h"

#ifdef __cplusplus
// Instantiate the shared constants only in a compiland that owns a native copy.
#define SAGA_DEFINE_VUVEC_CONSTANTS()                                                                                                      \
    __declspec(align(16)) static const VuVec SAGA_VUVEC_LOCAL(VuVec_X)(1, 0, 0, 1);                                                        \
    __declspec(align(16)) static const VuVec SAGA_VUVEC_LOCAL(VuVec_Y)(0, 1, 0, 1);                                                        \
    __declspec(align(16)) static const VuVec SAGA_VUVEC_LOCAL(VuVec_Z)(0, 0, 1, 1);                                                        \
    __declspec(align(16)) static const VuVec SAGA_VUVEC_LOCAL(VuVec_Up)(0, 1, 0, 1);                                                       \
    __declspec(align(16)) static const VuVec SAGA_VUVEC_LOCAL(VuVec_Down)(0, -1, 0, 1);                                                    \
    __declspec(align(16)) static const VuVec SAGA_VUVEC_LOCAL(VuVec_Zero)(0, 0, 0, 1);
#endif
