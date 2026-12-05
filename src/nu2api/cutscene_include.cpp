#include "legoapi/characters/motion/move.h"
#include "legoapi/cutscenes/gcutscn.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nucore/nuanim3.h"
#include "nu2api/nucore/nuanimdata.h"
#include "nu2api/nucore/nugcutscene.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"
#include <string.h>
#include "globals.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/lib/camera.h"
#include "legoapi/render/fx.h"
#include "legoapi/text_tables.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/cutscene_include.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/NuMotionAccumFilter.h"
#include "nu2api/nucore/nucore_includes.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nucore/nuthread.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/numath/nuang.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/nuquat.h"
#include <stdio.h>
#include <float.h>
#include "legoapi/legoapi_types.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nufile/nufpar.h"
#include "nu2api/nustencilshadows_PC.h"
#include "gameapi/edptl.h"
#include "legoapi/items/objects/objectsall.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/fx/game_deb.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nucore/nuhgobj.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec4.h"

typedef struct CUT_LOOKAT_LOCATOR_INFO { // size 0x60
    u8 unknown_00[0x5b];                 // 0x00
    u8 character_id;                     // 0x5b
    u8 joint;                            // 0x5c
    u8 material;                         // 0x5d
    u8 secondary_material;               // 0x5e
    u8 tertiary_material;                // 0x5f
} CUT_LOOKAT_LOCATOR_INFO;

typedef struct CUT_LOOKAT_STATE {     // size 0x18
    NUHGOBJ_EVAL *hierarchy;          // 0x00
    f32 blend;                        // 0x04
    u16 character;                    // 0x08
    u16 material;                     // 0x0a
    u16 texture;                      // 0x0c
    u16 secondary_material;           // 0x0e
    u16 tertiary_material;            // 0x10
    u16 joint;                        // 0x12
    CUT_LOOKAT_LOCATOR_INFO *locator; // 0x14
} CUT_LOOKAT_STATE;

typedef struct cut_sound_voice_lifecycle_s { // size 0x88
    u8 unknown_00[0x80];                     // 0x00
    f32 first;                               // 0x80
    f32 second;                              // 0x84
} CUT_SOUND_VOICE_LIFECYCLE;

typedef struct cut_sound_owner_lifecycle_s { // size 0x10
    u8 unknown_00[0xc];                      // 0x0
    CUT_SOUND_VOICE_LIFECYCLE **voices;      // 0xc
} CUT_SOUND_OWNER_LIFECYCLE;

typedef struct cut_sound_handle_lifecycle_s { // size 0x14
    CUT_SOUND_OWNER_LIFECYCLE *owner;         // 0x00
    u8 unknown_04[4];                         // 0x04
    i16 active;                               // 0x08
    u16 third_voice;                          // 0x0a
    u8 unknown_0c[2];                         // 0x0c
    u16 first_voice;                          // 0x0e
    u16 second_voice;                         // 0x10
} CUT_SOUND_HANDLE_LIFECYCLE;

typedef struct cut_script_node_s CUT_SCRIPT_NODE;
typedef struct cut_script_s CUT_SCRIPT;

typedef struct cut_trigger_shape_s { // size 0x8
    i32 type;                        // 0x0
    void *data;                      // 0x4
} CUT_TRIGGER_SHAPE;

typedef struct cut_trigger_sphere_s {
    NUVEC centre;
    f32 radius;
} CUT_TRIGGER_SPHERE;

typedef struct cut_trigger_box_s { // size 0x58
    NUMTX matrix;                  // 0x00
    NUVEC min;                     // 0x40
    NUVEC max;                     // 0x4c
} CUT_TRIGGER_BOX;

typedef struct cut_trigger_cylinder_s { // size 0x14
    NUVEC base;                         // 0x00
    f32 height;                         // 0x0c
    f32 radius;                         // 0x10
} CUT_TRIGGER_CYLINDER;

typedef struct cut_trigger_entry_s { // size 0x34
    char *name;                      // 0x00
    i32 kind;                        // 0x04
    i16 threshold;                   // 0x08
    u8 initial_state;                // 0x0a
    u8 unknown_0b;                   // 0x0b
    u8 flags;                        // 0x0c
    u8 unknown_0d[3];                // 0x0d
    f32 radius;                      // 0x10
    NUVEC min;                       // 0x14
    NUVEC max;                       // 0x20
    i16 shape_count;                 // 0x2c
    i16 scene_instance;              // 0x2e
    CUT_TRIGGER_SHAPE *shapes;       // 0x30
} CUT_TRIGGER_ENTRY;

typedef struct cut_trigger_file_s {
    i32 version;
    i32 delta;
    i32 count;
    CUT_TRIGGER_ENTRY *entries;
} CUT_TRIGGER_FILE;

typedef struct cut_trigger_state_s { // size 0x4
    i16 count;                       // 0x0
    u8 state;                        // 0x2
    u8 pulled;                       // 0x3
} CUT_TRIGGER_STATE;
typedef struct cut_trigger_set_s CUT_TRIGGER_SET;

typedef struct cut_app_command_s { // size 0x8
    char *name;                    // 0x0
    void (*fn)(char *);            // 0x4
} CUT_APP_COMMAND;

struct cut_script_node_s { // size 0x18
    CUT_SCRIPT_NODE *next; // 0x00
    i32 type;              // 0x04

    union { // size 0x4
        char *name;
        i32 param;
        u8 bytes[4];
    } a; // 0x08

    union { // size 0x4
        char *name;
        i32 value;
        CUT_SCRIPT_NODE *block;
    } b; // 0x0c

    CUT_SCRIPT_NODE *c; // 0x10
    CUT_SCRIPT_NODE *d; // 0x14
};

struct cut_script_s {       // size 0xc
    CUT_SCRIPT *next;       // 0x0
    char *name;             // 0x4
    CUT_SCRIPT_NODE *nodes; // 0x8
};

struct cut_trigger_set_s {     // size 0x3c
    CUT_TRIGGER_SET *next;     // 0x00
    CUT_TRIGGER_SET *prev;     // 0x04
    CUT_TRIGGER_FILE *file;    // 0x08
    CUT_TRIGGER_STATE *states; // 0x0c
    NUGSCN *scene;             // 0x10
    CUT_SCRIPT *scripts;       // 0x14
    i8 params[32];             // 0x18
    u32 flags;                 // 0x38
};

