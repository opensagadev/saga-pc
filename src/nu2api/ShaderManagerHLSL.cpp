#include "gamelib/util/CRC16.h"
#include "nu2api/ShaderManagerHLSL.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/PCInput.h"
#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "nu2api/nu3d/nushader.h"
#include "nu2api/nu3d/nushader_plain.h"
#include "nu2api/nu3d/nushadermanager_gen.h"
#include "nu2api/nu3d/nushaderobject.h"
#include "nu2api/nu3d/shaderSemantics.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/nuwin32/d3dCalls.h"
#include "nu2api/nu3d/nushaderobject_access.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"
#include <string.h>
#include <new>
#include "nu2api/nucore/nuvuvec.h"

template <> ShaderManagerTemplate<NuShaderObject>::ShaderManagerTemplate();
template <> ShaderManagerTemplate<NuShaderObject>::~ShaderManagerTemplate();

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* Builds (or rebuilds in place) the shader object for a precompiled key. */
void ShaderManagerHLSL::BuildPrecompiledShader(PC_SHADER_LAYER_WORD layers, const char *vertex_text, i32 vertex_length,
                                               const char *pixel_text, i32 pixel_length) {
    u32 key;
    ClearKey(&key);
    NuShaderObjectKeyGenerate4(&key, layers);
    NuShaderObject *shader = NULL;
    for (i32 i = 0; i < 400; i++) {
        if (KeysEqual(&key, slots[i].GetKeyAddress())) {
            shader = &slots[i];
            break;
        }
    }
    i32 index;
    if (shader != NULL) {
        index = shader->GetMarker();
        shader->ShaderUnInit();
    } else {
        shader = AllocateSlot(&index);
    }
    PCShaderObjectInitHLSLPc(shader, &key, index, vertex_text, vertex_length, pixel_text, pixel_length, compiler->dictionary.profile);
}

ShaderManagerHLSL::ShaderManagerHLSL(VirtualStackAllocator &allocator) : vertex_source(0x10000, true), pixel_source(0x10000, true) {
    void *memory = allocator.cursor;
    allocator.cursor += sizeof(HLSLShaderBuilder);
    compiler = new (memory) HLSLShaderBuilder(allocator);
    compiler->SetSaveDirectory("\\genShaders");
    compiler->SetIncludeDirectories("./shaders;../nu2api/shaderBuilder;C:\\projects\\nu2api\\shaderBuilder");
    compiler->LoadSource(uberShader2, sizeof(uberShader2) - 1);
    compiler->SetProfile(PCDeviceHardwareVertexProcessingPC, 8, 2);
    compiler->dictionary.AddRegisterBlock("skinMatrix", 8);
    compiler->dictionary.AddRegisterBlock("blendShapes", 8);
    compiler->SetForceMode(PcIntelShaderFallback != 0);
}

inline NuShaderObject::NuShaderObject() {
    PCShaderObjectCreateHLSLPc(this);
}

inline NuShaderObject::~NuShaderObject() {
    PCShaderObjectDestroyHLSLPc(this);
}

inline i32 NuShaderObject::GetMarker() {
    return NuShaderObjectGetMarker(this);
}

CRC16::CRC16() {
    for (i32 i = 0; i < 256; ++i) {
        i32 value = 0;
        u32 input = i << 8;
        for (i32 bit = 0; bit < 8; ++bit) {
            if ((value ^ input) & 0x8000) {
                value = (value << 1) ^ 0x1021;
            } else {
                value <<= 1;
            }
            input <<= 1;
            value &= 0xffff;
        }
        CRC16TablePC[i] = value;
    }
}

void ShaderManagerHLSL::SetUniformValues(i32 semantic, const f32 *values) {
    ShaderUniformRecord *uniform = &ShaderUniformRecords[semantic];
    if (compiler->dictionary.profile != PC_SHADER_MODEL_3_0) {
        if (uniform->binding_scope != 0 || PCShaderCurrentObject() == NULL) {
            if (uniform->value_count <= 4) {
                memcpy(uniform->values, values, uniform->value_count * 16);
            } else {
                PCShaderCurrentObject();
            }
        }
        if ((uniform->binding_scope == 0 || uniform->binding_scope == 2) && PCShaderCurrentObject() != NULL) {
            NuShaderObject *bound = PCShaderCurrentObject();
            if (NuShaderObjectHasUniform(bound, semantic)) {
                NuShaderObjectSetElementsfv(PCShaderCurrentObject(), semantic, 0, 1, values);
            }
        }
        return;
    }
    NUMTX transposed;
    const f32 *submitted;
    if (uniform->register_count == 4) {
        NuMtxTranspose(&transposed, (NUMTX *)values);
        submitted = (const f32 *)&transposed;
    } else {
        submitted = values;
    }
    switch (uniform->stage_mask & 3) {
        case 3:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index, submitted, uniform->value_count);
            PCDeviceSetPixelShaderConstantsF(uniform->register_index, submitted, uniform->value_count);
            break;
        case 2:
            PCDeviceSetPixelShaderConstantsF(uniform->register_index, submitted, uniform->value_count);
            break;
        case 1:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index, submitted, uniform->value_count);
            break;
    }
}

