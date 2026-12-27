#include <new>
#include "decomp.h"
#include "globals.h"
#include "legoapi/gizmo/base/gizactions.h"
#include "legoapi/gizmo/base/gizflow.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmos/trigger/gizrandom.h"
#include "legoapi/gizmos/trigger/gizspecial.h"
#include "legoapi/gizmos/trigger/giztimer.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/nufile/nufpar.h"
#include "nu2api/nufpar_gen.h"
#include <string.h>
#include "nu2api/nucore/nuvuvec.h"

extern "C" void fun_0059d750() {
}

/* Empty on PC: its print is compiled out. */
void GizFlowLoadDiagnostic(char *path, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

void GizFlowMissingName(char *name, i32 value, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void DynamicAddGizmoToFlow(GIZFLOW *system, GIZMO *gizmo) {
    FLOWBOX *box;
    i32 i;
    if (system == NULL || gizmo == NULL || gizmotypes == NULL || gizmo->type_id >= gizmotypes->count ||
        gizmotypes->types[gizmo->type_id].fns.get_gizmo_name_fn == NULL) {
        return;
    }
    box = system->flowboxes;
    for (i = 0; i < system->flowbox_count; ++i, ++box) {
        FLOWBOXGIZMODATA *data = (FLOWBOXGIZMODATA *)box->data;
        i32 j;
        if (data == NULL) {
            continue;
        }
        for (j = 0; j < data->gizmo_count; ++j) {
            if (data->gizmos[j]->gizmo != NULL) {
                continue;
            }
            if (NuStrICmp(data->gizmos[j]->name, gizmotypes->types[gizmo->type_id].fns.get_gizmo_name_fn(gizmo)) != 0) {
                continue;
            }
            data->gizmos[j]->gizmo = gizmo;
            if (!box->enabled) {
                if (flowbox_callbacks[box->type].reset != NULL) {
                    flowbox_callbacks[box->type].reset(system, box);
                }
                if ((box->state_flags & FLOWBOX_ENABLED) == 0 && (box->state_flags & FLOWBOX_START_INVISIBLE) != 0 && box->type == 0) {
                    GizmoSetVisibility(system->gizmo_sys, data->gizmos[j]->gizmo, 0, 1);
                }
            }
        }
    }
}

void ResetGizmoFlowBox(GIZFLOW *system, FLOWBOX *box) {
    FLOWBOXGIZMODATA *data;
    i32 i;

    data = (FLOWBOXGIZMODATA *)box->data;
    if ((box->state_flags & FLOWBOX_OUTPUT_ONLY) != 0) {
        return;
    }
    for (i = 0; i < data->gizmo_count; ++i) {
        GizmoActivate(system->gizmo_sys, data->gizmos[i]->gizmo, 0, 1);
    }
}

i32 CheckOutputGizmoFlowBox(GIZFLOW *system, FLOWBOX *box, u8 output) {
    FLOWBOXGIZMODATA *data;
    i32 result = 1;
    i32 i;

    data = (FLOWBOXGIZMODATA *)box->data;
    if (((box->state_flags & FLOWBOX_STORY) == 0 && FreePlay == 0) || ((box->state_flags & FLOWBOX_FREEPLAY) == 0 && FreePlay != 0)) {
        return 1;
    }
    for (i = 0; i < data->gizmo_count; ++i) {
        if (!GizmoGetOutput(system->gizmo_sys, data->gizmos[i]->gizmo, output, (box->state_flags >> 12) & 1)) {
            result = 0;
        }
    }
    return result;
}

GIZACTIONDEF *gizactiondefs = 0;
static VARIPTR *load_buff = 0;
static VARIPTR *load_endbuff = 0;
static GIZFLOW *load_gizflow = 0;
static i32 load_nflowboxes = 0;
static FLOWBOX *load_flowbox = 0;
static i32 load_nparents = 0;
static i32 load_nchildren = 0;
static u8 gizflow_loop_checksum = 0;

extern "C" u8 GizFlow_NextLoopChecksum(void) {
    return ++gizflow_loop_checksum;
}

static i32 LoopCountLoopingInputsEx(FLOWBOX *loop, FLOWBOX *box, i32 count, u8 checksum) {
    i32 i;
    if (box == loop) {
        --box->loop_checksum;
        return count + 1;
    }
    for (i = 0; i < box->child_count; ++i) {
        if (box->children[i]->loop_checksum != checksum) {
            box->children[i]->loop_checksum = checksum;
            count = LoopCountLoopingInputsEx(loop, box->children[i], count, checksum);
        }
    }
    return count;
}

static i32 LoopCountLoopingInputs(FLOWBOX *loop, u8 checksum) {
    i32 count = 0;
    i32 i;
    for (i = 0; i < loop->child_count; ++i) {
        count = LoopCountLoopingInputsEx(loop, loop->children[i], count, checksum);
    }
    return count;
}

static void ResetForLoopEx(GIZFLOW *flow, FLOWBOX *root, FLOWBOX *box, i32 checksum) {
    FLOWBOXGIZMODATA *data;
    i32 i;

    if (box == root || box->loop_checksum == checksum) {
        return;
    }
    box->loop_checksum = checksum;
    if (box->type == 0 && (box->state_flags & FLOWBOX_OUTPUT_ONLY) == 0 && box->data != NULL) {
        data = (FLOWBOXGIZMODATA *)box->data;
        for (i = 0; i < data->gizmo_count; ++i) {
            GizmoActivate(flow->gizmo_sys, data->gizmos[i]->gizmo, 0, 1);
        }
    }
    for (i = 0; i < box->child_count; ++i) {
        ResetForLoopEx(flow, root, box->children[i], checksum);
    }
}

i32 ProcessConditionFlowBox(GIZFLOW *flow, FLOWBOX *box, u8 frame) {
    FLOWBOXCONDITION *condition = (FLOWBOXCONDITION *)box->data;
    i32 i;
    FLOWBOX **parents;
    u8 *outputs;
    i32 satisfied = 1;

    if (condition != NULL) {
        i32 count = 0;
        i32 required = 0;
        switch (condition->operation) {
            case 0:
                if (box->parent_count != 0) {
                    parents = box->parents;
                    outputs = box->output_indices;
                    for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
                        if (!flowbox_callbacks[(*parents)->type].check_output(flow, *parents, *outputs)) {
                            satisfied = 0;
                            break;
                        }
                    }
                }
                break;
            case 1:
                required = 1;
                /* fall through */
            case 3:
            case 5:
                if (required == 0) {
                    required = condition->threshold;
                }
                if (box->parent_count != 0) {
                    parents = box->parents;
                    outputs = box->output_indices;
                    for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
                        if (flowbox_callbacks[(*parents)->type].check_output(flow, *parents, *outputs)) {
                            ++count;
                        }
                    }
                    if (condition->operation == 5) {
                        if (count != required) {
                            satisfied = 0;
                        }
                    } else if (count < required) {
                        satisfied = 0;
                    }
                } else if (required != 0) {
                    satisfied = 0;
                }
                break;
            case 2:
                if (box->parent_count != 0) {
                    parents = box->parents;
                    outputs = box->output_indices;
                    for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
                        if (flowbox_callbacks[(*parents)->type].check_output(flow, *parents, *outputs)) {
                            satisfied = 0;
                            break;
                        }
                    }
                }
                break;
            case 4:
                if (box->output_state) {
                    required = box->parent_count - box->loop_parent_count;
                } else {
                    required = box->parent_count;
                }
                if (required == 0 && !box->output_state) {
                    required = box->parent_count;
                }
                if (box->parent_count != 0) {
                    parents = box->parents;
                    outputs = box->output_indices;
                    for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
                        if (flowbox_callbacks[(*parents)->type].check_output(flow, *parents, *outputs)) {
                            ++count;
                        }
                    }
                    if (count < required) {
                        satisfied = 0;
                    }
                }
                break;
        }
    } else if (box->parent_count != 0) {
        parents = box->parents;
        outputs = box->output_indices;
        for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
            if (!flowbox_callbacks[(*parents)->type].check_output(flow, *parents, *outputs)) {
                satisfied = 0;
                break;
            }
        }
    }
    if (satisfied != 0) {
        if (condition != NULL && condition->operation == 4) {
            for (i = 0; i < box->child_count; ++i) {
                ResetForLoopEx(flow, box, box->children[i], GizFlow_NextLoopChecksum());
            }
        }
        return 1;
    }
    return 0;
}

