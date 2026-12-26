#pragma once

#ifdef __cplusplus

/* The precompiled header of the shader units. The compiler writes the functions of a precompiled header behind the
 * functions of the unit that wait for nothing and in front of the others, so these copies stand in the middle.
 * <intrin.h> is a guess for its size: the header had no C++ library header, since a unit's data then starts with a
 * copy of _bad_alloc_Message, but it held enough inline functions to put the copies where they are. */
#include <intrin.h>
#include "nu2api/nucore/nuvuvec.h"

/* Error report, empty in the release build (see nuinline.h). */
static void NuError(const char *format, ...) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

#endif
