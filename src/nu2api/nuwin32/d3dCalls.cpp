#include "nu2api/nuwin32/d3dCalls.h"
#include <excpt.h>
#include "decomp.h"
#include "gameapi/edtools/edui.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/menus/screens/gamemenuall.h"
#include "nu2api/NuEffectTex_pc.h"
#include "nu2api/PCInput.h"
#include "nu2api/huffdecode.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nu3d/nuvport.h"
#include "nu2api/nucamera_dlist.h"
#include "nu2api/nucore/nuapi.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/nufmv/pc/Bink/dsplay_bink.h"
#include "nu2api/nuhgo_dlist.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec4.h"
#include "nu2api/nustencilshadows_PC.h"
#include "nu2api/nuwin32/d3dApiCalls.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/pcapi.h"
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "nu2api/nucore/nuvuvec.h"

extern "C" {
    HRESULT PCDeviceLastResult = 0;
    PC_DEVICE_STATE_CACHE PCDeviceStateCache;
    CPU_VENDOR_WORDS CpuVendorAmd = {0x68747541u, 0x69746e65u, 0x444d4163u, {0}};
    CPU_VENDOR_WORDS CpuVendorCyrix = {0x69727943u, 0x736e4978u, 0x64616574u, {0}};
    CPU_VENDOR_WORDS CpuVendorNoCpuid = {0x6f4e5f5fu, 0x5550435fu, 0x5f5f4449u, {0}};
    CPU_VENDOR_WORDS CpuVendorIntel = {0x756e6547u, 0x49656e69u, 0x6c65746eu, {0}};
}
extern "C" const char *WINAPI DXGetErrorString9A(HRESULT result);

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

PC_VIEWPORT *PC_DEVICE_BACKEND::GetRequestedViewport() {
    return &requested_viewport;
}

extern "C" i32 PCDeviceGetHardwareVertexProcessing(void) {
    return PCDeviceHardwareVertexProcessingPC;
}

extern "C" PC_D3D9_DEVICE *PCDeviceGetDevice() {
    return PCDeviceBackend.device;
}

extern "C" GRAPHICS_FACTORY *PCDeviceGetFactory(void) {
    return PCDeviceBackend.factory;
}

extern "C" void fun_006e4590(void) {
}

extern "C" i32 PCDeviceIsAbsent() {
    return PCDeviceBackend.device == NULL;
}

extern "C" void PCDeviceBeginScene(void) {
    PCDeviceStateCache.Invalidate();
    PCDeviceBackend.BeginScene();
}

extern "C" void fun_006e45d0(void) {
}

extern "C" void PCDeviceClear(u32 count, const RECT *rectangles, u32 flags, u32 colour, f32 depth, u32 stencil) {
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    PCDeviceLastResult = device->Clear(count, rectangles, flags, colour, depth, stencil);
}

/* Thin IDirect3DDevice9 getters (no caller); each records its result. */
extern "C" void PCDeviceColorFill(PC_TEXTURE_RESOURCE *surface, const RECT *rect, u32 colour) {
    PCDeviceLastResult = PCDeviceBackend.device->ColorFill(surface, rect, colour);
}

extern "C" void PCDeviceCreateAdditionalSwapChain(void *parameters, void **swap_chain) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateAdditionalSwapChain(parameters, swap_chain);
}

extern "C" void PCDeviceCreateCubeTexture(u32 edge_length, u32 levels, u32 usage, i32 format, i32 pool, PC_TEXTURE_RESOURCE **texture,
                                          HANDLE *shared) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateCubeTexture(edge_length, levels, usage, format, pool, texture, shared);
}

extern "C" void PCDeviceCreateDepthSurface(u32 width, u32 height, i32 format, i32 multisample, u32 quality, BOOL discard,
                                           PC_TEXTURE_RESOURCE **surface, HANDLE *shared_handle) {
    PCDeviceLastResult =
        PCDeviceBackend.device->CreateDepthStencilSurface(width, height, format, multisample, quality, discard, surface, shared_handle);
}

extern "C" void PCDeviceCreateIndexBuffer(u32 size, u32 usage, i32 format, i32 pool, PC_BUFFER_RESOURCE **resource, HANDLE *shared_handle) {
    if (PCDeviceHardwareVertexProcessingPC == 0) {
        usage |= 0x10;
    }
    PCDeviceLastResult = PCDeviceBackend.device->CreateIndexBuffer(size, usage, format, pool, resource, shared_handle);
}

extern "C" void PCDeviceCreateOffscreenPlainSurface(u32 width, u32 height, i32 format, i32 pool, PC_TEXTURE_RESOURCE **surface,
                                                    HANDLE *shared) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateOffscreenPlainSurface(width, height, format, pool, surface, shared);
}

extern "C" HRESULT PCDeviceCreatePixelShader(const DWORD *tokens, IDirect3DPixelShader9 **shader) {
    HRESULT result = PCDeviceBackend.device->CreatePixelShader(tokens, shader);
    PCDeviceLastResult = result;
    return result;
}

extern "C" void PCDeviceCreateQuery(i32 type, void **query) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateQuery(type, query);
}

extern "C" void PCDeviceCreateStateBlock(i32 type, void **state_block) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateStateBlock(type, state_block);
}

extern "C" void PCDeviceCreateTexture(u32 width, u32 height, u32 levels, u32 usage, i32 format, i32 pool, PC_TEXTURE_RESOURCE **texture) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateTexture(width, height, levels, usage, format, pool, texture, NULL);
}

extern "C" void PCDeviceCreateVertexBuffer(u32 size, u32 usage, u32 vertex_format, i32 pool, PC_BUFFER_RESOURCE **resource) {
    if (PCDeviceHardwareVertexProcessingPC == 0) {
        usage |= 0x10;
    }
    PCDeviceLastResult = PCDeviceBackend.device->CreateVertexBuffer(size, usage, vertex_format, pool, resource, NULL);
}

extern "C" void PCDeviceCreateVertexDeclaration(const PC_VERTEX_ELEMENT *elements, PC_TEXTURE_RESOURCE **out) {
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    PCDeviceLastResult = device->CreateVertexDeclaration(elements, out);
}