i32 CheckOutputConditionFlowBox(GIZFLOW *system, FLOWBOX *box, u8 output) {
    if (box->monitor_inputs) {
        u32 saved = box->output_state;
        box->output_state = 1;
        if (flowbox_callbacks[box->type].process(system, box, 0)) {
            box->output_state = saved;
            return 1;
        }
        box->output_state = saved;
        return 0;
    }
    if (box->finished) {
        return 1;
    }
    return 0;
}

extern "C" void CheckIfParentsFinished(GIZFLOW *system, FLOWBOX *box) {
    i32 i;
    for (i = 0; i < box->parent_count; ++i) {
        FLOWBOX *parent = box->parents[i];
        u32 flags = parent->state_flags;
        i32 child_index;
        i32 finished;
        if ((flags & 0x20) == 0) {
            continue;
        }
        finished = 1;
        for (child_index = 0; child_index < parent->child_count; ++child_index) {
            u32 child_flags;
            if (!finished) {
                break;
            }
            child_flags = parent->children[child_index]->state_flags;
            if ((child_flags & (FLOWBOX_REVERSE | FLOWBOX_REVERSE_INVISIBLE)) == 0) {
                if ((child_flags & FLOWBOX_ENABLED) != 0 && parent->children[child_index] != box) {
                    finished = 0;
                }
            } else if ((child_flags & 2) == 0 || (child_flags & 0x100) != 0) {
                finished = 0;
            }
        }
        if (!finished) {
            continue;
        }
        if ((flags & FLOWBOX_END_INVISIBLE) != 0) {
            FLOWBOXGIZMODATA *data = (FLOWBOXGIZMODATA *)parent->data;
            i32 j;
            for (j = 0; j < data->gizmo_count; ++j) {
                GizmoSetVisibility(system->gizmo_sys, data->gizmos[j]->gizmo, 0, 1);
            }
        } else if ((flags & FLOWBOX_END_DEACTIVATED) != 0) {
            FLOWBOXGIZMODATA *data = (FLOWBOXGIZMODATA *)parent->data;
            i32 j;
            for (j = 0; j < data->gizmo_count; ++j) {
                GizmoActivate(system->gizmo_sys, data->gizmos[j]->gizmo, 0, 1);
            }
        }
        flags = parent->state_flags;
        if ((flags & FLOWBOX_REVERSE) != 0) {
            parent->state_flags = flags & 0xfeff;
            CheckIfParentsFinished(system, parent);
        }
        parent->state_flags &= 0xffdf;
    }
}

static void FlowBoxActivationFeedback(GIZFLOW *system, FLOWBOX *box) {
    FLOWBOXGIZMODATA *data;
    i32 i;
    if (box->parent_count != 0) {
        for (i = 0; i < box->parent_count; ++i) {
            FLOWBOX *parent = box->parents[i];
            if (!flowbox_callbacks[parent->type].check_output(system, parent, box->output_indices[0])) {
                goto parent_failed;
            }
        }
    }
    data = (FLOWBOXGIZMODATA *)box->data;
    for (i = 0; i < data->gizmo_count; ++i) {
        GizmoActivateReverse(system->gizmo_sys, data->gizmos[i]->gizmo, 0, box->reverse_invisible, 1);
    }
    return;

parent_failed:
    data = (FLOWBOXGIZMODATA *)box->data;
    for (i = 0; i < data->gizmo_count; ++i) {
        GizmoActivateReverse(system->gizmo_sys, data->gizmos[i]->gizmo, 1, box->reverse_invisible, 1);
    }
}

