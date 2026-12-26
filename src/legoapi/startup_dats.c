#include "legoapi/startup_dats.h"
#include "legoapi/world/levels.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"

PC_FRAME_STATS PcFrameStats = {0};
NUDATHDR *StartupDatList[10] = {0};
i32 PCDeviceHardwareVertexProcessingPC = 0;
i32 PcIntelShaderFallback = 0;
i32 dat_02974d44[2] = {0};
i32 StartupDatCount = 0;

void StartupOpenDats(const char **names, i32 count, VARIPTR *arena) {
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

void NuWin32SetDFS(i32 index) {
    if (StartupDatCount > 0 && StartupDatList[0] != NULL) {
        NuDatSet(StartupDatList[index]);
    }
}

void StartupDats_SelectFirst(void) {
    if (PcWindowOptions.usehires != 0 && StartupDatCount > 0 && StartupDatList[0] != NULL) {
        NuDatSet(StartupDatList[0]);
    }
}

void StartupDats_SelectSecond(void) {
    if (PcWindowOptions.usehires != 0 && StartupDatCount > 0 && StartupDatList[0] != NULL) {
        NuDatSet(StartupDatList[1]);
    }
}
