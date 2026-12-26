#include <new>
#include "gameapi/edptl.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/collect/bolt.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/fx.h"
#include "legoapi/render/fx/particles.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/numath/nuvec.h"
#include <stdio.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

i32 DEBPAGE_GENERAL = -1;
i32 DEBPAGE_CHARACTER = -1;
i32 DEBPAGE_AREA = -1;

extern "C" {
    i32 LegoGameDebrisSplash = -1;
}

void Particles_Load(WORLDINFO *world, char **names, i32 count, i32 named_count) {
    char path[256];
    world->page_pp = -1;
    sprintf(path, "%s.ptl", world->config_file);
    if (NuFileExists(path)) {
        world->page_pp = edppLoadPage(path, 1, world->current_gscn);
    }
    world->game_debris_sys = InitGameDebris(&world->giz_buffer, &world->buffer_end, count, named_count, names, world->page_pp);
}

void Particles_LoadAreaPage(char *path) {
    DEBPAGE_AREA = -1;
    if (NuFileExists(path) != 0) {
        DEBPAGE_AREA = edppLoadPage(path, 1, 0);
    }
}

void Particles_DumpAreaPage() {
    if (DEBPAGE_AREA != -1) {
        edppStopPage((i8)(DEBPAGE_AREA));
        edppClearPage((i8)(DEBPAGE_AREA));
        DEBPAGE_AREA = -1;
    }
}

void Particles_Start(WORLDINFO *world) {
    if (DEBPAGE_AREA != -1) {
        edppStartPage(DEBPAGE_AREA);
    }
    if (world->page_pp != -1) {
        edppStartPage((u8)world->page_pp);
    }
    DebrisSetRenderGroup(1);
    if (world->page_anim >= 0) {
        edanimStartPage(world->page_anim);
    }
}

void Particles_Stop(WORLDINFO *world) {
    if (world->page_anim != -1) {
        edanimStopPage(world->page_anim);
    }
    if (world->page_pp != -1) {
        edppStopPage((i8)(u8)world->page_pp);
    }
    if (DEBPAGE_CHARACTER != -1) {
        edppStopPage((i8)DEBPAGE_CHARACTER);
    }
    if (DEBPAGE_GENERAL != -1) {
        edppStopPage((i8)DEBPAGE_GENERAL);
    }
    if (DEBPAGE_AREA != -1) {
        edppStopPage((i8)DEBPAGE_AREA);
    }
    DebFreeAllCreatedEffects();
}

void SetEffectVisibility(char *name, i32 visible) {
    WORLDINFO *world = WorldInfo_CurrentlyActive();
    i32 type = LookupDebrisEffectPageOnly(name, (i8)world->page_pp);

    if (type != -1) {
        if (visible != 0) {
            DebrisTypeStatusAlwaysOn(type);
        } else {
            DebrisTypeStatusAlwaysOff(type);
        }
    }
}

void AddCameraRain(WORLDINFO *world, i32 mode) {
    NUVEC position;
    if ((world->current_level->flags & LEVEL_CAMERA_RAIN) != 0) {
        position = GameCam->position;
        position.x += GameCam->dir.x * 2.0;
        position.y += GameCam->dir.y * 2.0;
        position.z += GameCam->dir.z * 2.0;
        AddVariableShotDebrisEffectTimed1(world->game_debris_sys->entries[mode].effect, &position, 0x3c, FRAMETIME, 0, 0, NULL);
    }
}
