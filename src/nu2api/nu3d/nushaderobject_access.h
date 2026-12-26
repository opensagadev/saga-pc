#pragma once

#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "nu2api/nu3d/nushader.h"
#include "nu2api/nuwin32/d3dCalls.h"

#ifdef __cplusplus

/* The accessors of a shader object in its three layers: the shared base, the HLSL back end and the public
 * functions that the class members call. Every unit keeps its own copies. */

static bool NuShaderObjectBaseHasMarker(const NuShaderObject *shader) {
    return shader->marker >= 0;
}

static void NuShaderObjectBaseIncRefCount(NuShaderObject *shader) {
    shader->ref_count++;
}

static void NuShaderObjectBaseDecRefCount(NuShaderObject *shader) {
    shader->ref_count--;
}

static i32 NuShaderObjectBaseGetRefCount(const NuShaderObject *shader) {
    return shader->ref_count;
}

static i32 NuShaderObjectBaseGetMarker(const NuShaderObject *shader) {
    return shader->marker;
}

static u32 *NuShaderObjectBaseGetKeyAddress(NuShaderObject *shader) {
    return &shader->key;
}

static bool PCShaderObjectHasMarkerHLSLPc(const NuShaderObject *shader) {
    return NuShaderObjectBaseHasMarker(shader);
}

static i32 PCShaderObjectGetMarkerHLSLPc(const NuShaderObject *shader) {
    return NuShaderObjectBaseGetMarker(shader);
}

/* Empty on PC, like the layers above them: nothing is needed to begin with a shader or to leave it. */
static void PCShaderObjectBeginHLSLPc(NuShaderObject *shader) {
}

static void PCShaderObjectEndHLSLPc(NuShaderObject *shader) {
}

static void PCShaderObjectIncRefCountHLSLPc(NuShaderObject *shader) {
    NuShaderObjectBaseIncRefCount(shader);
}

static void PCShaderObjectDecRefCountHLSLPc(NuShaderObject *shader) {
    NuShaderObjectBaseDecRefCount(shader);
}

static i32 PCShaderObjectGetRefCountHLSLPc(const NuShaderObject *shader) {
    return NuShaderObjectBaseGetRefCount(shader);
}

static u32 *PCShaderObjectGetKeyAddressHLSLPc(NuShaderObject *shader) {
    return NuShaderObjectBaseGetKeyAddress(shader);
}

static bool NuShaderObjectHasMarker(const NuShaderObject *shader) {
    return PCShaderObjectHasMarkerHLSLPc(shader);
}

static void NuShaderObjectBindShaders(NuShaderObject *shader) {
    PCShaderObjectBeginHLSLPc(shader);
    PCDeviceSetVertexShader(shader->vertex_shader);
    PCDeviceSetPixelShader(shader->pixel_shader);
}

static void NuShaderObjectUnbindShaders(NuShaderObject *shader) {
    PCShaderObjectEndHLSLPc(shader);
}

static void NuShaderObjectSetMaterial(NuShaderObject *shader, struct numtl_s *material) {
    PCShaderSetMaterialParameters(shader, material);
}

static i32 NuShaderObjectGetMarker(const NuShaderObject *shader) {
    return PCShaderObjectGetMarkerHLSLPc(shader);
}

static void NuShaderObjectIncRefCount(NuShaderObject *shader) {
    PCShaderObjectIncRefCountHLSLPc(shader);
}

static void NuShaderObjectDecRefCount(NuShaderObject *shader) {
    PCShaderObjectDecRefCountHLSLPc(shader);
}

static u32 *NuShaderObjectGetKeyAddress(NuShaderObject *shader) {
    return PCShaderObjectGetKeyAddressHLSLPc(shader);
}

static i32 NuShaderObjectGetRefCount(const NuShaderObject *shader) {
    return PCShaderObjectGetRefCountHLSLPc(shader);
}

static i32 NuShaderObjectHasUniform(const NuShaderObject *shader, i32 uniform) {
    return shader->parameters[uniform].register_index >= 0;
}

inline void NuShaderObject::ShaderUnInit() {
    PCShaderNativeUnInit(this);
}

