#pragma once

#include "nu2api/nucore/common.h"

/* Position in NuPrimCoordSystemStack. Apart from nuprim.h, because the unit that defines it must not see this
 * declaration before its push helper, which declares the variable itself. */
#ifdef __cplusplus
extern "C" {
#endif
    extern i32 NuPrimCSPos;
#ifdef __cplusplus
}
#endif
