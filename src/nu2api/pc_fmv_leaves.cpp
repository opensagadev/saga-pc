#include "legoapi/items/base/apiobject.h"
#include "nu2api/PCInput.h"
#include "nu2api/nu3d/nuqfnt.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nucore/nutime.h"
#include "pc_fmv_native.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()

extern "C" void FmvPlatformUpdate(void) {
}