extern "C" HRESULT PCDeviceCreateVertexShader(const DWORD *tokens, IDirect3DVertexShader9 **shader) {
    HRESULT result = PCDeviceBackend.device->CreateVertexShader(tokens, shader);
    PCDeviceLastResult = result;
    return result;
}

extern "C" void PCDeviceCreateVolumeTexture(u32 width, u32 height, u32 depth, u32 levels, u32 usage, i32 format, i32 pool,
                                            PC_TEXTURE_RESOURCE **texture) {
    PCDeviceLastResult = PCDeviceBackend.device->CreateVolumeTexture(width, height, depth, levels, usage, format, pool, texture, NULL);
}

extern "C" void fun_006e48d0(void) {
}

extern "C" void PCDeviceDrawIndexedPrimitive(i32 type, i32 base_vertex, u32 minimum_vertex, u32 vertex_count, u32 start_index,
                                             u32 primitive_count) {
    ++PcFrameStats.indexed_primitive_calls;
    PCDeviceLastResult =
        PCDeviceBackend.device->DrawIndexedPrimitive(type, base_vertex, minimum_vertex, vertex_count, start_index, primitive_count);
}

extern "C" void PCDeviceDrawIndexedPrimitiveUPPc(i32 type, u32 minimum_vertex, u32 vertex_count, u32 primitive_count, const void *indices,
                                                 i32 index_format, const void *vertices, u32 stride) {
    ++PcFrameStats.indexed_primitive_up_calls;
    PCDeviceStateCache.vertex_buffer = NULL;
    PCDeviceStateCache.index_buffer = NULL;
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    PCDeviceLastResult =
        device->DrawIndexedPrimitiveUP(type, minimum_vertex, vertex_count, primitive_count, indices, index_format, vertices, stride);
}

extern "C" void PCDeviceDrawPrimitive(i32 type, u32 start, u32 count) {
    ++PcFrameStats.primitive_calls;
    PCDeviceLastResult = PCDeviceBackend.device->DrawPrimitive(type, start, count);
}

extern "C" void PCDeviceDrawPrimitiveUPPc(i32 type, u32 count, const void *vertices, u32 stride) {
    ++PcFrameStats.primitive_up_calls;
    PCDeviceStateCache.vertex_buffer = NULL;
    PCDeviceStateCache.index_buffer = NULL;
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    PCDeviceLastResult = device->DrawPrimitiveUP(type, count, vertices, stride);
}

extern "C" void fun_006e49f0(void) {
}

extern "C" void fun_006e4a00(void) {
}

extern "C" HRESULT PCDeviceEndScene(void) {
    return PCDeviceBackend.EndScene();
}

extern "C" void PCDeviceEndStateBlock(void **state_block) {
    PCDeviceLastResult = PCDeviceBackend.device->EndStateBlock(state_block);
}

void PCDeviceEvictManagedResources() {
    PC_D3D9_DEVICE *view = PCDeviceBackend.device;
    PCDeviceLastResult = view->EvictManagedResources();
}

extern "C" i32 PCDeviceGetAvailableTextureMem(void) {
    PCDeviceLastResult = static_cast<HRESULT>(PCDeviceBackend.device->GetAvailableTextureMem());
    return 0;
}

extern "C" void PCDeviceGetClipPlane(u32 index, f32 *plane) {
    PCDeviceLastResult = PCDeviceBackend.device->GetClipPlane(index, plane);
}

extern "C" void PCDeviceGetClipStatus(void *status) {
    PCDeviceLastResult = PCDeviceBackend.device->GetClipStatus(status);
}

extern "C" void PCDeviceGetCreationParameters(void *parameters) {
    PCDeviceLastResult = PCDeviceBackend.device->GetCreationParameters(parameters);
}

extern "C" void PCDeviceGetCurrentTexturePalette(u32 *palette) {
    PCDeviceLastResult = PCDeviceBackend.device->GetCurrentTexturePalette(palette);
}

/* Whether the adapter accepts format for the resource type and usage in its
 * current display mode. */
extern "C" HRESULT PCDeviceCheckFormat(i32 format, i32 resource_type, u32 usage) {
    GRAPHICS_CAPS caps;
    GRAPHICS_DISPLAY_MODE mode;
    PCDeviceBackend.device->GetDeviceCaps(&caps);
    PCDeviceBackend.factory->GetAdapterDisplayMode(caps.adapter_ordinal, &mode);
    return PCDeviceBackend.factory->CheckDeviceFormat(caps.adapter_ordinal, caps.device_type, mode.format, usage, resource_type, format);
}

extern "C" void PCDeviceGetDisplayMode(u32 swap_chain, void *mode) {
    PCDeviceLastResult = PCDeviceBackend.device->GetDisplayMode(swap_chain, mode);
}

extern "C" void PCDeviceGetFrontBufferData(u32 swap_chain, PC_TEXTURE_RESOURCE *surface) {
    PCDeviceLastResult = PCDeviceBackend.device->GetFrontBufferData(swap_chain, surface);
}

extern "C" void PCDeviceGetFVFPc(u32 *fvf) {
    PCDeviceLastResult = PCDeviceBackend.device->GetFVF(fvf);
}

extern "C" void PCDeviceGetIndices(PC_BUFFER_RESOURCE **indices) {
    PCDeviceLastResult = PCDeviceBackend.device->GetIndices(indices);
}

extern "C" void PCDeviceGetLight(u32 index, void *light) {
    PCDeviceLastResult = PCDeviceBackend.device->GetLight(index, light);
}

extern "C" void PCDeviceGetLightEnable(u32 index, BOOL *enabled) {
    PCDeviceLastResult = PCDeviceBackend.device->GetLightEnable(index, enabled);
}

extern "C" void PCDeviceGetMaterial(void *material) {
    PCDeviceLastResult = PCDeviceBackend.device->GetMaterial(material);
}

/* N-patches are not used: the mode always reads as 0. */
extern "C" f32 PCDeviceGetNPatchMode(void) {
    return 0.0f;
}

extern "C" i32 PCDeviceGetNumberOfSwapChains(void) {
    PCDeviceLastResult = static_cast<HRESULT>(PCDeviceBackend.device->GetNumberOfSwapChains());
    return 0;
}

