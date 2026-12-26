#pragma once

/* The .led file streams. */

#include "editor/edstream.h"
#include "nu2api/nufile/nufile.h"

#ifdef __cplusplus
/* Fixed-size stack of the open stream blocks. Like CSListLink, the
 * constructor tests this against NULL before clearing the count. The
 * Count/Push/Pop/Top helpers stay out of line; only
 * EdFileInputStream::BeginBlock goes through them, the other stream functions
 * use the fields directly. */
template <class T, i32 N> class EdStack {
  public:
    EdStack() {
        EdStack *stack = this;
        if (stack != NULL) {
            stack->count = 0;
        }
    }

    i32 Count() {
        return count;
    }

    void Push(T item) {
        if (count < N) {
            items[count++] = item;
        } else {
            EdTrace();
        }
    }

    T Pop() {
        if (count < 1) {
            EdTrace();
        }
        return items[--count];
    }

    T &Top() {
        return items[count - 1];
    }

    T items[N];
    i32 count;
};

/* Reads the .led block format back. Block names are kept in one pool;
 * BeginBlock reads a block header once and keeps it pending until a caller
 * asks for that block by name. */
class EdFileInputStream : public EdInputStream { // size 0x19c
  public:
    struct Block {       // size 0xc
        i32 position;    // 0x188
        i32 size;        // 0x18c
        i32 name_offset; // 0x190
    };

    EdFileInputStream(MemoryBuffer *buffer, MemoryBuffer *secondary) : EdInputStream(buffer, secondary) {
        file = 0;
        name_length = 0;
        pending = 0;
    }

    void Close() {
        file = 0;
    }

    virtual ~EdFileInputStream() {
    }

    virtual i32 Eat(i32 size, i32 count);
    virtual i32 SerialiseBuffer(void *data, i32 size, i32 count);
    virtual char const *BeginBlock(char const *name);
    virtual void EndBlock();
    void Open(NUFILE handle, i32 stream_version);

    EdStack<Block, 8> blocks; // 0x020
    char block_names[256];    // 0x084
    i32 name_length;          // 0x184
    Block pending_block;      // 0x188
    i32 pending;              // 0x194
    NUFILE file;              // 0x198
};

/* Writes the editor's block-structured .led format to an open NuFile; each
 * block starts with a size word that EndBlock patches once it is closed. */
class EdFileOutputStream : public EdOutputStream { // size 0x48
  public:
    EdFileOutputStream() {
        file = 0;
    }

    void Close() {
        file = 0;
    }

    virtual ~EdFileOutputStream() {
    }

    virtual i32 Eat(i32 size, i32 count);
    virtual i32 SerialiseBuffer(void *data, i32 size, i32 count);
    virtual char const *BeginBlock(char const *name);
    virtual void EndBlock();

    void Open(NUFILE handle, i32 stream_version);
    EdStack<i32, 8> block_positions; // 0x20
    NUFILE file;                     // 0x44
};
#endif
