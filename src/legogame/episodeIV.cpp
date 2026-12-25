#include <new>
#include "gameapi/ai/aisys/aisys.h"
#include "gameapi/ai/aisys/gameaiscript.h"
#include "gameapi/edptl.h"
#include "globals.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/gizmo/base/GizBlowupObjectInterface.h"
#include "legoapi/gizmo/base/gizmessage.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/gizmos/object/gizobstacles.h"
#include "legoapi/gizmos/object/newblowup.h"
#include "legoapi/gizmos/traps/gizforce.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/objects/game_obj.h"
#include "legoapi/items/objects/gameobjects.h"
#include "legoapi/items/objects/objectsall.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/lib/camera.h"
#include "legoapi/menus/screens/gamestructure.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/props/system/socksys.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/fx/parts.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/episodeIV.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nuanim3.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numusic/sfx.h"
#include <string.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()
struct panel_movement_s;

// Kept as an assert, not a layout comment: the declaration count of this unit steers
// BlockadeRunnerDEjectCreature (docs/codebase/layout-comments.md).

void MosEisleyB_Init(WORLDINFO *world) {
    NuSpecialFind(world->current_gscn, &LevHSpecial[0], "land_speeder_terrain1", 1);
    LevGizObst[0] = GizObstacle_FindByName(world->giz_obstacle_sys, "Wash");
}

i32 MosEisleyC_PastBarrier(GAMEOBJECT *object) {
    if (WORLD->current_level == MOSEISLEYC_LDATA) {
        return object->position.z > 5.85f;
    }
    return 0;
}

void MosEisleyD_AlwaysUpdate(WORLDINFO *world) {
    LevelStreaming_DoorOverride(world, dat_0087b1c0, 7.5f, NULL);
}

// Kept as an assert, not a layout comment: the declaration count of this unit steers
// BlockadeRunnerDEjectCreature (docs/codebase/layout-comments.md).

i16 id_STORMTROOPER = -1;
i16 id_BEACHTROOPER = -1;
i16 id_IMPERIALSHUTTLEPILOT = -1;
/* Episode IV FixUpLevels callbacks (Mos Eisley, Blockade Runner, Death Star rescue and escape). */
extern "C" i32 test_tb = 1;

void MosEisleyE_Init(WORLDINFO *world) {
    LevGizmo[0] = GizmoFindByName(world->gizmo_sys, force_gizmotype_id, "force1");
}

void MosEisleyE_Reset(WORLDINFO *world) {
    texanimbits &= ~2;
}

void MosEisleyE_Update(WORLDINFO *unused0) {
    if ((texanimbits & 2) == 0 && LevGizmo[0] != NULL && LevGizmo[0]->object != NULL &&
        GizForce_Complete((GIZFORCE *)LevGizmo[0]->object)) {
        texanimbits |= 2;
    }
}

void BlockadeRunnerB_Init(WORLDINFO *world) {
    LevBlowUp[0] = GizmoBlowUp_FindByName(world, "thermo_041");
}

void BlockadeRunnerB_Update(WORLDINFO *world) {
    if (LevBlowUp[0] != NULL && InStory() != 0) {
        LevBlowUp[0]->status_flags &= ~BLOWUP_STATUS_ACTIVE;
    }
}

void BlockadeRunnerC_Init(WORLDINFO *world) {
    LevGizObst[0] = GizObstacle_FindByName(world->giz_obstacle_sys, "obstacle8");
}

static void BlockadeRunnerDKillEjectedCreature(PART *part, i32 reason) {
    i32 i;
    for (i = 0; i < 8; i++) {
        if (LevGamePart[i] == part) {
            if (LevGameObject[i] != NULL) {
                KillGameObject(LevGameObject[i], KILL_REASON_REMOVED, 0);
                LevGameObject[i] = NULL;
            }
            LevGamePart[i] = NULL;
        }
    }
}

static NUVEC BlockadeRunnerDEjectVec[2] = {{13.0f, 1.6f, 7.93f}, {13.0f, 1.6f, 6.55f}};
static NUVEC BlockadeRunnerDEjectMom = {-0.5f, 0.0f, 0.0f};

static i32 BlockadeRunnerDDrawCreature(PART *part) {
    return 0;
}

