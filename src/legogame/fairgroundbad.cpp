#include <new>
#include "gameapi/ai/aisys/aipath.h"
#include "gameapi/ai/aisys/aisys.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/world/levels/episodeVI.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    /* Fairground party split locator. */
    static AILOCATOR *FairgroundSplitPartyLocator;

    void FairgroundbadA_Init(WORLDINFO *world) {
        FairgroundSplitPartyLocator = AIPathFindLocator(world->ai_sys, "Split_Party");
    }

    /* Moves the split-party locator onto the one player standing in the split area; two or more players there
       leave it alone. */
    void FairgroundbadA_Update(WORLDINFO *world) {
        i32 count = 0;
        GAMEOBJECT *found = NULL;
        NUVEC *position = NULL;
        GAMEOBJECT *object;
        i32 index;
        if (FairgroundSplitPartyLocator == NULL) {
            return;
        }
        for (index = 0; index < 8; ++index) {
            object = Player[index];
            if (object != NULL && (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && object->dead == 0 &&
                (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                position = &object->collision_position;
                if (!(position->x < -57.0 || position->x > -47.0f || position->z < -5.2f || position->z > -4.22f)) {
                    if (++count >= 2) {
                        return;
                    }
                    found = object;
                }
            }
        }
        if (found == NULL) {
            return;
        }
        FairgroundSplitPartyLocator->position = *position;
        if (found->collision_position.y < 1.1f) {
            FairgroundSplitPartyLocator->position.y = 1.5f;
        } else {
            FairgroundSplitPartyLocator->position.y = 0.0f;
        }
        FairgroundSplitPartyLocator->position.y = GameShadow(NULL, &FairgroundSplitPartyLocator->position, 0.2f, -1);
        AISysGetPathPos2(world->ai_sys, &FairgroundSplitPartyLocator->position, &FairgroundSplitPartyLocator->path_info,
                         &FairgroundSplitPartyLocator->position, NULL, 0xff);
    }

    void FairgroundbadA_Draw(WORLDINFO *world) {
    }
}
