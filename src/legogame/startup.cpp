#include <new>
#include "gameapi/apitext.h"
#include "gameapi/edtools/edgra.h"
#include "gameapi/gui/apimenu.h"
#include "gameframework/saveload.h"
#include "gamelib/util/Refpack.h"
#include "gamelib/util/Utilities.h"
#include "globals.h"
#include "legoapi/ai/game/creature.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/characters.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/config/cheat.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/core/startup/text.h"
#include "legoapi/cutscenes/cutscenes.h"
#include "legoapi/gizmo/base/gizactions.h"
#include "legoapi/gizmo/base/gizmessage.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/gizmos/object/gizobstacles.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/items/objects/things.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/lib/hub.h"
#include "legoapi/lib/text.h"
#include "legoapi/menus/core/gamehint.h"
#include "legoapi/menus/core/panel.h"
#include "legoapi/menus/core/text.h"
#include "legoapi/menus/screens/gamemenuall.h"
#include "legoapi/menus/screens/menu.h"
#include "legoapi/menus/screens/shop.h"
#include "legoapi/menus/screens/movies.h"
#include "legoapi/misc/buffers.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/core/screen.h"
#include "legoapi/render/light/fade.h"
#include "legoapi/world/area.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/episode.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legogame/game.h"
#include "legogame/pcbatman.h"
#include "legogame/startup.h"
#include "nu2api/PCInput.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nuprimcs.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nu3d/nuqfnt.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nu3d/nutex.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/NuMotionAccumFilter.h"
#include "nu2api/nucore/bgproc.h"
#include "nu2api/nucore/nuapi.h"
#include "nu2api/nucore/nuhgobj.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numusic/sfx.h"
#include "nu2api/nuonline_gen.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nustencilshadows_PC.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"
#include "gameapi/ai/aisys/gameaiscript.h"
#include "legoapi/actions/character/legoapi_tag.h"
#include "legoapi/actions/movement/carrying.h"
#include "legoapi/ai/game/lsw_hub_ai.h"
#include "legoapi/items/collect/bolt.h"
#include "legoapi/items/objects/game_obj.h"
#include "legoapi/items/objects/grabber.h"
#include "legoapi/misc/legoapi_status.h"
#include "legoapi/world/levels/episodeII.h"
#include "legoapi/world/levels/episodeV.h"
#include "legogame/batman_gameai.h"
#include "legoapi/world/levels/episodeIII.h"
#include "legoapi/world/levels/episodeVI.h"
#include "legoapi/items/collect/minikits.h"
#include "legogame/gamestatus.h"
#include "nu2api/nucore/nucore_includes.h"
#include "legoapi/world/areas.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void fun_004c9a30(void) {
}

extern "C" char *lsw_memcard_objname;
extern "C" void Alt_registerStatusScreen(void);

