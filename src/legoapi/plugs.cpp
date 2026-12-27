#include <new>
#include "gameapi/edtools/edfile.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmos/door/plugs.h"
#include "legoapi/world/level.h"
#include "legoapi/world/world.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" void PlugsNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static i32 Plugs_Load(void *world_ptr, void *data) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    CARRY_PLUG *plug;
    i32 i;
    i32 version = 0;
    CARRY_PLUG *plugs;
    i32 count;
    if (world == NULL || world->plug_sys == NULL || world->plug_sys->count != 0) {
        return 0;
    }
    version = EdFileReadInt();
    count = EdFileReadInt();
    world->plug_sys->count = count;
    plugs = world->plug_sys->plugs;
    plug = plugs;
    i = 0;
    if (i < world->plug_sys->count) {
        do {
            EdFileRead(plug->name, 16);
            EdFileReadNuVec(&plug->position);
            plug->rotation_x = EdFileReadUnsignedShort();
            plug->rotation_y = EdFileReadUnsignedShort();
            plug->enabled = EdFileReadUnsignedChar();
            if (version >= 2) {
                plug->rotation_z = EdFileReadUnsignedShort();
            } else {
                plug->rotation_z = 0;
            }
            ++i;
            ++plug;
        } while (i < world->plug_sys->count);
    }
    return 1;
}

typedef struct plug_progress_s { // size 0xc
    u32 visible_mask[1];         // 0x0
    u32 active_mask[1];          // 0x4
    u32 plugged_mask[1];         // 0x8
} PLUG_PROGRESS;

static void *Plugs_ReserveBufferSpace(void *world_ptr) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    world->plug_sys = NULL;
    if (world->current_level->max_plugs > 0) {
        CARRY_PLUG_SYS sys;
        memset(&sys, 0, sizeof(sys));
        world->giz_buffer.addr = (world->giz_buffer.addr + 3) & ~3u;
        sys.plugs = (CARRY_PLUG *)world->giz_buffer.addr;
        world->giz_buffer.addr += world->current_level->max_plugs * sizeof(CARRY_PLUG);
        world->giz_buffer.addr = (world->giz_buffer.addr + 3) & ~3u;
        world->plug_sys = (CARRY_PLUG_SYS *)world->giz_buffer.addr;
        world->giz_buffer.addr += sizeof(CARRY_PLUG_SYS);
        *world->plug_sys = sys;
    }
    return world->plug_sys;
}

static void Plug_Activate(GIZMO *gizmo, i32 active) {
    if (gizmo != NULL) {
        CARRY_PLUG *plug = (CARRY_PLUG *)gizmo->object;
        plug->active = active != 0;
    }
}

static void Plug_SetVisibility(GIZMO *gizmo, i32 visible) {
    if (gizmo != NULL) {
        CARRY_PLUG *plug = (CARRY_PLUG *)gizmo->object;
        plug->visible = visible != 0;
    }
}

static void Plug_Reset(CARRY_PLUG *plug) {
    plug->active = 1;
    plug->visible = 1;
    plug->plugged = 0;
}

static void Plugs_Reset(void *world_ptr, void *data, void *progress_ptr) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    PLUG_PROGRESS *progress = (PLUG_PROGRESS *)progress_ptr;
    CARRY_PLUG *plug;
    i32 i;
    if (world == NULL || world->plug_sys == NULL) {
        return;
    }
    plug = world->plug_sys->plugs;
    if (plug == NULL) {
        return;
    }
    for (i = 0; i < world->plug_sys->count; ++i, ++plug) {
        Plug_Reset(plug);
        if (progress != NULL && i < 32) {
            i32 word = i / 32;
            i32 bit = 1 << (i & 31);
            plug->visible = (progress->visible_mask[word] & bit) != 0;
            plug->active = (progress->active_mask[word] & bit) != 0;
            plug->plugged = (progress->plugged_mask[word] & bit) != 0;
        }
    }
}

CARRY_PLUG *Plug_FindNearest(CARRY_PLUG_SYS *system, NUVEC *position, f32 *distance_squared, i32 only_unplugged) {
    CARRY_PLUG *nearest = NULL;
    CARRY_PLUG *plug;
    f32 best = 1000000000.0f;
    f32 distance;
    i32 i;
    if (system != NULL) {
        plug = system->plugs;
        for (i = 0; i < system->count; ++i, ++plug) {
            if (only_unplugged != 0 && plug->plugged) {
                continue;
            }
            distance = NuVecDistSqr(position, &plug->position, NULL);
            if (distance < best) {
                best = distance;
                nearest = plug;
            }
        }
    }
    if (distance_squared != NULL) {
        *distance_squared = best;
    }
    return nearest;
}

void Plug_MakeDrawMtx(CARRY_PLUG *plug, NUMTX *matrix) {
    NuMtxSetRotationY(matrix, plug->rotation_y);
    NuMtxRotateZ(matrix, plug->rotation_z);
    NuMtxRotateX(matrix, plug->rotation_x);
    NuMtxTranslate(matrix, &plug->position);
}

static void Plugs_Update(void *world, void *data, f32 dt) {
}

static void Plugs_Draw(void *world, void *data, f32 dt) {
}

static i32 Plugs_GetMaxGizmos(void *world_ptr) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    return world != NULL ? world->current_level->max_plugs : 0;
}

static void Plugs_AddGizmos(void *system, i32 type_id, void *world_ptr, void *data) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    i32 i;
    if (world == NULL || world->plug_sys == NULL) {
        return;
    }
    for (i = 0; i < world->plug_sys->count; ++i) {
        if (NuStrLen(world->plug_sys->plugs[i].name) != 0) {
            AddGizmo(system, type_id, NULL, &world->plug_sys->plugs[i]);
        }
    }
}

