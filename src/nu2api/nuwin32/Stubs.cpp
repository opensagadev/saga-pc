#include <string.h>
#include <stdio.h>
#include "gameapi/gui/apimenu.h"
#include "globals.h"
#include "legoapi/menus/screens/gamemenuall.h"
#include "legoapi/world/levels/levels.h"
#include "nu2api/nucore/nuapi.h"
#include "nu2api/nuwin32/Stubs.h"
#include "gameapi/edptl.h"
#include "legoapi/audio/audio.h"
#include "legoapi/characters/core/players.h"
#include "legoapi/characters/motion/move.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/render/core/rtl.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"
#include "gameapi/edpart.h"
#include "batman.h"
#include "nu2api/bgproc_pc.h"
#include "nu2api/nucore/bgproc.h"
#include "nu2api/nucore/bgproc_platform.h"
#include "nu2api/nucore/nulst.h"
#include "nu2api/nucore/nuthread.h"
#include "nu2api/nucore_pc_includes.h"
#include "gameapi/edtools/edui.h"
#include "legoapi/cutscenes/cutscenes.h"
#include "nu2api/PCInput.h"
#include "nu2api/cutscene_include.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d_pc_includes.h"
#include "nu2api/nucore/numem.h"
#include "nu2api/nucore/nuvideo.h"
#include "nu2api/numath/numaths.h"
#include "nu2api/numath/numtx.h"
#include <math.h>
#include "gameapi/apisave.h"
#include "nu2api/nufile/nufile.h"
#include "legoapi/menus/screens/movies.h"
#include "nu2api/nucore/nupad.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" void fun_006de680(void) {
}

extern "C" void fun_006de690(void) {
}

extern "C" void StubsNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

void NuPadSetDeviceMotors(FRAME_PAD *pad, i32 motor0, i32 motor1) {
}

extern "C" void fun_006de6e0(void) {
}

extern "C" void fun_006de6f0(void) {
}

extern "C" void fun_006de700(void) {
}

extern "C" i32 fun_006de710(void) {
    return 0;
}

extern "C" {
    i32 dat_02976ce8 = 0;
    u8 dat_02976cec[0x14] = {0};
    __declspec(align(4)) u8 NuScratchBackingAccess[0x4000] = {0};
    u32 *dat_0297ad00 = 0;
    i32 dat_0297ad04 = 0;
    NUMTX dat_0297ad08 = {0};
    i32 dat_0297ad48 = 0;
    i32 PcHandlersRunning = 0;
    i32 dat_0297ad50[2] = {0};
    BGPROC_HANDLER *PcFrameHandlers = 0;
    i32 PcFrameHandlersEnabled = 0;

    void fun_006de720(void) {
    }

    /* The PC build has no debug-print lock; both halves are empty. */
    void PcDebugPrintUnlock(void) {
    }

    void PcDebugPrintLock(void) {
    }

    void PcEnableThreadSwap(void) {
    }

    void PcDisableThreadSwap(void) {
    }

    void fun_006de770(void) {
    }

    i32 BgProcRunHandlers(void) {
        BGPROC_HANDLER *handler;

        PcHandlersRunning = 1;
        for (handler = PcFrameHandlers; handler != NULL; handler = handler->next) {
            handler->handler();
        }
        PcHandlersRunning = 0;
        return 1;
    }

    i32 PcVBlankHandlersEnabled = 0;
    i32 dat_0297ad64 = 0;
    BGPROC_HANDLER *PcVBlankHandlers = 0;

    void fun_006de7c0(void) {
    }

    void fun_006de7d0(void) {
    }

    void fun_006de7e0(void) {
    }

    void fun_006de7f0(void) {
    }

    i32 PcRunVBlankHandlers(void) {
        BGPROC_HANDLER *handler;

        PcHandlersRunning = 1;
        ++nuvideo_global_vbcnt;
        if (PcVBlankHandlersEnabled) {
            for (handler = PcVBlankHandlers; handler != NULL; handler = handler->next) {
                handler->handler();
            }
        }
        PcHandlersRunning = 0;
        return 1;
    }

    void fun_006de860(void) {
    }

    void fun_006de870(void) {
    }

    void PcVBlankTick(void) {
        if (PcVBlankHandlersEnabled) {
            PcRunVBlankHandlers();
        }
    }

    void PcFrameTick(void) {
        if (PcFrameHandlersEnabled) {
            BgProcRunHandlers();
        }
    }
}
u8 *ps2_scratch_free = NuScratchBackingAccess;
extern "C" i32 dat_00827734[2] = {8, 16};
extern "C" f32 dat_0082773c[4] = {2.0f, 10.0f, 10.0f, 0.05f};
extern "C" u32 dat_0082774c = 0xffffffff;
extern "C" u32 dat_00827750[16] = {0x88000000, 0x88444444, 0x88008800, 0x8800ff00, 0x88000088, 0x880000ff, 0x88008888, 0x8800ffff,
                                   0x88880000, 0x88ff0000, 0xff888800, 0xffffff00, 0xff880088, 0xffff00ff, 0xff888888, 0xffffffff};

