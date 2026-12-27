#include <new>
#include "gameapi/edpart.h"
#include "nu2api/nuwin32/pcapi.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nu3d/numtl.h"
#include "legoapi/render/core/rtl.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/audio/audio.h"
#include "gameapi/edptl.h"
#include "nu2api/nuwin32/Stubs.h"
#include "nu2api/nucore/nuapi.h"
#include "legoapi/world/levels/levels.h"
#include "legoapi/lib/text.h"
#include "globals.h"
#include <stdio.h>
#include "gameapi/gui/apimenu.h"
#include "legoapi/menus/screens/gamemenuall.h"

#include "gameapi/gui/apimenu_internal.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nustencilshadows_PC.h"

#include <string.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    i32 LEGOMENU_TITLES = -1;
    i32 LEGOMENU_NEWGAME = -1;
    i32 LEGOMENU_PAUSEMAIN = -1;
    i32 LEGOMENU_PAUSESYNC = -1;
    i32 LEGOMENU_CREDITS = -1;
    i32 dat_00803808 = -1;
}

extern "C" {
    i32 PauseMenus_Align = 0;
    f32 PauseMenus_X = 0;
}

extern "C" void GameDrawMenuEntry(MENU *menu, char *text) {
    if (Paused != 0) {
        dme_align = PauseMenus_Align;
        menu->draw_x = PauseMenus_X;
    }
    DrawMenuEntryEx(menu, text, (u8)MenuA);
}

i32 GetMenuID(void) {
    i16 menu = GameMenu[GameMenuLevel].menu;
    return menu == -1 ? -1 : MenuInfo[menu].id;
}

i32 GetParentMenuID(void) {
    i32 level = GameMenuLevel;
    if (level <= 1) {
        return -1;
    }
    --level;
    if (GameMenu[level].menu == -1) {
        return -1;
    }
    return MenuInfo[GameMenu[level].menu].id;
}
