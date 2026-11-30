#pragma once

#include "nu2api/nucore/common.h"

/* Defined in nu2api/nu3d/ShaderManager.h. */
#ifdef __cplusplus
class NuShaderObject;
#else
typedef struct NuShaderObject NuShaderObject;
#endif

struct numtl_s;

#ifdef __cplusplus
extern "C" {
#endif
    void PCShaderNativeUnInit(NuShaderObject *);

    typedef struct PC_SHADER_PARAMETER_LOCAL PC_SHADER_PARAMETER_LOCAL;

    struct PC_SHADER_PARAMETER_LOCAL { // size 0xc
        i16 register_index;            // 0x0
        u16 unknown_02;                // 0x2

        union { // size 0x4
            u32 metadata;

            struct {               // size 0x4
                u8 register_count; // 0x4
                u8 array_count;    // 0x5
                u8 semantic;       // 0x6
                u8 type_stage;     // 0x7
            };
        }; // 0x4

        PC_SHADER_PARAMETER_LOCAL *next; // 0x8
#ifdef __cplusplus
        void SetScalarValues(i32 first_element, i32 count, const f32 *values);
        void SetVectorValues(i32 first_element, i32 count, const f32 *values);
        void SetMatrixValues(i32 first_element, i32 count, const f32 *values);
        void SetTransposedMatrixValues(i32 first_element, i32 count, const f32 *values);
        void SetScalar(f32 value);
        void SetVector(const f32 *values);
        void SetVectorElement(i32 index, const f32 *values);
        void SetFloat2(const f32 *values);
        void SetFloat3(const f32 *values);
        void SetValues(i32 first_element, i32 count, const f32 *values);
        i32 GetRegisterIndex();
        PC_SHADER_PARAMETER_LOCAL *GetNext();
        void SetNext(PC_SHADER_PARAMETER_LOCAL *parameter);
        PC_SHADER_PARAMETER_LOCAL *fun_007421b0();
        void SetMatrixValue(i32 first_element, const f32 *values);
        void SetElementValues(i32 index, const f32 *values);
        i32 IsBound();
        void SetClassValues(i32 first_element, i32 count, const f32 *values);
#endif
    };

/* D3DX_CONSTANT_DESCRIPTION.class_kind and .type_kind: the D3DXPARAMETER_CLASS and D3DXPARAMETER_TYPE values
 * (d3dx9shader.h). */
#define D3DXPC_SCALAR 0
#define D3DXPC_VECTOR 1
#define D3DXPC_MATRIX_ROWS 2
#define D3DXPC_MATRIX_COLUMNS 3
#define D3DXPT_FLOAT 3
#define D3DXPT_SAMPLER 10
#define D3DXPT_SAMPLER1D 11
#define D3DXPT_SAMPLER2D 12
#define D3DXPT_SAMPLER3D 13
#define D3DXPT_SAMPLERCUBE 14

    typedef struct D3DX_CONSTANT_DESCRIPTION { // size 0x30
        const char *name;                      // 0x00
        i32 register_set;                      // 0x04
        UINT register_index;                   // 0x08
        UINT register_count;                   // 0x0c
        i32 class_kind;                        // 0x10
        i32 type_kind;                         // 0x14
        UINT rows;                             // 0x18
        UINT columns;                          // 0x1c
        UINT elements;                         // 0x20
        UINT struct_members;                   // 0x24
        UINT bytes;                            // 0x28
        const void *default_value;             // 0x2c
    } D3DX_CONSTANT_DESCRIPTION;

#ifdef __cplusplus
    // The D3DX constant table interface as d3dx9shader.h declares it for C++.
    struct ID3DXConstantTable {
        virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0;                               // 0x00
        virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                                             // 0x04
        virtual ULONG STDMETHODCALLTYPE Release() = 0;                                                            // 0x08
        virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;                                                   // 0x0c
        virtual DWORD STDMETHODCALLTYPE GetBufferSize() = 0;                                                      // 0x10
        virtual HRESULT STDMETHODCALLTYPE GetDesc(void *) = 0;                                                    // 0x14
        virtual HRESULT STDMETHODCALLTYPE GetConstantDesc(const char *, D3DX_CONSTANT_DESCRIPTION *, UINT *) = 0; // 0x18
        virtual UINT STDMETHODCALLTYPE GetSamplerIndex(const char *) = 0;                                         // 0x1c
        virtual const char *STDMETHODCALLTYPE GetConstant(const char *, UINT) = 0;                                // 0x20
        virtual const char *STDMETHODCALLTYPE GetConstantByName(const char *, const char *) = 0;                  // 0x24
    };
#else
typedef struct D3DX_CONSTANT_TABLE_METHODS {                                         // size 0x28
    HRESULT(__stdcall *query_interface)(ID3DXConstantTable *, const IID *, void **); // 0x00
    ULONG(__stdcall *add_ref)(ID3DXConstantTable *);                                 // 0x04
    ULONG(__stdcall *release)(ID3DXConstantTable *);                                 // 0x08
    void *(__stdcall *get_buffer_pointer)(ID3DXConstantTable *);                     // 0x0c
    DWORD(__stdcall *get_buffer_size)(ID3DXConstantTable *);                         // 0x10
    HRESULT(__stdcall *get_description)(ID3DXConstantTable *, void *);               // 0x14
    HRESULT(__stdcall *get_constant_description)                                     // 0x18
    (ID3DXConstantTable *, const char *, D3DX_CONSTANT_DESCRIPTION *, UINT *);
    UINT(__stdcall *get_sampler_index)(ID3DXConstantTable *, const char *);                          // 0x1c
    const char *(__stdcall *get_constant)(ID3DXConstantTable *, const char *, UINT);                 // 0x20
    const char *(__stdcall *get_constant_by_name)(ID3DXConstantTable *, const char *, const char *); // 0x24
} D3DX_CONSTANT_TABLE_METHODS;

struct ID3DXConstantTable {
    const D3DX_CONSTANT_TABLE_METHODS *methods;
};
#endif

    extern const f32 PCSamplerBiasMinimum;
    extern const f32 PCSamplerBiasMaximum;
    extern f32 PCShaderMaterialSamplerBiasOffset;
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
    void PCShaderProbeHLSLConstants(NuShaderObject *, ID3DXConstantTable *, ID3DXConstantTable *);
    void PCShaderObjectInitHLSLPc(NuShaderObject *, const u32 *, i32, const char *, i32, const char *, i32, i32);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
    void PCShaderSetMaterialParameters(NuShaderObject *, struct numtl_s *);
#ifdef __cplusplus
}
#endif
