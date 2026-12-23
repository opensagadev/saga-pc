#pragma once

#include <windows.h>
#include <objbase.h>

typedef DWORD D3DCOLOR;
typedef struct _D3DXMACRO D3DXMACRO;
typedef struct _D3DXIMAGE_INFO D3DXIMAGE_INFO;
#ifdef __cplusplus
typedef struct D3DXMATRIX D3DXMATRIX;
typedef struct D3DXVECTOR3 D3DXVECTOR3;
#else
typedef struct _D3DMATRIX D3DXMATRIX;
typedef struct _D3DVECTOR D3DXVECTOR3;
#endif
typedef struct IDirect3D9 IDirect3D9;
typedef struct IDirect3DDevice9 IDirect3DDevice9;
typedef struct IDirect3DCubeTexture9 IDirect3DCubeTexture9;
typedef struct IDirect3DTexture9 IDirect3DTexture9;
typedef struct IDirect3DSurface9 IDirect3DSurface9;
typedef struct IDirect3DVertexShader9 IDirect3DVertexShader9;
typedef struct IDirect3DPixelShader9 IDirect3DPixelShader9;
typedef struct ID3DXInclude ID3DXInclude;
typedef struct ID3DXEffectPool ID3DXEffectPool;
typedef struct ID3DXEffect ID3DXEffect;
typedef struct ID3DXBuffer ID3DXBuffer;
typedef struct ID3DXFont ID3DXFont;
typedef struct ID3DXRenderToSurface ID3DXRenderToSurface;
typedef struct ID3DXEffectCompiler ID3DXEffectCompiler;
typedef struct ID3DXConstantTable ID3DXConstantTable;
typedef struct IDirectSound8 IDirectSound8;
typedef struct IDirectSound8 *LPDIRECTSOUND8;
typedef struct IDirectSoundBuffer IDirectSoundBuffer;
typedef struct IDirectSound3DBuffer IDirectSound3DBuffer;

typedef void *DSOUND_OPAQUE_METHOD;

typedef struct PC_DS_CAPS { // size 0x60
    DWORD size;             // 0x00
    DWORD remaining[23];    // 0x04
} PC_DS_CAPS;

typedef struct PC_DS_BUFFER_DESC { // size 0x24
    DWORD size;                    // 0x00
    DWORD flags;                   // 0x04
    DWORD bytes;                   // 0x08
    DWORD reserved;                // 0x0c
    WAVEFORMATEX *format;          // 0x10
    GUID algorithm;                // 0x14
} PC_DS_BUFFER_DESC;

#ifdef __cplusplus
// DirectSound's COM interfaces as dsound.h declares them for C++. Methods the game never calls keep their slot
// with pointer arguments left untyped.
struct IDirectSound8 {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) = 0;                                                 // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                                                          // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                                                                         // 0x08
    virtual HRESULT STDMETHODCALLTYPE CreateSoundBuffer(const PC_DS_BUFFER_DESC *, IDirectSoundBuffer **, IUnknown *) = 0; // 0x0c
    virtual HRESULT STDMETHODCALLTYPE GetCaps(PC_DS_CAPS *) = 0;                                                           // 0x10
    virtual HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(IDirectSoundBuffer *, IDirectSoundBuffer **) = 0;               // 0x14
    virtual HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) = 0;                                                // 0x18
    virtual HRESULT STDMETHODCALLTYPE Compact() = 0;                                                                       // 0x1c
    virtual HRESULT STDMETHODCALLTYPE GetSpeakerConfig(DWORD *) = 0;                                                       // 0x20
};

