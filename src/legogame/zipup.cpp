#include <new>
#include "gameapi/edptl.h"
#include "gameapi/edtools/edfile.h"
#include "globals.h"
#include "legoapi/actions/movement/climbing.h"
#include "legoapi/actions/movement/jumping.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/animation_ids.h"
#include "legoapi/characters/motion/animlist.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/config/cheat.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmos/door/zipups.h"
#include "legoapi/gizmos/transport/grapples.h"
#include "legoapi/items/base/animpacket.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/menus/core/hint.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/supportall.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/props/objects/zipup.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/light/shadow.h"
#include "legoapi/world/area.h"
#include "legoapi/world/level.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "legogame/batman_gameai.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nu3d/nutex.h"
#include "nu2api/nucore/NuMotionAccumFilter.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nuang.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "legoapi/ai/game/creature.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void ZipupNuError(void) {
}

static f32 ZipUpRiderHeight = 0.5f;
static f32 ZipUpRiderOffsetScale = 0.9f;
static f32 ZipUpSwingDuration = 1.5f;
char *ZipUpTypeNamePtr = "ZipUp";
u32 ZipUpRopeCheatColour = 0xff103f10;
static f32 ZipUpSwingOffsetHeight = 0.251503f;
static NUVEC ZipUpHookOffset = {0.0f, -0.1143f, -0.0859f};
i32 zipup_gizmotype_id = -1;
f32 ZipUpRopeHalfWidth = 0.01f;
f32 ZipUpMarkerOffsetZ = 0.9229f;
f32 ZipUpMarkerOffsetY = 0.84f;
static f32 ZipUpSwingOffsetLength = 1.9236159f;

typedef struct zipup_progress_s { // size 0x8
    u32 active_mask[1];           // 0x0
    u32 visible_mask[1];          // 0x4
} ZIPUP_PROGRESS;

static f32 ZipUpFabs(f32 value);

static i16 ZipUpArcSine(f32 sin) {
    f32 abs;
    f32 sqrt;
    f32 reduced;
    f32 upper_sign;
    f32 sign;
    f32 base;

    abs = ZipUpFabs(sin);
    sqrt = NuFsqrt(1.0f - sin * sin);

    reduced = MIN(sqrt, abs);

    upper_sign = MAX(MIN((abs - 0.70710677f) * 3.40282e+38f, 1.0f), -1.0f);

    sign = MIN(sin * 3.40282e+38f, 1.0f);
    sign = MAX(sign, -1.0f);

    base = upper_sign * sign + sign;

    return (NEG_3_OVER_40 * POW2(upper_sign * sign * reduced) * POW3(upper_sign * sign * reduced) +
            (base * 0.785398f + (-1.0f * (upper_sign * sign * reduced)) +
             NEG_1_OVER_6 * (upper_sign * sign * reduced) * POW2(upper_sign * sign * reduced)) +
            NEG_5_OVER_112 * POW3(upper_sign * sign * reduced) * POW4(upper_sign * sign * reduced) +
            NEG_35_OVER_1152 * POW4(upper_sign * sign * reduced) * POW5(upper_sign * sign * reduced)) *
           10430.4f;
}

static i16 ZipupACos(f32 cos) {
    return 0x4000 - ZipUpArcSine(cos);
}

// The rope draw inlines these numtx rotations (other units call the
// exported versions), so this unit carries local copies of their bodies.
static void ZipupVuVecCopy(NUVEC4 *destination, const NUVEC4 *source) {
    destination->x = source->x;
    destination->y = source->y;
    destination->z = source->z;
    destination->w = source->w;
}

static void RopeMtxSetRotationZ(NUMTX *m, NUANG a) {
    f32 cosz = NU_COS_LUT(a);
    f32 sinz = NU_SIN_LUT(a);

    m->m00 = cosz;
    m->m01 = sinz;
    m->m02 = 0.0f;
    m->m03 = 0.0f;
    m->m10 = -sinz;
    m->m11 = cosz;
    m->m12 = 0.0f;
    m->m13 = 0.0f;
    ZipupVuVecCopy(&m->rows[2], &ANI3_EVAL_IDENTITY_MATRIX.rows[2]);
    ZipupVuVecCopy(&m->rows[3], &ANI3_EVAL_IDENTITY_MATRIX.rows[3]);
}

static void RopeMtxRotateX(NUMTX *m, NUANG a) {
    f32 cosx;
    f32 sinx;
    f32 m01;
    f32 m11;
    f32 m21;
    f32 m31;

    cosx = NU_COS_LUT(a);
    sinx = NU_SIN_LUT(a);
    m01 = m->m01;
    m11 = m->m11;
    m21 = m->m21;
    m31 = m->m31;

    m->m01 = (m01 * cosx) - (m->m02 * sinx);
    m->m02 = (m01 * sinx) + (m->m02 * cosx);
    m->m11 = (m11 * cosx) - (m->m12 * sinx);
    m->m12 = (m11 * sinx) + (m->m12 * cosx);
    m->m21 = (m21 * cosx) - (m->m22 * sinx);
    m->m22 = (m21 * sinx) + (m->m22 * cosx);
    m->m31 = (m31 * cosx) - (m->m32 * sinx);
    m->m32 = (m31 * sinx) + (m->m32 * cosx);
}

static void RopeMtxRotateY(NUMTX *m, NUANG a) {
    f32 cosx;
    f32 sinx;
    f32 m00;
    f32 m10;
    f32 m20;
    f32 m30;

    cosx = NU_COS_LUT(a);
    sinx = NU_SIN_LUT(a);
    m00 = m->m00;
    m10 = m->m10;
    m20 = m->m20;
    m30 = m->m30;

    m->m00 = m00 * cosx + m->m02 * sinx;
    m->m02 = m->m02 * cosx - m00 * sinx;
    m->m10 = m10 * cosx + m->m12 * sinx;
    m->m12 = m->m12 * cosx - m10 * sinx;
    m->m20 = m20 * cosx + m->m22 * sinx;
    m->m22 = m->m22 * cosx - m20 * sinx;
    m->m30 = m30 * cosx + m->m32 * sinx;
    m->m32 = m->m32 * cosx - m30 * sinx;
}

static void RopeMtxRotateZ(NUMTX *m, NUANG a) {
    f32 cosx;
    f32 sinx;
    f32 m00;
    f32 m10;
    f32 m20;
    f32 m30;

    cosx = NU_COS_LUT(a);
    sinx = NU_SIN_LUT(a);
    m00 = m->m00;
    m10 = m->m10;
    m20 = m->m20;
    m30 = m->m30;

    m->m00 = (m00 * cosx) - (m->m01 * sinx);
    m->m01 = (m00 * sinx) + (m->m01 * cosx);
    m->m10 = (m10 * cosx) - (m->m11 * sinx);
    m->m11 = (m10 * sinx) + (m->m11 * cosx);
    m->m20 = (m20 * cosx) - (m->m21 * sinx);
    m->m21 = (m20 * sinx) + (m->m21 * cosx);
    m->m30 = (m30 * cosx) - (m->m31 * sinx);
    m->m31 = (m30 * sinx) + (m->m31 * cosx);
}

