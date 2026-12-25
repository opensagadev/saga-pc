#include <new>
#include "batman.h"
#include "gameapi/edptl.h"
#include "gameapi/edtools/edfile.h"
#include "globals.h"
#include "legoapi/actions/combat/hits.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/action_info.h"
#include "legoapi/characters/motion/animlist.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/config/cheat.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/items/base/animpacket.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/collect/shard.h"
#include "legoapi/items/collect/thermaldetonators.h"
#include "legoapi/items/objects/game_obj.h"
#include "legoapi/items/objects/objectsall.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/lib/hub.h"
#include "legoapi/menus/core/hint.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/supportall.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/props/objects/tightrope.h"
#include "legoapi/props/objects/zipup.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/fx.h"
#include "legoapi/render/fx/parts.h"
#include "legoapi/render/light/surfaces.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/mission.h"
#include "legoapi/world/world.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static i32 TightRopes_Load(void *world_info, void *unused1) {
    i32 version;
    i32 i;
    WORLDINFO *world = (WORLDINFO *)world_info;
    if (world->tightrope_count != 0) {
        return 0;
    }
    version = EdFileReadInt();
    world->tightrope_count = EdFileReadInt();
    for (i = 0; i < world->tightrope_count; ++i) {
        EdFileRead(world->tightropes[i].name, 16);
        EdFileReadNuVec(&world->tightropes[i].start_position);
        EdFileReadNuVec(&world->tightropes[i].end_position);
        if (version > 1) {
            world->tightropes[i].start_pitch = EdFileReadUnsignedShort();
            world->tightropes[i].end_pitch = EdFileReadUnsignedShort();
            world->tightropes[i].start_yaw = EdFileReadUnsignedShort();
            world->tightropes[i].end_yaw = EdFileReadUnsignedShort();
            world->tightropes[i].start_post_variant = EdFileReadUnsignedChar();
            world->tightropes[i].end_post_variant = EdFileReadUnsignedChar();
            if (version != 2) {
                world->tightropes[i].show_start_post = EdFileReadChar();
            }
        }
    }
    return 1;
}

enum thermaldet_impact {
    THERMALDET_BOUNCED = 0,
    THERMALDET_SUNK = 1,
    THERMALDET_ATTACHED = 2,
};

void PartImpact_ThermalDetonator(PART *part) {
    i32 stuck = THERMALDET_BOUNCED;
    u32 shadow;
    i32 layer;
    f32 water;
    PART_ACTION stop;
    NUVEC trail;
    if ((part->active & PART_STATE_IN_WATER) != 0) {
        KillPart(part, 0);
    } else if (part->surface_type == 0x1c) {
        KillPart(part, 0);
    } else {
        if (part->surface_type >= 0 && part->surface_type < 32 && (TerSurface[part->surface_type].flags & TERSURFACE_BOLT_DEFLECT) != 0) {
            stuck = THERMALDET_ATTACHED;
        } else {
            GameShadow(NULL, &part->position, 5.0f, -1);
            shadow = ShadowInfo();
            if (shadow <= 31) {
                if ((TerSurface[shadow].flags & TERSURFACE_BOLT_DEFLECT) != 0) {
                    stuck = THERMALDET_ATTACHED;
                } else {
                    water = EShadY;
                    if ((f64)water != 2000000.0) {
                        layer = EShadowInfo();
                        if ((layer == 1 || layer == 9) && part->position.y < water) {
                            stuck = THERMALDET_SUNK;
                        }
                    }
                }
            }
        }
        if (stuck != THERMALDET_BOUNCED) {
            if (stuck == THERMALDET_ATTACHED) {
                PlaySfx("imp_thermalDet_attach", &part->position);
            } else {
                PlaySfx("FS_WaterJump", &part->position);
            }
            stop = part->stop_fn;
            part->active |= PART_STATE_STOPPED;
            if (stop != NULL) {
                stop(part);
            }
        }
        if (stuck != THERMALDET_ATTACHED && brickimpactwait <= 0.0f) {
            PartImpact_Brick(part);
            PlaySfx("ThermalDet_Bnce", &part->position);
        }
        if ((part->active & PART_IN_USE) != 0 && (part->active & PART_STATE_STOPPED) == 0) {
            trail.x = part->impact_position.x - part->impact_normal.x * part->glow_radius;
            trail.y = part->impact_position.y - part->impact_normal.y * part->glow_radius;
            trail.z = part->impact_position.z - part->impact_normal.z * part->glow_radius;
            AddGameDebris(WORLD->game_debris_sys, 1, &trail);
        }
    }
}

