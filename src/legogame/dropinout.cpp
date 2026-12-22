#include <new>
#include "gameapi/gui/apimenu.h"
#include "globals.h"
#include "legoapi/actions/character/legoapi_tag.h"
#include "legoapi/actions/movement/dropinout.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/ai/game/creature.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/action_info.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/gizmos/traps/gizforce.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/objects/gameobjects.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/lib/hub.h"
#include "legoapi/lib/text.h"
#include "legoapi/menus/screens/gamestructure.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/fx.h"
#include "legoapi/render/light/surfaces.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "nu2api/PCInput.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nucore/nupad.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void CheckForPlayersTurnedOff(void) {
    i32 source_index;
    for (source_index = 0; source_index < 2; ++source_index) {
        GAMEOBJECT *source = Player[source_index];
        if (source != NULL && !(source->flags_1fc_word & APIOBJECT_FLAG_CHARACTER)) {
            i32 target_index;
            for (target_index = 2; target_index < 8; ++target_index) {
                GAMEOBJECT *target = Player[target_index];
                if (target == NULL || (target->player.tag_flags & APIOBJECT_TAG_DISABLED) ||
                    (target->portal_flags & APIOBJECT_CANNOT_DROP_IN) || target->player.character_context == CHARACTER_CONTEXT_DROP_OUT ||
                    target->player.character_context == CHARACTER_CONTEXT_BIG_JUMP) {
                    continue;
                }
                if (target->ground_flags != 0 ||
                    (target->player.jump_variant_state == 1 && target->character_data->game_character->hover_height > 0.0f)) {
                    TagCharacter(Player[source_index], target, 1);
                }
            }
        }
    }
}

/* Players whose drop-in flag (0x80) is set. */
extern "C" i32 GetNumLocalPlayers(void) {
    i32 count = 0;
    if (Player[0] != NULL && (Player[0]->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE)) {
        count = 1;
    }
    if (Player[1] != NULL && (Player[1]->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE)) {
        count++;
    }
    return count < 0 ? 0 : count;
}

extern "C" i32 FreePlay_DropInToPlayerPos(GAMEOBJECT *object) {
    if (WORLD != NULL && WORLD->current_level == FACTORYF_LDATA) {
        return 0;
    }
    if (player != NULL && FreePlay != 0 && drop_in_teleport >= 2 && VehicleArea == 0 && (Arcade != 0 || teleport_all_freeplay_modes != 0) &&
        object->player.takeover_source == NULL && (CInfo[object->player.character_context].flags & 0x8000) == 0 &&
        object->player.character_context != CHARACTER_CONTEXT_DOOMED && object->model_draw_result == 0 &&
        (object->player.tag_flags & APIOBJECT_TAG_DISABLED) == 0) {
        NUVEC position = player->last_safe_position;
        if (position.x == player->position.x && position.y == player->position.y && position.z == player->position.z) {
            position.z = (f32)((f64)position.z + (f64)0.01f);
        }
        if (NuCameraClipTestSphere(&position, object->bounds_half_height, &NuMtxSetIdentityTemplate) == 0) {
            ResetPlayerMoves(object);
            Player_ClearContext(object, 1);
            Player_ResetContexts(&object->player);
            object->start_position = position;
            object->position = position;
            object->velocity = v000;
            object->movement_angle = player->movement_angle;
            ResetPlayerMoves(object);
            object->respawn_timer = 0.0f;
            InitSurfaceInfo(object);
            SetObjOnSurface(object, 1);
            GameObjectOrigin(object);
            AddGameDebris(WORLD->game_debris_sys, 0x5c, &object->collision_position);
            return 1;
        }
    }
    return 0;
}

