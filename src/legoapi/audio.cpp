#include <new>
#include "batman.h"
#include "gameapi/edptl.h"
#include "globals.h"
#include "legoapi/audio/audio.h"
#include "legoapi/audio/sfx.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/config/cheat.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/items/base/animpacket.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/menus/screens/gamemenuall.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/fx.h"
#include "legoapi/render/light/lighting.h"
#include "legoapi/render/light/surfaces.h"
#include "legoapi/text_tables.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "legogame/game.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numusic/numusic.h"
#include "nu2api/numusic/sfx.h"
#include "nu2api/nusound/nusound.h"
#include <string.h>
#include <stdio.h>
#include "nu2api/nucore/nuvuvec.h"

extern "C" {
    extern const char dat_007615e4[2] = "\n";
}

extern "C" void (*ExtraDieSfxFn)(GAMEOBJECT *);

/* The SDK's inline NuFabs (nufloat.h): a masked copy of the float bits. */
static f32 AudioFabs(f32 f) {
    f32 rv;

    *(i32 *)&rv = *(i32 *)&f & 0x7fffffff;
    return rv;
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {

    i32 GameAudio_GetPlrSfxBits(void *object_ptr) {
        GAMEOBJECT *object = (GAMEOBJECT *)object_ptr;
        if (object != NULL && object->player_controlled) {
            return 1 << object->player_slot;
        }
        return 0;
    }

    f32 ActionMusicStickyTimeout[2] = {1.0f, 6.0f};
    static i32 MusicPlrsUnderAttack = 0;
    i32 PlayersUnderAttack = 0;
    static PC_MUSIC_ACTION_PAIR *ActionPairTab = 0;
    static f32 MusicSwapDelay = 0;
    static i32 MusicPlrsHoldAttack = 0;
    struct nusound_filename_info_s *MusicInfo = 0;
    i32 AreaMusic = 0;
    i32 LevMusicOtherAmbient = 0;
    GAMEAUDIO GameAudioStorage = {0};
    static GAMEAUDIO *GameAudio = &GameAudioStorage;

    void GameAudio_Reset(void) {
        i32 i;

        GameAudio = &GameAudioStorage;
        memset(&GameAudioStorage, 0, sizeof(GameAudioStorage));
        for (i = 0; i < 84; i++) {
            GameAudioStorage.sfx_names[i] = NULL;
            GameAudioStorage.sfx_ids[i] = -1;
        }
    }

    void GameAudio_PlaySfxById(i32 sfx_id, NUVEC *position, i32 flags, i32 volume) {
        if (flags != 0) {
            if (flags == 1 || flags == 3) {
                nusound_special_positions[1] = *position;
                PlaySfxById(sfx_id, &nusound_special_positions[1]);
            }
            if (flags == 2 || flags == 3) {
                nusound_special_positions[2] = *position;
                PlaySfxById(sfx_id, &nusound_special_positions[2]);
            }
        } else {
            PlaySfxById(sfx_id, position);
        }
    }

    void GameAudio_PlaySfx(i32 sfx, NUVEC *position, i32 flags, i32 volume) {
        if ((u32)sfx <= 83) {
            GameAudio_PlaySfxById(GameAudio->sfx_ids[sfx], position, flags, volume);
        }
    }

    void GameAudio_PlaySfxAndSetVolume(i32 sfx, NUVEC *position, f32 volume) {
        if ((u32)sfx <= 0x53) {
            PlaySfxByIdAndSetVolume(GameAudio->sfx_ids[sfx], position, volume);
        }
    }

    i32 GameAudio_GetSfxId(i32 sfx) {
        if ((u32)sfx <= 0x53) {
            return GameAudio->sfx_ids[sfx];
        }
        return -1;
    }

    void GameAudio_AddSfx(i32 code, i32 *ids, i32 *count, i32 capacity) {
        i32 id;
        i32 i;
        if (ids == NULL || count == NULL || *count >= capacity) {
            return;
        }
        if ((u32)code > 83) {
            return;
        }
        id = GameAudio->sfx_ids[code];
        if (id == -1) {
            return;
        }
        for (i = 0; i < *count; ++i) {
            if (ids[i] == id) {
                return;
            }
        }
        ids[*count] = id;
        ++*count;
    }

    void GameAudio_SetActionMusicTimes(f32 initial_delay, f32 hold_time) {
        ActionMusicStickyTimeout[0] = initial_delay;
        ActionMusicStickyTimeout[1] = hold_time;
    }
}

void legoSetMusicVolume(f32 volume) {
    music_man.SetClassVolume(0x23, volume);
}

void legoSetCutVolume(f32 volume) {
    music_man.SetClassVolume(0x10, volume);
}

f32 GameGetMusicVolume(OPTIONSSAVE *options) {
    f32 volume = (f32)options->music_volume / 10.0;
    return (f32)(volume * ((f64)options->master_volume / 10.0));
}

f32 GameSetMusicVolume(OPTIONSSAVE *options) {
    f32 volume = GameGetMusicVolume(options);
    if (options->music_enabled == 0 && WORLD->current_level == TITLES_LDATA) {
        volume = 0.0f;
    }
    music_man.SetClassVolume(0x23, volume);
    return volume;
}

f32 GameSetSoundVolume(OPTIONSSAVE *options) {
    f32 volume = (f32)options->sound_volume / 10.0;
    f32 cut_volume;
    volume = (f32)(volume * ((f64)options->master_volume / 10.0));
    SetSoundVolume(volume);
    cut_volume = 0.85f * (f64)options->master_volume / 10.0;
    music_man.SetClassVolume(0x10, cut_volume);
    return volume;
}

extern "C" {

    void ResetLevSfx(WORLDINFO *world) {
        i32 index;
        for (index = 0; index < 64; ++index) {
            world->level_sfx[index].id = -1;
        }
        world->level_sfx_count = 0;
    }

    void AddLevSfx(WORLDINFO *world, NUVEC *position, char *name, i32 sfx_id) {
        i32 index;

        if (sfx_id == -1 && name != NULL) {
            sfx_id = GetSfxId(name);
        }
        if (sfx_id == -1) {
            return;
        }

        for (index = 0; index < world->level_sfx_count; index++) {
            if (world->level_sfx[index].id == sfx_id) {
                break;
            }
        }
        if (index < world->level_sfx_count) {
            if (world->level_sfx[index].references < 0xff) {
                world->level_sfx[index].references++;
            }
            return;
        }
        if (world->level_sfx_count >= 64) {
            return;
        }
        if (position != NULL) {
            world->level_sfx[world->level_sfx_count].position = *position;
        } else {
            world->level_sfx[world->level_sfx_count].position = APIObjectZeroMomentumPC;
        }
        world->level_sfx[world->level_sfx_count].id = (i16)sfx_id;
        world->level_sfx[world->level_sfx_count].references = 1;
        world->level_sfx_count++;
    }

    i32 TerrainLastChatterSfx = -1;
    i32 dat_008020c4[3] = {-1, -1, -1};

    void ChatterSfx(GAMEOBJECT *object, i32 sound, f32 interval) {
        if (TerrainChatterWait <= 0.0f && ParticlesPerSecond(2.0f, FRAMETIME) > 0 && object->dead == 0 &&
            object->player.character_context == CHARACTER_CONTEXT_NONE) {
            if (sound != TerrainLastChatterSfx || !(interval > 0.0f)) {
                PlaySfxById(sound, &object->collision_position);
                TerrainChatterWait = (f32)(qrand() * (f64)(1.0f / 65535.0f) * 2.0 + 3.0);
                TerrainLastChatterSfx = sound;
            } else {
                TerrainChatterWait = interval;
                TerrainLastChatterSfx = -1;
            }
        }
    }

    void LevChatterSfx(char *name, NUVEC *position) {
        if (TerrainChatterWait <= 0.0f && qrand() < 0x400) {
            PlaySfx(name, position);
            TerrainChatterWait = (f32)(qrand() * (1.0f / 65535.0f) * 2.0 + 3.0);
        }
    }

    void EngineNoiseCode(GAMEOBJECT *object, i32 silent) {
        PLAYERCHARACTERCONFIG *character = object->character_data->game_character;
        i32 sfx_id = character->sfx_engine;
        f32 target;
        f32 volume;
        f32 pitch;
        if (sfx_id == -1) {
            return;
        }
        target = 0.0f;
        if (silent == 0) {
            if (object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) {
                target = AudioFabs(object->player.speed_boost);
            } else {
                target = object->velocity_magnitude / character->run_speed;
            }
            if (target > 1.0f) {
                target = 1.0f;
            }
        }
        object->player.engine_level = SeekLinearF(object->player.engine_level, target, FRAMETIME * .5);
        volume = object->player.engine_level * .5 + .5;
        if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
            volume = (f32)((f64)volume * (f64).6f);
        }
        pitch = (f32)((f64)object->player.engine_level * (f64).4f + (f64).6f) + (((f64)object->object_id / 63.0) * (f64).05f - (f64).025f);
        pitch = (f32)(((f64)qrand() * (f64)1.5259022e-5f * (f64).03f + (f64).985f) * (f64)pitch);
        PlaySfxByIdAndSetVolumeAndPitch(sfx_id, &object->collision_position, volume, pitch);
    }
}