void PerformActionFlowBox(GIZFLOW *system, FLOWBOX *box) {
    FLOWBOXACTION *action;
    if (box == NULL || box->type != 2) {
        return;
    }
    for (action = (FLOWBOXACTION *)box->data; action != NULL; action = action->next) {
        if (action->definition != NULL && action->definition->action_fn != NULL) {
            LOG_INFO_IF(GameTimer.update_count < 2, "Giz action before: definition=%p function=%p", action->definition,
                        (void *)action->definition->action_fn);
            action->definition->action_fn(system, box, action->parameters, action->parameter_count);
            LOG_INFO_IF(GameTimer.update_count < 2, "Giz action after: system=%p box=%p", system, box);
        }
    }
}

i32 CheckOutputActionFlowBox(GIZFLOW *system, FLOWBOX *box, u8 output) {
    return box->finished;
}

void ProcessFlowBox(GIZFLOW *system, FLOWBOX *box, u8 frame) {
    FLOWBOXGIZMODATA *data;
    i32 i;

    if (box->triggered) {
        FlowBoxActivationFeedback(system, box);
    }
    if (!box->enabled || !flowbox_callbacks[box->type].process(system, box, frame)) {
    } else {
        u16 state_flags;
        state_flags = box->state_flags;
        if ((state_flags & 0x400) != 0 && (box->state_flags & 0x800) != 0) {
            box->state_flags &= (u16)~0x400;
        }
        box->state_flags = (u16)((box->state_flags & (u16)~FLOWBOX_ENABLED) | 0x802);

        if (box->type == 0) {
            u16 set_visibility = box->end_invisible;
            if (set_visibility || (box->state_flags & FLOWBOX_END_DEACTIVATED) != 0) {
                if (box->child_count == 0) {
                    data = (FLOWBOXGIZMODATA *)box->data;
                    if (box->end_invisible) {
                        for (i = 0; i < data->gizmo_count; ++i) {
                            GizmoSetVisibility(system->gizmo_sys, data->gizmos[i]->gizmo, 0, 1);
                        }
                    } else if ((box->state_flags & FLOWBOX_END_DEACTIVATED) != 0) {
                        i = 0;
                        while (i < data->gizmo_count) {
                            GizmoActivate(system->gizmo_sys, data->gizmos[i]->gizmo, 0, 1);
                            i += 1;
                        }
                    }
                    box->state_flags &= (u16)~0x20;
                } else {
                    box->state_flags |= 0x20;
                }
            }
            if ((box->state_flags & (FLOWBOX_REVERSE | FLOWBOX_REVERSE_INVISIBLE)) != 0) {
                box->state_flags |= 0x120;
                for (i = 0; i < box->parent_count; ++i) {
                    if (box->parents[i]->type == 1) {
                        box->parents[i]->state_flags |= 0x200;
                    }
                    if (box->parents[i]->type == 0 && box->parents[i]->reverse) {
                        box->parents[i]->state_flags |= 0x100;
                        box->parents[i]->state_flags |= 0x20;
                    }
                }
            }
        }
        if (box->type != 0) {
            CheckIfParentsFinished(system, box);
        }
        for (i = 0; i < box->child_count; ++i) {
            box->children[i]->state_flags |= FLOWBOX_ENABLED;
            if (box->children[i]->last_process_frame != frame || box->type == 1) {
                box->children[i]->last_process_frame = frame;
                ProcessFlowBox(system, box->children[i], frame);
            }
        }
    }
}

FLOWBOX_CALLBACKS flowbox_callbacks[3] = {
    {ResetGizmoFlowBox, ProcessGizmoFlowBox, CheckOutputGizmoFlowBox},
    {NULL, ProcessConditionFlowBox, CheckOutputConditionFlowBox},
    {NULL, ProcessActionFlowBox, CheckOutputActionFlowBox},
};

typedef struct GIZFLOW_CONDITION_TYPE GIZFLOW_CONDITION_TYPE;

struct GIZFLOW_CONDITION_TYPE { // size 0xc
    i32 type;                   // 0x0
    char *name;                 // 0x4
    void (*load)(NUFPAR *);     // 0x8
};

static void GizFlowConfigSumBox(NUFPAR *parser);

static GIZFLOW_CONDITION_TYPE gizflow_condition_types[] = {
    {0, "All", NULL},  {1, "Any", NULL},
    {2, "None", NULL}, {3, "Sum", GizFlowConfigSumBox},
    {4, "loop", NULL}, {5, "exactly", GizFlowConfigSumBox},
    {-1, NULL, NULL},
};

static void GizFlowConfigFlowBoxCount(NUFPAR *parser);
static void GizFlowConfigFlowBox(NUFPAR *parser);
static void GizFlowConfigCollapse(NUFPAR *parser);

static NUFPCOMJMP cfgtab_gitcount[] = {{"FlowBox", GizFlowConfigFlowBoxCount}, {NULL, NULL}};

static NUFPCOMJMP cfgtab_git[] = {{"FlowBox", GizFlowConfigFlowBox}, {"Collapse", GizFlowConfigCollapse}, {NULL, NULL}};

static void GizFlowConfigParent(NUFPAR *parser);
static void GizFlowConfigChild(NUFPAR *parser);
static void GizFlowConfigGizmo(NUFPAR *parser);
static void GizFlowConfigCondition(NUFPAR *parser);
static void GizFlowConfigAction(NUFPAR *parser);
static void GizFlowConfigName(NUFPAR *parser);
static void GizFlowConfigNumGizmos(NUFPAR *parser);
static void GizFlowConfigAIAssistID(NUFPAR *parser);

static NUFPCOMJMP cfgtab_flowbox[] = {
    {"Parent", GizFlowConfigParent},        {"Child", GizFlowConfigChild},           {"Gizmo", GizFlowConfigGizmo},
    {"Condition", GizFlowConfigCondition},  {"Action", GizFlowConfigAction},         {"Name", GizFlowConfigName},
    {"Num_Gizmos", GizFlowConfigNumGizmos}, {"AIAssistId", GizFlowConfigAIAssistID}, {NULL, NULL},
};

static void GizFlowConfigParentCollapse(NUFPAR *parser);
static void GizFlowConfigChildCollapse(NUFPAR *parser);

static NUFPCOMJMP cfgtab_collapse[] = {
    {"Parent", GizFlowConfigParentCollapse},
    {"Child", GizFlowConfigChildCollapse},
    {NULL, NULL},
};

typedef struct GIZFLOW_REMAP GIZFLOW_REMAP;

