#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
extern "C" {
#endif
    void *NuPtrBlockFix(void *);
    void NuRelocateTable(void *, u32);
#ifdef __cplusplus
}
#endif