void PartUpdate_ThermalDetonator(PART *part) {
    f32 height;
    f32 water;
    i32 surface;
    i32 layer;
    if ((part->active & PART_STATE_BEEPED) == 0 && (part->active & PART_STATE_STOPPED) != 0 && part->time_remaining > 0.0f &&
        part->time_remaining < 1.0f) {
        PlaySfx("ThermalDet_Beep", &part->position);
        part->active |= PART_STATE_BEEPED;
        return;
    }
    if ((part->active & PART_STATE_STOPPED) != 0) {
        return;
    }
    part->active &= ~PART_STATE_REFLECTED;
    NewTerrPlatformsOff();
    height = GameShadow(NULL, &part->position, 5.0f, -1);
    if ((f64)height == 2000000.0) {
        return;
    }
    if (part->position.y > height) {
        surface = ShadowInfo();
        if ((u32)surface + 1 <= 17 && (TerSurface[surface].flags & TERSURFACE_REFLECTIVE) != 0) {
            part->reflection_height = height;
            part->active |= PART_STATE_REFLECTED;
        }
    }
    water = EShadY;
    if ((f64)water == 2000000.0) {
        return;
    }
    layer = EShadowInfo();
    if ((u32)layer > 16) {
        return;
    }
    if ((part->active & PART_STATE_IN_WATER) == 0 && part->position.y + part->glow_radius < water &&
        ((TerLayer[layer].flags & 1) != 0 || layer == 1 || layer == 9)) {
        part->active |= PART_STATE_IN_WATER;
    }
    if (WORLD->current_level == DEATHSTARRESCUEA_LDATA && GameCam->sock == 2) {
        part->velocity.x = SeekValF(part->velocity.x, 0.0f, 3.0f);
        part->velocity.z = SeekValF(part->velocity.z, 0.0f, 3.0f);
    }
}

i32 PartDraw_ThermalDetonator(PART *part) {
    NUMTX matrix;
    i32 draw = PartDraw_Flickerer(part);
    NUMTX reflection;
    i32 reflected = 0;
    i32 level_index;
    matrix = part->transform;
    if ((part->active & PART_STATE_REFLECTED) != 0 && (f64)part->reflection_height != 2000000.0 &&
        MatrixReflection(&matrix, 2, part->reflection_height, WORLD->current_level->reflection_y, &reflection) != 0) {
        reflected = 1;
    }
    if (WORLD->level_objects[0xea].active != 0 && WORLD->level_objects[0xeb].active != 0) {
        level_index = draw != 0 ? 0xea : 0xeb;
        NuSpecialDrawAt(&WORLD->level_objects[level_index].special, &matrix);
    } else {
        level_index = -1;
    }
    if (reflected != 0) {
        NuRndrStartReflectionRender(1);
        if (part->source_special != NULL) {
            NuSpecialDrawAt(&part->special, &reflection);
        }
        if (level_index != -1) {
            NuSpecialDrawAt(&WORLD->level_objects[level_index].special, &reflection);
        }
        NuRndrEndReflectionRender();
    }
    return 1;
}

