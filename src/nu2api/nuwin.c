#include "nu2api/huffdecode.h"
#include "nu2api/nuwin32/nu2api_windows.h"

i32 NuWindowsProcessMessages(void) {
    while (PeekMessageA(&win_message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&win_message);
        DispatchMessageA(&win_message);
        if (win_message.message == WM_QUIT) {
            return 0;
        }
    }
    return 1;
}

PC_WINDOW_CALLBACK PcWindowCallbacks[1] = {NULL};
static i32 NuWindowsConfigValues[19] = {0};

i32 *NuWindowsGetConfigValues(void) {
    return NuWindowsConfigValues;
}

void NuWindowsSetConfigValue(i32 index, i32 value) {
    NuWindowsConfigValues[index] = value;
}

i32 NuWindowsGetConfigValue(i32 index) {
    return NuWindowsConfigValues[index];
}
