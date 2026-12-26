#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/menus/screens/gamemenuall.h"

#ifdef __cplusplus
extern "C" {
#endif
    extern i32 memcard_autosavestarted;
    extern f32 memcard_autosavepredelay;
    extern f32 memcard_autosavepostdelay;
    extern void (*memcard_drawasiconfn)(void);
    extern i32 saveload_autosave;
    void saveloadInit(VARIPTR *buffer, VARIPTR end, i32 size, const char *product, const char *icon, const char *title, i32 flags);
    i32 saveloadCheckCardPresent(void);
    i32 saveloadCheckCardFormatted(void);
    i32 saveloadFormatCard(void);
    i32 saveloadUnFormatCard(void);
    i32 saveloadWriteKeyCode(char *id, u8 *code);
    extern i32 saveload_status;

    void PCOptionsBuildFolder(char *);
    extern i32 SAVESLOTS;
    extern i32 saveload_cardtype;
    extern i32 saveload_cardformatted;
    extern i32 memcard_autosaveneeded;
    extern i32 memcard_autosaveinprogress;
    extern void *memcard_savedata;
    extern void *memcard_savedatabuffer;
    extern i32 memcard_savedatasize;
    extern i32 memcard_autosave;
    extern i32 saveload_error;
    extern i32 saveload_cardchanged;
    extern i32 saveload_savepresent;
    extern i32 saveload_slotused[];
    void SaveSystemInitialise(i32, SAVE_HASH_FN, void *, i32, i32, SAVE_VOID_FN);
    i32 ChecksumSaveData(void *, i32);
    extern i32 saveload_freespace;
    extern i32 SAVESIZE_ADDITIONAL;
    extern i32 memcard_autosaveenabled;
    extern i32 saveload_filecorrupt;
    extern i32 saveload_slotused[6];
    extern u8 code_test[16];
    extern char id_test[17];
    i32 saveloadCheckCardFreeSpace(i32 slot);
    i32 saveloadCheckCardType(void);
    i32 saveloadCheckSlotsUsed(void);
    i32 saveloadDeleteSlot(i32 slot);
    i32 saveloadSaveSlot(i32 slot, void *buffer, i32 size);
    i32 saveloadLoadSlot(i32 slot, void *buffer, i32 size);
    void saveloadASLoad(i32 slot, void *buffer, i32 size);
    void saveloadASCallEachFrame(void);
    extern char *fullslotname(i32);
    extern char SaveFolderPath[256];
    extern char SaveFullCodePath[256];
    extern char SaveFullSlotPath[256];
    extern char SaveSlotName[256];
    extern i32 saveload_slotcode[6];
    void saveloadASDelete(i32 slot);
    void saveloadASFormat(void);
    void saveloadASSave(i32 slot, void *buffer, i32 size, u32 hash);
    void PcRegisterSaveMetadata(const void *metadata);
    extern i32 SaveloadPending;
    i32 saveloadCheckKeyCode(char *id, u8 *code);
    i32 saveload_getinfo(void);
    extern i32 CompletionPointInfo[7];
    extern i32 MenuOptionsPlayerFlag;
#ifdef __cplusplus
}
#endif
