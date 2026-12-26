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
#include "nu2api/nucore/nuvuvec.h"

bool PC_SHADER_MATERIAL_FILTER::HasLayer(i32 which) const {
    if (variant != 0) {
        return UnfilteredHasLayer(which) && HasShadowSetLayer(which);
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
    layer_count = IsBaseVariant();
    if (first_path != 0 || HasGlowOutput()) {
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

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()
