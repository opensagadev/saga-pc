#include "gamelib/util/CRC16.h"
#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/ShaderMaterialFilter.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "gamelib/util/VirtualStackAllocator.h"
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
#include "legoapi/items/collect/bolts.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/shader_parser.h"
#include <stdio.h>
#include "nu2api/nucore/nustring.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" {
    u32 ShaderProgramHashPC[4] = {1482109315U, 2845988928U, 4140572740U, 1211123114U};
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

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

inline u8 PC_SHADER_MATERIAL_FILTER::HasSurfaceLayerAbove() const {
    return HasLayerFlag20() && descriptor->lightmap_tids[0] > parameter ? 1 : 0;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasSurfaceLayerAtOrBelow() const {
    return HasLayerFlag20() && descriptor->lightmap_tids[0] <= parameter ? 1 : 0;
}

extern "C" void NuShaderObjectKeyGenerate3(u32 *key, const PC_SHADER_MATERIAL_FILTER *filter, i32 pixel_stage) {
    const NUSHADERMTLDESC *desc = filter->GetDescriptor();
    PC_SHADER_KEY_BLOCK block;
    PC_SHADER_LAYER_WORD layers;
    i32 vertex_flags;
    PC_TEXTURE_LEVEL_DESC dimensions;
    memset(&block, 0, sizeof(block));
    block.bytes[0x14] = 1;
    if (pixel_stage) {
        memset(block.words.program_hash, 0, sizeof(block.words.program_hash));
    } else {
        memcpy(block.words.program_hash, ShaderProgramHashPC, sizeof(block.words.program_hash));
    }
    if (filter->variant != 0) {
        memset(&layers, 0, sizeof(layers));
        layers.flags |= PC_SHADER_LAYER_VARIANT;
    } else {
        memcpy(&layers, &desc->layer_flags, sizeof(layers));
        layers.flags &= ~(PC_SHADER_LAYER_LAYER1 | PC_SHADER_LAYER_LAYER2 | PC_SHADER_LAYER_LAYER3);
    }
    block.bytes[4] = (u8)layers.flags;
    block.bytes[5] = (u8)(layers.flags >> 8);
    block.bytes[6] = (u8)(layers.flags >> 16);
    block.bytes[7] = (u8)(layers.flags >> 24);
    block.bytes[8] = (u8)layers.flags;
    block.bytes[9] = (u8)(layers.flags >> 8);
    block.bytes[0xa] = (u8)(layers.flags >> 16);
    block.bytes[0xb] = (u8)(layers.flags >> 24);
    vertex_flags = filter->GetVertexFlags();
    block.bytes[0] = (u8)vertex_flags;
    block.bytes[1] = (u8)(vertex_flags >> 8);
    block.bytes[2] = (u8)(vertex_flags >> 16);
    block.bytes[3] = (u8)(vertex_flags >> 24);
    block.bytes[0x21] = filter->HasFirstPath();
    block.bytes[0x23] = filter->HasSecondPath();
    block.bytes[0x22] = filter->HasDeferredPath();
    block.bytes[0x15] = filter->HasLayerFlag0() || filter->HasLayerFlag1() ? desc->sampler_indices[0] : 0;
    block.bytes[0x16] = filter->HasSpecular() ? desc->sampler_indices[1] : 0;
    block.bytes[0x17] = filter->HasDiffuse(0) != 0;
    block.bytes[0x18] = filter->HasDiffuse(1) ? desc->sampler_indices[2] : 0;
    block.bytes[0x19] = filter->HasDiffuse(2) ? desc->sampler_indices[3] : 0;
    block.bytes[0x1a] = filter->HasDiffuse(3) ? desc->sampler_indices[4] : 0;
    block.bytes[0x1b] = filter->HasLayerFlag13() || filter->HasLayerFlag14() ? desc->sampler_indices[5] : 0;
    block.bytes[0x1c] = filter->HasLayer(1) ? desc->blend_ops[0] : 0;
    block.bytes[0x1d] = filter->HasLayer(2) ? desc->blend_ops[1] : 0;
    block.bytes[0x1e] = filter->HasLayer(3) ? desc->blend_ops[2] : 0;
    block.bytes[0x20] = filter->HasBaseLayer();
    block.bytes[0x1f] = filter->HasBaseLighting();
    if (filter->HasNormalLayer0()) {
        block.bytes[0x24] = 2;
    } else {
        block.bytes[0x24] = filter->HasNormalLayer1() != 0;
    }
    if (filter->HasSurfaceLayerAbove()) {
        block.bytes[0x25] = 2;
    } else {
        block.bytes[0x25] = filter->HasSurfaceLayerAtOrBelow() != 0;
    }
    block.bytes[0x26] = filter->HasExtraTexture();
    block.bytes[0x27] = filter->HasEnvironmentTexture();
    block.bytes[0x28] = filter->HasFlag31Without23() || filter->HasFlag31With23() ? (u8)((desc->selectors >> 2) & 3) : 0;
    block.bytes[0x29] = desc->vertex_descriptor.has_normal || desc->vertex_descriptor.has_packed_normal;
    block.bytes[0x2a] = desc->texture_unit_count;
    if (filter->HasFlag31Without23()) {
        block.bytes[0x2b] = 1;
    } else {
        block.bytes[0x2b] = filter->HasFlag31With23() ? 2 : 0;
    }
    block.bytes[0x2c] = 1;
    if (filter->GetMaterial() != NULL && filter->GetMaterial()->shader.normal_map_tid != 0) {
        NUTEXDIM *texture = NuTextureGetDimensions(filter->GetMaterial()->shader.normal_map_tid);
        if (texture != NULL && texture->resource != NULL) {
            texture->resource->GetLevelDesc(0, &dimensions);
            if (dimensions.format == 0x31545844) {
                block.bytes[0x2c] = 0;
            }
        }
    }
    *key = (i16)CRC16::hashInverse(block.bytes, 104) << 16;
    *key |= (u16)CRC16::hash(block.bytes, 104);
}

/* Builds the filter view for a descriptor and generates its key. No caller. */
extern "C" void NuShaderObjectKeyGenerate(u32 *key, const NUSHADERMTLDESC *desc, const NUMTL *material, i32 flags, i32 variant,
                                          i32 pixel_stage) {
    PC_SHADER_MATERIAL_FILTER filter(desc, material, flags, variant);
    NuShaderObjectKeyGenerate3(key, &filter, pixel_stage);
}
