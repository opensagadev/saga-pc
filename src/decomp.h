/* Decompilation scaffolding only: the diagnostic and logging macros. STATIC_ASSERT, STUBBED and the other
 * prelude macros are in nu2api/nucore/common.h; game and engine types belong in their module headers. */

#pragma once

#include "nu2api/nucore/common.h"

#include "debug/diagnostics.h"

/* Names values at a point where the original used them in code that left nothing in the executable. Which code
 * that was is not known: it is not a call to a known function. VC8 still evaluates the arguments of a deleted call
 * to an empty variadic function when it numbers temporaries, orders loads and lays out the frame
 * (tools/decomp-tools/notes/stack-frames.md), while an unused local or a dead statement does not act. The first value is a
 * pointer: an array or "" where the code shows a constant address and no text is known. Uses are counted
 * (values-used in oddscan). C++ only, like the units that use it. */
#ifdef __cplusplus
static void DecompValuesUsed(const void *values, ...) {
}

#define DECOMP_VALUES_USED(...) DecompValuesUsed(__VA_ARGS__)
#endif
