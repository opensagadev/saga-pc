#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nushaderobject.h"
#include "nu2api/nu3d/nushaderobjectbase.h"

/* NUSHADERMTLDESC.layer_flags, named after the shader definitions each bit selects when the shader source
 * is built (shader_compiler.cpp) and the filter's Has* tests (nushadermanager.cpp). */
#define PC_SHADER_LAYER_NORMAL_MAP 0x1             /* SURFACE_NORMAL_MAP */
#define PC_SHADER_LAYER_PARALLAX_MAP 0x2           /* SURFACE_PARALLAX_MAP */
#define PC_SHADER_LAYER_FRESNEL 0x4                /* FRESNEL_STAGE */
#define PC_SHADER_LAYER_PHONG 0x8                  /* LIGHTING_PHONG */
#define PC_SHADER_LAYER_ANISO 0x10                 /* LIGHTING_ANISO */
#define PC_SHADER_LAYER_ENVMAP_CUBE 0x20           /* ENVMAP_CUBE */
#define PC_SHADER_LAYER_LAYER1 0x40                /* blend layer 1 */
#define PC_SHADER_LAYER_LAYER2 0x80                /* blend layer 2 */
#define PC_SHADER_LAYER_LAYER3 0x100               /* blend layer 3 */
#define PC_SHADER_LAYER_WATER 0x200                /* VERTEX_TRANSFORM_WATER, REFRACTION_WATER */
#define PC_SHADER_LAYER_REFRACTION 0x400           /* REFRACTION_STAGE */
#define PC_SHADER_LAYER_VARIANT 0x1000             /* set for every variant filter */
#define PC_SHADER_LAYER_VERTEX_DISPLACEMENT 0x2000 /* VERTEX_FETCH_DISPLACEMENT */
#define PC_SHADER_LAYER_VTF_NORMAL_MAP 0x4000      /* VTF_SURFACE_NORMAL_MAP */
#define PC_SHADER_LAYER_SHINEMAP 0x8000            /* PS2_SHINEMAP */
#define PC_SHADER_LAYER_GLOW 0x10000               /* GLOW_OUTPUT */
#define PC_SHADER_LAYER_GOOCH 0x20000              /* LIGHTING_GOOCH */
#define PC_SHADER_LAYER_ENVMAP_LIGHTING 0x80000    /* LIGHTING_ENVMAP */
#define PC_SHADER_LAYER_REFLECTIVITY2 0x100000     /* REFLECTIVITY_STAGE2 */
#define PC_SHADER_LAYER_DAPPLE 0x200000            /* DAPPLE */
#define PC_SHADER_LAYER_WIND 0x400000              /* WIND */
#define PC_SHADER_LAYER_ANISO_FLIP 0x2000000       /* ANISO_FLIP */
#define PC_SHADER_LAYER_EDGE_LIGHTING 0x8000000    /* EDGE_LIGHTING */
#define PC_SHADER_LAYER_FRACTAL 0x10000000         /* FRACTAL */
#define PC_SHADER_LAYER_REFRACTED_GLASS 0x20000000 /* VERTEX_TRANSFORM_REFRACTED_GLASS, REFRACTION_GLASS */
#define PC_SHADER_LAYER_LEGO 0x40000000            /* LEGO */
#define PC_SHADER_LAYER_PRELIGHT_FX 0x80000000     /* PRELIGHT_FX */

/* One layer bit of a filter's descriptor as 0 or 1; always 0 for a variant (shadow) filter. */
#define PC_SHADER_FILTER_LAYER_BIT(filter, bit) (u8)((filter)->variant == 0 ? ((filter)->descriptor->layer_flags >> (bit)) & 1 : 0)

/* Shader uniform semantics: the index of a uniform in ShaderUniformRecords, named after its record's vertex or
 * fragment name (without vs_/fs_), as NuShaderManagerSetfv, NuShaderObjectSetElementsfv and the material update take it. */