void ShaderManagerHLSL::setElementfv(i32 semantic, i32 element, const f32 *values) {
    ShaderUniformRecord *uniform = &ShaderUniformRecords[semantic];
    if (compiler->dictionary.profile != PC_SHADER_MODEL_3_0) {
        if (uniform->binding_scope != 0 || PCShaderCurrentObject() == NULL) {
            if (uniform->value_count <= 4) {
                memcpy(uniform->values, values, uniform->value_count * 16);
            } else {
                PCShaderCurrentObject();
            }
        }
        if ((uniform->binding_scope == 0 || uniform->binding_scope == 2) && PCShaderCurrentObject() != NULL) {
            NuShaderObject *bound = PCShaderCurrentObject();
            if (NuShaderObjectHasUniform(bound, semantic)) {
                NuShaderObjectSetElementsfv(PCShaderCurrentObject(), semantic, element, 1, values);
            }
        }
        return;
    }
    NUMTX transposed;
    const f32 *submitted;
    if (uniform->register_count == 4) {
        NuMtxTranspose(&transposed, (NUMTX *)values);
        submitted = (const f32 *)&transposed;
    } else {
        submitted = values;
    }
    switch (uniform->stage_mask & 3) {
        case 3:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index + element, submitted, uniform->register_count);
            PCDeviceSetPixelShaderConstantsF(uniform->register_index + element, submitted, uniform->register_count);
            break;
        case 2:
            PCDeviceSetPixelShaderConstantsF(uniform->register_index + element, submitted, uniform->register_count);
            break;
        case 1:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index + element, submitted, uniform->register_count);
            break;
    }
}

void ShaderManagerHLSL::setElementsfv(i32 semantic, i32 first_element, i32 count, const f32 *values) {
    ShaderUniformRecord *uniform = &ShaderUniformRecords[semantic];
    if (compiler->dictionary.profile != PC_SHADER_MODEL_3_0) {
        if (uniform->binding_scope != 0 || PCShaderCurrentObject() == NULL) {
            if (uniform->value_count <= 4) {
                memcpy(uniform->values, values, uniform->value_count * 16);
            } else {
                PCShaderCurrentObject();
            }
        }
        if ((uniform->binding_scope == 0 || uniform->binding_scope == 2) && PCShaderCurrentObject() != NULL) {
            NuShaderObject *bound = PCShaderCurrentObject();
            if (NuShaderObjectHasUniform(bound, semantic)) {
                NuShaderObjectSetElementsfv(PCShaderCurrentObject(), semantic, first_element, count, values);
            }
        }
        return;
    }
    NUMTX transposed[16];
    const f32 *submitted;
    if (uniform->register_count == 4) {
        const NUMTX *source = (const NUMTX *)values;
        for (i32 i = 0; i < count; ++i) {
            NuMtxTranspose(&transposed[i], (NUMTX *)source++);
        }
        first_element *= 4;
        submitted = (const f32 *)transposed;
    } else {
        submitted = values;
    }
    switch (uniform->stage_mask & 3) {
        case 3:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index + first_element, submitted, uniform->register_count * count);
            PCDeviceSetPixelShaderConstantsF(uniform->register_index + first_element, submitted, uniform->register_count * count);
            break;
        case 2:
            PCDeviceSetPixelShaderConstantsF(uniform->register_index + first_element, submitted, uniform->register_count * count);
            break;
        case 1:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index + first_element, submitted, uniform->register_count * count);
            break;
    }
}

ShaderManagerHLSL::~ShaderManagerHLSL() {
    for (i32 i = 0; i < 400; ++i) {
        if (slots[i].HasMarker()) {
            slots[i].ShaderUnInit();
        }
    }
}

void ShaderManagerHLSL::setElementsfv_transpose(i32 semantic, i32 first_element, i32 count, const f32 *values) {
    ShaderUniformRecord *uniform = &ShaderUniformRecords[semantic];
    if (compiler->dictionary.profile != PC_SHADER_MODEL_3_0) {
        if (uniform->binding_scope != 0 || PCShaderCurrentObject() == NULL) {
            if (uniform->value_count <= 4) {
                memcpy(uniform->values, values, uniform->value_count * 16);
            } else {
                PCShaderCurrentObject();
            }
        }
        if ((uniform->binding_scope == 0 || uniform->binding_scope == 2) && PCShaderCurrentObject() != NULL) {
            NuShaderObject *bound = PCShaderCurrentObject();
            if (NuShaderObjectHasUniform(bound, semantic)) {
                NuShaderObjectSetElementsfv_transpose(PCShaderCurrentObject(), semantic, first_element, count, values);
            }
        }
        return;
    }
    switch (uniform->stage_mask & 3) {
        case 3:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index + first_element, values, uniform->register_count * count);
            PCDeviceSetPixelShaderConstantsF(uniform->register_index + first_element, values, uniform->register_count * count);
            break;
        case 2:
            PCDeviceSetPixelShaderConstantsF(uniform->register_index + first_element, values, uniform->register_count * count);
            break;
        case 1:
            PCDeviceSetVertexShaderConstantsF(uniform->register_index + first_element, values, uniform->register_count * count);
            break;
    }
}

template <> bool ShaderManagerTemplate<NuShaderObject>::CreateShader(const PC_SHADER_MATERIAL_FILTER *, bool, NuShaderObject *, i32) {
    return false;
}

template <> void ShaderManagerTemplate<NuShaderObject>::AdaptDescriptor(const NUSHADERMTLDESC *, const NUMTL *) {
}

template <> ShaderManagerTemplate<NuShaderObject>::ShaderManagerTemplate() {
    bound_slot = NULL;
    last_allocated = -1;
    NuShaderObject *first = slots;
    first->IncRefCount();
}

template <> ShaderManagerTemplate<NuShaderObject>::~ShaderManagerTemplate() {
}
