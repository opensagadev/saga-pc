#include "gameapi/edtools/edui.h"
#include "nu2api/huffdecode.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nualloc.h"
#include "nu2api/nucore/numem.h"
#include <stdlib.h>
#include <string.h>

static void *NuAllocPeakEnd1 = 0;
NUALLOC_POOL *NuAllocPool = 0;
static u32 NuAllocRecordSerial = 0;
NUALLOC_ARENA *NuAllocArena = 0;
void *NuAllocManager = 0;
void *NuAllocPeakEnd0 = 0;

struct nualloc_record_s {              // size 0x20
    struct nualloc_record_s *next;     // 0x00
    struct nualloc_record_s *previous; // 0x04
    i32 source_line;                   // 0x08
    u32 serial;                        // 0x0c
    u32 requested_size;                // 0x10
    u32 header_metadata[3];            // 0x14
};

typedef struct nualloc_tail_s { // size 0xc
    u32 metadata[3];            // 0x0
} NUALLOC_TAIL;

struct nualloc_arena_s { // size 0x8
    u32 *cursor;         // 0x0
    u32 end;             // 0x4
};

struct nualloc_pool_s { // size 0x10
    u32 capacity;       // 0x0
    u32 remaining;      // 0x4
    u32 cursor;         // 0x8
    u32 unknown_0c;     // 0xc
};

/* Allocator state. */
extern NUALLOC_RECORD *NuAllocRecordHead;

/* The PC copies these three dwords before the returned storage and after it. */
extern u32 NuAllocHeaderMetadata[3];

/* Diagnostic hooks compiled out to a bare return; defined in nudebug.c. */

/* PC manager prefix and block header touched by the allocator. */

static NUALLOC_ARENA NuAllocArenaStorage;
NUALLOC_RECORD *NuAllocRecordHead = 0;
u32 NuAllocTrackedBytes = 0;

void NuAllocSetManager(void *manager) {
    NuAllocManager = manager;
}

/* Installs a bump pool and returns the previous one. */
NUALLOC_POOL *NuAllocSetPool(NUALLOC_POOL *pool) {
    NUALLOC_POOL *previous = NuAllocPool;
    NuAllocPool = pool;
    return previous;
}

/* Resets a pool so its storage starts right after the header. */
void NuAllocPoolReset(NUALLOC_POOL *pool) {
    if (pool != NULL) {
        pool->cursor = (u32)(pool + 1);
        pool->remaining = pool->capacity;
    }
}

/* Routes allocations through a caller-owned cursor until it is cleared with NULL. */
void NuAllocSetArena(u32 *cursor, u32 *end) {
    if (cursor != NULL) {
        NuAllocArenaStorage.cursor = cursor;
        NuAllocArena = &NuAllocArenaStorage;
        if (end != NULL) {
            NuAllocArenaStorage.end = *end;
        }
    } else {
        NuAllocArena = NULL;
    }
}

void *NuAllocGetPeakEnd(void) {
    return NuAllocPeakEnd1;
}

/* Allocates zeroed storage without a tracking record. */
void *NuAllocUntracked(u32 size) {
    void *user_data;
    void *allocation_end;
    NUALLOC_ARENA *arena;
    NUALLOC_POOL *pool;

    arena = NuAllocArena;
    if (arena != NULL) {
        *arena->cursor = (*arena->cursor + 15) & 0xfffffff0U;
        if (arena->end - *arena->cursor >= size) {
            user_data = (void *)*arena->cursor;
            *arena->cursor += size;
            return user_data;
        }
        return NULL;
    }
    pool = NuAllocPool;
    if (pool != NULL) {
        u32 aligned_size = (size + 15) & 0xfffffff0U;
        if ((i32)aligned_size < (i32)pool->remaining) {
            user_data = (void *)pool->cursor;
            pool->cursor += aligned_size;
            pool->remaining -= aligned_size;
            return user_data;
        }
        return NULL;
    }
    NuAllocTrackedBytes += size;
    if (NuAllocManager != NULL) {
        user_data = NuAllocManagerAllocateAligned(NuAllocManager, size, 4);
    } else {
        user_data = malloc(size);
    }
    memset(user_data, 0, size);
    allocation_end = (u8 *)user_data + size;
    if ((i32)allocation_end > (i32)NuAllocPeakEnd0) {
        NuAllocPeakEnd0 = allocation_end;
    }
    if ((i32)allocation_end > (i32)NuAllocPeakEnd1) {
        NuAllocPeakEnd1 = allocation_end;
    }
    return user_data;
}

void NuFreeUntracked(void *memory) {
    if (NuAllocManager != NULL) {
        NuAllocManagerFree(NuAllocManager, memory);
        return;
    }
    free(memory);
}

u32 NuAllocHeaderMetadata[3] = {0x424d454d, 0x45484b4c, 0x52454441};
u32 NuAllocTailMetadata[3] = {0x424d454d, 0x41544b4c, 0x31304c49};

