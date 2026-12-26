#include <new>
#include "legoapi/items/objects/things.h"
#include "legoapi/legoapi_types.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* The game's ThingManager. LoadPermData creates it with four slots; the PC
 * build registers no things in it. */

extern "C" {
    GameThingManager *theGameThings = NULL;
}

GameThingManager::GameThingManager(i32 max_things) : ThingManager(max_things) {
    theGameThings = this;
}

GameThingManager::~GameThingManager() {
    theGameThings = NULL;
}

void GameThingManager::AddOnceOnlyThings() {
}

extern "C" void fun_005b16d0() {
}

void CreateThingManager() {
    theGameThings = new GameThingManager(4);
}
