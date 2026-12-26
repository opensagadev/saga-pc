#include <new>
#include "legoapi/actions/movement/climbing.h"
#include "legoapi/ai/core/legoai.h"
#include "legoapi/ai/game/aipathcnxhelper.h"
#include "legoapi/ai/game/lsw_hub_ai.h"
#include "legoapi/ai/game/starwars_gameai.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/contexts.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/gizmos/fx/guidelines.h"
#include "legoapi/gizmos/object/gizbuildits.h"
#include "legoapi/gizmos/object/gizobstacles.h"
#include "legoapi/gizmos/transport/grapples.h"
#include "legoapi/items/objects/gameobjects.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/world/levels/levels.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nustring.h"
#include "gameapi/ai/aisys/gameaiscript.h"
#include "legoapi/world/levels/episodeV.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {

    /* Uncalled. */
    i32 IndyConnectionHelperIsType(GAMEOBJECT *owner, u8 type) {
        AI_HELPER_SLOT *helper = owner->indy_connection_helper;
        if (helper != NULL && owner->ai_packet.path_info.connection == helper->connection &&
            (helper->direction == 0xff || owner->ai_packet.path_info.direction == helper->direction)) {
            return type == helper->type;
        }
        return 0;
    }

    i32 Indy_MidSpecialMove_Default(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        AIPATHNODE *destination =
            &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction == 0]];
        AIPATHNODE *source = &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction]];
        AIPATHNODE *node;
        AIPATH *path;
        i32 skip_inside;
        i32 index;
        i32 instance;
        NuVecSub(&owner->special_move_look_position, &destination->position, &source->position);
        NuVecNorm(&owner->special_move_look_position, &owner->special_move_look_position);
        NuVecAdd(&owner->special_move_look_position, &owner->special_move_look_position, &destination->position);
        packet->movement_look_target = &owner->special_move_look_position;
        if (owner->player.character_context == CHARACTER_CONTEXT_LEDGE ||
            owner->player.character_context == CHARACTER_CONTEXT_LEDGE_TERRAIN) {
            owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
        } else {
            owner->flags_ef4 |= 0x8000;
        }
        node = owner->ai_packet.special_move_node;
        if (node->has_special != 0 && (node->runtime_flags & 2) != 0) {
            path = owner->ai_packet.path_info.path;
            skip_inside = 1;
            if (path != NULL) {
                index = node - path->nodes;
                if ((path->updated_node_bits[index / 8] & (1 << (index % 8))) == 0) {
                    AIPathNodeUpdatePos(system, path, node);
                }
            }
            if (owner->ground_flags != 0 && owner->supporting_platform_id != -1 && CurrentTerrain != NULL) {
                instance = NuSpecialGetInstanceix(&owner->ai_packet.special_move_node->special_handle);
                if (instance == CurrentTerrain->platforms[owner->supporting_platform_id].scene_object_index) {
                    skip_inside = 0;
                }
            }
        } else {
            skip_inside = 0;
        }
        if (((GAMEOBJECT *)object)->respawn_timer > 2.0f ||
            (skip_inside == 0 &&
             owner->ai_packet.inside_path_node == owner->ai_packet.special_move_node - owner->ai_packet.path_info.path->nodes)) {
            ClearSpecialMove(owner);
        } else if (owner->player.character_context != CHARACTER_CONTEXT_JUMP &&
                   owner->player.character_context != CHARACTER_CONTEXT_LEDGE &&
                   owner->player.character_context != CHARACTER_CONTEXT_LEDGE_TERRAIN &&
                   (owner->position.y < owner->ai_packet.special_move_node->min_height ||
                    (packet->path_info.connection->traversal_flags[packet->path_info.direction] & AIPATHCNX_TEMPORARY_BLOCK) != 0 ||
                    owner->special_move_timer < -5.0f)) {
            ClearSpecialMove(owner);
        }
        if (owner->ai_packet.special_move_node != NULL) {
            if ((owner->portal_flags & APIOBJECT_AI_DOUBLE_JUMP) != 0 && owner->velocity.y < 0.0f) {
                owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                owner->portal_flags &= ~APIOBJECT_AI_DOUBLE_JUMP;
            }
            owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
            owner->ai_packet.movement_stopping_distance = 0.0f;
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
            return 1;
        }
        return 0;
    }

    i32 Indy_PrepareClimb(AIPACKET *packet, APIOBJECT *object, i32 checks) {
        GAMEOBJECT *owner = object->owner;
        AIPATHNODE *source;
        AIPATHNODE *destination;
        if (owner->indy_climb == NULL || owner->indy_climb->connection != packet->path_info.connection) {
            owner->indy_climb = FindClimbObject(WORLD->climb_objects, packet->path_info.connection);
        }
        if (owner->indy_climb != NULL) {
            destination = &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction == 0]];
            source = &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction]];
            if (TryToTeleportToNextNode(owner, destination, 0)) {
                return 1;
            }
            if (destination->position.y > source->position.y) {
                SetSpecialMove(owner, destination, source, 3);
            } else {
                if (owner->ground_flags && owner->position.y < source->min_height) {
                    return 0;
                }
                SetSpecialMove(owner, destination, source, 4);
            }
        }
        return 1;
    }

    i32 Indy_MidSpecialMove_ClimbUp(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        GUIDELINE_RECORD *guide;
        i32 endpoint;
        f32 distance;
        f32 height;
        if (owner->indy_climb == NULL || owner->indy_climb->connection != packet->path_info.connection) {
            ClearSpecialMove(owner);
            return 0;
        }
        if (owner->upper_position.y > owner->ai_packet.special_move_node->max_height) {
            owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
            SetSpecialMove(owner, owner->ai_packet.special_move_node, NULL, 0);
            return 1;
        }
        if (owner->player.character_context == CHARACTER_CONTEXT_CLIMB) {
            guide = GuideLine_FindNearest(&owner->upper_position, WORLD, &endpoint, &distance);
            if (guide != NULL && (f64)distance < (f64)0.2f &&
                !(owner->indy_guideline_state.endpoint == -1 && owner->indy_guideline_state.guideline == guide)) {
                if (guide != owner->indy_guideline_state.guideline) {
                    owner->indy_guideline_state.endpoint = 0;
                    owner->indy_guideline_state.guideline = guide;
                }
                height = MIN(1.0f, guide->endpoints[owner->indy_guideline_state.endpoint].y - owner->position.y);
                if (0.0 > height) {
                    height = 0.0f;
                }
                packet->movement_destination.x =
                    guide->endpoints[owner->indy_guideline_state.endpoint].x - owner->indy_climb->normal.x * height;
                packet->movement_destination.y = guide->endpoints[owner->indy_guideline_state.endpoint].y;
                packet->movement_destination.z =
                    guide->endpoints[owner->indy_guideline_state.endpoint].z - owner->indy_climb->normal.z * height;
                owner->ai_packet.movement_stopping_distance = 0.0f;
                if ((f64)distance < (f64)0.05f) {
                    if (owner->indy_guideline_state.endpoint == 0) {
                        owner->indy_guideline_state.endpoint = 1;
                    } else if (owner->indy_guideline_state.endpoint == endpoint) {
                        owner->indy_guideline_state.endpoint = -1;
                    }
                }
            } else {
                packet->movement_destination.x = owner->indy_climb->impact_x - owner->indy_climb->normal.x;
                packet->movement_destination.y = owner->position.y;
                packet->movement_destination.z = owner->indy_climb->impact_z - owner->indy_climb->normal.z;
                owner->ai_packet.movement_stopping_distance = 0.0f;
            }
        } else {
            owner->ai_packet.movement_destination.x = owner->indy_climb->impact_x;
            owner->ai_packet.movement_destination.y = owner->ai_packet.special_move_node->position.y;
            owner->ai_packet.movement_destination.z = owner->indy_climb->impact_z;
            owner->ai_packet.movement_stopping_distance = 0.0f;
        }
        return 1;
    }

    i32 Indy_MidSpecialMove_ClimbDown(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        GUIDELINE_RECORD *guide;
        i32 endpoint;
        f32 distance;
        f32 height;
        if (owner->indy_climb == NULL || owner->indy_climb->connection != packet->path_info.connection) {
            ClearSpecialMove(owner);
            return 0;
        }
        if (owner->player.character_context == CHARACTER_CONTEXT_CLIMB) {
            guide = GuideLine_FindNearest(&owner->upper_position, WORLD, &endpoint, &distance);
            if (guide != NULL && (f64)distance < (f64)0.2f &&
                !(owner->indy_guideline_state.endpoint == -1 && owner->indy_guideline_state.guideline == guide)) {
                if (guide != owner->indy_guideline_state.guideline) {
                    owner->indy_guideline_state.endpoint = 1;
                    owner->indy_guideline_state.guideline = guide;
                }
                height = MIN(1.0f, owner->position.y - guide->endpoints[owner->indy_guideline_state.endpoint].y);
                if (0.0 > height) {
                    height = 0.0f;
                }
                packet->movement_destination.x =
                    guide->endpoints[owner->indy_guideline_state.endpoint].x + owner->indy_climb->normal.x * height;
                packet->movement_destination.y = guide->endpoints[owner->indy_guideline_state.endpoint].y;
                packet->movement_destination.z =
                    guide->endpoints[owner->indy_guideline_state.endpoint].z + owner->indy_climb->normal.z * height;
                owner->ai_packet.movement_stopping_distance = 0.0f;
                if ((f64)distance < (f64)0.05f) {
                    if (owner->indy_guideline_state.endpoint == 1) {
                        owner->indy_guideline_state.endpoint = 0;
                    } else if (owner->indy_guideline_state.endpoint == endpoint) {
                        owner->indy_guideline_state.endpoint = -1;
                    }
                }
            } else {
                packet->movement_destination.x = owner->indy_climb->impact_x + owner->indy_climb->normal.x;
                packet->movement_destination.y = owner->position.y;
                packet->movement_destination.z = owner->indy_climb->impact_z + owner->indy_climb->normal.z;
                packet->movement_stopping_distance = 0.0f;
            }
            return 1;
        }
        if (owner->ground_flags && owner->position.y < owner->special_move_source->min_height) {
            ClearSpecialMove(owner);
            return 0;
        }
        if (owner->ground_flags) {
            owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
        } else {
            owner->ai_packet.movement_destination.x = owner->indy_climb->impact_x;
            owner->ai_packet.movement_destination.y = owner->ai_packet.special_move_node->position.y;
            owner->ai_packet.movement_destination.z = owner->indy_climb->impact_z;
        }
        owner->ai_packet.movement_stopping_distance = 0.0f;
        return 1;
    }

    i32 IndyGrappleHelperOccupied(AI_HELPER_SLOT *helper, GAMEOBJECT *owner, AIPATHCNX *connection, u8 direction, u8 type) {
        GRAPPLE_MOTION *grapple = helper->target;
        return Grapple_Occupied(grapple, owner, owner->ai_packet.path_info.connection) != NULL;
    }

    i32 Indy_PrepareGrapple(AIPACKET *packet, APIOBJECT *object, i32 checks) {
        GAMEOBJECT *owner = object->owner;
        AIPATHNODE *source = &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction]];
        AIPATHNODE *destination =
            &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction == 0]];
        GRAPPLE_MOTION *grapple;
        GAMEOBJECT *occupant;
        NUVEC offset;
        f32 radius;
        f32 distance;
        if (TryToTeleportToNextNode(owner, destination, 0)) {
            return 1;
        }
        if (owner->indy_connection_helper != NULL) {
            if (owner->ai_packet.path_info.connection != owner->indy_connection_helper->connection ||
                (owner->indy_connection_helper->direction != 0xff &&
                 owner->ai_packet.path_info.direction != owner->indy_connection_helper->direction) ||
                owner->indy_connection_helper->type != 1) {
                owner->indy_connection_helper = NULL;
            } else {
                grapple = owner->indy_connection_helper->target;
                if (!(owner->player.character_context == LEGOCONTEXT_GRAPPLE && owner->player.grapple == grapple) &&
                    Grapple_Occupied(grapple, owner, packet->path_info.connection) != NULL) {
                    owner->indy_connection_helper = NULL;
                }
            }
        }
        if (owner->indy_connection_helper == NULL) {
            owner->indy_connection_helper =
                AIPathCnxHelperSys_Find(WORLD->ai_connection_helpers, owner, NULL, 0, 1, IndyGrappleHelperOccupied);
        }
        if (owner->indy_connection_helper != NULL) {
            grapple = owner->indy_connection_helper->target;
            GameObjectSetCanUse(owner, grapple, 1, 0x32, 0.0f);
            if (owner->player.character_context == LEGOCONTEXT_GRAPPLE && owner->player.grapple == grapple) {
                owner->ai_packet.movement_destination = owner->position;
                owner->ai_packet.movement_stopping_distance = 0;
                SetSpecialMove(owner, destination, source, 7);
                if (owner->helper_retry_delay) {
                    owner->helper_wait = 50;
                    owner->helper_retry_delay = 0;
                }
                return 1;
            }
            offset.x = destination->position.x - source->position.x;
            offset.y = 0;
            offset.z = destination->position.z - source->position.z;
            radius = source->radius;
            if (radius < 0) {
                radius = 0;
            }
            NuVecScale(&offset, &offset, radius / packet->path_info.connection->horizontal_distance);
            NuVecAdd(&packet->movement_destination, &source->position, &offset);
            owner->ai_packet.movement_stopping_distance = 0;
            occupant = Grapple_Occupied(grapple, owner, packet->path_info.connection);
            if (occupant) {
                owner->ai_packet.movement_destination = owner->position;
                owner->ai_packet.movement_look_target = &occupant->collision_position;
                SetObjAsHeadTarget(owner, occupant, 5, 1.0f, 0.0f, 0.0f);
                return 1;
            }
            distance = NuVecXZDistSqr(&object->position, &packet->movement_destination, &offset);
            if (checks && distance < ai_moveradius * ai_moveradius) {
                SetSpecialMove(owner, destination, source, 6);
            }
        } else {
            owner->ai_packet.movement_destination = owner->position;
            owner->ai_packet.movement_stopping_distance = 0;
        }
        return 1;
    }

    f32 IndyGrappleTimeout = -2.0f;

    i32 Indy_MidSpecialMove_GrappleStart(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        GRAPPLE_MOTION *grapple = owner->indy_connection_helper->target;
        GameObjectSetCanUse(owner, grapple, 1, 0x32, 0.0f);
        if (owner->player.character_context == LEGOCONTEXT_GRAPPLE && owner->player.grapple == grapple) {
            owner->ai_packet.movement_destination = owner->position;
            owner->ai_packet.movement_stopping_distance = 0;
            SetSpecialMove(owner, owner->ai_packet.special_move_node, owner->special_move_source, 7);
            return 1;
        }
        if (owner->special_move_timer < -1.0f && owner->player.character_context != CHARACTER_CONTEXT_JUMP) {
            ClearSpecialMove(owner);
            return 0;
        }
        if (owner->special_move_timer < IndyGrappleTimeout && owner->player.character_context != LEGOCONTEXT_GRAPPLE) {
            ClearSpecialMove(owner);
            return 0;
        }
        owner->ai_packet.movement_destination = grapple->ground_position;
        owner->ai_packet.movement_stopping_distance = 0;
        if (owner->player.character_context != CHARACTER_CONTEXT_JUMP) {
            owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
        }
        return 1;
    }

    f32 IndyGrappleHeightTolerance = 0.1f;

    i32 Indy_MidSpecialMove_GrappleClimb(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        GRAPPLE_MOTION *grapple = owner->indy_connection_helper->target;
        f32 difference;
        if (owner->player.character_context != LEGOCONTEXT_GRAPPLE || owner->player.grapple != grapple) {
            ClearSpecialMove(owner);
            return 0;
        }
        GameObjectSetCanUse(owner, grapple, 1, 0x32, 0.0f);
        owner->ai_packet.movement_destination = owner->position;
        owner->ai_packet.movement_stopping_distance = 0;
        if (owner->ai_packet.fallback_path_info.connection == owner->ai_packet.path_info.connection) {
            difference = owner->ai_packet.fallback_destination.y - owner->position.y;
            if (difference > IndyGrappleHeightTolerance) {
                owner->indy_guideline_state.movement_direction = 1;
            } else if (difference < -IndyGrappleHeightTolerance) {
                owner->indy_guideline_state.movement_direction = 2;
            }
            owner->helper_wait = 50;
            return 1;
        }
        if (owner->helper_wait != 0) {
            --owner->helper_wait;
            if (owner->helper_wait == 0 || (owner->ai_packet.fallback_path_info.flags & AIPATHINFO_FLAG_ON_PATH)) {
                ClearSpecialMove(owner);
                return 0;
            }
            return 1;
        }
        difference = owner->indy_connection_helper->jump_off_dy + owner->ai_packet.special_move_node->position.y - owner->position.y;
        if (difference > IndyGrappleHeightTolerance) {
            owner->indy_guideline_state.movement_direction = 1;
            if (owner->player.context_hover_target_y <= 0.0f) {
                owner->ai_packet.movement_destination = owner->position;
                owner->ai_packet.movement_stopping_distance = 0;
                SetSpecialMove(owner, owner->ai_packet.special_move_node, owner->special_move_source, 8);
            }
        } else if (difference < -IndyGrappleHeightTolerance) {
            owner->indy_guideline_state.movement_direction = 2;
            if (owner->player.flags_e24 & APIOBJECT_GRAPPLE_AT_MAX_LENGTH) {
                owner->ai_packet.movement_destination = owner->position;
                owner->ai_packet.movement_stopping_distance = 0;
                SetSpecialMove(owner, owner->ai_packet.special_move_node, owner->special_move_source, 8);
            }
        } else {
            owner->ai_packet.movement_destination = owner->position;
            owner->ai_packet.movement_stopping_distance = 0;
            SetSpecialMove(owner, owner->ai_packet.special_move_node, owner->special_move_source, 8);
        }
        return 1;
    }

    f32 IndyGrappleReleaseRadius = 1.0f;

    i32 Indy_MidSpecialMove_GrappleEnd(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        GRAPPLE_MOTION *grapple = owner->indy_connection_helper->target;
        f32 distance;
        GameObjectSetCanUse(owner, grapple, 1, 0x32, 0.0f);
        owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
        owner->ai_packet.movement_stopping_distance = 0;
        if (owner->player.character_context == CHARACTER_CONTEXT_JUMP) {
            SetSpecialMove(owner, owner->ai_packet.special_move_node, NULL, 0);
            GameObjectSetCanUse(owner, NULL, 0, 0, 0.0f);
            return 1;
        }
        if (owner->player.character_context != LEGOCONTEXT_GRAPPLE || owner->player.grapple != grapple) {
            ClearSpecialMove(owner);
            return 0;
        }
        if (grapple->swing_scale == 0.0f) {
            owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
        } else {
            distance = NuVecXZDistSqr(&owner->ai_packet.special_move_node->position, &owner->position, NULL);
            if (distance < IndyGrappleReleaseRadius * IndyGrappleReleaseRadius) {
                owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
            }
        }
        return 1;
    }

    i32 Indy_MidSpecialMove_Swing(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        if (owner->player.character_context == CHARACTER_CONTEXT_GRAPPLE) {
            if (owner->ai_packet.special_move_node->position.y > owner->special_move_source->position.y) {
                if (IndyGrappleCanJump(owner)) {
                    owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
                    owner->ai_packet.movement_stopping_distance = 0;
                    owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                    SetSpecialMove(owner, owner->ai_packet.special_move_node, NULL, 0);
                    return 1;
                }
                owner->player.pad->buttons_held |= GAMEPAD_SPECIAL;
                owner->ai_packet.movement_destination = owner->position;
                owner->ai_packet.movement_stopping_distance = 0;
                return 1;
            }
            if (owner->player.flags_e24 & APIOBJECT_GRAPPLE_AT_MAX_LENGTH) {
                owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
                owner->ai_packet.movement_stopping_distance = 0;
                owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                SetSpecialMove(owner, owner->ai_packet.special_move_node, NULL, 0);
                return 1;
            }
            owner->ai_packet.movement_destination = owner->position;
            owner->ai_packet.movement_stopping_distance = 0;
            return 1;
        }
        ClearSpecialMove(owner);
        return 0;
    }

    i32 Indy_MidSpecialMove_StartJump(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        if (owner->player.character_context == CHARACTER_CONTEXT_JUMP) {
            SetSpecialMove(owner, owner->ai_packet.special_move_node, NULL, 0);
            owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
            owner->ai_packet.movement_stopping_distance = 0.0f;
        } else {
            owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
        }
        return 1;
    }

    f32 IndyJumpDistance[2] = {0.8f, 1.2f};

    i32 Indy_PrepareJump(AIPACKET *packet, APIOBJECT *object, i32 checks) {
        i32 index;
        GAMEOBJECT *owner;
        u32 flags;
        i32 destination_index = 0;
        AIPATHNODE *source = NULL;
        AIPATHNODE *destination = NULL;
        NUVEC offset;
        AIPATHCNX *connection;
        f32 distance;
        f32 radius;
        i32 ready = 0;
        f32 jump_distance;
        i32 skip_ahead;
        GAMEOBJECT *other;

        owner = object->owner;
        flags = packet->path_info.connection->traversal_flags[packet->path_info.direction] & packet->capabilities;
        if ((packet->path_info.flags & AIPATHINFO_FLAG_ON_PATH) != 0) {
            source = &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction]];
            destination_index = packet->path_info.connection->node_indices[packet->path_info.direction == 0];
            destination = &packet->path_info.path->nodes[destination_index];
            distance = NuVecXZDistSqr(&object->position, &destination->position, &offset);
            if (!(distance < destination->radius_squared)) {
                if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_NO_DESTINATION_CHECK) ==
                        0 &&
                    packet->inside_path_node != destination_index &&
                    (packet->path_info.path->previous_inside_node_bits[destination_index / 8] & (1 << (destination_index % 8))) != 0) {
                    if (TryToTeleportToNextNode(owner, destination, 0) != 0) {
                        return 1;
                    }
                    packet->path_connection_state = AIJUMP_APPROACH;
                } else if (packet->path_connection_state == AIJUMP_NONE) {
                    distance = packet->path_info.distance * packet->path_info.connection->horizontal_distance;
                    packet->path_connection_state = AIJUMP_APPROACH;
                    if (packet->path_info.direction != 0) {
                        if (distance < source->radius) {
                            packet->path_connection_state = AIJUMP_NONE;
                        }
                    } else if (distance > packet->path_info.connection->horizontal_distance - destination->radius) {
                        packet->path_connection_state = AIJUMP_NONE;
                    }
                }
            } else {
                packet->path_connection_state = AIJUMP_NONE;
            }
        } else {
            packet->path_connection_state = AIJUMP_NONE;
        }
        if (packet->path_connection_state != AIJUMP_NONE) {
            offset.x = destination->position.x - source->position.x;
            offset.y = 0.0f;
            offset.z = destination->position.z - source->position.z;
            radius = source->radius;
            if (radius < 0.0f) {
                radius = 0.0f;
            }
            NuVecScale(&offset, &offset, radius / packet->path_info.connection->horizontal_distance);
            NuVecAdd(&packet->movement_destination, &source->position, &offset);
            distance = NuVecXZDistSqr(&object->position, &packet->movement_destination, &offset);
            if (checks != 0 && (distance < ai_moveradius * ai_moveradius || owner->respawn_timer > jump_stuck_time ||
                                owner->player.character_context == CHARACTER_CONTEXT_TIGHTROPE)) {
                ready = 1;
                packet->movement_destination = object->position;
            }
            packet->movement_stopping_distance = 0.0f;
            jump_distance = (flags & 2) != 0 ? IndyJumpDistance[1] : IndyJumpDistance[0];
            if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_DONT_JUMP_NOW) != 0) {
                packet->flags |= 0x800000;
                packet->path_connection_state = AIJUMP_APPROACH;
            }
            switch (packet->path_connection_state) {
                case AIJUMP_APPROACH:
                    if (ready != 0) {
                        skip_ahead = (packet->path_info.connection->traversal_flags[packet->path_info.direction] &
                                      INDY_AIPATHCNX_NO_DESTINATION_CHECK) == 0 &&
                                     packet->inside_path_node != destination_index &&
                                     (packet->path_info.path->previous_inside_node_bits[destination_index / 8] &
                                      (1 << (destination_index % 8))) != 0;
                        if (skip_ahead) {
                            if (TryToTeleportToNextNode(owner, destination, 0) != 0) {
                                return 1;
                            }
                        } else if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] &
                                    INDY_AIPATHCNX_DONT_JUMP_NOW) == 0) {
                            if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_JUMP_NOW) !=
                                0) {
                                packet->path_connection_state = AIJUMP_TAKE_OFF;
                            } else if (((destination->runtime_flags | source->runtime_flags) & 2) == 0 ||
                                       NuSpecialCompare(&source->special_handle, &destination->special_handle) != 0) {
                                packet->path_connection_state = AIJUMP_TAKE_OFF;
                            } else {
                                packet->path_connection_state = AIJUMP_BACK_UP;
                            }
                        }
                    }
                    break;
                case AIJUMP_BACK_UP:
                    if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_JUMP_NOW) != 0) {
                        packet->path_connection_state = AIJUMP_TAKE_OFF;
                    } else {
                        distance = NuVecDist(&object->position, &destination->position, &offset);
                        if (((source->runtime_flags | destination->runtime_flags) & 2) == 0 ||
                            distance - destination->radius > jump_distance) {
                            packet->path_connection_state = AIJUMP_RUN_UP;
                            if ((destination->runtime_flags & 2) == 0) {
                                owner->ai_jump_destination_distance = distance;
                            } else {
                                owner->ai_jump_destination_distance = 0.0f;
                            }
                        }
                    }
                    break;
                case AIJUMP_RUN_UP:
                    if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_JUMP_NOW) != 0) {
                        packet->path_connection_state = AIJUMP_TAKE_OFF;
                    } else {
                        distance = NuVecDist(&object->position, &destination->position, &offset);
                        if (((source->runtime_flags | destination->runtime_flags) & 2) == 0 ||
                            distance - destination->radius < jump_distance) {
                            if (((source->runtime_flags | destination->runtime_flags) & 2) == 0) {
                                owner->ai_jump_destination_distance = 0.0f;
                            }
                            if (owner->ai_jump_destination_distance < distance) {
                                packet->path_connection_state = AIJUMP_TAKE_OFF;
                                owner->ai_jump_destination_distance = 0.0f;
                            } else {
                                owner->ai_jump_destination_distance = distance;
                            }
                        }
                    }
                    break;
                case AIJUMP_TAKE_OFF:
                    if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & 2) != 0) {
                        if (owner->player.jump_reentry_timer <= 0.0f) {
                            packet->path_connection_state = AIJUMP_JUMP;
                            owner->portal_flags |= APIOBJECT_AI_DOUBLE_JUMP;
                        }
                        break;
                    }
                    packet->path_connection_state = AIJUMP_JUMP;
                    owner->portal_flags &= ~APIOBJECT_AI_DOUBLE_JUMP;
                    // Single jumps immediately enter the launch state.
                case AIJUMP_JUMP:
                    if (TryToTeleportToNextNode(owner, destination, 0) != 0) {
                        return 1;
                    }
                    connection = packet->path_info.connection;
                    if ((connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_NO_DESTINATION_CHECK) == 0) {
                        other = Obj;
                        for (index = 0; index < HIGHGAMEOBJECT; ++index, ++other) {
                            if ((other->flags_1fc_word & APIOBJECT_FLAG_IN_USE) == 0 || other == owner ||
                                (other->flags_1fc_word & APIOBJECT_FLAG_CHARACTER) == 0 || other->dead != 0) {
                                continue;
                            }
                            if (other != player && other->ai_packet.path_info.connection == packet->path_info.connection &&
                                other->ai_packet.special_move_node == NULL &&
                                other->ai_packet.path_update_flag < packet->path_connection_state) {
                                continue;
                            }
                            if (owner->collision_min.y > destination->position.y + ai_moveradius * 0.5) {
                                if (other->collision_min.y > destination->position.y + ai_moveradius * 0.5) {
                                    continue;
                                }
                            } else if (owner->collision_min.y < destination->position.y - ai_moveradius * 0.5 &&
                                       other->collision_min.y < destination->position.y - ai_moveradius * 0.5) {
                                continue;
                            }
                            radius = other->ai_packet.mover_height + other->ai_packet.mover_height + packet->mover_height;
                            offset.x = other->position.x - destination->position.x;
                            if (!(offset.x < radius && offset.x > -radius)) {
                                continue;
                            }
                            offset.z = other->position.z - destination->position.z;
                            if (!(offset.z < radius && offset.x > -radius) || !(other->collision_max.y >= destination->position.y) ||
                                !(other->collision_min.y <= destination->position.y + owner->scaled_height)) {
                                continue;
                            }
                            distance = offset.x * offset.x + offset.z * offset.z;
                            if (!(distance < radius * radius)) {
                                continue;
                            }
                            packet->path_connection_state = AIJUMP_APPROACH;
                            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x2000;
                            return 1;
                        }
                    }
                    SetSpecialMove(owner, destination, NULL, 1);
                    owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
                    break;
            }
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x2000;
            return 1;
        }
        return 0;
    }

    i32 Indy_PrepareBigJump(AIPACKET *packet, APIOBJECT *apiobject, i32 checks_unused) {
        GAMEOBJECT *owner = apiobject->owner;
        AIPATHNODE *destination =
            &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction == 0]];
        if ((packet->path_info.connection->traversal_flags[packet->path_info.direction] & INDY_AIPATHCNX_DONT_JUMP_NOW) != 0) {
            packet->movement_destination =
                packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction]].position;
            packet->flags |= 0x800000;
            packet->movement_stopping_distance = 0.0f;
            ((GAMEOBJECT *)apiobject)->ai_collision_priority |= 0x2000;
            return 1;
        }
        if (TryToTeleportToNextNode(owner, destination, 0) != 0) {
            return 1;
        }
        StartBigJump(owner, &destination->position, 0, 0.5f, 1.0f, 0);
        SetSpecialMove(owner, destination, NULL, 2);
        return 0;
    }

    i32 Indy_MidSpecialMove_BigJump(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        if (owner->player.character_context == CHARACTER_CONTEXT_BIG_JUMP) {
            owner->player.launch_origin = owner->ai_packet.special_move_node->position;
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
            return 1;
        }
        ClearSpecialMove(owner);
        return 0;
    }

    i32 Indy_PrepareObstacle(AIPACKET *packet, APIOBJECT *object, i32 checks_unused) {
        i32 far_index;
        AIPATHNODE *nodes;
        AIPATHNODE *near_node;
        AIPATHNODE *far_node;
        NUVEC offset;
        f32 radius;
        f32 scale;
        f32 distance;
        f32 edge;
        i32 reset;

        if (packet->path_info.distance > 0.5f) {
            far_index = 0;
        } else {
            far_index = 1;
        }
        nodes = packet->path_info.path->nodes;
        near_node = &nodes[packet->path_info.connection->node_indices[far_index == 0]];
        far_node = &nodes[packet->path_info.connection->node_indices[far_index]];

        offset.x = far_node->position.x - near_node->position.x;
        offset.y = 0.0f;
        offset.z = far_node->position.z - near_node->position.z;
        radius = near_node->radius - packet->mover_height;
        if (radius < 0.0f) {
            radius = 0.0f;
        }
        scale = radius / packet->path_info.connection->horizontal_distance;
        NuVecScale(&offset, &offset, scale);
        NuVecAdd(&packet->movement_destination, &near_node->position, &offset);
        offset.x = packet->path_info.width;
        offset.y = 0.0f;
        offset.z = 0.0f;
        NuVecRotateY(&offset, &offset, packet->path_info.connection->rotation);
        NuVecAdd(&packet->movement_destination, &packet->movement_destination, &offset);
        packet->movement_stopping_distance = 0.0f;
        distance = NuVecXZDistSqr(&object->position, &packet->movement_destination, &offset);
        if (distance < ai_moveradius * ai_moveradius) {
            reset = 0;
            if (packet->fallback_path_info.connection == packet->path_info.connection) {
                edge = far_node->radius / packet->path_info.connection->horizontal_distance;
                if (far_index != 0) {
                    if (packet->fallback_path_info.distance < 1.0f - edge) {
                        reset = 1;
                    }
                } else if (packet->fallback_path_info.distance > edge) {
                    reset = 1;
                }
            }
            if (reset) {
                packet->path_connection_state = 0;
            } else {
                if (packet->path_info.direction == far_index) {
                    return 0;
                }
                switch (packet->path_connection_state) {
                    case 0:
                        if (packet->path_info.connection->open == 0) {
                            packet->path_connection_state = 1;
                        }
                        break;
                    case 1:
                        if (packet->path_info.connection->open != 0) {
                            SetSpecialMove(object->owner, far_node, NULL, 0);
                        }
                        break;
                }
            }
        } else {
            packet->path_connection_state = 0;
        }
        ((GAMEOBJECT *)object)->ai_collision_priority |= 0x2000;
        return 1;
    }

    i32 Indy_PrepareWhipSwing(AIPACKET *packet, APIOBJECT *object, i32 checks_unused) {
        GAMEOBJECT *owner;
        AIPATHNODE *destination;
        AIPATHCNX *connection;
        AIPATHNODE *source;

        owner = object->owner;
        if (owner->special_move_timer <= 0.0f) {
            destination = &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction == 0]];
            if (owner->player.character_context == CHARACTER_CONTEXT_ZIP_UP) {
                packet->movement_destination = destination->position;
                packet->movement_stopping_distance = 0.0f;
                SetSpecialMove(owner, destination, NULL, 9);
                ((GAMEOBJECT *)object)->ai_collision_priority |= 0x2000;
                return 1;
            }
            if (TryToTeleportToNextNode(owner, destination, 0) != 0) {
                return 1;
            }
            connection = packet->path_info.connection;
            source = &packet->path_info.path->nodes[connection->node_indices[packet->path_info.direction]];
            packet->movement_destination = source->position;
            packet->movement_stopping_distance = 0.0f;
            owner->player.pad->buttons_held |= GAMEPAD_SPECIAL;
            owner->player.pad->buttons_pressed |= GAMEPAD_SPECIAL;
            GameObjectSetCanUse(owner, NULL, 4, 1, 0.0f);
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x2000;
            return 1;
        } else {
            packet->movement_destination = object->position;
            packet->movement_stopping_distance = 0.0f;
            ((GAMEOBJECT *)object)->ai_collision_priority |= 0x2000;
            return 1;
        }
    }

    i32 Indy_MidSpecialMove_WhipSwing(AISYS *system, AIPACKET *packet, APIOBJECT *object) {
        GAMEOBJECT *owner = object->owner;
        switch ((i8)owner->helper_wait) {
            case 0:
                if (owner->player.character_context == CHARACTER_CONTEXT_ZIP_UP) {
                    owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
                    owner->ai_packet.movement_stopping_distance = 0.0f;
                    ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
                    return 1;
                }
                owner->helper_wait = 1;
                owner->special_move_timer = 1.0f;
            case 1:
                owner->ai_packet.movement_destination = owner->ai_packet.special_move_node->position;
                owner->ai_packet.movement_stopping_distance = 0.0f;
                if (owner->ai_packet.inside_path_node == owner->ai_packet.special_move_node - owner->ai_packet.path_info.path->nodes ||
                    owner->special_move_timer <= 0.0f) {
                    ClearSpecialMove(owner);
                    return 0;
                }
                ((GAMEOBJECT *)object)->ai_collision_priority |= 0x4000;
                return 1;
        }
        return 0;
    }

    INDY_PREPARE_SPECIAL_MOVE IndyPrepareSpecialMove[7] = {
        {3, Indy_PrepareJump},
        {4, Indy_PrepareBigJump},
        {8, Indy_PrepareGrapple},
        {0x10, Indy_PrepareClimb},
        {0x20000000, Indy_PrepareObstacle},
        {0x400, Indy_PrepareWhipSwing},
        {0, NULL},
    };

    i32 Indy_PreparingForSpecialMove(AIPACKET *packet, APIOBJECT *apiobject, i32 checks) {
        GAMEOBJECT *owner = apiobject->owner;
        INDY_PREPARE_SPECIAL_MOVE *entry;
        u32 flags;
        u32 capabilities;
        if (owner->player.character_context == CHARACTER_CONTEXT_LEDGE) {
            owner->player.pad->buttons_pressed |= GAMEPAD_JUMP;
        }
        flags = packet->path_info.connection->traversal_flags[packet->path_info.direction];
        if (flags != 0 && (flags & AIPATHCNX_PERMANENT_BLOCK) == 0) {
            capabilities = flags & packet->capabilities;
            if (capabilities != 0 && (flags & (AIPATHCNX_TOO_LONG | AIPATHCNX_HIDDEN | AIPATHCNX_TEMPORARY_BLOCK)) == 0) {
                for (entry = IndyPrepareSpecialMove; entry->prepare != NULL; ++entry) {
                    if ((entry->capabilities & capabilities) != 0) {
                        if (entry->prepare(packet, apiobject, checks) != 0) {
                            return 1;
                        }
                        break;
                    }
                }
            } else {
                packet->movement_destination = apiobject->position;
                packet->movement_stopping_distance = 0.0f;
                ((GAMEOBJECT *)apiobject)->ai_collision_priority |= 0x2000;
                packet->path_connection_state = 0;
                return 1;
            }
        }
        if ((packet->flags & AIPACKET_SPECIAL_MOVE_AHEAD) != 0 && (owner->player.tag_flags & APIOBJECT_TAG_DISABLED) == 0 &&
            drop_back_in_timer > 0.0f &&
            (packet->path_info.connection->traversal_flags[packet->path_info.direction] &
             (AIPATHCNX_TOO_LONG | AIPATHCNX_HIDDEN | AIPATHCNX_PERMANENT_BLOCK | AIPATHCNX_TEMPORARY_BLOCK)) == 0) {
            TryToTeleportToNextNode(
                owner, &packet->path_info.path->nodes[packet->path_info.connection->node_indices[packet->path_info.direction == 0]], 0);
        }
        return 0;
    }

    AI_MID_SPECIAL_MOVE IndyMidSpecialMoveFns[10] = {
        Indy_MidSpecialMove_Default,    Indy_MidSpecialMove_StartJump, Indy_MidSpecialMove_BigJump,      Indy_MidSpecialMove_ClimbUp,
        Indy_MidSpecialMove_ClimbDown,  Indy_MidSpecialMove_Swing,     Indy_MidSpecialMove_GrappleStart, Indy_MidSpecialMove_GrappleClimb,
        Indy_MidSpecialMove_GrappleEnd, Indy_MidSpecialMove_WhipSwing};

    i32 Indy_MidSpecialMove(AISYS *system, AIPACKET *packet, APIOBJECT *apiobject) {
        GAMEOBJECT *owner = apiobject->owner;
        AI_MID_SPECIAL_MOVE callback;
        owner->special_move_timer -= FRAMETIME;
        if (owner->ai_packet.special_move_node != NULL) {
            if (TryToTeleportToNextNode(owner, owner->ai_packet.special_move_node, 0) != 0) {
                ClearSpecialMove(owner);
            } else {
                callback = IndyMidSpecialMoveFns[(i8)owner->helper_type];
                if (callback != NULL) {
                    return callback(system, packet, apiobject);
                }
            }
        }
        return 0;
    }

    void Indy_AIPathCnxHelperSysInit(WORLDINFO *world) {
        i32 path_index;
        i32 connection_index;
        i16 direction;
        AIPATH *path;
        AIPATHCNX *connection;
        AIPATHNODE *first;
        AIPATHNODE *second;
        NUVEC midpoint;
        GRAPPLE_MOTION *grapple;
        if (world == NULL || world->ai_sys == NULL || world->ai_sys->path_sys == NULL) {
            return;
        }
        for (path_index = 0; path_index < world->ai_sys->path_sys->path_count; ++path_index) {
            path = world->ai_sys->path_sys->paths[path_index];
            if (path == NULL) {
                continue;
            }
            connection = path->connections;
            for (connection_index = 0; connection_index < path->connection_count; ++connection_index, ++connection) {
                for (direction = 0; direction < 2; ++direction) {
                    if ((8 & connection->traversal_flags[direction]) != 0) {
                        if ((connection->traversal_flags[direction == 0] & 8) != 0) {
                            direction = 0xff;
                        }
                        first = &path->nodes[connection->node_indices[0]];
                        second = &path->nodes[connection->node_indices[1]];
                        midpoint.x = (second->position.x + first->position.x) * 0.5;
                        midpoint.y = (second->position.y + first->position.y) * 0.5;
                        midpoint.z = (second->position.z + first->position.z) * 0.5;
                        grapple = Grapple_FindNearestToPos(world, &midpoint);
                        if (grapple != NULL) {
                            AIPathCnxHelperSys_AddHelper(world->ai_connection_helpers, connection, direction, grapple, 1);
                        }
                    }
                }
            }
        }
    }

    void Indy_GameAISysInit(void) {
        LEGO_AIPATHCNX_JUMP = INDY_AIPATHCNX_JUMP;
        LEGO_AIPATHCNX_FORGOODIES = INDY_AIPATHCNX_FORGOODIES;
        LEGO_AIPATHCNX_FORBADDIES = INDY_AIPATHCNX_FORBADDIES;
        LEGO_AIPATHCNX_BIGJUMP = INDY_AIPATHCNX_BIGJUMP;
        LEGO_AIPATHCNX_NO_DESTINATION_CHECK = INDY_AIPATHCNX_NO_DESTINATION_CHECK;
        LEGO_AIPATHCNX_JUMP_NOW = INDY_AIPATHCNX_JUMP_NOW;
        LEGO_AIPATHCNX_DONT_JUMP_NOW = INDY_AIPATHCNX_DONT_JUMP_NOW;
        LEGO_AIPATHCNX_VARIANT_FLAG0 = INDY_AIPATHCNX_VARIANT_FLAG0;
        InitFn_PreparingForSpecialMove(Indy_PreparingForSpecialMove);
        InitFn_MidSpecialMove(Indy_MidSpecialMove);
        HubInitAIFn = LSW_Hub_InitAI;
        HubResetAIFn = LSW_Hub_ResetAI;
        HubUpdateAIFn = LSW_Hub_UpdateAI;
        AIPathCnxHelperSysInitFn = Indy_AIPathCnxHelperSysInit;
    }

    void PlayerInitCapabilitiesVariant0(GAMEOBJECT *object) {
        object->ai_packet.capabilities = AIPATHCNX_LINK_OBSTACLE;
        if ((object->flags_1f8 & APIOBJECT_SIDE_BADDIE) != 0) {
            object->ai_packet.capabilities |= INDY_AIPATHCNX_FORBADDIES;
        } else if ((object->flags_1f8 & APIOBJECT_SIDE_NEUTRAL) == 0) {
            object->ai_packet.capabilities |= INDY_AIPATHCNX_FORGOODIES;
        }
        if (object->character_model->action_animations[6] != NULL) {
            object->ai_packet.capabilities |= 3;
        }
        if ((object->character_data->model_flags & CHARACTER_MODEL_CANNOT_BIG_JUMP) == 0) {
            object->ai_packet.capabilities |= INDY_AIPATHCNX_BIGJUMP;
        }
        if ((object->character_data->model_flags & CHARACTER_MODEL_ZIPUP) != 0) {
            object->ai_packet.capabilities |= 8;
        }
        if (object->id == id_INDIANAJONES) {
            object->ai_packet.capabilities |= 0x400;
        }
        if (object->character_model->action_animations[0xcd] != NULL) {
            object->ai_packet.capabilities |= INDY_AIPATHCNX_VARIANT_FLAG0;
        }
    }

    u32 AIPathParseIndyFlag(char *name) {
        if (NuStrICmp(name, "DBLJUMP") == 0) {
            return 2;
        }
        if (NuStrICmp(name, "BIGJUMP") == 0) {
            return 4;
        }
        if (NuStrICmp(name, "JUMP") == 0) {
            return 1;
        }
        if (NuStrICmp(name, "GRAPPLE") == 0) {
            return 8;
        }
        if (NuStrICmp(name, "CLIMB") == 0) {
            return 0x10;
        }
        if (NuStrICmp(name, "NO_DEST_CHECK") == 0) {
            return 0x20;
        }
        if (NuStrICmp(name, "JUMP_NOW") == 0) {
            return 0x40;
        }
        if (NuStrICmp(name, "DONT_JUMP_NOW") == 0) {
            return 0x80;
        }
        if (NuStrICmp(name, "FORGOODIES") == 0) {
            return 0x100;
        }
        if (NuStrICmp(name, "FORBADDIES") == 0) {
            return 0x200;
        }
        if (NuStrICmp(name, "OBSTACLE") == 0) {
            return 0x20000000;
        }
        if (NuStrICmp(name, "WHIPSWING") == 0) {
            return 0x400;
        }
        return 0;
    }

    SOCKPOSITION LostTempleExitSockPosition = {0};
}

