#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/nugscn.h"

#ifdef __cplusplus
extern "C" {
#endif
    i32 edanimLookupSpecial(char *, NUGSCN *);
    i32 edanimFileSave(char *path);
#ifdef __cplusplus
}
#endif
