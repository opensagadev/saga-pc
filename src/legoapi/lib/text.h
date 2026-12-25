#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/legoapi_types.h"

#ifdef __cplusplus
extern "C" {
#endif
    void IntroText_Draw(f32);
    void Text_LoadFont(char *, VARIPTR *, VARIPTR *);
    i32 GetParentMenuID(void);
    i32 GetMenuID(void);
    extern char *txt_NULL;
    extern char *apitxt_ENGLISH;
    extern char *apitxt_FRENCH;
    extern char *apitxt_GERMAN;
    extern char *apitxt_ITALIAN;
    extern char *apitxt_SPANISH;
    extern char *apitxt_DANISH;
    extern i16 tNULL;
    extern i16 tENGLISH;
    extern i16 tFRENCH;
    extern i16 tGERMAN;
    extern i16 tITALIAN;
    extern i16 tSPANISH;
    extern i16 tDANISH;
    void *Text_IsFontLoaded(void);
    void Text_InitStringTable(i32 count, VARIPTR *buf, VARIPTR *buf_end);
    void Text_InitTable(TEXTENTRY *entry, i32 first, i32 last);
    void Text_InsertCommasIntoNumber(char *number, char *text, i32 length);
    void IntroText_SetTextID(i32 id);
    void Text_LoadAndFixUpStrings(char *path, u8 **buffer, char **table, i32 count);
    extern i16 tALONGTIMEAGO;
    extern i32 textcrawlactive;
#ifdef __cplusplus
}
#endif