void *NuAlloc(i32 size, const char *file, i32 line) {
    NUALLOC_ARENA *arena;
    NUALLOC_POOL *pool;
    NUALLOC_RECORD *record;
    NUALLOC_RECORD *old_head;
    NUALLOC_TAIL *tail;
    NUALLOC_MANAGER_PREFIX *manager;
    void *user_data;
    void *allocation_end;
    u32 allocation_size;
    u32 i;
    u32 serial;
    char *filename_copy;
    const char *filename_read;
    char byte;

    if (size <= 0) {
        NuAllocBadPointer();
    }
    arena = NuAllocArena;
    if (arena != NULL) {
        *arena->cursor = (*arena->cursor + 15) & 0xfffffff0U;
        if (arena->end - *arena->cursor >= (u32)size) {
            user_data = (void *)*arena->cursor;
            *arena->cursor += (u32)size;
            return user_data;
        }
        NuAllocBadPointer();
        return NULL;
    }
    pool = NuAllocPool;
    if (pool != NULL) {
        u32 aligned_size = ((u32)size + 15) & 0xfffffff0U;
        if ((i32)aligned_size < (i32)pool->remaining) {
            user_data = (void *)pool->cursor;
            pool->cursor += aligned_size;
            pool->remaining -= aligned_size;
            return user_data;
        }
        return NULL;
    }
    manager = NuAllocManager;
    allocation_size = strlen(file) + (u32)size + 0x2d;
    if (manager != NULL) {
        record = NuAllocManagerAllocateAligned(manager, allocation_size, 4);
    } else {
        record = malloc(allocation_size);
        if (record != NULL) {
            allocation_size = strlen(file) + (u32)size + 0x2d;
            memset(record, 0, allocation_size);
        }
    }
    user_data = record;
    if (record == NULL) {
        NuAllocReport((const void *)(u32)size, file, line);
        NuAllocBadPointer();
    } else {
        allocation_size = strlen(file) + (u32)size + 0x2d;
        memset(record, 0, allocation_size);
        NuAllocTrackedBytes += (u32)size;
        record->requested_size = (u32)size;
        for (i = 0; i < sizeof(record->header_metadata) / sizeof(record->header_metadata[0]); ++i) {
            record->header_metadata[i] = NuAllocHeaderMetadata[i];
        }
        tail = (NUALLOC_TAIL *)((u8 *)(record + 1) + size);
        for (i = 0; i < sizeof(tail->metadata) / sizeof(tail->metadata[0]); ++i) {
            tail->metadata[i] = NuAllocTailMetadata[i];
        }
        filename_copy = (char *)(tail + 1);
        filename_read = file;
        do {
            byte = *filename_read++;
            *filename_copy++ = byte;
        } while (byte != 0);
        serial = NuAllocRecordSerial;
        record->serial = serial;
        NuAllocRecordSerial = serial + 1;
        old_head = NuAllocRecordHead;
        record->source_line = line;
        record->next = old_head;
        if (record->next != NULL) {
            record->next->previous = record;
        }
        record->previous = NULL;
        NuAllocRecordHead = record;
        user_data = record + 1;
    }
    allocation_end = (u8 *)user_data + size;
    if ((i32)allocation_end > (i32)NuAllocPeakEnd0) {
        NuAllocPeakEnd0 = allocation_end;
    }
    if ((i32)allocation_end > (i32)NuAllocPeakEnd1) {
        NuAllocPeakEnd1 = allocation_end;
    }
    return user_data;
}

void NuFree(void *user_data, const char *file, i32 line) {
    NUALLOC_RECORD *record;
    NUALLOC_TAIL *tail;

    if (NuAllocArena != NULL) {
        NuAllocBadPointer();
    }

    if (user_data == NULL) {
        NuAllocReport(file, line);
        return;
    }

    record = (NUALLOC_RECORD *)user_data - 1;
    tail = (NUALLOC_TAIL *)((char *)user_data + record->requested_size);
    if (memcmp(tail, NuAllocTailMetadata, sizeof(*tail)) != 0) {
        NuAllocReport(file, line, tail);
    }
    if (memcmp(record->header_metadata, NuAllocHeaderMetadata, sizeof(record->header_metadata)) != 0) {
        NuAllocReport(file, line, record->header_metadata);
    }

    if (record->next != NULL) {
        record->next->previous = record->previous;
    } else if (record->previous == NULL) {
        NuAllocReport(file, line);
    }

    if (record->previous != NULL) {
        record->previous->next = record->next;
    } else {
        NuAllocRecordHead = record->next;
    }

    NuAllocTrackedBytes -= record->requested_size;
    record->next = NULL;
    record->previous = NULL;

    if (NuAllocManager != NULL) {
        NuAllocManagerFree(NuAllocManager, record);
        return;
    }

    free(record);
}

