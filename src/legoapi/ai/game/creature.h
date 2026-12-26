#pragma once

#include "nu2api/nucore/common.h"

#include "gameapi/ai/aisys/aisys.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/lib/camera.h"
#include "legoapi/world/level.h"

#ifdef __cplusplus
extern "C" {
#endif
    extern f32 ComplexShadowBase;
    void ConfigureComplexShadow(GAMEOBJECT *object);
    void TerrainPlayer(GAMEOBJECT *);
    extern i32 NOTERRAINSTOP;
    extern i16 PunchRangeCompanionId;
    extern i32 NOTERRAINSTOP;
    extern f32 TerrainPlayerOtherMovementScale;
    extern f32 TerrainPlayerBikeMovementScale;
    extern f32 TerrainPlayerPlatConnectTolerance;
    extern i32 TerrainPlayerShadowFix;
    extern i16 ID_DEFAULTCHARACTER_A;
    extern i16 ID_DEFAULTCHARACTER_B;
    extern f32 WaitingForCharacterTime;
    extern f32 spline_seek_pos;
    extern f32 spline_seek_ang;
    extern f32 spline_xoffset_speed_seek;
    extern f32 spline_xoffset_speed_roll;
    void DeactivateGameObject(GAMEOBJECT *);
    extern f32 PlayerPadCurrentSpeed[2];
    extern f32 PlayerPadPreviousSpeed[2];
    extern u16 PlayerPadCurrentAngle[2];
    extern u16 PlayerPadPreviousAngle[2];
    i32 AnakinGreenSabre(GAMEOBJECT *);
    GAMEOBJECT *GetOtherActivePlayer(GAMEOBJECT *);
    extern i32 waiting_for_character;

    void StoreProgressAICharacter(LEVEL_PROGRESS *progress);
    void AICreatureResumeScript(GAMEOBJECT *);
    void PlayerInitCapabilitiesVariant0(GAMEOBJECT *);
    void ResetPlayerPacket(PLAYERPACKET *, CHARACTERDATA *);
    void SetGameObjectCharacterData(GAMEOBJECT *);
    void ResetCharacterIdle(GAMEOBJECT *, i32, i32);
    void ResetPlayerMoves(GAMEOBJECT *);
    void ResetPlayerAI(GAMEOBJECT *);

    void ResetAICreature(GAMEOBJECT *, AISYS *);
    void ResetAICreatures(AISYS *);
    void KeepOnScreen(GAMEOBJECT *);

    extern KEEP_SCREEN_PLANE PlayPlane[6];
    extern i16 id_GLIDEPACK;
    extern i16 id_PENGUIN;
    extern i16 id_UMBRELLA;
    extern i16 PermanentWeirdo1Id;
    extern i16 PermanentWeirdo2Id;
    extern i16 DefaultAnimationJabbaId;
    void UpdateCharacterIdle(GAMEOBJECT *);
    extern i16 DefaultAnimationJabbaId;
    void FixUpCharacters(CHARFIXUP *);
    void ExtraCharacterFixUpAfterConfig(void);
    void MovePlayer(struct gameobject_s *object);
    void MovePlayerSpline(struct gameobject_s *object);
    i32 SpawnMeleeCreatureType(i32 type);
    void DrawGameObjectsDraw(i32 pass);
    void ResetPlayer(struct gameobject_s *arg0, i32 arg1, struct nuvec_s *arg2, i32 arg3);
    void DrawWeapon_SetSabreObjects(struct gameobject_s *object, i32 red, i32 green, i32 blue, i32 purple, i32 *models, i32 *hilt);
    struct AILOCATOR *getSpawnLocator(f32 clip_radius, char *name);
    extern i32 CharacterLoadAreaModels;
    void InitAICreatures(AISYS *);
    extern i16 id_HENCHMAN;
    extern i16 id_TWOFACE;
    i32 ObjLookingWithLeftStick(GAMEOBJECT *object);
    void ClearAICreatures(void);
    void PlayerSetCurrentHp(GAMEOBJECT *object, i8 hitpoints);
    i32 DrawGameObjectsProcess(void);
    i32 MakePlayerList(i32);
    void DrawGameObjects(void);
    GAMEOBJECT *ActivateCharacter(char *, NUVEC *, i32);
    extern i32 GameDrawCharacterModel(CHARACTER_MODEL_LAYERS *, ANIMPACKET *, NUMTX *, NUMTX *, NUMTX *, NUMTX *, GAMEOBJECT *, u32);
    i32 ActivePlayerInRange(NUVEC *position, f32 range_squared, f32 *distance_squared);
    void DeactivateCharacter(char *);
    i32 GameDrawCharacterModel(CHARACTER_MODEL_LAYERS *, ANIMPACKET *, NUMTX *, NUMTX *, NUMTX *, NUMTX *, GAMEOBJECT *, u32);
    extern ANIM_REDIRECT AnimRedirectList_LSW[41];
    extern ANIM_REDIRECT AnimRedirectList_Batman[1];
    extern i16 id_HARLEQUINN;
    extern i16 id_JACKINABOX;
    extern i16 id_CLAYFACE;
    extern i16 id_POISONIVY;
    extern i16 id_PRINCESSLEIA;
    extern i16 id_CAPTAINANTILLES;
    extern i16 id_NAFFDROID3;
    extern i16 id_KITFISTO;
    extern i16 id_R2D2;
    extern i16 id_CROCODILE;
    extern i16 id_MINISANDCRAWLER;
    extern i16 id_GASGANOSPOD;
    extern i16 id_ANOTHERMISCPOD;
    extern i16 id_ANOTHERMISCPOD2;
    extern i16 id_DROIDSTARFIGHTER;
#ifdef __cplusplus
}
#endif