void PlayJumpSfx(GAMEOBJECT *object, i32 type) {
    i32 sfx;
    u32 flags = object->character_data->model_flags;
    if ((flags & CHARACTER_MODEL_ASTROMECH) != 0) {
        sfx = GameAudio->sfx_ids[1];
    } else if ((flags & CHARACTER_MODEL_JEDI) != 0) {
        switch (type) {
            case 0:
                sfx = GameAudio->sfx_ids[2];
                break;
            case 1:
                sfx = GameAudio->sfx_ids[3];
                break;
            case 3:
                sfx = GameAudio->sfx_ids[4];
                break;
            case 4:
                sfx = GameAudio->sfx_ids[5];
                break;
            case 2:
                sfx = GameAudio->sfx_ids[6];
                break;
            default:
                return;
        }
    } else {
        sfx = GameAudio->sfx_ids[0];
    }
    if (sfx != -1) {
        if ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0 && (object->portal_flags & APIOBJECT_BOSS) == 0) {
            PlaySfxByIdAndSetVolume(sfx, &object->lower_position, 0.5f);
        } else {
            PlaySfxById(sfx, &object->lower_position);
        }
    }
}

extern "C" {

    void PlayLandSfx(GAMEOBJECT *object, i32 type, i32 ignored) {
        i32 sfx;
        i32 alternate;
        if (type == 1) {
            if ((object->character_data->model_flags & CHARACTER_MODEL_JEDI) == 0) {
                return;
            }
            sfx = GameAudio->sfx_ids[11];
        } else if (type == 2) {
            sfx = GameAudio->sfx_ids[12];
        } else if (type == 3) {
            sfx = GameAudio->sfx_ids[13];
        } else if (type == 4) {
            sfx = GameAudio->sfx_ids[14];
        } else {
            if (object->is_underwater != 0 || object->water_intersects != 0) {
                return;
            }
            alternate = WorldInfo_CurrentlyActive()->current_level->flags & LEVEL_METAL;
            if ((object->character_data->model_flags & CHARACTER_MODEL_DROID) != 0) {
                if (alternate) {
                    sfx = GameAudio->sfx_ids[10];
                } else {
                    sfx = GameAudio->sfx_ids[9];
                }
            } else {
                if (type != 0) {
                    return;
                }
                if (alternate) {
                    sfx = GameAudio->sfx_ids[8];
                } else {
                    sfx = GameAudio->sfx_ids[7];
                }
            }
        }
        if (sfx != -1) {
            if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 || (object->portal_flags & APIOBJECT_BOSS) != 0) {
                PlaySfxById(sfx, &object->lower_position);
            } else {
                PlaySfxByIdAndSetVolume(sfx, &object->lower_position, 0.5f);
            }
        }
    }

    void PlayFootStepSfx(GAMEOBJECT *object) {
        i32 on_platform;
        i8 surface;
        i32 sound;
        i32 alternate;
        CHARACTERANIM_CONFIG *config;
        ANIMPACKET *packet = &object->anim_packet;
        if (object->terrain_platform_id != -1 || object->supporting_platform_id != -1 ||
            ((surface = object->floor_surface) != -1 && (TerSurface[surface].flags & TERSURFACE_REFLECTIVE) != 0)) {
            on_platform = 1;
        } else {
            on_platform = 0;
        }
        if (object->character_data->game_character->sfx_footstep != -1) {
            sound = object->character_data->game_character->sfx_footstep;
        } else {
            i32 (*override_footstep)(GAMEOBJECT *, i32) = GameAudio->override_footstep_fn;
            if (override_footstep == NULL || (sound = override_footstep(object, on_platform)) == -1) {
                if (object->is_underwater == 0 && object->water_intersects == 0) {
                    alternate = WorldInfo_CurrentlyActive()->current_level->flags & LEVEL_METAL;
                    if ((object->character_data->model_flags & CHARACTER_MODEL_DROID) != 0) {
                        if (alternate) {
                            sound = GameAudio->sfx_ids[0x12];
                        } else {
                            sound = GameAudio->sfx_ids[0x11];
                        }
                    } else {
                        if (alternate) {
                            sound = GameAudio->sfx_ids[0x10];
                        } else {
                            sound = GameAudio->sfx_ids[0x0f];
                        }
                    }
                } else {
                    sound = GameAudio->sfx_ids[0x13];
                }
            }
        }
        if (sound != -1) {
            if ((object->flags_1fc_word & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 || (object->portal_flags & APIOBJECT_BOSS) != 0) {
                PlaySfxById(sound, &object->lower_position);
            } else {
                PlaySfxByIdAndSetVolume(sound, &object->lower_position, 0.5f);
            }
        }
        if (packet->blending == 0 && packet->animation_index != ACTION_NONE) {
            config = object->character_model->animation_configs[packet->animation_index];
            if (config != NULL) {
                if ((config->flags & CHARANIM_FOOTSTEPS_JUDDER) != 0) {
                    GameCam_Judder(GameCam, -0.25f, 0, &object->collision_position);
                    NewRumbleAllPlayers(0.6f, 0.0f, 0, 0);
                } else if ((config->flags & CHARANIM_FOOTSTEPS_SHAKE) != 0 && VehicleArea == 0) {
                    GameCam_NewShake(GameCam, 0.5f, 0.5f, 1.0f);
                    NewRumbleAllPlayers(0.5f, 0.0f, 0, 0);
                }
            }
        }
    }

    void PlayGruntSfx(GAMEOBJECT *object) {
        CHARACTERDATA *character = object->character_data;
        i32 sfx;
        if (character->game_character->sfx_grunt != -1) {
            sfx = character->game_character->sfx_grunt;
        } else {
            if (character->model_flags &
                (CHARACTER_MODEL_DROID | CHARACTER_MODEL_VEHICLE | CHARACTER_MODEL_MINIKIT | CHARACTER_MODEL_BEAST)) {
                return;
            }
            if (object->flags_ef4 & APIOBJECT_GIRL) {
                sfx = GameAudio->sfx_ids[0x14];
            } else {
                sfx = GameAudio->sfx_ids[0x15];
            }
        }
        if (sfx != -1) {
            PlaySfxById(sfx, &object->collision_position);
        }
    }

    void PlayHurtSfx(GAMEOBJECT *object) {
        CHARACTERDATA *character = object->character_data;
        i32 sfx;
        if (character->game_character->sfx_hurt != -1) {
            sfx = character->game_character->sfx_hurt;
        } else {
            if (character->model_flags &
                (CHARACTER_MODEL_DROID | CHARACTER_MODEL_VEHICLE | CHARACTER_MODEL_MINIKIT | CHARACTER_MODEL_BEAST)) {
                goto extra;
            }
            if (object->flags_ef4 & APIOBJECT_GIRL) {
                sfx = GameAudio->sfx_ids[0x16];
            } else {
                sfx = GameAudio->sfx_ids[0x17];
            }
        }
        if (sfx != -1) {
            PlaySfxById(sfx, &object->collision_position);
        }
    extra:
        if (ExtraHurtSfxFn != NULL) {
            ExtraHurtSfxFn(object);
        }
    }
}

