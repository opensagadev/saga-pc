#include "gameframework/saveload.h"
#include "nu2api/platform_files.h"
#include <stdio.h>
#include <string.h>
#include "legoapi/items/collect/bolts.h"
#include "nu2api/nufile_pc.h"
#include "nu2api/nuwin32/d3dApiCalls.h"
#include "nu2api/save_folder.h"
#include "gameapi/ai/aisys/aisys.h"
#include "gameapi/edtools/edfile.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/gizmos/transport/ledges.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/props/system/socksys.h"
#include "legoapi/world/world.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/numtx.h"
#include "legoapi/characters/motion/move.h"
#include "gameapi/gui/apimenu.h"
#include "legoapi/menus/screens/gamemenuall.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nu3d/nuspline.h"
#include "nu2api/nufile/nufpar.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/nuquat.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nuobject.h"
#include "nu2api/wavreader.h"
#include "legoapi/ai/core/aisysall.h"
#include "editor/edpath_types.h"
#include "legogame/game.h"
#include "editor/edpath.h"
#include "nu2api/nufile/nufile.h"

/* Complete 0x2028-byte native header written before optional API data and Game. */
typedef struct PC_SAVE_HEADER {   // size 0x2028
    u32 magic;                    // 0x0000
    u32 version;                  // 0x0004
    u32 size;                     // 0x0008
    u32 reserved_0c;              // 0x000c
    u32 reserved_10;              // 0x0010
    u32 api_data_size;            // 0x0014
    u8 metadata[16];              // 0x0018
    WCHAR title[1024];            // 0x0028
    WCHAR slot_caption[1024];     // 0x0828
    WCHAR reserved_caption[1024]; // 0x1028
    WCHAR date_time[1024];        // 0x1828
} PC_SAVE_HEADER;

extern u8 PcSaveHeaderMetadata[16];
extern i32 saveload_slotused[6];

const char dat_00761514[2] = "\n";

/* the file name of a save slot. */
char *slotname(i32 slot) {
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    return SaveSlotName;
}

char SaveFullCodePath[256] = {0};
char SaveFolderPath[256] = {0};

/* the folder holding every save slot. */
char *slotfolder(i32 slot) {
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    return SaveFolderPath;
}

char SaveCreateFolderPath[256] = {0};

void createslotfolder(i32 slot) {
    i32 i;
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    i = 0;
    do {
        SaveCreateFolderPath[i] = SaveFolderPath[i];
    } while (SaveFolderPath[i++] != 0);
    SaveCreateDirectory(SaveCreateFolderPath);
}

char SaveFullSlotPath[256] = {0};

char *fullslotname(i32 slot) {
    i32 i;
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    i = 0;
    do {
        SaveFullSlotPath[i] = SaveFolderPath[i];
    } while (SaveFolderPath[i++] != 0);
    strcat(SaveFullSlotPath, "\\");
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    strcat(SaveFullSlotPath, SaveSlotName);
    return SaveFullSlotPath;
}

/* the path of the slot's code file. */
char *fullcodename(i32 slot) {
    i32 i;
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    i = 0;
    do {
        SaveFullCodePath[i] = SaveFolderPath[i];
    } while (SaveFolderPath[i++] != 0);
    strcat(SaveFullCodePath, "\\");
    strcat(SaveFullCodePath, "code.bin");
    return SaveFullCodePath;
}

i32 saveload_getinfo(void) {
    i32 count;
    i32 slot;
    char *path;
    FILE *file;
    saveload_savepresent = 0;
    count = 0;
    for (slot = 0; slot < 6; ++slot) {
        saveload_slotused[slot] = 0;
        saveload_slotcode[slot] = 0;
        path = fullslotname(slot);
        file = fopen(path, "rb");
        if (file != NULL) {
            ++count;
            saveload_slotused[slot] = 1;
            fseek(file, -4, SEEK_END);
            fread(&saveload_slotcode[slot], 4, 1, file);
            saveload_savepresent = 1;
            fclose(file);
        }
    }
    return count;
}

i32 fun_00543910(void) {
    return 0;
}

i32 saveloadCheckCardPresent(void) {
    return 1;
}

i32 saveloadCheckCardType(void) {
    return 1;
}

i32 saveloadCheckCardFormatted(void) {
    return 1;
}

i32 saveloadCheckCardFreeSpace(i32 slot) {
    return 1;
}

i32 saveloadFormatCard(void) {
    return 1;
}

i32 saveloadUnFormatCard(void) {
    return 1;
}

i32 fun_00543980(void) {
    return 0;
}

i32 saveloadCheckSlotsUsed(void) {
    i32 used = 0;
    i32 slot;
    char *name;
    FILE *file;
    for (slot = 0; slot < 6; ++slot) {
        name = fullslotname(slot);
        file = fopen(name, "rb");
        if (file != NULL) {
            ++used;
            fclose(file);
        }
    }
    return used;
}

