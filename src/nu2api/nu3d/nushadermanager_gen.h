#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/nushaderobject.h"

#ifdef __cplusplus
class ShaderManagerHLSL;
extern "C" {
    extern ShaderManagerHLSL *PCShaderSlots;
#endif
    NuShaderObject *PCShaderRecordFromHandle(u32);
    NuShaderObject *PCShaderCurrentObject(void);
    extern f32 PCShaderShininessFactorStorage;
    f32 NuShaderManagerGetShininessFactor(void);
#ifdef __cplusplus
}
#endif