static i32 ZipUp_ActivateRev(GIZMO *gizmo, i32 active, i32 query) {
    ZIPUP *zipup;

    if (gizmo == NULL) {
        return 0;
    }
    zipup = (ZIPUP *)gizmo->object;
    if (zipup == NULL) {
        return 0;
    }
    if (query & 1) {
        return active != zipup->direction;
    }
    if (active != 0) {
        zipup->direction = 1;
        zipup->flags_word &= ~ZIPUP_FLAG_ACTIVE;
    } else {
        zipup->flags_word |= ZIPUP_FLAG_ACTIVE;
        zipup->direction = 0;
    }
    return 1;
}

extern "C" i32 ZipUps_Load(WORLDINFO *world) {
    i32 version;
    i32 index;

    if (world->zipup_count == 0) {
        version = EdFileReadInt();
        world->zipup_count = EdFileReadInt();
        for (index = 0; index < world->zipup_count; ++index) {
            EdFileRead(world->zipups[index].name, sizeof(world->zipups[index].name));
            EdFileReadNuVec(&world->zipups[index].lower_position);
            EdFileReadNuVec(&world->zipups[index].hook_origin);
            EdFileReadNuVec(&world->zipups[index].upper_position);
            world->zipups[index].hook_x_rotation = EdFileReadUnsignedShort();
            world->zipups[index].hook_y_rotation = EdFileReadUnsignedShort();
            world->zipups[index].config.bit_01 = EdFileReadUnsignedChar() != 0;
            world->zipups[index].config.bit_02 = EdFileReadUnsignedChar() != 0;
            world->zipups[index].config.bit_08 = EdFileReadUnsignedChar() != 0;
            if (version >= 2) {
                world->zipups[index].config.bit_10 = EdFileReadUnsignedChar() != 0;
            } else {
                world->zipups[index].config.bit_10 = 1;
            }
            if (version >= 3) {
                world->zipups[index].config.bit_20 = EdFileReadUnsignedChar() != 0;
            } else {
                world->zipups[index].config.bit_20 = 0;
            }
            if (version >= 4) {
                world->zipups[index].config.bit_04 = EdFileReadUnsignedChar() != 0;
            } else {
                world->zipups[index].config.bit_04 = 1;
            }
        }
        return 1;
    }
    return 0;
}

extern "C" void *ZipUps_ReserveBufferSpace(WORLDINFO *world) {
    world->zipups = NULL;
    world->zipup_count = 0;
    if (world->current_level->max_zipups > 0) {
        world->giz_buffer.addr = (world->giz_buffer.addr + 3) & ~3u;
        world->zipups = (ZIPUP *)world->giz_buffer.addr;
        world->giz_buffer.addr += world->current_level->max_zipups * sizeof(ZIPUP);
    }
    return world->zipups;
}

static void ZipUpResetSingle(ZIPUP *zipup) {
    NuVecRotateX(&zipup->hook_position, &ZipUpHookOffset, zipup->hook_x_rotation);
    NuVecRotateY(&zipup->hook_position, &zipup->hook_position, zipup->hook_y_rotation);
    NuVecAdd(&zipup->hook_position, &zipup->hook_origin, &zipup->hook_position);
    NewTerrPlatformsOff();
    zipup->lower_ground_height = GameShadow(NULL, &zipup->lower_position, 5.0f, -1);
    if (zipup->lower_ground_height != 2000000.0) {
        zipup->lower_ground_height += (f64)0.005f;
        FindAnglesZX(&ShadNorm, &zipup->lower_ground_x_rotation, &zipup->lower_ground_z_rotation);
    }
    NewTerrPlatformsOff();
    zipup->upper_ground_height = GameShadow(NULL, &zipup->upper_position, 5.0f, -1);
    if (zipup->upper_ground_height != 2000000.0) {
        zipup->upper_ground_height += (f64)0.005f;
        FindAnglesZX(&ShadNorm, &zipup->upper_ground_x_rotation, &zipup->upper_ground_z_rotation);
    }
    zipup->facing_angle = NuAtan2D(zipup->upper_position.x - zipup->lower_position.x, zipup->upper_position.z - zipup->lower_position.z);
    zipup->occupant = NULL;
    zipup->flags_word = (zipup->flags_word & ~ZIPUP_FLAG_IN_USE) | ZIPUP_FLAG_ACTIVE | ZIPUP_FLAG_VISIBLE;
}

extern "C" void ZipUps_Reset(WORLDINFO *world, void *unused, ZIPUP_PROGRESS *progress) {
    ZIPUP *zipup;

    if (world == NULL) {
        return;
    }
    zipup = world->zipups;
    if (zipup != NULL) {
        i32 index;

        for (index = 0; index < WORLD->zipup_count; ++index, ++zipup) {
            ZipUpResetSingle(zipup);
            if (progress != NULL && index < 32) {
                i32 word = index / 32;
                u32 mask = 1 << (index & 31);

                zipup->visible = (progress->visible_mask[word] & mask) != 0;
                zipup->active = (progress->active_mask[word] & mask) != 0;
            }
        }
    }
}

ZIPUP *ZipUp_FindNearest(WORLDINFO *world, NUVEC *position, f32 radius, f32 *distance, i32 *endpoint, GAMEOBJECT *object) {
    ZIPUP *nearest;
    i32 index;
    i32 end;
    f32 square_distance;
    f32 best_distance;

    ZIPUP *zipup = world->zipups;

    if (zipup == NULL) {
        return NULL;
    }
    nearest = NULL;
    best_distance = radius + 0.25;
    best_distance *= best_distance;
    for (index = 0; index < world->zipup_count; ++index, ++zipup) {
        if (object != NULL) {
            u32 flags = zipup->flags_word;

            if ((flags & 0x40) == 0 || (flags & 0x80) == 0) {
                continue;
            }
            if ((flags & 0x20) != 0) {
                if ((object->character_data->game_character->flags_094 & CHARACTER_OPTION_HAS_WHIP) == 0) {
                    continue;
                }
            } else {
                if ((object->character_data->game_character->flags_094 & CHARACTER_OPTION_HAS_WHIP) != 0) {
                    continue;
                }
                if ((flags & 2) == 0 && object->player_index != -1) {
                    continue;
                }
            }
        }
        for (end = 0; end < 3; ++end) {
            if (object != NULL && (end == 1 || (end == 2 && (zipup->flags & ZIPUP_FLAG_CONFIG_3) == 0))) {
                continue;
            }
            square_distance = NuVecDistSqr(position, &zipup->endpoints[end], NULL);
            if (square_distance < best_distance) {
                best_distance = square_distance;
                nearest = zipup;
                if (endpoint != NULL) {
                    *endpoint = end;
                }
            }
        }
    }
    if (distance != NULL) {
        *distance = best_distance;
    }
    return nearest;
}

