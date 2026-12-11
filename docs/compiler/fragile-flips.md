# Fragile function flips during the cleanup

Some functions change code generation with the set of identifiers and files their unit sees, without any
change to their own source or types ([headers.md](../codebase/headers.md), [Layout comments instead of STATIC_ASSERT](../codebase/layout-comments.md#layout-comments-instead-of-static_assert)). They are not tuned
during the cleanup; each flip is logged here and they get one tuning pass once the headers are final.

| push | function | unit | before | after |
|---|---|---|---|---|
| port round 3 | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| stack 2 (stubs, port round 4, layout format) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.97 % |
| stack 2 | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.92 % | 94.77 % |
| literals at every use | BoulderSpawn | legogame/episodeIII.c | 83.28 % | exact |
| literals at every use | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.97 % | exact |
| layout asserts to comments | BoulderSpawn | legogame/episodeIII.c | exact | different |
| layout asserts to comments | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | different |
| duplicate types into headers | BoulderSpawn | legogame/episodeIII.c | different | exact |
| duplicate types into headers | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | different |
| conflicting unit types unified | BoulderSpawn | legogame/episodeIII.c | exact | different |
| conflicting unit types unified | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | different | exact |
| 27 more repeated types into headers | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | different |
| view types out of decomp.h | BoulderSpawn | legogame/episodeIII.c | exact | different |
| repeated unit types into headers (bf2074d8) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| layout asserts deleted | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % (newly fragile: two asserts fewer in the unit) |
| layout asserts deleted | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.96 % | exact |
| area and level flag names | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | different |
| character context names | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | different | exact |
| fold NUSPECIALHANDLE (641acdcb) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| fold NUSPECIALHANDLE (641acdcb) | BoltTypes_Configure | legoapi/bolts.cpp | 99.88 % | exact |
| legoapi data into its units | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| records out of legoapi_types.h | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| editor declarations into headers | BoltTypes_Configure | legoapi/bolts.cpp | 99.88 % | exact |
| editor declarations into headers | DebrisSetup2 | legoapi/parts.c | 99.95 % | exact |
| raw offsets to fields, pad and display list names (e0d401e3, ed99ef3e) | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| rendering types into d3dCore.h (a7157fd0) | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| gameapi declarations into headers | BoulderSpawn | legogame/episodeIII.c | different | exact |
| nu2api declarations into headers | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| nu2api declarations into headers | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| nu2api declarations into headers (2674d959) | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| flag names through carriers (93a2b335) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| editor pseudo ids and door flags (f87fb539) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.96 % | exact |
| frame stats struct (PcFrameStatsReset) | DebrisSetup2 | legoapi/parts.c | 99.95 % | exact |
| frame stats struct (PcFrameStatsReset) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| episodeIII.c narrowed (87894ba9) | BoulderSpawn | legogame/episodeIII.c | 83.28 % | exact |
| game.cpp narrowed | InitGameAfterConfig | legogame/game.cpp | 82.2397 % | 82.2372 % |
| nu3d_platform.cpp narrowed | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.06 % | 95.37 % |
| character config bitfields in PLAYERCHARACTERCONFIG | BoulderSpawn | legogame/episodeIII.c | exact | different |
| character config bitfields in PLAYERCHARACTERCONFIG | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.96 % | exact |
| one EXPLOSION record (the 0x34 view deleted) | BoulderSpawn | legogame/episodeIII.c | 83.28 % | exact |
| one EXPLOSION record (the 0x34 view deleted) | BoltTypes_Configure | legoapi/bolts.cpp | 99.88 % | exact |
| one EXPLOSION record (the 0x34 view deleted) | SubItemMenu | legogame/shop.c | 97.72 % | 98.31 % |
| one EXPLOSION record (the 0x34 view deleted) | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.37 % | 94.56 % |
| one MISSIONSYS record (0x30) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| one MISSIONSYS record (0x30) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| one MISSIONSYS record (0x30) | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| one MISSIONSYS record (0x30) | SubItemMenu | legogame/shop.c | 98.31 % | 97.72 % |
| one MISSIONSYS record (0x30) | NuRndrParticleGroup | nu2api/nu3d_pc_includes.cpp | 94.56 % | 95.37 % |
| one MISSIONSYS record (0x30) | InitGameAfterConfig | legogame/game.cpp | 82.2372 % | 82.2397 % |
| data-move declarations into headers | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.96 % | exact |
| PANEL_MOVEMENT/PANEL_SYSTEM in gizpanel.h | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 95.18 % |
| PANEL_MOVEMENT/PANEL_SYSTEM in gizpanel.h | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| PANEL_MOVEMENT/PANEL_SYSTEM in gizpanel.h | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.06 % | 95.37 % |
| PANEL_MOVEMENT/PANEL_SYSTEM in gizpanel.h | NuDeferredFilterGen::render | nu2api/nu3d_includes.cpp | 93.90 % | 93.89 % |
| PANEL_MOVEMENT/PANEL_SYSTEM in gizpanel.h | InitGameAfterConfig | legogame/game.cpp | 82.2372 % | 82.2397 % |
| BURN_SET in rtl.h | NuDeferredFilterGen::render | nu2api/nu3d_includes.cpp | 93.89 % | 93.90 % |
| BURN_SET in rtl.h | do_maya_mouse_camera | editor/edlevelall.cpp | 98.15 % | 98.11 % (newly fragile) |
| PC_HG_SHADOW types in nustencilshadows_PC.h | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.37 % | 95.92 % |
| EQUIVALENT_GROUP in world.h | BoltTypes_Configure | legoapi/bolts.cpp | 99.88 % | exact |
| EQUIVALENT_GROUP in world.h | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.92 % | 95.37 % |
| EQUIVALENT_GROUP in world.h | InitGameAfterConfig | legogame/game.cpp | 82.2397 % | 82.2372 % |
| pc marker renames, no code change | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| pc marker renames, no code change | DebrisSetup2 | legoapi/parts.c | 99.95 % | exact |
| one NUDISPLAYLIST record (0x44) | BoulderSpawn | legogame/episodeIII.c | 83.28 % | exact |
| one NUDISPLAYLIST record (0x44) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| one NUDISPLAYLIST record, after rebase onto e1a372f4 | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| one NUDISPLAYLIST record, after rebase onto e1a372f4 | SubItemMenu | legogame/shop.c | 97.72 % | 98.31 % |
| force records: one GIZFORCE, GIZFORCEGROUP, GIZFORCESYS | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| force records: one GIZFORCE, GIZFORCEGROUP, GIZFORCESYS | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| force records: one GIZFORCE, GIZFORCEGROUP, GIZFORCESYS | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.96 % | exact |
| episode records: one PODSPRINT, the unused copies go | InitGameAfterConfig | legogame/game.cpp | 82.2397 % | 82.2372 % |
| legoapi declarations into module headers (both passes, on 103b32b2) | DebrisSetup2 | legoapi/parts.c | 99.95 % | exact |
| dead type copies, AI hook typedefs, CUT_PLAYER_STATE in CUTINFO (on d5817b62) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| dead type copies, AI hook typedefs, CUT_PLAYER_STATE in CUTINFO (on d5817b62) | DrawSubItems | legogame/shop.c | 82.98 % | 82.95 % (newly fragile: no change to its unit's source) |
| dead type copies, AI hook typedefs, CUT_PLAYER_STATE in CUTINFO (on d5817b62) | do_maya_mouse_camera | editor/edlevelall.cpp | 98.11 % | 98.15 % |
| dead type copies, AI hook typedefs, CUT_PLAYER_STATE in CUTINFO (on d5817b62) | PC_SPECIAL_SHADOW_LIGHT::RenderSceneShadow | nu2api/nu3d_includes.cpp | 69.90 % | 71.14 % (newly fragile: no change to the function) |
| nu2api declarations into module headers | BoulderSpawn | legogame/episodeIII.c | 83.28 % | exact |
| view types onto their records (gizmo bolt hooks, MINIANIMPACKET, menu pads, customiser; stream A on f878f821) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| view types onto their records (gizmo bolt hooks, MINIANIMPACKET, menu pads, customiser; stream A on f878f821) | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.92 % | 95.37 % |
| writable char arrays inlined as literals (stream C) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| writable char arrays inlined as literals (stream C) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.97 % |
| nufpar wide word buffer, typed WORLDINFO.guidelines (stream B) | BoulderSpawn | legogame/episodeIII.c | exact | different |
| status rumble pair and Factory B net packet (stream C) | BoulderSpawn | legogame/episodeIII.c | different | exact |
| typed VARIPTR members, prim vertex copies merged into NULGTVERTEX (stream B) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 95.18 % |
| grapple union records and the player coin packet (stream C) | BoulderSpawn | legogame/episodeIII.c | exact | different |
| teleport and panel bit names (stream C) | BoulderSpawn | legogame/episodeIII.c | different | exact |
| teleport and panel bit names (stream C) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | different |
| allocator sizes, animation magics, gameapi header declarations (stream B, dc4618c5) | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| allocator sizes, animation magics, gameapi header declarations (stream B, dc4618c5) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | different | exact |
| WORLDINFO gizmo_sys, display clip objects, visibility and scene fields typed (stream B) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | different |
| GIZMO object union, NUVEC4 xyz casts, LEVFLAG union (stream C) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| GIZMO object union, NUVEC4 xyz casts, LEVFLAG union (stream C) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 95.18 % |
| quick run: unused CAMERA_*/KEEP_SCREEN/PLAYER_RESET views out of nuvec.h (32635fafa; bisected, no source change in parts.c matters) | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| nu2api cleanup batch (unit macros as functions, views merged, accessors named) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| nu2api cleanup batch (unit macros as functions, views merged, accessors named) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| legogame cross-unit declarations from the owners' headers, legoapi headers standalone | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 90.96 % | exact |
| legogame views (customise.c records, hub.cpp pad readers, PODRACE_RESOURCE countdown) | BoulderSpawn | legogame/episodeIII.c | 83.28 % | exact |
| quick run 2: gameobject views into the records (a938eef5d; game_obj.h, apiobject.h, world.h; episodeIII.c unchanged; 64 id shifts and five source variants tried in the refix, none exact) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| tuning pass: eject side in a local (BlockadeRunnerDEjectCreature) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | 95.18 % | exact |
| tuning pass, state on d2c1505a6: BoulderSpawn and DebrisSetup2 exact on a clean build of 429b623e0, nothing to tune | BoulderSpawn, DebrisSetup2 | legogame/episodeIII.c, legoapi/parts.c | exact | exact |
| tuning pass, not back: main's matching.json said 99.88 %, a clean `make -B` of unchanged 429b623e0 gave 96.99 %, later rebuilds of the same source and headers 91.07 % (codegen also depends on something outside the tree); tried declaration order, late zero of the reading flag, if-wrap and else-chain instead of continue, BT_* assignment order, struct assignment for the default copy, bool flag, world local, permute2 1180 candidates (best 99.885 % in its reduced unit) | BoltTypes_Configure | legoapi/bolts.cpp | 99.88 % | 91.07 % |
| tuning pass, not back (never exact): permute2 best 98.33 %, no exact candidate | SubItemMenu | legogame/shop.c | 97.72 % | 97.72 % |
| tuning pass, not back (never exact): permute2 best 99.90 %, no exact candidate | do_maya_mouse_camera | editor/edlevelall.cpp | 98.15 % | 98.15 % |
| tuning pass, not tried (never exact, out of time): NuRndrParticleGroup 95.37 %, InitGameAfterConfig 82.24 %, DrawSubItems 82.98 %, NuDeferredFilterGen::render 93.89 %, PC_SPECIAL_SHADOW_LIGHT::RenderSceneShadow 69.90 % | (several) | | | unchanged |
| match.py comparison cache (no source change): the 96.99 % and 91.07 % above were stale comparison objects, not codegen; a `--function` run rewrote build/objdiff/*.base.obj without storing the cache, and later runs scored those objects again. The compiler is deterministic (ten rebuilds, parallel rebuilds, other source paths and environments: identical code). Fuzzy-only rows above may carry the same error; exact/different rows do not (they compare bytes) | BoltTypes_Configure | legoapi/bolts.cpp | 91.07 % | 99.88 % |
| PC_DEVICE_BACKEND::GetAspectMode inline in d3dCore.h (menu.cpp's emitted copy) | NuRndrParticleGroup | nu2api/nu3d_platform.cpp | 95.37 % | 94.77 % |
| ShadowLightWarp static in lighting_unit.cpp (its extern left nu3d_includes.h) | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| FadeSystem's empty destructor (legoapi_types.h) | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88 % |
| GAMESAVE.level_save as LEVELSAVE_s[366] (bd723620, game.h includes save_values.h) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| impl/engine nu2api functions (fog setup, PC input and keyboard helpers; no change to episodeIII.c or its headers) | BoulderSpawn | legogame/episodeIII.c | exact | different |
| call prototypes for legoapi and legogame (episodeIV.c includes audio.h) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 95.18 % |
| call prototypes for legoapi and legogame | DebrisSetup2 | legoapi/parts.c | exact | 99.95 % |
| call prototypes for legoapi and legogame | BoltTypes_Configure | legoapi/bolts.cpp | 99.88 % | exact |
| match/nu2api rebased onto main 836c77eb7 (prototype headers) | BoulderSpawn | legogame/episodeIII.c | exact | 83.28 % |
| decoder, turret, hub, glass and terrain batch (PR #9) | BlockadeRunnerDEjectCreature | legogame/episodeIV.c | exact | 90.96 % |
| PR #9 merged with restored translation units (5b0d0aca); private typed DebrisGlassCopyMaterial removes its unused public declaration; only the independent UpdateStatusScreen/LEVEL_STATUS constant loads exchange order | FixUpLevels | legogame/levels.cpp | exact | 99.99197 % |
| PR #9 merged with main df23fc373; episodeIV.cpp unchanged from both parents | BlockadeRunnerDEjectCreature | legogame/episodeIV.cpp | exact | 90.96491 % |
| PR #9 merged with main eae463551; no function-source tuning | BlockadeRunnerDEjectCreature | legogame/episodeIV.cpp | 90.96491 % | exact |
| globals made static as in the Android source (about 220, removed header declarations) | BoulderSpawn | legogame/episodeIII.cpp | exact | 83.28 % |
| NUVERTEXDESCRIPTOR struct in numtl.h (plain struct; the typedef form also flips FixUpLevels) | BlockadeRunnerDEjectCreature | legogame/episodeIV.cpp | exact | 95.18 % |
| CUT_PLAYER_STATE without its unused u8 unknown_0d[3] tail (legoapi_types.h; no /GS cookie in CutScene_Configure) | BoulderSpawn | legogame/episodeIII.cpp | 83.28 % | exact |
| NuTextureLoadOrderPC and NuTextureLoadCountPC file static in nu3d_includes.cpp (externs left nu3d_includes.h) | FixUpLevels | legogame/levels.cpp | 99.99 % | exact |
| STATUSPACKET_LSW_s.flags as a union with its top byte (legoapi_types.h) | SubItemMenu | legogame/shop.cpp | 98.31 % | 97.72 % |
| STATUSPACKET_LSW_s.flags as a union with its top byte (legoapi_types.h) | do_maya_mouse_camera | gameapi/edtoolsall.cpp | 98.15 % | 98.11 % |
| STATUSPACKET_LSW_s.flags as a union with its top byte (legoapi_types.h) | NuRndrParticleGroup | nu2api/nu3d_pc_includes.cpp | 94.56 % | 95.37 % |
| LevInstAnim plain globals: ClearLevData byte count written `12 * sizeof(NUINSTANIM *)` instead of `0x30` | FixUpLevels | legogame/levels.cpp | exact | 99.99 % |
| LevInstAnim plain globals (union removed) | BoulderSpawn | legogame/episodeIII.cpp | exact | different; exact again with the plain `LevInstAnim[index]` form |
| `creature` bitfield view of GAMEOBJECT.flags_1f8 (apiobject.h; union and struct added) | BoulderSpawn, BlockadeRunnerDEjectCreature, FixUpLevels | legogame/episodeIII.cpp, episodeIV.cpp, levels.cpp | exact | the first two different with the view alone, FixUpLevels different with the duplicate `flags_1fc_low` byte view removed as well; all three exact with that view and the unused `flags_1fc_bits_14_31` member removed (members count like declarations) |
| scene resource/visibility fields and file API capacity declaration (episodeIV.cpp unchanged; prior scene/visibility and file API declarations restore exact code) | BlockadeRunnerDEjectCreature | legogame/episodeIV.cpp | exact | 95.18 % |
| unused capacity argument in NuFileExtConvert's declaration (levels.cpp unchanged; restoring only the prior declaration restores exact code) | FixUpLevels | legogame/levels.cpp | exact | 99.992 % (newly fragile) |
| visibility result in the owning scene header (function source unchanged) | DisplaySceneRndrSpecials | nu2api/nu3d_includes.cpp | 95.11 % | 88.28 % |
| scene resource and visibility fields (NetStats.cpp unchanged) | NetStats::Draw | gamelib/net/NetStats.cpp | 99.97 % | 99.94 % |
| shadow segment clipping arithmetic and private argument order (RenderSceneShadow body unchanged) | PC_SPECIAL_SHADOW_LIGHT::RenderSceneShadow | nu2api/nu3d_includes.cpp | 70.36061 % | 70.002556 % |
| scene resource/visibility and file API headers on df23fc373 (game.cpp unchanged) | InitGameAfterConfig | legogame/game.cpp | 85.457695 % | 85.46026 % |
| PR #14 merged with main eae463551; no function-source tuning | BlockadeRunnerDEjectCreature | legogame/episodeIV.cpp | 95.17544 % | exact |
| PR #14 merged with 4021a0d90; bolts.cpp unchanged from main; isolated two-argument NuFileExtConvert control restores exact, three-argument control reproduces the build | BoltTypes_Configure | legoapi/bolts.cpp | exact | 99.88461 % |
| PR #14 merged with 4021a0d90; gameliball.cpp unchanged from main; file-API declaration control has no effect | DebrisSetup2 | gameapi/gameliball.cpp | exact | 99.9529 % |
| recover the two native V2SessionManager accessors in gamelib_util_types.h; bolts.cpp unchanged; corrected three-argument file API retained | BoltTypes_Configure | legoapi/bolts.cpp | 99.88461 % | exact |
| recover the two native V2SessionManager accessors in gamelib_util_types.h; game.cpp unchanged; relocated function bytes differ | InitGameAfterConfig | legogame/game.cpp | 85.457695 % | 85.42051 % |
| PR #14 merged with df37aee7e, compared with a fresh build of main; existing scene/file/session header changes retained | FixUpLevels | legogame/levels.cpp | exact | 99.99197 % |
| PR #14 merged with df37aee7e, compared with a fresh build of main; episodeIII.cpp unchanged from main | BoulderSpawn | legogame/episodeIII.cpp | exact | 83.276924 % |
| PR #14 merged with df37aee7e, compared with a fresh build of main; gameliball.cpp unchanged from main | DebrisSetup2 | gameapi/gameliball.cpp | exact | 99.9529 % |
| PR #14 merged with df37aee7e, compared with a fresh build of main; shader owner declarations replace prefix views, particle function unchanged | NuRndrParticleGroup | nu2api/nu3d_pc_includes.cpp | 95.367874 % | 94.559586 % |
| recover the native depth-state helper copy at 0x005f8810; particle function unchanged | NuRndrParticleGroup | nu2api/nu3d_pc_includes.cpp | 94.559586 % | 94.77202 % |
| PC_DEVICE_BACKEND::GetDevice and GetFactory inline accessors in d3dCore.h (FmvStart reads them; +2 copies); levels.cpp unchanged | FixUpLevels | legogame/levels.cpp | exact | different (2 spots) |
| FadeSystem::GetPendingType (and GetFade) in legoapi_types.h tried and dropped: one method flips FixUpLevels, two flip BoulderSpawn; GetFade at camera.cpp also flips an x87 operand in UpdatePlayerCameraOcclusion | FixUpLevels, BoulderSpawn | legogame/levels.cpp, episodeIII.cpp | exact | not landed |
| ShaderCompilerDictionary GetForceMode/GetProfile made inline in CRC16.h (wrappers call them) | FixUpLevels | legogame/levels.cpp | different | exact |
| TPool<T,N>::Allocate (first free entry, early return) in gamelib_util_types.h; the NETMESSAGE(u32) constructor uses it (Bolt_HitGameObject and the constructor copy exact); levels.cpp unchanged | FixUpLevels | legogame/levels.cpp | exact | different |
| TPool<T,N>::Begin and End inline (the pool loops use them; MessageData::PoolEnd was the End copy) | FixUpLevels | legogame/levels.cpp | different | exact |
