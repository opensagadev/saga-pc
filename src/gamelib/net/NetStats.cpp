#include <new>
#include "gamelib/util/Utilities.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/nu3d/nuprimcs.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nu3d/nuqfnt.h"
#include "nu2api/nucore/nucore_includes.h"
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/nustencilshadows_PC.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

/* Network statistics overlays: NetSmallStats::Draw and NetStats::Draw. */

static void NetPrimSetColour(i32 colour) {
    i32 converted;
    if (NuPrimNeedsOverbrightening != 0) {
        converted = ((colour & 0xff) << 16) + ((colour >> 16) & 0xff) + (colour & 0xff00) + (colour & 0xff000000);
    } else {
        converted = ((colour & 0xfe) << 15) + ((colour >> 1) & 0x7f00) + ((colour >> 17) & 0x7f) + (colour & 0xff000000);
    }
    NuPrimStreamBufferPointer->vertex_ptr->colour = converted;
}

static void NetPrimPosition(f32 x, f32 y, f32 z) {
    NuPrimStreamBufferPointer->vertex_ptr->x = x;
    NuPrimStreamBufferPointer->vertex_ptr->y = y;
    NuPrimStreamBufferPointer->vertex_ptr->z = z;
    NuPrimStreamBufferPointer->vertex_ptr = NuPrimStreamBufferPointer->vertex_ptr + 1;
    ++NuPrimVertexCount;
}

static void NetPushCoordinateSystem(i32 system) {
    ++NuPrimCSPos;
    NuPrimSetCoordinateSystem(system);
}

static void NetPopCoordinateSystem(void) {
    --NuPrimCSPos;
    NuPrimSetCoordinateSystem(NuPrimCoordSystemStack[NuPrimCSPos]);
}

NetStatCounters::NetStatCounters() {
    values[0] = 0;
    values[1] = 0;
    values[2] = 0;
    values[3] = 0;
}

NetSmallStats::NetSmallStats(const char *stats_name) : name(stats_name) {
}

void NetSmallStats::Update() {
}

NetStats::NetStats(const char *stats_name) : NetSmallStats(stats_name), history_index(0), last_time(0) {
}

void NetStatCounters::Clear() {
    values[0] = 0;
    values[1] = 0;
    values[2] = 0;
    values[3] = 0;
}

NetStatCounters &NetStatCounters::operator+=(const NetStatCounters &other) {
    values[0] += other.values[0];
    values[1] += other.values[1];
    values[2] += other.values[2];
    values[3] += other.values[3];
    return *this;
}

NetStatCounters &NetStatCounters::operator-=(const NetStatCounters &other) {
    values[0] -= other.values[0];
    values[1] -= other.values[1];
    values[2] -= other.values[2];
    values[3] -= other.values[3];
    return *this;
}

NetStatCounters &NetStatCounters::KeepMax(const NetStatCounters &other) {
    values[0] = values[0] > other.values[0] ? values[0] : other.values[0];
    values[1] = values[1] > other.values[1] ? values[1] : other.values[1];
    values[2] = values[2] > other.values[2] ? values[2] : other.values[2];
    values[3] = values[3] > other.values[3] ? values[3] : other.values[3];
    return *this;
}

void NetStats::Update() {
    i32 index;
    if (UtilGetFrameStartTime() - last_time > 1000) {
        index = history_index + 1;
        if (index >= 30) {
            index = 0;
        }
        history[index] = totals;
        history[index] -= previous;
        peak.KeepMax(history[index]);
        previous = totals;
        history_index = index;
        last_time = UtilGetFrameStartTime();
    }
}

void NetSmallStats::Draw(f32 x, f32 y, f32 width, f32 height, eInfo) {
    f32 half_width = width * 0.5;
    NetPushCoordinateSystem(1);
    NuPrim2DBegin(0xf, 5, NULL);

    NetPrimSetColour(0x80000080);
    NetPrimPosition(x, y, 0.0f);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x, y - height, 0.0f);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x + half_width, y - height, 0.0f);

    NuPrim2DEnd();
    NetPopCoordinateSystem();

    NuQFntPushCoordinateSystem(NUQFNT_CS_640X224);
    NuQFntPushPrintMode(NUQFNT_MODE_2D);
    VUFNT *font = system_qfont;
    f32 font_height = NuQFntHeight(font);
    f32 right = x + half_width;
    NuQFntSetColour(font, 0x80808080);
    NuQFntSetScale(font, 0.75f, 0.75f);

    f32 text_y = y + font_height;
    NuQFntMove(font, right, text_y, 0.0f);
    NuQFntPrintU(font, (char *)name);

    char text[128];
    text_y += font_height;
    NuQFntMove(font, right, text_y, 0.0f);
    NuSPrintf(text, "total b %d : %d", totals.values[0], totals.values[1]);
    NuQFntPrintU(font, text);

    text_y += font_height;
    NuQFntMove(font, right, text_y, 0.0f);
    NuSPrintf(text, "total p%d : %d", totals.values[2], totals.values[3]);
    NuQFntPrintU(font, text);

    NuQFntPopPrintMode();
    NuQFntPopCoordinateSystem();
}

