#include "nu2api/PCInput.h"
#include "nu2api/nudebug_pc.h"
#include "nu2api/nuerror_gen.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/nuwin32/d3dCore.h"
#include <stdarg.h>
#include <stdio.h>
#include <signal.h>
#include <process.h>
#include <string.h>
#include "nu2api/nucore/nuvuvec.h"
#include "nu2api/nuwin32/d3dx9math.h"

extern "C" void fun_006dff30(void) {
}

/* Empty hook that receives each runtime error report (PCNativeErrorPrint). */
extern "C" void PCNativeErrorHook(char *text, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}

SAGA_DEFINE_VUVEC_SET()

SAGA_DEFINE_VUVEC_CONSTANTS()

PC_NATIVE_DEBUG_STATE *PC_NATIVE_DEBUG_STATE::DebugState() {
    return this;
}

void PC_NATIVE_DEBUG_STATE::Shutdown() {
    if (initialised) {
        initialised = 0;
        if (write_log) {
            NuFileClose(log_file);
        }
    }
}

void PC_NATIVE_DEBUG_STATE::SetDebugEnabled(u8 value) {
    enabled = value;
}

extern "C" void fun_006dffb0(void) {
}

void PC_NATIVE_DEBUG_STATE::InitializeHeader() {
    header.third = header.first = header.second = -1;
    header.font_size = 12;
    strcat(header.label, "Arial");
    header.shadow_colour = 0xff;
    header.face_colour = 0xff4c5844;
    header.high_colour = 0xff889180;
    header.low_colour = 0xff2d3128;
    header.inner_colour = 0xff3e4637;
}

extern "C" {
    char PCNativeDebugOutputBuffer[2048] = {0};
    char PCNativeDebugFormatBuffer[2048] = {0};
}

void PCNativeDebugPrint(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list args;
    if (format != NULL) {
        va_start(args, format);
        vsprintf(PCNativeDebugFormatBuffer, format, args);
        va_end(args);
    }
    sprintf(PCNativeDebugOutputBuffer, "NUDEBUG: %s", PCNativeDebugFormatBuffer);
    if (state->enabled != 0) {
        OutputDebugStringA(PCNativeDebugOutputBuffer);
    }
}

void PCGraphicsFatalDiagnostic(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
    sprintf(PCNativeDebugOutputBuffer, "\n%s\n", PCNativeDebugFormatBuffer);
    MessageBoxA(PCInputInstance, PCNativeDebugOutputBuffer, "Fatal Error!", 0x10);
    raise(22);
    _exit(3);
}

extern "C" void PCNativeMessagePrint(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
    sprintf(PCNativeDebugOutputBuffer, "\n%s\n", PCNativeDebugFormatBuffer);
    MessageBoxA(PCInputInstance, PCNativeDebugOutputBuffer, "", 0x30);
}

extern "C" void PCNativeErrorPrint(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
    sprintf(PCNativeDebugOutputBuffer, "Important. Do not ignore!\n\n%s\n\n(Your application has generated an error message)\n\n",
            PCNativeDebugFormatBuffer);
    PCNativeErrorHook(PCNativeDebugOutputBuffer);
    switch (MessageBoxA(PCInputInstance, PCNativeDebugOutputBuffer, "Nu2Api Runtime Error!", 0x12)) {
        case IDABORT:
            raise(22);
            _exit(3);
        case IDRETRY:
            DebugBreak();
            break;
    }
    sprintf(PCNativeDebugOutputBuffer, "NUERROR: %s\r\n", PCNativeDebugFormatBuffer);
    OutputDebugStringA(PCNativeDebugOutputBuffer);
    if (state->write_log && state->log_file != 0) {
        NuFileWriteString(state->log_file, PCNativeDebugOutputBuffer);
    }
}

extern "C" void PCNativeWarningPrint(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
    sprintf(PCNativeDebugOutputBuffer, "NUWARNING: %s\r\n", PCNativeDebugFormatBuffer);
    OutputDebugStringA(PCNativeDebugOutputBuffer);
    if (state->write_log && state->log_file != 0) {
        NuFileWriteString(state->log_file, PCNativeDebugOutputBuffer);
    }
}

/* Only format the text; the PC build draws nothing. */
extern "C" void PCNativeDebugPrintAt(PC_NATIVE_DEBUG_STATE *state, i32 x, i32 y, u32 colour, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
}

extern "C" void PCNativeDebugFormat(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
}

/* DirectX SDK DxErr9.lib (dxerr9.h). */
extern "C" const char *WINAPI DXGetErrorString9A(HRESULT result);
extern "C" const char *WINAPI DXGetErrorDescription9A(HRESULT result);