/* A zip-up a character may start on: one that does not take a single rider, or whose rider has left. */
static i32 ZipUpFree(ZIPUP *zipup) {
    if (zipup == NULL) {
        return 0;
    }
    if ((zipup->flags_word & ZIPUP_FLAG_CONFIG_0) == 0) {
        return 1;
    }
    if ((zipup->flags_word & ZIPUP_FLAG_IN_USE) != 0) {
        return 0;
    }
    return 1;
}

void ZipUp_MoveCode(GAMEOBJECT *object, i32 special_pressed) {
    NUVEC delta;
    NUVEC offset;
    NUVEC end_offset;
    ZIPUP *zipup;
    NUVEC *hook;
    NUVEC *destination;
    i32 endpoint;
    i32 player_active;

    if (object->player.character_context == CHARACTER_CONTEXT_ZIP_UP) {
        if (object->player.action_movement_state == JUMP_KIND_FLIP) {
            f32 *playing;
            f32 fraction;
            f32 duration;

            playing = NULL;
            if (object->character_model->model_data_b[object->player.context_animation] == NULL ||
                (playing = AnimPlaying(&object->anim_packet, object->player.context_animation, 1, 0)) != NULL) {
                object->player.context_timer += FRAMETIME;
                if (object->player.context_timer >= object->player.context_duration) {
                    object->player.context_timer = object->player.context_duration;
                }
            }
            object->velocity = v000;
            switch (object->player.context_phase) {
                case 0:
                    if (playing != NULL && *playing > 0.0f) {
                        f32 frame;

                        frame = AnimListFrame(object->character_model, object->player.context_animation, 0);
                        if (frame > 1.0f && frame < AnimEndFrame(object->character_model, object->player.context_animation)) {
                            fraction = (*playing - 1.0f) / (frame - 1.0f);
                            if (fraction > 1.0f) {
                                fraction = 1.0f;
                            }
                        } else {
                            fraction = object->player.context_timer / object->player.context_duration;
                        }
                    } else {
                        fraction = object->player.context_timer / object->player.context_duration;
                    }
                    NuVecSub(&delta, &object->player.zipup.start, &object->player.zipup.entry);
                    NuVecScale(&delta, &delta, fraction);
                    NuVecAdd(&object->position, &object->player.zipup.entry, &delta);
                    if (object->player.context_timer >= object->player.context_duration) {
                        object->player.context_phase = 1;
                        object->player.context_animation = ZipUpSwingSwingAnimation;
                        object->player.context_timer = 0.0f;
                        duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 0);
                        object->player.context_duration = duration;
                        if (duration <= 0.0f) {
                            object->player.context_duration = 1.0f;
                        }
                        GameAudio_PlaySfx(0x4d, &object->collision_position, GameAudio_GetPlrSfxBits(object), 0);
                    }
                    break;
                case 1:
                    fraction = object->player.context_timer / object->player.context_duration;
                    NuVecSub(&delta, &object->player.zipup.swing, &object->player.zipup.start);
                    NuVecScale(&delta, &delta, fraction);
                    NuVecAdd(&object->position, &object->player.zipup.start, &delta);
                    if (object->player.context_timer >= object->player.context_duration) {
                        object->player.context_phase = 2;
                        object->player.context_animation = ZipUpSwingJumpAnimation;
                        object->player.context_timer = 0.0f;
                        duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 0);
                        object->player.context_duration = duration;
                        if (duration <= 0.0f) {
                            object->player.context_duration = 1.0f;
                        }
                        PlayJumpSfx(object, 0);
                    }
                    break;
                case 2:
                    fraction = object->player.context_timer / object->player.context_duration;
                    NuVecSub(&delta, &object->player.zipup.landing, &object->player.zipup.swing);
                    NuVecScale(&delta, &delta, fraction);
                    NuVecAdd(&object->position, &object->player.zipup.swing, &delta);
                    if (object->player.context_timer >= object->player.context_duration) {
                        object->velocity.x = 0.0f;
                        object->velocity.y = -2.0f;
                        object->velocity.z = 0.0f;
                        object->player.character_context = CHARACTER_CONTEXT_NONE;
                        StartFallLand(object, BigJumpLandFallback);
                    }
                    break;
            }
            return;
        }
        zipup = object->player.attached_zipup;
        hook = &zipup->hook_origin;
        destination = object->player.context_phase == 0 ? &zipup->upper_position : &zipup->lower_position;
        if ((zipup->flags_word & ZIPUP_FLAG_CONFIG_0) == 0) {
            if (NuVecDistSqr(&object->position, hook, NULL) < 0.1f * 0.1f || object->player.context_timer >= 5.0f) {
                StartJump(object, JUMP_KIND_ZIPUP);
                PlaySfx("GrapDetach", &object->collision_position);
                if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                    Hint_SetComplete(0x262);
                }
                object->movement_facing_angle = object->facing_angle = object->movement_angle =
                    NuAtan2D(destination->x - object->position.x, destination->z - object->position.z);
                object->player.airborne_action_timer =
                    NuVecXZDist(&object->position, destination, NULL) / object->character_data->game_character->jump_duration;
                object->velocity.x = NU_SIN_LUT(object->movement_facing_angle) * object->player.airborne_action_timer;
                object->velocity.z = NU_COS_LUT(object->movement_facing_angle) * object->player.airborne_action_timer;
                object->player.context_variant_flags &= ~0x20u;
                object->player.attached_zipup->flags_word &= ~ZIPUP_FLAG_IN_USE;
                object->player.grapple = NULL;
                return;
            }
        }
        if ((object->player.attached_zipup->flags_word & ZIPUP_FLAG_ACTIVE) == 0 ||
            (object->player.attached_zipup->flags_word & ZIPUP_FLAG_VISIBLE) == 0 ||
            (object->player.attached_zipup->flags_word & ZIPUP_FLAG_IN_USE) == 0 || (object->player.context_variant_flags & 0x20) == 0) {
            object->player.context_variant_flags &= ~0x20u;
            object->player.character_context = CHARACTER_CONTEXT_NONE;
            object->player.attached_zipup->flags_word &= ~ZIPUP_FLAG_IN_USE;
            object->player.grapple = NULL;
            return;
        }
        zipup = object->player.attached_zipup;
        if ((zipup->flags_word & ZIPUP_FLAG_CONFIG_0) != 0) {
            if (object->player.context_timer >= ZipUpSwingDuration) {
                object->player.context_timer = 0.0f;
                object->player.character_context = CHARACTER_CONTEXT_NONE;
                zipup->occupant = NULL;
                object->player.context_variant_flags &= ~0x20u;
                object->player.attached_zipup->flags_word &= ~ZIPUP_FLAG_IN_USE;
                object->player.fall_animation_timer = 0.2f;
                object->player.grapple = NULL;
                object->player.saved_pitch = 0;
                object->target_velocity = v000;
                object->target_velocity.y = -1.0f;
                object->velocity = v000;
                object->velocity.y = -1.0f;
                PlaySfx("GrapDetach", &object->collision_position);
                if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                    Hint_SetComplete(0x262);
                }
                return;
            }
            zipup->flags_word |= 0x200;
            if ((zipup->flags_word & 0x200) != 0) {
                u16 axis;
                u16 end_angle;
                i32 difference;
                u16 half;
                f32 normalized_time;
                f64 phase;
                i32 swing_pitch;
                f32 pitch_adjustment;

                axis = NuAtan2D(zipup->rider_start_offset.x, zipup->rider_start_offset.z);
                NuVecSub(&end_offset, destination, hook);
                end_offset.y += ZipUpRiderHeight;
                end_angle = NuAtan2D(end_offset.x, end_offset.z);
                difference = abs(0x8000 - (u16)RotDiff(axis, end_angle));
                half = (u16)(difference * 0.5);
                if (axis > 0x8000) {
                    axis += half;
                } else {
                    axis -= half;
                }
                offset = zipup->rider_start_offset;
                NuVecRotateY(&offset, &offset, (u16)-axis);
                normalized_time = object->player.context_timer / ZipUpSwingDuration;
                phase = normalized_time * 32768.0;
                pitch_adjustment = zipup->pitch_adjustment;
                swing_pitch = (i32)((1.0f - (NU_SIN_LUT((i32)(phase + 16384.0)) + 1.0f) * 0.5) * pitch_adjustment);
                NuVecRotateX(&zipup->rider_target_position, &offset, swing_pitch);
                NuVecRotateY(&zipup->rider_target_position, &zipup->rider_target_position, axis);
                zipup->rider_target_position.y *= 1.0f - (1.0f - NuTrigTable[0x1000]) * NU_SIN_LUT((i32)phase);
                NuVecAdd(&zipup->rider_target_position, hook, &zipup->rider_target_position);
            }
            {
                f32 old_time;
                f32 threshold;

                old_time = object->player.context_timer;
                object->player.context_timer += FRAMETIME;
                threshold = (f32)(ZipUpSwingDuration * 0.5 - (f64)0.2f);
                if (old_time < threshold && object->player.context_timer >= threshold) {
                    PlaySfx("GrapSwing", &object->collision_position);
                }
            }
        } else {
            object->player.context_timer += FRAMETIME;
            PlaySfx("GrapWindLp", &object->collision_position);
        }
        return;
    }
    if (!ObjLandReady(object) && !objInNetWaitContext(object, 0x47)) {
        return;
    }
    player_active = (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0;
    if (!player_active && object->use_action != 4) {
        return;
    }
    if ((object->character_data->model_flags & CHARACTER_MODEL_ZIPUP) == 0) {
        if (!player_active) {
            return;
        }
        if (!SuperWeirdo(object)) {
            if ((object->character_data->model_flags & CHARACTER_MODEL_JEDI) == 0 ||
                (object->character_data->game_character->flags_094 & CHARACTER_OPTION_NO_FORCE) != 0 || !Cheat_IsOn(13)) {
                return;
            }
        }
    }
    zipup = ZipUp_FindNearest(WORLD, &object->lower_position, object->collision_radius, NULL, &endpoint, object);
    if (objInNetWaitContext(object, 0x47)) {
        object->player.context_timer -= FRAMETIME;
        if (object->player.context_timer <= 0.0f) {
            object->player.character_context = CHARACTER_CONTEXT_NONE;
        }
    }
    if (zipup == NULL) {
        return;
    }
    if ((special_pressed != 0 || objInNetWaitContext(object, 0x47)) && ZipUpFree(zipup)) {
        if ((object->character_data->model_flags & CHARACTER_MODEL_ZIPUP) == 0) {
            destination = endpoint == 0 ? &zipup->upper_position : &zipup->lower_position;
            if (StartBigJump(object, destination, 0, 0.5f, 1.0f, 0)) {
                object->player.context_variant_flags |= 0x100;
            }
            return;
        }
        Hint_SetComplete(0x262);
        object->player.grapple = zipup;
        object->player.character_context = CHARACTER_CONTEXT_ZIP_UP;
        zipup->occupant = object;
        object->player.context_variant_flags |= 0x20;
        object->player.attached_zipup->flags_word |= ZIPUP_FLAG_IN_USE;
        if ((object->character_data->game_character->flags_094 & CHARACTER_OPTION_HAS_WHIP) != 0) {
            f32 duration;
            ZIPUP *current;

            object->player.action_movement_state = 1;
            SetWeaponIn(object);
            GameAudio_PlaySfx(0x4c, &object->collision_position, GameAudio_GetPlrSfxBits(object), 0);
            object->player.context_phase = 0;
            object->player.context_animation = ZipUpSwingStartAnimation;
            object->player.context_timer = 0.0f;
            duration = AnimDuration(object->id, object->player.context_animation, 0.0f, 0.0f, 0);
            object->player.context_duration = duration;
            if (duration <= 0.0f) {
                object->player.context_duration = 0.5f;
            }
            object->player.zipup.entry = object->position;
            current = (ZIPUP *)object->player.grapple;
            object->player.zipup.start = current->endpoints[endpoint != 0 ? 2 : 0];
            object->player.zipup.landing = current->endpoints[endpoint != 0 ? 0 : 2];
            object->player.zipup.landing.y = endpoint == 0 ? zipup->upper_ground_height : zipup->lower_ground_height;
            NuVecSub(&delta, &object->player.zipup.landing, &object->player.zipup.start);
            delta.y = 0.0f;
            NuVecNorm(&delta, &delta);
            NuVecScale(&delta, &delta, ZipUpSwingOffsetLength);
            NuVecAdd(&object->player.zipup.swing, &object->player.zipup.start, &delta);
            object->player.zipup.swing.y = object->player.zipup.swing.y + ZipUpSwingOffsetHeight;
            object->movement_facing_angle = NuAtan2D(object->player.zipup.landing.x - object->player.zipup.start.x,
                                                     object->player.zipup.landing.z - object->player.zipup.start.z);
            object->ground_flags = 0;
        } else {
            NUVEC *start;
            NUVEC *heading;
            f32 dx;
            f32 dz;
            i32 angle;
            i32 pitch;
            u16 yaw;
            f32 rider_height;
            f32 scale;

            zipup = object->player.attached_zipup;
            object->player.action_movement_state = 0;
            object->player.context_animation = ACTION_UP;
            hook = &zipup->hook_origin;
            if (endpoint == 0) {
                object->player.context_phase = 0;
                start = &zipup->lower_position;
                destination = &zipup->upper_position;
                heading = start->x == hook->x && start->z == hook->z ? destination : hook;
            } else {
                object->player.context_phase = 1;
                start = &zipup->upper_position;
                destination = &zipup->lower_position;
                heading = start->x == hook->x && start->z == hook->z ? destination : hook;
            }
            object->movement_facing_angle = NuAtan2D(heading->x - start->x, heading->z - start->z);
            object->velocity.y = 0.0f;
            if (object->character_data->game_character->hover_fall_mode == 2) {
                FastWeaponOut(object, 1);
            }
            object->player.context_timer = 0.0f;
            PlaySfx("GrapAttach", &object->upper_position);
            FastWeaponOut(object, 0);
            object->player.jump_variant_state = 0;
            dx = hook->x - start->x;
            dz = hook->z - start->z;
            angle = NuAtan2D(hook->y - start->y, NuFsqrt(dx * dx + dz * dz));
            pitch = 0x4000 - abs(angle);
            object->player.saved_pitch = angle < 0 ? -pitch : pitch;
            zipup = object->player.attached_zipup;
            if ((zipup->flags_word & ZIPUP_FLAG_CONFIG_0) == 0) {
                return;
            }
            NuVecSub(&zipup->rider_start_offset, start, hook);
            NuVecSub(&end_offset, destination, hook);
            rider_height = ZipUpRiderHeight;
            scale = ZipUpRiderOffsetScale;
            end_offset.y += rider_height;
            object->player.attached_zipup->rider_start_offset.x *= scale;
            object->player.attached_zipup->rider_start_offset.y *= scale;
            object->player.attached_zipup->rider_start_offset.y =
                rider_height * object->scaled_height + object->player.attached_zipup->rider_start_offset.y;
            object->player.attached_zipup->rider_start_offset.z *= scale;
            yaw = NuAtan2D(object->player.attached_zipup->rider_start_offset.x, object->player.attached_zipup->rider_start_offset.z);
            offset = object->player.attached_zipup->rider_start_offset;
            NuVecRotateY(&offset, &offset, -yaw);
            NuVecRotateY(&end_offset, &end_offset, -yaw);
            NuVecNorm(&offset, &offset);
            NuVecNorm(&end_offset, &end_offset);
            object->player.attached_zipup->pitch_adjustment = ZipupACos(offset.z * end_offset.z + offset.y * end_offset.y);
            object->player.attached_zipup->rider_target_position = object->player.attached_zipup->rider_start_offset;
            NuVecAdd(&object->player.attached_zipup->rider_target_position, hook, &object->player.attached_zipup->rider_target_position);
        }
    } else {
        SetHeadTarget(object, &zipup->hook_origin, 4, 2.0f, 1.0f, 2.0f);
    }
}