void NetStats::Draw(f32 x, f32 y, f32 width, f32 height, eInfo info) {
    NetStatCounters visible;
    for (i32 i = 0; i < 30; ++i) {
        visible.KeepMax(history[i]);
    }

    f32 half_width = width * 0.5;
    f32 x_step = half_width / 30.0;
    f32 byte_maximum = MAX((f32)MAX(visible.values[0], visible.values[1]), 4352.0f);
    f32 byte_scale = height / byte_maximum;
    f32 packet_scale = height / (f32)MAX(visible.values[2], visible.values[3]);

    NetPushCoordinateSystem(1);
    NuPrim2DBegin(0xf, 5, NULL);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x, y, 0.0f);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x, y - height, 0.0f);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x + half_width, y - height, 0.0f);
    NuPrim2DEnd();

    NuPrim2DBegin(0xf, 5, NULL);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x, y - height + byte_scale * 4352.0, 0.0f);
    NetPrimSetColour(0x80000080);
    NetPrimPosition(x + half_width, y - height + byte_scale * 4352.0, 0.0f);
    NuPrim2DEnd();

    f32 draw_x;
    f32 draw_y;
    NuPrim2DBegin(0xf, 5, NULL);
    i32 sample = history_index + 1;
    for (i32 i = 0; i < 30; ++i) {
        if (sample >= 30) {
            sample = 0;
        }
        draw_x = x + (f32)i * x_step;
        switch (info) {
            case INFO_BYTES:
                draw_y = y - height + (f32)history[sample].values[0] * byte_scale;
                break;
            case INFO_PACKETS:
                draw_y = y - height + (f32)history[sample].values[2] * packet_scale;
                break;
        }
        if (NuPrimNeedsOverbrightening != 0) {
            NuPrimStreamBufferPointer->vertex_ptr->colour = 0x80008000;
        } else {
            NuPrimStreamBufferPointer->vertex_ptr->colour = 0x80004000;
        }
        NetPrimPosition(draw_x, draw_y, 0.0f);
        ++sample;
    }
    NuPrim2DEnd();

    NuPrim2DBegin(0xf, 5, NULL);
    sample = history_index + 1;
    for (i32 i = 0; i < 30; ++i) {
        if (sample >= 30) {
            sample = 0;
        }
        draw_x = x + (f32)i * x_step;
        switch (info) {
            case INFO_BYTES:
                draw_y = y - height + (f32)history[sample].values[1] * byte_scale;
                break;
            case INFO_PACKETS:
                draw_y = y - height + (f32)history[sample].values[3] * packet_scale;
                break;
        }
        if (NuPrimNeedsOverbrightening != 0) {
            NuPrimStreamBufferPointer->vertex_ptr->colour = 0x80808000;
        } else {
            NuPrimStreamBufferPointer->vertex_ptr->colour = 0x80404000;
        }
        NetPrimPosition(draw_x, draw_y, 0.0f);
        ++sample;
    }
    NuPrim2DEnd();

    NetPopCoordinateSystem();

    NuQFntPushCoordinateSystem(NUQFNT_CS_640X224);
    NuQFntPushPrintMode(NUQFNT_MODE_2D);
    VUFNT *font = system_qfont;
    f32 font_height = NuQFntHeight(font);
    draw_x = x + half_width;
    NuQFntSetColour(font, 0x80808080);
    NuQFntSetScale(font, 0.75f, 0.75f);

    draw_y = y + font_height;
    NuQFntMove(font, draw_x, draw_y, 0.0f);
    NuQFntPrintU(font, (char *)name);

    char text[128];
    draw_y += font_height;
    NuQFntMove(font, draw_x, draw_y, 0.0f);
    NuSPrintf(text, "bps %d : %d", history[history_index].values[0], history[history_index].values[1]);
    NuQFntPrintU(font, text);

    draw_y += font_height;
    NuQFntMove(font, draw_x, draw_y, 0.0f);
    NuSPrintf(text, "pps %d : %d", history[history_index].values[2], history[history_index].values[3]);
    NuQFntPrintU(font, text);

    draw_y += font_height;
    NuQFntMove(font, draw_x, draw_y, 0.0f);
    NuSPrintf(text, "max bps %d : %d", peak.values[0], peak.values[1]);
    NuQFntPrintU(font, text);

    draw_y += font_height;
    NuQFntMove(font, draw_x, draw_y, 0.0f);
    NuSPrintf(text, "max pps %d : %d", peak.values[2], peak.values[3]);
    NuQFntPrintU(font, text);

    NuQFntPopPrintMode();
    NuQFntPopCoordinateSystem();
}
