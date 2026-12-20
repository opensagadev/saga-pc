#include "gameapi/ai/aisys/aisys.h"
#include "globals.h"
#include "legoapi/actions/combat/fighting.h"
#include "legoapi/actions/movement/climbing.h"
#include "legoapi/actions/movement/jumping.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/action_info.h"
#include "legoapi/characters/motion/animation_ids.h"
#include "legoapi/characters/motion/animlist.h"
#include "legoapi/characters/motion/contexts.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/items/base/animpacket.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/fx/explosions.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/render/fx.h"
#include "legoapi/render/fx/game_deb.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

static i32 BigJump_JumpAction_Default(GAMEOBJECT *object);
static i32 BigJump_LandAction_Default(GAMEOBJECT *object);

void StartJump(GAMEOBJECT *object, i32 movement_state) {
    if (LEGOCONTEXT_JUMP != -1) {
        u32 attack_jump;
        object->player.character_context = (i8)LEGOCONTEXT_JUMP;
        object->player.action_movement_state = (u8)movement_state;
        object->player.context_animation = LEGOACT_JUMP;
        object->player.context_timer = 0.0f;
        attack_jump = movement_state == JUMP_KIND_SLAM || movement_state == JUMP_KIND_LUNGE;
        object->player.jump_start_height = object->collision_min.y;
        object->player.airborne_action_timer = 0.0f;
        object->player.jump_sequence = 1;
        // Bits 12 and 15 cleared, bit 16 set for attack jumps (movement states 3 and 4).
        object->player.context_variant_flags = (object->player.context_variant_flags & ~0x19000) | ((attack_jump & 1) << 16);
        if ((u8)movement_state != JUMP_KIND_ZIPUP && (u8)movement_state != 7) {
            PlayJumpSfx(object, 0);
        }
    }
    object->ground_flags = 0;
    object->terrain_contact_mask = 0;
    object->velocity.y = object->character_data->game_character->jump_speed;
    object->player.jump_press_held = 1;
    object->player.delayed_turn_timer = 0.0f;
    object->player.airborne_input_timer = 0.0f;
    object->player.airborne_collision_target = NULL;
    ResetAnimPacket(&object->anim_packet, -1);
    object->pitch_angle = 0;
    object->roll_angle = 0;
    object->movement_mode = 2;
}

void MakeJumpReachHeight(GAMEOBJECT *object, f32 height, i32 force) {
    f32 remaining_height = height - ((f64)object->collision_min.y - object->player.jump_start_height);
    if (remaining_height > 0.0f) {
        f32 radicand = (f64)object->character_data->game_character->gravity * -2.0 * remaining_height;
        f32 speed = NuFsqrt(radicand);
        if (force != 0 || speed > object->velocity.y) {
            object->velocity.y = speed;
        }
    } else if (force != 0) {
        object->velocity.y = 0.0f;
    }
}

void StartEndOfJump(GAMEOBJECT *object) {
    if (LEGOCONTEXT_JUMP != -1) {
        object->player.character_context = (i8)LEGOCONTEXT_JUMP;
        object->player.action_movement_state = 0;
        object->player.context_animation = LEGOACT_FALL;
        object->player.jump_sequence = 2;
        object->player.context_variant_flags = (object->player.context_variant_flags & 0xfffeafff) | APIOBJECT_JUMP_FALLING;
    }
    object->player.airborne_collision_target = NULL;
}

static i32 BigJump_JumpAction_Default(GAMEOBJECT *object) {
    CHARACTER_MODEL_LAYERS *model;
    if (LEGOACT_COMBOJUMP != -1) {
        model = object->character_model;
        if (model->model_data_b[LEGOACT_COMBOJUMP] != NULL) {
            return LEGOACT_COMBOJUMP;
        }
    }
    if (LEGOACT_JUMP2 != -1) {
        model = object->character_model;
        if (model->model_data_b[LEGOACT_JUMP2] != NULL) {
            return LEGOACT_JUMP2;
        }
    }
    return LEGOACT_JUMP;
}

static i32 BigJump_LandAction_Default(GAMEOBJECT *object) {
    if (BigJumpLandPreferred != -1 && object->character_model->model_data_b[BigJumpLandPreferred] != NULL) {
        return BigJumpLandPreferred;
    }
    if (BigJumpLandSecondary != -1 && object->character_model->model_data_b[BigJumpLandSecondary] != NULL) {
        return BigJumpLandSecondary;
    }
    return BigJumpLandFallback;
}

extern "C" i32 (*BigJump_JumpActionFn)(GAMEOBJECT *) = BigJump_JumpAction_Default;

i32 StartBigJump(GAMEOBJECT *object, NUVEC *destination, i32 mode, f32 height, f32 duration_scale, i32 animation) {
    if (LEGOCONTEXT_BIGJUMP == -1) {
        return 0;
    }
    if ((object->character_data->model_flags & CHARACTER_MODEL_CANNOT_BIG_JUMP) != 0) {
        return 0;
    }
    Player_ClearContext(object, 0);
    Player_ResetContexts(&object->player);
    object->player.big_jump_animation = (u8)animation;
    object->player.character_context = (i8)LEGOCONTEXT_BIGJUMP;
    object->player.context_phase = 1;
    object->player.context_animation = (i16)BigJump_JumpActionFn(object);
    object->player.context_duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 0);
    if (object->player.context_duration == 0.0f) {
        object->player.context_duration = 1.0f;
        object->player.context_animation = LEGOACT_FALL;
    } else {
        ResetAnimPacket(&object->anim_packet, -1);
    }
    object->player.context_duration *= duration_scale;
    object->player.external_force = object->position;
    object->player.context_timer = 0.0f;
    object->player.launch_origin = *destination;
    object->player.launch_origin.y -= object->character_bottom * object->origin_scale;
    object->movement_angle = object->facing_angle = object->movement_facing_angle =
        NuAtan2D(destination->x - object->player.external_force.x, destination->z - object->player.external_force.z);
    object->flags_ef0 = (object->flags_ef0 & ~0x2000) | ((mode & 1) << 13);
    PlayJumpSfx(object, 2);
    object->ai_packet.flags |= AIPACKET_KEEP_PATH_POS;
    object->ai_packet.path_target = NULL;
    object->big_jump_height = height;
    if (height < 0.0f) {
        object->big_jump_height = 0.0f;
    }
    object->player.context_variant_flags &= ~0x100;
    return 1;
}

i32 (*FindSlamOrigin_UseCPosFn)(GAMEOBJECT *) = 0;