/* Both calculated return paths end in an f32 store/reload. */
f32 DropInOutScale(GAMEOBJECT *object) {
    const u8 context = (u8)(object->player.character_context);
    if (context == CHARACTER_CONTEXT_DROP_IN) {
        return NuTrigTable[((i32)(object->player.context_timer / object->player.context_duration * 16384.0f) >> 1) & 0x7fff];
    }
    if (context == CHARACTER_CONTEXT_DROP_OUT) {
        return NuTrigTable[((i32)(object->player.context_timer / object->player.context_duration * 16384.0f + 16384.0f) >> 1) & 0x7fff];
    }
    return 1.0f;
}

void DropInOutCode(GAMEOBJECT *object) {
    u8 context = (u8)object->player.character_context;
    GAMEOBJECT *other;
    if (context != CHARACTER_CONTEXT_DROP_IN && context != CHARACTER_CONTEXT_DROP_OUT) {
        return;
    }
    object->player.context_timer += FRAMETIME;
    if (object->player.context_timer >= object->player.context_duration) {
        if (context == CHARACTER_CONTEXT_DROP_OUT) {
            other = object == Player[0] ? Player[1] : Player[0];
            object->position = other->position;
        }
        object->player.character_context = CHARACTER_CONTEXT_NONE;
        if ((object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) == 0) {
            object->ground_flags = 0;
            object->velocity.y = -0.1f;
        }
    } else if (WORLD->current_level == PODSPRINTA_LDATA) {
        other = object == Player[0] ? Player[1] : Player[0];
        object->position = other->position;
    }
}

extern "C" void StartDropIn(GAMEOBJECT *object) {
    if (WORLD->current_level == PODSPRINTA_LDATA || (PODRACE_ADATA != NULL && WORLD->area == PODRACE_ADATA)) {
        return;
    }

    object->player.character_context = CHARACTER_CONTEXT_DROP_IN;
    if (object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) {
        object->player.context_animation = 1;
    } else {
        object->player.context_animation = 5;
    }
    object->player.context_timer = 0.0f;
    object->player.context_duration = 0.5f;
}

extern "C" void StartDropOut(GAMEOBJECT *object) {
    i32 animation;
    if (WORLD->current_level == PODSPRINTA_LDATA || (PODRACE_ADATA != NULL && WORLD->area == PODRACE_ADATA)) {
        return;
    }

    object->player.character_context = CHARACTER_CONTEXT_DROP_OUT;
    animation = CurrentAnim(&object->anim_packet);
    object->player.context_timer = 0.0f;
    object->player.context_duration = 0.5f;
    object->player.context_animation = animation;
}

void DropOut(i32 player, i32 resume, i32 silent, i32 unused) {
    GAMEOBJECT *object = Player[player];
    i32 secondary;
    i32 movement;
    i32 tertiary;
    GAMEOBJECT *other;
    if (!object) {
        return;
    }
    if (!silent) {
        if (!object->player.rider) {
            NuPadSetStatus(object->player.pad - GamePadStorage, 0);
        }
        GameAudio_PlaySfx(0x20, &object->collision_position, 0, 0);
    }
    ReleaseTakeOver(object, 1);
    /* The lean angles are signed (loaded with movsx); the shared header has them as u16. */
    secondary = object->player.secondary_lean_angle;
    movement = object->player.movement_lean_angle;
    tertiary = object->player.tertiary_lean_angle;
    ReleaseEat(object);
    if (VehicleArea) {
        ResetPlayerPacket(&object->player, object->character_data);
        object->player.secondary_lean_angle = secondary;
        object->player.movement_lean_angle = movement;
        object->player.tertiary_lean_angle = tertiary;
    }
    object->flags_1fc_word &= ~APIOBJECT_FLAG_PLAYER_ACTIVE;
    AICreatureResumeScript(object);
    if (VehicleArea) {
        StartDropOut(object);
    }
    if (object->dead || object->player.character_context == CHARACTER_CONTEXT_DOOMED) {
        PlayerProgress[player].hitpoints = object->max_hitpoints;
    } else {
        PlayerProgress[player].hitpoints = object->current_hp;
    }
    object->player.powerup_time = 0.0f;
    if (!VehicleArea) {
        GameCam_Blend(GameCam, 1.0f, 0.0f, 1);
    } else {
        GameCam_Blend(GameCam, 0.5f, 0.0f, 1);
    }
    if (resume) {
        ResumeGame(1);
        TextInputSetKeyboardOverride(0);
    }
    other = Player[player == 0];
    if (other) {
        NUVEC direction;
        NuVecSub(&direction, &other->collision_position, &GameCam->position);
        if (NewRayCastScaleYMask(&GameCam->position, &direction, 0.0f, 1.0f, 0, 0x1f)) {
            GameCam_Reset(GameCam);
        }
    }
}

