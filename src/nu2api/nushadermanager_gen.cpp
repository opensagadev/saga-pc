#include <new>
#include <string.h>
#include "nu2api/nuwin32/pcapi.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/nu3d/shaderSemantics.h"
#include "nu2api/nu3d/nushader.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "gamelib/util/gamelib_util_types.h"
#include "gamelib/util/CRC16.h"
/* Shader manager front end: the slot table template, Retrieve and the
 * NuShaderManager C entry points. The material filter view and
 * ShaderManagerHLSL live in other units, so calls into them stay real calls
 * here. */
#include "nu2api/PCInput.h"
#include "nu2api/ShaderManagerHLSL.h"
#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/nushader_plain.h"
#include "nu2api/nu3d/nushadermanager_gen.h"
#include "nu2api/nu3d/nushaderobject.h"
#include "nu2api/nuwin32/d3dCalls.h"
#include "nu2api/nu3d/nushaderobject_access.h"
#include "nu2api/nucore/nuvuvec.h"

template <> bool ShaderManagerTemplate<NuShaderObject>::CreateShader(const PC_SHADER_MATERIAL_FILTER *, bool, NuShaderObject *, i32);
template <> void ShaderManagerTemplate<NuShaderObject>::AdaptDescriptor(const NUSHADERMTLDESC *, const NUMTL *);
template <> NuShaderObject *ShaderManagerTemplate<NuShaderObject>::Retrieve(const NUSHADERMTLDESC *, const NUMTL *, i32, i32, bool);

extern "C" f32 PCShaderShininessFactorStorage;

extern "C" {
    static ShaderManagerHLSL *PCShaderSlots = 0;
}

extern "C" i32 NuShaderManagerGenGetHardwareVertexProcessing(void) {
    return PCDeviceHardwareVertexProcessingPC;
}

inline void NuShaderObject::BindShaders() {
    NuShaderObjectBindShaders(this);
}

inline void NuShaderObject::DecRefCount() {
    NuShaderObjectDecRefCount(this);
}

extern "C" void NuShaderManagerInit(VARIPTR *arena, VARIPTR arena_end) {
    VirtualStackAllocator allocator;
    allocator.setExternalMemoryPool(arena->void_ptr, arena_end.addr - arena->addr);
    void *memory = allocator.cursor;
    allocator.cursor += sizeof(ShaderManagerHLSL);
    PCShaderSlots = new (memory) ShaderManagerHLSL(allocator);
    arena->addr += allocator.cursor - allocator.base;
}

extern "C" void NuShaderManagerBuildPrecompiledShader(PC_SHADER_LAYER_WORD layers, const char *vertex_text, i32 vertex_length,
                                                      const char *pixel_text, i32 pixel_length) {
    PCShaderSlots->BuildPrecompiledShader(layers, vertex_text, vertex_length, pixel_text, pixel_length);
}

extern "C" void NuShaderManagerSetfv(i32 semantic, const f32 *values) {
    PCShaderSlots->SetUniformValues(semantic, values);
}

extern "C" void NuShaderManagerSetElementfv(i32 semantic, i32 element, const f32 *values) {
    PCShaderSlots->setElementfv(semantic, element, values);
}

extern "C" void NuShaderManagerSetElementsfv(i32 semantic, i32 first_element, i32 count, const f32 *values) {
    PCShaderSlots->setElementsfv(semantic, first_element, count, values);
}

extern "C" void NuShaderManagerSetElementsfv_transpose(i32 semantic, i32 first_element, i32 count, const f32 *values) {
    PCShaderSlots->setElementsfv_transpose(semantic, first_element, count, values);
}

extern "C" void *NuShaderManagerGetInstance(void) {
    return PCShaderSlots;
}

extern "C" {
    char g_shaderSaveFolder[256] = "shaders";
}

extern "C" void NuShaderManagerSetShaderSaveFolder(const char *folder) {
    strcpy(g_shaderSaveFolder, folder);
}

extern "C" NuShaderObject *NuShaderManagerRetrieveShader(const NUSHADERMTLDESC *desc, const NUMTL *material) {
    return PCShaderSlots->Retrieve(desc, material, 0, 0, false);
}

