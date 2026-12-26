#include <new>
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/motion.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/props/objects/legoapi_signal.h"
#include "legoapi/render/fx.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

void SuitBlowupCode(WORLDINFO *world, GAMEOBJECT *object) {
    GIZMOBLOWUP *candidates[256];
    GIZMOBLOWUP *blowup;
    NUVEC minimum;
    NUVEC maximum;
    i32 count;
    i32 index;
    f32 remaining;
    if (object->player.character_context == CHARACTER_CONTEXT_SONAR) {
        if (object->character_model->model_data_b[object->player.context_animation] != NULL &&
            AnimPlaying(&object->anim_packet, object->player.context_animation, 1, 0) == NULL) {
            return;
        }
        object->player.context_timer += FRAMETIME;
        if ((f64)object->player.context_duration < (f64)0.2f && (object->player.pad->buttons_held & GAMEPAD_SPECIAL) != 0) {
            object->player.context_duration = 0.2f;
        }
        remaining = object->player.context_duration - FRAMETIME;
        object->player.context_duration = remaining;
        if (remaining <= 0.0f) {
            object->player.character_context = CHARACTER_CONTEXT_NONE;
            return;
        }
        if (!(object->player.context_timer >= 0.5f)) {
            return;
        }
        blowup = world->gizmo_blowups;
        if (blowup == NULL) {
            return;
        }
        count = 0;
        minimum.x = object->collision_position.x - 3.0;
        minimum.y = object->collision_position.y - 3.0;
        minimum.z = object->collision_position.z - 3.0;
        maximum.x = object->collision_position.x + 3.0;
        maximum.y = object->collision_position.y + 3.0;
        maximum.z = object->collision_position.z + 3.0;
        for (index = 0; index < world->gizmo_blowup_count; ++index, ++blowup) {
            const u32 status = blowup->status_flags;
            u32 draw;
            if ((status & BLOWUP_STATUS_BLOWN_UP) != 0 || (status & BLOWUP_STATUS_ACTIVE) == 0 || (status & BLOWUP_STATUS_VISIBLE) == 0) {
                continue;
            }
            draw = blowup->draw_flags;
            if ((draw & BLOWUP_OPTION_CARRIED_ONLY) == 0 || ((draw & BLOWUP_OPTION_SHADOW_MODE_ONLY) != 0 && ShadowMode == 0)) {
                continue;
            }
            if (blowup->mid_position.x < minimum.x || blowup->mid_position.x > maximum.x || blowup->mid_position.z < minimum.z ||
                blowup->mid_position.z > maximum.z || blowup->mid_position.y < minimum.y || blowup->mid_position.y > maximum.y) {
                continue;
            }
            if (!(NuVecDistSqr(&blowup->mid_position, &object->collision_position, NULL) > 9.0f) && count < 256) {
                candidates[count++] = blowup;
            }
        }
        if (count > 0 && ParticlesPerSecond(5.0f, FRAMETIME) > 0) {
            GizmoBlowupBlowup(candidates[qrand() / (65535 / count + 1)], 1, BLOWUP_HIT_SIGNAL, 1, NULL, 1);
        }
    } else {
        if (object->ground_flags != 0 && ObjLandReady(object) != 0 && (object->player.pad->buttons_held & GAMEPAD_SPECIAL) != 0) {
            object->player.character_context = CHARACTER_CONTEXT_SONAR;
            object->player.context_timer = 0.0f;
            object->player.context_animation = ACTION_SONAR;
            object->player.context_duration = 0.3f;
        }
    }
}
