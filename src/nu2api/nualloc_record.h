#pragma once

#include "nu2api/nucore/common.h"

/* One tracked allocation; its storage follows it. */
struct nualloc_record_s {              // size 0x20
    struct nualloc_record_s *next;     // 0x00
    struct nualloc_record_s *previous; // 0x04
    i32 source_line;                   // 0x08
    u32 serial;                        // 0x0c
    u32 requested_size;                // 0x10
    u32 header_metadata[3];            // 0x14
};
