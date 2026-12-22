#include "gamelib/util/CRC16.h"
#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/PCInput.h"
#include "nu2api/ShaderManagerHLSL.h"
#include "nu2api/nu3d/nushader.h"
#include "nu2api/nu3d/nushader_plain.h"
#include "nu2api/nu3d/nushadermanager_gen.h"
#include "nu2api/nu3d/nushaderobject.h"
#include "nu2api/nu3d/shaderSemantics.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/nuwin32/d3dCalls.h"
#include "nu2api/nuwin32/pcapi.h"
#include <string.h>
#include <new>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" u8 NuShaderKeyHash[16];

u8 PC_SHADER_MATERIAL_FILTER::HasVertexRaw() const {
    return descriptor->vertex_descriptor.has_no_transform;
}

bool PC_SHADER_MATERIAL_FILTER::HasVertexSkin() const {
    return (descriptor->vertex_descriptor.unknown_2_1 || descriptor->vertex_descriptor.unknown_2_2) &&
           !descriptor->vertex_descriptor.unknown_2_64;
}

bool PC_SHADER_MATERIAL_FILTER::HasVertexSkinAlt() const {
    return (descriptor->vertex_descriptor.unknown_2_1 || descriptor->vertex_descriptor.unknown_2_2) &&
           descriptor->vertex_descriptor.unknown_2_64;
}

u8 PC_SHADER_MATERIAL_FILTER::HasVertexGroup() const {
    return descriptor->vertex_descriptor.unknown_2_8;
}

u8 PC_SHADER_MATERIAL_FILTER::HasWaterCoefAmplitude() const {
    return descriptor->vertex_descriptor.has_water_amplitude;
}

bool PC_SHADER_MATERIAL_FILTER::HasShadowSet() const {
    return descriptor->shadow_set != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasShadowSetLayer(i32 layer) const {
    if (layer == 0) {
        return descriptor->shadow_set & 1;
    }
    return 0;
}

i32 PC_SHADER_MATERIAL_FILTER::IsBaseVariant() const {
    return variant == 0;
}

u8 PC_SHADER_MATERIAL_FILTER::HasVertexPlant() const {
    return descriptor->vertex_descriptor.has_plant;
}

u8 PC_SHADER_MATERIAL_FILTER::HasPrelightFx() const {
    return variant != 0 ? 0 : (descriptor->layer_flags & PC_SHADER_LAYER_PRELIGHT_FX) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasGlowOutput() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_GLOW) != 0;
}

void PC_SHADER_MATERIAL_FILTER::Initialize(const NUSHADERMTLDESC *desc, const NUMTL *mtl, i32 input_flags, i32 input_parameter) {
    descriptor = desc;
    material = mtl;
    flags = input_flags;
    parameter = input_parameter;
    variant = input_flags & 3;
    /* Bit 18 of the vertex format is a one-bit field (shr 18, test dl 1). */
    first_path = variant == 0 && (input_flags & 0x10) != 0 && ((u8)(desc->vertex_format >> 18) & 1) == 0 &&
                 (((mtl->attribs.word >> 14) & 3) == 0 || ((mtl->attribs.word >> 14) & 3) == 2);
    second_path = (variant != 0 || (input_flags & 0x10) != 0) && ((u8)(desc->vertex_format >> 18) & 1) == 0 &&
                  (((mtl->attribs.word >> 14) & 3) == 0 || ((mtl->attribs.word >> 14) & 3) == 2);
    deferred_path = variant == 0 && (input_flags & 0x20) != 0 && ((u8)(desc->vertex_format >> 18) & 1) == 0 &&
                    (((mtl->attribs.word >> 14) & 3) == 0 || ((mtl->attribs.word >> 14) & 3) == 2);
    if ((mtl->attribs.word & 0xf) == 2) {
        first_path = 0;
        second_path = 0;
    }
    layer_count = variant == 0;
    if (first_path != 0 || (variant == 0 ? (desc->layer_flags & PC_SHADER_LAYER_GLOW) != 0 : 0)) {
        ++layer_count;
    }
    if (second_path != 0) {
        ++layer_count;
    }
    if (deferred_path != 0) {
        ++layer_count;
    }
}

