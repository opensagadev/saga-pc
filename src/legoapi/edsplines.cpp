#include <new>
#include "gameapi/edtools/edfile.h"
#include "legoapi/render/fx/edsplines.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuspline.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" void fun_005b1ea0(void) {
}

static void EdsplinesNuError(const char *format, ...) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static const char *EDSPLINE_FILECHECK = "EDSPLINE v. ";
static NUGSPLINE *splineStore = 0;
static i32 numSplinesLoaded = 0;

i32 LoadEditorSplines(char *path, VARIPTR *buffer, VARIPTR *end) {
    i32 count;
    i32 points;
    i32 string_bytes;
    i32 check_length;
    i32 i;
    i32 j;
    i32 name_length;
    char *names;
    char *name_end;
    NUVEC *point_cursor;
    NUVEC *point;
    VARIPTR cursor;
    i32 failed = 0;
    cursor.addr = (buffer->addr + 3) & ~3u;
    splineStore = (NUGSPLINE *)buffer->void_ptr;
    buffer->addr = cursor.addr;
    EdFileSetMedia(1);
    if (EdFileOpen(path, 0)) {
        check_length = NuStrLen(EDSPLINE_FILECHECK);
        for (i = 0; i < check_length; ++i) {
            if (EDSPLINE_FILECHECK[i] != EdFileReadChar()) {
                EdFileClose();
                splineStore = NULL;
                return 0;
            }
        }
        EdFileReadInt();
        count = EdFileReadInt();
        points = EdFileReadInt();
        cursor.addr = (cursor.addr + count * sizeof(NUGSPLINE) + 3) & ~3u;
        names = cursor.char_ptr;
        string_bytes = EdFileReadInt();
        cursor.char_ptr += string_bytes;
        name_end = cursor.char_ptr;
        cursor.addr = (cursor.addr + 3) & ~3u;
        point_cursor = (NUVEC *)cursor.void_ptr;
        cursor.addr += points * sizeof(NUVEC);
        if (cursor.addr > end->addr) {
            EdFileClose();
            splineStore = NULL;
            return 0;
        }
        for (i = 0; i < count; ++i) {
            EdFileReadChar();
            name_length = EdFileReadInt();
            splineStore[i].pt_size = sizeof(NUVEC);
            splineStore[i].name = names;
            splineStore[i].length = (i16)EdFileReadInt();
            splineStore[i].pts = point_cursor;
            for (j = 0; j < name_length; ++j) {
                splineStore[i].name[j] = EdFileReadChar();
            }
            names += name_length;
            if (names > name_end) {
                EdFileClose();
                failed = 1;
                splineStore = NULL;
                break;
            }
            for (j = 0; j < splineStore[i].length; ++j) {
                point = &splineStore[i].pts[j];
                point->x = EdFileReadFloat();
                point->y = EdFileReadFloat();
                point->z = EdFileReadFloat();
            }
            point_cursor += splineStore[i].length;
            if (point_cursor > cursor.void_ptr) {
                EdFileClose();
                splineStore = NULL;
                failed = 1;
                break;
            }
        }
        EdFileClose();
        buffer->void_ptr = cursor.void_ptr;
        numSplinesLoaded = count;
        return failed ? 0 : count;
    }
    splineStore = NULL;
    return 0;
}

NUGSPLINE *edSpline_SplineFind(NUGSCN *scene, char *name) {
    i32 index;
    if (splineStore != NULL) {
        for (index = 0; index < numSplinesLoaded; ++index) {
            if (NuStrICmp(splineStore[index].name, name) == 0) {
                return &splineStore[index];
            }
        }
    }
    return NuSplineFind(scene, name);
}

extern "C" void edSpline_SplineList(NUGSCN *scene) {
    i32 index;
    i32 count;
    NUGSPLINE *spline;
    if (splineStore != NULL) {
        spline = splineStore;
        count = numSplinesLoaded;
        for (index = 0; index < count; ++index, ++spline) {
            EdsplinesNuError("%d: %s\n", index, spline->name);
        }
    }
    if (scene != NULL) {
        spline = scene->splines;
        for (index = 0; index < scene->spline_count; ++index, ++spline) {
            EdsplinesNuError("%d: %s\n", index, spline->name);
        }
    }
}

extern "C" i32 edSpline_FindAllBeg(NUGSCN *scene, char *prefix, NUGSPLINE **results, i32 capacity) {
    i32 count = 0;
    i32 index;
    NUGSPLINE *spline;
    if (capacity <= 0) {
        return 0;
    }
    if (splineStore != NULL) {
        spline = splineStore;
        for (index = 0; index < numSplinesLoaded; ++index, ++spline) {
            if (NuStrNICmp(prefix, spline->name, -1) == 0) {
                results[count++] = spline;
                if (count >= capacity) {
                    return count;
                }
            }
        }
    }
    if (scene != NULL) {
        spline = scene->splines;
        for (index = 0; index < scene->spline_count; ++index, ++spline) {
            if (NuStrNICmp(prefix, spline->name, -1) == 0) {
                results[count++] = spline;
                if (count >= capacity) {
                    return count;
                }
            }
        }
    }
    return count;
}

extern "C" i32 edSpline_FindAllSub(NUGSCN *scene, char *name, NUGSPLINE **results, i32 capacity) {
    i32 count = 0;
    i32 index;
    NUGSPLINE *spline;
    if (capacity <= 0) {
        return 0;
    }
    if (splineStore != NULL) {
        spline = splineStore;
        for (index = 0; index < numSplinesLoaded; ++index, ++spline) {
            if (NuStrIStr(spline->name, name) != NULL) {
                results[count++] = spline;
                if (count >= capacity) {
                    return count;
                }
            }
        }
    }
    if (scene != NULL) {
        spline = scene->splines;
        for (index = 0; index < scene->spline_count; ++index, ++spline) {
            if (NuStrIStr(spline->name, name) != NULL) {
                results[count++] = spline;
                if (count >= capacity) {
                    return count;
                }
            }
        }
    }
    return count;
}
