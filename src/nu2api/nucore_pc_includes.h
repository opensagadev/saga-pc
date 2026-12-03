#pragma once

#include "nu2api/nucore/common.h"

typedef void (*NUDEBUGMSGFUNCTION)(char *, ...);
typedef void (*NUONLINEACHIEVEMENTCALLBACK)(i32, i32);

#ifdef __cplusplus
extern "C" {
    void bgProcDataOversize(...);
    void FileDirectoryError(...);
}
#endif
