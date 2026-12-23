#include <new>
#include "gameapi/edtools/edfile.h"
#include "globals.h"
#include "legoapi/actions/combat/shovesys.h"
#include "legoapi/actions/movement/pushblocks.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/animation_ids.h"
#include "legoapi/characters/motion/contexts.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmos/door/push.h"
#include "legoapi/gizmos/object/gizobstacles.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/menus/core/hint.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/light/surfaces.h"
#include "legoapi/world/area.h"
#include "legoapi/world/level.h"
#include "legoapi/world/world.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nuanim3.h"
#include "nu2api/nucore/numem.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void PushblocksNuError(void) {
}

extern "C" {
    i32 PushBlockHintId = -1;
}
static f32 PushBlockGapEpsilon = 0.00999999978f;
const char *dat_00805a78[2] = {"Snap Radius", "Radius = "};

extern "C" ADDGIZMOTYPE Default_ADDGIZMOTYPE;
extern "C" char *PushBlocksName;

extern "C" {
    extern NUVEC p000;
    extern i32 RunOutOfPosTabSpace;
    extern f32 PushInitGroundOffset;
}

extern "C" {
    u32 (*CanPushBlocksFn)(GAMEOBJECT *) = NULL;

    static __inline f32 PushblocksFabs(f32 value) {
        f32 result;
        *(i32 *)&result = *(i32 *)&value & 0x7fffffff;
        return result;
    }
}

extern "C" void KnockPushBlock(PUSH_BLOCK *opaque_block, NUVEC *direction) {
    PUSH_BLOCK *block = opaque_block;
    if (block != NULL) {
        block->velocity.x = -direction->x;
        block->velocity.y = -direction->y;
        block->velocity.z = -direction->z;
        NuVecScale(&block->velocity, &block->velocity, 0.005f);
        block->packed_state_flags |= 0x80u;
    }
}

extern "C" {
    NUVEC p000 = {0.0f, 0.0f, 0.0f};
    i32 RunOutOfPosTabSpace = 0;
}

extern "C" void ResetSinglePushBlock(WORLDINFO *, struct pushblock_s *opaque, i32) {
    PUSH_BLOCK *block = opaque;
    block->platform_id = FindPlatInst(NuSpecialGetInstanceix(&block->special));
    SetAnimFrame(&block->special, 1.0f);
    block->packed_state_flags &= 0xfdfc70f2u;
    block->pushing_object = NULL;
    block->completed_snap_positions = 0;
    if (NuSpecialExistsFn(&block->special) != 0) {
        NuSpecialGetBounds(&block->special, &block->bounds_min, &block->bounds_max);
        block->position = &NuSpecialGetInstanceMtx(&block->special)->translation;
        if (block->animation_positions > 0 && RunOutOfPosTabSpace == 0) {
            *block->position = block->snap_positions[0];
        }
    } else {
        // Uses this distinct mutable vector, not the canonical v000.
        block->bounds_min = p000;
        block->bounds_max = p000;
        block->position = &p000;
    }
}

extern "C" void ResetPushProgress(WORLDINFO *opaque, void *progress_data) {
    WORLDINFO *world = opaque;
    PUSH_BLOCK *block = world->push_blocks;
    if (block == NULL) {
        return;
    }
    PUSHPROGRESS *progress = static_cast<PUSHPROGRESS *>(progress_data);
    for (i32 index = 0; index < world->push_block_count; ++index, ++block) {
        if (progress != NULL && index < 16) {
            const i32 word = index / 32;
            const u32 bit = 1u << (index & 31);
            block->progress_state = (progress->state_mask[word] & bit) != 0;
            block->push_visible = (progress->visible_mask[word] & bit) != 0;
            if (block->push_visible == 0) {
                NuSpecialSetVisibility(&block->special, 0);
                block->push_visible = 0;
                for (i32 output = 0; output < block->end_position_count; ++output) {
                    NuSpecialSetVisibility(&block->end_position_specials[output], 0);
                }
            }
            if ((progress->position_mask[word] & bit) == 0) {
                continue;
            }
            void *animation = NuSpecialGetInstAnim(&block->special);
            if (block->push_visible == 0 && animation != NULL) {
                NUMTX evaluated;
                NUMTX *matrix = NuSpecialGetInstanceMtx(&block->special);
                EvalAnim(&block->special, 1.0f, &evaluated, 0);
                matrix->translation = evaluated.translation;
                NuSpecialUpdate(&block->special);
                for (i32 output = 0; output < block->end_position_count; ++output) {
                    nuhspecial_s *special = &block->end_position_specials[output];
                    if (special != NULL) {
                        matrix = NuSpecialGetInstanceMtx(special);
                        EvalAnim(special, 1.0f, &evaluated, 0);
                        matrix->translation = evaluated.translation;
                        NuSpecialUpdate(special);
                    }
                }
            } else {
                NUMTX *matrix = NuSpecialGetInstanceMtx(&block->special);
                matrix->translation = progress->positions[index];
                NuSpecialUpdate(&block->special);
                for (i32 output = 0; output < block->end_position_count; ++output) {
                    nuhspecial_s *special = &block->end_position_specials[output];
                    if (special != NULL) {
                        matrix = NuSpecialGetInstanceMtx(special);
                        matrix->translation = progress->end_positions[output][index];
                        NuSpecialUpdate(special);
                    }
                }
            }
        }
    }
}

