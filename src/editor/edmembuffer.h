#pragma once

/* The buffer the level editor's subsystems allocate from. */

#include "editor/edcommon.h"
#include <string.h>

#ifdef __cplusplus
#include <new>

/* Editor string: data[0] holds the pool block size, the text starts at
 * data + 1. */
struct EdString { // size 0x4
    char *data;   // 0x0

    EdString();

    void Set(const char *value);
    ~EdString();

    /* The pool size Set allocates: the length rounded up to 32. */
    i32 RoundedCapacity(i32 size) {
        return ((size - 1) / 32 + 1) * 32;
    }

    /* The text after the capacity byte. */
    char *GetText() const;
};

/* A bump allocator over a variptr range; blocks are 16-byte aligned and
 * cleared. */
struct MemoryBuffer { // size 0x10

    MemoryBuffer() {
        position = NULL;
        end = NULL;
    }

    MemoryBuffer(VARIPTR *begin, VARIPTR *finish) {
        position = begin;
        end = finish;
        used = 0;
        remaining = finish->addr - begin->addr;
    }

    VARIPTR *position; // 0x0
    VARIPTR *end;      // 0x4
    u32 used;          // 0x8
    u32 remaining;     // 0xc

    VARIPTR *GetPosition() {
        return position;
    }

    VARIPTR *GetEnd() {
        return end;
    }

    u32 GetRemaining() {
        return remaining;
    }

    void *Allocate(u32 size) {
        void *allocation = NULL;
        if (size < end->addr - position->addr) {
            position->addr = (position->addr + 15) & ~15;
            allocation = position->void_ptr;
            position->addr += size;
            memset(allocation, 0, size);
            used += size;
            remaining -= size;
        }
        return allocation;
    }

    void Set(VARIPTR *begin, VARIPTR *finish) {
        position = begin;
        end = finish;
        used = 0;
        remaining = end->addr - position->addr;
    }

    void *Allocate(u32 size, u32 alignment, i32 clear) {
        void *allocation = NULL;
        if (size < end->addr - position->addr) {
            position->addr = (position->addr + alignment - 1) & ~(alignment - 1);
            allocation = position->void_ptr;
            position->addr += size;
            if (clear) {
                memset(allocation, 0, size);
            }
            used += size;
            remaining -= size;
        }
        return allocation;
    }
};

template <class T> T *CreateObject(MemoryBuffer *buffer) {
    T *object = NULL;
    void *memory = buffer->Allocate(sizeof(T));
    if (memory != NULL) {
        object = new (memory) T();
    }
    return object;
}
#endif