i32 PCSaveSlot(i32 slot, void *buffer, i32 size, u32 hash) {
    PC_SAVE_HEADER header;
    char date_time[1024];
    char time[64];
    char *name;
    FILE *file;
    if (saveload_slotused[slot] == 0) {
        createslotfolder(slot);
    }
    name = fullslotname(slot);
    file = fopen(name, "wb");
    memset(&header, 0, sizeof(header));
    header.magic = 0x52474d48;
    header.version = 1;
    header.size = sizeof(header);
    header.reserved_0c = 0;
    header.reserved_10 = 0;
    header.api_data_size = PcApiGetCallBufferCount();
    PCByteCopy(header.metadata, PcSaveHeaderMetadata, 16);
    header.reserved_caption[0] = 0;
    GetDateFormatA(LOCALE_USER_DEFAULT, 0, NULL, NULL, date_time, 64);
    strcat(date_time, " ");
    GetTimeFormatA(LOCALE_USER_DEFAULT, 0, NULL, NULL, time, 64);
    strcat(date_time, time);
    MultiByteToWideChar(0, 0, date_time, 1024, header.date_time, 1024);
    MultiByteToWideChar(0, 0, NuHwDefaultParameter, 1024, header.title, 1024);
    sprintf(date_time, "Save Slot %d", slot);
    MultiByteToWideChar(0, 0, date_time, 1024, header.slot_caption, 1024);
    fwrite(&header, sizeof(header), 1, file);
    if (PcApiGetCallBuffer() != NULL) {
        fwrite(PcApiGetCallBuffer(), PcApiGetCallBufferCount(), 1, file);
    }
    fwrite(buffer, size, 1, file);
    fwrite(&hash, 4, 1, file);
    fclose(file);
    return 1;
}

i32 saveloadSaveSlot(i32 slot, void *buffer, i32 size) {
    return PCSaveSlot(slot, buffer, size, (u32)-1);
}

i32 saveloadLoadSlot(i32 slot, void *buffer, i32 size) {
    PC_SAVE_HEADER header;
    char *name = fullslotname(slot);
    FILE *file = fopen(name, "rb");
    if (file != NULL) {
        fread(&header, sizeof(header), 1, file);
        if (header.api_data_size != 0) {
            fseek(file, header.api_data_size, SEEK_CUR);
        }
        fread(buffer, size, 1, file);
        fclose(file);
        return 1;
    }
    return 0;
}

i32 saveloadDeleteSlot(i32 slot) {
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    remove(SaveSlotName);
    return 1;
}

i32 saveloadCheckKeyCode(char *id, u8 *code) {
    return 0;
}

i32 saveloadWriteKeyCode(char *id, u8 *code) {
    return 0;
}

static u32 savetimer = 0;
i32 dat_00924714 = 0;
char SaveSlotName[256] = {0};
i32 dat_00924818[2] = {0};
i32 saveload_status = 0;
i32 saveload_error = 0;
i32 saveload_cardchanged = 0;
i32 dat_0092482c = 0;
i32 saveload_savepresent = 0;
i32 dat_00924834 = 0;
i32 saveload_autosavedisabled = 0;
i32 dat_0092483c = 0;
i32 MenuOptionsPlayerFlag = 0;
i32 saveload_filecorrupt = 0;
i32 SaveloadPending = 0;
i32 saveload_slotcode[6];
char saveload_slotname[512];
i32 saveload_handle;
i32 saveload_slotused[6];
i32 saveload_slotid;
i32 saveload_datasize;
void *saveload_data;

void saveloadASSave(i32 slot, void *buffer, i32 size, u32 hash) {
    SaveloadPending = 1;
    savetimer = GetTickCount();
    saveload_status = 11;
    PCSaveSlot(slot, buffer, size, hash);
    saveload_autosave = slot;
    saveload_slotid = slot;
}

void saveloadASLoad(i32 slot, void *buffer, i32 size) {
    u32 tick;
    saveload_status = 7;
    saveloadLoadSlot(slot, buffer, size);
    SaveloadPending = 1;
    tick = GetTickCount();
    saveload_slotid = slot;
    saveload_autosave = slot;
    savetimer = tick;
}

void saveloadASCallEachFrame(void) {
    if (SaveloadPending && (i32)(GetTickCount() - savetimer) > 1000) {
        SaveloadPending = 0;
        saveload_getinfo();
        saveload_status = 1;
    }
}

/* PC has no memory card to format. */
void saveloadASFormat(void) {
}

void saveloadASDelete(i32 slot) {
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    remove(SaveSlotName);
    saveload_slotid = slot;
    if (saveload_autosave == slot) {
        saveload_autosave = -1;
    }
}

void saveloadInit(VARIPTR *buffer, VARIPTR end, i32 size, const char *product, const char *icon, const char *title, i32 flags) {
    saveload_getinfo();
    saveload_status = 1;
    saveload_autosave = -1;
}

i32 saveloadAutoSave(void *buffer, i32 size, u32 hash) {
    if (saveload_autosave == -1 || saveload_autosave >= 6) {
        return 0;
    }
    saveloadASSave(saveload_autosave, buffer, size, hash);
    return 1;
}
