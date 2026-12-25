#include "nu2api/numath/nufloat.h"
#include <float.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

f32 NuFsqrt(f32 f) {
    if (f < 0.0f) {
        return 0.0f;
    }
    return (f32)sqrt((f64)f);
}

extern "C" f32 NuFrsqrt(f32 value) {
    if (value <= 0.0f) {
        return 0.0f;
    }
    return 1.0f / (f32)sqrt((f64)value);
}

f32 NuFmax(f32 a, f32 b) {
    return a > b ? a : b;
}

f32 NuFmin(f32 a, f32 b) {
    return a < b ? a : b;
}

extern "C" void NuVecConvertToIntVU0(void) {
}