extern "C" void PlayDieSfx(GAMEOBJECT *object) {
    i32 sfx;
    if (object->character_data->game_character->sfx_die != -1) {
        sfx = object->character_data->game_character->sfx_die;
    } else if ((object->character_data->game_character->flags_090 & CHARACTER_RUNTIME_CANNON) != 0) {
        sfx = GameAudio->sfx_ids[0x18];
    } else if ((object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) != 0) {
        sfx = GameAudio->sfx_ids[0x18];
    } else if ((object->character_data->model_flags & CHARACTER_MODEL_MINIKIT) != 0) {
        sfx = GameAudio->sfx_ids[0x19];
    } else if ((object->character_data->model_flags & CHARACTER_MODEL_DROID) != 0) {
        sfx = GameAudio->sfx_ids[0x1a];
    } else if ((object->character_data->model_flags & CHARACTER_MODEL_BEAST) != 0) {
        sfx = -1;
    } else if ((object->flags_ef4 & APIOBJECT_GIRL) != 0) {
        sfx = GameAudio->sfx_ids[0x1b];
    } else {
        sfx = GameAudio->sfx_ids[0x1c];
    }
    if (sfx != -1) {
        PlaySfxById(sfx, &object->collision_position);
    }
    if (ExtraDieSfxFn != NULL) {
        ExtraDieSfxFn(object);
    }
}

