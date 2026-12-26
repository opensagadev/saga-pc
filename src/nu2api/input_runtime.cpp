#include "gameapi/edtools/edui.h"
#include "legoapi/startup_dats.h"
#include "legogame/pcbatman.h"
#include "nu2api/nuwin32/nu2api_windows.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/pc_fmv_native.h"
#include "nu2api/nuwin32/d3dCalls.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/world/levels.h"
#include "nu2api/PCInput.h"
#include "nu2api/huffdecode.h"
#include "nu2api/nucore/nuapi.h"
#include "nu2api/nucore/nukeyboard.h"
#include "nu2api/nucore/nupad.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nucore/nutime.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/nuwin32/d3dApiCalls.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"
#include "nu2api/platform_files.h"
#include <stdio.h>
#include <string.h>
#include "nu2api/nucore/nuvuvec.h"

extern "C" void fun_006d3070(void) {
}

extern "C" void fun_006d3080(void) {
}

extern "C" void EdLevelAllNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    PC_FRAME_STATS PcFrameStats = {0};
    NUDATHDR *StartupDatList[10] = {0};
    i32 PCDeviceHardwareVertexProcessingPC = 0;
    i32 PcIntelShaderFallback = 0;
    i32 dat_02974d44[2] = {0};
    i32 StartupDatCount = 0;
    u8 PcCapsConfigured = 0;
}

extern "C" i32 edLevelGetHardwareVertexProcessing(void) {
    return PCDeviceHardwareVertexProcessingPC;
}

/* Clears the frame counters after the stats overlay has shown them. */
extern "C" void PcFrameStatsReset(void) {
    memset(&PcFrameStats, 0, sizeof(PcFrameStats));
}

extern "C" void fun_006d3140(void) {
}

