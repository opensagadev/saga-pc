#include <new>
#include "legoapi/core/input/gamepads.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" void Win32apiNuError(void) {
}

/* PC sets no fog here; GameFog_Update programs it directly. */
void GameFog_Set(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* Return 0 only; the D3D restore and release paths call them for the game layer. */
i32 GameRestoreResources(void) {
    return 0;
}

i32 GameReleaseResources(void) {
    return 0;
}