extern "C" void PCDeviceGetPaletteEntries(u32 palette, PALETTEENTRY *entries) {
    PCDeviceLastResult = PCDeviceBackend.device->GetPaletteEntries(palette, entries);
}

extern "C" void PCDeviceGetPixelShader(IDirect3DPixelShader9 **shader) {
    PCDeviceLastResult = PCDeviceBackend.device->GetPixelShader(shader);
}

extern "C" void PCDeviceGetPixelShaderConstantBPc(u32 start, BOOL *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->GetPixelShaderConstantB(start, data, count);
}

extern "C" void PCDeviceGetPixelShaderConstantFPc(u32 start, f32 *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->GetPixelShaderConstantF(start, data, count);
}

extern "C" void PCDeviceGetPixelShaderConstantIPc(u32 start, i32 *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->GetPixelShaderConstantI(start, data, count);
}

extern "C" void PCDeviceGetRasterStatus(u32 swap_chain, void *status) {
    PCDeviceLastResult = PCDeviceBackend.device->GetRasterStatus(swap_chain, status);
}

extern "C" void PCDeviceGetRenderState(i32 state, u32 *value) {
    PCDeviceLastResult = PCDeviceBackend.device->GetRenderState(state, value);
}

extern "C" void PCDeviceGetRenderTarget(u32 index, PC_TEXTURE_RESOURCE **target) {
    PCDeviceLastResult = PCDeviceBackend.device->GetRenderTarget(index, target);
}

extern "C" void PCDeviceGetRenderTargetData(PC_TEXTURE_RESOURCE *target, PC_TEXTURE_RESOURCE *destination) {
    PCDeviceLastResult = PCDeviceBackend.device->GetRenderTargetData(target, destination);
}

extern "C" void PCDeviceGetSamplerState(u32 sampler, i32 type, u32 *value) {
    PCDeviceLastResult = PCDeviceBackend.device->GetSamplerState(sampler, type, value);
}

extern "C" void PCDeviceGetScissorRect(RECT *rect) {
    PCDeviceLastResult = PCDeviceBackend.device->GetScissorRect(rect);
}

extern "C" i32 PCDeviceGetSoftwareVertexProcessing(void) {
    PCDeviceLastResult = PCDeviceBackend.device->GetSoftwareVertexProcessing();
    return 0;
}

extern "C" void PCDeviceGetStreamSource(u32 stream, PC_BUFFER_RESOURCE **buffer, u32 *offset, u32 *stride) {
    PCDeviceLastResult = PCDeviceBackend.device->GetStreamSource(stream, buffer, offset, stride);
}

extern "C" void PCDeviceGetStreamSourceFreq(u32 stream, u32 *divider) {
    PCDeviceLastResult = PCDeviceBackend.device->GetStreamSourceFreq(stream, divider);
}

extern "C" void PCDeviceGetSwapChain(u32 index, void **swap_chain) {
    PCDeviceLastResult = PCDeviceBackend.device->GetSwapChain(index, swap_chain);
}

extern "C" void PCDeviceGetTexture(u32 stage, void **texture) {
    PCDeviceLastResult = PCDeviceBackend.device->GetTexture(stage, texture);
}

extern "C" void PCDeviceGetTextureStageState(u32 stage, i32 type, u32 *value) {
    PCDeviceLastResult = PCDeviceBackend.device->GetTextureStageState(stage, type, value);
}

extern "C" void PCDeviceGetTransform(i32 state, NUMTX *matrix) {
    PCDeviceLastResult = PCDeviceBackend.device->GetTransform(state, matrix);
}

extern "C" void PCDeviceGetVertexDeclaration(PC_TEXTURE_RESOURCE **declaration) {
    PCDeviceLastResult = PCDeviceBackend.device->GetVertexDeclaration(declaration);
}

extern "C" void PCDeviceGetVertexShader(IDirect3DVertexShader9 **shader) {
    PCDeviceLastResult = PCDeviceBackend.device->GetVertexShader(shader);
}

extern "C" void PCDeviceGetVertexShaderConstantBPc(u32 start, BOOL *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->GetVertexShaderConstantB(start, data, count);
}

extern "C" void PCDeviceGetVertexShaderConstantFPc(u32 start, f32 *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->GetVertexShaderConstantF(start, data, count);
}

extern "C" void PCDeviceGetVertexShaderConstantIPc(u32 start, i32 *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->GetVertexShaderConstantI(start, data, count);
}

extern "C" void NuPs2GetViewport(NUVPCURRENT *viewport) {
    if (viewport != NULL) {
        viewport->x = PCDeviceBackend.requested_viewport.x;
        viewport->y = PCDeviceBackend.requested_viewport.y;
        viewport->width = PCDeviceBackend.requested_viewport.width;
        viewport->height = PCDeviceBackend.requested_viewport.height;
        memcpy(&viewport->min_z, &PCDeviceBackend.requested_viewport.min_z, sizeof(viewport->min_z));
        memcpy(&viewport->max_z, &PCDeviceBackend.requested_viewport.max_z, sizeof(viewport->max_z));
    }
}

// Platform aspect supplier.
extern "C" void PCDeviceLightEnable(u32 index, BOOL enable) {
    PCDeviceLastResult = PCDeviceBackend.device->LightEnable(index, enable);
}

extern "C" void PCDeviceMultiplyTransform(i32 state, const NUMTX *matrix) {
    PCDeviceLastResult = PCDeviceBackend.device->MultiplyTransform(state, matrix);
}

extern "C" void PCDeviceProcessVertices(u32 source_start, u32 destination_index, u32 count, PC_BUFFER_RESOURCE *destination,
                                        PC_TEXTURE_RESOURCE *declaration, u32 flags) {
    PCDeviceLastResult = PCDeviceBackend.device->ProcessVertices(source_start, destination_index, count, destination, declaration, flags);
}

extern "C" void PCDeviceSetClipPlane(u32 index, const f32 *plane) {
    PCDeviceLastResult = PCDeviceBackend.device->SetClipPlane(index, plane);
}

extern "C" void PCDeviceSetClipStatus(const void *status) {
    PCDeviceLastResult = PCDeviceBackend.device->SetClipStatus(status);
}