#define SHADER_UNIFORM_AMBIENT_COLOR 0
#define SHADER_UNIFORM_SCENE_AMBIENT_COLOR 1
#define SHADER_UNIFORM_INCANDESCENT_GLOW 2
#define SHADER_UNIFORM_LIGHT_COLOR0 3
#define SHADER_UNIFORM_LIGHT_COLOR1 4
#define SHADER_UNIFORM_LIGHT_COLOR2 5
#define SHADER_UNIFORM_LIGHT_POSITION0 6
#define SHADER_UNIFORM_LIGHT_POSITION1 7
#define SHADER_UNIFORM_LIGHT_POSITION2 8
#define SHADER_UNIFORM_BITANGENT_FLIP 9
#define SHADER_UNIFORM_SURFACE_PARAMS 10
#define SHADER_UNIFORM_SURFACE_PARAMS2 11
#define SHADER_UNIFORM_SPECULAR_PARAMS 12
#define SHADER_UNIFORM_ENVMAP_PARAMS 13
#define SHADER_UNIFORM_VTF_K_HEIGHT 14
#define SHADER_UNIFORM_VTF_K_NORMAL 15
#define SHADER_UNIFORM_GOOCH_PARAMS 16
#define SHADER_UNIFORM_WORLD 17
#define SHADER_UNIFORM_VIEW_MATRIX 18
#define SHADER_UNIFORM_VIEW_PROJ 19
#define SHADER_UNIFORM_WORLD_VIEW_PROJ 20
#define SHADER_UNIFORM_WORLD_VIEW_MATRIX 21
#define SHADER_UNIFORM_MOTION 22
#define SHADER_UNIFORM_WATER_TABLE 23
#define SHADER_UNIFORM_SKIN_MATRIX 24
#define SHADER_UNIFORM_BLEND_SHAPES_COUNT 25
#define SHADER_UNIFORM_BLEND_SHAPES 26
#define SHADER_UNIFORM_BLEND_SHAPES_0 27
#define SHADER_UNIFORM_BLEND_SHAPES_1 28
#define SHADER_UNIFORM_BLEND_SHAPES_2 29
#define SHADER_UNIFORM_BLEND_SHAPES_3 30
#define SHADER_UNIFORM_BLEND_SHAPES_4 31
#define SHADER_UNIFORM_BLEND_SHAPES_5 32
#define SHADER_UNIFORM_BLEND_SHAPES_6 33
#define SHADER_UNIFORM_BLEND_SHAPES_7 34
#define SHADER_UNIFORM_LIGHT_PARAMS 35
#define SHADER_UNIFORM_LAYER0_SAMPLER 36
#define SHADER_UNIFORM_LAYER1_SAMPLER 37
#define SHADER_UNIFORM_LAYER2_SAMPLER 38
#define SHADER_UNIFORM_LAYER3_SAMPLER 39
#define SHADER_UNIFORM_SPECULAR_SAMPLER 40
#define SHADER_UNIFORM_SPECULAR2_SAMPLER 41
#define SHADER_UNIFORM_SURFACE_SAMPLER 42
#define SHADER_UNIFORM_SURFACE2_SAMPLER 43
#define SHADER_UNIFORM_DETAIL_SURFACE_SAMPLER 44
#define SHADER_UNIFORM_VERTEX_FETCH_SAMPLER 45
#define SHADER_UNIFORM_ENVMAP_SAMPLER_CUBE 46
#define SHADER_UNIFORM_ENVMAP_SAMPLER_SPHERE 47
#define SHADER_UNIFORM_PS2_SHINEMAP_SAMPLER 48
#define SHADER_UNIFORM_VTF_NORMAL_SAMPLER 49
#define SHADER_UNIFORM_FRAGMENT_UNIFORMS_SAMPLER 50
#define SHADER_UNIFORM_LAYER0_DIFFUSE 51
#define SHADER_UNIFORM_LAYER1_DIFFUSE 52
#define SHADER_UNIFORM_LAYER2_DIFFUSE 53
#define SHADER_UNIFORM_LAYER3_DIFFUSE 54
#define SHADER_UNIFORM_LAYER_K_OPACITIES 55
#define SHADER_UNIFORM_K_TINT 56
#define SHADER_UNIFORM_SPECULAR_SPECULAR 57
#define SHADER_UNIFORM_SPECULAR2_SPECULAR 58
#define SHADER_UNIFORM_REFRACTION_COLOR 59
#define SHADER_UNIFORM_REFRACTION_K_INDEX 60
#define SHADER_UNIFORM_BACK_BUFFER_SAMPLER 61
#define SHADER_UNIFORM_SCREEN_SIZE 62
#define SHADER_UNIFORM_TIME 63
#define SHADER_UNIFORM_UV_OFFSET0 64
#define SHADER_UNIFORM_UV_OFFSET1 65
#define SHADER_UNIFORM_UV_OFFSET2 66
#define SHADER_UNIFORM_UV_OFFSET3 67
#define SHADER_UNIFORM_FOG_COLOR 68
#define SHADER_UNIFORM_FOG_PARAMS 69
#define SHADER_UNIFORM_PROJECTION_PARAMS 70
#define SHADER_UNIFORM_FRUSTUM_PARAMS 71
#define SHADER_UNIFORM_LEGO_PARAMS 72
#define SHADER_UNIFORM_PS2_SHINE_MTX 73
#define SHADER_UNIFORM_NOISE_TEX_SIZE 74
#define SHADER_UNIFORM_AVERAGE_LIGHT_COLOR 75
#define SHADER_UNIFORM_AVERAGE_LIGHT_DIR 76
#define SHADER_UNIFORM_LIGHT_ROTATION_MTX 77
#define SHADER_UNIFORM_OFFSET_TABLE 78
#define SHADER_UNIFORM_VERTEX_GROUP_STATES 79
#define SHADER_UNIFORM_FX_ATTRIBUTES 80
#define SHADER_UNIFORM_DAPPLE_LIMIT 81
#define SHADER_UNIFORM_DIFFENVMAP_SAMPLER_CUBE 82
#define SHADER_UNIFORM_CARPAINT_PARAMS 83
#define SHADER_UNIFORM_CARPAINT_TINTS 84
#define SHADER_UNIFORM_WORLD_PARAMS 85
#define SHADER_UNIFORM_WIND_SAMPLER 86
#define SHADER_UNIFORM_WIND_PARAMS 87
#define SHADER_UNIFORM_WORLD_VIEW_INVERSE_TRANSPOSE 88
#define SHADER_UNIFORM_VIEW_INVERSE_TRANSPOSE 89
#define SHADER_UNIFORM_WORLD_CAM_POS 90
#define SHADER_UNIFORM_EDGELIT_PARAMS 91
#define SHADER_UNIFORM_FRACTAL_PARAMS 92
#define SHADER_UNIFORM_PERM_SAMPLER 93
#define SHADER_UNIFORM_PERMGRAD_SAMPLER 94
#define SHADER_UNIFORM_SPECULAR_DIRECTION 95
#define SHADER_UNIFORM_LIGHTMAP_OFFSET 96
#define SHADER_UNIFORM_TEX_ANIM_MAP_SAMPLER 97
#define SHADER_UNIFORM_TEX_ANIM_CURVES_SAMPLER 98
#define SHADER_UNIFORM_SHADOW_CASTING_OBJECT 99

