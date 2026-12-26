#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nuwin32/d3dCore.h"

#ifdef __cplusplus
struct PC_POST_DATA_PORT_ENTRY { // size 0x28
    void *data;                  // 0x00
    char name[32];               // 0x04
    i32 references;              // 0x24

    PC_POST_DATA_PORT_ENTRY();
    ~PC_POST_DATA_PORT_ENTRY();
    bool NameEquals(const char *other);
    void AssignPort(const char *other, void *value);
    void PortReleaseReference();
    i32 PortReferenceCount();
    void SetData(void *value);
    void *GetData();
};

struct PC_POST_DATA_PORT_MANAGER {        // size 0x2800
    PC_POST_DATA_PORT_ENTRY entries[256]; // 0x0000
    PC_POST_DATA_PORT_ENTRY *ReleaseEntry(i32 index);
    void SetEntryData(i32 index, void *data);
    void *GetEntryData(i32 index);
    i32 Register(const char *name, void *data);
};

inline PC_POST_DATA_PORT_ENTRY::PC_POST_DATA_PORT_ENTRY() {
    references = 0;
}

inline PC_POST_DATA_PORT_ENTRY::~PC_POST_DATA_PORT_ENTRY() {
}

inline bool PC_POST_DATA_PORT_ENTRY::NameEquals(const char *other) {
    return NuStrCmp(name, other) == 0;
}

inline void PC_POST_DATA_PORT_ENTRY::AssignPort(const char *other, void *value) {
    PCByteCopy(name, other, NuStrLen(other) + 1);
    data = value;
    ++references;
}

inline void PC_POST_DATA_PORT_ENTRY::PortReleaseReference() {
    --references;
}

inline i32 PC_POST_DATA_PORT_ENTRY::PortReferenceCount() {
    return references;
}

inline void PC_POST_DATA_PORT_ENTRY::SetData(void *value) {
    data = value;
}

inline void *PC_POST_DATA_PORT_ENTRY::GetData() {
    return data;
}

inline PC_POST_DATA_PORT_ENTRY *PC_POST_DATA_PORT_MANAGER::ReleaseEntry(i32 index) {
    PC_POST_DATA_PORT_ENTRY *entry = &entries[index];
    entry->PortReleaseReference();
    return entry;
}

inline void PC_POST_DATA_PORT_MANAGER::SetEntryData(i32 index, void *data) {
    entries[index].SetData(data);
}

inline void *PC_POST_DATA_PORT_MANAGER::GetEntryData(i32 index) {
    return entries[index].GetData();
}

static inline i32 PostSamplerStateEqual(const i32 *state, const u32 *tuple) {
    u32 flags = state[0];
    u32 extra = state[1];
    return flags == tuple[0] && extra == tuple[1];
}

inline GRAPHICS_RENDER_TEXTURE *PC_DEVICE_BACKEND::GetTargetTexture(u16 index) {
    return textures[index];
}

inline PC_POST_BUFFER_PROXY::PC_POST_BUFFER_PROXY() {
    texture = NULL;
    kind = 0;
    enabled = true;
    resolved = true;
}

inline void PC_POST_BUFFER_PROXY::SetProxy(GRAPHICS_RENDER_TEXTURE *texture, i32 kind, u8 enabled, u8 resolved) {
    this->texture = texture;
    this->kind = kind;
    this->enabled = enabled;
    this->resolved = resolved;
}

inline u8 PC_POST_BUFFER_PROXY::IsResolved() {
    return resolved;
}

inline void PC_POST_BUFFER_PROXY::Resolve() {
    PCGraphicsFramebufferBarrier(kind, enabled);
    resolved = 1;
}

inline GRAPHICS_RENDER_TEXTURE *PC_POST_BUFFER_PROXY::GetBufferTexture() {
    return texture;
}

template <class T> struct PC_POST_DATA_PORT { // size 0x8
    i32 index;                                // 0x0
    PC_POST_DATA_PORT_MANAGER *manager;       // 0x4

    PC_POST_DATA_PORT() {
        index = -1;
        manager = NULL;
    }

    ~PC_POST_DATA_PORT();

    bool IsValid();

    void Set(T data) {
        manager->SetEntryData(index, data);
    }

    T Get() {
        return (T)manager->GetEntryData(index);
    }

    void Release() {
        manager->ReleaseEntry(index);
    }

    void Attach(const char *name, T data, PC_POST_DATA_PORT_MANAGER *owner);
};

template <class T> PC_POST_DATA_PORT<T>::~PC_POST_DATA_PORT() {
    if (IsValid()) {
        manager->ReleaseEntry(index);
    }
}

template <class T> bool PC_POST_DATA_PORT<T>::IsValid() {
    return index >= 0;
}

template <class T> void PC_POST_DATA_PORT<T>::Attach(const char *name, T data, PC_POST_DATA_PORT_MANAGER *owner) {
    if (IsValid()) {
        manager->ReleaseEntry(index);
    }
    manager = owner;
    index = owner->Register(name, data);
}

extern "C" PC_POST_DATA_PORT<PC_FRAMEBUFFER *> PostPortOutFramebuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortColorBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortNormalBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortVelocityBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortDepthRTBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortDepthBuffer;
extern "C" POST_SHADER_PROGRAM *PostCopyTexLodProgram;
#endif
