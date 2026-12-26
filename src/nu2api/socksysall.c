#include "gameframework/saveload.h"
#include "nu2api/platform_files.h"
#include <stdio.h>
#include <string.h>
#include "legoapi/items/collect/bolts.h"
#include "nu2api/nufile_pc.h"
#include "nu2api/nuwin32/d3dApiCalls.h"
#include "nu2api/save_folder.h"
#include "gameapi/ai/aisys/aisys.h"
#include "gameapi/edtools/edfile.h"
#include "legoapi/ai/core/gameai.h"
#include "legoapi/gizmos/transport/ledges.h"
#include "legoapi/items/base/apiobject.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/props/system/socksys.h"
#include "legoapi/world/world.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/numath/numtx.h"
#include "legoapi/characters/motion/move.h"
#include "gameapi/gui/apimenu.h"
#include "legoapi/menus/screens/gamemenuall.h"
#include "legoapi/render/core/terrain.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nu3d/nuspline.h"
#include "nu2api/nufile/nufpar.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/nuquat.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nuobject.h"
#include "nu2api/wavreader.h"
#include "legoapi/ai/core/aisysall.h"
#include "editor/edpath_types.h"
#include "legogame/game.h"
#include "editor/edpath.h"
#include "nu2api/nufile/nufile.h"

// The context a sock block is parsed with: the system and the sock being configured.
typedef struct SOCKPAR_CONTEXT {
    u32 reserved[2];
    SOCKSYS *sock_sys;
    SOCK *sock;
} SOCKPAR_CONTEXT;

typedef struct SOCK_CAMERA_RESULT { // size 0x64
    SOCKPOSITION socket;            // 0x00
    NUVEC position;                 // 0x38
    NUVEC target;                   // 0x44
    f32 blend;                      // 0x50
    f32 position_seek;              // 0x54
    f32 angle_seek;                 // 0x58
    f32 shake;                      // 0x5c
    f32 separation;                 // 0x60
} SOCK_CAMERA_RESULT;

/* Complete 0x2028-byte native header written before optional API data and Game. */
typedef struct PC_SAVE_HEADER {   // size 0x2028
    u32 magic;                    // 0x0000
    u32 version;                  // 0x0004
    u32 size;                     // 0x0008
    u32 reserved_0c;              // 0x000c
    u32 reserved_10;              // 0x0010
    u32 api_data_size;            // 0x0014
    u8 metadata[16];              // 0x0018
    WCHAR title[1024];            // 0x0028
    WCHAR slot_caption[1024];     // 0x0828
    WCHAR reserved_caption[1024]; // 0x1028
    WCHAR date_time[1024];        // 0x1828
} PC_SAVE_HEADER;

extern u8 PcSaveHeaderMetadata[16];
extern i32 saveload_slotused[6];

static void SockCamATSTCAMRANGE(NUFPAR *parser, void *context);
static void SockCamATSTDIST(NUFPAR *parser, void *context);
static void SockCamATSTLIFT(NUFPAR *parser, void *context);
static void SockCamATSTTILT(NUFPAR *parser, void *context);
static void SockCamATSTTILTRATE(NUFPAR *parser, void *context);
static void SockCamCAMERARAYTILTDIST(NUFPAR *parser, void *context);
static void SockCamCAMERARAYTILTHEIGHT(NUFPAR *parser, void *context);
static void SockManCam_MAX_X(NUFPAR *parser, void *context);
static void SockManCam_MAX_Y(NUFPAR *parser, void *context);
static void SockParBlend(NUFPAR *parser, void *context);
static void SockParCam1Zoom(NUFPAR *parser, void *context);
static void SockParCamAngSeek(NUFPAR *parser, void *context);
static void SockParCamArenaOffset(NUFPAR *parser, void *context);
static void SockParCamBehind(NUFPAR *parser, void *context);
static void SockParCamBlendTime(NUFPAR *parser, void *context);
static void SockParCamDistRatio(NUFPAR *parser, void *context);
static void SockParCamDistToTarget(NUFPAR *parser, void *context);
static void SockParCamDistToTargetXZ(NUFPAR *parser, void *context);
static void SockParCamHeightAboveTerrain(NUFPAR *parser, void *context);
static void SockParCamLateralRatio(NUFPAR *parser, void *context);
static void SockParCamLockRatioY(NUFPAR *parser, void *context);
static void SockParCamLookRatio(NUFPAR *parser, void *context);
static void SockParCamOffset(NUFPAR *parser, void *context);
static void SockParCamPosSeek(NUFPAR *parser, void *context);
static void SockParCamPullBackYRef(NUFPAR *parser, void *context);
static void SockParCamRailOffset(NUFPAR *parser, void *context);
static void SockParCamScaleLateral(NUFPAR *parser, void *context);
static void SockParCamSegAhead(NUFPAR *parser, void *context);
static void SockParCamShake(NUFPAR *parser, void *context);
static void SockParCamVerticalRatio(NUFPAR *parser, void *context);
static void SockParCamXOffset(NUFPAR *parser, void *context);
static void SockParCamYOffset(NUFPAR *parser, void *context);
static void SockParCamZOffset(NUFPAR *parser, void *context);
static void SockParCircuit(NUFPAR *parser, void *context);
static void SockParCurSpeed(NUFPAR *parser, void *context);
static void SockParIgnore(NUFPAR *parser, void *context);
static void SockParMidForceDown(NUFPAR *parser, void *context);
static void SockParMidForceYScale(NUFPAR *parser, void *context);
static void SockParMidRangeInner(NUFPAR *parser, void *context);
static void SockParMidRangeOuter(NUFPAR *parser, void *context);
static void SockParMidforce(NUFPAR *parser, void *context);
static void SockParMidforceYscale(NUFPAR *parser, void *context);
static void SockParMisc1(NUFPAR *parser, void *context);
static void SockParMisc2(NUFPAR *parser, void *context);
static void SockParMoveAngle(NUFPAR *parser, void *context);
static void SockParName(NUFPAR *parser, void *context);
static void SockParObj(NUFPAR *parser, void *context);
static void SockParOffsetBlendRatio(NUFPAR *parser, void *context);
static void SockParOffsetBlendXRatio(NUFPAR *parser, void *context);
static void SockParOffsetBlendYRatio(NUFPAR *parser, void *context);
static void SockParOffsetBlendZRatio(NUFPAR *parser, void *context);
static void SockParPullbackRatio(NUFPAR *parser, void *context);
static void SockParPullbackRatioXZ(NUFPAR *parser, void *context);
static void SockParTurnOff(NUFPAR *parser, void *context);
static void SockParYLimits(NUFPAR *parser, void *context);
static void SockTerrainCamInActive(NUFPAR *parser, void *context);

