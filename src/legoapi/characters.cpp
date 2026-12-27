#include <new>
#include <stdio.h>
#include <string.h>
#include "globals.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/characters.h"
#include "legoapi/characters/core/charconfig.h"
#include "legoapi/characters/core/customiser.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/cutscenes/cutscenes.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/base/collection.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/menus/screens/customise.h"
#include "legoapi/render/core/render.h"
#include "legoapi/world/area.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "legogame/game.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

typedef void (*CHARACTER_UPDATE_CALLBACK)(GAMEOBJECT *);

extern "C" {
    i32 drawcharicon_i_panel = -1;
}

i32 CharIDFromName(const char *name) {
    i32 index;

    for (index = 0; index < CHARCOUNT; ++index) {
        if (NuStrICmp(CDataList[index].name, name) == 0) {
            return index;
        }
    }
    return -1;
}

extern "C" CHARACTERDATA *CDataFromName(const char *name) {
    i32 index;

    for (index = 0; index < CHARCOUNT; ++index) {
        if (NuStrICmp(CDataList[index].name, name) == 0) {
            return &CDataList[index];
        }
    }
    return NULL;
}

// Character subsystem callback.
i32 RedirectAnim(char *directory, void *list, CHARACTERANIM_CONFIG *animation, char *output_path) {
    const ANIM_REDIRECT *redirect;
    const char *name;
    if (list == NULL) {
        return 0;
    }
    for (redirect = (const ANIM_REDIRECT *)list; (name = redirect->name) != NULL; ++redirect) {
        if (redirect->animation_id == animation->action_id && NuStrICmp(name, animation->name) == 0) {
            NuStrCpy(output_path, directory);
            NuStrCat(output_path, animation->name);
            animation->flags &= ~CHARANIM_BSA;
            return 1;
        }
    }
    return 0;
}

extern "C" i32 CHARCATEGORYCOUNT = 0;
static NUGSCN **IconScene = 0;
extern "C" CHARACTERDATA *CDataList = 0;
extern "C" i32 CHARCOUNT = 0;
static KILLPARTS_CHARSCENE *KillPartsCharSceneArea = 0;

extern "C" void CharScenes_Init(VARIPTR *buffer, VARIPTR *end) {
    u32 size = CHARCOUNT * sizeof(*KillPartsCharSceneArea);
    KILLPARTS_CHARSCENE *scenes = (KILLPARTS_CHARSCENE *)((buffer->addr + 3) & ~3u);
    KillPartsCharSceneArea = scenes;
    buffer->addr = (u32)scenes + size;
    memset(scenes, 0, size);
}

static void CharScene_Load(KILLPARTS_CHARSCENE *entry, i32 model_id, VARIPTR *buffer, VARIPTR end) {
    char path[128];
    sprintf(path, "chars\\%s\\%s.gsc", CDataList[model_id].dir, CDataList[model_id].name);
    entry->scene = NuGScnRead(buffer, end, path);
    if (entry->scene != NULL) {
        NuSpecialFind(entry->scene, &entry->special_scene, CDataList[model_id].name, 1);
    }
}