static char *Plug_GetGizmoName(GIZMO *gizmo) {
    return gizmo != NULL ? gizmo->plug->name : NULL;
}

static i32 Plug_GetOutput(GIZMO *gizmo, i32 output, i32 mode) {
    CARRY_PLUG *plug = (CARRY_PLUG *)gizmo->object;
    return plug->visible && plug->active && plug->plugged;
}

static const char *Plug_GetOutputName(GIZMO *gizmo, i32 output) {
    return PlugOutputName;
}

static i32 Plug_GetNumOutputs(GIZMO *gizmo) {
    return 1;
}

static void *Plugs_AllocateProgressData(VARIPTR *buffer, VARIPTR *end) {
    return GizmoBufferAlloc(buffer, end, 12);
}

static void Plugs_ClearProgress(void *world, void *progress_ptr) {
    PLUG_PROGRESS *progress = (PLUG_PROGRESS *)progress_ptr;
    if (progress != NULL) {
        progress->visible_mask[0] = 0xffffffff;
        progress->active_mask[0] = 0xffffffff;
        progress->plugged_mask[0] = 0;
    }
}

static void Plugs_StoreProgress(void *world_ptr, void *data, void *progress_ptr) {
    WORLDINFO *world = (WORLDINFO *)world_ptr;
    PLUG_PROGRESS *progress = (PLUG_PROGRESS *)progress_ptr;
    CARRY_PLUG *plug;
    i32 i;
    if (progress == NULL) {
        return;
    }
    progress->visible_mask[0] = 0xffffffff;
    progress->active_mask[0] = 0xffffffff;
    progress->plugged_mask[0] = 0;
    if (world == NULL || world->plug_sys == NULL) {
        return;
    }
    plug = world->plug_sys->plugs;
    if (plug == NULL) {
        return;
    }
    for (i = 0; i < world->plug_sys->count && i < 32; ++i, ++plug) {
        i32 word = i / 32;
        i32 bit = 1 << (i & 31);
        if (!plug->visible) {
            progress->visible_mask[word] &= ~bit;
        }
        if (!plug->active) {
            progress->active_mask[word] &= ~bit;
        }
        /* Sets the plugged bit in the active mask. */
        if (plug->plugged) {
            progress->active_mask[word] |= bit;
        }
    }
}

static NUVEC *Plug_GetPos(GIZMO *gizmo) {
    if (gizmo == NULL) {
        return NULL;
    }
    return &gizmo->plug->position;
}

i32 plug_gizmotype_id = -1;
const char *PlugOutputName = "Plugged";

ADDGIZMOTYPE *Plugs_RegisterGizmo(i32 type_id) {
    static char *PlugGizmoName = "Plug";
    static ADDGIZMOTYPE PlugsAddType = {0};
    PlugsAddType = Default_ADDGIZMOTYPE;
    PlugsAddType.name = PlugGizmoName;
    PlugsAddType.prefix = "";
    PlugsAddType.fns.options = 12;
    PlugsAddType.fns.get_max_gizmos_fn = Plugs_GetMaxGizmos;
    PlugsAddType.fns.add_gizmos_fn = (void *)Plugs_AddGizmos;
    PlugsAddType.fns.early_update_fn = NULL;
    PlugsAddType.fns.late_update_fn = Plugs_Update;
    PlugsAddType.fns.draw_fn = Plugs_Draw;
    PlugsAddType.fns.panel_draw_fn = NULL;
    PlugsAddType.fns.get_gizmo_name_fn = (char *(*)(GIZMO *))Plug_GetGizmoName;
    PlugsAddType.fns.get_output_fn = (i32(*)(GIZMO *, i32, i32))Plug_GetOutput;
    PlugsAddType.fns.get_output_name_fn = (char *(*)(GIZMO *, i32))Plug_GetOutputName;
    PlugsAddType.fns.get_num_outputs_fn = (void *)Plug_GetNumOutputs;
    PlugsAddType.fns.activate_fn = (void (*)(GIZMO *, i32))Plug_Activate;
    PlugsAddType.fns.activate_rev_fn = NULL;
    PlugsAddType.fns.set_visibility_fn = (void (*)(GIZMO *, i32))Plug_SetVisibility;
    PlugsAddType.fns.get_visibility_fn = NULL;
    PlugsAddType.fns.get_pos_fn = (void *)Plug_GetPos;
    PlugsAddType.fns.using_special_fn = NULL;
    PlugsAddType.fns.bolt_hit_plat_fn = NULL;
    PlugsAddType.fns.get_best_bolt_target_fn = NULL;
    PlugsAddType.fns.bolt_hit_fn = NULL;
    PlugsAddType.fns.allocate_progress_data_fn = Plugs_AllocateProgressData;
    PlugsAddType.fns.clear_progress_fn = Plugs_ClearProgress;
    PlugsAddType.fns.store_progress_fn = Plugs_StoreProgress;
    PlugsAddType.fns.reset_fn = Plugs_Reset;
    PlugsAddType.fns.reserve_buffer_space_fn = Plugs_ReserveBufferSpace;
    PlugsAddType.fns.load_fn = Plugs_Load;
    PlugsAddType.fns.post_load_fn = NULL;
    PlugsAddType.fns.add_level_sfx_fn = NULL;
    plug_gizmotype_id = type_id;
    return &PlugsAddType;
}
