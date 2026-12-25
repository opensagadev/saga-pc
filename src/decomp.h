/* Decompilation scaffolding only: the diagnostic and logging macros. STATIC_ASSERT, STUBBED and the other
 * prelude macros are in nu2api/nucore/common.h; game and engine types belong in their module headers. */

#pragma once

#include "nu2api/nucore/common.h"

#include "debug/diagnostics.h"

/* A debug print of the original that the shipped build compiled out. The generated code shows only that values
 * were named at this point: VC8 still evaluates the arguments of a deleted call to an empty variadic function
 * when it numbers temporaries, orders loads and lays out the frame (docs/compiler/stack-frames.md), while an
 * unused local or a dead statement does not act. Which print it was, its text and its exact arguments are not
 * known; a use states only what the generated code shows. Uses are counted (compiled-out-print in oddscan). */
static void CompiledOutDebugPrint(const char *format, ...) {
}

#define COMPILED_OUT_DEBUG_PRINT(...) CompiledOutDebugPrint(__VA_ARGS__)