struct GIZFLOW_REMAP {     // size 0x70
    i16 parents[16];       // 0x00
    i16 children[32];      // 0x20
    u8 parent_outputs[16]; // 0x60
};

static i8 load_conditionParam;
static i8 load_t_randomTime;
static i32 load_r_noutputs;
static char load_gizmoname[32];
static u8 load_parent_output_ix[16];
static GIZFLOW_REMAP *remap;
static i16 load_g_flags;
static i32 load_r_outputChance[8];
static char load_name[32];
static i32 load_numgizmos;
static i32 load_conditiontype;
static float load_t_time;
static i32 numRemaps;
static i32 load_children[32];
static i32 load_parents[16];
static i32 load_gizmotype;

static void GizFlowConfigCollapse(NUFPAR *parser) {
    load_nparents = 0;
    load_nchildren = 0;
    NuFParPushCom(parser, cfgtab_collapse);
    while (NuFParGetLine(parser)) {
        NuFParGetWord(parser);
        if (NuStrICmp(parser->word_buffer_ptr, "}") == 0) {
            break;
        }
        NuFParInterpretWord(parser);
    }
    NuFParPopCom(parser);
    remap[numRemaps].parents[load_nparents] = -1 - numRemaps;
    remap[numRemaps].children[load_nchildren] = -1 - numRemaps;
    ++numRemaps;
}

static void GizFlowConfigParentCollapse(NUFPAR *parser) {
    GIZFLOW_REMAP *entry;
    i32 index;
    i32 value;

    if (load_nparents < 16) {
        value = NuFParGetInt(parser);
        entry = &remap[numRemaps];
        index = load_nparents;
        entry->parents[index] = value;
        value = NuFParGetInt(parser);
        entry = &remap[numRemaps];
        index = load_nparents;
        entry->parent_outputs[index] = value;
        ++load_nparents;
    }
}

static void GizFlowConfigChildCollapse(NUFPAR *parser) {
    GIZFLOW_REMAP *entry;
    i32 index;
    i32 value;

    if (load_nchildren < 32) {
        value = NuFParGetInt(parser);
        entry = &remap[numRemaps];
        index = load_nchildren;
        entry->children[index] = value;
        ++load_nchildren;
    }
}

static void GizFlowConfigRemapParent(i32 id) {
    i32 i;
    i32 index = -1 - id;
    i16 parent;

    for (i = 0; load_nparents < 16; ++i) {
        parent = remap[index].parents[i];
        if (parent == id) {
            break;
        }
        if (parent < 0) {
            GizFlowConfigRemapParent(parent);
        } else {
            load_parents[load_nparents] = parent;
            load_parent_output_ix[load_nparents] = remap[index].parent_outputs[i];
            ++load_nparents;
        }
    }
}

static void GizFlowConfigRemapChildren(i32 id) {
    i32 i;
    i32 index = -1 - id;
    i16 child;

    for (i = 0; load_nchildren < 32; ++i) {
        child = remap[index].children[i];
        if (child == id) {
            break;
        }
        if (child < 0) {
            GizFlowConfigRemapChildren(child);
        } else {
            load_children[load_nchildren++] = child;
        }
    }
}

static void GizFlowConfigFlowBoxCount(NUFPAR *parser) {
    ++load_nflowboxes;
}

static void GizFlowConfigFlowBox(NUFPAR *parser) {
    i32 i;

    load_nparents = 0;
    load_nchildren = 0;
    load_numgizmos = 1;
    NuFParPushCom(parser, cfgtab_flowbox);
    while (NuFParGetLine(parser)) {
        NuFParGetWord(parser);
        if (NuStrICmp(parser->word_buffer_ptr, "}") == 0) {
            break;
        }
        NuFParInterpretWord(parser);
    }
    NuFParPopCom(parser);
    if (load_gizflow != NULL && load_flowbox != NULL) {
        if (load_nparents != 0) {
            load_flowbox->parent_count = load_nparents;
            load_flowbox->parents = (FLOWBOX **)GizmoBufferAlloc(load_buff, load_endbuff, load_nparents * sizeof(FLOWBOX *));
            load_flowbox->output_indices = (u8 *)GizmoBufferAlloc(load_buff, load_endbuff, load_nparents);
            for (i = 0; i < load_flowbox->parent_count; ++i) {
                load_flowbox->parents[i] = &load_gizflow->flowboxes[load_parents[i]];
                load_flowbox->output_indices[i] = load_parent_output_ix[i];
            }
        }
        if (load_nchildren != 0) {
            load_flowbox->child_count = load_nchildren;
            load_flowbox->children = (FLOWBOX **)GizmoBufferAlloc(load_buff, load_endbuff, load_nchildren * sizeof(FLOWBOX *));
            for (i = 0; i < load_flowbox->child_count; ++i) {
                load_flowbox->children[i] = &load_gizflow->flowboxes[load_children[i]];
            }
        }
        load_flowbox->name = (char *)GizmoBufferAlloc(load_buff, load_endbuff, strlen(load_name) + 1);
        NuStrCpy(load_flowbox->name, load_name);
    }
    --load_nflowboxes;
    ++load_flowbox;
}

static void GizFlowConfigParent(NUFPAR *parser) {
    i32 parent;
    i32 index;

    if (load_nparents < 16) {
        parent = NuFParGetInt(parser);
        if (parent < 0) {
            NuFParGetInt(parser);
            GizFlowConfigRemapParent(parent);
        } else {
            i32 output;
            load_parents[load_nparents] = parent;
            output = NuFParGetInt(parser);
            index = load_nparents;
            load_parent_output_ix[index] = output;
            load_nparents = index + 1;
        }
    }
}

static void GizFlowConfigChild(NUFPAR *parser) {
    i32 child;

    if (load_nchildren < 32) {
        child = NuFParGetInt(parser);
        if (child < 0) {
            GizFlowConfigRemapChildren(child);
        } else {
            load_children[load_nchildren++] = child;
        }
    }
}