void FindSlamOrigin(GAMEOBJECT *object, NUVEC *start, NUVEC *end) {
    i32 joint;
    if (FindSlamOrigin_UseCPosFn != NULL && FindSlamOrigin_UseCPosFn(object)) {
        start->x = object->collision_position.x;
        start->z = object->collision_position.z;
    } else {
        joint = object->character_data->game_character->streak_joints[0][0];
        if (joint == -1 || object->origin_joint_ready == 0 || object->character_model == NULL ||
            object->character_model->points_of_interest[joint] == NULL) {
            start->x = object->position.x;
            start->z = object->position.z;
        } else {
            start->x = object->player.locator_matrices[joint].m30;
            start->z = object->player.locator_matrices[joint].m32;
        }
    }
    start->y = object->floor_height;
    if (end != NULL) {
        joint = object->character_data->game_character->streak_joints[0][1];
        if (joint == -1 || object->origin_joint_ready == 0 || object->character_model == NULL ||
            object->character_model->points_of_interest[joint] == NULL) {
            *end = *start;
        } else {
            *end = object->player.locator_matrices[joint].translation;
        }
    }
}

i32 ObjLandReady(GAMEOBJECT *object) {
    i32 context = object->player.character_context;
    if ((CInfo[context].flags & 0x1004) != 0 &&
        (ZipUpLandCombatRollContext == -1 || context != ZipUpLandCombatRollContext || object->player.context_phase >= 1)) {
        if (ZipUpWallShuffleContext != -1 && context == ZipUpWallShuffleContext) {
            return 0;
        }
        return 1;
    }
    return 0;
}

i32 UseFallAnim(GAMEOBJECT *object) {
    if ((CInfo[object->player.character_context].flags & 8) != 0 && LEGOACT_FALL != -1 &&
        object->character_model->model_data_b[LEGOACT_FALL] != NULL) {
        return 1;
    }
    return 0;
}

i32 (*IsWearingBackPackFn)(GAMEOBJECT *) = 0;
i32 (*UsingExtraActionsFn)(GAMEOBJECT *) = 0;

i32 StartFallLand(GAMEOBJECT *object, i32 action) {
    PlayLandSfx(object, 0, 0);
    if (LEGOCONTEXT_LAND_JUMP != -1) {
        if (action != -1 && object->character_model->model_data_b[action] != NULL) {
            object->player.context_animation = (i16)action;
        } else if (IsWearingBackPackFn != NULL && IsWearingBackPackFn(object) && LEGOACT_BACKPACKFALLLAND != -1 &&
                   object->character_model->model_data_b[LEGOACT_BACKPACKFALLLAND] != NULL) {
            object->player.context_animation = LEGOACT_BACKPACKFALLLAND;
        } else if (UsingExtraActionsFn != NULL && UsingExtraActionsFn(object) && LEGOACT_EXTRA_LAND2 != -1 &&
                   object->character_model->model_data_b[LEGOACT_EXTRA_LAND2] != NULL) {
            object->player.context_animation = LEGOACT_EXTRA_LAND2;
        } else if (LEGOACT_FALLLAND != -1 && object->character_model->model_data_b[LEGOACT_FALLLAND] != NULL) {
            object->player.context_animation = LEGOACT_FALLLAND;
        } else if (BigJumpLandSecondary != -1 && object->character_model->model_data_b[BigJumpLandSecondary] != NULL) {
            object->player.context_animation = BigJumpLandSecondary;
        } else {
            object->player.context_animation = BigJumpLandFallback;
        }
        if (object->character_model->model_data_b[object->player.context_animation] != NULL) {
            object->player.character_context = (i8)LEGOCONTEXT_LAND_JUMP;
            ResetAnimPacket(&object->anim_packet, -1);
            ResetMiniAnimPacket(&object->player.mini_anim_packet, -1);
            object->player.fall_animation_timer = 0.0f;
            object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
            object->player.flags_e24 =
                (object->player.flags_e24 & ~APIOBJECT_FALL_LANDING) | ((object->player.flags_e24 & APIOBJECT_FALL_LAND) << 1);
            return 1;
        }
    }
    object->player.flags_e24 &= ~APIOBJECT_FALL_LAND;
    return 0;
}

i32 StartBackFlip(GAMEOBJECT *object) {
    if (JumpBackFlipContext == -1 || JumpBackFlipAction == -1 || object->character_model->model_data_b[JumpBackFlipAction] == NULL) {
        return 0;
    }
    object->player.character_context = (i8)JumpBackFlipContext;
    ResetAnimPacket(&object->anim_packet, -1);
    object->player.context_animation = JumpBackFlipAction;
    object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
    if (object->player.context_timer <= 0.0f) {
        object->player.context_timer = 1.0f;
    }
    object->player.jump_press_held = 1;
    object->player.delayed_turn_timer = 0.0f;
    object->player.context_variant_flags &= ~APIOBJECT_JUMP_FALLING;
    object->player.airborne_input_timer = 0.0f;
    PlayJumpSfx(object, 2);
    return 1;
}

void BackFlipCode(GAMEOBJECT *object) {
    if (JumpBackFlipContext == -1 || object->player.character_context != JumpBackFlipContext) {
        return;
    }
    if (object->player.jump_press_held && (object->player.pad->buttons_held & GAMEPAD_JUMP) == 0) {
        object->player.jump_press_held = 0;
    }
    if (object->character_model->model_data_b[object->player.context_animation] != NULL &&
        CurrentAnim(&object->anim_packet) != object->player.context_animation) {
        return;
    }
    object->player.context_timer -= FRAMETIME;
    if (!(object->player.context_timer <= 0.0f)) {
        return;
    }
    object->player.character_context = CHARACTER_CONTEXT_NONE;
    if ((object->player.pad->buttons_held & GAMEPAD_JUMP) != 0 && !object->player.jump_press_held) {
        StartBackFlip(object);
    } else {
        object->velocity.x = 0.0f;
        object->velocity.z = 0.0f;
    }
}

i32 Slam_Start(GAMEOBJECT *object, f32 speed) {
    if (LEGOCONTEXT_JUMP != -1) {
        object->player.character_context = (i8)LEGOCONTEXT_JUMP;
        object->player.action_movement_state = JUMP_KIND_SLAM;
        object->player.context_animation = JumpSlamAction;
        object->player.context_timer = 0.0f;
        if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
            object->portal_flags |= APIOBJECT_MADE_NOISE;
        }
        object->velocity.y = speed;
        object->player.jump_sequence = 0;
        PlayJumpSfx(object, 4);
        NewRumble(object->player.pad->bound_pad, 0.5f, 0);
        object->player.context_variant_flags |= APIOBJECT_JUMP_ATTACK;
        return 1;
    }
    return 0;
}