static void BlockadeRunnerDEjectCreature(i32 eject_index) {
    i32 side = eject_index;
    i32 models[4];
    NUMTX matrix;
    ADDPART params;
    i32 i;
    i32 model;
    models[0] = id_STORMTROOPER;
    models[1] = id_BEACHTROOPER;
    models[2] = id_STORMTROOPER;
    models[3] = id_IMPERIALSHUTTLEPILOT;
    if ((u32)side > 1) {
        return;
    }
    for (i = 0; i < 8; i++) {
        if (LevGamePart[i] != NULL) {
            continue;
        }
        NuMtxSetTranslation(&matrix, &BlockadeRunnerDEjectVec[side]);
        model = models[qrand() / 0x4000];
        LevGameObject[i] = AddDynamicCreature(model, &BlockadeRunnerDEjectVec[side], 0, "default", NULL, NULL, 0, NULL, NULL, 0, 0);
        if (LevGameObject[i] != NULL) {
            LevGameObject[i]->flags_ef4 = (LevGameObject[i]->flags_ef4 & ~APIOBJECT_NO_TIME_BASED_UPDATE) | ((test_tb & 1) << 5);
            LevGameObject[i]->flags_ef0 |= APIOBJECT_DONT_MOVE;
            LevGameObject[i]->ai_packet.animation_override_from = 0xe9;
            LevGameObject[i]->ai_packet.animation_override_to = 5;
            LevGameObject[i]->flags_ef0 |= 0x4000000;
            params = Default_ADDPART;
            params.matrix = &matrix;
            params.velocity = &BlockadeRunnerDEjectMom;
            params.start_radius = 0.15f;
            params.end_radius = 0.15f;
            params.gravity = 0.0f;
            params.special = &WORLD->level_objects[254].special;
            params.flags = PART_FLAG_DAMAGE_CHARACTERS | PART_FLAG_KEEP_OFF_SCREEN | PART_FLAG_ROTATE_RANDOMLY |
                           PART_FLAG_SLOT_CANNOT_BE_STOLEN | PART_FLAG_IGNORE_TERRAIN | PART_FLAG_THROWN;
            params.collision_fn = PartCollide_3D;
            params.kill_fn = BlockadeRunnerDKillEjectedCreature;
            params.draw_fn = BlockadeRunnerDDrawCreature;
            params.time_step = FRAMETIME;
            LevGamePart[i] = AddPart(&params);
            LevGamePart[i]->time_remaining = 30.0f;
            if (LevGamePart[i] == NULL) {
                KillGameObject(LevGameObject[i], KILL_REASON_REMOVED, 0);
                LevGameObject[i] = NULL;
            }
            return;
        }
    }
}

void BlockadeRunnerD_Reset(WORLDINFO *world) {
    LevGizmo[0] = GizmoFindByName(world->gizmo_sys, obstacle_gizmotype_id, "obstacle15");
    LevGizmo[1] = GizmoFindByName(world->gizmo_sys, obstacle_gizmotype_id, "obstacle14");
    LevFlag.bytes[0] = 0;
    LevFlag.bytes[1] = 0;
}

void BlockadeRunnerD_Update(WORLDINFO *world) {
    i32 i;
    if (netclient != 0) {
        return;
    }
    for (i = 0; i < 8; i++) {
        if (LevGameObject[i] == NULL || LevGamePart[i] == NULL) {
            continue;
        }
        if ((LevGamePart[i]->active & PART_IN_USE) != 0) {
            LevGameObject[i]->movement_mode = 5;
            LevGameObject[i]->player.vehicle_orientation = LevGamePart[i]->transform;
            LevGameObject[i]->position = LevGameObject[i]->player.vehicle_orientation.translation;
            LevGameObject[i]->ai_update_position = LevGameObject[i]->position;
        }
        if ((LevGamePart[i]->active & PART_IN_USE) == 0 || LevGamePart[i]->kill_fn != BlockadeRunnerDKillEjectedCreature) {
            KillGameObject(LevGameObject[i], KILL_REASON_REMOVED, 0);
            LevGameObject[i] = NULL;
        }
    }
    for (i = 0; i < 2; i++) {
        if (GizmoGetOutput(world->gizmo_sys, LevGizmo[i], 1, 1) != 0) {
            if (LevFlag.bytes[i] == 0) {
                LevFlag.bytes[i] = 1;
                BlockadeRunnerDEjectCreature(i);
            }
        } else {
            LevFlag.bytes[i] = 0;
        }
    }
}