struct IDirectSoundBuffer {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) = 0;                               // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                                        // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                                                       // 0x08
    virtual HRESULT STDMETHODCALLTYPE GetCaps(void *) = 0;                                               // 0x0c
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPosition(DWORD *, DWORD *) = 0;                          // 0x10
    virtual HRESULT STDMETHODCALLTYPE GetFormat(WAVEFORMATEX *, DWORD, DWORD *) = 0;                     // 0x14
    virtual HRESULT STDMETHODCALLTYPE GetVolume(LONG *) = 0;                                             // 0x18
    virtual HRESULT STDMETHODCALLTYPE GetPan(LONG *) = 0;                                                // 0x1c
    virtual HRESULT STDMETHODCALLTYPE GetFrequency(DWORD *) = 0;                                         // 0x20
    virtual HRESULT STDMETHODCALLTYPE GetStatus(DWORD *) = 0;                                            // 0x24
    virtual HRESULT STDMETHODCALLTYPE Initialize(IDirectSound8 *, const PC_DS_BUFFER_DESC *) = 0;        // 0x28
    virtual HRESULT STDMETHODCALLTYPE Lock(DWORD, DWORD, void **, DWORD *, void **, DWORD *, DWORD) = 0; // 0x2c
    virtual HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD) = 0;                                     // 0x30
    virtual HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD) = 0;                                     // 0x34
    virtual HRESULT STDMETHODCALLTYPE SetFormat(const WAVEFORMATEX *) = 0;                               // 0x38
    virtual HRESULT STDMETHODCALLTYPE SetVolume(LONG) = 0;                                               // 0x3c
    virtual HRESULT STDMETHODCALLTYPE SetPan(LONG) = 0;                                                  // 0x40
    virtual HRESULT STDMETHODCALLTYPE SetFrequency(DWORD) = 0;                                           // 0x44
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;                                                        // 0x48
    virtual HRESULT STDMETHODCALLTYPE Unlock(void *, DWORD, void *, DWORD) = 0;                          // 0x4c
    virtual HRESULT STDMETHODCALLTYPE Restore() = 0;                                                     // 0x50
};

struct IDirectSound3DBuffer {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) = 0;                // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                         // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                                        // 0x08
    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(void *) = 0;                       // 0x0c
    virtual HRESULT STDMETHODCALLTYPE GetConeAngles(DWORD *, DWORD *) = 0;                // 0x10
    virtual HRESULT STDMETHODCALLTYPE GetConeOrientation(void *) = 0;                     // 0x14
    virtual HRESULT STDMETHODCALLTYPE GetConeOutsideVolume(LONG *) = 0;                   // 0x18
    virtual HRESULT STDMETHODCALLTYPE GetMaxDistance(float *) = 0;                        // 0x1c
    virtual HRESULT STDMETHODCALLTYPE GetMinDistance(float *) = 0;                        // 0x20
    virtual HRESULT STDMETHODCALLTYPE GetMode(DWORD *) = 0;                               // 0x24
    virtual HRESULT STDMETHODCALLTYPE GetPosition(void *) = 0;                            // 0x28
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(void *) = 0;                            // 0x2c
    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(const void *, DWORD) = 0;          // 0x30
    virtual HRESULT STDMETHODCALLTYPE SetConeAngles(DWORD, DWORD, DWORD) = 0;             // 0x34
    virtual HRESULT STDMETHODCALLTYPE SetConeOrientation(float, float, float, DWORD) = 0; // 0x38
    virtual HRESULT STDMETHODCALLTYPE SetConeOutsideVolume(LONG, DWORD) = 0;              // 0x3c
    virtual HRESULT STDMETHODCALLTYPE SetMaxDistance(float, DWORD) = 0;                   // 0x40
    virtual HRESULT STDMETHODCALLTYPE SetMinDistance(float, DWORD) = 0;                   // 0x44
    virtual HRESULT STDMETHODCALLTYPE SetMode(DWORD, DWORD) = 0;                          // 0x48
    virtual HRESULT STDMETHODCALLTYPE SetPosition(float, float, float, DWORD) = 0;        // 0x4c
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(float, float, float, DWORD) = 0;        // 0x50
};
#endif