static void ZipUp_GetStartPoint(GAMEOBJECT *object, NUVEC *position) {
    i32 joint;

    PLAYERCHARACTERCONFIG *character = object->character_data->game_character;
    if ((joint = character->grapple_locators[0]) != -1 && object->character_model->points_of_interest[joint] != NULL &&
        object->origin_joint_ready != 0) {
        *position = object->player.locator_matrices[joint].translation;
    } else if ((joint = character->weapon_shoot_joints[0]) != -1 && object->character_model->points_of_interest[joint] != NULL &&
               object->origin_joint_ready != 0) {
        *position = object->player.locator_matrices[joint].translation;
    } else if ((joint = character->weapon_joints[0]) != -1 && object->character_model->points_of_interest[joint] != NULL &&
               object->origin_joint_ready != 0) {
        *position = object->player.locator_matrices[joint].translation;
    } else {
        position->x = object->collision_position.x;
        position->y = object->collision_position.y + object->collision_half_height;
        position->z = object->collision_position.z;
    }
}

extern "C" void ZipUps_Update(WORLDINFO *world, void *unused, f32 time) {
    ZIPUP *zipup;
    i32 index;

    if (world == NULL) {
        return;
    }
    CanDrawZipUpSwirls = 0;
    zipup = world->zipups;
    if (zipup == NULL) {
        return;
    }
    CanDrawZipUpSwirls = AvailableToPlayer(CHARACTER_MODEL_ZIPUP, -1, HELMET_NONE, 0);

    for (index = 0; index < world->zipup_count; ++index, ++zipup) {
        if (zipup->occupant != NULL && zipup->occupant->player.character_context == CHARACTER_CONTEXT_NONE) {
            zipup->occupant->player.context_variant_flags &= ~0x20;
            zipup->flags_word &= ~ZIPUP_FLAG_IN_USE;
            zipup->occupant->player.grapple = NULL;
            zipup->occupant = NULL;
        }
    }
}