f32 HIGHJUMPHEIGHT = 1.14f;
f32 JumpFailedLandChainTime = 0.0f;
i32 DoubleJump_AlwaysReachJump2Height = 0;
i32 DoubleJump_JediSlam = 0;
i32 (*Jump_PreventJumpFn)(GAMEOBJECT *) = NULL;
void (*Jump_EndOfLandContextFn)(GAMEOBJECT *) = NULL;
i32 (*Slam_GetDebrisFn)(GAMEOBJECT *, i32) = NULL;
i32 (*CanGlideFn)(GAMEOBJECT *) = NULL;
f32 SLAMJUMPSPEED = 3.0f;
f32 PUNCHCHARGAP = 0.6f;

void JumpCode(GAMEOBJECT *object, i32 jump_pressed, i32 jump_held, u32 animation_set, i32 action_pressed, i32 action_held, i32 hit_effect) {
    WORLDINFO *world;
    i32 player_flag;
    i32 flip_kind;
    i32 force_flip;
    if ((object->player.flags_e24 & APIOBJECT_NO_JUMP) != 0) {
        return;
    }
    force_flip = -1;
    world = WorldInfo_CurrentlyActive();

    player_flag = object->player_controlled;
    flip_kind = 0;
    if (player_flag != 0 || (object->portal_flags & APIOBJECT_ALWAYS_BACK_FLIP) != 0) {
        if (JumpBackFlipAction != -1 && object->character_model->model_data_b[JumpBackFlipAction] != NULL) {
            flip_kind = 1;
        } else if ((animation_set & 2) != 0 && -1 != LEGOACT_FLIP && object->character_model->model_data_b[LEGOACT_FLIP] != NULL) {
            flip_kind = 2;
        }
    }
    if (object->player.jump_reentry_timer > 0.0f) {
        object->player.jump_reentry_timer -= FRAMETIME;
    }
    if (object->player.jump_chain_timer > 0.0f) {
        object->player.jump_chain_timer -= FRAMETIME;
    }

    if (object->player.character_context != CHARACTER_CONTEXT_NONE &&
        (object->player.character_context == LEGOCONTEXT_LAND_JUMP || object->player.character_context == LEGOCONTEXT_LAND_JUMP2 ||
         object->player.character_context == LEGOCONTEXT_LAND_FLIP || object->player.character_context == LEGOCONTEXT_LAND_COMBOJUMP ||
         object->player.character_context == LEGOCONTEXT_LAND_LUNGE || object->player.character_context == LEGOCONTEXT_LAND_SLAM ||
         object->player.character_context == ZipUpLandCombatRollContext)) {
        if (object->player.character_context == LEGOCONTEXT_LAND_LUNGE &&
            (object->player.context_variant_flags & APIOBJECT_CONTEXT_EVENT_DONE) == 0) {
            const f32 frame = AnimListFrame(object->character_model, object->player.context_animation, 0);
            if (frame > 0.0f) {
                f32 *time = AnimPlaying(&object->anim_packet, object->player.context_animation, 1, 0);
                if (time != NULL && *time >= frame) {
                    if ((object->character_data->model_flags & CHARACTER_MODEL_JEDI) != 0) {
                        ComboHitFrame(object, 1);
                    } else {
                        Punch_Hit(object, object->player.force_target, PUNCHCHARGAP, PUNCHCHARGAP);
                    }
                }
            }
        } else if (object->player.character_context == ZipUpLandCombatRollContext) {
            const f32 frame = AnimStopFrame(object->character_model, object->player.context_animation);
            if (frame > 0.0f) {
                f32 *time = AnimPlaying(&object->anim_packet, object->player.context_animation, 1, 0);
                if (time != NULL && *time >= frame) {
                    object->player.context_phase = 1;
                }
            }
        }
        if (object->player.character_context == ZipUpLandCombatRollContext && object->player.context_phase == 1 &&
            object->player.landing_followup == 1) {
            goto jump_takeoff;
        }
        if (jump_pressed != 0 && (LEGOCONTEXT_LAND_LUNGE == -1 || object->player.character_context != LEGOCONTEXT_LAND_LUNGE) &&
            (LEGOCONTEXT_LAND_SLAM == -1 || object->player.character_context != LEGOCONTEXT_LAND_SLAM) &&
            (ZipUpLandCombatRollContext == -1 || object->player.character_context != ZipUpLandCombatRollContext)) {
            goto jump_takeoff;
        }
        if ((object->player_controlled || object->player.character_context != LEGOCONTEXT_LAND_JUMP ||
             object->player.context_animation == ACTION_NONE ||
             (object->player.context_animation != LEGOACT_FALLLAND && object->player.context_animation != LEGOACT_BACKPACKFALLLAND)) &&
            (LEGOCONTEXT_LAND_LUNGE == -1 || object->player.character_context != LEGOCONTEXT_LAND_LUNGE) &&
            (LEGOCONTEXT_LAND_SLAM == -1 || object->player.character_context != LEGOCONTEXT_LAND_SLAM) &&
            ((ZipUpLandCombatRollContext == -1 || object->player.character_context != ZipUpLandCombatRollContext) ||
             ((object->character_data->game_character->flags_094 & CHARACTER_OPTION_COMBAT_ROLL_CAN_GET_UP) != 0 &&
              !(object->player.context_phase == 1 && object->player.landing_followup == 0))) &&
            object->player.pad->input_magnitude > 0.0f && (object->player.flags_e24 & APIOBJECT_FALL_LANDING) == 0) {
            object->player.character_context = CHARACTER_CONTEXT_NONE;
            return;
        }
        if (object->player.character_context == ZipUpLandCombatRollContext) {
            if (0 != jump_pressed) {
                object->player.landing_followup = 1;
            } else if (action_pressed != 0 && LEGOACT_COMBATROLL_FIRE != -1 &&
                       object->character_model->model_data_b[LEGOACT_COMBATROLL_FIRE] != NULL) {
                object->player.landing_followup = 2;
            }
        }
        object->player.context_timer -= FRAMETIME;
        if (object->player.context_timer <= 0.0f) {
            if (Jump_EndOfLandContextFn != NULL) {
                Jump_EndOfLandContextFn(object);
            }
            if (object->player.character_context == ZipUpLandCombatRollContext) {
                if (object->player.landing_followup == 2) {
                    object->player.action_suppressed = 0;
                    object->facing_angle = object->movement_facing_angle = object->movement_angle =
                        GamePad_InputAngle(object, object->player.pad);
                    StartQuickShoot(object, LEGOACT_COMBATROLL_FIRE);
                    object->player.quick_shoot_timer = 0.1f;
                    return;
                }
                if (object->player.landing_followup == 1) {
                    goto jump_takeoff;
                }
                object->player.character_context = CHARACTER_CONTEXT_NONE;
                return;
            }
            if (LEGOCONTEXT_LAND_LUNGE != -1 && object->player.character_context == LEGOCONTEXT_LAND_LUNGE &&
                (object->player.context_variant_flags & APIOBJECT_CONTEXT_EVENT_DONE) == 0 &&
                (object->character_data->model_flags & CHARACTER_MODEL_JEDI) != 0) {
                ComboHitFrame(object, 1);
            }
            if ((object->player.character_context == LEGOCONTEXT_LAND_LUNGE || object->player.character_context == LEGOCONTEXT_LAND_SLAM) &&
                action_held != 0) {
                StartHold(object);
                return;
            }
            object->player.character_context = CHARACTER_CONTEXT_NONE;
        } else if (object->player.character_context == LEGOCONTEXT_LAND_SLAM) {
            i32 count = ParticlesPerSecond(25.0f, FRAMETIME);
            NUVEC start;
            NUVEC end;
            FindSlamOrigin(object, &start, &end);
            AddGameDebrisRot(world->game_debris_sys, hit_effect, &start, ParticlesPerSecond(20.0f, FRAMETIME), 0, 0);
            while (count > 0) {
                const f32 t = (f32)((f64)qrand() * (f64)(1.0f / 65535.0f));
                NUVEC position;
                position.x = (end.x - start.x) * t + start.x;
                position.y = (end.y - start.y) * t + start.y;
                position.z = (end.z - start.z) * t + start.z;
                AddGameDebrisRot(world->game_debris_sys, hit_effect, &position, 1, 0, 0);
                --count;
            }
        }
    } else {
        if (LEGOCONTEXT_JUMP != -1 && object->player.character_context == LEGOCONTEXT_JUMP) {
            u32 variant_flags = object->player.context_variant_flags;
            f32 vertical_speed;
            i32 restart_jump;
            if ((variant_flags & 0x1000) != 0) {
                object->player.flags_e24 |= APIOBJECT_BOLTS_PASS;
            }
            if (object->player.jump_press_held && jump_held == 0) {
                object->player.jump_press_held = 0;
            }

            vertical_speed = object->velocity.y;
            if (vertical_speed < 0.0f) {
                object->player.airborne_collision_target = NULL;
            }
            if (object->player.action_movement_state == 5 && object->player.jump_variant_state == 2 &&
                object->player.jump_variant_timer > 0.0f) {
                object->player.jump_variant_timer -= FRAMETIME;
                if (object->player.jump_variant_timer <= 0.0f) {
                    object->player.jump_variant_state = 3;
                }
            }
            object->player.context_timer += FRAMETIME;
            if (object->player.action_movement_state == JUMP_KIND_COMBAT_ROLL && (variant_flags & APIOBJECT_JUMP_FALLING) == 0 &&
                object->character_model->model_data_b[object->player.context_animation] != NULL &&
                object->player.context_timer >= object->player.context_duration && LEGOACT_COMBATROLL_FALL != -1 &&
                object->character_model->model_data_b[LEGOACT_COMBATROLL_FALL] != NULL) {
                variant_flags |= APIOBJECT_JUMP_FALLING;
                object->player.context_variant_flags = variant_flags;
            }
            if ((object->player.action_movement_state == JUMP_KIND_COMBAT_ROLL || object->player.action_movement_state == JUMP_KIND_COMBO ||
                 object->player.action_movement_state == 0) &&
                object->player.context_timer >= 2.0f && object->position.y >= object->start_position.y && object->ground_flags == 0) {
                object->player.character_context = CHARACTER_CONTEXT_NONE;
                object->player.jump_reentry_timer = 0.0f;
                object->player.fall_animation_timer = 0.2f;
                return;
            }

            if ((object->player.action_movement_state == 5 &&
                 (0 != ((object->ground_flags & GROUND_CONTACT)) ||
                  (player_flag == 0 && object->contact_count != 0 && object->player.jump_variant_state == 3))) ||
                (object->player.action_movement_state != 5 && object->ground_flags != 0 && object->player.context_timer >= 0.1f) ||
                ((object->player.action_movement_state == JUMP_KIND_SLAM || object->player.action_movement_state == JUMP_KIND_LUNGE) &&
                 object->player.context_timer >= 2.5f)) {
                restart_jump = 0;
                if (player_flag != 0) {
                    object->portal_flags |= APIOBJECT_MADE_NOISE;
                }
                if (jump_held != 0 && !object->player.jump_press_held && object->player.action_movement_state != JUMP_KIND_LUNGE &&
                    object->player.action_movement_state != JUMP_KIND_SLAM && object->player.action_movement_state != 5 &&
                    object->player.action_movement_state != JUMP_KIND_COMBAT_ROLL) {
                    if ((object->player.action_movement_state == JUMP_KIND_FLIP && object->player.pad->input_magnitude > 0.0f &&
                         (0x200000 & object->player.flags_e20) != 0 &&
                         abs(RotDiff(object->movement_facing_angle, object->player.current_input_angle)) > 0x6aaa) ||
                        (object->player.action_movement_state == JUMP_KIND_COMBO && object->player.pad->input_magnitude > 0.0f &&
                         (0x200000 & object->player.flags_e20) != 0 &&
                         abs(RotDiff(object->movement_facing_angle, object->player.current_input_angle)) < 0x1555)) {
                        force_flip = 1;
                    }
                    restart_jump = 1;
                }
                {
                    i32 land_sfx = 0;
                    if (object->player.action_movement_state == JUMP_KIND_LUNGE) {
                        if (!(LEGOCONTEXT_LAND_LUNGE != -1 && LEGOACT_LUNGELAND != -1 &&
                              object->character_model->model_data_b[LEGOACT_LUNGELAND] != NULL)) {
                            if ((object->character_data->model_flags & CHARACTER_MODEL_JEDI) == 0) {
                                Punch_Hit(object, object->player.force_target, PUNCHCHARGAP, PUNCHCHARGAP);
                            }
                            object->player.character_context = CHARACTER_CONTEXT_NONE;
                            object->player.jump_reentry_timer = 0.2f;
                            if (object->player.action_movement_state == 5) {
                                object->player.jump_chain_timer = JumpFailedLandChainTime;
                            }
                        } else {
                            NewRumble(object->player.pad->bound_pad, 0.6f, 0);
                            object->player.character_context = LEGOCONTEXT_LAND_LUNGE;
                            object->player.context_animation = LEGOACT_LUNGELAND;
                            object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                            object->player.context_variant_flags = object->player.context_variant_flags & (~APIOBJECT_CONTEXT_EVENT_DONE);
                            object->player.jump_reentry_timer = 0.0f;
                            if (!restart_jump) {
                                ResetAnimPacket(&object->anim_packet, -1);
                            }
                            land_sfx = 1;
                            if ((object->character_data->model_flags & CHARACTER_MODEL_JEDI) == 0 &&
                                AnimListFrame(object->character_model, object->player.context_animation, 0) == 0.0f) {
                                Punch_Hit(object, object->player.force_target, PUNCHCHARGAP, PUNCHCHARGAP);
                            }
                        }
                    } else if (object->player.action_movement_state == JUMP_KIND_SLAM && LEGOCONTEXT_LAND_SLAM != -1 &&
                               LEGOACT_SLAMLAND != -1 && object->character_model->model_data_b[LEGOACT_SLAMLAND] != NULL) {
                        f32 duration;
                        GameCam_Judder(GameCam, 0.5f, 0, &object->collision_position);
                        NewRumble(object->player.pad->bound_pad, 0.75f, 0);
                        object->player.slam_effect = hit_effect;
                        if (Slam_GetDebrisFn != NULL) {
                            object->player.slam_effect = Slam_GetDebrisFn(object, hit_effect);
                        }
                        object->player.character_context = LEGOCONTEXT_LAND_SLAM;
                        object->player.context_animation = LEGOACT_SLAMLAND;
                        duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                        object->player.context_timer = duration;
                        if (duration <= 0.0f) {
                            object->player.context_timer = 0.75f;
                        }
                        object->player.jump_reentry_timer = 0.0f;
                        if (!restart_jump) {
                            ResetAnimPacket(&object->anim_packet, -1);
                            ResetMiniAnimPacket(&object->player.mini_anim_packet, -1);
                        }
                        land_sfx = 2;
                    } else if (object->player.action_movement_state == JUMP_KIND_COMBO && LEGOCONTEXT_LAND_COMBOJUMP != -1 &&
                               BigJumpLandPreferred != -1 && object->character_model->model_data_b[BigJumpLandPreferred] != NULL) {
                        if ((object->player.context_variant_flags & APIOBJECT_JUMP_FLIP) == 0) {
                            object->movement_angle += 0x8000;
                            object->facing_angle += 0x8000;
                            object->movement_facing_angle += 0x8000;
                            if (!restart_jump) {
                                ResetAnimPacket(&object->anim_packet, -1);
                            }
                        }
                        object->player.jump_reentry_timer = 0.0f;
                        if (object->player.pad->input_magnitude == 0.0f) {
                            object->player.character_context = LEGOCONTEXT_LAND_COMBOJUMP;
                            if ((object->player.context_variant_flags & APIOBJECT_JUMP_FLIP) != 0 && -1 != LEGOACT_FLIPLAND &&
                                object->character_model->model_data_b[LEGOACT_FLIPLAND] != NULL) {
                                object->player.context_animation = LEGOACT_FLIPLAND;
                            } else {
                                object->player.context_animation = BigJumpLandPreferred;
                            }
                            object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                        } else {
                            object->player.character_context = CHARACTER_CONTEXT_NONE;
                        }
                    } else if (object->player.action_movement_state == JUMP_KIND_FLIP && LEGOCONTEXT_LAND_FLIP != -1 &&
                               LEGOACT_FLIPLAND != -1 && object->character_model->model_data_b[LEGOACT_FLIPLAND] != NULL) {
                        object->player.jump_reentry_timer = 0.0f;
                        if (object->player.pad->input_magnitude == 0.0f) {
                            object->player.character_context = LEGOCONTEXT_LAND_FLIP;
                            object->player.context_animation = LEGOACT_FLIPLAND;
                            object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                            if (!restart_jump) {
                                ResetAnimPacket(&object->anim_packet, -1);
                            }
                        } else {
                            object->player.character_context = CHARACTER_CONTEXT_NONE;
                        }
                    } else if (object->player.action_movement_state == JUMP_KIND_COMBAT_ROLL && ZipUpLandCombatRollContext != -1 &&
                               object->character_model->model_data_b[LEGOACT_COMBATROLL_LAND] != NULL) {
                        NewRumble(object->player.pad->bound_pad, 0.4f, 0);
                        object->player.character_context = ZipUpLandCombatRollContext;
                        object->player.context_phase = 0;
                        object->player.context_animation = LEGOACT_COMBATROLL_LAND;
                        object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                        object->player.context_variant_flags &= ~APIOBJECT_CONTEXT_EVENT_DONE;
                        object->player.jump_reentry_timer = 0.0f;
                        if (!restart_jump) {
                            ResetAnimPacket(&object->anim_packet, -1);
                        }
                        land_sfx = 4;
                        object->player.landing_followup = 0;
                        if (jump_held != 0 && !object->player.jump_press_held) {
                            object->player.landing_followup = 1;
                        } else if (action_held != 0 && -1 != LEGOACT_COMBATROLL_FIRE &&
                                   object->character_model->model_data_b[LEGOACT_COMBATROLL_FIRE] != NULL) {
                            object->player.landing_followup = 2;
                        }
                    } else {
                        if (object->player.action_movement_state == 0 && object->player.jump_sequence > 1 && LEGOCONTEXT_LAND_JUMP2 != -1 &&
                            ((!((object->player.context_variant_flags >> 14) & 1) && BigJumpLandSecondary != -1 &&
                              object->character_model->model_data_b[BigJumpLandSecondary] != NULL) ||
                             (((object->player.context_variant_flags >> 14) & 1) &&
                              ((BigJumpLandSecondary != -1 && object->character_model->model_data_b[BigJumpLandSecondary] != NULL) ||
                               (LEGOACT_LAND3 != -1 && object->character_model->model_data_b[LEGOACT_LAND3] != NULL))))) {
                            object->player.jump_reentry_timer = 0.0f;
                            if (object->player.pad->input_magnitude == 0.0f) {
                                if (object->player.fall_animation_timer >= 0.2f) {
                                    StartFallLand(object, -1);
                                } else {
                                    object->player.character_context = LEGOCONTEXT_LAND_JUMP2;
                                    if (((object->player.context_variant_flags >> 14) & 1) && LEGOACT_LAND3 != -1 &&
                                        object->character_model->model_data_b[LEGOACT_LAND3] != NULL) {
                                        object->player.context_animation = LEGOACT_LAND3;
                                    } else if (UsingExtraActionsFn != NULL && UsingExtraActionsFn(object) && LEGOACT_EXTRA_LAND2 != -1 &&
                                               object->character_model->model_data_b[LEGOACT_EXTRA_LAND2] != NULL) {
                                        object->player.context_animation = LEGOACT_EXTRA_LAND2;
                                    } else {
                                        object->player.context_animation = BigJumpLandSecondary;
                                    }
                                    object->player.context_timer =
                                        AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                                    if (!restart_jump) {
                                        ResetAnimPacket(&object->anim_packet, -1);
                                    }
                                }
                            } else {
                                object->player.character_context = CHARACTER_CONTEXT_NONE;
                            }
                        } else if ((object->player.action_movement_state == 0 || object->player.action_movement_state == JUMP_KIND_ZIPUP ||
                                    object->player.action_movement_state == 7 ||
                                    object->player.action_movement_state == JUMP_KIND_PUSH_OFF) &&
                                   -1 != LEGOCONTEXT_LAND_JUMP && BigJumpLandFallback != -1 &&
                                   object->character_model->model_data_b[BigJumpLandFallback] != NULL &&
                                   object->player.pad->input_magnitude == 0.0f) {
                            if (object->player.fall_animation_timer >= 0.2f) {
                                StartFallLand(object, -1);
                            } else {
                                object->player.character_context = LEGOCONTEXT_LAND_JUMP;
                                if (UsingExtraActionsFn != NULL && UsingExtraActionsFn(object) && LEGOACT_EXTRA_LAND != -1 &&
                                    object->character_model->model_data_b[LEGOACT_EXTRA_LAND] != NULL) {
                                    object->player.context_animation = LEGOACT_EXTRA_LAND;
                                } else {
                                    object->player.context_animation = BigJumpLandFallback;
                                }
                                if (CanMagnetClimbFn != NULL && CanMagnetClimbFn(object) && LEGOACT_MAGNET_JUMP != -1 &&
                                    object->character_model->model_data_b[LEGOACT_MAGNET_JUMP] != NULL) {
                                    object->player.context_animation = LEGOACT_MAGNET_JUMP;
                                }
                                object->player.context_timer = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                                if (object->player.jump_sequence > 1) {
                                    object->player.jump_reentry_timer = 0.0f;
                                } else {
                                    object->player.jump_reentry_timer = 0.2f;
                                }
                                if (!restart_jump) {
                                    ResetAnimPacket(&object->anim_packet, -1);
                                }
                            }
                        } else {
                            object->player.character_context = CHARACTER_CONTEXT_NONE;
                            object->player.jump_reentry_timer = 0.2f;
                            if (object->player.action_movement_state == 5) {
                                object->player.jump_chain_timer = JumpFailedLandChainTime;
                            }
                        }
                    }
                    PlayLandSfx(object, land_sfx, 0);
                }
                if (restart_jump) {
                    UpdateLastSafePosition(object);
                    goto jump_takeoff;
                }
                return;
            } else {
                PLAYERCHARACTERCONFIG *game_character;
                i32 can_start_second_jump;
                if (action_pressed != 0 && object->velocity.y > -1.25f &&
                    (object->character_data->game_character->hover_fall_mode != 0 ||
                     (object->character_data->model_flags & CHARACTER_MODEL_JEDI) != 0) &&
                    object->player.action_movement_state == 0 && (object->player.context_variant_flags & APIOBJECT_JUMP_FALLING) == 0 &&
                    object->player.jump_sequence < 2 && LEGOACT_LUNGE != -1 &&
                    object->character_model->model_data_b[LEGOACT_LUNGE] != NULL) {
                    object->player.force_target = NULL;
                    object->player.blowup_target = NULL;
                    StartLunge(object, 0.0f, object->bounds_half_height);
                    return;
                }
                game_character = object->character_data->game_character;
                if (DoubleJump_JediSlam != 0 && (animation_set & 0x10) != 0 && action_pressed != 0 && object->velocity.y > -1.25f &&
                    (object->player.context_variant_flags & APIOBJECT_JUMP_FALLING) == 0 &&
                    ((object->player.action_movement_state == 0 &&
                      (object->player.jump_sequence == 2 || game_character->single_jump_slam)) ||
                     object->player.action_movement_state == JUMP_KIND_FLIP || object->player.action_movement_state == JUMP_KIND_COMBO) &&
                    JumpSlamAction != -1 && object->character_model->model_data_b[JumpSlamAction] != NULL) {
                    if (Slam_Start(object, SLAMJUMPSPEED) != 0) {
                        PlaySabreSfx(NULL, object, NULL, 0);
                        if (object->player.action_movement_state == JUMP_KIND_FLIP ||
                            object->player.action_movement_state == JUMP_KIND_COMBO) {
                            ResetAnimPacket(&object->anim_packet, -1);
                            if (object->player.action_movement_state == JUMP_KIND_COMBO &&
                                (object->player.context_variant_flags & APIOBJECT_JUMP_FLIP) == 0) {
                                object->movement_angle += 0x8000;
                                object->facing_angle += 0x8000;
                                object->movement_facing_angle += 0x8000;
                            }
                        }
                        return;
                    }
                }
                can_start_second_jump = jump_pressed != 0 && (animation_set & 8) != 0 && object->player.action_movement_state == 0 &&
                                        object->player.jump_sequence < 2 && object->velocity.y > -1.25f;
                if (can_start_second_jump) {
                    if (LEGOCONTEXT_DOOMED != -1 && object->player.character_context == LEGOCONTEXT_DOOMED) {
                        return;
                    }
                    game_character = object->character_data->game_character;
                    if (game_character->double_jump_hover) {
                        object->player.jump_variant_timer = 0.0f;
                        object->player.character_context = CHARACTER_CONTEXT_NONE;
                        object->player.jump_variant_state = 1;
                        FastWeaponOut(object, 1);
                        return;
                    }
                    if ((animation_set & 0x110) == 0 &&
                        (game_character->flags_090 & (CHARACTER_RUNTIME_HIGH_JUMP | CHARACTER_RUNTIME_COMBAT_ROLL)) == 0) {
                        return;
                    }
                    if ((animation_set & 0x100) != 0) {
                        MakeJumpReachHeight(object, HIGHJUMPHEIGHT, 1);
                    } else if (0 != ((animation_set & 0x200))) {
                        MakeJumpReachHeight(object, game_character->jump_height, 0);
                    } else if (DoubleJump_AlwaysReachJump2Height != 0 || object->velocity.y > 0.0f) {
                        MakeJumpReachHeight(object, game_character->second_jump_height, 0);
                    } else {
                        object->velocity.y = 0.0f;
                    }
                    if (CanGlideFn != NULL && CanGlideFn(object) && Glide_Start(object)) {
                        return;
                    }
                    object->player.jump_sequence++;
                    object->player.context_variant_flags |= APIOBJECT_JUMP_DOUBLE;
                    if ((animation_set & 0x110) == 0 &&
                        0 == ((object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_HIGH_JUMP))) {
                        if ((object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_COMBAT_ROLL) != 0) {
                            object->player.action_movement_state = JUMP_KIND_COMBAT_ROLL;
                            object->player.context_animation = LEGOACT_COMBATROLL_JUMP;
                            object->player.context_variant_flags &= ~APIOBJECT_JUMP_FALLING;
                            object->player.context_duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                        }
                    } else {
                        i16 action;
                        object->player.action_movement_state = 0;
                        if (LEGOACT_JUMP3 != -1 && object->character_model->model_data_b[LEGOACT_JUMP3] != NULL) {
                            action = LEGOACT_JUMP3;
                        } else if (UsingExtraActionsFn != NULL && UsingExtraActionsFn(object) && LEGOACT_EXTRA_JUMP2 != -1 &&
                                   object->character_model->model_data_b[LEGOACT_EXTRA_JUMP2] != NULL) {
                            action = LEGOACT_EXTRA_JUMP2;
                        } else if (LEGOACT_JUMP2 != -1 && object->character_model->model_data_b[LEGOACT_JUMP2] != NULL) {
                            action = LEGOACT_JUMP2;
                        } else {
                            action = LEGOACT_JUMP;
                        }
                        object->player.context_animation = action;
                    }
                    object->player.context_timer = 0.0f;
                    object->player.jump_press_held = 1;
                    PlayJumpSfx(object, 1);
                    if ((animation_set & 0x10) == 0) {
                        object->player.context_variant_flags |= 0x1000;
                    }
                    return;
                }
                return;
            }
        } else {
            if ((animation_set & 0x80) == 0 && LEGOCONTEXT_JUMP != -1 && object->fall_acceleration_timer <= 0.0f &&
                (jump_pressed != 0 || ((object->portal_flags & APIOBJECT_ALWAYS_BACK_FLIP) != 0 && flip_kind != 0)) &&
                (object->ground_flags != 0 || object->player.ground_contact_grace_timer > 0.0f) &&
                (CInfo[object->player.character_context].flags & 0x1000) != 0 &&
                ((animation_set & 4) == 0 ||
                 (!(object->player.jump_chain_timer > 0.0f) && (object->is_underwater == 0 || object->player.communicate_blend == 0.0f)))) {
            jump_takeoff:;
                if (Jump_PreventJumpFn != NULL && Jump_PreventJumpFn(object)) {
                    return;
                }
                if (LEGOCONTEXT_WEAPONOUT != -1 && object->player.character_context == LEGOCONTEXT_WEAPONOUT) {
                    FastWeaponOut(object, 0);
                } else if (LEGOCONTEXT_WEAPONIN != -1 && object->player.character_context == LEGOCONTEXT_WEAPONIN) {
                    FastWeaponIn(object, 0);
                }
                if (object->ground_flags != 0) {
                    object->flags_ef4 |= 0x20000000;
                }
                if (object->player.jump_reentry_timer <= 0.0f) {
                    object->player.jump_sequence = 0;
                }
                if (flip_kind == 0 || (!(object->player.delayed_turn_timer > 0.0f) && force_flip != 1 &&
                                       (object->portal_flags & APIOBJECT_ALWAYS_BACK_FLIP) == 0)) {
                    if ((animation_set & 4) != 0) {
                        object->player.action_movement_state = 5;
                    } else {
                        object->player.action_movement_state = 0;
                    }
                    if (UsingExtraActionsFn != NULL && UsingExtraActionsFn(object) && LEGOACT_EXTRA_JUMP != -1 &&
                        object->character_model->model_data_b[LEGOACT_EXTRA_JUMP] != NULL) {
                        object->player.context_animation = LEGOACT_EXTRA_JUMP;
                    } else {
                        object->player.context_animation = LEGOACT_JUMP;
                    }
                    if (CanMagnetClimbFn != NULL && CanMagnetClimbFn(object) && LEGOACT_MAGNET_JUMP != -1 &&
                        object->character_model->model_data_b[LEGOACT_MAGNET_JUMP] != NULL) {
                        object->player.context_animation = LEGOACT_MAGNET_JUMP;
                    }
                    object->player.jump_start_height = object->collision_min.y;
                    if ((animation_set & 1) == 0) {
                        object->player.jump_sequence = 0;
                    }
                    object->player.jump_sequence++;
                    if (object->player.jump_sequence > 1) {
                        if (UsingExtraActionsFn != NULL && UsingExtraActionsFn(object) && LEGOACT_EXTRA_JUMP2 != -1 &&
                            object->character_model->model_data_b[LEGOACT_EXTRA_JUMP2] != NULL) {
                            object->player.context_animation = LEGOACT_EXTRA_JUMP2;
                        } else if (LEGOACT_JUMP2 != -1 && object->character_model->model_data_b[LEGOACT_JUMP2] != NULL) {
                            object->player.context_animation = LEGOACT_JUMP2;
                        } else {
                            object->player.context_animation = LEGOACT_JUMP;
                        }
                        object->velocity.y = object->character_data->game_character->second_jump_speed;
                        ResetAnimPacket(&object->anim_packet, object->player.context_animation);
                        object->player.context_variant_flags &= ~APIOBJECT_JUMP_DOUBLE;
                        if ((animation_set & 0x100) != 0) {
                            MakeJumpReachHeight(object, HIGHJUMPHEIGHT, 1);
                        }
                    } else {
                        if ((animation_set & 0x40) != 0 &&
                            (object->player.context_animation == ACTION_NONE ||
                             object->character_model->model_data_b[object->player.context_animation] == NULL)) {
                            object->player.context_animation = LEGOACT_FALL;
                        }
                        object->velocity.y = object->character_data->game_character->jump_speed;
                        if (5 != object->player.action_movement_state) {
                            ResetAnimPacket(&object->anim_packet, object->player.context_animation);
                        }
                        if ((animation_set & 0x101) == 0x100) {
                            MakeJumpReachHeight(object, HIGHJUMPHEIGHT, 1);
                        }
                    }
                } else {
                    if (1 == flip_kind && StartBackFlip(object)) {
                        return;
                    }
                    object->player.action_movement_state = JUMP_KIND_FLIP;
                    object->player.context_animation = LEGOACT_FLIP;
                    ResetAnimPacket(&object->anim_packet, object->player.context_animation);
                    object->velocity.y = object->character_data->game_character->second_jump_speed;
                }
                object->player.character_context = LEGOCONTEXT_JUMP;
                object->player.context_timer = 0.0f;
                object->player.context_variant_flags &= ~(APIOBJECT_JUMP_ATTACK | 0x1000u);
                if (object->player.action_movement_state == JUMP_KIND_FLIP && LEGOACT_FLIP != -1 &&
                    object->character_model->model_data_b[LEGOACT_FLIP] != NULL) {
                    object->player.context_animation = LEGOACT_FLIP;
                }
                object->player.jump_press_held = 1;
                object->ground_flags = 0;
                object->terrain_contact_mask = 0;
                object->player.delayed_turn_timer = 0.0f;
                if ((animation_set & 4) != 0) {
                    object->player.jump_variant_timer = object->character_data->game_character->jump_hold_duration;
                    if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
                        object->player.jump_variant_timer = object->player.jump_variant_timer * 1.5f;
                    }
                    object->player.jump_variant_state = 1;
                }
                object->player.airborne_input_timer = 0.0f;
                object->player.airborne_collision_target = NULL;
                object->player.context_variant_flags &= ~APIOBJECT_JUMP_FALLING;
                PlayJumpSfx(object, object->player.jump_sequence > 1);
                if (object->ground_layer == 1 && object->collision_min.y < object->water_height) {
                    AddWaterSplash(object, &object->collision_position);
                }
                return;
            }
        }
    }
}