void PartKill_ThermalDetonator(PART *part, i32 unused1) {
    u16 flags;
    EXPLOSION *explosion;
    if (part == NULL) {
        return;
    }

    if (part->owner != NULL) {
        AlertSurroundingCreatures(part->owner, &part->position);
    }

    flags = 0x200;
    if (part->owner != NULL && (part->owner->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 && Cheat_IsOn(0x17) != 0) {
        flags = 0x1200;
    }

    explosion = Detonate(&part->position, flags);
    if (explosion != NULL && part->owner != NULL && (part->owner->player_slot == 0 || part->owner->player_slot == 1)) {
        explosion->player_index = part->owner->player_slot;
    }
}

PC_SURFACE_MASK GetSurfaceInfoDefaultMask = {0x20};

void ThermalDetonator_Throw(GAMEOBJECT *object) {
    NUVEC movement;
    NUVEC velocity;
    NUVEC origin;
    NUVEC centre;
    ADDPART params = Default_ADDPART;
    NUMTX matrix;
    i32 blocked;
    i32 locator;
    u16 angle;
    PART *part;
    if (WORLD->level_objects[0xe9].active == 0) {
        return;
    }
    if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
        Hint_SetComplete(0x2b8);
    }
    locator = object->character_data->game_character->throw_locator;
    blocked = 0;
    if (locator != -1 && object->character_model->points_of_interest[locator] != NULL) {
        if (object->id == id_JANGOFETT && object->player.context_animation == ACTION_THROW2) {
            NuMtxSetRotationY(&matrix, qrand());
            NuMtxRotateZ(&matrix, qrand());
            NuMtxRotateX(&matrix, qrand());
            NuMtxTranslate(&matrix, &object->player.locator_matrices[locator].translation);
        } else {
            matrix = object->player.locator_matrices[locator];
            NuVecNorm((NUVEC *)&matrix.m00, (NUVEC *)&matrix.m00);
            NuVecNorm((NUVEC *)&matrix.m10, (NUVEC *)&matrix.m10);
            NuVecNorm((NUVEC *)&matrix.m20, (NUVEC *)&matrix.m20);
        }
        origin.x = object->collision_position.x;
        origin.y = (object->collision_max.y - object->collision_min.y) * 0.75 + object->collision_min.y;
        origin.z = object->collision_position.z;
        NuVecSub(&movement, &matrix.translation, &origin);
        if (NewRayCastScaleYMask(&origin, &movement, 0.0f, 1.0f, 0, GetSurfaceInfoDefaultMask.word | 0x1f) != 0) {
            blocked = 1;
        }
    } else {
        NuMtxSetTranslation(&matrix, &object->collision_position);
    }
    velocity.x = 2.0 * NU_SIN_LUT(object->movement_facing_angle) + object->velocity.x;
    velocity.y = 2.0f;
    velocity.z = 2.0 * NU_COS_LUT(object->movement_facing_angle) + object->velocity.z;
    if (blocked) {
        angle = (u16)NuAtan2D(object->collision_position.x - matrix.m30, object->collision_position.z - matrix.m32);
        velocity.x = 2.0 * NU_SIN_LUT(angle);
        velocity.z = 2.0 * NU_COS_LUT(angle);
        matrix.m30 = object->collision_position.x;
        matrix.m32 = object->collision_position.z;
    }
    params.matrix = &matrix;
    params.velocity = &velocity;
    NuSpecialGetRadius(&WORLD->level_objects[0xe9].special, &centre, &params.start_radius);
    params.end_radius = params.start_radius;
    params.start_radius *= 0.75;
    params.gravity = -5.0f;
    params.special = &WORLD->level_objects[0xe9].special;
    params.time_step = FRAMETIME;
    params.flags = 0x08000292;
    params.fade_time = 10.0f;
    params.owner = object;
    params.flicker_flags = 1;
    params.stop_fn = PartStop_Flickerer;
    params.draw_fn = PartDraw_ThermalDetonator;
    params.impact_fn = PartImpact_ThermalDetonator;
    params.kill_fn = PartKill_ThermalDetonator;
    params.collision_fn = PartCollide_3D;
    part = AddPart(&params);
    if (part != NULL) {
        part->force_flags = ObjHitObj_Flags(object);
        part->player_mask = 0;
        part->update_fn = PartUpdate_ThermalDetonator;
        part->reflection_height = 2000000.0f;
        part->active &= ~0x38000;
    }
    PlaySfx("ThrowDet", &object->collision_position);
    NewBuzzFrames(object->player.pad->bound_pad, 2, 0);
}

