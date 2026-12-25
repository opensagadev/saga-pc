#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/nuhspecial.h"

struct GIZMOPICKUP;
struct area_data_s;
struct gizmo_s;
struct nuvec_s;

struct WORLDINFO_s;

typedef struct area_supercounter_s AREA_SUPERCOUNTER;

typedef struct area_supercounter_pickup_s { // size 0x30
    void *gizmo;                            // 0x00
    void *position_gizmo;                   // 0x04
    nuhspecial_s position_special;          // 0x08
    char name[8];                           // 0x14
    char position_name[16];                 // 0x1c
    i16 level_index;                        // 0x2c
    u8 use_special;                         // 0x2e
    u8 unknown_002f;                        // 0x2f
} AREA_SUPERCOUNTER_PICKUP;

#ifdef __cplusplus
extern "C" {
#endif
    void Areas_ConfigureResidents(VARIPTR *buffer, VARIPTR *buffer_end);
    void SuperCounters_Reset(i32 area_index);
    extern i32 openlevels;
    extern i32 last_area;
#ifdef __cplusplus
}
#endif

typedef struct AREA_EXTRA_MODEL { // size 0x8
    i16 *model_list;              // 0x0
    i16 *extra_id;                // 0x4
} AREA_EXTRA_MODEL;

#ifdef __cplusplus
extern "C" {
#endif
    extern AREA_EXTRA_MODEL ExtraModelList[6];

    void Area_Configure(i32, i32, AREA_EXTRA_MODEL *, i16 *);
    extern i32 AreaMusic;
    extern i32 Area_FreePlayModelCount;
    extern i32 LevelLoadCount;
    extern i32 Area_MissionModelCount;
    extern i32 Area_StoryModelCount;
#ifdef __cplusplus
}
#endif

struct area_supercounter_s {              // size 0x1e8
    AREA_SUPERCOUNTER_PICKUP pickups[10]; // 0x000
    u16 pickup_count;                     // 0x1e0
    u16 collected_count;                  // 0x1e2
    u8 red;                               // 0x1e4
    u8 green;                             // 0x1e5
    u8 blue;                              // 0x1e6
    u8 processed_flags;                   // 0x1e7
};

#ifdef __cplusplus
extern "C" {
#endif
    void SuperCounters_FixUpGizmos(struct WORLDINFO_s *world);
    AREA_SUPERCOUNTER *SuperCounter_FindFromNameAndLevel(char *name, struct WORLDINFO_s *world, AREA_SUPERCOUNTER_PICKUP **pickup_out);
    void SuperCounters_ResetProcessed(struct WORLDINFO_s *world);
    struct area_supercounter_s *SuperCounters_FindPickup(struct WORLDINFO_s *arg0, void *arg1, struct nuvec_s *arg2, void *arg3);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
    // Access prefix only; the original allocation extent remains unknown.
    typedef struct area_globals_s {    // size 0x34
        i32 player_deaths;             // 0x00
        i32 vehicle_area;              // 0x04
        i32 red_brick_state;           // 0x08
        i32 area_phase;                // 0x0c
        i32 new_minikit_count;         // 0x10
        i32 progress_flags;            // 0x14
        i32 special_pickups_collected; // 0x18
        i32 challenge_minikits;        // 0x1c
        i32 challenge_minikits_shown;  // 0x20
        u32 arcade_player_kills[2];    // 0x24
        u32 arcade_ai_kills[2];        // 0x2c
    } AREA_GLOBALS;

    extern AREA_GLOBALS AreaGlobals;
    extern struct LEVELSAVE_s *Game_LevelSave;
    void DumpAreaData(i32 mode, i32 last_area);
    struct area_data_s *Areas_ConfigureList(char *, VARIPTR *, VARIPTR *, i32, i32 *);
    i32 SuperCounter_AnyCollected(AREA_SUPERCOUNTER *, struct WORLDINFO_s *);
    void SuperCounter_ActivateGizmoPickup(struct gizmo_s *, struct GIZMOPICKUP *);
    i8 Area_CharIDInCurrentList(i32 character_id);
    struct area_data_s *Areas_ConfigureList(char *path, union variptr_u *buffer, union variptr_u *buffer_end, i32 max_count,
                                            i32 *count_out);
    void AreasConfigDiagnostic(char *message, ...);
#ifdef __cplusplus
}
#endif