#ifdef __cplusplus
// ID3DXBaseEffect as d3dx9effect.h declares it for C++, methods in table order; a handle is a name string.
struct ID3DXBaseEffect {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0;                                    // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                                                  // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                                                                 // 0x08
    virtual HRESULT STDMETHODCALLTYPE GetDesc(void *) = 0;                                                         // 0x0c
    virtual HRESULT STDMETHODCALLTYPE GetParameterDesc(const char *, void *) = 0;                                  // 0x10
    virtual HRESULT STDMETHODCALLTYPE GetTechniqueDesc(const char *, void *) = 0;                                  // 0x14
    virtual HRESULT STDMETHODCALLTYPE GetPassDesc(const char *, void *) = 0;                                       // 0x18
    virtual HRESULT STDMETHODCALLTYPE GetFunctionDesc(const char *, void *) = 0;                                   // 0x1c
    virtual const char *STDMETHODCALLTYPE GetParameter(const char *, UINT) = 0;                                    // 0x20
    virtual const char *STDMETHODCALLTYPE GetParameterByName(const char *, const char *) = 0;                      // 0x24
    virtual const char *STDMETHODCALLTYPE GetParameterBySemantic(const char *, const char *) = 0;                  // 0x28
    virtual const char *STDMETHODCALLTYPE GetParameterElement(const char *, UINT) = 0;                             // 0x2c
    virtual const char *STDMETHODCALLTYPE GetTechnique(UINT) = 0;                                                  // 0x30
    virtual const char *STDMETHODCALLTYPE GetTechniqueByName(const char *) = 0;                                    // 0x34
    virtual const char *STDMETHODCALLTYPE GetPass(const char *, UINT) = 0;                                         // 0x38
    virtual const char *STDMETHODCALLTYPE GetPassByName(const char *, const char *) = 0;                           // 0x3c
    virtual const char *STDMETHODCALLTYPE GetFunction(UINT) = 0;                                                   // 0x40
    virtual const char *STDMETHODCALLTYPE GetFunctionByName(const char *) = 0;                                     // 0x44
    virtual const char *STDMETHODCALLTYPE GetAnnotation(const char *, UINT) = 0;                                   // 0x48
    virtual const char *STDMETHODCALLTYPE GetAnnotationByName(const char *, const char *) = 0;                     // 0x4c
    virtual HRESULT STDMETHODCALLTYPE SetValue(const char *, const void *, UINT) = 0;                              // 0x50
    virtual HRESULT STDMETHODCALLTYPE GetValue(const char *, void *, UINT) = 0;                                    // 0x54
    virtual HRESULT STDMETHODCALLTYPE SetBool(const char *, BOOL) = 0;                                             // 0x58
    virtual HRESULT STDMETHODCALLTYPE GetBool(const char *, BOOL *) = 0;                                           // 0x5c
    virtual HRESULT STDMETHODCALLTYPE SetBoolArray(const char *, const BOOL *, UINT) = 0;                          // 0x60
    virtual HRESULT STDMETHODCALLTYPE GetBoolArray(const char *, BOOL *, UINT) = 0;                                // 0x64
    virtual HRESULT STDMETHODCALLTYPE SetInt(const char *, INT) = 0;                                               // 0x68
    virtual HRESULT STDMETHODCALLTYPE GetInt(const char *, INT *) = 0;                                             // 0x6c
    virtual HRESULT STDMETHODCALLTYPE SetIntArray(const char *, const INT *, UINT) = 0;                            // 0x70
    virtual HRESULT STDMETHODCALLTYPE GetIntArray(const char *, INT *, UINT) = 0;                                  // 0x74
    virtual HRESULT STDMETHODCALLTYPE SetFloat(const char *, FLOAT) = 0;                                           // 0x78
    virtual HRESULT STDMETHODCALLTYPE GetFloat(const char *, FLOAT *) = 0;                                         // 0x7c
    virtual HRESULT STDMETHODCALLTYPE SetFloatArray(const char *, const FLOAT *, UINT) = 0;                        // 0x80
    virtual HRESULT STDMETHODCALLTYPE GetFloatArray(const char *, FLOAT *, UINT) = 0;                              // 0x84
    virtual HRESULT STDMETHODCALLTYPE SetVector(const char *, const struct NUVEC4 *) = 0;                          // 0x88
    virtual HRESULT STDMETHODCALLTYPE GetVector(const char *, struct NUVEC4 *) = 0;                                // 0x8c
    virtual HRESULT STDMETHODCALLTYPE SetVectorArray(const char *, const struct NUVEC4 *, UINT) = 0;               // 0x90
    virtual HRESULT STDMETHODCALLTYPE GetVectorArray(const char *, struct NUVEC4 *, UINT) = 0;                     // 0x94
    virtual HRESULT STDMETHODCALLTYPE SetMatrix(const char *, const D3DXMATRIX *) = 0;                             // 0x98
    virtual HRESULT STDMETHODCALLTYPE GetMatrix(const char *, D3DXMATRIX *) = 0;                                   // 0x9c
    virtual HRESULT STDMETHODCALLTYPE SetMatrixArray(const char *, const D3DXMATRIX *, UINT) = 0;                  // 0xa0
    virtual HRESULT STDMETHODCALLTYPE GetMatrixArray(const char *, D3DXMATRIX *, UINT) = 0;                        // 0xa4
    virtual HRESULT STDMETHODCALLTYPE SetMatrixPointerArray(const char *, const D3DXMATRIX **, UINT) = 0;          // 0xa8
    virtual HRESULT STDMETHODCALLTYPE GetMatrixPointerArray(const char *, D3DXMATRIX **, UINT) = 0;                // 0xac
    virtual HRESULT STDMETHODCALLTYPE SetMatrixTranspose(const char *, const D3DXMATRIX *) = 0;                    // 0xb0
    virtual HRESULT STDMETHODCALLTYPE GetMatrixTranspose(const char *, D3DXMATRIX *) = 0;                          // 0xb4
    virtual HRESULT STDMETHODCALLTYPE SetMatrixTransposeArray(const char *, const D3DXMATRIX *, UINT) = 0;         // 0xb8
    virtual HRESULT STDMETHODCALLTYPE GetMatrixTransposeArray(const char *, D3DXMATRIX *, UINT) = 0;               // 0xbc
    virtual HRESULT STDMETHODCALLTYPE SetMatrixTransposePointerArray(const char *, const D3DXMATRIX **, UINT) = 0; // 0xc0
    virtual HRESULT STDMETHODCALLTYPE GetMatrixTransposePointerArray(const char *, D3DXMATRIX **, UINT) = 0;       // 0xc4
    virtual HRESULT STDMETHODCALLTYPE SetString(const char *, const char *) = 0;                                   // 0xc8
    virtual HRESULT STDMETHODCALLTYPE GetString(const char *, const char **) = 0;                                  // 0xcc
    virtual HRESULT STDMETHODCALLTYPE SetTexture(const char *, struct PC_TEXTURE_RESOURCE *) = 0;                  // 0xd0
    virtual HRESULT STDMETHODCALLTYPE GetTexture(const char *, struct PC_TEXTURE_RESOURCE **) = 0;                 // 0xd4
    virtual HRESULT STDMETHODCALLTYPE GetPixelShader(const char *, void **) = 0;                                   // 0xd8
    virtual HRESULT STDMETHODCALLTYPE GetVertexShader(const char *, void **) = 0;                                  // 0xdc
    virtual HRESULT STDMETHODCALLTYPE SetArrayRange(const char *, UINT, UINT) = 0;                                 // 0xe0
};