extern "C" void LostTempleC_Reset(WORLDINFO *world) {
    LevGizObst[0] = GizObstacle_FindByName(world->giz_obstacle_sys, "obstacle1");
    LostTempleExitSockPosition.sock_index = -1;
    LostTempleExitSockPosition.segment = -1;
}

extern "C" void LostTempleC_Update(WORLDINFO *world) {
    i32 inside = 0;
    if (LevGizObst[0] == NULL || (LevGizObst[0]->anim_set->flags & GAMEANIMSET_PLAYING) == 0) {
        return;
    }
    ComplexSockPosition(world->sock_sys, &LevGizObst[0]->evaluated_position, LostTempleExitSockPosition.sock_index,
                        LostTempleExitSockPosition.segment, &LostTempleExitSockPosition);
    f32 exit_distance = MidDistanceFromSockStart(world->sock_sys, &LostTempleExitSockPosition);
    for (i32 i = 0; i < 2; ++i) {
        if (Player[i] != NULL) {
            f32 distance = NuVecDistSqr(&Player[i]->collision_position, &LevGizObst[0]->evaluated_position, NULL);
            if ((f64)distance < (f64)LevGizObst[0]->evaluated_radius * LevGizObst[0]->evaluated_radius) {
                inside = 1;
            } else if (Player[i]->sock_position.segment == 1 &&
                       MidDistanceFromSockStart(world->sock_sys, &Player[i]->sock_position) < exit_distance) {
                goto complete;
            }
        }
    }
    if (inside == 0) {
        return;
    }
complete:
    if (FreePlay == 0 && dat_0087b2dc != NULL) {
        GoToNewLevel(dat_0087b2dc->index);
    } else {
        CompleteLevel(world);
    }
}
