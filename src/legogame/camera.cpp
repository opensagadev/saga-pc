#include <new>
#include "batman.h"
#include "decomp.h"
#include "gameapi/edtools/edui.h"
#include "gameapi/gui/apimenu.h"
#include "globals.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion.h"
#include "legoapi/characters/motion/camera.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/core/config/cheat.h"
#include "legoapi/core/input/gamepads.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/core/input/timer.h"
#include "legoapi/core/net/netplay.h"
#include "legoapi/cutscenes/cutscenes.h"
#include "legoapi/cutscenes/gcutscn.h"
#include "legoapi/cutscenes/minicamcut.h"
#include "legoapi/gizmo/base/gizmo.h"
#include "legoapi/gizmo/object/gizmoblowups.h"
#include "legoapi/gizmos/object/newblowup.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/items/objects/game_obj.h"
#include "legoapi/items/objects/grabber.h"
#include "legoapi/items/objects/gameobjects.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/lib/camera.h"
#include "legoapi/lib/hub.h"
#include "legoapi/lib/text.h"
#include "legoapi/menus/core/hint.h"
#include "legoapi/menus/screens/shop.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/misc/utilities.h"
#include "legoapi/props/doors/door.h"
#include "legoapi/props/objects/techno.h"
#include "legoapi/props/system/socksys.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/render/fx/edsplines.h"
#include "legoapi/world/area.h"
#include "legoapi/world/level.h"
#include "legoapi/world/levels.h"
#include "legoapi/world/levels/episodeI.h"
#include "legoapi/gizmo/object/gizbuildit.h"
#include "legoapi/gizmos/transport/teleport.h"
#include "legoapi/world/levels/episodeII.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "legogame/pcbatman.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nuspline.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"
#include "legoapi/gizmos/transport/grapples.h"
#include "legoapi/menus/screens/customise.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" {
    extern NUMTX CutCamMtx;
    extern f32 CamStopBlend;
    extern NUVEC GunshipAOffset;
    extern f32 testmovef;
    extern f32 CamTitlesSplineEnd;
    extern f32 CamTitlesBonusTime;
    extern f32 CamShopBlendTime;
    extern f32 CamNewGameDuration;
    extern f32 CamPodSprintStartDist;
    extern f32 CamPodSprintEndDist;
    extern f32 CamPodSprintHeight;
    extern f32 CamPodSprintRollScale;
    extern f32 CamPodSprintAngleSeek;
    extern f32 CamPodShakeScale;
    extern f32 CamWalkerRadius;
    extern f32 CamWalkerLift;
    extern f32 CamDewbackRadius;
    extern f32 CamDewbackLift;
    i32 SockSysCamera(SOCKSYS *sock_sys, struct nuvec_s *fallback_camera_position, i32 socket_changed,
                      struct nuvec_s *player_camera_positions, struct nuvec_s *player_positions, i32 player_count,
                      struct sockposition_s *camera_socket_position, struct nuvec_s *camera_position, struct nuvec_s *camera_target,
                      f32 *overlap_blend, f32 *position_seek, f32 *angle_seek, f32 *camera_shake, f32 *separation_scale);
}

/* The SDK's inline NuFabs (nufloat.h): a masked copy of the float bits. */
static f32 CameraFabs(f32 f) {
    f32 rv;

    *(i32 *)&rv = *(i32 *)&f & 0x7fffffff;
    return rv;
}