extern "C" void PlaySabreSfx(char *name, GAMEOBJECT *object, NUVEC *position, i32 unused) {
    u8 player = object->player_slot;
    i32 bits = 0;
    if (player == 0xff && WORLD->rooms_visible_ptr[object->portal_room] == 0) {
        return;
    }
    if (object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) {
        bits = 1 << player;
    }
    if (name != NULL) {
        i32 sfx = GetSfxId(name);
        if (position == NULL) {
            position = &object->collision_position;
        }
        PlaySfxById(sfx, position);
    } else {
        i16 sfx = object->character_data->game_character->sfx_sabre;
        if (sfx != -1) {
            GameAudio_PlaySfxById(sfx, &object->collision_position, bits, 1);
        } else {
            PlaySfxById(GameAudio->sfx_ids[0x40], &object->collision_position);
        }
    }
}

extern "C" {

    void AddLevelSfxFromName(char *name, i32 *ids, i32 *count, i32 capacity) {
        i32 id;
        i32 i;
        if (ids == NULL || count == NULL || *count >= capacity) {
            return;
        }
        id = GetSfxId(name);
        if (id == -1) {
            return;
        }
        for (i = 0; i < *count; ++i) {
            if (ids[i] == id) {
                return;
            }
        }
        ids[*count] = id;
        ++*count;
    }

    void AddLevelSfxFromId(i32 id, i32 *ids, i32 *count, i32 capacity) {
        i32 i;
        if (ids == NULL || count == NULL || *count >= capacity || id == -1) {
            return;
        }
        for (i = 0; i < *count; ++i) {
            if (ids[i] == id) {
                return;
            }
        }
        ids[*count] = id;
        ++*count;
    }

    void UpdateLevelSfx(WORLDINFO *world, i32 paused) {
        i32 (*check_reverb)(void);
        SfxBitsRestore(&CurrentSFXTAB);
        if (paused == 0 && (check_reverb = GameAudio->check_reverb_fn) != NULL && check_reverb() != 0) {
            NuSound3SetReverb(1);
        } else {
            NuSound3SetReverb(0);
        }
        if (paused == 0 && CUTSTOPGAME == 0 && world->current_level->sfx_ambient != -1) {
            PlaySfxById(world->current_level->sfx_ambient, NULL);
        }
    }
}
extern "C" {
    static i32 MusicRestoreTrack = 0;
    i32 RepeatSfxQueueHead = 0;
    i32 LevMusicAmbient = 0;
    static i32 MusicFindCut = 0;
    i32 LevMusicOtherAction = 0;
    i32 MusicOther = 0;
    static i32 MusicSeekIndex = 0;
    static i32 MusicActiveReset = 0;
    REPEAT_SFX_ENTRY RepeatSfxQueue[32] = {0};
    SoundTable CurrentSFXTAB = {0};
    i32 dat_00924de0 = 0;
    static i16 *AmbientPairTab = 0;
    i32 LevMusicAction = 0;
    i32 (*SetSoundFadeDistCallBackFn)(WORLDINFO *) = NULL;
    static i32 sticky_attack = 0;
    static f32 sticky_attack_time = 0;
    i32 (*GameAudio_ActionMusicFn)(void) = NULL;
    f32 TerrainChatterWait = 0;
    void (*ExtraHurtSfxFn)(GAMEOBJECT *) = 0;
    void (*ExtraDieSfxFn)(GAMEOBJECT *) = 0;
}
static i32 ticktock = 0;
extern "C" {
    i32 BeenAttacked = 0;
    static i32 MusicInside = 0;
    i32 (*CheckMusicOtherFn)(void) = NULL;
}
NuMusic music_man;

