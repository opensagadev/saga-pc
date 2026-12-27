#include "debug/diagnostics.h"
#include "decomp.h"
#include "nu2api/PCInput.h"
#include "nu2api/huffdecode.h"
#include "nu2api/nucore/nupad.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/pc_fmv_native.h"
#include <stdarg.h>
#include <string.h>
#include "legoapi/items/base/apiobject.h"
#include "nu2api/nu3d/nuqfnt.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nucore/nutime.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" {
    extern const i32 dat_0076b1b0 = 10;
}

SAGA_DEFINE_VUVEC_SET()

typedef i32 (*FMV_INPUT_CALLBACK)(void);
typedef void (*FMV_DRAW_CALLBACK)(void);
extern "C" {
    extern i32 dat_0080fbf0;
    FMV_DRAW_CALLBACK FmvDrawCallback = NULL;
}

/* The report for an unknown play option. Its print is compiled out of the shipped build; what is left stores through a pointer to
 * its own local, which emits nothing but keeps every call. */
extern "C" void FmvOptionError(i32 count, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

extern "C" void FmvDrawOverlay(void) {
    if (FmvDrawCallback != NULL && NuRndrBeginScene(1)) {
        NuFntSet(0);
        FmvDrawCallback();
        NuRndrEndScene();
    }
}

extern "C" i32 fun_00630da0(void) {
    return 0;
}

extern "C" i32 fun_00630db0(void) {
    return 1;
}

/* Polls the movie's input callback: 1 stops the movie, 2 skips to the next one. */
static i32 FmvPollCallback(FMV_INPUT_CALLBACK callback) {
    if (callback != NULL) {
        switch (callback()) {
            case 1:
                return 1;
            case 2:
                FmvSkip();
                break;
        }
    }
    return 0;
}

extern "C" {
    f32 dat_0080fbd8 = 1.0f;
    i32 dat_0080fbdc[3] = {-1, 0, 0};
    FMV_INPUT_CALLBACK dat_0080fbe8 = fun_00630db0;
    i32 dat_0080fbec = -5;
    i32 dat_0080fbf0 = 1;
}

extern "C" void fun_00630de0(void) {
    if (dat_0080fbf0 != 0) {
        dat_0080fbf0 = 0;
    }
}

extern "C" i32 NuFmvPlayV(i32 option, ...) {
    va_list args;
    f32 volume = 1.0f;
    char *name = NULL;
    i32 (*callback)(void) = NULL;
    i32 stop_sound = 1;
    i32 mode = 0;
    i32 count = 0;
    i32 result = 0;
    char path[256];
    va_start(args, option);
    while (option != NUFMV_END) {
        ++count;
        switch (option) {
            case NUFMV_NONE:
            case 3:
            case 9:
                break;
            case NUFMV_NAME:
                name = va_arg(args, char *);
                break;
            case NUFMV_MODE:
                mode = va_arg(args, i32) == 3;
                break;
            case NUFMV_SUBTITLES:
            case 6:
            case 10:
            case 11:
            case 12:
                va_arg(args, i32);
                break;
            case NUFMV_VOLUME:
                volume = *va_arg(args, f32 *);
                break;
            case NUFMV_INPUT_CALLBACK:
                callback = va_arg(args, FMV_INPUT_CALLBACK);
                break;
            case NUFMV_DRAW_CALLBACK:
                FmvDrawCallback = va_arg(args, FMV_DRAW_CALLBACK);
                break;
            case NUFMV_BUFFER:
                va_arg(args, i32);
                va_arg(args, i32);
                break;
            case NUFMV_KEEP_SOUND:
                stop_sound = 0;
                break;
            default: {
                const char *suffixes[10] = {"th", "st", "nd", "rd", "th", "th", "th", "th", "th", "th"};
                FmvOptionError(count, suffixes[count % 10], option);
                break;
            }
        }
        option = va_arg(args, i32);
    }
    va_end(args);
    if (name != NULL) {
        NuFmvStopSound(stop_sound);
        NuFileGetCurrentDirectory(path);
        NuStrCat(path, name);
        char *extension = NuStrIStr(path + 1, ".");
        if (extension != NULL) {
            *extension = '\0';
        }
        NuStrCat(path, ".bik");
        LOG_INFO("FMV requested: %s -> %s", name, path);
        if (FmvStart(path, volume, mode) != 0) {
            result = 1;
            NuPadUpdatePads();
            NuWindowsProcessMessages();
            FmvPlatformUpdate();
            while (FmvStep() != 0) {
                if (FmvPollCallback(callback)) {
                    break;
                }
                PcInputEndFrame();
                NuPadUpdatePads();
                NuWindowsProcessMessages();
                FmvPlatformUpdate();
            }
        }
        FmvStop();
        LOG_INFO("FMV finished: %s (opened=%d)", path, result);
    }
    FmvPlatformFinish();
    NuPadUpdatePads();
    return result;
}

extern "C" i32 NuFmvPlay(u32 argument0, i32 enabled, u32 argument2, u32 argument3, u32 argument4, u32 argument5, u32 argument6,
                         u32 argument7) {
    return NuFmvPlayV(NUFMV_NAME, argument0, enabled != 0 ? 3 : NUFMV_NONE, NUFMV_MODE, argument2, NUFMV_SUBTITLES, argument3, 6, argument4,
                      NUFMV_INPUT_CALLBACK, argument5, NUFMV_BUFFER, argument6, argument7, NUFMV_END);
}