static void GizFlowConfigGizmoType(NUFPAR *parser);
static void GizFlowConfigGizmoName(NUFPAR *parser);
static void GizFlowConfigStartInvis(NUFPAR *parser);
static void GizFlowConfigEndInvis(NUFPAR *parser);
static void GizFlowConfigEndDeact(NUFPAR *parser);
static void GizFlowConfigReverse(NUFPAR *parser);
static void GizFlowConfigReverseInvis(NUFPAR *parser);
static void GizFlowConfigNotStoryMode(NUFPAR *parser);
static void GizFlowConfigNotFreeplay(NUFPAR *parser);
static void GizFlowConfigOutputOnly(NUFPAR *parser);
static void GizFlowConfigGizTimer(NUFPAR *parser);
static void GizFlowConfigGizRandomTime(NUFPAR *parser);
static void GizFlowConfigRand_NumOutputs(NUFPAR *parser);
static void GizFlowConfigRand_OutputChance(NUFPAR *parser);

static NUFPCOMJMP cfgtab_gizmo[] = {
    {"Type", GizFlowConfigGizmoType},
    {"Name", GizFlowConfigGizmoName},
    {"StartInvisible", GizFlowConfigStartInvis},
    {"FinishedInvisible", GizFlowConfigEndInvis},
    {"FinishedDeactive", GizFlowConfigEndDeact},
    {"Reverse", GizFlowConfigReverse},
    {"RevInvis", GizFlowConfigReverseInvis},
    {"NotStoryMode", GizFlowConfigNotStoryMode},
    {"NotFreeplay", GizFlowConfigNotFreeplay},
    {"OutputOnly", GizFlowConfigOutputOnly},
    {"Timer", GizFlowConfigGizTimer},
    {"RandomTime", GizFlowConfigGizRandomTime},
    {"NumRandomOutputs", GizFlowConfigRand_NumOutputs},
    {"RandomOutputChance", GizFlowConfigRand_OutputChance},
    {NULL, NULL},
};

static void GizFlowConfigGizmo(NUFPAR *parser) {
    FLOWBOXGIZMODATA *data;
    i32 name_size;

    if (load_flowbox == NULL) {
        return;
    }
    data = (FLOWBOXGIZMODATA *)load_flowbox->data;
    load_flowbox->type = 0;
    load_gizmotype = -1;
    load_g_flags = 0;
    load_t_randomTime = 0;
    if (data == NULL) {
        load_flowbox->data = GizmoBufferAlloc(load_buff, load_endbuff, sizeof(FLOWBOXGIZMODATA));
        data = (FLOWBOXGIZMODATA *)load_flowbox->data;
        data->capacity = load_numgizmos;
        data->gizmos = (FLOWBOXGIZMOREF **)GizmoBufferAlloc(load_buff, load_endbuff, load_numgizmos * sizeof(FLOWBOXGIZMOREF *));
        data->gizmo_count = 0;
    }
    NuStrCpy(load_gizmoname, "");
    NuFParPushCom(parser, cfgtab_gizmo);
    while (NuFParGetLine(parser)) {
        NuFParGetWord(parser);
        if (NuStrICmp(parser->word_buffer_ptr, "}") == 0) {
            break;
        }
        NuFParInterpretWord(parser);
    }
    NuFParPopCom(parser);
    if (load_gizmotype < 0 || NuStrLen(load_gizmoname) == 0) {
        return;
    }
    name_size = NuStrLen(load_gizmoname);
    name_size += NuStrLen(gizmotypes->types[load_gizmotype].prefix);
    data->gizmos[data->gizmo_count] = (FLOWBOXGIZMOREF *)GizmoBufferAlloc(load_buff, load_endbuff, sizeof(FLOWBOXGIZMOREF));
    data->gizmos[data->gizmo_count]->name = (char *)GizmoBufferAlloc(load_buff, load_endbuff, name_size + 1);
    NuStrCpy(data->gizmos[data->gizmo_count]->name, load_gizmoname);
    if (load_gizmotype == giztimer_gizmotype_id) {
        data->gizmos[data->gizmo_count]->gizmo = createGizTimer(NULL, load_t_time, load_t_randomTime, load_gizmoname);
    } else if (load_gizmotype == gizrandom_gizmotype_id) {
        data->gizmos[data->gizmo_count]->gizmo = createGizRandom(NULL, load_r_noutputs, load_r_outputChance, load_gizmoname);
    } else if (load_gizmotype == gizspecial_gizmotype_id) {
        data->gizmos[data->gizmo_count]->gizmo = createGizSpecial(NULL, load_gizmoname);
        if (data->gizmos[data->gizmo_count]->gizmo != NULL) {
            NuStrCpy(data->gizmos[data->gizmo_count]->name, gizmotypes->types[load_gizmotype].prefix);
            NuStrNCat(data->gizmos[data->gizmo_count]->name, load_gizmoname, 32 - NuStrLen(gizmotypes->types[load_gizmotype].prefix));
        }
    } else {
        data->gizmos[data->gizmo_count]->gizmo = GizmoFindByName((GIZMOSYS *)load_gizflow->gizmo_sys, load_gizmotype, load_gizmoname);
        if (data->gizmos[data->gizmo_count]->gizmo == NULL) {
            GizFlowMissingName(load_gizmoname, load_gizmotype);
        }
    }
    ++data->gizmo_count;
    load_flowbox->start_invisible = (load_g_flags & GIZFLOW_LOAD_START_INVISIBLE) != 0;
    load_flowbox->end_invisible = (load_g_flags & GIZFLOW_LOAD_END_INVISIBLE) != 0;
    load_flowbox->end_deactivated = (load_g_flags & GIZFLOW_LOAD_END_DEACTIVATED) != 0;
    load_flowbox->reverse = (load_g_flags & GIZFLOW_LOAD_REVERSE) != 0;
    load_flowbox->reverse_invisible = (load_g_flags & GIZFLOW_LOAD_REVERSE_INVISIBLE) != 0;
    load_flowbox->output_only = (load_g_flags & GIZFLOW_LOAD_OUTPUT_ONLY) != 0;
    load_flowbox->story_mode = (load_g_flags & GIZFLOW_LOAD_NOT_STORY_MODE) == 0;
    load_flowbox->freeplay = (load_g_flags & GIZFLOW_LOAD_NOT_FREEPLAY) == 0;
}

