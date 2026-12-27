#include <new>
#include "batman.h"
#include "gameapi/edtools/edfile.h"
#include "globals.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmo/object/giztorpedo.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/render/light/shadow.h"
#include "legoapi/world/level.h"
#include "legoapi/world/world.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "legoapi/misc/utilities.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" void GiztorpedoNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    f32 TorpedoGrabRangeSquared = 36.0f;
    f32 dat_007f9148 = 1.0f;
    i32 dat_007f914c = -1;
}

extern "C" i32 GizTorp_Load(void *world_pointer, void *unused) {
    WORLDINFO *world = (WORLDINFO *)world_pointer;
    TORPEDO_MACHINE_SYS *system;
    i32 version;
    i32 index;
    i32 length;
    if (world != NULL) {
        system = world->torpedo_machine_sys;
        if (system != NULL && system->count == 0) {
            version = EdFileReadInt();
            system->count = EdFileReadInt();
            if (version >= 3) {
                system->scale = EdFileReadFloat();
            } else {
                system->scale = 1.0f;
            }
            for (index = 0; index < system->count; ++index) {
                length = EdFileReadInt();
                EdFileRead(system->machines[index].name, length);
                EdFileReadNuVec(&system->machines[index].position);
                system->machines[index].y_rotation = EdFileReadShort();
                if (version >= 2) {
                    system->machines[index].alternate = EdFileReadUnsignedChar() != 0;
                } else {
                    system->machines[index].alternate = 0;
                }
            }
            return 1;
        }
    }
    return 0;
}

/* MATCH-EXCEPTION: the original re-reads world->torpedo_machine_sys at each use; the casts stand in for its
 * GIZTORPMACHINESYS_s type (the header has the narrower TORPEDO_MACHINE_SYS view). */
void *GizTorps_ReserveBufferSpace(void *pointer) {
    WORLDINFO *world = (WORLDINFO *)pointer;
    world->torpedo_machine_sys = NULL;
    if (world->current_level->max_torpmachines > 0) {
        world->giz_buffer.addr = (world->giz_buffer.addr + 3) & ~3u;
        world->torpedo_machine_sys = (TORPEDO_MACHINE_SYS *)world->giz_buffer.void_ptr;
        world->giz_buffer.addr += sizeof(GIZTORPMACHINESYS_s);
        memset(world->torpedo_machine_sys, 0, sizeof(GIZTORPMACHINESYS_s));
        world->giz_buffer.addr = (world->giz_buffer.addr + 3) & ~3u;
        ((GIZTORPMACHINESYS_s *)world->torpedo_machine_sys)->machines = (GIZTORPMACHINE_s *)world->giz_buffer.void_ptr;
        world->giz_buffer.addr += world->current_level->max_torpmachines * sizeof(GIZTORPMACHINE_s);
        memset(((GIZTORPMACHINESYS_s *)world->torpedo_machine_sys)->machines, 0,
               world->current_level->max_torpmachines * sizeof(GIZTORPMACHINE_s));
        world->torpedo_machine_sys->scale = 1.0f;
    }
    return world->torpedo_machine_sys;
}

void GizTorp_SetVisibility(void *input, i32 visible) {
    GIZMO *gizmo = (GIZMO *)input;
    TORPEDO_MACHINE *machine;
    if (gizmo != NULL) {
        machine = (TORPEDO_MACHINE *)gizmo->object;
        machine->visible = visible != 0;
    }
}

void GizTorp_Activate(void *input, i32 active) {
    GIZMO *gizmo = (GIZMO *)input;
    TORPEDO_MACHINE *machine;
    if (gizmo != NULL) {
        machine = (TORPEDO_MACHINE *)gizmo->object;
        machine->active = active != 0;
    }
}

/* Back to visible and active. */
static void GizTorpReset(TORPEDO_MACHINE *torp) {
    torp->flags |= 3;
}