struct PC_SHADER_LAYER_WORD;

#ifdef __cplusplus
struct PC_SHADER_MATERIAL_FILTER {
    const NUSHADERMTLDESC *descriptor;
    const NUMTL *material;
    i32 flags;
    i32 variant;
    i32 first_path;
    i32 deferred_path;
    i32 second_path;
    i32 layer_count;
    i32 parameter;

    bool IsVariant() const;

    i32 GetLayerCount() const;

    PC_SHADER_MATERIAL_FILTER(const NUSHADERMTLDESC *descriptor, i32 flags, i32 parameter);

    PC_SHADER_MATERIAL_FILTER(const NUSHADERMTLDESC *desc, const NUMTL *material, i32 flags, i32 variant) {
        Initialize(desc, material, flags, variant);
    }

    void Initialize(const NUSHADERMTLDESC *, const NUMTL *, i32, i32);
    bool UnfilteredHasLayer(i32) const;
    bool HasDiffuse(i32) const;
    bool HasLayer(i32) const;
    u32 GetVertexFlags() const;
    u8 HasTexCoordSets(i32 count) const;
    bool HasLayerVertexFlag8(i32 layer) const;
    bool HasVertexSkin() const;
    bool HasVertexSkinAlt() const;
    u8 HasAnisoFlip() const;
    u8 HasPhongLighting() const;
    u8 HasLayerFlag2() const;
    u8 HasLayerFlag5() const;
    i32 HasLayerFlags5And15() const;
    u8 HasLayerFlag15() const;
    u8 HasLayerFlag10() const;
    u8 HasLayerFlag21() const;
    u8 HasLayerFlag4() const;
    bool HasNoExtraLayer() const;
    u8 HasLayerFlag17() const;
    u8 HasLayerFlag19() const;
    bool HasNoExtraLighting() const;
    u8 HasLayerFlag18() const;
    u8 HasLayerFlag30() const;
    u8 HasLayerFlag9() const;
    u8 HasLayerFlag29() const;
    u8 HasUnfilteredLayerFlag22() const;
    i32 IsVariantOrLayerFlag12() const;
    bool LacksVariantAndLayerFlag12() const;
    u8 HasLayerFlag28() const;
    u8 HasLayerFlag27() const;
    u8 HasSelector0() const;
    u8 HasSelector1() const;
    const NUSHADERMTLDESC *GetDescriptor() const;
    const NUMTL *GetMaterial() const;
    bool HasBaseLayer() const;
    u8 HasSpecular() const;
    bool HasBaseLighting() const;
    i32 HasFirstPath() const;
    i32 HasDeferredPath() const;
    u8 HasLayerFlag20() const;
    u8 HasLayerFlag1() const;
    u8 HasNormalLayer1() const;
    u8 HasLayerFlag0() const;
    u8 HasNormalLayer0() const;
    u8 HasLayerFlag14() const;
    u8 HasLayerFlag13() const;
    bool HasFlag31With23() const;
    bool HasFlag31Without23() const;
    i32 HasSecondPath() const;
    bool HasExtraTexture() const;
    bool HasEnvironmentTexture() const;
    PC_SHADER_LAYER_WORD GetLayerWord() const;
    u8 HasSurfaceLayerAbove() const;
    u8 HasSurfaceLayerAtOrBelow() const;
    u8 HasVertexRaw() const;
    u8 HasVertexGroup() const;
    u8 HasWaterCoefAmplitude() const;
    bool HasShadowSet() const;
    i32 HasShadowSetLayer(i32 layer) const;
    i32 IsBaseVariant() const;
    u8 HasVertexPlant() const;
    u8 HasPrelightFx() const;
    u8 HasGlowOutput() const;
};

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
typedef struct PC_SHADER_MATERIAL_FILTER PC_SHADER_MATERIAL_FILTER;