static void GizFlowConfigGizmoType(NUFPAR *parser) {
    NuFParGetWord(parser);
    if (parser->word_buffer_ptr != NULL) {
        load_gizmotype = GizmoGetTypeIDByName(load_gizflow->gizmo_sys, parser->word_buffer_ptr);
    }
}

static void GizFlowConfigGizmoName(NUFPAR *parser) {
    NuFParGetWord(parser);
    if (parser->word_buffer_ptr != NULL) {
        NuStrNCpy(load_gizmoname, parser->word_buffer_ptr, sizeof(load_gizmoname));
    }
}

static void GizFlowConfigStartInvis(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_START_INVISIBLE;
}

static void GizFlowConfigEndDeact(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_END_DEACTIVATED;
}

static void GizFlowConfigEndInvis(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_END_INVISIBLE;
}

static void GizFlowConfigReverse(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_REVERSE;
}

static void GizFlowConfigReverseInvis(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_REVERSE_INVISIBLE;
}

static void GizFlowConfigNotFreeplay(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_NOT_FREEPLAY;
}

static void GizFlowConfigNotStoryMode(NUFPAR *parser) {
    load_g_flags |= GIZFLOW_LOAD_NOT_STORY_MODE;
}

static void GizFlowConfigOutputOnly(NUFPAR *parser) {
    load_g_flags = GIZFLOW_LOAD_OUTPUT_ONLY;
}

static void GizFlowConfigGizTimer(NUFPAR *parser) {
    load_t_time = NuFParGetFloat(parser);
}

static void GizFlowConfigGizRandomTime(NUFPAR *parser) {
    load_t_randomTime = 1;
}

static void GizFlowConfigRand_NumOutputs(NUFPAR *parser) {
    load_r_noutputs = NuFParGetInt(parser);
}

static void GizFlowConfigRand_OutputChance(NUFPAR *parser) {
    i32 index;

    index = NuFParGetInt(parser);
    load_r_outputChance[index] = NuFParGetInt(parser);
}

static void GizFlowConfigName(NUFPAR *parser) {
    NuFParGetWord(parser);
    if (parser->word_buffer_ptr != NULL) {
        NuStrNCpy(load_name, parser->word_buffer_ptr, sizeof(load_name));
    }
}

static void GizFlowConfigNumGizmos(NUFPAR *parser) {
    load_numgizmos = NuFParGetInt(parser);
}

static void GizFlowConfigAIAssistID(NUFPAR *parser) {
    i32 value;
    value = NuFParGetInt(parser);
    load_flowbox->ai_trigger_group = (u8)value;
}

static void GizFlowConfigSumBox(NUFPAR *parser) {
    load_conditionParam = NuFParGetInt(parser);
}

extern "C" void GizFlow_LoadCondition(void) {
    FLOWBOXCONDITION *condition = (FLOWBOXCONDITION *)GizmoBufferAlloc(load_buff, load_endbuff, 4);
    if (condition != NULL) {
        condition->operation = load_conditiontype;
        condition->threshold = load_conditionParam;
    }
}

static void GizFlowConfigConditionType(NUFPAR *parser);
static void GizFlowConfigMonitorInputs(NUFPAR *parser);

static NUFPCOMJMP cfgtab_condition[] = {
    {"Type", GizFlowConfigConditionType},
    {"MonitorInputs", GizFlowConfigMonitorInputs},
    {NULL, NULL},
};

static void GizFlowConfigCondition(NUFPAR *parser) {
    u8 *condition;

    if (load_flowbox == NULL) {
        return;
    }
    load_flowbox->type = 1;
    load_conditiontype = -1;
    load_conditionParam = -1;
    NuStrCpy(load_gizmoname, "");
    NuFParPushCom(parser, cfgtab_condition);
    while (NuFParGetLine(parser)) {
        NuFParGetWord(parser);
        if (NuStrICmp(parser->word_buffer_ptr, "}") == 0) {
            break;
        }
        NuFParInterpretWord(parser);
    }
    NuFParPopCom(parser);
    if (load_conditiontype >= 0) {
        condition = (u8 *)GizmoBufferAlloc(load_buff, load_endbuff, 4);
        if (condition != NULL) {
            condition[0] = load_conditiontype;
            condition[1] = load_conditionParam;
        }
        load_flowbox->data = condition;
    }
}

static void GizFlowConfigConditionType(NUFPAR *parser) {
    i32 index;
    GIZFLOW_CONDITION_TYPE *type;

    index = 0;
    NuFParGetWord(parser);
    for (type = gizflow_condition_types; type->type != -1 && load_conditiontype == -1; ++index, ++type) {
        if (NuStrICmp(type->name, parser->word_buffer_ptr) == 0) {
            load_conditiontype = index;
            if (type->load != NULL) {
                type->load(parser);
            }
        }
    }
}

static void GizFlowConfigMonitorInputs(NUFPAR *parser) {
    load_flowbox->state_flags |= 0x200;
}

static GIZACTIONDEF *GizFlowFindActionDef(char *name) {
    GIZACTIONDEF *definition = gizactiondefs;
    if (definition == NULL) {
        return NULL;
    }
    while (definition->name != NULL) {
        if (NuStrICmp(name, definition->name) == 0) {
            return definition;
        }
        ++definition;
    }
    return NULL;
}

/* A copy of text in the level buffer, NULL for an empty string. */
static char *GizFlowCopyString(char *text, VARIPTR *buffer, VARIPTR *end) {
    char *copy = NULL;
    if (text != NULL) {
        i32 length = NuStrLen(text);
        if (length != 0) {
            copy = (char *)GizmoBufferAlloc(buffer, end, length + 1);
            NuStrCpy(copy, text);
        }
    }
    return copy;
}

