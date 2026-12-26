#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nufmv/pc/Bink/dsplay_bink.h"
#include "nu2api/nuwin32/d3dCore.h"

typedef struct RADFMV_CONTEXT RADFMV_CONTEXT;
typedef struct RADFMV_IMAGE RADFMV_IMAGE;

struct RADFMV_CONTEXT {        // size 0x28
    GRAPHICS_FACTORY *factory; // 0x00
    PC_D3D9_DEVICE *device;    // 0x04
    HWND window;               // 0x08
    u32 alpha_format;          // 0x0c
    u32 opaque_format;         // 0x10
    u32 alpha_bytes;           // 0x14
    u32 opaque_bytes;          // 0x18
    u32 alpha_bink_format;     // 0x1c
    u32 opaque_bink_format;    // 0x20
    u32 permits_nonpow2;       // 0x24
};

struct RADFMV_IMAGE {               // size 0x50
    PC_D3D9_DEVICE *device;         // 0x00
    u32 format;                     // 0x04
    u32 bink_format;                // 0x08
    u32 alpha;                      // 0x0c
    u32 bytes_per_pixel;            // 0x10
    u32 width;                      // 0x14
    u32 height;                     // 0x18
    u32 lock_index;                 // 0x1c
    u32 single_texture;             // 0x20
    u32 pitch;                      // 0x24
    u32 texture_count;              // 0x28
    u32 full_columns;               // 0x2c
    u32 full_rows;                  // 0x30
    u32 remainder_width;            // 0x34
    u32 remainder_height;           // 0x38
    u32 source_remainder_width;     // 0x3c
    u32 source_remainder_height;    // 0x40
    u32 maximum_texture;            // 0x44
    PC_TEXTURE_RESOURCE **textures; // 0x48
    PC_TEXTURE_RESOURCE *texture;   // 0x4c
};

#ifdef __cplusplus
extern "C" {
#endif
    i32 RadFmvInitializeFormats(GRAPHICS_FACTORY *, u32, RADFMV_CONTEXT *);
    void RadFmvBeginScene(RADFMV_CONTEXT *);
    void RadFmvEndScene(RADFMV_CONTEXT *);
    void RadFmvResize(RADFMV_CONTEXT *, u32, u32);
    void RadFmvBlitImage(RADFMV_IMAGE *, f32, f32, f32, f32, f32);
    void RadFmvDrawLines(RADFMV_IMAGE *, f32, f32, f32, f32);
    i32 RadFmvLockImage(RADFMV_IMAGE *, void **, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, u32);
    void RadFmvUnlockImage(RADFMV_IMAGE *);
    RADFMV_IMAGE *RadFmvCreateImage(RADFMV_CONTEXT *, u32, u32, u32, u32);
    void RadFmvDestroyImage(RADFMV_IMAGE *);
#ifdef __cplusplus
}
#endif