struct PC_SHADER_MATERIAL_FILTER;
struct PC_TEXTURE_RESOURCE;

#ifdef __cplusplus
// IDirect3DVertexShader9 as d3d9.h declares it for C++, methods in table order.
struct IDirect3DVertexShader9 {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0; // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                               // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                              // 0x08
    virtual HRESULT STDMETHODCALLTYPE GetDevice(struct PC_D3D9_DEVICE **) = 0;  // 0x0c
    virtual HRESULT STDMETHODCALLTYPE GetFunction(void *, u32 *) = 0;           // 0x10
};

// IDirect3DPixelShader9 as d3d9.h declares it for C++, methods in table order.
struct IDirect3DPixelShader9 {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0; // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                               // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                              // 0x08
    virtual HRESULT STDMETHODCALLTYPE GetDevice(struct PC_D3D9_DEVICE **) = 0;  // 0x0c
    virtual HRESULT STDMETHODCALLTYPE GetFunction(void *, u32 *) = 0;           // 0x10
};
#endif

#ifdef __cplusplus
extern "C" {
#endif
    void NuShaderObjectKeyGenerate4(u32 *, struct PC_SHADER_LAYER_WORD);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus

class NuShaderObject { // size 0x4d8
  public:
    NuShaderObject();

    ~NuShaderObject();

    i32 marker;                                   // 0x000
    i32 ref_count;                                // 0x004
    u32 key;                                      // 0x008
    u32 base_state;                               // 0x00c
    PC_SHADER_PARAMETER_LOCAL *active_parameters; // 0x010
    i32 version;                                  // 0x014
    u32 compiled_state;                           // 0x018
    PC_SHADER_PARAMETER_LOCAL parameters[100];    // 0x01c
    struct IDirect3DVertexShader9 *vertex_shader; // 0x4cc
    struct IDirect3DPixelShader9 *pixel_shader;   // 0x4d0
    u32 stage_flags;                              // 0x4d4

    void ShaderUnInit();
    bool HasMarker() const;
    void BindShaders();
    void UnbindShaders();
    void IncRefCount();
    void DecRefCount();
    i32 GetRefCount() const;
    u32 *GetKeyAddress();
    void InitHLSL(const u32 *key, i32 index, const char *vertex_source, i32 vertex_length, const char *pixel_source, i32 pixel_length,
                  i32 version);
    i32 GetMarker();
};

template <class T> class ShaderManagerTemplate {
  public:
    ShaderManagerTemplate();
    virtual ~ShaderManagerTemplate();
    virtual bool CreateShader(const struct PC_SHADER_MATERIAL_FILTER *, bool, NuShaderObject *, i32);
    virtual void AdaptDescriptor(const NUSHADERMTLDESC *, const NUMTL *);
    T slots[400];
    i32 last_allocated;
    NuShaderObject *bound_slot;
    void LoadCompiledShaders(char *, VARIPTR *, VARIPTR);
    void ReleaseShader(T *slot);
    void DestroyShaders();
    void SetCurrentShader(T *slot);
    T *GetCurrentShader();
    T *GetShader(u32 index);
    void BindShader(T *slot);
    static void SetShininessFactor(f32 shininess);
    static f32 GetShininessFactor();
    T *FindShader(const struct ShaderObjectKey &key);
    NuShaderObject *AllocateSlot(i32 *index);
    NuShaderObject *Retrieve(const NUSHADERMTLDESC *, const NUMTL *, i32, i32, bool);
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

/* With T = NuShaderObject (0x4d8 bytes): slots at 0x4, last_allocated at 0x79184, bound_slot at 0x79188, size 0x7918c. */
#else
/* NuShaderObject as C sees it: the members of the class without its constructor and methods. */
struct NuShaderObject {                           // size 0x4d8
    i32 marker;                                   // 0x000
    i32 ref_count;                                // 0x004
    u32 key;                                      // 0x008
    u32 base_state;                               // 0x00c
    PC_SHADER_PARAMETER_LOCAL *active_parameters; // 0x010
    i32 version;                                  // 0x014
    u32 compiled_state;                           // 0x018
    PC_SHADER_PARAMETER_LOCAL parameters[100];    // 0x01c
    struct IDirect3DVertexShader9 *vertex_shader; // 0x4cc
    struct IDirect3DPixelShader9 *pixel_shader;   // 0x4d0
    u32 stage_flags;                              // 0x4d4
};
#endif