static void GizFlowConfigAction(NUFPAR *parser) {
    i32 i;
    FLOWBOXACTION *previous = NULL;
    char parameters[16][64];
    GIZACTIONDEF *definition;
    FLOWBOXACTION *action;
    i32 count;

    if (load_flowbox == NULL) {
        return;
    }
    load_flowbox->type = 2;

    while (NuFParGetLine(parser)) {
        NuFParGetWord(parser);
        if (NuStrICmp(parser->word_buffer_ptr, "}") == 0) {
            break;
        }
        definition = GizFlowFindActionDef(parser->word_buffer_ptr);
        if (definition == NULL) {
            continue;
        }
        action = (FLOWBOXACTION *)GizmoBufferAlloc(load_buff, load_endbuff, sizeof(FLOWBOXACTION));
        if (action == NULL) {
            continue;
        }
        memset(action, 0, sizeof(*action));
        if (previous != NULL) {
            previous->next = action;
        } else {
            load_flowbox->data = action;
        }
        action->definition = definition;
        previous = action;
        count = 0;
        while (NuFParGetWord(parser)) {
            if (NuStrCmp(parser->word_buffer_ptr, "\\") == 0) {
                NuFParGetLine(parser);
            } else {
                NuStrCpy(parameters[count++], parser->word_buffer_ptr);
            }
        }
        if (count != 0) {
            action->parameters = (char **)GizmoBufferAlloc(load_buff, load_endbuff, count * sizeof(char *));
            if (action->parameters != NULL) {
                action->parameter_count = count;
                for (i = 0; i < count; ++i) {
                    action->parameters[i] = GizFlowCopyString(parameters[i], load_buff, load_endbuff);
                }
            }
        }
    }
}

void RegisterGizActions(GIZACTIONDEF *definitions) {
    gizactiondefs = definitions;
}

void *LoadGizFlow(void *world, void *system, char *path, VARIPTR *buffer, VARIPTR *end) {
    GIZFLOW_REMAP remaps[96];
    GIZFLOW *flow;
    NUFILE file;
    NUFPAR *parser;

    flow = NULL;
    numRemaps = 0;
    remap = remaps;
    load_buff = buffer;
    load_endbuff = end;
    load_nflowboxes = 0;
    file = NuFileOpen(path, 0);
    if (file != 0) {
        parser = NuFParOpen(file);
        if (parser != NULL) {
            NuFParPushCom(parser, cfgtab_gitcount);
            while (NuFParGetLine(parser)) {
                NuFParGetWord(parser);
                NuFParInterpretWord(parser);
            }
            NuFreeFPar(parser);
        }
        if (load_nflowboxes != 0) {
            parser = NuFParOpen(file);
            if (parser != NULL) {
                flow = (GIZFLOW *)GizmoBufferAlloc(load_buff, load_endbuff, sizeof(GIZFLOW));
                if (flow != NULL) {
                    flow->flowbox_count = load_nflowboxes;
                    flow->gizmo_sys = system;
                    flow->flowboxes = (FLOWBOX *)GizmoBufferAlloc(load_buff, load_endbuff, load_nflowboxes * sizeof(FLOWBOX));
                    load_gizflow = flow;
                    load_flowbox = flow->flowboxes;
                    NuFParPushCom(parser, cfgtab_git);
                    while (NuFParGetLine(parser)) {
                        NuFParGetWord(parser);
                        NuFParInterpretWord(parser);
                    }
                }
                NuFreeFPar(parser);
                if (load_nflowboxes != 0) {
                    GizFlowLoadDiagnostic(path);
                }
            }
        }
        NuFileClose(file);
    }
    load_buff = NULL;
    load_endbuff = NULL;
    load_gizflow = NULL;
    load_flowbox = NULL;
    if (flow != NULL) {
        flow->pointers_need_reset = 1;
    }
    return flow;
}

void ResetGizFlowPointers(GIZFLOW *system) {
    FLOWBOX *box;
    i32 i;
    if (system == NULL || system->flowbox_count == 0) {
        return;
    }
    box = system->flowboxes;
    for (i = 0; i < system->flowbox_count; ++i, ++box) {
        FLOWBOXGIZMODATA *data;
        i32 j;
        if (box->type != 0) {
            continue;
        }
        data = (FLOWBOXGIZMODATA *)box->data;
        for (j = 0; j < data->gizmo_count; ++j) {
            if (data->gizmos[j]->gizmo != NULL) {
                data->gizmos[j]->gizmo =
                    GizmoFindByName((GIZMOSYS *)system->gizmo_sys, ((GIZMO *)data->gizmos[j]->gizmo)->type_id, data->gizmos[j]->name);
            } else {
                void *found = GizmoFindByName((GIZMOSYS *)system->gizmo_sys, -1, data->gizmos[j]->name);
                data->gizmos[j]->gizmo = found;
                if (data->gizmos[j]->gizmo != NULL && !box->enabled) {
                    if (flowbox_callbacks[box->type].reset != NULL) {
                        flowbox_callbacks[box->type].reset(system, box);
                    }
                    if ((box->state_flags & FLOWBOX_ENABLED) == 0 && (box->state_flags & FLOWBOX_START_INVISIBLE) != 0 && box->type == 0) {
                        GizmoSetVisibility(system->gizmo_sys, data->gizmos[j]->gizmo, 0, 1);
                    }
                }
            }
        }
    }
}

void GizFlowStoreProgress(GIZFLOW *system, GIZFLOWPROGRESS *progress) {
    FLOWBOX *box;
    i32 i;

    if (system == NULL || progress == NULL) {
        return;
    }

    memset(progress, 0, sizeof(*progress));
    progress->valid = 1;
    box = system->flowboxes;
    for (i = 0; i < system->flowbox_count; ++i, ++box) {
        i32 word = i / 32;
        u32 bit = 1u << (i & 31);
        if (box->enabled) {
            progress->active[word] |= bit;
        }
        if (box->triggered) {
            progress->triggered[word] |= bit;
        }
        if (box->finished) {
            progress->completed[word] |= bit;
        }
        if (box->latched) {
            progress->latched[word] |= bit;
        }
        if (box->output_state) {
            progress->output_state[word] |= bit;
        }
    }
}

extern "C" void SetGizFlowVisible(GIZFLOW *system) {
    FLOWBOX *box;
    FLOWBOXGIZMODATA *data;
    FLOWBOXGIZMOREF *ref;
    i32 i;
    i32 j;

    if (system == NULL) {
        return;
    }
    box = system->flowboxes;
    for (i = 0; i < system->flowbox_count; ++i, ++box) {
        if (box->type == 0 && box->data != NULL) {
            data = (FLOWBOXGIZMODATA *)box->data;
            for (j = 0; j < data->gizmo_count; ++j) {
                ref = data->gizmos[j];
                if (ref != NULL && ref->gizmo != NULL) {
                    GizmoSetVisibility(system->gizmo_sys, ref->gizmo, 1, 1);
                }
            }
        }
    }
}