i32 (*BigJump_LandActionFn)(GAMEOBJECT *) = BigJump_LandAction_Default;
void (*BigJump_EndOfLandFn)(GAMEOBJECT *) = 0;

void BigJumpCode(GAMEOBJECT *object) {
    WORLDINFO *world;
    f32 fraction;
    f32 height;
    NUVEC origin;
    i32 angle;
    if (LEGOCONTEXT_BIGJUMP == -1 || object->player.character_context != LEGOCONTEXT_BIGJUMP) {
        return;
    }
    object->respawn_timer = 0.0f;
    if (object->player.big_jump_animation != 0 && object->contact_count != 0) {
        object->player.character_context = CHARACTER_CONTEXT_NONE;
        return;
    }
    if (object->player.context_phase == 2) {
        object->player.context_timer += FRAMETIME;
        if (object->player.context_timer >= object->player.context_duration) {
            object->player.character_context = CHARACTER_CONTEXT_NONE;
            if (BigJump_EndOfLandFn != NULL) {
                BigJump_EndOfLandFn(object);
            }
        }
    } else if (object->player.context_phase == 1) {
        object->player.context_timer += FRAMETIME;
        if (object->player.context_timer >= object->player.context_duration) {
            if (LEGOACT_FALL != -1 && object->player.context_animation == LEGOACT_FALL) {
                object->player.character_context = CHARACTER_CONTEXT_NONE;
            } else {
                world = WorldInfo_CurrentlyActive();
                if (LEGOACT_COMBOJUMP != -1 && object->player.context_animation == LEGOACT_COMBOJUMP) {
                    object->facing_angle += 0x8000;
                    object->movement_facing_angle += 0x8000;
                    object->movement_angle += 0x8000;
                    ResetAnimPacket(&object->anim_packet, -1);
                }
                if ((object->player.context_variant_flags & 0x100) != 0 && object->ground_flags == 0) {
                    height = GameShadow(NULL, &object->player.launch_origin, 5.0f, -1);
                    if (height != 2000000.0f && object->player.launch_origin.y - height >= 0.1f) {
                        StartEndOfJump(object);
                        return;
                    }
                }
                ResetAnimPacket(&object->anim_packet, -1);
                object->player.context_phase = 2;
                object->player.context_animation = (i16)BigJump_LandActionFn(object);
                object->player.context_duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 1);
                if (object->player.context_duration == 0.0f) {
                    object->player.context_duration = 1.0f;
                }
                object->player.context_timer = 0.0f;
                if ((object->portal_flags & APIOBJECT_BOSS) != 0 || (object->flags_ef0 & 0x2000) != 0) {
                    GameCam_Judder(GameCam, -0.3f, 0, &object->collision_position);
                    PlayLandSfx(object, 3, 0);
                    NewRumbleAllPlayers(0.6f, 0.0f, 0, 0);
                } else if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                    GameCam_Judder(GameCam, -0.2f, 0, &object->collision_position);
                    PlayLandSfx(object, 3, 0);
                } else {
                    PlayLandSfx(object, 0, 0);
                }
                object->player.external_force = object->position;
                object->velocity.x = object->velocity.y = object->velocity.z = 0.0f;
                if ((object->flags_ef0 & 0x2000) != 0) {
                    FindSlamOrigin(object, &origin, NULL);
                    AddExplosion(&origin, 2.0f, 0.4f, object, object->player.slam_effect,
                                 EXPLOSION_HITS_CHARACTERS | EXPLOSION_KNOCKBACK | EXPLOSION_AS_BOLT);
                }
                AISysGetCharacterPathPos(world->ai_sys, (APIOBJECT *)object, &object->ai_packet, 0xff, 1);
            }
        } else {
            fraction = object->player.context_timer / object->player.context_duration;
            object->position.x =
                object->player.external_force.x + (object->player.launch_origin.x - object->player.external_force.x) * fraction;
            object->position.y =
                object->player.external_force.y + (object->player.launch_origin.y - object->player.external_force.y) * fraction;
            object->position.z =
                object->player.external_force.z + (object->player.launch_origin.z - object->player.external_force.z) * fraction;
            angle = (i32)(fraction * 32768.0);
            object->position.y += NuTrigTable[(angle >> 1) & 0x7fff] * object->character_data->game_character->second_jump_height * 2.0f *
                                  object->big_jump_height;
            NuVecSub(&object->velocity, &object->position, &object->start_position);
            NuVecScale(&object->velocity, &object->velocity, 1.0f / FRAMETIME);
        }
    }
    if (object->player.character_context != CHARACTER_CONTEXT_NONE) {
        object->ai_packet.flags |= AIPACKET_KEEP_PATH_POS;
    }
}

extern "C" void fun_005644b0() {
}

FADETYPE_VALUE Fade::GetFadeType() const {
    return FADE_TYPE_SCREEN;
}

FADETYPE_VALUE FadeWipe::GetFadeType() const {
    return FADE_TYPE_WIPE;
}

FADETYPE_VALUE FadeStillWipe::GetFadeType() const {
    return FADE_TYPE_STILL_WIPE;
}

FADETYPE_VALUE FadeStill::GetFadeType() const {
    return FADE_TYPE_STILL;
}