extern "C" PUSH_BLOCK *NearestFacingPushBlock(WORLDINFO *world, GAMEOBJECT *object, float range) {
    WORLDINFO *push_world = world;
    if (push_world == NULL || push_world->push_blocks == NULL || push_world->push_block_count == 0 || LEGOCONTEXT_PUSH == -1 ||
        object->player.character_context != LEGOCONTEXT_PUSH) {
        return NULL;
    }
    f32 max_y = object->upper_position.y;
    u16 facing = object->movement_facing_angle;
    f32 min_y = object->lower_position.y;
    f32 adjust = max_y - min_y;
    adjust *= 0.25;
    max_y -= adjust;
    min_y += adjust;
    i32 mode;
    PUSH_BLOCK *nearest = NULL;
    if (facing == 0 || facing > 0x10000 - PushBlockFacingTolerance || (facing > 0 && facing < PushBlockFacingTolerance)) {
        mode = 2;
    } else if (facing == 0x4000 || (facing > 0x4000 - PushBlockFacingTolerance && facing < 0x4000 + PushBlockFacingTolerance)) {
        mode = 0;
    } else if (facing == 0x8000 || (facing > 0x8000 - PushBlockFacingTolerance && facing < 0x8000 + PushBlockFacingTolerance)) {
        mode = 3;
    } else if (facing == 0xc000 || (facing > 0xc000 - PushBlockFacingTolerance && facing < 0xc000 + PushBlockFacingTolerance)) {
        mode = 1;
    } else {
        return NULL;
    }
    f32 nearest_dist = 1000000000.0f;
    nearest = NULL;
    f32 gap = 0.0f;
    for (i32 i = 0; i < push_world->push_block_count; ++i) {
        PUSH_BLOCK *block = &push_world->push_blocks[i];
        if (NuSpecialExistsFn(&block->special) != 0) {
            if (NuSpecialGetOnScreenFn(&block->special) == 0) {
                continue;
            }
            if (NuSpecialGetVisibilityFn(&block->special) == 0) {
                continue;
            }
        }
        if ((block->packed_state_flags & 0x6000100) != 0) {
            continue;
        }
        NUVEC bmin = block->bounds_min;
        NUVEC bmax = block->bounds_max;
        f32 top = block->position->y + PushblocksFabs(bmax.y);
        f32 bottom = block->position->y - PushblocksFabs(bmin.y);
        if (top > max_y && bottom > max_y) {
            continue;
        }
        if (min_y > top && min_y > bottom) {
            continue;
        }
        NUVEC pos = *block->position;
        f32 dx = pos.x - object->collision_position.x;
        NUVEC delta;
        delta.x = dx;
        delta.y = pos.y - object->collision_position.y;
        f32 dz = pos.z - object->collision_position.z;
        delta.z = dz;
        switch (mode) {
            case 0: {
                f32 bound;
                gap = delta.x - PushblocksFabs(bmin.x);
                bound = bmin.z + pos.z - PushBlockGapEpsilon;
                if (object->collision_position.z <= bound) {
                    continue;
                }
                bound = pos.z + bmax.z - PushBlockGapEpsilon;
                if (object->collision_position.z >= bound) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_Z_AXIS_ONLY) != 0) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_X_AXIS_ONLY) != 0 &&
                    (block->packed_state_flags & PUSHBLOCK_NO_POSITIVE_PUSH) != 0) {
                    continue;
                }
                break;
            }
            case 1: {
                f32 bound;
                gap = PushblocksFabs(delta.x) - bmax.x;
                bound = bmax.z + pos.z - PushBlockGapEpsilon;
                if (object->collision_position.z >= bound) {
                    continue;
                }
                bound = pos.z + bmin.z - PushBlockGapEpsilon;
                if (object->collision_position.z <= bound) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_Z_AXIS_ONLY) != 0) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_X_AXIS_ONLY) != 0 &&
                    (block->packed_state_flags & PUSHBLOCK_NO_NEGATIVE_PUSH) != 0) {
                    continue;
                }
                break;
            }
            case 2: {
                f32 bound;
                gap = delta.z - PushblocksFabs(bmin.z);
                bound = bmax.x + pos.x - PushBlockGapEpsilon;
                if (object->collision_position.x >= bound) {
                    continue;
                }
                bound = pos.x + bmin.x - PushBlockGapEpsilon;
                if (object->collision_position.x <= bound) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_X_AXIS_ONLY) != 0) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_Z_AXIS_ONLY) != 0 &&
                    (block->packed_state_flags & PUSHBLOCK_NO_POSITIVE_PUSH) != 0) {
                    continue;
                }
                break;
            }
            case 3: {
                f32 bound;
                gap = PushblocksFabs(delta.z) - bmax.z;
                bound = bmin.x + pos.x - PushBlockGapEpsilon;
                if (object->collision_position.x <= bound) {
                    continue;
                }
                bound = pos.x + bmax.x - PushBlockGapEpsilon;
                if (object->collision_position.x >= bound) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_X_AXIS_ONLY) != 0) {
                    continue;
                }
                if ((block->packed_state_flags & PUSHBLOCK_Z_AXIS_ONLY) != 0 &&
                    (block->packed_state_flags & PUSHBLOCK_NO_NEGATIVE_PUSH) != 0) {
                    continue;
                }
                break;
            }
        }
        if (gap > (object->bounds_radius + PushBlockGapEpsilon) * 2.0f) {
            continue;
        }
        u16 yaw = NuAtan2D(dx, dz);
        NuVecRotateY(&delta, &delta, 0x4000 - yaw);
        u16 pitch = NuAtan2D(delta.x, delta.y);
        i32 pitch_diff = 0x4000 - pitch;
        u16 pitch_abs = (u16)abs(pitch_diff);
        i32 yaw_diff = (i16)(yaw - object->movement_facing_angle);
        u16 yaw_abs = (u16)abs(yaw_diff);
        if (yaw_abs > 0x2000) {
            continue;
        }
        if (pitch_abs > 0x4000) {
            continue;
        }
        gap = dx * dx + dz * dz;
        if (gap < range && gap < nearest_dist) {
            nearest_dist = gap;
            nearest = block;
        }
    }
    return nearest;
}

extern "C" i32 PushBlock(GAMEOBJECT *object) {
    PUSH_BLOCK *block = NearestFacingPushBlock(WORLD, object, 2.0f);
    if (block != NULL) {
        block->pushing_object = object;
        block->packed_state_flags |= 1;
        AlertSurroundingCreatures(object, &object->collision_position);
        return 1;
    }
    object->player.character_context = CHARACTER_CONTEXT_NONE;
    return 0;
}

