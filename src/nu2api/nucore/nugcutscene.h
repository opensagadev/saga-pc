#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/cutscenes/gcutscn.h"
#include "nu2api/numath/numtx.h"

struct NUANIM_TIME2;
struct NUHGOBJ_EVAL;
struct cut_load_locator_instance_s;
struct nuhspecial_s;

typedef struct instnugcutscene_s {      // size 0xf8
    struct instnugcutscene_s *next;     // 0x00
    struct instnugcutscene_s *previous; // 0x04
    char name[16];                      // 0x08
    NUMTX matrix;                       // 0x18
    CUT_SCENE_LOAD *scene;              // 0x58
    CUT_SCENE_LOAD *saved_scene;        // 0x5c
    NUVEC center;                       // 0x60
    NUVEC bounds_min;                   // 0x6c
    NUVEC bounds_max;                   // 0x78
    f32 radius_squared;                 // 0x84

    i32 advancing : 1;            // 0x88:0 cleared by Start; the first update after it sets it, the frame advances from the next
    i32 playing : 1;              // 0x88:1 set by Start, cleared by End
    i32 paused : 1;               // 0x88:2 the cut script's pause command: the frame does not advance
    i32 loop : 1;                 // 0x88:3 CUTINFO_LOOPING: Start again at the end
    i32 ping_pong : 1;            // 0x88:4 the rate turns round at either end
    i32 hold_first_frame : 1;     // 0x88:5 played backwards, it stops on the first frame
    i32 auto_start : 1;           // 0x88:6 the update starts it while it is not playing
    i32 own_matrix : 1;           // 0x88:7 set by every SetTranslation/Rotate call: draw and clip with the instance matrix
    i32 clip_bounds : 1;          // 0x88:8 ClipTest tests the scene bounds
    i32 clip_radius : 1;          // 0x88:9 ClipTest tests the camera distance
    i32 visible : 1;              // 0x88:10 ClipTest's result
    i32 suspended : 1;            // 0x88:11 the update leaves it alone
    i32 ended : 1;                // 0x88:12 set by End, cleared by Start and Reset
    i32 repeat_count : 5;         // 0x88:13
    i32 reversed : 1;             // 0x88:18 the frames are evaluated from the end
    i32 synchro : 8;              // 0x88:19
    i32 next_stream_ready : 1;    // 0x88:27 a streamed scene's next part is loaded; without it the last frame is held
    i32 active_stream_buffer : 1; // 0x88:28
    i32 streamed : 1;             // 0x88:29 set at creation for a streamed scene: the update queues its loading
    i32 skipping : 1;             // 0x88:30 a frame of the skip countdown, played as paused
    i32 skip_frames : 4;          // 0x8c:0
    i32 skippable : 1;            // 0x8c:4 skip ends it (or skips the stream); otherwise the quit prompt
    i32 sfx_fixup : 1;            // 0x8c:5 NuCutSceneSFXFixUp runs while the camera is inside the bounds
    i32 hold_last_frame : 1;      // 0x8c:6 at the end it holds the last frame (ended) instead of ending
    i32 stream_loading : 1;       // 0x8c:7 its next stream part is loading
    i32 disable_loading : 1;      // 0x8c:8
    i32 lock_player : 1;          // 0x8c:9 sets CutSceneLockPlayer while it plays
    i32 stream_skip : 1;          // 0x8c:10 skipping a streamed scene: CutSceneStreamSkip runs
    i32 release_sound : 1;        // 0x8c:11
    i32 camera_changed : 1;       // 0x8c:12 the camera state animation switched camera this update

    f32 current_frame;                                           // 0x90
    f32 render_frame;                                            // 0x94
    f32 rate;                                                    // 0x98
    CUT_LOAD_CAMERA_INSTANCE *camera_instance;                   // 0x9c
    CUT_LOAD_RIGID_INSTANCE_SYSTEM *rigid_instance;              // 0xa0
    CUT_LOAD_CHARACTER_INSTANCE_SYSTEM *character_instance;      // 0xa4
    struct cut_load_locator_instance_system_s *locator_instance; // 0xa8
    CUT_LOAD_TRIGGER_INSTANCE *trigger_instance;                 // 0xac
    struct instnugcutscene_s *chained_instance;                  // 0xb0
    void (*end_callback)(struct instnugcutscene_s *);            // 0xb4
    u32 unknown_b8;                                              // 0xb8

    union { // size 0x8

        struct {                   // size 0x8
            void *stream_buffer_0; // 0xbc
            void *stream_buffer_1; // 0xc0
        };

        void *stream_buffers[2];
    }; // 0xbc

    struct NUGSCN_s *scene_owner;                     // 0xc4
    CUT_LOAD_TRIGGER_OWNER *extra_scene_owner;        // 0xc8
    char *sound_name;                                 // 0xcc
    char *sound_name_right;                           // 0xd0
    i16 sound_pitch;                                  // 0xd4
    i16 sound_flags;                                  // 0xd6
    u16 skip_countdown;                               // 0xd8
    i16 sound_stream_right;                           // 0xda
    i16 unknown_dc;                                   // 0xdc
    char sound_stream;                                // 0xde
    u8 stream_index;                                  // 0xdf
    f32 accumulated_duration;                         // 0xe0
    f32 elapsed;                                      // 0xe4
    f32 alpha;                                        // 0xe8
    volatile VARIPTR load_buffer;                     // 0xec
    u32 allocation_size;                              // 0xf0
    struct instnugcutscene_s *queued_stream_instance; // 0xf4
} INSTNUGCUTSCENE;

