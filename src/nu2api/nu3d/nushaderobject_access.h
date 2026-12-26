#pragma once

#include "nu2api/nu3d/ShaderManager.h"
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

#endif
