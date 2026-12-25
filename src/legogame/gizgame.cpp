#include <new>
#include "legoapi/actions/combat/hits.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/gizmo/base/gizgame.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmos/object/gizobstacle.h"
#include "legoapi/gizmos/object/gizobstacles.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/world.h"
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/numath/nuvec.h"
#include "legoapi/gizmo/base/gizmessage.h"
#include "legoapi/gizmo/object/gizbuildit.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/gizmo/object/giztorpedo.h"
#include "legoapi/gizmos/door/plugs.h"
#include "legoapi/gizmos/door/securitydoors.h"
#include "legoapi/gizmos/door/zipups.h"
#include "legoapi/gizmos/fx/edgizshadowmachine.h"
#include "legoapi/gizmos/fx/guidelines.h"
#include "legoapi/gizmos/object/gizpanel.h"
#include "legoapi/gizmos/object/hatmachine.h"
#include "legoapi/gizmos/object/lever.h"
#include "legoapi/gizmos/transport/gizportal.h"
#include "legoapi/gizmos/transport/grapples.h"
#include "legoapi/gizmos/transport/teleport.h"
#include "legoapi/gizmos/transport/tubes.h"
#include "legoapi/gizmos/traps/attracto.h"
#include "legoapi/gizmos/traps/gizbombgen.h"
#include "legoapi/gizmos/traps/gizturret.h"
#include "legoapi/gizmos/trigger/gizrandom.h"
#include "legoapi/gizmos/trigger/gizspecial.h"
#include "legoapi/gizmos/trigger/giztimer.h"
#include "legoapi/gizmos/trigger/minicut.h"
#include "legoapi/props/doors/doors.h"
#include "legoapi/props/objects/legoapi_signal.h"
#include "legoapi/props/objects/techno.h"
#include "legoapi/props/objects/tightrope.h"
#include "legoapi/gizmos/fx/gizmopickups.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/items/collect/shard.h"
#include "legoapi/gizmos/door/push.h"
#include "legoapi/gizmos/door/spinner.h"
#include "legoapi/gizmos/transport/ledges.h"
#include <stdio.h>

SAGA_DEFINE_VUVEC_SET()

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" ADDGIZMOTYPE *GizForce_RegisterGizmo(i32);

/* Gizmo set registered by LoadPermData when StartupGameFlag0 is set. */
void RegisterDefaultGizmoTypes(VARIPTR *buffer, VARIPTR *end) {
    REGISTER_GIZMO_CONFIG_TYPE_FN functions[24];
    functions[0] = GizObstacles_RegisterGizmo;
    functions[1] = GizBuildIts_RegisterGizmo;
    functions[2] = NewBlowup_RegisterGizmo;
    functions[3] = GizmoPickups_RegisterGizmo;
    functions[4] = Grapples_RegisterGizmo;
    functions[5] = TightRopes_RegisterGizmo;
    functions[6] = Levers_RegisterGizmo;
    functions[7] = Spinner_RegisterGizmo;
    functions[8] = Technos_RegisterGizmo;
    functions[9] = MiniCut_RegisterGizmo;
    functions[10] = Tubes_RegisterGizmo;
    functions[11] = ZipUps_RegisterGizmo;
    functions[12] = GizTurrets_RegisterGizmo;
    functions[13] = AI_RegisterGizmo;
    functions[14] = GizTimer_RegisterGizmo;
    functions[15] = GizRandom_RegisterGizmo;
    functions[16] = GizSpecial_RegisterGizmo;
    functions[17] = Door_RegisterGizmo;
    functions[18] = Plugs_RegisterGizmo;
    functions[19] = GizAIMessage_RegisterGizmo;
    functions[20] = Push_RegisterGizmo;
    functions[21] = EdGizShadowMachine_RegisterGizmo;
    functions[22] = Portal_RegisterGizmo;
    functions[23] = NULL;
    RegisterGizmoTypes(buffer, end, functions, 12);
}

