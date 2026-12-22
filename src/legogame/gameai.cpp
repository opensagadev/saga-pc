#include "gameapi/ai/aisys/aipath.h"
#include "gameapi/ai/aisys/aiscript_types.h"
#include "gameapi/ai/aisys/aisys.h"
#include "gameapi/ai/aisys/gameaiscript.h"
#include "gameapi/edtools/edfile.h"
#include "globals.h"
#include "legoapi/actions/character/suit.h"
#include "legoapi/ai/core/aisysall.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/ai/core/legoai.h"
#include "legoapi/ai/game/aipathcnxhelper.h"
#include "legoapi/ai/game/aitrigger.h"
#include "legoapi/ai/game/creature.h"
#include "legoapi/ai/game/starwars_gameai.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/characters.h"
#include "legoapi/characters/core/charconfig.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/contexts.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/cutscenes/gcutscn.h"
#include "legoapi/gizmo/base/gizflow.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmo/object/gizbuildit.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/gizmos/door/zipups.h"
#include "legoapi/gizmos/object/gizbuildits.h"
#include "legoapi/gizmos/object/gizobstacles.h"
#include "legoapi/gizmos/object/newblowup.h"
#include "legoapi/gizmos/transport/gizportal.h"
#include "legoapi/gizmos/traps/gizforce.h"
#include "legoapi/gizmos/traps/gizturret.h"
#include "legoapi/gizmos/trigger/ai.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/collect/batarang.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/items/objects/gameobjects.h"
#include "legoapi/items/objects/gameobjects_types.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/menus/screens/arcade.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/props/doors/door.h"
#include "legoapi/props/objects/legoapi_signal.h"
#include "legoapi/props/system/socksys.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/fx.h"
#include "legoapi/render/fx/edsplines.h"
#include "legoapi/render/light/lighting.h"
#include "legoapi/render/light/surfaces.h"
#include "legoapi/text_tables.h"
#include "legoapi/world/area.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/hub.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d/nuspline.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nuanim3.h"
#include "nu2api/nucore/nugcutscene.h"
#include "nu2api/nucore/nulist.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nuang.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include <float.h>
#include <string.h>
#include <stdio.h>
#include "legoapi/props/objects/tightrope.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void GameaiNuError(void) {
}

extern "C" void *CutScene_FindInst(void *, char *);

// The VC8 intrinsic declaration (<intrin.h>), with its own types.
// NOLINTNEXTLINE(google-runtime-int)
extern "C" void __movsd(unsigned long *, unsigned long const *, unsigned int);

extern "C" char AIGizmoNameBuffer[16];

extern "C" char AIProcessingOutputText[11];

typedef struct AIONCEATTACKER {
    GAMEOBJECT *object;
    f32 distance;
} AIONCEATTACKER;

extern "C" i32 OpponentCanAcquire(APIOBJECT *observer, APIOBJECT *target, f32 distance, u64 awareness, f32 dx, f32 dz) {
    f32 facing_dot;
    if (party_under_cover != 0 && ((observer->motion_flags & 0x400) == 0 || (target->motion_flags & 0x400) == 0)) {
        return 0;
    }
    if (awareness & ((u64)1 << target->object_id)) {
        return 1;
    }
    if ((WORLD->object_sys->line_of_sight[observer->object_id] & ((u64)1 << target->object_id)) == 0) {
        return 0;
    }
    if (observer->flags_low & 0x800) {
        return 1;
    }
    facing_dot = observer->owner->facing_direction.x * dx + observer->owner->facing_direction.z * dz;
    if (facing_dot >= 0.0f) {
        return 1;
    }
    if (distance < observer->hear_distance && (target->owner->portal_flags & APIOBJECT_MADE_NOISE) != 0) {
        return 1;
    }
    return 0;
}

