#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/items/base/apiobject.h"
#include "gamelib/util/Refpack.h"

#ifdef __cplusplus
extern "C" {
#endif

    i32 SuperWeirdo(GAMEOBJECT *);
    void CloakMovement(GAMEOBJECT *);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern i32 MemoryManagerTraceFailures;

/* Apart from the class, because its place among the names a unit sees changes LoadAreaCharacters. */
inline memorymanager_s::memorymanager_s() : start_anchor(NULL), end_anchor(NULL), allocated_bytes(0), size(0) {
}
#endif