extern "C" {

    void CharScenes_LevelLoad(WORLDINFO *world) {
        for (i32 i = 0; i < CHARCOUNT; ++i) {
            world->character_scenes[i].scene = NULL;
            if ((KillPartsCharSceneArea == NULL || KillPartsCharSceneArea[i].scene == NULL) && (CDataList[i].flags & 1) != 0 &&
                world->cutscene_sys != NULL && ((world->cutscene_sys->character_bits[i / 32] & (1 << (i & 31))) != 0)) {
                CharScene_Load(&world->character_scenes[i], i, &world->giz_buffer, world->buffer_end);
            }
        }
    }

    void CharScenes_AreaLoad(APICHARACTERMODELLIST *list, VARIPTR *buffer, VARIPTR end) {
        if (KillPartsCharSceneArea == NULL) {
            return;
        }
        for (i32 i = 0; i < apicharsys->loaded_model_count; ++i) {
            const i32 model_id = apicharsys->models[i].model_id;
            if (KillPartsCharSceneArea[model_id].scene == NULL && (CDataList[model_id].flags & 1) != 0) {
                /* Reuses the loop counter as InModelList's output index. */
                if (InModelList(list, model_id, &i) != 0 && list[i].count != 0) {
                    CharScene_Load(&KillPartsCharSceneArea[model_id], model_id, buffer, end);
                }
            }
        }
    }

    nuhspecial_s *CharScene_FindHSpecial(WORLDINFO *world, i32 character_id) {
        nuhspecial_s *special;
        if (KillPartsCharSceneArea != NULL && KillPartsCharSceneArea[character_id].scene != NULL) {
            special = &KillPartsCharSceneArea[character_id].special_scene;
        } else if (world->character_scenes[character_id].scene != NULL) {
            special = &world->character_scenes[character_id].special_scene;
        } else {
            special = NULL;
        }
        if (special != NULL && NuSpecialExistsFn(special) == 0) {
            special = NULL;
        }
        return special;
    }
}

void CharScene_Draw(WORLDINFO *world, i32 character_id, NUMTX *matrix, NUMTX *reflection_matrix) {
    nuhspecial_s *special = CharScene_FindHSpecial(world, character_id);
    if (special != NULL) {
        if (matrix != NULL) {
            NuSpecialDrawAt(special, matrix);
        }
        if (reflection_matrix != NULL) {
            NuSpecialDrawAt(special, reflection_matrix);
        }
    }
}

extern "C" {

    void CharScenes_LevelDump(WORLDINFO *world) {
        if (world->character_scenes == NULL) {
            return;
        }
        for (i32 i = 0; i < CHARCOUNT; ++i) {
            if (world->character_scenes[i].scene != NULL) {
                NuGScnRemove(world->character_scenes[i].scene);
            }
            world->character_scenes[i].scene = NULL;
        }
    }
}

extern "C" void CharScenes_AreaDump() {
    if (KillPartsCharSceneArea == NULL) {
        return;
    }
    for (i32 i = 0; i < CHARCOUNT; ++i) {
        if (KillPartsCharSceneArea[i].scene != NULL) {
            NuGScnRemove(KillPartsCharSceneArea[i].scene);
        }
        KillPartsCharSceneArea[i].scene = NULL;
    }
}