void DeathStarRescueB_Init(WORLDINFO *world) {
    u8 *flags = LevFlag.bytes;
    NuSpecialFind(world->current_gscn, &LevHSpecial[0], "reactor_1", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[1], "reactor_2", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[2], "reactor_3", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[3], "reactor_4", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[4], "reactor_5", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[5], "reactor_6", 1);
    flags[5] = 0;
    flags[4] = 0;
    flags[3] = 0;
    flags[2] = 0;
    flags[1] = 0;
    flags[0] = 0;
    LevSfxId[0] = GetSfxId("env_tractorbeam_lp");
    LevSfxId[1] = GetSfxId("env_tractorbeam_off");
}

void DeathStarRescueB_Update(WORLDINFO *world) {
    u8 *flags = LevFlag.bytes;
    i32 i;
    for (i = 0; i < 6; i++) {
        if (flags[i] == 0) {
            NUVEC *position = NuSpecialGetDrawPos(&LevHSpecial[i]);
            NUINSTANIM *animation = (NUINSTANIM *)NuSpecialGetInstAnim(&LevHSpecial[i]);
            if (animation != NULL) {
                void *data = world->current_gscn->instance_animation_data[animation->animation_index];
                f64 frame = animation->ltime;
                i32 finished = frame >= NuAnimEndFrameOld(data);
                PlaySfxByIdAndSetVolume(LevSfxId[0], position, 0.25f);
                if (finished != 0) {
                    PlaySfxByIdAndSetVolume(LevSfxId[1], NULL, 0.4f);
                    flags[i] = 1;
                }
            }
        }
    }
}

void DeathStarRescueB_AlwaysUpdate(WORLDINFO *world) {
    LevelStreaming_DoorOverride(world, dat_0087b1d0, 8.5f, NULL);
}

void DeathStarRescueC_AlwaysUpdate(WORLDINFO *world) {
    LevelStreaming_DoorOverride(world, DEATHSTARRESCUEE_LDATA, 8.5f, NULL);
}

void DeathStarEscapeB_Init(WORLDINFO *world) {
    NUINSTANIM *animation[2];
    void *data[2];
    i32 index;
    DeathStarEscapeBNetPacket = (i8 *)SetLevelHack(4);
    LevAIMessage[0] = CheckGizAIMessage(gizaimessagesys, "WindowClean", NULL);
    NuSpecialFind(world->current_gscn, &LevHSpecial[0], "lift_up", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[1], "lift_down", 1);
    NuSpecialFind(world->current_gscn, &LevHSpecial[2], "sponge", 1);
    fakeanimendframe[0] = 0.0f;
    for (index = 0; index < 2; ++index) {
        animation[index] = (NUINSTANIM *)NuSpecialGetInstAnim(&LevHSpecial[index]);
        if (animation[index] != NULL) {
            data[index] = LevHSpecial[index].scene->instance_animation_data[animation[index]->animation_index];
            if (data[index] != NULL) {
                fakeanimendframe[0] = (f32)((f64)NuAnimEndFrameOld(data[index]) + (f64)fakeanimendframe[0]);
            }
        }
    }
}

void DeathStarEscapeB_Update(WORLDINFO *world) {
    NUINSTANIM *animation[2] = {NULL, NULL};
    void *data[2] = {NULL, NULL};
    i32 index;
    if (netclient == 0) {
        DeathStarEscapeBNetPacket[0] = (i8)LevAIMessage[0]->value;
    }
    if (LevGameObject[0] == NULL && DeathStarEscapeBNetPacket[0] == 0) {
        LevGameObject[0] = GetNamedGameObject(world->ai_sys, "WASHER_1");
    }
    if (LevGameObject[1] == NULL && DeathStarEscapeBNetPacket[0] == 0) {
        LevGameObject[1] = GetNamedGameObject(world->ai_sys, "WASHER_2");
    }
    for (index = 0; index < 2; ++index) {
        animation[index] = (NUINSTANIM *)NuSpecialGetInstAnim(&LevHSpecial[index]);
        if (animation[index] != NULL) {
            data[index] = LevHSpecial[index].scene->instance_animation_data[animation[index]->animation_index];
        }
    }
    if (data[0] != NULL && data[1] != NULL) {
        if (NuSpecialGetVisibilityFn(&LevHSpecial[0]) != 0) {
            fakeanimframe[0] = animation[0]->ltime;
            return;
        }
        if (NuSpecialGetVisibilityFn(&LevHSpecial[1]) != 0) {
            fakeanimframe[0] = (f32)((f64)NuAnimEndFrameOld(data[0]) + (f64)animation[1]->ltime);
            return;
        }
        fakeanimframe[0] = 0.0f;
    }
}