void AlertSurroundingCreatures(GAMEOBJECT *object, NUVEC *position) {
    if (object != NULL &&
        ((object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 || (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 ||
         (object->flags_1f8 & (APIOBJECT_SIDE_BADDIE | APIOBJECT_SIDE_NEUTRAL)) != 0 ||
         (object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_GHOST) != 0)) {
        return;
    }
    alert_obj = object;
    alert_pos = *position;
    alert_timer = alert_time;
}

void GameCreatureOpponentSelection(AISYS *system, i32 count, APIOBJECT **objects, i32 goody_count, APIOBJECT **goodies, i32 baddy_count,
                                   APIOBJECT **baddies, u64 awareness, f32 unused) {
    i32 i;
    i32 j;
    f32 distance;
    i32 complete;
    APIOBJECT *object;
    i32 budget;
    APIOBJECT *goody;
    f32 best_distance;
    APIOBJECT *best_baddy;
    APIOBJECT *baddy;
    i32 have_distance;
    GAMEOBJECT *baddy_object;
    i16 baddy_id;
    AIPACKET *packet;
    f32 metric;
    u64 bit;
    u64 goody_knows;
    u64 baddy_knows;
    GAMEOBJECT *owner;
    NUVEC difference = {0.0f, 0.0f, 0.0f};
    distance = 0.0f;
    budget = 32;
    complete = 0;
    if (system == NULL || goody_count == 0) {
        return;
    }
    if (baddy_count == 0) {
        complete = 1;
    }
    if (alert_obj != NULL && (alert_obj->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 &&
        (alert_obj->flags_1f8 & (APIOBJECT_SIDE_BADDIE | APIOBJECT_SIDE_NEUTRAL)) == 0 &&
        (alert_obj->character_data->game_character->flags_090 & CHARACTER_RUNTIME_GHOST) == 0) {
        for (i = 0; i < baddy_count; ++i) {
            baddy = baddies[i];
            if ((baddy->awareness & ((u64)1 << alert_obj->object_id)) != 0) {
                baddy->owner->alert_target = alert_obj;
                baddy->owner->alert_timer = 5.0f;
            } else if (WORLD->rooms_visible_ptr[baddy->owner->portal_room] != 0) {
                difference.x = alert_pos.x - baddy->collision_position.x;
                if (difference.x < baddy->hear_distance) {
                    difference.z = alert_pos.z - baddy->collision_position.z;
                    if (difference.z < baddy->hear_distance) {
                        difference.y = alert_pos.y - baddy->collision_position.y;
                        if (difference.y < baddy->max_view_height && difference.y > baddy->min_view_height) {
                            distance = difference.x * difference.x + difference.z * difference.z;
                            if (!(distance < baddy->hear_distance * baddy->hear_distance)) {
                                continue;
                            }
                            if ((((u64)1 << alert_obj->object_id) & WORLD->object_sys->line_of_sight[baddy->object_id]) != 0 ||
                                (alert_obj->collision_position.x - baddy->collision_position.x) *
                                            (alert_obj->collision_position.x - baddy->collision_position.x) +
                                        (alert_obj->collision_position.z - baddy->collision_position.z) *
                                            (alert_obj->collision_position.z - baddy->collision_position.z) >
                                    baddy->view_distance * baddy->view_distance) {
                                baddy->owner->alert_target = alert_obj;
                                baddy->awareness |= (u64)1 << alert_obj->object_id;
                                awareness |= baddy->awareness;
                                baddy->owner->alert_timer = 5.0f;
                            }
                        }
                    }
                }
            }
        }
        alert_timer -= FRAMETIME;
        if (alert_timer <= 0.0f) {
            alert_obj = NULL;
        }
    }
    if (system->goody_idx >= goody_count) {
        system->goody_idx = 0;
    }
    // Pending choices survive budget exhaustion. Publish only after a pass
    // finishes without changing the baddies' assignments.
    while (budget > 0 && !complete) {
        while (system->goody_idx < goody_count && budget > 0) {
            best_distance = 1.0e9f;
            goody = goodies[system->goody_idx];
            best_baddy = NULL;
            i = 0;
            if (baddy_count > 0) {
                budget -= baddy_count;
                do {
                    baddy = baddies[i];
                    have_distance = 0;
                    if (baddy == goody || baddy->ai->pending_opponent == goody) {
                        continue;
                    }
                    if (baddy->owner->flags_ef0 & APIOBJECT_CANNOT_BE_SEEN) {
                        goody->awareness &= ~((u64)1 << baddy->object_id);
                    } else if (goody->awareness & ((u64)1 << baddy->object_id)) {
                        distance = NuVecDist(&baddy->position, &goody->position, &difference);
                        have_distance = 1;
                        if (distance >= goody->view_distance + baddy->ai_visibility_extension) {
                            goody->awareness &= ~((u64)1 << baddy->object_id);
                        }
                    } else if (WORLD->object_sys->line_of_sight[goody->object_id] & ((u64)1 << baddy->object_id)) {
                        distance = NuVecDist(&baddy->position, &goody->position, &difference);
                        have_distance = 1;
                        if (OpponentCanAcquire(goody, baddy, distance, awareness, difference.x, difference.z)) {
                            goody->awareness |= (u64)1 << baddy->object_id;
                            awareness |= goody->awareness;
                        }
                    }
                    if (goody->owner->flags_ef0 & APIOBJECT_CANNOT_BE_SEEN) {
                        baddy->awareness &= ~((u64)1 << goody->object_id);
                    } else if ((APIOBJECT *)baddy->owner->alert_target == goody) {
                        baddy->awareness |= (u64)1 << goody->object_id;
                        awareness |= baddy->awareness;
                    } else if (baddy->awareness & ((u64)1 << goody->object_id)) {
                        if (!have_distance) {
                            distance = NuVecDist(&baddy->position, &goody->position, &difference);
                        }
                        have_distance = 1;
                        if (distance >= baddy->view_distance + goody->ai_visibility_extension) {
                            baddy->awareness &= ~((u64)1 << goody->object_id);
                        }
                    } else if (WORLD->object_sys->line_of_sight[baddy->object_id] & ((u64)1 << goody->object_id)) {
                        if (!have_distance) {
                            distance = NuVecDist(&baddy->position, &goody->position, &difference);
                        }
                        have_distance = 1;
                        if (OpponentCanAcquire(baddy, goody, distance, awareness, -difference.x, -difference.z)) {
                            baddy->awareness |= (u64)1 << goody->object_id;
                            awareness |= baddy->awareness;
                        }
                    }
                    if (!(goody->awareness & ((u64)1 << baddy->object_id)) && !(baddy->awareness & ((u64)1 << goody->object_id))) {
                        continue;
                    }
                    if (!have_distance) {
                        distance = NuVecDist(&baddy->position, &goody->position, &difference);
                    }
                    baddy_object = baddy->owner;
                    baddy_id = baddy_object->id;
                    if (baddy_id == id_JAWA || baddy_id == id_UGNAUGHT) {
                        if (!ZapTarget(goody->owner)) {
                            baddy->owner->excluded_opponents |= (u64)1 << goody->object_id;
                        }
                    } else if ((goody->character_data->model_flags & CHARACTER_MODEL_UNTARGETABLE) ||
                               ((baddy_object->combat_flags4 & 1) && goody->owner != player && goody->owner != player2) ||
                               (goody->owner->id == id_DRAGBOMB && baddy_id != id_ATAT)) {
                        baddy_object->excluded_opponents |= (u64)1 << goody->object_id;
                    }
                    if (!(baddy->owner->excluded_opponents & ((u64)1 << goody->object_id))) {
                        if (baddy->ai->pending_nearest_metric > distance) {
                            baddy->ai->pending_nearest_opponent = goody;
                            baddy->ai->pending_nearest_metric = distance;
                        }
                        if (baddy->ai->opponent == goody) {
                            metric = distance - OpponentSelectionHysteresis;
                        } else {
                            metric = distance;
                        }
                        if (baddy->awareness & ((u64)1 << goody->object_id)) {
                            if (baddy->ai->pending_opponent != NULL) {
                                if (goody->player_controlled && (baddy->owner->portal_flags & APIOBJECT_PREFERS_PLAYERS)) {
                                    if (!baddy->ai->pending_opponent->player_controlled || metric < baddy->ai->pending_opponent_metric) {
                                        best_distance = distance;
                                        best_baddy = baddy;
                                    }
                                }
                            } else if (!(baddy->ai->flags & AIPACKET_NEEDS_LINE_OF_SIGHT) ||
                                       (WORLD->object_sys->line_of_sight[baddy->object_id] & ((u64)1 << goody->object_id)) ||
                                       (APIOBJECT *)baddy->owner->alert_target == goody) {
                                if (metric < best_distance) {
                                    best_distance = distance;
                                    best_baddy = baddy;
                                }
                            }
                        }
                    }
                    if (baddy->owner->id == id_JAWA || baddy->owner->id == id_UGNAUGHT) {
                        goody->owner->excluded_opponents |= (u64)1 << baddy->object_id;
                    } else if (baddy->character_data->model_flags & CHARACTER_MODEL_UNTARGETABLE) {
                        goody->owner->excluded_opponents |= (u64)1 << baddy->object_id;
                    }
                    if (!(goody->owner->excluded_opponents & ((u64)1 << baddy->object_id))) {
                        if (goody->ai->pending_nearest_metric > distance) {
                            goody->ai->pending_nearest_opponent = baddy;
                            goody->ai->pending_nearest_metric = distance;
                        }
                        if (goody->ai->opponent == baddy) {
                            metric = distance - OpponentSelectionHysteresis;
                        } else {
                            metric = distance;
                        }
                        if ((goody->awareness & ((u64)1 << baddy->object_id)) &&
                            (!(goody->ai->flags & AIPACKET_NEEDS_LINE_OF_SIGHT) ||
                             (WORLD->object_sys->line_of_sight[goody->object_id] & ((u64)1 << baddy->object_id)))) {
                            if (metric < goody->ai->pending_opponent_metric) {
                                goody->ai->pending_opponent = baddy;
                                goody->ai->pending_opponent_metric = distance;
                            } else if (goody->ai->pending_opponent != NULL && goody->ai->pending_opponent->owner != NULL &&
                                       goody->ai->pending_opponent->owner->player.character_context == CHARACTER_CONTEXT_STUNNED &&
                                       baddy->owner->player.character_context != CHARACTER_CONTEXT_STUNNED) {
                                goody->ai->pending_opponent = baddy;
                                goody->ai->pending_opponent_metric = distance;
                            }
                        }
                    }
                } while (++i < baddy_count);
                if (best_baddy != NULL && best_baddy->ai->pending_opponent != goody) {
                    best_baddy->ai->pending_opponent = goody;
                    best_baddy->ai->pending_opponent_metric = best_distance;
                    system->reset_flags |= 2;
                    if (!(goody->owner->excluded_opponents & ((u64)1 << best_baddy->object_id)) &&
                        (goody->awareness & ((u64)1 << best_baddy->object_id))) {
                        if (!(goody->ai->flags & AIPACKET_PENDING_OPPONENT_IS_A_THREAT) ||
                            goody->ai->pending_opponent_metric > best_distance) {
                            goody->ai->pending_opponent = best_baddy;
                            goody->ai->pending_opponent_metric = best_distance;
                            goody->ai->flags |= AIPACKET_PENDING_OPPONENT_IS_A_THREAT;
                        }
                    }
                }
            }
            ++system->goody_idx;
            if (system->goody_idx >= goody_count) {
                system->goody_idx = 0;
                if (system->reset_flags & 2) {
                    system->reset_flags &= ~2u;
                    complete = 0;
                } else {
                    complete = 1;
                }
            }
        }
    }
    if (!complete) {
        return;
    }
    system->goody_idx = 0;
    nbaddies_can_see_players = 0;
    // Losing LOS alone does not erase the seen history; losing awareness does.
    for (j = 0; j < goody_count; ++j) {
        object = goodies[j];
        for (i = 0; i < baddy_count; ++i) {
            baddy = baddies[i];
            bit = (u64)1 << baddy->object_id;
            goody_knows = bit & object->awareness;
            if (goody_knows != 0 && (WORLD->object_sys->line_of_sight[object->object_id] & bit) != 0) {
                object->owner->seen_opponents |= bit;
            } else {
                owner = object->owner;
                if ((owner->seen_opponents & bit) != 0 && goody_knows == 0) {
                    owner->seen_opponents &= ~bit;
                }
            }
            bit = (u64)1 << object->object_id;
            baddy_knows = baddy->awareness & bit;
            if (baddy_knows != 0 && (WORLD->object_sys->line_of_sight[baddy->object_id] & bit) != 0) {
                baddy->owner->seen_opponents |= bit;
            } else {
                owner = baddy->owner;
                if ((owner->seen_opponents & bit) != 0 && baddy_knows == 0) {
                    owner->seen_opponents &= ~bit;
                }
            }
        }
    }
    for (i = 0; i < count; ++i) {
        object = objects[i];
        object->ai->opponent = object->ai->pending_opponent;
        object->ai->opponent_metric = object->ai->pending_opponent_metric;
        object->ai->flags = ((object->ai->flags >> 1 ^ object->ai->flags) & 0x800) ^ object->ai->flags;
        object->ai->nearest_opponent = object->ai->pending_nearest_opponent;
        object->ai->nearest_opponent_metric = object->ai->pending_nearest_metric;
        object->ai->pending_nearest_opponent = NULL;
        object->ai->pending_nearest_metric = 1.0e9f;
        object->ai->pending_opponent = NULL;
        object->ai->pending_opponent_metric = 1.0e9f;
        object->ai->flags &= ~AIPACKET_PENDING_OPPONENT_IS_A_THREAT;
        if (awareness & ((u64)1 << object->object_id)) {
            object->ai->flags |= AIPACKET_DRAWS_ATTENTION;
        } else {
            object->ai->flags &= ~AIPACKET_DRAWS_ATTENTION;
        }
        object->owner->portal_flags &= ~APIOBJECT_MADE_NOISE;
        object->owner->excluded_opponents = 0;
        if ((player != NULL && (object->owner->seen_opponents & ((u64)1 << player->object_id))) ||
            (player2 != NULL && (object->owner->seen_opponents & ((u64)1 << player2->object_id)))) {
            ++nbaddies_can_see_players;
        }
        if (object->owner->opponent != NULL) {
            object->ai->opponent = (APIOBJECT *)object->owner->opponent;
            object->ai->opponent_metric = NuVecDist(&object->ai->opponent->position, &object->position, &difference);
            if (object->ai->opponent->ai->opponent == object) {
                object->ai->flags |= AIPACKET_OPPONENT_IS_A_THREAT;
            } else {
                object->ai->flags &= ~AIPACKET_OPPONENT_IS_A_THREAT;
            }
        }
    }
}

void MakeBaddiesForgetAboutParty(i32 check_hostility) {
    GAMEOBJECT *baddies[64];
    GAMEOBJECT *party[64];
    i32 baddie_count = 0;
    i32 party_count = 0;
    GAMEOBJECT **baddie_cursor = baddies;
    GAMEOBJECT **party_cursor = party;
    GAMEOBJECT *object = Obj;
    i32 count = HIGHGAMEOBJECT;
    i32 i;
    i32 j;
    for (i = 0; i < count; ++i, ++object) {
        if ((object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 || (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 ||
            object->dead != 0) {
            continue;
        }
        if ((object->flags_1f8 & APIOBJECT_SIDE_BADDIE) != 0) {
            ++party_count;
            *party_cursor++ = object;
        } else if ((object->flags_1f8 & APIOBJECT_SIDE_NEUTRAL) == 0) {
            ++baddie_count;
            *baddie_cursor++ = object;
        }
    }
    if (check_hostility != 0) {
        for (i = 0; i < baddie_count; ++i) {
            for (j = 0; j < party_count; ++j) {
                if ((party[j]->awareness & ((u64)1 << baddies[i]->object_id)) != 0 &&
                    (WORLD->object_sys->line_of_sight[party[j]->object_id] & ((u64)1 << baddies[i]->object_id)) != 0) {
                    return;
                }
            }
        }
    }
    for (i = 0; i < baddie_count; ++i) {
        for (j = 0; j < party_count; ++j) {
            party[j]->awareness &= ~((u64)1 << baddies[i]->object_id);
            baddies[i]->awareness &= ~((u64)1 << party[j]->object_id);
        }
    }
    object = Obj;
    for (i = 0; i < HIGHGAMEOBJECT; ++i, ++object) {
        if ((object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 || (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 ||
            object->dead != 0) {
            continue;
        }
        object->ai_packet.flags &= ~0x5800;
        object->ai_packet.opponent = NULL;
        object->ai_packet.opponent_metric = 1000000000.0f;
        object->ai_packet.nearest_opponent = NULL;
        object->ai_packet.nearest_opponent_metric = 1000000000.0f;
        object->ai_packet.pending_nearest_opponent = NULL;
        object->ai_packet.pending_nearest_metric = 1000000000.0f;
        object->ai_packet.pending_opponent = NULL;
        object->ai_packet.pending_opponent_metric = 1000000000.0f;
        object->awareness = 0;
        object->seen_opponents = 0;
        object->alert_target = NULL;
    }
    party_under_cover = 0;
    alert_obj = NULL;
    alert_timer = 0.0f;
    if (StartupGameFlag1 == 0 || (VADER_ADATA != NULL && WORLD->area == VADER_ADATA) || party_cant_be_under_cover != 0) {
        return;
    }
    {
        i32 all_under_cover = 1;
        for (i = 0; i < 8; ++i) {
            GAMEOBJECT *player = Player[i];
            if (player == NULL || (player->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 ||
                (player->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 || player->dead != 0 || (player->flags_ef3 & 1) != 0) {
                continue;
            }
            if (player->helmet == HELMET_STORMTROOPER ||
                ((FreePlay != 0 || WORLD->current_level == HUB_LDATA) &&
                 (player->character_data->model_flags & (CHARACTER_MODEL_BADDIE | CHARACTER_MODEL_NEUTRAL)) != 0 &&
                 player->player.takeover_source == NULL)) {
                party_under_cover = 1;
            }
            if ((player->character_data->model_flags & CHARACTER_MODEL_UNTARGETABLE) == 0) {
                all_under_cover = 0;
            }
        }
        if (all_under_cover != 0) {
            party_under_cover = 1;
        }
    }
}

extern "C" void GameAttackInit(void) {
}

i32 CanFightLikeAJedi(GAMEOBJECT *object) {
    if (CharCategory_IsCategory(object, 0) != 0) {
        return 1;
    }
    if (object->id == id_GRIEVOUS) {
        return 1;
    }
    if (object->id == id_BODYGUARD) {
        return 1;
    }
    return object->id == id_IMPERIALGUARD;
}

static void CreatureInteractionOrbit(APIOBJECT *object, NUVEC *difference, APIOBJECT *centre, f32 radius) {
    f32 magnitude_squared;
    f64 squared_distance;
    f64 radius_squared;
    f32 fraction;
    i32 angle;
    i32 turn;
    i32 limit;
    magnitude_squared = difference->x * difference->x + difference->z * difference->z;
    squared_distance = magnitude_squared;
    radius_squared = radius * radius;
    if (squared_distance < radius_squared) {
        difference->x = object->position.x - centre->position.x;
        difference->z = object->position.z - centre->position.z;
        angle = NuAtan2D(difference->x, difference->z);
        difference->x = object->ai->movement_destination.x - centre->position.x;
        difference->z = object->ai->movement_destination.z - centre->position.z;
        turn = NuAtan2D(difference->x, difference->z);
        turn = NuAngSub(turn, angle);
        fraction = ai_moveradius / radius;
        limit = (i32)((f64)fraction * AIPathAngularScale);
        if (turn > limit) {
            turn = limit;
        } else if (turn < -limit) {
            turn = -limit;
        }
        angle = NuAngAdd(angle, turn);
        difference->x = 0.0f;
        difference->y = 0.0f;
        difference->z = radius;
        NuVecRotateY(difference, difference, angle);
        object->ai->movement_position.x = centre->position.x + difference->x;
        object->ai->movement_position.y = object->ai->movement_destination.y;
        object->ai->movement_position.z = centre->position.z + difference->z;
    }
}

void GameCreatureInteraction2D(AISYS *system, i32 object_count, APIOBJECT **objects, i32 *immovable, f32 delta_time) {
    i32 index;
    i32 first_index;
    i32 second_index;
    i32 first_fixed;
    i32 second_fixed;
    APIOBJECT *first;
    APIOBJECT *second;
    NUVEC difference;
    f32 radius;
    f32 minimum;
    for (index = 0; index < object_count; ++index) {
        first = objects[index];
        first->ai->antinode_timer -= delta_time;
        if (first->ai->antinode_timer < 0.0f) {
            first->ai->antinode_timer = 0.0f;
        }
    }
    for (first_index = 0; first_index < object_count - 1; ++first_index) {
        first = objects[first_index];
        for (second_index = first_index + 1; second_index < object_count; ++second_index) {
            second = objects[second_index];
            radius = first->ai->mover_height + second->ai->mover_height;
            difference.x = first->ai->movement_position.x - second->ai->movement_position.x;
            if (difference.x > radius || (minimum = -radius) > difference.x) {
                continue;
            }
            difference.z = first->ai->movement_position.z - second->ai->movement_position.z;
            if (difference.z > radius || difference.z < minimum) {
                continue;
            }
            if (((GAMEOBJECT *)first)->collision_min.y > ((GAMEOBJECT *)second)->collision_max.y ||
                ((GAMEOBJECT *)second)->collision_min.y > ((GAMEOBJECT *)first)->collision_max.y) {
                continue;
            }
            if (first->collision_link == second || second->collision_link == first) {
                continue;
            }
            if (immovable != NULL) {
                first_fixed = immovable[first_index];
                second_fixed = immovable[second_index];
            } else {
                first_fixed = 0;
                second_fixed = 0;
            }
            if (first->flags_low & 0x80) {
                first_fixed = 1;
            }
            if (second->flags_low & 0x80) {
                second_fixed = 1;
            }
            if (second->ai_collision_priority < first->ai_collision_priority) {
                first_fixed = 1;
            } else if (second->ai_collision_priority > first->ai_collision_priority) {
                second_fixed = 1;
            } else {
                continue;
            }
            if (first_fixed && second_fixed) {
                continue;
            }
            if (!(NuFsqrt(difference.x * difference.x + difference.z * difference.z) < radius)) {
                continue;
            }
            difference.y = 0.0f;
            if (first_fixed) {
                if (first->ai_collision_priority > second->ai_resolved_collision_priority) {
                    second->ai_resolved_collision_priority = first->ai_collision_priority;
                    difference.x = -difference.x;
                    difference.z = -difference.z;
                    CreatureInteractionOrbit(second, &difference, first, radius);
                }
            } else if (second_fixed) {
                if (second->ai_collision_priority > first->ai_resolved_collision_priority) {
                    first->ai_resolved_collision_priority = second->ai_collision_priority;
                    CreatureInteractionOrbit(first, &difference, second, radius);
                }
            } else {
                first->ai_resolved_collision_priority = second->ai_collision_priority;
                difference.x = -difference.x;
                difference.z = -difference.z;
                CreatureInteractionOrbit(second, &difference, first, radius);
            }
            if (first->ai->antinode_timer > antinode_time && second->ai->antinode_timer > antinode_time) {
                if (first->ai->antinode_timer > second->ai->antinode_timer) {
                    second->ai->antinode_timer = first->ai->antinode_timer;
                    second->ai->antinode_clockwise = first->ai->antinode_clockwise;
                } else {
                    first->ai->antinode_timer = second->ai->antinode_timer;
                    first->ai->antinode_clockwise = second->ai->antinode_clockwise;
                }
            } else if (second->ai->antinode_timer > antinode_time) {
                first->ai->antinode_timer = second->ai->antinode_timer;
                first->ai->antinode_clockwise = second->ai->antinode_clockwise;
            } else if (first->ai->antinode_timer > 0.0f) {
                second->ai->antinode_timer = first->ai->antinode_timer;
                second->ai->antinode_clockwise = first->ai->antinode_clockwise;
            }
            if ((first->motion_flags ^ second->motion_flags) & 1) {
                first->ai->flags |= AIPACKET_DRAWS_ATTENTION;
                second->ai->flags |= AIPACKET_DRAWS_ATTENTION;
            }
        }
    }
    AISysCreatureAntinodeInteraction(system, object_count, objects, immovable);
}

static i32 GameAIWallShuffle(GAMEOBJECT *object) {
    AIPATHNODE *node;
    AIPATHNODE *other_node;
    u16 angle;
    NUVEC wall_direction;
    NUVEC lateral;
    NUVEC ray;
    NUVEC opposite;
    NUVEC movement;
    f32 first_distance;
    f32 second_distance;
    f32 distance;
    f32 scale;

    object->flags_ef4 |= 0x10000;
    other_node = &object->ai_packet.path_info.path
                      ->nodes[object->ai_packet.path_info.connection->node_indices[object->ai_packet.path_info.direction == 0]];
    node = &object->ai_packet.path_info.path
                ->nodes[object->ai_packet.path_info.connection->node_indices[object->ai_packet.path_info.direction]];
    if (object->player.character_context == CHARACTER_CONTEXT_WALL_SHUFFLE) {
        angle = object->player.takeover_start_angle;
        wall_direction.x = 0.0f;
        wall_direction.y = 0.0f;
        wall_direction.z = 1.0f;
        NuVecRotateY(&wall_direction, &wall_direction, angle);
    } else {
        NuVecSub(&lateral, &other_node->position, &node->position);
        lateral.y = 0.0f;
        NuVecNorm(&lateral, &lateral);
        NuVecRotateY(&lateral, &lateral, 0x4000);
        opposite.x = -lateral.x;
        opposite.y = 0.0f;
        opposite.z = -lateral.z;
        ray = lateral;
        if (NewRayCastScaleYMask(&node->position, &ray, 0.0f, 1.0f, 0,
                                 GetSurfaceInfoDefaultMask.word | GetSurfaceInfoRuntimeMask.word | 0x5f) != 0) {
            first_distance = NuVecMag(&ray);
        } else {
            first_distance = 1.0e9f;
        }
        ray = opposite;
        if (NewRayCastScaleYMask(&node->position, &ray, 0.0f, 1.0f, 0,
                                 GetSurfaceInfoDefaultMask.word | GetSurfaceInfoRuntimeMask.word | 0x5f) != 0) {
            second_distance = NuVecMag(&ray);
        } else {
            second_distance = 1.0e9f;
        }
        if (first_distance < 1.0e9 || second_distance < 1.0e9) {
            if (second_distance > first_distance) {
                wall_direction = lateral;
            } else {
                wall_direction = opposite;
            }
        }
        angle = NuAtan2D(wall_direction.x, wall_direction.z);
    }
    movement.x = object->ai_packet.movement_position.x - object->position.x;
    movement.y = 0.0f;
    movement.z = object->ai_packet.movement_position.z - object->position.z;
    distance = NuVecMag(&movement);
    if (distance > ai_moveradius) {
        scale = ai_moveradius / distance;
        scale = scale * 2.0;
        NuVecScale(&movement, &movement, scale);
    }
    NuVecRotateY(&movement, &movement, -angle);
    movement.z = 0.0f;
    NuVecRotateY(&movement, &movement, angle);
    NuVecScale(&wall_direction, &wall_direction, ai_moveradius);
    NuVecAdd(&movement, &movement, &wall_direction);
    object->ai_packet.movement_position.x = object->position.x + movement.x;
    object->ai_packet.movement_position.y = object->position.y;
    object->ai_packet.movement_position.z = object->position.z + movement.z;
    return 1;
}

extern "C" void GameAIResetPathConnections(AISYS *system) {
    AIPATH *path;
    AIPATHCNX *connection;
    i32 path_index;
    i32 connection_index;
    if (system->path_sys != NULL) {
        for (path_index = 0; path_index < system->path_sys->path_count; ++path_index) {
            path = system->path_sys->paths[path_index];
            for (connection_index = 0; connection_index < path->connection_count; ++connection_index) {
                connection = &path->connections[connection_index];
                connection->traversal_flags[0] = connection->original_traversal_flags[0];
                if (LEGO_AIPATHCNX_BLOCKAGE != 0) {
                    connection->traversal_flags[0] &= ~LEGO_AIPATHCNX_BLOCKAGE;
                }
                connection->traversal_flags[1] = connection->original_traversal_flags[1];
                if (LEGO_AIPATHCNX_BLOCKAGE != 0) {
                    connection->traversal_flags[1] &= ~LEGO_AIPATHCNX_BLOCKAGE;
                }
            }
        }
    }
}

static void GameAIUpdateArea(AIAREA *area) {
    i32 area_index = area - WORLD->ai_sys->areas;
    GAMEOBJECT *object;
    i32 index;
    NUVEC local;
    u64 outside_bit;
    i32 inside_low;
    area->runtime_flags &= ~7u;
    object = Obj;
    for (index = 0; index < HIGHGAMEOBJECT; ++index, ++object) {
        if ((object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 || (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0) {
            continue;
        }
        if (object->dead != 0 && !(object->invulnerable_timer > 0.0f) && (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
            continue;
        }
        NuVecSub(&local, &object->position, &area->position);
        NuVecRotateY(&local, &local, -area->rotation);
        if (local.x >= -area->half_width && (f64)local.y >= (f64)-0.1f && local.z >= -area->half_depth && local.x <= area->half_width &&
            local.y <= area->height && local.z <= area->half_depth) {
            inside_low = 1 << area_index;
            U64_PAIR(object->ai_area_mask) |= inside_low;
            if ((object->flags_1fc_half & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                area->runtime_flags |= 1;
            }
            if ((object->flags_1f8 & APIOBJECT_SIDE_BADDIE) != 0) {
                area->runtime_flags |= 4;
            } else if ((object->flags_1f8 & APIOBJECT_SIDE_NEUTRAL) == 0) {
                area->runtime_flags |= 2;
            }
        } else {
            outside_bit = (u64)1 << area_index;
            object->ai_area_mask[0] &= ~(u32)outside_bit;
            object->ai_area_mask[1] &= ~(u32)(outside_bit >> 32);
        }
    }
}

void GameAISysStartFrame(AISYS *system) {
    i32 path_index;
    i32 connection_index;
    i32 script_index;
    AIPATH *path;
    AIPATHCNX *connection;
    AIPATHNODE *node;
    if (system == NULL || netclient != 0) {
        return;
    }
    if (system->path_sys != NULL) {
        for (path_index = 0; path_index < system->path_sys->path_count; ++path_index) {
            memset(system->path_sys->paths[path_index]->updated_node_bits, 0,
                   sizeof(system->path_sys->paths[path_index]->updated_node_bits));
            PCByteCopy(system->path_sys->paths[path_index]->previous_inside_node_bits,
                       system->path_sys->paths[path_index]->inside_node_bits, 0x20);
            memset(system->path_sys->paths[path_index]->inside_node_bits, 0, sizeof(system->path_sys->paths[path_index]->inside_node_bits));
        }
        for (path_index = 0; path_index < system->path_sys->path_count; ++path_index) {
            for (connection_index = 0; connection_index < system->path_sys->paths[path_index]->connection_count; ++connection_index) {
                path = system->path_sys->paths[path_index];
                connection = &path->connections[connection_index];
                node = &system->path_sys->paths[path_index]->nodes[connection->node_indices[0]];
                if (node->has_special != 0) {
                    AIPathNodeUpdatePos(system, system->path_sys->paths[path_index], node);
                }
                path = system->path_sys->paths[path_index];
                node = &path->nodes[connection->node_indices[1]];
                if (node->has_special != 0) {
                    AIPathNodeUpdatePos(system, path, node);
                }
            }
        }
    }
    if (system->next_area_check < system->area_count) {
        GameAIUpdateArea(&system->areas[system->next_area_check]);
        ++system->next_area_check;
        if (system->next_area_check >= system->area_count) {
            system->next_area_check = 0;
        }
    }
    for (script_index = 0; script_index < WORLD->script_processor_count; ++script_index) {
        if ((WORLD->script_processors[script_index].processor.flags & AISCRIPTPROCESS_INACTIVE) == 0) {
            AIScriptProcess(system, NULL, NULL, &WORLD->script_processors[script_index].processor, FRAMETIME);
        }
    }
}

i32 CheckPosAIArea(AIAREA *area, NUVEC *position, float tolerance) {
    NUVEC local_position;
    if (area == NULL || position == NULL) {
        return 0;
    }

    NuVecSub(&local_position, position, &area->position);
    NuVecRotateY(&local_position, &local_position, -area->rotation);

    return local_position.x + tolerance >= -area->half_width && local_position.y + tolerance >= -0.1f &&
           local_position.z + tolerance >= -area->half_depth && local_position.x - tolerance <= area->half_width &&
           local_position.y - tolerance <= area->height && local_position.z - tolerance <= area->half_depth;
}

extern "C" u8 LevelCharacterTypeID(char *name) {
    i32 index;
    if (NuStrICmp(name, "Everyone") == 0) {
        return 0x40;
    }
    if (CurrentStoryCList != NULL) {
        for (index = 0; CurrentStoryCList[index].model_id != -1 && index < 64; ++index) {
            if (NuStrICmp(name, apicharsys->char_data[CurrentStoryCList[index].model_id].name) == 0) {
                return index;
            }
        }
    }
    return -1;
}

extern "C" const char *GameAISkipCharacters[4] = {"Batman", "Robin", "Glide_Pack", NULL};
f32 OpponentSelectionHysteresis = 0.5f;

static i32 IsSpecialRouteCharacterSkipped(char *name) {
    i32 index;
    for (index = 0; GameAISkipCharacters[index] != NULL; ++index) {
        if (NuStrICmp(name, (char *)GameAISkipCharacters[index]) == 0) {
            return 1;
        }
    }
    return 0;
}

extern "C" u8 SpecialRouteCharacterTypeID(char *name) {
    i32 route;
    i32 skipped = 0;
    i32 suit;
    i32 index;
    if (NuStrICmp(name, "Everyone") == 0) {
        return 0x40;
    }
    for (suit = 0; suit < 10; ++suit) {
        if (NuStrICmp(name, SuitRecordInit[suit].suit_character_name) == 0) {
            return suit;
        }
    }
    if (CurrentStoryCList != NULL) {
        for (route = 0; CurrentStoryCList[route].model_id != -1 && route < 64;) {
            char *candidate = apicharsys->char_data[CurrentStoryCList[route + skipped].model_id].name;
            i32 skip = 0;
            for (index = 0; GameAISkipCharacters[index] != NULL; ++index) {
                if (NuStrICmp(candidate, (char *)GameAISkipCharacters[index]) == 0) {
                    skip = 1;
                    break;
                }
            }
            if (skip) {
                ++skipped;
            } else {
                if (NuStrICmp(name, apicharsys->char_data[CurrentStoryCList[route + skipped].model_id].name) == 0) {
                    return route + 10;
                }
                ++route;
            }
        }
    }
    return -1;
}

extern "C" char *LevelCharacterName(u8 index) {
    if (index != 0xff && CurrentStoryCList != NULL && CurrentStoryCList[index].model_id != -1) {
        return apicharsys->char_data[CurrentStoryCList[index].model_id].name;
    }
    return NULL;
}

extern "C" char *SpecialRouteCharacterName(u8 id) {
    i32 route;
    i32 skipped = 0;
    if (id != 0xff) {
        if (id < 10) {
            return SuitRecordInit[id].suit_character_name;
        }
        route = 0;
        while (CurrentStoryCList[route + skipped].model_id != -1 && route + skipped < 64) {
            if (IsSpecialRouteCharacterSkipped(apicharsys->char_data[CurrentStoryCList[route + skipped].model_id].name)) {
                ++skipped;
            } else {
                if (route + 10 == id) {
                    return apicharsys->char_data[CurrentStoryCList[route + skipped].model_id].name;
                }
                ++route;
            }
        }
    }
    return NULL;
}

extern "C" i32 LevelCharacterGlobalID(u8 index) {
    if (index != 0xff && CurrentStoryCList != NULL) {
        return CurrentStoryCList[index].model_id;
    }
    return -1;
}

extern "C" i32 GlobalCharacterTypeID(char *name) {
    i32 index;
    for (index = 0; index < apicharsys->character_count; ++index) {
        if (NuStrICmp(name, apicharsys->char_data[index].name) == 0) {
            return index;
        }
    }
    return -1;
}

extern "C" char *GlobalCharacterName(i32 id) {
    if (id != -1 && id < apicharsys->character_count) {
        return apicharsys->char_data[id].name;
    }
    return NULL;
}

extern "C" void GlobalCharacterRender(NUVEC *position, i16 angle, i32 character, i32 unused, void *creature) {
    i16 layers[32];
    i32 model_id;
    i32 count;
    CHARACTER_MODEL_LAYERS *model;
    u32 layer_mask;
    NUVEC scale;
    NUMTX matrix;
    if (character < CHARCOUNT) {
        model_id = apicharsys->playermodelids[character];
        if (model_id != -1) {
            model = &apicharsys->models[model_id];
            layer_mask = apicharsys->char_data[character].game_character->layer_mask;
            count = GCDataList[model->model_id].make_layer_list(model, layers, layer_mask);
            if (count > 0) {
                angle = NuAngAdd(angle, 0x8000);
                scale.x = scale.y = scale.z = CDataList[character].model_scale;
                NuMtxSetScale(&matrix, &scale);
                NuMtxTranslate(&matrix, position);
                NuMtxPreRotateY(&matrix, angle);
                NuHGobjRndr(model->hierarchy, &matrix, count, layers);
            }
        }
    }
}

extern "C" void *GlobalCharacterHGobj(i32 id) {
    i16 model;
    if (id == -1) {
        return NULL;
    }
    model = apicharsys->playermodelids[id];
    if (model != -1) {
        return apicharsys->models[model].hierarchy;
    }
    return NULL;
}

extern "C" i32 GameAIActionParseSpeed(char *name, u8 *speed) {
    if (NuStrICmp(name, "RUN") == 0) {
        *speed = AI_ACTION_SPEED_RUN;
        return 1;
    }
    if (NuStrICmp(name, "WALK") == 0) {
        *speed = AI_ACTION_SPEED_WALK;
        return 1;
    }
    if (NuStrICmp(name, "TIPTOE") == 0) {
        *speed = AI_ACTION_SPEED_TIPTOE;
        return 1;
    }
    return 0;
}

f32 GetCharacterGoalSpeed(APIOBJECT *object) {
    if (object == NULL || object->ai == NULL) {
        return 0.0f;
    }
    switch (object->ai->goal_speed_mode) {
        case 0:
            return object->character_data->game_character->run_speed * FRAMETIME;
        case 1:
            return object->character_data->game_character->walk_speed * FRAMETIME;
        case 2:
            return object->character_data->game_character->tiptoe_speed * FRAMETIME;
        default:
            return 0.0f;
    }
}

extern "C" f32 GetViewRange(i32 id) {
    if (id == -1) {
        return 0.0f;
    }
    return apicharsys->char_data[id].game_character->viewdistance;
}

extern "C" f32 GetHearDistance(i32 id) {
    if (id == -1) {
        return 0.0f;
    }
    return apicharsys->char_data[id].game_character->heardistance;
}

extern "C" f32 GetMaxViewHeight(i32 id) {
    if (id == -1) {
        return 0.0f;
    }
    return apicharsys->char_data[id].game_character->maxviewheight;
}

extern "C" f32 GetMinViewHeight(i32 id) {
    if (id == -1) {
        return 0.0f;
    }
    return apicharsys->char_data[id].game_character->minviewheight;
}

APIOBJECT *GetNamedAPIObject(void *system_pointer, char *name) {
    AISYS *system;
    GAMEOBJECT *object;
    AICREATURE *creature;
    i32 index;
    char player_name[64];
    system = (AISYS *)system_pointer;
    object = NULL;
    if (system != NULL) {
        for (index = 0; index < HIGHGAMEOBJECT; index++) {
            if ((Obj[index].flags_1fc & APIOBJECT_FLAG_IN_USE) == 0) {
                continue;
            }
            if (Obj[index].creature && Obj[index].ai_packet.creature_index != AIPACKET_NO_CREATURE) {
                creature = &system->creatures[Obj[index].ai_packet.creature_index];
                if (creature != NULL && NuStrICmp(creature->name, name) == 0) {
                    object = &Obj[index];
                    break;
                }
            }
            if (NuStrICmp(Obj[index].character_data->name, name) == 0) {
                object = &Obj[index];
                break;
            }
        }
    }
    if (object != NULL) {
        return (APIOBJECT *)object;
    }
    if (NuStrICmp(name, "player") == 0) {
        object = player;
    } else if (NuStrICmp(name, "player_2") == 0) {
        object = player != Player[0] ? Player[0] : Player[1];
    } else {
        for (index = 0; index < 8; index++) {
            if (Player[index] == NULL) {
                continue;
            }
            sprintf(player_name, "Player%d", index);
            if (NuStrICmp(player_name, name) == 0) {
                object = Player[index];
                break;
            }
        }
    }
    if (object != NULL) {
        return (APIOBJECT *)object;
    }
    return NULL;
}

NUVEC *GetAICreatureOrigin(AISYS *system, AIPACKET *packet) {
    AICREATURE *creature;
    NUVEC offset;
    i32 across;
    if (system == NULL || packet == NULL || packet->creature_index == AIPACKET_NO_CREATURE) {
        return NULL;
    }
    if ((packet->navigation_flags & AIPACKET_NAV_ORIGIN_SET) == 0) {
        creature = &system->creatures[packet->creature_index];
        across = (packet->group_column + 1) / 2;
        offset.x = across * creature->x_spacing;
        if ((packet->group_column & 1) != 0) {
            offset.x = -offset.x;
        }
        offset.y = 0.0f;
        offset.z = -creature->z_spacing * packet->group_row;
        NuVecRotateY(&offset, &offset, creature->y_rotation);
        NuVecAdd(&packet->creature_origin, &offset, &creature->position);
        packet->navigation_flags |= AIPACKET_NAV_ORIGIN_SET;
    }
    return &packet->creature_origin;
}

extern "C" void GameAILoad(AISYS *system, i32 version, NUGSCN *unused2, VARIPTR *buffer, VARIPTR *buffer_end) {
    /* Allocates through this uninitialised cursor against the system's storage end, not the caller's
       buffer. */
    VARIPTR cursor;
    char tag[8];
    i32 tag_length;
    if (version <= 11 && system->path_sys != NULL) {
        i32 path_index;
        for (path_index = 0; path_index < system->path_sys->path_count; ++path_index) {
            i32 connection;
            AIPATH *path = system->path_sys->paths[path_index];
            for (connection = 0; connection < path->connection_count; ++connection) {
                AIPATHCNX *entry = &path->connections[connection];
                i32 side;
                for (side = 0; side < 2; ++side) {
                    entry->traversal_flags[side] = 0;
                    entry->original_traversal_flags[side] = 0;
                }
            }
        }
    }

    tag_length = EdFileReadChar();
    if (tag_length != 0 && tag_length <= 8) {
        EdFileRead(tag, tag_length);
        if (NuStrICmp(tag, "LEGO") == 0) {
            EdFileReadInt();
            system->game_sys = AISysBufferAlloc(&cursor, &system->storage_end, 4);
        }
    }
}

extern "C" i32 AIRespawnOnPath(APIOBJECT *apiobject) {
    GAMEOBJECT *object = (GAMEOBJECT *)apiobject;
    if (object->dead == 0 && (apiobject->ai->path_info.flags & AIPATHINFO_FLAG_ON_PATH) == 0 && (object->flags_1fc_word & 0x2000) != 0 &&
        (object->character_data->model_flags & CHARACTER_MODEL_NO_OFFPATH_TELEPORT) == 0 &&
        object->objptr->player.character_context != CHARACTER_CONTEXT_DOOMED && object->objptr->player.takeover_source == NULL &&
        object->respawn_timer > 2.0f) {
        if ((object->character_data->model_flags & CHARACTER_MODEL_CANNOT_BIG_JUMP) == 0) {
            StartBigJump(object->objptr, &object->respawn_position, 0, 0.5f, 1.0f, 0);
        } else {
            object->start_position = object->respawn_position;
            object->position = object->respawn_position;
            object->velocity = v000;
            ResetPlayerMoves(object->objptr);
            object->respawn_timer = 0.0f;
        }
    }
    return 0;
}

extern "C" i32 AIBigJumpToDestination(APIOBJECT *apiobject, NUVEC *destination) {
    GAMEOBJECT *object = (GAMEOBJECT *)apiobject;
    GAMEOBJECT *owner;
    if (destination != NULL && object != NULL && object->objptr != NULL && object->dead == 0 &&
        object->objptr->player.character_context != CHARACTER_CONTEXT_DOOMED) {
        owner = object->objptr;
        if (owner->player.takeover_source != NULL) {
            SnapCreaturePos(owner, destination, 0, NULL, 0);
        } else if ((object->character_data->model_flags & CHARACTER_MODEL_CANNOT_BIG_JUMP) == 0) {
            StartBigJump(owner, destination, 0, 0.5f, 1.0f, 0);
        } else {
            object->start_position = *destination;
            object->position = *destination;
            object->velocity = v000;
            ResetPlayerMoves(owner);
            object->respawn_timer = 0.0f;
        }
    }
    return 1;
}

extern "C" i32 GameFindAlternativeSpecialObject(AISYS *system, nuhspecial_s *special) {
    return EquivalentObject_Find(WorldInfo_CurrentlyActive(), special);
}

APIOBJECT *GameAPIOBJECTFromObjID(u8 object_id) {
    GAMEOBJECT *object;
    u32 flags;
    if (object_id < HIGHGAMEOBJECT) {
        object = &Obj[object_id];
        flags = object->flags_1fc_word;
        if ((flags & APIOBJECT_FLAG_IN_USE) == 0) {
            return NULL;
        }
        if ((flags & APIOBJECT_FLAG_CHARACTER) == 0 && object->ai_packet.reset_mode != AIPACKET_RESET_IN_CRATE) {
            return NULL;
        }
        if (object->dead != 0 && !(object->invulnerable_timer > 0.0f)) {
            return NULL;
        }
        return (APIOBJECT *)object;
    }
    return NULL;
}

void GameAISysSetGame(void) {
    AIPathCnxHelperSysInitFn = NULL;
    if (StartupGameFlag0 != 0) {
        Indy_GameAISysInit();
    } else if (StartupGameFlag1 != 0) {
        StarWars_GameAISysInit();
    } else {
        Batman_GameAISysInit();
    }
}

void GameAISysInit(void) {
    RegisterAIScriptActions(lego_aiactiondefs);
    RegisterAIScriptConditions(lego_aiconditiondefs);
    InitFn_LevelCharacterTypeID(LevelCharacterTypeID);
    InitFn_SpecialRouteCharacterTypeID(SpecialRouteCharacterTypeID);
    InitFn_LevelCharacterName(LevelCharacterName);
    InitFn_SpecialRouteCharacterName(SpecialRouteCharacterName);
    InitFn_LevelCharacterGlobalID(LevelCharacterGlobalID);
    InitFn_GlobalCharacterTypeID(GlobalCharacterTypeID);
    InitFn_GlobalCharacterName(GlobalCharacterName);
    InitFn_GlobalCharacterRender(GlobalCharacterRender);
    InitFn_GlobalCharacterHGobj(GlobalCharacterHGobj);
    InitFn_ClearAICreatures(ClearAICreatures);
    InitFn_GetCharacterGoalSpeedFn(GetCharacterGoalSpeed);
    InitFn_GetViewRange(GetViewRange);
    InitFn_GetHearDistance(GetHearDistance);
    InitFn_GlobalGetMaxViewHeight(GetMaxViewHeight);
    InitFn_GlobalGetMinViewHeight(GetMinViewHeight);
    InitFn_GameAILoad(GameAILoad);
    InitFn_AIActionParseSpeed(GameAIActionParseSpeed);
    InitFn_AIRespawnOnPath(AIRespawnOnPath);
    InitFn_AIBigJumpToDestination(AIBigJumpToDestination);
    InitFn_FindAlternativeSpecialObjectFn(GameFindAlternativeSpecialObject);
    InitFn_APIOBJECTFromObjIDFn(GameAPIOBJECTFromObjID);
    InitFn_GetNamedAPIObject(GetNamedAPIObject);
    InitFn_GetAICreatureOrigin(GetAICreatureOrigin);
    default_path_heighttol = 0.2f;
    AiLoadActivationDifficulty = 1;
    AiLoadMinimumRespawnTime = 0.0f;
    AiLoadMaximumRespawnTime = 0.0f;
    AiLoadMinimumRespawnCount = 0;
    AiLoadMaximumRespawnCount = 0;
    SetScriptErrorLevel(1);
    GameAISysSetGame();
}

i32 TryToTeleportToNextNode(GAMEOBJECT *object, AIPATHNODE *node, i32 tightrope) {
    NUVEC position;
    if (!object->creature && (object->ai_packet.path_info.flags & AIPATHINFO_FLAG_ON_PATH) != 0 &&
        (object->offscreen_time >= OFFSCREEN_CATCHUP_TIME ||
         (object->model_draw_result == 0 && (object->player.tag_flags & APIOBJECT_TAG_DISABLED) == 0 && drop_back_in_timer > 0.0f))) {
        position = node->position;
        position.y = object->bounds_half_height + position.y;
        if (NuCameraClipTestSphere(&position, object->bounds_half_height, &NuMtxSetIdentityTemplate) != 0) {
            if (tightrope != 0) {
                if (TightRope_SnapTo(object, &node->position) != 0) {
                    object->helper_type = 0;
                    object->special_move_timer = 0.0f;
                    object->helper_wait = 0;
                    object->ai_packet.path_update_flag = 0;
                    return 1;
                }
            } else {
                object->ai_packet.owner->position = node->position;
                object->initial_position = object->ai_packet.owner->position;
                object->collision_position = object->ai_packet.owner->position;
                plr_lastpos = object->collision_position;
                object->start_position = object->collision_position;
                object->velocity = v000;
                InitSurfaceInfo(object);
                SetObjOnSurface(object, 0);
                object->special_move_timer = 0.0f;
                object->helper_type = 0;
                object->helper_wait = 0;
                object->ai_packet.path_update_flag = 0;
                if (object->player.takeover_source == NULL) {
                    Player_ClearContext(object, 0);
                    Player_ResetContexts(&object->player);
                }
                return 1;
            }
        }
    }
    return 0;
}

void SetSpecialMove(GAMEOBJECT *object, AIPATHNODE *node, AIPATHNODE *source, i8 type) {
    object->special_move_timer = 0.0f;
    object->ai_packet.special_move_node = node;
    object->helper_type = (u8)type;
    object->helper_wait = 0;
    object->special_move_source = source;
}

void ClearSpecialMove(GAMEOBJECT *object) {
    object->special_move_timer = 1.0f;
    object->ai_packet.special_move_node = NULL;
    object->helper_type = 0;
    object->helper_wait = 0;
    object->special_move_source = NULL;
    object->indy_guideline_state.guideline = NULL;
    object->indy_guideline_state.endpoint = 0;
}

void AIPathCnxControlSysReset(AI_CONTROL_SYSTEM *system) {
    i32 index;
    if (system == NULL) {
        return;
    }
    memset(&system->available, 0, sizeof(system->available));
    memset(&system->active, 0, sizeof(system->active));
    memset(system->controllers, 0, (u32)system->capacity * sizeof(AI_CONTROL_SLOT));
    for (index = 0; index < system->capacity; ++index) {
        NuLinkedListAppend(&system->available, &system->controllers[index].links);
    }
}

struct AIPATHCNXCONTROLLER_s *AIPathCnxControllerCreate(AI_CONTROL_SYSTEM *system, AISYS *ai, AIPATH *path, char *from, char *to,
                                                        i32 target_type, char *target_name, i32 fake_animation_id, i32 gizmo_output) {
    nuhspecial_s special;
    struct AIPATHCNXCONTROLLER_s *controller = NULL;
    void *target = NULL;
    AIPATHCNX *connection;
    GIZMO *gizmo;
    i32 direction;
    u8 index;
    memset(&special, 0, sizeof(special));
    if (system != NULL && from != NULL && to != NULL) {
        connection = (AIPATHCNX *)AIPAthFindPathCnx(ai, path, from, to, &direction);
        if (connection != NULL) {
            switch (target_type) {
                case AIPATHCNX_TARGET_SPECIAL:
                    if (target_name != NULL) {
                        NuSpecialFind(ai->scene, &special, target_name, 1);
                    }
                    break;
                case AIPATHCNX_TARGET_CUTSCENE:
                    target = CutScene_FindInst(WORLD->cutscene_sys, target_name);
                    break;
                case AIPATHCNX_TARGET_BUILDIT:
                    target = GizBuildIt_Find(WORLD, target_name);
                    break;
                case AIPATHCNX_TARGET_GIZMO:
                    target = GizmoFindByName(WORLD->gizmo_sys, -1, target_name);
                    break;
                case AIPATHCNX_TARGET_BLOWUP:
                    gizmo = GizmoFindByName(WORLD->gizmo_sys, blowup_gizmotype_id, target_name);
                    if (gizmo != NULL) {
                        target = gizmo->object;
                    }
                    break;
                case AIPATHCNX_TARGET_FAKE_ANIMATION:
                    if (fake_animation_id < 0 || fake_animation_id >= 1) {
                        return NULL;
                    }
                    break;
                case AIPATHCNX_TARGET_FLOW:
                    target = FlowBoxFindByName(WORLD->giz_flow, target_name);
                    break;
                case AIPATHCNX_TARGET_FORCE:
                    gizmo = GizmoFindByName(WORLD->gizmo_sys, force_gizmotype_id, target_name);
                    if (gizmo != NULL) {
                        target = gizmo->object;
                    }
                    break;
                case AIPATHCNX_TARGET_OBSTACLE:
                    gizmo = GizmoFindByName(WORLD->gizmo_sys, obstacle_gizmotype_id, target_name);
                    if (gizmo != NULL) {
                        target = gizmo->object;
                    }
                    break;
                case AIPATHCNX_TARGET_ZIPUP:
                    gizmo = GizmoFindByName(WORLD->gizmo_sys, zipup_gizmotype_id, target_name);
                    if (gizmo != NULL) {
                        target = gizmo->object;
                    }
                    break;
            }
        }
        if (target != NULL || NuSpecialExistsFn(&special) != 0 || target_type == AIPATHCNX_TARGET_FAKE_ANIMATION) {
            controller = (struct AIPATHCNXCONTROLLER_s *)NuLinkedListGetHead(&system->available);
            if (controller != NULL) {
                NuLinkedListRemove(&system->available, &controller->links);
                NuLinkedListAppend(&system->active, &controller->links);
                for (index = 0; index < ai->path_sys->path_count; ++index) {
                    if (ai->path_sys->paths[index] == path) {
                        controller->path_index = index;
                        break;
                    }
                }
                controller->connection = connection;
                controller->flags_word = (u16)((controller->flags_word & ~1u) | (direction & 1));
                controller->gizmo_output = gizmo_output;
                if (target != NULL) {
                    controller->target = target;
                } else if (NuSpecialExistsFn(&special) != 0) {
                    controller->special = special;
                } else {
                    controller->fake_animation_id = fake_animation_id;
                }
                controller->target_type = (u8)target_type;
            }
        }
    }
    return controller;
}

extern "C" void AIPathCnxControllerDestroy(AI_CONTROL_SYSTEM *system, AI_CONTROL_SLOT *controller) {
    if (system != NULL && controller != NULL) {
        NuLinkedListRemove(&system->active, &controller->links);
        memset(controller, 0, sizeof(*controller));
        NuLinkedListAppend(&system->available, &controller->links);
    }
}

void AIPathCnxControllerSetOnRange(struct AIPATHCNXCONTROLLER_s *controller, i32 first, i32 last) {
    i32 end;
    i32 frame;
    NUINSTANIM *animation;
    void *data;
    NUGSCN *scene;
    if (controller == NULL) {
        return;
    }
    end = 1;
    switch (controller->target_type) {
        case AIPATHCNX_TARGET_SPECIAL:
            animation = (NUINSTANIM *)NuSpecialGetInstAnim(&controller->special);
            if (animation != NULL) {
                scene = controller->special.scene;
                data = scene->instance_animation_data[animation->animation_index];
                if (data != NULL) {
                    end = (i32)NuAnimEndFrameOld(data);
                }
            }
            break;
        case AIPATHCNX_TARGET_CUTSCENE:
            end = (i32)controller->target_cutscene->scene->duration;
            break;
        case AIPATHCNX_TARGET_BUILDIT:
        case AIPATHCNX_TARGET_GIZMO:
        case AIPATHCNX_TARGET_BLOWUP:
        case AIPATHCNX_TARGET_FLOW:
            return;
        case AIPATHCNX_TARGET_FAKE_ANIMATION:
            end = (i32)fakeanimendframe[controller->fake_animation_id];
            break;
    }
    if (end > 1024) {
        end = 1024;
    }
    if (first == -1) {
        first = end;
    } else if (first == -2) {
        first = end - 1;
    }
    if (last == -1) {
        last = end;
    } else if (last == -2) {
        last = end - 1;
    }
    if (first < 1) {
        first = 1;
    }
    if (last > end) {
        last = end;
    }
    last--;
    for (frame = first - 1; frame <= last; ++frame) {
        controller->on_frames[frame / 32] |= 1u << (frame % 32);
    }
}

void AIPathCnxControlSysUpdate(AI_CONTROL_SYSTEM *system) {
    struct AIPATHCNXCONTROLLER_s *controller;
    NUINSTANIM *animation;
    INSTNUGCUTSCENE *cut;
    void *data;
    i32 end;
    i32 frame;
    i32 active;
    u16 flags;
    u16 zipup_flags;
    if (system == NULL) {
        return;
    }
    controller = (struct AIPATHCNXCONTROLLER_s *)NuLinkedListGetHead(&system->active);
    while (controller != NULL) {
        controller->flags_word &= (u16)~0x20u;
        active = 1;
        switch (controller->target_type) {
            case AIPATHCNX_TARGET_SPECIAL:
                if ((controller->flags_word & 4) != 0 && NuSpecialGetVisibilityFn(&controller->special) == 0) {
                    active = 0;
                    break;
                }
                animation = (NUINSTANIM *)NuSpecialGetInstAnim(&controller->special);
                if (animation != NULL && controller->special.scene->instance_animation_data[animation->animation_index] != NULL) {
                    data = controller->special.scene->instance_animation_data[animation->animation_index];
                    end = (i32)NuAnimEndFrameOld(data);
                    if (end > 1024) {
                        end = 1024;
                    }
                    frame = (i32)animation->ltime;
                    if (frame >= 1) {
                        if (frame > end) {
                            frame = end;
                        }
                    } else {
                        frame = 1;
                    }
                } else {
                    frame = 1;
                }
                --frame;
                active = controller->on_frames[frame / 32] & (1 << (frame % 32));
                break;
            case AIPATHCNX_TARGET_CUTSCENE:
                cut = (INSTNUGCUTSCENE *)controller->target;
                end = (i32)cut->scene->duration;
                if (end > 1024) {
                    end = 1024;
                }
                frame = (i32)cut->current_frame;
                if (frame < 1) {
                    frame = 1;
                } else if (frame > end) {
                    frame = end;
                }
                --frame;
                active = controller->on_frames[frame / 32] & (1 << (frame % 32));
                break;
            case AIPATHCNX_TARGET_BUILDIT:
                if (controller->target_buildit->build_state != GIZBUILDIT_BUILD_BUILT) {
                    active = 0;
                }
                break;
            case AIPATHCNX_TARGET_GIZMO:
                if (GizmoGetOutput(WORLD->gizmo_sys, controller->target, controller->gizmo_output, 1) == 0) {
                    active = 0;
                }
                break;
            case AIPATHCNX_TARGET_BLOWUP:
                active = 0;
                if (!controller->target_blowup->blown_up) {
                    active = 1;
                }
                break;
            case AIPATHCNX_TARGET_FLOW:
                if (!controller->target_flowbox->finished) {
                    active = 0;
                }
                break;
            case AIPATHCNX_TARGET_FAKE_ANIMATION:
                end = (i32)fakeanimendframe[controller->fake_animation_id];
                if (end > 1024) {
                    end = 1024;
                }
                frame = (i32)fakeanimframe[controller->fake_animation_id];
                if (frame >= 1) {
                    if (frame > end) {
                        frame = end;
                    }
                } else {
                    frame = 1;
                }
                --frame;
                active = controller->on_frames[frame / 32] & (1 << (frame % 32));
                break;
            case AIPATHCNX_TARGET_FORCE:
                if (GizForce_Complete((GIZFORCE *)controller->target) == 0) {
                    active = 0;
                }
                break;
            case AIPATHCNX_TARGET_OBSTACLE:
                if (controller->target_obstacle->anim_set->state != GAMEANIMSET_STATE_AT_END) {
                    active = 0;
                }
                break;
            case AIPATHCNX_TARGET_ZIPUP:
                zipup_flags = controller->target_zipup->flags_word;
                if ((zipup_flags & ZIPUP_FLAG_ACTIVE) == 0 || (zipup_flags & ZIPUP_FLAG_VISIBLE) == 0) {
                    active = 0;
                }
                break;
        }
        if (active != 0) {
            controller->flags_word |= 0x20;
            controller->connection->open = (u8)((controller->flags_word >> 3) & 1);
            controller->connection->traversal_flags[controller->flags_word & 1] &= ~controller->off_flags;
            controller->connection->traversal_flags[controller->flags_word & 1] |= controller->on_flags;
            flags = controller->flags_word;
            if ((flags & 2) != 0) {
                controller->connection->traversal_flags[(u8)~flags & 1] &= ~controller->off_flags;
                controller->connection->traversal_flags[(u8)~controller->flags_word & 1] |= controller->on_flags;
            }
        } else {
            controller->connection->open = (u8)((controller->flags_word >> 4) & 1);
            controller->connection->traversal_flags[controller->flags_word & 1] &= ~controller->on_flags;
            controller->connection->traversal_flags[controller->flags_word & 1] |= controller->off_flags;
            flags = controller->flags_word;
            if ((flags & 2) != 0) {
                controller->connection->traversal_flags[(u8)~flags & 1] &= ~controller->on_flags;
                controller->connection->traversal_flags[(u8)~controller->flags_word & 1] |= controller->off_flags;
            }
        }
        controller = (struct AIPATHCNXCONTROLLER_s *)NuLinkedListGetNext(&system->active, &controller->links);
    }
}

i32 oneAtOnce_CanAttack(GAMEOBJECT *object, GAMEOBJECT *opponent) {
    if (object == NULL) {
        return 0;
    }
    if ((object->flags_ef4 & APIOBJECT_USE_ONE_AT_ONCE) == 0) {
        return 1;
    }
    if (object->one_at_once_player == 0xff) {
        return 0;
    }
    return Player[object->one_at_once_player] == opponent;
}

i32 nbaddies_can_see_players = 0;
f32 fakeanimendframe[1] = {0};
static AIONCEATTACKER AtOnce_attackingPlayer[8][17] = {0};
f32 party_follow_offsets[8] = {0};
NUVEC alert_pos = {0};
f32 fakeanimframe[1] = {0};
i32 party_under_cover = 0;
i32 party_cant_be_under_cover = 0;
i32 ai_fighting = 0;
i32 WALKSTEALTH = 0;
GAMEOBJECT *alert_obj = 0;
f32 alert_timer = 0;
f32 timetogetlos = 0.0f;
f32 drop_back_in_timer = 0;
i32 active_neutral_count = 0;
i32 test_new_interaction = 0;
i32 debug_ignore_players = 0;
extern "C" char AIGizmoNameBuffer[16] = {0};
static i32 AtOnce_attackersPerRow = 32;
static f32 AtOnce_RowDist = 0.75f;
static f32 AtOnce_InitialRowDist = 0.75f;
f32 alert_time = 10.0f;
i32 GameAiLosDivisor = 2;
f32 DEFENDTIME = 4.0f;
f32 OFFSCREEN_CATCHUP_TIME = 1.0f;
f32 jump_stuck_time = 0.1f;
f32 draw_attention_distance = 2.0f;
f32 GameAiPartyFollowSpacing = 0.2f;

f32 oneAtOnce_GetHoldRange(GAMEOBJECT *object) {
    i32 unassigned = 0;
    i32 row = 0;
    i32 player_index = object->ai_packet.opponent->locator_name_index;
    if ((u32)player_index <= 8) {
        i32 index = 0;
        GAMEOBJECT *candidate = AtOnce_attackingPlayer[player_index][0].object;
        while (candidate != NULL && index < 17) {
            if (candidate == object) {
                return (f32)row * AtOnce_RowDist + AtOnce_InitialRowDist;
            }
            if (candidate->one_at_once_player == 0xff) {
                unassigned++;
            }
            if (unassigned >= AtOnce_attackersPerRow) {
                row++;
                unassigned = 0;
            }
            index++;
            candidate = AtOnce_attackingPlayer[player_index][index].object;
        }
        return AtOnce_InitialRowDist;
    }
    return 0.75f;
}

static i32 AtOnce_maxAttackers = 1;

void oneAtOnce_SetNumAttackers(i32 attackers) {
    if (attackers < 0) {
        attackers = 0;
    }
    if (attackers > 4) {
        attackers = 4;
    }
    AtOnce_maxAttackers = attackers;
}

void oneAtOnce_SetAttackersPerRow(i32 attackers) {
    if (attackers < 0) {
        attackers = 0;
    }
    AtOnce_attackersPerRow = attackers;
}

void oneAtOnce_SetDistPerRow(float distance) {
    if (distance < 0.0f) {
        distance = 0.0f;
    }
    AtOnce_RowDist = distance;
}

void oneAtOnce_SetInitDistPerRow(float distance) {
    if (distance < 0.0f) {
        distance = 0.0f;
    }
    AtOnce_InitialRowDist = distance;
}

void oneAtOnce_MaintainArray(void) {
    GAMEOBJECT *previous_attackers[8][4];
    /* Four explicit zeros: the first four counts are stored from one register and the rest zero-filled. */
    i32 attacker_count[8] = {0, 0, 0, 0};
    i32 previous_count[8] = {0, 0, 0, 0};
    GAMEOBJECT *object;
    GAMEOBJECT *opponent;
    APIOBJECT *opponent_api;
    i32 index;
    i32 player_index;
    i32 slot;
    i32 previous;
    i32 sort_slot;
    u8 old_player;
    f32 distance;

    for (index = 0; index < HIGHGAMEOBJECT; ++index) {
        object = &Obj[index];
        if (object == NULL || (object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 ||
            (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 || object->ai_packet.opponent == NULL ||
            (object->flags_ef4 & APIOBJECT_USE_ONE_AT_ONCE) == 0) {
            continue;
        }
        old_player = object->one_at_once_player;
        if (old_player != 0xff) {
            previous_attackers[old_player][previous_count[old_player]++] = object;
        }
        object->one_at_once_player = 0xff;
        opponent_api = object->ai_packet.opponent;
        opponent = opponent_api->owner;
        for (player_index = 0; player_index < 8; ++player_index) {
            if (opponent == Player[player_index]) {
                slot = attacker_count[player_index];
                AtOnce_attackingPlayer[player_index][slot].object = object;
                AtOnce_attackingPlayer[player_index][slot].distance =
                    NuVecDistSqr(&Player[player_index]->collision_position, &object->collision_position, NULL);
                ++attacker_count[player_index];
                break;
            }
        }
    }
    for (player_index = 0; player_index < 8; ++player_index) {
        AtOnce_attackingPlayer[player_index][attacker_count[player_index]].object = NULL;
        AtOnce_attackingPlayer[player_index][attacker_count[player_index]].distance = 1.0e9f;
    }
    for (player_index = 0; player_index < 8; ++player_index) {
        if (Player[player_index] == NULL) {
            continue;
        }
        for (slot = 0; AtOnce_attackingPlayer[player_index][slot].object != NULL; ++slot) {
            for (previous = 0; previous < 4; ++previous) {
                if (previous_attackers[player_index][previous] == AtOnce_attackingPlayer[player_index][slot].object) {
                    AtOnce_attackingPlayer[player_index][slot].distance =
                        (f32)((f64)AtOnce_attackingPlayer[player_index][slot].distance * 0.75);
                }
            }
            for (sort_slot = 0; sort_slot < attacker_count[player_index] - slot; ++sort_slot) {
                if (AtOnce_attackingPlayer[player_index][sort_slot].distance >
                    AtOnce_attackingPlayer[player_index][sort_slot + 1].distance) {
                    distance = AtOnce_attackingPlayer[player_index][sort_slot].distance;
                    object = AtOnce_attackingPlayer[player_index][sort_slot].object;
                    AtOnce_attackingPlayer[player_index][sort_slot].object = AtOnce_attackingPlayer[player_index][sort_slot + 1].object;
                    AtOnce_attackingPlayer[player_index][sort_slot].distance = AtOnce_attackingPlayer[player_index][sort_slot + 1].distance;
                    AtOnce_attackingPlayer[player_index][sort_slot + 1].object = object;
                    AtOnce_attackingPlayer[player_index][sort_slot + 1].distance = distance;
                }
            }
        }
        for (slot = 0; slot < AtOnce_maxAttackers && AtOnce_attackingPlayer[player_index][slot].object != NULL; ++slot) {
            AtOnce_attackingPlayer[player_index][slot].object->one_at_once_player = (u8)player_index;
        }
    }
}

GAMEOBJECT *AddDynamicCreature(i32 model, NUVEC *position, i32 angle, char *script_name, AIPATHINFO *path_info, AIGROUP *group,
                               i32 set_on_surface, NUGSPLINE *spline, NUVEC *spline_offset, i32 spline_mode, i32 creature_set) {
    GAMEOBJECT *object;
    APIOBJECT *api;
    u32 flags;
    NUVEC point;
    NUVEC offset;
    u16 yaw;
    u16 pitch;
    AIROW *row;
    u32 column;
    if (position == NULL && spline == NULL) {
        return NULL;
    }
    if (NOAICREATURES != 0 && model != id_DRAGBOMB) {
        return NULL;
    }
    if (Arcade_GetMode(NULL) == 0 || (u32)model > 0x153 || apicharsys->playermodelids[model] == -1) {
        return NULL;
    }
    object = AddCreature(model, 0);
    if (object != NULL) {
        api = (APIOBJECT *)object;
        object->flags_1f8 |= APIOBJECT_CREATURE;
        flags = apicharsys->char_data[model].model_flags;
        if ((flags & 0x200) != 0) {
            object->flags_1f8 |= APIOBJECT_SIDE_NEUTRAL;
        } else if ((flags & 4) != 0) {
            object->flags_1f8 |= APIOBJECT_SIDE_BADDIE;
        }
        object->flags_1044 |= 1;
        if ((apicharsys->char_data[model].model_flags & CHARACTER_MODEL_CAN_SHOOT_OFFSCREEN) != 0) {
            object->flags_1044 |= 4;
        }
        api->view_distance = apicharsys->char_data[model].game_character->viewdistance;
        api->hear_distance = apicharsys->char_data[model].game_character->heardistance;
        api->max_view_height = apicharsys->char_data[model].game_character->maxviewheight;
        api->min_view_height = apicharsys->char_data[model].game_character->minviewheight;
        object->ai_packet.flags &= ~0x5000;
        object->portal_flags &= ~0x801;
        object->ai_packet.nearest_opponent = NULL;
        object->ai_packet.antinode_timer = 0.0f;
        object->ai_packet.pending_nearest_opponent = NULL;
        object->ai_packet.pending_nearest_metric = 1000000000.0f;
        object->ai_packet.opponent = NULL;
        object->ai_packet.pending_opponent = NULL;
        object->ai_packet.pending_opponent_metric = 1000000000.0f;
        object->awareness = 0;
        object->seen_opponents = 0;
        object->alert_timer = 0.0f;
        object->timer_ecc = 0.0f;
        object->alert_target = NULL;
        InitPlayerAI(object);
        if (spline != NULL) {
            InitSplinePosition(&object->movement_spline_position, spline, 0.0f, spline_mode);
            PointAlongSpline(object->movement_spline_position.spline, object->movement_spline_position.along, &point, &yaw, &pitch,
                             object->movement_spline_position.looping);
            object->movement_angle = object->facing_angle = object->movement_facing_angle = yaw;
            object->pitch_angle = (u16)-pitch;
            if (spline_offset != NULL) {
                object->movement_spline_offset = *spline_offset;
                if (object->movement_spline_offset.x != 0.0f || object->movement_spline_offset.y != 0.0f ||
                    object->movement_spline_offset.z != 0.0f) {
                    NuVecRotateX(&offset, &object->movement_spline_offset, object->pitch_angle);
                    NuVecRotateY(&offset, &offset, object->movement_angle);
                    NuVecAdd(&point, &point, &offset);
                }
            }
            object->position = point;
        } else {
            object->position = *position;
            object->movement_facing_angle = object->facing_angle = object->movement_angle = (u16)angle;
            if (group != NULL) {
                AddToAIGroup(group, api);
                offset.x = ((object->ai_packet.group_column + 1) / 2) * group->x_spacing;
                if ((object->ai_packet.group_column & 1) != 0) {
                    offset.x = -offset.x;
                }
                offset.y = 0.0f;
                offset.z = -group->z_spacing * object->ai_packet.group_row;
                NuVecRotateY(&offset, &offset, angle);
                NuVecAdd(&object->position, &object->position, &offset);
            }
        }
        ResetPlayerMoves(object);
        object->collision_position = object->position;
        object->initial_position = object->collision_position;
        plr_lastpos = object->collision_position;
        object->start_position = object->collision_position;
        object->velocity = v000;
        GetTopBot(object);
        GameObjectDimensions(object);
        ResetRumble(&object->player.pad->rumble);
        ResetLights(&object->position, &object->lighting_packet, WORLD->rtl_set);
        object->sock_position.sock_index = -1;
        object->sock_position.segment = -1;
        if (WORLD->sock_sys != NULL) {
            if (Door_NextSock != -1 && WORLD->sock_sys->socks[Door_NextSock].valid != 0) {
                complexsockposition_forcesock = Door_NextSock;
            }
            ComplexSockPosition(WORLD->sock_sys, &object->position, object->sock_position.sock_index, object->sock_position.segment,
                                &object->sock_position);
            ComplexSockAngles(&object->player.sock_angles);
        }
        NuVecRotateYValZ(&object->facing_direction, 1.0f, object->movement_angle);
        object->model_draw_result = 1;
        object->use_model_origin = 0;
        object->origin_joint_ready = 0;
        object->flags_ef0 &= ~0x40000;
        if (spline == NULL) {
            InitSurfaceInfo(object);
            if (set_on_surface != 0) {
                SetObjOnSurface(object, 0);
            }
        }
        PortalGameObject(object, 1, 1, -1, WORLD->current_gscn);
        if (reset_restart != 0) {
            object->current_hp = object->max_hitpoints = object->character_data->game_character->hitpoints;
            object->player.shield_hitpoints = object->character_data->game_character->shield_hitpoints;
            object->player.vehicle_secondary_hp = 4;
        }
        object->flags_1fc_word &= ~4;
        object->collision_scale = 1.0f;
        object->dead = 0;
        object->player.character_context = CHARACTER_CONTEXT_NONE;
        object->effect_flags = 0;
        object->flags_1f8 |= 0x100;
        object->flags_1f8 ^= 0x100;
        memset(&object->ai_packet.path_info, 0, sizeof(object->ai_packet.path_info));
        object->ai_packet.inside_path_node = -1;
        object->ai_packet.current_route = AIPACKET_NO_ROUTE;
        object->ai_packet.next_route = 0;
        if (spline == NULL) {
            if (path_info != NULL) {
                AISysCharacterSetPath(&object->ai_packet, path_info->path);
                AISysCharacterSetPathCnx(&object->ai_packet, &object->position, path_info->connection, path_info->direction);
            }
            if (object->ai_packet.path_info.connection == NULL) {
                AISysGetCharacterPathPos(WORLD->ai_sys, api, &object->ai_packet, 0xff, (i8)object->ground_flags);
            }
        }
        AIScriptProcessorInit(WORLD->ai_sys, &object->ai_packet, &object->ai_packet.script_processor, NULL, script_name, NULL, 1, NULL,
                              NULL);
        object->previous_floor_height = 2000000.0f;
        if (object->ai_packet.group != NULL) {
            object->ai_packet.group->member_is_alive |= (u32)((u64)1 << object->ai_packet.group_member_index);
            row = &object->ai_packet.group->rows[object->ai_packet.group_row];
            column = object->ai_packet.group_member_index - object->ai_packet.group_row * object->ai_packet.group->count_across;
            row->is_alive |= (u8)((u64)1 << column);
            if (object->ai_packet.group_column == 0) {
                row->position = object->position;
                row->path_info = object->ai_packet.path_info;
                row->rotation = object->movement_angle;
                row->next_connection = NULL;
                row->flags &= ~2;
            }
        }
        PreResetCode(object);
        PostResetCode(object);
        GameObjectOrigin(object);
        object->ai_update_position = object->last_safe_position = object->position;
        if ((u32)(creature_set - 1) <= 15) {
            object->ai_packet.creature_set = (u8)creature_set;
            ++aicreature_sets_alive[creature_set - 1];
        }
    }
    return object;
}

void AISysGetPathPos2(AISYS *system, NUVEC *position, AIPATHINFO *path_info, NUVEC *path_position, AIPATH *path, i32 flags) {
    if (system != NULL && position != NULL && path_info != NULL) {
        /* The packet is a raw byte buffer (placed above the object as a /GS buffer). */
        u8 packet_data[0x210];
        AIPACKET *packet = (AIPACKET *)packet_data;
        APIOBJECT object;
        memset(&object, 0, sizeof(object));
        memset(packet_data, 0, sizeof(packet_data));
        object.ai = packet;
        object.position = *position;
        packet->terrain_origin = *position;
        AISysGetCharacterPathPos(system, &object, packet, 0xff, 1);
        *path_info = packet->path_info;
        if (path_position != NULL) {
            *path_position = packet->last_path_position;
        }
    }
}

i32 AI_GetMaxGizmos(void *world_ptr) {
    return 32;
}

void AI_AddGizmos(GIZMOSYS *giz, i32 type, void *world_ptr, void *data) {
    LEVEL_SCRIPT_PROCESS *item = ((WORLDINFO *)world_ptr)->script_processors;
    i32 i;
    if (item == NULL) {
        return;
    }
    for (i = 0; i < WORLD->script_processor_count; ++i, ++item) {
        AddGizmo(giz, type, NULL, item);
    }
}

char *AI_GetGizmoName(void *gizmo_pointer) {
    GIZMO *gizmo = (GIZMO *)gizmo_pointer;
    LEVELSCRIPTPROCESS_s *process;
    i8 length;
    if (gizmo == NULL || gizmo->object == NULL) {
        return NULL;
    }
    process = (LEVELSCRIPTPROCESS_s *)gizmo->object;
    if (NuStrLen(process->name) != 0) {
        return process->name;
    }
    if (process->processor.script != NULL && process->processor.script->name != NULL) {
        NuStrNCpy(AIGizmoNameBuffer, process->processor.script->name, sizeof(AIGizmoNameBuffer));
    } else {
        NuStrCpy(AIGizmoNameBuffer, "");
    }
    length = (i8)NuStrLen(AIGizmoNameBuffer);
    if (process->processor.locator_set != NULL) {
        length += (i8)NuStrLen("()");
        length += (i8)NuStrLen(process->processor.locator_set->name);
        if (length < 16) {
            NuStrCat(AIGizmoNameBuffer, "(");
            NuStrCat(AIGizmoNameBuffer, process->processor.locator_set->name);
            NuStrCat(AIGizmoNameBuffer, ")");
        }
    } else if (process->processor.locator != NULL) {
        length += (i8)NuStrLen("()");
        length += (i8)NuStrLen(process->processor.locator->name);
        if (length < 16) {
            NuStrCat(AIGizmoNameBuffer, "(");
            NuStrCat(AIGizmoNameBuffer, process->processor.locator->name);
            NuStrCat(AIGizmoNameBuffer, ")");
        }
    } else if (process->processor.trigger_area != NULL) {
        length += (i8)NuStrLen("()");
        length += (i8)NuStrLen(process->processor.trigger_area->name);
        if (length < 16) {
            NuStrCat(AIGizmoNameBuffer, "(");
            NuStrCat(AIGizmoNameBuffer, process->processor.trigger_area->name);
            NuStrCat(AIGizmoNameBuffer, ")");
        }
    }
    return AIGizmoNameBuffer;
}

i32 AI_GetOutput(void *input, i32 output, i32 mode) {
    GIZMO *gizmo = (GIZMO *)input;
    if (gizmo != NULL && gizmo->object != NULL) {
        return (~(gizmo->script_process->processor.flags >> 1)) & 1;
    }
    return 0;
}

i32 AI_GetNumOutputs(void *gizmo) {
    return 1;
}

extern "C" char AIProcessingOutputText[11] = "Processing";

char *AI_GetOutputName(void *gizmo, i32 output) {
    return AIProcessingOutputText;
}

void AI_Activate(void *input, i32 active) {
    GIZMO *gizmo = (GIZMO *)input;
    LEVEL_SCRIPT_PROCESS *process;
    if (gizmo != NULL && gizmo->object != NULL) {
        process = (LEVEL_SCRIPT_PROCESS *)gizmo->object;
        process->processor.inactive = active == 0;
    }
}

static ADDGIZMOTYPE GizmoRegistryAIAddType = {0};

ADDGIZMOTYPE *AI_RegisterGizmo(i32 type_id) {
    ADDGIZMOTYPE *addtype = &GizmoRegistryAIAddType;
    *addtype = Default_ADDGIZMOTYPE;
    addtype->fns.options = 0x0;
    addtype->fns.early_update_fn = NULL;
    addtype->fns.late_update_fn = NULL;
    addtype->fns.draw_fn = NULL;
    addtype->fns.panel_draw_fn = NULL;
    addtype->fns.activate_rev_fn = NULL;
    addtype->fns.set_visibility_fn = NULL;
    addtype->fns.get_visibility_fn = NULL;
    addtype->fns.get_pos_fn = NULL;
    addtype->fns.using_special_fn = NULL;
    addtype->fns.bolt_hit_plat_fn = NULL;
    addtype->fns.get_best_bolt_target_fn = NULL;
    addtype->fns.bolt_hit_fn = NULL;
    addtype->fns.allocate_progress_data_fn = NULL;
    addtype->fns.clear_progress_fn = NULL;
    addtype->fns.store_progress_fn = NULL;
    addtype->fns.reset_fn = NULL;
    addtype->fns.reserve_buffer_space_fn = NULL;
    addtype->fns.load_fn = NULL;
    addtype->fns.post_load_fn = NULL;
    addtype->fns.add_level_sfx_fn = NULL;
    addtype->name = "AIProcessor";
    addtype->prefix = "ai_";
    addtype->fns.get_max_gizmos_fn = (i32(*)(void *))AI_GetMaxGizmos;
    addtype->fns.add_gizmos_fn = (void *)AI_AddGizmos;
    addtype->fns.get_gizmo_name_fn = (char *(*)(GIZMO *))AI_GetGizmoName;
    addtype->fns.get_output_fn = (i32(*)(GIZMO *, i32, i32))AI_GetOutput;
    addtype->fns.get_output_name_fn = (char *(*)(GIZMO *, i32))AI_GetOutputName;
    addtype->fns.get_num_outputs_fn = (void *)AI_GetNumOutputs;
    addtype->fns.activate_fn = (void (*)(GIZMO *, i32))AI_Activate;
    return addtype;
}

/* Studs the level's active AI characters drop (TotalLevelCoinTally); Gonk
 * droids and characters flagged 0x40 count for nothing. */
u32 GameAI_TotalScore(void) {
    GAMEOBJECT *object = Obj;
    PLAYERCHARACTERCONFIG *config;
    u32 total = 0;
    i32 i;
    for (i = 0; i < HIGHGAMEOBJECT; i++, object++) {
        if ((object->flags_1fc & APIOBJECT_FLAG_IN_USE) != 0 && object->creature &&
            object->ai_packet.creature_index != AIPACKET_NO_CREATURE) {
            config = object->character_data->game_character;
            if ((config->flags_090 & CHARACTER_RUNTIME_CAN_TAKE_OVER) == 0 && object->id != id_GONKDROID) {
                total += (u16)config->coin_value;
            }
        }
    }
    return total;
}

i32 active_goody_count = 0;
i32 active_baddy_count = 0;

void GameAIProcess(void) {
    i32 index;
    u16 angle;
    GAMEOBJECT *object;
    f32 frame_time;
    f32 follow_offset;
    f64 follow_spacing;
    i32 all_under_cover;
    APIOBJECT *object_lists[4][64];
    APIOBJECT **neutral_objects;
    APIOBJECT **interactive_objects;
    APIOBJECT **goodies;
    APIOBJECT **baddies;
    i32 neutral_count;
    i32 interactive_count;
    i32 goody_count;
    i32 baddy_count;
    APIOBJECT **neutral_cursor;
    APIOBJECT **goody_cursor;
    u64 awareness;
    NUVEC direction;
    NUVEC forward;
    u32 combat_flags;
    u32 saved_ai_flags;
    APIOBJECT **interactive_cursor;
    APIOBJECT **baddy_cursor;
    i32 ground_checks;
    u32 update_now;
    i32 defend;
    BOLTTYPE *bolt;
    f32 scale;
    f32 dot;
    f32 threshold;
    AIPATHCNX *connection;
    NUVEC position;
    i32 los_count;
    APIOBJECT *first_player;
    APIOBJECT *second_player;
    f32 hold_time;
    interactive_count = 0;
    goody_count = 0;
    baddy_count = 0;
    neutral_count = 0;
    awareness = 0;
    ai_fighting = 0;
    first_player = NULL;
    second_player = NULL;
    if (player != NULL) {
        first_player = (APIOBJECT *)player;
    }
    if (player2 != NULL) {
        second_player = (APIOBJECT *)player2;
    }
    AISysProcess(WORLD->ai_sys, first_player, second_player);

    object = Obj;
    for (index = 0; index < HIGHGAMEOBJECT; ++object, ++index) {
        if (!((object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && object->dead == 0)) {
            continue;
        }
        object->flags_ef0 &= ~APIOBJECT_WALK_BACKWARDS;
        object->flags_ef4 &= 0xfffc3fffu;
        object->ai_frame_event = 0;
        if (object->use_action_frames != 0) {
            --object->use_action_frames;
        } else if (object->use_action_parameter > 0.0f) {
            object->use_action_parameter -= FRAMETIME;
        } else {
            object->can_use_object = NULL;
            object->use_action = 0;
        }
        if (object->helper_retry_delay != 0) {
            --object->helper_retry_delay;
        }
        if ((object->ai_packet.flags & AIPACKET_DRAWS_ATTENTION) != 0) {
            object->ai_visibility_extension = draw_attention_distance;
        } else {
            object->ai_visibility_extension = 0.0f;
        }
        if (MiniCutCam != 0 && (object->flags_1fc_word & 0x100) != 0) {
            object->player.pad->buttons_held &= GAMEPAD_START;
            object->player.pad->buttons_pressed &= GAMEPAD_START;
        }
        if (object->alert_target != NULL) {
            frame_time = object->alert_timer - FRAMETIME;
            object->alert_timer = frame_time;
            if (frame_time <= 0.0f) {
                object->alert_timer = 0.0f;
                object->alert_target = NULL;
            }
        }
    }
    neutral_objects = object_lists[3];
    interactive_objects = object_lists[2];
    goodies = object_lists[1];
    baddies = object_lists[0];
    interactive_cursor = interactive_objects;
    baddy_cursor = baddies;
    goody_cursor = goodies;
    neutral_cursor = neutral_objects;
    active_neutral_count = 0;
    party_under_cover = 0;
    all_under_cover = 1;
    for (index = 0; index < 8; ++index) {
        object = Player[index];
        if (object != NULL && (object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) != 0 &&
            (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && (object->dead == 0 || object->invulnerable_timer > 0.0f) &&
            (object->flags_ef3 & 1) == 0 && StartupGameFlag1 != 0 && (VADER_ADATA == NULL || WORLD->area != VADER_ADATA) &&
            party_cant_be_under_cover == 0) {
            if (object->helmet == HELMET_STORMTROOPER ||
                ((FreePlay != 0 || WORLD->current_level == HUB_LDATA) &&
                 (object->character_data->model_flags & (CHARACTER_MODEL_BADDIE | CHARACTER_MODEL_NEUTRAL)) != 0 &&
                 object->player.takeover_source == NULL)) {
                if (alert_obj == NULL || alert_obj->player_index == -1 || (alert_obj->flags_ef3 & 1) != 0) {
                    party_under_cover = 1;
                }
            }
            if ((object->character_data->model_flags & CHARACTER_MODEL_UNTARGETABLE) == 0) {
                all_under_cover = 0;
            }
        }
        party_follow_offsets[index] = 0.5f;
    }
    if (StartupGameFlag1 != 0 && (VADER_ADATA == NULL || WORLD->area != VADER_ADATA) && (all_under_cover != 0) &&
        party_cant_be_under_cover == 0) {
        party_under_cover = 1;
    }
    AITriggerSetSysProcess(WORLD->ai_trigger_set);

    follow_spacing = GameAiPartyFollowSpacing;
    follow_offset = 0.0f * follow_spacing + 0.0f;
    for (index = 0; index < 8; ++index) {
        if (index < 2 && player == Player[1]) {
            if (index != 0) {
                object = Player[0];
            } else {
                object = Player[1];
            }
        } else {
            object = Player[index];
        }
        if (object != NULL && (object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) != 0 &&
            (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && (object->dead == 0 || object->invulnerable_timer > 0.0f) &&
            object->player.character_context != CHARACTER_CONTEXT_DEACTIVATED &&
            object->player.character_context != CHARACTER_CONTEXT_STUNNED) {
            if (party_under_cover != 0 && (object->ai_packet.flags & AIPACKET_DRAWS_ATTENTION) != 0) {
                party_under_cover = 0;
            }
            if (!(object->player.camera_screen_position.x > (f64)-0.85f && object->player.camera_screen_position.x < (f64)0.85f &&
                  object->player.camera_screen_position.y > (f64)-0.85f && object->player.camera_screen_position.y < (f64)0.85f) &&
                (object->player.tag_flags & APIOBJECT_TAG_DISABLED) == 0 && drop_back_in_timer > 0.0f) {
                object->ai_packet.flags &= ~AIPACKET_PENDING_OPPONENT_IS_A_THREAT;
                object->ai_packet.pending_nearest_metric = 1.0e9f;
                object->ai_packet.pending_opponent_metric = 1.0e9f;
                object->ai_packet.nearest_opponent = NULL;
                object->ai_packet.pending_nearest_opponent = NULL;
                object->ai_packet.opponent = NULL;
                object->ai_packet.pending_opponent = NULL;
            } else if ((object->flags_1f8 & APIOBJECT_SIDE_BADDIE) != 0) {
                ++baddy_count;
                *baddy_cursor++ = (APIOBJECT *)object;
            } else if ((object->flags_1f8 & APIOBJECT_SIDE_NEUTRAL) != 0) {
                ++neutral_count;
                *neutral_cursor++ = (APIOBJECT *)object;
            } else {
                ++goody_count;
                *goody_cursor++ = (APIOBJECT *)object;
            }
        }
        object = Player[index];
        if (object != NULL && (object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) != 0 &&
            (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && (object->dead == 0 || object->invulnerable_timer > 0.0f) &&
            (object->flags_ef3 & 1) == 0 && object->player_controlled == 0) {
            party_follow_offsets[object->player_index] = follow_offset;
            follow_offset += follow_spacing;
        }
    }
    object = Obj;
    for (index = 0; index < HIGHGAMEOBJECT; ++index, ++object) {
        object->active_trigger_set = NULL;
        if ((object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 || (object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 ||
            object->dead != 0 || object->player.character_context == CHARACTER_CONTEXT_BEEN_TAKEN_OVER) {
            goto interaction;
        }

        if (StartupGameFlag0 != 0) {
            ground_checks = object->ground_flags != 0 || (object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) != 0 ||
                            object->player.character_context == CHARACTER_CONTEXT_FLOAT;
        } else if (StartupGameFlag1 != 0) {
            ground_checks = object->ground_flags != 0 || (object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) != 0;
        } else {
            ground_checks = object->ground_flags != 0 || (object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) != 0 ||
                            object->player.character_context == CHARACTER_CONTEXT_TIGHTROPE ||
                            object->player.character_context == CHARACTER_CONTEXT_FLOAT;
            if (object->player.character_context == CHARACTER_CONTEXT_DEACTIVATED) {
                if ((object->ai_update_flags & APIOBJECT_AI_UPDATE_NOW) != 0) {
                    AISysUpdateCharacterPathPos(WORLD->ai_sys, (APIOBJECT *)object, &object->ai_packet, ground_checks,
                                                object->ai_elapsed_time);
                }
                continue;
            }
        }

        if (object->creature) {
            if ((object->flags_1f8 & APIOBJECT_SIDE_GOODIE_BADDIE) != 0) {
                ++baddy_count;
                *baddy_cursor++ = (APIOBJECT *)object;
                ++goody_count;
                *goody_cursor++ = (APIOBJECT *)object;
            } else if ((object->flags_1f8 & APIOBJECT_SIDE_BADDIE) != 0) {
                ++baddy_count;
                *baddy_cursor++ = (APIOBJECT *)object;
            } else if ((object->flags_1f8 & APIOBJECT_SIDE_NEUTRAL) != 0) {
                ++neutral_count;
                *neutral_cursor++ = (APIOBJECT *)object;
            } else {
                ++goody_count;
                *goody_cursor++ = (APIOBJECT *)object;
            }
        }
        if ((object->flags_1f8 & 0x40000) != 0) {
            if ((object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && object->dead == 0 && object->context_target_position == NULL &&
                (object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_GHOST) == 0) {
                ++interactive_count;
                *interactive_cursor++ = (APIOBJECT *)object;
                object->ai_collision_priority = HIGHGAMEOBJECT - object->object_id;
                object->ai_resolved_collision_priority = 0;
                object->ai_packet.flags |= AIPACKET_INTERACTIVE;
            } else if (object->invulnerable_timer > 0.0f) {
                object->ai_packet.flags |= AIPACKET_INTERACTIVE;
            } else {
                object->ai_packet.flags &= ~AIPACKET_INTERACTIVE;
                object->ai_packet.nearest_opponent = NULL;
                object->ai_packet.opponent = NULL;
            }
            if (object->opponent != NULL && (((APIOBJECT *)object->opponent)->flags_low & 1) == 0) {
                object->opponent = NULL;
            }
            if (object->ai_packet.opponent != NULL &&
                ((object->ai_packet.opponent->flags_low & 1) == 0 || (object->ai_packet.opponent->ai->flags & AIPACKET_INTERACTIVE) == 0)) {
                object->ai_packet.opponent_metric = 1.0e9f;
                object->ai_packet.opponent = NULL;
            }
            if ((object->ai_update_flags & APIOBJECT_AI_UPDATE_NOW) != 0) {
                AISysUpdateCharacterPathPos(WORLD->ai_sys, (APIOBJECT *)object, &object->ai_packet, ground_checks, object->ai_elapsed_time);
            }
            continue;
        }
        if (object->player.pad->bound_pad == NULL) {
            object->player.pad->left_held = 0;
            object->player.pad->left_pressed = 0;
            object->player.pad->left_previous = 0;
            object->player.pad->right_held = 0;
            object->player.pad->right_pressed = 0;
            object->player.pad->right_previous = 0;
            object->player.pad->buttons_held = 0;
            object->player.pad->buttons_pressed = 0;
        }
        awareness |= object->awareness;
        update_now = (object->flags_ef4 >> 3) & 1;
        if (update_now != 0) {
            combat_flags = object->portal_flags;
            combat_flags = (combat_flags & ~0x420u) | ((combat_flags & 0x200u) << 1);
            object->portal_flags = combat_flags;
            object->script_fire_target = NULL;
            if ((combat_flags & 0x8000u) != 0) {
                object->portal_flags = combat_flags & ~0x8000u;
                object->previous_script_target_position = object->script_target_position;
            }
            object->portal_flags &= ~0x30000u;
        }
        if (StartupGameFlag0 != 0 && (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 &&
            object->player.character_context != LEGOCONTEXT_GRAPPLE) {
            saved_ai_flags = object->ai_packet.capabilities;
            object->ai_packet.capabilities = saved_ai_flags & ~8u;
            AISysProcessCharacter(WORLD->ai_sys, (APIOBJECT *)object, &object->ai_packet, ground_checks, object->ai_elapsed_time, 0,
                                  update_now);
            object->ai_packet.capabilities = saved_ai_flags;
        } else {
            AISysProcessCharacter(WORLD->ai_sys, (APIOBJECT *)object, &object->ai_packet, ground_checks, object->ai_elapsed_time, 0,
                                  update_now);
        }
        if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
            if (object->player.character_context == CHARACTER_CONTEXT_BALLOONING) {
                SetBallooningHeight(object, object->ai_packet.movement_destination.y);
            }
            if ((WORLD->current_level == JEDI_B_LDATA) && object->id == id_JANGOFETT && (object->portal_flags & APIOBJECT_BOSS) != 0 &&
                object->hover_height_override != 1.0e9f && object->player.jump_variant_state == 0) {
                object->player.jump_variant_state = 1;
            }
            if (object->player_index != -1 && object->player.jump_variant_state != 0 &&
                (object->ai_packet.capabilities & LEGO_AIPATHCNX_R2D2GLIDE) == 0) {
                object->player.jump_variant_state = 0;
            }
            if (object->player.character_context == CHARACTER_CONTEXT_FLOAT && object->player.suit != NULL &&
                (object->player.suit->flags & SUIT_WATER) != 0) {
                object->player.pad->buttons_held |= GAMEPAD_SPECIAL;
            }
            connection = object->ai_packet.path_info.connection;
            if (((connection != NULL ? connection->traversal_flags[object->ai_packet.path_info.direction] & object->ai_packet.capabilities
                                     : 0) &
                 LEGO_AIPATHCNX_WALLSHUFFLE) != 0) {
                GameAIWallShuffle(object);
            } else if (object->ai_packet.path_update_flag == 0 && (object->ai_packet.path_info.flags_word & 1) != 0 &&
                       object->respawn_timer > jump_stuck_time) {
                if (object->supporting_platform_id != -1 && connection != NULL &&
                    (connection->original_traversal_flags[0] & LEGO_AIPATHCNX_BLOCKAGE) != 0) {
                    if ((object->character_data->model_flags & (CHARACTER_MODEL_JEDI | CHARACTER_MODEL_BLASTER)) != 0) {
                        object->player.pad->buttons_pressed |= GAMEPAD_ACTION;
                        object->respawn_timer = 0.0f;
                        GameObjectSetCanUse(object, NULL, 5, 0, 1.0f);
                    } else if (FreePlay != 0) {
                        hold_time = object->player.input_toggle_hold_time - FRAMETIME;
                        object->player.input_toggle_hold_time = hold_time;
                        if (hold_time <= 0.0f) {
                            Player_ToggleCharacter(object, 1, 0);
                            if (object->id == id_DROIDEKA) {
                                Player_ToggleCharacter(object, 1, 0);
                            }
                            if (object->model_draw_result != 0) {
                                object->player.input_toggle_hold_time = 0.25f;
                            } else {
                                object->player.input_toggle_hold_time = 0.0f;
                            }
                        }
                    }
                } else if ((object->ai_packet.capabilities & (LEGO_AIPATHCNX_JUMP | LEGO_AIPATHCNX_R2D2GLIDE)) != 0 &&
                           object->player.jump_variant_state == 0) {
                    object->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                    object->respawn_timer = 0.0f;
                } else {
                    object->ai_packet.flags |= AIPACKET_PATH_BLOCKED;
                }
            }
        }
        if (FreePlay != 0 && !object->creature) {
            if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0 &&
                object->player.character_context != CHARACTER_CONTEXT_INTERFACE) {
                if (drop_in_teleport == 1 && VehicleArea == 0 && (Arcade != 0 || teleport_all_freeplay_modes != 0) &&
                    object->model_draw_result == 0 && (object->player.tag_flags & APIOBJECT_TAG_DISABLED) == 0 &&
                    drop_back_in_timer > 0.0f) {
                    position = player->last_safe_position;
                    if (position.x == player->position.x && position.y == player->position.y && position.z == player->position.z) {
                        position.z += 0.01f;
                    }
                    object->start_position = position;
                    object->position = object->start_position;
                    object->velocity = v000;
                    object->movement_angle = player->movement_angle;
                    ResetPlayerMoves(object);
                    object->respawn_timer = 0.0f;
                    InitSurfaceInfo(object);
                    SetObjOnSurface(object, 1);
                    GameObjectOrigin(object);
                    AddGameDebris(WORLD->game_debris_sys, 0x5c, &object->collision_position);
                } else if ((object->ai_packet.flags & 0x100000) != 0) {
                    object->ai_packet.current_route = AIPACKET_NO_ROUTE;
                    object->route_character_id = -1;
                    object->route_frame_state = 0;
                } else if ((object->ai_packet.flags & AIPACKET_PATH_BLOCKED) != 0 &&
                           ((object->ai_packet.flags & 0x200000) != 0 ||
                            (object->ai_packet.path_info.connection != NULL && object->ai_packet.path_info.connection->route_mask != 0))) {
                    if ((object->flags_ef0 & 0x40) != 0) {
                        if (object->route_frame_state != object->ai_packet.frame_state) {
                            object->route_character_id = -1;
                            object->route_suit_index = -1;
                            object->flags_ef0 &= ~0x40;
                            object->route_frame_state = 0;
                        }
                    } else if ((object->ai_packet.frame_state & LEGO_AIPATHCNX_DONTTOGGLE) == 0) {
                        if (object->route_character_id == -1 || object->route_frame_state != object->ai_packet.frame_state ||
                            object->route_character_id == id_DROIDEKA) {
                            object->route_character_id = object->id;
                            if (object->player.suit != NULL) {
                                object->route_suit_index = Suit_GetIndex(object->player.suit);
                            } else {
                                object->route_suit_index = -1;
                            }
                            object->route_start_index = object->ai_packet.next_route;
                            object->player.input_toggle_hold_time = 0.0f;
                            object->route_frame_state = object->ai_packet.frame_state;
                            object->route_search_index = object->ai_packet.next_route;
                        }
                        object->player.input_toggle_hold_time -= FRAMETIME;
                        if (object->player.input_toggle_hold_time <= 0.0f) {
                            Player_ToggleCharacter(object, 1, 0);
                            if (object->id == id_DROIDEKA) {
                                Player_ToggleCharacter(object, 1, 0);
                            }
                            if (object->model_draw_result != 0) {
                                object->player.input_toggle_hold_time = 0.25f;
                            } else {
                                object->player.input_toggle_hold_time = 0.0f;
                            }
                            if (object->route_character_id == object->id &&
                                object->route_suit_index == Suit_GetIndex(object->player.suit)) {
                                Player_ToggleCharacter(object, -1, 0);
                                if (object->id == id_DROIDEKA) {
                                    Player_ToggleCharacter(object, -1, 0);
                                }
                                object->route_character_id = object->id;
                                object->route_suit_index = Suit_GetIndex(object->player.suit);
                                object->ai_packet.next_route = object->route_search_index;
                                AISysFindRoute(&object->ai_packet);
                                object->route_search_index = object->ai_packet.next_route;
                                if ((object->route_start_index) == (object->route_search_index)) {
                                    object->flags_ef0 |= 0x40;
                                }
                            }
                        }
                    }
                } else {
                    object->route_character_id = -1;
                    object->route_suit_index = -1;
                    object->flags_ef0 &= ~0x40;
                    object->route_frame_state = 0;
                    object->route_search_index = 0;
                }
            }
        } else if ((object->ai_packet.flags & AIPACKET_PATH_BLOCKED) != 0) {
            AISysFindRoute(&object->ai_packet);
        }
        defend = 0;
        if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 && (object->flags_1fc_word & 0x100) == 0) {
            if ((object->character_data->model_flags & CHARACTER_MODEL_CAN_FIRE) != 0) {
                object->flags_1fc_word |= APIOBJECT_FLAG_CAN_FIRE;
            } else {
                object->flags_1fc_word &= ~APIOBJECT_FLAG_CAN_FIRE;
            }
            object->flags_ef0 &= ~4;
        } else {
            object->flags_1fc_word &= ~APIOBJECT_FLAG_CAN_FIRE;
            if ((object->combat_flags & APIOBJECT_SHOOT_OPPONENTS) != 0 && object->ai_packet.opponent != NULL) {
                bolt = BoltType_FindByID(0, WORLD);
                defend = 1;
                if (object->ai_packet.opponent_metric < bolt->speed * bolt->lifetime) {
                    NuVecSub(&direction, &object->ai_packet.opponent->collision_position, &object->collision_position);
                    scale = object->ai_packet.opponent_metric != 0.0f ? 1.0f / object->ai_packet.opponent_metric : 0.0f;
                    NuVecScale(&direction, &direction, scale);
                    NuVecRotateY(&forward, &v001, object->movement_facing_angle);
                    dot = NuVecDot(&direction, &forward);
                    angle = object->ai_packet.opponent_metric < 0.5f ? 0x3555 : object->ai_packet.opponent_metric < 1.0f ? 0x2000 : 0xaaa;
                    if (dot > NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff]) {
                        object->player.pad->buttons_pressed |= GAMEPAD_ACTION;
                        object->script_fire_target = object->ai_packet.opponent->owner;
                    }
                }
            }
            if (FreePlay != 0 && !object->creature && object->id == id_DROIDEKA) {
                object->player.pad->buttons_pressed |= GAMEPAD_TOGGLERIGHT;
            }
            if ((object->combat_flags & APIOBJECT_CAN_DEFEND) != 0 &&
                (object->creature || party_under_cover == 0 || (object->flags_ef3 & 1) != 0) &&
                ((CharCategory_IsCategory(object, 0) != 0 || object->id == id_GRIEVOUS || object->id == id_BODYGUARD ||
                  object->id == id_IMPERIALGUARD) != 0 ||
                 object->id == id_GAMORREANGUARD)) {
                if ((object->combat_flags & 1) != 0 || object->ai_packet.opponent != NULL || (object->player.flags_e20 & 0x80000) != 0) {
                    object->timer_ecc = DEFENDTIME;
                }
                if (object->timer_ecc > 0.0f) {
                    defend = 1;
                    if ((object->player.flags_e20 & 0x10000) != 0 && (object->player.flags_e20 & 0x80000) != 0) {
                        object->player.pad->buttons_pressed |= GAMEPAD_ACTION;
                    }
                }
            }
            if ((object->portal_flags & 0x20000000) != 0) {
                defend = 1;
                if ((object->player.weapon_flags & 1) != 0) {
                    object->player.pad->buttons_pressed |= GAMEPAD_ACTION;
                    object->portal_flags &= ~0x20000000;
                }
            }
            if ((object->id == id_YODA || object->id == id_YODAGHOST) && (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0 &&
                object->player_index != -1) {
                defend = 1;
            }
            if ((object->portal_flags & APIOBJECT_CAN_USE_WEAPON) != 0 && (defend || (object->portal_flags & 0x30) != 0)) {
                if ((object->player.weapon_flags & 1) == 0 && object->player.character_context != CHARACTER_CONTEXT_WEAPON_OUT &&
                    object->player.weapon_draw_state == 0) {
                    object->player.pad->buttons_pressed |= GAMEPAD_ACTION;
                }
            } else if ((object->player.pad->buttons_pressed & GAMEPAD_ACTION) == 0 && (object->player.weapon_flags & 1) != 0 &&
                       object->player.character_context != CHARACTER_CONTEXT_WEAPON_IN && object->player.weapon_draw_state == 0) {
                object->player.pad->buttons_pressed |= GAMEPAD_SPECIAL;
            }
        }
        if (object->character_data->game_character->hover_wings && (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
            threshold = (f32)((f64)object->character_data->game_character->walk_speed - (f64)0.01f);
            if (object->player.jump_variant_state == 1) {
                if (object->player.pad->input_magnitude <= threshold) {
                    object->player.ai_hop_timer += FRAMETIME;
                    if ((f64)object->player.ai_hop_timer > (f64)0.1f) {
                        object->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                        object->player.ai_hop_timer = 0.0f;
                    }
                } else {
                    object->player.ai_hop_timer = 0.0f;
                }
            } else if (object->player.pad->input_magnitude > threshold) {
                object->player.ai_hop_timer += FRAMETIME;
                if (object->player.ai_hop_timer > 1.0f) {
                    object->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                    object->player.ai_hop_timer = 0.0f;
                }
            } else {
                object->player.ai_hop_timer = 0.0f;
            }
        }
        if ((object->ai_packet.opponent != NULL)) {
            SetObjAsHeadTarget(object, object->ai_packet.opponent->owner, 2, 1.0f, 0.0f, 0.0f);
        }
    interaction:
        if ((object->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) != 0 && object->dead == 0 && object->context_target_position == NULL &&
            (object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_GHOST) == 0) {
            ++interactive_count;
            *interactive_cursor++ = (APIOBJECT *)object;
            object->ai_collision_priority = HIGHGAMEOBJECT - object->object_id;
            object->ai_resolved_collision_priority = 0;
            if ((object->flags_1fc_word & APIOBJECT_FLAG_DONT_PUSH) != 0 || (object->flags_ef0 & 0x80000000u) != 0) {
                object->ai_collision_priority = 0x8000;
            } else if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
                if ((object->ai_packet.flags & AIPACKET_MID_SPECIAL_MOVE) != 0) {
                    object->ai_collision_priority |= 0x4000;
                }
                if ((object->ai_packet.flags & AIPACKET_PREPARING_SPECIAL_MOVE) != 0) {
                    object->ai_collision_priority |= 0x2000;
                }
                if ((object->ai_packet.navigation_flags & AIPACKET_NAV_SPECIAL_CONNECTION) != 0) {
                    object->ai_collision_priority |= 0x1000;
                }
                if ((object->player.pad->runtime_flags & GAMEPAD_AI_ATTACK) != 0) {
                    object->ai_collision_priority |= 0x800;
                }
                if ((object->ai_packet.path_info.flags_word & 1) == 0 || object->ai_packet.path_info.connection == NULL) {
                    object->ai_collision_priority |= 0x400;
                }
                if (object->ai_packet.movement_parameter == 0.0f) {
                    direction.x = object->ai_packet.fallback_destination.x - object->position.x;
                    direction.z = object->ai_packet.fallback_destination.z - object->position.z;
                    if (direction.x * direction.x + direction.z * direction.z <
                        ((f64)object->ai_packet.mover_height + 1.0) * ((f64)object->ai_packet.mover_height + 1.0)) {
                        object->ai_collision_priority |= 0x200;
                    }
                }
            }
            object->ai_packet.flags |= AIPACKET_INTERACTIVE;
            if (object->opponent != NULL && (((APIOBJECT *)object->opponent)->flags_low & 1) == 0) {
                object->opponent = NULL;
            }
            if (object->ai_packet.opponent != NULL &&
                ((object->ai_packet.opponent->flags_low & 1) == 0 || (object->ai_packet.opponent->ai->flags & AIPACKET_INTERACTIVE) == 0)) {
                object->ai_packet.opponent = NULL;
                object->ai_packet.opponent_metric = 1.0e9f;
            }
            if ((object->flags_ef0 & 0x8000000u) != 0 || debug_ignore_players != 0 || Hub_InMenu() != 0) {
                object->excluded_opponents |= (u64)1 << player->object_id;
                if (player2 != NULL) {
                    object->excluded_opponents |= (u64)1 << player2->object_id;
                }
            }
            if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                if (WALKSTEALTH != 0) {
                    if (object->ground_flags != 0 &&
                        object->player.pad->input_magnitude > object->character_data->game_character->walk_speed) {
                        object->portal_flags |= APIOBJECT_MADE_NOISE;
                    }
                } else if (object->ground_flags != 0 &&
                           object->player.pad->input_magnitude > object->character_data->game_character->tiptoe_speed) {
                    object->portal_flags |= APIOBJECT_MADE_NOISE;
                }
            }
        } else if (object->invulnerable_timer > 0.0f) {
            object->ai_packet.flags |= AIPACKET_INTERACTIVE;
        } else {
            object->ai_packet.flags &= ~AIPACKET_INTERACTIVE;
            object->ai_packet.nearest_opponent = NULL;
            object->ai_packet.opponent = NULL;
        }
    }
    active_goody_count = goody_count;
    active_baddy_count = baddy_count;
    active_neutral_count = neutral_count;
    los_count = baddy_count;
    if (neutral_count > 0) {
        // NOLINTNEXTLINE(google-runtime-int)
        __movsd((unsigned long *)&baddies[baddy_count], (unsigned long *)neutral_objects, neutral_count);
        los_count = neutral_count + baddy_count;
    }
    if (GameAiLosDivisor != 0) {
        timetogetlos = (f32)(los_count * los_count) * FRAMETIME / GameAiLosDivisor;
    } else {
        timetogetlos = 1.0e9f;
    }
    APIObjectLOSChecks(WORLD->object_sys, GameAiLosDivisor, goody_count, goodies, los_count, baddies,
                       (f32)WORLD->current_level->raycast_step);
    if (test_new_interaction != 0) {
        GameCreatureInteraction2D(WORLD->ai_sys, interactive_count, interactive_objects, NULL, FRAMETIME);
    } else {
        LEGO_AISysCreatureInteraction2D(WORLD->ai_sys, interactive_count, interactive_objects, NULL, FRAMETIME);
    }
    if (party_under_cover != 0) {
        for (index = 0; index < 8; ++index) {
            if (((GAMEOBJECT **)Player)[index] != NULL) {
                ((GAMEOBJECT **)Player)[index]->ai_packet.flags &= ~0x4000u;
            }
        }
    }
    GameCreatureOpponentSelection(WORLD->ai_sys, interactive_count, interactive_objects, goody_count, goodies, baddy_count, baddies,
                                  awareness, FRAMETIME);
    GizTurrets_OpponentSelection(WORLD->giz_turret_sys, goody_count, goodies, baddy_count, baddies);
    oneAtOnce_MaintainArray();
}

void GameAISysReset(AISYS *system) {
    i32 script_index;
    char script_name[32];
    if (system == NULL) {
        return;
    }
    AISysSetLevelPath(system, NULL);
    WORLD->script_processor_count = 0;
    for (script_index = 0; script_index < 32; ++script_index) {
        if (script_index != 0) {
            sprintf(script_name, "Level%d", script_index);
        } else {
            sprintf(script_name, "Level");
        }
        if (AIScriptFind(WORLD->ai_sys, script_name, 0, 1, 0) == NULL) {
            continue;
        }
        AIScriptProcessorInit(system, NULL, &WORLD->script_processors[WORLD->script_processor_count].processor, NULL, script_name, NULL, 0,
                              NULL, NULL);
        NuStrCpy(WORLD->script_processors[WORLD->script_processor_count].name, script_name);
        LevelScriptReStoreProgress(WORLD, &WORLD->script_processors[WORLD->script_processor_count]);
        ++WORLD->script_processor_count;
    }
    GameAIResetPathConnections(system);
    AIPathCnxControlSysReset(WORLD->ai_path_cnx_control_sys);
    AIPathCnxHelperSysReset(WORLD, WORLD->ai_connection_helpers);
    InitAICreatures(system);
    ResetAICreatures(system);
    if (WORLD->script_processor_count != 0) {
        GizmoSysAddGizmos(WORLD->gizmo_sys, WORLD->giz_flow, WORLD);
    }
}

void *AIPathCnxControlSysCreate(VARIPTR *buffer, VARIPTR *end, i32 count) {
    AI_CONTROL_SYSTEM *system = (AI_CONTROL_SYSTEM *)AISysBufferAlloc(buffer, end, sizeof(*system));
    if (system != NULL) {
        memset(system, 0, sizeof(*system));
        system->controllers = (AI_CONTROL_SLOT *)AISysBufferAlloc(buffer, end, (u32)count * sizeof(AI_CONTROL_SLOT));
        if (system->controllers != NULL) {
            system->capacity = count;
            AIPathCnxControlSysReset(system);
        }
    }
    return system;
}
