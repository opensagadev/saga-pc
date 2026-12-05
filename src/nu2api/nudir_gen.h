#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
extern "C" {
#endif
    extern i64 NuTime_TickBase;
    extern i64 NuTime_PerformanceFrequency;
    extern volatile i32 PCThreadCriticalSectionCount;
    extern CRITICAL_SECTION PCThreadCriticalSections[12];
    i32 PCThreadCriticalSectionCreate_candidate(void);
    i64 PCThreadMilliseconds(void);
    void PCThreadCriticalSectionDeleteNoOp(i32);
    void PcInitializePerformanceTiming(void);
    extern i32 PcStartupCriticalSectionInitialized;
    extern CRITICAL_SECTION PcStartupCriticalSection;
#ifdef __cplusplus
}
#endif