void TickTockSfx(void) {
    if (ticktock != 0) {
        PlaySfxById(GameAudio->sfx_ids[0x1d], NULL);
        ticktock = 0;
    } else {
        PlaySfxById(GameAudio->sfx_ids[0x1e], NULL);
        ticktock = 1;
    }
}

static void RepeatSfxClear(REPEAT_SFX_ENTRY *entry) {
    memset(entry, 0, sizeof(REPEAT_SFX_ENTRY));
    entry->state = 0;
}

extern "C" void ResetRepeatSfx(void) {
    i32 i;
    memset(RepeatSfxQueue, 0, sizeof(RepeatSfxQueue));
    RepeatSfxQueueHead = 0;
    for (i = 0; i < 32; ++i) {
        RepeatSfxQueue[0].sfx_id = -1;
    }
}

void PlayRepeatSfx(char *name, i32 sfx_id, f32 start_delay, char play_count, f32 repeat_delay, NUVEC *position) {
    if (play_count == 1 && start_delay == 0.0f) {
        if (sfx_id != -1) {
            PlaySfxById(sfx_id, position);
        } else {
            PlaySfx(name, position);
        }
        return;
    }

    if (start_delay > 0.0f) {
        RepeatSfxQueue[RepeatSfxQueueHead].state = 1;
    } else {
        RepeatSfxQueue[RepeatSfxQueueHead].state = 2;
    }

    if (sfx_id == -1) {
        sfx_id = GetSfxId(name);
    }
    RepeatSfxQueue[RepeatSfxQueueHead].sfx_id = (i16)sfx_id;
    RepeatSfxQueue[RepeatSfxQueueHead].start_delay = start_delay;
    RepeatSfxQueue[RepeatSfxQueueHead].play_count = play_count;
    RepeatSfxQueue[RepeatSfxQueueHead].repeat_delay = repeat_delay;
    RepeatSfxQueue[RepeatSfxQueueHead].position = position;
    RepeatSfxQueueHead = (RepeatSfxQueueHead + 1) & 0x1f;
}

