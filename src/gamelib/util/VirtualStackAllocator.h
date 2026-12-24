#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
struct VirtualStackAllocator { // size 0x10
    u8 owns_memory;            // 0x0
    u8 *cursor;                // 0x4
    u8 *end;                   // 0x8
    u8 *base;                  // 0xc
    VirtualStackAllocator();
    VirtualStackAllocator(i32);
    VirtualStackAllocator(void *, u32);
    VirtualStackAllocator(VirtualStackAllocator &, u32);
    ~VirtualStackAllocator();
    void setExternalMemoryPool(void *, u32);
    void TakeFrom(VirtualStackAllocator &parent, u32 size);
    i32 GetUsed2() const;

    void *Alloc(u32 size) {
        u8 *memory = cursor;
        cursor += size;
        return memory;
    }

    void Reset() {
        cursor = base;
    }
};

inline void *operator new(u32 size, VirtualStackAllocator &allocator) {
    return allocator.Alloc(size);
}
#endif
