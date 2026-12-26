#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/PCInput.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    PC_DEVICE_BACKEND PCDeviceBackend;
    NuKeyboardOwner nu_keyboard_owner;
    PC_NATIVE_DEBUG_STATE PCNativeWarningDebugState;
}