// ID3DXEffect as d3dx9effect.h declares it for C++.
struct ID3DXEffect : ID3DXBaseEffect {
    virtual HRESULT STDMETHODCALLTYPE GetPool(ID3DXEffectPool **) = 0;                          // 0xe4
    virtual HRESULT STDMETHODCALLTYPE SetTechnique(const char *) = 0;                           // 0xe8
    virtual const char *STDMETHODCALLTYPE GetCurrentTechnique() = 0;                            // 0xec
    virtual HRESULT STDMETHODCALLTYPE ValidateTechnique(const char *) = 0;                      // 0xf0
    virtual HRESULT STDMETHODCALLTYPE FindNextValidTechnique(const char *, const char **) = 0;  // 0xf4
    virtual BOOL STDMETHODCALLTYPE IsParameterUsed(const char *, const char *) = 0;             // 0xf8
    virtual HRESULT STDMETHODCALLTYPE Begin(UINT *, DWORD) = 0;                                 // 0xfc
    virtual HRESULT STDMETHODCALLTYPE BeginPass(UINT) = 0;                                      // 0x100
    virtual HRESULT STDMETHODCALLTYPE CommitChanges() = 0;                                      // 0x104
    virtual HRESULT STDMETHODCALLTYPE EndPass() = 0;                                            // 0x108
    virtual HRESULT STDMETHODCALLTYPE End() = 0;                                                // 0x10c
    virtual HRESULT STDMETHODCALLTYPE GetDevice(struct PC_D3D9_DEVICE **) = 0;                  // 0x110
    virtual HRESULT STDMETHODCALLTYPE OnLostDevice() = 0;                                       // 0x114
    virtual HRESULT STDMETHODCALLTYPE OnResetDevice() = 0;                                      // 0x118
    virtual HRESULT STDMETHODCALLTYPE SetStateManager(void *) = 0;                              // 0x11c
    virtual HRESULT STDMETHODCALLTYPE GetStateManager(void **) = 0;                             // 0x120
    virtual HRESULT STDMETHODCALLTYPE BeginParameterBlock() = 0;                                // 0x124
    virtual const char *STDMETHODCALLTYPE EndParameterBlock() = 0;                              // 0x128
    virtual HRESULT STDMETHODCALLTYPE ApplyParameterBlock(const char *) = 0;                    // 0x12c
    virtual HRESULT STDMETHODCALLTYPE DeleteParameterBlock(const char *) = 0;                   // 0x130
    virtual HRESULT STDMETHODCALLTYPE CloneEffect(struct PC_D3D9_DEVICE *, ID3DXEffect **) = 0; // 0x134
    virtual HRESULT STDMETHODCALLTYPE SetRawValue(const char *, const void *, UINT, UINT) = 0;  // 0x138
};