inline bool PC_SHADER_MATERIAL_FILTER::UnfilteredHasLayer(i32 which) const {
    switch (which) {
        case 0:
            return true;
        case 1:
            return (descriptor->layer_flags & PC_SHADER_LAYER_LAYER1) != 0 && descriptor->blend_ops[0] != 0xff;
        case 2:
            return (descriptor->layer_flags & PC_SHADER_LAYER_LAYER2) != 0 && descriptor->blend_ops[1] != 0xff;
        case 3:
            return (descriptor->layer_flags & PC_SHADER_LAYER_LAYER3) != 0 && descriptor->blend_ops[2] != 0xff;
        default:
            return false;
    }
}

bool PC_SHADER_MATERIAL_FILTER::HasDiffuse(i32 which) const {
    if (variant != 0 && descriptor->shadow_set == 0) {
        return false;
    }
    switch (which) {
        case 0:
            return descriptor->diffuse_map_ids[0] > parameter;
        case 1:
            return descriptor->diffuse_map_ids[1] > parameter;
        case 2:
            return descriptor->diffuse_map_ids[2] > parameter;
        case 3:
            return descriptor->diffuse_map_ids[3] > parameter;
        default:
            return false;
    }
}

u8 PC_SHADER_MATERIAL_FILTER::HasTexCoordSets(i32 count) const {
    return variant != 0 && !HasShadowSet() ? 0 : (i32)descriptor->vertex_descriptor.tex_coord_sets >= count;
}

bool PC_SHADER_MATERIAL_FILTER::HasLayerVertexFlag8(i32 layer) const {
    if ((variant != 0 && descriptor->shadow_set == 0) || layer != 0) {
        return false;
    }
    return descriptor->vertex_descriptor.has_diffuse ? true : false;
}

bool PC_SHADER_MATERIAL_FILTER::HasLayer(i32 which) const {
    if (variant != 0) {
        /* HasShadowSetLayer(which), expanded in place */
        return UnfilteredHasLayer(which) && (which == 0 ? descriptor->shadow_set & 1 : 0);
    }
    return UnfilteredHasLayer(which);
}

u32 PC_SHADER_MATERIAL_FILTER::GetVertexFlags() const {
    u32 result = 0;
    if (HasVertexRaw()) {
        result |= 1;
    }
    if (HasVertexSkin()) {
        result |= 2;
    }
    if (HasTexCoordSets(1)) {
        result |= 4;
    }
    if (HasTexCoordSets(2)) {
        result |= 8;
    }
    if (HasTexCoordSets(3)) {
        result |= 0x10;
    }
    if (HasVertexSkinAlt()) {
        result |= 0x40;
    }
    if (HasVertexGroup()) {
        result |= 0x80;
    }
    if (HasWaterCoefAmplitude()) {
        result |= 0x100;
    }
    if (HasVertexPlant()) {
        result |= 0x400;
    }
    if (HasPrelightFx()) {
        result |= 0x800;
    }
    if (HasLayerVertexFlag8(0)) {
        result |= 0x1000;
    }
    return result;
}

const NUSHADERMTLDESC *PC_SHADER_MATERIAL_FILTER::GetDescriptor() const {
    return descriptor;
}

const NUMTL *PC_SHADER_MATERIAL_FILTER::GetMaterial() const {
    return material;
}

bool PC_SHADER_MATERIAL_FILTER::HasBaseLayer() const {
    return true;
}

i32 PC_SHADER_MATERIAL_FILTER::HasSpecular() const {
    if (variant != 0) {
        return 0;
    }
    return descriptor->specular_map_tid > parameter;
}

bool PC_SHADER_MATERIAL_FILTER::HasBaseLighting() const {
    return true;
}

i32 PC_SHADER_MATERIAL_FILTER::HasFirstPath() const {
    return first_path != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasDeferredPath() const {
    return deferred_path != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasLayerFlag20() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_REFLECTIVITY2) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasLayerFlag1() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_PARALLAX_MAP) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasNormalLayer1() const {
    return variant == 0 && (descriptor->layer_flags & PC_SHADER_LAYER_PARALLAX_MAP) != 0 && descriptor->lightmap_tids[1] > parameter;
}