extern "C" void PCDeviceSetCurrentTexturePalette(u32 palette) {
    PCDeviceLastResult = PCDeviceBackend.device->SetCurrentTexturePalette(palette);
}

extern "C" void PCDeviceSetCursorPositionEx(i32 x, i32 y, u32 flags) {
    PCDeviceBackend.device->SetCursorPosition(x, y, flags);
}

extern "C" void PCDeviceSetCursorProperties(u32 x, u32 y, PC_TEXTURE_RESOURCE *bitmap) {
    PCDeviceLastResult = PCDeviceBackend.device->SetCursorProperties(x, y, bitmap);
}

extern "C" void PCDeviceSetDepthStencilSurface(PC_TEXTURE_RESOURCE *surface) {
    PCDeviceLastResult = PCDeviceBackend.device->SetDepthStencilSurface(surface);
}

extern "C" void PCDeviceSetDialogBoxMode(BOOL enable) {
    PCDeviceLastResult = PCDeviceBackend.device->SetDialogBoxMode(enable);
}

extern "C" void PCDeviceSetFVFPc(u32 fvf) {
    PCDeviceStateCache.vertex_declaration = NULL;
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    PCDeviceLastResult = device->SetFVF(fvf);
}

extern "C" void PCDeviceSetIndices(PC_BUFFER_RESOURCE *buffer) {
    if (PCDeviceStateCacheEnabled != 0) {
        if (PCDeviceStateCache.index_buffer == buffer) {
            return;
        }
        PCDeviceStateCache.index_buffer = buffer;
    }
    PCDeviceLastResult = PCDeviceBackend.device->SetIndices(buffer);
}

extern "C" void PCDeviceSetLight(u32 index, const void *light) {
    PCDeviceLastResult = PCDeviceBackend.device->SetLight(index, light);
}

extern "C" void PCDeviceSetMaterial(const void *material) {
    PCDeviceLastResult = PCDeviceBackend.device->SetMaterial(material);
}

extern "C" void PCDeviceSetNPatchMode(f32 segments) {
    PCDeviceLastResult = PCDeviceBackend.device->SetNPatchMode(segments);
}

extern "C" void PCDeviceSetPaletteEntries(u32 palette, const PALETTEENTRY *entries) {
    PCDeviceLastResult = PCDeviceBackend.device->SetPaletteEntries(palette, entries);
}

extern "C" void PCDeviceSetPixelShader(IDirect3DPixelShader9 *shader) {
    PCDeviceLastResult = PCDeviceBackend.device->SetPixelShader(shader);
    SAGA_SKIN_CALL(skin_trace_bind, 1, (unsigned)shader, PCDeviceLastResult);
}

extern "C" void PCDeviceSetPixelShaderConstantBPc(u32 start, const BOOL *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->SetPixelShaderConstantB(start, data, count);
}

extern "C" void PCDeviceSetPixelShaderConstantsF(UINT start, const f32 *values, UINT count) {
    PCDeviceLastResult = PCDeviceBackend.device->SetPixelShaderConstantF(start, values, count);
    SAGA_SKIN_CALL(skin_trace_upload, 1, start, count, values, PCDeviceLastResult);
}

extern "C" void PCDeviceSetPixelShaderConstantIPc(u32 start, const i32 *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->SetPixelShaderConstantI(start, data, count);
}

extern "C" void PCDeviceSetRenderState(i32 state, u32 value) {
    i16 cache_index;

    if (PCDeviceStateCacheEnabled != 0) {
        switch (state) {
            case D3DRS_COLORWRITEENABLE:
                cache_index = 0;
                break;
            case D3DRS_COLORWRITEENABLE1:
                cache_index = 1;
                break;
            case D3DRS_COLORWRITEENABLE2:
                cache_index = 2;
                break;
            case D3DRS_COLORWRITEENABLE3:
                cache_index = 3;
                break;
            case D3DRS_ZENABLE:
                cache_index = 4;
                break;
            case D3DRS_ZWRITEENABLE:
                cache_index = 5;
                break;
            case D3DRS_ZFUNC:
                cache_index = 6;
                break;
            case D3DRS_CULLMODE:
                cache_index = 7;
                break;
            case D3DRS_ALPHATESTENABLE:
                cache_index = 8;
                break;
            case D3DRS_ALPHABLENDENABLE:
                cache_index = 9;
                break;
            case D3DRS_SRCBLEND:
                cache_index = 10;
                break;
            case D3DRS_DESTBLEND:
                cache_index = 11;
                break;
            default:
                goto submit;
        }
        if ((u32)PCDeviceStateCache.render_states[cache_index] == value) {
            return;
        }
        PCDeviceStateCache.render_states[cache_index] = (i32)value;
    }

submit:
    PCDeviceStateCache.state_key = -1;
    PCDeviceLastResult = PCDeviceBackend.device->SetRenderState(state, value);
}

extern "C" void PCDeviceSetSamplerState(u32 stage, i32 state, u32 value) {
    PCDeviceSamplerInvalidation[stage][0] = -1;
    PCDeviceSamplerInvalidation[stage][1] = -1;
    if (PCDeviceStateCacheEnabled != 0 && stage < 8 && state < 14 && state != D3DSAMP_BORDERCOLOR) {
        if ((u32)PCDeviceStateCache.sampler_states[stage][state] == value) {
            return;
        }
        PCDeviceStateCache.sampler_states[stage][state] = (i32)value;
    }
    PCDeviceLastResult = PCDeviceBackend.device->SetSamplerState(stage, state, value);
}

extern "C" void PCDeviceSetScissorRect(const RECT *rect) {
    PCDeviceLastResult = PCDeviceBackend.device->SetScissorRect(rect);
}

void PCDeviceSetSoftwareVertexProcessing(BOOL enabled) {
    PC_D3D9_DEVICE *view = PCDeviceBackend.device;
    PCDeviceLastResult = view->SetSoftwareVertexProcessing(enabled);
}

