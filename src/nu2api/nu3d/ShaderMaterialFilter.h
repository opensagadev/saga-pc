#pragma once

#include "nu2api/nu3d/ShaderManager.h"

#ifdef __cplusplus

/* The questions that the key generators and the shader builder ask about a material. */
inline u8 PC_SHADER_MATERIAL_FILTER::HasTexCoordSets(i32 count) const {
    return variant != 0 && !HasShadowSet() ? 0 : (i32)descriptor->vertex_descriptor.tex_coord_sets >= count;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasLayerVertexFlag8(i32 layer) const {
    if ((variant != 0 && !HasShadowSet()) || layer != 0) {
        return false;
    }
    return descriptor->vertex_descriptor.has_diffuse ? true : false;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasVertexRaw() const {
    return descriptor->vertex_descriptor.has_no_transform;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasVertexSkin() const {
    return (descriptor->vertex_descriptor.unknown_2_1 || descriptor->vertex_descriptor.unknown_2_2) &&
           !descriptor->vertex_descriptor.unknown_2_64;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasVertexSkinAlt() const {
    return (descriptor->vertex_descriptor.unknown_2_1 || descriptor->vertex_descriptor.unknown_2_2) &&
           descriptor->vertex_descriptor.unknown_2_64;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasVertexGroup() const {
    return descriptor->vertex_descriptor.unknown_2_8;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasWaterCoefAmplitude() const {
    return descriptor->vertex_descriptor.has_water_amplitude;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasShadowSet() const {
    return descriptor->shadow_set != 0;
}

inline i32 PC_SHADER_MATERIAL_FILTER::HasShadowSetLayer(i32 layer) const {
    return layer == 0 ? descriptor->shadow_set & 1 : 0;
}

inline i32 PC_SHADER_MATERIAL_FILTER::IsBaseVariant() const {
    return variant == 0;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasVertexPlant() const {
    return descriptor->vertex_descriptor.has_plant;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasPrelightFx() const {
    return variant != 0 ? 0 : (descriptor->layer_flags & PC_SHADER_LAYER_PRELIGHT_FX) != 0;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasGlowOutput() const {
    return variant != 0 ? 0 : descriptor->layer.glow;
}

inline const NUSHADERMTLDESC *PC_SHADER_MATERIAL_FILTER::GetDescriptor() const {
    return descriptor;
}

inline const NUMTL *PC_SHADER_MATERIAL_FILTER::GetMaterial() const {
    return material;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasBaseLayer() const {
    return true;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasSpecular() const {
    return variant != 0 ? 0 : descriptor->specular_map_tid > parameter;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasBaseLighting() const {
    return true;
}

inline i32 PC_SHADER_MATERIAL_FILTER::HasFirstPath() const {
    return first_path != 0;
}

inline i32 PC_SHADER_MATERIAL_FILTER::HasDeferredPath() const {
    return deferred_path != 0;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasLayerFlag20() const {
    return variant != 0 ? 0 : descriptor->layer.reflectivity2;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasLayerFlag1() const {
    return variant != 0 ? 0 : descriptor->layer.parallax_map;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasNormalLayer1() const {
    return variant == 0 && descriptor->layer.parallax_map && descriptor->lightmap_tids[1] > parameter ? 1 : 0;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasLayerFlag0() const {
    return variant != 0 ? 0 : descriptor->layer.normal_map;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasNormalLayer0() const {
    return variant == 0 && descriptor->layer.normal_map && descriptor->lightmap_tids[1] > parameter ? 1 : 0;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasLayerFlag14() const {
    return variant != 0 ? 0 : descriptor->layer.vtf_normal_map;
}

inline u8 PC_SHADER_MATERIAL_FILTER::HasLayerFlag13() const {
    return variant != 0 ? 0 : descriptor->layer.vertex_displacement;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasFlag31With23() const {
    return variant == 0 && (descriptor->flags & 0x80000000) != 0 && (descriptor->flags & 0x800000) != 0;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasFlag31Without23() const {
    return variant == 0 && (descriptor->flags & 0x80000000) != 0 && (descriptor->flags & 0x800000) == 0;
}

inline i32 PC_SHADER_MATERIAL_FILTER::HasSecondPath() const {
    return second_path != 0;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasExtraTexture() const {
    return descriptor->extra_texture > 0;
}

inline bool PC_SHADER_MATERIAL_FILTER::HasEnvironmentTexture() const {
    return descriptor->environment_texture > 0;
}

#endif
