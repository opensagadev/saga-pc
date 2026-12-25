#include <new>
#include "globals.h"
#include "legoapi/actions/character/suit.h"
#include "legoapi/audio/sfx.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/legoapi_types.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

void Shadow_SetMode(void) {
    i32 i;
    ShadowMode = 0;
    for (i = 0; i < 8; ++i) {
        GAMEOBJECT *player = Player[i];
        if (player != NULL && player->player.suit != NULL && (player->player.suit->flags & SUIT_SHADOW) != 0) {
            ShadowMode = 1;
            return;
        }
    }
}