extern "C" void PCDeviceSetStreamSource(u32 stream, PC_BUFFER_RESOURCE *buffer, u32 offset, u32 stride) {
    if (PCDeviceStateCacheEnabled != 0) {
        if (PCDeviceStateCache.vertex_buffer == buffer && PCDeviceStateCache.stream_stride == stride &&
            PCDeviceStateCache.stream_number == stream && PCDeviceStateCache.stream_offset == offset) {
            return;
        }
        PCDeviceStateCache.vertex_buffer = buffer;
        PCDeviceStateCache.stream_number = stream;
        PCDeviceStateCache.stream_stride = stride;
        PCDeviceStateCache.stream_offset = offset;
    }
    PCDeviceLastResult = PCDeviceBackend.device->SetStreamSource(stream, buffer, offset, stride);
}

extern "C" void PCDeviceSetStreamSourceFreq(u32 stream, u32 setting) {
    PCDeviceLastResult = PCDeviceBackend.device->SetStreamSourceFreq(stream, setting);
}

extern "C" void PCDeviceSetTexture(u32 stage, void *texture) {
    if (PCDeviceStateCacheEnabled != 0 && stage < 5) {
        if (PCDeviceStateCache.textures[stage] == texture) {
            return;
        }
        PCDeviceStateCache.textures[stage] = texture;
    }
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    PCDeviceLastResult = device->SetTexture(stage, texture);
}

extern "C" void PCDeviceSetTextureStageState(u32 stage, i32 state, u32 value) {
    PCDeviceLastResult = PCDeviceBackend.device->SetTextureStageState(stage, state, value);
}

extern "C" HRESULT PCDeviceSetTransform(i32 state, const NUMTX *matrix) {
    HRESULT result = PCDeviceBackend.device->SetTransform(state, matrix);
    PCDeviceLastResult = result;
    return result;
}

extern "C" void PCDeviceSetVertexDeclaration(PC_TEXTURE_RESOURCE *declaration) {
    if (PCDeviceStateCacheEnabled != 0) {
        if (PCDeviceStateCache.vertex_declaration == declaration) {
            return;
        }
        PCDeviceStateCache.vertex_declaration = declaration;
    }
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexDeclaration(declaration);
}

extern "C" void PCDeviceSetVertexShader(IDirect3DVertexShader9 *shader) {
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShader(shader);
    SAGA_SKIN_CALL(skin_trace_bind, 0, (unsigned)shader, PCDeviceLastResult);
}

extern "C" void PCDeviceSetVertexShaderConstantBPc(u32 start, const BOOL *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantB(start, data, count);
}

extern "C" void PCDeviceSetVertexShaderConstantsF(UINT start, const f32 *values, UINT count) {
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantF(start, values, count);
    SAGA_SKIN_CALL(skin_trace_upload, 0, start, count, values, PCDeviceLastResult);
}

extern "C" void PCDeviceSetVertexShaderConstantIPc(u32 start, const i32 *data, u32 count) {
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantI(start, data, count);
}

extern "C" void NuVpSubmit(const PC_VIEWPORT *viewport) {
    if (viewport != NULL) {
        PCDeviceBackend.ApplyViewport(viewport);
    }
}

extern "C" i32 PCDeviceShowCursor(i32 show) {
    if (PCDeviceBackend.device != NULL) {
        NudxFw_D3DBeginCriticalSection();
        PCDeviceLastResult = PCDeviceBackend.device->ShowCursor(show);
        NudxFw_D3DEndCriticalSection();
    }
    return 0;
}

extern "C" i32 PCDeviceSetCursorPosition(i32 x, i32 y) {
    PCDeviceBackend.device->SetCursorPosition(x, y, 0);
    return 0;
}

extern "C" void PCDeviceStretchRect(PC_TEXTURE_RESOURCE *source, const RECT *source_rect, PC_TEXTURE_RESOURCE *destination,
                                    const RECT *destination_rect, i32 filter) {
    PCDeviceLastResult = PCDeviceBackend.device->StretchRect(source, source_rect, destination, destination_rect, filter);
}

extern "C" HRESULT PCDeviceTestCooperativeLevel() {
    PC_D3D9_DEVICE *device = PCDeviceBackend.device;
    return device->TestCooperativeLevel();
}

extern "C" void PCDeviceUpdateSurface(PC_TEXTURE_RESOURCE *source, const RECT *source_rect, PC_TEXTURE_RESOURCE *destination,
                                      const POINT *destination_point) {
    PCDeviceLastResult = PCDeviceBackend.device->UpdateSurface(source, source_rect, destination, destination_point);
}

extern "C" void PCDeviceUpdateTexture(PC_TEXTURE_RESOURCE *source, PC_TEXTURE_RESOURCE *destination) {
    PCDeviceLastResult = PCDeviceBackend.device->UpdateTexture(source, destination);
}

extern "C" void PCDeviceValidateDevice(u32 *passes) {
    PCDeviceLastResult = PCDeviceBackend.device->ValidateDevice(passes);
}

extern "C" void PCDeviceCreateTextureFromFile(char *path, PC_TEXTURE_RESOURCE **texture) {
    NudxFw_D3DBeginCriticalSection();
    u32 size = static_cast<u32>(NuFileSize(path));
    if (size > 0) {
        void *data = NuFileLoad(path);
        if (data != NULL) {
            PCDeviceLastResult = D3DXCreateTextureFromFileInMemory(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data, size,
                                                                   reinterpret_cast<IDirect3DTexture9 **>(texture));
            NuFree(data, ".\\d3dCalls.cpp", 1032);
        }
    }
    NudxFw_D3DEndCriticalSection();
}

extern "C" void PCDeviceCreateRenderToSurface(u32 width, u32 height, i32 format, BOOL depth_stencil, i32 depth_stencil_format,
                                              ID3DXRenderToSurface **render) {
    PCDeviceLastResult =
        D3DXCreateRenderToSurface(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), width, height,
                                  static_cast<D3DFORMAT>(format), depth_stencil, static_cast<D3DFORMAT>(depth_stencil_format), render);
}

extern "C" void PCDeviceCreateFont(i32 height, u32 width, u32 weight, u32 mip_levels, BOOL italic, u32 char_set, u32 output_precision,
                                   u32 quality, u32 pitch_and_family, const char *face_name, ID3DXFont **font) {
    PCDeviceLastResult = D3DXCreateFontA(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), height, width, weight, mip_levels,
                                         italic, char_set, output_precision, quality, pitch_and_family, face_name, font);
}