void RegisterAlternateGizmoTypes(VARIPTR *buffer, VARIPTR *end) {
    REGISTER_GIZMO_CONFIG_TYPE_FN functions[29];
    functions[0] = GizObstacles_RegisterGizmo;
    functions[1] = GizBuildIts_RegisterGizmo;
    functions[2] = NewBlowup_RegisterGizmo;
    functions[3] = GizmoPickups_RegisterGizmo;
    functions[4] = Shards_RegisterGizmo;
    functions[5] = Signals_RegisterGizmo;
    functions[6] = Grapples_RegisterGizmo;
    functions[7] = TightRopes_RegisterGizmo;
    functions[8] = Ledges_RegisterGizmo;
    functions[9] = Levers_RegisterGizmo;
    functions[10] = Spinner_RegisterGizmo;
    functions[11] = Technos_RegisterGizmo;
    functions[12] = SecurityDoors_RegisterGizmo;
    functions[13] = Attractos_RegisterGizmo;
    functions[14] = MiniCut_RegisterGizmo;
    functions[15] = GuideLines_RegisterGizmo;
    functions[16] = Tubes_RegisterGizmo;
    functions[17] = ZipUps_RegisterGizmo;
    functions[18] = GizTurrets_RegisterGizmo;
    functions[19] = AI_RegisterGizmo;
    functions[20] = GizTimer_RegisterGizmo;
    functions[21] = GizRandom_RegisterGizmo;
    functions[22] = GizSpecial_RegisterGizmo;
    functions[23] = Door_RegisterGizmo;
    functions[24] = GizAIMessage_RegisterGizmo;
    functions[25] = Push_RegisterGizmo;
    functions[26] = EdGizShadowMachine_RegisterGizmo;
    functions[27] = Portal_RegisterGizmo;
    functions[28] = NULL;
    RegisterGizmoTypes(buffer, end, functions, 12);
}

void RegisterLswGizmoTypes(VARIPTR *buffer, VARIPTR *end) {
    REGISTER_GIZMO_CONFIG_TYPE_FN functions[29];
    functions[0] = GizObstacles_RegisterGizmo;
    functions[1] = GizBuildIts_RegisterGizmo;
    functions[2] = GizForce_RegisterGizmo;
    functions[3] = NewBlowup_RegisterGizmo;
    functions[4] = GizmoPickups_RegisterGizmo;
    functions[5] = Levers_RegisterGizmo;
    functions[6] = Spinner_RegisterGizmo;
    functions[7] = MiniCut_RegisterGizmo;
    functions[8] = Tubes_RegisterGizmo;
    functions[9] = ZipUps_RegisterGizmo;
    functions[10] = GizTurrets_RegisterGizmo;
    functions[11] = GizBombGen_RegisterGizmo;
    functions[12] = AI_RegisterGizmo;
    functions[13] = GizSpecial_RegisterGizmo;
    functions[14] = GizAIMessage_RegisterGizmo;
    functions[15] = GizTimer_RegisterGizmo;
    functions[16] = GizRandom_RegisterGizmo;
    functions[17] = GizPanel_RegisterGizmo;
    functions[18] = HatMachine_RegisterGizmo;
    functions[19] = Push_RegisterGizmo;
    functions[20] = Door_RegisterGizmo;
    functions[21] = Teleport_RegisterGizmo;
    functions[22] = GizTorpMachine_RegisterGizmo;
    functions[23] = EdGizShadowMachine_RegisterGizmo;
    functions[24] = Portal_RegisterGizmo;
    functions[25] = Grapples_RegisterGizmo;
    functions[26] = Plugs_RegisterGizmo;
    functions[27] = Technos_RegisterGizmo;
    functions[28] = NULL;
    RegisterGizmoTypes(buffer, end, functions, 12);
}