void GizTorps_Reset(void *world_ptr, void *data, void *progress) {
    WORLDINFO *w = (WORLDINFO *)world_ptr;
    TORPEDO_MACHINE_SYS *s;
    i32 i;
    if (w == NULL || w->torpedo_machine_sys == NULL) {
        return;
    }
    s = w->torpedo_machine_sys;
    if (s->machines == NULL) {
        return;
    }
    for (i = 0; i < s->count; ++i) {
        GizTorpReset(&s->machines[i]);
    }
}

void *GizTorpMachine_FindNearest(WORLDINFO *world, NUVEC *position, f32 *distance_squared) {
    TORPEDO_MACHINE *nearest = NULL;
    f32 nearest_distance = 1000000000.0f;
    i32 index;
    if (world == NULL || world->torpedo_machine_sys == NULL) {
        return NULL;
    }
    for (index = 0; index < world->torpedo_machine_sys->count; ++index) {
        TORPEDO_MACHINE *machine = &world->torpedo_machine_sys->machines[index];
        f32 distance;
        if (!machine->active || !machine->visible) {
            continue;
        }
        distance = NuVecDistSqr(position, &machine->position, NULL);
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = machine;
        }
    }
    if (distance_squared != NULL) {
        *distance_squared = nearest_distance;
    }
    return nearest;
}

void GizTorp_Update(void *world_ptr, void *unused, f32 elapsed) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    TORPEDO_MACHINE_SYS *system = world->torpedo_machine_sys;
    i32 index;
    if (system == NULL) {
        return;
    }
    for (index = 0; index < system->count; ++index) {
        TORPEDO_MACHINE *machine = &system->machines[index];
        if (machine->activation_time < 0.5f) {
            f32 time = machine->activation_time + FRAMETIME;
            machine->activation_time = time;
            if (time > 0.5f) {
                machine->activation_time = 0.5f;
            }
        }
    }
}

void GizTorp_Draw(void *world_ptr, void *unused, f32 elapsed) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    TORPEDO_MACHINE_SYS *system;
    NUMTX matrix;
    i32 index;
    if (world == NULL) {
        return;
    }
    system = world->torpedo_machine_sys;
    if (system == NULL || system->count == 0 || world->level_objects[0x122].active == 0 || world->level_objects[0x123].active == 0) {
        return;
    }
    EnableShadowMapRendering(0);
    for (index = 0; index < system->count; ++index) {
        TORPEDO_MACHINE *machine = &system->machines[index];
        if (!machine->visible && editor_active == 0) {
            continue;
        }
        NuMtxSetRotationY(&matrix, machine->y_rotation);
        NuMtxTranslate(&matrix, &machine->position);
        NuMtxPreScaleU(&matrix, system->scale);
        if (machine->alternate == 0 && world->level_objects[0x122].active != 0) {
            NuSpecialDrawAt(&world->level_objects[0x122].special, &matrix);
        } else if (machine->alternate == 1 && world->level_objects[0x123].active != 0) {
            NuSpecialDrawAt(&world->level_objects[0x123].special, &matrix);
        }
        if (machine->active && machine->activation_time > 0.0f) {
            f32 phase = machine->activation_time + machine->activation_time;
            if (phase >= 0.3f) {
                i32 angle = ((i32)(((f64)phase - (f64)0.3f) / (f64)0.7f * 16384.0) >> 1) & 0x7fff;
                f32 scale = (f32)(NuTrigTable[angle] * ((f64)WORLD->torpedo_machine_sys->scale * 4.0));
                angle = ((i32)(NuFmod(GameTimer.time_elapsed_mod_seconds, 0.2f) / (f64)0.2f * 65536.0) >> 1) & 0x7fff;
                scale = (f32)((NuTrigTable[angle] * (f64)0.1f + 1.0) * scale);
                Draw3DObject(world, 0x79, &machine->position, 0, 0, 0, scale, scale, scale, 2);
                Draw3DObject(world, 0x7b, &machine->position, 0, 0, 0, scale, scale, scale, 2);
            }
        }
    }
    ResetShadowMapRendering();
}

i32 GizTorp_GetMaxGizmos(void *world_ptr) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    if (world != NULL) {
        return world->current_level->max_torpmachines;
    }
    return 0;
}