/* Resizes a tracked allocation in place through the CRT, re-linking its record at the list head. */
void *NuReAlloc(void *user_data, u32 size, const char *file, i32 line) {
    NUALLOC_RECORD *record;
    NUALLOC_RECORD *old_head;
    NUALLOC_TAIL *tail;
    NUALLOC_ARENA *arena;
    NUALLOC_POOL *pool;
    void *allocation_end;
    u32 i;
    char *filename_copy;
    const char *filename_read;
    char byte;

    arena = NuAllocArena;
    if (arena != NULL) {
        NuAllocBadPointer();
        *arena->cursor = (*arena->cursor + 15) & 0xfffffff0U;
        if (arena->end - *arena->cursor >= size) {
            user_data = (void *)*arena->cursor;
            *arena->cursor += size;
            return user_data;
        }
        return NULL;
    }
    pool = NuAllocPool;
    if (pool != NULL) {
        u32 aligned_size = (size + 15) & 0xfffffff0U;
        if ((i32)aligned_size < (i32)pool->remaining) {
            user_data = (void *)pool->cursor;
            pool->cursor += aligned_size;
            pool->remaining -= aligned_size;
            return user_data;
        }
        return NULL;
    }

    record = (NUALLOC_RECORD *)user_data - 1;
    if (record->next != NULL) {
        record->next->previous = record->previous;
    }
    if (record->previous != NULL) {
        record->previous->next = record->next;
        old_head = NuAllocRecordHead;
    } else {
        old_head = record->next;
        NuAllocRecordHead = old_head;
    }

    record = realloc(record, strlen(file) + size + 0x2d);
    if (record == NULL) {
        NuAllocReport((const void *)size, file, line);
        user_data = NULL;
    } else {
        NuAllocTrackedBytes += size - record->requested_size;
        record->requested_size = size;
        tail = (NUALLOC_TAIL *)((u8 *)(record + 1) + size);
        for (i = 0; i < sizeof(tail->metadata) / sizeof(tail->metadata[0]); ++i) {
            tail->metadata[i] = NuAllocTailMetadata[i];
        }
        filename_copy = (char *)(tail + 1);
        filename_read = file;
        do {
            byte = *filename_read++;
            *filename_copy++ = byte;
        } while (byte != 0);
        record->source_line = line;
        record->next = old_head;
        if (old_head != NULL) {
            old_head->previous = record;
        }
        record->previous = NULL;
        NuAllocRecordHead = record;
        user_data = record + 1;
    }
    allocation_end = (u8 *)user_data + size;
    if ((i32)allocation_end > (i32)NuAllocPeakEnd0) {
        NuAllocPeakEnd0 = allocation_end;
    }
    if ((i32)allocation_end > (i32)NuAllocPeakEnd1) {
        NuAllocPeakEnd1 = allocation_end;
    }
    return user_data;
}

/* Walks every tracked allocation and returns the first guard block that no longer matches. */
void *NuAllocCheckRecords(void) {
    NUALLOC_RECORD *record;
    NUALLOC_TAIL *tail;
    char *file;

    record = NuAllocRecordHead;
    while (record != NULL) {
        tail = (NUALLOC_TAIL *)((char *)(record + 1) + record->requested_size);
        file = (char *)(tail + 1);
        if (memcmp(record->header_metadata, NuAllocHeaderMetadata, sizeof(record->header_metadata)) != 0) {
            NuAllocReport(record, file, record->source_line);
            return record;
        }
        if (memcmp(tail, NuAllocTailMetadata, sizeof(*tail)) != 0) {
            NuAllocReport(tail, file, record->source_line);
            return tail;
        }
        record = record->next;
    }
    return NULL;
}

/* Lists every tracked allocation of at least min_size bytes, then the running total. */
void NuAllocDumpRecords(i32 min_size) {
    NUALLOC_RECORD *record = NuAllocRecordHead;

    while (record != NULL) {
        if ((i32)record->requested_size >= min_size) {
            NuAllocReport((char *)(record + 1) + record->requested_size + sizeof(NUALLOC_TAIL), record->source_line, record->serial,
                          record->requested_size);
        }
        record = record->next;
        if (record == (NUALLOC_RECORD *)0xfefefefe) {
            NuAllocBadPointer();
        }
        if (record == NULL) {
            break;
        }
        if (record->next == (NUALLOC_RECORD *)0xfefefefe) {
            NuAllocBadPointer();
        }
    }
    NuAllocReport((const void *)NuAllocTrackedBytes);
}

/* Releases every tracked record straight to the CRT. */
void NuAllocFreeRecords(void) {
    NUALLOC_RECORD *record = NuAllocRecordHead;
    NUALLOC_RECORD *next;

    while (record != NULL) {
        next = record->next;
        free(record);
        record = next;
    }
}

/* The allocator's two reports; the bad pointer report is called without its format. Their prints are compiled out
 * of the shipped build; what is left stores through a pointer to its own local, which emits nothing but keeps every
 * call. */
void NuAllocBadPointer(const char *format) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

void NuAllocReport(const void *message, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}
