#include <new>
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/charpivot.h"
#include "legoapi/items/base/animpacket.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/utilities.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static CHARPIVOT *CharPivot = 0;

void CharPivot_Init(CHARPIVOT *table) {
    CharPivot = table;
    if (table != NULL) {
        for (; table->name != NULL; ++table) {
            table->character_id = (i16)CharIDFromName(table->name);
        }
    }
}

void CharPivot_Check(GAMEOBJECT *object, NUVEC *velocity) {
    CHARPIVOT *pivot;
    CHARACTER_MODEL_LAYERS *model;
    f32 *frame;
    i32 rotation;
    NUVEC point;
    NUVEC offset;
    NUVEC previous_point;

    if (object->movement_angle == object->previous_movement_angle || CharPivot == NULL) {
        return;
    }
    for (pivot = CharPivot; pivot->name != NULL; ++pivot) {
        if (object->id != pivot->character_id) {
            continue;
        }
        if (pivot->animation != -1) {
            frame = AnimPlaying(&object->anim_packet, pivot->animation, 1, 1);
            if (frame == NULL || !(*frame >= pivot->start_frame) || !(*frame <= pivot->end_frame)) {
                continue;
            }
        }
        if (pivot->point_of_interest == -1) {
            object->movement_angle = object->previous_movement_angle;
            object->movement_facing_angle = object->previous_movement_angle;
            object->facing_angle = object->previous_movement_angle;
        } else {
            model = object->character_model;
            if (model->points_of_interest[pivot->point_of_interest] != NULL) {
                rotation = RotDiff(object->previous_movement_angle, object->movement_angle);
                point = object->player.locator_matrices[pivot->point_of_interest].translation;
                NuVecSub(&offset, &point, &object->position);
                NuVecRotateY(&previous_point, &offset, -rotation);
                NuVecAdd(&previous_point, &previous_point, &object->start_position);
                NuVecSub(&offset, &point, &previous_point);
                NuVecScale(&offset, &offset, 1.0f / FRAMETIME);
                velocity->x -= offset.x;
                velocity->z -= offset.z;
            }
        }
        return;
    }
}