void GizTorp_AddGizmos(GIZMOSYS *giz, i32 type, void *world_ptr, void *data) {
    WORLDINFO *w = (WORLDINFO *)world_ptr;
    TORPEDO_MACHINE_SYS *s;
    i32 i;
    if (w == NULL || w->torpedo_machine_sys == NULL) {
        return;
    }
    s = w->torpedo_machine_sys;
    for (i = 0; i < s->count; ++i) {
        if (NuStrLen(s->machines[i].name) != 0) {
            AddGizmo(giz, type, NULL, &w->torpedo_machine_sys->machines[i]);
        }
        s = w->torpedo_machine_sys;
    }
}

char *GizTorp_GetGizmoName(void *input) {
    GIZMO *gizmo = (GIZMO *)input;
    if (gizmo != NULL && gizmo->object != NULL) {
        return ((TORPEDO_MACHINE *)gizmo->object)->name;
    }
    return NULL;
}

i32 GizTorp_GetOutput(void *input, i32 output, i32 mode) {
    return 0;
}

char *GizTorp_GetOutputName(GIZMO *unused0, i32 output_index) {
    return output_index == 0 ? ((char *)("Ready")) : NULL;
}

i32 GizTorp_GetNumOutputs(void *unused) {
    return 1;
}

static ADDGIZMOTYPE GizmoRegistryGizTorpMachineAddType = {0};
i32 giztorpmachine_gizmotype_id;

ADDGIZMOTYPE *GizTorpMachine_RegisterGizmo(i32 type_id) {
    ADDGIZMOTYPE *addtype = &GizmoRegistryGizTorpMachineAddType;
    *addtype = Default_ADDGIZMOTYPE;
    addtype->fns.options = 0x0;
    addtype->fns.early_update_fn = NULL;
    addtype->fns.panel_draw_fn = NULL;
    addtype->fns.activate_rev_fn = NULL;
    addtype->fns.get_visibility_fn = NULL;
    addtype->fns.get_pos_fn = NULL;
    addtype->fns.using_special_fn = NULL;
    addtype->fns.bolt_hit_plat_fn = NULL;
    addtype->fns.get_best_bolt_target_fn = NULL;
    addtype->fns.bolt_hit_fn = NULL;
    addtype->fns.allocate_progress_data_fn = NULL;
    addtype->fns.clear_progress_fn = NULL;
    addtype->fns.store_progress_fn = NULL;
    giztorpmachine_gizmotype_id = type_id;
    addtype->name = "Torp Machine";
    addtype->prefix = "";
    addtype->fns.get_max_gizmos_fn = (i32(*)(void *))GizTorp_GetMaxGizmos;
    addtype->fns.add_gizmos_fn = (void *)GizTorp_AddGizmos;
    addtype->fns.late_update_fn = (void (*)(void *, void *, f32))GizTorp_Update;
    addtype->fns.draw_fn = (void (*)(void *, void *, f32))GizTorp_Draw;
    addtype->fns.get_gizmo_name_fn = (char *(*)(GIZMO *))GizTorp_GetGizmoName;
    addtype->fns.get_output_fn = (i32(*)(GIZMO *, i32, i32))GizTorp_GetOutput;
    addtype->fns.get_output_name_fn = (char *(*)(GIZMO *, i32))GizTorp_GetOutputName;
    addtype->fns.get_num_outputs_fn = (void *)GizTorp_GetNumOutputs;
    addtype->fns.activate_fn = (void (*)(GIZMO *, i32))GizTorp_Activate;
    addtype->fns.set_visibility_fn = (void (*)(GIZMO *, i32))GizTorp_SetVisibility;
    addtype->fns.reset_fn = (void (*)(void *, void *, void *))GizTorps_Reset;
    addtype->fns.reserve_buffer_space_fn = (void *(*)(void *))GizTorps_ReserveBufferSpace;
    addtype->fns.load_fn = (i32(*)(void *, void *))GizTorp_Load;
    return addtype;
}
