#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nuwin32/d3dCore.h"

struct PC_TEXTURE_RESOURCE;

typedef struct PC_VERTEX_DECL_ENTRY { // size 0x8
    u32 key;                          // 0x0
    PC_TEXTURE_RESOURCE *resource;    // 0x4
#ifdef __cplusplus
    PC_VERTEX_DECL_ENTRY();
    PC_VERTEX_DECL_ENTRY(const u32 &new_key, PC_TEXTURE_RESOURCE *const &new_resource);
    bool operator<(const PC_VERTEX_DECL_ENTRY &other) const;
    bool operator>(const PC_VERTEX_DECL_ENTRY &other) const;
#endif
} PC_VERTEX_DECL_ENTRY;

#ifdef __cplusplus
extern "C" {
#endif
    extern i32 PCVertexDeclarationCountPC;
    extern PC_VERTEX_DECL_ENTRY PCVertexDeclarationCachePC[256];
#ifdef __cplusplus
}
#endif