extern "C" void fun_006de8a0(void) {
}

extern "C" void fun_006de8b0(void) {
}

extern "C" void NuScratchReset(void) {
    ps2_scratch_free = NuScratchBackingAccess;
}

void *NuScratchAlloc32(i32 request_bytes) {
    u8 *current = ps2_scratch_free;
    u8 *previous = current;
    void **trailer;
    current = (u8 *)(((u32)current + 3u) & ~3u);
    trailer = (void **)(current + (((u32)request_bytes + 3u) & ~3u));
    *trailer = previous;
    ps2_scratch_free = (u8 *)(trailer + 1);
    return current;
}

extern "C" void *NuScratchAlloc64(i32 request_bytes) {
    u8 *current = ps2_scratch_free;
    u8 *previous = current;
    void **trailer;
    current = (u8 *)(((u32)current + 7u) & ~7u);
    trailer = (void **)(current + (((u32)request_bytes + 3u) & ~3u));
    *trailer = previous;
    ps2_scratch_free = (u8 *)(trailer + 1);
    return current;
}

extern "C" void *NuScratchAlloc128(i32 request_bytes) {
    u8 *current = ps2_scratch_free;
    u8 *previous = current;
    void **trailer;
    current = (u8 *)(((u32)current + 15u) & ~15u);
    trailer = (void **)(current + (((u32)request_bytes + 3u) & ~3u));
    *trailer = previous;
    ps2_scratch_free = (u8 *)(trailer + 1);
    return current;
}

void NuScratchRelease(void) {
    ps2_scratch_free = (u8 *)(((void **)ps2_scratch_free)[-1]);
}

