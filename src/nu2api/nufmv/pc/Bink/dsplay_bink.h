#pragma once

#include "nu2api/nucore/common.h"

struct GRAPHICS_ADAPTER_IDENTIFIER;
struct GRAPHICS_CAPS;
struct GRAPHICS_DISPLAY_MODE;
struct GRAPHICS_PRESENT_PARAMETERS;
struct PC_BUFFER_RESOURCE;
struct PC_TEXTURE_RESOURCE;
struct PC_VERTEX_ELEMENT;
struct PC_VIEWPORT;
struct numtx_s;

typedef struct PC_D3D9_DEVICE PC_D3D9_DEVICE;

#ifdef __cplusplus
// IDirect3DDevice9 as d3d9.h declares it for C++, methods in table order.
struct PC_D3D9_DEVICE {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0;                                                 // 0x000
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                                                               // 0x004
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                                                                              // 0x008
    virtual HRESULT STDMETHODCALLTYPE TestCooperativeLevel() = 0;                                                               // 0x00c
    virtual u32 STDMETHODCALLTYPE GetAvailableTextureMem() = 0;                                                                 // 0x010
    virtual HRESULT STDMETHODCALLTYPE EvictManagedResources() = 0;                                                              // 0x014
    virtual HRESULT STDMETHODCALLTYPE GetDirect3D(struct GRAPHICS_FACTORY **) = 0;                                              // 0x018
    virtual HRESULT STDMETHODCALLTYPE GetDeviceCaps(struct GRAPHICS_CAPS *) = 0;                                                // 0x01c
    virtual HRESULT STDMETHODCALLTYPE GetDisplayMode(u32, void *) = 0;                                                          // 0x020
    virtual HRESULT STDMETHODCALLTYPE GetCreationParameters(void *) = 0;                                                        // 0x024
    virtual HRESULT STDMETHODCALLTYPE SetCursorProperties(u32, u32, struct PC_TEXTURE_RESOURCE *) = 0;                          // 0x028
    virtual void STDMETHODCALLTYPE SetCursorPosition(i32, i32, DWORD) = 0;                                                      // 0x02c
    virtual HRESULT STDMETHODCALLTYPE ShowCursor(BOOL) = 0;                                                                     // 0x030
    virtual HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(void *, void **) = 0;                                           // 0x034
    virtual HRESULT STDMETHODCALLTYPE GetSwapChain(u32, void **) = 0;                                                           // 0x038
    virtual u32 STDMETHODCALLTYPE GetNumberOfSwapChains() = 0;                                                                  // 0x03c
    virtual HRESULT STDMETHODCALLTYPE Reset(struct GRAPHICS_PRESENT_PARAMETERS *) = 0;                                          // 0x040
    virtual HRESULT STDMETHODCALLTYPE Present(const RECT *, const RECT *, HWND, const RGNDATA *) = 0;                           // 0x044
    virtual HRESULT STDMETHODCALLTYPE GetBackBuffer(u32, u32, i32, struct PC_TEXTURE_RESOURCE **) = 0;                          // 0x048
    virtual HRESULT STDMETHODCALLTYPE GetRasterStatus(u32, void *) = 0;                                                         // 0x04c
    virtual HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL) = 0;                                                               // 0x050
    virtual void STDMETHODCALLTYPE SetGammaRamp(u32, u32, const void *) = 0;                                                    // 0x054
    virtual void STDMETHODCALLTYPE GetGammaRamp(u32, void *) = 0;                                                               // 0x058
    virtual HRESULT STDMETHODCALLTYPE CreateTexture(u32, u32, u32, u32, u32, u32, struct PC_TEXTURE_RESOURCE **, HANDLE *) = 0; // 0x05c
    virtual HRESULT STDMETHODCALLTYPE CreateVolumeTexture(u32, u32, u32, u32, u32, i32, i32, struct PC_TEXTURE_RESOURCE **,
                                                          HANDLE *) = 0;                                                       // 0x060
    virtual HRESULT STDMETHODCALLTYPE CreateCubeTexture(u32, u32, u32, i32, i32, struct PC_TEXTURE_RESOURCE **, HANDLE *) = 0; // 0x064
    virtual HRESULT STDMETHODCALLTYPE CreateVertexBuffer(u32, u32, u32, i32, struct PC_BUFFER_RESOURCE **, HANDLE *) = 0;      // 0x068
    virtual HRESULT STDMETHODCALLTYPE CreateIndexBuffer(u32, u32, i32, i32, struct PC_BUFFER_RESOURCE **, HANDLE *) = 0;       // 0x06c
    virtual HRESULT STDMETHODCALLTYPE CreateRenderTarget(u32, u32, i32, i32, u32, BOOL, struct PC_TEXTURE_RESOURCE **,
                                                         HANDLE *) = 0; // 0x070
    virtual HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(u32, u32, i32, i32, u32, BOOL, struct PC_TEXTURE_RESOURCE **,
                                                                HANDLE *) = 0; // 0x074
    virtual HRESULT STDMETHODCALLTYPE UpdateSurface(struct PC_TEXTURE_RESOURCE *, const RECT *, struct PC_TEXTURE_RESOURCE *,
                                                    const POINT *) = 0;                                                    // 0x078
    virtual HRESULT STDMETHODCALLTYPE UpdateTexture(struct PC_TEXTURE_RESOURCE *, struct PC_TEXTURE_RESOURCE *) = 0;       // 0x07c
    virtual HRESULT STDMETHODCALLTYPE GetRenderTargetData(struct PC_TEXTURE_RESOURCE *, struct PC_TEXTURE_RESOURCE *) = 0; // 0x080
    virtual HRESULT STDMETHODCALLTYPE GetFrontBufferData(u32, struct PC_TEXTURE_RESOURCE *) = 0;                           // 0x084
    virtual HRESULT STDMETHODCALLTYPE StretchRect(struct PC_TEXTURE_RESOURCE *, const RECT *, struct PC_TEXTURE_RESOURCE *, const RECT *,
                                                  i32) = 0;                                                                         // 0x088
    virtual HRESULT STDMETHODCALLTYPE ColorFill(struct PC_TEXTURE_RESOURCE *, const RECT *, u32) = 0;                               // 0x08c
    virtual HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(u32, u32, i32, i32, struct PC_TEXTURE_RESOURCE **, HANDLE *) = 0; // 0x090
    virtual HRESULT STDMETHODCALLTYPE SetRenderTarget(u32, struct PC_TEXTURE_RESOURCE *) = 0;                                       // 0x094
    virtual HRESULT STDMETHODCALLTYPE GetRenderTarget(u32, struct PC_TEXTURE_RESOURCE **) = 0;                                      // 0x098
    virtual HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(struct PC_TEXTURE_RESOURCE *) = 0;                                     // 0x09c
    virtual HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(struct PC_TEXTURE_RESOURCE **) = 0;                                    // 0x0a0
    virtual HRESULT STDMETHODCALLTYPE BeginScene() = 0;                                                                             // 0x0a4
    virtual HRESULT STDMETHODCALLTYPE EndScene() = 0;                                                                               // 0x0a8
    virtual HRESULT STDMETHODCALLTYPE Clear(u32, const void *, u32, u32, f32, u32) = 0;                                             // 0x0ac
    virtual HRESULT STDMETHODCALLTYPE SetTransform(i32, const struct numtx_s *) = 0;                                                // 0x0b0
    virtual HRESULT STDMETHODCALLTYPE GetTransform(i32, struct numtx_s *) = 0;                                                      // 0x0b4
    virtual HRESULT STDMETHODCALLTYPE MultiplyTransform(i32, const struct numtx_s *) = 0;                                           // 0x0b8
    virtual HRESULT STDMETHODCALLTYPE SetViewport(const struct PC_VIEWPORT *) = 0;                                                  // 0x0bc
    virtual HRESULT STDMETHODCALLTYPE GetViewport(struct PC_VIEWPORT *) = 0;                                                        // 0x0c0
    virtual HRESULT STDMETHODCALLTYPE SetMaterial(const void *) = 0;                                                                // 0x0c4
    virtual HRESULT STDMETHODCALLTYPE GetMaterial(void *) = 0;                                                                      // 0x0c8
    virtual HRESULT STDMETHODCALLTYPE SetLight(u32, const void *) = 0;                                                              // 0x0cc
    virtual HRESULT STDMETHODCALLTYPE GetLight(u32, void *) = 0;                                                                    // 0x0d0
    virtual HRESULT STDMETHODCALLTYPE LightEnable(u32, BOOL) = 0;                                                                   // 0x0d4
    virtual HRESULT STDMETHODCALLTYPE GetLightEnable(u32, BOOL *) = 0;                                                              // 0x0d8
    virtual HRESULT STDMETHODCALLTYPE SetClipPlane(u32, const f32 *) = 0;                                                           // 0x0dc
    virtual HRESULT STDMETHODCALLTYPE GetClipPlane(u32, f32 *) = 0;                                                                 // 0x0e0
    virtual HRESULT STDMETHODCALLTYPE SetRenderState(i32, u32) = 0;                                                                 // 0x0e4
    virtual HRESULT STDMETHODCALLTYPE GetRenderState(i32, u32 *) = 0;                                                               // 0x0e8
    virtual HRESULT STDMETHODCALLTYPE CreateStateBlock(i32, void **) = 0;                                                           // 0x0ec
    virtual HRESULT STDMETHODCALLTYPE BeginStateBlock() = 0;                                                                        // 0x0f0
    virtual HRESULT STDMETHODCALLTYPE EndStateBlock(void **) = 0;                                                                   // 0x0f4
    virtual HRESULT STDMETHODCALLTYPE SetClipStatus(const void *) = 0;                                                              // 0x0f8
    virtual HRESULT STDMETHODCALLTYPE GetClipStatus(void *) = 0;                                                                    // 0x0fc
    virtual HRESULT STDMETHODCALLTYPE GetTexture(u32, void **) = 0;                                                                 // 0x100
    virtual HRESULT STDMETHODCALLTYPE SetTexture(u32, void *) = 0;                                                                  // 0x104
    virtual HRESULT STDMETHODCALLTYPE GetTextureStageState(u32, i32, u32 *) = 0;                                                    // 0x108
    virtual HRESULT STDMETHODCALLTYPE SetTextureStageState(u32, i32, u32) = 0;                                                      // 0x10c
    virtual HRESULT STDMETHODCALLTYPE GetSamplerState(u32, i32, u32 *) = 0;                                                         // 0x110
    virtual HRESULT STDMETHODCALLTYPE SetSamplerState(u32, i32, u32) = 0;                                                           // 0x114
    virtual HRESULT STDMETHODCALLTYPE ValidateDevice(u32 *) = 0;                                                                    // 0x118
    virtual HRESULT STDMETHODCALLTYPE SetPaletteEntries(u32, const PALETTEENTRY *) = 0;                                             // 0x11c
    virtual HRESULT STDMETHODCALLTYPE GetPaletteEntries(u32, PALETTEENTRY *) = 0;                                                   // 0x120
    virtual HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(u32) = 0;                                                            // 0x124
    virtual HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(u32 *) = 0;                                                          // 0x128
    virtual HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT *) = 0;                                                             // 0x12c
    virtual HRESULT STDMETHODCALLTYPE GetScissorRect(RECT *) = 0;                                                                   // 0x130
    virtual HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL) = 0;                                                        // 0x134
    virtual BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing() = 0;                                                               // 0x138
    virtual HRESULT STDMETHODCALLTYPE SetNPatchMode(f32) = 0;                                                                       // 0x13c
    virtual f32 STDMETHODCALLTYPE GetNPatchMode() = 0;                                                                              // 0x140
    virtual HRESULT STDMETHODCALLTYPE DrawPrimitive(i32, u32, u32) = 0;                                                             // 0x144
    virtual HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(i32, i32, u32, u32, u32, u32) = 0;                                       // 0x148
    virtual HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(i32, u32, const void *, u32) = 0;                                             // 0x14c
    virtual HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(i32, u32, u32, u32, const void *, i32, const void *, u32) = 0;         // 0x150
    virtual HRESULT STDMETHODCALLTYPE ProcessVertices(u32, u32, u32, struct PC_BUFFER_RESOURCE *, struct PC_TEXTURE_RESOURCE *,
                                                      u32) = 0;                                                                     // 0x154
    virtual HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const struct PC_VERTEX_ELEMENT *, struct PC_TEXTURE_RESOURCE **) = 0; // 0x158
    virtual HRESULT STDMETHODCALLTYPE SetVertexDeclaration(struct PC_TEXTURE_RESOURCE *) = 0;                                       // 0x15c
    virtual HRESULT STDMETHODCALLTYPE GetVertexDeclaration(struct PC_TEXTURE_RESOURCE **) = 0;                                      // 0x160
    virtual HRESULT STDMETHODCALLTYPE SetFVF(u32) = 0;                                                                              // 0x164
    virtual HRESULT STDMETHODCALLTYPE GetFVF(u32 *) = 0;                                                                            // 0x168
    virtual HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD *, struct PC_TEXTURE_RESOURCE **) = 0;                         // 0x16c
    virtual HRESULT STDMETHODCALLTYPE SetVertexShader(struct PC_TEXTURE_RESOURCE *) = 0;                                            // 0x170
    virtual HRESULT STDMETHODCALLTYPE GetVertexShader(struct PC_TEXTURE_RESOURCE **) = 0;                                           // 0x174
    virtual HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT, const f32 *, UINT) = 0;                                        // 0x178
    virtual HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(u32, f32 *, u32) = 0;                                                // 0x17c
    virtual HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(u32, const i32 *, u32) = 0;                                          // 0x180
    virtual HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(u32, i32 *, u32) = 0;                                                // 0x184
    virtual HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(u32, const BOOL *, u32) = 0;                                         // 0x188
    virtual HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(u32, BOOL *, u32) = 0;                                               // 0x18c
    virtual HRESULT STDMETHODCALLTYPE SetStreamSource(u32, struct PC_BUFFER_RESOURCE *, u32, u32) = 0;                              // 0x190
    virtual HRESULT STDMETHODCALLTYPE GetStreamSource(u32, struct PC_BUFFER_RESOURCE **, u32 *, u32 *) = 0;                         // 0x194
    virtual HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(u32, u32) = 0;                                                            // 0x198
    virtual HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(u32, u32 *) = 0;                                                          // 0x19c
    virtual HRESULT STDMETHODCALLTYPE SetIndices(struct PC_BUFFER_RESOURCE *) = 0;                                                  // 0x1a0
    virtual HRESULT STDMETHODCALLTYPE GetIndices(struct PC_BUFFER_RESOURCE **) = 0;                                                 // 0x1a4
    virtual HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD *, struct PC_TEXTURE_RESOURCE **) = 0;                          // 0x1a8
    virtual HRESULT STDMETHODCALLTYPE SetPixelShader(struct PC_TEXTURE_RESOURCE *) = 0;                                             // 0x1ac
    virtual HRESULT STDMETHODCALLTYPE GetPixelShader(struct PC_TEXTURE_RESOURCE **) = 0;                                            // 0x1b0
    virtual HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT, const f32 *, UINT) = 0;                                         // 0x1b4
    virtual HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(u32, f32 *, u32) = 0;                                                 // 0x1b8
    virtual HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(u32, const i32 *, u32) = 0;                                           // 0x1bc
    virtual HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(u32, i32 *, u32) = 0;                                                 // 0x1c0
    virtual HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(u32, const BOOL *, u32) = 0;                                          // 0x1c4
    virtual HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(u32, BOOL *, u32) = 0;                                                // 0x1c8
    virtual HRESULT STDMETHODCALLTYPE DrawRectPatch(u32, const f32 *, const void *) = 0;                                            // 0x1cc
    virtual HRESULT STDMETHODCALLTYPE DrawTriPatch(u32, const f32 *, const void *) = 0;                                             // 0x1d0
    virtual HRESULT STDMETHODCALLTYPE DeletePatch(u32) = 0;                                                                         // 0x1d4
    virtual HRESULT STDMETHODCALLTYPE CreateQuery(i32, void **) = 0;                                                                // 0x1d8
};
#else
typedef struct PC_D3D9_METHODS {                                                                         // size 0x1dc
    void *query_interface;                                                                               // 0x000
    void *add_ref;                                                                                       // 0x004
    ULONG(__stdcall *release)(PC_D3D9_DEVICE *);                                                         // 0x008
    HRESULT(__stdcall *test_cooperative_level)(PC_D3D9_DEVICE *);                                        // 0x00c
    u32(__stdcall *get_available_texture_mem)(PC_D3D9_DEVICE *);                                         // 0x010
    HRESULT(__stdcall *evict_managed_resources)(PC_D3D9_DEVICE *);                                       // 0x014
    void *get_direct3d;                                                                                  // 0x018
    HRESULT(__stdcall *get_device_caps)(PC_D3D9_DEVICE *, struct GRAPHICS_CAPS *);                       // 0x01c
    HRESULT(__stdcall *get_display_mode)(PC_D3D9_DEVICE *, u32, void *);                                 // 0x020
    HRESULT(__stdcall *get_creation_parameters)(PC_D3D9_DEVICE *, void *);                               // 0x024
    HRESULT(__stdcall *set_cursor_properties)(PC_D3D9_DEVICE *, u32, u32, struct PC_TEXTURE_RESOURCE *); // 0x028
    void(__stdcall *set_cursor_position)(PC_D3D9_DEVICE *, i32, i32, DWORD);                             // 0x02c
    HRESULT(__stdcall *show_cursor)(PC_D3D9_DEVICE *, BOOL);                                             // 0x030
    HRESULT(__stdcall *create_additional_swap_chain)(PC_D3D9_DEVICE *, void *, void **);                 // 0x034
    HRESULT(__stdcall *get_swap_chain)(PC_D3D9_DEVICE *, u32, void **);                                  // 0x038
    u32(__stdcall *get_number_of_swap_chains)(PC_D3D9_DEVICE *);                                         // 0x03c
    HRESULT(__stdcall *reset)(PC_D3D9_DEVICE *, struct GRAPHICS_PRESENT_PARAMETERS *);                   // 0x040
    HRESULT(__stdcall *present)(PC_D3D9_DEVICE *, const RECT *, const RECT *, HWND, const RGNDATA *);    // 0x044
    HRESULT(__stdcall *get_back_buffer)(PC_D3D9_DEVICE *, u32, u32, i32, struct PC_TEXTURE_RESOURCE **); // 0x048
    HRESULT(__stdcall *get_raster_status)(PC_D3D9_DEVICE *, u32, void *);                                // 0x04c
    HRESULT(__stdcall *set_dialog_box_mode)(PC_D3D9_DEVICE *, BOOL);                                     // 0x050
    void(__stdcall *set_gamma_ramp)(PC_D3D9_DEVICE *, u32, u32, const void *);                           // 0x054
    void(__stdcall *get_gamma_ramp)(PC_D3D9_DEVICE *, u32, void *);                                      // 0x058
    HRESULT(__stdcall *create_texture)                                                                   // 0x05c
    (PC_D3D9_DEVICE *, u32, u32, u32, u32, u32, u32, struct PC_TEXTURE_RESOURCE **, HANDLE *);
    HRESULT(__stdcall *create_volume_texture) // 0x060
    (PC_D3D9_DEVICE *, u32, u32, u32, u32, u32, i32, i32, struct PC_TEXTURE_RESOURCE **, HANDLE *);
    HRESULT(__stdcall *create_cube_texture) // 0x064
    (PC_D3D9_DEVICE *, u32, u32, u32, i32, i32, struct PC_TEXTURE_RESOURCE **, HANDLE *);
    HRESULT(__stdcall *create_vertex_buffer) // 0x068
    (PC_D3D9_DEVICE *, u32, u32, u32, i32, struct PC_BUFFER_RESOURCE **, HANDLE *);
    HRESULT(__stdcall *create_index_buffer) // 0x06c
    (PC_D3D9_DEVICE *, u32, u32, i32, i32, struct PC_BUFFER_RESOURCE **, HANDLE *);
    void *create_render_target;         // 0x070
    void *create_depth_stencil_surface; // 0x074
    HRESULT(__stdcall *update_surface)  // 0x078
    (PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *, const RECT *, struct PC_TEXTURE_RESOURCE *, const POINT *);
    HRESULT(__stdcall *update_texture) // 0x07c
    (PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *, struct PC_TEXTURE_RESOURCE *);
    HRESULT(__stdcall *get_render_target_data) // 0x080
    (PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *, struct PC_TEXTURE_RESOURCE *);
    HRESULT(__stdcall *get_front_buffer_data)(PC_D3D9_DEVICE *, u32, struct PC_TEXTURE_RESOURCE *); // 0x084
    HRESULT(__stdcall *stretch_rect)                                                                // 0x088
    (PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *, const RECT *, struct PC_TEXTURE_RESOURCE *, const RECT *, i32);
    HRESULT(__stdcall *color_fill)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *, const RECT *, u32); // 0x08c
    HRESULT(__stdcall *create_offscreen_plain_surface)                                                 // 0x090
    (PC_D3D9_DEVICE *, u32, u32, i32, i32, struct PC_TEXTURE_RESOURCE **, HANDLE *);
    HRESULT(__stdcall *set_render_target)(PC_D3D9_DEVICE *, u32, struct PC_TEXTURE_RESOURCE *);     // 0x094
    HRESULT(__stdcall *get_render_target)(PC_D3D9_DEVICE *, u32, struct PC_TEXTURE_RESOURCE **);    // 0x098
    HRESULT(__stdcall *set_depth_stencil_surface)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *);  // 0x09c
    HRESULT(__stdcall *get_depth_stencil_surface)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE **); // 0x0a0
    HRESULT(__stdcall *begin_scene)(PC_D3D9_DEVICE *);                                              // 0x0a4
    HRESULT(__stdcall *end_scene)(PC_D3D9_DEVICE *);                                                // 0x0a8
    HRESULT(__stdcall *clear)(PC_D3D9_DEVICE *, u32, const void *, u32, u32, f32, u32);             // 0x0ac
    HRESULT(__stdcall *set_transform)(PC_D3D9_DEVICE *, i32, const struct numtx_s *);               // 0x0b0
    HRESULT(__stdcall *get_transform)(PC_D3D9_DEVICE *, i32, struct numtx_s *);                     // 0x0b4
    HRESULT(__stdcall *multiply_transform)(PC_D3D9_DEVICE *, i32, const struct numtx_s *);          // 0x0b8
    HRESULT(__stdcall *set_viewport)(PC_D3D9_DEVICE *, const struct PC_VIEWPORT *);                 // 0x0bc
    void *get_viewport;                                                                             // 0x0c0
    HRESULT(__stdcall *set_material)(PC_D3D9_DEVICE *, const void *);                               // 0x0c4
    HRESULT(__stdcall *get_material)(PC_D3D9_DEVICE *, void *);                                     // 0x0c8
    HRESULT(__stdcall *set_light)(PC_D3D9_DEVICE *, u32, const void *);                             // 0x0cc
    HRESULT(__stdcall *get_light)(PC_D3D9_DEVICE *, u32, void *);                                   // 0x0d0
    HRESULT(__stdcall *light_enable)(PC_D3D9_DEVICE *, u32, BOOL);                                  // 0x0d4
    HRESULT(__stdcall *get_light_enable)(PC_D3D9_DEVICE *, u32, BOOL *);                            // 0x0d8
    HRESULT(__stdcall *set_clip_plane)(PC_D3D9_DEVICE *, u32, const f32 *);                         // 0x0dc
    HRESULT(__stdcall *get_clip_plane)(PC_D3D9_DEVICE *, u32, f32 *);                               // 0x0e0
    HRESULT(__stdcall *set_render_state)(PC_D3D9_DEVICE *, i32, u32);                               // 0x0e4
    HRESULT(__stdcall *get_render_state)(PC_D3D9_DEVICE *, i32, u32 *);                             // 0x0e8
    HRESULT(__stdcall *create_state_block)(PC_D3D9_DEVICE *, i32, void **);                         // 0x0ec
    void *begin_state_block;                                                                        // 0x0f0
    HRESULT(__stdcall *end_state_block)(PC_D3D9_DEVICE *, void **);                                 // 0x0f4
    HRESULT(__stdcall *set_clip_status)(PC_D3D9_DEVICE *, const void *);                            // 0x0f8
    HRESULT(__stdcall *get_clip_status)(PC_D3D9_DEVICE *, void *);                                  // 0x0fc
    HRESULT(__stdcall *get_texture)(PC_D3D9_DEVICE *, u32, void **);                                // 0x100
    HRESULT(__stdcall *set_texture)(PC_D3D9_DEVICE *, u32, void *);                                 // 0x104
    HRESULT(__stdcall *get_texture_stage_state)(PC_D3D9_DEVICE *, u32, i32, u32 *);                 // 0x108
    HRESULT(__stdcall *set_texture_stage_state)(PC_D3D9_DEVICE *, u32, i32, u32);                   // 0x10c
    HRESULT(__stdcall *get_sampler_state)(PC_D3D9_DEVICE *, u32, i32, u32 *);                       // 0x110
    HRESULT(__stdcall *set_sampler_state)(PC_D3D9_DEVICE *, u32, i32, u32);                         // 0x114
    HRESULT(__stdcall *validate_device)(PC_D3D9_DEVICE *, u32 *);                                   // 0x118
    HRESULT(__stdcall *set_palette_entries)(PC_D3D9_DEVICE *, u32, const PALETTEENTRY *);           // 0x11c
    HRESULT(__stdcall *get_palette_entries)(PC_D3D9_DEVICE *, u32, PALETTEENTRY *);                 // 0x120
    HRESULT(__stdcall *set_current_texture_palette)(PC_D3D9_DEVICE *, u32);                         // 0x124
    HRESULT(__stdcall *get_current_texture_palette)(PC_D3D9_DEVICE *, u32 *);                       // 0x128
    HRESULT(__stdcall *set_scissor_rect)(PC_D3D9_DEVICE *, const RECT *);                           // 0x12c
    HRESULT(__stdcall *get_scissor_rect)(PC_D3D9_DEVICE *, RECT *);                                 // 0x130
    HRESULT(__stdcall *set_software_vertex_processing)(PC_D3D9_DEVICE *, BOOL);                     // 0x134
    BOOL(__stdcall *get_software_vertex_processing)(PC_D3D9_DEVICE *);                              // 0x138
    HRESULT(__stdcall *set_n_patch_mode)(PC_D3D9_DEVICE *, f32);                                    // 0x13c
    void *get_n_patch_mode;                                                                         // 0x140
    HRESULT(__stdcall *draw_primitive)(PC_D3D9_DEVICE *, i32, u32, u32);                            // 0x144
    HRESULT(__stdcall *draw_indexed_primitive)(PC_D3D9_DEVICE *, i32, i32, u32, u32, u32, u32);     // 0x148
    HRESULT(__stdcall *draw_primitive_up)(PC_D3D9_DEVICE *, i32, u32, const void *, u32);           // 0x14c
    HRESULT(__stdcall *draw_indexed_primitive_up)                                                   // 0x150
    (PC_D3D9_DEVICE *, i32, u32, u32, u32, const void *, i32, const void *, u32);
    HRESULT(__stdcall *process_vertices) // 0x154
    (PC_D3D9_DEVICE *, u32, u32, u32, struct PC_BUFFER_RESOURCE *, struct PC_TEXTURE_RESOURCE *, u32);
    HRESULT(__stdcall *create_vertex_declaration) // 0x158
    (PC_D3D9_DEVICE *, const struct PC_VERTEX_ELEMENT *, struct PC_TEXTURE_RESOURCE **);
    HRESULT(__stdcall *set_vertex_declaration)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *);  // 0x15c
    HRESULT(__stdcall *get_vertex_declaration)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE **); // 0x160
    HRESULT(__stdcall *set_fvf)(PC_D3D9_DEVICE *, u32);                                          // 0x164
    HRESULT(__stdcall *get_fvf)(PC_D3D9_DEVICE *, u32 *);                                        // 0x168
    HRESULT(__stdcall *create_vertex_shader)                                                     // 0x16c
    (PC_D3D9_DEVICE *, const DWORD *, struct PC_TEXTURE_RESOURCE **);
    HRESULT(__stdcall *set_vertex_shader)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *);               // 0x170
    HRESULT(__stdcall *get_vertex_shader)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE **);              // 0x174
    HRESULT(__stdcall *set_vertex_shader_constant_f)(PC_D3D9_DEVICE *, UINT, const f32 *, UINT);         // 0x178
    HRESULT(__stdcall *get_vertex_shader_constant_f)(PC_D3D9_DEVICE *, u32, f32 *, u32);                 // 0x17c
    HRESULT(__stdcall *set_vertex_shader_constant_i)(PC_D3D9_DEVICE *, u32, const i32 *, u32);           // 0x180
    HRESULT(__stdcall *get_vertex_shader_constant_i)(PC_D3D9_DEVICE *, u32, i32 *, u32);                 // 0x184
    HRESULT(__stdcall *set_vertex_shader_constant_b)(PC_D3D9_DEVICE *, u32, const BOOL *, u32);          // 0x188
    HRESULT(__stdcall *get_vertex_shader_constant_b)(PC_D3D9_DEVICE *, u32, BOOL *, u32);                // 0x18c
    HRESULT(__stdcall *set_stream_source)(PC_D3D9_DEVICE *, u32, struct PC_BUFFER_RESOURCE *, u32, u32); // 0x190
    HRESULT(__stdcall *get_stream_source)                                                                // 0x194
    (PC_D3D9_DEVICE *, u32, struct PC_BUFFER_RESOURCE **, u32 *, u32 *);
    HRESULT(__stdcall *set_stream_source_freq)(PC_D3D9_DEVICE *, u32, u32);          // 0x198
    HRESULT(__stdcall *get_stream_source_freq)(PC_D3D9_DEVICE *, u32, u32 *);        // 0x19c
    HRESULT(__stdcall *set_indices)(PC_D3D9_DEVICE *, struct PC_BUFFER_RESOURCE *);  // 0x1a0
    HRESULT(__stdcall *get_indices)(PC_D3D9_DEVICE *, struct PC_BUFFER_RESOURCE **); // 0x1a4
    HRESULT(__stdcall *create_pixel_shader)                                          // 0x1a8
    (PC_D3D9_DEVICE *, const DWORD *, struct PC_TEXTURE_RESOURCE **);
    HRESULT(__stdcall *set_pixel_shader)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE *);       // 0x1ac
    HRESULT(__stdcall *get_pixel_shader)(PC_D3D9_DEVICE *, struct PC_TEXTURE_RESOURCE **);      // 0x1b0
    HRESULT(__stdcall *set_pixel_shader_constant_f)(PC_D3D9_DEVICE *, UINT, const f32 *, UINT); // 0x1b4
    HRESULT(__stdcall *get_pixel_shader_constant_f)(PC_D3D9_DEVICE *, u32, f32 *, u32);         // 0x1b8
    HRESULT(__stdcall *set_pixel_shader_constant_i)(PC_D3D9_DEVICE *, u32, const i32 *, u32);   // 0x1bc
    HRESULT(__stdcall *get_pixel_shader_constant_i)(PC_D3D9_DEVICE *, u32, i32 *, u32);         // 0x1c0
    HRESULT(__stdcall *set_pixel_shader_constant_b)(PC_D3D9_DEVICE *, u32, const BOOL *, u32);  // 0x1c4
    HRESULT(__stdcall *get_pixel_shader_constant_b)(PC_D3D9_DEVICE *, u32, BOOL *, u32);        // 0x1c8
    void *draw_rect_patch;                                                                      // 0x1cc
    void *draw_tri_patch;                                                                       // 0x1d0
    void *delete_patch;                                                                         // 0x1d4
    HRESULT(__stdcall *create_query)(PC_D3D9_DEVICE *, i32, void **);                           // 0x1d8
} PC_D3D9_METHODS;