extern "C" NuShaderObject *NuShaderManagerRetrieveShaderVariant(const NUSHADERMTLDESC *desc, const NUMTL *material, i32 variant) {
    return PCShaderSlots->Retrieve(desc, material, variant, 0, false);
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

template <> void ShaderManagerTemplate<NuShaderObject>::LoadCompiledShaders(char *, VARIPTR *, VARIPTR) {
}

template <> void ShaderManagerTemplate<NuShaderObject>::ReleaseShader(NuShaderObject *slot) {
    slot->DecRefCount();
}

template <> void ShaderManagerTemplate<NuShaderObject>::DestroyShaders() {
    NuShaderObject *slot = slots;
    for (i32 i = 0; i < 400; ++i, ++slot) {
        if (slot->HasMarker()) {
            slot->ShaderUnInit();
        }
    }
}

template <> void ShaderManagerTemplate<NuShaderObject>::SetCurrentShader(NuShaderObject *slot) {
    bound_slot = slot;
}

template <> NuShaderObject *ShaderManagerTemplate<NuShaderObject>::GetCurrentShader() {
    return bound_slot;
}

/* Lets index 400 through, one past the last slot. */
template <> NuShaderObject *ShaderManagerTemplate<NuShaderObject>::GetShader(u32 index) {
    if (index <= 400) {
        return &slots[index];
    }
    return NULL;
}

template <> void ShaderManagerTemplate<NuShaderObject>::BindShader(NuShaderObject *slot) {
    if (bound_slot == slot) {
        return;
    }
    bound_slot = slot;
    if (slot != NULL) {
        slot->BindShaders();
    }
}

extern "C" {
    f32 PCShaderShininessFactorStorage = 1.0f;
}

template <> void ShaderManagerTemplate<NuShaderObject>::SetShininessFactor(f32 shininess) {
    PCShaderShininessFactorStorage = shininess;
}

template <> f32 ShaderManagerTemplate<NuShaderObject>::GetShininessFactor() {
    return PCShaderShininessFactorStorage;
}

template <> NuShaderObject *ShaderManagerTemplate<NuShaderObject>::FindShader(const u32 *key) {
    for (i32 i = 0; i < 400; ++i) {
        if (*key == *slots[i].GetKeyAddress()) {
            return &slots[i];
        }
    }
    return NULL;
}

extern "C" void NuShaderManagerDestroy(void) {
    PCShaderSlots->DestroyShaders();
    PCShaderSlots = NULL;
}

extern "C" void NuShaderManagerLoadCompiledShaders(char *name, VARIPTR *cursor, VARIPTR end) {
    PCShaderSlots->LoadCompiledShaders(name, cursor, end);
}

void NuShaderManagerReleaseShader(NuShaderObject *shader) {
    shader->DecRefCount();
}

extern "C" void NuShaderManagerDestroyShaders(void) {
    PCShaderSlots->DestroyShaders();
}

extern "C" void NuShaderManagerSetCurrentShader(NuShaderObject *slot) {
    PCShaderSlots->SetCurrentShader(slot);
}

extern "C" NuShaderObject *PCShaderCurrentObject(void) {
    return PCShaderSlots->bound_slot;
}

NuShaderObject *PCShaderRecordFromHandle(u32 handle) {
    // MATCH-EXCEPTION: Retail accepts handle 400, one past the shader-slot array.
    if (handle <= sizeof(PCShaderSlots->slots) / sizeof(PCShaderSlots->slots[0])) {
        return &PCShaderSlots->slots[handle];
    }
    return NULL;
}

extern "C" void NuShaderManagerBindShader(NuShaderObject *shader) {
    ShaderManagerTemplate<NuShaderObject> *manager = PCShaderSlots;
    if (manager->bound_slot != shader) {
        manager->bound_slot = shader;
        if (shader != NULL) {
            shader->BindShaders();
        }
    }
}

extern "C" void NuShaderManagerSetShininessFactor(f32 shininess) {
    ShaderManagerTemplate<NuShaderObject>::SetShininessFactor(shininess);
}

extern "C" f32 NuShaderManagerGetShininessFactor(void) {
    return PCShaderShininessFactorStorage;
}

template <>
NuShaderObject *ShaderManagerTemplate<NuShaderObject>::Retrieve(const NUSHADERMTLDESC *desc, const NUMTL *material, i32 variant, i32 flags,
                                                                bool pixel_stage) {
    PC_SHADER_MATERIAL_FILTER filter;
    u32 key;
    NuShaderObject *shader;
    i32 index;
    AdaptDescriptor(desc, material);
    filter.Initialize(desc, material, variant, flags);
    key = 0;
    NuShaderObjectKeyGenerate3(&key, &filter, pixel_stage != 0);
    for (i32 i = 0; i < 400; ++i) {
        if (key == *slots[i].GetKeyAddress()) {
            shader = &slots[i];
            if (shader != NULL) {
                shader->IncRefCount();
                return shader;
            }
            break;
        }
    }
    shader = AllocateSlot(&index);
    if (CreateShader(&filter, pixel_stage, shader, index)) {
        shader->IncRefCount();
        return shader;
    }
    return NULL;
}