i32 ZipUps_UpdateHint(HINT *hint) {
    WORLDINFO *world = WorldInfo_CurrentlyActive();
    ZIPUP *zipups;
    i32 index;
    if (world->area != NULL && world->area == HUB_ADATA) {
        return 0;
    }
    zipups = world->zipups;
    if (zipups == NULL) {
        return 0;
    }
    for (index = 0; index < world->zipup_count; ++index) {
        if (hint->completed == 0 && CanDrawZipUpSwirls != 0 && (zipups[index].flags & 0x40) != 0 &&
            ActivePlayerInRange(&zipups[index].lower_position, 2.0f, NULL) != 0) {
            return 1;
        }
    }
    return 0;
}

static void ZipUp_DrawFloorTarget(ZIPUP *zipup, i32 endpoint, WORLDINFO *world, u16 angle, i32 special, f32 alpha) {
    NUMTX matrix;
    NUVEC position;
    i32 upper;

    if (world->level_objects[special].active == 0) {
        return;
    }

    upper = endpoint != 0;
    NuMtxSetRotationY(&matrix, angle);
    NuMtxRotateZ(&matrix, zipup->ground_z_rotations[upper]);
    NuMtxRotateX(&matrix, zipup->ground_x_rotations[upper]);
    position.x = zipup->endpoints[endpoint].x;
    position.y = zipup->ground_heights[upper];
    position.z = zipup->endpoints[endpoint].z;
    NuMtxTranslate(&matrix, &position);
    NuSpecialDrawAtAlpha(&world->level_objects[special].special, &matrix, alpha);
}