void DeathStarEscapeB_AlwaysUpdate(WORLDINFO *world) {
    NUVEC position;
    SOCKPOSITION socket_position;
    if (Players_AveragePos(&position, &socket_position) && socket_position.sock_index != -1) {
        if (DEATHSTARESCAPEA_LDATA != NULL && socket_position.sock_index < 6) {
            other_level_override = DEATHSTARESCAPEA_LDATA->index;
        } else if (DEATHSTARESCAPEC_LDATA != NULL && socket_position.sock_index > 6) {
            other_level_override = DEATHSTARESCAPEC_LDATA->index;
        }
    }
}

void DeathStarEscapeB_Draw(WORLDINFO *world) {
    NUMTX matrix;
    if (LevGameObject[0] != NULL && DeathStarEscapeBNetPacket[0] == 0) {
        matrix = LevGameObject[0]->player.locator_matrices[1];
        NuSpecialDrawAt(&LevHSpecial[2], &matrix);
    }
    if (LevGameObject[1] != NULL && DeathStarEscapeBNetPacket[0] == 0) {
        matrix = LevGameObject[1]->player.locator_matrices[1];
        NuSpecialDrawAt(&LevHSpecial[2], &matrix);
    }
}

void DeathStarEscapeA_Update(WORLDINFO *world) {
    if (GameCam->sock == 2) {
        NUVEC position;
        position.x = (f32)(qrand() * (1.0f / 65535.0f) * 2.0 + 36.5);
        position.y = -5.5f;
        position.z = (f32)(qrand() * (1.0f / 65535.0f) * 2.0 + 8.5);
        LevChatterSfx("Dianoga_Groan", &position);
    }
}

void DeathStarEscapeC_Init(WORLDINFO *world) {
    NuSpecialFind(world->current_gscn, &LevHSpecial[2], "door_push", 1);
    LevPathCnx[0] = (AIPATHCNX *)AIPAthFindPathCnx(world->ai_sys, world->ai_sys->path_sys->active_path, "droid_rescue_a", "droid_rescue_b",
                                                   &LevPathCnxDir);
}

void DeathStarEscapeC_Reset(WORLDINFO *unused0) {
    LevAIMessage[0] = CheckGizAIMessage(gizaimessagesys, "RescuedDroids", NULL);
}

void DeathStarEscapeC_Update(WORLDINFO *world) {
    NUVEC *position;
    if (LevPathCnx[0] == NULL) {
        return;
    }
    if (NuSpecialGetVisibilityFn(&LevHSpecial[2]) != 0 && (position = NuSpecialGetDrawPos(&LevHSpecial[2])) != NULL &&
        position->x < 77.25f) {
        LevPathCnx[0]->traversal_flags[0] &= ~AIPATHCNX_TEMPORARY_BLOCK;
        LevPathCnx[0]->traversal_flags[1] &= ~AIPATHCNX_TEMPORARY_BLOCK;
        if (LevAIMessage[0] != NULL) {
            LevAIMessage[0]->value = 1.0f;
        }
    } else {
        LevPathCnx[0]->traversal_flags[0] |= AIPATHCNX_TEMPORARY_BLOCK;
        LevPathCnx[0]->traversal_flags[1] |= AIPATHCNX_TEMPORARY_BLOCK;
    }
}

