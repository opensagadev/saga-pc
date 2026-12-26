#include "nu2api/PCInput.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nucamera_dlist.h"
#include "nu2api/nustencilshadows_PC.h"
#include "nu2api/nuwin32/d3dCalls.h"
#include "nu2api/nuwin32/d3dCore.h"
#include <vector>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()

extern "C" {
    POST_SHADER_PROGRAM *PostDepthResolveProgram = 0;
    POST_SHADER_PROGRAM *PostCombineProgram = 0;
    IDirect3DVertexShader9 *NuDisplayHandlerVertexShaderCache = NULL;
    IDirect3DPixelShader9 *NuDisplayHandlerPixelShaderCache = NULL;
}
