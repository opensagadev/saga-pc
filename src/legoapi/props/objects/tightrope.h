#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/items/base/apiobject.h"
#include "legoapi/world/world.h"
#include "nu2api/numath/nuvec.h"

struct TIGHTROPE_s;
struct addgizmotype_s;

#ifdef __cplusplus
extern "C" {
#endif
    struct TIGHTROPE_s *TightRope_InRange(GAMEOBJECT *, WORLDINFO *, NUVEC *);
    void TightRope_MoveCode(GAMEOBJECT *, i32);
    i32 TightRope_SnapTo(GAMEOBJECT *, NUVEC *);
    struct addgizmotype_s *TightRopes_RegisterGizmo(i32);
#ifdef __cplusplus
}
#endif
typedef struct TIGHTROPE_s TIGHTROPE_s;

struct TIGHTROPE_s { // size 0x48
    char name[16];   // 0x00

    union { // size 0x18

        struct {                  // size 0x18
            NUVEC start_position; // 0x10
            NUVEC end_position;   // 0x1c
        };

        struct {         // size 0x18
            NUVEC start; // 0x10
            NUVEC end;   // 0x1c
        };

        NUVEC positions[2];
    }; // 0x10

    union { // size 0x4

        struct {             // size 0x4
            u16 start_pitch; // 0x28
            u16 end_pitch;   // 0x2a
        };

        u16 pitch[2];
    }; // 0x28

    union { // size 0x4

        struct {           // size 0x4
            u16 start_yaw; // 0x2c
            u16 end_yaw;   // 0x2e
        };

        u16 yaw[2];
    }; // 0x2c

    union { // size 0x2

        struct {                   // size 0x2
            u8 start_post_variant; // 0x30
            u8 end_post_variant;   // 0x31
        };

        u8 post_variant[2];
    }; // 0x30

    i8 show_start_post; // 0x32
    u8 pad_33;          // 0x33
    NUVEC direction;    // 0x34

    union { // size 0x4
        f32 length;
        f32 horizontal_length;
    }; // 0x40

    union { // size 0x2
        u16 rotation;
        u16 y_rotation;
        u16 angle;
    }; // 0x44

    union { // size 0x1
        u8 visible;
        u8 enabled;
    }; // 0x46

    union { // size 0x1
        u8 active;
        u8 available;
    }; // 0x47
};