i32 PC_SHADER_MATERIAL_FILTER::HasLayerFlag0() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_NORMAL_MAP) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasNormalLayer0() const {
    return variant == 0 && (descriptor->layer_flags & PC_SHADER_LAYER_NORMAL_MAP) != 0 && descriptor->lightmap_tids[1] > parameter;
}

i32 PC_SHADER_MATERIAL_FILTER::HasLayerFlag14() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_VTF_NORMAL_MAP) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasLayerFlag13() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_VERTEX_DISPLACEMENT) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasFlag31With23() const {
    return variant == 0 && (descriptor->flags & 0x80000000) != 0 && (descriptor->flags & 0x800000) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasFlag31Without23() const {
    return variant == 0 && (descriptor->flags & 0x80000000) != 0 && (descriptor->flags & 0x800000) == 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasSecondPath() const {
    return second_path != 0;
}

bool PC_SHADER_MATERIAL_FILTER::HasExtraTexture() const {
    return descriptor->extra_texture > 0;
}

bool PC_SHADER_MATERIAL_FILTER::HasEnvironmentTexture() const {
    return descriptor->environment_texture > 0;
}

PC_SHADER_LAYER_WORD PC_SHADER_MATERIAL_FILTER::GetLayerWord() const {
    PC_SHADER_LAYER_WORD layers;
    if (variant != 0) {
        memset(&layers, 0, sizeof(layers));
        layers.flags |= PC_SHADER_LAYER_VARIANT;
    } else {
        memcpy(&layers, &descriptor->layer_flags, sizeof(layers));
        layers.flags &= ~(PC_SHADER_LAYER_LAYER1 | PC_SHADER_LAYER_LAYER2 | PC_SHADER_LAYER_LAYER3);
    }
    return layers;
}

PC_SHADER_KEY_LAYERS::PC_SHADER_KEY_LAYERS(PC_SHADER_LAYER_WORD layers) {
    bytes[0] = layers.flags;
    bytes[1] = layers.flags >> 8;
    bytes[2] = layers.flags >> 16;
    bytes[3] = layers.flags >> 24;
    bytes[4] = layers.flags;
    bytes[5] = layers.flags >> 8;
    bytes[6] = layers.flags >> 16;
    bytes[7] = layers.flags >> 24;
}

PC_SHADER_KEY_VERTEX::PC_SHADER_KEY_VERTEX(i32 vertex_flags) {
    bytes[0] = vertex_flags;
    bytes[1] = vertex_flags >> 8;
    bytes[2] = vertex_flags >> 16;
    bytes[3] = vertex_flags >> 24;
}

PC_SHADER_KEY_BYTES::PC_SHADER_KEY_BYTES() {
    memset(this, 0, sizeof(*this));
}

/* The key of a program described by its layer word alone. No caller. */
extern "C" void NuShaderObjectKeyGenerate4(u32 *key, PC_SHADER_LAYER_WORD layers) {
    PC_SHADER_KEY_BLOCK block;
    memset(&block, 0, sizeof(block));
    block.bytes[0x14] = 1;
    block.words.program_hash[0] = ShaderProgramHashPC[0];
    block.words.program_hash[1] = ShaderProgramHashPC[1];
    const u8 *bytes = reinterpret_cast<const u8 *>(&layers);
    block.bytes[4] = bytes[0];
    block.bytes[5] = bytes[1];
    block.bytes[6] = bytes[2];
    block.bytes[7] = bytes[3];
    block.bytes[8] = bytes[0];
    block.bytes[9] = bytes[1];
    block.bytes[0xa] = bytes[2];
    block.bytes[0xb] = bytes[3];
    *key = (i16)CRC16::hashInverse(block.bytes, 104) << 16;
    *key |= (u16)CRC16::hash(block.bytes, 104);
}

extern "C" {
    u8 NuShaderKeyHash[16] = {0};
}

/* Installs the 16-byte hash of the uber shader source that every key mixes in. */
extern "C" void NuShaderObjectKeySetUberShaderHash(const u8 *hash) {
    if (hash == NULL) {
        hash = NuShaderKeyHash;
    }
    for (i32 i = 0; i < 16; i++) {
        reinterpret_cast<u8 *>(ShaderProgramHashPC)[i] = hash[i];
    }
}