extern "C" i32 PcConfigureInputGraphicsCaps() {
    if (PcCapsConfigured) {
        return 1;
    }
    u32 vertex = PCDeviceBackend.caps.vertex_shader_version;
    u32 pixel = PCDeviceBackend.caps.pixel_shader_version;
    PcCapsConfigured = 1;
    // MATCH-EXCEPTION: the original keeps the four stores below apart from the read that saves the class (they are
    // not forwarded to it), which a plain store to the global does not do; the form that did it is not known
    volatile i32 *model = &PCDeviceHardwareVertexProcessingPC;
    if (vertex >= 0xfffe0101 && pixel >= 0xffff0101) {
        *model = PC_SHADER_MODEL_1_1;
    }
    if (vertex >= 0xfffe0200 && pixel >= 0xffff0200) {
        *model = PC_SHADER_MODEL_2_0;
    }
    if (vertex > 0xfffe0200 && pixel > 0xffff0200) {
        *model = PC_SHADER_MODEL_2_X;
    }
    if (vertex >= 0xfffe0300 && pixel >= 0xffff0300) {
        *model = PC_SHADER_MODEL_3_0;
    }
    i32 original_class = PCDeviceHardwareVertexProcessingPC;
    if (!original_class) {
        if (pixel >= 0xffff0100) {
            PCDeviceBackend.SetForceSoftware(1);
            PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_1_1;
        } else if (PCDeviceBackend.GetVendorId() == 0x8086) {
            PCDeviceBackend.SetForceSoftware(1);
            PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_1_1;
            if (PCDeviceBackend.GetDeviceId() == 0x2572 || PCDeviceBackend.GetDeviceId() == 0x3582 ||
                PCDeviceBackend.GetDeviceId() == 0x2562 || PCDeviceBackend.GetDeviceId() == 0x3577) {
                PcIntelShaderFallback = 1;
            }
        }
    }
    if (PCDeviceBackend.GetVendorId() == 0x10de) {
        switch (PCDeviceBackend.GetDeviceId()) {
            case 0x311:
            case 0x312:
            case 0x314:
            case 0x321:
            case 0x322:
            case 0x323:
            case 0x326:
            case 0x341:
            case 0x342:
            case 0x343:
            case 0x344:
                if (original_class > 1) {
                    PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_1_1;
                }
                break;
        }
    } else if (PCDeviceBackend.GetVendorId() == 0x8086) {
        switch (PCDeviceBackend.GetDeviceId()) {
            case 0x2582:
            case 0x2772:
            case 0x29b2:
                PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_1_1;
                break;
        }
    }
    switch (PcWindowOptions.GetForceShaderModel()) {
        case 1:
            PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_1_1;
            break;
        case 2:
            PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_2_0;
            break;
        case 3:
            PCDeviceHardwareVertexProcessingPC = PC_SHADER_MODEL_3_0;
            break;
    }
    if (!original_class) {
        switch (NuLanguageGet()) {
            case NULANGUAGE_FRENCH:
                PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                          "Impossible de lancer ce jeu sur votre ordinateur.\nUne carte graphique compatible avec Pixel "
                                          "Shaders v.1.1 est n\351cessaire.\nLe jeu va maintenant \352tre ferm\351.");
                break;
            case NULANGUAGE_GERMAN:
                PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                          "Das Spiel kann auf diesem System leider nicht ausgef\374hrt werden.\nDu brauchst eine Pixel "
                                          "Shader v1.1-kompatible Grafikkarte.\nDas Spiel wird nun beendet.");
                break;
            case NULANGUAGE_ITALIAN:
                PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                          "Purtroppo, il tuo sistema non \350 in grado di eseguire il gioco.\n\310 necessaria una scheda "
                                          "video che supporti Pixel Shaders v1.1.\nIl gioco verr\340 chiuso.");
                break;
            case NULANGUAGE_SPANISH:
                PCGraphicsFatalDiagnostic(
                    &PCNativeWarningDebugState,
                    "Lo sentimos, pero tu ordenador no puede ejecutar este juego.\nSe necesita una tarjeta gr\341fica "
                    "compatible con Pixel Shaders v1.1.\nEl juego finalizar\341 ahora.");
                break;
            case NULANGUAGE_DANISH:
                PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                          "Beklager, men din maskine kan ikke k\370re dette spil.\nDen skal have et grafikkort der "
                                          "underst\370tter Pixel Shaders v1.1.\nSpillet vil nu blive lukket.");
                break;
            case NULANGUAGE_DUTCH:
                PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                          "Helaas is je pc niet geschikt voor dit spel.\nJe hebt een grafische kaart "
                                          "met Pixel Shaders v1.1-ondersteuning nodig.\nHet spel wordt nu afgesloten.");
                break;
            default:
                PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                          "Sorry, but your machine is unable to run this game.\nIt requires a graphics "
                                          "card which supports Pixel Shaders v1.1.\nThe game will now exit.");
                break;
        }
    }
    return 1;
}

extern "C" i32 NuKeyboardPlatformStartup(void) {
    PcConfigureInputGraphicsCaps();
    NuKeyboardCreateWindowState(PCInputInstance, PCInputWindow);
    SetCursor(NULL);
    PCDeviceShowCursor(0);
    PCDeviceSetRenderState(D3DRS_CULLMODE, 1);
    return 1;
}

extern "C" i32 fun_006d3410(void) {
    return 0;
}

extern "C" void FmvPlatformUpdate(void) {
}

extern "C" i32 StartupParseArgument(i32 count, char **arguments) {
    return 0;
}

extern "C" void StartupOpenDats(const char **names, i32 count, VARIPTR *arena) {
    i32 index;

    StartupDatCount = count;
    if (names != NULL && count > 0) {
        for (index = 0; index < StartupDatCount; index++) {
            StartupDatList[index] = NuDatOpen(names[index], arena, NULL);
        }
        NuDatSet(StartupDatList[0]);
        NuSound3SetDat(StartupDatList[0]);
    }
}

extern "C" void NuWin32SetDFS(i32 index) {
    if (StartupDatCount > 0 && StartupDatList[0] != NULL) {
        NuDatSet(StartupDatList[index]);
    }
}

extern "C" void StartupDats_SelectFirst(void) {
    if (PcWindowOptions.usehires != 0 && StartupDatCount > 0 && StartupDatList[0] != NULL) {
        NuDatSet(StartupDatList[0]);
    }
}

extern "C" void StartupDats_SelectSecond(void) {
    if (PcWindowOptions.usehires != 0 && StartupDatCount > 0 && StartupDatList[0] != NULL) {
        NuDatSet(StartupDatList[1]);
    }
}