/* A cut scene the defragmenter tracks (instNuGCutSceneAddCleanUpItem). */
typedef struct cut_cleanup_entry_s { // size 0x10
    void *handle;                    // 0x0
    CUT_SCENE_LOAD *scene;           // 0x4
    f32 accumulated_duration;        // 0x8
    u8 flags;                        // 0xc
    u8 unknown_0d[3];                // 0xd
} CUT_CLEANUP_ENTRY;

#ifdef __cplusplus
extern "C" {
#endif
    extern void (*UpdateLocatorVfxFn)(i32, NUMTX *);
    extern CUT_CLEANUP_ENTRY *DefragCutSceneListBase;
    extern INSTNUGCUTSCENE *(*DefragGetInstFn)(void *);
    extern INSTNUGCUTSCENE *(*DefragCreateInstFn)(void *, CUT_SCENE_LOAD *, VARIPTR *);
    extern i32 (*TriggerLocatorVfxFn)(i32, NUMTX *);
    extern void (*NuCutSceneCharacterRender)(INSTNUGCUTSCENE *, void *, void *, void *, f32, i32);
    extern void (*NuCutSceneRigidPostRender)(void *, struct nuhspecial_s *, NUMTX *);
    void NuSetCutSceneResetCharactersFn(void (*)(INSTNUGCUTSCENE *));
    extern i32 (*LookupLocatorVfxFn)(char *);
    extern i32 (*NuCutSceneRequestSFX)(char *);
    void instNuGCutSceneSetMtx(INSTNUGCUTSCENE *inst, NUMTX *mtx);

    extern void (*NuCutSceneDestroyCharacters)(void *);
    extern void (*NuCutSceneCharacterDestroyData)(void *, void *);
    extern void (*NuCutSceneCharacterEval)(INSTNUGCUTSCENE *, void *, void *, void *, f32);
    extern void (*NuCutSceneCharacterRelease)(void *, void *);
    extern void (*ReleaseLocatorVfxFn)(i32);
    void NuGCutSceneDestroy(void *);
    extern void (*NuCutSceneCharacterProcess)(INSTNUGCUTSCENE *, void *, void *, void *, f32, i32);
    extern void (*NuCutSceneSFXFixUp)(INSTNUGCUTSCENE *);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
    extern struct NUHGOBJ_EVAL *(*NuCutSceneGetHGObj)(INSTNUGCUTSCENE *, i32);
    extern void (*NuCutSceneSFXUpdate)(CUT_LOAD_LOCATOR_SYSTEM *, struct cut_load_locator_instance_s *, CUT_LOAD_LOCATOR *, f32, NUMTX *,
                                       i32);
    void NuGCutSceneSysInit(CUT_LOCATOR_FUNCTION_ENTRY *);
    void NuSetCutSceneCharacterRenderFn(CUT_DRAW_RENDER_CALLBACK);
    void NuSetCutSceneCharacterEvalFn(CUT_DRAW_EVAL_CALLBACK);
    void NuSetCutSceneFindCharactersFn(void (*)(CUT_SCENE_LOAD *));
    void NuSetCutSceneCharacterCreateDataFn(void (*)(CUT_LOAD_CHARACTER *, CUT_LOAD_CHARACTER_INSTANCE *, VARIPTR *));
    void NuSetCutSceneRigidPostRenderFn(CUT_DRAW_RIGID_CALLBACK);
    i32 FindMtlInHGObj(struct NUHGOBJ_EVAL *, i32);
    extern void (*NuCutSceneFindCharacters)(CUT_SCENE_LOAD *);
    extern void (*NuCutSceneCharacterCreateData)(CUT_LOAD_CHARACTER *, CUT_LOAD_CHARACTER_INSTANCE *, VARIPTR *);
    extern void (*NuCutSceneRigidCollisionCheck)(struct cut_load_rigid_s *, NUMTX *);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
    i32 NuGCutLocatorIsVisble_3(struct cut_load_locator_s *, f32, f32 *, f32 *);
    i32 NuGCutLocatorIsVisble(struct cut_load_locator_s *, f32, struct NUANIM_TIME2 *, f32 *, f32 *);
    f32 *NuGCutLocatorCalcMtx(struct cut_load_locator_s *, f32, NUMTX *, struct NUANIM_TIME2 *);
    void NuGCutCharAnimProcess(struct cut_load_character_s *, f32, NUMTX *, i32 *, u32 *, f32 *, f32 *, f32 *, i32 *);
#ifdef __cplusplus
}
#endif