void DeathStarEscapeD_Update(WORLDINFO *world) {
    NUVEC position;
    position.x = (f32)(qrand() * (1.0f / 65535.0f) * 4.0 + 32.5);
    position.y = -5.5f;
    position.z = (f32)(qrand() * (1.0f / 65535.0f) * 4.0 + 12.5);
    LevChatterSfx("Dianoga_Groan", &position);
}

LEVELDATA *dat_0087b1d0 = NULL;
LEVELDATA *DEATHSTARESCAPEA_LDATA = 0;
/* Death Star battle midtro level slot (never assigned by FixUpLevels). */
extern "C" LEVELDATA *DEATHSTARBATTLEMIDTRO_LDATA = NULL;

void DeathStarBattleC_AlwaysUpdate(WORLDINFO *world) {
    if (FreePlay == 0) {
        if (DEATHSTARBATTLEMIDTRO_LDATA != NULL) {
            other_level_override = DEATHSTARBATTLEMIDTRO_LDATA->index;
        }
    } else {
        if (DEATHSTARBATTLEMIDTRO_LDATA != NULL) {
            other_level_override = DEATHSTARBATTLEMIDTRO_LDATA->index;
        }
    }
}

i32 DeathStarShieldDown(void) {
    GIZMOBLOWUP *blowup;
    GAMEOBJECT *player;
    TORPEDOPACKET *packet;
    if (LevGizmo[0] == NULL) {
        LevGizmo[0] = GizmoFindByName(WORLD->gizmo_sys, blowup_gizmotype_id, "bigbang1");
    }
    if (LevGizmo[0] == NULL || LevGizmo[0]->object == NULL) {
        return 0;
    }
    blowup = (GIZMOBLOWUP *)LevGizmo[0]->object;
    if ((blowup->status_flags & BLOWUP_STATUS_BLOWN_UP) != 0) {
        return 1;
    }
    if ((blowup->status_flags & BLOWUP_STATUS_ACTIVE) == 0) {
        return 0;
    }
    player = Player[0];
    if (player != NULL &&
        (WORLD->current_level != DEATHSTARBATTLED_LDATA || ObjInNarrowSock(player, WORLD->sock_sys, WORLD->level_idx) == 0)) {
        player = Player[0];
        packet = player->player.torpedo;
        if (packet != NULL && (packet->count > 0 || (packet->flags & 2) != 0)) {
            return 1;
        }
    }
    player = Player[1];
    if (player != NULL &&
        (WORLD->current_level != DEATHSTARBATTLED_LDATA || ObjInNarrowSock(player, WORLD->sock_sys, WORLD->level_idx) == 0)) {
        player = Player[1];
        packet = player->player.torpedo;
        if (packet != NULL && (packet->count > 0 || (packet->flags & 2) != 0)) {
            return 1;
        }
    }
    return 0;
}

/* Mutable tuning values. */
extern "C" f32 TrenchLaneOffset = 10.0f;

typedef struct trenchrun_s { // size 0x20
    GAMEOBJECT *objects[3];  // 0x00
    NUVEC position;          // 0x0c
    i32 midtro_played;       // 0x18
    f32 spawn_timer;         // 0x1c
} TRENCHRUN;

/* Death Star trench run state. */
static TRENCHRUN trenchrun;

extern "C" f32 TrenchSeekX = 4.0f;

extern "C" f32 TrenchMaxHeightMove = 5.0f;

extern "C" f32 TrenchSeekY = 0.5f;

extern "C" f32 TrenchSeekZ = 0.5f;

extern "C" f32 TrenchRollScale = 5000.0f;

