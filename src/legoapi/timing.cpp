#include <new>
#include "batman.h"
#include "globals.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/core/input/timing.h"
#include "legoapi/lib/hub.h"
#include "legoapi/lib/text.h"
#include "legoapi/menus/core/gamemessages.h"
#include "legoapi/menus/core/panel.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/mission.h"
#include "legoapi/world/missions.h"
#include "legoapi/world/world.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

i32 do_multiframe_update = 0;

void ResetTimer(TIMER *timer, f32 reset_time) {
    timer->last_time_elapsed = reset_time;
    timer->time_elapsed = reset_time;
    timer->time_elapsed_mod_seconds = NuFmod(reset_time, 1.0f);
    timer->update_count = 0;
}

void UpdateTimer(TIMER *timer) {
    timer->last_time_elapsed = timer->time_elapsed;
    timer->time_elapsed += FRAMETIME;
    timer->time_elapsed_mod_seconds += FRAMETIME;

    while (timer->time_elapsed_mod_seconds >= 1.0f) {
        timer->time_elapsed_mod_seconds -= 1.0f;
    }

    if (timer->update_count >= 0xffffffffu) {
        return;
    }

    timer->update_count++;
}

TIMER GamePlayTimer = {0};
i32 app_tbplayerset = 0;
i32 app_tbaiset = 0;
i32 app_tbdrawset = 0;
TIMER PauseTimer = {0};
TIMER BonusTimer = {0};
f32 FRAMETIME = 0;
f32 DEFAULTFRAMETIME = 0;
i32 app_tbgameset = 0;
f32 DEFAULTFPS = 0;
TIMER GlobalTimer = {0};
MAINFRAMECOUNTERS MainFrameCounters = {0};
f32 DoubleScoreTime = 0;
TIMER JoinInTimer = {0};
f32 MAXFRAMETIME = 0;
f32 LevelNameMul = 0.0f;
TIMER GameTimer = {0};
TIMER SuperStoryTimer = {0};
TIMER AreaTimer = {0};
TIMER OverallGamePlayTimer = {0};
TIMER LevelTimer = {0};
f32 LevelNameTime = 0.0f;
i32 PAL = 0;

extern "C" {
    i32 FPSDISPLAY = 0;
    f32 game_pulse = 0.0f;
}
f32 global_pulse = 0.0f;
extern "C" i32 dat_009250e0[2] = {0};

void GameTiming(WORLDINFO *world, f32 *game_time) {
    f32 target;
    f32 time_limit;
    /* Existing PC owner names are reversed: Mul is the countdown, Time the fade. */
    if (LevelNameMul > 0.0f) {
        LevelNameMul -= FRAMETIME;
        target = 1.0f;
    } else {
        target = 0.0f;
    }
    LevelNameTime = SeekLinearF(LevelNameTime, target, FRAMETIME + FRAMETIME);
    if (Paused != 0) {
        if (screendump == 0) {
            UpdateTimer(&PauseTimer);
            if (LevelNameMul < 0.5f) {
                LevelNameMul = 0.5f;
            }
        }
        DoubleScoreTime = 0.0f;
    } else {
        if (game_time != NULL) {
            *game_time += FRAMETIME;
        }
        UpdateTimer(&GameTimer);
        UpdateTimer(&LevelTimer);
        UpdateTimer(&AreaTimer);
        UpdateTimer(&JoinInTimer);
        if (CUTSTOPGAME != 0) {
            DoubleScoreTime = 0.0f;
        } else {
            if (world->current_level != NULL && (world->current_level->flags & LEVEL_GAMEPLAY) != 0 && pause_rndr_on == 0 &&
                (Player[0] != NULL || Player[1] != NULL)) {
                UpdateTimer(&GamePlayTimer);
                UpdateTimer(&OverallGamePlayTimer);
                if (BonusWinner == -1) {
                    UpdateTimer(&BonusTimer);
                }
                if ((world->current_level->flags & LEVEL_SHOW_COIN_TOTAL) != 0) {
                    UpdateTimer(&SuperStoryTimer);
                    if (SuperStoryTimer.time_elapsed > 36000.0f) {
                        ResetTimer(&SuperStoryTimer, 36000.0f);
                    }
                }
                if (world->area != NULL && (world->area->flags & AREAFLAG_MINIKIT) != 0) {
                    if (ChallengeMode == CHALLENGE_RUNNING) {
                        UpdateTimer(&ChallengeTimer);
                        if (Game_AreaSave != NULL && ChallengeTimer.time_elapsed >= Game_AreaSave[world->area_index].challenge_time) {
                            EndChallenge(CHALLENGE_TIME_UP, 1);
                        }
                    } else if (Mission_CurrentState(NULL) == MISSION_STATE_ACTIVE) {
                        time_limit = (f32)MissionSys->active_mission->time;
                        UpdateTimer(&MissionSys->timer);
                        if (MissionSys->timer.time_elapsed >= time_limit && netclient == 0) {
                            EndMission(MissionSys, MISSION_STATE_TIME_UP, 1);
                        }
                    }
                }
            }
            UpdateGameMessages();
            if (DoubleScore != 0 && GetMenuID() == -1) {
                target = 1.0f;
            } else {
                target = 0.0f;
            }
            DoubleScoreTime = SeekLinearF(DoubleScoreTime, target, FRAMETIME);
        }
    }
    UpdateTimer(&GlobalTimer);
    menu_flash = NuFmod(GlobalTimer.time_elapsed_mod_seconds, 0.2f) < 0.1f;
    game_pulse = NuTrigTable[(u16)(NuFmod(GameTimer.time_elapsed_mod_seconds, 0.5f) * 2.0f * 65536.0) >> 1];
    global_pulse = NuTrigTable[(u16)(NuFmod(GlobalTimer.time_elapsed_mod_seconds, 0.5f) * 2.0f * 65536.0) >> 1];
    MainRenderTime = SeekLinearF(MainRenderTime, MainRenderTargetTime, FRAMETIME);
    qrand();
}

void ResetFrameCounters(void) {
    MainFrameCounters.warmup_frame = 0;
    MainFrameCounters.every_frame = -1;
    MainFrameCounters.alternate_frame = -1;
    MainFrameCounters.third_frame = -1;
    MainFrameCounters.fourth_frame = -1;
}

void UpdateFrameCounters(void) {
    if (do_multiframe_update != 0) {
        if (MainFrameCounters.warmup_frame > 0) {
            MainFrameCounters.every_frame = 1;
            MainFrameCounters.alternate_frame = (MainFrameCounters.alternate_frame + 1) & 1;
            if (++MainFrameCounters.third_frame == 3) {
                MainFrameCounters.third_frame = 0;
            }
            MainFrameCounters.fourth_frame = (MainFrameCounters.fourth_frame + 1) & 3;
        } else {
            ++MainFrameCounters.warmup_frame;
        }
        return;
    }

    ResetFrameCounters();
}
