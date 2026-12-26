#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/world/level.h"

struct FRAME_PAD;

#ifdef __cplusplus
extern "C" {
#endif
    extern struct FRAME_PAD *Game_NuPad_Store[2];
    i32 StartupParseArgument(i32 count, char **arguments);
    extern const char *StartupDatNames[7];
    extern i32 SUPERBUFFERSIZE;
    extern VARIPTR original_permbuffer_base;
    extern char InitOnceCurrentDirectory[260];
    extern const char *SaveIconName;
    extern char SaveUnicodeName[64];
    extern i32 CHARACTERBUFFERSIZE;
#ifdef __cplusplus
    void PcControlPlaySound(i32);
#ifdef __cplusplus
}
#endif
#endif
#ifdef __cplusplus
extern "C" {
#endif
    extern i32 InitOnceFileMode;
    extern i32 InitOnceSelector34;
    extern i32 InitOnceDvd;
    extern i32 InitOnceHostFs;
    extern i32 InitOnceEject;

    extern LEVELFIXUP LevelFixupStartup[2];
    extern char HubButtonStringBuffer[];
    extern struct FADEINFO_s *pFadeInfo;
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
i32 PcInputCommandAllowed(i32 port, i32 command);
#endif
