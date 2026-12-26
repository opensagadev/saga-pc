#pragma once

#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "nu2api/nu3d/nushadermanager_gen.h"

#ifdef __cplusplus

/* The slot table of a shader manager. With T = NuShaderObject (0x4d8 bytes): slots at 0x4, last_allocated at 0x79184,
 * bound_slot at 0x79188, size 0x7918c. */
template <class T> class ShaderManagerTemplate {
  public:
    ShaderManagerTemplate();
    virtual ~ShaderManagerTemplate();
    virtual bool CreateShader(const struct PC_SHADER_MATERIAL_FILTER *, bool, NuShaderObject *, i32);
    virtual void AdaptDescriptor(const NUSHADERMTLDESC *, const NUMTL *);
    T slots[400];
    i32 last_allocated;
    NuShaderObject *bound_slot;

    void LoadCompiledShaders(char *, VARIPTR *, VARIPTR) {
    }

    void ReleaseShader(T *slot) {
        slot->DecRefCount();
    }

    void DestroyShaders() {
        T *slot = slots;
        for (i32 i = 0; i < 400; ++i, ++slot) {
            if (slot->HasMarker()) {
                slot->ShaderUnInit();
            }
        }
    }

    void SetCurrentShader(T *slot) {
        bound_slot = slot;
    }

    T *GetCurrentShader() {
        return bound_slot;
    }

    /* Lets index 400 through, one past the last slot. */
    T *GetShader(u32 index) {
        if (index <= 400) {
            return &slots[index];
        }
        return NULL;
    }

    void BindShader(T *slot) {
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

    static void SetShininessFactor(f32 shininess) {
        PCShaderShininessFactorStorage = shininess;
    }

    static f32 GetShininessFactor() {
        return PCShaderShininessFactorStorage;
    }

    T *FindShader(const ShaderObjectKey &key) {
        for (i32 i = 0; i < 400; ++i) {
            if (key == *reinterpret_cast<const ShaderObjectKey *>(slots[i].GetKeyAddress())) {
                return &slots[i];
            }
        }
        return NULL;
    }

    /* Takes the next slot without users after the last one given out, else the first one before it. */
    NuShaderObject *AllocateSlot(i32 *index) {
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

    NuShaderObject *Retrieve(const NUSHADERMTLDESC *desc, const NUMTL *material, i32 variant, i32 flags, bool pixel_stage) {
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
};

template <class T> ShaderManagerTemplate<T>::ShaderManagerTemplate() {
    bound_slot = NULL;
    last_allocated = -1;
    T *first = slots;
    first->IncRefCount();
}

template <class T> ShaderManagerTemplate<T>::~ShaderManagerTemplate() {
}

template <class T> bool ShaderManagerTemplate<T>::CreateShader(const PC_SHADER_MATERIAL_FILTER *, bool, NuShaderObject *, i32) {
    return false;
}

template <class T> void ShaderManagerTemplate<T>::AdaptDescriptor(const NUSHADERMTLDESC *, const NUMTL *) {
}

#endif
