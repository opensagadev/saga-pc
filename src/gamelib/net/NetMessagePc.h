#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus

/* Trace output of the network objects, empty in the release build. */
inline void NOSTrace(...) {
}

void NetMessagePoolError(void);
#endif