extern "C" {

    void fun_006de970(void) {
    }

    void fun_006de980(void) {
    }

    void fun_006de990(void) {
    }

    /* PC has no PS2 screen grab; the dump is empty. */
    void NuPs2VideoScreenDump(char *filename, i32 format, f32 scale_x, f32 scale_y, i32 face, i32 x, i32 y) {
    }

    i32 fun_006de9b0(void) {
        return -1;
    }

    i32 fun_006de9c0(void) {
        return 1;
    }

    i32 NuDebugPadRead(FRAME_PAD *pad) {
        return GamePadReadBackend(pad, -1);
    }

    void fun_006de9e0(void) {
    }

    void fun_006de9f0(void) {
    }

    void fun_006dea00(void) {
    }

    void fun_006dea10(void) {
    }

    i32 fun_006dea20(void) {
        return 0;
    }

    void fun_006dea30(void) {
    }

    void fun_006dea40(void) {
    }

    i32 fun_006dea50(void) {
        return 0;
    }

    void PCAnimationEffectCheckpoint(void) {
    }

    void fun_006dea70(void) {
    }

    void fun_006dea80(void) {
    }

    u32 *fun_006dea90(u32 *end) {
        *(u16 *)dat_0297ad00 = (u16)((u32)((u8 *)end - (u8 *)dat_0297ad00) / 16 - 1);
        dat_0297ad00 = NULL;
        return end;
    }

    // One half of a 16-byte PS2 DMA tag: the transfer words, then the two VIF codes.
    struct DmaTagHalfPc { // size 0x8
        u32 word0;        // 0x0
        u32 word1;        // 0x4
    };

    struct DmaTagPc {           // size 0x10
        DmaTagHalfPc transfer;  // 0x0
        DmaTagHalfPc vif_codes; // 0x8
    };

    u32 *fun_006deac0(u32 *packet, u32 vif_code0, u32 vif_code1) {
        static DmaTagPc dmatag = {{0x60000000, 0}, {0, 0}};
        DmaTagPc *tag = (DmaTagPc *)packet;
        DmaTagHalfPc vif_codes = {vif_code0, vif_code1};
        dat_0297ad00 = packet;
        tag->transfer = dmatag.transfer;
        tag->vif_codes = vif_codes;
        dmatag.vif_codes = vif_codes;
        return packet + 4;
    }

    void fun_006deb00(void) {
    }

    i32 fun_006deb10(void) {
        return dat_02976ce8;
    }

    void fun_006deb20(void) {
    }

    i32 fun_006deb30(void) {
        return 0;
    }

    i32 dat_0297ad6c[2] = {0};
    volatile u32 nu_current_thread_id = 0;
    i32 dat_0297ad78[3] = {0};
    i32 dat_0297ad84 = 0;
    i32 dat_0297ad88[3] = {0};
    volatile i32 nuvideo_global_vbcnt = 0;

    void fun_006deb40(void) {
        dat_0297ad84 = 1;
    }

    void fun_006deb50(NUVEC *out, NUVEC *in) {
        out->x = in->z * dat_0297ad08.m20 + (in->x * dat_0297ad08.m00 + in->y * dat_0297ad08.m10) + dat_0297ad08.m30;
        out->y = in->z * dat_0297ad08.m21 + (in->x * dat_0297ad08.m01 + in->y * dat_0297ad08.m11) + dat_0297ad08.m31;
        out->z = in->z * dat_0297ad08.m22 + (in->x * dat_0297ad08.m02 + in->y * dat_0297ad08.m12) + dat_0297ad08.m32;
    }

    i32 fun_006debd0(void) {
        return 0;
    }

    i32 fun_006debe0(void) {
        return 0;
    }
}

extern "C" void fun_006debf0(void) {
}

extern "C" void fun_006dec00(void) {
}

i32 NuPs2ApplyDeadZone(i32 v, i32 deadrng) {
    i32 dx;

    v -= 128;
    if (v > deadrng) {
        dx = (v - deadrng) * 127 / (127 - deadrng);
    } else if (v < -deadrng) {
        dx = (v + deadrng) * 127 / (127 - deadrng);
    } else {
        dx = 0;
    }
    return dx;
}

extern "C" i32 fun_006dec50(void) {
    return 1;
}

extern "C" i32 fun_006dec60(void) {
    return 1;
}

extern "C" void fun_006dec70(void) {
}

extern "C" void fun_006dec80(void) {
}

extern "C" i32 fun_006dec90(void) {
    return 0;
}

extern "C" i32 fun_006deca0(void) {
    return 0;
}

extern "C" i32 fun_006decb0(void) {
    return 0;
}

extern "C" i32 fun_006decc0(void) {
    return 0;
}

extern "C" i32 fun_006decd0(void) {
    return 0;
}

extern "C" void fun_006dece0(void) {
}

extern "C" i32 fun_006decf0(i32 *value) {
    *value = 0;
    return 0;
}

extern "C" {
    i32 dat_0297ad98[2] = {0};
}