static void ZipUps_Draw(WORLDINFO *world, void *unused, f32 time) {
    enum ZIPUP_SPECIALS {
        ZIPUP_SPECIAL_HOOK = 83,
        ZIPUP_SPECIAL_GROUND_SWIRL = 85,
        ZIPUP_SPECIAL_GROUND_MARKER = 86,
        ZIPUP_SPECIAL_ENDPOINT_SWIRL = 229,
    };

    ZIPUP *zipup;

    if (world != NULL && (zipup = world->zipups) != NULL) {
        u16 spin_angle;
        f32 pulse_alpha;
        NUVEC endpoint_position;
        NUVEC offset;
        NUMTX matrix;
        i32 index;

        spin_angle = (u16)(NuFmod(GameTimer.time_elapsed, 5.0f) / 5.0f * 65536.0f);
        pulse_alpha = NuTrigTable[((i32)(NuFmod(GameTimer.time_elapsed_mod_seconds, 0.5f) * 2.0f * 65536.0f) >> 1) & 0x7fff] * 0.2f + 0.8f;

        for (index = 0; index < world->zipup_count; ++index, ++zipup) {
            u32 flags = zipup->flags_word;

            if ((flags & ZIPUP_FLAG_ACTIVE) == 0 || (flags & ZIPUP_FLAG_VISIBLE) == 0) {
                continue;
            }

            if ((flags & ZIPUP_FLAG_CONFIG_5) != 0) {
                if (world->level_objects[ZIPUP_SPECIAL_HOOK].active != 0) {
                    offset.x = 0.0f;
                    offset.y = ZipUpMarkerOffsetY;
                    offset.z = ZipUpMarkerOffsetZ;

                    NuVecRotateY(&offset, &offset, zipup->facing_angle);
                    NuVecAdd(&endpoint_position, &zipup->lower_position, &offset);
                    NuMtxSetTranslation(&matrix, &endpoint_position);
                    NuSpecialDrawAt(&world->level_objects[ZIPUP_SPECIAL_HOOK].special, &matrix);

                    if ((zipup->flags & ZIPUP_FLAG_CONFIG_3) != 0) {
                        NuVecRotateY(&offset, &offset, 0x8000);
                        NuVecAdd(&endpoint_position, &zipup->upper_position, &offset);
                        NuMtxSetTranslation(&matrix, &endpoint_position);
                        NuSpecialDrawAt(&world->level_objects[ZIPUP_SPECIAL_HOOK].special, &matrix);
                    }
                }

                ZipUp_DrawFloorTarget(zipup, 0, world, spin_angle, ZIPUP_SPECIAL_GROUND_MARKER, pulse_alpha);
                if ((zipup->flags & ZIPUP_FLAG_CONFIG_3) != 0) {
                    ZipUp_DrawFloorTarget(zipup, 2, world, spin_angle, ZIPUP_SPECIAL_GROUND_MARKER, pulse_alpha);
                }
                continue;
            }

            if ((flags & ZIPUP_FLAG_CONFIG_4) != 0 && world->level_objects[ZIPUP_SPECIAL_HOOK].active != 0) {
                EnableShadowMapRendering(0);
                NuMtxSetRotationX(&matrix, zipup->hook_x_rotation);
                NuMtxRotateY(&matrix, zipup->hook_y_rotation);
                NuMtxTranslate(&matrix, &zipup->hook_origin);
                NuSpecialDrawAt(&world->level_objects[ZIPUP_SPECIAL_HOOK].special, &matrix);
                ResetShadowMapRendering();
            }

            if (CanDrawZipUpSwirls == 0 || (zipup->flags & ZIPUP_FLAG_CONFIG_1) == 0 ||
                world->level_objects[ZIPUP_SPECIAL_ENDPOINT_SWIRL].active == 0) {
                continue;
            }

            NuMtxSetTranslation(&matrix, &zipup->lower_position);
            NuSpecialDrawAtAlpha(&world->level_objects[ZIPUP_SPECIAL_ENDPOINT_SWIRL].special, &matrix, 1.0f);

            if ((zipup->flags & ZIPUP_FLAG_CONFIG_3) != 0) {
                NuMtxSetTranslation(&matrix, &zipup->upper_position);
                NuSpecialDrawAtAlpha(&world->level_objects[ZIPUP_SPECIAL_ENDPOINT_SWIRL].special, &matrix, 1.0f);
            }

            if ((zipup->flags & ZIPUP_FLAG_CONFIG_2) == 0) {
                continue;
            }

            ZipUp_DrawFloorTarget(zipup, 0, world, spin_angle, ZIPUP_SPECIAL_GROUND_SWIRL, pulse_alpha);
            if ((zipup->flags & ZIPUP_FLAG_CONFIG_3) != 0) {
                ZipUp_DrawFloorTarget(zipup, 2, world, spin_angle, ZIPUP_SPECIAL_GROUND_SWIRL, pulse_alpha);
            }
        }
    }
}

static void ZipUp_Activate(GIZMO *gizmo, i32 active) {
    ZIPUP *zipup;

    zipup = (ZIPUP *)gizmo->object;
    if (active) {
        zipup->direction = 0;
        zipup->flags_word |= ZIPUP_FLAG_ACTIVE;
    } else {
        zipup->flags_word &= ~ZIPUP_FLAG_ACTIVE;
    }
}

static void ZipUp_SetVisibility(GIZMO *gizmo, i32 visible) {
    if (gizmo) {
        ZIPUP *zipup;

        zipup = (ZIPUP *)gizmo->object;
        zipup->visible = visible != 0;
    }
}

static i32 ZipUps_GetMaxGizmos(void *world_ptr) {
    WORLDINFO *world;

    world = (WORLDINFO *)world_ptr;
    return world ? world->current_level->max_zipups : 0;
}

static void ZipUps_AddGizmos(void *system, i32 type_id, WORLDINFO *world) {
    i32 index;

    for (index = 0; index < world->zipup_count; ++index) {
        if (NuStrLen(world->zipups[index].name) != 0) {
            AddGizmo(system, type_id, NULL, &world->zipups[index]);
        }
    }
}

static char *ZipUp_GetGizmoName(GIZMO *gizmo) {
    return gizmo ? gizmo->zipup->name : NULL;
}

static void *ZipUps_AllocateProgressData(VARIPTR *buffer, VARIPTR *end) {
    return GizmoBufferAlloc(buffer, end, sizeof(ZIPUP_PROGRESS));
}

static void ZipUps_ClearProgress(void *unused, ZIPUP_PROGRESS *progress) {
    if (progress) {
        progress->active_mask[0] = ~0u;
        progress->visible_mask[0] = ~0u;
    }
}

static void ZipUps_StoreProgress(WORLDINFO *world, void *unused, ZIPUP_PROGRESS *progress) {
    ZIPUP *zipup;
    i32 i;
    i32 word;
    u32 mask;

    if (!progress) {
        return;
    }
    progress->active_mask[0] = ~0u;
    progress->visible_mask[0] = ~0u;
    if (world && (zipup = world->zipups) != NULL) {
        for (i = 0; i < world->zipup_count; ++i, ++zipup) {
            if (i >= 32) {
                break;
            }
            word = i / 32;
            mask = 1 << (i & 31);
            if (!(zipup->flags & ZIPUP_FLAG_VISIBLE)) {
                progress->visible_mask[word] &= ~mask;
            }
            if (!(zipup->flags & ZIPUP_FLAG_ACTIVE)) {
                progress->active_mask[word] &= ~mask;
            }
        }
    }
}

static i32 ZipUp_GetOutput(GIZMO *gizmo, i32 output, i32 mode) {
    if (gizmo != NULL) {
        return gizmo->zipup->active;
    }
    return 0;
}

static char ZipUpOutputName[] = "Active";

static char *ZipUp_GetOutputName(GIZMO *gizmo, i32 output) {
    return ZipUpOutputName;
}

static i32 ZipUp_GetNumOutputs(GIZMO *gizmo) {
    return 1;
}

NUMTL *ropemtl = 0;
i32 CanDrawZipUpSwirls = 0;
static ADDGIZMOTYPE ZipUpAddType = {0};
i32 ZipUpRopeModulation = 0;

