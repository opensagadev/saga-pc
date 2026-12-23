#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/numath/nuvec.h"

typedef struct PUSHPROGRESS PUSHPROGRESS;

struct PUSHPROGRESS {           // size 0x24c
    u32 visible_mask[1];        // 0x000
    u32 state_mask[1];          // 0x004
    u32 position_mask[1];       // 0x008
    NUVEC positions[16];        // 0x00c
    NUVEC end_positions[2][16]; // 0x0cc
};

struct addgizmotype_s;

#ifdef __cplusplus
extern "C" {
#endif
    struct addgizmotype_s *Push_RegisterGizmo(i32 type_id);
#ifdef __cplusplus
}
#endif
