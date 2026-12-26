#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
extern "C" {
#endif
    /* What a report function hands back. The shipped bodies are empty and no caller reads it, but a structure
     * result is what makes VC8 keep the calls (tools/decomp-tools/notes/calls-and-hooks.md). */
    typedef struct nureport_s {
        i32 code;
    } NUREPORT;

    /* Release remainder of a debug print: callers pass nothing, a name or a format with values. */
    NUREPORT NuFileError();
    void NuFileRetry(void);
    void *NuScratchAlloc32(i32);
    void NuScratchRelease(void);
    void NuMemSet128(void *, u32, i32);
    void NuAllocBadPointer();
    void NuAllocReport(const void *message, ...);
    void NuDatFileMissing(char *filepath);
    void NuRDPIVariableError(char *name);
#ifdef __cplusplus
}
#endif
