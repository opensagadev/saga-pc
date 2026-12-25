#include <new>
#include "globals.h"
#include "legoapi/gizmos/transport/grapples.h"
#include "legoapi/legoapi_types.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" {
    i32 RopeCurveSubdivisions = 3;
}

extern "C" void DrawRopeCurved(NUVEC *start, NUVEC *points, i32 count, i32 unused_flags, NUMTL *unused_material) {
    NURND_VERTEX3D vertices[2];
    NUVEC previous;
    NUVEC middle;
    i32 index;
    NUVEC *current;
    NUVEC *next;
    if (count < 3) {
        return;
    }
    current = points;
    vertices[0].colour = 0xffffffffu;
    vertices[1].colour = 0xffffffffu;
    previous.x = ((f64)current->x - start->x) * 0.5 + start->x;
    previous.y = ((f64)current->y - start->y) * 0.5 + start->y;
    previous.z = ((f64)current->z - start->z) * 0.5 + start->z;
    vertices[0].position = *start;
    vertices[1].position = previous;
    NuRndrLine3d(vertices, ZipUpLineMaterial, NULL);
    f32 step = 1.0 / RopeCurveSubdivisions;
    for (index = 0; index < count - 1; ++index) {
        next = &points[index + 1];
        middle.x = ((f64)next->x - current->x) * 0.5 + current->x;
        middle.y = ((f64)next->y - current->y) * 0.5 + current->y;
        middle.z = ((f64)next->z - current->z) * 0.5 + current->z;
        vertices[0].position = previous;
        f32 phase = 1.0f - step;
        for (i32 sample = 0; sample < RopeCurveSubdivisions; ++sample, phase -= step) {
            f32 complement = 1.0f - phase;
            f32 phase_squared = phase * phase;
            f32 complement_squared = complement * complement;
            f64 mixed = 2.0f * phase * complement;
            vertices[1].position.x = ((f64)phase_squared * previous.x + current->x * mixed) + (f64)complement_squared * middle.x;
            vertices[1].position.y = ((f64)phase_squared * previous.y + current->y * mixed) + (f64)complement_squared * middle.y;
            vertices[1].position.z = ((f64)phase_squared * previous.z + current->z * mixed) + (f64)complement_squared * middle.z;
            NuRndrLine3d(vertices, ZipUpLineMaterial, NULL);
            vertices[0] = vertices[1];
        }
        previous = middle;
        current = next;
    }
    vertices[1].position = points[index];
    NuRndrLine3d(vertices, ZipUpLineMaterial, NULL);
}