extern "C" void PCDeviceCreateEffectFromFile(const char *path, const D3DXMACRO *defines, ID3DXInclude *include, u32 flags,
                                             ID3DXEffectPool *pool, ID3DXEffect **effect, ID3DXBuffer **errors) {
    PCDeviceLastResult = D3DXCreateEffectFromFileA(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), path, defines, include,
                                                   flags, pool, effect, errors);
}

extern "C" void PCDeviceCreateTextureFromMemory(const void *data, u32 size, PC_TEXTURE_RESOURCE **texture) {
    PCDeviceLastResult = D3DXCreateTextureFromFileInMemory(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data, size,
                                                           reinterpret_cast<IDirect3DTexture9 **>(texture));
}

extern "C" void PCDeviceCreateTextureFromFileInMemory(const void *data, u32 size, PC_TEXTURE_RESOURCE **texture) {
    PCDeviceLastResult = D3DXCreateTextureFromFileInMemory(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data, size,
                                                           reinterpret_cast<IDirect3DTexture9 **>(texture));
}

extern "C" void PCDeviceCreateTextureFromMemoryEx(const void *data, u32 size, u32 width, u32 height, u32 levels, u32 usage, i32 format,
                                                  i32 pool, u32 filter, u32 mip_filter, u32 colour_key, D3DXIMAGE_INFO *information,
                                                  PALETTEENTRY *palette, PC_TEXTURE_RESOURCE **resource) {
    PCDeviceLastResult =
        D3DXCreateTextureFromFileInMemoryEx(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data, size, width, height, levels,
                                            usage, static_cast<D3DFORMAT>(format), static_cast<D3DPOOL>(pool), filter, mip_filter,
                                            colour_key, information, palette, reinterpret_cast<IDirect3DTexture9 **>(resource));
}

extern "C" void PCDeviceCreateCubeTextureFromMemory(const void *data, u32 size, PC_TEXTURE_RESOURCE **resource) {
    PCDeviceLastResult = D3DXCreateCubeTextureFromFileInMemory(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data, size,
                                                               reinterpret_cast<IDirect3DCubeTexture9 **>(resource));
}

extern "C" void PCDeviceCreateCubeTextureFromFile(char *path, PC_TEXTURE_RESOURCE **resource) {
    u32 size = static_cast<u32>(NuFileSize(path));
    if (size > 0) {
        void *data = NuFileLoad(path);
        if (data != NULL) {
            PCDeviceLastResult = D3DXCreateCubeTextureFromFileInMemory(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data,
                                                                       size, reinterpret_cast<IDirect3DCubeTexture9 **>(resource));
            NuFree(data, ".\\d3dCalls.cpp", 1116);
        }
    }
}

extern "C" void PCDeviceCreateEffect(const void *data, u32 size, const D3DXMACRO *defines, ID3DXInclude *include, u32 flags,
                                     ID3DXEffectPool *pool, ID3DXEffect **effect, ID3DXBuffer **errors) {
    PCDeviceLastResult = D3DXCreateEffect(reinterpret_cast<IDirect3DDevice9 *>(PCDeviceBackend.device), data, size, defines, include, flags,
                                          pool, effect, errors);
}

extern "C" void PCDeviceReleaseResource(PC_TEXTURE_RESOURCE *resource) {
    PCDeviceLastResult = static_cast<HRESULT>(resource->Release());
}

extern "C" void PCDeviceReleaseTexture(PC_TEXTURE_RESOURCE **texture) {
    if (*texture != NULL) {
        (*texture)->Release();
        *texture = NULL;
    }
}

extern "C" void PCDeviceLockVertexBuffer(u32 offset, u32 size, void **data, u32 flags, PC_BUFFER_RESOURCE *resource) {
    PCDeviceLastResult = resource->Lock(offset, size, data, flags);
}

extern "C" HRESULT PCDeviceUnlockVertexBuffer(PC_BUFFER_RESOURCE *resource) {
    return resource->Unlock();
}

extern "C" void PCDeviceLockIndexBuffer(u32 offset, u32 size, void **data, u32 flags, PC_BUFFER_RESOURCE *resource) {
    PCDeviceLastResult = resource->Lock(offset, size, data, flags);
}

extern "C" HRESULT PCDeviceUnlockIndexBuffer(PC_BUFFER_RESOURCE *resource) {
    return resource->Unlock();
}

extern "C" void fun_006e5c10(void) {
}

extern "C" void PCDeviceSetVertexShaderMatrix(u32 start, const f32 *matrix) {
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantF(start, matrix, 4);
}

extern "C" void PCDeviceSetVertexShaderRows(u32 start, const f32 *rows) {
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantF(start, rows, 1);
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantF(start + 1, rows + 3, 1);
    PCDeviceLastResult = PCDeviceBackend.device->SetVertexShaderConstantF(start + 2, rows + 6, 1);
}

extern "C" void PCDeviceSetGammaRamp(const void *ramp) {
    PCDeviceBackend.device->SetGammaRamp(0, 1, ramp);
}

extern "C" void PCDeviceGetGammaRamp(void *ramp) {
    PCDeviceBackend.device->GetGammaRamp(0, ramp);
}

extern "C" void PCDeviceToggleStateCache(void) {
    PCDeviceStateCacheEnabled = PCDeviceStateCacheEnabled == 0;
}

/* Copies a render-target surface to system memory and writes it as the first free "<prefix>_pcNNN.bmp".
   No caller. */