i32 GizmoSys_SetBestBoltTarget(void *system, WORLDINFO *world, GAMEOBJECT *object, NUVEC *position, NUVEC *direction, f32 radius,
                               f32 range_squared, i32 directional, i32 planar, i32 bolt_id) {
    GIZMOTYPE *type;
    GIZMOSET *set;
    void *best = NULL;
    void *previous = NULL;
    void *target;
    f32 best_distance = 1.0e9f;
    f32 distance;
    NUVEC best_position;
    NUVEC best_velocity;
    NUVEC previous_position;
    NUVEC previous_velocity;
    NUVEC target_position;
    NUVEC target_velocity;
    i32 i;
    if (gizmotypes != NULL && system != NULL && object != NULL && (ObjHitObj_Flags(object) & OBJHIT_HITS_GIZMOS) != 0) {
        type = gizmotypes->types;
        set = ((GIZMOSYS *)system)->sets;
        for (i = 0; i < gizmotypes->count; ++i, ++type, ++set) {
            if (type->fns.get_best_bolt_target_fn == NULL) {
                continue;
            }
            target = type->fns.get_best_bolt_target_fn(set, &distance, &target_position, &target_velocity, object, position, direction,
                                                       radius, range_squared, directional, planar, bolt_id);
            if (target == NULL) {
                continue;
            }
            if (target == object->player.collision_target) {
                previous = target;
                previous_position = target_position;
                previous_velocity = target_velocity;
            } else if (distance < best_distance) {
                best = target;
                best_position = target_position;
                best_velocity = target_velocity;
                best_distance = distance;
            }
        }
        if (best != NULL) {
            object->player.attack_target_position = best_position;
            object->player.attack_target_velocity = best_velocity;
            object->player.flags_e20 |= APIOBJECT_ATTACK_TARGET_SET;
            object->player.collision_target = VehicleArea != 0 ? NULL : (GAMEOBJECT *)best;
            return 1;
        }
        if (previous != NULL) {
            object->player.attack_target_position = previous_position;
            object->player.attack_target_velocity = previous_velocity;
            object->player.flags_e20 |= APIOBJECT_ATTACK_TARGET_SET;
            object->player.collision_target = VehicleArea != 0 ? NULL : (GAMEOBJECT *)previous;
            return 1;
        }
    }
    return 0;
}

i32 GizmoSys_BoltHit(void *system, WORLDINFO *world, BOLT *bolt, NUVEC *points, NUVEC *minimum, NUVEC *maximum, f32 radius, u8 *hit_flags) {
    NUVEC *hit_points;
    i32 mode;
    i32 i;
    GIZMOTYPE *type;
    GIZMOSET *set;
    if (bolt->flags & 0x200) {
        hit_points = points + 1;
        mode = 1;
    } else {
        hit_points = points;
        mode = 3;
    }
    if (gizmotypes != NULL && system != NULL && (bolt->hit_flags & OBJHIT_HITS_GIZMOS) != 0) {
        type = gizmotypes->types;
        set = ((GIZMOSYS *)system)->sets;
        for (i = 0; i < gizmotypes->count; ++i, ++set, ++type) {
            if (type->fns.bolt_hit_fn != NULL &&
                type->fns.bolt_hit_fn(world, set->data, bolt->owner, hit_points, mode, radius, minimum, maximum, bolt, 1, hit_flags) != 0) {
                BoltSys->debris(bolt, points, -1, NULL, 0);
                if (bolt->owner != NULL) {
                    NewRumble(bolt->owner->player.pad->bound_pad, .6f, 0);
                }
                Bolt_End(bolt, 1);
                Bolt_PlayHitSfx(bolt);
                return 1;
            }
        }
    }
    return 0;
}

i32 GizObstacle_CheckExcludeFlagsFn_LSW(GIZOBSTACLE *obstacle, GAMEOBJECT *object) {
    if ((obstacle->exclude_flags & 1) != 0 && object->character_data->game_character->variant != CHARVARIANT_TIE) {
        return 1;
    }
    if ((obstacle->exclude_flags & 2) != 0 && object->character_data->move_fn != Move_BEAST) {
        return 1;
    }
    /* A level and a field of the obstacle are tested here, but every path returns zero: both names are guesses. */
    if (WORLD->current_level == DEATHSTAR2BATTLEE_LDATA && obstacle->anim_set == NULL) {
        return 0;
    }
    return 0;
}

void GizmoSysSetGame(void) {
    if (StartupGameFlag0 != 0) {
        GizObstacleExcludeFn = NULL;
        return;
    }
    GizObstacleExcludeFn = StartupGameFlag1 != 0 ? GizObstacle_CheckExcludeFlagsFn_LSW : NULL;
}
