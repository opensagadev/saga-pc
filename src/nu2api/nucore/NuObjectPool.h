#pragma once

#include "nu2api/nucore/common.h"

#include <string.h>

#ifdef __cplusplus
/* A fixed number of objects in 16-byte aligned slots, with one bit per slot that is in use. The search for a free slot
 * starts behind the last one handed out. */
template <class T, i32 COUNT> class NuObjectPool {
  public:
    struct Slot {
        u8 storage[(sizeof(T) + 15) & ~15];
    };

    NuObjectPool() {
        memset(occupied, 0, sizeof(occupied));
        next = 0;
    }

    i32 GetSize() {
        return COUNT;
    }

    T *Get(i32 index) {
        return reinterpret_cast<T *>(&slots[index]);
    }

    bool Contains(T *object) {
        i32 index = reinterpret_cast<Slot *>(object) - slots;
        return index >= 0 && index < COUNT;
    }

    void SetOccupied(i32 index, bool used) {
        i32 bit = index & 7;
        if (used) {
            occupied[index >> 3] |= 1 << bit;
        } else {
            occupied[index >> 3] &= ~(1 << bit);
        }
    }

    i32 IsOccupied(i32 index) {
        return (occupied[index >> 3] >> (index & 7)) & 1;
    }

    void Free(T *object) {
        i32 index = reinterpret_cast<Slot *>(object) - slots;
        SetOccupied(index, false);
        next = index;
    }

    T *Allocate() {
        i32 i;
        for (i = next; i < COUNT; ++i) {
            if (!IsOccupied(i)) {
                SetOccupied(i, true);
                next = (i + 1) % COUNT;
                return reinterpret_cast<T *>(&slots[i]);
            }
        }
        for (i = 0; i < next; ++i) {
            if (!IsOccupied(i)) {
                SetOccupied(i, true);
                next = (i + 1) % COUNT;
                return reinterpret_cast<T *>(&slots[i]);
            }
        }
        return NULL;
    }

    Slot slots[COUNT];
    i8 occupied[(COUNT + 7) / 8];
    i32 next;
};

template <class T, i32 COUNT> void *operator new(size_t, NuObjectPool<T, COUNT> &pool) {
    return pool.Allocate();
}
#endif