extern "C" void PCDeviceSaveSurfaceBmp(const char *prefix, PC_SURFACE *surface) {
    PC_SURFACE *copy;
    PC_TEXTURE_RESOURCE *texture;
    PC_TEXTURE_LEVEL_DESC desc;
    PC_LOCKED_RECT locked;
    BITMAPFILEHEADER file_header;
    BITMAPINFOHEADER info_header;
    char path[256];
    PC_D3D9_DEVICE *device;
    NUFILE file;
    u8 *row;
    i32 width;
    i32 height;
    i32 pitch;
    i32 index;
    i32 y;

    NudxFw_D3DBeginCriticalSection();
    surface->GetDesc(&desc);
    width = desc.width;
    height = desc.height;
    device = PCDeviceBackend.device;
    PCDeviceLastResult = device->CreateTexture(width, height, 1, 0, desc.format, 2, &texture, NULL);
    texture->GetSurfaceLevel(0, reinterpret_cast<PC_TEXTURE_RESOURCE **>(&copy));
    index = 0;
    sprintf(path, "%s_pc%03d.bmp", prefix, index++);
    while (NuFileSize(path) > 0) {
        sprintf(path, "%s_pc%03d.bmp", prefix, index++);
    }
    device = PCDeviceBackend.device;
    DXGetErrorString9A(
        device->GetRenderTargetData(reinterpret_cast<PC_TEXTURE_RESOURCE *>(surface), reinterpret_cast<PC_TEXTURE_RESOURCE *>(copy)));
    file_header.bfType = 0x4d42;
    file_header.bfSize = width * height * 4 + 0x36;
    file_header.bfReserved1 = 0;
    file_header.bfReserved2 = 0;
    file_header.bfOffBits = 0x36;
    info_header.biSize = 0x28;
    info_header.biWidth = width;
    info_header.biHeight = height;
    info_header.biPlanes = 1;
    info_header.biBitCount = 0x20;
    info_header.biCompression = 0;
    info_header.biSizeImage = width * height * 4;
    info_header.biXPelsPerMeter = 1;
    info_header.biYPelsPerMeter = 1;
    info_header.biClrUsed = 0;
    info_header.biClrImportant = 0;
    copy->LockRect(&locked, NULL, 0x10);
    file = NuFileOpen(path, 1);
    NuFileWrite(file, &file_header, sizeof(file_header));
    NuFileWrite(file, &info_header, sizeof(info_header));
    pitch = locked.pitch;
    row = (u8 *)locked.bits + (height - 1) * pitch;
    for (y = 0; y < height; y++) {
        NuFileWrite(file, row, width * 4);
        row -= pitch;
    }
    NuFileClose(file);
    copy->UnlockRect();
    if (texture != NULL) {
        texture->Release();
        texture = NULL;
    }
    if (copy != NULL) {
        copy->Release();
        copy = NULL;
    }
    NudxFw_D3DEndCriticalSection();
}

extern "C" {
    CPU_VENDOR_WORDS CpuVendorName = {0x3f3f3f3fu, 0x3f3f3f3fu, 0x3f3f3f3fu, {0}};
    u32 CpuVendor = 0;
    u32 CpuHas3dnow = 0;
    i32 PCClipUseSSE = 0;
    u32 CpuHasSse2 = 0;
    u32 CpuExtendedLeafMax = 0;
    u32 CpuExtendedFeatures = 0;
    u32 CpuHasCpuid = 0;
    u32 CpuBasicLeafMax = 0;
    u32 CpuProcessorType = 0;
    u32 CpuFamily = 0;
    u32 CpuModel = 0;
    u32 CpuStepping = 0;
    u8 CpuBrandIndex = 0;
    u32 CpuHasFpu = 0;
    u32 CpuHasVme = 0;
    u32 CpuHasDe = 0;
    u32 CpuHasPse = 0;
    u32 CpuHasTsc = 0;
    u32 CpuHasMsr = 0;
    u32 CpuHasPae = 0;
    u32 CpuHasMce = 0;
    u32 CpuHasCmpxchg8b = 0;
    u32 CpuHasApic = 0;
    u32 CpuHasPge = 0;
    u32 CpuHasMca = 0;
    u32 CpuHasCmov = 0;
    u32 CpuHasPat = 0;
    u32 CpuHasMmx = 0;
    u32 CpuInitialized = 0;
    i32 dat_0297c194 = 0;
}

PC_DEVICE_STATE_CACHE::PC_DEVICE_STATE_CACHE() {
    Invalidate();
}

/* Detects the CPU with a hand-written inline assembly block; the shifts by
   zero come from its uniform field-extraction pattern. */