struct PC_D3D9_DEVICE {             // size 0x4
    const PC_D3D9_METHODS *methods; // 0x0
};
#endif
typedef struct GRAPHICS_FACTORY GRAPHICS_FACTORY;

typedef struct PC_FMV_REALTIME PC_FMV_REALTIME;

/* Bink's BINKREALTIME. */
struct PC_FMV_REALTIME {   // size 0x38
    u32 frame_number;      // 0x00
    u32 frame_rate;        // 0x04
    u32 frame_rate_div;    // 0x08
    u32 frames;            // 0x0c
    u32 frames_time;       // 0x10
    u32 video_decomp_time; // 0x14
    u32 audio_decomp_time; // 0x18
    u32 read_time;         // 0x1c
    u32 idle_time;         // 0x20
    u32 thread_read_time;  // 0x24
    u32 blit_time;         // 0x28
    u32 read_buffer_size;  // 0x2c
    u32 read_buffer_used;  // 0x30
    u32 data_rate;         // 0x34
};

#ifdef __cplusplus
// IDirect3D9 as d3d9.h declares it for C++, methods in table order.
struct GRAPHICS_FACTORY {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0;                                 // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                                                               // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                                                              // 0x08
    virtual HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void *) = 0;                                       // 0x0c
    virtual u32 STDMETHODCALLTYPE GetAdapterCount() = 0;                                                        // 0x10
    virtual HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(u32, u32, struct GRAPHICS_ADAPTER_IDENTIFIER *) = 0; // 0x14
    virtual u32 STDMETHODCALLTYPE GetAdapterModeCount(u32, i32) = 0;                                            // 0x18
    virtual HRESULT STDMETHODCALLTYPE EnumAdapterModes(u32, i32, u32, struct GRAPHICS_DISPLAY_MODE *) = 0;      // 0x1c
    virtual HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(u32, struct GRAPHICS_DISPLAY_MODE *) = 0;           // 0x20
    virtual HRESULT STDMETHODCALLTYPE CheckDeviceType(u32, i32, i32, i32, BOOL) = 0;                            // 0x24
    virtual HRESULT STDMETHODCALLTYPE CheckDeviceFormat(u32, i32, i32, u32, i32, i32) = 0;                      // 0x28
    virtual HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(u32, i32, i32, BOOL, i32, u32 *) = 0;          // 0x2c
    virtual HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(u32, i32, i32, i32, i32) = 0;                      // 0x30
    virtual HRESULT STDMETHODCALLTYPE CheckDeviceFormatConversion(u32, i32, i32, i32) = 0;                      // 0x34
    virtual HRESULT STDMETHODCALLTYPE GetDeviceCaps(u32, i32, struct GRAPHICS_CAPS *) = 0;                      // 0x38
    virtual HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(u32) = 0;                                              // 0x3c
    virtual HRESULT STDMETHODCALLTYPE CreateDevice(u32, i32, HWND, u32, struct GRAPHICS_PRESENT_PARAMETERS *,
                                                   PC_D3D9_DEVICE **) = 0; // 0x40
};
#endif

#ifdef __cplusplus
extern "C" {
#endif
    void FmvRelease(void);
    void FmvRestore(void);
#ifdef __cplusplus
}
#endif