void UpdateRepeatSfx(void) {
    REPEAT_SFX_ENTRY *entry = RepeatSfxQueue;
    i32 index;
    for (index = 0; index < 32; ++index, ++entry) {
        switch (entry->state) {
            case 1:
                if (entry->start_delay > 0.0f) {
                    entry->start_delay -= FRAMETIME;
                } else {
                    entry->state = 2;
                }
                break;
            case 3:
                if (entry->start_delay > 0.0f) {
                    entry->start_delay -= FRAMETIME;
                } else {
                    entry->state = 2;
                }
                break;
            case 2:
                PlaySfxById(entry->sfx_id, entry->position);
                --entry->play_count;
                if (entry->play_count > 0) {
                    entry->start_delay = entry->repeat_delay;
                    entry->state = 3;
                } else {
                    RepeatSfxClear(entry);
                }
                break;
        }
    }
}

extern "C" void SetSoundFadeDist(WORLDINFO *world, OPTIONSSAVE *options) {
    options->sound_volume = 8;
    options->music_volume = 6;
    if (SetSoundFadeDistCallBackFn == NULL || SetSoundFadeDistCallBackFn(world) == 0) {
        if (VehicleArea != 0) {
            nusound_fade_start = 10.0f;
            nusound_fade_end = 80.0f;
        } else {
            nusound_fade_start = 2.0f;
            nusound_fade_end = 15.0f;
        }
    }
    GameSetSoundVolume(options);
    GameSetMusicVolume(options);
}