extern "C" ADDGIZMOTYPE *ZipUps_RegisterGizmo(i32 type_id) {
    ZipUpAddType = Default_ADDGIZMOTYPE;
    ZipUpAddType.name = ZipUpTypeNamePtr;
    ZipUpAddType.prefix = "";
    ZipUpAddType.fns.options = sizeof(ZIPUP_PROGRESS);
    ZipUpAddType.fns.get_max_gizmos_fn = ZipUps_GetMaxGizmos;
    ZipUpAddType.fns.add_gizmos_fn = (void *)ZipUps_AddGizmos;
    ZipUpAddType.fns.early_update_fn = NULL;
    ZipUpAddType.fns.late_update_fn = (void (*)(void *, void *, f32))ZipUps_Update;
    ZipUpAddType.fns.draw_fn = (void (*)(void *, void *, f32))ZipUps_Draw;
    ZipUpAddType.fns.panel_draw_fn = NULL;
    ZipUpAddType.fns.get_gizmo_name_fn = (char *(*)(GIZMO *))ZipUp_GetGizmoName;
    ZipUpAddType.fns.get_output_fn = (i32(*)(GIZMO *, i32, i32))ZipUp_GetOutput;
    ZipUpAddType.fns.get_output_name_fn = (char *(*)(GIZMO *, i32))ZipUp_GetOutputName;
    ZipUpAddType.fns.get_num_outputs_fn = (void *)ZipUp_GetNumOutputs;
    ZipUpAddType.fns.activate_fn = (void (*)(GIZMO *, i32))ZipUp_Activate;
    ZipUpAddType.fns.activate_rev_fn = (i32(*)(GIZMO *, i32, i32))ZipUp_ActivateRev;
    ZipUpAddType.fns.set_visibility_fn = (void (*)(GIZMO *, i32))ZipUp_SetVisibility;
    ZipUpAddType.fns.get_visibility_fn = NULL;
    ZipUpAddType.fns.get_pos_fn = NULL;
    ZipUpAddType.fns.using_special_fn = NULL;
    ZipUpAddType.fns.bolt_hit_plat_fn = NULL;
    ZipUpAddType.fns.get_best_bolt_target_fn = NULL;
    ZipUpAddType.fns.bolt_hit_fn = NULL;
    ZipUpAddType.fns.allocate_progress_data_fn = ZipUps_AllocateProgressData;
    ZipUpAddType.fns.clear_progress_fn = (void (*)(void *, void *))ZipUps_ClearProgress;
    ZipUpAddType.fns.store_progress_fn = (void (*)(void *, void *, void *))ZipUps_StoreProgress;
    ZipUpAddType.fns.reset_fn = (void (*)(void *, void *, void *))ZipUps_Reset;
    ZipUpAddType.fns.reserve_buffer_space_fn = (void *(*)(void *))ZipUps_ReserveBufferSpace;
    ZipUpAddType.fns.load_fn = (i32(*)(void *, void *))ZipUps_Load;
    ZipUpAddType.fns.post_load_fn = NULL;
    ZipUpAddType.fns.add_level_sfx_fn = NULL;
    zipup_gizmotype_id = type_id;
    return &ZipUpAddType;
}

void InitRopeMtl(char *name, VARIPTR *buffer, VARIPTR *buffer_end) {
    char path[64] = "stuff\\";
    if (name != NULL) {
        ropemtl = NuMtlCreate3D(1);
        ropemtl->attribs.u_address = NUMTL_ADDRESS_WRAP;
        ropemtl->attribs.v_address = NUMTL_ADDRESS_WRAP;
        ropemtl->opacity = 1.0f;
        ropemtl->attribs.z_mode = NUMTL_ZMODE_NORMAL;
        ropemtl->attribs.alpha_mode = NUMTL_ALPHA_OPAQUE;
        ropemtl->attribs.filter_mode = 1;
        ropemtl->attribs.lighting = 0;
        NuStrCat(path, name);
        buffer->addr = (buffer->addr + 15) & ~15u;
        ropemtl->texture_id = NuTexRead(path, buffer, *buffer_end);
        if (ropemtl->texture_id == 0) {
            NuMtlDestroy(ropemtl);
            ropemtl = NULL;
        } else {
            NuMtlUpdate(ropemtl);
        }
    } else {
        ropemtl = NULL;
    }
}

