#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
extern "C" {
#endif
    /* Release remainder of a debug print: callers pass nothing, a name or a format with values. */
    void NuFileError();
    void NuFileRetry(void);
    void *NuScratchAlloc32(i32);
    void NuScratchRelease(void);
    void NuMemSet128(void *, u32, i32);
    void NuAllocBadPointer(void);
    void NuAllocReport(const void *message, ...);
    void NuDatFileMissing(char *filepath);
    void NuRDPIVariableError(char *name);
#ifdef __cplusplus
}
#endif
