#include <new>
#include "gameapi/apitext.h"
#include "gameapi/gui/apimenu.h"
#include "globals.h"
#include "legoapi/characters/core/character.h"
#include "legoapi/characters/core/customiser.h"
#include "legoapi/core/startup/text.h"
#include "legoapi/lib/text.h"
#include "legoapi/menus/core/text.h"
#include "legoapi/world/levels.h"
#include "legogame/game.h"
#include "nu2api/nucore/nuapi.h"
#include "nu2api/nucore/nustring.h"
#include <stdio.h>
#include <string.h>
#include "legoapi/legoapi_types.h"
#include "legoapi/lib/hub.h"
#include "legoapi/menus/core/panel.h"
#include "legoapi/menus/screens/customise.h"
#include "legoapi/menus/screens/menu.h"
#include "legoapi/menus/screens/shop.h"
#include "legoapi/world/missions.h"
#include "legogame/gamestatus.h"
#include "legogame/startup.h"
#include "legoapi/text_tables.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" void TextNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()
TEXTCRAWL TextCrawlLsw = {&TextCrawlChapterId, &TextCrawlVehicleBonusId, &TextCrawlCharacterBonusId, 3, 0, {0, 0}};

extern "C" {
    LANGUAGEDATA Game_LanguageList[7] = {{1, apitxt_ENGLISH}, {2, apitxt_FRENCH}, {4, apitxt_GERMAN}, {5, apitxt_ITALIAN},
                                         {3, apitxt_SPANISH}, {8, apitxt_DANISH}, {-1, NULL}};
}

void Text_SetLanguage_Game(i32 language) {
    switch (language) {
        case NULANGUAGE_GERMAN:
            INTROTEXT_Y = 0.13f;
            INTROTEXT_SCALE = 0.575f;
            break;
        case NULANGUAGE_FRENCH:
            INTROTEXT_Y = 0.115f;
            INTROTEXT_SCALE = 0.5f;
            break;
        case NULANGUAGE_SPANISH:
            INTROTEXT_Y = 0.14f;
            INTROTEXT_SCALE = 0.61f;
            break;
        case NULANGUAGE_DANISH:
            INTROTEXT_Y = 0.15f;
            INTROTEXT_SCALE = 0.67f;
            break;
        case NULANGUAGE_ITALIAN:
            INTROTEXT_Y = 0.17f;
            INTROTEXT_SCALE = 0.76f;
            break;
        case NULANGUAGE_JAPANESE:
            INTROTEXT_Y = 0.0f;
            INTROTEXT_SCALE = 1.8f;
            break;
        default:
            INTROTEXT_Y = 0.175f;
            INTROTEXT_SCALE = 0.79f;
            break;
    }
}

i16 TextCrawlChapterId = 0;
i16 TextCrawlVehicleBonusId = 0;
i16 TextCrawlCharacterBonusId = 0;
i16 tNULL = 0;
i16 tUNKNOWN = 0;
i16 tENGLISH = 0;
i16 tFRENCH = 0;
i16 tGERMAN = 0;
i16 tITALIAN = 0;
i16 tSPANISH = 0;
i16 tDANISH = 0;

void Text_InitDefaultStrings(void) {
    TTab[tNULL] = txt_NULL;
    TTab[tUNKNOWN] = txt_UNKNOWN;
    TTab[tENGLISH] = apitxt_ENGLISH;
    TTab[tFRENCH] = apitxt_FRENCH;
    TTab[tGERMAN] = apitxt_GERMAN;
    TTab[tITALIAN] = apitxt_ITALIAN;
    TTab[tSPANISH] = apitxt_SPANISH;
    TTab[tDANISH] = apitxt_DANISH;
}

void Text_DecodeButtons(char *source, char *destination) {
    if (NuStrICmp(source, "wibble") == 0) {
        NuStrCpy(destination, "cross");
    }
}

/* Empty. */
void Text_FillInExtendedSaveInfo(void) {
}

void Text_LoadStrings(VARIPTR *buffer, VARIPTR *buffer_end) {
    char language[32];
    char path[256];
    u8 *string_buffer = (u8 *)buffer->void_ptr;

    TextRegisterButtonMapFn(Text_DecodeButtons);
    NuStrCpy(language, Text_GetLanguagePath(Text_Language));

    NuStrCpy(path, "stuff\\text\\");
    NuStrCat(path, language);
    NuStrCat(path, ".txt");
    Text_LoadAndFixUpStrings(path, &string_buffer, TTab, 0x70d);

    if (StartupGameFlag1 != 0) {
        IntroText_SetTextID(tALONGTIMEAGO);
    } else {
        NuStrCpy(path, "stuff\\text\\");
        NuStrCat(path, language);
        NuStrCat(path, "_api.txt");
        Text_LoadAndFixUpStrings(path, &string_buffer, TTab, 0x70d);
    }

    buffer->addr = ((u32)string_buffer + 3U) & ~3U;

    if (TTab[dat_00880894] != NULL) {
        NuStrCpy(Game.customiser_start[0].name, TTab[dat_00880894]);
    }
    if (TTab[dat_00880898] != NULL) {
        NuStrCpy(Game.customiser_start[1].name, TTab[dat_00880898]);
    }
    FinishWeirdoNames(-1);
    Customiser_InitNames(CharacterCustomiser);
    MenuLoadTechnicalStrings("stuff\\text\\trc.csv", language, buffer, *buffer_end);
}