extern "C" {

    void NewAreaMusicChanges(void) {
        BeenAttacked = 0;
    }

    i32 ActionFromQuiet(i32 quiet_index) {
        i32 index;
        if (quiet_index == -1) {
            return -1;
        }
        for (index = 0; ActionPairTab[index].quiet_id != -1; ++index) {
            if (ActionPairTab[index].quiet_id == quiet_index) {
                return ActionPairTab[index].action_id;
            }
        }
        return -1;
    }

    i32 AmbientFromQuiet(i32 quiet_index) {
        i32 pair_index;

        if (quiet_index == -1) {
            return -1;
        }

        for (pair_index = 0; AmbientPairTab[pair_index * 2] != -1; pair_index++) {
            if (AmbientPairTab[pair_index * 2] == quiet_index) {
                return AmbientPairTab[pair_index * 2 + 1];
            }
        }
        return -1;
    }

    i32 GetMusicIndex(char *name, struct nusound_filename_info_s *table, i32 fallback) {
        return -1;
    }
}

extern "C" nusound_filename_info_s *ConfigureMusic(char *ignored_file, VARIPTR *cursor, VARIPTR *end) {
    nusound_filename_info_s *files;
    VARIPTR buffer;
    music_man.Initialise("audio\\music.cfg", NULL, cursor, *end);
    music_man.GetSoundFiles(&files, NULL);
    SfxMusicExtension = ".mib";
    buffer.addr = (cursor->addr + 3) & ~3u;
    *buffer.i32_ptr = 0;
    buffer.addr += offsetof(MUSIC_PAIR_ARENA, action_first);
    *buffer.i16_ptr = -1;
    ActionPairTab = (PC_MUSIC_ACTION_PAIR *)buffer.void_ptr;
    buffer.addr += offsetof(MUSIC_PAIR_ARENA, ambient_first) - offsetof(MUSIC_PAIR_ARENA, action_first);
    *buffer.i16_ptr = -1;
    AmbientPairTab = buffer.i16_ptr;
    buffer.addr += sizeof(MUSIC_PAIR_ARENA) - offsetof(MUSIC_PAIR_ARENA, ambient_first);
    *cursor = buffer;
    return files;
}

static i32 MusicActive = -1;
static i32 MusicOnFlag = 1;
static i32 CurrentMusicPair_Quiet = -1;
static i32 last_currentmusicpair_quiet = -1;

extern "C" void GamePlayMusic(LEVELDATA *level, i32 check, OPTIONSSAVE *options) {
    i32 other = MusicOther;
    i32 music_other;

    last_currentmusicpair_quiet = CurrentMusicPair_Quiet;
    MusicOther = 0;
    if (NOSOUND != 0 || NOMUSIC != 0) {
        return;
    }
    if (CheckMusicOtherFn != NULL) {
        music_other = CheckMusicOtherFn();
    } else {
        music_other = 0;
    }
    MusicOther = music_other;
    if (check != 0) {
        if (music_other == other) {
            return;
        }
    } else {
        sticky_attack_time = 0.0f;
        sticky_attack = MusicActiveReset;
    }

    music_man.SelectTrackByHandle(1, level->music_tracks[0][music_other]);
    music_man.SelectTrackByHandle(2, level->music_tracks[1][MusicOther]);
    music_man.SelectTrackByHandle(0x20, level->music_tracks[2][MusicOther]);

    if (options->music_enabled == 0) {
        music_man.PlayTrack(0x20);
        return;
    }
    if (sticky_attack != 0) {
        if (music_man.GetTrackHandle(2, NULL) != -1) {
            music_man.PlayTrack(2);
        } else if (music_man.GetTrackHandle(1, NULL) != -1) {
            music_man.PlayTrack(1);
        } else {
            music_man.PlayTrack(0x20);
        }
    } else {
        if (music_man.GetTrackHandle(1, NULL) != -1) {
            music_man.PlayTrack(1);
        } else if (music_man.GetTrackHandle(2, NULL) != -1) {
            music_man.PlayTrack(2);
        } else {
            music_man.PlayTrack(0x20);
        }
    }
}

extern "C" i32 fun_00548c30() {
    return 0;
}

