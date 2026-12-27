#include <new>
#include "globals.h"
#include "legoapi/characters/motion.h"
#include "legoapi/core/net/netplay.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/world/level.h"
#include "legogame/startup.h"
#include <string.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
extern "C" u8 dat_00803a74[4] = {0x01, 0x00, 0x00, 0x00};
extern "C" u8 dat_00803a78[136] = {'d',  'e',  'f',  'a',  'u',  'l',  't',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x43, 0x00, 0x00, 0x00, 0x00};
SAGA_DEFINE_VUVEC_CONSTANTS()

APICHARACTERMODELLIST NetFreePlayModelList[49] = {0};
void *LevelHackData = 0;
i32 LevelHackDataSize = 0;
void *OldLevelHackData = 0;
extern "C" u8 dat_00951a18[0x158] = {0};
i32 netclient = 0;

extern "C" {
    i32 nethost = 0;
    i32 netcamera = 0;
    i32 dat_00951b7c = 0;
    i32 netnewgame = 0;
    i32 dat_00951b84[2] = {0};
    u8 net_recievedFreePlayList = 0;
    i8 net_FreePlayModelCount = 0;
}
f32 LevelHackSendTimer = 0;

/* PC registers no editor helpers. */
extern "C" void RegisterHelpers(void) {
}

void *SetLevelHack(i32 size) {
    memset(OldLevelHackData, 0, 0x80);
    memset(LevelHackData, 0, 0x80);
    LevelHackSendTimer = 0.0f;
    LevelHackDataSize = size;
    return OldLevelHackData;
}

i32 objInNetWaitContext(GAMEOBJECT *object, i32 context) {
    if (LegoContextNetWait != -1 && object != NULL && object->player.character_context == LegoContextNetWait &&
        object->player.context_animation == context) {
        return 1;
    }
    return 0;
}

extern "C" void NetPlay_SetWaitContext(GAMEOBJECT *object, i16 value) {
    if (object != NULL) {
        object->player.character_context = LegoContextNetWait;
        object->player.context_animation = value;
    }
}

extern "C" i32 NetPlay_Pack16x2(i16 high, u16 low) {
    return (high << 16) | low;
}

extern "C" i32 NetPlay_Pack8x4(i8 a, u8 b, u8 c, u8 d) {
    return (((((a << 8) | b) << 8) | c) << 8) | d;
}

extern "C" void NetPlay_Unpack16x2(u32 value, u16 *high, u16 *low) {
    *high = (value >> 16);
    *low = value;
}

extern "C" void NetPlay_Unpack8x4(i32 value, u8 *a, u8 *b, u8 *c, u8 *d) {
    *a = ((u32)value >> 26) & 0x3f;
    *b = (value >> 16);
    *c = (value >> 8);
    *d = value;
}