extern "C" {

    static f32 PushBlockOverlapShrink = 0.0f;

    PUSH_BLOCK *BlockInBlock(WORLDINFO *opaque_world, PUSH_BLOCK *opaque_block, i32 excluded, PUSH_BLOCK **support) {
        WORLDINFO *world = opaque_world;
        PUSH_BLOCK *block = opaque_block;
        NUVEC *position = block->position;
        i32 i;
        if (support != NULL) {
            *support = NULL;
        }
        for (i = 0; i < world->push_block_count; ++i) {
            PUSH_BLOCK *other;
            NUVEC *other_position;
            NUVEC offset;
            NUVEC minimum;
            NUVEC maximum;
            i32 overlap_x;
            i32 overlap_y;
            i32 overlap_z;
            f32 shrink;
            f32 epsilon;
            if (i == excluded) {
                continue;
            }
            other = &world->push_blocks[i];
            if ((other->packed_state_flags & PUSHBLOCK_PROGRESS_STATE) != 0) {
                continue;
            }
            if (NuSpecialGetVisibilityFn(&other->special) == 0) {
                continue;
            }
            other_position = other->position;
            offset = *position;
            offset.x -= other_position->x;
            offset.y -= other_position->y;
            offset.z -= other_position->z;
            minimum = other->bounds_min;
            maximum = other->bounds_max;
            minimum.x -= block->bounds_max.x;
            minimum.y -= block->bounds_max.y;
            minimum.z -= block->bounds_max.z;
            maximum.x -= block->bounds_min.x;
            maximum.y -= block->bounds_min.y;
            maximum.z -= block->bounds_min.z;
            shrink = PushBlockOverlapShrink;
            if (shrink > 0.0f) {
                minimum.x += shrink;
                minimum.y += shrink;
                minimum.z += shrink;
                maximum.x -= shrink;
                maximum.y -= shrink;
                maximum.z -= shrink;
            }
            epsilon = PushBlockGapEpsilon;
            overlap_x = offset.x > minimum.x + epsilon && offset.x < maximum.x - epsilon;
            overlap_y = offset.y > minimum.y && offset.y < maximum.y;
            overlap_z = offset.z > minimum.z + epsilon && offset.z < maximum.z - epsilon;
            if (support != NULL && overlap_x && overlap_z) {
                f32 gap = offset.y - maximum.y;
                if (gap > 0.0f) {
                    if (*support != NULL) {
                        PUSH_BLOCK *previous = *support;
                        f32 previous_gap;
                        offset = *position;
                        offset.y -= previous->position->y;
                        maximum = previous->bounds_max;
                        maximum.y -= block->bounds_min.y;
                        if (shrink > 0.0f) {
                            maximum.y -= shrink;
                        }
                        previous_gap = offset.y - maximum.y;
                        if (previous_gap > gap) {
                            other->supporting_block = previous;
                            *support = other;
                        }
                    } else {
                        *support = other;
                    }
                }
            }
            if (overlap_x && overlap_y && overlap_z) {
                return other;
            }
        }
        return NULL;
    }

    void MoveBlocksOverBlock(WORLDINFO *opaque_world, PUSH_BLOCK *opaque_block, i32 excluded, NUVEC *delta) {
        WORLDINFO *world = opaque_world;
        PUSH_BLOCK *block = opaque_block;
        NUVEC *position;
        NUVEC box_min;
        NUVEC box_max;
        i32 index;
        if ((block->packed_state_flags & 0x400u) != 0) {
            return;
        }
        position = block->position;
        box_min = block->bounds_min;
        box_max = block->bounds_max;
        box_min.x = position->x + box_min.x;
        box_min.y += position->y;
        box_min.z = position->z + box_min.z;
        box_max.x = position->x + box_max.x;
        box_max.y += position->y;
        box_max.z = position->z + box_max.z;
        for (index = 0; index < world->push_block_count; ++index) {
            PUSH_BLOCK *other;
            NUVEC *other_position;
            NUVEC other_min;
            NUVEC other_max;
            NUVEC test_min;
            NUVEC test_max;
            if (index == excluded) {
                continue;
            }
            other = &world->push_blocks[index];
            if ((other->packed_state_flags & 0x04000000u) != 0 || (other->packed_state_flags & PUSHBLOCK_PUSH_VISIBLE) == 0) {
                continue;
            }
            other_position = other->position;
            if (other_position->y <= position->y) {
                continue;
            }
            other_min = other->bounds_min;
            other_max = other->bounds_max;
            test_min = box_min;
            test_max = box_max;
            test_min.x -= other_max.x;
            test_min.z -= other_max.z;
            test_max.x -= other_min.x;
            test_max.z -= other_min.z;
            if (PushBlockGapEpsilon > 0.0f) {
                test_min.x = PushBlockGapEpsilon + test_min.x;
                test_min.z += PushBlockGapEpsilon;
                test_max.x = test_max.x - PushBlockGapEpsilon;
                test_max.z = test_max.z - PushBlockGapEpsilon;
            }
            if (!(other_position->x >= test_min.x) || !(other_position->x <= test_max.x) || !(other_position->z >= test_min.z) ||
                !(other_position->z <= test_max.z)) {
                continue;
            }
            other->snap_origin = *other_position;
            other_position->x += delta->x;
            other_position->y -= delta->y;
            other->ground_offset -= delta->y;
            other_position->z = delta->z + other_position->z;
            other->packed_state_flags |= 4u;
            if (BlockInBlock(opaque_world, other, index, &other->supporting_block) != NULL) {
                other->packed_state_flags |= 0x400u;
            }
            NuSpecialUpdate(&other->special);
        }
    }

    void MoveBlocks(WORLDINFO *opaque_world, PUSH_BLOCK *opaque_block, i32 index, NUVEC *velocity) {
        PUSH_BLOCK *block = opaque_block;
        NUVEC delta;
        PUSH_BLOCK *hit;
        i32 j;
        delta.x = velocity->x;
        delta.y = 0.0f;
        delta.z = velocity->z;
        block->position->x += delta.x;
        block->position->z += delta.z;
        NuSpecialUpdate(&block->special);
        for (j = 0; j < block->end_position_count; ++j) {
            NUVEC *translation = &NuSpecialGetInstanceMtx(&block->end_position_specials[j])->translation;
            NUVEC position = *block->position;
            translation->x = position.x;
            translation->z = position.z;
            NuSpecialUpdate(&block->end_position_specials[j]);
        }
        if (BlockInBlock(opaque_world, opaque_block, index, &block->supporting_block) != NULL) {
            block->packed_state_flags |= 0x400u;
        } else {
            MoveBlocksOverBlock(opaque_world, opaque_block, index, &delta);
            if (block->pushing_object != NULL && (PushblocksFabs(delta.x) > 0.001f || PushblocksFabs(delta.z) > 0.001f) &&
                NuFmod(GameTimer.time_elapsed, PushRumblePeriod) < PushRumbleWindow) {
                NewRumble(block->pushing_object->player.pad->bound_pad, (f32)((f64)qrand() * 0.000015259021893143654 * (f64)0.05f), 0);
            }
        }
        if ((block->packed_state_flags & 8u) != 0) {
            delta.x = 0.0f;
            delta.y = velocity->y;
            delta.z = 0.0f;
            block->position->y -= delta.y;
            block->ground_offset -= delta.y;
            hit = BlockInBlock(opaque_world, opaque_block, index, &block->supporting_block);
            if (hit != NULL) {
                PUSH_BLOCK *other = hit;
                block->settled_height = other->position->y + other->bounds_max.y;
                block->packed_state_flags |= 0x800u;
            } else {
                MoveBlocksOverBlock(opaque_world, opaque_block, index, &delta);
            }
            NuSpecialUpdate(&block->special);
        }
    }

    i32 TerrainBlockOnBlock(WORLDINFO *opaque_world, PUSH_BLOCK *block, NUVEC *points, f32 *heights) {
        i32 i;
        i32 j;
        if (points == NULL || heights == NULL) {
            return 0;
        }
        WORLDINFO *world = opaque_world;
        heights[0] = -10000.0f;
        heights[1] = -10000.0f;
        heights[2] = -10000.0f;
        heights[3] = -10000.0f;
        for (i = 0; i < world->push_block_count; ++i) {
            PUSH_BLOCK *other = &world->push_blocks[i];
            NUVEC min;
            NUVEC max;
            if (other == block) {
                continue;
            }
            max = min = *other->position;
            min.x -= PushblocksFabs(other->bounds_min.x);
            min.z -= PushblocksFabs(other->bounds_min.z);
            max.x += PushblocksFabs(other->bounds_max.x);
            max.y += PushblocksFabs(other->bounds_max.y);
            max.z += PushblocksFabs(other->bounds_max.z);
            for (j = 0; j < 4; ++j) {
                if (points[j].x > min.x && points[j].x < max.x && points[j].z > min.z && points[j].z < max.z) {
                    heights[j] = max.y;
                }
            }
        }
        return 1;
    }
}

extern "C" i32 OtherBlockInRange(WORLDINFO *opaque_world, PUSH_BLOCK *opaque_block, NUVEC *position, i32 excluded) {
    WORLDINFO *world = opaque_world;
    PUSH_BLOCK *block = opaque_block;
    NUVEC centre;
    f32 radius;
    NuSpecialGetRadius(&block->special, &centre, &radius);
    radius *= radius;
    for (i32 i = 0; i < world->push_block_count; ++i) {
        PUSH_BLOCK *other;
        NUVEC minimum;
        NUVEC maximum;
        f32 other_radius;
        f32 x;
        f32 z;
        f32 sum;
        f32 distance;
        if (i == excluded) {
            continue;
        }
        other = &world->push_blocks[i];
        if ((other->packed_state_flags & PUSHBLOCK_PUSH_VISIBLE) == 0 || (other->packed_state_flags & PUSHBLOCK_PUSH_ACTIVE) == 0 ||
            (other->packed_state_flags & 0x04000000u) != 0) {
            continue;
        }
        if (NuSpecialGetVisibilityFn(&other->special) == 0) {
            continue;
        }
        NuSpecialGetBounds(&other->special, &minimum, &maximum);
        NuSpecialGetRadius(&other->special, &centre, &other_radius);
        centre = *other->position;
        x = centre.x - position->x;
        z = centre.z - position->z;
        sum = x * x + z * z;
        distance = sum - other_radius * other_radius;
        if (distance <= radius || distance <= 0.0f) {
            return 1;
        }
    }
    return 0;
}

extern "C" {

    i32 SnapPosTaken(WORLDINFO *opaque_world, PUSH_BLOCK *block, NUVEC *position, i32 excluded) {
        WORLDINFO *world = opaque_world;
        i32 count = world->push_block_count;
        i32 i;
        for (i = 0; i < count; ++i) {
            PUSH_BLOCK *other;
            f32 x;
            f32 y;
            f32 z;
            if (i == excluded) {
                continue;
            }
            other = &world->push_blocks[i];
            if ((other->packed_state_flags & 0x100u) == 0 && (other->packed_state_flags & 0x200u) == 0 &&
                (other->packed_state_flags & PUSHBLOCK_PROGRESS_STATE) == 0) {
                continue;
            }
            x = other->position->x - position->x;
            y = other->position->y - position->y;
            z = other->position->z - position->z;
            if (x * x + y * y + z * z <= (f64)0.0025000002f) {
                return 1;
            }
        }
        return 0;
    }
}

extern "C" void PushSeekComplete(PUSH_BLOCK *opaque_block, i32 index) {
    PUSH_BLOCK *block = opaque_block;
    block->completed_snap_positions |= (u8)(1 << index);
    block->packed_state_flags &= ~0x200u;
    if ((block->packed_state_flags & 0x20000000u) == 0) {
        block->packed_state_flags |= 0x02000100u;
    }
    if (block->pushing_object != NULL) {
        NewBuzz(block->pushing_object->player.pad->bound_pad, 0.1f, 0);
    }
}