void DrawRopeSingle(NUVEC *start, NUVEC *end, float amount, NUMTL *material, float time, float grow_time, float spacing, float scale) {
    NUVEC direction;
    f32 length;
    f32 repeats;
    NURND_VERTEX3D vertices[10];
    u16 x_rotation;
    u16 z_rotation;
    NUMTX matrix;
    NUVEC position;
    NUVEC size;
    f32 step;
    u16 rotation;
    i32 segment_index;
    i32 segment_count;

    static f32 ROPELEN = 0;
    static u32 ropedif = 0xff505050;
    ROPELEN = ZipUpRopeHalfWidth * 4.0;
    ropedif = Cheat_IsOn(3) ? ZipUpRopeCheatColour : 0xff505050;
    if (material == NULL) {
        material = ropemtl;
    }
    if (start == NULL || end == NULL) {
        return;
    }
    amount = 0.0 > MIN(1.0f, amount) ? 0.0f : MIN(1.0f, amount);
    direction.x = end->x - start->x;
    direction.y = end->y - start->y;
    direction.z = end->z - start->z;
    length = NuVecMag(&direction) * amount;
    repeats = length / ROPELEN;

    vertices[0].position.x = -ZipUpRopeHalfWidth;
    vertices[0].position.y = 0.0f;
    vertices[0].position.z = ZipUpRopeHalfWidth;
    vertices[0].normal.x = -0.7071068f;
    vertices[0].normal.y = 0.0f;
    vertices[0].normal.z = 0.7071068f;
    vertices[0].u = 0.0f;
    vertices[0].v = 0.0f;
    vertices[0].colour = ropedif;
    vertices[1].position.x = -ZipUpRopeHalfWidth;
    vertices[1].position.y = length;
    vertices[1].position.z = ZipUpRopeHalfWidth;
    vertices[1].normal.x = -0.7071068f;
    vertices[1].normal.y = 0.0f;
    vertices[1].normal.z = 0.7071068f;
    vertices[1].u = repeats;
    vertices[1].v = 0.0f;
    vertices[1].colour = ropedif;
    vertices[2].position.x = ZipUpRopeHalfWidth;
    vertices[2].position.y = 0.0f;
    vertices[2].position.z = ZipUpRopeHalfWidth;
    vertices[2].normal.x = 0.7071068f;
    vertices[2].normal.y = 0.0f;
    vertices[2].normal.z = 0.7071068f;
    vertices[2].u = 0.0f;
    vertices[2].v = 1.0f;
    vertices[2].colour = ropedif;
    vertices[3].position.x = ZipUpRopeHalfWidth;
    vertices[3].position.y = length;
    vertices[3].position.z = ZipUpRopeHalfWidth;
    vertices[3].normal.x = 0.7071068f;
    vertices[3].normal.y = 0.0f;
    vertices[3].normal.z = 0.7071068f;
    vertices[3].u = repeats;
    vertices[3].v = 1.0f;
    vertices[3].colour = ropedif;
    vertices[4].position.x = ZipUpRopeHalfWidth;
    vertices[4].position.y = 0.0f;
    vertices[4].position.z = -ZipUpRopeHalfWidth;
    vertices[4].normal.x = 0.7071068f;
    vertices[4].normal.y = 0.0f;
    vertices[4].normal.z = -0.7071068f;
    vertices[4].u = 0.0f;
    vertices[4].v = 2.0f;
    vertices[4].colour = ropedif;
    vertices[5].position.x = ZipUpRopeHalfWidth;
    vertices[5].position.y = length;
    vertices[5].position.z = -ZipUpRopeHalfWidth;
    vertices[5].normal.x = 0.7071068f;
    vertices[5].normal.y = 0.0f;
    vertices[5].normal.z = -0.7071068f;
    vertices[5].u = repeats;
    vertices[5].v = 2.0f;
    vertices[5].colour = ropedif;
    vertices[6].position.x = -ZipUpRopeHalfWidth;
    vertices[6].position.y = 0.0f;
    vertices[6].position.z = -ZipUpRopeHalfWidth;
    vertices[6].normal.x = -0.7071068f;
    vertices[6].normal.y = 0.0f;
    vertices[6].normal.z = -0.7071068f;
    vertices[6].u = 0.0f;
    vertices[6].v = 3.0f;
    vertices[6].colour = ropedif;
    vertices[7].position.x = -ZipUpRopeHalfWidth;
    vertices[7].position.y = length;
    vertices[7].position.z = -ZipUpRopeHalfWidth;
    vertices[7].normal.x = -0.7071068f;
    vertices[7].normal.y = 0.0f;
    vertices[7].normal.z = -0.7071068f;
    vertices[7].u = repeats;
    vertices[7].v = 3.0f;
    vertices[7].colour = ropedif;
    vertices[8].position.x = -ZipUpRopeHalfWidth;
    vertices[8].position.y = 0.0f;
    vertices[8].position.z = ZipUpRopeHalfWidth;
    vertices[8].normal.x = -0.7071068f;
    vertices[8].normal.y = 0.0f;
    vertices[8].normal.z = 0.7071068f;
    vertices[8].u = 0.0f;
    vertices[8].v = 4.0f;
    vertices[8].colour = ropedif;
    vertices[9].position.x = -ZipUpRopeHalfWidth;
    vertices[9].position.y = length;
    vertices[9].position.z = ZipUpRopeHalfWidth;
    vertices[9].normal.x = -0.7071068f;
    vertices[9].normal.y = 0.0f;
    vertices[9].normal.z = 0.7071068f;
    vertices[9].u = repeats;
    vertices[9].v = 4.0f;
    vertices[9].colour = ropedif;

    FindAnglesZX(&direction, &x_rotation, &z_rotation);

    RopeMtxSetRotationZ(&matrix, z_rotation);
    RopeMtxRotateX(&matrix, x_rotation);
    NuMtxTranslate(&matrix, start);
    NuRndrTriStrip3dClip(vertices, 10, &matrix, material);
    if (Cheat_IsOn(3) == 0 || VehicleArea != 0) {
        return;
    }
    step = ROPELEN * spacing;
    position = v000;
    rotation = 0;
    size = v000;
    segment_count = (i32)(length / step);
    position.y = 0.0f;
    segment_index = 0;
    while (position.y < length) {
        f32 magnitude;
        if (ZipUpRopeModulation == 1) {
            if (segment_count > 0) {
                f32 fraction = (f32)(1.0 - (f64)segment_index / segment_count);
                magnitude = scale * NuTrigTable[((i32)(fraction * 16384.0 + 49152.0 + 16384.0) >> 1) & 0x7fff];
            } else {
                magnitude = scale;
            }
        } else {
            magnitude = scale;
        }
        if (time <= grow_time) {
            size.x = (1.0f + NuTrigTable[((i32)((1.0f / grow_time * time) * 16384.0f + 32768.0f + 16384.0f) >> 1) & 0x7fff]) * magnitude;
            size.y = (1.0f + NuTrigTable[((i32)((1.0f / grow_time * time) * 16384.0f + 32768.0f + 16384.0f) >> 1) & 0x7fff]) * magnitude;
            size.z = (1.0f + NuTrigTable[((i32)((1.0f / grow_time * time) * 16384.0f + 32768.0f + 16384.0f) >> 1) & 0x7fff]) * magnitude;
        } else {
            size.x = magnitude;
            size.y = magnitude;
            size.z = magnitude;
        }
        rotation = (u16)(rotation + 0x5555);
        NuMtxSetScale(&matrix, &size);
        NuMtxTranslate(&matrix, &position);
        RopeMtxRotateY(&matrix, rotation);
        RopeMtxRotateZ(&matrix, z_rotation);
        RopeMtxRotateX(&matrix, x_rotation);
        NuMtxTranslate(&matrix, start);
        NuSpecialDrawAt(&WORLD->level_objects[0x124].special, &matrix);
        NuSpecialDrawAt(&WORLD->level_objects[0x125].special, &matrix);
        NuSpecialDrawAt(&WORLD->level_objects[0x126].special, &matrix);
        position.y += step;
        ++segment_index;
    }
}

void ZipUps_DrawLines() {
    i32 i;
    NURND_VERTEX3D vertices[3];
    NURND_VERTEX3D *start;
    NURND_VERTEX3D *end;

    GAMEOBJECT *object = Obj;

    for (i = 0; i < HIGHGAMEOBJECT; ++i, ++object) {
        start = &vertices[0];
        end = &vertices[1];
        if (object->player.character_context == CHARACTER_CONTEXT_ZIP_UP) {
            if (object->player.action_movement_state == 0) {
                ZipUp_GetStartPoint(object, &start->position);
                start->colour = 0xffffffff;
                end->position = object->player.attached_zipup->hook_position;
                if (object->player.context_timer < (f64)0.2f) {
                    f32 fraction;

                    fraction = (f32)(object->player.context_timer / (f64)0.2f);
                    end->position.x = (end->position.x - start->position.x) * fraction + start->position.x;
                    end->position.y = (end->position.y - start->position.y) * fraction + start->position.y;
                    end->position.z = (end->position.z - start->position.z) * fraction + start->position.z;
                }
                end->colour = 0xff808080;
                DrawRopeSingle(&start->position, &end->position, 1.0f, ropemtl, object->player.context_timer, 0.2f, 3.5f, 1.0f);
            }
        } else if (object->player.character_context == CHARACTER_CONTEXT_ZIP_DOWN) {
            start->colour = 0xffffffff;
            end->colour = 0xff808080;
            end->position = object->player.zipup.entry;
            if (object->id == ZipUpLineCharacterId) {
                start->position = object->position;
                NuRndrLine3d(start, ZipUpLineMaterial, NULL);
                continue;
            }
            ZipUp_GetStartPoint(object, &start->position);
            DrawRopeSingle(&start->position, &end->position, 1.0f, ropemtl, object->player.context_timer, 0.2f, 3.5f, 1.0f);
        }
    }
}

static __inline f32 ZipUpFabs(f32 value) {
    u32 bits = *(u32 *)&value & 0x7fffffff;
    return *(f32 *)&bits;
}