extern "C" {

    void LoadPermLoadFonts(void);
    void LoadPermLoadSaveIconScene(void);
    void RegisterHelpers(void);

    extern "C" {

        typedef struct nuprimvertex_s { // size 0x18
            f32 x;                      // 0x00
            f32 y;                      // 0x04
            f32 z;                      // 0x08
            u32 colour;                 // 0x0c
            f32 u;                      // 0x10
            f32 v;                      // 0x14
        } NUPRIMVERTEX;
    }

    extern "C" {

        static void NuPrim2DSetColor(i32 colour) {
            i32 converted;
            if (NuPrimNeedsOverbrightening != 0) {
                converted = ((colour & 0xff) << 16) + ((colour >> 16) & 0xff) + (colour & 0xff00) + (colour & 0xff000000);
            } else {
                converted = ((colour & 0xfe) << 15) + ((colour >> 1) & 0x7f00) + ((colour >> 17) & 0x7f) + (colour & 0xff000000);
            }
            ((NUPRIMVERTEX *)NuPrimStreamBufferPointer->void_ptr)->colour = converted;
        }

        static void NuPrim2DSetUV(f32 u, f32 v) {
            NUPRIMVERTEX *vertex = (NUPRIMVERTEX *)NuPrimStreamBufferPointer->void_ptr;
            vertex->u = u;
            vertex->v = v;
        }

        /* The release headers' coordinate system stack push and pop; this unit keeps its own copies. */
        static void StartupPushCoordinateSystem(i32 system) {
            ++NuPrimCSPos;
            NuPrimSetCoordinateSystem(system);
        }

        static void StartupPopCoordinateSystem(void) {
            --NuPrimCSPos;
            NuPrimSetCoordinateSystem(NuPrimCoordSystemStack[NuPrimCSPos]);
        }

        static void LoadPermBuildLegalTextureName(char *name) {
            i32 pal = NuRegionGet() != 2;
            NuStrCpy(name, "legal");
            if (!pal && (Text_Language == NULANGUAGE_ENGLISH || Text_Language == NULANGUAGE_US_ENGLISH)) {
                NuStrCat(name, "_us");
            } else if (!pal && Text_Language == NULANGUAGE_FRENCH) {
                NuStrCat(name, "_usfrench");
            } else if (!pal && Text_Language == NULANGUAGE_SPANISH) {
                NuStrCat(name, "_usspanish");
            } else {
                NuStrCat(name, "_");
                NuStrCat(name, Text_GetLanguagePath(Text_Language));
            }
            if (Text_Language == NULANGUAGE_JAPANESE) {
                TextScaleX = 2.2f;
                TextScaleY = 2.2f;
            }
        }

        static i32 legal_tid = 0;
        static i32 loadlegal_done = 0;

        void LoadPermLoadLegalTexture(void) {
            VARIPTR texture_base;
            VARIPTR texture_end;
            char path[128];
            char name[64];
            if (legal_tid != 0 || loadlegal_done != 0) {
                return;
            }
            texture_end = superbuffer_end;
            texture_base.addr = texture_end.addr - 0x400000;
            Text_Language = NuLanguageGet();
            if (StartupGameFlag1 != 0) {
                NuStrCpy(path, "stuff\\legal\\");
                LoadPermBuildLegalTextureName(name);
                NuStrCat(path, name);
            } else {
                NuStrCpy(path, "stuff\\legal\\");
                NuStrCat(path, "pc\\pc_");
                NuStrCat(path, "legal");
                if (PAL != 0 || (Text_Language != NULANGUAGE_ENGLISH && Text_Language != NULANGUAGE_US_ENGLISH)) {
                    NuStrCat(path, "_");
                    NuStrCat(path, Text_GetLanguagePath(Text_Language));
                }
            }
            NuStrCat(path, ".dds");
            legal_tid = NuTexRead(path, &texture_base, texture_end);
            loadlegal_done = 1;
        }

        static i32 LoadPermCreateLegalMtl(NUMTL **output, i32 texture_id) {
            NUMTL *material;
            if (*output != NULL) {
                return 1;
            }
            material = NuMtlCreate(1);
            if (material == NULL) {
                return 0;
            }
            material->diffuse_r = 1.0f;
            material->diffuse_g = 1.0f;
            material->diffuse_b = 1.0f;
            material->opacity = 1.0f;
            material->shader.flags = 0x1000;
            material->attribs.word = (material->attribs.word & 0xffffefe2u) | 0xe022;
            material->texture_id = (i16)texture_id;
            NuMtlUpdate(material);
            *output = material;
            return 1;
        }

        static NUMTL *legal_mtl = 0;

        void LoadPermDestroyLegalMtl(void) {
            if (legal_mtl != NULL) {
                NuMtlDestroy(legal_mtl);
                legal_mtl = NULL;
            }
        }

        void fun_004c9da0() {
        }

        void LoadPermLoadFonts(void) {
            if (StartupGameFlag0 != 0) {
                Text_LoadFont("stuff\\text\\pc_font", &permbuffer_ptr, &permbuffer_end);
            } else if (StartupGameFlag1 != 0) {
                if (Text_Language == NULANGUAGE_JAPANESE) {
                    Text_LoadFont("stuff\\text\\starwars_font_j", &permbuffer_ptr, &permbuffer_end);
                } else {
                    Text_LoadFont("stuff\\text\\starwars_font", &permbuffer_ptr, &permbuffer_end);
                }
            } else {
                Text_LoadFont("stuff\\text\\batman_font", &permbuffer_ptr, &permbuffer_end);
            }
        }

        /* LSW draws the save icon from pc_bits' "mem_card" special. */
        void LoadPermLoadSaveIconScene(void) {
            if (StartupGameFlag1 != 0) {
                ObjTab[0].name = lsw_memcard_objname;
                save_icon_scene = NuGScnRead(&permbuffer_ptr, permbuffer_end, "stuff\\pc_bits.gsc");
            } else {
                save_icon_scene = NuGScnRead(&permbuffer_ptr, permbuffer_end, "stuff\\save_icon.gsc");
            }
        }

        void LoadPermProgressDraw(f32, f32, f32 fade) {
            NuRndrRect2di(0, 0, 0x2800, 0xe20, ((i32)(fade * 100.0) << 24) | 0xffffff, FadeMtl);
        }

        f32 LoadPermFadeAlpha(f32 t, f32 duration) {
            f32 end;
            f32 total;

            if (t > 0.0f && t < duration + 0.3f + 0.3f + 0.2f) {
                if (t < 0.3f) {
                    return t / 0.3f;
                }
                end = duration + 0.3f;
                if (t < end) {
                    return 1.0f;
                }
                total = end + 0.3f;
                if (t < total) {
                    return 1.0f - (t - end) / (total - end);
                }
            }
            return 0.0f;
        }

        void memorymanager_s::Init(VARIPTR *buffer, VARIPTR *end, u32 bytes) {
            buffer->addr = (buffer->addr + 15) & ~15;
            buffer_start = buffer->addr;
            buffer->addr += bytes;
            buffer_end = buffer->addr;
            start_anchor = &buffer_start;
            end_anchor = &buffer_end;
            allocated_bytes = 0;
            size = *end_anchor - *start_anchor;
            last_end = 0;
            ClearFreeLists();
        }

        /* Special the save icon is drawn from (LoadPermLoadSaveIconScene). */
        volatile i32 PermDataLoaded = 1;
        volatile i32 LoadPerm_LanguageSelect = 0;
        volatile i32 LoadPerm_StringsLoaded = 0;

        void LoadPermData(void *process) {
            PC_CONTROL_CONFIG control_config;
            char blocked_keys[4];

            LoadPermLoadFonts();
            while (LoadPerm_LanguageSelect != 3) {
            }

            Text_InitStringTable(0x70d, &permbuffer_ptr, &permbuffer_end);

            if (StartupGameFlag1 == 0 && StartupGameFlag0 == 0) {
                Text_InitTable(Text_TableMenu, 0, 0x31f);
                Text_InitTable(Text_TableGame, 0x320, 0x70c);
            } else {
                Text_InitTable(Text_TableMain, 0, 0x70c);
            }

            Text_LoadStrings(&permbuffer_ptr, &permbuffer_end);
            Text_InitDefaultStrings();
            LoadPerm_StringsLoaded = 1;

            if (process != NULL) {
                LoadPermLoadLegalTexture();
            }

            NuStringFilterLoad("stuff\\text\\badwords.txt", &permbuffer_ptr, permbuffer_end);
            MusicInfo = ConfigureMusic("audio\\music.txt", &permbuffer_ptr, &permbuffer_end);
            SfxSetFileTable((SFX_FILE_INFO *)MusicInfo);
            InitSfx(&permbuffer_ptr, permbuffer_end, "Audio\\Audio.cfg");
            InitStillRender(&permbuffer_ptr, permbuffer_end);

            OldLevelHackData = GameBufferAlloc(&permbuffer_ptr, &permbuffer_end, 0x80);
            LevelHackData = GameBufferAlloc(&permbuffer_ptr, &permbuffer_end, 0x80);
            LevelHackDataSize = 0;

            LevelProgress_ReserveBufferSpace(&permbuffer_ptr, permbuffer_end);
            FadeSys.Init();
            FadeSys.AddFade(&fade);
            FadeSys.AddFade(&fadeWipe);
            FadeSys.AddFade(&fadeStillWipe);
            FadeSys.AddFade(&fadeStill);
            pFadeInfo = &FadeSys;
            LevelObjects_InitForGame(ObjTab, &permbuffer_ptr, &permbuffer_end, 0x2ee, 0x1f40);
            LevelSplines_InitForGame(LevelSplinesTable);
            LoadPermLoadSaveIconScene();

            theMemoryManager.Init(&permbuffer_ptr, &permbuffer_end, 0x200);

            CreateThingManager();

            if (StartupGameFlag0 != 0) {
                RegisterDefaultGizmoTypes(&permbuffer_ptr, &permbuffer_end);
                GameAnimSys_AllocateLevelProgressData(&permbuffer_ptr, &permbuffer_end, 0x280, 0xc);
                Alt_registerStatusScreen();
                Alt_registerStatusScreenExtra();
            } else if (StartupGameFlag1 != 0) {
                RegisterLswGizmoTypes(&permbuffer_ptr, &permbuffer_end);
                GameAnimSys_AllocateLevelProgressData(&permbuffer_ptr, &permbuffer_end, 0x280, 0xc);
                LSW_registerStatusScreen();
                initGameHintSys_LSW();
                CutScene_StartFn = CutScene_StartFn_LSW;
                CutScene_PreUpdateFn = CutScene_PreUpdateFn_LSW;
                CutScene_PostUpdateFn = CutScene_PostUpdateFn_LSW;
                CutScene_StoppedFn = CutScene_StoppedFn_LSW;
                CutScene_ReplaceCharacterModelFn = CutScene_ReplaceCharacterModelFn_LSW;
                InitBolt_AddMomentumType = InitBolt_AddMomentumType_LSW;
                Bolt_HitPlatFn = Bolt_HitPlatFn_LSW;
                Bolt_HitCustomFn = Bolt_HitCustomFn_LSW;
                GameBlowUpBlownUpFn = GameBlowUpBlownUpFn_LSW;
                GizObstacle_SetDefaultSFXFn = GizObstacle_SetDefaultSFXFn_LSW;
            } else {
                RegisterAlternateGizmoTypes(&permbuffer_ptr, &permbuffer_end);
                GameAnimSys_AllocateLevelProgressData(&permbuffer_ptr, &permbuffer_end, 0x280, 0xc);
                Alt_registerStatusScreen();
                Alt_registerStatusScreenExtra();
            }

            Movies_ConfigureList("movies\\movies.txt", &permbuffer_ptr, &permbuffer_end);
            SetProceduralAnimationFn(NuAnimBuffProceduralAnimation);
            CDataList = ConfigureCharacterList("chars\\chars.txt", &permbuffer_ptr, &permbuffer_end, 0x154, &CHARCOUNT, 0x120, &GCDataList);
            CharScenes_Init(&permbuffer_ptr, &permbuffer_end);
            IconScenes_Init("stuff\\icons\\", &permbuffer_ptr, &permbuffer_end);
            FixUpCharacters(CharacterFixupTable);
            MiniKits_Init(&permbuffer_ptr, &permbuffer_end);

            if (StartupGameFlag1 != 0) {
                id_DEFAULTCHARACTER[0] = ID_DEFAULTCHARACTER_LSW_A;
                id_DEFAULTCHARACTER[1] = ID_DEFAULTCHARACTER_LSW_B;
                CharCategories_Init(StartupCharCategoriesLsw);
                Cheats_Init(ExtrasCheats);
            } else {
                id_DEFAULTCHARACTER[0] = ID_DEFAULTCHARACTER_A;
                id_DEFAULTCHARACTER[1] = ID_DEFAULTCHARACTER_B;
                CharCategories_Init(StartupCharCategoriesDefault);
                Cheats_Init(ExtrasCheats);
            }
            PlayerID[0] = id_DEFAULTCHARACTER[0];
            PlayerID[1] = id_DEFAULTCHARACTER[1];
            CharVariants_Init(StartupCharVariantNames, 0x17);

            LDataList = Levels_ConfigureList("levels\\levels.txt", &permbuffer_ptr, &permbuffer_end, 0x16d, &LEVELCOUNT, Level_SetDefaults);
            FixUpLevels(LevelFixupStartup);

            ADataList = Areas_ConfigureList("levels\\areas.txt", &permbuffer_ptr, &permbuffer_end, 0x48, &AREACOUNT);
            FixUpAreas();

            EDataList = Episodes_ConfigureList("levels\\episodes.txt", &permbuffer_ptr, &permbuffer_end, 6, &EPISODECOUNT);

            NewGame();
            InitGameAfterConfig();

            if (StartupGameFlag1 == 0) {
                CutScenes_ConfigureList((char *)"cut\\cutscenes.txt", &permbuffer_ptr, permbuffer_end);
            }

            APICharacterSysInit(&permbuffer_ptr, permbuffer_end, CHARCOUNT, 0x30, 0xe9, 0x400, (APICHARACTERDATA *)CDataList,
                                SetCreatureLights);
            SetActionInfo((API_ACTION_INFO *)PlayerBlockActionInfo, PlayerExtraActionInfo);
            gizaimessagesys = CreateGizAIMessageSys(&permbuffer_ptr, &permbuffer_end, 0x40);

            permbuffer_ptr.addr = (permbuffer_ptr.addr + 0xfU) & ~0xfU;

            if (StartupGameFlag1 != 0) {
                BackDrop_Init("stuff\\starfield.gsc", &permbuffer_ptr, &permbuffer_end);
            }

            LoadPerm1();
            LoadPerm2();
            theGameThings->AddOnceOnlyThings();
            RegisterHelpers();

            blocked_keys[0] = 0x3b;
            blocked_keys[1] = 0x3c;
            blocked_keys[2] = 1;
            blocked_keys[3] = 0;
            control_config.font = SmartTextFont != NULL ? SmartTextFont : QFont2D;
            control_config.draw_background = LoadPermProgressDraw;
            control_config.rows = NULL;
            control_config.play_sound = PcControlPlaySound;
            control_config.blocked_keys = blocked_keys;
            PcControlRegister(&control_config, &permbuffer_ptr, &permbuffer_end);

            PcInput_SetStringUCGfxRemapFn(TextInputGlyphName);
            PcInput_SetIsUsedCallBack(PcInputCommandAllowed);

            permbuffer_ptr.addr = (permbuffer_ptr.addr + 0xfU) & ~0xfU;
            PermDataLoaded = 1;
        }

        void LoadPerm(void) {
            WORLDINFO *saved_world;
            f32 language_timer;
            f32 legal_timer;
            f32 ready_timer;
            f32 intro_timer;
            f32 tail_timer;
            f32 alpha;
            f32 menu_timer;
            f32 aspect;
            f32 half;
            f32 frame_time;
            NUMTX scale;

            SetBackgroundMusic(1);
            PermDataLoaded = 0;
            saved_world = WORLD;
            WORLD = NULL;

            if (BGLOAD == 0 || LOADEROFF != 0) {
                LoadPerm_LanguageSelect = 3;
                LoadPermData(NULL);
                LoadPermDestroyLegalMtl();
                WORLD = saved_world;
                return;
            }

            FRAMETIME = DEFAULTFRAMETIME;
            tail_timer = 0.2f;
            pNuCam->mtx = NuMtxSetIdentityTemplate;
            NuCameraSet(pNuCam);
            InitPanel(Game.options_save.widescreen);
            NuQFntSetCoordinateSystem(NUQFNT_CS_640X224);
            nuhspecial_s special = {};
            NUVEC scale_vec;
            scale_vec.x = scale_vec.y = scale_vec.z = 0.125f;
            NuMtxSetScale(&scale, &scale_vec);
            scale.m32 = 1.0f;
            language_timer = 3.3f;
            if (PAL == 0) {
                LoadPerm_LanguageSelect = 3;
            }
            menu_timer = 0.0f;
            alpha = 0.0f;
            ready_timer = 0.0f;
            legal_timer = 0.0f;
            intro_timer = 0.0f;
            bgPostRequest((bgprocdofn *)LoadPermData, NULL, NULL, 0);

            while (PermDataLoaded == 0 || tail_timer > 0.0f) {
                NuFrameBegin();
                NuCameraSet(&global_camera);
                readpads_always = 1;
                ReadPads();
                UpdateGameMenu(&GamePadStorage[0], 0);
                UpdateTimer(&GlobalTimer);
                menu_flash = NuFmod(GlobalTimer.time_elapsed_mod_seconds, 0.2f) < 0.1f;
                if (NOSOUND == 0) {
                    NuSound3Update();
                }

                if (language_timer < 3.3f && save_icon_scene != NULL) {
                    if (language_timer == 0.0f && NuSpecialExistsFn(&special) == 0) {
                        if (NuSpecialFind(save_icon_scene, &special, ObjTab[0].name, 1) == 0) {
                            language_timer = 3.3f;
                        }
                    } else {
                        language_timer += FRAMETIME;
                        if (language_timer > 3.3f) {
                            language_timer = 3.3f;
                        }
                    }
                }

                if (menu_timer < 0.5f && language_timer >= 3.3f && Text_IsFontLoaded() != NULL) {
                    if (LoadPerm_LanguageSelect == 0) {
                        NewMenu(MENU_SELECT_LANGUAGE, 0, -1);
                        FadeSys.fade = -1.0f;
                        LoadPerm_LanguageSelect = 1;
                    }
                    if (LoadPerm_LanguageSelect == 1 && GameMenuLevel == 0) {
                        LoadPerm_LanguageSelect = 2;
                    }
                    if (LoadPerm_LanguageSelect == 2) {
                        menu_timer += FRAMETIME;
                        if (menu_timer >= 0.5f) {
                            LoadPerm_LanguageSelect = 3;
                        }
                    }
                }

                if (ready_timer < 1.0f && language_timer >= 3.3f && LoadPerm_LanguageSelect == 3 && LoadPerm_StringsLoaded != 0 &&
                    saveload_status == 1 && GameMenuLevel == 0) {
                    ready_timer += FRAMETIME;
                    if (ready_timer >= 1.0f) {
                        ready_timer = 1.0f;
                    }
                }

                if (legal_timer < 5.8f && language_timer >= 3.3f && LoadPerm_LanguageSelect == 3 && ready_timer >= 1.0f &&
                    loadlegal_done != 0) {
                    if (legal_timer == 0.0f && legal_mtl == NULL) {
                        if (legal_tid == 0 || LoadPermCreateLegalMtl(&legal_mtl, legal_tid) == 0) {
                            legal_timer = 5.8f;
                        }
                    } else {
                        legal_timer += FRAMETIME;
                        if (legal_timer > 5.8f) {
                            legal_timer = 5.8f;
                        }
                    }
                }

                if (intro_timer < 3.8f && language_timer >= 3.3f && LoadPerm_LanguageSelect == 3 && ready_timer >= 1.0f &&
                    legal_timer >= 5.8f && Text_IsFontLoaded() != 0 && LoadPerm_StringsLoaded != 0) {
                    if (StartupGameFlag1 == 0 || INTROTEXT_ID != -1) {
                        intro_timer += FRAMETIME;
                        if (intro_timer > 3.8f) {
                            intro_timer = 3.8f;
                        }
                    }
                }

                if (PermDataLoaded != 0 && language_timer >= 3.3f && LoadPerm_LanguageSelect == 3 && ready_timer >= 1.0f &&
                    legal_timer >= 5.8f && intro_timer >= 3.8f) {
                    tail_timer -= FRAMETIME;
                    if (tail_timer < 0.0f) {
                        tail_timer = 0.0f;
                    }
                }

                NuRndrBeginScene(1);
                NuRndrGradClear(0xf00, (i32)0x80000000, (i32)0x80000000, 1.0f);

                if (tail_timer == 0.2f) {
                    alpha = LoadPermFadeAlpha(language_timer, 2.5f);
                    if (alpha > 0.0f) {
                        NuSpecialDrawAtAlpha(&special, &scale, alpha);
                    }
                    DrawMenu(0);

                    alpha = LoadPermFadeAlpha(legal_timer, 5.0f);
                    if (alpha > 0.0f) {
                        switch (PcWindowOptions.aspect_mode) {
                            case PC_ASPECT_4_3:
                                aspect = 1.3333334f;
                                break;
                            case PC_ASPECT_16_9:
                                aspect = 1.7777778f;
                                break;
                            case PC_ASPECT_16_10:
                                aspect = 1.6f;
                                break;
                            case PC_ASPECT_AUTO:
                                aspect = PCDeviceBackend.active_aspect;
                                break;
                            default:
                                aspect = 1.3333334f;
                                break;
                        }
                        half = (1.0f - 1.3333334f / aspect) * 0.5f;
                        NuRndrClear(0xb00, 0, 1.0f);
                        StartupPushCoordinateSystem(2);
                        NuPrim2DBegin(0x10, 7, legal_mtl);
                        NuPrim2DSetColor(((i32)(alpha * 255.0) << 24) | 0x808080);
                        NuPrim2DSetUV(0.0f, 0.0f);
                        NuPrim2DAddXYZ(half + 0.0f, 0.0f, 0.0f);
                        NuPrim2DSetColor(((i32)(alpha * 255.0) << 24) | 0x808080);
                        NuPrim2DSetUV(1.0f, 1.0f);
                        NuPrim2DAddXYZ(1.0f - half, 1.0f, 0.0f);
                        NuPrim2DEnd();
                        StartupPopCoordinateSystem();
                    }

                    alpha = LoadPermFadeAlpha(intro_timer, 3.0f);
                    if (alpha > 0.0f && StartupGameFlag1 != 0) {
                        IntroText_Draw(alpha);
                    }
                }

                NuRndrEndScene();
                edGraEnableTerrainSwap();
                frame_time = NuFrameEnd();
                FRAMETIME = frame_time;
                edGraDisableTerrainSwap();
                if (FRAMETIME > MAXFRAMETIME && CUTSTOPGAME == 0) {
                    FRAMETIME = MAXFRAMETIME;
                }
            }

            LoadPermDestroyLegalMtl();
            WORLD = saved_world;
        }
    }
}