extern "C" void UpdatePushBlocks(void *world_ptr, void *, f32) {
    static f32 snap_time = 0.5f;
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    i32 target_seen = 0;
    i32 index;
    if (world == NULL || world->push_block_count == 0 || world->push_blocks == NULL) {
        return;
    }
    snap_time = 0.25f;
    for (index = 0; index < world->push_block_count; ++index) {
        PUSH_BLOCK *p = &world->push_blocks[index];
        p->push_visible = NuSpecialGetVisibilityFn(&p->special);
        if (p->push_visible == 0) {
            continue;
        }
        GizObstacles_AddTrigger(p->position);
        if (p->flag_000 != 0 && p->flag_007 != 0) {
            p->flag_006 = 0;
            p->flag_007 = 0;
        }
        if (p->flag_007 != 0) {
            p->flag_006 = 1;
        }
        if (p->progress_state != 0 || (p->packed_state_flags & 0x100u) != 0) {
            continue;
        }
        if (p->snap_positions != NULL) {
            f32 z;
            if ((p->packed_state_flags & 0x200u) != 0) {
                if (p->snap_timer <= snap_time) {
                    f32 fraction = p->snap_timer / snap_time;
                    NUVEC *position = p->position;
                    i32 angle = static_cast<i32>(16384.0 + (static_cast<f64>(fraction) * 16384.0 + 49152.0));
                    fraction = NuTrigTable[(angle >> 1) & 0x7fff];
                    position->x = p->snap_origin.x + (p->snap_positions[p->snap_index].x - p->snap_origin.x) * fraction;
                    position->y = p->snap_origin.y + (p->snap_positions[p->snap_index].y - p->snap_origin.y) * fraction;
                    position->z = p->snap_origin.z + (p->snap_positions[p->snap_index].z - p->snap_origin.z) * fraction;
                    NuSpecialUpdate(&p->special);
                    for (i32 j = 0; j < p->end_position_count; ++j) {
                        NUVEC *translation = &NuSpecialGetInstanceMtx(&p->end_position_specials[j])->translation;
                        NUVEC *target = &p->snap_positions[p->snap_index];
                        z = (target->z - p->end_position_origins[j].z) * fraction;
                        f32 x_product = (target->x - p->end_position_origins[j].x) * fraction;
                        translation->x = x_product + p->end_position_origins[j].x;
                        translation->z = p->end_position_origins[j].z + z;
                        NuSpecialUpdate(&p->end_position_specials[j]);
                    }
                    p->snap_timer += FRAMETIME;
                    continue;
                }
                PushSeekComplete(p, p->snap_index);
            } else {
                for (i32 j = 1; j < static_cast<i32>(p->animation_positions); ++j) {
                    NUVEC *position = p->position;
                    f32 x = p->snap_positions[j].x - position->x;
                    f32 y = p->snap_positions[j].y - position->y;
                    z = p->snap_positions[j].z - position->z;
                    f32 y_squared = y * y;

                    if (!(static_cast<f64>(x) * x + y_squared + static_cast<f64>(z) * z <
                          static_cast<f64>(p->snap_distance) * p->snap_distance)) {
                        continue;
                    }
                    if (SnapPosTaken(world, p, &p->snap_positions[j], index) != 0) {
                        continue;
                    }
                    target_seen = 1;
                    if ((p->packed_state_flags & 0x10000000u) != 0 || OtherBlockInRange(world, p, &p->snap_positions[j], index) != 0) {
                        continue;
                    }
                    p->packed_state_flags |= 0x200u;
                    if ((p->packed_state_flags & 0x20000000u) != 0) {
                        p->packed_state_flags |= 0x10000000u;
                    }
                    p->snap_origin.x = position->x;
                    p->snap_origin.z = position->z;
                    for (i32 k = 0; k < p->end_position_count; ++k) {
                        p->end_position_origins[k] = *NuSpecialGetDrawPos(&p->end_position_specials[k]);
                    }
                    p->snap_index = j;
                    p->snap_timer = FRAMETIME;
                    break;
                }
                if (target_seen == 0) {
                    if ((p->packed_state_flags & 0x20000000u) != 0) {
                        p->packed_state_flags &= ~0x10038000u;
                    }
                    if ((p->packed_state_flags & 0x40000000u) == 0) {
                        p->completed_snap_positions = 0;
                    }
                }
            }
        }
        NUVEC *position = p->position;
        if (p->flag_006 == 0 && (((p->packed_state_flags & 2u) != 0 && p->flag_000 == 0) || p->snap_origin.x != position->x ||
                                 p->snap_origin.z != position->z)) {
            p->velocity.x = p->velocity.z = p->target_velocity.x = p->target_velocity.z = 0.0f;
        }
        if (p->flag_000 == 0 && (p->packed_state_flags & 8u) == 0 && p->flag_006 == 0) {
            continue;
        }
        if (p->flag_000 != 0 || p->flag_006 != 0) {
            i32 surface = p->terrain_info[0];
            if (p->terrain_info[1] == surface && p->terrain_info[2] == surface && p->terrain_info[3] == surface) {
                if (static_cast<u32>(surface) <= 31u && (TerSurface[surface].flags & TERSURFACE_PUSH_SLIDE) != 0) {
                    p->packed_state_flags |= 0x40u;
                } else {
                    p->packed_state_flags &= ~0x40u;
                }
            }
            if (p->pushing_object != NULL) {
                if ((p->packed_state_flags & 0x40u) == 0) {
                    p->target_velocity.x = p->target_velocity.z = 0.0f;
                }
                if (PushblocksFabs(p->pushing_object->target_velocity.x) > PushblocksFabs(p->pushing_object->target_velocity.z)) {
                    p->target_velocity.x = FRAMETIME * p->pushing_object->target_velocity.x;
                    p->target_velocity.z = p->velocity.z = 0.0f;
                } else {
                    p->target_velocity.x = p->velocity.x = 0.0f;
                    p->target_velocity.z = FRAMETIME * p->pushing_object->target_velocity.z;
                }
            } else if (p->terrain_info[0] == p->terrain_info[1] && p->terrain_info[0] == p->terrain_info[2] &&
                       p->terrain_info[0] == p->terrain_info[3]) {
                f32 scale = TerSurface[p->terrain_info[0]].movement_scale;
                p->target_velocity.x *= scale;
                p->target_velocity.z *= scale;
            } else {
                p->velocity.z = p->target_velocity.z = p->velocity.x = p->target_velocity.x = 0.0f;
            }
            p->velocity.x = SeekValF(p->velocity.x, p->target_velocity.x, PushVelocitySeekRate);
            p->velocity.z = SeekValF(p->velocity.z, p->target_velocity.z, PushVelocitySeekRate);
            f32 stop_speed = (30.0 / (1.0 / static_cast<f64>(FRAMETIME))) * static_cast<f64>(0.00001f);
            if (p->velocity.x == 0.0f) {
                if (PushblocksFabs(p->velocity.z) <= stop_speed) {
                    p->target_velocity.z = p->velocity.z = 0.0f;
                    p->packed_state_flags &= ~0xc0u;
                }
            } else {
                if (PushblocksFabs(p->velocity.x) <= stop_speed) {
                    p->target_velocity.x = p->velocity.x = 0.0f;
                    p->packed_state_flags &= ~0xc0u;
                }
            }
        }
        if ((p->packed_state_flags & 8u) != 0) {
            p->target_velocity.x = 0.0f;
            p->target_velocity.y = PushFallingSpeed * FRAMETIME;
            p->velocity.x = p->target_velocity.z = 0.0f;
            p->velocity.y = SeekValF(p->velocity.y, p->target_velocity.y, PushVelocitySeekRate);
            p->velocity.z = 0.0f;
        } else {
            p->target_velocity.y = 0.0f;
        }
    }
    for (index = 0; index < world->push_block_count; ++index) {
        PUSH_BLOCK *p = &world->push_blocks[index];
        if (p->push_visible != 0 && (p->packed_state_flags & 0x100u) == 0 && p->progress_state == 0 &&
            (p->packed_state_flags & 0x4000000u) == 0 &&
            (p->flag_000 != 0 || (p->packed_state_flags & 0x8u) != 0 || (p->packed_state_flags & 0x20u) != 0 || p->flag_006 != 0)) {
            MoveBlocks(world, p, index, &p->velocity);
        }
    }
    for (index = 0; index < world->push_block_count; ++index) {
        PUSH_BLOCK *p = &world->push_blocks[index];
        if (p->push_visible == 0 || p->progress_state != 0) {
            continue;
        }
        if (NuSpecialGetVisibilityFn(&p->special) == 0 ||
            (p->flag_000 == 0 && (p->packed_state_flags & 0x4u) == 0 && (p->packed_state_flags & 0x8u) == 0 && p->flag_006 == 0)) {
            continue;
        }
        f32 left = PushblocksFabs(p->bounds_min.x) + PushCornerInset;
        f32 right = PushblocksFabs(p->bounds_max.x) + PushCornerInset;
        f32 back = PushblocksFabs(p->bounds_min.z) + PushCornerInset;
        f32 front = PushblocksFabs(p->bounds_max.z) + PushCornerInset;
        NUVEC corners[4];
        corners[1] = corners[2] = corners[3] = corners[0] = *p->position;
        corners[0].y = (corners[0].y - PushblocksFabs(p->bounds_min.y)) - PushGroundOffset;
        corners[1].y = corners[2].y = corners[3].y = corners[0].y;
        for (i32 j = 0; j < 4; ++j) {
            corners[j].y += 0.025f;
        }
        corners[0].x -= left;
        corners[0].z -= back;
        corners[1].x += right;
        corners[1].z = corners[1].z - back;
        corners[2].x += right;
        corners[2].z += front;
        corners[3].x -= left;
        corners[3].z += front;
        PlatOnOff(p->platform_id, 0);
        bool platforms_off = p->supporting_block != NULL || p->previous_supporting_block != NULL;
        f32 heights[4];
        if (!platforms_off) {
            heights[0] = GameShadow(NULL, &corners[0], 0.1f, -1);
            p->terrain_info[0] = static_cast<i8>(ShadowInfo());
            p->extra_terrain_info.bytes[0] = static_cast<i8>(EShadowInfo());
            heights[1] = GameShadow(NULL, &corners[1], 0.1f, -1);
            p->terrain_info[1] = static_cast<i8>(ShadowInfo());
            p->extra_terrain_info.bytes[1] = static_cast<i8>(EShadowInfo());
            heights[2] = GameShadow(NULL, &corners[2], 0.1f, -1);
            p->terrain_info[2] = static_cast<i8>(ShadowInfo());
            p->extra_terrain_info.bytes[2] = static_cast<i8>(EShadowInfo());
            heights[3] = GameShadow(NULL, &corners[3], 0.1f, -1);
        } else {
            NewTerrPlatformsOff();
            heights[0] = GameShadow(NULL, &corners[0], 0.1f, -1);
            p->terrain_info[0] = static_cast<i8>(ShadowInfo());
            p->extra_terrain_info.bytes[0] = static_cast<i8>(EShadowInfo());
            NewTerrPlatformsOff();
            heights[1] = GameShadow(NULL, &corners[1], 0.1f, -1);
            p->terrain_info[1] = static_cast<i8>(ShadowInfo());
            p->extra_terrain_info.bytes[1] = static_cast<i8>(EShadowInfo());
            NewTerrPlatformsOff();
            heights[2] = GameShadow(NULL, &corners[2], 0.1f, -1);
            p->terrain_info[2] = static_cast<i8>(ShadowInfo());
            p->extra_terrain_info.bytes[2] = static_cast<i8>(EShadowInfo());
            NewTerrPlatformsOff();
            heights[3] = GameShadow(NULL, &corners[3], 0.1f, -1);
        }
        p->terrain_info[3] = static_cast<i8>(ShadowInfo());
        p->extra_terrain_info.bytes[3] = static_cast<i8>(EShadowInfo());
        PlatOnOff(p->platform_id, 1);
        BlockInBlock(world, p, index, &p->supporting_block);
        struct pushblock_s *below = p->supporting_block;
        if (below != NULL || p->previous_supporting_block != NULL) {
            p->previous_supporting_block = below;
            f32 support[4];
            TerrainBlockOnBlock(world, p, corners, support);
            for (i32 j = 0; j < 4; ++j) {
                if (support[j] != -10000.0f) {
                    heights[j] = support[j];
                }
            }
        } else {
            p->previous_supporting_block = NULL;
        }
        NUVEC *position = p->position;
        f32 ground = p->ground_height;
        if ((heights[0] < ground - PushBlockGapEpsilon && heights[1] < ground - PushBlockGapEpsilon &&
             heights[2] < ground - PushBlockGapEpsilon && heights[3] < ground - PushBlockGapEpsilon) ||
            (heights[0] > ground + PushBlockGapEpsilon && heights[1] > ground + PushBlockGapEpsilon &&
             heights[2] > ground + PushBlockGapEpsilon && heights[3] > ground + PushBlockGapEpsilon)) {
            f32 height = ((heights[0] + heights[1]) + heights[2] + heights[3]) * 0.25 + PushBlockGapEpsilon;
            p->ground_height = height;
            p->ground_offset = (position->y + p->bounds_min.y) - height;
            p->packed_state_flags |= 8u;
        }
        if (below != NULL) {
            p->ground_height = below->bounds_max.y + position->y;
            p->ground_offset = (p->bounds_min.y + position->y) - p->ground_height;
        }
        if (p->ground_offset > PushBlockGapEpsilon + 0.0) {
            p->packed_state_flags |= 8u;
        } else if ((p->packed_state_flags & 8u) != 0) {
            p->settled_height = p->ground_height;
            p->packed_state_flags = (p->packed_state_flags & ~8u) | 0x800u;
        }
        i32 safe = 0;
        for (i32 j = 0; j < 4; ++j) {
            if (p->extra_terrain_info.bytes[j] == 8 || p->terrain_info[j] == 14) {
                ++safe;
            }
        }
        if (safe < 4) {
            p->packed_state_flags |= 0x400u;
        }
    }
    for (index = 0; index < world->push_block_count; ++index) {
        PUSH_BLOCK *p = &world->push_blocks[index];
        if (p->push_visible == 0 || p->progress_state != 0 || (p->packed_state_flags & 0x100u) != 0) {
            continue;
        }
        if ((p->packed_state_flags & 0x400u) == 0 && (p->packed_state_flags & 1u) != 0) {
            GameAudio_PlaySfx(72, p->position, GameAudio_GetPlrSfxBits(p->pushing_object), 0);
        }
        const u32 snapped = (p->packed_state_flags >> 10) & 1;
        if (snapped != 0 || (p->packed_state_flags & 0x800u) != 0) {
            NUVEC *position = p->position;
            if (snapped != 0) {
                position->x = p->snap_origin.x;
                position->z = p->snap_origin.z;
                p->extra_terrain_info.word = p->previous_extra_terrain_info;
                p->packed_state_flags &= ~0xc0u;
                p->velocity.z = p->velocity.x = p->target_velocity.z = p->target_velocity.x = 0.0f;
                NuSpecialUpdate(&p->special);
                for (i32 j = 0; j < p->end_position_count; ++j) {
                    if (0 != NuSpecialExistsFn(&p->end_position_specials[j])) {
                        NUVEC *translation = &NuSpecialGetInstanceMtx(&p->end_position_specials[j])->translation;
                        if (translation != NULL) {
                            translation->x = p->snap_origin.x;
                            translation->z = p->snap_origin.z;
                            NuSpecialUpdate(&p->end_position_specials[j]);
                        }
                    }
                }
                p->packed_state_flags &= ~0x401u;
            }
            if ((p->packed_state_flags & 0x800u) != 0) {
                p->velocity.y = p->target_velocity.y = 0.0f;
                p->packed_state_flags &= ~0x808u;
                f32 settled = p->settled_height;
                p->ground_height = settled;
                f32 settled_y = settled - p->bounds_min.y;
                position->y = settled_y;
                p->ground_offset = (settled_y + p->bounds_min.y) - p->ground_height;
                NuSpecialUpdate(&p->special);
            }
        } else if ((p->packed_state_flags & 1u) != 0) {
            if ((p->packed_state_flags & 2u) == 0 && p->pushing_object != NULL) {
                GameAudio_PlaySfx(71, &p->pushing_object->collision_position, GameAudio_GetPlrSfxBits(p->pushing_object), 0);
            }
            if (PushBlockHintId != -1 && p->pushing_object != NULL && (p->pushing_object->flags_1fc_word & APIOBJECT_FLAG_IN_USE) != 0 &&
                (p->pushing_object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                Hint_SetComplete(PushBlockHintId);
            }
        }
    }
    for (index = 0; index < world->push_block_count; ++index) {
        PUSH_BLOCK *p = &world->push_blocks[index];
        if (p->push_visible == 0) {
            continue;
        }
        if (p->pushing_object != NULL) {
            if (p->platform_id != -1 && (p->packed_state_flags & 9u) != 0) {
                p->pushing_object->flags_ef0 |= APIOBJECT_IGNORE_SHOVE_SYSTEM;
                AddShoveObject(&p->special, static_cast<i16>(p->platform_id));
            } else {
                p->pushing_object->flags_ef0 &= ~APIOBJECT_IGNORE_SHOVE_SYSTEM;
            }
        }
        if ((p->packed_state_flags & 0x20u) == 0 && (p->packed_state_flags & 0x200u) == 0) {
            i32 safe = 0;
            for (i32 j = 0; j < 4; ++j) {
                if (p->extra_terrain_info.bytes[j] == 8 || p->terrain_info[j] == 14) {
                    ++safe;
                }
            }
            if (safe == 4) {
                p->previous_extra_terrain_info = p->extra_terrain_info.word;
                p->snap_origin = *p->position;
            }
        }
        p->packed_state_flags = (p->packed_state_flags & ~2u) | ((p->packed_state_flags & 1u) << 1);
        p->packed_state_flags = (p->packed_state_flags & ~0x15u) | ((8u & p->packed_state_flags) << 1);
        p->pushing_object = NULL;
    }
}

extern "C" PUSH_BLOCK *NearestPushBlock(WORLDINFO *opaque_world, NUVEC *position, f32 range) {
    WORLDINFO *world = opaque_world;
    if (world == NULL || position == NULL) {
        return NULL;
    }
    NUVEC minimum = {position->x - range, position->y - range, position->z - range};
    NUVEC maximum = {position->x + range, position->y + range, position->z + range};
    PUSH_BLOCK *nearest = NULL;
    f32 nearest_distance = 1000000000.0f;
    PUSH_BLOCK *block = world->push_blocks;
    for (i32 index = 0; index < world->push_block_count; ++index, ++block) {
        if ((block->packed_state_flags & PUSHBLOCK_PUSH_VISIBLE) == 0 || (block->packed_state_flags & PUSHBLOCK_PUSH_ACTIVE) == 0 ||
            (block->packed_state_flags & 0x100u) != 0) {
            continue;
        }
        NUVEC *candidate = block->position;
        if (candidate->x < minimum.x || candidate->x > maximum.x || candidate->z < minimum.z || candidate->z > maximum.z ||
            candidate->y < minimum.y || candidate->y > maximum.y) {
            continue;
        }
        f32 distance = NuVecDistSqr(position, candidate, NULL);
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = block;
        }
    }
    return nearest;
}