/* Both are empty on PC: their print is compiled out. */
void SockSysMissingSockEndDiagnostic(char *file_name, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

void SockSysMissingCameraDiagnostic(char *name, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

/* The SDK's inline NuFabs (nufloat.h): a masked copy of the float bits. */
static f32 SockFabs(f32 f) {
    f32 rv;

    *(i32 *)&rv = *(i32 *)&f & 0x7fffffff;
    return rv;
}

// The SDK's NuFdiv: 0 when either operand is 0.
static f32 SockFdiv(f32 a, f32 b) {
    if (a == 0.0f || b == 0.0f) {
        return 0.0f;
    }
    return a / b;
}

/* The signed difference of two 16-bit angles, in -0x8000..0x8000. */
static i32 SockAngleDifference(u16 from, u16 to) {
    i32 difference = to - from;
    if (difference > 0x8000) {
        difference -= 0x10000;
    } else if (difference < -0x8000) {
        difference += 0x10000;
    }
    return difference;
}

static void AdjustMinMaxBox(NUVEC *pnt, NUVEC *min, NUVEC *max) {
    if (pnt->x < min->x) {
        min->x = pnt->x;
    }
    if (pnt->x > max->x) {
        max->x = pnt->x;
    }
    if (pnt->y < min->y) {
        min->y = pnt->y;
    }
    if (pnt->y > max->y) {
        max->y = pnt->y;
    }
    if (pnt->z < min->z) {
        min->z = pnt->z;
    }
    if (pnt->z > max->z) {
        max->z = pnt->z;
    }
}

f32 SockSplineLength(NUGSPLINE *spline, i32 closed) {
    i32 segment_count;
    i32 segment;
    i32 next;
    f32 length;
    NUVEC *previous;
    NUVEC *point;
    NUVEC difference;

    if (spline == NULL || spline->length < 2) {
        return 0.0f;
    }
    if (closed != 0) {
        segment_count = spline->length;
    } else {
        segment_count = spline->length - 1;
    }
    length = 0.0f;
    previous = spline->pts;
    for (segment = 0; segment < segment_count; ++segment) {
        if (segment == spline->length - 1) {
            next = 0;
        } else {
            next = segment + 1;
        }
        point = &spline->pts[next];
        NuVecSub(&difference, point, previous);
        length += NuVecMag(&difference);
        previous = point;
    }
    return length;
}

static i32 SockOnOrOutsidePlane(NUVEC *point, NUVEC *plane_point, NUVEC *normal) {
    return normal->x * (point->x - plane_point->x) + normal->y * (point->y - plane_point->y) + normal->z * (point->z - plane_point->z) >=
           0.0f;
}

static i32 InsideLineXZ(f32 x, f32 z, f32 x0, f32 z0, f32 x1, f32 z1) {
    return (x - x0) * (z1 - z0) + (x0 - x1) * (z - z0) >= 0.0f;
}

static f32 DistanceToPlane(NUVEC *point, NUVEC *plane_point, NUVEC *normal) {
    return normal->x * (point->x - plane_point->x) + normal->y * (point->y - plane_point->y) + normal->z * (point->z - plane_point->z);
}

f32 RatioBetweenPlanes(NUVEC *point, NUVEC *point_a, NUVEC *normal_a, NUVEC *point_b, NUVEC *normal_b) {
    f32 distance_a;
    f32 distance_b;

    distance_a = DistanceToPlane(point, point_a, normal_a);
    distance_b = DistanceToPlane(point, point_b, normal_b);
    return distance_a / (distance_a + distance_b);
}

f32 SockDistanceToLineXZ(NUVEC *point, NUVEC *line_a, NUVEC *line_b) {
    u16 angle;

    union {
        f32 value;
        u32 bits;
    } result, absolute;

    angle = (u16)-NuAtan2D(line_b->x - line_a->x, line_b->z - line_a->z);
    result.value =
        NuTrigTable[((angle + 0x4000) >> 1) & 0x7fff] * (point->x - line_a->x) + NuTrigTable[angle >> 1] * (point->z - line_a->z);
    absolute.bits = result.bits & 0x7fffffffu;
    return absolute.value;
}

f32 SockRatioBetweenEdgesXZ(NUVEC *point, NUVEC *edge_a0, NUVEC *edge_a1, NUVEC *edge_b0, NUVEC *edge_b1) {
    f32 distance_a;
    f32 distance_b;

    distance_a = SockDistanceToLineXZ(point, edge_a0, edge_a1);
    distance_b = SockDistanceToLineXZ(point, edge_b0, edge_b1);
    return distance_a / (distance_a + distance_b);
}

static const char *tSockCAM = "sock_cam_";
static const char *tSockA = "sock_a_";
static const char *tSockB = "sock_b_";
static const char *tSockC = "sock_c_";
static const char *tSockD = "sock_d_";
static const char *tSockMID = "sock_mid_";
static const char *tSockLEFT = "sock_left_";
static const char *tSockRIGHT = "sock_right_";
static const char *tSockLOOK = "sock_look_";
static const char *tSockLATERAL = "sock_lateral_";
static const char *tSockTRACKIN = "sock_trackin_";
static const char *tSockLIMIT = "sock_limit_";

void SockSysFindInScene(SOCKSYS *sock_sys, NUGSCN *gscn) {
    i32 i;
    i32 j;
    SOCK *sock;
    i32 len;
    float extent_z;

    char name[256];

    if ((gscn != NULL) && (sock_sys != NULL)) {
        sock = sock_sys->socks;
        for (i = 0; i < 0x40; i++, sock++) {
            if (sock->cam != NULL) {
                continue;
            }
            sock->look_scale = 1.0f;
            sock->look_width = 1.0f;
            sock->look_height = 1.0f;
            sock->look_ratio_xz = 1.0f;
            sock->look_ratio_y = 1.0f;
            sock->camera_position_seek = 5.0f;
            sock->camera_angle_seek = 5.0f;
            sprintf(sock->name, "%.2i", i);
            sock->overlap_blend_ratio = 0.5f;
            sprintf(name, "%s%.2i", tSockCAM, i);
            sock->cam = NuSplineFind(gscn, name);
            if (sock->cam == NULL) {
                SockSysMissingCameraDiagnostic(name);
                continue;
            }
            len = sock->cam->length;
            if (len >= 2) {
                sock->length = len - 1;
                sprintf(name, "%s%.2i", tSockA, i);
                sock->a = NuSplineFind(gscn, name);
                if (sock->a == NULL) {
                    continue;
                }
                if (sock->a->length != len) {
                    continue;
                }
                sprintf(name, "%s%.2i", tSockB, i);
                sock->b = NuSplineFind(gscn, name);
                if (sock->b == NULL) {
                    continue;
                }
                if (sock->b->length != len) {
                    continue;
                }
                sprintf(name, "%s%.2i", tSockC, i);
                sock->c = NuSplineFind(gscn, name);
                if (sock->c == NULL) {
                    sock->flags |= SOCK_FLAG_NO_CD;
                } else if (sock->c->length != len) {
                    sock->flags |= SOCK_FLAG_NO_CD;
                }
                if ((sock->flags & SOCK_FLAG_NO_CD) == 0) {
                    sprintf(name, "%s%.2i", tSockD, i);
                    sock->d = NuSplineFind(gscn, name);
                    if (sock->d == NULL) {
                        sock->flags |= SOCK_FLAG_NO_CD;
                    } else if (sock->d->length != len) {
                        sock->flags |= SOCK_FLAG_NO_CD;
                    }
                }
                sprintf(name, "%s%.2i", tSockMID, i);
                sock->mid = NuSplineFind(gscn, name);
                if ((sock->mid != NULL) && (sock->mid->length != len)) {
                    sock->mid = NULL;
                }
                sprintf(name, "%s%.2i", tSockLEFT, i);
                sock->left = NuSplineFind(gscn, name);
                if ((sock->left != NULL) && (sock->left->length != len)) {
                    sock->left = NULL;
                }
                sprintf(name, "%s%.2i", tSockRIGHT, i);
                sock->right = NuSplineFind(gscn, name);
                if ((sock->right != NULL) && (sock->right->length != len)) {
                    sock->right = NULL;
                }
                sprintf(name, "%s%.2i", tSockLOOK, i);
                sock->look = NuSplineFind(gscn, name);
                if ((sock->look != NULL) && (sock->look->length != len)) {
                    sock->look = NULL;
                }
                sprintf(name, "%s%.2i", tSockLATERAL, i);
                sock->lateral = NuSplineFind(gscn, name);
                if ((sock->lateral != NULL) && (sock->lateral->length != len)) {
                    sock->lateral = NULL;
                }
                sprintf(name, "%s%.2i", tSockTRACKIN, i);
                sock->trackin = NuSplineFind(gscn, name);
                if ((sock->trackin != NULL) && (sock->trackin->length != len)) {
                    sock->trackin = NULL;
                }
                sprintf(name, "%s%.2i", tSockLIMIT, i);
                sock->limit = NuSplineFind(gscn, name);
                sock->max = sock->a->pts[0];
                sock->min = sock->max;
                for (j = 0; j < len; j++) {
                    AdjustMinMaxBox(&sock->a->pts[j], &sock->min, &sock->max);
                    AdjustMinMaxBox(&sock->b->pts[j], &sock->min, &sock->max);
                    if ((sock->flags & SOCK_FLAG_NO_CD) == 0) {
                        AdjustMinMaxBox(&sock->c->pts[j], &sock->min, &sock->max);
                        AdjustMinMaxBox(&sock->d->pts[j], &sock->min, &sock->max);
                    }
                }
                sock->center.x = (sock->min.x + sock->max.x) * 0.5f;
                sock->center.y = (sock->min.y + sock->max.y) * 0.5f;
                sock->center.z = (sock->min.z + sock->max.z) * 0.5f;
                sock->extent = sock->max.x - sock->center.x;
                extent_z = sock->max.z - sock->center.z;
                if (extent_z < sock->extent) {
                    sock->extent = extent_z;
                }
                sock->valid = 1;
                sock_sys->count++;
            }
        }
    }
}

SOCKSYS *SockSysInit(VARIPTR *buf, VARIPTR buf_end, NUGSCN *gscn) {
    SOCKSYS *sys;

    buf->addr = (buf->addr + 3) & ~3u;
    if (buf->addr + sizeof(SOCKSYS) + 64 * sizeof(SOCK) >= buf_end.addr) {
        return NULL;
    }

    sys = buf->void_ptr;
    buf->void_ptr = (char *)buf->void_ptr + sizeof(SOCKSYS);
    sys->socks = buf->void_ptr;
    buf->void_ptr = (char *)buf->void_ptr + 64 * sizeof(SOCK);
    sys->count = 0;
    memset(sys->socks, 0, 64 * sizeof(SOCK));
    SockSysFindInScene(sys, gscn);
    return sys;
}

static void SockEdgeAnglesXY(NUVEC *from, NUVEC *to, u16 *x, u16 *y) {
    f32 dx;
    f32 dz;

    dx = to->x - from->x;
    dz = to->z - from->z;
    *x = (u16)-NuAtan2D(to->y - from->y, NuFsqrt(dx * dx + dz * dz));
    *y = (u16)NuAtan2D(dx, dz);
}

SOCKROT *SockRailAngles(SOCK *sock, NUGSPLINE *spline, SOCKROT *rotations) {
    i32 point;
    i32 length;
    for (point = 0; point < (length = sock->cam->length); ++point, ++rotations) {
        i32 previous;
        i32 next;
        NUVEC previous_pos;
        NUVEC position;
        NUVEC next_pos;
        f32 midpoint_scale;
        u16 x[2];
        u16 y[2];
        i32 edge_count;

        previous = point - 1;
        if (previous < 0) {
            previous = length - 1;
        }
        next = point + 1;
        if (next >= length) {
            next = 0;
        }
        if (spline != NULL) {
            previous_pos = spline->pts[previous];
            position = spline->pts[point];
            next_pos = spline->pts[next];
        } else {
            NuVecAdd(&previous_pos, &sock->a->pts[previous], &sock->b->pts[previous]);
            if ((sock->flags & 1) == 0) {
                NuVecAdd(&previous_pos, &previous_pos, &sock->c->pts[previous]);
                NuVecAdd(&previous_pos, &previous_pos, &sock->d->pts[previous]);
                midpoint_scale = 0.25f;
            } else {
                midpoint_scale = 0.5f;
            }
            NuVecScale(&previous_pos, &previous_pos, midpoint_scale);
            NuVecAdd(&position, &sock->a->pts[point], &sock->b->pts[point]);
            if ((sock->flags & 1) == 0) {
                NuVecAdd(&position, &position, &sock->c->pts[point]);
                NuVecAdd(&position, &position, &sock->d->pts[point]);
                midpoint_scale = 0.25f;
            } else {
                midpoint_scale = 0.5f;
            }
            NuVecScale(&position, &position, midpoint_scale);
            NuVecAdd(&next_pos, &sock->a->pts[next], &sock->b->pts[next]);
            if ((sock->flags & 1) == 0) {
                NuVecAdd(&next_pos, &next_pos, &sock->c->pts[next]);
                NuVecAdd(&next_pos, &next_pos, &sock->d->pts[next]);
                midpoint_scale = 0.25f;
            } else {
                midpoint_scale = 0.5f;
            }
            NuVecScale(&next_pos, &next_pos, midpoint_scale);
        }
        x[0] = x[1] = 0;
        y[0] = y[1] = 0;
        edge_count = 2;
        if (point == 0) {
            if (sock->looping == 0) {
                SockEdgeAnglesXY(&position, &next_pos, &x[0], &y[0]);
                edge_count = 1;
            }
        } else if (point == sock->cam->length - 1 && sock->looping == 0) {
            SockEdgeAnglesXY(&previous_pos, &position, &x[0], &y[0]);
            edge_count = 1;
        }
        if (edge_count == 2) {
            SockEdgeAnglesXY(&previous_pos, &position, &x[0], &y[0]);
            SockEdgeAnglesXY(&position, &next_pos, &x[1], &y[1]);
        }
        rotations->x = x[0];
        rotations->y = y[0];
        if (edge_count > 1) {
            rotations->x += SockAngleDifference(x[0], x[1]) / 2;
            rotations->y += SockAngleDifference(y[0], y[1]) / 2;
        }
    }
    return rotations;
}

void SockDataError(void) {
}

void SockSysPointAlongSpline(NUVEC *result, NUGSPLINE *spline, i32 segment, i32 next_segment, f32 ratio) {
    NUVEC *from;
    NUVEC *to;

    from = &spline->pts[segment];
    to = &spline->pts[next_segment];
    result->x = from->x + (to->x - from->x) * ratio;
    result->y = from->y + (to->y - from->y) * ratio;
    result->z = from->z + (to->z - from->z) * ratio;
}

i32 SockSysTrackInSplineInfo(SOCKSYS *system, SOCKPOSITION *position, NUVEC *point, f32 *distance) {
    if (position != NULL && position->sock_index != -1 && system != NULL && system->socks[position->sock_index].valid != 0 &&
        system->socks[position->sock_index].trackin != NULL) {
        NUVEC temporary;

        if (point == NULL) {
            point = &temporary;
        }
        SockSysPointAlongSpline(point, system->socks[position->sock_index].trackin, position->segment, position->next_segment,
                                position->ratio);
        if (distance != NULL) {
            *distance = NuVecDist(point, &position->midpoint, NULL);
        }
        return 1;
    }
    return 0;
}

static NUVEC temp_sockcampos = {0};

static void FillSockPosition(SOCKSYS *sock_sys, SOCKPOSITION *position) {
    SOCK *sock;
    i32 segment;
    i32 next;
    i32 delta;

    if (sock_sys == NULL) {
        return;
    }
    sock = &sock_sys->socks[position->sock_index];
    segment = position->segment;
    next = position->next_segment;
    SockSysPointAlongSpline(&temp_sockcampos, sock->cam, segment, next, position->ratio);

    delta = SockAngleDifference(sock->cam_rotations[segment].x, sock->cam_rotations[next].x);
    position->camera_rotation.x = (u16)((f32)delta * position->ratio + sock->cam_rotations[segment].x);
    delta = SockAngleDifference(sock->cam_rotations[segment].y, sock->cam_rotations[next].y);
    position->camera_rotation.y = (u16)((f32)delta * position->ratio + sock->cam_rotations[segment].y);

    delta = SockAngleDifference(sock->mid_rotations[segment].x, sock->mid_rotations[next].x);
    position->midpoint_rotation.x = (u16)((f32)delta * position->ratio + sock->mid_rotations[segment].x);
    delta = SockAngleDifference(sock->mid_rotations[segment].y, sock->mid_rotations[next].y);
    position->midpoint_rotation.y = (u16)((f32)delta * position->ratio + sock->mid_rotations[segment].y);

    position->distance = (f32)position->segment + position->ratio;
    position->normalized_distance = position->distance / (f32)(sock->looped != 0 ? sock->length + 1 : sock->length);
}

static NUVEC temp_sockmidpos = {0};

static void SockSysPointAlongMID(SOCK *sock, SOCKPOSITION *position, NUVEC *result) {
    NUVEC *from;
    NUVEC *to;

    if (sock->mid != NULL) {
        from = &sock->mid->pts[position->segment];
        to = &sock->mid->pts[position->next_segment];
    } else {
        from = &sock->segments[position->segment].midpoint;
        to = &sock->segments[position->segment].next_midpoint;
    }
    if (result == NULL) {
        result = &temp_sockmidpos;
    }
    result->x = from->x + (to->x - from->x) * position->ratio;
    result->y = from->y + (to->y - from->y) * position->ratio;
    result->z = from->z + (to->z - from->z) * position->ratio;
}

u32 TempSLoc[2] = {0};

static f32 BestSockPosition(SOCKSYS *sock_sys, NUVEC *point, SOCKPOSITION *result, i32 sock_index, i32 prior_segment) {
    NUVEC *a0 = NULL;
    NUVEC *b0 = NULL;
    NUVEC *c0 = NULL;
    NUVEC *d0 = NULL;
    NUVEC *a1 = NULL;
    NUVEC *b1 = NULL;
    NUVEC *c1 = NULL;
    NUVEC *d1 = NULL;
    i32 segment = 0;
    i32 next = 0;
    i32 initial_segment = 0;
    i32 ascending_segment = 0;
    i32 descending_segment = 0;
    i32 direction = 0;
    i32 exhausted_directions = 0;
    i32 segment_count = 0;
    SOCK *sock = NULL;
    f32 distance_squared = 0.0f;
    SOCKSEGMENT *segment_data = NULL;
    i32 inside;
    sock = &sock_sys->socks[sock_index];
    result->sock_index = -1;
    if (sock->valid == 0) {
        return 0.0f;
    }

    if ((sock->flags & SOCK_FLAG_NO_CD) == 0) {
        if (point->x < sock->min.x || point->x > sock->max.x || point->y < sock->min.y || point->y > sock->max.y ||
            point->z < sock->min.z || point->z > sock->max.z) {
            return 0.0f;
        }
    } else {
        if (point->x < sock->min.x || point->x > sock->max.x || point->z < sock->min.z || point->z > sock->max.z) {
            return 0.0f;
        }
    }

    if (sock->looping != 0) {
        segment_count = sock->length + 1;
    } else {
        segment_count = sock->length;
    }
    if (prior_segment == -1) {
        initial_segment = segment_count / 2;
    } else {
        initial_segment = prior_segment;
    }
    ascending_segment = initial_segment + 1;
    descending_segment = initial_segment - 1;
    direction = 0;
    exhausted_directions = 0;

    for (;;) {
        if (direction == 0) {
            segment = initial_segment;
        } else if (direction == 1) {
            segment = ascending_segment;
            ++ascending_segment;
        } else {
            segment = descending_segment;
            --descending_segment;
        }

        if (segment >= 0 && segment < segment_count) {
            next = segment + 1;
            if (next == segment_count && sock->looping != 0) {
                next = 0;
            }
            a0 = &sock->a->pts[segment];
            b0 = &sock->b->pts[segment];
            a1 = &sock->a->pts[next];
            b1 = &sock->b->pts[next];
            segment_data = &sock->segments[segment];
            inside = 0;
            if ((sock->flags & SOCK_FLAG_NO_CD) == 0) {
                c0 = &sock->c->pts[segment];
                d0 = &sock->d->pts[segment];
                c1 = &sock->c->pts[next];
                d1 = &sock->d->pts[next];
                if (point->x >= segment_data->min.x && point->x <= segment_data->max.x && point->y >= segment_data->min.y &&
                    point->y <= segment_data->max.y && point->z >= segment_data->min.z && point->z <= segment_data->max.z) {
                    if (SockOnOrOutsidePlane(point, a0, &segment_data->planes[0]) &&
                        SockOnOrOutsidePlane(point, a1, &segment_data->planes[1]) &&
                        SockOnOrOutsidePlane(point, b1, &segment_data->planes[2]) &&
                        SockOnOrOutsidePlane(point, c1, &segment_data->planes[3]) &&
                        SockOnOrOutsidePlane(point, d1, &segment_data->planes[4]) &&
                        SockOnOrOutsidePlane(point, b1, &segment_data->planes[5])) {
                        inside = 1;
                    }
                }
            } else if (point->x >= segment_data->min.x && point->x <= segment_data->max.x && point->z >= segment_data->min.z &&
                       point->z <= segment_data->max.z) {
                if (InsideLineXZ(point->x, point->z, b0->x, b0->z, a0->x, a0->z) &&
                    InsideLineXZ(point->x, point->z, a0->x, a0->z, a1->x, a1->z) &&
                    InsideLineXZ(point->x, point->z, a1->x, a1->z, b1->x, b1->z) &&
                    InsideLineXZ(point->x, point->z, b1->x, b1->z, b0->x, b0->z)) {
                    inside = 1;
                }
            }
            if (inside != 0) {
                result->sock_index = (i8)sock_index;
                result->segment = (i16)segment;
                if ((sock->flags & SOCK_FLAG_NO_CD) == 0) {
                    result->ratio = RatioBetweenPlanes(point, a0, &segment_data->planes[0], c1, &segment_data->planes[5]);
                } else {
                    result->ratio = SockRatioBetweenEdgesXZ(point, b0, a0, b1, a1);
                }
                result->next_segment = (i16)next;
                SockSysPointAlongMID(sock, result, &temp_sockmidpos);
                distance_squared = NuVecDistSqr(point, &temp_sockmidpos, NULL);
                FillSockPosition(sock_sys, result);
                memcpy(TempSLoc, result, sizeof(TempSLoc));
                return distance_squared;
            }
        } else {
            exhausted_directions |= direction;
        }
        if (exhausted_directions == 3) {
            return 1000000.0f;
        }
        if (direction == 1) {
            direction = 2;
        } else {
            direction = 1;
        }
    }
}

void MoveSockPosition(SOCKSYS *system, SOCKPOSITION *source, f32 distance, SOCKPOSITION *result) {
    i32 direction;
    i32 length;
    NUVEC *from;
    NUVEC *to;
    SOCK *sock;
    NUVEC *point;

    *result = *source;
    if (system == NULL || result->sock_index == -1 || distance == 0.0f) {
        return;
    }

    if (distance > 0.0f) {
        direction = 1;
    } else {
        direction = 2;
        distance = -distance;
    }

    sock = &system->socks[result->sock_index];
    point = &result->midpoint;
    if (sock->looped != 0) {
        length = sock->length + 1;
    } else {
        length = sock->length;
    }
    for (;;) {
        NUVEC *target;
        f32 remaining;

        result->next_segment = (i16)(result->segment + 1);
        if (result->next_segment == length && sock->looped != 0) {
            result->next_segment = 0;
        }
        if (sock->mid != NULL) {
            from = &sock->mid->pts[result->segment];
            to = &sock->mid->pts[result->next_segment];
        } else {
            from = &sock->segments[result->segment].midpoint;
            to = &sock->segments[result->segment].next_midpoint;
        }
        target = direction == 1 ? to : from;
        remaining = NuVecDist(point, target, NULL);
        if (distance > remaining) {
            *point = *target;
            result->ratio = 0.0f;
            distance -= remaining;
            if (direction == 1) {
                if (sock->looped != 0) {
                    ++result->segment;
                    if (result->segment == length) {
                        result->segment = 0;
                    }
                } else {
                    if (result->segment >= length) {
                        break;
                    }
                    ++result->segment;
                }
            } else {
                if (sock->looped != 0) {
                    --result->segment;
                    if (result->segment == -1) {
                        result->segment = sock->length;
                    }
                } else {
                    if (result->segment <= 0) {
                        break;
                    }
                    --result->segment;
                }
            }
            continue;
        }
        if (remaining > 0.0f && distance > 0.0f) {
            f32 ratio;

            ratio = distance / remaining;
            point->x += (target->x - point->x) * ratio;
            point->y += (target->y - point->y) * ratio;
            point->z += (target->z - point->z) * ratio;
            if (sock->mid != NULL) {
                from = &sock->mid->pts[result->segment];
                to = &sock->mid->pts[result->next_segment];
            } else {
                from = &sock->segments[result->segment].midpoint;
                to = &sock->segments[result->segment].next_midpoint;
            }
            result->ratio = NuVecDist(from, point, NULL) / NuVecDist(from, to, NULL);
        } else {
            result->ratio = 0.0f;
        }
        break;
    }
    FillSockPosition(system, result);
    result->camera_position = temp_sockcampos;
}

SOCKPOSITION TempSPosList[4] = {0};
i32 dat_02983a00[14] = {0};
i32 TempSPosCount = 0;
i32 dat_02983908[2] = {0};
NUVEC temp_pos = {0};

void ComplexSockAngles(SOCKROT *angles) {
    SOCKPOSITION *positions;
    i32 count;

    positions = TempSPosList;
    count = TempSPosCount;
    if (count > 0) {
        angles->x = positions[0].midpoint_rotation.x;
        angles->y = positions[0].midpoint_rotation.y;
        if (count > 1) {
            NUVEC midpoint;

            midpoint = positions[0].midpoint;
            {
                i32 i;

                for (i = 1; i < count; ++i) {
                    NUVEC from;
                    NUVEC to;
                    NUVEC direction;
                    NUVEC offset;
                    f32 distance;
                    f32 ratio;
                    f32 projection;

                    from = midpoint;
                    to = positions[i].midpoint;

                    NuVecSub(&direction, &to, &from);
                    distance = NuFsqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
                    ratio = SockFdiv(1.0f, distance);
                    direction.x *= ratio;
                    direction.y *= ratio;
                    direction.z *= ratio;
                    NuVecSub(&offset, &temp_pos, &from);
                    projection = offset.x * direction.x + offset.y * direction.y + offset.z * direction.z;
                    if (projection > 0.0f) {
                        if (projection >= 1.0f) {
                            angles->x = positions[i].midpoint_rotation.x;
                            angles->y = positions[i].midpoint_rotation.y;
                            midpoint = to;
                        } else {
                            ratio = projection / distance;
                            {
                                i32 difference = positions[i].midpoint_rotation.x - angles->x;
                                if (difference > 0x8000) {
                                    difference -= 0x10000;
                                } else if (difference < -0x8000) {
                                    difference += 0x10000;
                                }
                                angles->x += (u16)((f32)difference * ratio);
                            }
                            {
                                i32 difference = positions[i].midpoint_rotation.y - angles->y;
                                if (difference > 0x8000) {
                                    difference -= 0x10000;
                                } else if (difference < -0x8000) {
                                    difference += 0x10000;
                                }
                                angles->y += (u16)((f32)difference * ratio);
                            }
                            midpoint.x += (to.x - midpoint.x) * ratio;
                            midpoint.y += (to.y - midpoint.y) * ratio;
                            midpoint.z += (to.z - midpoint.z) * ratio;
                        }
                    }
                }
            }
        }
    }
}

void SetSockPostion(SOCKSYS *system, SOCKPOSITION *position, i32 index, i32 segment, f32 fraction) {
    SOCK *sock;
    i32 length;

    position->sock_index = -1;
    if (system == NULL) {
        return;
    }
    if (index < 0 || index > 63) {
        return;
    }
    sock = &system->socks[index];
    if (sock->looped != 0) {
        length = sock->length + 1;
        if (segment > length) {
            segment = 0;
        }
    } else {
        length = sock->length;
        if (segment > length) {
            segment = length;
        }
    }
    if (segment < 0) {
        segment = 0;
    }
    if (fraction < 0.0f) {
        fraction = 0.0f;
    } else if (fraction > 1.0f) {
        fraction = 1.0f;
    }
    position->sock_index = (i8)index;
    position->segment = (i16)segment;
    position->ratio = fraction;
    position->next_segment = (i16)(segment + 1);
    if (position->next_segment == length && sock->looped != 0) {
        position->next_segment = 0;
    }
    position->candidate_count = 1;
    position->flags = 0;
    position->candidate_mask = 1u << index;
    FillSockPosition(system, position);
    position->camera_position = temp_sockcampos;
    SockSysPointAlongMID(sock, position, &position->midpoint);
}

void SetSockBit(SOCK *sock, i32 index) {
    sock->overlap_exclusion_mask[index / 32] |= 1 << (index & 31);
}

i32 SockBitSet(SOCK *sock, i32 index) {
    if (sock->overlap_exclusion_mask[index / 32] & (1 << (index & 31))) {
        return 1;
    }
    return 0;
}

f32 MidDistanceFromSockStart(SOCKSYS *system, SOCKPOSITION *position) {
    if (system != NULL && position->sock_index != -1) {
        SOCKSEGMENT *segment;

        segment = &system->socks[position->sock_index].segments[position->segment];
        return segment->distance_from_start + segment->length * position->ratio;
    }
    return 0.0f;
}

SOCK *FindSock(SOCKSYS *sys, char *name) {
    if (sys != NULL) {
        SOCK *sock = sys->socks;
        i32 index;
        for (index = 0; index < 64; ++index, ++sock) {
            if (sock->valid && NuStrICmp(name, sock->name) == 0) {
                return sock;
            }
        }
    }
    return NULL;
}

i32 SockSegmentsAhead(SOCK *sock, i32 segment, i32 *from_segment, i32 *to_segment) {
    i32 advanced = 0;
    i32 segments_ahead;
    if (sock->look_ahead_segments > 0) {
        *from_segment = segment;
        segments_ahead = sock->look_ahead_segments;
        if (sock->looping != 0) {
            for (; segments_ahead > 0; --segments_ahead) {
                ++*from_segment;
                if (*from_segment == sock->length + 1) {
                    *from_segment = 0;
                }
            }
            *to_segment = *from_segment + 1;
            if (*to_segment == sock->length + 1) {
                *to_segment = 0;
            }
            advanced = 1;
        } else {
            while (segments_ahead > 0 && *from_segment < sock->length - 1) {
                ++*from_segment;
                --segments_ahead;
                *to_segment = *from_segment + 1;
                advanced = 1;
            }
        }
    }
    return advanced;
}

f32 EnforceSockYLimits(f32 y, SOCKPOSITION *position, SOCKSYS *sock_sys) {
    if (sock_sys != NULL) {
        if (y < position->camera_position.y) {
            y = position->camera_position.y;
        } else if (sock_sys->socks[position->sock_index].mid != NULL && position->midpoint.y < y) {
            y = position->midpoint.y;
        }
    }
    return y;
}

SOCK *sockpar_sock = 0;

static void SockParCircuit(NUFPAR *parser, void *context) {
    sockpar_sock->looping = 1;
}

static void SockParCurSpeed(NUFPAR *parser, void *context) {
    sockpar_sock->current_speed = NuFParGetFloat(parser);
}

static void SockParMidRangeInner(NUFPAR *parser, void *context) {
    sockpar_sock->mid_force_inner_radius = NuFParGetFloat(parser);
}

static void SockParMidRangeOuter(NUFPAR *parser, void *context) {
    f32 radius = NuFParGetFloat(parser);
    if (radius >= 0.0f && radius > sockpar_sock->mid_force_inner_radius) {
        sockpar_sock->mid_force_outer_radius = radius;
    } else {
        sockpar_sock->mid_force_outer_radius = sockpar_sock->mid_force_inner_radius;
    }
}

static void SockParMidforceYscale(NUFPAR *parser, void *context) {
    sockpar_sock->look_scale = NuFParGetFloat(parser);
}

static void SockParMidforce(NUFPAR *parser, void *context) {
    if (NuFParGetWord(parser) == 0) {
        return;
    }
    if (NuStrICmp(parser->word_buffer_ptr, (char *)("y")) == 0) {
        sockpar_sock->flags |= SOCK_FLAG_MID_FORCE_Y;
    } else if (NuStrICmp(parser->word_buffer_ptr, (char *)("xz")) == 0) {
        sockpar_sock->flags |= SOCK_FLAG_MID_FORCE_XZ;
    } else if (NuStrICmp(parser->word_buffer_ptr, (char *)("xyz")) == 0) {
        sockpar_sock->flags |= SOCK_FLAG_MID_FORCE_XZ;
        sockpar_sock->flags ^= SOCK_FLAG_MID_FORCE_XZ;
    }
}

static void SockParMidForceDown(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_MID_FORCE_DOWN;
}

static void SockParMidForceYScale(NUFPAR *parser, void *context) {
    sockpar_sock->look_scale = NuFParGetFloat(parser);
}

static void SockParCamScaleLateral(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_SCALE_LATERAL_OFFSET;
}

static void SockParCamLookRatio(NUFPAR *parser, void *context) {
    f32 ratio = NuFParGetFloat(parser);
    if (ratio < 0.0f) {
        ratio = 0.0f;
    }
    sockpar_sock->look_width = ratio;
    sockpar_sock->look_height = ratio;
    sockpar_sock->look_ratio_xz = ratio;
    sockpar_sock->look_ratio_y = ratio;
}

static void SockParCamLockRatioY(NUFPAR *parser, void *context) {
    f32 ratio = NuFParGetFloat(parser);
    if (ratio < 0.0f) {
        ratio = 0.0f;
    }
    sockpar_sock->look_height = ratio;
    sockpar_sock->look_ratio_y = ratio;
}

static void SockParCamPosSeek(NUFPAR *parser, void *context) {
    sockpar_sock->camera_position_seek = SockFabs(NuFParGetFloat(parser));
}

static void SockParCamAngSeek(NUFPAR *parser, void *context) {
    sockpar_sock->camera_angle_seek = SockFabs(NuFParGetFloat(parser));
}

static void SockParCamSegAhead(NUFPAR *parser, void *context) {
    sockpar_sock->look_ahead_segments = (u8)(NuFParGetInt(parser));
}

static void SockParCamLateralRatio(NUFPAR *parser, void *context) {
    const f32 ratio = NuFParGetFloat(parser);
    sockpar_sock->camera_local_x_ratio = ratio;
    sockpar_sock->camera_lateral_ratio = ratio;
}

static void SockParCamVerticalRatio(NUFPAR *parser, void *context) {
    sockpar_sock->camera_vertical_ratio = NuFParGetFloat(parser);
}

static void SockParCamOffset(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_offset.x = NuFParGetFloat(parser);
    sockpar_sock->camera_arena_offset.y = NuFParGetFloat(parser);
    sockpar_sock->camera_arena_offset.z = NuFParGetFloat(parser);
}

static void SockParCamXOffset(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_offset.x = NuFParGetFloat(parser);
}

static void SockParCamYOffset(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_offset.y = NuFParGetFloat(parser);
}

static void SockParCamZOffset(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_offset.z = NuFParGetFloat(parser);
}

static void SockParCamRailOffset(NUFPAR *parser, void *context) {
    sockpar_sock->camera_rail_offset = NuFParGetFloat(parser);
}

static void SockParCamArenaOffset(NUFPAR *parser, void *context) {
    sockpar_sock->camera_rail_offset = NuFParGetFloat(parser);
}

static void SockParOffsetBlendRatio(NUFPAR *parser, void *context) {
    const f32 ratio = NuFParGetFloat(parser);
    sockpar_sock->camera_arena_blend.z = ratio;
    sockpar_sock->camera_arena_blend.y = ratio;
    sockpar_sock->camera_arena_blend.x = ratio;
}

static void SockParOffsetBlendXRatio(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_blend.x = NuFParGetFloat(parser);
}

static void SockParOffsetBlendYRatio(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_blend.y = NuFParGetFloat(parser);
}

static void SockParOffsetBlendZRatio(NUFPAR *parser, void *context) {
    sockpar_sock->camera_arena_blend.z = NuFParGetFloat(parser);
}

static void SockParCamDistToTargetXZ(NUFPAR *parser, void *context) {
    sockpar_sock->camera_distance_to_target = NuFParGetFloat(parser);
    sockpar_sock->flags |= SOCK_FLAG_CAMERA_DISTANCE_XZ;
}

static void SockParCamPullBackYRef(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_TWO_PLAYER_VERTICAL_SEPARATION;
}

static void SockParCamDistToTarget(NUFPAR *parser, void *context) {
    sockpar_sock->camera_distance_to_target = NuFParGetFloat(parser);
}

static void SockParCamDistRatio(NUFPAR *parser, void *context) {
    sockpar_sock->camera_pullback_ratio = NuFParGetFloat(parser);
}

static void SockParYLimits(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_CLAMP_TARGET_Y;
}

static void SockParMoveAngle(NUFPAR *parser, void *context) {
    i32 angle;
    sockpar_sock->flags |= SOCK_FLAG_MOVE_ANGLE;
    angle = NuFParGetInt(parser) % 360;
    angle <<= 16;
    sockpar_sock->input_yaw = (u16)(angle / 360);
}

static void SockParCamBehind(NUFPAR *parser, void *context) {
    const f32 ratio = NuFParGetFloat(parser);
    sockpar_sock->flags |= SOCK_FLAG_PROJECT_CAMERA_FROM_PLAYER;
    sockpar_sock->camera_local_x_ratio = ratio;
    sockpar_sock->camera_vertical_ratio = ratio;
    sockpar_sock->camera_lateral_ratio = ratio;
}

static void SockParCamBlendTime(NUFPAR *parser, void *context) {
    sockpar_sock->overlap_blend_ratio = NuFParGetFloat(parser);
}

static void SockParCam1Zoom(NUFPAR *parser, void *context) {
    sockpar_sock->single_player_pullback = NuFParGetFloat(parser);
}

static void SockParPullbackRatio(NUFPAR *parser, void *context) {
    sockpar_sock->two_player_pullback = NuFParGetFloat(parser);
}

static void SockParPullbackRatioXZ(NUFPAR *parser, void *context) {
    sockpar_sock->two_player_pullback = NuFParGetFloat(parser);
    sockpar_sock->flags |= SOCK_FLAG_TWO_PLAYER_PLANAR_PULLBACK;
}

static void SockParCamHeightAboveTerrain(NUFPAR *parser, void *context) {
    sockpar_sock->camera_height_above_ground = NuFParGetFloat(parser);
}

static void SockParCamShake(NUFPAR *parser, void *context) {
    sockpar_sock->camera_shake = NuFParGetFloat(parser);
}

static void SockParMisc1(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_MISC_1;
}

static void SockParMisc2(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_MISC_2;
}

static void SockParIgnore(NUFPAR *parser, void *context) {
    while (NuFParGetWord(parser) != 0) {
        SetSockBit(sockpar_sock, NuAToI(parser->word_buffer_ptr));
    }
}

static void SockParTurnOff(NUFPAR *parser, void *context) {
    sockpar_sock->flags |= SOCK_FLAG_TURN_OFF;
}

static void SockParName(NUFPAR *parser, void *context) {
    if (NuFParGetWord(parser) != 0 && NuStrLen(parser->word_buffer_ptr) < 16) {
        NuStrCpy(sockpar_sock->name, parser->word_buffer_ptr);
    }
}

NUGSCN *sockpar_scene = 0;
static VARIPTR *sockpar_buffer_ptr = 0;
static VARIPTR *sockpar_buffer_end = 0;

static void SockParObj(NUFPAR *parser, void *context) {
    if (sockpar_buffer_ptr == NULL) {
        return;
    }
    if (sockpar_buffer_end == NULL) {
        return;
    }
    if (sockpar_scene == NULL) {
        return;
    }
    sockpar_buffer_ptr->addr = (sockpar_buffer_ptr->addr + 3) & ~3u;
    sockpar_sock->objects = sockpar_buffer_ptr->void_ptr;
    sockpar_sock->object_count = 0;
    while (NuFParGetWord(parser) != 0) {
        if (NuSpecialFind(sockpar_scene, &sockpar_sock->objects[sockpar_sock->object_count], parser->word_buffer_ptr, 1) != 0) {
            ++sockpar_sock->object_count;
        }
    }
    if (sockpar_sock->object_count > 0) {
        sockpar_buffer_ptr->addr += sockpar_sock->object_count * sizeof(nuhspecial_s);
    } else {
        sockpar_sock->objects = NULL;
    }
}

i32 GetSockEdgeEnum(char *name) {
    if (NuStrICmp(name, "SIDE") == 0) {
        return 0;
    }
    if (NuStrICmp(name, "END") == 0) {
        return 1;
    }
    return -1;
}

static void SockParBlend(NUFPAR *parser, void *context) {
    i32 value = NuFParGetInt(parser);
    i32 edge;
    NuFParGetWord(parser);
    edge = GetSockEdgeEnum(parser->word_buffer_ptr);
    sockpar_sock->blend_entries[sockpar_sock->blend_count].edge = (i8)edge;
    sockpar_sock->blend_entries[sockpar_sock->blend_count++].value = (u8)value;
}

static void SockCamATSTLIFT(NUFPAR *parser, void *context) {
    sockpar_sock->camera_character_close_lift = NuFParGetFloat(parser);
}

static void SockCamATSTDIST(NUFPAR *parser, void *context) {
    sockpar_sock->camera_min_distance = NuFParGetFloat(parser);
}

static void SockCamATSTCAMRANGE(NUFPAR *parser, void *context) {
    sockpar_sock->camera_range_of_effect = NuFParGetFloat(parser);
}

static void SockCamATSTTILT(NUFPAR *parser, void *context) {
    sockpar_sock->camera_tilt_angle_change = NuFParGetFloat(parser);
}

static void SockCamATSTTILTRATE(NUFPAR *parser, void *context) {
    sockpar_sock->camera_tilt_angle_rate = NuFParGetFloat(parser);
}

static void SockCamCAMERARAYTILTDIST(NUFPAR *parser, void *context) {
    sockpar_sock->camera_tilt_distance = NuFParGetFloat(parser);
}

static void SockCamCAMERARAYTILTHEIGHT(NUFPAR *parser, void *context) {
    sockpar_sock->camera_tilt_height = NuFParGetFloat(parser);
}

static void SockManCam_MAX_X(NUFPAR *parser, void *context) {
    sockpar_sock->manual_camera_max_x = NuFParGetFloat(parser);
}

static void SockManCam_MAX_Y(NUFPAR *parser, void *context) {
    sockpar_sock->manual_camera_max_y = NuFParGetFloat(parser);
}

static void SockTerrainCamInActive(NUFPAR *parser, void *context) {
    sockpar_sock->terrain_camera_inactive = 1;
}

static NUFPCOMJMPCTX SockSys_ConfigKeywords[] = {{"circuit", SockParCircuit},
                                                 {"current_speed", SockParCurSpeed},
                                                 {"mid_range_inner", SockParMidRangeInner},
                                                 {"mid_range_outer", SockParMidRangeOuter},
                                                 {"mid_force_yscale", SockParMidforceYscale},
                                                 {"mid_force", SockParMidforce},
                                                 {"mid_force_down", SockParMidForceDown},
                                                 {"mid_force_yscale", SockParMidForceYScale},
                                                 {"cam_scale_lateral", SockParCamScaleLateral},
                                                 {"cam_look_ratio", SockParCamLookRatio},
                                                 {"cam_look_ratio_y", SockParCamLockRatioY},
                                                 {"campos_seek", SockParCamPosSeek},
                                                 {"camang_seek", SockParCamAngSeek},
                                                 {"cam_segments_ahead", SockParCamSegAhead},
                                                 {"cam_lateral_ratio", SockParCamLateralRatio},
                                                 {"cam_vertical_ratio", SockParCamVerticalRatio},
                                                 {"cam_offset", SockParCamOffset},
                                                 {"cam_x_offset", SockParCamXOffset},
                                                 {"cam_y_offset", SockParCamYOffset},
                                                 {"cam_z_offset", SockParCamZOffset},
                                                 {"cam_rail_offset", SockParCamRailOffset},
                                                 {"cam_arena_offset", SockParCamArenaOffset},
                                                 {"offset_blend_ratio", SockParOffsetBlendRatio},
                                                 {"offset_blend_x_ratio", SockParOffsetBlendXRatio},
                                                 {"offset_blend_y_ratio", SockParOffsetBlendYRatio},
                                                 {"offset_blend_z_ratio", SockParOffsetBlendZRatio},
                                                 {"cam_dist_to_target_xz", SockParCamDistToTargetXZ},
                                                 {"cam_pullback_yref", SockParCamPullBackYRef},
                                                 {"cam_dist_to_target", SockParCamDistToTarget},
                                                 {"cam_dist_ratio", SockParCamDistRatio},
                                                 {"ignore_socks", SockParIgnore},
                                                 {"y_limits", SockParYLimits},
                                                 {"turn_off", SockParTurnOff},
                                                 {"name", SockParName},
                                                 {"move_angle", SockParMoveAngle},
                                                 {"cam_behind_setting", SockParCamBehind},
                                                 {"cam_blend_time", SockParCamBlendTime},
                                                 {"cam_1player_zoom", SockParCam1Zoom},
                                                 {"cam_pullback_ratio", SockParPullbackRatio},
                                                 {"cam_pullback_ratio_xz", SockParPullbackRatioXZ},
                                                 {"cam_height_above_terrain", SockParCamHeightAboveTerrain},
                                                 {"cam_shake", SockParCamShake},
                                                 {"set_misc_1", SockParMisc1},
                                                 {"set_misc_2", SockParMisc2},
                                                 {"obj", SockParObj},
                                                 {"blend", SockParBlend},
                                                 {"CamCharCloseLift", SockCamATSTLIFT},
                                                 {"CamMinDist", SockCamATSTDIST},
                                                 {"CamRangeOfEffect", SockCamATSTCAMRANGE},
                                                 {"CamTiltAngChange", SockCamATSTTILT},
                                                 {"CamTiltAngRate", SockCamATSTTILTRATE},
                                                 {"CamTiltDist", SockCamCAMERARAYTILTDIST},
                                                 {"CamTiltHeight", SockCamCAMERARAYTILTHEIGHT},
                                                 {"ManCam_MAX_X", SockManCam_MAX_X},
                                                 {"ManCam_MAX_Y", SockManCam_MAX_Y},
                                                 {"TerrainCamInActive", SockTerrainCamInActive},
                                                 {NULL, NULL}};
i32 saveload_cardtype = 2;
i32 saveload_freespace = 2048;
i32 saveload_cardformatted = 1;
i32 saveload_autosave = -1;

void SockSysConfigureNuFPar(NUFPAR *parser, void *data) {
    SOCKPAR_CONTEXT *context;
    i32 sock_index;

    context = data;
    if (context->sock_sys == NULL) {
        return;
    }
    if (parser == NULL) {
        return;
    }

    sockpar_buffer_ptr = NULL;
    sockpar_buffer_end = NULL;
    sockpar_scene = NULL;
    sock_index = NuFParGetInt(parser);
    if (sock_index < 0 || sock_index >= 0x40) {
        return;
    }

    context->sock = &context->sock_sys->socks[sock_index];
    sockpar_sock = context->sock;
    sockpar_sock->blend_count = 0;
    sockpar_sock->camera_character_close_lift = -1.0f;
    sockpar_sock->camera_min_distance = -1.0f;
    sockpar_sock->camera_range_of_effect = -1.0f;
    sockpar_sock->camera_tilt_angle_change = -1.0f;
    sockpar_sock->camera_tilt_angle_rate = -1.0f;
    sockpar_sock->camera_tilt_distance = -1.0f;
    sockpar_sock->camera_tilt_height = -1.0f;
    sockpar_sock->manual_camera_max_x = 0.0f;
    sockpar_sock->manual_camera_max_y = 0.0f;
    sockpar_sock->terrain_camera_inactive = 0;

    NuFParPushComCTX(parser, SockSys_ConfigKeywords);
    while (NuStrICmp(parser->line_buffer_ptr, "sock_end") != 0) {
        if (NuFParGetWord(parser) != 0) {
            NuFParInterpretWordCTX(parser, context);
        }
        if (NuFParGetLine(parser) == 0) {
            SockSysMissingSockEndDiagnostic(parser->file_name);
            return;
        }
    }
    NuFParPopCom(parser);
}

void SockSys_Configure(SOCKSYS *sock_sys, char *config, i32 unused, VARIPTR *buf, VARIPTR *buf_end, NUGSCN *gscn) {
    NUFPAR *parser;
    i32 inside_sock;

    if (sock_sys == NULL || config == NULL || gscn == NULL) {
        return;
    }

    parser = NuFParCreateMem("socks", config, 0xffff);
    if (parser == NULL) {
        return;
    }

    sockpar_scene = gscn;
    sockpar_buffer_ptr = buf;
    sockpar_buffer_end = buf_end;
    NuFParPushComCTX(parser, SockSys_ConfigKeywords);

    inside_sock = 0;
    while (NuFParGetLine(parser) != 0) {
        NuFParGetWord(parser);
        if (parser->word_buffer_ptr[0] == '\0') {
            continue;
        }

        if (inside_sock) {
            if (NuStrICmp(parser->word_buffer_ptr, "sock_end") == 0) {
                inside_sock = 0;
            } else {
                NuFParInterpretWordCTX(parser, NULL);
            }
        } else if (NuStrICmp(parser->word_buffer_ptr, "sock_start") == 0) {
            i32 sock_index;

            sock_index = NuFParGetInt(parser);
            if (sock_index >= 0 && sock_index < 0x40) {
                inside_sock = 1;
                sockpar_sock = &sock_sys->socks[sock_index];
            }
        }
    }
    NuFParDestroy(parser);
}

void PerspectMidPoint(NUVEC *result, NUVEC *first, NUVEC *second, NUVEC *camera_position) {
    f32 distance[2];
    f32 ratio;

    distance[0] = NuVecDist(camera_position, first, NULL);
    distance[1] = NuVecDist(camera_position, second, NULL);
    ratio = distance[0] / (distance[0] + distance[1]);
    result->x = (second->x - first->x) * ratio + first->x;
    result->y = (second->y - first->y) * ratio + first->y;
    result->z = (second->z - first->z) * ratio + first->z;
}

f32 CalculateDistanceToNearestSide(NUVEC *position, SOCKPOSITION *resolved, i32 unused, SOCKSYS *system) {
    SOCK *sock;
    f32 distance;
    NUVEC *a0;
    NUVEC *a1;
    NUVEC *b0;
    NUVEC *b1;
    f32 distance_a;
    f32 distance_b;
    NUVEC *d0;
    NUVEC *d1;
    f32 distance_d;
    NUVEC a;
    NUVEC b;
    NUVEC d;
    NUVEC flat;
    flat = *position;
    sock = &system->socks[resolved->sock_index];
    distance = 0.0f;
    flat.y = 0.0f;
    if (sock->flags & SOCK_FLAG_NO_CD) {
        a0 = &sock->a->pts[resolved->next_segment - 1];
        a1 = &sock->a->pts[resolved->next_segment];
        a.x = a0->x + (a1->x - a0->x) * resolved->ratio;
        a.y = 0.0f;
        a.z = a0->z + (a1->z - a0->z) * resolved->ratio;
        b0 = &sock->b->pts[resolved->next_segment - 1];
        b1 = &sock->b->pts[resolved->next_segment];
        b.x = b0->x + (b1->x - b0->x) * resolved->ratio;
        b.y = 0.0f;
        b.z = b0->z + (b1->z - b0->z) * resolved->ratio;
        distance_a = NuVecDistSqr(&flat, &a, NULL);
        distance_b = NuVecDistSqr(&flat, &b, NULL);
        distance = distance_a < distance_b ? distance_a : distance_b;
    } else {
        a0 = &sock->a->pts[resolved->next_segment - 1];
        a1 = &sock->a->pts[resolved->next_segment];
        a.x = a0->x + (a1->x - a0->x) * resolved->ratio;
        a.y = 0.0f;
        a.z = a0->z + (a1->z - a0->z) * resolved->ratio;
        d0 = &sock->d->pts[resolved->next_segment - 1];
        d1 = &sock->d->pts[resolved->next_segment];
        d.x = d0->x + (d1->x - d0->x) * resolved->ratio;
        d.y = 0.0f;
        d.z = d0->z + (d1->z - d0->z) * resolved->ratio;
        distance_a = NuVecDistSqr(&flat, &a, NULL);
        distance_d = NuVecDistSqr(&flat, &d, NULL);
        distance = distance_a < distance_d ? distance_a : distance_d;
    }
    return distance > 0.0f ? NuFsqrt(distance) : 0.0f;
}

f32 CalculateDistanceToNearestEnd(NUVEC *position, SOCKPOSITION *resolved, i32 unused, SOCKSYS *system) {
    NUVEC flat = *position;
    SOCK *sock = &system->socks[resolved->sock_index];
    f32 distance = 0.0f;
    NUVEC *first_a;
    NUVEC *first_b;
    NUVEC *last_a;
    NUVEC *last_b;
    f32 start_distance;
    f32 along;
    f32 ratio;
    f32 end_distance;
    f32 end_along;
    f32 length;
    f32 end_length;

    union {
        f32 value;
        u32 bits;
    } magnitude, end_magnitude;

    NUVEC a;
    NUVEC b;
    NUVEC c;
    NUVEC d;
    NUVEC edge0;
    NUVEC projected0;
    NUVEC edge1;
    NUVEC projected1;
    NUVEC scaled0;
    NUVEC scaled1;
    NUVEC temporary;
    NUVEC end_temporary;
    flat.y = 0.0f;
    first_a = sock->a->pts;
    first_b = (sock->flags & SOCK_FLAG_NO_CD) ? sock->b->pts : sock->d->pts;
    a = *first_a;
    b = *first_b;
    a.y = b.y = 0.0f;
    last_a = &sock->a->pts[sock->a->length - 1];
    last_b = (sock->flags & SOCK_FLAG_NO_CD) ? &sock->b->pts[sock->b->length - 1] : &sock->d->pts[sock->d->length - 1];
    c = *last_a;
    d = *last_b;
    c.y = d.y = 0.0f;
    start_distance = SockDistanceToLineXZ(position, first_a, first_b);
    NuVecSub(&temporary, &flat, &a);
    length = NuVecMagVU0(&temporary);
    magnitude.bits = *(u32 *)&length & 0x7fffffffu;
    along = NuFsqrt(magnitude.value * magnitude.value - start_distance * start_distance);
    NuVecSub(&edge0, &b, &a);
    edge0.y = 0.0f;
    ratio = along / NuVecMagVU0(&edge0);
    scaled0.x = edge0.x * ratio;
    scaled0.y = edge0.y * ratio;
    scaled0.z = edge0.z * ratio;
    NuVecAdd(&projected0, &a, &scaled0);
    end_distance = SockDistanceToLineXZ(position, last_a, last_b);
    NuVecSub(&end_temporary, &flat, &c);
    end_length = NuVecMagVU0(&end_temporary);
    end_magnitude.bits = *(u32 *)&end_length & 0x7fffffffu;
    end_along = NuFsqrt(end_magnitude.value * end_magnitude.value - end_distance * end_distance);
    NuVecSub(&edge1, &d, &c);
    edge1.y = 0.0f;
    ratio = end_along / NuVecMagVU0(&edge1);
    scaled1.x = edge1.x * ratio;
    scaled1.y = edge1.y * ratio;
    scaled1.z = edge1.z * ratio;
    NuVecAdd(&projected1, &c, &scaled1);
    distance = start_distance < end_distance ? start_distance : end_distance;
    return distance;
}

f32 CalculateDistanceToSpecificSideOrEnd(i32 side, NUVEC *position, SOCKPOSITION *resolved, i32 unused, SOCKSYS *system) {
    switch (side) {
        case 0:
            return CalculateDistanceToNearestSide(position, resolved, unused, system);
        case 1:
            return CalculateDistanceToNearestEnd(position, resolved, unused, system);
        default:
            return 0.0f;
    }
}

static u32 SocksOnPreviousStatus[2] = {0};

void TurnOffAllSocksExcept(SOCKSYS *system, i32 exception) {
    i32 word;
    i32 index;
    for (word = 0; word < 2; ++word) {
        SocksOnPreviousStatus[word] = 0;
    }
    for (index = 0; index < 64; ++index) {
        if ((system->socks[index].flags & SOCK_FLAG_TURN_OFF) == 0) {
            SocksOnPreviousStatus[index / 32] |= 1 << (index & 31);
        }
        system->socks[index].flags |= SOCK_FLAG_TURN_OFF;
    }
    system->socks[exception].flags &= ~SOCK_FLAG_TURN_OFF;
}

void RestoreLastSocksTurnoff(SOCKSYS *system) {
    i32 index;
    for (index = 0; index < 64; ++index) {
        if (SocksOnPreviousStatus[index / 32] & (1 << (index & 31))) {
            system->socks[index].flags &= ~SOCK_FLAG_TURN_OFF;
        }
    }
}

void SockRotationMatrix(SOCKSYS *system, SOCKPOSITION *position, NUMTX *out, i32 stride, i32 mode) {
    i32 first;
    i32 last;
    i32 i;
    SOCK *sock;
    i32 segment;
    NUVEC *a;
    NUVEC *b;
    NUVEC *c;
    NUVEC *d;
    f32 base_width;
    f32 base_height;
    f32 ratio;
    f32 first_width;
    f32 second_width;
    f32 width;
    f32 first_height;
    f32 second_height;
    f32 height;
    SOCKSEGMENT *segments[4];
    i32 samples[4];
    NUVEC right;
    NUVEC up;
    NUVEC forward;
    NUQUAT result;
    f32 widths[4];
    f32 heights[4];
    NUMTX matrices[4];
    NUQUAT quats[4];

    NuMtxSetIdentity(out);
    if (position->sock_index == -1) {
        return;
    }
    if (mode == 4 || mode == 5) {
        first = 0;
        last = 3;
    } else {
        first = 1;
        last = 2;
    }
    sock = &system->socks[position->sock_index];
    segment = position->segment;
    samples[1] = position->segment;
    samples[1] -= segment % stride;
    samples[2] = samples[1] + stride;
    samples[3] = samples[2] + stride;
    samples[0] = samples[1] - stride;
    if (samples[0] < 0) {
        samples[0] = 0;
    }
    if (samples[2] > sock->length) {
        samples[2] = sock->length;
    }
    if (samples[3] > sock->length) {
        samples[3] = sock->length;
    }
    for (i = first; i <= last; ++i) {
        segments[i] = &sock->segments[samples[i]];
    }
    for (i = first; i <= last; ++i) {
        NuMtxSetIdentity(&matrices[i]);
        a = &sock->a->pts[samples[i]];
        b = &sock->b->pts[samples[i]];
        c = &sock->c->pts[samples[i]];
        d = &sock->d->pts[samples[i]];
        right.x = (b->x - a->x) + (c->x - d->x);
        right.y = (b->y - a->y) + (c->y - d->y);
        right.z = (b->z - a->z) + (c->z - d->z);
        up.x = (b->x - c->x) + (a->x - d->x);
        up.y = (b->y - c->y) + (a->y - d->y);
        up.z = (b->z - c->z) + (a->z - d->z);
        widths[i] = NuVecMag(&right);
        heights[i] = NuVecMag(&up);
        NuVecNorm(&right, &right);
        NuVecNorm(&up, &up);
        NuVecCross(&forward, &right, &up);
        NuVecNorm(&forward, &forward);
        NuVecCross(&up, &forward, &right);
        NuVecNorm(&up, &up);
        *(NUVEC *)&matrices[i].m00 = right;
        *(NUVEC *)&matrices[i].m10 = up;
        *(NUVEC *)&matrices[i].m20 = forward;
        NuMtxToQuat(&matrices[i], &quats[i]);
    }
    a = &sock->a->pts[0];
    b = &sock->b->pts[0];
    c = &sock->c->pts[0];
    d = &sock->d->pts[0];
    right.x = (b->x - a->x) + (c->x - d->x);
    right.y = (b->y - a->y) + (c->y - d->y);
    right.z = (b->z - a->z) + (c->z - d->z);
    up.x = (b->x - c->x) + (a->x - d->x);
    up.y = (b->y - c->y) + (a->y - d->y);
    up.z = (b->z - c->z) + (a->z - d->z);
    base_width = NuVecMag(&right);
    base_height = NuVecMag(&up);
    ratio = position->ratio;
    ratio += (f32)(segment % stride);
    ratio /= (f32)stride;
    if (sock->flags & SOCK_FLAG_SCALE_LATERAL_OFFSET) {
        first_width = widths[1] / base_width;
        second_width = widths[2] / base_width;
        width = (1.0f - ratio) * first_width + second_width * ratio;
        if (width <= 1.0f) {
            sock->camera_local_x_ratio = sock->camera_lateral_ratio * width;
        } else {
            sock->camera_local_x_ratio = sock->camera_lateral_ratio + (1.0f - sock->camera_lateral_ratio) * (1.0f - 1.0f / width);
        }
        first_height = heights[1] / base_height;
        second_height = heights[2] / base_height;
        height = (1.0f - ratio) * first_height + second_height * ratio;
        if (height <= 1.0f) {
            sock->camera_vertical_ratio = sock->camera_lateral_ratio * height;
        } else {
            sock->camera_vertical_ratio = sock->camera_lateral_ratio + (1.0f - sock->camera_lateral_ratio) * (1.0f - 1.0f / height);
        }
        if (width > 1.0f) {
            sock->look_ratio_xz = sock->look_width / width;
        }
        if (height > 1.0f) {
            sock->look_ratio_y = sock->look_height / height;
        }
    } else {
        sock->camera_vertical_ratio = sock->camera_lateral_ratio;
        sock->camera_local_x_ratio = sock->camera_vertical_ratio;
    }
    if (mode == 1) {
        out->m00 = matrices[1].m00 + (matrices[2].m00 - matrices[1].m00) * ratio;
        out->m01 = matrices[1].m01 + (matrices[2].m01 - matrices[1].m01) * ratio;
        out->m02 = matrices[1].m02 + (matrices[2].m02 - matrices[1].m02) * ratio;
        out->m10 = matrices[1].m10 + (matrices[2].m10 - matrices[1].m10) * ratio;
        out->m11 = matrices[1].m11 + (matrices[2].m11 - matrices[1].m11) * ratio;
        out->m12 = matrices[1].m12 + (matrices[2].m12 - matrices[1].m12) * ratio;
        out->m20 = matrices[1].m20 + (matrices[2].m20 - matrices[1].m20) * ratio;
        out->m21 = matrices[1].m21 + (matrices[2].m21 - matrices[1].m21) * ratio;
        out->m22 = matrices[1].m22 + (matrices[2].m22 - matrices[1].m22) * ratio;
        NuVecNorm((NUVEC *)&out->m00, (NUVEC *)&out->m00);
        NuVecNorm((NUVEC *)&out->m10, (NUVEC *)&out->m10);
        NuVecNorm((NUVEC *)&out->m20, (NUVEC *)&out->m20);
    } else if (mode == 2) {
        NuQuatLerp(&result, &quats[1], &quats[2], ratio);
        NuQuatToMtx(&result, out);
    } else if (mode == 3) {
        NuQuatSlerp(&result, &quats[1], &quats[2], ratio);
        NuQuatToMtx(&result, out);
    } else if (mode == 4) {
        NuQuatCubicInt(&result, &quats[0], &quats[1], &quats[2], &quats[3], ratio);
        NuQuatToMtx(&result, out);
    } else if (mode == 5) {
        NuQuatHermiteInt(&result, &quats[0], &quats[1], &quats[2], &quats[3], ratio);
        NuQuatToMtx(&result, out);
    } else {
        *out = matrices[1];
    }
}

void SockOn(SOCKSYS *sys, i32 index) {
    if (sys != NULL && (u32)index <= 63 && (sys->socks[index].flags & SOCK_FLAG_TURN_OFF) != 0) {
        sys->socks[index].flags &= ~SOCK_FLAG_TURN_OFF;
    }
}

void SockOff(SOCKSYS *sys, i32 index) {
    if (sys != NULL && (u32)index <= 63 && (sys->socks[index].flags & SOCK_FLAG_TURN_OFF) == 0) {
        sys->socks[index].flags |= SOCK_FLAG_TURN_OFF;
    }
}

void SockSysSetObjectVisibility(SOCKSYS *system, i32 index, i32 visible) {
    if (system != NULL) {
        SOCK *sock = &system->socks[index];
        if (sock->objects != NULL) {
            i32 i;

            for (i = 0; i < sock->object_count; ++i) {
                NuSpecialSetVisibility(&sock->objects[i], visible);
            }
        }
    }
}

void SockSys_GenerateData(SOCKSYS *sock_sys, VARIPTR *buf, VARIPTR buf_end) {
    SOCK *sock;
    i32 sock_index;

    if (sock_sys == NULL) {
        return;
    }

    sock = sock_sys->socks;
    for (sock_index = 0; sock_index < 0x40; ++sock_index, ++sock) {
        SOCKSEGMENT *segment;
        i32 segment_index;
        f32 distance_from_start;

        if (sock->valid == 0) {
            continue;
        }

        if (buf->addr + sock->cam->length * sizeof(SOCKROT) >= buf_end.addr) {
            return;
        }
        sock->cam_rotations = buf->void_ptr;
        buf->void_ptr = SockRailAngles(sock, sock->cam, sock->cam_rotations);

        if (buf->addr + sock->cam->length * sizeof(SOCKROT) >= buf_end.addr) {
            return;
        }
        sock->mid_rotations = buf->void_ptr;
        buf->void_ptr = SockRailAngles(sock, sock->mid, sock->mid_rotations);

        if (buf->addr + sock->cam->length * sizeof(SOCKSEGMENT) >= buf_end.addr) {
            return;
        }
        sock->segments = buf->void_ptr;
        segment = sock->segments;
        distance_from_start = 0.0f;
        for (segment_index = 0; segment_index < sock->cam->length; ++segment_index, ++segment) {
            i32 next = (segment_index + 1) % sock->cam->length;

            if ((sock->flags & SOCK_FLAG_NO_CD) == 0) {
                NuVecSurfaceNormal(&segment->planes[0], &sock->a->pts[segment_index], &sock->b->pts[segment_index],
                                   &sock->d->pts[segment_index]);
                NuVecSurfaceNormal(&segment->planes[1], &sock->a->pts[next], &sock->b->pts[next], &sock->b->pts[segment_index]);
                NuVecSurfaceNormal(&segment->planes[2], &sock->b->pts[next], &sock->c->pts[next], &sock->c->pts[segment_index]);
                NuVecSurfaceNormal(&segment->planes[3], &sock->c->pts[next], &sock->d->pts[next], &sock->d->pts[segment_index]);
                NuVecSurfaceNormal(&segment->planes[4], &sock->d->pts[next], &sock->a->pts[next], &sock->a->pts[segment_index]);
                NuVecSurfaceNormal(&segment->planes[5], &sock->b->pts[next], &sock->a->pts[next], &sock->c->pts[next]);
                NuVecAdd(&segment->midpoint, &sock->a->pts[segment_index], &sock->b->pts[segment_index]);
                NuVecAdd(&segment->midpoint, &segment->midpoint, &sock->c->pts[segment_index]);
                NuVecAdd(&segment->midpoint, &segment->midpoint, &sock->d->pts[segment_index]);
                NuVecScale(&segment->midpoint, &segment->midpoint, 0.25f);
                NuVecAdd(&segment->next_midpoint, &sock->a->pts[next], &sock->b->pts[next]);
                NuVecAdd(&segment->next_midpoint, &segment->next_midpoint, &sock->c->pts[next]);
                NuVecAdd(&segment->next_midpoint, &segment->next_midpoint, &sock->d->pts[next]);
                NuVecScale(&segment->next_midpoint, &segment->next_midpoint, 0.25f);
                segment->max = sock->a->pts[segment_index];
                segment->min = segment->max;
                AdjustMinMaxBox(&sock->b->pts[segment_index], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->c->pts[segment_index], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->d->pts[segment_index], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->a->pts[next], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->b->pts[next], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->c->pts[next], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->d->pts[next], &segment->min, &segment->max);
            } else {
                NuVecAdd(&segment->midpoint, &sock->a->pts[segment_index], &sock->b->pts[segment_index]);
                NuVecScale(&segment->midpoint, &segment->midpoint, 0.5f);
                NuVecAdd(&segment->next_midpoint, &sock->a->pts[next], &sock->b->pts[next]);
                NuVecScale(&segment->next_midpoint, &segment->next_midpoint, 0.5f);
                segment->max = sock->a->pts[segment_index];
                segment->min = segment->max;
                AdjustMinMaxBox(&sock->b->pts[segment_index], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->a->pts[next], &segment->min, &segment->max);
                AdjustMinMaxBox(&sock->b->pts[next], &segment->min, &segment->max);
            }

            if (sock->mid != NULL) {
                segment->length = NuVecDist(&sock->mid->pts[segment_index], &sock->mid->pts[next], NULL);
            } else {
                segment->length = NuVecDist(&sock->segments[segment_index].midpoint, &sock->segments[segment_index].next_midpoint, NULL);
            }
            segment->distance_from_start = distance_from_start;
            distance_from_start += segment->length;
        }

        if (sock->mid != NULL) {
            sock->loop_length = SockSplineLength(sock->mid, sock->looped);
        } else {
            i32 segment_count;

            sock->loop_length = 0.0f;
            segment_count = sock->length;
            if (sock->looped != 0) {
                ++segment_count;
            }
            for (segment_index = 0; segment_index < segment_count; ++segment_index) {
                sock->loop_length += NuVecDist(&sock->segments[segment_index].midpoint, &sock->segments[segment_index].next_midpoint, NULL);
            }
        }
        buf->void_ptr = segment;
    }

    buf->addr = (buf->addr + 15) & ~15u;
    sock = sock_sys->socks;
    for (sock_index = 0; sock_index < 0x40; ++sock_index, ++sock) {
        SOCK *other;
        i32 other_index;

        if (sock->valid == 0) {
            continue;
        }
        other = sock_sys->socks;
        for (other_index = 0; other_index < 0x40; ++other, ++other_index) {
            i32 ignore_y;
            i32 segment_count;
            i32 other_segment_count;
            i32 segment;
            i32 overlap;

            if (other_index == sock_index || other->valid == 0) {
                continue;
            }
            if ((sock->flags & SOCK_FLAG_NO_CD) != 0 || (other->flags & SOCK_FLAG_NO_CD) != 0) {
                ignore_y = 1;
            } else {
                ignore_y = 0;
            }
            if (sock->max.x < other->min.x || sock->min.x > other->max.x || sock->max.z < other->min.z || sock->min.z > other->max.z ||
                (!ignore_y && (sock->max.y < other->min.y || sock->min.y > other->max.y))) {
                SetSockBit(sock, other_index);
            } else {
                segment_count = sock->length;
                if (sock->looped != 0) {
                    ++segment_count;
                }
                other_segment_count = other->length;
                if (other->looped != 0) {
                    ++other_segment_count;
                }
                overlap = 0;
                for (segment = 0; segment < segment_count; ++segment) {
                    i32 other_segment;

                    for (other_segment = 0; other_segment < other_segment_count; ++other_segment) {
                        if (sock->segments[segment].max.x >= other->segments[other_segment].min.x &&
                            sock->segments[segment].min.x <= other->segments[other_segment].max.x &&
                            sock->segments[segment].max.z >= other->segments[other_segment].min.z &&
                            sock->segments[segment].min.z <= other->segments[other_segment].max.z &&
                            (ignore_y || (sock->segments[segment].max.y >= other->segments[other_segment].min.y &&
                                          sock->segments[segment].min.y <= other->segments[other_segment].max.y))) {
                            overlap = 1;
                            break;
                        }
                    }
                    if (overlap) {
                        break;
                    }
                }
                if (!overlap) {
                    SetSockBit(sock, other_index);
                }
            }
        }
    }
}

SOCKPOSITION *TempBestSPos = 0;
i32 complexsockposition_forcesock = -1;

void ComplexSockPosition(SOCKSYS *sock_sys, NUVEC *position, i32 prior_sock, i32 prior_segment, SOCKPOSITION *result) {
    f32 best_distance;
    SOCKPOSITION *best;
    i32 checked;
    i32 candidate_count;
    i32 sockets_to_check;
    i32 forced_sock;
    u32 candidate_mask;
    i32 fallback_search;
    i32 excluded_socket_seen;
    i32 original_prior_sock;
    SOCKPOSITION *positions;
    f32 distance;

    fallback_search = 0;
    if (sock_sys == NULL) {
        result->sock_index = -1;
        result->segment = -1;
        result->flags = 0;
        return;
    }

    original_prior_sock = prior_sock;
    forced_sock = complexsockposition_forcesock;
    complexsockposition_forcesock = -1;
    positions = TempSPosList;
    memset(positions, 0, sizeof(TempSPosList));
    candidate_count = 0;
    best = NULL;
    best_distance = 1000000.0f;
    temp_pos = *position;

    sockets_to_check = 0x40;
    if (forced_sock != -1) {
        prior_sock = forced_sock;
        prior_segment = -1;
        sockets_to_check = 1;
    }
    if (prior_sock == -1) {
        prior_sock = 0;
        prior_segment = -1;
    }

retry:
    candidate_mask = 0;
    excluded_socket_seen = 0;

    for (checked = 0; checked < sockets_to_check; ++checked) {
        if ((sock_sys->socks[prior_sock].flags & SOCK_FLAG_TURN_OFF) == 0) {
            if (forced_sock == -1 && !fallback_search && original_prior_sock != -1 && prior_sock != original_prior_sock &&
                SockBitSet(&sock_sys->socks[original_prior_sock], prior_sock)) {
                excluded_socket_seen = 1;
            } else {
                distance = BestSockPosition(sock_sys, position, &positions[candidate_count], prior_sock, prior_segment);
                if (positions[candidate_count].sock_index != -1) {
                    positions[candidate_count].midpoint = temp_sockmidpos;
                    positions[candidate_count].camera_position = temp_sockcampos;
                    if (best == NULL || distance < best_distance) {
                        best = &positions[candidate_count];
                        best_distance = distance;
                    }
                    candidate_mask |= 1U << prior_sock;
                    ++candidate_count;
                    if (candidate_count == 4) {
                        break;
                    }
                }
            }
        }
        prior_sock = (prior_sock + 1) % 0x40;
        prior_segment = -1;
    }

    if (best != NULL) {
        *result = *best;
        result->candidate_mask = candidate_mask;
        result->flags = 0;
        if (fallback_search) {
            result->flags |= 1;
        }
    } else if (excluded_socket_seen) {
        fallback_search = 1;
        prior_sock = 0;
        prior_segment = -1;
        forced_sock = -1;
        candidate_count = 0;
        sockets_to_check = 0x40;
        goto retry;
    } else {
        result->sock_index = -1;
        result->segment = -1;
        result->flags = 0;
    }
    result->candidate_count = (i8)candidate_count;
    TempBestSPos = best;
    TempSPosCount = candidate_count;
    memcpy(TempSLoc, result, sizeof(TempSLoc));
}

i32 SockSysCamera(SOCKSYS *sock_sys, NUVEC *fallback_camera_position, i32 socket_changed, NUVEC *player_camera_positions,
                  NUVEC *player_positions, i32 player_count, SOCKPOSITION *camera_socket_position, NUVEC *camera_position,
                  NUVEC *camera_target, f32 *overlap_blend, f32 *position_seek, f32 *angle_seek, f32 *camera_shake, f32 *separation_scale) {
    NUVEC average_camera_position;
    NUVEC average_player_position;
    NUVEC accumulated_target;
    NUVEC candidate_camera;
    NUVEC look_position;
    NUVEC displacement;
    NUVEC local_right;
    NUVEC local_x;
    NUVEC local_y;
    i32 i;
    f32 magnitude;
    f32 side;
    f32 half_width;
    f32 height_sum;
    f32 pair_offset;
    f32 working_scale;
    f32 two_player_pullback;
    f32 single_player_pullback;
    f32 camera_height_above_ground;
    i32 contributing_sockets;
    SOCKPOSITION *candidate;
    SOCK *sock;
    f32 projection_x;
    f32 projection_y;
    f32 lateral_ratio;
    i32 have_limit;
    u16 pitch;
    u16 yaw;
    NUVEC scratch;
    i32 player;
    f32 rounded_player_count;

    scratch.x = 0.0f;
    scratch.y = 0.0f;
    scratch.z = 0.0f;
    if (sock_sys == NULL) {
        return 0;
    }

    average_camera_position.x = average_camera_position.y = average_camera_position.z = 0.0f;
    average_player_position.x = average_player_position.y = average_player_position.z = 0.0f;
    for (player = 0; player < player_count; ++player) {
        NuVecAdd(&average_camera_position, &average_camera_position, &player_camera_positions[player]);
        NuVecAdd(&average_player_position, &average_player_position, &player_positions[player]);
    }
    rounded_player_count = (f32)player_count;
    working_scale = 1.0f / rounded_player_count;
    NuVecScale(&average_camera_position, &average_camera_position, working_scale);
    NuVecScale(&average_player_position, &average_player_position, working_scale);

    if (player_count == 2 && socket_changed == 0) {
        PerspectMidPoint(camera_target, &player_camera_positions[0], &player_camera_positions[1], fallback_camera_position);
    } else {
        *camera_target = average_camera_position;
    }

    ComplexSockPosition(sock_sys, &average_camera_position, camera_socket_position->sock_index, camera_socket_position->segment,
                        camera_socket_position);
    if (camera_socket_position->sock_index == -1) {
        *camera_position = *fallback_camera_position;
        return 0;
    }

    camera_position->x = camera_position->y = camera_position->z = 0.0f;
    accumulated_target.x = accumulated_target.y = accumulated_target.z = 0.0f;
    contributing_sockets = 0;
    if (overlap_blend != NULL) {
        *overlap_blend = 0.0f;
    }
    if (position_seek != NULL) {
        *position_seek = 0.0f;
    }
    if (angle_seek != NULL) {
        *angle_seek = 0.0f;
    }
    if (camera_shake != NULL) {
        *camera_shake = 0.0f;
    }
    if (separation_scale != NULL) {
        *separation_scale = 0.0f;
    }

    single_player_pullback = 0.0f;
    two_player_pullback = 0.0f;
    camera_height_above_ground = 0.0f;
    for (i = 0; i < TempSPosCount; ++i) {
        candidate = &TempSPosList[i];
        if (socket_changed == 0 || candidate->sock_index == camera_socket_position->sock_index ||
            SockBitSet(&sock_sys->socks[camera_socket_position->sock_index], candidate->sock_index) == 0) {
            sock = &sock_sys->socks[candidate->sock_index];

            if ((sock->flags & SOCK_FLAG_PROJECT_CAMERA_FROM_PLAYER) != 0) {
                local_x.x = 1.0f;
                local_x.y = 0.0f;
                local_x.z = 0.0f;
                local_y.x = 0.0f;
                local_y.y = 1.0f;
                local_y.z = 0.0f;
                NuVecSub(&scratch, &average_camera_position, &candidate->midpoint);
                NuVecRotateX(&local_x, &local_x, candidate->camera_rotation.x);
                NuVecRotateY(&local_x, &local_x, candidate->camera_rotation.y);
                NuVecRotateX(&local_y, &local_y, candidate->camera_rotation.x);
                NuVecRotateY(&local_y, &local_y, candidate->camera_rotation.y);
                projection_x = NuVecDot(&scratch, &local_x);
                projection_y = NuVecDot(&scratch, &local_y);
                projection_x *= sock->camera_local_x_ratio;
                projection_y *= sock->camera_vertical_ratio;
                NuVecScale(&local_x, &local_x, projection_x);
                NuVecScale(&local_y, &local_y, projection_y);
                NuVecAdd(&candidate_camera, &local_x, &local_y);
                NuVecAdd(&candidate_camera, &candidate_camera, &candidate->camera_position);
            } else {
                candidate_camera = candidate->camera_position;
            }

            if (sock->camera_rail_offset != 0.0f) {
                scratch.x = scratch.y = 0.0f;
                scratch.z = 1.0f;
                NuVecRotateX(&scratch, &scratch, candidate->camera_rotation.x);
                NuVecRotateY(&scratch, &scratch, candidate->camera_rotation.y);
                working_scale = sock->camera_rail_offset;
                candidate_camera.x = (f64)scratch.x * working_scale + candidate_camera.x;
                candidate_camera.y = (f64)scratch.y * working_scale + candidate_camera.y;
                candidate_camera.z = (f64)scratch.z * working_scale + candidate_camera.z;
            }

            if (sock->lateral != NULL) {
                SockSysPointAlongSpline(&scratch, sock->lateral, candidate->segment, candidate->next_segment, candidate->ratio);
                local_right.x = 1.0f;
                local_right.z = 0.0f;
                local_right.y = 0.0f;
                NuVecRotateY(&local_right, &local_right, candidate->midpoint_rotation.y);
                displacement.x = scratch.x - candidate->midpoint.x;
                displacement.z = scratch.z - candidate->midpoint.z;
                side = (f64)local_right.x * displacement.x + (f64)local_right.z * displacement.z;
                magnitude = side;

                SockSysPointAlongSpline(&scratch, sock->a, candidate->segment, candidate->next_segment, candidate->ratio);
                displacement.x = scratch.x - candidate->midpoint.x;
                displacement.z = scratch.z - candidate->midpoint.z;
                half_width = NuFsqrt((f64)displacement.x * displacement.x + (f64)displacement.z * displacement.z);
                SockSysPointAlongSpline(&scratch, sock->b, candidate->segment, candidate->next_segment, candidate->ratio);
                displacement.x = scratch.x - candidate->midpoint.x;
                displacement.z = scratch.z - candidate->midpoint.z;
                half_width += NuFsqrt((f64)displacement.x * displacement.x + (f64)displacement.z * displacement.z);
                half_width = (f64)half_width * 0.5;
                if (half_width > 0.0f) {
                    lateral_ratio = (f64)magnitude / half_width * working_scale;
                } else {
                    lateral_ratio = 0.0f;
                }
            } else {
                lateral_ratio = sock->camera_lateral_ratio;
            }

            if (lateral_ratio != 0.0f && (sock->flags & SOCK_FLAG_PROJECT_CAMERA_FROM_PLAYER) == 0) {
                displacement.x = ((f64)average_camera_position.x - candidate->midpoint.x) * lateral_ratio;
                displacement.z = ((f64)average_camera_position.z - candidate->midpoint.z) * lateral_ratio;
                if (sock->left != NULL || sock->right != NULL) {
                    magnitude = NuFsqrt((f64)displacement.x * displacement.x + (f64)displacement.z * displacement.z);
                    local_right.x = 1.0f;
                    local_right.z = 0.0f;
                    local_right.y = 0.0f;
                    NuVecRotateY(&local_right, &local_right, candidate->midpoint_rotation.y);
                    side = (f64)local_right.x * displacement.x + (f64)local_right.z * displacement.z;
                    have_limit = 0;
                    if (side < 0.0f) {
                        if (sock->left != NULL) {
                            SockSysPointAlongSpline(&scratch, sock->left, candidate->segment, candidate->next_segment, candidate->ratio);
                            have_limit = 1;
                        }
                    } else if (sock->right != NULL) {
                        SockSysPointAlongSpline(&scratch, sock->right, candidate->segment, candidate->next_segment, candidate->ratio);
                        have_limit = 1;
                    }
                    if (have_limit) {
                        NUVEC limit_offset;

                        limit_offset.x = scratch.x - candidate->camera_position.x;
                        limit_offset.z = scratch.z - candidate->camera_position.z;
                        half_width = NuFsqrt((f64)limit_offset.x * limit_offset.x + (f64)limit_offset.z * limit_offset.z);
                        if (magnitude > half_width) {
                            working_scale = (f64)half_width / magnitude;
                            displacement.x = (f64)displacement.x * working_scale;
                            displacement.z = (f64)displacement.z * working_scale;
                        }
                    }
                }
                candidate_camera.x += displacement.x;
                candidate_camera.z += displacement.z;
            }

            if (sock->camera_vertical_ratio != 0.0f && (sock->flags & SOCK_FLAG_PROJECT_CAMERA_FROM_PLAYER) == 0) {
                f32 vertical_ratio = sock->camera_vertical_ratio;

                displacement.y = (f64)vertical_ratio * ((f64)average_camera_position.y - candidate->midpoint.y);
                candidate_camera.y += displacement.y;
            }

            if ((sock->camera_arena_blend.x > 0.0f || sock->camera_arena_blend.y > 0.0f || sock->camera_arena_blend.z > 0.0f) &&
                (sock->camera_arena_offset.x != 0.0f || sock->camera_arena_offset.y != 0.0f || sock->camera_arena_offset.z != 0.0f)) {
                NuVecAdd(&scratch, &average_player_position, &sock->camera_arena_offset);
                if (sock->camera_arena_blend.x < 1.0f) {
                    candidate_camera.x = ((f64)scratch.x - candidate_camera.x) * sock->camera_arena_blend.x + candidate_camera.x;
                } else {
                    candidate_camera.x = scratch.x;
                }
                if (sock->camera_arena_blend.y < 1.0f) {
                    candidate_camera.y = ((f64)scratch.y - candidate_camera.y) * sock->camera_arena_blend.y + candidate_camera.y;
                } else {
                    candidate_camera.y = scratch.y;
                }
                if (sock->camera_arena_blend.z < 1.0f) {
                    candidate_camera.z = ((f64)scratch.z - candidate_camera.z) * sock->camera_arena_blend.z + candidate_camera.z;
                } else {
                    candidate_camera.z = scratch.z;
                }
                if ((sock->flags & SOCK_FLAG_CLAMP_TARGET_Y) != 0) {
                    candidate_camera.y = EnforceSockYLimits(candidate_camera.y, candidate, sock_sys);
                }
            } else if (sock->camera_arena_offset.y != 0.0f) {
                height_sum = 0.0f;
                for (player = 0; player < player_count; ++player) {
                    height_sum += player_camera_positions[player].y;
                    height_sum += sock->camera_arena_offset.y;
                }
                candidate_camera.y = (f64)height_sum / rounded_player_count;
                if ((sock->flags & SOCK_FLAG_CLAMP_TARGET_Y) != 0) {
                    candidate_camera.y = EnforceSockYLimits(candidate_camera.y, candidate, sock_sys);
                }
            }

            if (sock->camera_distance_to_target != 0.0f) {
                if ((sock->flags & SOCK_FLAG_CAMERA_DISTANCE_XZ) != 0) {
                    scratch.x = camera_target->x - candidate_camera.x;
                    scratch.y = 0.0f;
                    scratch.z = camera_target->z - candidate_camera.z;
                } else {
                    NuVecSub(&scratch, camera_target, &candidate_camera);
                }
                NuVecNorm(&scratch, &scratch);
                candidate_camera.x = camera_target->x - scratch.x * sock->camera_distance_to_target;
                candidate_camera.z = camera_target->z - scratch.z * sock->camera_distance_to_target;
                if ((sock->flags & SOCK_FLAG_CAMERA_DISTANCE_XZ) == 0) {
                    candidate_camera.y = camera_target->y - scratch.y * sock->camera_distance_to_target;
                }
            } else {
                if (sock->camera_pullback_ratio != 0.0f) {
                    candidate_camera.x = ((f64)camera_target->x - candidate_camera.x) * sock->camera_pullback_ratio + candidate_camera.x;
                    candidate_camera.y = ((f64)camera_target->y - candidate_camera.y) * sock->camera_pullback_ratio + candidate_camera.y;
                    candidate_camera.z = ((f64)camera_target->z - candidate_camera.z) * sock->camera_pullback_ratio + candidate_camera.z;
                }
            }

            if (sock->look_ratio_xz != 1.0f || sock->look_ratio_y != 1.0f || sock->look_ahead_segments != 0) {
                if (sock->look != NULL) {
                    SockSysPointAlongSpline(&look_position, sock->look, candidate->segment, candidate->next_segment, candidate->ratio);
                } else {
                    i32 look_from;
                    i32 look_to;

                    look_position.x = look_position.y = 0.0f;
                    look_position.z = NuVecDist(&candidate_camera, camera_target, NULL);
                    if (SockSegmentsAhead(sock, candidate->segment, &look_from, &look_to) != 0) {
                        {
                            i32 difference = sock->cam_rotations[look_to].x - sock->cam_rotations[look_from].x;
                            if (difference > 0x8000) {
                                difference -= 0x10000;
                            } else if (difference < -0x8000) {
                                difference += 0x10000;
                            }
                            pitch = (u16)(i32)(sock->cam_rotations[look_from].x + difference * candidate->ratio);
                        }
                        {
                            i32 difference = sock->cam_rotations[look_to].y - sock->cam_rotations[look_from].y;
                            if (difference > 0x8000) {
                                difference -= 0x10000;
                            } else if (difference < -0x8000) {
                                difference += 0x10000;
                            }
                            yaw = (u16)(i32)(sock->cam_rotations[look_from].y + difference * candidate->ratio);
                        }
                        NuVecRotateX(&look_position, &look_position, pitch);
                        NuVecRotateY(&look_position, &look_position, yaw - 0x1555);
                    } else {
                        NuVecRotateX(&look_position, &look_position, candidate->camera_rotation.x);
                        NuVecRotateY(&look_position, &look_position, candidate->camera_rotation.y);
                    }
                    NuVecAdd(&look_position, &look_position, &candidate_camera);
                }
                accumulated_target.x =
                    ((f64)camera_target->x - look_position.x) * sock->look_ratio_xz + look_position.x + accumulated_target.x;
                accumulated_target.y =
                    ((f64)camera_target->y - look_position.y) * sock->look_ratio_y + look_position.y + accumulated_target.y;
                accumulated_target.z =
                    ((f64)camera_target->z - look_position.z) * sock->look_ratio_xz + look_position.z + accumulated_target.z;
            } else {
                NuVecAdd(&accumulated_target, &accumulated_target, camera_target);
            }

            NuVecAdd(camera_position, camera_position, &candidate_camera);
            if (overlap_blend != NULL) {
                *overlap_blend += sock->overlap_blend_ratio;
            }
            if (position_seek != NULL) {
                *position_seek += sock->camera_position_seek;
            }
            if (angle_seek != NULL) {
                *angle_seek += sock->camera_angle_seek;
            }
            if (camera_shake != NULL) {
                *camera_shake += sock->camera_shake;
            }
            single_player_pullback += sock->single_player_pullback;
            two_player_pullback += sock->two_player_pullback;
            camera_height_above_ground += sock->camera_height_above_ground;
            ++contributing_sockets;
        }
    }

    if (contributing_sockets > 0) {
        working_scale = 1.0 / (f64)contributing_sockets;
        NuVecScale(camera_position, camera_position, working_scale);
        if (overlap_blend != NULL) {
            *overlap_blend *= working_scale;
        }
        if (position_seek != NULL) {
            *position_seek *= working_scale;
        }
        if (angle_seek != NULL) {
            *angle_seek *= working_scale;
        }
        if (camera_shake != NULL) {
            *camera_shake *= working_scale;
        }
        single_player_pullback *= working_scale;
        two_player_pullback *= working_scale;
        if (separation_scale != NULL) {
            *separation_scale = two_player_pullback * working_scale;
        }
        NuVecScale(camera_target, &accumulated_target, working_scale);
        camera_height_above_ground *= working_scale;
    }

    if (camera_height_above_ground > 0.0f) {
        height_sum = NewShadow(camera_position, 0.0f, 5.0f, -1);
        if (height_sum != 2000000.0f && camera_position->y < (f64)height_sum + camera_height_above_ground) {
            camera_position->y = (f64)height_sum + camera_height_above_ground;
        }
    }

    if (player_count == 1 && single_player_pullback != 0.0f) {
        working_scale = NuVecDist(camera_target, camera_position, &scratch);
        if (working_scale > 1.0f) {
            NuVecNorm(&scratch, &scratch);
            if ((f64)working_scale - single_player_pullback < 1.0) {
                single_player_pullback = working_scale - 1.0f;
            }
            camera_position->x = (f64)scratch.x * single_player_pullback + camera_position->x;
            camera_position->y = (f64)scratch.y * single_player_pullback + camera_position->y;
            camera_position->z = (f64)scratch.z * single_player_pullback + camera_position->z;
        }
    }
    if (player_count == 2 && two_player_pullback != 0.0f) {
        // The reference has distinct spatial and planar pullback blocks.
        if (camera_socket_position->sock_index != -1 &&
            (sock_sys->socks[camera_socket_position->sock_index].flags & SOCK_FLAG_TWO_PLAYER_PLANAR_PULLBACK) != 0) {
            if ((sock_sys->socks[camera_socket_position->sock_index].flags & SOCK_FLAG_TWO_PLAYER_VERTICAL_SEPARATION) != 0) {
                pair_offset = SockFabs(player_camera_positions[0].y - player_camera_positions[1].y);
            } else {
                pair_offset = NuVecXZDist(&player_camera_positions[0], &player_camera_positions[1], NULL);
            }
            pair_offset *= -two_player_pullback;
            working_scale = NuVecXZDist(camera_target, camera_position, &scratch);
            NuVecNorm(&scratch, &scratch);
            if ((f64)working_scale - pair_offset < 1.0) {
                pair_offset = working_scale - 1.0f;
            }
            camera_position->x = (f64)scratch.x * pair_offset + camera_position->x;
            camera_position->z = (f64)scratch.z * pair_offset + camera_position->z;
        } else {
            if ((sock_sys->socks[camera_socket_position->sock_index].flags & SOCK_FLAG_TWO_PLAYER_VERTICAL_SEPARATION) != 0) {
                pair_offset = SockFabs(player_camera_positions[0].y - player_camera_positions[1].y);
            } else {
                pair_offset = NuVecDist(&player_camera_positions[0], &player_camera_positions[1], NULL);
            }
            pair_offset *= -two_player_pullback;
            working_scale = NuVecDist(camera_target, camera_position, &scratch);
            NuVecNorm(&scratch, &scratch);
            if ((f64)working_scale - pair_offset < 1.0) {
                pair_offset = working_scale - 1.0f;
            }
            camera_position->x = (f64)scratch.x * pair_offset + camera_position->x;
            camera_position->y = (f64)scratch.y * pair_offset + camera_position->y;
            camera_position->z = (f64)scratch.z * pair_offset + camera_position->z;
        }
    }
    return 1;
}

i32 LastSingleSockWeWereIn = -1;

i32 SockSysCameraWithOverlapBlend(SOCKSYS *sock_sys, NUVEC *fallback_camera_position, i32 socket_changed, NUVEC *player_camera_positions,
                                  NUVEC *player_positions, i32 player_count, SOCKPOSITION *camera_socket_position, NUVEC *camera_position,
                                  NUVEC *camera_target, f32 *overlap_blend, f32 *position_seek, f32 *angle_seek, f32 *camera_shake,
                                  f32 *separation_scale) {
    f32 blend;
    SOCK_CAMERA_RESULT *from;
    SOCK_CAMERA_RESULT *to;
    i32 i;
    i32 j;
    ComplexSockPosition(sock_sys, player_camera_positions, camera_socket_position->sock_index, camera_socket_position->segment,
                        camera_socket_position);
    if (TempSPosCount > 1) {
        i32 first_index = TempSPosList[0].sock_index;
        i32 second_index = TempSPosList[1].sock_index;
        SOCK *first_sock = &sock_sys->socks[first_index];
        SOCK *second_sock = &sock_sys->socks[second_index];
        i32 reverse;
        f32 distances[2];
        SOCK_CAMERA_RESULT first;
        SOCK_CAMERA_RESULT second;
        first.socket = second.socket = *camera_socket_position;
        for (i = 0; i < (i32)first_sock->blend_count; ++i) {
            if (first_sock->blend_entries[i].value == TempSPosList[1].sock_index) {
                distances[0] = CalculateDistanceToSpecificSideOrEnd((u8)first_sock->blend_entries[i].edge, player_camera_positions,
                                                                    TempSPosList, 0, sock_sys);
            }
        }
        for (j = 0; j < (i32)second_sock->blend_count; ++j) {
            if (second_sock->blend_entries[j].value == TempSPosList[0].sock_index) {
                distances[1] = CalculateDistanceToSpecificSideOrEnd((u8)second_sock->blend_entries[j].edge, player_camera_positions,
                                                                    &TempSPosList[1], 0, sock_sys);
            }
        }
        if (i != 0 && j != 0) {
            TurnOffAllSocksExcept(sock_sys, first_index);
            SockSysCamera(sock_sys, fallback_camera_position, socket_changed, player_camera_positions, player_positions, player_count,
                          &first.socket, &first.position, &first.target, &first.blend, &first.position_seek, &first.angle_seek,
                          &first.shake, &first.separation);
            RestoreLastSocksTurnoff(sock_sys);
            TurnOffAllSocksExcept(sock_sys, second_index);
            SockSysCamera(sock_sys, fallback_camera_position, socket_changed, player_camera_positions, player_positions, player_count,
                          &second.socket, &second.position, &second.target, &second.blend, &second.position_seek, &second.angle_seek,
                          &second.shake, &second.separation);
            RestoreLastSocksTurnoff(sock_sys);
            reverse = LastSingleSockWeWereIn != first_index;
            blend = distances[reverse] / (distances[1] + distances[0]);
            if (blend < 0.5f) {
                blend = (blend * blend) * 2.0f;
            } else {
                blend = 1.0f - blend;
                blend = 1.0f - (blend * blend) * 2.0f;
            }
            if (reverse == 0) {
                from = &second;
                to = &first;
            } else {
                from = &first;
                to = &second;
            }
            camera_position->x = (to->position.x - from->position.x) * blend + from->position.x;
            camera_position->y = (to->position.y - from->position.y) * blend + from->position.y;
            camera_position->z = (to->position.z - from->position.z) * blend + from->position.z;
            camera_target->x = (to->target.x - from->target.x) * blend + from->target.x;
            camera_target->y = (to->target.y - from->target.y) * blend + from->target.y;
            camera_target->z = (to->target.z - from->target.z) * blend + from->target.z;
            *overlap_blend = (to->blend - from->blend) * blend + from->blend;
            *position_seek = (to->position_seek - from->position_seek) * blend + from->position_seek;
            *angle_seek = (to->angle_seek - from->angle_seek) * blend + from->angle_seek;
            *camera_shake = (to->shake - from->shake) * blend + from->shake;
            if (separation_scale) {
                *separation_scale = (to->separation - from->separation) * blend + from->separation;
            }
            return 1;
        }
    }
    LastSingleSockWeWereIn = TempSPosCount > 0 ? TempSPosList[0].sock_index : -1;
    return SockSysCamera(sock_sys, fallback_camera_position, socket_changed, player_camera_positions, player_positions, player_count,
                         camera_socket_position, camera_position, camera_target, overlap_blend, position_seek, angle_seek, camera_shake,
                         separation_scale);
}

char SaveSlotName[256] = {0};
i32 dat_00924818[2] = {0};

/* the file name of a save slot. */
char *slotname(i32 slot) {
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    return SaveSlotName;
}

char SaveFolderPath[256] = {0};

/* the folder holding every save slot. */
char *slotfolder(i32 slot) {
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    return SaveFolderPath;
}

char SaveCreateFolderPath[256] = {0};

void createslotfolder(i32 slot) {
    i32 i;
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    i = 0;
    do {
        SaveCreateFolderPath[i] = SaveFolderPath[i];
    } while (SaveFolderPath[i++] != 0);
    SaveCreateDirectory(SaveCreateFolderPath);
}

char SaveFullSlotPath[256] = {0};

char *fullslotname(i32 slot) {
    i32 i;
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    i = 0;
    do {
        SaveFullSlotPath[i] = SaveFolderPath[i];
    } while (SaveFolderPath[i++] != 0);
    strcat(SaveFullSlotPath, "\\");
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    strcat(SaveFullSlotPath, SaveSlotName);
    return SaveFullSlotPath;
}

char SaveFullCodePath[256] = {0};

/* the path of the slot's code file. */
char *fullcodename(i32 slot) {
    i32 i;
    PCOptionsBuildFolder(SaveFolderPath);
    strcat(SaveFolderPath, "SavedGames");
    i = 0;
    do {
        SaveFullCodePath[i] = SaveFolderPath[i];
    } while (SaveFolderPath[i++] != 0);
    strcat(SaveFullCodePath, "\\");
    strcat(SaveFullCodePath, "code.bin");
    return SaveFullCodePath;
}

i32 saveload_savepresent = 0;
i32 saveload_slotcode[6] = {0};
u8 dat_02989358[0x208] = {0};
i32 saveload_slotused[6] = {0};

i32 saveload_getinfo(void) {
    i32 count;
    i32 slot;
    char *path;
    FILE *file;
    saveload_savepresent = 0;
    count = 0;
    for (slot = 0; slot < 6; ++slot) {
        saveload_slotused[slot] = 0;
        saveload_slotcode[slot] = 0;
        path = fullslotname(slot);
        file = fopen(path, "rb");
        if (file != NULL) {
            ++count;
            saveload_slotused[slot] = 1;
            fseek(file, -4, SEEK_END);
            fread(&saveload_slotcode[slot], 4, 1, file);
            saveload_savepresent = 1;
            fclose(file);
        }
    }
    return count;
}

i32 fun_00543910(void) {
    return 0;
}

i32 saveloadCheckCardPresent(void) {
    return 1;
}

i32 saveloadCheckCardType(void) {
    return 1;
}

i32 saveloadCheckCardFormatted(void) {
    return 1;
}

i32 saveloadCheckCardFreeSpace(i32 slot) {
    return 1;
}

i32 saveloadFormatCard(void) {
    return 1;
}

i32 saveloadUnFormatCard(void) {
    return 1;
}

i32 fun_00543980(void) {
    return 0;
}

i32 saveloadCheckSlotsUsed(void) {
    i32 used = 0;
    i32 slot;
    char *name;
    FILE *file;
    for (slot = 0; slot < 6; ++slot) {
        name = fullslotname(slot);
        file = fopen(name, "rb");
        if (file != NULL) {
            ++used;
            fclose(file);
        }
    }
    return used;
}

i32 PCSaveSlot(i32 slot, void *buffer, i32 size, u32 hash) {
    PC_SAVE_HEADER header;
    char date_time[1024];
    char time[64];
    char *name;
    FILE *file;
    if (saveload_slotused[slot] == 0) {
        createslotfolder(slot);
    }
    name = fullslotname(slot);
    file = fopen(name, "wb");
    memset(&header, 0, sizeof(header));
    header.magic = 0x52474d48;
    header.version = 1;
    header.size = sizeof(header);
    header.reserved_0c = 0;
    header.reserved_10 = 0;
    header.api_data_size = PcApiGetCallBufferCount();
    PCByteCopy(header.metadata, PcSaveHeaderMetadata, 16);
    header.reserved_caption[0] = 0;
    GetDateFormatA(LOCALE_USER_DEFAULT, 0, NULL, NULL, date_time, 64);
    strcat(date_time, " ");
    GetTimeFormatA(LOCALE_USER_DEFAULT, 0, NULL, NULL, time, 64);
    strcat(date_time, time);
    MultiByteToWideChar(0, 0, date_time, 1024, header.date_time, 1024);
    MultiByteToWideChar(0, 0, NuHwDefaultParameter, 1024, header.title, 1024);
    sprintf(date_time, "Save Slot %d", slot);
    MultiByteToWideChar(0, 0, date_time, 1024, header.slot_caption, 1024);
    fwrite(&header, sizeof(header), 1, file);
    if (PcApiGetCallBuffer() != NULL) {
        fwrite(PcApiGetCallBuffer(), PcApiGetCallBufferCount(), 1, file);
    }
    fwrite(buffer, size, 1, file);
    fwrite(&hash, 4, 1, file);
    fclose(file);
    return 1;
}

i32 saveloadSaveSlot(i32 slot, void *buffer, i32 size) {
    return PCSaveSlot(slot, buffer, size, (u32)-1);
}

i32 saveloadLoadSlot(i32 slot, void *buffer, i32 size) {
    PC_SAVE_HEADER header;
    char *name = fullslotname(slot);
    FILE *file = fopen(name, "rb");
    if (file != NULL) {
        fread(&header, sizeof(header), 1, file);
        if (header.api_data_size != 0) {
            fseek(file, header.api_data_size, SEEK_CUR);
        }
        fread(buffer, size, 1, file);
        fclose(file);
        return 1;
    }
    return 0;
}

i32 saveloadDeleteSlot(i32 slot) {
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    remove(SaveSlotName);
    return 1;
}

i32 saveloadCheckKeyCode(char *id, u8 *code) {
    return 0;
}

i32 saveloadWriteKeyCode(char *id, u8 *code) {
    return 0;
}

static u32 savetimer = 0;
i32 saveload_status = 0;
i32 saveload_error = 0;
i32 saveload_cardchanged = 0;
i32 saveload_autosavedisabled = 0;
i32 MenuOptionsPlayerFlag = 0;
i32 saveload_filecorrupt = 0;
i32 SaveloadPending = 0;
i32 saveload_slotid = 0;

void saveloadASSave(i32 slot, void *buffer, i32 size, u32 hash) {
    SaveloadPending = 1;
    savetimer = GetTickCount();
    saveload_status = 11;
    PCSaveSlot(slot, buffer, size, hash);
    saveload_autosave = slot;
    saveload_slotid = slot;
}

void saveloadASLoad(i32 slot, void *buffer, i32 size) {
    u32 tick;
    saveload_status = 7;
    saveloadLoadSlot(slot, buffer, size);
    SaveloadPending = 1;
    tick = GetTickCount();
    saveload_slotid = slot;
    saveload_autosave = slot;
    savetimer = tick;
}

void saveloadASCallEachFrame(void) {
    if (SaveloadPending && (i32)(GetTickCount() - savetimer) > 1000) {
        SaveloadPending = 0;
        saveload_getinfo();
        saveload_status = 1;
    }
}

/* PC has no memory card to format. */
void saveloadASFormat(void) {
}

void saveloadASDelete(i32 slot) {
    sprintf(SaveSlotName, "SaveGame%d.%s_SavedGame", slot, PcProductName);
    remove(SaveSlotName);
    saveload_slotid = slot;
    if (saveload_autosave == slot) {
        saveload_autosave = -1;
    }
}

void saveloadInit(VARIPTR *buffer, VARIPTR end, i32 size, const char *product, const char *icon, const char *title, i32 flags) {
    saveload_getinfo();
    saveload_status = 1;
    saveload_autosave = -1;
}

i32 saveloadAutoSave(void *buffer, i32 size, u32 hash) {
    if (saveload_autosave == -1 || saveload_autosave >= 6) {
        return 0;
    }
    saveloadASSave(saveload_autosave, buffer, size, hash);
    return 1;
}