extern "C" void CpuDetectFeatures(void) {
    __asm {
        pushfd
        pop eax
        mov ecx, eax
        xor eax, 0x200000
        push eax
        popfd
        pushfd
        pop eax
        xor eax, ecx
        jne has_cpuid
        mov CpuHasCpuid, 0
        mov CpuBasicLeafMax, 0
        mov ebx, CpuVendorNoCpuid.word0
        mov edx, CpuVendorNoCpuid.word1
        mov ecx, CpuVendorNoCpuid.word2
        mov CpuVendorName.word0, ebx
        mov CpuVendorName.word1, edx
        mov CpuVendorName.word2, ecx
        jmp done
    has_cpuid:
        mov CpuHasCpuid, 1
        mov eax, 0
        cpuid
        mov CpuBasicLeafMax, eax
        mov CpuVendorName.word0, ebx
        mov CpuVendorName.word1, edx
        mov CpuVendorName.word2, ecx
        cmp ebx, CpuVendorIntel.word0
        jne not_intel
        cmp edx, CpuVendorIntel.word1
        jne not_intel
        cmp ecx, CpuVendorIntel.word2
        jne not_intel
        mov CpuVendor, 1
        jmp vendor_known
    not_intel:
        cmp ebx, CpuVendorAmd.word0
        jne not_amd
        cmp edx, CpuVendorAmd.word1
        jne not_amd
        cmp ecx, CpuVendorAmd.word2
        jne not_amd
        mov CpuVendor, 2
        jmp vendor_known
    not_amd:
        cmp ebx, CpuVendorCyrix.word0
        jne not_cyrix
        cmp edx, CpuVendorCyrix.word1
        jne not_cyrix
        cmp ecx, CpuVendorCyrix.word2
        jne not_cyrix
        mov CpuVendor, 3
        jmp vendor_known
    not_cyrix:
        mov CpuVendor, 0
    vendor_known:
        cmp eax, 0
        je done
        mov eax, 1
        cpuid
        mov edi, eax
        and edi, 0x3000
        shr edi, 12
        mov CpuProcessorType, edi
        mov edi, eax
        and edi, 0xf00
        shr edi, 8
        mov CpuFamily, edi
        mov edi, eax
        and edi, 0xf0
        shr edi, 4
        mov CpuModel, edi
        mov edi, eax
        and edi, 0xf
        shr edi, 0
        mov CpuStepping, edi
        mov CpuBrandIndex, bl
        mov edi, edx
        and edi, 0x1
        shr edi, 0
        mov CpuHasFpu, edi
        mov edi, edx
        and edi, 0x2
        shr edi, 1
        mov CpuHasVme, edi
        mov edi, edx
        and edi, 0x1
        shr edi, 0
        mov CpuHasFpu, edi
        mov edi, edx
        and edi, 0x4
        shr edi, 2
        mov CpuHasDe, edi
        mov edi, edx
        and edi, 0x8
        shr edi, 3
        mov CpuHasPse, edi
        mov edi, edx
        and edi, 0x10
        shr edi, 4
        mov CpuHasTsc, edi
        mov edi, edx
        and edi, 0x20
        shr edi, 5
        mov CpuHasMsr, edi
        mov edi, edx
        and edi, 0x40
        shr edi, 6
        mov CpuHasPae, edi
        mov edi, edx
        and edi, 0x80
        shr edi, 7
        mov CpuHasMce, edi
        mov edi, edx
        and edi, 0x100
        shr edi, 8
        mov CpuHasCmpxchg8b, edi
        mov edi, edx
        and edi, 0x200
        shr edi, 9
        mov CpuHasApic, edi
        mov edi, edx
        and edi, 0x1000
        shr edi, 12
        mov CpuHasPge, edi
        mov edi, edx
        and edi, 0x2000
        shr edi, 13
        mov CpuHasMca, edi
        mov edi, edx
        and edi, 0x4000
        shr edi, 14
        mov CpuHasCmov, edi
        mov edi, edx
        and edi, 0x8000
        shr edi, 15
        mov CpuHasPat, edi
        mov edi, edx
        and edi, 0x800000
        shr edi, 23
        mov CpuHasMmx, edi
        mov eax, CpuVendor
        cmp eax, 1
        je intel_features
        cmp eax, 2
        je amd_features
        cmp eax, 3
        je cyrix_features
        jmp done
    intel_features:
        mov edi, edx
        and edi, 0x2000000
        shr edi, 25
        mov PCClipUseSSE, edi
        mov edi, edx
        and edi, 0x4000000
        shr edi, 26
        mov CpuHasSse2, edi
        jmp done
    amd_features:
        mov edi, edx
        and edi, 0x2000000
        shr edi, 25
        mov PCClipUseSSE, edi
        mov eax, 0x80000000
        cpuid
        mov CpuExtendedLeafMax, eax
        test eax, eax
        je done
        mov eax, 0x80000001
        cpuid
        mov CpuExtendedFeatures, edx
        mov edi, edx
        and edi, 0x80000000
        shr edi, 31
        mov CpuHas3dnow, edi
        jmp done
    cyrix_features:
        mov eax, 0x80000000
        cpuid
        mov CpuExtendedLeafMax, eax
        cmp eax, 0x80000000
        jl done
        mov eax, 0x80000001
        cmp eax, CpuExtendedLeafMax
        ja done
        cpuid
        mov CpuExtendedFeatures, edx
        jmp done
    done:
    }
    if (CpuVendor == 2 && PCClipUseSSE != 0) {
        // Executing an SSE instruction faults when the OS has not enabled SSE state saving.
        __try {
            __asm orps xmm0, xmm0
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            PCClipUseSSE = 0;
        }
    }
    CpuInitialized = 1;
}

/* Lazy accessors for the detected CPU fields. None has a caller. */
extern "C" u32 CpuGetHasCpuid(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasCpuid;
}

extern "C" u32 CpuGetFamily(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuFamily;
}

extern "C" u32 CpuGetProcessorType(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuProcessorType;
}

extern "C" u32 CpuGetModel(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuModel;
}

extern "C" u32 CpuGetStepping(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuStepping;
}

extern "C" {
    u32 CpuUnsetValue0 = 0;
}

extern "C" u32 CpuGetUnsetValue0(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuUnsetValue0;
}

extern "C" u32 CpuGetBasicLeafMax(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuBasicLeafMax;
}

extern "C" {
    u32 CpuUnsetValue1 = 0;
}

extern "C" u32 CpuGetUnsetValue1(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuUnsetValue1;
}

extern "C" u32 CpuGetHasFpu(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasFpu;
}

extern "C" u32 CpuGetHasMmx(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasMmx;
}

extern "C" u32 CpuGetHasTsc(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasTsc;
}

extern "C" u32 CpuGetHasDe(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasDe;
}

extern "C" u32 CpuGetHasApic(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasApic;
}

extern "C" u32 CpuGetHasPat(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasPat;
}

extern "C" u32 CpuGetHasVme(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasVme;
}

extern "C" u32 CpuGetHasPse(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasPse;
}

extern "C" u32 CpuGetHasMsr(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasMsr;
}

extern "C" u32 CpuGetHasPae(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasPae;
}

extern "C" u32 CpuGetHasMce(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasMce;
}

extern "C" u32 CpuGetHasCmpxchg8b(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasCmpxchg8b;
}

extern "C" u32 CpuGetHasPge(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasPge;
}

extern "C" u32 CpuGetHasMca(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasMca;
}

extern "C" u32 CpuGetHasCmov(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasCmov;
}

extern "C" {
    u32 CpuUnsetFeature0 = 0;
}

extern "C" u32 CpuGetUnsetFeature0(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuUnsetFeature0;
}

extern "C" {
    u32 CpuUnsetFeature1 = 0;
}

extern "C" u32 CpuGetUnsetFeature1(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuUnsetFeature1;
}

extern "C" {
    u32 CpuUnsetFeature2 = 0;
}

extern "C" u32 CpuGetUnsetFeature2(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuUnsetFeature2;
}

extern "C" {
    u32 CpuUnsetFeature3 = 0;
    u8 dat_0297c170[0x20] = {0};
}

extern "C" u32 CpuGetUnsetFeature3(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuUnsetFeature3;
}

extern "C" u32 CpuGetHas3dnow(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHas3dnow;
}

extern "C" i32 CpuGetHasSse(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return PCClipUseSSE;
}

extern "C" u32 CpuGetHasSse2(void) {
    if (CpuInitialized == 0) {
        CpuDetectFeatures();
        CpuInitialized = 1;
    }
    return CpuHasSse2;
}