extern "C" {
    CHAR_CATEGORY_RECORD *CharCategory = 0;
    PLAYERCHARACTERCONFIG *GCDataList = 0;
    u8 *Game_CharacterSave = 0;
    i32 drawcharicon_find = 0;

    static char AreaIconPathPrivate[0x40] = "stuff\\icons\\";
    PLAYERCHARACTERCONFIG GCDATA_DEFAULT = {
        PCBuildModelLayerList,                    /* 0x0 make_layer_list */
        NULL,                                     /* 0x4 layers */
        NULL,                                     /* 0x8 layer_lookup */
        0.1f,                                     /* 0xc stop_speed */
        0.0f,                                     /* 0x10 idle_speed */
        1.0f,                                     /* 0x14 tiptoe_speed */
        2.0f,                                     /* 0x18 walk_speed */
        3.0f,                                     /* 0x1c run_speed */
        0.75f,                                    /* 0x20 backwards_factor */
        -5.0f,                                    /* 0x24 gravity */
        0.0f,                                     /* 0x28 hover_height */
        2.0f,                                     /* 0x2c jump_speed */
        1.0f,                                     /* 0x30 jump_duration */
        1.0f,                                     /* 0x34 jump_height */
        2.0f,                                     /* 0x38 second_jump_speed */
        1.0f,                                     /* 0x3c second_jump_duration */
        1.0f,                                     /* 0x40 second_jump_height */
        {5.0f},                                   /* 0x44 velocity_seek_rate */
        0.0f,                                     /* 0x48 jump_hold_duration */
        0.3375f,                                  /* 0x4c collision_origin_radius */
        1.0471976f,                               /* 0x50 unknown_050 */
        0.34906587f,                              /* 0x54 unknown_054 */
        10.0f,                                    /* 0x58 unknown_058 */
        -1.8325958f,                              /* 0x5c unknown_05c */
        0.0f,                                     /* 0x60 unknown_060 */
        6.0f,                                     /* 0x64 viewdistance */
        3.0f,                                     /* 0x68 heardistance */
        0.5f,                                     /* 0x6c maxviewheight */
        -0.5f,                                    /* 0x70 minviewheight */
        1.0f,                                     /* 0x74 turn_rate */
        {1.0f},                                   /* 0x78 high_speed_turn_rate */
        {1.0f},                                   /* 0x7c vehicle_acceleration_time */
        {1.0f},                                   /* 0x80 vehicle_deceleration_time */
        1.0f,                                     /* 0x84 jump_move_speed_scale */
        0.0f,                                     /* 0x88 unknown_088 */
        99.0f,                                    /* 0x8c unknown_08c */
        0x0u,                                     /* 0x90 flags_090 */
        {0x0u},                                   /* 0x94 flags_094 */
        {0, 0, 0, 0},                             /* 0x98 flags_098 */
        0x1u,                                     /* 0x9c layer_mask_special */
        0x1u,                                     /* 0xa0 layer_mask */
        0x1u,                                     /* 0xa4 layer_mask_medium */
        0x1u,                                     /* 0xa8 layer_mask_low */
        0x1u,                                     /* 0xac layer_mask_dead */
        0x0u,                                     /* 0xb0 ride_layers_off */
        2.75f,                                    /* 0xb4 layer_distance_medium */
        5.5f,                                     /* 0xb8 layer_distance_low */
        {10.0f, 5.0f, 0.0f, 0.0f},                /* 0xbc ai_update_distances */
        {4, 2, 0, 0},                             /* 0xcc ai_update_intervals */
        {-1, -1, -1, -1, -1, -1},                 /* 0xd0 sfx_misc */
        -1,                                       /* 0xdc sfx_die */
        -1,                                       /* 0xde sfx_hurt */
        -1,                                       /* 0xe0 sfx_grunt */
        -1,                                       /* 0xe2 sfx_engine */
        {-1},                                     /* 0xe4 sfx_shoot */
        -1,                                       /* 0xe6 sfx_footstep */
        -1,                                       /* 0xe8 sfx_chatter */
        -1,                                       /* 0xea sfx_sabre */
        -1,                                       /* 0xec weapon_model */
        1110,                                     /* 0xee coin_value */
        0,                                        /* 0xf0 shadow_locators */
        0,                                        /* 0xf2 thrust_locators */
        1,                                        /* 0xf4 hitpoints */
        0,                                        /* 0xf5 shield_hitpoints */
        255,                                      /* 0xf6 blob_shadow_alpha */
        0,                                        /* 0xf7 unknown_0f7 */
        {-1, -1, -1, -1},                         /* 0xf8 weapon_joints */
        {{-1, -1, -1, -1}},                       /* 0xfc weapon_shoot_joints */
        {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}}, /* 0x100 streak_joints */
        {-1, -1},                                 /* 0x108 hand_locators */
        {-1, -1},                                 /* 0x10a grapple_locators */
        {-1},                                     /* 0x10c rocket_locator */
        {-1},                                     /* 0x10d shield_locator */
        {-1},                                     /* 0x10e head_locator */
        {-1},                                     /* 0x10f collision_locator */
        -1,                                       /* 0x110 thingy_locator */
        -1,                                       /* 0x111 helmet_locator */
        -1,                                       /* 0x112 throw_locator */
        -1,                                       /* 0x113 ride_locator */
        -1,                                       /* 0x114 poo_locator */
        -1,                                       /* 0x115 hair_layer */
        {255},                                    /* 0x116 hover_fall_mode */
        {255},                                    /* 0x117 streak_color */
        -1,                                       /* 0x118 head_joint */
        -1,                                       /* 0x119 cloak_joint */
        -1,                                       /* 0x11a cloak_joint_2 */
        -1,                                       /* 0x11b place_locator */
        -1,                                       /* 0x11c cape_layer */
        -1,                                       /* 0x11d extra_character_locator */
        0,                                        /* 0x11e flags_11e */
        0,                                        /* 0x11f layer_count */
    };

    void IconScenes_Init(char *path, VARIPTR *buffer, VARIPTR *end) {
        u32 table_size = (u32)CHARCOUNT * sizeof(*IconScene);
        u32 addr = (buffer->addr + 3) & ~3u;
        IconScene = (NUGSCN **)addr;
        buffer->addr = addr + table_size;
        memset((void *)addr, 0, table_size);
        if (path != NULL && NuStrLen(path) < 0x40) {
            NuStrCpy(AreaIconPathPrivate, path);
        }
    }

    NUGSCN *IconScene_FindById(i32 id) {
        if (id < 0 || id >= CHARCOUNT) {
            return NULL;
        }
        return IconScene[id];
    }

    void IconScenes_Load(APICHARACTERMODELLIST *list, i32 mode, VARIPTR *buffer, VARIPTR *end) {
        i32 id;
        NUGSCN *scene;
        NUGSCN **scenes;
        if (list == NULL) {
            return;
        }
        scenes = IconScene;
        if (scenes == NULL) {
            return;
        }
        for (; (id = list->model_id) != -1; ++list) {
            i32 object_index;
            char path[0x100];
            if (scenes[id] != NULL || list->count == 0) {
                continue;
            }
            object_index = CDataList[id].icon_model;
            if (object_index == -1) {
                continue;
            }
            NuStrCpy(path, AreaIconPathPrivate);
            NuStrCat(path, LevelObject_FindNameFromIndex(object_index));
            NuStrCat(path, ".gsc");
            scene = NuGScnRead(buffer, *end, path);
            scenes = IconScene;
            scenes[id] = scene;
            if (scene != NULL && scene->display_list != NULL) {
                scene->display_list->render_flags |= 0x10;
            }
        }
    }

    void IconScenes_Dump(void) {
        i32 i;
        if (IconScene == NULL) {
            return;
        }
        for (i = 0; i < CHARCOUNT; ++i) {
            NUGSCN *scene = IconScene[i];
            if (scene != NULL) {
                NuGScnRemove(scene);
                IconScene[i] = NULL;
            }
        }
    }

    void DrawCharIcon(i32 character_id, f32 x, f32 y, f32 z, f32 scale, i32 frame_object_id, f32 character_alpha, f32 frame_alpha,
                      i32 draw_character, nuhspecial_s *override_special) {
        WORLDINFO *world = WorldInfo_CurrentlyActive();
        nuhspecial_s special;
        if (ObjTabList == NULL || world == NULL) {
            return;
        }
        if (drawcharicon_find != 0) {
            NuSpecialFind(things_scene, &special, ObjTabList[frame_object_id].name, 1);
        } else {
            special = world->level_objects[frame_object_id].special;
        }
        if (NuSpecialExistsFn(&special) != 0) {
            DrawPanel3DObject(x, y, (f32)(z + 1.0), scale, scale, scale, 0, 0, 0, &special, 0, frame_alpha);
        }
        if (draw_character != 0) {
            if (override_special != NULL && NuSpecialExistsFn(override_special) != 0) {
                DrawPanel3DObject(x, y, (f32)(z + 1.0), scale, scale, scale, 0, 0, 0, override_special, 0, character_alpha);
            } else {
                i32 icon_object_id;
                if (character_id == -1) {
                    icon_object_id = LegoObjectIconQuestion;
                } else {
                    icon_object_id = CDataList[character_id].icon_model;
                    if (icon_object_id != -1 && GCDataList[character_id].hover_fall_mode == 0 &&
                        icon_object_id != PCArcadeUnpairedIconModel) {
                        ++icon_object_id;
                    }
                }
                if (icon_object_id != -1) {
                    if (drawcharicon_find != 0) {
                        NUGSCN *icon_scene = character_id == -1 ? NULL : IconScene_FindById(character_id);
                        if (icon_scene != NULL) {
                            NuSpecialFind(icon_scene, &special, ObjTabList[icon_object_id].name, 1);
                        } else {
                            NuSpecialFind(things_scene, &special, ObjTabList[icon_object_id].name, 1);
                        }
                    } else {
                        special = world->level_objects[icon_object_id].special;
                    }
                    if (NuSpecialExistsFn(&special) != 0) {
                        DrawPanel3DObject(x, y, (f32)(z + 1.0), scale, scale, scale, 0, 0, 0, &special, 0, character_alpha);
                    }
                }
            }
        }
        drawcharicon_find = 0;
        drawcharicon_i_panel = -1;
    }

    i32 LayerFromName(PLAYERCHARACTERCONFIG *character, const char *name) {
        i32 i;
        for (i = 0; i < character->layer_count; ++i) {
            if (NuStrICmp(name, character->layers[i].name) == 0) {
                return character->layers[i].mask_bit;
            }
        }
        return -1;
    }

    i32 MakeLayerList_Name(CHARACTER_MODEL_LAYERS *model, i16 *output, u32 mask) {
        PLAYERCHARACTERCONFIG *character;
        i32 count;
        i32 bit;
        u32 flag;
        if (model == NULL || output == NULL) {
            return 0;
        }
        character = &GCDataList[model->model_id];
        count = 0;
        flag = 1;
        for (bit = 0; bit < 32; ++bit, flag <<= 1) {
            i32 layer;
            i16 hierarchy_layer;
            if ((mask & flag) == 0 || bit >= character->layer_count) {
                continue;
            }
            if (character->layer_lookup != NULL) {
                layer = character->layer_lookup[bit];
            } else {
                for (layer = 0; layer < character->layer_count; ++layer) {
                    if (character->layers[layer].mask_bit == bit) {
                        break;
                    }
                }
                if (layer == character->layer_count) {
                    continue;
                }
            }
            if (layer == -1) {
                continue;
            }
            hierarchy_layer = character->layers[layer].hierarchy_layer_index;
            if (hierarchy_layer != -1) {
                *output++ = hierarchy_layer;
                ++count;
            }
        }
        return count;
    }

    void CharCategories_Init(CHAR_CATEGORY_RECORD *categories) {
        CharCategory = categories;
        CHARCATEGORYCOUNT = 0;
        if (categories != NULL) {
            while (categories->name != NULL) {
                ++CHARCATEGORYCOUNT;
                ++categories;
            }
        }
    }

    i32 CharCategory_FindByName(char *name) {
        if (CharCategory == NULL) {
            return -1;
        }
        for (i32 index = 0; index < CHARCATEGORYCOUNT; ++index) {
            if (NuStrICmp(CharCategory[index].name, name) == 0) {
                return index;
            }
        }
        return -1;
    }

    i32 CharCategory_IsCategory(GAMEOBJECT *object, i32 index) {
        CHAR_CATEGORY_RECORD *category;
        if (index < 0 || index >= CHARCATEGORYCOUNT) {
            return 0;
        }
        category = &CharCategory[index];
        if (category->model_flags != 0) {
            if ((category->model_flags & CHARACTER_MODEL_JEDI) != 0 &&
                (object->character_data->game_character->flags_094 & CHARACTER_OPTION_NO_FORCE) != 0) {
                return 0;
            }
            if ((object->character_data->model_flags & category->model_flags) != category->model_flags) {
                return 0;
            }
        }
        if (category->game_flags != 0 &&
            (object->character_data->game_character->flags_090 & category->game_flags) != category->game_flags) {
            return 0;
        }
        return 1;
    }

    void SetMoveAndAnimateFunctions(u32 model_mask, u32 model_value, u32 game_mask, u32 game_value, i32 variant,
                                    CHARACTER_UPDATE_CALLBACK move, CHARACTER_UPDATE_CALLBACK animate,
                                    CHARACTER_UPDATE_CALLBACK post_animate) {
        i32 index;
        for (index = 0; index < CHARCOUNT; ++index) {
            if (model_mask != 0 && (CDataList[index].model_flags & model_mask) != model_value) {
                continue;
            }
            if (game_mask != 0 && (GCDataList[index].flags_090 & game_mask) != game_value) {
                continue;
            }
            if (variant != -1 && GCDataList[index].variant != variant) {
                continue;
            }
            if (move != NULL) {
                CDataList[index].move_fn = move;
            }
            if (animate != NULL) {
                CDataList[index].animate_fn = animate;
            }
            if (post_animate != NULL) {
                CDataList[index].post_animate_fn = post_animate;
            }
        }
    }

    void GameLoadCharacterModels(APICHARACTERMODELLIST *list, i32 append_models, VARIPTR *buffer, VARIPTR *end, i32 area_models, i32 area) {
        if (area_models != 0 && CutScenePlayer_Active() != NULL && area != -1 && &ADataList[area] != HUB_ADATA) {
            area_models = 0;
        }
        APILoadCharacterModels(list, append_models, buffer, *end, area_models);
    }

    i32 InModelListDataFlags(APICHARACTERMODELLIST *list, u32 model_flags, u32 game_flags, i32 require_hats, i32 reject_hidden) {
        if (list != NULL) {
            for (; list->model_id != -1; ++list) {
                i32 id;
                if (Collection_Got(list->model_id) == 0) {
                    continue;
                }
                id = list->model_id;
                if ((GCDataList[id].flags_090 & game_flags) != game_flags || (CDataList[id].model_flags & model_flags) != model_flags ||
                    (reject_hidden != 0 && (GCDataList[id].flags_094 & CHARACTER_OPTION_NO_CATEGORY) != 0) ||
                    ((model_flags & 8) != 0 && (GCDataList[id].flags_094 & CHARACTER_OPTION_NO_FORCE) != 0)) {
                    continue;
                }
                if (require_hats == 0 || CanWearHatsInFreePlay(id) != 0) {
                    return 1;
                }
            }
        }
        return 0;
    }

    i32 RandomIDFromFlags(u32 model_flags, u32 game_flags, i32 require_hat, APICHARACTERMODELLIST *excluded, i32 exclude_hidden) {
        i16 candidates[500];
        i32 count = 0;
        i32 id;
        CHARACTERDATA *character = CDataList;
        for (id = 0; id < CHARCOUNT; ++id, ++character) {
            PLAYERCHARACTERCONFIG *runtime;
            if (excluded != NULL && InModelList(excluded, id, NULL) != 0) {
                continue;
            }
            if (Game_Customiser != NULL && (id == (Game_Customiser)->character_ids[0] || id == (Game_Customiser)->character_ids[1])) {
                continue;
            }
            runtime = character->game_character;
            if (character->move_fn == Move_DEFAULT || (runtime->flags_090 & game_flags) != game_flags ||
                (character->model_flags & model_flags) != model_flags ||
                (exclude_hidden != 0 && (runtime->flags_094 & CHARACTER_OPTION_NO_CATEGORY) != 0) ||
                ((model_flags & 8) != 0 && (runtime->flags_094 & CHARACTER_OPTION_NO_FORCE) != 0) || Collection_Got(id) == 0 ||
                (require_hat != 0 && CanWearHatsInFreePlay(id) == 0)) {
                continue;
            }
            if (count < 500) {
                candidates[count++] = (i16)id;
            }
        }
        if (count > 0) {
            if (count > 1) {
                return candidates[qrand() / (0xffff / count + 1)];
            }
            return candidates[0];
        }
        return -1;
    }

    static char **CharVariant = 0;
    static i32 CHARVARIANTCOUNT = 0;

    void CharVariants_Init(char **variants, i32 count) {
        if (variants != NULL && count > 0) {
            CharVariant = variants;
            CHARVARIANTCOUNT = count;
        }
    }

    i32 CharVariant_Find(char *name) {
        i32 index;
        if (CharVariant != NULL) {
            for (index = 0; index < CHARVARIANTCOUNT; ++index) {
                if (NuStrICmp(CharVariant[index], name) == 0) {
                    return index;
                }
            }
        }
        return -1;
    }
}