void ResetGizFlow(GIZFLOW *system, GIZFLOWPROGRESS *progress) {
    FLOWBOX *box;
    i32 i;
    if (system == NULL) {
        return;
    }
    box = system->flowboxes;
    system->frame = 0;
    ResetGizFlowPointers(system);
    for (i = 0; i < system->flowbox_count; ++i, ++box) {
        // MATCH-EXCEPTION: the original's later clear mask (0xfedd) repeats the already-clear 0x20 bit.
        box->state_flags &= (u16)~0x20;
        box->last_process_frame = 0;

        if (progress != NULL && progress->valid != 0) {
            i32 word = i / 32;
            u32 bit = 1u << (i & 31);
            box->enabled = (progress->active[word] & bit) != 0;
            box->finished = (progress->completed[word] & bit) != 0;
            box->latched = (progress->latched[word] & bit) != 0;
            box->output_state = (progress->output_state[word] & bit) != 0;
            if (box->type == 1 && ((FLOWBOXCONDITION *)box->data)->operation == 4) {
                ++gizflow_loop_checksum;
                box->loop_parent_count = (u8)LoopCountLoopingInputs(box, gizflow_loop_checksum);
            }
            continue;
        }

        box->state_flags &= (u16) ~(2 | 0x20 | 0x100);
        if (box->type == 1 && ((FLOWBOXCONDITION *)box->data)->operation == 4) {
            ++gizflow_loop_checksum;
            box->loop_parent_count = (u8)LoopCountLoopingInputs(box, gizflow_loop_checksum);
            box->state_flags |= 0x400;
            if (box->parent_count == box->loop_parent_count) {
                box->state_flags |= 0x801;
            } else {
                box->state_flags &= (u16)~FLOWBOX_ENABLED;
            }
        } else if (box->parent_count != 0) {
            box->state_flags &= (u16)~FLOWBOX_ENABLED;
        } else {
            box->state_flags |= FLOWBOX_ENABLED;
        }

        if (flowbox_callbacks[box->type].reset != NULL && (box->state_flags & FLOWBOX_OUTPUT_ONLY) == 0) {
            flowbox_callbacks[box->type].reset(system, box);
        }
        if (box->type == 0 &&
            (((box->state_flags & FLOWBOX_STORY) == 0 && FreePlay == 0) || ((box->state_flags & FLOWBOX_FREEPLAY) == 0 && FreePlay != 0))) {
            FLOWBOXGIZMODATA *data = (FLOWBOXGIZMODATA *)box->data;
            i32 j;
            for (j = 0; j < data->gizmo_count; ++j) {
                GizmoSetVisibility(system->gizmo_sys, data->gizmos[j]->gizmo, 0, 1);
            }
        } else if ((box->state_flags & FLOWBOX_ENABLED) == 0 && (box->state_flags & FLOWBOX_START_INVISIBLE) != 0 && box->type == 0) {
            FLOWBOXGIZMODATA *data = (FLOWBOXGIZMODATA *)box->data;
            i32 j;
            for (j = 0; j < data->gizmo_count; ++j) {
                GizmoSetVisibility(system->gizmo_sys, data->gizmos[j]->gizmo, 0, 1);
            }
        }
    }
}

void ProcessGizFlow(GIZFLOW *system, f32 delta_time) {
    FLOWBOX *box;
    i32 i;
    if (system == NULL) {
        return;
    }
    ++system->frame;
    box = system->flowboxes;
    for (i = 0; i < system->flowbox_count; ++i, ++box) {
        if (box->last_process_frame != system->frame && ((box->state_flags & FLOWBOX_ENABLED) != 0 || (box->state_flags & 0x100) != 0)) {
            ProcessFlowBox(system, box, system->frame);
        }
        box->last_process_frame = system->frame;
    }
}

FLOWBOX *FlowBoxFindByName(GIZFLOW *system, char *name) {
    i32 i;
    if (system == NULL || name == NULL) {
        return NULL;
    }
    for (i = 0; i < system->flowbox_count; ++i) {
        if (NuStrICmp(system->flowboxes[i].name, name) == 0) {
            return &system->flowboxes[i];
        }
    }
    return NULL;
}

i32 ProcessGizmoFlowBox(GIZFLOW *system, FLOWBOX *box, u8 frame) {
    FLOWBOXGIZMODATA *data;
    u32 flags;
    i32 i;
    if (box->parent_count != 0) {
        FLOWBOX **parents = box->parents;
        u8 *outputs = box->output_indices;
        for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
            FLOWBOX *parent = *parents;
            if (!flowbox_callbacks[parent->type].check_output(system, parent, *outputs)) {
                return 0;
            }
        }
    }
    CheckIfParentsFinished(system, box);
    flags = box->state_flags;
    if ((flags & FLOWBOX_OUTPUT_ONLY) != 0 || ((flags & FLOWBOX_STORY) == 0 && FreePlay == 0) ||
        ((flags & FLOWBOX_FREEPLAY) == 0 && FreePlay != 0)) {
        return 1;
    }
    data = (FLOWBOXGIZMODATA *)box->data;
    for (i = 0; i < data->gizmo_count; ++i) {
        GizmoActivate(system->gizmo_sys, data->gizmos[i]->gizmo, 1, 1);
    }
    return 1;
}

i32 ProcessActionFlowBox(GIZFLOW *system, FLOWBOX *box, u8 frame) {
    i32 i;
    if (box->parent_count != 0) {
        FLOWBOX **parents = box->parents;
        u8 *outputs = box->output_indices;
        for (i = 0; i < box->parent_count; ++i, ++parents, ++outputs) {
            FLOWBOX *parent = *parents;
            if (!flowbox_callbacks[parent->type].check_output(system, parent, *outputs)) {
                return 0;
            }
        }
    }
    PerformActionFlowBox(system, box);
    return 1;
}
