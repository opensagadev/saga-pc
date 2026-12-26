#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/nu3d_includes.h"

#ifdef __cplusplus
struct PC_POST_DATA_PORT_ENTRY { // size 0x28
    void *data;                  // 0x00
    char name[32];               // 0x04
    i32 references;              // 0x24

    PC_POST_DATA_PORT_ENTRY();
    bool NameEquals(const char *other);
    void AssignPort(const char *other, void *value);
    void PortReleaseReference();
    i32 PortReferenceCount();
    void SetData(void *value);
    void *GetData();
};

struct PC_POST_DATA_PORT_MANAGER {        // size 0x2800
    PC_POST_DATA_PORT_ENTRY entries[256]; // 0x0000
    PC_POST_DATA_PORT_MANAGER();
    PC_POST_DATA_PORT_ENTRY *ReleaseEntry(i32 index);
    void SetEntryData(i32 index, void *data);
    void *GetEntryData(i32 index);
    ~PC_POST_DATA_PORT_MANAGER();
    i32 Register(const char *name, void *data);
};

template <class T> struct PC_POST_DATA_PORT { // size 0x8
    i32 index;                                // 0x0
    PC_POST_DATA_PORT_MANAGER *manager;       // 0x4

    PC_POST_DATA_PORT() {
        index = -1;
        manager = NULL;
    }

    ~PC_POST_DATA_PORT() {
        if (IsValid()) {
            PC_POST_DATA_PORT_ENTRY *entry = &manager->entries[index];
            --entry->references;
        }
    }

    bool IsValid() {
        return index >= 0;
    }

    void Set(T data) {
        manager->entries[index].data = data;
    }

    T Get() {
        return (T)manager->entries[index].data;
    }

    void Release() {
        PC_POST_DATA_PORT_ENTRY *entry = &manager->entries[index];
        --entry->references;
    }

    void Attach(const char *name, T data, PC_POST_DATA_PORT_MANAGER *owner) {
        if (IsValid()) {
            PC_POST_DATA_PORT_ENTRY *entry = &manager->entries[index];
            --entry->references;
        }
        manager = owner;
        index = owner->Register(name, data);
    }
};

extern "C" PC_POST_DATA_PORT<PC_FRAMEBUFFER *> PostPortOutFramebuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortColorBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortNormalBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortVelocityBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortDepthRTBuffer;
extern "C" PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *> PostPortDepthBuffer;
extern "C" POST_SHADER_PROGRAM *PostCopyTexLodProgram;
#endif