i8 DropInPendingPlayer = -1;
i8 DropInConfigurationPlayer = -1;
extern "C" u8 DropInCaptureDelay[2] = {5, 5};
extern "C" i16 DropInCapturePort[2] = {-1, -1};
extern "C" f32 DropBackInDelay = 2.0f;
i32 PlayerDevicePorts[2] = {-1, -1};
i32 drop_in_teleport = 3;
i32 teleport_all_freeplay_modes = 1;

i32 PlayersDropInOut(void) {
    i32 force_join = 0;
    i32 changed = 0;
    i32 menu;
    i32 index;
    GAMEOBJECT *object;
    i32 drop_index;
    CheckForPlayersTurnedOff();
    if (newgamecam) {
        return 0;
    }
    menu = GetMenuID();
    if (Paused == 0 && menu == -1 && drop_back_in_timer > 0.0f) {
        drop_back_in_timer -= FRAMETIME;
        if (drop_back_in_timer < 0.0f) {
            drop_back_in_timer = 0.0f;
            for (index = 0; index < 8; ++index) {
                object = Player[index];
                if (object == NULL || (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE)) {
                    continue;
                }
                if (object->flags_ef0 & 0x200000) {
                    if (FreePlay_DropInToPlayerPos(object) || Player[index]->player.camera_screen_position.z < 1.0f) {
                        force_join = 1;
                    }
                    break;
                }
                if (drop_in_teleport == 3 && FreePlay_DropInToPlayerPos(object)) {
                    force_join = 1;
                    break;
                }
            }
        }
    }
    for (index = 0; index < 2; ++index) {
        i32 input_join;
        i32 port0;
        i32 port;
        u8 join;
        u32 excluded;
        object = Player[index];
        if (object == NULL) {
            continue;
        }
        excluded = 0;
        input_join = 0;
        port0 = NuPadGetPort(0);
        if (port0 >= 0) {
            DropInCapturePort[0] = (i16)port0;
        }
        port = NuPadGetPort(1);
        if (port >= 0) {
            DropInCapturePort[1] = (i16)port;
        }
        if (GetMenuID() == -1) {
            i32 kind;
            i32 value;
            if (object->player_controlled == 0 && DropInCaptureDelay[index]) {
                --DropInCaptureDelay[index];
                if (DropInCapturePort[index] >= 0) {
                    u32 mask = 1u << DropInCapturePort[index];
                    port = PcInput_ScanForAnyInput(~mask, 0x1a, &kind, &value, 1);
                    if (port >= 0) {
                        DropInCaptureDelay[index] = 5;
                    }
                }
            } else if (object->player_controlled == 0) {
                i32 port1;
                port0 = NuPadGetPort(0);
                if (port0 >= 0) {
                    excluded = 1u << port0;
                }
                port1 = NuPadGetPort(1);
                if (port1 >= 0) {
                    excluded |= 1u << port1;
                }
                excluded &= ~(1u << PcInput_GetFirstKeyboardPort());
                port = PcInput_ScanForAnyInput(excluded, 0x1a, &kind, &value, 1);
                if (port >= 0 && port != port0 && port != port1) {
                    DropInCapturePort[index] = (i16)port;
                    DropInCaptureDelay[index] = 5;
                    input_join = 1;
                    if (PcInput_PortIsKeyboard(port)) {
                        port = PcInput_RemapVirtualKeyboard(port, index);
                        input_join = index != 0 ? value == 0x3c : value == 0x3b;
                        if (input_join && !PcInput_MappingIsGood(port, index)) {
                            NuPadMapPlayerToPort(index, port);
                            PauseGame(index);
                            PcControlInitialize(2, index, index, 0);
                            NewMenu(MENU_CONTROL_SETUP, 0, -1);
                            input_join = 0;
                            DropInConfigurationPlayer = (i8)index;
                        }
                    }
                }
            }
        }
        if (index == DropInPendingPlayer) {
            input_join = 1;
            port = PC_CtrlConfigGetPlayerPort(index);
            DropInPendingPlayer = -1;
        }
        if (!((input_join && MiniCutCam == 0) || drop_back_in_timer > 0.0f || force_join || index == -1)) {
            continue;
        }
        if (input_join) {
            NuPadMapPlayerToPort(index, port);
        }
        if (Paused != 0 || menu != -1 || (object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE)) {
            continue;
        }
        object->model_draw_result = 1;
        join = VehicleArea != 0 && object->player.character_context != CHARACTER_CONTEXT_DROP_OUT;
        if (!join && CUTSTOPGAME == 0 && MiniCutCam != 2 && !(object->player.tag_flags & APIOBJECT_TAG_DISABLED) &&
            !(object->portal_flags & APIOBJECT_CANNOT_DROP_IN) && object->player.character_context != CHARACTER_CONTEXT_DROP_OUT &&
            object->player.character_context != CHARACTER_CONTEXT_BIG_JUMP) {
            if ((object->player.camera_screen_position.x > -0.8500000238418579 &&
                 object->player.camera_screen_position.x < 0.8500000238418579 &&
                 object->player.camera_screen_position.y > -0.8500000238418579 &&
                 object->player.camera_screen_position.y < 0.8500000238418579) &&
                (force_join || object->ground_flags != 0 || object->id == id_SPEEDERBIKE ||
                 (object->player.jump_variant_state == 1 && object->character_data->game_character->hover_height > 0.0f))) {
                join = 1;
            } else if (force_join) {
                join = 1;
            }
        }
        if (!join) {
            i32 target_index;
            for (target_index = 2; target_index < 8; ++target_index) {
                GAMEOBJECT *target = Player[target_index];
                u8 tag;
                if (target == NULL) {
                    continue;
                }
                tag = VehicleArea != 0 && object->player.character_context != CHARACTER_CONTEXT_DROP_OUT;
                if (!tag && CUTSTOPGAME == 0 && MiniCutCam != 2 && !(target->player.tag_flags & APIOBJECT_TAG_DISABLED) &&
                    !(target->portal_flags & APIOBJECT_CANNOT_DROP_IN) && target->player.character_context != CHARACTER_CONTEXT_DROP_OUT &&
                    target->player.character_context != CHARACTER_CONTEXT_BIG_JUMP && target->model_draw_result != 0 &&
                    (target->ground_flags != 0 ||
                     (target->player.jump_variant_state == 1 && target->character_data->game_character->hover_height > 0.0f)) &&
                    (target->player.camera_screen_position.x > -0.8500000238418579 &&
                     target->player.camera_screen_position.x < 0.8500000238418579 &&
                     target->player.camera_screen_position.y > -0.8500000238418579 &&
                     target->player.camera_screen_position.y < 0.8500000238418579)) {
                    tag = 1;
                }
                if (tag && TagCharacter(object, target, 1)) {
                    object = target;
                    join = 1;
                    break;
                }
            }
            if (!join) {
                if (VehicleArea == 0) {
                    if (drop_back_in_timer == 0.0f && !force_join) {
                        drop_back_in_timer = DropBackInDelay;
                    }
                    object->flags_ef0 |= 0x200000;
                }
                continue;
            }
        }
        object->flags_1fc_word |= APIOBJECT_FLAG_PLAYER_ACTIVE;
        object->player.hud_icon_timer = 2.0f;
        object->player.input_toggle_hold_time = TOGGLEHOLDTIME;
        NuSound3StopRumble();
        ResetTimer(&JoinInTimer, 0.0f);
        changed = 1;
        if (WORLD->current_level != VADERC_LDATA) {
            PlayerSetCurrentHp(object, (i8)PlayerProgress[index].hitpoints);
        }
        GizForce_ResetLOS(object);
        object->flags_ef0 &= ~0x180000;
        object->tag_reset_timer = 0.0f;
        object->pause_context_state = 0.0f;
        if (MiniCutCam != 2 && VehicleArea == 0) {
            GameCam_Blend(GameCam, 1.0f, 0.0f, 1);
        }
        if (VehicleArea != 0 && object->player.character_context != CHARACTER_CONTEXT_DROP_OUT) {
            StartDropIn(object);
        }
        object->flags_ef0 |= 0x80;
        GameAudio_PlaySfx(0x1f, &object->collision_position, 0, 0);
        drop_back_in_timer = 0.0f;
        force_join = 0;
    }
    if (!(VehicleArea != 0 || CUTSTOPGAME != 0 || MiniCutCam != 0 ||
          (WORLD->current_level == SPEEDERCHASEA_LDATA && disable_narrow_socks == 0) || menu == MENU_SHOP || menu == MENU_CUSTOMISER ||
          menu == MENU_MINIKIT || menu == MENU_SELECT_MODE || menu == MENU_BONUS_MODE || menu == MENU_FREE_PLAY || menu == MENU_MISSIONS)) {
        drop_index = -1;
        for (index = 0; index < 2; ++index) {
            object = Player[index];
            if (object == NULL || object->dead != 0 || object->player.character_context == CHARACTER_CONTEXT_DOOMED ||
                object->player.character_context == CHARACTER_CONTEXT_TECHNO ||
                object->player.character_context == CHARACTER_CONTEXT_BIG_JUMP) {
                continue;
            }
            if (object->flags_ef0 & 0x200000) {
                if ((object->player.camera_screen_position.x > -0.8500000238418579 &&
                     object->player.camera_screen_position.x < 0.8500000238418579 &&
                     object->player.camera_screen_position.y > -0.8500000238418579 &&
                     object->player.camera_screen_position.y < 0.8500000238418579) &&
                    object->player.camera_screen_position.z < 1.0f) {
                    i32 clear_index;
                    for (clear_index = 0; clear_index < 8; ++clear_index) {
                        if (Player[clear_index] != NULL) {
                            Player[clear_index]->flags_ef0 &= ~0x200000;
                        }
                    }
                    continue;
                }
                if (object->player.keep_time >= 2.0f) {
                    continue;
                }
                if ((object->model_draw_result != 0 ||
                     (object->player.camera_screen_position.x < -1.0f || object->player.camera_screen_position.x > 1.0f ||
                      object->player.camera_screen_position.y < -1.0f || object->player.camera_screen_position.y > 1.0f)) &&
                    !(object->player.tag_flags & APIOBJECT_TAG_DISABLED) && !(object->portal_flags & APIOBJECT_CANNOT_DROP_IN)) {
                    drop_back_in_timer = 0.000001f;
                }
            } else if (Player[0] != NULL && (Player[0]->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) && Player[1] != NULL &&
                       (Player[1]->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE)) {
                if (object->player.keep_time >= 2.0f ||
                    (object->model_draw_result == 0 &&
                     (object->player.camera_screen_position.x < -1.0f || object->player.camera_screen_position.x > 1.0f ||
                      object->player.camera_screen_position.y < -1.0f || object->player.camera_screen_position.y > 1.0f))) {
                    drop_index = index;
                }
            }
        }
        if (drop_index != -1 && BonusWinner == -1) {
            drop_back_in_timer = DropBackInDelay;
            DropOut(drop_index, 0, 1, 0);
        }
    }
    return changed;
}
