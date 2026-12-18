#pragma once

#include "nu2api/nucore/common.h"

struct GIZACTIONDEF;
struct GIZFLOW;

typedef struct GIZFLOWPROGRESS { // size 0x144
    i32 valid;                   // 0x000
    u32 active[16];              // 0x004
    u32 triggered[16];           // 0x044
    u32 completed[16];           // 0x084
    u32 latched[16];             // 0x0c4
    u32 output_state[16];        // 0x104
} GIZFLOWPROGRESS;

typedef struct FLOWBOXCONDITION { // size 0x2
    u8 operation;                 // 0x0
    u8 threshold;                 // 0x1
} FLOWBOXCONDITION;

typedef struct FLOWBOX FLOWBOX;
typedef struct FLOWBOXGIZMOREF FLOWBOXGIZMOREF;
typedef struct FLOWBOXGIZMODATA FLOWBOXGIZMODATA;

struct FLOWBOX {          // size 0x20
    u8 parent_count;      // 0x00
    u8 loop_parent_count; // 0x01
    u8 child_count;       // 0x02
    u8 type;              // 0x03

    union { // size 0x4
        i32 runtime_id;

        struct {                            // size 0x4
            u8 ai_trigger_group;            // 0x04
            u8 unknown_05_trigger_group[3]; // 0x05
        };
    }; // 0x04

    u8 last_process_frame; // 0x08
    u8 loop_checksum;      // 0x09

    union { // size 0x2
        u16 state_flags;

        struct {                       // size 0x2
            u16 enabled : 1;           // 0x0a:0
            u16 finished : 1;          // 0x0a:1
            u16 start_invisible : 1;   // 0x0a:2
            u16 end_invisible : 1;     // 0x0a:3
            u16 end_deactivated : 1;   // 0x0a:4
            u16 latched : 1;           // 0x0a:5
            u16 reverse : 1;           // 0x0a:6
            u16 reverse_invisible : 1; // 0x0a:7
            u16 triggered : 1;         // 0x0a:8
            u16 monitor_inputs : 1;    // 0x0a:9
            u16 output_state : 1;      // 0x0a:10
            u16 unknown_0a_11 : 1;     // 0x0a:11
            u16 output_only : 1;       // 0x0a:12
            u16 freeplay : 1;          // 0x0a:13
            u16 story_mode : 1;        // 0x0a:14
        };
    }; // 0x0a

    void *data;         // 0x0c
    FLOWBOX **parents;  // 0x10
    FLOWBOX **children; // 0x14
    u8 *output_indices; // 0x18
    char *name;         // 0x1c
};

/* FLOWBOX.state_flags: the progress bits of the bit-field above (latched and triggered named after the progress
 * words GizFlowStoreProgress copies them to; monitor_inputs is the MonitorInputs keyword, the output evaluated on
 * request) and a gizmo box's options, the gizmo keywords of the flow config (cfgtab_gizmo, stored by
 * GizFlowConfigGizmo). */
#define FLOWBOX_ENABLED 0x1
#define FLOWBOX_START_INVISIBLE 0x4    /* StartInvisible */
#define FLOWBOX_END_INVISIBLE 0x8      /* FinishedInvisible */
#define FLOWBOX_END_DEACTIVATED 0x10   /* FinishedDeactive */
#define FLOWBOX_REVERSE 0x40           /* Reverse */
#define FLOWBOX_REVERSE_INVISIBLE 0x80 /* RevInvis */
#define FLOWBOX_OUTPUT_ONLY 0x1000     /* OutputOnly */
#define FLOWBOX_FREEPLAY 0x2000        /* not NotFreeplay */
#define FLOWBOX_STORY 0x4000           /* not NotStoryMode */

/* The gizmo keywords as the flow config parser collects them (load_g_flags) before GizFlowConfigGizmo moves them
 * into the box's bit-field. */
#define GIZFLOW_LOAD_START_INVISIBLE 0x1    /* StartInvisible */
#define GIZFLOW_LOAD_END_INVISIBLE 0x2      /* FinishedInvisible */
#define GIZFLOW_LOAD_REVERSE 0x4            /* Reverse */
#define GIZFLOW_LOAD_END_DEACTIVATED 0x8    /* FinishedDeactive */
#define GIZFLOW_LOAD_OUTPUT_ONLY 0x10       /* OutputOnly */
#define GIZFLOW_LOAD_NOT_STORY_MODE 0x20    /* NotStoryMode */
#define GIZFLOW_LOAD_NOT_FREEPLAY 0x40      /* NotFreeplay */
#define GIZFLOW_LOAD_REVERSE_INVISIBLE 0x80 /* RevInvis */

struct FLOWBOXGIZMOREF { // size 0x8
    void *gizmo;         // 0x0
    char *name;          // 0x4
};

struct FLOWBOXGIZMODATA {     // size 0xc
    i32 gizmo_count;          // 0x0
    i32 capacity;             // 0x4
    FLOWBOXGIZMOREF **gizmos; // 0x8
};

#ifdef __cplusplus
extern "C" {
#endif
    extern u8 gizflow_loop_checksum;
    void GizFlowLoadDiagnostic(char *);
    void GizFlowMissingName(char *, i32);
#ifdef __cplusplus
}
#endif

typedef struct FLOWBOXACTION {       // size 0x10
    struct FLOWBOXACTION *next;      // 0x0
    char **parameters;               // 0x4
    i32 parameter_count;             // 0x8
    struct GIZACTIONDEF *definition; // 0xc
} FLOWBOXACTION;

typedef struct FLOWBOX_CALLBACKS {                        // size 0xc
    void (*reset)(struct GIZFLOW *, FLOWBOX *);           // 0x0
    i32 (*process)(struct GIZFLOW *, FLOWBOX *, u8);      // 0x4
    i32 (*check_output)(struct GIZFLOW *, FLOWBOX *, u8); // 0x8
} FLOWBOX_CALLBACKS;

#ifdef __cplusplus
extern "C" {
#endif
    void GizFlowStoreProgress(struct GIZFLOW *system, GIZFLOWPROGRESS *progress);
    extern const FLOWBOX_CALLBACKS flowbox_callbacks[3];
    i32 CheckOutputGizmoFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    i32 ProcessConditionFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    i32 CheckOutputConditionFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    i32 ProcessActionFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    void PerformActionFlowBox(struct GIZFLOW *system, FLOWBOX *box);
    void ResetGizFlow(struct GIZFLOW *system, GIZFLOWPROGRESS *progress);
    FLOWBOX *FlowBoxFindByName(struct GIZFLOW *system, char *name);
    void ResetGizmoFlowBox(struct GIZFLOW *system, FLOWBOX *box);
    i32 CheckOutputActionFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    void ProcessFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    void ResetGizFlowPointers(struct GIZFLOW *system);
    void ProcessGizFlow(struct GIZFLOW *system, f32 delta_time);
    i32 ProcessGizmoFlowBox(struct GIZFLOW *system, FLOWBOX *box, u8 output);
    extern struct GIZACTIONDEF *gizactiondefs;
#ifdef __cplusplus
}
#endif
