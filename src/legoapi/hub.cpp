#include <new>
#include "legoapi/world/levels/levels.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    i32 RenderHubFromCutscenePlayer = 0;
    i32 (*Hub_PanelBusyFn)(void) = NULL;
}

/* Where the hub was entered from; the players' start code reads and clears them. */
extern "C" {
    i32 hub_from_superstory = -1;
    i32 hub_from_mission = -1;
    i32 hub_startoutsidebonusdoor_area = -1;
    i32 hub_from_arcade = -1;
}

extern "C" {
    i32 dat_0095de70[7] = {0};
}