extern "C" void ThermalDetonator_ThrowMom(GAMEOBJECT *object, NUVEC *velocity) {
    NUVEC movement;
    NUVEC origin;
    NUVEC centre;
    ADDPART params = Default_ADDPART;
    NUMTX matrix;
    i32 locator;
    PART *part;
    if (WORLD->level_objects[0xe9].active == 0) {
        return;
    }
    locator = object->character_data->game_character->throw_locator;
    if (locator != -1 && object->character_model->points_of_interest[locator] != NULL) {
        if (object->id == id_JANGOFETT && object->player.context_animation == ACTION_THROW2) {
            NuMtxSetRotationY(&matrix, qrand());
            NuMtxRotateZ(&matrix, qrand());
            NuMtxRotateX(&matrix, qrand());
            NuMtxTranslate(&matrix, &object->player.locator_matrices[locator].translation);
        } else {
            matrix = object->player.locator_matrices[locator];
            NuVecNorm((NUVEC *)&matrix.m00, (NUVEC *)&matrix.m00);
            NuVecNorm((NUVEC *)&matrix.m10, (NUVEC *)&matrix.m10);
            NuVecNorm((NUVEC *)&matrix.m20, (NUVEC *)&matrix.m20);
        }
        origin.x = object->collision_position.x;
        origin.y = (object->collision_max.y - object->collision_min.y) * 0.75 + object->collision_min.y;
        origin.z = object->collision_position.z;
        NuVecSub(&movement, &matrix.translation, &origin);
        NewRayCastScaleYMask(&origin, &movement, 0.0f, 1.0f, 0, GetSurfaceInfoDefaultMask.word | 0x1f);
    } else {
        NuMtxSetTranslation(&matrix, &object->collision_position);
    }
    params.matrix = &matrix;
    params.velocity = velocity;
    NuSpecialGetRadius(&WORLD->level_objects[0xe9].special, &centre, &params.start_radius);
    params.end_radius = params.start_radius;
    params.start_radius *= 0.75;
    params.gravity = -5.0f;
    params.special = &WORLD->level_objects[0xe9].special;
    params.time_step = FRAMETIME;
    params.flags = 0x08000292;
    params.fade_time = 10.0f;
    params.owner = object;
    params.flicker_flags = 1;
    params.stop_fn = PartStop_Flickerer;
    params.draw_fn = PartDraw_ThermalDetonator;
    params.impact_fn = PartImpact_ThermalDetonator;
    params.kill_fn = PartKill_ThermalDetonator;
    params.collision_fn = PartCollide_3D;
    part = AddPart(&params);
    if (part != NULL) {
        part->force_flags = ObjHitObj_Flags(object);
        part->player_mask = 0;
        part->update_fn = PartUpdate_ThermalDetonator;
        part->reflection_height = 2000000.0f;
        part->active &= ~0x38000;
    }
    PlaySfx("ThrowDet", &object->collision_position);
    NewBuzzFrames(object->player.pad->bound_pad, 2, 0);
}

