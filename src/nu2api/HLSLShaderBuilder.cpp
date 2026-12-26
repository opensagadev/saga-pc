#include "gamelib/util/CRC16.h"
#include "nu2api/nu3d/ShaderManager.h"
#include "nu2api/nu3d/ShaderObjectKey.h"
#include "nu2api/nucore/nuvuvec.h"

/* The HLSL back end of the shader builder: the definitions it adds to every shader. */
void HLSLShaderBuilder::Prepare(const NUSHADERMTLDESC *descriptor, ShaderCompilerDictionary *dictionary) {
    PC_SHADER_MATERIAL_FILTER filter(descriptor, NULL, 0, 0);
    Configure(&filter, dictionary);
}

void HLSLShaderBuilder::Configure(PC_SHADER_MATERIAL_FILTER *filter, ShaderCompilerDictionary *dictionary) {
    ShaderCompilerBase::Configure(filter, dictionary);
    dictionary->AddDefinition("BUILD_VERTEX_SHADER", NULL, 0);
    dictionary->AddDefinition("BUILD_PIXEL_SHADER", NULL, 0);
    dictionary->AddDefinition("HLSL_LANGUAGE", NULL, 0);
    dictionary->AddDefinition("COLOR_FACTOR", "2.0", 1);
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()