extern "C" void TrenchMove(GAMEOBJECT *object) {
    NUVEC target;
    f32 phase;
    f32 height_difference;
    i32 roll;
    i32 target_roll;
    GAMEPAD *pad;
    f32 input_magnitude;
    u16 input_angle;
    object->previous_floor_height = object->floor_height;
    pad = object->player.pad;
    object->start_position = object->position;
    object->initial_position = object->collision_position;
    object->previous_ground_flags = object->ground_flags;
    input_magnitude = pad->input_magnitude;
    input_angle = pad->input_angle;
    pad->previous_input_magnitude = input_magnitude;
    pad->previous_input_angle = input_angle;
    object->previous_movement_angle = object->movement_angle;
    object->flags_ef0 &= ~0x4000;
    object->movement_mode = 0;
    if (object->model_draw_result != 0) {
        object->offscreen_time = 0.0f;
    } else {
        object->offscreen_time = FRAMETIME + object->offscreen_time;
    }
    if (object->player.character_context == CHARACTER_CONTEXT_DOOMED) {
        object->player.turn_braking += FRAMETIME;
    }
    if (object->player.character_context != CHARACTER_CONTEXT_TURN) {
        if ((object->movement_facing_angle > 0x8000) != (player->movement_facing_angle > 0x8000)) {
            StartTurn(object);
        } else if (player->player.character_context == CHARACTER_CONTEXT_TURN && player->player.context_timer < 0.5 * TURNTIME) {
            StartTurn(object);
        } else if (object->player.character_context != CHARACTER_CONTEXT_LOOP &&
                   player->player.character_context == CHARACTER_CONTEXT_LOOP && player->player.context_timer < 0.75 * VehicleLoopTime) {
            object->player.character_context = player->player.character_context;
            object->player.context_animation = ACTION_IDLE;
            object->player.context_duration = VehicleLoopTime;
            object->player.context_timer = VehicleLoopTime;
        }
    }
    if (object->player.character_context == CHARACTER_CONTEXT_TURN) {
        phase = object->player.context_timer / TURNTIME;
        if (object->movement_facing_angle > 0x8000) {
            f32 from = -TrenchLaneOffset;
            target.x = (1.0f - phase) * from + phase * TrenchLaneOffset;
        } else {
            f32 to = -TrenchLaneOffset;
            target.x = (1.0f - phase) * TrenchLaneOffset + phase * to;
        }
        target.x = trenchrun.position.x + target.x;
    } else if (object->movement_facing_angle > 0x8000) {
        target.x = trenchrun.position.x + TrenchLaneOffset;
    } else {
        target.x = trenchrun.position.x - TrenchLaneOffset;
    }
    object->position.x = SeekValF(object->position.x, target.x, TrenchSeekX);
    target.y = VehicleTurnOrLoopOffset(object) + (object->movement_spline_offset.y + trenchrun.position.y);
    height_difference = target.y - object->position.y;
    if (height_difference > TrenchMaxHeightMove) {
        target.y = TrenchMaxHeightMove + object->position.y;
    }
    object->position.y = SeekValF(object->position.y, target.y, TrenchSeekY);
    target.z = object->movement_spline_offset.z + trenchrun.position.z;
    object->position.z = SeekValF(object->position.z, target.z, TrenchSeekZ);
    NuVecSub(&object->velocity, &object->position, &object->start_position);
    NuVecScale(&object->velocity, &object->velocity, 1.0f / FRAMETIME);
    if ((object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_BANKING) != 0) {
        if (object->player.character_context != CHARACTER_CONTEXT_TURN && object->player.character_context != CHARACTER_CONTEXT_LOOP &&
            object->player.character_context != CHARACTER_CONTEXT_BARREL_ROLL) {
            roll = (i32)(object->velocity.z * TrenchRollScale);
        } else {
            roll = 0;
        }
        if (player->movement_facing_angle < 0x8000) {
            roll = (i32)(0u - (u32)roll);
        }
        if (roll < -0x10000) {
            roll = -0x10000;
        } else if (roll > 0x10000) {
            roll = 0x10000;
        }
        target_roll = roll / 4;
        if (target_roll < -0x2000) {
            target_roll = -0x2000;
        } else if (target_roll > 0x2000) {
            target_roll = 0x2000;
        }
        object->player.movement_lean_angle = SeekRot(object->player.movement_lean_angle, target_roll, 8.0f);
    }
    APIObjectVelocities(object);
    GameObjectOrigin(object);
}

i8 *DeathStarEscapeBNetPacket = 0;

void DeathStarBattleDInit(WORLDINFO *world) {
}

void DeathStarBattleDReset(WORLDINFO *world) {
    memset(&trenchrun, 0, sizeof(trenchrun));
}

/* Asteroid field. */

/* Rotating rock at the end of AsteroidChase C. */