i32 ThermalDetonator_MoveCode(GAMEOBJECT *object) {
    i32 result = 0;
    f32 *frame;
    PART *part;
    f32 release_frame;
    if (object->player.character_context == CHARACTER_CONTEXT_THROW_DETONATOR) {
        frame = NULL;
        if (object->character_model->action_animations[object->player.context_animation] == NULL ||
            (frame = AnimPlaying(&object->anim_packet, object->player.context_animation, 1, 0)) != NULL) {
            object->player.context_timer -= FRAMETIME;
            if (object->player.context_timer <= 0.0f) {
                object->player.character_context = CHARACTER_CONTEXT_NONE;
                if ((object->player.context_variant_flags & APIOBJECT_CONTEXT_EVENT_DONE) == 0) {
                    object->player.flags_e24 |= APIOBJECT_DETONATOR_THROW;
                }
            } else if ((object->player.context_variant_flags & APIOBJECT_CONTEXT_EVENT_DONE) == 0) {
                if (object->character_model->action_animations[object->player.context_animation] != NULL) {
                    release_frame = AnimListFrame(object->character_model, object->player.context_animation, 2);
                    if (frame != NULL && *frame > 0.0f && *frame >= release_frame) {
                        object->player.flags_e24 |= APIOBJECT_DETONATOR_THROW;
                    }
                } else if (object->player.context_timer < 0.5f) {
                    object->player.flags_e24 |= APIOBJECT_DETONATOR_THROW;
                }
            }
            if ((object->player.flags_e24 & APIOBJECT_DETONATOR_THROW) != 0) {
                object->player.context_variant_flags |= APIOBJECT_CONTEXT_EVENT_DONE;
            }
        }
    } else if (WORLD->level_objects[0xe9].active != 0 && (object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 &&
               (object->player.pad->buttons_pressed & GAMEPAD_SPECIAL) != 0) {
        if (((object->character_data->model_flags & CHARACTER_MODEL_BOUNTY_HUNTER) != 0 || object->helmet == HELMET_BOUNTY_HUNTER ||
             SuperWeirdo(object)) &&
            (object->ground_flags != 0 || object->player.jump_variant_state == 1)) {
            if (object->player.character_context == CHARACTER_CONTEXT_NONE ||
                object->player.character_context == CHARACTER_CONTEXT_WEAPON_IN ||
                object->player.character_context == CHARACTER_CONTEXT_WEAPON_OUT ||
                (CInfo[object->player.character_context].flags & 4) != 0) {
                part = FindPart(NULL, 0, object);
                if (part != NULL) {
                    if ((part->active & PART_STATE_STOPPED) == 0 || part->time_remaining > 1.0f) {
                        KillPart(part, 0);
                        result = 1;
                    }
                } else {
                    object->player.character_context = CHARACTER_CONTEXT_THROW_DETONATOR;
                    if (object->player.jump_variant_state == 1) {
                        object->player.context_animation = ACTION_THROW3;
                    } else if (object->player.weapon_animation) {
                        object->player.context_animation = ACTION_THROW2;
                    } else {
                        object->player.context_animation = ACTION_THROW;
                    }
                    if (object->character_model->action_animations[object->player.context_animation] == NULL) {
                        object->player.context_animation = ACTION_THROW;
                    }
                    if (AnimPlaying(&object->anim_packet, object->player.context_animation, 1, 1) != NULL) {
                        ResetAnimPacket(&object->anim_packet, -1);
                    }
                    object->player.context_variant_flags &= ~APIOBJECT_CONTEXT_EVENT_DONE;
                    if (object->character_model->action_animations[object->player.context_animation] != NULL) {
                        object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                    } else {
                        object->player.context_timer = 1.0f;
                    }
                }
            }
        }
    }
    return result;
}

i32 ShinyMetal_UpdateHint(HINT *hint) {
    if (JABBASPALACE_ADATA == NULL || WORLD->current_level != JABBASPALACEB_LDATA ||
        Game.area_save[JABBASPALACE_ADATA->index].area_complete != 0 || Mission_Active(NULL) != NULL) {
        return 0;
    }
    if (LevGizObst[0] != NULL && LevGizObst[0]->anim_set->state == GAMEANIMSET_STATE_AT_START) {
        return 0;
    }
    if (LevBlowUp[0] == NULL || (LevBlowUp[0]->status_flags & BLOWUP_STATUS_BLOWN_UP) != 0) {
        return 0;
    }
    if ((player != NULL && (f64)NuVecDistSqr(&player->collision_position, &LevBlowUp[0]->mid_position, NULL) < 25.0) ||
        (player2 != NULL && (f64)NuVecDistSqr(&player2->collision_position, &LevBlowUp[0]->mid_position, NULL) < 25.0)) {
        return 1;
    }
    return 0;
}
