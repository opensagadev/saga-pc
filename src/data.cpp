#include "nu2api/PCInput.h"
#include "nu2api/huffdecode.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()

// Globals whose owning unit cannot define them yet without changing code (docs/codebase/data.md,
// "What data.cpp still holds"). Each names the reason.

extern "C" {
    // C++ objects with a constructor and destructor; in their units (pc_device.cpp, pc_input.cpp) the
    // initialiser and atexit functions come out differently.
    PC_DEVICE_BACKEND PCDeviceBackend;
    NuKeyboardOwner nu_keyboard_owner;
    PC_DEVICE_STATE_CACHE PCDeviceStateCache;
}