extern "C" {

    void (*ReleaseLocatorVfxFn)(i32) = 0;
    NUVEC CutSceneFocusLocation = {0};
    i32 (*TriggerLocatorVfxFn)(i32, NUMTX *) = 0;
    void (*UpdateLocatorVfxFn)(i32, NUMTX *) = 0;
    i32 (*LookupLocatorVfxFn)(char *) = 0;

    /* The unit's report functions. Their prints are compiled out of the shipped build; what is left stores through a pointer to
     * its own local, which emits nothing but keeps every call, and callers keep eax/ecx/edx across it. */
    void CutSceneLoadDiagnostic(void *unused, ...) {
        i32 length;
        i32 *out = &length;
        *out = 0;
    }

    void CutSceneMissingObjectDiagnostic(char *format, ...) {
        i32 length;
        i32 *out = &length;
        *out = 0;
    }

    void CutSceneStreamDiagnostic(char *format, ...) {
        i32 length;
        i32 *out = &length;
        *out = 0;
    }

    static f32 CutTriggerFabs(f32 f) {
        f32 rv;

        *(i32 *)&rv = *(i32 *)&f & 0x7fffffff;
        return rv;
    }

    static f32 CutSceneFdiv(f32 a, f32 b) {
        if (a == 0.0f || b == 0.0f) {
            return 0.0f;
        }
        return a / b;
    }

    static void CutMatrixAssignPrivate(NUMTX *destination, NUMTX *source) {
        destination->m00 = source->m00;
        destination->m01 = source->m01;
        destination->m02 = source->m02;
        destination->m03 = source->m03;
        destination->m10 = source->m10;
        destination->m11 = source->m11;
        destination->m12 = source->m12;
        destination->m13 = source->m13;
        destination->m20 = source->m20;
        destination->m21 = source->m21;
        destination->m22 = source->m22;
        destination->m23 = source->m23;
        destination->m30 = source->m30;
        destination->m31 = source->m31;
        destination->m32 = source->m32;
        destination->m33 = source->m33;
    }

    static void CutSceneSetPrimitiveColour(i32 colour) {
        i32 converted;
        if (NuPrimNeedsOverbrightening != 0) {
            converted = ((colour >> 16) & 0xff) + ((colour & 0xff) << 16) + (colour & 0xff00) + (colour & 0xff000000u);
        } else {
            converted = ((colour >> 1) & 0x7f00) + ((colour & 0xfe) << 15) + ((colour >> 17) & 0x7f) + (colour & 0xff000000u);
        }
        NuPrimStreamBufferPointer->vertex_ptr->colour = converted;
    }

    static void CutScenePushCoordinateSystem(i32 system) {
        ++NuPrimCSPos;
        NuPrimSetCoordinateSystem(system);
    }

    static void CutScenePopCoordinateSystem(void) {
        NuPrimSetCoordinateSystem(NuPrimCoordSystemStack[--NuPrimCSPos]);
    }

    static INSTNUGCUTSCENE *CutSceneBackgroundInstances = 0;

    void CutSceneClearBackgroundInstances(void) {
        CutSceneBackgroundInstances = NULL;
    }

    static INSTNUGCUTSCENE *active_cutscene_instances = 0;
    CUT_LOCATOR_FUNCTION_ENTRY *CutSceneLocatorFunctions = 0;

    void NuGCutSceneSysInit(CUT_LOCATOR_FUNCTION_ENTRY *functions) {
        CutSceneBackgroundInstances = NULL;
        active_cutscene_instances = NULL;
        CutSceneLocatorFunctions = functions;
    }

    void NuGCutSceneSysInitVfx(i32 (*lookup)(char *), i32 (*trigger)(i32, NUMTX *), void (*release)(i32), void (*update)(i32, NUMTX *)) {
        LookupLocatorVfxFn = lookup;
        TriggerLocatorVfxFn = trigger;
        ReleaseLocatorVfxFn = release;
        UpdateLocatorVfxFn = update;
    }

    u8 CutSceneCameraCTRL = 0;

    void instNuGCutSceneResetCamLock(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;
        if (instance != NULL && instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    void CutSceneRemapFocus(CUT_SCENE_LOAD *scene, VARIPTR *buffer) {
        CUT_LOAD_LOCATOR *locator;
        i32 i;
        if ((scene->version & 0xff) < 5 || scene->camera_system == NULL || scene->camera_system->focus_state_animation == NULL ||
            scene->locator_system == NULL) {
            return;
        }
        locator = scene->locator_system->locators;
        buffer->addr = (buffer->addr + 1) & ~1;
        scene->focus_indices = (u16 *)buffer->addr;
        for (i = 0; i < scene->locator_system->count; ++i, ++locator) {
            if ((scene->locator_system->types[locator->type_index].flags & CUTLOCATOR_LOOK_AT) != 0) {
                u16 *index = (u16 *)buffer->addr;
                buffer->addr += 2;
                *index = (u16)i;
            }
        }
    }

    void NuGCutSceneSysPostBackgroundLoad(void) {
        while (CutSceneBackgroundInstances != NULL) {
            INSTNUGCUTSCENE *owner = CutSceneBackgroundInstances;
            CutSceneBackgroundInstances = owner->next;
            owner->next = active_cutscene_instances;
            if (active_cutscene_instances != NULL) {
                active_cutscene_instances->previous = owner;
            }
            owner->previous = NULL;
            active_cutscene_instances = owner;
        }
    }

    void CutSceneClearActiveInstances(void) {
        active_cutscene_instances = NULL;
    }

    i32 instNuGCutSceneIsFinished(INSTNUGCUTSCENE *owner) {
        /* Sign-extends bit 12 of the flags word. */
        return (i32)(owner->flags_88 << 19) >> 31;
    }

    f32 instNuGCutSceneTimeLeft(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;
        CUT_SCENE_LOAD *scene;
        f32 frames_left;
        f32 time_left = 0.0f;

        if (instance != NULL && instance->scene != NULL) {
            scene = instance->scene;
            if (scene->version >= 10) {
                frames_left = scene->total_stream_frames - instance->current_frame;
            } else {
                if (scene->version >= 2 && (scene->flags & 1) != 0 && scene->last_stream != 0) {
                    return FLT_MAX;
                }
                frames_left = scene->duration - 1.0 - instance->current_frame;
            }
            if (frames_left > time_left) {
                if (instance->rate == 0.0f) {
                    return FLT_MAX;
                }
                return CutSceneFdiv(frames_left, instance->rate);
            }
        }
        return time_left;
    }

    f32 instCutSceneTimeElapsed(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;

        if (instance == NULL || instance->scene == NULL) {
            return 0.0f;
        }
        if (instance->rate == 0.0f) {
            return 0.0f;
        }
        return CutSceneFdiv(instance->accumulated_duration + instance->current_frame - 1.0, instance->rate);
    }

    f32 instNuGCutSceneTotalTime(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;

        if (instance == NULL || instance->scene == NULL || instance->scene->version < 10 || instance->rate == 0.0f) {
            return 0.0f;
        }
        return CutSceneFdiv((f32)instance->saved_scene->total_stream_frames, instance->rate);
    }

    i32 gcutSoundVol = 100;
    i32 gcutSoundMusVol = 30;

    void gcutSetSoundVol(i32 sound_volume, i32 music_volume) {
        gcutSoundVol = sound_volume;
        gcutSoundMusVol = music_volume;
    }

    void instNuGCutScenePause(INSTNUGCUTSCENE *owner, i32 paused) {
        INSTNUGCUTSCENE *instance = owner;
        instance->paused = paused;
    }

    void instNuGCutSceneEndButNotSystems(INSTNUGCUTSCENE *instance) {
        instance->current_frame = instance->scene->duration;
        instance->render_frame = instance->scene->duration;
        instance->flags_8c &= ~NUGCUTSCENE_PLAY_HOLD_LAST_FRAME;
        instance->flags_88 = (instance->flags_88 & ~NUGCUTSCENE_INST_PLAYING) | NUGCUTSCENE_INST_ENDED;
        if (instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    void instNuGCutSceneResume(INSTNUGCUTSCENE *instance) {
        instance->flags_88 &= ~NUGCUTSCENE_INST_SUSPENDED;
    }

    void instNuGCutSceneSuspend(INSTNUGCUTSCENE *instance) {
        instance->flags_88 |= NUGCUTSCENE_INST_SUSPENDED;
    }

    void instNuGCutSceneSetRepeatCount(INSTNUGCUTSCENE *instance, i32 value) {
        if (value > 31) {
            value = 31;
        }
        instance->flags_88 = (instance->flags_88 & ~0x3e000U) | ((value << 13) & 0x3e000);
    }

    void instNuGCutSceneSetHoldLastFrame(INSTNUGCUTSCENE *instance, i32 value) {
        instance->flags_8c = (instance->flags_8c & ~NUGCUTSCENE_PLAY_HOLD_LAST_FRAME) | ((value << 6) & 0x40);
    }

    void instNuGCutSceneSetChained(INSTNUGCUTSCENE *instance, INSTNUGCUTSCENE *chained) {
        instance->chained_instance = chained;
    }

    void instNuGCutSceneSetEndCallback(INSTNUGCUTSCENE *instance, void (*end_callback)(INSTNUGCUTSCENE *)) {
        instance->end_callback = end_callback;
    }

    void instNuGCutSceneAllocCameraTargets(INSTNUGCUTSCENE *instance, i32 count, VARIPTR *buffer) {
        CUT_LOAD_CAMERA_INSTANCE *camera = instance->camera_instance;
        if (camera != NULL && count != 0) {
            camera->target_capacity = count;
            buffer->addr = (buffer->addr + 15) & ~15;
            camera->targets = (CUT_LOAD_CAMERA_TARGET *)buffer->void_ptr;
            buffer->addr += count * sizeof(CUT_LOAD_CAMERA_TARGET);
            memset(camera->targets, 0, count * sizeof(CUT_LOAD_CAMERA_TARGET));
        }
    }

    void fun_005004d0(void) {
    }

    INSTNUGCUTSCENE *instNuGCutSceneFindActive(char *name) {
        INSTNUGCUTSCENE *instance;
        for (instance = active_cutscene_instances; instance != NULL; instance = instance->next) {
            if (NuStrICmp(name, instance->name) == 0) {
                return instance;
            }
        }
        CutSceneMissingObjectDiagnostic(name);
        return NULL;
    }

    i32 instNuGCutSceneAddCamTgt(INSTNUGCUTSCENE *owner, NUVEC *target, f32 start_frame, f32 duration, i8 target_index) {
        CUT_LOAD_CAMERA_INSTANCE *camera = owner->camera_instance;
        CUT_LOAD_CAMERA_TARGET *entry;
        if (camera == NULL || camera->target_count >= camera->target_capacity) {
            return 0;
        }
        entry = &camera->targets[camera->target_count++];
        entry->target = target;
        entry->start_frame = start_frame;
        entry->duration = duration;
        entry->target_index = target_index;
        return 1;
    }

    static void instNuGCutSceneClipTest(INSTNUGCUTSCENE *instance) {
        CUT_SCENE_LOAD *scene = instance->scene;
        instance->flags_88 |= NUGCUTSCENE_INST_VISIBLE;
        if (scene->bounds == NULL) {
            return;
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_CLIP_RADIUS) != 0) {
            f32 distance = NuCameraDistSqr(&instance->center);
            if (distance > instance->radius_squared) {
                instance->flags_88 &= ~NUGCUTSCENE_INST_VISIBLE;
                return;
            }
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_CLIP_BOUNDS) != 0) {
            CUT_LOAD_BOUNDS *bounds = scene->bounds;
            i32 visible;
            if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                visible = NuCameraClipTestExtents(&bounds->min, &bounds->max, &instance->matrix, 0.0f, 0);
            } else {
                visible = NuCameraClipTestExtents(&bounds->min, &bounds->max, &NuMtxSetIdentityTemplate, 0.0f, 0);
            }
            if (visible == 0) {
                instance->flags_88 &= ~NUGCUTSCENE_INST_VISIBLE;
            }
        }
    }

    void CutSceneSwapStreamAsset(INSTNUGCUTSCENE *instance) {
        CUT_SCENE_LOAD *saved = instance->saved_scene;
        // MATCH-EXCEPTION: the original reads the buffer select as a signed one-bit field and masks it to index the pair.
        CUT_SCENE_LOAD *scene = (CUT_SCENE_LOAD *)instance->stream_buffers[instance->active_stream_buffer & 1];
        CUT_LOAD_LOCATOR_SYSTEM *locators;
        CUT_LOAD_LOCATOR_SYSTEM *saved_locators;
        CUT_LOAD_RIGID_SYSTEM *rigids;
        CUT_LOAD_RIGID_SYSTEM *saved_rigids;
        CUT_LOAD_CHARACTER_SYSTEM *characters;
        CUT_LOAD_CHARACTER_SYSTEM *saved_characters;
        CUT_LOAD_TRIGGER_SYSTEM *triggers;
        i32 i;
        instance->scene = scene;
        scene->filename = saved->filename;
        scene->stream_buffer_0 = saved->stream_buffer_0;
        scene->stream_buffer_1 = saved->stream_buffer_1;
        scene->flags = (scene->flags & ~2U) | (saved->flags & 2);
        saved_locators = saved->locator_system;
        locators = scene->locator_system;
        if (locators != NULL) {
            for (i32 locator = 0; locator < locators->count; ++locator) {
                void *animation = locators->locators[locator].animation;
                locators->locators[locator] = saved_locators->locators[locator];
                locators->locators[locator].animation = (NUANIMDATA2_SKELETAL *)animation;
            }
            locators->types = saved_locators->types;
        }
        saved_rigids = saved->rigid_system;
        rigids = scene->rigid_system;
        if (rigids != NULL && rigids->rigids != NULL) {
            for (i = 0; i < rigids->count; ++i) {
                void *animation = rigids->rigids[i].animation;
                STATE_ANIM *state_animation = rigids->rigids[i].state_animation;
                rigids->rigids[i] = saved_rigids->rigids[i];
                rigids->rigids[i].animation = (NUANIMDATA2_SKELETAL *)animation;
                rigids->rigids[i].state_animation = state_animation;
                if (rigids->rigids[i].locator.pointer != NULL && rigids->rigids[i].uses_locator != 0 &&
                    rigids->rigids[i].locator_index != 0xff) {
                    rigids->rigids[i].locator.pointer = &scene->locator_system->locators[rigids->rigids[i].locator_index];
                }
            }
        }
        saved_characters = saved->character_system;
        characters = scene->character_system;
        if (characters != NULL) {
            for (i = 0; i < characters->count; ++i) {
                void *animation = characters->characters[i].animation;
                void *face = characters->characters[i].face_animation;
                void *extra = characters->characters[i].extra_animation;
                CUT_LOAD_LOCATOR *locator = characters->characters[i].locator.pointer;
                characters->characters[i] = saved_characters->characters[i];
                characters->characters[i].animation = (NUANIMDATA2_SKELETAL *)animation;
                characters->characters[i].face_animation = (ANI3_HEADER *)face;
                characters->characters[i].extra_animation = (NUANIMDATA2 *)extra;
                if (locator != NULL && characters->characters[i].locator_count != 0 && characters->characters[i].locator_index != 0xff) {
                    characters->characters[i].locator.pointer = &scene->locator_system->locators[characters->characters[i].locator_index];
                }
            }
        }
        triggers = scene->trigger_system;
        if (triggers != NULL) {
            CUT_LOAD_TRIGGER_EVENT *from = saved->trigger_system->events;
            CUT_LOAD_TRIGGER_EVENT *to = triggers->events;
            for (i = 0; i < triggers->count; ++i) {
                STATE_ANIM *animation = to[i].state_animation;
                to[i] = from[i];
                to[i].state_animation = animation;
            }
        }
    }

    static void copyAnims(CUT_SCENE_LOAD *target, CUT_SCENE_LOAD *source) {
        i32 i;
        CUT_LOAD_CAMERA_SYSTEM *source_camera = source->camera_system;
        CUT_LOAD_CAMERA_SYSTEM *target_camera = target->camera_system;
        CUT_LOAD_LOCATOR_SYSTEM *source_locators;
        CUT_LOAD_LOCATOR_SYSTEM *target_locators;
        CUT_LOAD_RIGID_SYSTEM *source_rigids;
        CUT_LOAD_RIGID_SYSTEM *target_rigids;
        CUT_LOAD_CHARACTER_SYSTEM *source_characters;
        CUT_LOAD_CHARACTER_SYSTEM *target_characters;
        CUT_LOAD_TRIGGER_SYSTEM *source_triggers;
        CUT_LOAD_TRIGGER_SYSTEM *target_triggers;

        if ((target->version & 0xff) >= 5) {
            target_camera->focus_animation = source_camera->focus_animation;
            target_camera->focus_state_animation = source_camera->focus_state_animation;
        }
        if (source_camera->animation != NULL) {
            target_camera->animation = source_camera->animation;
        }
        target_camera->state_animation = source_camera->state_animation;
        source_locators = source->locator_system;
        if (source_locators != NULL) {
            target_locators = target->locator_system;
            if (source_locators->locators != NULL) {
                for (i = 0; i < source_locators->count; ++i) {
                    CUT_LOAD_LOCATOR *from = &source_locators->locators[i];
                    if (from->animation != NULL) {
                        target_locators->locators[i].animation = from->animation;
                    }
                }
            }
        }
        source_rigids = source->rigid_system;
        if (source_rigids != NULL) {
            target_rigids = target->rigid_system;
            if (source_rigids->rigids != NULL) {
                for (i = 0; i < source_rigids->count; ++i) {
                    CUT_LOAD_RIGID *from = &source_rigids->rigids[i];
                    CUT_LOAD_RIGID *to = &target_rigids->rigids[i];
                    if (from->animation != NULL) {
                        to->animation = from->animation;
                    }
                    to->state_animation = from->state_animation;
                }
            }
        }
        source_characters = source->character_system;
        if (source_characters != NULL) {
            target_characters = target->character_system;
            if (source_characters->characters != NULL) {
                for (i = 0; i < source_characters->count; ++i) {
                    CUT_LOAD_CHARACTER *from = &source_characters->characters[i];
                    CUT_LOAD_CHARACTER *to = &target_characters->characters[i];
                    if (from->animation != NULL) {
                        to->animation = from->animation;
                    }
                    if (from->face_animation != NULL) {
                        to->face_animation = from->face_animation;
                    }
                    if (from->extra_animation != NULL) {
                        to->extra_animation = from->extra_animation;
                    }
                }
            }
        }
        source_triggers = source->trigger_system;
        if (source_triggers != NULL) {
            target_triggers = target->trigger_system;
            if (source_triggers->events != NULL) {
                for (i = 0; i < source_triggers->count; ++i) {
                    target_triggers->events[i].state_animation = source_triggers->events[i].state_animation;
                }
            }
        }
        target->duration = source->duration;
    }

    i32 NuGCutSceneIsBackgroundLoading(void) {
        return 1;
    }

    volatile INSTNUGCUTSCENE *CutSceneLoadingInstance = NULL;

    i32 instNuGCutScenePreload(INSTNUGCUTSCENE *owner) {
        if (CutSceneLoadingInstance != NULL) {
            return 0;
        }
        CutSceneLoadingInstance = owner;
        return 1;
    }

    i32 instNuGCutSceneSwapBuffers(INSTNUGCUTSCENE *instance, i32 force) {
        if (((instance->flags_8c & NUGCUTSCENE_PLAY_STREAM_LOADING) != 0 && force == 0) || instance->pending_stream != NULL) {
            CutSceneStreamDiagnostic(instance->scene->filename);
            return 0;
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_STREAM_BUFFER_1) != 0) {
            instance->flags_88 &= ~NUGCUTSCENE_INST_STREAM_BUFFER_1;
            instance->pending_stream = instance->stream_buffer_1;
        } else {
            instance->flags_88 |= NUGCUTSCENE_INST_STREAM_BUFFER_1;
            instance->pending_stream = instance->stream_buffer_0;
        }
        CutSceneStreamDiagnostic(instance->scene->filename);
        return 1;
    }

    i32 dat_008008b0 = -1;

    void fun_00500a60(i32 value) {
        dat_008008b0 = value;
    }

    static void CutSceneStreamHoldFrame(INSTNUGCUTSCENE *instance) {
        instance->current_frame = instance->scene->duration - 1.0f;
        CutSceneMissingObjectDiagnostic(instance->scene->filename);
    }

    i32 instNuGCutSceneCharGetStartMtx(INSTNUGCUTSCENE *owner, char *name, NUMTX *out) {
        CUT_LOAD_CHARACTER_SYSTEM *system = owner->scene->character_system;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_CHARACTER *character = &system->characters[i];
            if (NuStrICmp(name, character->name) == 0) {
                *out = character->matrix;
                return 1;
            }
        }
        return 0;
    }

    static void CutCameraFixPtrs(CUT_SCENE_LOAD *scene, i32 string_delta, i32 relocation_delta, i32 mode) {
        CUT_LOAD_CAMERA_SYSTEM *system;
        if (scene->camera_system != NULL) {
            system = (CUT_LOAD_CAMERA_SYSTEM *)((u32)scene->camera_system + string_delta);
            scene->camera_system = system;
            system->cameras = system->cameras ? (CUT_LOAD_CAMERA *)((u32)system->cameras + string_delta) : NULL;
            if (relocation_delta != 0) {
                if ((scene->version & 0xff) >= 5) {
                    if (system->focus_animation != NULL) {
                        system->focus_animation = NuAnimData2FixPtrs(system->focus_animation, relocation_delta, mode, 0);
                    }
                    system->focus_state_animation = StateAnimFixPtrs(system->focus_state_animation, relocation_delta);
                }
                if (system->animation != NULL) {
                    system->animation = NuAnimData2FixPtrs(system->animation, relocation_delta, mode, 0);
                }
                system->state_animation = StateAnimFixPtrs(system->state_animation, relocation_delta);
            }
        }
    }

    /* Places the instance's bounding-box centre in world space for its matrix. */
    static void NuGCutSceneUpdateMtx(INSTNUGCUTSCENE *instance, NUMTX *matrix) {
        CUT_SCENE_LOAD *scene = instance->scene;
        if (scene->bounds != NULL) {
            instance->center.x = (scene->bounds->max.x + scene->bounds->min.x) * 0.5;
            instance->center.y = (scene->bounds->max.y + scene->bounds->min.y) * 0.5;
            instance->center.z = (scene->bounds->max.z + scene->bounds->min.z) * 0.5;
        } else {
            instance->center.x = 0.0f;
            instance->center.y = 0.0f;
            instance->center.z = 0.0f;
        }
        if (matrix != NULL) {
            NuVecMtxTransform(&instance->center, &instance->center, matrix);
        }
    }

    static CUT_LOAD_CAMERA_INSTANCE *CutCameraInstanceCreate(CUT_LOAD_CAMERA_SYSTEM *system, VARIPTR *buffer) {
        CUT_LOAD_CAMERA_INSTANCE *instance = NULL;
        if (system != NULL && system->count != 0 && buffer != NULL) {
            buffer->addr = (buffer->addr + 15) & ~15;
            instance = (CUT_LOAD_CAMERA_INSTANCE *)buffer->void_ptr;
            buffer->addr += 16;
            memset(instance, 0, sizeof(*instance));
            buffer->addr = (buffer->addr + 15) & ~15;
            instance->states = (CUT_LOAD_CAMERA_STATE *)buffer->void_ptr;
            buffer->addr += system->count * 4;
            memset(instance->states, 0, system->count * 4);
        }
        return instance;
    }

    static void CutCameraSysStart(CUT_LOAD_CAMERA_INSTANCE *state, CUT_LOAD_CAMERA_SYSTEM *system) {
        u32 i;
        state->state_index = 0;
        state->camera_index = system->starting_camera;
        state->next_target_index = 0;
        for (i = 0; i < (u32)system->count; ++i) {
            CUT_LOAD_CAMERA_STATE *camera_state = &state->states[i];
            camera_state->flags &= ~2;
            camera_state->event_index = 0;
        }
    }

    static void CutLocatorFixPtrs(CUT_SCENE_LOAD *scene, i32 string_delta, i32 relocation_delta, i32 mode) {
        CUT_LOAD_LOCATOR_SYSTEM *system;
        i32 i;
        if (scene->locator_system != NULL) {
            system = (CUT_LOAD_LOCATOR_SYSTEM *)((u32)scene->locator_system + string_delta);
            scene->locator_system = system;
            system->locators = system->locators ? (CUT_LOAD_LOCATOR *)((u32)system->locators + string_delta) : NULL;
            if (system->locators != NULL && relocation_delta != 0) {
                for (i = 0; i < system->count; ++i) {
                    CUT_LOAD_LOCATOR *locator = &system->locators[i];
                    if (locator->animation != NULL) {
                        locator->animation = (NUANIMDATA2_SKELETAL *)NuAnimData2FixPtrs(locator->animation, relocation_delta, mode, 0);
                    }
                }
            }
            system->types = system->types ? (CUT_LOAD_LOCATOR_TYPE *)((u32)system->types + string_delta) : NULL;
            if (system->types != NULL) {
                for (i = 0; i < system->type_count; ++i) {
                    CUT_LOAD_LOCATOR_TYPE *type = &system->types[i];
                    if (type->name != NULL) {
                        if (mode == 0) {
                            type->name = scene->strings + (u32)type->name - 1;
                        } else {
                            type->name = (char *)((u32)type->name + string_delta);
                        }
                    }
                }
            }
        }
    }

    f32 *PCCutLocatorAni3(CUT_LOCATOR_ANIMATION *locator, NUMTX *matrix, f32 frame) {
        f32 *values = NuAnimCurveExtractAllNodeCurves_3(locator->animation, 0, frame, NULL);
        NUVEC translation;
        NUVEC rotation;
        if (locator->animation->node_flags[0] & 1) {
            NUANGVEC angle;
            rotation.x = values[3];
            rotation.y = values[4];
            rotation.z = values[5];
            angle.x = (i32)(rotation.x * AIPathAngularScale);
            angle.y = (i32)(rotation.y * AIPathAngularScale);
            angle.z = (i32)(rotation.z * AIPathAngularScale);
            NuMtxSetRotateXYZ(matrix, &angle);
        } else {
            NuMtxSetIdentity(matrix);
        }
        translation.x = values[0];
        translation.y = values[1];
        translation.z = values[2];
        NuMtxTranslate(matrix, &translation);
        matrix->m02 = -matrix->m02;
        matrix->m12 = -matrix->m12;
        matrix->m20 = -matrix->m20;
        matrix->m21 = -matrix->m21;
        matrix->m23 = -matrix->m23;
        matrix->m32 = -matrix->m32;
        NuMtxTranslate(matrix, &locator->base_matrix.translation);
        return values;
    }

    f32 *NuGCutLocatorCalcMtx(CUT_LOAD_LOCATOR *locator, f32 frame, NUMTX *matrix, NUANIM_TIME2 *time) {
        DWA_CURVE_CELL *curves;
        i8 *types;
        NUVEC translation;
        NUVEC rotation;
        if (locator->animation != NULL) {
            if (locator->animation->prefix.header.magic >= 0x414e4934 && locator->animation->prefix.header.magic <= 0x414e4935) {
                return PCCutLocatorAni3((CUT_LOCATOR_ANIMATION *)locator, matrix, frame);
            }
            curves = locator->animation->prefix.curves;
            types = locator->animation->prefix.curve_types;
            if (locator->animation->node_flags[0] & 1) {
                NUANGVEC angle;
                rotation.x = types[3] == 0 ? curves[3].constant : NuAnimCurve2CalcValEx(&curves[3], time, (types)[3]);
                rotation.y = types[4] == 0 ? curves[4].constant : NuAnimCurve2CalcValEx(&curves[4], time, (types)[4]);
                rotation.z = types[5] == 0 ? curves[5].constant : NuAnimCurve2CalcValEx(&curves[5], time, (types)[5]);
                angle.x = (i32)(rotation.x * AIPathAngularScale);
                angle.y = (i32)(rotation.y * AIPathAngularScale);
                angle.z = (i32)(rotation.z * AIPathAngularScale);
                NuMtxSetRotateXYZ(matrix, &angle);
            } else {
                NuMtxSetIdentity(matrix);
            }
            translation.x = types[0] == 0 ? curves[0].constant : NuAnimCurve2CalcValEx(&curves[0], time, (types)[0]);
            translation.y = types[1] == 0 ? curves[1].constant : NuAnimCurve2CalcValEx(&curves[1], time, (types)[1]);
            translation.z = types[2] == 0 ? curves[2].constant : NuAnimCurve2CalcValEx(&curves[2], time, (types)[2]);
            NuMtxTranslate(matrix, &translation);
            matrix->m02 = -matrix->m02;
            matrix->m12 = -matrix->m12;
            matrix->m20 = -matrix->m20;
            matrix->m21 = -matrix->m21;
            matrix->m23 = -matrix->m23;
            matrix->m32 = -matrix->m32;
            NuMtxTranslate(matrix, &locator->matrix.translation);
        } else {
            *matrix = locator->matrix;
        }
        return NULL;
    }

    static char CutLocatorSfxFilter[] = {3, -1};
    static char CutLocatorFilter[] = {6, 7, -1};
    static char CutLocatorScaleFilter[] = {6, 7, 8, -1};

    i32 NuGCutLocatorIsVisble_3(CUT_LOAD_LOCATOR *locator, f32 frame, f32 *scale, f32 *rate) {
        char *filter;
        f32 *values;
        i32 result;
        if (((ANI3_HEADER *)locator->animation)->curve_count == 4) {
            filter = CutLocatorSfxFilter;
        } else if (((ANI3_HEADER *)locator->animation)->curve_count == 8) {
            filter = CutLocatorFilter;
        } else {
            filter = CutLocatorScaleFilter;
        }
        values = NuAnimCurveExtractAllNodeCurves_3((ANI3_HEADER *)locator->animation, 0, frame, filter);
        if (((ANI3_HEADER *)locator->animation)->curve_count == 4) {
            // NOLINTNEXTLINE(bugprone-incorrect-roundings): rounds half away from zero.
            return values[3] < 0.0f ? (i32)((f64)values[3] - 0.5) : (i32)((f64)values[3] + 0.5);
        }
        result = (i32)(values[7] < 0.0f ? (f64)values[7] - 0.5 : (f64)values[7] + 0.5);
        if (result != 0 && scale != NULL) {
            *scale = values[6];
        }
        if (rate != NULL) {
            if (((ANI3_HEADER *)locator->animation)->curve_count <= 8) {
                *rate = 1.0f;
            } else {
                *rate = values[8];
            }
        }
        return result;
    }

    i32 NuGCutLocatorIsVisble(CUT_LOAD_LOCATOR *locator, f32 frame, NUANIM_TIME2 *time, f32 *scale, f32 *rate) {
        DWA_CURVE_CELL *curves;
        i8 *types;
        i32 visible;
        f32 evaluated;
        if (locator->animation != NULL) {
            if (((NUANIMDATA2 *)locator->animation)->header.magic >= 0x414e4934 &&
                ((NUANIMDATA2 *)locator->animation)->header.magic <= 0x414e4935) {
                return NuGCutLocatorIsVisble_3(locator, frame, scale, rate);
            }
            if (rate != NULL) {
                *rate = 1.0f;
            }
            curves = ((NUANIMDATA2 *)locator->animation)->curves;
            types = ((NUANIMDATA2 *)locator->animation)->curve_types;
            if (((NUANIMDATA2 *)locator->animation)->curve_count == 4) {
                if (types[3] == 0) {
                    evaluated = curves[3].constant;
                } else {
                    evaluated = NuAnimCurve2CalcValEx(&curves[3], time, types[3]);
                }
                visible = (i32)evaluated;
            } else {
                if (types[7] == 0) {
                    evaluated = curves[7].constant;
                } else {
                    evaluated = NuAnimCurve2CalcValEx(&curves[7], time, types[7]);
                }
                visible = (i32)evaluated;
                if (visible != 0 && scale != NULL) {
                    if (types[6] == 0) {
                        evaluated = curves[6].constant;
                    } else {
                        evaluated = NuAnimCurve2CalcValEx(&curves[6], time, types[6]);
                    }
                    *scale = evaluated;
                }
            }
        } else {
            visible = locator->flags & CUTLOC_VISIBLE;
            if (visible != 0 && scale != NULL) {
                *scale = locator->scale;
            }
        }
        return visible;
    }

    static i32 CutFindLocatorFunction(char *name) {
        i32 i = 0;
        if (CutSceneLocatorFunctions != NULL) {
            for (; CutSceneLocatorFunctions[i].name != NULL; ++i) {
                if (NuStrICmp(name, CutSceneLocatorFunctions[i].name) == 0) {
                    return i;
                }
            }
        }
        return -1;
    }

    i32 FindMtlInHGObj(NUHGOBJ_EVAL *hierarchy, i32 material_type) {
        i32 index;
        for (index = 0; index < hierarchy->material_count; ++index) {
            if (hierarchy->materials[index]->override_slot == material_type) {
                return index + 1;
            }
        }
        return 0;
    }

    i32 FindTexAnimFromMtl(NUHGOBJ_EVAL *hierarchy, NUMTL *material) {
        i32 index;
        for (index = 0; index < hierarchy->texture_count; ++index) {
            if (hierarchy->textures[index].material == material) {
                return index + 1;
            }
        }
        return 0;
    }

    NUHGOBJ_EVAL *(*NuCutSceneGetHGObj)(INSTNUGCUTSCENE *, i32) = 0;

    void instGetLookAtLocatorInfo(INSTNUGCUTSCENE *instance, CUT_LOOKAT_STATE *state) {
        CUT_LOOKAT_LOCATOR_INFO *locator = state->locator;
        CUT_SCENE_LOAD *scene;
        CUT_LOAD_CHARACTER_ANIMATION *animations;
        NUHGOBJ_EVAL *hierarchy;
        i32 i;
        i32 character_id;
        i32 joint;
        if (locator == NULL || NuCutSceneGetHGObj == NULL) {
            return;
        }
        character_id = locator->character_id;
        state->locator = NULL;
        scene = instance->scene;
        animations = scene->character_animations;
        for (i = 0; i < scene->character_system->count; ++i) {
            if ((u8)animations[i].character_id == character_id) {
                state->character = (u16)(i + 1);
                break;
            }
        }
        if (state->character == 0) {
            return;
        }
        hierarchy = NuCutSceneGetHGObj(instance, state->character - 1);
        state->hierarchy = hierarchy;
        if (hierarchy == NULL) {
            return;
        }
        joint = locator->joint;
        if (joint >= 0 && joint < hierarchy->joint_override_map_count) {
            state->joint = (u16)(hierarchy->joint_override_map[joint] + 1);
        }
        state->material = (u16)FindMtlInHGObj(hierarchy, locator->material);
        if (state->material != 0) {
            state->texture = (u16)FindTexAnimFromMtl(hierarchy, hierarchy->materials[state->material - 1]);
        }
        state->secondary_material = (u16)FindMtlInHGObj(hierarchy, locator->secondary_material);
        state->tertiary_material = (u16)FindMtlInHGObj(hierarchy, locator->tertiary_material);
    }

    static CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *CutLocatorInstanceCreate(CUT_LOAD_LOCATOR_SYSTEM *system, VARIPTR *buffer) {
        CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *instance = NULL;
        i32 i;
        if (system != NULL && system->count != 0 && buffer != NULL) {
            buffer->addr = (buffer->addr + 15) & ~15;
            instance = (CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *)buffer->void_ptr;
            buffer->addr += 4;
            instance->locators = NULL;
            buffer->addr = (buffer->addr + 15) & ~15;
            instance->locators = (CUT_LOAD_LOCATOR_INSTANCE *)buffer->void_ptr;
            buffer->addr += system->count * 8;
            memset(instance->locators, 0, system->count * 8);
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_LOCATOR *locator = &system->locators[i];
                CUT_LOAD_LOCATOR_INSTANCE *target = &instance->locators[i];
                CUT_LOAD_LOCATOR_TYPE *type = &system->types[locator->type_index];
                if ((type->flags & CUTLOCATOR_DEBRIS) != 0) {
                    if ((locator->flags & CUTLOC_PERSISTENT) != 0) {
                        target->effect.index = -1;
                    }
                } else if ((type->flags & CUTLOCATOR_FUNCTION) != 0) {
                    /* This type has no per-instance allocation. */
                } else if ((type->flags & CUTLOCATOR_VFX) != 0) {
                    target->effect.index = -1;
                } else if ((type->flags & CUTLOCATOR_LOOK_AT) != 0) {
                    buffer->addr = (buffer->addr + 3) & ~3;
                    target->effect.focus = (CUT_LOAD_FOCUS_TARGET *)buffer->void_ptr;
                    buffer->addr += 24;
                    memset(target->effect.focus, 0, sizeof(*target->effect.focus));
                    if (locator->tracks_self != 0) {
                        target->effect.focus->self = locator;
                    }
                } else if ((type->flags & CUTLOCATOR_SFX) != 0) {
                    buffer->addr = (buffer->addr + 15) & ~15;
                    target->effect.sound = (CUT_LOAD_SOUND_STATE *)buffer->void_ptr;
                    buffer->addr += 16;
                    memset(target->effect.sound, 0, sizeof(*target->effect.sound));
                }
            }
        }
        return instance;
    }

    static void CutSceneLocatorSysStart(CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *states, CUT_LOAD_LOCATOR_SYSTEM *system) {
        u32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_LOCATOR_INSTANCE *state = &states->locators[i];
            state->frame = 0.0f;
            if ((system->types[system->locators[i].type_index].flags & CUTLOCATOR_VFX) != 0) {
                state->effect.index = -1;
            }
        }
    }

    static void CutSceneLocatorSysReset(INSTNUGCUTSCENE *instance) {
        CUT_LOAD_LOCATOR_SYSTEM *system = instance->scene->locator_system;
        CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *states = instance->locator_instance;
        u32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_LOCATOR_INSTANCE *state = &states->locators[i];
            CUT_LOAD_LOCATOR *locator = &system->locators[i];
            CUT_LOAD_LOCATOR_TYPE *type = &system->types[locator->type_index];
            if ((type->flags & CUTLOCATOR_FUNCTION) != 0 && type->function_index != 0xffff &&
                CutSceneLocatorFunctions[type->function_index].reset != NULL) {
                CutSceneLocatorFunctions[type->function_index].reset(instance, system, state, locator);
            }
            if ((type->flags & CUTLOCATOR_VFX) != 0 && type->function_index != 0xffff) {
                state->effect.index = -1;
            }
        }
    }

    i32 CutSceneLookupAllDebrisPages = 0;
    i32 (*NuCutSceneRequestSFX)(char *) = 0;

    static void CutSceneLocatorFixUp(CUT_SCENE_LOAD *scene, i32 page) {
        CUT_LOAD_LOCATOR_SYSTEM *system = scene->locator_system;
        u32 i;
        for (i = 0; i < system->type_count; ++i) {
            CUT_LOAD_LOCATOR_TYPE *type = &system->types[i];
            if ((type->flags & CUTLOCATOR_DEBRIS) != 0) {
                if (CutSceneLookupAllDebrisPages != 0) {
                    type->function_index = (u16)LookupDebrisEffectPage(type->name, (i8)page);
                } else {
                    type->function_index = (u16)LookupDebrisEffectPageOnly(type->name, (i8)page);
                }
            } else if ((type->flags & CUTLOCATOR_FUNCTION) != 0) {
                type->function_index = (u16)CutFindLocatorFunction(type->name);
            } else if ((type->flags & CUTLOCATOR_VFX) != 0) {
                if (LookupLocatorVfxFn != NULL) {
                    char *underscore = NuStrRChr(type->name, '_');
                    if (underscore != NULL && underscore[1] >= '0' && underscore[1] <= '9') {
                        *underscore = 0;
                    }
                    type->function_index = (u16)LookupLocatorVfxFn(type->name);
                } else {
                    type->function_index = 65535;
                }
            } else if ((type->flags & CUTLOCATOR_SFX) != 0 && NuCutSceneRequestSFX != NULL) {
                type->function_index = (u16)NuCutSceneRequestSFX(type->name);
                if (type->function_index != 65535) {
                    scene->flags |= CUTSCENE_HAS_SFX;
                }
            }
            if (type->function_index == 65535) {
                CutSceneMissingObjectDiagnostic(type->name);
            }
        }
    }

    static void CutSceneEndLocatorsPC(CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *instance, CUT_LOAD_LOCATOR_SYSTEM *system) {
        u32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_LOCATOR_INSTANCE *state = &instance->locators[i];
            CUT_LOAD_LOCATOR *locator;
            CUT_LOAD_LOCATOR_TYPE *type;
            state->frame = 0.0f;
            locator = &system->locators[i];
            type = &system->types[locator->type_index];
            if ((type->flags & CUTLOCATOR_LOOK_AT) != 0) {
                CUT_SOUND_HANDLE_LIFECYCLE *sound = (CUT_SOUND_HANDLE_LIFECYCLE *)state->effect.sound;
                CUT_SOUND_OWNER_LIFECYCLE *owner;
                if (sound->active != 0 && (owner = sound->owner) != NULL) {
                    CUT_SOUND_VOICE_LIFECYCLE *voice;
                    if (sound->first_voice != 0) {
                        voice = owner->voices[sound->first_voice - 1];
                        voice->first = 0.0f;
                        voice->second = 0.0f;
                    }
                    if (sound->second_voice != 0) {
                        voice = owner->voices[sound->second_voice - 1];
                        voice->first = 0.0f;
                        voice->second = 0.0f;
                    }
                    if (sound->third_voice != 0) {
                        voice = owner->voices[sound->third_voice - 1];
                        voice->first = 0.0f;
                        voice->second = 0.0f;
                    }
                }
            } else if ((type->flags & CUTLOCATOR_DEBRIS) != 0) {
                if ((locator->flags & CUTLOC_PERSISTENT) != 0 && state->effect.index > -1) {
                    DebFreeInstantly(&state->effect.index);
                }
            } else if ((type->flags & CUTLOCATOR_VFX) != 0) {
                if (ReleaseLocatorVfxFn != NULL) {
                    ReleaseLocatorVfxFn(state->effect.index);
                }
                state->effect.index = -1;
                state->frame = 0.0f;
            }
        }
    }

    void CalculateLocatorDirection(i32 direction, NUMTX *matrix, NUVEC *out) {
        switch (direction) {
            case 0:
            case 1:
                out->z = 0.0f;
                out->x = 0.0f;
                out->y = 1.0f;
                return;
            case 2:
                out->z = 0.0f;
                out->x = 0.0f;
                out->y = -1.0f;
                return;
            case 3:
                out->x = -1.0f;
                out->y = 0.0f;
                out->z = 0.0f;
                break;
            case 4:
                out->x = 1.0f;
                out->y = 0.0f;
                out->z = 0.0f;
                break;
            case 5:
                out->x = 0.0f;
                out->y = -1.0f;
                out->z = 0.0f;
                break;
            case 6:
                out->x = 0.0f;
                out->y = 1.0f;
                out->z = 0.0f;
                break;
            case 7:
                out->x = 0.0f;
                out->y = 0.0f;
                out->z = 1.0f;
                break;
            case 8:
                out->x = 0.0f;
                out->y = 0.0f;
                out->z = -1.0f;
                break;
            default:
                return;
        }
        NuVecMtxRotate(out, out, matrix);
    }

    void CutGetJointOverrideMatrix(NUHGOBJ_EVAL *hierarchy, i32 index, NUMTX *matrix) {
        NUHGOBJ_EVAL_JOINT *joint = &hierarchy->joints[index];
        *matrix = NuMtxSetIdentityTemplate;
        for (;;) {
            if (joint->bind_matrix.m00 != 1.0f || joint->bind_matrix.m11 != 1.0f || joint->bind_matrix.m22 != 1.0f) {
                NuMtxMulVU0(matrix, &joint->bind_matrix, matrix);
            }
            if (joint->parent_index == 0xff) {
                break;
            }
            joint = &hierarchy->joints[joint->parent_index];
        }
        matrix->m02 = -matrix->m02;
        matrix->m12 = -matrix->m12;
        matrix->m20 = -matrix->m20;
        matrix->m21 = -matrix->m21;
        matrix->m23 = -matrix->m23;
        matrix->m32 = -matrix->m32;
        NuMtxTransposeR(matrix, matrix);
    }

    f32 CutSceneDebrisAxisSize = 0;
    i32 CutSceneDebrisProcessMode = 0;

    static void CutSceneLocatorDebrisUpdate(CUT_LOAD_LOCATOR *locator, CUT_LOAD_LOCATOR_SYSTEM *system, CUT_LOAD_LOCATOR_INSTANCE *instance,
                                            f32 frame, NUMTX *parent) {
        u16 effect = system->types[locator->type_index].function_index;
        NUANIM_TIME2 time;
        f32 scale;
        f32 rate;
        NUMTX matrix;
        NUVEC *position;
        if (effect == 0xffff || debtab[effect] == NULL) {
            return;
        }
        if (locator->animation != NULL) {
            NuAnimData2CalcTime(&locator->animation->prefix, frame, &time);
        }
        if (NuGCutLocatorIsVisble(locator, frame, &time, &scale, &rate) != 0) {
            if (scale < 0.0f && (locator->flags & CUTLOC_FINITE_SHOT) == 0) {
                // MATCH-EXCEPTION: the original negates with fldz/fsubrp (0 - scale), unary minus gives fchs.
                scale = (f32)debtab[effect]->frequency * (0.0f - scale);
            }
            if ((f64)scale > 0.10000000149011612) {
                if ((locator->flags & CUTLOC_FINITE_SHOT) != 0 && instance->effect.index != 0) {
                    return;
                }
                NuGCutLocatorCalcMtx(locator, frame, &matrix, &time);
                if ((locator->flags & CUTLOC_PIVOT) != 0) {
                    NuMtxPreTranslate(&matrix, &locator->pivot);
                }
                if (parent != NULL) {
                    NuMtxMul(&matrix, &matrix, parent);
                }
                position = &matrix.translation;
                if ((locator->flags & CUTLOC_FINITE_SHOT) != 0) {
                    i32 finite = -1;
                    AddScaledFiniteShotDebrisEffect(&finite, effect, position, 0, 0, 1, rate);
                    DebrisEmitterOrientationMtx(finite, &matrix);
                    instance->effect.index = 1;
                } else if ((locator->flags & CUTLOC_PERSISTENT) != 0) {
                    if (instance->effect.index == -1) {
                        AddDebrisEffect(&instance->effect.index, effect, position->x, position->y, position->z);
                        DebrisPopulateInstance(instance->effect.index, 0.0f);
                    }
                    if (instance->effect.index > -1) {
                        if (CutSceneDebrisProcessMode == 1) {
                            DebrisEmitterPos(instance->effect.index, position->x, position->y, position->z);
                        } else if (CutSceneDebrisProcessMode == 2) {
                            DebrisOrientationMtx(instance->effect.index, &matrix);
                        } else {
                            DebrisPosOrientationMtx(instance->effect.index, &matrix);
                        }
                    }
                    if (CutSceneDebrisAxisSize > 0.0f) {
                        NuRndrAxisArrowsMtx(&matrix, CutSceneDebrisAxisSize, 0);
                    }
                } else {
                    AddScaledVariableShotDebrisEffect2(effect, position, (i32)scale, debris_time_increment, &matrix, 0, rate);
                }
                return;
            }
        }
        if ((locator->flags & CUTLOC_PERSISTENT) != 0) {
            if (instance->effect.index > -1) {
                DebFreeInstantly(&instance->effect.index);
            }
        } else {
            instance->effect.index = 0;
        }
        instance->frame = 0.0f;
    }

    static void CutSceneLocatorVfxUpdate(CUT_LOAD_LOCATOR *locator, CUT_LOAD_LOCATOR_SYSTEM *system, CUT_LOAD_LOCATOR_INSTANCE *instance,
                                         f32 frame, NUMTX *parent) {
        i32 effect = system->types[locator->type_index].function_index;
        NUANIM_TIME2 time;
        f32 scale = 0.0f;
        NUMTX matrix;
        __declspec(align(16)) NUMTX aligned_matrix;
        if (effect < 0 || TriggerLocatorVfxFn == NULL || ReleaseLocatorVfxFn == NULL) {
            return;
        }
        if (locator->animation != NULL) {
            NuAnimData2CalcTime(&locator->animation->prefix, frame, &time);
        }
        if (NuGCutLocatorIsVisble(locator, frame, &time, &scale, NULL) != 0 && (f64)scale > 0.10000000149011612) {
            NuGCutLocatorCalcMtx(locator, frame, &matrix, &time);
            if ((locator->flags & CUTLOC_PIVOT) != 0) {
                NuMtxPreTranslate(&matrix, &locator->pivot);
            }
            if (parent != NULL) {
                NuMtxMul(&matrix, &matrix, parent);
            }
            CutMatrixAssignPrivate(&aligned_matrix, &matrix);
            if (instance->effect.index >= 0 && UpdateLocatorVfxFn != NULL) {
                UpdateLocatorVfxFn(instance->effect.index, &aligned_matrix);
            } else {
                instance->effect.index = TriggerLocatorVfxFn(effect, &aligned_matrix);
            }
        } else {
            if (instance->effect.index >= 0) {
                ReleaseLocatorVfxFn(instance->effect.index);
            }
            instance->effect.index = -1;
        }
    }

    static void CutRigidFixPtrs(CUT_SCENE_LOAD *scene, i32 string_delta, i32 relocation_delta, i32 mode) {
        CUT_LOAD_RIGID_SYSTEM *system;
        i32 i;
        if (scene->rigid_system != NULL) {
            system = (CUT_LOAD_RIGID_SYSTEM *)((u32)scene->rigid_system + string_delta);
            scene->rigid_system = system;
            system->rigids = system->rigids ? (CUT_LOAD_RIGID *)((u32)system->rigids + string_delta) : NULL;
            if (system->rigids != NULL) {
                for (i = 0; i < system->count; ++i) {
                    CUT_LOAD_RIGID *rigid = &system->rigids[i];
                    if (rigid->name != NULL) {
                        rigid->name = mode == 0 ? scene->strings + (u32)rigid->name - 1 : (char *)((u32)rigid->name + string_delta);
                    }
                    if (relocation_delta != 0) {
                        if (rigid->animation != NULL) {
                            rigid->animation = (NUANIMDATA2_SKELETAL *)NuAnimData2FixPtrs(rigid->animation, relocation_delta, mode, 0);
                        }
                        rigid->state_animation = StateAnimFixPtrs(rigid->state_animation, relocation_delta);
                    }
                }
            }
        }
    }

    static void CutSceneRigidFixUp(CUT_SCENE_LOAD *scene, NUGSCN *gscene) {
        CUT_LOAD_RIGID_SYSTEM *system = scene->rigid_system;
        CUT_LOAD_LOCATOR_SYSTEM *locators = scene->locator_system;
        nuhspecial_s handle;
        i32 i;
        if (gscene != NULL) {
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_RIGID *rigid = &system->rigids[i];
                if (NuSpecialFind(gscene, &handle, rigid->name, 1) != 0) {
                    rigid->flags |= CUTRIGID_FOUND;
                    rigid->scene = handle.scene;
                    if (handle.display_special != NULL) {
                        rigid->special = handle.display_special;
                    } else {
                        rigid->special = handle.special;
                    }
                } else {
                    CutSceneMissingObjectDiagnostic(rigid->name);
                }
                if (rigid->uses_locator != 0 && rigid->locator.index < 255) {
                    rigid->locator_index = (u8)rigid->locator.index;
                    rigid->locator.pointer = &locators->locators[rigid->locator.index];
                } else {
                    rigid->locator_index = 255;
                }
            }
        }
    }

    static void CutSceneRigidFixUpExtra(CUT_SCENE_LOAD *scene, NUGSCN *gscene) {
        CUT_LOAD_RIGID_SYSTEM *system = scene->rigid_system;
        nuhspecial_s handle;
        i32 i;
        if (gscene != NULL) {
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_RIGID *rigid = &system->rigids[i];
                if ((rigid->flags & CUTRIGID_FOUND) == 0) {
                    if (NuSpecialFind(gscene, &handle, rigid->name, 1) != 0) {
                        rigid->flags |= CUTRIGID_FOUND;
                        rigid->scene = handle.scene;
                        if (handle.display_special != NULL) {
                            rigid->special = handle.display_special;
                        } else {
                            rigid->special = handle.special;
                        }
                    } else {
                        CutSceneMissingObjectDiagnostic(rigid->name);
                    }
                }
            }
        }
    }

    void NuGCutRigidForceInstanced(void *asset) {
        CUT_LOAD_RIGID_SYSTEM *system = ((CUT_SCENE_LOAD *)asset)->rigid_system;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_RIGID *rigid = &system->rigids[i];
            rigid->flags |= CUTRIGID_INSTANCED;
        }
    }

    static CUT_LOAD_RIGID_INSTANCE_SYSTEM *CutRigidInstanceCreate(CUT_SCENE_LOAD *scene, VARIPTR *buffer, NUGSCN *gscene) {
        CUT_LOAD_RIGID_SYSTEM *system = scene->rigid_system;
        CUT_LOAD_RIGID_INSTANCE_SYSTEM *instance = NULL;
        i32 i;
        if (system != NULL && system->count != 0 && buffer != NULL) {
            buffer->addr = (buffer->addr + 15) & ~15;
            instance = (CUT_LOAD_RIGID_INSTANCE_SYSTEM *)buffer->void_ptr;
            buffer->addr += 4;
            instance->rigids = NULL;
            buffer->addr = (buffer->addr + 15) & ~15;
            instance->rigids = (CUT_LOAD_RIGID_INSTANCE *)buffer->void_ptr;
            buffer->addr += system->count * 16;
            memset(instance->rigids, 0, system->count * 16);
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_RIGID *rigid = &system->rigids[i];
                CUT_LOAD_RIGID_INSTANCE *target = &instance->rigids[i];
                if (gscene != NULL && gscene != rigid->scene) {
                    if (rigid->special != NULL) {
                        NUDISPLAY_LIST *display_list;
                        target->special.scene = gscene;
                        display_list = gscene->display_list;
                        if (display_list != NULL) {
                            i32 index = ((i32)rigid->special - (i32)rigid->scene->display_list->specials) / 0xd0;
                            target->special.display_special = &display_list->specials[index];
                            target->special.special = NULL;
                        } else {
                            i32 index = ((i32)rigid->special - (i32)rigid->scene->specials) / 0x4c;
                            target->special.special = (NUMTX *)&gscene->specials[index];
                            target->special.display_special = NULL;
                        }
                        if ((rigid->flags & CUTRIGID_INSTANCED) != 0) {
                            target->visible = rigid->flags & CUTRIGID_VISIBLE;
                        }
                    } else {
                        CutSceneMissingObjectDiagnostic(rigid->name);
                    }
                } else {
                    NUGSCN *owner = rigid->scene;
                    target->special.scene = owner;
                    if (owner != NULL && owner->display_list != NULL) {
                        target->special.special = NULL;
                        target->special.display_special = (nudisplay_special_s *)rigid->special;
                    } else {
                        target->special.special = (NUMTX *)rigid->special;
                        target->special.display_special = NULL;
                    }
                }
            }
        }
        return instance;
    }

    void PCCutRigidAni3(CUT_RIGID_ANIMATION *rigid, f32 frame, NUMTX *matrix) {
        f32 *values = NuAnimCurveExtractAllNodeCurves_3(rigid->animation, 0, frame, NULL);
        u32 flags = rigid->animation->node_flags[0];
        NUVEC translation;
        NUVEC scale;
        NUVEC rotation;
        if (flags & 1) {
            NUANGVEC angle;
            rotation.x = values[3];
            rotation.y = values[4];
            rotation.z = values[5];
            angle.x = (i32)(rotation.x * AIPathAngularScale);
            angle.y = (i32)(rotation.y * AIPathAngularScale);
            angle.z = (i32)(rotation.z * AIPathAngularScale);
            NuMtxSetRotateXYZ(matrix, &angle);
        } else {
            NuMtxSetIdentity(matrix);
        }
        if (flags & 8) {
            scale.x = values[6];
            scale.y = values[7];
            scale.z = values[8];
            NuMtxPreScale(matrix, &scale);
        }
        translation.x = values[0];
        translation.y = values[1];
        translation.z = values[2];
        NuMtxTranslate(matrix, &translation);
        matrix->m02 = -matrix->m02;
        matrix->m12 = -matrix->m12;
        matrix->m20 = -matrix->m20;
        matrix->m21 = -matrix->m21;
        matrix->m23 = -matrix->m23;
        matrix->m32 = -matrix->m32;
        NuMtxTranslate(matrix, &rigid->base_matrix.translation);
    }

    void NuGCutRigidCalcMtx(CUT_LOAD_RIGID *rigid, f32 frame, NUMTX *matrix) {
        NUANIM_TIME2 time;
        DWA_CURVE_CELL *curves;
        i8 *types;
        u8 flags;
        NUVEC translation;
        NUVEC scale;
        if (rigid->animation != NULL) {
            if (rigid->animation->prefix.header.magic >= 0x414e4934 && rigid->animation->prefix.header.magic <= 0x414e4935) {
                PCCutRigidAni3((CUT_RIGID_ANIMATION *)rigid, frame, matrix);
                return;
            }
            types = rigid->animation->prefix.curve_types;
            curves = rigid->animation->prefix.curves;
            flags = rigid->animation->node_flags[0];
            NuAnimData2CalcTime(&rigid->animation->prefix, frame, &time);
            if (flags & 1) {
                f32 rx = types[3] == 0 ? curves[3].constant : NuAnimCurve2CalcValEx(&curves[3], &time, (types)[3]);
                f32 ry = types[4] == 0 ? curves[4].constant : NuAnimCurve2CalcValEx(&curves[4], &time, (types)[4]);
                f32 rz = types[5] == 0 ? curves[5].constant : NuAnimCurve2CalcValEx(&curves[5], &time, (types)[5]);
                NUANGVEC angle;
                angle.x = (i32)(rx * AIPathAngularScale);
                angle.y = (i32)(ry * AIPathAngularScale);
                angle.z = (i32)(rz * AIPathAngularScale);
                NuMtxSetRotateXYZ(matrix, &angle);
            } else {
                NuMtxSetIdentity(matrix);
            }
            if (flags & 8) {
                scale.x = types[6] == 0 ? curves[6].constant : NuAnimCurve2CalcValEx(&curves[6], &time, (types)[6]);
                scale.y = types[7] == 0 ? curves[7].constant : NuAnimCurve2CalcValEx(&curves[7], &time, (types)[7]);
                scale.z = types[8] == 0 ? curves[8].constant : NuAnimCurve2CalcValEx(&curves[8], &time, (types)[8]);
                NuMtxPreScale(matrix, &scale);
            }
            translation.x = types[0] == 0 ? curves[0].constant : NuAnimCurve2CalcValEx(&curves[0], &time, (types)[0]);
            translation.y = types[1] == 0 ? curves[1].constant : NuAnimCurve2CalcValEx(&curves[1], &time, (types)[1]);
            translation.z = types[2] == 0 ? curves[2].constant : NuAnimCurve2CalcValEx(&curves[2], &time, (types)[2]);
            NuMtxTranslate(matrix, &translation);
            matrix->m02 = -matrix->m02;
            matrix->m12 = -matrix->m12;
            matrix->m20 = -matrix->m20;
            matrix->m21 = -matrix->m21;
            matrix->m23 = -matrix->m23;
            matrix->m32 = -matrix->m32;
            NuMtxTranslate(matrix, &rigid->matrix.translation);
        } else {
            *matrix = rigid->matrix;
        }
    }

    i32 instNuGCutSceneHasInstancedRigids(INSTNUGCUTSCENE *instance) {
        CUT_LOAD_RIGID_SYSTEM *system = instance->scene->rigid_system;
        i32 count = system->count;
        i32 i;
        for (i = 0; i < count; ++i) {
            if ((system->rigids[i].flags & CUTRIGID_FOUND) != 0 && (system->rigids[i].flags & CUTRIGID_INSTANCED) != 0) {
                return 1;
            }
        }
        return 0;
    }

    static void CutSceneRigidSysReset(CUT_LOAD_RIGID_INSTANCE_SYSTEM *states, CUT_LOAD_RIGID_SYSTEM *system) {
        u32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_RIGID *rigid = &system->rigids[i];
            CUT_LOAD_RIGID_INSTANCE *state = &states->rigids[i];
            state->state_index = 0;
            if ((rigid->flags & CUTRIGID_FOUND) != 0) {
                if ((rigid->flags & CUTRIGID_INSTANCED) != 0) {
                    state->visible = rigid->flags & CUTRIGID_VISIBLE;
                } else {
                    if ((rigid->flags & CUTRIGID_VISIBLE) != 0) {
                        NuSpecialSetVisibility(&state->special, 1);
                    } else {
                        NuSpecialSetVisibility(&state->special, 0);
                    }
                    NuSpecialSetDrawMtx(&state->special, &rigid->matrix);
                }
            }
        }
    }

    static void CutSceneRigidSysStart(CUT_LOAD_RIGID_INSTANCE_SYSTEM *states, CUT_LOAD_RIGID_SYSTEM *system) {
        u32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_RIGID *rigid = &system->rigids[i];
            CUT_LOAD_RIGID_INSTANCE *state = &states->rigids[i];
            state->state_index = 0;
            if ((rigid->flags & CUTRIGID_FOUND) != 0 && (rigid->flags & CUTRIGID_INSTANCED) != 0) {
                state->visible = rigid->flags & CUTRIGID_VISIBLE;
            }
        }
    }

    static void CutSceneEndRigidsPC(INSTNUGCUTSCENE *owner, f32 frame) {
        INSTNUGCUTSCENE *instance = owner;
        CUT_LOAD_RIGID_SYSTEM *system = instance->scene->rigid_system;
        CUT_LOAD_RIGID_INSTANCE_SYSTEM *objects = instance->rigid_instance;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_RIGID *source = &system->rigids[i];
            CUT_LOAD_RIGID_INSTANCE *object = &objects->rigids[i];
            if ((source->flags & CUTRIGID_FOUND) != 0 && (source->flags & CUTRIGID_INSTANCED) == 0) {
                NUMTX matrix;
                if (source->state_animation != NULL) {
                    u8 visible;
                    if (StateAnimEvaluate(source->state_animation, &object->state_index, &visible, frame) != 0) {
                        if (visible != 0) {
                            NuSpecialSetVisibility(&object->special, 1);
                        } else {
                            NuSpecialSetVisibility(&object->special, 0);
                        }
                    }
                }
                if (NuSpecialGetVisibilityFn(&object->special) == 0) {
                    continue;
                }
                NuGCutRigidCalcMtx(source, frame, &matrix);
                if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                    NuMtxMul(&matrix, &matrix, &instance->matrix);
                }
                NuSpecialSetDrawMtx(&object->special, &matrix);
            }
        }
    }

    i32 instNuGCutGetNextRigidInfo(INSTNUGCUTSCENE *owner, f32 frame, i32 index, NUMTX *matrix, nuhspecial_s *special) {
        INSTNUGCUTSCENE *instance = owner;
        CUT_LOAD_RIGID_SYSTEM *system = instance->scene->rigid_system;
        CUT_LOAD_RIGID *rigid;
        CUT_LOAD_RIGID_INSTANCE *object;
        if (system == NULL) {
            return 0;
        }
        if (index >= system->count) {
            return 0;
        }
        rigid = &system->rigids[index];
        object = &instance->rigid_instance->rigids[index];
        if ((rigid->flags & (CUTRIGID_INSTANCED | CUTRIGID_FOUND)) != 0) {
            NuGCutRigidCalcMtx(rigid, frame, matrix);
            if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                NuMtxMul(matrix, matrix, &instance->matrix);
            }
            *special = object->special;
        }
        return index + 1;
    }

    static void CutCharacterFixPtrs(CUT_SCENE_LOAD *scene, i32 string_delta, i32 relocation_delta, i32 mode) {
        CUT_LOAD_CHARACTER_SYSTEM *system;
        i32 i;
        if (scene->character_system != NULL) {
            system = (CUT_LOAD_CHARACTER_SYSTEM *)((u32)scene->character_system + string_delta);
            scene->character_system = system;
            system->characters = system->characters ? (CUT_LOAD_CHARACTER *)((u32)system->characters + string_delta) : NULL;
            if (system->characters != NULL) {
                for (i = 0; i < system->count; ++i) {
                    CUT_LOAD_CHARACTER *character = &system->characters[i];
                    if (character->name != NULL) {
                        if (mode == 0) {
                            character->name = scene->strings + (u32)character->name - 1;
                        } else {
                            character->name = (char *)((u32)character->name + string_delta);
                        }
                    }
                    if (relocation_delta != 0) {
                        if (character->animation != NULL) {
                            character->animation =
                                (NUANIMDATA2_SKELETAL *)NuAnimData2FixPtrs(character->animation, relocation_delta, mode, 0);
                        }
                        if (character->face_animation != NULL) {
                            character->face_animation =
                                (ANI3_HEADER *)NuAnimData2FixPtrs(character->face_animation, relocation_delta, mode, 0);
                        }
                        if (character->extra_animation != NULL) {
                            character->extra_animation =
                                (NUANIMDATA2 *)NuAnimData2FixPtrs(character->extra_animation, relocation_delta, mode, 0);
                        }
                    }
                }
            }
            if ((scene->version & 0xff) >= 4) {
                scene->character_animations =
                    scene->character_animations ? (CUT_LOAD_CHARACTER_ANIMATION *)((u32)scene->character_animations + string_delta) : NULL;
                if (system->characters != NULL && scene->character_animations != NULL) {
                    for (i = 0; i < system->count; ++i) {
                        if (scene->character_animations[i].animation != NULL) {
                            scene->character_animations[i].animation =
                                NuAnimData2FixPtrs(scene->character_animations[i].animation, relocation_delta, mode, 0);
                        }
                    }
                }
            }
        }
    }

    void (*NuCutSceneFindCharacters)(CUT_SCENE_LOAD *) = 0;

    static void CutSceneFindCharacters(CUT_SCENE_LOAD *scene) {
        if (NuCutSceneFindCharacters != NULL) {
            NuCutSceneFindCharacters(scene);
        }
    }

    void (*NuCutSceneDestroyCharacters)(void *) = 0;

    static void CutSceneDestroyCharacterSys(CUT_SCENE_LOAD *scene) {
        if (NuCutSceneDestroyCharacters != NULL) {
            NuCutSceneDestroyCharacters(scene);
        }
    }

    void (*NuCutSceneCharacterCreateData)(CUT_LOAD_CHARACTER *, CUT_LOAD_CHARACTER_INSTANCE *, VARIPTR *) = 0;

    static CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *CutCharacterInstanceCreate(CUT_SCENE_LOAD *scene, VARIPTR *buffer) {
        CUT_LOAD_CHARACTER_SYSTEM *system = scene->character_system;
        CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *instance = NULL;
        i32 i;
        if (system != NULL && system->count != 0 && buffer != NULL) {
            buffer->addr = (buffer->addr + 15) & ~15;
            instance = (CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *)buffer->void_ptr;
            buffer->addr += 4;
            instance->characters = NULL;
            buffer->addr = (buffer->addr + 15) & ~15;
            instance->characters = (CUT_LOAD_CHARACTER_INSTANCE *)buffer->void_ptr;
            buffer->addr += system->count * 24;
            memset(instance->characters, 0, system->count * 24);
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_CHARACTER *character = &system->characters[i];
                CUT_LOAD_CHARACTER_INSTANCE *target = &instance->characters[i];
                target->animation_a = 255;
                target->current_animation = 255;
                if ((character->flags & 2) != 0) {
                    if (NuCutSceneCharacterCreateData != NULL) {
                        NuCutSceneCharacterCreateData(character, target, buffer);
                    }
                } else {
                    target->model = character->model;
                }
            }
        }
        return instance;
    }

    void (*NuCutSceneCharacterDestroyData)(void *, void *) = 0;

    static void CutSceneDestroyCharactersPC(INSTNUGCUTSCENE *instance) {
        CUT_LOAD_CHARACTER_SYSTEM *system = instance->scene->character_system;
        CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *characters = instance->character_instance;
        i32 i;
        if (system != NULL && system->count != 0) {
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_CHARACTER_INSTANCE *state = &characters->characters[i];
                CUT_LOAD_CHARACTER *character = &system->characters[i];
                if ((character->flags & 2) != 0 && NuCutSceneCharacterDestroyData != NULL) {
                    NuCutSceneCharacterDestroyData(character, state);
                }
            }
        }
    }

    void (*NuCutSceneCharacterProcess)(INSTNUGCUTSCENE *, void *, void *, void *, f32, i32) = NULL;

    static void CutSceneCharacterSysUpdate(INSTNUGCUTSCENE *instance, f32 frame, i32 paused) {
        CUT_SCENE_LOAD *scene = instance->scene;
        CUT_LOAD_CHARACTER_SYSTEM *system = scene->character_system;
        CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *states = instance->character_instance;
        i32 i;
        if (NuCutSceneCharacterProcess != NULL) {
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_CHARACTER_INSTANCE *state = &states->characters[i];
                if (state->model != NULL) {
                    NuCutSceneCharacterProcess(instance, scene, state, &system->characters[i], frame, paused);
                }
            }
        }
    }

    void (*NuCutSceneCharacterRender)(INSTNUGCUTSCENE *, void *, void *, void *, f32, i32) = 0;

    static void CutSceneCharacterSysRender(INSTNUGCUTSCENE *instance, f32 frame, i32 paused) {
        CUT_SCENE_LOAD *scene = instance->scene;
        CUT_LOAD_CHARACTER_SYSTEM *system = scene->character_system;
        CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *states = instance->character_instance;
        i32 i;
        if (NuCutSceneCharacterRender != NULL) {
            for (i = 0; i < system->count; ++i) {
                CUT_LOAD_CHARACTER_INSTANCE *state = &states->characters[i];
                if (state->model != NULL) {
                    NuCutSceneCharacterRender(instance, scene, state, &system->characters[i], frame, paused);
                }
            }
        }
    }

    void (*NuCutSceneCharacterRelease)(void *, void *) = 0;
    void (*NuCutSceneCharacterEval)(INSTNUGCUTSCENE *, void *, void *, void *, f32) = 0;

    static void CutSceneEndCharactersPC(INSTNUGCUTSCENE *owner, f32 frame) {
        INSTNUGCUTSCENE *instance = owner;
        CUT_SCENE_LOAD *scene = instance->scene;
        CUT_LOAD_CHARACTER_SYSTEM *system = scene->character_system;
        CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *characters = instance->character_instance;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_CHARACTER *source = &system->characters[i];
            CUT_LOAD_CHARACTER_INSTANCE *character = &characters->characters[i];
            if (character->model != NULL) {
                if ((source->flags & CUT_CHARACTER_MODEL_ONLY) == 0 && NuCutSceneCharacterEval != NULL) {
                    NuCutSceneCharacterEval(owner, scene, character, source, frame);
                }
                if (nu_current_thread_id == 0 && NuCutSceneCharacterRelease != NULL) {
                    NuCutSceneCharacterRelease(character, source);
                }
            }
        }
    }

    static void CutSceneReleaseInstanceCharacters(INSTNUGCUTSCENE *instance) {
        CUT_LOAD_CHARACTER_SYSTEM *system = instance->scene->character_system;
        CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *states = instance->character_instance;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_CHARACTER_INSTANCE *state = &states->characters[i];
            if (state->model != NULL && NuCutSceneCharacterRelease != NULL) {
                NuCutSceneCharacterRelease(state, &system->characters[i]);
            }
        }
    }

    i32 PCCutAni3CurveInteger(ANI3_HEADER *animation, f32 *values, i32 index) {
        i32 raw;
        if (animation->curve_types[index] != 10) {
            return (i32)(values[index] < 0.0f ? values[index] - NuQFntHalfScale : values[index] + NuQFntHalfScale);
        }
        memcpy(&raw, &values[index], sizeof(raw));
        return raw;
    }

    void PCCutCharacterAni3(CUT_CHARACTER_ANIMATION *character, f32 frame, NUMTX *matrix, i32 *visible, u32 *animation_index,
                            f32 *animation_rate, f32 *blend_time, f32 *start_frame, i32 *layer_mask) {
        ANI3_HEADER *animation = character->animation;
        f32 *values = NuAnimCurveExtractAllNodeCurves_3(animation, 0, frame, NULL);
        u32 flags = animation->node_flags[0];
        NUVEC scale;
        NUVEC base_scale;
        NUANGVEC angle;
        if (animation->curve_count > 6) {
            *visible = (i32)(values[6] < 0.0f ? values[6] - 0.5 : values[6] + 0.5);
        } else {
            *visible = character->flags & 1;
        }
        if (animation_index != NULL) {
            if (animation->curve_count > 7) {
                // MATCH-EXCEPTION: the original converts through a signed i32 store; the header declares the parameter u32 *.
                *(i32 *)animation_index = (i32)(values[7] < 0.0f ? values[7] - 0.5 : values[7] + 0.5);
            } else {
                *animation_index = character->animation_index;
            }
            if (start_frame != NULL) {
                if (*animation_index != 0 && *animation_index != 255) {
                    if (animation->curve_count > 10) {
                        *start_frame = values[10];
                    } else {
                        *start_frame = character->start_frame;
                    }
                } else {
                    *start_frame = 0.0f;
                }
            }
        } else if (start_frame != NULL) {
            *start_frame = 0.0f;
        }
        if (*visible == 0) {
            return;
        }
        if (layer_mask != NULL) {
            if (animation->curve_count > 11) {
                *layer_mask = PCCutAni3CurveInteger(animation, values, 11);
            } else {
                *layer_mask = -1;
            }
        }
        if (flags & 1) {
            angle.x = (i32)(values[3] * AIPathAngularScale);
            angle.y = (i32)(values[4] * AIPathAngularScale);
            angle.z = (i32)(values[5] * AIPathAngularScale);
            NuMtxSetRotateXYZ(matrix, &angle);
        } else {
            NuMtxSetIdentity(matrix);
        }
        NuMtxTranslate(matrix, (NUVEC *)values);
        matrix->m02 = -matrix->m02;
        matrix->m12 = -matrix->m12;
        matrix->m20 = -matrix->m20;
        matrix->m21 = -matrix->m21;
        matrix->m23 = -matrix->m23;
        matrix->m32 = -matrix->m32;
        scale = *NuMtxGetScale(&base_scale, &character->base_matrix);
        NuMtxPreScale(matrix, &scale);
        if (animation_rate != NULL) {
            if (animation->curve_count > 9) {
                *animation_rate = values[9];
            } else {
                *animation_rate = character->animation_rate;
            }
        }
        if (blend_time != NULL) {
            if (animation->curve_count > 8) {
                *blend_time = values[8];
            } else {
                *blend_time = character->blend_time;
            }
        }
    }

    void NuGCutCharAnimProcess(CUT_LOAD_CHARACTER *character, f32 frame, NUMTX *matrix, i32 *visible, u32 *animation_index,
                               f32 *animation_rate, f32 *blend_time, f32 *start_frame, i32 *layer_mask) {
        NUANIM_TIME2 time;
        DWA_CURVE_CELL *curves;
        i8 *types;
        i32 flags;
        NUVEC translation;
        NUVEC scale;
        NUVEC rotation;
        if (character->animation != NULL) {
            if (character->animation->prefix.header.magic >= 0x414e4934 && character->animation->prefix.header.magic <= 0x414e4935) {
                PCCutCharacterAni3((CUT_CHARACTER_ANIMATION *)character, frame, matrix, visible, animation_index, animation_rate,
                                   blend_time, start_frame, layer_mask);
                return;
            }
            NuAnimData2CalcTime(&character->animation->prefix, frame, &time);
            curves = character->animation->prefix.curves;
            types = character->animation->prefix.curve_types;
            flags = character->animation->node_flags[0];
            if (character->animation->prefix.curve_count > 6) {
                f32 value = types[6] == 0 ? curves[6].constant : NuAnimCurve2CalcValEx(&curves[6], &time, (types)[6]);
                *visible = (i32)value;
            } else {
                *visible = character->flags & 1;
            }
            if (animation_index != NULL) {
                if (character->animation->prefix.curve_count > 7) {
                    f32 value = types[7] == 0 ? curves[7].constant : NuAnimCurve2CalcValEx(&curves[7], &time, (types)[7]);
                    if (value < 0.0f) {
                        *animation_index = 255;
                    } else {
                        *animation_index = (i32)value;
                    }
                } else {
                    *animation_index = character->animation_index;
                }
                if (start_frame != NULL) {
                    if (*animation_index == 0 || *animation_index == 255) {
                        *start_frame = 0.0f;
                    } else if (character->animation->prefix.curve_count > 10) {
                        f32 value = types[10] == 0 ? curves[10].constant : NuAnimCurve2CalcValEx(&curves[10], &time, (types)[10]);
                        *start_frame = value;
                    } else {
                        *start_frame = character->start_frame;
                    }
                }
            } else if (start_frame != NULL) {
                *start_frame = 0.0f;
            }
            if (*visible == 0) {
                return;
            }
            if (layer_mask != NULL) {
                if (character->animation->prefix.curve_count > 11) {
                    f32 value = types[11] == 0 ? curves[11].constant : NuAnimCurve2CalcValEx(&curves[11], &time, (types)[11]);
                    *layer_mask = (i32)value;
                } else {
                    *layer_mask = -1;
                }
            }
            if (flags & 1) {
                NUANGVEC angle;
                rotation.x = types[3] == 0 ? curves[3].constant : NuAnimCurve2CalcValEx(&curves[3], &time, (types)[3]);
                rotation.y = types[4] == 0 ? curves[4].constant : NuAnimCurve2CalcValEx(&curves[4], &time, (types)[4]);
                rotation.z = types[5] == 0 ? curves[5].constant : NuAnimCurve2CalcValEx(&curves[5], &time, (types)[5]);
                angle.x = (i32)(rotation.x * AIPathAngularScale);
                angle.y = (i32)(rotation.y * AIPathAngularScale);
                angle.z = (i32)(rotation.z * AIPathAngularScale);
                NuMtxSetRotateXYZ(matrix, &angle);
            } else {
                NuMtxSetIdentity(matrix);
            }
            translation.x = types[0] == 0 ? curves[0].constant : NuAnimCurve2CalcValEx(&curves[0], &time, (types)[0]);
            translation.y = types[1] == 0 ? curves[1].constant : NuAnimCurve2CalcValEx(&curves[1], &time, (types)[1]);
            translation.z = types[2] == 0 ? curves[2].constant : NuAnimCurve2CalcValEx(&curves[2], &time, (types)[2]);
            NuMtxTranslate(matrix, &translation);
            matrix->m02 = -matrix->m02;
            matrix->m12 = -matrix->m12;
            matrix->m20 = -matrix->m20;
            matrix->m21 = -matrix->m21;
            matrix->m23 = -matrix->m23;
            matrix->m32 = -matrix->m32;
            scale = *NuMtxGetScale(&scale, &character->matrix);
            NuMtxPreScale(matrix, &scale);
            if (animation_rate != NULL) {
                if (character->animation->prefix.curve_count > 9) {
                    f32 value = types[9] == 0 ? curves[9].constant : NuAnimCurve2CalcValEx(&curves[9], &time, (types)[9]);
                    *animation_rate = value;
                } else {
                    *animation_rate = character->animation_rate;
                }
            }
            if (blend_time != NULL) {
                if (character->animation->prefix.curve_count > 8) {
                    f32 value = types[8] == 0 ? curves[8].constant : NuAnimCurve2CalcValEx(&curves[8], &time, (types)[8]);
                    *blend_time = value;
                } else {
                    *blend_time = character->blend_time;
                }
            }
        } else {
            *visible = character->flags & 1;
            if (animation_index != NULL) {
                *animation_index = character->animation_index;
            }
            *matrix = character->matrix;
            if (animation_rate != NULL) {
                *animation_rate = character->animation_rate;
            }
            if (blend_time != NULL) {
                *blend_time = character->blend_time;
            }
        }
    }

    void NuSetCutSceneGetHGObjFn(NUHGOBJ_EVAL *(*callback)(INSTNUGCUTSCENE *, i32)) {
        NuCutSceneGetHGObj = callback;
    }

    void NuSetCutSceneCharacterProcessFn(void (*callback)(INSTNUGCUTSCENE *, void *, void *, void *, f32, i32)) {
        NuCutSceneCharacterProcess = callback;
    }

    void NuSetCutSceneCharacterRenderFn(CUT_DRAW_RENDER_CALLBACK callback) {
        NuCutSceneCharacterRender = callback;
    }

    void NuSetCutSceneCharacterEvalFn(CUT_DRAW_EVAL_CALLBACK callback) {
        NuCutSceneCharacterEval = callback;
    }

    void NuSetCutSceneCharacterReleaseFn(void (*callback)(void *, void *)) {
        NuCutSceneCharacterRelease = callback;
    }

    void NuSetCutSceneFindCharactersFn(void (*callback)(CUT_SCENE_LOAD *)) {
        NuCutSceneFindCharacters = callback;
    }

    void NuSetCutSceneDestroyCharactersFn(void (*callback)(void *)) {
        NuCutSceneDestroyCharacters = callback;
    }

    void (*NuCutSceneResetCharacters)(INSTNUGCUTSCENE *) = 0;

    void NuSetCutSceneResetCharactersFn(void (*callback)(INSTNUGCUTSCENE *)) {
        NuCutSceneResetCharacters = callback;
    }

    void NuSetCutSceneCharacterCreateDataFn(void (*callback)(CUT_LOAD_CHARACTER *, CUT_LOAD_CHARACTER_INSTANCE *, VARIPTR *)) {
        NuCutSceneCharacterCreateData = callback;
    }

    void NuSetCutSceneCharacterDestroyDataFn(void (*callback)(void *, void *)) {
        NuCutSceneCharacterDestroyData = callback;
    }

    void (*NuCutSceneRigidCollisionCheck)(struct cut_load_rigid_s *, NUMTX *) = NULL;

    void NuSetCutSceneRigidCollisionCheckFn(void (*callback)(CUT_LOAD_RIGID *, NUMTX *)) {
        NuCutSceneRigidCollisionCheck = callback;
    }

    void NuSetCutSceneRequestSFXFn(i32 (*callback)(char *)) {
        NuCutSceneRequestSFX = callback;
    }

    void (*NuCutSceneSFXUpdate)(CUT_LOAD_LOCATOR_SYSTEM *, CUT_LOAD_LOCATOR_INSTANCE *, CUT_LOAD_LOCATOR *, f32, NUMTX *, i32) = 0;

    void NuSetCutSceneSFXUpdateFn(void (*callback)(CUT_LOAD_LOCATOR_SYSTEM *, CUT_LOAD_LOCATOR_INSTANCE *, CUT_LOAD_LOCATOR *, f32, NUMTX *,
                                                   i32)) {
        NuCutSceneSFXUpdate = callback;
    }

    void (*NuCutSceneSFXFixUp)(INSTNUGCUTSCENE *) = NULL;

    void NuSetCutSceneSFXFixUpFn(void (*callback)(INSTNUGCUTSCENE *)) {
        NuCutSceneSFXFixUp = callback;
    }

    void (*NuCutSceneRigidPostRender)(void *, nuhspecial_s *, NUMTX *) = 0;

    void NuSetCutSceneRigidPostRenderFn(CUT_DRAW_RIGID_CALLBACK callback) {
        NuCutSceneRigidPostRender = callback;
    }

    static void CutTriggerFixPtrs(CUT_SCENE_LOAD *scene, i32 string_delta) {
        CUT_LOAD_TRIGGER_SYSTEM *system = scene->trigger_system;
        i32 i;
        if (system != NULL) {
            system = (CUT_LOAD_TRIGGER_SYSTEM *)((u32)system + string_delta);
            scene->trigger_system = system;
            system->events = system->events ? (CUT_LOAD_TRIGGER_EVENT *)((u32)system->events + string_delta) : NULL;
            if (system->events != NULL) {
                for (i = 0; i < system->count; ++i) {
                    CUT_LOAD_TRIGGER_EVENT *event = &system->events[i];
                    event->name = event->name ? (char *)((u32)event->name + string_delta) : NULL;
                    event->state_animation = StateAnimFixPtrs(event->state_animation, string_delta);
                }
            }
        }
    }

    static void CutSceneTriggerFixUp(CUT_SCENE_LOAD *scene, CUT_LOAD_TRIGGER_OWNER *owner) {
        CUT_LOAD_TRIGGER_SYSTEM *system = scene->trigger_system;
        i32 i;
        i32 j;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_TRIGGER_EVENT *event = &system->events[i];
            for (j = 0; j < owner->count; ++j) {
                event->index = -1;
                if (NuStrICmp(event->name, owner->entries[j].name) == 0) {
                    event->index = (i16)j;
                    break;
                }
            }
            if (event->index == -1) {
                CutSceneLoadDiagnostic(event->name);
            }
        }
    }

    static CUT_LOAD_TRIGGER_INSTANCE *CutTriggerInstanceCreate(CUT_SCENE_LOAD *scene, VARIPTR *buffer, CUT_LOAD_TRIGGER_OWNER *owner) {
        i32 count = scene->trigger_system->count;
        CUT_LOAD_TRIGGER_INSTANCE *instance;
        buffer->addr = (buffer->addr + 15) & ~15;
        instance = (CUT_LOAD_TRIGGER_INSTANCE *)buffer->void_ptr;
        buffer->addr += 8;
        memset(instance, 0, sizeof(*instance));
        instance->owner = owner;
        instance->states = (CUT_LOAD_TRIGGER_STATE *)buffer->void_ptr;
        buffer->addr += count * sizeof(CUT_LOAD_TRIGGER_STATE);
        memset(instance->states, 0, count * sizeof(CUT_LOAD_TRIGGER_STATE));
        return instance;
    }

    static void CutSceneTriggerSysUpdate(INSTNUGCUTSCENE *instance, f32 frame) {
        CUT_LOAD_TRIGGER_INSTANCE *states = instance->trigger_instance;
        CUT_LOAD_TRIGGER_SYSTEM *system = instance->scene->trigger_system;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_TRIGGER_EVENT *event = &system->events[i];
            u8 value;
            if (event->state_animation != NULL) {
                CUT_LOAD_TRIGGER_STATE *state = &states->states[i];
                if (StateAnimEvaluate(event->state_animation, &state->state_index, &value, frame) != 0) {
                    if (value != 0) {
                        states->owner->trigger_states[event->index].flags |= 1;
                    } else {
                        states->owner->trigger_states[event->index].flags &= ~1;
                    }
                }
            }
        }
    }

    static void CutTriggerSysStart(INSTNUGCUTSCENE *instance) {
        CUT_LOAD_TRIGGER_INSTANCE *states = instance->trigger_instance;
        CUT_LOAD_TRIGGER_SYSTEM *system = instance->scene->trigger_system;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            states->states[i].state_index = 0;
        }
    }

    static void CutSceneTriggerSysReset(INSTNUGCUTSCENE *instance) {
        CUT_LOAD_TRIGGER_INSTANCE *states = instance->trigger_instance;
        CUT_LOAD_TRIGGER_SYSTEM *system = instance->scene->trigger_system;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_TRIGGER_EVENT *event = &system->events[i];
            u8 value;
            CUT_LOAD_TRIGGER_STATE *state = &states->states[i];
            state->state_index = 0;
            if (StateAnimEvaluate(event->state_animation, &state->state_index, &value, 1.0f) != 0) {
                if (value != 0) {
                    states->owner->trigger_states[event->index].flags |= 1;
                } else {
                    states->owner->trigger_states[event->index].flags &= ~1;
                }
            }
        }
    }

    void instNuGCutSceneCalculateAverageCentre(INSTNUGCUTSCENE *instance, NUMTX *matrix, NUVEC *out) {
        f32 count = 0.0f;
        i32 i;
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        if (instance == NULL || instance->scene == NULL || instance->scene->rigid_system == NULL ||
            instance->rigid_instance->rigids == NULL) {
            return;
        }
        for (i = 0; i < instance->scene->rigid_system->count; ++i) {
            if (NuSpecialExistsFn(&instance->rigid_instance->rigids[i].special) != 0) {
                NUVEC *position = NuSpecialGetPos(&instance->rigid_instance->rigids[i].special);
                out->x += position->x;
                out->y += position->y;
                out->z += position->z;
                count += 1.0;
            }
        }
        if (count > 0.0f) {
            count = 1.0f / count;
            out->x *= count;
            out->y *= count;
            out->z *= count;
        }
        if (matrix != NULL) {
            NuVecMtxTransform(&instance->center, &instance->center, matrix);
        }
    }

    void *DefragCutSceneEndMem = NULL;
    i32 DefragCutSceneListSize = 0;
    void *DefragCutSceneBaseMem = NULL;
    void *DefragInstBaseMem = NULL;
    void *DefragInstEndMem = NULL;
    CUT_CLEANUP_ENTRY *DefragCutSceneListBase = NULL;
    INSTNUGCUTSCENE *(*DefragGetInstFn)(void *) = NULL;
    CUT_CLEANUP_ENTRY *DefragCutSceneList = NULL;
    INSTNUGCUTSCENE *(*DefragCreateInstFn)(void *, CUT_SCENE_LOAD *, VARIPTR *) = NULL;
    void (*DefragInstDestroyedFn)(void *) = NULL;

    void instNuGCutSceneResetCleanUp(void *list_storage, void *cut_base, void *cut_end, void *inst_base, void *inst_end,
                                     INSTNUGCUTSCENE *(*get_inst)(void *),
                                     INSTNUGCUTSCENE *(*create_inst)(void *, CUT_SCENE_LOAD *, VARIPTR *), void (*inst_destroyed)(void *)) {
        DefragCutSceneList = (CUT_CLEANUP_ENTRY *)(((u32)list_storage + 3) & ~3);
        DefragCutSceneListBase = DefragCutSceneList;
        DefragCutSceneBaseMem = cut_base;
        DefragCutSceneEndMem = cut_end;
        DefragInstBaseMem = inst_base;
        DefragInstEndMem = inst_end;
        DefragGetInstFn = get_inst;
        DefragCreateInstFn = create_inst;
        DefragInstDestroyedFn = inst_destroyed;
        DefragCutSceneListSize = 0;
        if (list_storage == NULL || cut_base == NULL) {
            ((void (*)(void))CutSceneLoadDiagnostic)();
        }
        if (get_inst == NULL || create_inst == NULL || inst_destroyed == NULL) {
            ((void (*)(void))CutSceneLoadDiagnostic)();
        }
    }

    void instNuGCutSceneAddCleanUpItem(void *handle, i32 enabled) {
        INSTNUGCUTSCENE *instance = DefragGetInstFn(handle);
        CUT_CLEANUP_ENTRY *entry;
        if ((instance->flags_88 & NUGCUTSCENE_INST_PLAYING) != 0) {
            ((void (*)(void))CutSceneLoadDiagnostic)();
        }
        entry = DefragCutSceneList++;
        entry->handle = handle;
        entry->scene = instance->scene;
        entry->accumulated_duration = instance->accumulated_duration;
        entry->flags = enabled ? 7 : 0;
        ++DefragCutSceneListSize;
    }

    void DisplayCutSceneMemory(void) {
        CUT_CLEANUP_ENTRY *entry;
        CUT_CLEANUP_ENTRY *end;
        INSTNUGCUTSCENE *instance;
        CUT_SCENE_LOAD *scene;
        f32 scale;
        f32 start_x;
        f32 end_x;
        if (DefragCutSceneEndMem == NULL || DefragCutSceneListSize == 0 || DefragCutSceneBaseMem == NULL) {
            return;
        }
        CutScenePushCoordinateSystem(0);
        NuPrim2DBegin(16, 5, NULL);
        if (DefragInstBaseMem == NULL) {
            scale = 580.0 / (f32)((u32)DefragCutSceneEndMem - (u32)DefragCutSceneBaseMem);
            CutSceneSetPrimitiveColour(0x40000080);
            NuPrim2DAddXYZ(30.0f, 206.0f, 0.0f);
            CutSceneSetPrimitiveColour(0x40000080);
            NuPrim2DAddXYZ(610.0f, 210.0f, 0.0f);
            end = DefragCutSceneListBase + DefragCutSceneListSize;
            for (entry = DefragCutSceneListBase; entry < end; ++entry) {
                if ((entry->flags & 4) == 0) {
                    continue;
                }
                instance = DefragGetInstFn(entry->handle);
                scene = instance->scene;
                start_x = ((u32)scene - (u32)DefragCutSceneBaseMem) * scale;
                end_x = ((u32)scene + scene->loaded_size - (u32)DefragCutSceneBaseMem) * scale;
                CutSceneSetPrimitiveColour(0x40008080);
                start_x = (f32)(start_x + 30.0);
                NuPrim2DAddXYZ(start_x, 206.0f, 0.0f);
                CutSceneSetPrimitiveColour(0x40008080);
                end_x = (f32)(end_x + 30.0);
                NuPrim2DAddXYZ(end_x, 210.0f, 0.0f);
                start_x = ((u32)instance - (u32)DefragCutSceneBaseMem) * scale;
                end_x = ((u32)instance + instance->allocation_size - (u32)DefragCutSceneBaseMem) * scale;
                CutSceneSetPrimitiveColour(0x40800080);
                start_x = (f32)(start_x + 30.0);
                NuPrim2DAddXYZ(start_x, 206.0f, 0.0f);
                CutSceneSetPrimitiveColour(0x40800080);
                end_x = (f32)(end_x + 30.0);
                NuPrim2DAddXYZ(end_x, 210.0f, 0.0f);
            }
        } else {
            scale = 580.0 / (f32)((u32)DefragCutSceneEndMem - (u32)DefragCutSceneBaseMem);
            CutSceneSetPrimitiveColour(0x40000080);
            NuPrim2DAddXYZ(30.0f, 206.0f, 0.0f);
            CutSceneSetPrimitiveColour(0x40000080);
            NuPrim2DAddXYZ(610.0f, 208.0f, 0.0f);
            end = DefragCutSceneListBase + DefragCutSceneListSize;
            for (entry = DefragCutSceneListBase; entry < end; ++entry) {
                if ((entry->flags & 4) == 0) {
                    continue;
                }
                instance = DefragGetInstFn(entry->handle);
                scene = instance->scene;
                start_x = ((u32)scene - (u32)DefragCutSceneBaseMem) * scale;
                end_x = ((u32)scene + scene->loaded_size - (u32)DefragCutSceneBaseMem) * scale;
                CutSceneSetPrimitiveColour(0x40008080);
                start_x = (f32)(start_x + 30.0);
                NuPrim2DAddXYZ(start_x, 206.0f, 0.0f);
                CutSceneSetPrimitiveColour(0x40008080);
                end_x = (f32)(end_x + 30.0);
                NuPrim2DAddXYZ(end_x, 208.0f, 0.0f);
            }
            scale = 580.0 / (f32)((u32)DefragInstEndMem - (u32)DefragInstBaseMem);
            CutSceneSetPrimitiveColour(0x40000060);
            NuPrim2DAddXYZ(30.0f, 209.0f, 0.0f);
            CutSceneSetPrimitiveColour(0x40000060);
            NuPrim2DAddXYZ(610.0f, 211.0f, 0.0f);
            for (entry = DefragCutSceneListBase; entry < end; ++entry) {
                if ((entry->flags & 4) == 0) {
                    continue;
                }
                instance = DefragGetInstFn(entry->handle);
                start_x = ((u32)instance - (u32)DefragInstBaseMem) * scale;
                end_x = ((u32)instance + instance->allocation_size - (u32)DefragInstBaseMem) * scale;
                CutSceneSetPrimitiveColour(0x40800080);
                start_x = (f32)(start_x + 30.0);
                NuPrim2DAddXYZ(start_x, 209.0f, 0.0f);
                CutSceneSetPrimitiveColour(0x40800080);
                end_x = (f32)(end_x + 30.0);
                NuPrim2DAddXYZ(end_x, 211.0f, 0.0f);
            }
        }
        NuPrim2DEnd();
        CutScenePopCoordinateSystem();
    }

    static CUT_SCRIPT_NODE *CutScriptNodeAlloc(i32 type, VARIPTR *buffer, CUT_SCRIPT_NODE *prev, CUT_SCRIPT_NODE **head) {
        CUT_SCRIPT_NODE *node = NULL;
        buffer->addr = (buffer->addr + 0xf) & ~0xfU;
        switch (type) {
            case CUTSCRIPT_START:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0xc;
                memset(node, 0, 0xc);
                break;
            case CUTSCRIPT_PLAY:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
            case CUTSCRIPT_CHAIN:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
            case CUTSCRIPT_REPEAT:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
            case CUTSCRIPT_RESET:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0xc;
                memset(node, 0, 0xc);
                break;
            case CUTSCRIPT_SET_TRIGGER_FLAG:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
            case CUTSCRIPT_RESET_TRIGGER:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0xc;
                memset(node, 0, 0xc);
                break;
            case CUTSCRIPT_SET_VISIBILITY:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
            case CUTSCRIPT_IF_PARAM:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x18;
                memset(node, 0, 0x18);
                break;
            case CUTSCRIPT_SET_PARAM:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
            case CUTSCRIPT_IF_TRIGGER_PULLED:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x14;
                memset(node, 0, 0x14);
                break;
            case CUTSCRIPT_ENABLE_TRIGGER:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0xc;
                memset(node, 0, 0xc);
                break;
            case CUTSCRIPT_PAUSE:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0xc;
                memset(node, 0, 0xc);
                break;
            case CUTSCRIPT_UNPAUSE:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0xc;
                memset(node, 0, 0xc);
                break;
            case CUTSCRIPT_APP_COMMAND:
                node = (CUT_SCRIPT_NODE *)buffer->void_ptr;
                buffer->addr += 0x10;
                memset(node, 0, 0x10);
                break;
        }
        node->type = type;
        if (prev != NULL) {
            prev->next = node;
        } else {
            *head = node;
        }
        return node;
    }

    CUT_SCRIPT_NODE *CutScriptParseBlock(NUFPAR *fp, VARIPTR *buffer, i32 unused) {
        CUT_SCRIPT_NODE *head = NULL;
        CUT_SCRIPT_NODE *prev = NULL;
        CUT_SCRIPT_NODE *node;
        while (NuFParGetLine(fp) != 0) {
            NuFParGetWord(fp);
            if (NuStrICmp(fp->word_buffer_ptr, "ENDSCRIPT") == 0) {
                break;
            }
            if (NuStrICmp(fp->word_buffer_ptr, "STARTCUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_START, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "PLAYCUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_PLAY, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
                NuFParGetWord(fp);
                if (NuStrICmp(fp->word_buffer_ptr, "forward") == 0) {
                    node->b.value = 1;
                } else if (NuStrICmp(fp->word_buffer_ptr, "backward") == 0) {
                    node->b.value = 0;
                } else {
                    ((void (*)(void))CutSceneMissingObjectDiagnostic)();
                }
            } else if (NuStrICmp(fp->word_buffer_ptr, "CHAINCUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_CHAIN, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
                NuFParGetWord(fp);
                node->b.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->b.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "REPEATCUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_REPEAT, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
                node->b.value = NuFParGetInt(fp);
            } else if (NuStrICmp(fp->word_buffer_ptr, "RESETCUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_RESET, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "PAUSECUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_PAUSE, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "UNPAUSECUTSCENEINST") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_UNPAUSE, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "SETTRIGGERFLAG") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_SET_TRIGGER_FLAG, buffer, prev, &head);
                prev = node;
                node->a.bytes[0] = (u8)NuFParGetInt(fp);
                NuFParGetWord(fp);
                node->b.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->b.name, fp->word_buffer_ptr);
                NuFParGetWord(fp);
                node->a.bytes[1] = NuStrICmp(fp->word_buffer_ptr, "ON") == 0;
            } else if (NuStrICmp(fp->word_buffer_ptr, "RESETTRIGGER") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_RESET_TRIGGER, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "SETVISIBILITY") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_SET_VISIBILITY, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->b.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->b.name, fp->word_buffer_ptr);
                NuFParGetWord(fp);
                node->a.bytes[0] = NuStrICmp(fp->word_buffer_ptr, "ON") == 0;
            } else if (NuStrICmp(fp->word_buffer_ptr, "IFPARAM") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_IF_PARAM, buffer, prev, &head);
                prev = node;
                node->a.param = NuFParGetInt(fp);
                node->b.value = NuFParGetInt(fp);
                node->c = CutScriptParseBlock(fp, buffer, unused);
                if (NuStrICmp(fp->word_buffer_ptr, "ELSE") == 0) {
                    node->d = CutScriptParseBlock(fp, buffer, unused);
                }
            } else if (NuStrICmp(fp->word_buffer_ptr, "SETPARAM") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_SET_PARAM, buffer, prev, &head);
                prev = node;
                node->a.param = NuFParGetInt(fp);
                node->b.value = NuFParGetInt(fp);
            } else if (NuStrICmp(fp->word_buffer_ptr, "IFTRIGGERPULLED") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_IF_TRIGGER_PULLED, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
                node->b.block = CutScriptParseBlock(fp, buffer, unused);
                if (NuStrICmp(fp->word_buffer_ptr, "ELSE") == 0) {
                    node->c = CutScriptParseBlock(fp, buffer, unused);
                }
            } else if (NuStrICmp(fp->word_buffer_ptr, "IFTRIGGERNOTPULLED") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_IF_TRIGGER_PULLED, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
                node->c = CutScriptParseBlock(fp, buffer, unused);
                if (NuStrICmp(fp->word_buffer_ptr, "ELSE") == 0) {
                    node->b.block = CutScriptParseBlock(fp, buffer, unused);
                }
            } else if (NuStrICmp(fp->word_buffer_ptr, "ENABLETRIGGER") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_ENABLE_TRIGGER, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
            } else if (NuStrICmp(fp->word_buffer_ptr, "ELSE") == 0) {
                break;
            } else if (NuStrICmp(fp->word_buffer_ptr, "ENDIF") == 0) {
                break;
            } else if (NuStrICmp(fp->word_buffer_ptr, "APPCOMMAND") == 0) {
                node = CutScriptNodeAlloc(CUTSCRIPT_APP_COMMAND, buffer, prev, &head);
                prev = node;
                NuFParGetWord(fp);
                node->a.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->a.name, fp->word_buffer_ptr);
                NuFParGetWord(fp);
                node->b.name = buffer->char_ptr;
                buffer->addr += strlen(fp->word_buffer_ptr) + 1;
                sprintf(node->b.name, fp->word_buffer_ptr);
            }
        }
        return head;
    }

    static CUT_SCRIPT *CutScriptRead(NUFPAR *fp, VARIPTR *buffer, i32 unused) {
        CUT_SCRIPT *script;
        buffer->addr = (buffer->addr + 0xf) & ~0xfU;
        script = (CUT_SCRIPT *)buffer->void_ptr;
        buffer->addr += sizeof(CUT_SCRIPT);
        memset(script, 0, sizeof(CUT_SCRIPT));
        NuFParGetWord(fp);
        script->name = buffer->char_ptr;
        buffer->addr += strlen(fp->word_buffer_ptr) + 1;
        sprintf(script->name, fp->word_buffer_ptr);
        script->nodes = CutScriptParseBlock(fp, buffer, unused);
        return script;
    }

    CUT_SCRIPT *CutScriptLoad(char *file, VARIPTR *buffer, i32 unused) {
        CUT_SCRIPT *head = NULL;
        CUT_SCRIPT *prev = NULL;
        CUT_SCRIPT *script;
        NUFPAR *fp = NuFParCreate(file);
        if (fp != NULL) {
            NuFParGetWord(fp);
            while (NuFParGetLine(fp) != 0) {
                NuFParGetWord(fp);
                if (NuStrICmp(fp->word_buffer_ptr, "SCRIPT") != 0) {
                    continue;
                }
                script = CutScriptRead(fp, buffer, unused);
                if (script == NULL) {
                    continue;
                }
                if (prev != NULL) {
                    prev->next = script;
                } else {
                    head = script;
                }
                prev = script;
            }
            NuFParDestroy(fp);
            buffer->addr = (buffer->addr + 0xf) & ~0xfU;
        }
        return head;
    }

    CUT_APP_COMMAND *CutScriptAppCommands = NULL;

    void CutScriptSetAppCommands(CUT_APP_COMMAND *commands) {
        CutScriptAppCommands = commands;
    }

    CUT_TRIGGER_SET *CutTriggerPendingSetList = NULL;

    void CutTriggerClearPending(void) {
        CutTriggerPendingSetList = NULL;
    }

    CUT_TRIGGER_SET *CutTriggerSetList = NULL;

    void CutTriggerClearLists(void) {
        CutTriggerPendingSetList = NULL;
        CutTriggerSetList = NULL;
    }

    void CutTriggerActivatePending(void) {
        CUT_TRIGGER_SET *set = CutTriggerPendingSetList;
        CUT_TRIGGER_SET *list;
        CUT_TRIGGER_SET *current;
        if (set != NULL) {
            list = CutTriggerSetList;
            do {
                current = set;
                set = set->next;
                current->next = list;
                if (list != NULL) {
                    list->prev = current;
                }
                current->prev = NULL;
                list = current;
            } while (set != NULL);
            CutTriggerSetList = list;
            CutTriggerPendingSetList = set;
        }
    }

    CUT_TRIGGER_SET *CutTriggerSetCreate(CUT_TRIGGER_FILE *file, NUGSCN *scene, CUT_SCRIPT *scripts, VARIPTR *buffer, VARIPTR *end,
                                         i32 pending) {
        CUT_TRIGGER_SET *set = NULL;
        CUT_TRIGGER_SET *list;
        i32 i;
        if (file != NULL && scene != NULL && scripts != NULL) {
            buffer->addr = (buffer->addr + 0xf) & ~0xfU;
            set = (CUT_TRIGGER_SET *)buffer->void_ptr;
            buffer->addr += sizeof(CUT_TRIGGER_SET);
            memset(set, 0, sizeof(CUT_TRIGGER_SET));
            set->prev = NULL;
            if (pending != 0) {
                list = CutTriggerPendingSetList;
                set->next = list;
                if (list != NULL) {
                    list->prev = set;
                }
                CutTriggerPendingSetList = set;
            } else {
                list = CutTriggerSetList;
                set->next = list;
                if (list != NULL) {
                    list->prev = set;
                }
                CutTriggerSetList = set;
            }
            set->scene = scene;
            set->file = file;
            set->scripts = scripts;
            set->states = (CUT_TRIGGER_STATE *)buffer->void_ptr;
            buffer->addr += file->count * sizeof(CUT_TRIGGER_STATE);
            memset(set->states, 0, file->count * sizeof(CUT_TRIGGER_STATE));
            for (i = 0; i < file->count; ++i) {
                set->states[i].state = file->entries[i].initial_state;
            }
        }
        return set;
    }

    void CutTriggerSetUnlink(CUT_TRIGGER_SET *set) {
        if (set->next != NULL) {
            set->next->prev = set->prev;
        }
        if (set->prev != NULL) {
            set->prev->next = set->next;
        } else {
            CutTriggerSetList = set->next;
        }
    }

    void CutTriggerSetEnable(CUT_TRIGGER_SET *set) {
        set->flags &= ~1U;
    }

    void CutTriggerSetDisable(CUT_TRIGGER_SET *set) {
        set->flags |= 1;
    }

    CUT_TRIGGER_FILE *CutTriggerFileLoad(char *path, VARIPTR *buffer, VARIPTR *end) {
        CUT_TRIGGER_FILE *file;
        CUT_TRIGGER_ENTRY *entry;
        CUT_TRIGGER_SHAPE *shape;
        i32 size;
        i32 i;
        i32 j;
        buffer->addr = (buffer->addr + 0xf) & ~0xfU;
        size = NuFileLoadBuffer(path, buffer->void_ptr, end->addr - buffer->addr);
        if (size == 0) {
            return NULL;
        }
        file = (CUT_TRIGGER_FILE *)buffer->void_ptr;
        buffer->addr += size;
        if (file->version != 1) {
            CutSceneLoadDiagnostic(path, file->version);
        }
        file->delta = (i32)file - file->delta;
        file->entries = file->entries != NULL ? (CUT_TRIGGER_ENTRY *)((u32)file->entries + file->delta) : NULL;
        if (file->entries != NULL) {
            for (i = 0; i < file->count; ++i) {
                entry = &file->entries[i];
                entry->name = entry->name != NULL ? (char *)((u32)entry->name + file->delta) : NULL;
                entry->shapes = entry->shapes != NULL ? (CUT_TRIGGER_SHAPE *)((u32)entry->shapes + file->delta) : NULL;
                if (entry->shapes != NULL) {
                    for (j = 0; j < entry->shape_count; ++j) {
                        shape = &entry->shapes[j];
                        shape->data = shape->data != NULL ? (void *)((u32)shape->data + file->delta) : NULL;
                    }
                }
            }
        }
        return file;
    }

    i32 CutTriggerEntryTestMtx(CUT_TRIGGER_ENTRY *entry, NUMTX *mtx, NUVEC *pos, f32 radius) {
        NUMTX inverse;
        NUVEC delta;
        NUVEC local_pos;
        NUVEC extent;
        NUVEC centre;
        NUVEC box_pos;
        NUVEC box_extent;
        NUVEC base;
        CUT_TRIGGER_SHAPE *shape;
        CUT_TRIGGER_SPHERE *sphere;
        CUT_TRIGGER_BOX *box;
        CUT_TRIGGER_CYLINDER *cylinder;
        f32 dist;
        i32 i;
        delta.x = pos->x - mtx->m30;
        delta.y = pos->y - mtx->m31;
        delta.z = pos->z - mtx->m32;
        if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z > (entry->radius + radius) * (entry->radius + radius)) {
            return 0;
        }
        if ((entry->flags & 1) != 0) {
            NuMtxInvH(&inverse, mtx);
            NuVecMtxTransform(&local_pos, pos, &inverse);
            extent.x = extent.y = extent.z = radius;
            NuVecMtxTransform(&extent, &extent, &inverse);
            NuVecSub(&extent, &extent, &inverse.translation);
            extent.x = CutTriggerFabs(extent.x);
            extent.y = CutTriggerFabs(extent.y);
            extent.z = CutTriggerFabs(extent.z);
        }
        for (i = 0; i < entry->shape_count; ++i) {
            shape = &entry->shapes[i];
            switch (shape->type) {
                case 1:
                    sphere = (CUT_TRIGGER_SPHERE *)shape->data;
                    NuVecMtxTransform(&centre, &sphere->centre, mtx);
                    dist = NuVecDistSqr(pos, &centre, &delta);
                    if (dist < (sphere->radius + radius) * (sphere->radius + radius)) {
                        return 1;
                    }
                    break;
                case 2:
                    box = (CUT_TRIGGER_BOX *)shape->data;
                    NuVecMtxTransform(&box_pos, &local_pos, &box->matrix);
                    NuVecMtxTransform(&box_extent, &extent, &box->matrix);
                    NuVecSub(&box_extent, &box_extent, &box->matrix.translation);
                    box_extent.x = CutTriggerFabs(box_extent.x);
                    box_extent.y = CutTriggerFabs(box_extent.y);
                    box_extent.z = CutTriggerFabs(box_extent.z);
                    if (box_pos.x - box_extent.x > box->max.x || box_pos.x + box_extent.x < box->min.x ||
                        box_pos.y - box_extent.y > box->max.y || box_pos.y + box_extent.y < box->min.y ||
                        box_pos.z - box_extent.z > box->max.z || box_pos.z + box_extent.z < box->min.z) {
                        break;
                    }
                    return 1;
                case 3:
                    cylinder = (CUT_TRIGGER_CYLINDER *)shape->data;
                    NuVecMtxTransform(&base, &cylinder->base, mtx);
                    if (pos->y < base.y - radius || pos->y > base.y + cylinder->height + radius) {
                        break;
                    }
                    dist = (pos->x - base.x) * (pos->x - base.x) + (pos->z - base.z) * (pos->z - base.z);
                    if (dist < (cylinder->radius + radius) * (cylinder->radius + radius)) {
                        return 1;
                    }
                    break;
            }
        }
        return 0;
    }

    i32 CutTriggerEntryTest(CUT_TRIGGER_ENTRY *entry, NUVEC *pos, f32 radius) {
        NUVEC extent;
        NUVEC local_pos;
        NUVEC box_extent;
        NUVEC delta;
        CUT_TRIGGER_SHAPE *shape;
        CUT_TRIGGER_SPHERE *sphere;
        CUT_TRIGGER_BOX *box;
        CUT_TRIGGER_CYLINDER *cylinder;
        f32 dist;
        i32 i;
        if (pos->x - radius > entry->max.x) {
            return 0;
        }
        if (pos->x + radius < entry->min.x) {
            return 0;
        }
        if (pos->y - radius > entry->max.y) {
            return 0;
        }
        if (pos->y + radius < entry->min.y) {
            return 0;
        }
        if (pos->z - radius > entry->max.z) {
            return 0;
        }
        if (pos->z + radius < entry->min.z) {
            return 0;
        }
        extent.x = extent.y = extent.z = radius;
        for (i = 0; i < entry->shape_count; ++i) {
            shape = &entry->shapes[i];
            switch (shape->type) {
                case 1:
                    sphere = (CUT_TRIGGER_SPHERE *)shape->data;
                    dist = NuVecDistSqr(pos, &sphere->centre, &delta);
                    if (dist < (sphere->radius + radius) * (sphere->radius + radius)) {
                        return 1;
                    }
                    break;
                case 2:
                    box = (CUT_TRIGGER_BOX *)shape->data;
                    NuVecMtxTransform(&local_pos, pos, &box->matrix);
                    NuVecMtxTransform(&box_extent, &extent, &box->matrix);
                    NuVecSub(&box_extent, &box_extent, &box->matrix.translation);
                    box_extent.x = CutTriggerFabs(box_extent.x);
                    box_extent.y = CutTriggerFabs(box_extent.y);
                    box_extent.z = CutTriggerFabs(box_extent.z);
                    if (local_pos.x - box_extent.x > box->max.x || local_pos.x + box_extent.x < box->min.x ||
                        local_pos.y - box_extent.y > box->max.y || local_pos.y + box_extent.y < box->min.y ||
                        local_pos.z - box_extent.z > box->max.z || local_pos.z + box_extent.z < box->min.z) {
                        break;
                    }
                    return 1;
                case 3:
                    cylinder = (CUT_TRIGGER_CYLINDER *)shape->data;
                    if (pos->y < cylinder->base.y - radius || pos->y > cylinder->height + cylinder->base.y + radius) {
                        break;
                    }
                    dist = (pos->x - cylinder->base.x) * (pos->x - cylinder->base.x) +
                           (pos->z - cylinder->base.z) * (pos->z - cylinder->base.z);
                    if (dist < (cylinder->radius + radius) * (cylinder->radius + radius)) {
                        return 1;
                    }
                    break;
            }
        }
        return 0;
    }

    i32 CutTriggerSetTest(CUT_TRIGGER_SET *set, char *name, NUVEC *pos, f32 radius, i32 include_hidden) {
        CUT_TRIGGER_FILE *file = set->file;
        NUGSCN *gscene;
        CUT_TRIGGER_ENTRY *entry;
        NUINSTANCE *instance;
        i32 hit;
        i32 i;
        for (i = 0; i < file->count; ++i) {
            if (NuStrICmp(file->entries[i].name, name) == 0) {
                entry = &file->entries[i];
                gscene = set->scene;
                switch (entry->kind) {
                    case 1:
                        if ((entry->flags & 8) != 0 && include_hidden == 0) {
                            break;
                        }
                        if (entry->scene_instance >= 0) {
                            instance = &gscene->instances[entry->scene_instance];
                            if ((instance->flags & 1) == 0) {
                                break;
                            }
                            if (instance->animation != NULL) {
                                hit = CutTriggerEntryTestMtx(entry, &instance->animation->matrix, pos, radius);
                            } else {
                                hit = CutTriggerEntryTestMtx(entry, &instance->matrix, pos, radius);
                            }
                        } else {
                            hit = CutTriggerEntryTest(entry, pos, radius);
                        }
                        if (hit != 0) {
                            return 1;
                        }
                        break;
                }
            }
        }
        return 0;
    }

    void CutTriggerSysNull(void) {
    }

    void CutTriggerSetFlag(CUT_TRIGGER_SET *set, char *name, i32 flag, i32 on) {
        CUT_TRIGGER_FILE *file = set->file;
        i32 i;
        u8 mask;
        for (i = 0; i < file->count; ++i) {
            if (NuStrICmp(file->entries[i].name, name) == 0) {
                mask = (u8)(1 << (flag - 1));
                if (on != 0) {
                    set->states[i].state |= mask;
                } else {
                    set->states[i].state &= ~mask;
                }
                return;
            }
        }
    }

    void CutTriggerEnable(CUT_TRIGGER_SET *set, char *name) {
        CUT_TRIGGER_FILE *file = set->file;
        i32 i;
        for (i = 0; i < file->count; ++i) {
            if (NuStrICmp(file->entries[i].name, name) == 0) {
                set->states[i].state = 0xff;
                return;
            }
        }
    }

    i32 CutTriggerIsPulled(CUT_TRIGGER_SET *set, char *name) {
        CUT_TRIGGER_FILE *file = set->file;
        i32 i;
        for (i = 0; i < file->count; ++i) {
            if (NuStrICmp(file->entries[i].name, name) == 0) {
                return set->states[i].pulled & 1;
            }
        }
        return 0;
    }

    void CutTriggerPull(CUT_TRIGGER_SET *set, char *name) {
        CUT_TRIGGER_FILE *file = set->file;
        i32 i;
        for (i = 0; i < file->count; ++i) {
            if (NuStrICmp(file->entries[i].name, name) == 0) {
                set->states[i].pulled |= 1;
                return;
            }
        }
    }

    void CutTriggerReset(CUT_TRIGGER_SET *set, char *name) {
        CUT_TRIGGER_FILE *file;
        i32 i;
        if (set == NULL) {
            return;
        }
        file = set->file;
        for (i = 0; i < file->count; ++i) {
            if (NuStrICmp(file->entries[i].name, name) == 0) {
                set->states[i].state = file->entries[i].initial_state;
                set->states[i].pulled &= ~1;
                return;
            }
        }
    }

    static void NuGCutSceneFixPtrs(CUT_SCENE_LOAD *scene, i32 relocation_delta, i32 mode) {
        scene->strings = scene->strings ? (char *)((u32)scene->strings + scene->string_delta) : NULL;
        if (scene->camera_system != NULL) {
            CutCameraFixPtrs(scene, scene->string_delta, relocation_delta, mode);
        }
        if (scene->locator_system != NULL) {
            CutLocatorFixPtrs(scene, scene->string_delta, relocation_delta, mode);
        }
        if (scene->rigid_system != NULL) {
            CutRigidFixPtrs(scene, scene->string_delta, relocation_delta, mode);
        }
        if (scene->character_system != NULL) {
            CutCharacterFixPtrs(scene, scene->string_delta, relocation_delta, mode);
        }
        if (scene->trigger_system != NULL) {
            CutTriggerFixPtrs(scene, scene->string_delta);
        }
        scene->bounds = scene->bounds ? (CUT_LOAD_BOUNDS *)((u32)scene->bounds + scene->string_delta) : NULL;
    }

    i32 CutSceneSingleStreamBuffer = 2;

    void *NuGCutSceneLoad(char *path, VARIPTR *buffer, VARIPTR *end, i32 no_stream_buffers) {
        char filename[1024];
        i32 capacity = end->addr - buffer->addr;
        i32 size;
        i32 filename_length;
        char *filename_destination;
        CUT_SCENE_LOAD *scene;
        u32 addr;
        char *src = path;
        char *dst = filename;
        do {
            *dst++ = *src;
        } while (*src++ != 0);
        buffer->addr = (buffer->addr + 15) & ~15;
        size = NuFileLoadBuffer(filename, buffer->void_ptr, capacity);
        if (size == 0) {
            return NULL;
        }
        scene = (CUT_SCENE_LOAD *)buffer->void_ptr;
        if (scene->version >= 10) {
            scene->loaded_size = size;
            scene->string_delta = (i32)scene - scene->string_delta;
            scene->relocation_delta = (i32)scene - scene->relocation_delta;
            if ((scene->flags & CUTSCENE_STREAM_PENDING) == 0) {
                NuGCutSceneFixPtrs(scene, scene->relocation_delta, 0);
                if ((scene->flags & CUTSCENE_STREAMED) == 0 || no_stream_buffers != 0) {
                    buffer->addr += size;
                } else {
                    addr = scene->stream_buffer_offset + buffer->addr;
                    scene->stream_buffer_0 = (void *)((addr + 15) & ~15);
                    addr = ((addr + 15) & ~15) + scene->stream_buffer_size + 0x400;
                    if (CutSceneSingleStreamBuffer == 0) {
                        addr += 15;
                        scene->stream_buffer_1 = (void *)(addr & ~15);
                        addr = (addr & ~15) + scene->stream_buffer_size + 0x400;
                    }
                    buffer->addr = addr;
                    filename_length = NuStrLen(path);
                    filename_destination = (char *)buffer->void_ptr;
                    buffer->addr += filename_length + 4;
                    NuStrCpy(filename_destination, path);
                    scene->filename = filename_destination;
                }
            } else {
                NuGCutSceneFixPtrs(scene, 0, 0);
                buffer->addr += size;
            }
            CutSceneRemapFocus(scene, buffer);
        } else {
            void *first_animation;
            i32 relocation_delta;
            i32 version;
            if (scene->version > 2) {
                CutSceneLoadDiagnostic(path, scene->version);
            }
            version = scene->version;
            scene->string_delta = (i32)scene - scene->string_delta;
            if (version >= 2) {
                relocation_delta = scene->relocation_delta = (i32)scene - scene->relocation_delta;
            } else {
                relocation_delta = scene->string_delta;
            }
            if (version >= 2 && (scene->flags & CUTSCENE_STREAM_PENDING) != 0) {
                NuGCutSceneFixPtrs(scene, 0, 0);
                buffer->addr += size;
            } else {
                NuGCutSceneFixPtrs(scene, relocation_delta, 0);
                if (scene->version >= 2 && (scene->flags & CUTSCENE_STREAMED) != 0 && no_stream_buffers == 0) {
                    first_animation = NULL;
                    if (scene->camera_system != NULL && scene->camera_system->animation != NULL) {
                        first_animation = scene->camera_system->animation;
                    } else if (scene->rigid_system != NULL && scene->rigid_system->rigids->animation != NULL) {
                        first_animation = scene->rigid_system->rigids->animation;
                    } else if (scene->character_system != NULL && scene->character_system->characters->animation != NULL) {
                        first_animation = scene->character_system->characters->animation;
                    } else if (scene->character_system != NULL && scene->character_system->characters->face_animation != NULL) {
                        first_animation = scene->character_system->characters->face_animation;
                    }
                    if (scene->stream_buffer_offset != 0) {
                        first_animation = (void *)(buffer->addr + scene->stream_buffer_offset);
                    }
                    addr = (u32)first_animation + 15;
                    scene->stream_buffer_0 = (void *)(addr & ~15);
                    addr = (addr & ~15) + scene->stream_buffer_size + 0x400;
                    if (CutSceneSingleStreamBuffer == 0) {
                        addr += 15;
                        scene->stream_buffer_1 = (void *)(addr & ~15);
                        addr = (addr & ~15) + scene->stream_buffer_size + 0x400;
                    }
                    buffer->addr = addr;
                    filename_length = NuStrLen(path);
                    filename_destination = (char *)buffer->void_ptr;
                    buffer->addr += filename_length + 4;
                    NuStrCpy(filename_destination, path);
                    scene->filename = filename_destination;
                } else {
                    buffer->addr += size;
                }
            }
        }
        addr = end->addr;
        if (buffer->addr > addr) {
            CutSceneLoadDiagnostic(path, buffer->addr - addr);
        }
        return scene;
    }

    /* Relocates a cutscene image that is already in memory instead of loading it from disk. */
    void *NuGCutSceneLoadAddr(char *path, CUT_SCENE_LOAD *scene, i32 loaded_size, VARIPTR *buffer, VARIPTR *end, i32 no_stream_buffers) {
        if (scene->version >= 10) {
            i32 string_delta = scene->string_delta;
            if (string_delta == 0) {
                ((void (*)(void))CutSceneLoadDiagnostic)();
            }
            scene->loaded_size = loaded_size;
            scene->string_delta = (i32)scene - string_delta;
            scene->relocation_delta = (i32)scene - scene->relocation_delta;
            if ((scene->flags & CUTSCENE_STREAM_PENDING) == 0) {
                NuGCutSceneFixPtrs(scene, scene->relocation_delta, 0);
                if ((scene->flags & CUTSCENE_STREAMED) != 0 && no_stream_buffers == 0) {
                    ((void (*)(void))CutSceneLoadDiagnostic)();
                }
            } else {
                NuGCutSceneFixPtrs(scene, 0, 0);
            }
            CutSceneRemapFocus(scene, buffer);
            if (buffer->addr > end->addr) {
                CutSceneLoadDiagnostic(path, buffer->addr - end->addr);
            }
            scene->string_delta = 0;
            return scene;
        }
        ((void (*)(void))CutSceneLoadDiagnostic)();
        return NULL;
    }

    void NuGCutSceneDestroy(void *owner) {
        CUT_SCENE_LOAD *scene = (CUT_SCENE_LOAD *)owner;
        if (scene->character_system != NULL) {
            CutSceneDestroyCharacterSys(scene);
        }
    }

    void NuGCutSceneFixUp(void *asset, NUGSCN *gscene, void *extra_scene, i32 page) {
        CUT_SCENE_LOAD *scene = (CUT_SCENE_LOAD *)asset;
        if (scene != NULL) {
            if (scene->version >= 2) {
                scene->scene = gscene;
                scene->extra_scene = extra_scene;
            }
            if (scene->rigid_system != NULL) {
                CutSceneRigidFixUp(scene, gscene);
            }
            if (scene->character_system != NULL) {
                CutSceneFindCharacters(scene);
            }
            if (scene->locator_system != NULL) {
                CutSceneLocatorFixUp(scene, page);
            }
            if (scene->trigger_system != NULL && extra_scene != NULL) {
                CutSceneTriggerFixUp(scene, (CUT_LOAD_TRIGGER_OWNER *)extra_scene);
            }
        }
    }

    void NuGCutSceneFixUpExtra(void *asset, NUGSCN *gscene) {
        CUT_SCENE_LOAD *scene = (CUT_SCENE_LOAD *)asset;
        if (scene != NULL && scene->rigid_system != NULL) {
            CutSceneRigidFixUpExtra(scene, gscene);
        }
    }

    static void CutSceneCreateContents(VARIPTR *buffer, char *name, INSTNUGCUTSCENE *instance, CUT_SCENE_LOAD *scene, NUGSCN *gscene,
                                       CUT_LOAD_TRIGGER_OWNER *extra_scene, VARIPTR *end) {
        if (scene != NULL) {
            instance->scene = scene;
            instance->saved_scene = scene;
            if (name != NULL) {
                sprintf(instance->name, name);
            }
            if (scene->camera_system != NULL) {
                instance->camera_instance = CutCameraInstanceCreate(scene->camera_system, buffer);
            }
            if (scene->rigid_system != NULL) {
                instance->rigid_instance = CutRigidInstanceCreate(scene, buffer, gscene);
            }
            if (scene->character_system != NULL) {
                instance->character_instance = CutCharacterInstanceCreate(scene, buffer);
            }
            if (scene->locator_system != NULL) {
                instance->locator_instance = CutLocatorInstanceCreate(scene->locator_system, buffer);
            }
            if (scene->trigger_system != NULL && extra_scene != NULL) {
                instance->trigger_instance = CutTriggerInstanceCreate(scene, buffer, extra_scene);
            }
            if (instance->scene->bounds != NULL) {
                instance->center.x = (f32)((instance->scene->bounds->min.x + instance->scene->bounds->max.x) * 0.5);
                instance->center.y = (f32)((instance->scene->bounds->min.y + instance->scene->bounds->max.y) * 0.5);
                instance->center.z = (f32)((instance->scene->bounds->min.z + instance->scene->bounds->max.z) * 0.5);
            } else {
                instance->center.x = 0.0f;
                instance->center.y = 0.0f;
                instance->center.z = 0.0f;
            }
            instance->rate = 1.0f;
            if (end != NULL && buffer->addr > end->addr) {
                ((void (*)(void))CutSceneLoadDiagnostic)();
            }
        }
    }

    INSTNUGCUTSCENE *instNuGCutSceneCreate(void *asset, NUGSCN *gscene, void *extra_scene, char *name, VARIPTR *buffer, i32 background) {
        CUT_SCENE_LOAD *scene = (CUT_SCENE_LOAD *)asset;
        INSTNUGCUTSCENE *instance = NULL;
        if (scene != NULL) {
            buffer->addr = (buffer->addr + 15) & ~15;
            instance = (INSTNUGCUTSCENE *)buffer->void_ptr;
            buffer->addr += 0xf8;
            if (instance == NULL) {
                return NULL;
            }
            memset(instance, 0, sizeof(*instance));
            instance->alpha = 1.0f;
            instance->scene_owner = gscene;
            instance->extra_scene_owner = (CUT_LOAD_TRIGGER_OWNER *)extra_scene;
            instance->stream_index = 0;
            if (scene->version >= 2 && (scene->flags & CUTSCENE_STREAMED) != 0) {
                instance->stream_buffer_0 = scene->stream_buffer_0;
                instance->stream_buffer_1 = scene->stream_buffer_1;
                instance->pending_stream = scene->stream_buffer_1;
                instance->flags_88 &= ~NUGCUTSCENE_INST_STREAM_BUFFER_1;
                instance->stream_index = 0;
            }
            if (scene->version >= 2 && (scene->flags & (CUTSCENE_STREAMED | CUTSCENE_STREAM_PENDING)) != 0) {
                instance->flags_88 |= NUGCUTSCENE_INST_STREAMED;
            } else {
                instance->flags_88 &= ~NUGCUTSCENE_INST_STREAMED;
            }
            CutSceneCreateContents(buffer, name, instance, scene, gscene, (CUT_LOAD_TRIGGER_OWNER *)extra_scene, NULL);
            NuThreadDisableThreadSwap();
            if (background != 0) {
                instance->next = CutSceneBackgroundInstances;
                if (instance->next != NULL) {
                    instance->next->previous = instance;
                }
                CutSceneBackgroundInstances = instance;
            } else {
                instance->next = active_cutscene_instances;
                if (instance->next != NULL) {
                    instance->next->previous = instance;
                }
                active_cutscene_instances = instance;
            }
            instance->allocation_size = buffer->addr - (u32)instance;
            NuThreadEnableThreadSwap();
        }
        return instance;
    }

    void instNuGCutSceneStop(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;
        instance->flags_88 &= ~0x1006U;
        if (instance->character_instance != NULL) {
            CutSceneReleaseInstanceCharacters(instance);
        }
        if (instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    void instNuGCutSceneReset(INSTNUGCUTSCENE *instance) {
        if (instance == NULL) {
            return;
        }
        instance->flags_88 &= ~0x1007U;
        instance->flags_8c &= ~0x1040U;
        instance->current_frame = 1.0f;
        instance->render_frame = 1.0f;
        instance->chained_instance = NULL;
        instance->end_callback = NULL;
        if (instance->rate < 0.0f) {
            instance->rate = -instance->rate;
        }
        instance->scene = instance->saved_scene;
        if (instance->rigid_instance != NULL) {
            CutSceneRigidSysReset(instance->rigid_instance, instance->scene->rigid_system);
        }
        if (instance->locator_instance != NULL) {
            CutSceneLocatorSysReset(instance);
        }
        if (instance->trigger_instance != NULL) {
            CutSceneTriggerSysReset(instance);
        }
        if (instance->character_instance != NULL && NuCutSceneResetCharacters != NULL) {
            NuCutSceneResetCharacters(instance);
        }
        if (instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    void instNuGCutSceneStart(INSTNUGCUTSCENE *instance) {
        instance->current_frame = 1.0f;
        instance->render_frame = 1.0f;
        instance->flags_8c &= ~NUGCUTSCENE_PLAY_CAMERA_CHANGED;
        instance->flags_88 = (instance->flags_88 & ~(NUGCUTSCENE_INST_ADVANCING | NUGCUTSCENE_INST_ENDED)) | NUGCUTSCENE_INST_PLAYING;
        if (instance->rate < 0.0f) {
            instance->rate = -instance->rate;
        }
        if (instance->camera_instance != NULL) {
            CutCameraSysStart(instance->camera_instance, instance->scene->camera_system);
        }
        if (instance->rigid_instance != NULL) {
            CutSceneRigidSysStart(instance->rigid_instance, instance->scene->rigid_system);
        }
        if (instance->locator_instance != NULL) {
            CutSceneLocatorSysStart(instance->locator_instance, instance->scene->locator_system);
        }
        if (instance->trigger_instance != NULL) {
            CutTriggerSysStart(instance);
        }
        if (instance->skip_countdown != 0 && instance->stream_index == 0) {
            instance->flags_88 |= NUGCUTSCENE_INST_SKIPPING;
            instance->flags_8c = (instance->flags_8c & ~5U) | 0xa;
        }
    }

    void instNuGCutScenePlay(INSTNUGCUTSCENE *instance, i32 forward) {
        if ((instance->flags_88 & NUGCUTSCENE_INST_PLAYING) != 0) {
            if (forward != 0) {
                if (instance->rate < 0.0f) {
                    instance->rate = -instance->rate;
                }
            } else if (instance->rate > 0.0f) {
                instance->rate = -instance->rate;
            }
        } else if ((instance->flags_88 & NUGCUTSCENE_INST_ENDED) != 0) {
            if (forward == 0) {
                instance->flags_88 = (instance->flags_88 & ~NUGCUTSCENE_INST_ENDED) | NUGCUTSCENE_INST_PLAYING;
                instance->current_frame = (f32)(instance->scene->duration - 1.0);
                if (instance->rate > 0.0f) {
                    instance->rate = -instance->rate;
                }
            }
        } else if (forward != 0) {
            if (instance->rate < 0.0f) {
                instance->rate = -instance->rate;
            }
            instNuGCutSceneStart(instance);
        }
    }

    void instNuGCutSceneEnd(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;
        CUT_SCENE_LOAD *scene = instance->scene;
        instNuGCutSceneEndButNotSystems(owner);
        instance->current_frame = scene->duration;
        instance->flags_88 = (instance->flags_88 & ~NUGCUTSCENE_INST_PLAYING) | NUGCUTSCENE_INST_ENDED;
        instance->flags_8c &= ~NUGCUTSCENE_PLAY_HOLD_LAST_FRAME;
        ForcePlayEndFrame = 1;
        if ((instance->flags_88 & 0x40000) != 0) {
            if (scene->rigid_system != NULL) {
                CutSceneEndRigidsPC(owner, instance->scene->duration - instance->current_frame);
            }
            if (instance->character_instance != NULL) {
                CutSceneEndCharactersPC(owner, instance->scene->duration - instance->current_frame);
            }
        } else {
            if (scene->rigid_system != NULL) {
                CutSceneEndRigidsPC(owner, instance->current_frame);
            }
            if (instance->character_instance != NULL) {
                CutSceneEndCharactersPC(owner, instance->current_frame);
            }
        }
        if (instance->locator_instance != NULL) {
            CutSceneEndLocatorsPC(instance->locator_instance, scene->locator_system);
        }
        ForcePlayEndFrame = 0;
        if (instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    void instNuGCutSceneEndFirstFrame(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;
        CUT_SCENE_LOAD *scene = instance->scene;
        instance->current_frame = 1.0f;
        instance->render_frame = 1.0f;
        instance->flags_88 &= ~(NUGCUTSCENE_INST_PLAYING | NUGCUTSCENE_INST_ENDED);
        instance->flags_8c &= ~NUGCUTSCENE_PLAY_HOLD_LAST_FRAME;
        if ((instance->flags_88 & 0x40000) != 0) {
            if (scene->rigid_system != NULL) {
                CutSceneEndRigidsPC(owner, scene->duration - 1.0f);
            }
            if (instance->character_instance != NULL) {
                CutSceneEndCharactersPC(owner, instance->scene->duration - instance->current_frame);
            }
        } else {
            if (scene->rigid_system != NULL) {
                CutSceneEndRigidsPC(owner, 1.0f);
            }
            if (instance->character_instance != NULL) {
                CutSceneEndCharactersPC(owner, instance->current_frame);
            }
        }
        if (instance->locator_instance != NULL) {
            CutSceneEndLocatorsPC(instance->locator_instance, scene->locator_system);
        }
        if (instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    /* Jumps an instance to its last frame and settles the rigid and locator systems there. */
    static void CutSceneJumpToEnd(INSTNUGCUTSCENE *instance, u16 flag) {
        CUT_SCENE_LOAD *scene;
        u32 flags =
            (instance->flags_88 & ~NUGCUTSCENE_INST_PLAYING) | ((flag & 1) << 1) | NUGCUTSCENE_INST_ENDED | NUGCUTSCENE_INST_ADVANCING;
        scene = instance->scene;
        instance->current_frame = scene->duration;
        instance->flags_88 = flags;
        instance->flags_8c = (instance->flags_8c & ~NUGCUTSCENE_PLAY_HOLD_LAST_FRAME) | ((flag & 1) << 6);
        ForcePlayEndFrame = 1;
        if ((instance->flags_88 & 0x40000) != 0) {
            if (scene->rigid_system != NULL) {
                CutSceneEndRigidsPC(instance, instance->scene->duration - instance->current_frame);
            }
        } else {
            if (scene->rigid_system != NULL) {
                CutSceneEndRigidsPC(instance, instance->current_frame);
            }
        }
        if (instance->locator_instance != NULL) {
            CutSceneEndLocatorsPC(instance->locator_instance, scene->locator_system);
        }
        ForcePlayEndFrame = 0;
        if (instance->camera_instance != NULL && instance->camera_instance->camera_index >= 0) {
            CutSceneCameraCTRL = 0;
        }
    }

    /* Unreferenced; named after what they do. */
    void instNuGCutSceneJumpToEnd(INSTNUGCUTSCENE *owner) {
        CutSceneJumpToEnd(owner, 0);
    }

    void instNuGCutSceneJumpToEndFlagged(INSTNUGCUTSCENE *owner) {
        CutSceneJumpToEnd(owner, 1);
    }

    void instNuGCutSceneSetTranslation(INSTNUGCUTSCENE *instance, NUVEC *translation) {
        instance->flags_88 |= NUGCUTSCENE_INST_OWN_MATRIX;
        NuMtxSetTranslation(&instance->matrix, translation);
        NuGCutSceneUpdateMtx(instance, &instance->matrix);
    }

    void instNuGCutSceneTranslate(INSTNUGCUTSCENE *instance, NUVEC *translation) {
        if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) == 0) {
            instance->flags_88 |= NUGCUTSCENE_INST_OWN_MATRIX;
            NuMtxSetIdentity(&instance->matrix);
        }
        NuMtxTranslate(&instance->matrix, translation);
        NuGCutSceneUpdateMtx(instance, &instance->matrix);
    }

    void instNuGCutSceneSetMtx(INSTNUGCUTSCENE *instance, NUMTX *mtx) {
        instance->flags_88 |= NUGCUTSCENE_INST_OWN_MATRIX;
        instance->matrix = *mtx;
        NuGCutSceneUpdateMtx(instance, &instance->matrix);
    }

    void instNuGCutSceneRotateY(INSTNUGCUTSCENE *instance, NUANG angle) {
        instance->flags_88 |= NUGCUTSCENE_INST_OWN_MATRIX;
        NuMtxRotateY(&instance->matrix, angle);
        NuGCutSceneUpdateMtx(instance, &instance->matrix);
    }

    i32 CutSceneStreamLoadGuard = 0;

    void instNuGCutSceneServiceLoad(void) {
        char path[256];
        char extension[8];
        char *dot;
        i32 tens;
        i32 units;
        VARIPTR buffer;
        VARIPTR buffer_end;
        INSTNUGCUTSCENE *instance;
        CUT_SCENE_LOAD *stream;
        if (CutSceneLoadingInstance == NULL || CutSceneStreamLoadGuard != 0 || CutSceneLoadingInstance->scene == NULL) {
            return;
        }
        NuStrCpy(path, CutSceneLoadingInstance->scene->filename);
        dot = NuStrStr(path, ".");
        NuStrCpy(extension, dot);
        tens = (CutSceneLoadingInstance->stream_index + 1) / 10;
        units = (CutSceneLoadingInstance->stream_index + 1) % 10;
        if (tens != 0) {
            *dot++ = (char)('0' + tens);
        }
        *dot++ = (char)('0' + units);
        NuStrCpy(dot, extension);
        instance = (INSTNUGCUTSCENE *)CutSceneLoadingInstance;
        buffer.void_ptr = instance->pending_stream;
        instance->pending_stream = NULL;
        if (buffer.void_ptr == NULL) {
            return;
        }
        CutSceneLoadingInstance->flags_8c = CutSceneLoadingInstance->flags_8c | NUGCUTSCENE_PLAY_STREAM_LOADING;
        buffer_end.addr = buffer.addr + CutSceneLoadingInstance->scene->stream_buffer_size;
        CutSceneMissingObjectDiagnostic(path, buffer.void_ptr);
        CutSceneStreamDiagnostic(path);
        NuGCutSceneLoad(path, &buffer, &buffer_end, 1);
        CutSceneStreamDiagnostic(path);
        CutSceneLoadingInstance->flags_88 = CutSceneLoadingInstance->flags_88 | NUGCUTSCENE_INST_NEXT_STREAM_READY;
        if (CutSceneLoadingInstance->stream_index == 0 && (CutSceneLoadingInstance->scene->flags & CUTSCENE_STREAM_PENDING) != 0) {
            instNuGCutSceneSwapBuffers((INSTNUGCUTSCENE *)CutSceneLoadingInstance, 1);
            stream = (CUT_SCENE_LOAD *)CutSceneLoadingInstance->scene->stream_buffer_1;
            if (CutSceneSingleStreamBuffer < 2) {
                copyAnims(CutSceneLoadingInstance->scene, stream);
            } else {
                CutSceneLoadingInstance->flags_88 = CutSceneLoadingInstance->flags_88 | NUGCUTSCENE_INST_STREAM_BUFFER_1;
                CutSceneSwapStreamAsset((INSTNUGCUTSCENE *)CutSceneLoadingInstance);
            }
            CutSceneLoadingInstance->scene->flags &= ~CUTSCENE_STREAM_PENDING;
            CutSceneLoadingInstance->flags_88 = CutSceneLoadingInstance->flags_88 & ~NUGCUTSCENE_INST_NEXT_STREAM_READY;
            CutSceneLoadingInstance->stream_index = 1;
        }
        CutSceneLoadingInstance->flags_8c = CutSceneLoadingInstance->flags_8c & ~NUGCUTSCENE_PLAY_STREAM_LOADING;
        CutSceneLoadingInstance = NULL;
    }

    static void CutSceneStreamSkip(INSTNUGCUTSCENE *instance, f32 elapsed) {
        if (instance->stream_index == instance->saved_scene->last_stream) {
            instance->current_frame = instance->scene->duration - 1.0f;
        }
        instance->current_frame -= instance->rate * elapsed;
        if (CutSceneLoadingInstance != NULL) {
            return;
        }
        if (instance->stream_index == instance->saved_scene->last_stream - 1) {
            if ((instance->flags_8c & NUGCUTSCENE_PLAY_STREAM_LOADING) != 0) {
                CutSceneStreamDiagnostic(instance->scene->filename);
            } else if (instance->pending_stream != NULL) {
                CutSceneStreamDiagnostic(instance->scene->filename);
            } else {
                if ((instance->flags_88 & NUGCUTSCENE_INST_STREAM_BUFFER_1) != 0) {
                    instance->pending_stream = instance->stream_buffer_1;
                    instance->flags_88 &= ~NUGCUTSCENE_INST_STREAM_BUFFER_1;
                } else {
                    instance->pending_stream = instance->stream_buffer_0;
                    instance->flags_88 |= NUGCUTSCENE_INST_STREAM_BUFFER_1;
                }
                CutSceneStreamDiagnostic(instance->scene->filename);
            }
            if (CutSceneSingleStreamBuffer < 2) {
                copyAnims(instance->scene, (CUT_SCENE_LOAD *)instance->stream_buffers[instance->active_stream_buffer & 1]);
            } else {
                CutSceneSwapStreamAsset(instance);
            }
            instance->stream_index = instance->scene->last_stream;
            instNuGCutSceneStart(instance);
            instance->current_frame = instance->scene->duration - 1.0f;
        } else {
            instance->stream_index = (u8)(instance->scene->last_stream - 1);
            instance->pending_stream =
                (instance->flags_88 & NUGCUTSCENE_INST_STREAM_BUFFER_1) != 0 ? instance->stream_buffer_0 : instance->stream_buffer_1;
            CutSceneLoadingInstance = instance;
        }
    }

    NUMTX CutSceneCameraMatrix = {0};
    u8 CutSceneCameraMatrixSet = 0;
    u8 CutSceneUseFocusLocation = 0;
    i32 CutSceneCameraDofMode = 0;
    f32 CutSceneCameraFocalLength = 0;
    f32 CutSceneFocusDistance = 0.0f;
    f32 CutSceneFStop = 0.0f;
    i32 CutSceneCameraChanged = 0;

    static void CutSceneCameraSysUpdate(INSTNUGCUTSCENE *instance, f32 frame) {
        CUT_LOAD_CAMERA_SYSTEM *system = instance->scene->camera_system;
        CUT_LOAD_CAMERA_INSTANCE *state = instance->camera_instance;
        CUT_LOAD_CAMERA *camera;
        CUT_LOAD_CAMERA_STATE *camera_state;
        CUT_LOAD_CAMERA_TARGET *target;
        u8 value;
        u8 focus_value;
        i32 index;
        f32 signed_duration;
        f32 duration;
        f32 blend;
        i32 reverse;
        NUMTX look_at;
        NUVEC translation;
        NUQUAT target_rotation;
        NUQUAT camera_rotation;
        NUQUAT blended_rotation;
        CutSceneCameraFocalLength = 0.0f;
        CutSceneFocusDistance = 0.0f;
        CutSceneUseFocusLocation = 0;
        CutSceneFStop = 0.0f;
        if ((instance->scene->version & 0xff) >= 5 && system->focus_state_animation != NULL &&
            StateAnimEvaluate(system->focus_state_animation, &state->focus_state_index, &focus_value, frame) != 0) {
            if (focus_value != 0xff) {
                state->focus_index = (i8)instance->scene->focus_indices[focus_value];
            } else {
                state->focus_index = -1;
            }
        }
        if (system->state_animation != NULL) {
            if (StateAnimEvaluate(system->state_animation, &state->state_index, &value, frame) != 0) {
                state->camera_index = (i8)value;
                instance->flags_8c |= NUGCUTSCENE_PLAY_CAMERA_CHANGED;
                CutSceneCameraChanged = 1;
            }
            if (state->state_index < system->state_animation->count) {
                if (system->state_animation->times[state->state_index] - frame < 1.0f &&
                    system->state_animation->values[state->state_index] != state->camera_index) {
                    f32 render_frame = system->state_animation->times[state->state_index] - 1.0f;
                    instance->render_frame = render_frame;
                    if ((instance->flags_88 & 0x40000) != 0) {
                        instance->render_frame = instance->scene->duration - render_frame;
                    }
                    if (instance->render_frame < 1.0f) {
                        instance->render_frame = 1.0f;
                    }
                }
            }
        }
        while (state->next_target_index < state->target_count && frame >= state->targets[state->next_target_index].start_frame) {
            camera_state = &state->states[system->target_camera_map[state->targets[state->next_target_index].target_index]];
            camera_state->flags |= 2;
            camera_state->event_index = state->next_target_index;
            ++state->next_target_index;
        }
        while (state->next_target_index > 0 && frame < state->targets[state->next_target_index - 1].start_frame) {
            --state->next_target_index;
            camera_state = &state->states[system->target_camera_map[state->targets[state->next_target_index].target_index]];
            camera_state->flags |= 2;
            camera_state->event_index = state->next_target_index;
        }
        if (state->camera_index >= 0) {
            CutSceneCameraCTRL = 1;
            CutSceneCameraDofMode = 2;
        } else {
            CutSceneCameraCTRL = 0;
        }
        if (state->camera_index < 0) {
            return;
        }
        index = state->camera_index;
        if ((u32)index >= (u32)system->count) {
            ((void (*)(void))CutSceneLoadDiagnostic)();
        }
        camera = &system->cameras[index];
        camera_state = &state->states[index];
        if ((camera->flags & 1) == 0 || camera->animation_node >= NuAnimNumNodes((NUANIMDATA2 *)system->animation)) {
            CutSceneCameraMatrix = camera->matrix;
        } else {
            ANI3_HEADER *animation;
            ANI3_HEADER *focus = (ANI3_HEADER *)system->focus_animation;
            if ((instance->scene->version & 0xff) >= 5 && focus != NULL && focus->magic >= 0x414e4934 && focus->magic <= 0x414e4935) {
                f32 *values = NuAnimCurveExtractAllNodeCurves_3(focus, camera->animation_node, instance->render_frame, NULL);
                CutSceneFStop = values[2];
                CutSceneCameraFocalLength = (f32)(values[0] * (f64)1.3f);
                if ((camera->focus_flags & 2) != 0) {
                    CutSceneFocusDistance = values[1];
                } else if (system->focus_state_animation != NULL && state->focus_index >= 0) {
                    CUT_LOAD_LOCATOR *locator = &instance->scene->locator_system->locators[state->focus_index];
                    if (locator->animation != NULL) {
                        NUMTX focus_matrix;
                        NuGCutLocatorCalcMtx(locator, frame, &focus_matrix, NULL);
                        if ((locator->flags & CUTLOC_PIVOT) != 0) {
                            NuMtxPreTranslate(&focus_matrix, &locator->pivot);
                        }
                        if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                            NuMtxMul(&focus_matrix, &focus_matrix, &instance->matrix);
                        }
                        NuMtxGetTranslation(&focus_matrix, &CutSceneFocusLocation);
                        CutSceneUseFocusLocation = 1;
                    }
                }
            }
            animation = (ANI3_HEADER *)system->animation;
            if (animation->magic >= 0x414e4934 && animation->magic <= 0x414e4935) {
                NuAnimCurve2SetApplyToMatrix_3(animation, camera->animation_node, instance->render_frame, &CutSceneCameraMatrix);
            } else {
                ((void (*)(void))CutSceneLoadDiagnostic)();
            }
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
            NuMtxMul(&CutSceneCameraMatrix, &CutSceneCameraMatrix, &instance->matrix);
        }
        CutSceneCameraMatrixSet = 1;
        if ((camera_state->flags & 2) == 0) {
            return;
        }
        target = &state->targets[camera_state->event_index];
        // MATCH-EXCEPTION: the original takes the absolute value by clearing the sign bit in an integer register.
        signed_duration = target->duration;
        *(u32 *)&duration = *(u32 *)&signed_duration & 0x7fffffff;
        reverse = NuFsign(target->duration) < 0.0f;
        if (reverse && frame >= target->start_frame + duration) {
            camera_state->flags &= ~2;
            return;
        }
        translation = CutSceneCameraMatrix.translation;
        look_at = CutSceneCameraMatrix;
        NuMtxLookAtZ(&look_at, target->target);
        blend = 1.0f;
        if (duration > 0.01f) {
            blend = (frame - target->start_frame) / duration;
        }
        if (blend > 1.0f || (!(blend < 0.0f) && reverse)) {
            blend = 1.0f - blend;
        }
        NuMtxToQuat(&look_at, &target_rotation);
        NuMtxToQuat(&CutSceneCameraMatrix, &camera_rotation);
        NuQuatSlerp(&blended_rotation, &camera_rotation, &target_rotation, blend);
        NuQuatToMtx(&blended_rotation, &CutSceneCameraMatrix);
        CutSceneCameraMatrix.translation = translation;
    }

    static void CutSceneLocatorLookAtUpdate(CUT_LOAD_LOCATOR_INSTANCE *instance, CUT_LOAD_LOCATOR *locator, f32 frame, NUMTX *parent,
                                            INSTNUGCUTSCENE *owner) {
        CUT_LOOKAT_STATE *state;
        NUHGOBJ_EVAL *hierarchy;
        NUMTL *eye_material;
        CUT_LOAD_CHARACTER *character;
        CUT_LOAD_CHARACTER_INSTANCE *character_instance;
        NUHGOBJ_TEXTURE_ANIM *texture;
        NUMTL *material;
        NUMTX locator_matrix;
        NUMTX character_matrix;
        NUMTX joint_offset;
        NUMTX joint_world;
        NUMTX inverse;
        NUMTX joints[256];
        NUVEC4 direction;
        NUVEC4 local_direction;
        f32 *values;
        f32 x = 0.0f;
        f32 y = 0.0f;
        f32 amount;
        f32 limit;
        f32 dx;
        f32 dy;
        i32 visible;
        i32 first;
        i32 second;
        i32 minimum_frame = 0;
        i32 selected_frame;
        u32 animation_index;
        f32 animation_rate;
        f32 blend;
        f32 start;
        i32 layers;
        i32 magic = locator->animation->prefix.header.magic;
        if (magic < 0x414e4934 || magic > 0x414e4935) {
            return;
        }
        state = (CUT_LOOKAT_STATE *)instance->effect.index;
        instGetLookAtLocatorInfo(owner, state);
        if (state->character == 0 || state->hierarchy == NULL) {
            return;
        }
        hierarchy = state->hierarchy;
        values = NuGCutLocatorCalcMtx(locator, frame, &locator_matrix, NULL);
        if ((locator->flags & CUTLOC_PIVOT) != 0) {
            NuMtxPreTranslate(&locator_matrix, &locator->pivot);
        }
        if (parent != NULL) {
            NuMtxMul(&locator_matrix, &locator_matrix, parent);
        }
        first = (i32)(values[3] < 0.0f ? (f64)values[3] - 0.5 : (f64)values[3] + 0.5);
        second = (i32)(values[4] < 0.0f ? (f64)values[4] - 0.5 : (f64)values[4] + 0.5);
        if (state->secondary_material != 0) {
            if (first != 0) {
                character = &owner->scene->character_system->characters[state->character - 1];
                character_instance = &owner->character_instance->characters[state->character - 1];
                NuGCutCharAnimProcess(character, character_instance->frame_a, &character_matrix, &visible, &animation_index,
                                      &animation_rate, &blend, &start, &layers);
                if (visible == 0) {
                    return;
                }
                NuHGobjEvalAnim2(hierarchy, character->face_animation, character_instance->frame_a, 0, NULL, joints);
                CutGetJointOverrideMatrix(hierarchy, state->joint - 1, &joint_offset);
                NuMtxMulVU0(&joint_world, &joint_offset, &joints[state->joint - 1]);
                NuMtxMulVU0(&joint_world, &joint_world, &character_matrix);
                direction.x = joint_world.m30 - locator_matrix.m30;
                direction.y = joint_world.m31 - locator_matrix.m31;
                direction.z = joint_world.m32 - locator_matrix.m32;
                direction.w = 0.0f;
                NuMtxTranspose(&inverse, &joint_world);
                NuVec4MtxRotateVU0(&local_direction, &direction, &inverse);
                NuVecNorm(&local_direction.xyz, &local_direction.xyz);
                if ((f64)local_direction.z > 0.10000000149011612) {
                    x = local_direction.x * 0.5;
                    y = local_direction.y * 0.5;
                }
            }
            eye_material = hierarchy->materials[state->secondary_material - 1];
            if ((f64)x > 0.23999999463558197) {
                x = 0.24f;
            }
            if ((f64)x < -0.23999999463558197) {
                x = -0.24f;
            }
            NU_FABS_STORE(amount, x);
            selected_frame = (i32)(((f64)amount / -0.23999999463558197) * 8192.0);
            limit = (f32)(((f64)NuTrigTable[((0x4000 - selected_frame) >> 1) & 0x7fff] - 0.699999988079071) * 0.18000000715255737 /
                          0.30000001192092896);
            if (y > limit) {
                y = limit;
            }
            if (y < -limit) {
                y = -limit;
            }
            dx = (f32)(((f64)x - eye_material->delta_u) * 0.125);
            eye_material->delta_u += dx;
            dy = (f32)((-(f64)y - eye_material->delta_v) * 0.125);
            eye_material->delta_v += dy;
            if (eye_material->delta_v < -0.15f) {
                minimum_frame = 1;
            }
        }
        if (state->texture == 0) {
            return;
        }
        if (second != 0) {
            state->blend = owner->elapsed * 30.0 + state->blend;
            if (state->blend > 3.0f) {
                state->blend = 3.0f;
            }
        } else {
            state->blend = state->blend - owner->elapsed * 10.0;
            if (state->blend < 0.0f) {
                state->blend = 0.0f;
            }
        }
        // NOLINTNEXTLINE(bugprone-incorrect-roundings): rounds the blend to the nearest frame.
        selected_frame = (i32)((f64)state->blend + 0.5);
        if (selected_frame < minimum_frame) {
            selected_frame = minimum_frame;
        }
        material = hierarchy->materials[state->material - 1];
        texture = &hierarchy->textures[state->texture - 1];
        if (selected_frame < texture->frame_count) {
            material->texture_id = texture->frames[selected_frame];
            NuMtlUpdate(material);
        }
    }

    CUT_SCENE_LOAD *RelocateCutScene(CUT_SCENE_LOAD *source, VARIPTR *buffer) {
        CUT_SCENE_LOAD *scene;
        i32 delta;
        buffer->addr = (buffer->addr + 3) & ~3;
        scene = (CUT_SCENE_LOAD *)buffer->void_ptr;
        delta = (i32)scene - (i32)source;
        if (delta != 0) {
            source->string_delta = delta;
            source->relocation_delta = delta;
            PCByteCopy(scene, source, source->loaded_size);
            NuGCutSceneFixPtrs(scene, delta, 1);
        }
        buffer->addr += scene->loaded_size;
        return scene;
    }

    void CutScriptExecute(CUT_SCRIPT_NODE *node, NUGSCN *scene, CUT_TRIGGER_SET *set) {
        INSTNUGCUTSCENE *instance;
        INSTNUGCUTSCENE *chain;
        nuhspecial_s special;
        CUT_APP_COMMAND *command;
        i32 count;
        i32 done;
        for (; node != NULL; node = node->next) {
            done = 0;
            switch (node->type) {
                case CUTSCRIPT_START:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    if (instance != NULL) {
                        instNuGCutSceneStart(instance);
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name);
                    break;
                case CUTSCRIPT_PLAY:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    if (instance != NULL) {
                        instNuGCutScenePlay(instance, node->b.value);
                        done = 1;
                    }
                    if (node->b.value != 0) {
                        CutSceneMissingObjectDiagnostic(node->a.name);
                    } else {
                        CutSceneMissingObjectDiagnostic(node->a.name);
                    }
                    break;
                case CUTSCRIPT_CHAIN:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    chain = instNuGCutSceneFindActive(node->b.name);
                    if (instance != NULL && chain != NULL) {
                        if (instance->scene == NULL) {
                            ((void (*)(void))CutSceneLoadDiagnostic)();
                        }
                        instance->chained_instance = chain;
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name, node->b.name);
                    break;
                case CUTSCRIPT_REPEAT:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    if (instance != NULL) {
                        count = node->b.value;
                        if (count > 31) {
                            ((void (*)(i32))CutSceneMissingObjectDiagnostic)(count);
                            count = 31;
                        }
                        instance->repeat_count = count;
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name, node->b.value);
                    break;
                case CUTSCRIPT_RESET:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    if (instance != NULL) {
                        instNuGCutSceneReset(instance);
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name);
                    break;
                case CUTSCRIPT_SET_TRIGGER_FLAG:
                    if (set != NULL) {
                        CutTriggerSetFlag(set, node->b.name, (i8)node->a.bytes[0], (i8)node->a.bytes[1]);
                        done = 1;
                    }
                    if (node->a.bytes[1] != 0) {
                        CutSceneMissingObjectDiagnostic((char *)((i8)node->a.bytes[0]), node->b.name);
                    } else {
                        CutSceneMissingObjectDiagnostic((char *)((i8)node->a.bytes[0]), node->b.name);
                    }
                    break;
                case CUTSCRIPT_RESET_TRIGGER:
                    if (set != NULL) {
                        CutTriggerReset(set, node->a.name);
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name);
                    break;
                case CUTSCRIPT_SET_VISIBILITY:
                    if (scene != NULL && NuSpecialFind(scene, &special, node->b.name, 1) != 0) {
                        if (node->a.bytes[0] != 0) {
                            ((NUSPECIAL_LEGACY *)special.special)->instance->flags |= 1;
                        } else {
                            ((NUSPECIAL_LEGACY *)special.special)->instance->flags &= ~1;
                        }
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->b.name);
                    break;
                case CUTSCRIPT_IF_PARAM:
                    if (node->a.param < 32 && set->params[node->a.param] == node->b.value) {
                        CutSceneMissingObjectDiagnostic((char *)(node->a.param), node->b.value);
                        CutScriptExecute(node->c, scene, set);
                    } else {
                        CutSceneMissingObjectDiagnostic((char *)(node->a.param), node->b.value);
                        CutScriptExecute(node->d, scene, set);
                    }
                    break;
                case CUTSCRIPT_SET_PARAM:
                    if (node->a.param < 32) {
                        set->params[node->a.param] = (i8)node->b.value;
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic((char *)(node->a.param), node->b.value);
                    break;
                case CUTSCRIPT_IF_TRIGGER_PULLED:
                    if (CutTriggerIsPulled(set, node->a.name) != 0) {
                        CutSceneMissingObjectDiagnostic(node->a.name);
                        CutScriptExecute(node->b.block, scene, set);
                    } else {
                        CutSceneMissingObjectDiagnostic(node->a.name);
                        CutScriptExecute(node->c, scene, set);
                    }
                    break;
                case CUTSCRIPT_ENABLE_TRIGGER:
                    CutTriggerEnable(set, node->a.name);
                    CutSceneMissingObjectDiagnostic(node->a.name);
                    continue;
                case CUTSCRIPT_PAUSE:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    if (instance != NULL) {
                        instance->flags_88 |= NUGCUTSCENE_INST_PAUSED;
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name);
                    break;
                case CUTSCRIPT_UNPAUSE:
                    instance = instNuGCutSceneFindActive(node->a.name);
                    if (instance != NULL) {
                        instance->flags_88 &= ~NUGCUTSCENE_INST_PAUSED;
                        done = 1;
                    }
                    CutSceneMissingObjectDiagnostic(node->a.name);
                    break;
                case CUTSCRIPT_APP_COMMAND:
                    command = CutScriptAppCommands;
                    CutSceneMissingObjectDiagnostic(command->name);
                    for (; command != NULL && command->name != NULL; ++command) {
                        if (NuStrICmp(node->a.name, command->name) == 0) {
                            if (command->fn != NULL) {
                                command->fn(node->b.name);
                                done = 1;
                            }
                            break;
                        }
                    }
                    if (done) {
                        continue;
                    }
                    break;
            }
            if (done == 0) {
                ((void (*)(void))CutSceneMissingObjectDiagnostic)();
            }
        }
    }

    i32 CutScriptRun(CUT_SCRIPT *scripts, char *name, NUGSCN *scene, CUT_TRIGGER_SET *set) {
        CUT_APP_COMMAND *command = CutScriptAppCommands;
        if (NuStrNICmp(name, "Fn", 2) == 0) {
            for (; command != NULL && command->name != NULL; ++command) {
                if (NuStrICmp(name + 2, command->name) == 0) {
                    CutSceneMissingObjectDiagnostic(name);
                    if (command->fn != NULL) {
                        command->fn(NULL);
                    }
                    return 0;
                }
            }
        } else {
            for (; scripts != NULL; scripts = scripts->next) {
                if (NuStrICmp(scripts->name, name) == 0) {
                    CutSceneMissingObjectDiagnostic(name);
                    CutScriptExecute(scripts->nodes, scene, set);
                    return 0;
                }
            }
            CutSceneMissingObjectDiagnostic(name);
        }
        return 0;
    }

    void CutTriggerFire(CUT_TRIGGER_SET *set, CUT_TRIGGER_ENTRY *entry, CUT_TRIGGER_STATE *state, i32 on) {
        char name[32];
        if (on != 0) {
            CutSceneMissingObjectDiagnostic(entry->name, entry->name);
            state->pulled |= 1;
            CutScriptRun(set->scripts, entry->name, set->scene, set);
        } else {
            sprintf(name, "reset_%s", entry->name);
            CutSceneMissingObjectDiagnostic(entry->name, name);
            state->pulled &= ~1;
            CutScriptRun(set->scripts, name, set->scene, set);
        }
    }

    void CutTriggerUpdate(NUVEC *pos, f32 radius, i32 include_hidden) {
        CUT_TRIGGER_SET *set;
        CUT_TRIGGER_FILE *file;
        NUGSCN *gscene;
        CUT_TRIGGER_ENTRY *entry;
        CUT_TRIGGER_STATE *state;
        NUINSTANCE *instance;
        i32 inside;
        i32 i;
        for (set = CutTriggerSetList; set != NULL; set = set->next) {
            file = set->file;
            gscene = set->scene;
            if ((set->flags & 1) != 0) {
                continue;
            }
            for (i = 0; i < file->count; ++i) {
                entry = &file->entries[i];
                state = &set->states[i];
                inside = 0;
                if (state->state == 0xff && ((state->pulled & 1) == 0 || (entry->flags & 4) != 0)) {
                    switch (entry->kind) {
                        case 0:
                            inside = 1;
                            break;
                        case 1:
                            if ((entry->flags & 8) != 0 && include_hidden == 0 && (state->pulled & 1) == 0) {
                                break;
                            }
                            if (entry->scene_instance >= 0) {
                                instance = &gscene->instances[entry->scene_instance];
                                if ((instance->flags & 1) == 0) {
                                    break;
                                }
                                if (instance->animation != NULL) {
                                    inside = CutTriggerEntryTestMtx(entry, &instance->animation->matrix, pos, radius);
                                } else {
                                    inside = CutTriggerEntryTestMtx(entry, &instance->matrix, pos, radius);
                                }
                            } else {
                                inside = CutTriggerEntryTest(entry, pos, radius);
                            }
                            break;
                    }
                }
                if (inside != 0) {
                    if ((state->pulled & 1) == 0) {
                        CutTriggerFire(set, entry, state, 1);
                    }
                } else if ((state->pulled & 1) != 0 && (entry->flags & 4) != 0) {
                    CutTriggerFire(set, entry, state, 0);
                }
            }
        }
    }

    i32 CutTriggerHit(NUVEC *pos, f32 radius, i16 amount) {
        CUT_TRIGGER_SET *set;
        CUT_TRIGGER_FILE *file;
        NUGSCN *gscene;
        CUT_TRIGGER_ENTRY *entry;
        CUT_TRIGGER_STATE *state;
        NUINSTANCE *instance;
        i32 i;
        for (set = CutTriggerSetList; set != NULL; set = set->next) {
            file = set->file;
            gscene = set->scene;
            if ((set->flags & 1) != 0) {
                continue;
            }
            for (i = 0; i < file->count; ++i) {
                entry = &file->entries[i];
                state = &set->states[i];
                if ((state->pulled & 1) != 0 || state->state != 0xff) {
                    continue;
                }
                switch (entry->kind) {
                    case 2:
                        if (entry->scene_instance >= 0) {
                            instance = &gscene->instances[entry->scene_instance];
                            if ((instance->flags & 1) == 0) {
                                break;
                            }
                            if (instance->animation != NULL) {
                                if (CutTriggerEntryTestMtx(entry, &instance->animation->matrix, pos, radius) != 0) {
                                    state->count += amount;
                                    if (state->count >= entry->threshold) {
                                        CutTriggerFire(set, entry, state, 1);
                                    }
                                    return 1;
                                }
                            } else if (CutTriggerEntryTestMtx(entry, &instance->matrix, pos, radius) != 0) {
                                state->count += amount;
                                if (state->count >= entry->threshold) {
                                    CutTriggerFire(set, entry, state, 1);
                                }
                                return 1;
                            }
                        } else if (CutTriggerEntryTest(entry, pos, radius) != 0) {
                            state->count += amount;
                            if (state->count >= entry->threshold) {
                                CutTriggerFire(set, entry, state, 1);
                            }
                            return 1;
                        }
                        break;
                }
            }
        }
        return 0;
    }

    void instNuGCutSceneDestroy(INSTNUGCUTSCENE *owner) {
        INSTNUGCUTSCENE *instance = owner;
        instance->scene = instance->saved_scene;
        if ((instance->flags_88 & NUGCUTSCENE_INST_PLAYING) != 0) {
            instNuGCutSceneEnd(owner);
        }
        if (instance->character_instance != NULL) {
            CutSceneDestroyCharactersPC(instance);
        }
        if (instance->next != NULL) {
            (instance->next)->previous = instance->previous;
        }
        if (instance->previous != NULL) {
            (instance->previous)->next = instance->next;
        } else {
            active_cutscene_instances = instance->next;
        }
    }

    void instNuGCutLocatorUpdate(INSTNUGCUTSCENE *owner, CUT_LOAD_LOCATOR_SYSTEM *system, CUT_LOAD_LOCATOR_INSTANCE *instance,
                                 CUT_LOAD_LOCATOR *locator, f32 frame, NUMTX *parent, i32 paused) {
        CUT_LOAD_LOCATOR_TYPE *type = &system->types[locator->type_index];
        if ((type->flags & CUTLOCATOR_DEBRIS) != 0) {
            if (paused == 0) {
                CutSceneLocatorDebrisUpdate(locator, system, instance, frame, parent);
            }
        } else if ((type->flags & CUTLOCATOR_FUNCTION) != 0) {
            if (type->function_index != 0xffff) {
                CUT_LOCATOR_FUNCTION_ENTRY *entry = &CutSceneLocatorFunctions[type->function_index];
                if (entry->update != NULL) {
                    entry->update(owner, system, instance, locator, frame, parent, paused);
                }
            }
        } else if ((type->flags & CUTLOCATOR_VFX) != 0) {
            if (paused == 0) {
                CutSceneLocatorVfxUpdate(locator, system, instance, frame, parent);
            }
        } else if ((type->flags & CUTLOCATOR_SFX) != 0) {
            if (NuCutSceneSFXUpdate != NULL && owner->rate != 0.0f) {
                NuCutSceneSFXUpdate(system, instance, locator, frame, parent, paused);
            }
        } else if ((type->flags & CUTLOCATOR_LOOK_AT) != 0) {
            if (paused == 0) {
                CutSceneLocatorLookAtUpdate(instance, locator, frame, parent, owner);
            }
        }
    }

    static void CutSceneRigidSysUpdate(INSTNUGCUTSCENE *instance, f32 frame, i32 paused) {
        CUT_SCENE_LOAD *scene = instance->scene;
        CUT_LOAD_RIGID_SYSTEM *system = scene->rigid_system;
        CUT_LOAD_RIGID_INSTANCE_SYSTEM *objects = instance->rigid_instance;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_RIGID *rigid = &system->rigids[i];
            CUT_LOAD_RIGID_INSTANCE *object = &objects->rigids[i];
            NUMTX matrix;
            u8 visible;
            if ((rigid->flags & CUTRIGID_INSTANCED) != 0 || (rigid->flags & CUTRIGID_FOUND) == 0) {
                continue;
            }
            if (rigid->state_animation != NULL && StateAnimEvaluate(rigid->state_animation, &object->state_index, &visible, frame) != 0) {
                if (visible != 0) {
                    NuSpecialSetVisibility(&object->special, 1);
                } else {
                    NuSpecialSetVisibility(&object->special, 0);
                }
            }
            if (NuSpecialGetVisibilityFn(&object->special) == 0) {
                continue;
            }
            NuGCutRigidCalcMtx(rigid, frame, &matrix);
            if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                NuMtxMul(&matrix, &matrix, &instance->matrix);
            }
            NuSpecialSetDrawMtx(&object->special, &matrix);
            if (NuSpecialGetVisibilityFn(&object->special) != 0 && rigid->locator_index != 0xff) {
                CUT_LOAD_LOCATOR_SYSTEM *locators = scene->locator_system;
                CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *states = instance->locator_instance;
                i32 j;
                for (j = 0; j < rigid->uses_locator; ++j) {
                    i32 index = rigid->locator_index + j;
                    instNuGCutLocatorUpdate(instance, locators, &states->locators[index], &locators->locators[index], frame, &matrix,
                                            paused);
                }
            }
        }
    }

    static void CutSceneRigidSysRender(INSTNUGCUTSCENE *instance, f32 frame, i32 paused) {
        CUT_SCENE_LOAD *scene = instance->scene;
        CUT_LOAD_RIGID_SYSTEM *system = scene->rigid_system;
        CUT_LOAD_RIGID_INSTANCE_SYSTEM *objects = instance->rigid_instance;
        i32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_RIGID *rigid = &system->rigids[i];
            CUT_LOAD_RIGID_INSTANCE *object = &objects->rigids[i];
            NUMTX matrix;
            u8 visible;
            if ((rigid->flags & CUTRIGID_INSTANCED) == 0 || (rigid->flags & CUTRIGID_FOUND) == 0) {
                continue;
            }
            if (rigid->state_animation != NULL && StateAnimEvaluate(rigid->state_animation, &object->state_index, &visible, frame) != 0) {
                object->visible = visible != 0;
            }
            if (object->visible == 0) {
                continue;
            }
            NuGCutRigidCalcMtx(rigid, frame, &matrix);
            if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                NuMtxMul(&matrix, &matrix, &instance->matrix);
            }
            if (instance->alpha == 1.0f) {
                NuSpecialDrawAt(&object->special, &matrix);
            } else {
                NuSpecialDrawAtAlpha(&object->special, &matrix, instance->alpha);
            }
            if (NuCutSceneRigidPostRender != NULL && (rigid->flags & 0x18) != 0) {
                NuCutSceneRigidPostRender(rigid, &object->special, &matrix);
            }
            if (NuCutSceneRigidCollisionCheck != NULL) {
                NuCutSceneRigidCollisionCheck(rigid, &matrix);
            }
            if (rigid->locator_index != 0xff) {
                CUT_LOAD_LOCATOR_SYSTEM *locators = scene->locator_system;
                CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *states = instance->locator_instance;
                i32 j;
                for (j = 0; j < rigid->uses_locator; ++j) {
                    i32 index = rigid->locator_index + j;
                    instNuGCutLocatorUpdate(instance, locators, &states->locators[index], &locators->locators[index], frame, &matrix,
                                            paused);
                }
            }
        }
    }

    /* Destroys the listed instances, compacts the surviving cutscene images to the front of the cutscene
       pool and recreates their instances; returns the first free byte. */
    void *instNuGCutSceneCleanUp(void) {
        CUT_CLEANUP_ENTRY *end = DefragCutSceneListBase + DefragCutSceneListSize;
        CUT_CLEANUP_ENTRY *first = NULL;
        CUT_CLEANUP_ENTRY *entry;
        CUT_CLEANUP_ENTRY *other;
        VARIPTR cursor;

        for (entry = DefragCutSceneListBase; entry < end; ++entry) {
            CUT_SCENE_LOAD *scene;
            if ((entry->flags & 1) != 0) {
                continue;
            }
            for (other = entry; other < end; ++other) {
                if ((other->flags & 1) != 0 && entry->scene == other->scene) {
                    break;
                }
            }
            if (other < end) {
                for (other = entry; other < end; ++other) {
                    if ((other->flags & 1) != 0 && entry->scene == other->scene) {
                        other->flags |= 1;
                    }
                }
                continue;
            }
            scene = entry->scene;
            if (*(u32 *)scene != 0x44454144) {
                NuGCutSceneDestroy(scene);
                *(u32 *)entry->scene = 0x44454144;
            }
        }

        for (entry = DefragCutSceneListBase; entry < end; ++entry) {
            instNuGCutSceneDestroy(DefragGetInstFn(entry->handle));
        }

        cursor.void_ptr = DefragCutSceneBaseMem;
        for (;;) {
            u32 lowest = 0xffffffff;
            CUT_SCENE_LOAD *source;
            CUT_SCENE_LOAD *relocated;
            for (entry = DefragCutSceneListBase; entry < end; ++entry) {
                if ((entry->flags & 1) != 0 && (u32)entry->scene < lowest) {
                    lowest = (u32)entry->scene;
                    first = entry;
                }
            }
            if (lowest == 0xffffffff) {
                break;
            }
            source = (CUT_SCENE_LOAD *)lowest;
            relocated = RelocateCutScene(source, &cursor);
            for (entry = first; entry < end; ++entry) {
                if ((entry->flags & 1) != 0 && entry->scene == source) {
                    entry->scene = relocated;
                    entry->flags ^= 1;
                }
            }
        }
        if (DefragInstBaseMem != NULL) {
            cursor.void_ptr = DefragInstBaseMem;
        }
        for (entry = DefragCutSceneListBase; entry < end; ++entry) {
            if (entry->flags != 0) {
                DefragCreateInstFn(entry->handle, entry->scene, &cursor)->accumulated_duration = entry->accumulated_duration;
            } else {
                DefragInstDestroyedFn(entry->handle);
            }
        }
        if (CutSceneBackgroundInstances != NULL) {
            active_cutscene_instances = CutSceneBackgroundInstances;
            CutSceneBackgroundInstances = NULL;
        }
        return cursor.void_ptr;
    }

    i32 CutSceneRenderRigids = 1;
    i32 CutSceneRenderCharacters = 1;
    i32 CutSceneUpdateCameras = 1;
    static i32 cutscene_synchro_counter = 0;
    static i32 CutSceneQuitPrompt = 0;
    static i32 CutSceneHasQuit = 0;
    static i32 CutSceneLockPlayer = 0;
    static i32 CutSceneTerminateStream = 0;

    static void instNuGCutSceneUpdate(INSTNUGCUTSCENE *instance, i32 paused, i32 skip, f32 elapsed) {
        CUT_SCENE_LOAD *scene = instance->scene;
        f32 overflow;
        i32 repeat_count;
        instance->flags_8c &= ~NUGCUTSCENE_PLAY_CAMERA_CHANGED;
        instance->synchro = cutscene_synchro_counter;
        if ((instance->flags_88 & NUGCUTSCENE_INST_SUSPENDED) != 0 || (scene->flags & CUTSCENE_STREAM_PENDING) != 0) {
            return;
        }
        instance->elapsed = elapsed;
        if (NuCutSceneSFXFixUp != NULL && (scene->flags & CUTSCENE_HAS_SFX) != 0 &&
            (instance->flags_8c & NUGCUTSCENE_PLAY_SFX_FIXUP) != 0) {
            NUMTX *camera = NuCameraGetMtx();
            if (camera != NULL && camera->m30 < instance->bounds_max.x && camera->m30 > instance->bounds_min.x &&
                camera->m31 < instance->bounds_max.y && camera->m31 > instance->bounds_min.y && camera->m32 < instance->bounds_max.z &&
                camera->m32 > instance->bounds_min.z) {
                NuCutSceneSFXFixUp(instance);
            }
        }
        instance->flags_88 &= ~NUGCUTSCENE_INST_SKIPPING;
        if (instance->skip_countdown != 0 && (instance->flags_88 & NUGCUTSCENE_INST_ADVANCING) == 0 && instance->skip_frames != 0) {
            instance->skip_frames--;
            instance->flags_88 |= NUGCUTSCENE_INST_SKIPPING;
            paused = 1;
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_PLAYING) == 0) {
            if ((instance->flags_88 & NUGCUTSCENE_INST_ADVANCING) != 0 || (instance->flags_88 & NUGCUTSCENE_INST_AUTO_START) == 0) {
                return;
            }
            instNuGCutSceneStart(instance);
        }
        if ((scene->flags & CUTSCENE_STREAM_PENDING) != 0 && (instance->flags_88 & NUGCUTSCENE_INST_NEXT_STREAM_READY) == 0) {
            return;
        }
        if (instance->scene->version >= 2) {
            if ((instance->flags_88 & NUGCUTSCENE_INST_STREAMED) != 0 && CutSceneLoadingInstance == NULL &&
                (instance->flags_88 & NUGCUTSCENE_INST_NEXT_STREAM_READY) == 0 &&
                instance->stream_index != instance->saved_scene->last_stream) {
                CutSceneLoadingInstance = instance;
            } else if (instance->queued_stream_instance != NULL && CutSceneLoadingInstance == NULL &&
                       instance->stream_index == instance->saved_scene->last_stream) {
                CutSceneLoadingInstance = instance->queued_stream_instance;
                instance->queued_stream_instance = NULL;
            }
        }
        instNuGCutSceneClipTest(instance);
        if ((instance->flags_88 & NUGCUTSCENE_INST_VISIBLE) == 0) {
            return;
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_PAUSED) != 0) {
            paused = 1;
        }
        if (CutSceneTerminateStream != 0 || (instance->flags_8c & NUGCUTSCENE_PLAY_SKIPPABLE) != 0) {
            if (scene->version >= 2 && (scene->flags & CUTSCENE_STREAMED) != 0) {
                if (skip != 0) {
                    instance->flags_8c |= NUGCUTSCENE_PLAY_STREAM_SKIP;
                } else {
                    CutSceneQuitPrompt = 1;
                }
            } else if ((instance->flags_8c & NUGCUTSCENE_PLAY_SKIPPABLE) != 0) {
                if (skip != 0) {
                    instance->current_frame = scene->duration - 1.0f - instance->rate * elapsed;
                    CutSceneHasQuit = 1;
                } else {
                    CutSceneQuitPrompt = 1;
                }
            }
        }
        if ((instance->flags_8c & NUGCUTSCENE_PLAY_LOCK_PLAYER) != 0) {
            CutSceneLockPlayer = 1;
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_ADVANCING) != 0) {
            if (paused == 0) {
                instance->current_frame += instance->rate * elapsed;
                if ((instance->flags_8c & NUGCUTSCENE_PLAY_STREAM_SKIP) != 0) {
                    CutSceneStreamSkip(instance, elapsed);
                }
                if (instance->current_frame < 1.0f) {
                    if ((instance->flags_88 & NUGCUTSCENE_INST_PING_PONG) != 0) {
                        if ((instance->flags_88 & NUGCUTSCENE_INST_LOOP) != 0) {
                            if (instance->rate < 0.0f) {
                                instance->rate = -instance->rate;
                            }
                            instance->current_frame = 2.0f - instance->current_frame;
                        } else {
                            repeat_count = instance->repeat_count;
                            if (repeat_count > 0) {
                                overflow = 1.0f - instance->current_frame;
                                instance->repeat_count = repeat_count - 1;
                                instNuGCutSceneStart(instance);
                                instance->flags_88 |= NUGCUTSCENE_INST_ADVANCING;
                                instance->current_frame += overflow;
                            } else if (instance->chained_instance != NULL) {
                                INSTNUGCUTSCENE *next;
                                overflow = 1.0f - instance->current_frame;
                                instNuGCutSceneEndFirstFrame(instance);
                                instNuGCutSceneStart(instance->chained_instance);
                                next = instance->chained_instance;
                                next->current_frame += overflow;
                                instNuGCutSceneClipTest(next);
                                instNuGCutSceneUpdate(instance->chained_instance, 0, skip, elapsed);
                                instance->chained_instance = NULL;
                                return;
                            } else {
                                instNuGCutSceneEndFirstFrame(instance);
                                return;
                            }
                        }
                    } else if ((instance->flags_88 & NUGCUTSCENE_INST_HOLD_FIRST_FRAME) != 0) {
                        instance->current_frame = 1.0f;
                    } else {
                        instNuGCutSceneEndFirstFrame(instance);
                    }
                } else if (!(instance->current_frame < ((f64)scene->duration - 1.0))) {
                    CUT_SCENE_LOAD *current = instance->scene;
                    if (current->version >= 2 && (current->flags & CUTSCENE_STREAMED) != 0) {
                        if (instance->stream_index >= instance->saved_scene->last_stream) {
                            if ((instance->flags_8c & NUGCUTSCENE_PLAY_HOLD_LAST_FRAME) != 0) {
                                instance->flags_88 |= NUGCUTSCENE_INST_ENDED;
                                instance->current_frame = (f64)scene->duration - 1.0;
                            } else {
                                instNuGCutSceneEnd(instance);
                                instance->accumulated_duration = 0.0f;
                            }
                        } else if ((instance->flags_88 & NUGCUTSCENE_INST_NEXT_STREAM_READY) == 0) {
                            CutSceneStreamHoldFrame(instance);
                        } else {
                            overflow = instance->current_frame - ((f64)current->duration - 1.0);
                            if (overflow > current->duration) {
                                overflow = 0.0f;
                            }
                            ++instance->stream_index;
                            instance->accumulated_duration += current->duration;
                            if ((instance->flags_8c & NUGCUTSCENE_PLAY_STREAM_LOADING) != 0 || instance->pending_stream != NULL) {
                                CutSceneStreamDiagnostic(instance->scene->filename);
                                CutSceneStreamHoldFrame(instance);
                                --instance->stream_index;
                            } else {
                                if ((instance->flags_88 & NUGCUTSCENE_INST_STREAM_BUFFER_1) != 0) {
                                    instance->flags_88 &= ~NUGCUTSCENE_INST_STREAM_BUFFER_1;
                                    instance->pending_stream = instance->stream_buffer_1;
                                } else {
                                    instance->flags_88 |= NUGCUTSCENE_INST_STREAM_BUFFER_1;
                                    instance->pending_stream = instance->stream_buffer_0;
                                }
                                CutSceneStreamDiagnostic(instance->scene->filename);
                                if (CutSceneSingleStreamBuffer < 2) {
                                    copyAnims(instance->scene,
                                              (CUT_SCENE_LOAD *)((instance->flags_88 & NUGCUTSCENE_INST_STREAM_BUFFER_1) != 0
                                                                     ? instance->stream_buffer_1
                                                                     : instance->stream_buffer_0));
                                } else {
                                    CutSceneSwapStreamAsset(instance);
                                }
                                instance->flags_88 &= ~NUGCUTSCENE_INST_NEXT_STREAM_READY;
                                instNuGCutSceneStart(instance);
                                instance->flags_88 |= NUGCUTSCENE_INST_ADVANCING;
                                instance->current_frame += overflow;
                            }
                        }
                    } else if ((instance->flags_88 & NUGCUTSCENE_INST_PING_PONG) != 0) {
                        overflow = instance->current_frame - ((f64)scene->duration - 1.0);
                        instance->current_frame = ((f64)scene->duration - 1.0) - overflow;
                        if (instance->rate > 0.0f) {
                            instance->rate = -instance->rate;
                        }
                    } else if ((instance->flags_8c & NUGCUTSCENE_PLAY_HOLD_LAST_FRAME) != 0) {
                        instance->flags_88 |= NUGCUTSCENE_INST_ENDED;
                        instance->current_frame = (f64)scene->duration - 1.0;
                    } else {
                        if (instance->end_callback != NULL) {
                            void (*callback)(INSTNUGCUTSCENE *) = instance->end_callback;
                            instance->end_callback = NULL;
                            callback(instance);
                        }
                        repeat_count = instance->repeat_count;
                        if (repeat_count > 0) {
                            instance->repeat_count = repeat_count - 1;
                            overflow = instance->current_frame - ((f64)scene->duration - 1.0);
                            if (overflow > scene->duration) {
                                overflow = 0.0f;
                            }
                            instNuGCutSceneStart(instance);
                            instance->flags_88 |= NUGCUTSCENE_INST_ADVANCING;
                            instance->current_frame += overflow;
                        } else if (instance->chained_instance != NULL) {
                            INSTNUGCUTSCENE *next;
                            overflow = instance->current_frame - ((f64)scene->duration - 1.0);
                            if (overflow > scene->duration) {
                                overflow = 0.0f;
                            }
                            instNuGCutSceneEnd(instance);
                            instNuGCutSceneStart(instance->chained_instance);
                            next = instance->chained_instance;
                            next->current_frame += overflow;
                            instNuGCutSceneClipTest(next);
                            instNuGCutSceneUpdate(instance->chained_instance, 0, skip, elapsed);
                            instance->chained_instance = NULL;
                            return;
                        } else if ((instance->flags_88 & NUGCUTSCENE_INST_LOOP) != 0) {
                            overflow = instance->current_frame - ((f64)scene->duration - 1.0);
                            if (overflow > scene->duration) {
                                overflow = 0.0f;
                            }
                            instNuGCutSceneStart(instance);
                            instance->flags_88 |= NUGCUTSCENE_INST_ADVANCING;
                            instance->current_frame += overflow;
                        } else {
                            instNuGCutSceneEnd(instance);
                        }
                    }
                }
            }
        } else if (paused == 0) {
            instance->flags_88 |= NUGCUTSCENE_INST_ADVANCING;
        }
        if ((instance->flags_88 & NUGCUTSCENE_INST_PLAYING) == 0) {
            return;
        }
        instance->render_frame = instance->current_frame;
        if ((instance->flags_88 & 0x40000) != 0) {
            if (CutSceneRenderCharacters != 0 && instance->character_instance != NULL) {
                CutSceneCharacterSysUpdate(instance, scene->duration - instance->current_frame, paused);
            }
            if (CutSceneUpdateCameras != 0 && instance->camera_instance != NULL) {
                CutSceneCameraSysUpdate(instance, scene->duration - instance->current_frame);
            }
            if (instance->trigger_instance != NULL) {
                CutSceneTriggerSysUpdate(instance, scene->duration - instance->render_frame);
            }
            if (CutSceneRenderRigids != 0 && instance->rigid_instance != NULL) {
                CutSceneRigidSysUpdate(instance, scene->duration - instance->render_frame, paused);
            }
        } else {
            if (CutSceneRenderCharacters != 0 && instance->character_instance != NULL) {
                CutSceneCharacterSysUpdate(instance, instance->current_frame, paused);
            }
            if (CutSceneUpdateCameras != 0 && instance->camera_instance != NULL) {
                CutSceneCameraSysUpdate(instance, instance->current_frame);
            }
            if (instance->trigger_instance != NULL) {
                CutSceneTriggerSysUpdate(instance, instance->render_frame);
            }
            if (CutSceneRenderRigids != 0 && instance->rigid_instance != NULL) {
                CutSceneRigidSysUpdate(instance, instance->render_frame, paused);
            }
        }
    }

    static void CutSceneLocatorSysUpdate(INSTNUGCUTSCENE *instance, f32 frame, i32 paused) {
        CUT_LOAD_LOCATOR_SYSTEM *system = instance->scene->locator_system;
        CUT_LOAD_LOCATOR_INSTANCE_SYSTEM *states = instance->locator_instance;
        u32 i;
        for (i = 0; i < system->count; ++i) {
            CUT_LOAD_LOCATOR *locator = &system->locators[i];
            if ((locator->flags & 3) == 0) {
                if ((instance->flags_88 & NUGCUTSCENE_INST_OWN_MATRIX) != 0) {
                    instNuGCutLocatorUpdate(instance, system, &states->locators[i], locator, frame, &instance->matrix, paused);
                } else {
                    instNuGCutLocatorUpdate(instance, system, &states->locators[i], locator, frame, NULL, paused);
                }
            }
        }
    }

    void NuGCutSceneSysUpdate(i32 paused, i32 skip, f32 elapsed) {
        INSTNUGCUTSCENE *owner = active_cutscene_instances;
        if (++cutscene_synchro_counter > 0xff) {
            cutscene_synchro_counter = 1;
        }
        CutSceneQuitPrompt = 0;
        CutSceneHasQuit = 0;
        CutSceneLockPlayer = 0;
        CutSceneCameraChanged = 0;
        if (paused != 0) {
            skip = 0;
        }
        for (; owner != NULL; owner = owner->next) {
            INSTNUGCUTSCENE *instance = owner;
            if (((i32)(instance->flags_88 << 5) >> 24) != cutscene_synchro_counter) {
                instNuGCutSceneUpdate(instance, paused, skip, elapsed);
            }
        }
    }

    i32 CutSceneRenderLocators = 1;

    static void CutSceneInstanceRender(INSTNUGCUTSCENE *instance, i32 paused) {
        INSTNUGCUTSCENE *owner = instance;

        if ((instance->flags_88 & NUGCUTSCENE_INST_SUSPENDED) != 0 || (instance->flags_88 & NUGCUTSCENE_INST_PLAYING) == 0 ||
            (instance->flags_88 & NUGCUTSCENE_INST_VISIBLE) == 0) {
            return;
        }
        if ((instance->flags_88 & 0x40000) != 0) {
            if (CutSceneRenderRigids != 0 && instance->rigid_instance != NULL) {
                CutSceneRigidSysRender(owner, instance->scene->duration - instance->render_frame, paused);
            }
            if (CutSceneRenderCharacters != 0 && instance->character_instance != NULL) {
                CutSceneCharacterSysRender(owner, instance->scene->duration - instance->render_frame, paused);
            }
            if ((instance->flags_8c & NUGCUTSCENE_PLAY_HOLD_LAST_FRAME) != 0 &&
                instance->current_frame == instance->scene->duration - 1.0f) {
                return;
            }
            if ((instance->flags_88 & NUGCUTSCENE_INST_SKIPPING) != 0) {
                return;
            }
            if (CutSceneRenderLocators != 0 && instance->locator_instance != NULL) {
                CutSceneLocatorSysUpdate(owner, instance->scene->duration - instance->render_frame, paused);
            }
        } else {
            if (CutSceneRenderRigids != 0 && instance->rigid_instance != NULL) {
                CutSceneRigidSysRender(owner, instance->render_frame, paused);
            }
            if (CutSceneRenderCharacters != 0 && instance->character_instance != NULL) {
                CutSceneCharacterSysRender(owner, instance->render_frame, paused);
            }
            if ((instance->flags_8c & NUGCUTSCENE_PLAY_HOLD_LAST_FRAME) != 0 &&
                instance->current_frame == instance->scene->duration - 1.0f) {
                return;
            }
            if ((instance->flags_88 & NUGCUTSCENE_INST_SKIPPING) != 0) {
                return;
            }
            if (CutSceneRenderLocators != 0 && instance->locator_instance != NULL) {
                CutSceneLocatorSysUpdate(owner, instance->render_frame, paused);
            }
        }
    }

    void NuGCutSceneSysRender(i32 paused) {
        INSTNUGCUTSCENE *owner;
        for (owner = active_cutscene_instances; owner != NULL; owner = owner->next) {
            CutSceneInstanceRender(owner, paused);
        }
    }
}