// ID3DXEffectCompiler as d3dx9effect.h declares it for C++.
struct ID3DXEffectCompiler : ID3DXBaseEffect {
    virtual HRESULT STDMETHODCALLTYPE SetLiteral(const char *, BOOL) = 0;                       // 0xe4
    virtual HRESULT STDMETHODCALLTYPE GetLiteral(const char *, BOOL *) = 0;                     // 0xe8
    virtual HRESULT STDMETHODCALLTYPE CompileEffect(DWORD, ID3DXBuffer **, ID3DXBuffer **) = 0; // 0xec
    virtual HRESULT STDMETHODCALLTYPE CompileShader(const char *, const char *, DWORD, ID3DXBuffer **, ID3DXBuffer **,
                                                    ID3DXConstantTable **) = 0; // 0xf0
};
#endif

typedef struct _XINPUT_STATE XINPUT_STATE;

// The XInput SDK spells these members; NOLINT keeps them byte- and name-compatible with xinput.h.
typedef struct _XINPUT_VIBRATION {
    WORD wLeftMotorSpeed;  // NOLINT(readability-identifier-naming)
    WORD wRightMotorSpeed; // NOLINT(readability-identifier-naming)
} XINPUT_VIBRATION;
typedef struct _XINPUT_CAPABILITIES XINPUT_CAPABILITIES;

// The enum tags and widths are fixed; add named values as source needs them.
typedef enum _D3DFORMAT { D3DFMT_UNKNOWN = 0, D3DFMT_FORCE_DWORD = 0x7fffffff } D3DFORMAT;

typedef enum _D3DPOOL {
    D3DPOOL_DEFAULT = 0,
    D3DPOOL_MANAGED = 1,
    D3DPOOL_SYSTEMMEM = 2,
    D3DPOOL_SCRATCH = 3,
    D3DPOOL_FORCE_DWORD = 0x7fffffff
} D3DPOOL;

typedef enum _D3DXIMAGE_FILEFORMAT { D3DXIFF_BMP = 0, D3DXIFF_FORCE_DWORD = 0x7fffffff } D3DXIMAGE_FILEFORMAT;

