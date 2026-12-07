#define SAGA_VUVEC_LOCAL(name) ShaderSemantics##name
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/nushader.h"
#include "nu2api/nu3d/shaderSemantics.h"
#include <string.h>

SAGA_DEFINE_VUVEC_CONSTANTS()

#undef SAGA_VUVEC_LOCAL

extern "C" {
    ShaderUniformRecord ShaderUniformRecords[100] = {
        {"ambientColor", "ambientColor", 1, 1, 7, -1, 0, {0}},
        {"vs_sceneAmbientColor", "sceneAmbientColor", 1, 1, 3, 28, 2, {0}},
        {"incandescentGlow", "incandescentGlow", 1, 1, 7, -1, 0, {0}},
        {"vs_lightColor0", "lightColor0", 1, 1, 3, 29, 2, {0}},
        {"vs_lightColor1", "lightColor1", 1, 1, 3, 30, 2, {0}},
        {"vs_lightColor2", "lightColor2", 1, 1, 3, 31, 2, {0}},
        {"vs_lightPosition0", "lightPosition0", 1, 1, 3, 32, 2, {0}},
        {"vs_lightPosition1", "lightPosition1", 1, 1, 3, 33, 2, {0}},
        {"vs_lightPosition2", "lightPosition2", 1, 1, 3, 34, 2, {0}},
        {"bitangentFlip", NULL, 1, 1, 1, -1, 0, {0}},
        {NULL, "surface_params", 1, 1, 6, -1, 0, {0}},
        {NULL, "surface_params2", 1, 1, 6, -1, 0, {0}},
        {NULL, "specular_params", 1, 1, 2, -1, 0, {0}},
        {NULL, "envmap_params", 1, 1, 6, -1, 0, {0}},
        {"vtf_kHeight", NULL, 1, 1, 5, -1, 0, {0}},
        {NULL, "vtf_kNormal", 1, 1, 6, -1, 0, {0}},
        {NULL, "gooch_params", 1, 1, 2, -1, 0, {0}},
        {"world", NULL, 4, 4, 1, 16, 0, {0}},
        {"vs_view", "view", 4, 4, 3, 12, 1, {0}},
        {"viewProj", NULL, 4, 4, 1, 0, 2, {0}},
        {"worldViewProj", NULL, 4, 4, 1, 20, 0, {0}},
        {"worldView", NULL, 4, 4, 1, 24, 0, {0}},
        {"motion", NULL, 4, 4, 1, 41, 0, {0}},
        {"waterTable", NULL, 32, 1, 1, -1, 0, {0}},
        {"skinMatrix", NULL, 32, 4, 1, -1, 0, {0}},
        {"blendShapesCount", NULL, 1, 1, 1, 55, 0, {0}},
        {"blendShapes", NULL, 16, 1, 1, -1, 0, {0}},
        {"blendShapes[0]", NULL, 1, 1, 1, 56, 0, {0}},
        {"blendShapes[1]", NULL, 1, 1, 1, 57, 0, {0}},
        {"blendShapes[2]", NULL, 1, 1, 1, 58, 0, {0}},
        {"blendShapes[3]", NULL, 1, 1, 1, 69, 0, {0}},
        {"blendShapes[4]", NULL, 1, 1, 1, 60, 0, {0}},
        {"blendShapes[5]", NULL, 1, 1, 1, 61, 0, {0}},
        {"blendShapes[6]", NULL, 1, 1, 1, 62, 0, {0}},
        {"blendShapes[7]", NULL, 1, 1, 1, 63, 0, {0}},
        {"vs_lightParams", "fs_lightParams", 11, 1, 3, 28, 1, {0}},
        {NULL, "layer0_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "layer1_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "layer2_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "layer3_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "specular_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "specular2_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "surface_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "surface2_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "detailSurface_sampler", 0, 0, 2, -1, 0, {0}},
        {"vertexFetch_sampler", NULL, 0, 0, 1, -1, 0, {0}},
        {NULL, "envmap_samplerCube", 0, 0, 2, -1, 0, {0}},
        {NULL, "envmap_samplerSphere", 0, 0, 2, -1, 0, {0}},
        {NULL, "ps2_shinemap_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "vtfNormal_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "fragmentUniforms_sampler", 0, 0, 2, -1, 0, {0}},
        {"layer0_diffuse", "layer0_diffuse", 1, 1, 6, -1, 0, {0}},
        {NULL, "layer1_diffuse", 1, 1, 6, -1, 0, {0}},
        {NULL, "layer2_diffuse", 1, 1, 6, -1, 0, {0}},
        {NULL, "layer3_diffuse", 1, 1, 6, -1, 0, {0}},
        {"layer_kOpacities", "layer_kOpacities", 1, 1, 6, -1, 0, {0}},
        {"kTint", NULL, 1, 1, 1, 40, 2, {0}},
        {NULL, "specular_specular", 1, 1, 6, -1, 0, {0}},
        {NULL, "specular2_specular", 1, 1, 6, -1, 0, {0}},
        {NULL, "refraction_color", 1, 1, 6, -1, 0, {0}},
        {NULL, "refraction_kIndex", 1, 1, 6, -1, 0, {0}},
        {NULL, "backBuffer_sampler", 0, 0, 2, -1, 0, {0}},
        {"vs_screenSize", "fs_screenSize", 1, 1, 3, 45, 1, {0}},
        {NULL, "time", 1, 1, 2, 46, 1, {0}},
        {"uvOffset0", NULL, 1, 1, 1, -1, 0, {0}},
        {"uvOffset1", NULL, 1, 1, 1, -1, 0, {0}},
        {"uvOffset2", NULL, 1, 1, 1, -1, 0, {0}},
        {"uvOffset3", NULL, 1, 1, 1, -1, 0, {0}},
        {NULL, "fog_color", 1, 1, 2, 47, 1, {0}},
        {"fog_params", NULL, 1, 1, 1, 48, 1, {0}},
        {"vs_projection_params", "fs_projection_params", 1, 1, 3, 49, 1, {0}},
        {"vs_frustum_params", "fs_frustum_params", 1, 1, 3, 50, 1, {0}},
        {NULL, "lego_params", 1, 1, 2, -1, 0, {0}},
        {"ps2ShineMtx", NULL, 4, 4, 1, 35, 1, {0}},
        {NULL, "noiseTexSize", 1, 1, 2, 64, 1, {0}},
        {NULL, "averageLightColor", 1, 1, 2, 0, 2, {0}},
        {NULL, "averageLightDir", 1, 1, 2, 1, 2, {0}},
        {"lightRotationMtx", NULL, 4, 4, 1, 67, 1, {0}},
        {"offsetTable", NULL, 8, 1, 1, 71, 0, {0}},
        {"vertexGroupStates", NULL, 32, 1, 1, 79, 0, {0}},
        {"fxAttributes", NULL, 1, 1, 1, -1, 0, {0}},
        {"dappleLimit", NULL, 1, 1, 1, -1, 0, {0}},
        {NULL, "diffenvmap_samplerCube", 0, 0, 2, -1, 0, {0}},
        {NULL, "carpaint_params", 1, 1, 2, -1, 0, {0}},
        {NULL, "carpaint_tints", 4, 1, 2, -1, 0, {0}},
        {"worldParams", NULL, 12, 4, 1, 16, 0, {0}},
        {"wind_sampler", NULL, 0, 0, 1, -1, 0, {0}},
        {"wind_params", NULL, 1, 1, 1, -1, 0, {0}},
        {"worldViewInverseTranspose", NULL, 4, 4, 1, 24, 1, {0}},
        {"vs_viewInverseTranspose", "fs_viewInverseTranspose", 4, 4, 3, 12, 1, {0}},
        {"worldCamPos", NULL, 1, 1, 1, 39, 0, {0}},
        {NULL, "edgelit_params", 1, 1, 2, -1, 0, {0}},
        {NULL, "fractal_params", 1, 1, 2, -1, 0, {0}},
        {NULL, "perm_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "permgrad_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "specularDirection", 1, 1, 2, 51, 2, {0}},
        {"lightmapOffset", NULL, 1, 1, 1, 52, 0, {0}},
        {NULL, "texAnimMap_sampler", 0, 0, 2, -1, 0, {0}},
        {NULL, "texAnimCurves_sampler", 0, 0, 2, -1, 0, {0}},
        {"shadowCastingObject", NULL, 1, 1, 1, 111, 0, {0}},
    };

    ShaderUniformRecord *NuShaderUniformGetByString(const char *name) {
        i32 i;
        for (i = 0; i < 100; ++i) {
            if ((ShaderUniformRecords[i].fragment_name != NULL && strcmp(ShaderUniformRecords[i].fragment_name, name) == 0) ||
                (ShaderUniformRecords[i].vertex_name != NULL && strcmp(ShaderUniformRecords[i].vertex_name, name) == 0)) {
                return &ShaderUniformRecords[i];
            }
        }
        return NULL;
    }
}

i32 PC_SHADER_MATERIAL_FILTER::HasVertexRaw() const {
    return (descriptor->vertex_format & 0x40000) != 0;
}

bool PC_SHADER_MATERIAL_FILTER::HasVertexSkin() const {
    return (descriptor->vertex_format & 0x30000) != 0 && (descriptor->vertex_format & 0x400000) == 0;
}

bool PC_SHADER_MATERIAL_FILTER::HasVertexSkinAlt() const {
    return (descriptor->vertex_format & 0x30000) != 0 && (descriptor->vertex_format & 0x400000) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasVertexGroup() const {
    return (descriptor->vertex_format & 0x80000) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasWaterCoefAmplitude() const {
    return (descriptor->vertex_format & 0x1000000) != 0;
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

i32 PC_SHADER_MATERIAL_FILTER::HasVertexPlant() const {
    return (descriptor->vertex_format & 0x2000000) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasPrelightFx() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_PRELIGHT_FX) != 0;
}

i32 PC_SHADER_MATERIAL_FILTER::HasGlowOutput() const {
    if (variant != 0) {
        return 0;
    }
    return (descriptor->layer_flags & PC_SHADER_LAYER_GLOW) != 0;
}