extern "C" {
    i16 dat_008806dc = 0;
    i16 dat_008806e0 = 0;
    i16 dat_008806e4 = 0;
    i16 dat_008806e8 = 0;
    i16 dat_008806ec = 0;
    i32 dat_008806f0 = 0;
    i16 dat_008806f4 = 0;
    i16 dat_008806f8 = 0;
    i16 dat_008806fc = 0;
    i16 dat_00880700 = 0;
    i16 dat_00880704 = 0;
    i16 dat_00880708 = 0;
    i16 dat_0088070c = 0;
    i16 dat_00880710 = 0;
    i16 dat_00880714 = 0;
    i16 dat_00880718 = 0;
    i16 dat_0088071c = 0;
    i16 dat_00880720 = 0;
    i16 dat_00880724 = 0;
    i16 dat_00880728 = 0;
    i16 dat_0088072c = 0;
    i16 dat_00880730 = 0;
    i16 dat_00880734 = 0;
    i16 dat_00880738 = 0;
    i16 dat_0088073c = 0;
    i16 dat_00880740 = 0;
    i16 dat_00880744 = 0;
    i16 dat_00880748 = 0;
    i16 dat_0088074c = 0;
    i16 dat_00880750 = 0;
    i16 dat_00880754 = 0;
    i16 dat_00880758 = 0;
    i16 dat_0088075c = 0;
    i16 dat_00880760 = 0;
    i16 dat_00880764 = 0;
    i16 dat_00880768 = 0;
    i16 dat_0088076c = 0;
    i16 dat_00880770 = 0;
    i16 dat_00880774 = 0;
    i16 dat_00880778 = 0;
    i16 dat_0088077c = 0;
    i16 dat_00880780 = 0;
    i16 dat_00880784 = 0;
    i16 dat_00880788 = 0;
    i16 dat_0088078c = 0;
    i16 dat_00880790 = 0;
    i16 dat_00880794 = 0;
    i16 dat_00880798 = 0;
    i16 dat_0088079c = 0;
    i16 dat_008807a0 = 0;
    i16 dat_008807a4 = 0;
    i16 PermanentBountyTitleId = 0;
    i16 PCArcadeModeText0 = 0;
    i16 PCArcadeModeText1 = 0;
    i16 PCArcadeModeText2 = 0;
    i16 dat_008807b8 = 0;
    i16 dat_008807bc = 0;
    i16 dat_008807c0 = 0;
    i16 dat_008807c4 = 0;
    i16 dat_008807c8 = 0;
    i16 dat_008807cc = 0;
    i16 dat_008807d0 = 0;
    i16 dat_008807d4 = 0;
    i16 PermanentAllTitleId = 0;
    i16 PermanentBlasterTitleId = 0;
    i16 PCArcadeModeText = 0;
    i16 dat_008807e4 = 0;
    i16 dat_008807e8 = 0;
    i16 dat_008807ec = 0;
    i16 dat_008807f0 = 0;
    i16 dat_008807f4 = 0;
    i16 PCArcadePlayText = 0;
    i16 dat_008807fc = 0;
    i16 dat_00880800 = 0;
    i16 tCLIPi = 0;
    i16 tINTRO = 0;
    i16 tMIDTRO = 0;
    i16 tOUTRO = 0;
    i16 tENDING = 0;
    i16 dat_00880818 = 0;
    i16 dat_0088081c = 0;
    i16 dat_00880820 = 0;
    i16 dat_00880824 = 0;
    i16 dat_00880828 = 0;
    i16 dat_0088082c = 0;
    i16 dat_00880830 = 0;
    i16 dat_00880834 = 0;
    i16 dat_00880838 = 0;
    i16 dat_0088083c = 0;
    i16 dat_00880840 = 0;
    i16 dat_00880844 = 0;
    i16 dat_00880848 = 0;
    i16 dat_0088084c = 0;
    i16 dat_00880850 = 0;
    i16 dat_00880854 = 0;
    i16 dat_00880858 = 0;
    i16 dat_0088085c = 0;
    i16 dat_00880860 = 0;
    i16 dat_00880864 = 0;
    i16 dat_00880868 = 0;
    i16 dat_0088086c = 0;
    i16 dat_00880870 = 0;
    i16 dat_00880874 = 0;
    i16 tON = 0;
    i16 tOFF = 0;
    i16 dat_00880880 = 0;
    i16 tACCEPT = 0;
    i16 dat_00880888 = 0;
    i16 tBACK = 0;
    i16 dat_00880890 = 0;
    i16 dat_00880894 = 0;
    i16 dat_00880898 = 0;
    i16 dat_0088089c = 0;
    i16 dat_008808a0 = 0;
    i16 dat_008808a4 = 0;
    i16 dat_008808a8 = 0;
    i16 dat_008808ac = 0;
    i16 dat_008808b0 = 0;
    i16 dat_008808b4 = 0;
    i16 dat_008808b8 = 0;
    i16 dat_008808bc = 0;
    i16 dat_008808c0 = 0;
    i16 dat_008808c4 = 0;
    i16 dat_008808c8 = 0;
    i16 dat_008808cc = 0;
    i16 dat_008808d0 = 0;
    i16 dat_008808d4 = 0;
    i16 dat_008808d8 = 0;
    i16 PCArcadeLevelText = 0;
    i16 dat_008808e0 = 0;
    i16 dat_008808e4 = 0;
    i16 dat_008808e8 = 0;
    i16 dat_008808ec = 0;
    i16 dat_008808f0 = 0;
    i16 dat_008808f4 = 0;
    i16 dat_008808f8 = 0;
    i16 dat_008808fc = 0;
    i16 dat_00880900 = 0;
    i16 dat_00880904 = 0;
    i16 dat_00880908 = 0;
    i16 dat_0088090c = 0;
    i16 dat_00880910 = 0;
    i16 dat_00880914 = 0;
    i16 tAUDIOVOLUME = 0;
    i16 dat_0088091c = 0;
    i16 dat_00880920 = 0;
    i16 dat_00880924 = 0;
    i16 dat_00880928 = 0;
    i16 dat_0088092c = 0;
    i16 dat_00880930 = 0;
    i16 dat_00880934 = 0;
    i16 dat_00880938 = 0;
    i16 tMUSIC = 0;
    i16 dat_00880940 = 0;
    i16 dat_00880944 = 0;
    i16 dat_00880948 = 0;
    i16 dat_0088094c = 0;
    i16 dat_00880950 = 0;
    i16 dat_00880954 = 0;
    i16 dat_00880958 = 0;
    i16 dat_0088095c = 0;
    i16 dat_00880960 = 0;
    i16 tBATMANSUIT = 0;
    i16 tSHADOWSUIT = 0;
    i16 tGLIDESUIT = 0;
    i16 tDEMOLITIONSUIT = 0;
    i16 tSONARSUIT = 0;
    i16 tROBINSUIT = 0;
    i16 tWATERSUIT = 0;
    i16 tTECHNOLOGYSUIT = 0;
    i16 tMAGNETSUIT = 0;
    i16 tATTRACTSUIT = 0;
    i16 dat_0088098c = 0;
    i16 tEXTRATOGGLE = 0;
    i16 tDISGUISES = 0;
    i16 tSUPERBLASTERS = 0;
    i16 tFASTFORCE = 0;
    i16 tINVINCIBILITY = 0;
    i16 tSCOREX2 = 0;
    i16 tFASTBUILD = 0;
    i16 tSCOREX4 = 0;
    i16 tREGENERATE = 0;
    i16 tMINIKITDETECTOR = 0;
    i16 tSCOREX6 = 0;
    i16 tSUPERZAPPER = 0;
    i16 tROCKETS = 0;
    i16 tSCOREX8 = 0;
    i16 tSCOREX10 = 0;
    i16 tADAPTIVEDIFFICULTY = 0;
    i16 tSILHOUETTES = 0;
    i16 dat_008809d4 = 0;
    i16 dat_008809d8 = 0;
    i16 dat_008809dc = 0;
    i16 dat_008809e0 = 0;
    i16 dat_008809e4 = 0;
    i16 dat_008809e8 = 0;
    i16 dat_008809ec = 0;
    i16 dat_008809f0 = 0;
    i16 dat_008809f4 = 0;
    i16 dat_008809f8 = 0;
    i16 dat_008809fc = 0;
    i16 dat_00880a00 = 0;
    i16 dat_00880a04 = 0;
    i16 dat_00880a08 = 0;
    i16 dat_00880a0c = 0;
    i16 dat_00880a10 = 0;
    i16 dat_00880a14 = 0;
    i16 dat_00880a18 = 0;
    i16 dat_00880a1c = 0;
    i16 dat_00880a20 = 0;
    i16 dat_00880a24 = 0;
    i16 dat_00880a28 = 0;
    i16 dat_00880a2c = 0;
    i16 dat_00880a30 = 0;
    i16 dat_00880a34 = 0;
    i16 dat_00880a38 = 0;
    i16 dat_00880a3c = 0;
    i16 dat_00880a40 = 0;
    i16 dat_00880a44 = 0;
    i16 dat_00880a48 = 0;
    i16 dat_00880a4c = 0;
    i16 dat_00880a50 = 0;
    i16 dat_00880a54 = 0;
    i16 dat_00880a58 = 0;
    i16 dat_00880a5c = 0;
    i16 dat_00880a60 = 0;
    i16 dat_00880a64 = 0;
    i16 dat_00880a68 = 0;
    i16 dat_00880a6c = 0;
    i16 dat_00880a70 = 0;
    i16 dat_00880a74 = 0;
    i16 dat_00880a78 = 0;
    i16 dat_00880a7c = 0;
    i16 dat_00880a80 = 0;
    i16 dat_00880a84 = 0;
    i16 dat_00880a88 = 0;
    i16 dat_00880a8c = 0;
    i16 dat_00880a90 = 0;
    i16 dat_00880a94 = 0;
    i16 dat_00880a98 = 0;
    i16 dat_00880a9c = 0;
    i16 dat_00880aa0 = 0;
    i16 dat_00880aa4 = 0;
    i16 dat_00880aa8 = 0;
    i16 dat_00880aac = 0;
    i16 dat_00880ab0 = 0;
    i16 dat_00880ab4 = 0;
    i16 dat_00880ab8 = 0;
    i16 dat_00880abc = 0;
    i16 dat_00880ac0 = 0;
    i16 dat_00880ac4 = 0;
    i16 dat_00880ac8 = 0;
    i16 dat_00880acc = 0;
    i16 dat_00880ad0 = 0;
    i16 dat_00880ad4 = 0;
    i16 dat_00880ad8 = 0;
    i16 dat_00880adc = 0;
    i16 dat_00880ae0 = 0;
    i16 dat_00880ae4 = 0;
    i16 dat_00880ae8 = 0;
    i16 dat_00880aec = 0;
    i16 dat_00880af0 = 0;
    i16 dat_00880af4 = 0;
    i16 dat_00880af8 = 0;
    i16 dat_00880afc = 0;
    i16 dat_00880b00 = 0;
    i16 dat_00880b04 = 0;
    i16 dat_00880b08 = 0;
    i16 dat_00880b0c = 0;
    i16 dat_00880b10 = 0;
    i16 dat_00880b14 = 0;
    i16 dat_00880b18 = 0;
    i16 dat_00880b1c = 0;
    i16 dat_00880b20 = 0;
    i16 dat_00880b24 = 0;
    i16 dat_00880b28 = 0;
    i16 dat_00880b2c = 0;
    i16 dat_00880b30 = 0;
    i16 dat_00880b34 = 0;
    i16 dat_00880b38 = 0;
    i16 dat_00880b3c = 0;
    i16 dat_00880b40 = 0;
    i16 dat_00880b44 = 0;
    i16 dat_00880b48 = 0;
    i16 dat_00880b4c = 0;
    i16 dat_00880b50 = 0;
    i16 dat_00880b54 = 0;
    i16 dat_00880b58 = 0;
    i16 dat_00880b5c = 0;
    i16 dat_00880b60 = 0;
    i16 dat_00880b64 = 0;
    i16 dat_00880b68 = 0;
    i16 dat_00880b6c = 0;
    i16 dat_00880b70 = 0;
    i16 dat_00880b74 = 0;
    i16 dat_00880b78 = 0;
    i16 dat_00880b7c = 0;
    i16 dat_00880b80 = 0;
    i16 dat_00880b84 = 0;
    i16 dat_00880b88 = 0;
    i16 dat_00880b8c = 0;
    i16 dat_00880b90 = 0;
    i16 dat_00880b94 = 0;
    i16 dat_00880b98 = 0;
    i16 dat_00880b9c = 0;
    i16 dat_00880ba0 = 0;
    i16 dat_00880ba4 = 0;
    i16 dat_00880ba8 = 0;
    i16 dat_00880bac = 0;
    i16 dat_00880bb0 = 0;
    i16 dat_00880bb4 = 0;
    i16 dat_00880bb8 = 0;
    i16 dat_00880bbc = 0;
    i16 dat_00880bc0 = 0;
    i16 dat_00880bc4 = 0;
    i16 dat_00880bc8 = 0;
    i16 dat_00880bcc = 0;
    i16 dat_00880bd0 = 0;
    i16 dat_00880bd4 = 0;
    i16 dat_00880bd8 = 0;
    i16 dat_00880bdc = 0;
    i16 dat_00880be0 = 0;
    i16 dat_00880be4 = 0;
    i16 dat_00880be8 = 0;
    i16 dat_00880bec = 0;
    i16 dat_00880bf0 = 0;
    i16 dat_00880bf4 = 0;
    i16 dat_00880bf8 = 0;
    i16 dat_00880bfc = 0;
    i16 dat_00880c00 = 0;
    i16 dat_00880c04 = 0;
    i16 dat_00880c08 = 0;
    i16 dat_00880c0c = 0;
    i16 dat_00880c10 = 0;
    i16 dat_00880c14 = 0;
    i16 dat_00880c18 = 0;
    i16 dat_00880c1c = 0;
    i16 dat_00880c20 = 0;
    i16 dat_00880c24 = 0;
    i32 dat_00880c28[3] = {0};
    i16 dat_00880c34 = 0;
    i16 dat_00880c38 = 0;
    i16 dat_00880c3c = 0;
    i16 dat_00880c40 = 0;
    i16 dat_00880c44 = 0;
    i16 dat_00880c48 = 0;
    i16 dat_00880c4c = 0;
    i16 dat_00880c50 = 0;
    i16 dat_00880c54 = 0;
    i16 dat_00880c58 = 0;
    i16 dat_00880c5c = 0;
    i16 dat_00880c60 = 0;
    i16 dat_00880c64 = 0;
    i16 dat_00880c68 = 0;
    i16 dat_00880c6c = 0;
    i16 dat_00880c70 = 0;
    i16 dat_00880c74 = 0;
    i16 dat_00880c78 = 0;
    i16 dat_00880c7c = 0;
    i16 dat_00880c80 = 0;
    i16 dat_00880c84 = 0;
    i16 tTOUCHTOSTART = 0;
    i16 dat_00880c8c = 0;
    i16 dat_00880c90 = 0;
    i16 dat_00880c94 = 0;
    i16 dat_00880c98 = 0;
    i16 dat_00880c9c = 0;
    i16 dat_00880ca0 = 0;
    i16 dat_00880ca4 = 0;
    i16 dat_00880ca8 = 0;
    i16 dat_00880cac = 0;
    i16 dat_00880cb0 = 0;
    i16 dat_00880cb4 = 0;
    i16 dat_00880cb8 = 0;
    i16 dat_00880cbc = 0;
    i16 dat_00880cc0 = 0;
    i16 dat_00880cc4 = 0;
    i16 dat_00880cc8 = 0;
    i16 dat_00880ccc = 0;
    i16 dat_00880cd0 = 0;
    i16 dat_00880cd4 = 0;
    i16 dat_00880cd8 = 0;
    i16 dat_00880cdc = 0;
    i16 dat_00880ce0 = 0;
    i16 dat_00880ce4 = 0;
    i16 dat_00880ce8 = 0;
    i16 dat_00880cec = 0;
    i16 dat_00880cf0 = 0;
    i16 dat_00880cf4 = 0;
    i16 dat_00880cf8 = 0;
    i16 dat_00880cfc = 0;
    i16 dat_00880d00 = 0;
    i16 dat_00880d04 = 0;
    i16 dat_00880d08 = 0;
    i16 dat_00880d0c = 0;
    i16 dat_00880d10 = 0;
    i16 dat_00880d14 = 0;
    i16 dat_00880d18 = 0;
    i16 dat_00880d1c = 0;
    i16 dat_00880d20 = 0;
    i16 dat_00880d24 = 0;
    i16 dat_00880d28 = 0;
    i16 dat_00880d2c = 0;
    i16 dat_00880d30 = 0;
    i16 dat_00880d34 = 0;
    i16 dat_00880d38 = 0;
    i16 dat_00880d3c = 0;
    i16 dat_00880d40 = 0;
    i16 dat_00880d44 = 0;
    i16 dat_00880d48 = 0;
    i16 dat_00880d4c = 0;
    i16 dat_00880d50 = 0;
    i16 dat_00880d54 = 0;
    i16 dat_00880d58 = 0;
    i16 dat_00880d5c = 0;
    i16 dat_00880d60 = 0;
    i16 dat_00880d64 = 0;
    i16 dat_00880d68 = 0;
    i16 dat_00880d6c = 0;
    i16 dat_00880d70 = 0;
    i16 dat_00880d74 = 0;
    i16 dat_00880d78 = 0;
    i16 dat_00880d7c = 0;
    i16 dat_00880d80 = 0;
    i16 dat_00880d84 = 0;
    i16 dat_00880d88 = 0;
    i16 dat_00880d8c = 0;
    i16 dat_00880d90 = 0;
    i16 dat_00880d94 = 0;
    i16 dat_00880d98 = 0;
    i16 dat_00880d9c = 0;
    i16 dat_00880da0 = 0;
    i16 dat_00880da4 = 0;
    i16 dat_00880da8 = 0;
    i16 dat_00880dac = 0;
    i16 dat_00880db0 = 0;
    i16 dat_00880db4 = 0;
    i16 dat_00880db8 = 0;
    i16 dat_00880dbc = 0;
    i16 dat_00880dc0 = 0;
    i16 dat_00880dc4 = 0;
    i16 dat_00880dc8 = 0;
    i16 dat_00880dcc = 0;
    i16 dat_00880dd0 = 0;
    i16 dat_00880dd4 = 0;
    i16 dat_00880dd8 = 0;
    i16 dat_00880ddc = 0;
    i16 dat_00880de0 = 0;
    i16 dat_00880de4 = 0;
    i16 dat_00880de8 = 0;
    i16 dat_00880dec = 0;
    i16 dat_00880df0 = 0;
    i16 dat_00880df4 = 0;
    i16 dat_00880df8 = 0;
    i16 dat_00880dfc = 0;
    i16 dat_00880e00 = 0;
    i16 dat_00880e04 = 0;
    i16 dat_00880e08 = 0;
    i16 dat_00880e0c = 0;
    i16 dat_00880e10 = 0;
    i16 dat_00880e14 = 0;
    i16 dat_00880e18 = 0;
    i16 dat_00880e1c = 0;
    i16 dat_00880e20 = 0;
    i16 dat_00880e24 = 0;
    i16 dat_00880e28 = 0;
    i16 dat_00880e2c = 0;
    i16 dat_00880e30 = 0;
    i16 dat_00880e34 = 0;
    i16 dat_00880e38 = 0;
    i16 dat_00880e3c = 0;
    i16 dat_00880e40 = 0;
    i16 dat_00880e44 = 0;
    i16 dat_00880e48 = 0;
    i16 dat_00880e4c = 0;
    i16 dat_00880e50 = 0;
    i16 dat_00880e54 = 0;
    i16 dat_00880e58 = 0;
    i16 dat_00880e5c = 0;
    i16 dat_00880e60 = 0;
    i16 dat_00880e64 = 0;
    i16 dat_00880e68 = 0;
    i16 dat_00880e6c = 0;
    i16 dat_00880e70 = 0;
    i16 dat_00880e74 = 0;
    i16 dat_00880e78 = 0;
    i16 dat_00880e7c = 0;
    i16 dat_00880e80 = 0;
    i16 dat_00880e84 = 0;
    i16 dat_00880e88 = 0;
    i16 dat_00880e8c = 0;
    i16 dat_00880e90 = 0;
    i16 dat_00880e94 = 0;
    i16 dat_00880e98 = 0;
    i16 dat_00880e9c = 0;
    i16 dat_00880ea0 = 0;
    i16 dat_00880ea4 = 0;
    i16 dat_00880ea8 = 0;
    i16 dat_00880eac = 0;
    i16 dat_00880eb0 = 0;
    i16 dat_00880eb4 = 0;
    i16 dat_00880eb8 = 0;
    i16 dat_00880ebc = 0;
    i16 dat_00880ec0 = 0;
    i16 dat_00880ec4 = 0;
    i16 dat_00880ec8 = 0;
    i16 dat_00880ecc = 0;
    i16 dat_00880ed0 = 0;
    i16 dat_00880ed4 = 0;
    i16 dat_00880ed8 = 0;
    i16 dat_00880edc = 0;
    i16 dat_00880ee0 = 0;
    i16 dat_00880ee4 = 0;
    i16 dat_00880ee8 = 0;
    i16 dat_00880eec = 0;
    i16 dat_00880ef0 = 0;
    i16 dat_00880ef4 = 0;
    i16 dat_00880ef8 = 0;
    i16 dat_00880efc = 0;
    i16 dat_00880f00 = 0;
    i16 dat_00880f04 = 0;
    i16 dat_00880f08 = 0;
    i16 dat_00880f0c = 0;
    i16 dat_00880f10 = 0;
    i16 dat_00880f14 = 0;
    i16 dat_00880f18 = 0;
    i16 dat_00880f1c = 0;
    i16 dat_00880f20 = 0;
    i16 dat_00880f24 = 0;
    i16 dat_00880f28 = 0;
    i16 dat_00880f2c = 0;
    i16 dat_00880f30 = 0;
    i16 dat_00880f34 = 0;
    i16 dat_00880f38 = 0;
    i16 dat_00880f3c = 0;
    i16 dat_00880f40 = 0;
    i16 dat_00880f44 = 0;
    i16 dat_00880f48 = 0;
    i16 dat_00880f4c = 0;
    i16 dat_00880f50 = 0;
    u8 dat_00880f54[0x10] = {0};
    i16 dat_00880f64 = 0;
    i16 dat_00880f68 = 0;
    i16 dat_00880f6c = 0;
    i16 dat_00880f70 = 0;
    i16 dat_00880f74 = 0;
    i16 dat_00880f78 = 0;
    i16 dat_00880f7c = 0;
    i16 dat_00880f80 = 0;
    i16 dat_00880f84 = 0;
    i16 dat_00880f88 = 0;
    i16 dat_00880f8c = 0;
    i16 tALONGTIMEAGO = 0;
    i16 dat_00880f94 = 0;
    i16 dat_00880f98 = 0;
    i16 dat_00880f9c = 0;
    i16 dat_00880fa0 = 0;
    i16 dat_00880fa4 = 0;
    i16 dat_00880fa8 = 0;
    i16 dat_00880fac = 0;
    i16 dat_00880fb0 = 0;
    i16 dat_00880fb4 = 0;
    i16 dat_00880fb8 = 0;
    i16 dat_00880fbc = 0;
    i16 dat_00880fc0 = 0;
    i16 dat_00880fc4 = 0;
    i16 dat_00880fc8 = 0;
    i16 dat_00880fcc = 0;
    i16 dat_00880fd0 = 0;
    i16 dat_00880fd4 = 0;
    i16 dat_00880fd8 = 0;
    i16 dat_00880fdc = 0;
    i16 dat_00880fe0 = 0;
    i16 dat_00880fe4 = 0;
    i16 dat_00880fe8 = 0;
    i16 dat_00880fec = 0;
    i16 dat_00880ff0 = 0;
    i16 dat_00880ff4 = 0;
    i16 dat_00880ff8 = 0;
    i16 dat_00880ffc = 0;
    i16 dat_00881000 = 0;
    i16 dat_00881004 = 0;
    i16 dat_00881008 = 0;
    i16 dat_0088100c = 0;
    i16 MissionMenuInstructionText = 0;
    i16 dat_00881014 = 0;
    i16 dat_00881018 = 0;
    i16 dat_0088101c = 0;
    i16 dat_00881020 = 0;
    i16 dat_00881024 = 0;
    i16 dat_00881028 = 0;
    i16 dat_0088102c = 0;
    i16 dat_00881030 = 0;
    i16 dat_00881034 = 0;
    i16 dat_00881038 = 0;
    i16 dat_0088103c = 0;
    i16 dat_00881040 = 0;
    i16 tSUPERSABRES = 0;
    i16 tC3POBITS = 0;
    i16 tPOO = 0;
    i16 dat_00881050 = 0;
    i16 dat_00881054 = 0;
    i16 tDAISYCHAINS = 0;
    i16 tTOWDEATHSTAR = 0;
    i16 tSELFDESTRUCT = 0;
    i16 tINFINITETORPEDOS = 0;
    i16 tTRACTORBEAM = 0;
    i16 tSUPEREWOKCATAPULT = 0;
    i16 tSUPERGONK = 0;
    i16 tBEEPBEEP = 0;
    i16 tCOINMAGNET = 0;
    i16 tPOOMONEY = 0;
    i16 tPOWERBRICKDETECTOR = 0;
    i16 tSUPERSLAP = 0;
    i16 tDEFLECTBOLTS = 0;
    i16 tFORCEZIPUP = 0;
    i16 tSUPERTHERMALDETONATOR = 0;
    i16 tDISARMTROOPERS = 0;
    i16 tEXPLODINGBLASTERBOLTS = 0;
    i16 tVEHICLESMARTBOMB = 0;
    i16 tWALKIETALKIEDISABLE = 0;
    i16 tPERFECTDEFLECT = 0;
    i16 tFORCEPULL = 0;
    i16 tSUPERASTROMECH = 0;
    i16 tDARKSIDE = 0;
    i16 tSUPERJEDISLAM = 0;
    i16 tCHARACTERSTUDS = 0;
    i16 tPOWERUP = 0;
    i16 dat_008810c0 = 0;
    i16 dat_008810c4 = 0;
    i16 dat_008810c8 = 0;
    i16 dat_008810cc = 0;
    i16 dat_008810d0 = 0;
    i16 dat_008810d4 = 0;
    i16 dat_008810d8 = 0;
    i16 dat_008810dc = 0;
    i16 dat_008810e0 = 0;
    i16 dat_008810e4 = 0;
    i16 dat_008810e8 = 0;
    i16 dat_008810ec = 0;
    i16 dat_008810f0 = 0;
    i16 dat_008810f4 = 0;
    i16 dat_008810f8 = 0;
    i16 dat_008810fc = 0;
    i16 dat_00881100 = 0;
    i16 dat_00881104 = 0;
    i16 dat_00881108 = 0;
    i16 dat_0088110c = 0;
    i16 dat_00881110 = 0;
    i16 dat_00881114 = 0;
    i16 dat_00881118 = 0;
    i16 dat_0088111c = 0;
    i16 dat_00881120 = 0;
    i16 dat_00881124 = 0;
    i16 dat_00881128 = 0;
    i16 dat_0088112c = 0;
    i16 dat_00881130 = 0;
    i16 dat_00881134 = 0;
    i16 dat_00881138 = 0;
    i16 dat_0088113c = 0;
    i16 dat_00881140 = 0;
    i16 dat_00881144 = 0;
    i16 dat_00881148 = 0;
    i16 dat_0088114c = 0;
    i16 PermanentJediTitleId = 0;
    i16 dat_00881154 = 0;
    i16 dat_00881158 = 0;
    i16 dat_0088115c = 0;
    i16 dat_00881160 = 0;
    i16 dat_00881164 = 0;
    i16 dat_00881168 = 0;
    i16 dat_0088116c = 0;
    i16 dat_00881170 = 0;
    i16 dat_00881174 = 0;
    i16 dat_00881178 = 0;
    i16 dat_0088117c = 0;
    i16 dat_00881180 = 0;
    i16 dat_00881184 = 0;
    i16 dat_00881188 = 0;
    i16 dat_0088118c = 0;
    i16 dat_00881190 = 0;
    i16 dat_00881194 = 0;
    i16 dat_00881198 = 0;
    i16 dat_0088119c = 0;
    i16 dat_008811a0 = 0;
    i16 dat_008811a4 = 0;
    i16 dat_008811a8 = 0;
    i16 dat_008811ac = 0;
    i16 dat_008811b0 = 0;
    i16 dat_008811b4 = 0;
    i16 dat_008811b8 = 0;
    i16 dat_008811bc = 0;
    i16 dat_008811c0 = 0;
    i16 dat_008811c4 = 0;
    i16 dat_008811c8 = 0;
    i16 dat_008811cc = 0;
    i16 dat_008811d0 = 0;
    i16 dat_008811d4 = 0;
    i16 dat_008811d8 = 0;
    i16 dat_008811dc = 0;
    i16 dat_008811e0 = 0;
    i16 dat_008811e4 = 0;
    i16 dat_008811e8 = 0;
    i16 dat_008811ec = 0;
    i16 dat_008811f0 = 0;
    i16 dat_008811f4 = 0;
    i16 dat_008811f8 = 0;
    TEXTENTRY Text_TableMenu[167] = {
        {&tNULL, 0, 0},
        {&tUNKNOWN, 1, 0},
        {&tENGLISH, 2, 0},
        {&tFRENCH, 3, 0},
        {&tGERMAN, 4, 0},
        {&tITALIAN, 5, 0},
        {&tSPANISH, 6, 0},
        {&tDANISH, 7, 0},
        {&dat_008806dc, 8, 0},
        {&dat_008806e0, 200, 0},
        {&dat_008806e4, -1, 0},
        {&dat_008806e8, -1, 0},
        {&dat_008806ec, -1, 0},
        {&dat_00880700, -1, 0},
        {&dat_008806f4, -1, 0},
        {&dat_008806f8, -1, 0},
        {&dat_008806fc, -1, 0},
        {&dat_00880704, -1, 0},
        {&dat_00880708, -1, 0},
        {&dat_0088070c, -1, 0},
        {&TextCrawlChapterId, -1, 0},
        {&dat_00880710, -1, 0},
        {&dat_00880714, -1, 0},
        {&dat_00880718, -1, 0},
        {&dat_0088071c, -1, 0},
        {&dat_00880720, -1, 0},
        {&dat_00880724, -1, 0},
        {&TextCrawlCharacterBonusId, -1, 0},
        {&TextCrawlVehicleBonusId, -1, 0},
        {&dat_00880728, -1, 0},
        {&dat_0088072c, -1, 0},
        {&dat_00880730, -1, 0},
        {&dat_00880734, -1, 0},
        {&dat_00880738, -1, 0},
        {&dat_0088073c, -1, 0},
        {&dat_00880740, -1, 0},
        {&dat_00880744, -1, 0},
        {&dat_00880748, -1, 0},
        {&dat_0088074c, -1, 0},
        {&dat_00880750, -1, 0},
        {&dat_00880754, -1, 0},
        {&dat_00880758, -1, 0},
        {&dat_0088075c, -1, 0},
        {&dat_00880760, -1, 0},
        {&dat_00880764, -1, 0},
        {&dat_00880768, -1, 0},
        {&dat_0088076c, -1, 0},
        {&dat_00880774, -1, 0},
        {&dat_00880778, -1, 0},
        {&dat_0088077c, -1, 0},
        {&dat_00880780, -1, 0},
        {&dat_00880784, -1, 0},
        {&dat_00880788, -1, 0},
        {&dat_0088078c, -1, 0},
        {&dat_00880790, -1, 0},
        {&dat_00880794, -1, 0},
        {&dat_00880800, -1, 0},
        {&tCLIPi, -1, 0},
        {&dat_00880818, -1, 0},
        {&dat_0088081c, -1, 0},
        {&dat_00880820, -1, 0},
        {&dat_00880824, -1, 0},
        {&dat_00880828, -1, 0},
        {&dat_0088082c, -1, 0},
        {&dat_00880830, -1, 0},
        {&dat_00880834, -1, 0},
        {&dat_00880838, -1, 0},
        {&dat_0088083c, -1, 0},
        {&dat_00880840, -1, 0},
        {&dat_00880844, -1, 0},
        {&dat_00880848, -1, 0},
        {&dat_0088084c, -1, 0},
        {&dat_00880850, -1, 0},
        {&dat_00880854, -1, 0},
        {&dat_00880858, -1, 0},
        {&dat_0088085c, -1, 0},
        {&dat_00880860, -1, 0},
        {&dat_00880864, -1, 0},
        {&dat_00880868, -1, 0},
        {&dat_0088086c, -1, 0},
        {&dat_00880870, -1, 0},
        {&dat_00880874, -1, 0},
        {&tON, -1, 0},
        {&tOFF, -1, 0},
        {&dat_00880880, -1, 0},
        {&tACCEPT, -1, 0},
        {&dat_00880888, -1, 0},
        {&tBACK, -1, 0},
        {&dat_00880890, -1, 0},
        {&dat_00880894, -1, 0},
        {&dat_00880898, -1, 0},
        {&dat_0088089c, -1, 0},
        {&dat_008808a0, -1, 0},
        {&dat_008808a4, -1, 0},
        {&dat_008808a8, -1, 0},
        {&dat_008808ac, -1, 0},
        {&dat_008808b0, -1, 0},
        {&dat_008808b4, -1, 0},
        {&dat_008808b8, -1, 0},
        {&dat_008808bc, -1, 0},
        {&dat_008808c0, -1, 0},
        {&dat_008808c4, -1, 0},
        {&dat_008808c8, -1, 0},
        {&dat_008808cc, -1, 0},
        {&dat_008808d0, -1, 0},
        {&dat_008808d4, -1, 0},
        {&dat_008808d8, -1, 0},
        {&PCArcadeLevelText, -1, 0},
        {&dat_008808e0, -1, 0},
        {&dat_008808e4, -1, 0},
        {&dat_008808e8, -1, 0},
        {&dat_008808ec, -1, 0},
        {&dat_008808f0, -1, 0},
        {&dat_008808f4, -1, 0},
        {&dat_008808f8, -1, 0},
        {&dat_008808fc, -1, 0},
        {&dat_00880900, -1, 0},
        {&dat_00880904, -1, 0},
        {&dat_00880908, -1, 0},
        {&dat_0088090c, -1, 0},
        {&dat_00880910, -1, 0},
        {&dat_00880914, -1, 0},
        {&tAUDIOVOLUME, -1, 0},
        {&dat_0088091c, -1, 0},
        {&dat_00880920, -1, 0},
        {&dat_00880928, -1, 0},
        {&dat_0088092c, -1, 0},
        {&dat_00880930, -1, 0},
        {&dat_00880934, -1, 0},
        {&dat_00880938, -1, 0},
        {&tMUSIC, -1, 0},
        {&dat_00880940, -1, 0},
        {&dat_00880944, -1, 0},
        {&dat_00880948, -1, 0},
        {&dat_0088094c, -1, 0},
        {&dat_00880950, -1, 0},
        {&dat_00880954, -1, 0},
        {&dat_0088095c, -1, 0},
        {&dat_00880960, -1, 0},
        {&tBATMANSUIT, -1, 0},
        {&tSHADOWSUIT, -1, 0},
        {&tGLIDESUIT, -1, 0},
        {&tDEMOLITIONSUIT, -1, 0},
        {&tSONARSUIT, -1, 0},
        {&tROBINSUIT, -1, 0},
        {&tWATERSUIT, -1, 0},
        {&tTECHNOLOGYSUIT, -1, 0},
        {&tMAGNETSUIT, -1, 0},
        {&tATTRACTSUIT, -1, 0},
        {&dat_0088098c, -1, 0},
        {&tEXTRATOGGLE, 600, 0},
        {&tDISGUISES, -1, 0},
        {&tSUPERBLASTERS, -1, 0},
        {&tFASTFORCE, -1, 0},
        {&tINVINCIBILITY, -1, 0},
        {&tSCOREX2, -1, 0},
        {&tFASTBUILD, -1, 0},
        {&tSCOREX4, -1, 0},
        {&tREGENERATE, -1, 0},
        {&tMINIKITDETECTOR, -1, 0},
        {&tSCOREX6, -1, 0},
        {&tSUPERZAPPER, -1, 0},
        {&tROCKETS, -1, 0},
        {&tSCOREX8, -1, 0},
        {&tSCOREX10, -1, 0},
        {&tADAPTIVEDIFFICULTY, -1, 0},
        {NULL, -1, 0},
    };
    TEXTENTRY Text_TableGame[347] = {
        {&dat_008809d4, 800, 0},
        {&dat_008809d8, -1, 0},
        {&dat_008809dc, -1, 0},
        {&dat_008809e0, -1, 0},
        {&dat_008809e4, -1, 0},
        {&dat_008809e8, -1, 0},
        {&dat_008809ec, -1, 0},
        {&dat_008809f0, -1, 0},
        {&dat_008809f4, -1, 0},
        {&dat_008809f8, -1, 0},
        {&dat_008809fc, -1, 0},
        {&dat_00880a00, -1, 0},
        {&dat_00880a04, -1, 0},
        {&dat_00880a08, -1, 0},
        {&dat_00880a0c, -1, 0},
        {&dat_00880a10, -1, 0},
        {&dat_00880a14, -1, 0},
        {&dat_00880a18, -1, 0},
        {&dat_00880a1c, -1, 0},
        {&dat_00880a20, -1, 0},
        {&dat_00880a24, -1, 0},
        {&dat_00880a28, -1, 0},
        {&dat_00880a2c, -1, 0},
        {&dat_00880a30, -1, 0},
        {&dat_00880a34, -1, 0},
        {&dat_00880a38, -1, 0},
        {&dat_00880a3c, -1, 0},
        {&dat_00880a40, -1, 0},
        {&dat_00880a44, -1, 0},
        {&dat_00880a48, -1, 0},
        {&dat_00880a4c, -1, 0},
        {&dat_00880a50, -1, 0},
        {&dat_00880a54, -1, 0},
        {&dat_00880a58, -1, 0},
        {&dat_00880a5c, -1, 0},
        {&dat_00880a60, -1, 0},
        {&dat_00880a64, -1, 0},
        {&dat_00880a68, -1, 0},
        {&dat_00880a6c, -1, 0},
        {&dat_00880a70, -1, 0},
        {&dat_00880a74, -1, 0},
        {&dat_00880a78, -1, 0},
        {&dat_00880a7c, -1, 0},
        {&dat_00880a80, -1, 0},
        {&dat_00880a84, -1, 0},
        {&dat_00880a88, -1, 0},
        {&dat_00880a8c, -1, 0},
        {&dat_00880a90, -1, 0},
        {&dat_00880a94, -1, 0},
        {&dat_00880a98, -1, 0},
        {&dat_00880a9c, -1, 0},
        {&dat_00880aa0, -1, 0},
        {&dat_00880aa4, -1, 0},
        {&dat_00880aa8, -1, 0},
        {&dat_00880aac, -1, 0},
        {&dat_00880ab0, -1, 0},
        {&dat_00880ab4, -1, 0},
        {&dat_00880ab8, -1, 0},
        {&dat_00880abc, -1, 0},
        {&dat_00880ac0, -1, 0},
        {&dat_00880ac4, -1, 0},
        {&dat_00880ac8, -1, 0},
        {&dat_00880acc, -1, 0},
        {&dat_00880ad0, -1, 0},
        {&dat_00880ad4, -1, 0},
        {&dat_00880ad8, -1, 0},
        {&dat_00880adc, -1, 0},
        {&dat_00880ae0, -1, 0},
        {&dat_00880ae4, -1, 0},
        {&dat_00880ae8, -1, 0},
        {&dat_00880aec, -1, 0},
        {&dat_00880af0, -1, 0},
        {&dat_00880af4, -1, 0},
        {&dat_00880af8, -1, 0},
        {&dat_00880afc, -1, 0},
        {&dat_00880b00, -1, 0},
        {&dat_00880b04, -1, 0},
        {&dat_00880b08, -1, 0},
        {&dat_00880b0c, -1, 0},
        {&dat_00880b10, -1, 0},
        {&dat_00880b14, -1, 0},
        {&dat_00880b18, -1, 0},
        {&dat_00880b1c, -1, 0},
        {&dat_00880b20, -1, 0},
        {&dat_00880b24, -1, 0},
        {&dat_00880b28, -1, 0},
        {&dat_00880b2c, -1, 0},
        {&dat_00880b30, -1, 0},
        {&dat_00880b34, -1, 0},
        {&dat_00880b38, -1, 0},
        {&dat_00880b3c, -1, 0},
        {&dat_00880b40, -1, 0},
        {&dat_00880b44, -1, 0},
        {&dat_00880b48, -1, 0},
        {&dat_00880b4c, -1, 0},
        {&dat_00880b50, -1, 0},
        {&dat_00880b54, -1, 0},
        {&dat_00880b58, -1, 0},
        {&dat_00880b5c, -1, 0},
        {&dat_00880b60, -1, 0},
        {&dat_00880b64, -1, 0},
        {&dat_00880b68, -1, 0},
        {&dat_00880b6c, -1, 0},
        {&dat_00880b70, -1, 0},
        {&dat_00880b74, -1, 0},
        {&dat_00880b78, -1, 0},
        {&dat_00880b7c, -1, 0},
        {&dat_00880b80, -1, 0},
        {&dat_00880b84, -1, 0},
        {&dat_00880b88, -1, 0},
        {&dat_00880b8c, -1, 0},
        {&dat_00880b90, -1, 0},
        {&dat_00880b94, -1, 0},
        {&dat_00880b98, -1, 0},
        {&dat_00880b9c, -1, 0},
        {&dat_00880ba0, -1, 0},
        {&dat_00880ba4, -1, 0},
        {&dat_00880ba8, -1, 0},
        {&dat_00880bac, -1, 0},
        {&dat_00880bb0, -1, 0},
        {&dat_00880bb4, -1, 0},
        {&dat_00880bb8, -1, 0},
        {&dat_00880bbc, 909, 0},
        {&dat_00880bc0, -1, 0},
        {&dat_00880bc4, -1, 0},
        {&dat_00880bc8, -1, 0},
        {&dat_00880bcc, -1, 0},
        {&dat_00880bd0, -1, 0},
        {&dat_00880bd4, -1, 0},
        {&dat_00880bd8, -1, 0},
        {&dat_00880bdc, -1, 0},
        {&dat_00880be0, -1, 0},
        {&dat_00880be4, -1, 0},
        {&dat_00880be8, -1, 0},
        {&dat_00880bec, -1, 0},
        {&dat_00880bf0, -1, 0},
        {&dat_00880bf4, -1, 0},
        {&dat_00880bf8, -1, 0},
        {&dat_00880bfc, -1, 0},
        {&dat_00880c00, -1, 0},
        {&dat_00880c04, -1, 0},
        {&dat_00880c08, -1, 0},
        {&dat_00880c0c, -1, 0},
        {&dat_00880c10, -1, 0},
        {&dat_00880c14, -1, 0},
        {&dat_00880c18, -1, 0},
        {&dat_00880c1c, 1152, 0},
        {&dat_00880c20, -1, 0},
        {&dat_00880c24, 1181, 0},
        {&dat_00880bc4, 1270, 0},
        {&dat_00880f00, -1, 0},
        {&dat_00880f04, -1, 0},
        {&dat_00880f08, -1, 0},
        {&dat_00880f0c, -1, 0},
        {&dat_00880f10, -1, 0},
        {&dat_00880f14, -1, 0},
        {&dat_00880f18, -1, 0},
        {&dat_00880f1c, -1, 0},
        {&dat_00880f20, -1, 0},
        {&dat_00880f44, -1, 0},
        {&dat_00880f24, -1, 0},
        {&dat_00880f28, -1, 0},
        {&dat_00880f2c, -1, 0},
        {&dat_00880f30, -1, 0},
        {&dat_00880f34, -1, 0},
        {&dat_00880f38, -1, 0},
        {&dat_00880f3c, -1, 0},
        {&dat_00880f40, -1, 0},
        {&dat_00880f48, -1, 0},
        {&dat_00880f4c, -1, 0},
        {&dat_00880f50, -1, 0},
        {&dat_00880c34, 1187, 0},
        {&dat_00880c38, -1, 0},
        {&dat_00880c3c, -1, 0},
        {&dat_00880c40, -1, 0},
        {&dat_00880c44, -1, 0},
        {&dat_00880c48, -1, 0},
        {&dat_00880c4c, -1, 0},
        {&dat_00880c50, -1, 0},
        {&dat_00880c54, -1, 0},
        {&dat_00880c58, -1, 0},
        {&dat_00880c5c, -1, 0},
        {&dat_00880c70, -1, 0},
        {&dat_00880c74, -1, 0},
        {&dat_00880c78, -1, 0},
        {&dat_00880c7c, -1, 0},
        {&dat_00880c80, -1, 0},
        {&dat_00880c84, -1, 0},
        {&tTOUCHTOSTART, -1, 0},
        {&dat_00880c8c, 1211, 0},
        {&dat_00880c90, -1, 0},
        {&dat_00880c94, -1, 0},
        {&dat_00880c98, -1, 0},
        {&dat_00880c9c, 1216, 0},
        {&dat_00880ca0, -1, 0},
        {&dat_00880ca4, 1225, 0},
        {&dat_00880ca8, 1226, 0},
        {&dat_00880cac, 1227, 0},
        {&dat_00880cb0, -1, 0},
        {&dat_00880cb4, -1, 0},
        {&dat_00880cb8, -1, 0},
        {&dat_00880cbc, -1, 0},
        {&dat_00880cc0, -1, 0},
        {&dat_00880cc4, -1, 0},
        {&dat_00880cc8, -1, 0},
        {&dat_00880ccc, -1, 0},
        {&dat_00880cd0, -1, 0},
        {&dat_00880cd4, -1, 0},
        {&dat_00880cd8, -1, 0},
        {&dat_00880cdc, -1, 0},
        {&dat_00880ce0, -1, 0},
        {&dat_00880ce4, -1, 0},
        {&dat_00880ce8, -1, 0},
        {&dat_00880cec, -1, 0},
        {&dat_00880cf0, -1, 0},
        {&dat_00880cf4, -1, 0},
        {&dat_00880cf8, -1, 0},
        {&dat_00880cfc, -1, 0},
        {&dat_00880d00, 1249, 0},
        {&dat_00880d04, -1, 0},
        {&dat_00880d08, -1, 0},
        {&dat_00880d0c, -1, 0},
        {&dat_00880d10, -1, 0},
        {&dat_00880d14, -1, 0},
        {&dat_00880d18, -1, 0},
        {&dat_00880d1c, -1, 0},
        {&dat_00880d20, -1, 0},
        {&dat_00880d24, -1, 0},
        {&dat_00880d28, -1, 0},
        {&dat_00880d2c, -1, 0},
        {&dat_00880d30, -1, 0},
        {&dat_00880d34, -1, 0},
        {&dat_00880d38, -1, 0},
        {&dat_00880d3c, -1, 0},
        {&dat_00880d40, -1, 0},
        {&dat_00880d44, -1, 0},
        {&dat_00880d48, 1450, 0},
        {&dat_00880d4c, -1, 0},
        {&dat_00880d50, -1, 0},
        {&dat_00880d54, -1, 0},
        {&dat_00880d58, -1, 0},
        {&dat_00880d5c, -1, 0},
        {&dat_00880d60, -1, 0},
        {&dat_00880d64, -1, 0},
        {&dat_00880d68, -1, 0},
        {&dat_00880d6c, -1, 0},
        {&dat_00880d70, -1, 0},
        {&dat_00880d74, -1, 0},
        {&dat_00880d78, -1, 0},
        {&dat_00880d7c, -1, 0},
        {&dat_00880d80, -1, 0},
        {&dat_00880d84, -1, 0},
        {&dat_00880d88, -1, 0},
        {&dat_00880d8c, -1, 0},
        {&dat_00880d90, -1, 0},
        {&dat_00880d94, -1, 0},
        {&dat_00880d98, 1500, 0},
        {&dat_00880d9c, -1, 0},
        {&dat_00880da0, -1, 0},
        {&dat_00880da4, -1, 0},
        {&dat_00880da8, -1, 0},
        {&dat_00880dac, -1, 0},
        {&dat_00880db0, -1, 0},
        {&dat_00880db4, -1, 0},
        {&dat_00880db8, -1, 0},
        {&dat_00880dbc, -1, 0},
        {&dat_00880dc0, -1, 0},
        {&dat_00880dc4, -1, 0},
        {&dat_00880dc8, -1, 0},
        {&dat_00880dcc, -1, 0},
        {&dat_00880dd0, -1, 0},
        {&dat_00880dd4, -1, 0},
        {&dat_00880dd8, -1, 0},
        {&dat_00880ddc, -1, 0},
        {&dat_00880de0, -1, 0},
        {&dat_00880de4, -1, 0},
        {&dat_00880de8, -1, 0},
        {&dat_00880dec, -1, 0},
        {&dat_00880df0, -1, 0},
        {&dat_00880df4, -1, 0},
        {&dat_00880df8, -1, 0},
        {&dat_00880dfc, -1, 0},
        {&dat_00880e00, -1, 0},
        {&dat_00880e04, -1, 0},
        {&dat_00880e08, 1700, 0},
        {&dat_00880e0c, 1701, 0},
        {&dat_00880e10, -1, 0},
        {&dat_00880e14, -1, 0},
        {&dat_00880e18, -1, 0},
        {&dat_00880e1c, -1, 0},
        {&dat_00880e20, -1, 0},
        {&dat_00880e24, -1, 0},
        {&dat_00880e28, -1, 0},
        {&dat_00880e2c, -1, 0},
        {&dat_00880e30, 1733, 0},
        {&dat_00880e34, 1711, 0},
        {&dat_00880e38, -1, 0},
        {&dat_00880e3c, -1, 0},
        {&dat_00880e40, -1, 0},
        {&dat_00880e44, -1, 0},
        {&dat_00880e48, -1, 0},
        {&dat_00880e4c, -1, 0},
        {&dat_00880e50, -1, 0},
        {&dat_00880e54, -1, 0},
        {&dat_00880e58, -1, 0},
        {&dat_00880e5c, -1, 0},
        {&dat_00880e60, -1, 0},
        {&dat_00880e64, -1, 0},
        {&dat_00880e68, -1, 0},
        {&dat_00880e6c, -1, 0},
        {&dat_00880e70, -1, 0},
        {&dat_00880e74, -1, 0},
        {&dat_00880e78, -1, 0},
        {&dat_00880e7c, -1, 0},
        {&dat_00880e80, -1, 0},
        {&dat_00880e84, -1, 0},
        {&dat_00880e88, -1, 0},
        {&dat_00880e8c, 1734, 0},
        {&dat_00880e90, -1, 0},
        {&dat_00880e94, -1, 0},
        {&dat_00880e98, -1, 0},
        {&dat_00880e9c, -1, 0},
        {&dat_00880ea0, -1, 0},
        {&dat_00880ea4, -1, 0},
        {&dat_00880ea8, 1742, 0},
        {&dat_00880eac, -1, 0},
        {&dat_00880eb0, -1, 0},
        {&dat_00880eb4, -1, 0},
        {&dat_00880eb8, -1, 0},
        {&dat_00880ebc, -1, 0},
        {&dat_00880ec0, -1, 0},
        {&dat_00880ec4, -1, 0},
        {&dat_00880ecc, -1, 0},
        {&dat_00880ec8, 1751, 0},
        {&dat_00880ed0, -1, 0},
        {&dat_00880ed4, -1, 0},
        {&dat_00880ed8, -1, 0},
        {&dat_00880edc, -1, 0},
        {&dat_00880ee0, -1, 0},
        {&dat_00880ee4, -1, 0},
        {&dat_00880ef0, -1, 0},
        {&dat_00880ef4, -1, 0},
        {&dat_00880ef8, -1, 0},
        {&dat_00880ee8, -1, 0},
        {&dat_00880eec, -1, 0},
        {&dat_00880efc, -1, 0},
        {NULL, -1, 0},
    };
    TEXTENTRY Text_TableMain[706] = {
        {&tNULL, -1, 0},
        {&tUNKNOWN, -1, 0},
        {&tENGLISH, -1, 0},
        {&tFRENCH, -1, 0},
        {&tGERMAN, -1, 0},
        {&tITALIAN, -1, 0},
        {&tSPANISH, -1, 0},
        {&tDANISH, -1, 0},
        {&dat_008806dc, -1, 0},
        {&dat_008806e0, 20, 0},
        {&dat_00880f64, 35, 0},
        {&dat_00880f68, -1, 0},
        {&dat_00880f6c, -1, 0},
        {&dat_00880f70, -1, 0},
        {&dat_00880f74, -1, 0},
        {&dat_00880f78, -1, 0},
        {&dat_00880f7c, -1, 0},
        {&dat_00880f80, -1, 0},
        {&dat_00880f84, -1, 0},
        {&dat_00880f88, -1, 0},
        {&dat_008806e4, 49, 0},
        {&dat_008806e8, -1, 0},
        {&dat_00880f8c, -1, 0},
        {&tALONGTIMEAGO, -1, 0},
        {&dat_00880f94, -1, 0},
        {&dat_008806f4, -1, 0},
        {&dat_008806f8, -1, 0},
        {&dat_008806fc, -1, 0},
        {&dat_00880704, -1, 0},
        {&dat_00880708, -1, 0},
        {&dat_0088070c, -1, 0},
        {&TextCrawlChapterId, -1, 0},
        {&dat_00880710, -1, 0},
        {&dat_00880714, -1, 0},
        {&dat_00880718, -1, 0},
        {&dat_0088071c, -1, 0},
        {&dat_00880720, -1, 0},
        {&dat_00880724, -1, 0},
        {&TextCrawlCharacterBonusId, -1, 0},
        {&TextCrawlVehicleBonusId, -1, 0},
        {&dat_00880728, -1, 0},
        {&dat_0088072c, -1, 0},
        {&dat_00880730, -1, 0},
        {&dat_00880734, -1, 0},
        {&dat_00880738, -1, 0},
        {&dat_0088073c, -1, 0},
        {&dat_00880740, -1, 0},
        {&dat_00880f98, -1, 0},
        {&dat_00880f9c, -1, 0},
        {&dat_00880744, -1, 0},
        {&dat_00880748, -1, 0},
        {&dat_0088074c, -1, 0},
        {&dat_00880750, -1, 0},
        {&dat_00880754, -1, 0},
        {&dat_00880758, -1, 0},
        {&dat_0088075c, -1, 0},
        {&dat_00880fa0, -1, 0},
        {&dat_00880760, -1, 0},
        {&dat_0088098c, -1, 0},
        {&dat_00880764, -1, 0},
        {&dat_00880fa4, -1, 0},
        {&dat_00880768, -1, 0},
        {&dat_00880fa8, -1, 0},
        {&dat_00880fac, -1, 0},
        {&dat_00880fb0, -1, 0},
        {&dat_00880fb4, -1, 0},
        {&dat_00880fb8, -1, 0},
        {&dat_00880fbc, -1, 0},
        {&dat_00880fc0, -1, 0},
        {&dat_00880fc4, -1, 0},
        {&dat_0088076c, -1, 0},
        {&dat_00880818, 77, 0},
        {&PCArcadeLevelText, 740, 0},
        {&dat_00880770, 1656, 0},
        {&dat_008810c0, 245, 0},
        {&tPOWERUP, 295, 0},
        {&tPOOMONEY, -1, 0},
        {&tCOINMAGNET, -1, 0},
        {&tBEEPBEEP, -1, 0},
        {&dat_00880700, -1, 0},
        {&tPOWERBRICKDETECTOR, 1657, 0},
        {&tSUPERSLAP, -1, 0},
        {&tDEFLECTBOLTS, -1, 0},
        {&tFORCEZIPUP, -1, 0},
        {&tSUPERTHERMALDETONATOR, -1, 0},
        {&tDISARMTROOPERS, -1, 0},
        {&tEXPLODINGBLASTERBOLTS, -1, 0},
        {&tVEHICLESMARTBOMB, -1, 0},
        {&tWALKIETALKIEDISABLE, -1, 0},
        {&tPERFECTDEFLECT, -1, 0},
        {&tFORCEPULL, -1, 0},
        {&tSUPERASTROMECH, -1, 0},
        {&tDARKSIDE, -1, 0},
        {&tSUPERJEDISLAM, -1, 0},
        {&tCHARACTERSTUDS, -1, 0},
        {&dat_00880ff4, 1673, 0},
        {&dat_00880ff0, 1674, 0},
        {&dat_008807bc, 1775, 0},
        {&dat_00880774, 300, 0},
        {&dat_00880fc8, 301, 0},
        {&dat_00880fcc, 304, 0},
        {&dat_00880fd0, 307, 0},
        {&dat_00880fd4, 310, 0},
        {&dat_00880fd8, 313, 0},
        {&dat_00880fdc, 316, 0},
        {&dat_00880fe0, 319, 0},
        {&dat_00880fe4, 322, 0},
        {&dat_00880fe8, 325, 0},
        {&dat_00880fec, 328, 0},
        {&dat_00880778, 331, 0},
        {&dat_0088077c, -1, 0},
        {&dat_00880780, -1, 0},
        {&dat_00880784, -1, 0},
        {&dat_00880788, -1, 0},
        {&dat_00880ff8, -1, 0},
        {&dat_00880ffc, -1, 0},
        {&dat_00881000, -1, 0},
        {&dat_00881004, -1, 0},
        {&dat_0088078c, -1, 0},
        {&dat_00881008, -1, 0},
        {&dat_0088100c, -1, 0},
        {&dat_00880790, -1, 0},
        {&dat_00880794, -1, 0},
        {&MissionMenuInstructionText, -1, 0},
        {&dat_00880800, -1, 0},
        {&tCLIPi, -1, 0},
        {&tINTRO, -1, 0},
        {&tMIDTRO, -1, 0},
        {&tOUTRO, -1, 0},
        {&tENDING, -1, 0},
        {&dat_00880798, 1417, 0},
        {&dat_0088079c, -1, 0},
        {&dat_008807a0, -1, 0},
        {&dat_008807a4, -1, 0},
        {&PermanentBountyTitleId, -1, 0},
        {&PCArcadeModeText0, -1, 0},
        {&PCArcadeModeText1, -1, 0},
        {&PCArcadeModeText2, -1, 0},
        {&dat_008807b8, -1, 0},
        {&dat_008807c0, -1, 0},
        {&dat_008807c4, -1, 0},
        {&dat_008807c8, -1, 0},
        {&dat_008807cc, -1, 0},
        {&PermanentAllTitleId, -1, 0},
        {&PermanentBlasterTitleId, -1, 0},
        {&PCArcadeModeText, -1, 0},
        {&dat_008807e4, -1, 0},
        {&dat_008807e8, -1, 0},
        {&dat_008807ec, -1, 0},
        {&dat_008807f0, -1, 0},
        {&dat_008807f4, 1441, 0},
        {&PCArcadePlayText, 1442, 0},
        {&dat_008807fc, 1443, 0},
        {&dat_008807d0, 1444, 0},
        {&dat_008807d4, 1445, 0},
        {&dat_00881014, 568, 0},
        {&dat_00881018, -1, 0},
        {&dat_0088101c, 1357, 0},
        {&dat_00881020, -1, 0},
        {&dat_00881024, 1367, 0},
        {&dat_00881028, -1, 0},
        {&dat_0088102c, 510, 0},
        {&dat_00881030, -1, 0},
        {&dat_00881034, 530, 0},
        {&dat_00881038, -1, 0},
        {&dat_0088103c, 550, 0},
        {&dat_00881040, -1, 0},
        {&dat_00880904, 660, 0},
        {&dat_00880908, -1, 0},
        {&dat_0088090c, -1, 0},
        {&dat_008809d4, -1, 0},
        {&tINVINCIBILITY, -1, 0},
        {&tMINIKITDETECTOR, -1, 0},
        {&tSCOREX2, -1, 0},
        {&tSUPERSABRES, -1, 0},
        {&tDISGUISES, -1, 0},
        {&tC3POBITS, -1, 0},
        {&tSCOREX4, -1, 0},
        {&tPOO, -1, 0},
        {&tEXTRATOGGLE, -1, 0},
        {&tROCKETS, -1, 0},
        {&dat_00881050, -1, 0},
        {&dat_00881054, -1, 0},
        {&tSCOREX6, -1, 0},
        {&tDAISYCHAINS, -1, 0},
        {&tTOWDEATHSTAR, -1, 0},
        {&tSCOREX8, -1, 0},
        {&tSCOREX10, -1, 0},
        {&tSELFDESTRUCT, -1, 0},
        {&tSUPERBLASTERS, -1, 0},
        {&tREGENERATE, -1, 0},
        {&tFASTBUILD, -1, 0},
        {&tFASTFORCE, -1, 0},
        {&tINFINITETORPEDOS, -1, 0},
        {&tTRACTORBEAM, -1, 0},
        {&tSUPERZAPPER, -1, 0},
        {&tSUPEREWOKCATAPULT, -1, 0},
        {&tADAPTIVEDIFFICULTY, -1, 0},
        {&tSILHOUETTES, 698, 0},
        {&tSUPERGONK, 699, 0},
        {&dat_00880820, 700, 0},
        {&dat_00880824, -1, 0},
        {&dat_00880828, -1, 0},
        {&dat_0088082c, -1, 0},
        {&dat_00880830, -1, 0},
        {&dat_00880834, -1, 0},
        {&dat_00880838, -1, 0},
        {&dat_0088083c, -1, 0},
        {&dat_00880840, -1, 0},
        {&dat_00880844, -1, 0},
        {&dat_00880848, -1, 0},
        {&dat_0088084c, -1, 0},
        {&dat_00880850, -1, 0},
        {&dat_00880854, -1, 0},
        {&dat_00880858, -1, 0},
        {&dat_0088085c, -1, 0},
        {&dat_00880860, -1, 0},
        {&dat_00880864, -1, 0},
        {&dat_00880868, -1, 0},
        {&dat_0088086c, -1, 0},
        {&dat_00880870, -1, 0},
        {&dat_00880874, -1, 0},
        {&tON, -1, 0},
        {&tOFF, -1, 0},
        {&dat_00880880, -1, 0},
        {&tACCEPT, -1, 0},
        {&dat_00880888, -1, 0},
        {&tBACK, -1, 0},
        {&dat_00880890, -1, 0},
        {&dat_00880928, -1, 0},
        {&dat_0088092c, -1, 0},
        {&dat_00880930, -1, 0},
        {&dat_00880934, -1, 0},
        {&dat_00880938, -1, 0},
        {&tMUSIC, -1, 0},
        {&dat_00880960, -1, 0},
        {&dat_00880958, 1267, 0},
        {&dat_0088095c, 735, 0},
        {&dat_008809d8, -1, 0},
        {&dat_00880940, -1, 0},
        {&dat_00880944, -1, 0},
        {&dat_008809dc, -1, 0},
        {&PCArcadeLevelText, -1, 0},
        {&dat_008808e0, -1, 0},
        {&dat_008808e4, -1, 0},
        {&dat_0088081c, -1, 0},
        {&dat_008808e8, -1, 0},
        {&dat_008810c4, -1, 0},
        {&dat_008810c8, -1, 0},
        {&dat_00880948, -1, 0},
        {&dat_0088094c, -1, 0},
        {&dat_00880950, -1, 0},
        {&dat_008809e0, -1, 0},
        {&dat_008809e4, -1, 0},
        {&dat_008809e8, -1, 0},
        {&dat_008809ec, -1, 0},
        {&dat_008808f4, -1, 0},
        {&dat_008808f8, -1, 0},
        {&dat_008809f0, -1, 0},
        {&dat_008808fc, -1, 0},
        {&dat_00880900, -1, 0},
        {&dat_008809f4, -1, 0},
        {&dat_008809f8, -1, 0},
        {&dat_008809fc, -1, 0},
        {&dat_00880a00, -1, 0},
        {&dat_00880a04, -1, 0},
        {&dat_00880a08, -1, 0},
        {&dat_00880a0c, -1, 0},
        {&dat_00880a10, -1, 0},
        {&dat_00880a14, -1, 0},
        {&dat_00880a18, -1, 0},
        {&dat_00880a1c, -1, 0},
        {&dat_00880a20, -1, 0},
        {&dat_00880a24, -1, 0},
        {&dat_00880a28, -1, 0},
        {&dat_00880a2c, -1, 0},
        {&dat_00880a30, -1, 0},
        {&dat_00880a34, -1, 0},
        {&dat_00880a38, -1, 0},
        {&dat_00880a3c, -1, 0},
        {&dat_00880a40, -1, 0},
        {&dat_00880a44, -1, 0},
        {&dat_00880a48, -1, 0},
        {&dat_00880a4c, -1, 0},
        {&dat_00880a50, -1, 0},
        {&dat_00880a54, -1, 0},
        {&dat_00880a58, -1, 0},
        {&dat_00880a5c, -1, 0},
        {&dat_00880a60, -1, 0},
        {&dat_00880a64, -1, 0},
        {&dat_00880a68, -1, 0},
        {&dat_00880a6c, -1, 0},
        {&dat_00880910, -1, 0},
        {&dat_00880a70, -1, 0},
        {&dat_00880a74, -1, 0},
        {&dat_00880a78, -1, 0},
        {&dat_00880a7c, -1, 0},
        {&dat_00880a80, -1, 0},
        {&dat_00880a84, -1, 0},
        {&dat_00880a88, -1, 0},
        {&dat_00880a8c, -1, 0},
        {&dat_00880a90, -1, 0},
        {&dat_00880a94, -1, 0},
        {&dat_00880a98, -1, 0},
        {&dat_00880a9c, -1, 0},
        {&dat_00880aa0, -1, 0},
        {&dat_00880aa4, -1, 0},
        {&dat_00880aa8, -1, 0},
        {&dat_00880aac, -1, 0},
        {&dat_00880ab0, -1, 0},
        {&dat_00880ab4, -1, 0},
        {&dat_00880ab8, -1, 0},
        {&dat_00880abc, -1, 0},
        {&dat_00880ac0, -1, 0},
        {&dat_00880ac4, -1, 0},
        {&dat_00880ac8, -1, 0},
        {&dat_00880acc, -1, 0},
        {&dat_00880ad0, -1, 0},
        {&dat_00880894, -1, 0},
        {&dat_00880898, -1, 0},
        {&dat_00880ad4, -1, 0},
        {&dat_0088089c, -1, 0},
        {&dat_008808a0, -1, 0},
        {&dat_008808ac, -1, 0},
        {&dat_008808b0, -1, 0},
        {&dat_008808a4, -1, 0},
        {&dat_008808a8, -1, 0},
        {&dat_008808b4, -1, 0},
        {&dat_00880ad8, -1, 0},
        {&dat_00880adc, -1, 0},
        {&dat_008810cc, -1, 0},
        {&dat_008810d0, -1, 0},
        {&dat_00880954, -1, 0},
        {&dat_008808b8, -1, 0},
        {&dat_008808bc, -1, 0},
        {&dat_008808c0, -1, 0},
        {&dat_008808c4, -1, 0},
        {&dat_00880ae4, -1, 0},
        {&dat_00880ae8, -1, 0},
        {&dat_008808c8, -1, 0},
        {&dat_00880aec, -1, 0},
        {&dat_00880af0, -1, 0},
        {&dat_00880af4, -1, 0},
        {&dat_00880af8, -1, 0},
        {&dat_00880afc, -1, 0},
        {&dat_00880b00, -1, 0},
        {&dat_00880b04, -1, 0},
        {&dat_00880b08, -1, 0},
        {&dat_00880914, -1, 0},
        {&dat_00880b0c, -1, 0},
        {&tAUDIOVOLUME, -1, 0},
        {&dat_0088091c, -1, 0},
        {&dat_008808cc, -1, 0},
        {&dat_008808d0, -1, 0},
        {&dat_008808d4, -1, 0},
        {&dat_008808d8, -1, 0},
        {&dat_00880b10, -1, 0},
        {&dat_00880b14, -1, 0},
        {&dat_00880920, -1, 0},
        {&dat_008808ec, -1, 0},
        {&dat_008808f0, -1, 0},
        {&dat_00880b18, -1, 0},
        {&dat_00880b1c, -1, 0},
        {&dat_00880b20, -1, 0},
        {&dat_00880b24, -1, 0},
        {&dat_00880b28, -1, 0},
        {&dat_00880b2c, -1, 0},
        {&dat_00880b30, -1, 0},
        {&dat_00880b34, -1, 0},
        {&dat_00880b38, -1, 0},
        {&dat_00880b3c, -1, 0},
        {&dat_00880b40, -1, 0},
        {&dat_00880b44, -1, 0},
        {&dat_00880b48, -1, 0},
        {&dat_00880b4c, -1, 0},
        {&dat_00880b50, -1, 0},
        {&dat_00880b54, -1, 0},
        {&dat_00880b58, -1, 0},
        {&dat_00880b5c, -1, 0},
        {&dat_00880b60, -1, 0},
        {&dat_00880b64, -1, 0},
        {&dat_00880b68, -1, 0},
        {&dat_00880b6c, -1, 0},
        {&dat_00880b70, -1, 0},
        {&dat_00880b74, -1, 0},
        {&dat_00880b78, -1, 0},
        {&dat_00880b7c, -1, 0},
        {&dat_00880b80, -1, 0},
        {&dat_00880b84, -1, 0},
        {&dat_00880b88, -1, 0},
        {&dat_00880b8c, -1, 0},
        {&dat_00880b90, -1, 0},
        {&dat_00880b94, -1, 0},
        {&dat_00880b98, -1, 0},
        {&dat_00880b9c, -1, 0},
        {&dat_00880ba0, -1, 0},
        {&dat_00880ba4, -1, 0},
        {&dat_00880ba8, -1, 0},
        {&dat_00880bac, -1, 0},
        {&dat_00880bb0, -1, 0},
        {&dat_00880bb4, -1, 0},
        {&dat_00880bb8, -1, 0},
        {&dat_00880bbc, 909, 0},
        {&dat_00880bc0, -1, 0},
        {&dat_00880bc4, -1, 0},
        {&dat_00880bc8, -1, 0},
        {&dat_00880bcc, -1, 0},
        {&dat_00880bd0, -1, 0},
        {&dat_00880bd4, -1, 0},
        {&dat_00880bd8, -1, 0},
        {&dat_00880bdc, -1, 0},
        {&dat_00880be0, -1, 0},
        {&dat_00880be4, -1, 0},
        {&dat_00880be8, -1, 0},
        {&dat_00880bec, -1, 0},
        {&dat_00880bf0, -1, 0},
        {&dat_00880bf4, -1, 0},
        {&dat_00880bf8, -1, 0},
        {&dat_00880bfc, -1, 0},
        {&dat_00880c00, -1, 0},
        {&dat_00880c04, -1, 0},
        {&dat_00880c08, -1, 0},
        {&dat_00880c0c, -1, 0},
        {&dat_00880c10, -1, 0},
        {&dat_00880c14, -1, 0},
        {&dat_00880c18, -1, 0},
        {&dat_00880c20, 1153, 0},
        {&dat_00880c24, 1181, 0},
        {&dat_00880bc4, 1270, 0},
        {&dat_00880f00, -1, 0},
        {&dat_00880f04, -1, 0},
        {&dat_00880f08, -1, 0},
        {&dat_00880f0c, -1, 0},
        {&dat_00880f10, -1, 0},
        {&dat_00880f14, -1, 0},
        {&dat_00880f18, -1, 0},
        {&dat_00880f1c, -1, 0},
        {&dat_00880f20, -1, 0},
        {&dat_00880f44, -1, 0},
        {&dat_00880f24, -1, 0},
        {&dat_00880f28, -1, 0},
        {&dat_00880f2c, -1, 0},
        {&dat_00880f30, -1, 0},
        {&dat_00880f34, -1, 0},
        {&dat_00880f38, -1, 0},
        {&dat_00880f3c, -1, 0},
        {&dat_00880f40, -1, 0},
        {&dat_00880f48, -1, 0},
        {&dat_00880f4c, -1, 0},
        {&dat_00880f50, -1, 0},
        {&dat_00880c34, 1187, 0},
        {&dat_00880c38, -1, 0},
        {&dat_00880c3c, -1, 0},
        {&dat_00880c40, -1, 0},
        {&dat_00880c44, -1, 0},
        {&dat_00880c48, -1, 0},
        {&dat_00880c4c, -1, 0},
        {&dat_00880c50, -1, 0},
        {&dat_00880c54, -1, 0},
        {&dat_00880c58, -1, 0},
        {&dat_00880c5c, -1, 0},
        {&dat_00880c60, 1199, 0},
        {&dat_00880c64, -1, 0},
        {&dat_00880c68, -1, 0},
        {&dat_00880c6c, -1, 0},
        {&dat_00880c70, -1, 0},
        {&dat_00880c74, -1, 0},
        {&dat_00880c78, -1, 0},
        {&dat_00880c7c, -1, 0},
        {&dat_00880c80, -1, 0},
        {&dat_00880c84, -1, 0},
        {&tTOUCHTOSTART, -1, 0},
        {&dat_00880c8c, 1211, 0},
        {&dat_00880c90, -1, 0},
        {&dat_00880c94, -1, 0},
        {&dat_00880c98, -1, 0},
        {&dat_00880c9c, 1216, 0},
        {&dat_00880ca0, -1, 0},
        {&dat_00880c1c, 1224, 0},
        {&dat_00880ca4, 1225, 0},
        {&dat_00880ca8, 1226, 0},
        {&dat_00880cac, 1227, 0},
        {&dat_00880cb0, -1, 0},
        {&dat_00880cb4, -1, 0},
        {&dat_00880cb8, -1, 0},
        {&dat_00880cbc, -1, 0},
        {&dat_00880cc0, -1, 0},
        {&dat_00880cc4, -1, 0},
        {&dat_00880cc8, -1, 0},
        {&dat_00880ccc, -1, 0},
        {&dat_00880cd0, -1, 0},
        {&dat_00880cd4, -1, 0},
        {&dat_00880cd8, -1, 0},
        {&dat_00880cdc, -1, 0},
        {&dat_00880ce0, -1, 0},
        {&dat_00880ce4, -1, 0},
        {&dat_00880ce8, -1, 0},
        {&dat_00880cec, -1, 0},
        {&dat_00880cf0, -1, 0},
        {&dat_00880cf4, -1, 0},
        {&dat_00880cf8, -1, 0},
        {&dat_00880cfc, -1, 0},
        {&dat_00880d00, 1249, 0},
        {&dat_00880d04, -1, 0},
        {&dat_00880d08, -1, 0},
        {&dat_00880d0c, -1, 0},
        {&dat_00880d10, -1, 0},
        {&dat_00880d14, -1, 0},
        {&dat_00880d18, -1, 0},
        {&dat_00880d1c, -1, 0},
        {&dat_00880d20, -1, 0},
        {&dat_00880d24, -1, 0},
        {&dat_00880d28, -1, 0},
        {&dat_00880d2c, -1, 0},
        {&dat_00880d30, -1, 0},
        {&dat_00880d34, -1, 0},
        {&dat_00880d38, -1, 0},
        {&dat_00880d3c, -1, 0},
        {&dat_00880d40, -1, 0},
        {&dat_00880d44, -1, 0},
        {&dat_008810d4, 1300, 0},
        {&dat_008810d8, -1, 0},
        {&dat_008810dc, -1, 0},
        {&dat_008810e0, -1, 0},
        {&dat_008810e4, -1, 0},
        {&dat_008810e8, -1, 0},
        {&dat_008810ec, -1, 0},
        {&dat_008810f0, -1, 0},
        {&dat_008810f4, -1, 0},
        {&dat_008810f8, -1, 0},
        {&dat_008810fc, -1, 0},
        {&dat_00881100, -1, 0},
        {&dat_00881104, -1, 0},
        {&dat_00881108, -1, 0},
        {&dat_0088110c, -1, 0},
        {&dat_00881110, -1, 0},
        {&dat_00881114, -1, 0},
        {&dat_00881118, -1, 0},
        {&dat_0088111c, -1, 0},
        {&dat_00881120, -1, 0},
        {&dat_00881124, -1, 0},
        {&dat_00881128, -1, 0},
        {&dat_0088112c, -1, 0},
        {&dat_00881130, -1, 0},
        {&dat_00881134, -1, 0},
        {&dat_00881138, -1, 0},
        {&dat_0088113c, -1, 0},
        {&dat_00881140, -1, 0},
        {&dat_00881144, -1, 0},
        {&dat_00881148, -1, 0},
        {&dat_0088114c, -1, 0},
        {&PermanentJediTitleId, -1, 0},
        {&dat_00881154, -1, 0},
        {&dat_00881158, -1, 0},
        {&dat_0088115c, -1, 0},
        {&dat_00881160, -1, 0},
        {&dat_00881164, -1, 0},
        {&dat_00881168, -1, 0},
        {&dat_0088116c, -1, 0},
        {&dat_00881170, -1, 0},
        {&dat_00881174, -1, 0},
        {&dat_00881178, -1, 0},
        {&dat_0088117c, -1, 0},
        {&dat_00881180, 1400, 0},
        {&dat_00881184, -1, 0},
        {&dat_00881188, -1, 0},
        {&dat_0088118c, -1, 0},
        {&dat_00881190, -1, 0},
        {&dat_00881194, -1, 0},
        {&dat_00881198, -1, 0},
        {&dat_0088119c, -1, 0},
        {&dat_008811a0, -1, 0},
        {&dat_008811a4, -1, 0},
        {&dat_008811a8, -1, 0},
        {&dat_00880d48, 1450, 0},
        {&dat_00880d4c, -1, 0},
        {&dat_00880d50, -1, 0},
        {&dat_00880d54, -1, 0},
        {&dat_00880d58, -1, 0},
        {&dat_00880d5c, -1, 0},
        {&dat_00880d60, -1, 0},
        {&dat_00880d64, -1, 0},
        {&dat_00880d68, -1, 0},
        {&dat_00880d6c, -1, 0},
        {&dat_00880d70, -1, 0},
        {&dat_00880d74, -1, 0},
        {&dat_00880d78, -1, 0},
        {&dat_00880d7c, -1, 0},
        {&dat_00880d80, -1, 0},
        {&dat_00880d84, -1, 0},
        {&dat_00880d88, -1, 0},
        {&dat_00880d8c, -1, 0},
        {&dat_00880d90, -1, 0},
        {&dat_00880d94, -1, 0},
        {&dat_00880d98, 1500, 0},
        {&dat_00880d9c, -1, 0},
        {&dat_00880da0, -1, 0},
        {&dat_00880da4, -1, 0},
        {&dat_00880da8, -1, 0},
        {&dat_00880dac, -1, 0},
        {&dat_00880db0, -1, 0},
        {&dat_00880db4, -1, 0},
        {&dat_00880db8, -1, 0},
        {&dat_00880dbc, -1, 0},
        {&dat_00880dc0, -1, 0},
        {&dat_00880dc4, -1, 0},
        {&dat_00880dc8, -1, 0},
        {&dat_00880dcc, -1, 0},
        {&dat_00880dd0, -1, 0},
        {&dat_00880dd4, -1, 0},
        {&dat_00880dd8, -1, 0},
        {&dat_00880ddc, -1, 0},
        {&dat_00880de0, -1, 0},
        {&dat_00880de4, -1, 0},
        {&dat_00880de8, -1, 0},
        {&dat_00880dec, -1, 0},
        {&dat_00880df0, -1, 0},
        {&dat_00880df4, -1, 0},
        {&dat_00880df8, -1, 0},
        {&dat_00880dfc, -1, 0},
        {&dat_00880e00, -1, 0},
        {&dat_00880e04, -1, 0},
        {&dat_008811ac, -1, 0},
        {&dat_008811b0, -1, 0},
        {&dat_008811b4, -1, 0},
        {&dat_008811b8, -1, 0},
        {&dat_008811bc, -1, 0},
        {&dat_008811c0, -1, 0},
        {&dat_008811c4, -1, 0},
        {&dat_008811c8, -1, 0},
        {&dat_008811cc, -1, 0},
        {&dat_008811d0, -1, 0},
        {&dat_008811d4, -1, 0},
        {&dat_008811d8, -1, 0},
        {&dat_008811dc, -1, 0},
        {&dat_008811e0, -1, 0},
        {&dat_008811e4, -1, 0},
        {&dat_008811e8, -1, 0},
        {&dat_008811ec, -1, 0},
        {&dat_008811f0, -1, 0},
        {&dat_008811f4, -1, 0},
        {&dat_008811f8, -1, 0},
        {&dat_00880e08, 1700, 0},
        {&dat_00880e0c, 1701, 0},
        {&dat_00880e10, -1, 0},
        {&dat_00880e14, -1, 0},
        {&dat_00880e18, -1, 0},
        {&dat_00880e1c, -1, 0},
        {&dat_00880e20, -1, 0},
        {&dat_00880e24, -1, 0},
        {&dat_00880e28, -1, 0},
        {&dat_00880e2c, -1, 0},
        {&dat_00880e30, 1733, 0},
        {&dat_00880e34, 1711, 0},
        {&dat_00880e38, -1, 0},
        {&dat_00880e3c, -1, 0},
        {&dat_00880e40, -1, 0},
        {&dat_00880e44, -1, 0},
        {&dat_00880e48, -1, 0},
        {&dat_00880e4c, -1, 0},
        {&dat_00880e50, -1, 0},
        {&dat_00880e54, -1, 0},
        {&dat_00880e58, -1, 0},
        {&dat_00880e5c, -1, 0},
        {&dat_00880e60, -1, 0},
        {&dat_00880e64, -1, 0},
        {&dat_00880e68, -1, 0},
        {&dat_00880e6c, -1, 0},
        {&dat_00880e70, -1, 0},
        {&dat_00880e74, -1, 0},
        {&dat_00880e78, -1, 0},
        {&dat_00880e7c, -1, 0},
        {&dat_00880e80, -1, 0},
        {&dat_00880e84, -1, 0},
        {&dat_00880e88, -1, 0},
        {&dat_00880e8c, 1734, 0},
        {&dat_00880e90, -1, 0},
        {&dat_00880e94, -1, 0},
        {&dat_00880e98, -1, 0},
        {&dat_00880e9c, -1, 0},
        {&dat_00880ea0, -1, 0},
        {&dat_00880ea4, -1, 0},
        {&dat_00880ea8, 1742, 0},
        {&dat_00880eac, -1, 0},
        {&dat_00880eb0, -1, 0},
        {&dat_00880eb4, -1, 0},
        {&dat_00880eb8, -1, 0},
        {&dat_00880ebc, -1, 0},
        {&dat_00880ec0, -1, 0},
        {&dat_00880ec4, -1, 0},
        {&dat_00880ecc, -1, 0},
        {&dat_00880ec8, 1751, 0},
        {&dat_00880ed0, -1, 0},
        {&dat_00880ed4, -1, 0},
        {&dat_00880ed8, -1, 0},
        {&dat_00880edc, -1, 0},
        {&dat_00880ee0, -1, 0},
        {&dat_00880ee4, -1, 0},
        {&dat_00880ef0, -1, 0},
        {&dat_00880ef4, -1, 0},
        {&dat_00880ef8, -1, 0},
        {&dat_00880ee8, -1, 0},
        {&dat_00880eec, -1, 0},
        {&dat_00880efc, -1, 0},
        {&dat_00880924, 1343, 0},
        {NULL, -1, 0},
    };
}