#ifdef __cplusplus
extern "C" {
#endif

    int __stdcall D3DPERF_BeginEvent(D3DCOLOR, const WCHAR *);
    int __stdcall D3DPERF_EndEvent(void);
    HRESULT __stdcall D3DXCompileShader(const char *, UINT, const D3DXMACRO *, ID3DXInclude *, const char *, const char *, DWORD,
                                        ID3DXBuffer **, ID3DXBuffer **, ID3DXConstantTable **);
    HRESULT __stdcall D3DXCreateBuffer(DWORD, ID3DXBuffer **);
    HRESULT __stdcall D3DXCreateCubeTextureFromFileInMemory(IDirect3DDevice9 *, const void *, UINT, IDirect3DCubeTexture9 **);
    HRESULT __stdcall D3DXCreateEffect(IDirect3DDevice9 *, const void *, UINT, const D3DXMACRO *, ID3DXInclude *, DWORD, ID3DXEffectPool *,
                                       ID3DXEffect **, ID3DXBuffer **);
    HRESULT __stdcall D3DXCreateEffectCompiler(const char *, UINT, const D3DXMACRO *, ID3DXInclude *, DWORD, ID3DXEffectCompiler **,
                                               ID3DXBuffer **);
    HRESULT __stdcall D3DXCreateEffectFromFileA(IDirect3DDevice9 *, const char *, const D3DXMACRO *, ID3DXInclude *, DWORD,
                                                ID3DXEffectPool *, ID3DXEffect **, ID3DXBuffer **);
    HRESULT __stdcall D3DXCreateFontA(IDirect3DDevice9 *, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD, DWORD, const char *,
                                      ID3DXFont **);
    HRESULT __stdcall D3DXCreateRenderToSurface(IDirect3DDevice9 *, UINT, UINT, D3DFORMAT, BOOL, D3DFORMAT, ID3DXRenderToSurface **);
    HRESULT __stdcall D3DXCreateTextureFromFileInMemory(IDirect3DDevice9 *, const void *, UINT, IDirect3DTexture9 **);
    HRESULT __stdcall D3DXCreateTextureFromFileInMemoryEx(IDirect3DDevice9 *, const void *, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT,
                                                          D3DPOOL, DWORD, DWORD, D3DCOLOR, D3DXIMAGE_INFO *, PALETTEENTRY *,
                                                          IDirect3DTexture9 **);
    D3DXMATRIX *__stdcall D3DXMatrixLookAtLH(D3DXMATRIX *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *);
    D3DXMATRIX *__stdcall D3DXMatrixMultiply(D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *);
    D3DXMATRIX *__stdcall D3DXMatrixOrthoLH(D3DXMATRIX *, FLOAT, FLOAT, FLOAT, FLOAT);
    HRESULT __stdcall D3DXSaveSurfaceToFileInMemory(ID3DXBuffer **, D3DXIMAGE_FILEFORMAT, IDirect3DSurface9 *, const PALETTEENTRY *,
                                                    const RECT *);
    IDirect3D9 *__stdcall Direct3DCreate9(UINT);
    HRESULT __stdcall DirectInput8Create(HINSTANCE, DWORD, REFIID, void **, IUnknown *);
    HRESULT __stdcall DirectSoundCreate8(LPCGUID, LPDIRECTSOUND8 *, LPUNKNOWN);
    DWORD __stdcall XInputGetCapabilities(DWORD, DWORD, XINPUT_CAPABILITIES *);
    DWORD __stdcall XInputGetState(DWORD, XINPUT_STATE *);
    DWORD __stdcall XInputSetState(DWORD, XINPUT_VIBRATION *);

    // The old SDK winternl.h omits the calling convention on RtlUnwind.
    // The imported x86 entry uses stdcall; do not use its cdecl declaration.
    __declspec(dllimport) void __stdcall RtlUnwind(void *, void *, EXCEPTION_RECORD *, void *);

    // binkw32.dll export suffixes establish stack sizes, not parameter types.
    // These symbols name opaque IAT slots; their function signatures are unknown.
    extern void *saga_import_binkw32_dll__BinkSetSoundTrack_8;     // _BinkSetSoundTrack@8
    extern void *saga_import_binkw32_dll__BinkOpen_8;              // _BinkOpen@8
    extern void *saga_import_binkw32_dll__BinkNextFrame_4;         // _BinkNextFrame@4
    extern void *saga_import_binkw32_dll__BinkSetVolume_12;        // _BinkSetVolume@12
    extern void *saga_import_binkw32_dll__BinkOpenDirectSound_4;   // _BinkOpenDirectSound@4
    extern void *saga_import_binkw32_dll__BinkSetSoundSystem_8;    // _BinkSetSoundSystem@8
    extern void *saga_import_binkw32_dll__BinkDoFrame_4;           // _BinkDoFrame@4
    extern void *saga_import_binkw32_dll__BinkCopyToBufferRect_44; // _BinkCopyToBufferRect@44
    extern void *saga_import_binkw32_dll__BinkGetRealtime_12;      // _BinkGetRealtime@12
    extern void *saga_import_binkw32_dll__BinkWait_4;              // _BinkWait@4
    extern void *saga_import_binkw32_dll__BinkGoto_12;             // _BinkGoto@12
    extern void *saga_import_binkw32_dll__BinkClose_4;             // _BinkClose@4

#ifdef __cplusplus
}
#endif