inline bool NuShaderObject::HasMarker() const {
    return NuShaderObjectHasMarker(this);
}

inline void NuShaderObject::BindShaders() {
    NuShaderObjectBindShaders(this);
}

inline void NuShaderObject::UnbindShaders() {
    NuShaderObjectUnbindShaders(this);
}

inline void NuShaderObject::IncRefCount() {
    NuShaderObjectIncRefCount(this);
}

inline void NuShaderObject::DecRefCount() {
    NuShaderObjectDecRefCount(this);
}

inline i32 NuShaderObject::GetRefCount() const {
    return NuShaderObjectGetRefCount(this);
}

inline u32 *NuShaderObject::GetKeyAddress() {
    return NuShaderObjectGetKeyAddress(this);
}

extern "C" f32 PCShaderShininessFactorStorage;

template <class T> void ShaderManagerTemplate<T>::LoadCompiledShaders(char *, VARIPTR *, VARIPTR) {
}

template <class T> void ShaderManagerTemplate<T>::ReleaseShader(T *slot) {
    slot->DecRefCount();
}

template <class T> void ShaderManagerTemplate<T>::DestroyShaders() {
    T *slot = slots;
    for (i32 i = 0; i < 400; ++i, ++slot) {
        if (slot->HasMarker()) {
            slot->ShaderUnInit();
        }
    }
}

template <class T> void ShaderManagerTemplate<T>::SetCurrentShader(T *slot) {
    bound_slot = slot;
}

template <class T> T *ShaderManagerTemplate<T>::GetCurrentShader() {
    return bound_slot;
}

/* Lets index 400 through, one past the last slot. */
template <class T> T *ShaderManagerTemplate<T>::GetShader(u32 index) {
    if (index <= 400) {
        return &slots[index];
    }
    return NULL;
}

template <class T> void ShaderManagerTemplate<T>::BindShader(T *slot) {
    if (bound_slot == slot) {
        return;
    }
    if (bound_slot != NULL) {
        bound_slot->UnbindShaders();
    }
    bound_slot = slot;
    if (slot != NULL) {
        slot->BindShaders();
    }
}

template <class T> void ShaderManagerTemplate<T>::SetShininessFactor(f32 shininess) {
    PCShaderShininessFactorStorage = shininess;
}

template <class T> f32 ShaderManagerTemplate<T>::GetShininessFactor() {
    return PCShaderShininessFactorStorage;
}

template <class T> T *ShaderManagerTemplate<T>::FindShader(const ShaderObjectKey &key) {
    for (i32 i = 0; i < 400; ++i) {
        if (key == *reinterpret_cast<const ShaderObjectKey *>(slots[i].GetKeyAddress())) {
            return &slots[i];
        }
    }
    return NULL;
}

/* Takes the next slot without users after the last one given out, else the first one before it. */
template <class T> NuShaderObject *ShaderManagerTemplate<T>::AllocateSlot(i32 *index) {
    i32 i;
    for (i = last_allocated + 1; i < 400; ++i) {
        if (slots[i].GetRefCount() <= 0) {
            last_allocated = i;
            slots[i].ShaderUnInit();
            *index = i;
            return &slots[i];
        }
    }
    for (i = 0; i < last_allocated; ++i) {
        if (slots[i].GetRefCount() <= 0) {
            last_allocated = i;
            slots[i].ShaderUnInit();
            *index = i;
            return &slots[i];
        }
    }
    return NULL;
}

template <class T>
NuShaderObject *ShaderManagerTemplate<T>::Retrieve(const NUSHADERMTLDESC *desc, const NUMTL *material, i32 variant, i32 flags,
                                                   bool pixel_stage) {
    AdaptDescriptor(desc, material);
    PC_SHADER_MATERIAL_FILTER filter(desc, material, variant, flags);
    ShaderObjectKey key(filter, pixel_stage);
    NuShaderObject *shader = FindShader(key);
    if (shader != NULL) {
        shader->IncRefCount();
        return shader;
    }
    i32 index;
    shader = AllocateSlot(&index);
    if (CreateShader(&filter, pixel_stage, shader, index)) {
        shader->IncRefCount();
        return shader;
    }
    return NULL;
}

#endif
