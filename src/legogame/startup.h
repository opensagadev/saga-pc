#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/characters/core/character.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/legoapi_types.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/numtl.h"

struct PC_CONTROL_CONFIG;

#ifdef __cplusplus
extern "C" {
#endif
    extern volatile i32 PermDataLoaded;
    extern volatile i32 LoadPerm_LanguageSelect;
    extern volatile i32 LoadPerm_StringsLoaded;
    extern NUGSCN *save_icon_scene;
    extern LEVELSPLINE LevelSplinesTable[26];
    extern i32 LevelHackDataSize;
    extern i16 ID_DEFAULTCHARACTER_LSW_A;
    extern i16 ID_DEFAULTCHARACTER_LSW_B;
    void LoadPerm(void);
    extern API_EXTRA_ACTION PlayerExtraActionInfo[33];
    extern void *PlayerBlockActionInfo;
    f32 LoadPermFadeAlpha(f32 t, f32 duration);
    void LoadPermLoadLegalTexture(void);
    void StartPerm(void);
    void EndPerm(void);
    void LoadPermData(void *process);
#ifdef __cplusplus
    void PcControlRegister(struct PC_CONTROL_CONFIG *, VARIPTR *, VARIPTR *);
    void LoadPermProgressDraw(f32, f32, f32);
#ifdef __cplusplus
}
#endif
#endif
#ifdef __cplusplus
extern "C" {
#endif
    extern CHARFIXUP CharacterFixupTable[219];

    extern TEXTENTRY Text_TableMenu[167];
    extern TEXTENTRY Text_TableGame[347];
    extern TEXTENTRY Text_TableMain[706];
    extern char *txt;
    extern i32 LEGOMENU_TITLES;
    extern i32 ConvertOldPickups;
    extern GAMEAUDIO GameAudioLsw;
    extern GAMEAUDIO GameAudioAlternate;
    extern char *TexAnimScriptNamesTitle[3];
    extern char *TexAnimScriptNamesGame[32];
#ifdef __cplusplus
}
#endif