/* Signed difference of two 16-bit angles, in -0x8000..0x7fff. */
static i32 CameraVuAngleDifference(i32 from, i32 to) {
    i32 difference = (from - to) & 0xffff;
    if (difference >= 0x8000) {
        difference -= 0x10000;
    }
    return difference;
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static void PlayerCamPos(GAMEOBJECT *object, NUVEC *position, NUVEC *reference) {
    f32 height = (object->character_data->top + object->character_data->bottom) * object->character_data->model_scale * 0.5f;
    WORLDINFO *world = WorldInfo_CurrentlyActive();
    NUVEC direction;
    NUVEC focus;
    NUVEC look;
    NUVEC *target;
    if ((object->dead != 0 || object->player.character_context == CHARACTER_CONTEXT_DOOMED) &&
        (WORLD->current_level->flags & LEVEL_IN_SPACE) == 0) {
        if (object->dead != 0) {
            *position = object->position;
        } else {
            *position = object->previous_position;
        }
        position->y += height;
        if (VehicleArea != 0 && (object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 && object->invulnerable_timer > 0.0f) {
            f32 blend = 1.0f - object->invulnerable_timer * 0.5f;
            if (blend < 0.5f) {
                blend = NU_SIN_LUT((blend * 2.0f) * 16384.0f);
            } else {
                blend = 1.0f - (1.0f - (NU_SIN_LUT((blend - 0.5f) * 2.0f * 32768.0f + 16384.0f) + 1.0f) * 0.5f);
            }
            position->x += object->velocity.x * blend;
            position->z += object->velocity.z * blend;
        }
        return;
    }
    target = NULL;
    if (object->player.character_context == CHARACTER_CONTEXT_TELEPORT && object->player.teleport != NULL &&
        (object->player.teleport->flags & TELEPORT_HACKY_CAM) != 0) {
        NUVEC *start = &object->player.teleport->path->pts[0];
        NUVEC *end = &object->player.teleport->path->pts[3];
        f32 scale;
        NuVecSub(&direction, start, end);
        NuVecSub(&focus, start, &object->position);
        scale = 1.0f / NuVecMagVU0(&direction);
        direction.x = CameraFabs(end->x - start->x) * scale;
        direction.y = CameraFabs(end->y - start->y) * scale;
        direction.z = CameraFabs(end->z - start->z) * scale;
        position->x = start->x - direction.x * focus.x;
        position->y = start->y - direction.y * focus.y;
        position->z = start->z - direction.z * focus.z;
        return;
    }
    position->x = object->position.x;
    position->y = object->position.y + height;
    position->z = object->position.z;
    if (object->cable != NULL && object->cable->target != NULL) {
        target = &object->cable->target->collision_position;
    }
    switch (object->player.character_context) {
        case CHARACTER_CONTEXT_FORCE:
            if (object->gizforce_target != NULL) {
                target = &object->gizforce_target->position;
            }
            break;
        case CHARACTER_CONTEXT_FORCE_PUSH:
            if (object->player.force_target != NULL) {
                target = &object->player.force_target->collision_position;
            }
            break;
        case CHARACTER_CONTEXT_FORCE_DEFLECT:
            if (object->player.force_part != NULL && (object->player.force_part->active & PART_IN_USE) != 0) {
                target = &object->player.force_part->position;
            }
            break;
        case CHARACTER_CONTEXT_BUILD_IT:
            if (object->player.buildit != NULL) {
                target = &object->player.buildit->position;
            }
            break;
        case CHARACTER_CONTEXT_TECHNO:
            target = Technos_TgtPos(object->player.techno);
            if (target != NULL) {
                NuVecSub(&direction, target, &object->position);
                NuVecScale(&direction, &direction, object->player.techno->scale);
                NuVecAdd(&direction, &direction, &object->position);
                *position = direction;
                target = NULL;
            }
            break;
        case CHARACTER_CONTEXT_PUSH_OBSTACLE:
            if (object->player.push_obstacle != NULL) {
                target = &object->player.push_obstacle->evaluated_position;
            }
            break;
        case CHARACTER_CONTEXT_GRAPPLE:
            if (Grapple_LookAtPos(object, &look) != 0) {
                target = &look;
            }
            break;
    }
    if ((object->id == id_GRABCONTROL || object->id == id_GRABR2CONTROL) && world->grabber != NULL) {
        GRABBER *grabber = world->grabber;
        focus.x = (world->grabber->grab_position.x + position->x) * 0.5f;
        focus.y = position->y;
        focus.z = (grabber->grab_position.z + position->z) * 0.5f;
        target = &focus;
    }
    if (target != NULL) {
        CentreTwoPlayerCamera(position, position, target, reference);
    }
}

f32 CamStopBlend = 1.0f;
f32 CamTitlesSplineEnd = 0.95f;
static NUVEC GunshipAOffset = {12.0f, 22.5f, -12.0f};
f32 CamTitlesBonusTime = 51.0f;
f32 CamShopBlendTime = 1.0f;
f32 CamNewGameDuration = 10.0f;
i32 movegamecamera_forcesock = -1;
f32 testmovef = 0.005f;
f32 CamPodSprintStartDist = 12.0f;
f32 CamPodSprintEndDist = 2.0f;
f32 CamPodSprintHeight = 0.65f;
f32 CamPodSprintRollScale = 0.6f;
f32 CamPodSprintAngleSeek = 7.0f;
f32 CamPodShakeScale = 2.0f;
VIEWCAM ViewCam = {0, {1000000000.0f, 0.0f, 0.0f}, -8192, -29500, 2.66f, 0.0f, 120.0f, 0x43480000, NULL};
f32 CamWalkerRadius = 5.0f;
f32 CamWalkerLift = 4.0f;
f32 CamDewbackRadius = 5.0f;
f32 CamDewbackLift = 1.5f;

extern "C" {
    NARROWSOCKEXCEPTION NarrowSockExceptionsLsw[4] = {
        {"deathstarbattle_d", -1, 1, 67.5f, 999.0f},
        {"deathstar2battle_b", -1, 0, 67.5f, 999.0f},
        {"deathstar2battle_c", -1, 0, 30.0f, 999.0f},
        {NULL, 0, 0, 0.0f, 0.0f},
    };
}

void ViewCamSetActive(i32 mode, GAMEPAD *gamepad) {
    if (player != NULL) {
        ViewCam.mode = mode;
        if (mode != 0) {
            ViewCam.gamepad = gamepad;
            ViewCam.target = player->collision_position;
        } else {
            ViewCam.gamepad = NULL;
        }
    }
}

i32 ViewCamGetMode(void) {
    return ViewCam.mode;
}

GAMEPAD *ViewCamGetGamePad(void) {
    return ViewCam.gamepad;
}

NUVEC *ViewCamGetTgt(void) {
    return &ViewCam.target;
}

void ViewCamDraw(void) {
}

static void PlayersCamLookPos(NUVEC *target, NUVEC *reference) {
    NUVEC focus;
    i32 count;
    i32 i;
    target->x = target->y = target->z = 0.0f;
    count = 0;
    for (i = 0; i < 2; i++) {
        GAMEOBJECT *object = Player[i];
        if (object != NULL && ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 || LookAtBoth != 0)) {
            PlayerCamPos(object, &focus, reference);
            NuVecAdd(target, target, &focus);
            count++;
        }
    }
    if (count > 0) {
        NuVecScale(target, target, 1.0f / (f32)count);
    }
}

void UpdatePlayerCameraOcclusion(void) {
    if (!VehicleArea) {
        i32 i;
        for (i = 0; i < 2; i++) {
            GAMEOBJECT *object = Player[i];
            if (object == NULL || (object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0) {
                continue;
            }
            if (FadeSys.GetFade() != 0.0f || object->dead != 0 || object->player.character_context == CHARACTER_CONTEXT_DOOMED ||
                object->player.hud_icon_timer > 0.0f || GetMenuID() != -1 ||
                object->player.character_context == CHARACTER_CONTEXT_TELEPORT || object->player.rider != NULL ||
                object->player.origin_hold == 0 ||
                ((object->character_data->model_flags & CHARACTER_MODEL_ASTROMECH) != 0 && object->player.communicate_blend > 0.0f)) {
                object->tag_reset_timer = 0.0f;
                object->pause_context_state = 0.0f;
                object->flags_ef0 &= ~0x180000u;
            } else {
                i32 was_blocked = (object->flags_ef0 >> 19) & 1;
                if ((GameTimer.update_count & 1) == i) {
                    NUVEC ray;
                    i32 blocked;
                    NUVEC sample;
                    sample.x = sample.y = 0.0f;
                    sample.z = (qrand() * (1.0f / 65535.0f)) * object->bounds_radius;
                    NuVecRotateX(&sample, &sample, ((i32)((qrand() * (1.0f / 65535.0f)) * -16384.0f)));
                    sample.y *= object->bounds_half_height / object->bounds_radius;
                    NuVecRotateY(&sample, &sample, qrand());
                    NuVecAdd(&sample, &sample, &object->collision_position);

                    NuVecSub(&ray, &sample, &GameCam->position);
                    blocked = NewRayCastScaleYMask(&GameCam->position, &ray, 0.0f, 1.0f, 0, 0x1f);
                    object->flags_ef0 = (object->flags_ef0 & ~0x80000u) | (((u32)blocked & 1) << 19);
                }
                if (((object->flags_ef0 >> 19) & 1) == was_blocked) {
                    if (object->tag_reset_timer < 0.3f) {
                        object->tag_reset_timer += FRAMETIME;
                        if (object->tag_reset_timer >= 0.3f) {
                            object->tag_reset_timer = 0.3f;
                            object->flags_ef0 = (object->flags_ef0 & ~0x100000u) | (((object->flags_ef0 >> 19) & 1) << 20);
                        }
                    }
                } else {
                    object->tag_reset_timer = 0.0f;
                }
            }
            object->pause_context_state =
                SeekLinearF(object->pause_context_state, (object->flags_ef0 & 0x100000) ? 1.0f : 0.0f, 3.0f * FRAMETIME);
        }
    }
}

__declspec(align(16)) NUMTX CutCamMtx = {0};
i32 MiniCutCam = 0;
i32 KEEPONSCREEN_SIDESONLY = 0;

void MoveGameCamera(GAMECAMERA *camera) {
    NUVEC rail_position;
    NUVEC ahead;
    // Work vector: the pull-back direction, the players' average position, a player's offset from the gunship spline.
    NUVEC scratch;
    NUMTX orientation;
    i32 menu_id;
    i32 previous_mode;
    SOCKPOSITION previous_sock_position;
    NUVEC position;
    NUVEC offset;
    NUVEC direction;
    NUVEC mode_scratch;
    f32 position_seek;
    f32 angle_seek;
    NUVEC target;
    struct GAMEPAD *selected_pad;
    f32 left_y;
    f32 left_x;
    f32 right_y;
    f32 right_x;
    i32 pitch_override;
    i32 yaw_override;
    i32 roll_override;
    u16 roll_hint;
    i32 roll_hint_valid;
    f32 blend;
    f32 angle_blend;
    f32 separation_scale;
    // Work value: each block that uses it says what it holds.
    f32 scratch_value;
    // Heading of the vehicles, of the pod sprint camera, of the gunship spline.
    u16 heading;
    f32 dx;
    f32 dy;
    f32 dz = 0.0f;
    i32 pitch;
    i32 yaw;
    i32 roll;
    i32 i;
    i32 shared_count = 0;

    NUVEC player_focus[2];
    NUVEC player_positions[2];
    GAMEOBJECT *camera_players[2];
    i32 player_roll[2];
    i32 player_lean[2];
    i32 vehicle_player[2];
    u16 player_yaw[2];
    f32 walker_distance_sq = 0.0f;
    f32 roll_seek_override = 0.0f;
    f32 blend_duration = 0.5f;
    f32 camera_shake = 0.0f;
    f32 landspeeder_lookahead = 0.0f;
    f32 landspeeder_yaw = -1.0f;
    f32 landspeeder_speed = 0.0f;
    NuCameraProjectionFarClipBias = WORLD->current_level->display.farclip_hack;
    MiniCutCam = 0;
    menu_id = GetMenuID();
    if (MainRenderTime < 1.0f) {
        camera->render_mtx = NuMtxSetIdentityTemplate;
        camera->mtx = camera->render_mtx;
        pNuCam->mtx = camera->render_mtx;
        NuCameraSet(pNuCam);
        GameCam_ResetLookRot(camera);
        return;
    }
    if (CutSceneCameraCTRL) {
        if (CUTSTOPGAME || CUTCAMONLY) {
            camera->render_mtx = CutSceneCameraMatrix;
            camera->mtx = camera->render_mtx;
            CutSceneCameraMatrixSet = 0;
            pNuCam->mtx = camera->render_mtx;
            if (CutSceneCameraFocalLength > 0.0f) {
                pNuCam->fov = NuCameraFocalLenToFOV(CutSceneCameraFocalLength);
                pNuCam->fov *= (1.0f / PCDeviceBackend.GetActiveAspect()) / 0.75f;
            }
            NuCameraSet(pNuCam);
            CutCamMtx = camera->render_mtx;
            CUTCAM = 1;
            return;
        }
    }
    if ((!CutSceneCameraCTRL && CUTSTOPGAME) || NewMode || NewLData != NULL) {
        GameCam_ResetLookRot(camera);
        return;
    }
    previous_mode = camera->mode;
    camera->previous_mode = camera->mode;
    previous_sock_position = camera->sock_position;
    camera->mode = GAMECAM_MODE_NONE;
    if (ViewCam.gamepad != NULL) {
        camera->mode = GAMECAM_MODE_VIEWCAM;
    }
    if (newgamecam) {
        newgamecamtime += FRAMETIME;
        if (newgamecamtime >= CamNewGameDuration || WORLD->camera_splines[6] == NULL || WORLD->camera_splines[7] == NULL) {
            newgamecam = 0;
        }
    }
    if (menu_id == MENU_MINIKIT && HubMiniKitViewerSpline != NULL) {
        camera->mode = GAMECAM_MODE_MINIKIT_VIEWER;
    } else if (menu_id == MENU_MISSIONS && WORLD->camera_splines[24] != NULL) {
        camera->mode = GAMECAM_MODE_MISSION;
    } else if (SHOPACTIVE && shopcampos != NULL && shopcamlookat != NULL) {
        camera->mode = GAMECAM_MODE_SHOP;
    } else if (menu_id == MENU_CUSTOMISER && WORLD->camera_splines[15] != NULL) {
        camera->mode = GAMECAM_MODE_CUSTOMISE;
    } else if (ObstacleCamSpl != NULL && (ObstacleCamTime <= ObstacleCamEnd || ObstacleCamHoldUntilPlayersMove)) {
        f32 old_time = ObstacleCamTime;
        if (ObstacleCamEnd > ObstacleCamTime) {
            ObstacleCamTime += FRAMETIME;
        }
        if (ObstacleCamTime >= ObstacleCamEnd) {
            ObstacleCamTime = ObstacleCamEnd;
            if (ObstacleCamHoldUntilPlayersMove) {
                camera->mode = GAMECAM_MODE_OBSTACLE;
                for (i = 0; ObstacleCamHoldUntilPlayersMove && i < 2; i++) {
                    if (Player[i] != NULL && (Player[i]->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 &&
                        (Player[i]->model_draw_result == 0 || Player[i]->player.pad->input_magnitude > 0.0f ||
                         (Player[i]->player.pad->buttons_held & (GAMEPAD_START | GAMEPAD_JUMP | GAMEPAD_ACTION | GAMEPAD_SPECIAL |
                                                                 GAMEPAD_TAG | GAMEPAD_TOGGLELEFT | GAMEPAD_TOGGLERIGHT)) != 0)) {
                        ObstacleCamHoldUntilPlayersMove = 0;
                    }
                }
            } else {
                ObstacleCamSpl = NULL;
                if (ObstacleCamBlendOutTime <= 0.0f) {
                    GameCam_Reset(camera);
                    previous_mode = camera->mode;
                    camera->previous_mode = camera->mode;
                    previous_sock_position = camera->sock_position;
                    CutBorderScale = 0.0f;
                } else {
                    blend_duration = ObstacleCamBlendOutTime;
                }
            }
        } else if (ObstacleCamTime >= ObstacleCamStart && ObstacleCamEnd > ObstacleCamTime) {
            camera->mode = GAMECAM_MODE_OBSTACLE;
            if (ObstacleCamStart > 0.0f && ObstacleCamStart > old_time && ObstacleCamBlendInTime <= 0.0f) {
                camera->blend_duration = 0.0f;
                camera->blend_time = 0.0f;
                camera->previous_mode = GAMECAM_MODE_NONE;
                CutBorderScale = 1.0f;
            }
        }
    } else if (Door_UseCutCam && Door_CutLookAtPlayers && Door_CutCamWait > 0.0f) {
        Door_CutCamWait -= FRAMETIME;
        camera->mode = GAMECAM_MODE_DOOR_CUT;
    }
    if (camera->mode == GAMECAM_MODE_NONE) {
        camera->mode = GAMECAM_MODE_DEFAULT;
        if (Door_UseCutCam && GameTimer.update_count == 0) {
            camera->mode = GAMECAM_MODE_DOOR_CUT;
        } else if (WORLD->current_level == TITLES_LDATA && WORLD->camera_splines[2] != NULL) {
            camera->mode = GAMECAM_MODE_TITLES;
        } else if (PLAYERCOUNT > 0 && WORLD->sock_sys != NULL) {
            if (GUNSHIPAHACK && WORLD->current_level == BONUS_GUNSHIPA_LDATA && WORLD->sock_sys->socks[0].valid) {
                camera->mode = GAMECAM_MODE_GUNSHIP;
            } else {
                camera->mode = GAMECAM_MODE_SOCKS;
            }
        }
    }
    if (camera->mode != previous_mode) {
        if (previous_mode == GAMECAM_MODE_DOOR_CUT) {
            GameCam_Blend(camera, Door_CutCamBlendTime, Door_CutLookAtPlayers ? 0.0f : Door_CutCamWait, 1);
            Door_UseCutCam = 0;
        } else if (previous_mode != GAMECAM_MODE_NONE) {
            f32 duration;
            if (camera->mode == GAMECAM_MODE_OBSTACLE) {
                duration = ObstacleCamBlendInTime;
            } else if (camera->mode == GAMECAM_MODE_MINIKIT_VIEWER || previous_mode == GAMECAM_MODE_MINIKIT_VIEWER) {
                duration = 1.5f;
            } else if (camera->mode == GAMECAM_MODE_MISSION || previous_mode == GAMECAM_MODE_MISSION) {
                duration = 1.5f;
            } else if (camera->mode == GAMECAM_MODE_SHOP || previous_mode == GAMECAM_MODE_SHOP) {
                duration = CamShopBlendTime;
            } else if (camera->mode == GAMECAM_MODE_CUSTOMISE || previous_mode == GAMECAM_MODE_CUSTOMISE) {
                duration = GAMEDEMO ? 3.0f : 1.5f;
            } else {
                duration = blend_duration;
            }
            if (camera->previous_mode != GAMECAM_MODE_NONE && duration != 0.0f) {
                GameCam_Blend(camera, duration, 0.0f, 1);
            }
        }
    }
    if (camera->mode == GAMECAM_MODE_OBSTACLE || camera->mode == GAMECAM_MODE_DOOR_CUT) {
        MiniCutCam = camera->blend_time < camera->blend_duration ? 1 : (ObstacleCamHoldUntilPlayersMove ? 3 : 2);
    } else if (camera->blend_time < camera->blend_duration && (camera->previous_camera_mode == 2 || camera->previous_camera_mode == 4)) {
        MiniCutCam = 4;
    }
    position = *PlayerStart[0].position;

    position_seek = WORLD->current_level->cam_pos_seek;
    angle_seek = WORLD->current_level->cam_angle_seek;
    pitch_override = yaw_override = -1;
    roll_override = 0;
    roll_hint_valid = 0;
    roll_hint = 0;
    // The per-mode camera blend duration starts afresh after transition selection.
    blend_duration = 0.5f;
    target = v000;
    selected_pad = camera->mode == GAMECAM_MODE_VIEWCAM ? ViewCam.gamepad : &GamePadStorage[0];
    left_y = ((f32)(((i32)(selected_pad->bound_pad->analog_left_y)))) - 127.5f;
    if (CameraFabs(left_y) < 34.0f) {
        left_y = 0.0f;
    }
    left_y /= 127.5f;
    left_x = ((f32)(((i32)(selected_pad->bound_pad->analog_left_x)))) - 127.5f;
    if (CameraFabs(left_x) < 34.0f) {
        left_x = 0.0f;
    }
    left_x /= 127.5f;
    right_y = ((f32)(((i32)(selected_pad->bound_pad->analog_right_y)))) - 127.5f;
    if (CameraFabs(right_y) < 34.0f) {
        right_y = 0.0f;
    }
    right_y /= 127.5f;
    right_x = ((f32)(((i32)(selected_pad->bound_pad->analog_right_x)))) - 127.5f;
    if (CameraFabs(right_x) < 34.0f) {
        right_x = 0.0f;
    }
    right_x /= 127.5f;
    // MATCH-EXCEPTION: the original has about twenty more expansions of an inline helper with its locals in this
    // function, in code that compiles to nothing; what they were is unknown
    f32 unknown_0 = CameraFabs(left_y);
    f32 unknown_1 = CameraFabs(left_y);
    f32 unknown_2 = CameraFabs(left_y);
    f32 unknown_3 = CameraFabs(left_y);
    f32 unknown_4 = CameraFabs(left_y);
    f32 unknown_5 = CameraFabs(left_y);
    f32 unknown_6 = CameraFabs(left_y);
    f32 unknown_7 = CameraFabs(left_y);
    f32 unknown_8 = CameraFabs(left_y);
    f32 unknown_9 = CameraFabs(left_y);
    f32 unknown_10 = CameraFabs(left_y);
    f32 unknown_11 = CameraFabs(left_y);
    f32 unknown_12 = CameraFabs(left_y);
    f32 unknown_13 = CameraFabs(left_y);
    f32 unknown_14 = CameraFabs(left_y);
    f32 unknown_15 = CameraFabs(left_y);
    f32 unknown_16 = CameraFabs(left_y);
    f32 unknown_17 = CameraFabs(left_y);
    f32 unknown_18 = CameraFabs(left_y);
    f32 unknown_19 = CameraFabs(left_y);
    switch (camera->mode) {
        case GAMECAM_MODE_SOCKS: {
            // Case 1 prefix. Original 0x111314..0x1129bf and its child branches.

            i32 player_count = 0;
            i32 vehicle_count = 0;
            for (i = 0; i < 2; i++) {
                struct nuvec_s *source_position;
                i32 counts;
                GAMEOBJECT *object = Player[i];
                if (object == NULL || ((object->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) == 0 && !LookAtBoth) ||
                    (netcamera && (object->flags_1f8 & 0x40000) != 0) || (BonusWinner != -1 && i != BonusWinner)) {
                    continue;
                }
                vehicle_player[i] = object->character_data->model_flags & CHARACTER_MODEL_VEHICLE;
                counts = 1;
                if (SPEEDERCHASEA_LDATA != NULL && WORLD->current_level == SPEEDERCHASEA_LDATA && object->id == id_SPEEDERBIKE &&
                    disable_narrow_socks) {
                    counts = 0;
                }
                if (vehicle_player[i] && counts) {
                    vehicle_count++;
                    if (object->id == id_LANDSPEEDER) {
                        if (landspeeder_lookahead != 0.0f) {
                            landspeeder_lookahead += object->horizontal_velocity_magnitude * 0.6f;
                            landspeeder_lookahead *= 0.5f;
                            landspeeder_yaw += object->movement_angle;
                            landspeeder_yaw *= 0.5f;
                            landspeeder_speed += object->horizontal_velocity_magnitude;
                            landspeeder_speed *= 0.5f;
                        } else {
                            landspeeder_lookahead = object->horizontal_velocity_magnitude * 0.6f;
                            landspeeder_yaw = object->movement_angle;
                            landspeeder_speed = object->horizontal_velocity_magnitude;
                        }
                    }
                }
                if (PODRACE_ADATA != NULL && WORLD->area == PODRACE_ADATA) {
                    player_focus[player_count] = Player[i]->collision_position;
                    mode_scratch.x = mode_scratch.y = 0.0f;
                    mode_scratch.z = 2.0f;
                    NuVecRotateY(&mode_scratch, &mode_scratch, ((i32)(Player[i]->facing_angle + getPodRoll(i) * 5461.0f)));
                    NuVecAdd(&player_focus[player_count], &player_focus[player_count], &mode_scratch);
                } else {
                    PlayerCamPos(object, &player_focus[player_count], &camera->position);
                }
                if (object->player.character_context == CHARACTER_CONTEXT_DOOMED && !object->dead) {
                    source_position = &object->previous_position;
                } else {
                    source_position = NULL;
                    if (object->player.character_context == CHARACTER_CONTEXT_TECHNO && object->player.techno != NULL) {
                        source_position = Technos_TgtPos(object->player.techno);
                    }
                    if (source_position == NULL) {
                        source_position = &object->position;
                    }
                }
                memcpy(&player_positions[player_count], source_position, sizeof(NUVEC));
                if ((object->character_data->model_flags & CHARACTER_MODEL_VEHICLE) != 0) {
                    if (PODRACE_ADATA != NULL && WORLD->area == PODRACE_ADATA) {
                        player_roll[player_count] = (i32)(getPodRoll(i) * 8192.0f);
                    } else {
                        player_roll[player_count] = RotDiff(0, object->player.movement_lean_angle);
                    }
                    player_lean[player_count] = RotDiff(0, object->player.tertiary_lean_angle);
                } else {
                    player_roll[player_count] = 0;
                    player_lean[player_count] = 0;
                }
                camera_players[player_count] = object;
                player_yaw[player_count] = object->movement_angle;
                player_count++;
            }
            if (player_count > 0) {
                complexsockposition_forcesock = movegamecamera_forcesock;

                LOG_WARN_ONCE("SockSysCamera before: player_count=%d camera=%p world=%p", player_count, camera, WORLD);
                i = SockSysCamera(WORLD->sock_sys, &camera->position, camera->mode != camera->previous_mode, player_focus, player_positions,
                                  player_count, &camera->sock_position, &position, &target, &blend_duration, &position_seek, &angle_seek,
                                  &camera_shake, &separation_scale);
                LOG_WARN_ONCE("SockSysCamera after: index=%d", i);
                rail_position = position;
                blend_duration *= 1.5f;
                if (WORLD->current_level->cam_pullback_dist > 0.0f) {
                    f32 pullback;
                    u16 angle = NuAtan2D(target.x - position.x, target.z - position.z);
                    NuVecSub(&scratch, &position, &target);
                    scratch.y = 0.0f;
                    NuVecNorm(&scratch, &scratch);
                    if (vehicle_count <= 0) {
                        pullback = 0.0f;
                    } else {
                        if (player_count == 2) {
                            if (vehicle_player[0] && vehicle_player[1]) {
                                heading = player_yaw[0] + RotDiff(player_yaw[0], player_yaw[1]) / player_count;
                            } else if (vehicle_player[0]) {
                                heading = player_yaw[0];
                            } else {
                                heading = player_yaw[1];
                            }
                        } else if (vehicle_player[0]) {
                            heading = player_yaw[0];
                        } else {
                            heading = player_yaw[1];
                        }
                        i = RotDiff(angle, heading);
                        pullback = 0.0f;
                        if ((camera->sock_position.sock_index == -1 ||
                             (WORLD->sock_sys->socks[camera->sock_position.sock_index].flags & SOCK_FLAG_MISC_2) == 0) &&
                            abs(i) > 0x4000) {
                            pullback = (abs(i) - 0x4000) * (1.0f / 16384.0f);
                        }
                    }
                    camera->pullback_target = SeekLinearF(camera->pullback_target, pullback, FRAMETIME);
                    camera->pullback = SeekValF(camera->pullback, camera->pullback_target, 3.0f);
                    NuVecScale(&mode_scratch, &scratch, camera->pullback * WORLD->current_level->cam_pullback_dist);
                    NuVecAdd(&position, &position, &mode_scratch);
                    NuVecAdd(&target, &target, &mode_scratch);
                    // Sideways shift, signed by the side the vehicles head to.
                    scratch_value = 0.0f;
                    if (vehicle_count > 0 && (camera->sock_position.sock_index == -1 ||
                                              (WORLD->sock_sys->socks[camera->sock_position.sock_index].flags & SOCK_FLAG_MISC_2) == 0)) {
                        scratch_value = 1.0f - abs(0x4000 - abs(i)) * (1.0f / 16384.0f);
                        if (i < 0) {
                            scratch_value = -scratch_value;
                        }
                    }
                    camera->lateral_target = SeekLinearF(camera->lateral_target, scratch_value, FRAMETIME);
                    camera->lateral = SeekValF(camera->lateral, camera->lateral_target, 3.0f);
                    NuVecRotateY(&mode_scratch, &scratch, 0x4000);
                    NuVecScale(&mode_scratch, &mode_scratch, (0.5f * WORLD->current_level->cam_lateral_dist) * camera->lateral);
                    NuVecSub(&position, &position, &mode_scratch);
                    NuVecSub(&target, &target, &mode_scratch);
                }
                // Original PODRACE_ADATA / PODSPRINT_ADATA branches after SockSysCamera.
                if (WORLD->area != NULL && WORLD->area == PODRACE_ADATA) {
                    f32 floor;
                    f32 distance;
                    if (avg_currentspeed_mul <= 0.333f) {
                        distance = 3.0f;
                    } else if (avg_currentspeed_mul < 1.0f) {
                        /* From 3 at a third of the speed down to 2 at full speed. */
                        f64 blend = (avg_currentspeed_mul - 0.333f) / 0.667f;
                        blend *= 2.0 - 3.0;
                        distance = (f32)(blend + 3.0);
                    } else {
                        distance = 2.0f;
                    }
                    PodCamDist = SeekLinearF(PodCamDist, distance, FRAMETIME);
                    mode_scratch.x = mode_scratch.y = mode_scratch.z = 0.0f;
                    i = 0;
                    for (; i < player_count; ++i) {
                        mode_scratch.x +=
                            camera_players[i]->collision_position.x - NU_SIN_LUT(camera_players[i]->facing_angle) * PodCamDist;
                        mode_scratch.y += camera_players[i]->collision_position.y + 1.0f;
                        mode_scratch.z +=
                            camera_players[i]->collision_position.z - NU_COS_LUT(camera_players[i]->facing_angle) * PodCamDist;
                    }
                    if (player_count > 1) {
                        NuVecScale(&mode_scratch, &mode_scratch, 1.0f / player_count);
                    }
                    position = mode_scratch;
                    position_seek = 10.0f;
                    angle_seek = 10.0f;
                    floor = GameShadow(NULL, &position, 5.0f, -1);
                    if (floor != 2000000.0f) {
                        if (EShadY != 2000000.0f) {
                            floor = EShadY > floor ? EShadY : floor;
                        }
                        if (floor + 1.0f > position.y) {
                            position.y = floor + 1.0f;
                        }
                    }
                    target.y = position.y - 0.5f;
                } else if (WORLD->area != NULL && WORLD->area == PODSPRINT_ADATA) {
                    f32 floor;
                    f32 countdown = PodSprint_InStartCountdown(WORLD);
                    f32 distance = countdown > 0.0f
                                       ? (CamPodSprintStartDist - CamPodSprintEndDist) * (countdown / 3.0) + CamPodSprintEndDist
                                       : CamPodSprintEndDist;
                    if (player_count == 2) {
                        distance *= 1.5f;
                    }
                    PodCamDist = distance;
                    mode_scratch.x = mode_scratch.y = mode_scratch.z = 0.0f;
                    i = 0;
                    for (; i < player_count; ++i) {
                        mode_scratch.x += camera_players[i]->position.x;
                        mode_scratch.y += camera_players[i]->collision_min.y + CamPodSprintHeight;
                        mode_scratch.z += camera_players[i]->position.z;
                    }
                    if (player_count > 1) {
                        NuVecScale(&mode_scratch, &mode_scratch, 1.0f / player_count);
                    }
                    target = mode_scratch;
                    heading = camera_players[0]->movement_facing_angle;
                    if (player_count == 2) {
                        heading +=
                            RotDiff(camera_players[0]->movement_facing_angle, camera_players[1]->movement_facing_angle) / player_count;
                    }
                    position.x = target.x - NU_SIN_LUT(heading) * PodCamDist;
                    position.y = target.y + CamPodSprintHeight;
                    position.z = target.z - NU_COS_LUT(heading) * PodCamDist;
                    if (countdown <= 0.0f) {
                        i = player_roll[0];
                        if (player_count == 2) {
                            i += RotDiff((u16)i, (u16)player_roll[1]) / player_count;
                        }
                        heading += (i32)(i * CamPodSprintRollScale);
                        target.x = position.x + NU_SIN_LUT(heading) * PodCamDist;
                        target.z = position.z + NU_COS_LUT(heading) * PodCamDist;
                    }
                    mode_scratch.x = position.x;
                    mode_scratch.y = target.y - CamPodSprintHeight;
                    mode_scratch.z = position.z;
                    floor = GameShadow(NULL, &mode_scratch, 5.0f, -1);
                    if (floor != 2000000.0f) {
                        if (EShadY != 2000000.0f) {
                            floor = EShadY > floor ? EShadY : floor;
                        }
                        if (floor + CamPodSprintHeight > position.y) {
                            position.y = floor + CamPodSprintHeight;
                        }
                    }
                    position_seek = 10.0f;
                    angle_seek = CamPodSprintAngleSeek;
                } else if (WORLD->current_level == BONUS_GUNSHIPB_LDATA && camera->sock_position.sock_index != -1) {
                    position.x += target.x * 0.0625f;
                    position.z += target.z * 0.0625f;
                }
                if (landspeeder_lookahead != 0.0f) {
                    f32 opposite = (f32)(camera->input_yaw - 0x8000);
                    if (opposite < 0.0f) {
                        opposite += 65536.0f;
                    }
                    NuVecSub(&mode_scratch, &position, &target);
                    NuVecNorm(&mode_scratch, &mode_scratch);
                    NuVecScale(&mode_scratch, &mode_scratch, landspeeder_lookahead);
                    position.y += landspeeder_lookahead;
                    if (opposite - 4096.0f < landspeeder_yaw && landspeeder_yaw < opposite + 4096.0f) {
                        landspeeder_speed *= 0.5f;
                        position.x += NU_SIN_LUT(((i32)(opposite))) * landspeeder_speed + mode_scratch.x;
                        position.z += NU_SIN_LUT(((i32)(opposite + 16384.0f))) * landspeeder_speed + mode_scratch.z;
                    } else if (landspeeder_yaw > ((f32)(camera->input_yaw - 0x1000)) &&
                               landspeeder_yaw < ((f32)(camera->input_yaw + 0x1000))) {
                        landspeeder_speed *= 0.75f;
                        position.x += NU_SIN_LUT(camera->input_yaw) * landspeeder_speed + mode_scratch.x;
                        position.z += NU_SIN_LUT(camera->input_yaw + 0x4000) * landspeeder_speed + mode_scratch.z;
                    } else {
                        position.x += mode_scratch.x;
                        position.z += mode_scratch.z;
                    }
                    GameCam_Blend(GameCam, 0.75f, 0.0f, 0);
                } else {
                    if ((SPEEDERCHASEA_LDATA != NULL && WORLD->current_level == SPEEDERCHASEA_LDATA) ||
                        (ENDORBATTLEC_LDATA != NULL && WORLD->current_level == ENDORBATTLEC_LDATA)) {
                        Players_AveragePos(&scratch, NULL);
                    } else if (GameObjectRotationAtstId != -1) {
                        GAMEOBJECT *walker = FindNearestGameObject(&position, NULL, 0, CamWalkerRadius, 0.0f, -1, GameObjectRotationAtstId,
                                                                   -1, &walker_distance_sq, 0, NULL);
                        if (walker != NULL) {
                            i32 is_player = 0;
                            for (i = 0; i < 8; ++i) {
                                if (Player[i] != NULL && Player[i] == walker) {
                                    is_player = 1;
                                }
                            }
                            if (is_player) {
                                landspeeder_lookahead = CamWalkerLift;
                            } else {
                                landspeeder_lookahead = CamWalkerLift * 0.5;
                            }
                            // Nearness of the walker, 0 at the radius; then eased.
                            scratch_value = 1.0f - NuFsqrt(walker_distance_sq) / CamWalkerRadius;
                            if (scratch_value < 0.0f) {
                                scratch_value = 0.0f;
                            }
                            scratch_value = 1.0f - (1.0f + NU_SIN_LUT(((i32)(scratch_value * 32768.0f + 16384.0f)))) * 0.5f;
                            NuVecSub(&mode_scratch, &position, &target);
                            NuVecNorm(&mode_scratch, &mode_scratch);
                            NuVecScale(&mode_scratch, &mode_scratch, scratch_value * landspeeder_lookahead);
                            position.y += scratch_value * landspeeder_lookahead;
                            position.x += mode_scratch.x;
                            position.z += mode_scratch.z;
                        }
                    }
                    if (landspeeder_lookahead == 0.0f && id_DEWBACK != -1) {
                        if (FindNearestGameObject(&position, NULL, 0, CamWalkerRadius, 0.0f, -1, id_DEWBACK, -1, &walker_distance_sq, 0,
                                                  NULL) != NULL) {
                            scratch_value = 1.0f - NuFsqrt(walker_distance_sq) / CamDewbackRadius;
                            NuVecSub(&mode_scratch, &position, &target);
                            NuVecNorm(&mode_scratch, &mode_scratch);
                            NuVecScale(&mode_scratch, &mode_scratch, scratch_value * CamDewbackLift);
                            position.y += scratch_value * CamDewbackLift;
                            position.x += mode_scratch.x;
                            position.z += mode_scratch.z;
                        }
                    }
                }
                if (TATOOINEE_LDATA != NULL && WORLD->current_level == TATOOINEE_LDATA && landspeeder_lookahead == 0.0f) {
                    f32 magnitude;
                    f32 scale;
                    Players_AveragePos(&scratch, NULL);
                    NuVecSub(&mode_scratch, &rail_position, &scratch);
                    magnitude = NuVecMagSqr(&mode_scratch);
                    // How far the camera has left the rail.
                    if (player2 != NULL) {
                        scratch_value = 0.0f;
                    } else {
                        scratch_value = magnitude / 125.0f;
                        if (scratch_value > 0.75f) {
                            scratch_value = 0.6f;
                        }
                    }
                    scale = 1.0f + NU_SIN_LUT(((i32)(scratch_value * 16384.0f + 32768.0f + 16384.0f)));
                    NuVecScale(&mode_scratch, &mode_scratch, scale);
                    mode_scratch.y = 0.0f;
                    NuVecSub(&position, &position, &mode_scratch);
                }
                if (WORLD->area != NULL && WORLD->area == HUB_ADATA && camera->sock_position.sock_index != -1) {
                    position.y = WORLD->sock_sys->socks[camera->sock_position.sock_index].camera_height_above_ground;
                }
                if (WORLD->current_level->cam_tilt != 0.0f && camera->mode == camera->previous_mode) {
                    i32 total = 0;
                    NuVecRotateY(&direction, &v001, camera->input_yaw);
                    for (i = 0; i < player_count; ++i) {
                        i32 roll = -RotDiff(0, player_roll[i]);
                        if (camera_players[i] != NULL) {
                            total += (i32)(roll * (direction.x * camera_players[i]->facing_direction.x +
                                                   direction.z * camera_players[i]->facing_direction.z));
                        }
                    }
                    // Tilt per unit of summed player roll.
                    scratch_value = WORLD->current_level->cam_tilt;
                    if (player_count > 1) {
                        scratch_value *= 1.0f / player_count;
                    }
                    roll_hint = (i32)(total * scratch_value);
                    roll_override = -1;
                    roll_seek_override = 1.0f;
                    roll_hint_valid = 1;
                }
                if (BonusWinner != -1) {
                    // Distance from the target to the camera.
                    scratch_value = NuVecDist(&position, &target, &mode_scratch);
                    NuVecNorm(&mode_scratch, &mode_scratch);
                    NuVecScale(&mode_scratch, &mode_scratch, scratch_value * 0.666f);
                    NuVecAdd(&position, &target, &mode_scratch);
                }
            }
            movegamecamera_forcesock = -1;

            break;
        }
        case GAMECAM_MODE_OBSTACLE: {
            Minicam_Update();
            if (ObstacleCamCutCamPtr != NULL) {
                ObstacleCamCutPts[0] = *ObstacleCamCutCamPtr;
            }
            if (ObstacleCamCutTgtPtr != NULL) {
                ObstacleCamCutPts[1] = *ObstacleCamCutTgtPtr;
            }
            position = ObstacleCamSpl->pts[0];
            target = ObstacleCamSpl->pts[1];
            if (ObstacleCamAlwaysSnapAngles != 0) {
                position_seek = 10.0f;
                angle_seek = 10.0f;
            }
            if (ObstacleCamRotZ != 0) {
                roll_override = ObstacleCamRotZ;
            }
            Hint_CancelCurrent();
            break;
        }

        case GAMECAM_MODE_DOOR_CUT: {
            position = DoorCutCameraPosition0;
            target = DoorCutCameraPosition1;
            if (Door_CutLookAtPlayers != 0) {
                PlayersCamLookPos(&target, &position);
            }
            ComplexSockPosition(WORLD->sock_sys, &position, -1, -1, &camera->sock_position);
            break;
        }
        case GAMECAM_MODE_TITLES:
            position = WORLD->camera_splines[2]->pts[0];
            target = WORLD->camera_splines[2]->pts[1];
            if (StartupGameFlag0 != 0) {
                yaw_override = 0;
            }
            break;

        // Case 5 in MoveGameCamera. Inputs have already undergone the original
        // signed-stick conversion and deadzone handling in the common prologue.
        // `selected_pad` is the GAMEPAD_s at the original esp+0x108.
        // left_x/left_y correspond to xmm7/xmm6; right_y/right_x to esp+0xfc/+0x104.
        case GAMECAM_MODE_VIEWCAM: {
            f32 speed;
            f32 distance;
            distance = CameraFabs(ViewCam.distance);
            speed = testmovef * distance * FRAMETIME;
            if (ViewCam.gamepad != NULL) {
                offset.x = (left_x * 127.5f) * speed;
                offset.y = ((f32)(((u32)(ViewCam.gamepad->bound_pad->analog_l1)))) * speed;
                offset.y -= ((f32)(((u32)(ViewCam.gamepad->bound_pad->analog_l2)))) * speed;
                offset.z = (-left_y * 127.5f) * speed;
                NuVecRotateY(&offset, &offset, camera->input_yaw);
                NuVecAdd(&ViewCam.target, &ViewCam.target, &offset);
                ViewCam.pitch = (i16)(ViewCam.pitch + ((i32)(right_y * 16384.0f * FRAMETIME)));
                ViewCam.pitch = MIN(0x4000, ViewCam.pitch);
                ViewCam.pitch = MAX(-0x4000, ViewCam.pitch);
                ViewCam.yaw -= (i16)(right_x * 16384.0f * FRAMETIME);
                if ((ViewCam.gamepad->bound_pad->digital_buttons & GAMEPAD_SELECT) == 0) {
                    f64 zoom_step = 0.1f / ViewCam.zoom_step;
                    ViewCam.distance -= ((f32)(((u32)(ViewCam.gamepad->bound_pad->analog_r1)))) * zoom_step;
                    ViewCam.distance += ((f32)(((u32)(ViewCam.gamepad->bound_pad->analog_r2)))) * zoom_step;
                    if (ViewCam.distance < 0.1f) {
                        ViewCam.distance = 0.1f;
                    }
                }
            }
            position = ViewCam.target;
            target = ViewCam.target;
            target.y += ViewCam.height;
            NuVecRotateX(&direction, &v001, ViewCam.pitch);
            NuVecRotateY(&direction, &direction, ViewCam.yaw);
            position.x += ViewCam.distance * direction.x;
            position.y += ViewCam.distance * direction.y;
            position.z += ViewCam.distance * direction.z;
            break;
        }

        case GAMECAM_MODE_CUSTOMISE: {
            position = WORLD->camera_splines[15]->pts[0];
            target = WORLD->camera_splines[15]->pts[1];
            Customiser_GetActiveWeirdoIndex(&i, &shared_count);
            if (shared_count == 1) {
                if (MissionMenuPacket.customise_other_player[i] != 0) {
                    i = !i;
                }
                target.x = CustomisePos[i].x;
                target.z = CustomisePos[i].z;

                NuVecSub(&mode_scratch, &target, &position);
                NuVecScale(&mode_scratch, &mode_scratch, 0.25f);
                NuVecAdd(&position, &position, &mode_scratch);
                target.y -= 0.075f;
            }
            position.x += NU_SIN_LUT(((u16)((i32)(NuFmod(GameTimer.time_elapsed, 9.321f) / 9.321f * 65536.0f)))) * 0.05f;
            position.y += NU_SIN_LUT(((u16)((i32)(NuFmod(GameTimer.time_elapsed, 5.792f) / 5.792f * 65536.0f)))) * 0.025f;
            position.z += NU_SIN_LUT(((u16)((i32)(NuFmod(GameTimer.time_elapsed, 7.183f) / 7.183f * 65536.0f)))) * 0.025f;
            break;
        }
        case GAMECAM_MODE_SHOP:
            position = *shopcampos;
            GetShopCamLookPos(&target);
            position.x += 0.1f * NU_SIN_LUT(((u16)(((i32)(NuFmod(GameTimer.time_elapsed, 9.321f) / 9.321f * 65536.0f)))));
            position.y += 0.05f * NU_SIN_LUT(((u16)(((i32)(NuFmod(GameTimer.time_elapsed, 5.792f) / 5.792f * 65536.0f)))));
            position.z += 0.05f * NU_SIN_LUT(((u16)(((i32)(NuFmod(GameTimer.time_elapsed, 7.183f) / 7.183f * 65536.0f)))));
            break;
        case GAMECAM_MODE_MINIKIT_VIEWER:
            position = HubMiniKitViewerSpline->pts[0];
            target = HubMiniKitViewerSpline->pts[1];
            target.y += HUB_MINIKITVIEWER_CAMDY;
            position_seek = 10.0f;
            angle_seek = 10.0f;
            break;
        case GAMECAM_MODE_MISSION: {
            position = WORLD->camera_splines[24]->pts[0];
            target = WORLD->camera_splines[24]->pts[1];
            position.x += NU_SIN_LUT(((u16)((i32)(NuFmod(GameTimer.time_elapsed, 9.321f) / 9.321f * 65536.0f)))) * 0.05f;
            position.y += NU_SIN_LUT(((u16)((i32)(NuFmod(GameTimer.time_elapsed, 5.792f) / 5.792f * 65536.0f)))) * 0.025f;
            position.z += NU_SIN_LUT(((u16)((i32)(NuFmod(GameTimer.time_elapsed, 7.183f) / 7.183f * 65536.0f)))) * 0.025f;
            break;
        }

        case GAMECAM_MODE_GUNSHIP: {
            f32 ahead_position;
            LEVFLAG *flags = &LevFlag;
            // Start time on the gunship spline, then the position along it.
            if (flags->gunship.progress == GUNSHIP_PROGRESS_LATE) {
                scratch_value = CamTitlesBonusTime;
            } else {
                scratch_value = 6.0f;
            }
            scratch_value = (GamePlayTimer.time_elapsed + scratch_value) / 100.0f;
            ahead_position = scratch_value;
            if (scratch_value > CamTitlesSplineEnd) {
                flags->gunship.secondary = 1;
                scratch_value = CamTitlesSplineEnd;
            }

            PointAlongSpline(WORLD->sock_sys->socks[0].mid, scratch_value, &target, &heading, NULL, 0);

            if (ahead_position > 1.0f) {
                ahead_position = 1.0f;
            }
            PointAlongSpline(WORLD->sock_sys->socks[0].mid, ahead_position, &ahead, NULL, NULL, 0);

            // The spline's direction, then turned to point across it.
            NuVecRotateY(&direction, &v001, heading);
            GunshipANorm = direction;
            NuVecRotateY(&direction, &direction, 0x4000);
            mode_scratch.z = 0.0f;
            mode_scratch.x = 0.0f;
            shared_count = 0;
            for (i = 0; i < 2; ++i) {
                if (Player[i] != NULL) {
                    f32 projection;
                    scratch.x = Player[i]->collision_position.x - target.x;
                    scratch.z = Player[i]->collision_position.z - target.z;
                    ++shared_count;
                    projection = direction.z * scratch.z + direction.x * scratch.x;
                    mode_scratch.x = direction.x * projection + mode_scratch.x;
                    mode_scratch.z = projection * direction.z + mode_scratch.z;
                }
            }
            if (shared_count == 2) {
                mode_scratch.x *= 0.5f;
                mode_scratch.z *= 0.5f;
            }
            NuVecAdd(&position, &target, &GunshipAOffset);
            position.x += mode_scratch.x;
            position.z += mode_scratch.z;
            target.x = ahead.x + mode_scratch.x;
            target.z = ahead.z + mode_scratch.z;
            NuVecSub(&mode_scratch, &target, &position);
            pitch_override = -NuAtan2D(mode_scratch.y, NuFsqrt(mode_scratch.x * mode_scratch.x + mode_scratch.z * mode_scratch.z));
            yaw_override = NuAtan2D(mode_scratch.x, mode_scratch.z);
            position_seek = 8.0f;
            break;
        }

        default:
            break;
    }
    if (WORLD->current_level == SARLACCPITA_LDATA || WORLD->current_level == SARLACCPITC_LDATA) {
        position.x += 0.1f * NU_SIN_LUT(((u16)(((i32)(NuFmod(GameTimer.time_elapsed, 9.321f) / 9.321f * 65536.0f)))));
        position.y += 0.05f * NU_SIN_LUT(((u16)(((i32)(NuFmod(GameTimer.time_elapsed, 5.792f) / 5.792f * 65536.0f)))));
        position.z += 0.05f * NU_SIN_LUT(((u16)(((i32)(NuFmod(GameTimer.time_elapsed, 7.183f) / 7.183f * 65536.0f)))));
    }
    if (camera->mode == previous_mode) {
        if (previous_sock_position.sock_index != -1 && camera->sock_position.sock_index != -1 &&
            (camera->sock_position.candidate_count != previous_sock_position.candidate_count ||
             camera->sock_position.sock_index != previous_sock_position.sock_index)) {
            GameCam_Blend(camera, blend_duration, 0.0f, 1);
        } else if (camera->sock_position.sock_index != previous_sock_position.sock_index &&
                   (WORLD->current_level != DOGFIGHTA_LDATA ||
                    (previous_sock_position.sock_index != -1 && camera->sock_position.sock_index != -1))) {
            GameCam_Blend(camera, 1.0f, 0.0f, 1);
        }
    }
    if (camera->reset_blend != 0) {
        camera->blend_destination_position = position;
        camera->reset_blend = 0;
        camera->blend_destination_target = target;
    }
    if (camera->blend_time < camera->blend_duration) {
        if (camera->blend_curve > 0.0f) {
            camera->blend_curve -= FRAMETIME;
        } else {
            camera->blend_time += FRAMETIME;
            if (camera->blend_time > camera->blend_duration) {
                camera->blend_time = camera->blend_duration;
            }
        }
    }
    if (camera->blend_time < camera->blend_duration) {
        blend = camera->blend_time / camera->blend_duration;
        angle_blend = 2.0f * blend;
        if (angle_blend > 1.0f) {
            angle_blend = 1.0f;
        }
    } else {
        blend = angle_blend = 0.0f;
    }
    if (camera->blend_time < camera->blend_duration) {
        camera->blend_start_position.x =
            camera->blend_end_position.x + (camera->blend_destination_position.x - camera->blend_end_position.x) * blend;
        camera->blend_start_position.y =
            camera->blend_end_position.y + (camera->blend_destination_position.y - camera->blend_end_position.y) * blend;
        camera->blend_start_position.z =
            camera->blend_end_position.z + (camera->blend_destination_position.z - camera->blend_end_position.z) * blend;
        camera->blend_start_target.x =
            camera->blend_end_target.x + (camera->blend_destination_target.x - camera->blend_end_target.x) * blend;
        camera->blend_start_target.y =
            camera->blend_end_target.y + (camera->blend_destination_target.y - camera->blend_end_target.y) * blend;
        camera->blend_start_target.z =
            camera->blend_end_target.z + (camera->blend_destination_target.z - camera->blend_end_target.z) * blend;
    }
    // MATCH-EXCEPTION: the original names the position seek field once more ahead of these stores, in code that compiles
    // to nothing; the statement is assumed
    camera->position_seek = camera->position_seek;
    camera->position_seek = position_seek;
    camera->angle_seek = angle_seek;
    if (camera->mode != previous_mode && camera->blend_time >= camera->blend_duration) {
        camera->position = position;
        camera->position_seek = position_seek;
        camera->angle_seek = angle_seek;
    } else {
        if (camera->blend_time < camera->blend_duration) {
            position.x = camera->blend_start_position.x + (position.x - camera->blend_start_position.x) * blend;
            position.y = camera->blend_start_position.y + (position.y - camera->blend_start_position.y) * blend;
            position.z = camera->blend_start_position.z + (position.z - camera->blend_start_position.z) * blend;
        }
        // Fraction of the way to the wanted position this frame.
        scratch_value = position_seek * FRAMETIME;
        if (scratch_value > 1.0f) {
            scratch_value = 1.0f;
        }
        scratch_value *= CamStopBlend;
        camera->position.x += (position.x - camera->position.x) * scratch_value;
        camera->position.y += (position.y - camera->position.y) * scratch_value;
        camera->position.z += (position.z - camera->position.z) * scratch_value;
    }
    camera->desired_position = position;
    camera->target = target;
    dx = camera->target.x - camera->position.x;
    dy = camera->target.y - camera->position.y;
    dz = camera->target.z - camera->position.z;
    if (pitch_override == -1) {
        pitch = -NuAtan2D(dy, NuFsqrt(dx * dx + dz * dz)) & 0xffff;
    } else {
        pitch = pitch_override;
    }
    if (camera->blend_time < camera->blend_duration && camera->blend_mode == 2) {
        pitch = camera->blend_start_pitch + ((i32)(RotDiff(camera->blend_start_pitch, pitch) * angle_blend));
    }
    camera->desired_pitch = pitch;
    if (yaw_override == -1) {
        yaw = NuAtan2D(dx, dz);
    } else {
        yaw = yaw_override;
    }
    if (camera->blend_time < camera->blend_duration && camera->blend_mode == 2) {
        yaw = camera->blend_start_yaw + ((i32)(RotDiff(camera->blend_start_yaw, yaw) * angle_blend));
    }
    camera->desired_yaw = yaw;
    if (roll_override == -1) {
        roll = roll_hint_valid ? roll_hint : 0;
    } else {
        roll = roll_override;
    }
    if (camera->blend_time < camera->blend_duration && camera->blend_mode == 2) {
        roll = camera->blend_start_roll + ((i32)(RotDiff(camera->blend_start_roll, roll) * angle_blend));
    }
    camera->desired_roll = roll;
    if (camera->mode != previous_mode && camera->blend_time >= camera->blend_duration) {
        camera->pitch = pitch;
        camera->input_yaw = yaw;
        camera->roll = roll;
    } else {
        if (pitch_override != -1) {
            camera->pitch = pitch_override;
        } else {
            if (CameraVuAngleDifference(camera->pitch, pitch) < 0) {
                CamStopBlend += FRAMETIME;
                if (CamStopBlend > 1.0f) {
                    CamStopBlend = 1.0f;
                }
            }
            camera->pitch = SeekRot(camera->pitch, pitch, NuFsqrt(CamStopBlend) * camera->angle_seek);
        }
        if (yaw_override != -1) {
            camera->input_yaw = yaw_override;
        } else {
            camera->input_yaw = SeekRot(camera->input_yaw, yaw, camera->angle_seek * CamStopBlend);
        }
        if (roll_override != -1) {
            camera->roll = roll_override;
        } else {
            camera->roll =
                SeekRot(camera->roll, roll, (roll_seek_override > 0.0f ? roll_seek_override : camera->angle_seek) * CamStopBlend);
        }
    }
    pitch = camera->pitch;
    yaw = camera->input_yaw;
    roll = camera->roll;
    CamStopBlend += 0.1f * FRAMETIME;
    // Preserve NaNs on the quiet unordered path before clamping.
    if (CamStopBlend > 1.0f) {
        CamStopBlend = 1.0f;
    }
    GameCam_UpdateLookRot(camera);

    {
        shared_count = 0;
        memset(&orientation, 0, sizeof(orientation));
        for (i = 0; i < 2; i++) {
            if (Player[i] != NULL && (Player[i]->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0 && Player[i]->movement_mode == 4) {
                NuVecAdd(NUMTX_GET_ROW_VEC(&orientation, 0), NUMTX_GET_ROW_VEC(&orientation, 0),
                         NUMTX_GET_ROW_VEC(&Player[i]->player.vehicle_orientation, 0));
                NuVecAdd(NUMTX_GET_ROW_VEC(&orientation, 1), NUMTX_GET_ROW_VEC(&orientation, 1),
                         NUMTX_GET_ROW_VEC(&Player[i]->player.vehicle_orientation, 1));
                NuVecAdd(NUMTX_GET_ROW_VEC(&orientation, 2), NUMTX_GET_ROW_VEC(&orientation, 2),
                         NUMTX_GET_ROW_VEC(&Player[i]->player.vehicle_orientation, 2));
                shared_count++;
            }
        }
        if (shared_count > 0) {
            NuMtxSetIdentity(&camera->mtx);
            if (shared_count > 1) {
                // Averages the vehicles' axes.
                scratch_value = 1.0f / shared_count;
                NuVecScale(NUMTX_GET_ROW_VEC(&orientation, 0), NUMTX_GET_ROW_VEC(&orientation, 0), scratch_value);
                NuVecScale(NUMTX_GET_ROW_VEC(&orientation, 1), NUMTX_GET_ROW_VEC(&orientation, 1), scratch_value);
                NuVecScale(NUMTX_GET_ROW_VEC(&orientation, 2), NUMTX_GET_ROW_VEC(&orientation, 2), scratch_value);
                NuVecNorm(NUMTX_GET_ROW_VEC(&orientation, 0), NUMTX_GET_ROW_VEC(&orientation, 0));
                NuVecNorm(NUMTX_GET_ROW_VEC(&orientation, 1), NUMTX_GET_ROW_VEC(&orientation, 1));
                NuVecNorm(NUMTX_GET_ROW_VEC(&orientation, 2), NUMTX_GET_ROW_VEC(&orientation, 2));
            }
            *NUMTX_GET_ROW_VEC(&camera->mtx, 0) = *NUMTX_GET_ROW_VEC(&orientation, 0);
            *NUMTX_GET_ROW_VEC(&camera->mtx, 1) = *NUMTX_GET_ROW_VEC(&orientation, 1);
            *NUMTX_GET_ROW_VEC(&camera->mtx, 2) = *NUMTX_GET_ROW_VEC(&orientation, 2);
            NuMtxTranslate(&camera->mtx, &camera->position);
            camera->render_mtx = camera->mtx;
            NuMtxPreRotateZ(&camera->render_mtx, roll);
            NuVecNorm(NUMTX_GET_ROW_VEC(&camera->render_mtx, 0), NUMTX_GET_ROW_VEC(&camera->render_mtx, 0));
            NuVecNorm(NUMTX_GET_ROW_VEC(&camera->render_mtx, 1), NUMTX_GET_ROW_VEC(&camera->render_mtx, 1));
            NuVecNorm(NUMTX_GET_ROW_VEC(&camera->render_mtx, 2), NUMTX_GET_ROW_VEC(&camera->render_mtx, 2));
            camera->target_mtx = camera->render_mtx;
        } else {
            NuMtxSetRotationZ(&camera->mtx, roll);
            NuMtxRotateX(&camera->mtx, pitch + ((u16)(camera->adjusted_pitch_offset)));
            NuMtxRotateY(&camera->mtx, yaw + ((u16)(camera->adjusted_yaw_offset)));
            NuMtxTranslate(&camera->mtx, &camera->position);
            camera->render_mtx = camera->mtx;
            NuMtxSetRotationZ(&camera->target_mtx, roll);
            NuMtxRotateX(&camera->target_mtx, pitch);
            NuMtxRotateY(&camera->target_mtx, yaw);
            NuMtxTranslate(&camera->target_mtx, &camera->position);
        }
        if (camera->judder_time > 0.0f) {
            camera->judder_time -= FRAMETIME;
            if (camera->judder_time > 0.0f) {
                i32 phase;
                f32 swing;
                // Whole turns of the judder, in degrees.
                i = (((i32)(camera->judder_duration / 0.333f)) + 1) * 360;
                phase = (i32)(((camera->judder_duration - camera->judder_time) / camera->judder_duration) * ((i * 0x10000) / 360));
                // Judder angle.
                swing = 546.0f * camera->judder_duration;
                swing = NU_SIN_LUT(phase) * swing;
                scratch_value = (camera->judder_time / camera->judder_duration) * swing;
                if (camera->judder_reverse) {
                    scratch_value = -scratch_value;
                }
                if (camera->judder_axis == 0) {
                    NuMtxPreRotateX(&camera->render_mtx, ((u16)(((i32)(scratch_value)))));
                } else if (camera->judder_axis == 1) {
                    NuMtxPreRotateY(&camera->render_mtx, ((u16)(scratch_value)));
                } else {
                    NuMtxPreRotateZ(&camera->render_mtx, ((u16)(scratch_value)));
                }
            }
        }
        {
            GIZMO *window = GizmoFindByName(WORLD->gizmo_sys, blowup_gizmotype_id, "window_frame1");
            if (Cheat_PowerUpActive(-1)) {
                camera_shake = 0.5f;
            } else if (WORLD->current_level == SPEEDERCHASEA_LDATA && !disable_narrow_socks && camera->sock_position.sock_index == 1) {
                camera_shake = 0.5f;
            } else if (WORLD->current_level == CLOUDCITYTRAPB_LDATA && window != NULL && window->object != NULL &&
                       (window->blowup->status_flags & BLOWUP_STATUS_BLOWN_UP) != 0 &&
                       (camera->sock_position.sock_index == 0 || camera->sock_position.sock_index == 1)) {
                camera_shake = 0.5f;
            } else if (WORLD->current_level == DEATHSTAR2BATTLED_LDATA && LevFlag.bytes[0] > 0) {
                camera_shake = 1.5f;
            } else {
                for (i = 0; i < 2; i++) {
                    if (Player[i] != NULL && (Player[i]->flags_1fc & APIOBJECT_FLAG_PLAYER_ACTIVE) != 0) {
                        if (WORLD->current_level == DEATHSTARBATTLED_LDATA &&
                            ObjInNarrowSock(Player[i], WORLD->sock_sys, WORLD->level_idx)) {
                            camera_shake = 0.6f;
                            break;
                        }
                        if (Player[i]->pod_boost_timer > 0.0f && WORLD->area != NULL &&
                            (WORLD->area == PODRACE_ADATA || WORLD->area == PODSPRINT_ADATA)) {
                            camera_shake = Player[i]->pod_boost_timer * CamPodShakeScale;
                            break;
                        }
                    }
                }
            }
            GameCam_UpdateShake(camera, camera_shake);
            camera->shaken_right = *NUMTX_GET_ROW_VEC(&camera->render_mtx, 0);
            camera->shaken_up = *NUMTX_GET_ROW_VEC(&camera->render_mtx, 1);
            camera->dir = *NUMTX_GET_ROW_VEC(&camera->render_mtx, 2);
            pNuCam->mtx = camera->render_mtx;
            NuCameraSet(pNuCam);
            MakePlayPlanes(camera);
            UpdatePlayerCameraOcclusion();
        }
    }
}

void InitCameraTargetMaterial(void) {
}

void DrawCameraTarget(void) {
}

void DrawCameraTarget2(void) {
}

i32 GoingForwardsAlongNarrowSock(GAMEOBJECT *object) {
    i32 forwards;
    if (object->player.in_narrow_socket != 0) {
        i32 context;
        u16 heading = object->sock_heading;
        forwards = abs(RotDiff(heading, object->movement_angle)) < 0x4000;
        context = object->player.character_context;
        if (context == CHARACTER_CONTEXT_TURN && object->player.context_timer < object->player.context_duration * (f64)0.8f) {
            forwards = 1 - forwards;
        }
        return forwards;
    }
    return 0;
}