extern "C" void PCNativeD3DWarningPrint(PC_NATIVE_DEBUG_STATE *state, HRESULT result, const char *format, ...) {
    va_list arguments;
    if (format != NULL) {
        va_start(arguments, format);
        vsprintf(PCNativeDebugFormatBuffer, format, arguments);
        va_end(arguments);
    }
    sprintf(PCNativeDebugOutputBuffer, "NUD3DWARNING: %s, DirectDescription: %s, %s\r\n", PCNativeDebugFormatBuffer,
            DXGetErrorString9A(result), DXGetErrorDescription9A(result));
    OutputDebugStringA(PCNativeDebugOutputBuffer);
    if (state->write_log && state->log_file != 0) {
        NuFileWriteString(state->log_file, PCNativeDebugOutputBuffer);
    }
}

/* One corner of a debug shape, at the next vertex. */
#define DEBUG_POINT(x_value, y_value) *(D3DXVECTOR4 *)&vertices[count++].x = D3DXVECTOR4(x_value, y_value, 0.5f, 1.0f)

// Two triangles covering the rectangle, at vertices[count] and the next five.
#define DEBUG_RECT(left, top, right, bottom)                                                                                               \
    DEBUG_POINT(left, top);                                                                                                                \
    DEBUG_POINT(right, top);                                                                                                               \
    DEBUG_POINT(right, bottom);                                                                                                            \
    DEBUG_POINT(left, top);                                                                                                                \
    DEBUG_POINT(right, bottom);                                                                                                            \
    DEBUG_POINT(left, bottom)

void PC_NATIVE_DEBUG_STATE::UpdateGeometry() {
    i32 count = 0;
    DEBUG_RECT(left + 1, top + 1, right, bottom);
    DEBUG_RECT(left, top, right - 1, bottom - 1);
    DEBUG_RECT(left + 1, top + 1, right - 1, bottom - 1);
    for (i32 i = 0; i < 6; i++) {
        vertices[i].colour = current_header->low_colour;
    }
    for (i32 i = 6; i < 12; i++) {
        vertices[i].colour = current_header->high_colour;
    }
    for (i32 i = 12; i < 18; i++) {
        vertices[i].colour = current_header->face_colour;
    }
    DEBUG_RECT(left + 5, top + 15, (right - 5) - 1, (bottom - 40) - 1);
    DEBUG_RECT((left + 5) + 1, (top + 15) + 1, right - 5, bottom - 40);
    DEBUG_RECT((left + 5) + 1, (top + 15) + 1, (right - 5) - 1, (bottom - 40) - 1);
    for (i32 i = 18; i < 24; i++) {
        vertices[i].colour = current_header->low_colour;
    }
    for (i32 i = 24; i < 30; i++) {
        vertices[i].colour = current_header->high_colour;
    }
    for (i32 i = 30; i < 36; i++) {
        vertices[i].colour = current_header->inner_colour;
    }
    DEBUG_RECT((left + 5) + 1, (bottom - 35) + 1, right - 5, bottom - 5);
    DEBUG_RECT(left + 5, bottom - 35, (right - 5) - 1, (bottom - 5) - 1);
    DEBUG_RECT((left + 5) + 1, (bottom - 35) + 1, (right - 5) - 1, (bottom - 5) - 1);
    for (i32 i = 36; i < 42; i++) {
        vertices[i].colour = current_header->high_colour;
    }
    for (i32 i = 42; i < 48; i++) {
        vertices[i].colour = current_header->low_colour;
    }
    for (i32 i = 48; i < 54; i++) {
        vertices[i].colour = current_header->inner_colour;
    }
}

PC_NATIVE_DEBUG_STATE::PC_NATIVE_DEBUG_STATE() {
    enabled = 1;
    write_log = 0;
    cursor_x = 0;
    cursor_y = 0;
    line_count = 0;
    log_file = 0;
}

PC_NATIVE_DEBUG_STATE::~PC_NATIVE_DEBUG_STATE() {
    Shutdown();
}

void PC_NATIVE_DEBUG_STATE::Initialize() {
    initialised = 1;
    left = top = 100.0f;
    right = 600.0f;
    bottom = 500.0f;
    InitializeHeader();
    current_header = &header;
    UpdateGeometry();
    if (write_log) {
        char path[1024];
        static const char log_name[12] = "Log.txt";
        sprintf(path, log_name);
        log_file = NuFileOpen(path, 1);
        if (log_file) {
            NuFileWriteString(log_file, "-- Log Started --\n\n");
        }
    }
}

/* Two uncalled copies of the SDK's NuFabs (nufloat.h). */
extern "C" f32 PCNativeDebugFabs(f32 value) {
    return fabs((f64)value);
}

extern "C" f32 PCNativeDebugNuFabs(f32 value) {
    return fabs((f64)value);
}