extern "C" void ProcessMusicChanges(LEVELDATA *level, OPTIONSSAVE *options) {
    if (GameAudio_ActionMusicFn != NULL) {
        MusicActiveReset = GameAudio_ActionMusicFn();
    } else {
        if (DoubleScore != 0) {
            MusicActiveReset = 1;
        } else if (Cheat_PowerUpActive(-1) != 0) {
            MusicActiveReset = 1;
        } else if (Player[0] != NULL && (Player[0]->ai_packet.opponent != NULL || (Player[0]->ai_packet.nearest_opponent != NULL &&
                                                                                   Player[0]->ai_packet.nearest_opponent->dead == 0 &&
                                                                                   Player[0]->ai_packet.nearest_opponent_metric < 3.0f))) {
            MusicActiveReset = 1;
        } else if (Player[1] != NULL && (Player[1]->ai_packet.opponent != NULL || (Player[1]->ai_packet.nearest_opponent != NULL &&
                                                                                   Player[1]->ai_packet.nearest_opponent->dead == 0 &&
                                                                                   Player[1]->ai_packet.nearest_opponent_metric < 3.0f))) {
            MusicActiveReset = 1;
        } else {
            MusicActiveReset = 0;
        }
    }
    if (CheckMusicOtherFn != NULL) {
        MusicOther = CheckMusicOtherFn();
    } else {
        MusicOther = 0;
    }
    if (Paused == 0 && sticky_attack_time > 0.0f) {
        sticky_attack_time -= FRAMETIME;
    }
    if (sticky_attack != MusicActiveReset && sticky_attack_time <= 0.0f) {
        sticky_attack = MusicActiveReset;
        sticky_attack_time = ActionMusicStickyTimeout[MusicActiveReset];
    }
    if (CutStopInfo != NULL) {
        CUTINFO *cut = CutStopInfo;
        if (cut->skip_level != -1 && (LDataList[cut->skip_level].flags & LEVEL_CONFIG_LOADED) != 0) {
            level = &LDataList[cut->skip_level];
        }
    }
    music_man.SelectTrackByHandle(1, level->music_tracks[0][MusicOther]);
    music_man.SelectTrackByHandle(2, level->music_tracks[1][MusicOther]);
    music_man.SelectTrackByHandle(0x20, level->music_tracks[2][MusicOther]);
    if (options->music_enabled == 0) {
        music_man.PlayTrack(0x20);
    } else if (sticky_attack != 0) {
        if (music_man.GetTrackHandle(2, NULL) != -1) {
            music_man.PlayTrack(2);
        } else if (music_man.GetTrackHandle(1, NULL) != -1) {
            music_man.PlayTrack(1);
        } else {
            music_man.PlayTrack(0x20);
        }
    } else {
        if (music_man.GetTrackHandle(1, NULL) != -1) {
            music_man.PlayTrack(1);
        } else if (music_man.GetTrackHandle(2, NULL) != -1) {
            music_man.PlayTrack(2);
        } else {
            music_man.PlayTrack(0x20);
        }
    }
    music_man.Process(FRAMETIME);
}

extern "C" void MusicClearAll() {
    MusicPlrsUnderAttack = 0;
    MusicActiveReset = 0;
    MusicActive = -1;
    sticky_attack_time = 0.0f;
    MusicSwapDelay = 0.0f;
    MusicSeekIndex = 0;
    PlayersUnderAttack = 0;
    MusicInside = 0;
    MusicFindCut = 0;
    MusicRestoreTrack = 0;
    MusicOnFlag = 1;
    MusicPlrsHoldAttack = 0;
    CurrentMusicPair_Quiet = -1;
}

extern "C" {

    void SfxCheckMusicOnOff(OPTIONSSAVE *options) {
    }

    void UpdateBackgroundMusic(void) {
    }

    void SetBackgroundMusic(i32 track) {
    }

    void GameAudio_Init(GAMEAUDIO *audio) {
        i32 i;
        GameAudio = audio;
        for (i = 0; i < 84; ++i) {
            GameAudio->sfx_ids[i] = (i16)GetSfxId(GameAudio->sfx_names[i]);
        }
        MenuRegisterSoundFX(GameAudio->sfx_ids[0x2f], GameAudio->sfx_ids[0x30], GameAudio->sfx_ids[0x31], GameAudio->sfx_ids[0x32]);
    }
}
