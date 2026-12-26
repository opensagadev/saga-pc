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

extern "C" f32 PCShaderShininessFactorStorage;

extern "C" {
    static ShaderManagerHLSL *PCShaderSlots = 0;
}

extern "C" void NuShaderManagerInit(VARIPTR *arena, VARIPTR arena_end) {
    VirtualStackAllocator allocator;
    allocator.setExternalMemoryPool(arena->void_ptr, arena_end.addr - arena->addr);
    void *memory = allocator.cursor;
    allocator.cursor += sizeof(ShaderManagerHLSL);
    PCShaderSlots = new (memory) ShaderManagerHLSL(allocator);
    arena->addr += allocator.GetUsed2();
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

extern "C" {
    f32 PCShaderShininessFactorStorage = 1.0f;
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void NuShaderManagerDestroy(void) {
    PCShaderSlots->DestroyShaders();
    PCShaderSlots = NULL;
}

extern "C" void NuShaderManagerLoadCompiledShaders(char *name, VARIPTR *cursor, VARIPTR end) {
    PCShaderSlots->LoadCompiledShaders(name, cursor, end);
}

void NuShaderManagerReleaseShader(NuShaderObject *shader) {
    PCShaderSlots->ReleaseShader(shader);
}

extern "C" void NuShaderManagerDestroyShaders(void) {
    PCShaderSlots->DestroyShaders();
}

extern "C" void NuShaderManagerSetCurrentShader(NuShaderObject *slot) {
    PCShaderSlots->SetCurrentShader(slot);
}

extern "C" NuShaderObject *PCShaderCurrentObject(void) {
    return PCShaderSlots->GetCurrentShader();
}

NuShaderObject *PCShaderRecordFromHandle(u32 handle) {
    return PCShaderSlots->GetShader(handle);
}

extern "C" void NuShaderManagerBindShader(NuShaderObject *shader) {
    PCShaderSlots->BindShader(shader);
}

extern "C" void NuShaderManagerSetShininessFactor(f32 shininess) {
    ShaderManagerTemplate<NuShaderObject>::SetShininessFactor(shininess);
}

extern "C" f32 NuShaderManagerGetShininessFactor(void) {
    return ShaderManagerTemplate<NuShaderObject>::GetShininessFactor();
}

extern "C" NuShaderObject *NuShaderManagerRetrieveShader(const NUSHADERMTLDESC *desc, const NUMTL *material) {
    return PCShaderSlots->Retrieve(desc, material, 0, 0, false);
}

extern "C" NuShaderObject *NuShaderManagerRetrieveShaderVariant(const NUSHADERMTLDESC *desc, const NUMTL *material, i32 variant) {
    return PCShaderSlots->Retrieve(desc, material, variant, 0, false);
}