/* Mutable tuning values. */
extern "C" f32 TrenchBaseHeight = -10.5f;
extern "C" f32 TrenchVerticalOffset = 1.0f;
extern "C" f32 TrenchLateralOffset = 2.0f;
extern "C" f32 TrenchSpawnDistance = 20.0f;
extern "C" f32 TrenchSpawnHeight = 40.0f;

static void TrenchKilledCallback(GAMEOBJECT *object) {
    i32 index;
    for (index = 0; index < 3; ++index) {
        if (trenchrun.objects[index] == object) {
            trenchrun.objects[index] = NULL;
            return;
        }
    }
}

void DeathStarBattleDUpdate(WORLDINFO *world) {
    GAMEOBJECT *trench_player;
    GAMEOBJECT *ship;
    NUVEC spawn;
    NUVEC offset;
    f32 lower;
    f32 upper;
    i32 index;
    i32 model;
    i32 left_present;
    i32 free_play;
    if (netclient == 0) {
        trench_player = player;
        trenchrun.position.x = trench_player->collision_position.x;
        trenchrun.position.y = TrenchBaseHeight;
        if (trench_player->collision_position.x < -500.0) {
            free_play = FreePlay;
            trenchrun.position.y = TrenchBaseHeight + TrenchSpawnHeight;
            if (free_play == 0 && trenchrun.midtro_played == 0) {
                for (index = 0; index < 3; ++index) {
                    if (trenchrun.objects[index] != NULL) {
                        KillGameObject(trenchrun.objects[index], KILL_REASON_REMOVED, 0);
                        trenchrun.objects[index] = NULL;
                    }
                }
                NewCutScene(NULL, world->cutscene_sys, "deathstarbattle_midtro_ingame", 1);
                trench_player = player;
                trenchrun.midtro_played = 1;
            }
        }
        left_present = trenchrun.objects[0] != NULL;
        trenchrun.position.z = trench_player->collision_position.z;
        lower = left_present ? 62.0f : 60.0f;
        upper = trenchrun.objects[2] != NULL ? 70.0f : 72.0f;
        if (trenchrun.position.z < lower) {
            trenchrun.position.z = lower;
        } else if (upper < trenchrun.position.z) {
            trenchrun.position.z = upper;
        }
        if (aicreature_sets_alive[0] == 0) {
            trenchrun.spawn_timer -= FRAMETIME;
            if (trenchrun.spawn_timer <= 0.0f) {
                trenchrun.spawn_timer = 5.0f;
                for (index = 0; index < 3; ++index) {
                    spawn.x = player->collision_position.x + TrenchSpawnDistance;
                    spawn.y = player->collision_position.y + TrenchSpawnHeight;
                    spawn.z = player->collision_position.z;
                    offset.x = 0.0f;
                    offset.y = 0.0f;
                    offset.z = 0.0f;
                    switch (index) {
                        case 0:
                            offset.z = TrenchLateralOffset;
                            break;
                        case 1:
                            offset.y = TrenchVerticalOffset;
                            break;
                        case 2:
                            offset.z = -TrenchLateralOffset;
                            break;
                    }
                    NuVecAdd(&spawn, &spawn, &offset);
                    if (trenchrun.midtro_played == 0 && index == 1) {
                        model = id_TIEFIGHTERDARTH;
                    } else {
                        model = id_TIEFIGHTER;
                    }
                    ship =
                        AddDynamicCreature(model, &spawn, 0xc000, "TrenchBaddie", &player->ai_packet.path_info, NULL, 0, NULL, NULL, 0, 1);
                    if (ship != NULL) {
                        ship->flags_ef8_word |= 4;
                        ship->tag_object_callback = TrenchKilledCallback;
                        ship->move_override = TrenchMove;
                        trenchrun.objects[index] = ship;
                        ship->movement_spline_offset = offset;
                    }
                }
            }
        }
    }
    if (LevFlag.bytes[4] != 0) {
        return;
    }
    if (NuSpecialGetVisibilityFn(&LevHSpecial[0])) {
        PlaySfx("ffield", NuSpecialGetDrawPos(&LevHSpecial[0]));
    } else {
        PlaySfx("ffieldoff", NuSpecialGetDrawPos(&LevHSpecial[0]));
        LevFlag.bytes[4] = 1;
    }
}

void DeathStarBattleDDraw(WORLDINFO *world) {
}