extern "C" {

    i32 Push_UpdateHints(HINT *hint) {
        i32 index;
        if (WORLD->area != NULL && WORLD->area == HUB_ADATA) {
            return 0;
        }
        if (LEGOACT_PUSH == -1) {
            return 0;
        }
        for (index = 0; index < 8; ++index) {
            if (Player[index] != NULL && (Player[index]->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 &&
                Player[index]->character_model->model_data_b[LEGOACT_PUSH] != NULL &&
                NearestPushBlock(WORLD, &Player[index]->collision_position, 2.0f) != NULL) {
                return 1;
            }
        }
        return 0;
    }
}

static void *PushBlocks_ReserveBufferSpace(void *world_ptr) {
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    LEVELDATA *level = world->current_level;
    world->push_blocks = NULL;
    world->push_block_count = 0;
    if (level->max_pushblocks > 0) {
        world->giz_buffer.addr = (world->giz_buffer.addr + 3u) & ~3u;
        world->push_blocks = static_cast<PUSH_BLOCK *>(world->giz_buffer.void_ptr);
        world->giz_buffer.addr += level->max_pushblocks * sizeof(PUSH_BLOCK);
    }
    return world->push_blocks;
}

static void Push_Reset(void *world, void *, void *progress) {
    ResetPushProgress(static_cast<WORLDINFO *>(world), progress);
}

static void Push_Activate(GIZMO *gizmo, i32 active) {
    PUSH_BLOCK *block;
    WORLDINFO *world;
    i32 index;
    if (gizmo != NULL) {
        block = gizmo->push_block;
        block->push_active = active != 0;
        if (active != 0) {
            world = WORLD;
            for (index = 0; index < world->push_block_count; ++index) {
                if (block == &world->push_blocks[index]) {
                    break;
                }
            }
            if (index < world->push_block_count) {
                ResetSinglePushBlock(world, block, index);
            }
            block->push_visible = 1;
        }
    }
}

static void Push_SetVisibility(GIZMO *gizmo, i32 visible) {
    PUSH_BLOCK *block = gizmo->push_block;
    block->push_visible = visible != 0;
    NuSpecialSetVisibility(&block->special, visible);
    for (i32 index = 0; index < block->end_position_count; ++index) {
        NuSpecialSetVisibility(&block->end_position_specials[index], block->push_visible);
    }
}

static i32 Push_GetMaxGizmos(void *world_ptr) {
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    return world != NULL ? world->current_level->max_pushblocks : 0;
}

static void Push_AddGizmos(void *system, i32 type_id, void *world_ptr, void *) {
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    for (i32 index = 0; index < world->push_block_count; ++index) {
        if (NuStrLen(world->push_blocks[index].name) != 0) {
            AddGizmo(system, type_id, NULL, &world->push_blocks[index]);
        }
    }
}

/* Whether the block completed the snap position of an output (0: any), -1 without a block. */
i32 PushBlock_GetOutput(PUSH_BLOCK *block, i32 output_index) {
    if (block != NULL) {
        if (output_index == 0) {
            return block->completed_snap_positions != 0;
        }
        if ((block->completed_snap_positions & (u8)(1 << output_index)) != 0) {
            return 1;
        }
        return 0;
    }
    return -1;
}

static char *GizPush_GetGizmoName(GIZMO *gizmo) {
    if (gizmo != NULL) {
        return gizmo->push_block->name;
    }
    return NULL;
}

static i32 GizPush_GetOutput(GIZMO *gizmo, i32 output_index, i32) {
    PUSH_BLOCK *block = gizmo->push_block;
    if (block != NULL) {
        return (output_index == 0 && block->completed_snap_positions != 0) ||
               (output_index != 0 && (block->completed_snap_positions & (1 << output_index)) != 0);
    }
    return 0;
}

static char outputName[13] = "Any Complete";
extern "C" {
    u16 PushBlockFacingTolerance = 910;
    f32 PushRumbleWindow = 0.1f;
    f32 PushRumblePeriod = 0.25f;
    f32 PushFallingSpeed = 10.0f;
    f32 PushVelocitySeekRate = 1.0f;
    f32 PushGroundOffset = -0.001f;
    f32 PushCornerInset = -0.006f;
    char *PushBlocksName = "PushBlocks";
    f32 PushInitGroundOffset = -0.001f;
    static f32 PushInitCornerInset = -0.006f;
}

static char *GizPush_GetOutputName(GIZMO *gizmo, i32 output_index) {
    PUSH_BLOCK *block = gizmo->push_block;
    if (output_index < 0 || output_index > block->output_count) {
        return NULL;
    }
    if (output_index == 0) {
        return const_cast<char *>("Any Complete");
    }
    NuIToA(output_index, outputName, 10);
    NuStrCat(outputName, " Complete");
    return outputName;
}

static i32 GizPush_GetNumOutputs(GIZMO *gizmo) {
    return gizmo->push_block->output_count;
}

static void *Push_AllocateProgressData(VARIPTR *buffer, VARIPTR *end) {
    return GizmoBufferAlloc(buffer, end, 0x24c);
}

static void Push_ClearProgress(void *, void *progress_ptr) {
    PUSHPROGRESS *progress = static_cast<PUSHPROGRESS *>(progress_ptr);
    if (progress != NULL) {
        // Each mask is a bit array of one word (16 blocks).
        for (i32 i = 0; i < 1; ++i) {
            progress->state_mask[i] = 0;
        }
        for (i32 i = 0; i < 1; ++i) {
            progress->visible_mask[i] = ~0u;
        }
        for (i32 i = 0; i < 1; ++i) {
            progress->position_mask[i] = 0;
        }
        NuMemSet128(progress->positions, 0, 0);
    }
}

static void Push_StoreProgress(void *world_ptr, void *, void *progress_ptr) {
    PUSHPROGRESS *progress = static_cast<PUSHPROGRESS *>(progress_ptr);
    if (progress == NULL) {
        return;
    }
    Push_ClearProgress(world_ptr, progress);
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    if (world == NULL || world->push_blocks == NULL) {
        return;
    }
    PUSH_BLOCK *block = world->push_blocks;
    for (i32 index = 0; index < world->push_block_count && index < 16; ++index, ++block) {
        const i32 word = index / 32;
        const u32 mask = 1u << (index & 31);
        if ((block->packed_state_flags & PUSHBLOCK_PUSH_VISIBLE) == 0) {
            progress->visible_mask[word] &= ~mask;
        }
        if ((block->packed_state_flags & PUSHBLOCK_PROGRESS_STATE) != 0) {
            progress->state_mask[word] |= mask;
        }
        if (NuSpecialExistsFn(&block->special) != 0) {
            progress->positions[index] = NuSpecialGetInstanceMtx(&block->special)->translation;
        } else {
            progress->positions[index] = v000;
        }
        for (i32 end = 0; end < block->end_position_count; ++end) {
            nuhspecial_s *special = &block->end_position_specials[end];
            if (special != NULL) {
                if (NuSpecialExistsFn(special) != 0) {
                    progress->end_positions[end][index] = NuSpecialGetInstanceMtx(special)->translation;
                } else {
                    progress->end_positions[end][index] = v000;
                }
            }
        }
        progress->position_mask[word] |= mask;
    }
}

static i32 edpush_Load(void *world_ptr, void *) {
    static i32 version = -1;
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    if (world->push_block_count == 0) {
        version = EdFileReadInt();
        world->push_block_count = EdFileReadInt();
        i32 file_index = 0;
        i32 valid_count = 0;
        char special_name[256];
        i32 length;
        for (; file_index < world->push_block_count; ++file_index) {
            PUSH_BLOCK *block = &world->push_blocks[valid_count];
            i32 missing = 0;
            memset(special_name, 0, sizeof(special_name));
            length = EdFileReadChar();
            EdFileRead(special_name, length);
            if (Gizmo_FindNuSpecial(world->current_gscn, &block->special, special_name, 1, world->gizmo_sys,
                                    const_cast<char *>("PushBlock"), block->name) == 0) {
                missing = 1;
            } else {
                NuStrCpy(block->name, NuSpecialGetName(&block->special));
            }
            block->snap_distance = EdFileReadFloat();
            block->packed_state_flags &= ~0x04000000u;
            if (EdFileReadChar() != 0) {
                block->packed_state_flags |= 0x04000000u;
            }
            block->packed_state_flags &= ~0x08000000u;
            if (EdFileReadChar() != 0) {
                block->packed_state_flags |= 0x08000000u;
            }
            block->packed_state_flags &= ~PUSHBLOCK_X_AXIS_ONLY;
            if (EdFileReadChar() != 0) {
                block->packed_state_flags |= PUSHBLOCK_X_AXIS_ONLY;
            }
            block->packed_state_flags &= ~PUSHBLOCK_Z_AXIS_ONLY;
            if (EdFileReadChar() != 0) {
                block->packed_state_flags |= PUSHBLOCK_Z_AXIS_ONLY;
            }
            if (version >= 4) {
                block->packed_state_flags &= ~0x20000000u;
                if (EdFileReadChar() != 0) {
                    block->packed_state_flags |= 0x20000000u;
                }
                block->packed_state_flags &= ~0x40000000u;
                if (EdFileReadChar() != 0) {
                    block->packed_state_flags |= 0x40000000u;
                }
            }
            if (version >= 5) {
                block->packed_state_flags &= ~PUSHBLOCK_NO_NEGATIVE_PUSH;
                if (EdFileReadChar() != 0) {
                    block->packed_state_flags |= PUSHBLOCK_NO_NEGATIVE_PUSH;
                }
                block->packed_state_flags &= ~PUSHBLOCK_NO_POSITIVE_PUSH;
                if (EdFileReadChar() != 0) {
                    block->packed_state_flags |= PUSHBLOCK_NO_POSITIVE_PUSH;
                }
            }
            block->end_position_count = 0;
            if (version >= 3) {
                const u8 count = static_cast<u8>(EdFileReadChar());
                block->end_position_count = count;
                for (i32 index = 0; index < count; ++index) {
                    memset(special_name, 0, sizeof(special_name));
                    length = EdFileReadChar();
                    EdFileRead(special_name, length);
                    special_name[16] = '\0';
                    if (Gizmo_FindNuSpecial(world->current_gscn, &block->end_position_specials[index], special_name, 1, world->gizmo_sys,
                                            const_cast<char *>("PushBlockLinkObject"), block->name) == 0) {
                        --block->end_position_count;
                    }
                }
            }
            if (missing == 0) {
                ++valid_count;
            }
        }
        world->push_block_count = valid_count;
        return 1;
    }
    return 0;
}

static i32 Pushblocks_BoltHitPlat(void *world_ptr, void *blocks_ptr, BOLT *bolt, u8 *) {
    WORLDINFO *world = static_cast<WORLDINFO *>(world_ptr);
    PUSH_BLOCK *block = static_cast<PUSH_BLOCK *>(blocks_ptr);
    if (block != NULL) {
        for (i32 index = 0; index < world->push_block_count; ++index, ++block) {
            if ((block->packed_state_flags & PUSHBLOCK_PUSH_VISIBLE) == 0 || (block->packed_state_flags & PUSHBLOCK_PUSH_ACTIVE) == 0 ||
                (block->packed_state_flags & PUSHBLOCK_PROGRESS_STATE) != 0) {
                continue;
            }
            i32 platform = FindPlatInst(NuSpecialGetInstanceix(&block->special));
            if (platform == -1 || platform != bolt->hit_platform) {
                continue;
            }
            if (bolt->owner != NULL) {
                NUVEC direction;
                NuVecSub(&direction, &bolt->owner->collision_position, block->position);
                if (direction.x == direction.z) {
                    if (direction.x < 0.0f) {
                        direction.x = -(static_cast<f64>(qrand()) * 0.000015259021893143654);
                        direction.z = -(static_cast<f64>(qrand()) * 0.000015259021893143654);
                    } else {
                        direction.x = static_cast<f64>(qrand()) * 0.000015259021893143654;
                        direction.z = static_cast<f64>(qrand()) * 0.000015259021893143654;
                    }
                }
                if (PushblocksFabs(direction.x) > PushblocksFabs(direction.z)) {
                    direction.z = 0.0f;
                } else {
                    direction.x = 0.0f;
                }
                NuVecNorm(&direction, &direction);
                KnockPushBlock(block, &direction);
            }
            return 1;
        }
    }
    return 0;
}

i32 pushblock_gizmotype_id = 0;

extern "C" ADDGIZMOTYPE *Push_RegisterGizmo(i32 type_id) {
    static ADDGIZMOTYPE addtype = {0};
    char *name = PushBlocksName;
    addtype = Default_ADDGIZMOTYPE;
    addtype.name = name;
    addtype.prefix = const_cast<char *>("");
    addtype.fns.options = 0x24c;
    addtype.fns.get_max_gizmos_fn = Push_GetMaxGizmos;
    addtype.fns.add_gizmos_fn = reinterpret_cast<void *>(Push_AddGizmos);
    addtype.fns.early_update_fn = NULL;
    addtype.fns.late_update_fn = UpdatePushBlocks;
    addtype.fns.draw_fn = NULL;
    addtype.fns.panel_draw_fn = NULL;
    addtype.fns.get_gizmo_name_fn = reinterpret_cast<char *(*)(struct gizmo_s *)>(GizPush_GetGizmoName);
    addtype.fns.get_output_fn = reinterpret_cast<i32 (*)(struct gizmo_s *, i32, i32)>(GizPush_GetOutput);
    addtype.fns.get_output_name_fn = reinterpret_cast<char *(*)(struct gizmo_s *, i32)>(GizPush_GetOutputName);
    addtype.fns.get_num_outputs_fn = reinterpret_cast<void *>(GizPush_GetNumOutputs);
    addtype.fns.activate_fn = reinterpret_cast<void (*)(struct gizmo_s *, i32)>(Push_Activate);
    addtype.fns.set_visibility_fn = reinterpret_cast<void (*)(struct gizmo_s *, i32)>(Push_SetVisibility);
    addtype.fns.get_visibility_fn = NULL;
    addtype.fns.get_pos_fn = NULL;
    addtype.fns.using_special_fn = NULL;
    addtype.fns.bolt_hit_plat_fn = Pushblocks_BoltHitPlat;
    addtype.fns.get_best_bolt_target_fn = NULL;
    addtype.fns.bolt_hit_fn = NULL;
    addtype.fns.allocate_progress_data_fn = Push_AllocateProgressData;
    addtype.fns.clear_progress_fn = Push_ClearProgress;
    addtype.fns.store_progress_fn = Push_StoreProgress;
    addtype.fns.reset_fn = Push_Reset;
    addtype.fns.reserve_buffer_space_fn = PushBlocks_ReserveBufferSpace;
    addtype.fns.load_fn = edpush_Load;
    addtype.fns.post_load_fn = NULL;
    addtype.fns.add_level_sfx_fn = NULL;
    pushblock_gizmotype_id = type_id;
    return &addtype;
}

extern "C" void ResetSinglePushBlockHeight(WORLDINFO *world, struct pushblock_s *opaque, i32 index) {
    PUSH_BLOCK *block = opaque;
    BlockInBlock(world, block, index, &block->supporting_block);
    if (block->supporting_block != NULL) {
        PUSH_BLOCK *support = block->supporting_block;
        block->ground_height = support->position->y + support->bounds_max.y + PushBlockGapEpsilon;
    }
    f32 height = block->bounds_min.y + block->position->y;
    height -= block->ground_height;
    block->ground_offset = height;
    if (height > (f64)PushBlockGapEpsilon + 0.0) {
        block->position->y -= height;
        block->ground_offset = 0.0f;
    }
}

extern "C" {
    i32 pushposincrease = 0;
}

extern "C" void GizmoPushBlockInitAndReset(WORLDINFO *opaque, void *progress) {
    WORLDINFO *world = opaque;
    NUMTX evaluated;
    NUVEC centre;
    NUVEC corners[4];
    world->push_block_position_count = 0;
    RunOutOfPosTabSpace = 0;
    pushposincrease = 0;
    VARIPTR *buffer = &world->giz_buffer;
    world->push_block_positions = static_cast<NUVEC *>(buffer->void_ptr);
    world->giz_buffer.addr = (buffer->addr + world->current_level->max_pushblock_endpos * sizeof(NUVEC) + 3) & ~3u;
    PUSH_BLOCK *block = world->push_blocks;
    ResetPushProgress(opaque, progress);
    for (i32 index = 0; index < world->push_block_count; ++block, ++index) {
        block->animation_positions = 0;
        NUINSTANIM *animation = static_cast<NUINSTANIM *>(NuSpecialGetInstAnim(&block->special));
        if (animation != NULL) {
            i32 end_frame = static_cast<i32>(NuAnimEndFrameOld(block->special.scene->instance_animation_data[animation->animation_index]));
            block->animation_positions = end_frame;
            block->output_count = static_cast<u8>(block->animation_positions);
            i32 required = world->push_block_position_count + block->animation_positions;
            if (required > world->current_level->max_pushblock_endpos) {
                if (RunOutOfPosTabSpace != 0) {
                    pushposincrease += block->animation_positions;
                } else {
                    RunOutOfPosTabSpace = 1;
                    pushposincrease += required - world->current_level->max_pushblock_endpos;
                }
            }
            if (block->animation_positions > 0 && RunOutOfPosTabSpace == 0) {
                block->snap_positions = &world->push_block_positions[world->push_block_position_count];
                f32 frame = 1.0f;
                for (i32 position = 0; position < static_cast<i32>(block->animation_positions); ++position, frame += 1.0) {
                    EvalAnim(&block->special, frame, &evaluated, 0);
                    block->snap_positions[position] = evaluated.translation;
                    evaluated = *NuSpecialGetMtx(&block->special);
                    block->snap_positions[position].x += evaluated.m30;
                    block->snap_positions[position].y += evaluated.m31;
                    block->snap_positions[position].z += evaluated.m32;
                    ++world->push_block_position_count;
                }
            }
        }
        ResetSinglePushBlock(opaque, block, index);
    }
    block = world->push_blocks;
    for (i32 index = 0; index < world->push_block_count; ++index, ++block) {
        centre = *block->position;
        block->velocity = v000;
        block->target_velocity = v000;
        block->snap_origin = centre;
        f32 left = PushblocksFabs(block->bounds_min.x) + PushInitCornerInset;
        f32 right = PushblocksFabs(block->bounds_max.x) + PushInitCornerInset;
        f32 back = PushblocksFabs(block->bounds_min.z) + PushInitCornerInset;
        f32 front = PushblocksFabs(block->bounds_max.z) + PushInitCornerInset;
        corners[1] = corners[2] = corners[3] = corners[0] = centre;
        corners[0].y = (corners[0].y - PushblocksFabs(block->bounds_min.y)) - PushInitGroundOffset;
        corners[1].y = corners[2].y = corners[3].y = corners[0].y;
        for (i32 corner = 0; corner < 4; ++corner) {
            corners[corner].y += 0.025f;
        }
        corners[0].x -= left;
        corners[0].z -= back;
        corners[1].x += right;
        corners[1].z -= back;
        corners[2].x += right;
        corners[2].z += front;
        corners[3].x -= left;
        corners[3].z += front;
        PlatOnOff(block->platform_id, 0);
        NewTerrPlatformsOff();
        f32 height0 = GameShadow(NULL, &corners[0], 0.1f, -1);
        block->terrain_info[0] = static_cast<i8>(ShadowInfo());
        block->extra_terrain_info.bytes[0] = static_cast<i8>(EShadowInfo());
        NewTerrPlatformsOff();
        f32 height1 = GameShadow(NULL, &corners[1], 0.1f, -1);
        block->terrain_info[1] = static_cast<i8>(ShadowInfo());
        block->extra_terrain_info.bytes[1] = static_cast<i8>(EShadowInfo());
        NewTerrPlatformsOff();
        f32 height2 = GameShadow(NULL, &corners[2], 0.1f, -1);
        block->terrain_info[2] = static_cast<i8>(ShadowInfo());
        block->extra_terrain_info.bytes[2] = static_cast<i8>(EShadowInfo());
        NewTerrPlatformsOff();
        f32 height3 = GameShadow(NULL, &corners[3], 0.1f, -1);
        block->terrain_info[3] = static_cast<i8>(ShadowInfo());
        block->extra_terrain_info.bytes[3] = static_cast<i8>(EShadowInfo());
        PlatOnOff(block->platform_id, 1);
        if (height0 == height1 && height1 == height2 && height2 == height3) {
            NewTerrPlatformsOff();
            centre.y = GameShadow(NULL, &centre, 5.0f, -1);
            if (centre.y == 2000000.0) {
                centre.y = 0.0f;
            }
            block->ground_height = centre.y;
        } else {
            block->ground_height = (height0 + height1 + height2 + height3) * 0.25;
        }
        block->previous_extra_terrain_info = block->extra_terrain_info.word;
    }
    for (i32 index = 0; index < world->push_block_count; ++index) {
        ResetSinglePushBlockHeight(opaque, &world->push_blocks[index], index);
    }
}
