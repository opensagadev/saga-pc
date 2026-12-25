#include <new>
#include "gamelib/util/Utilities.h"
#include "nu2api/nucore/nutime.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* Frame timing helpers. */

static u32 frameStartTimeMS = 0;
static NuTime frameStartTime = {0};

u32 UtilGetTime(void) {
    NuTime now;
    NuTimeGet(&now);
    return (u32)NuTimeMilliSeconds(&now);
}

u32 UtilGetFrameStartTime(void) {
    return frameStartTimeMS;
}

void UtilFrameStart(void) {
    NuTimeGet(&frameStartTime);
    frameStartTimeMS = (u32)NuTimeMilliSeconds(&frameStartTime);
}
