#include "nu2api/nufile/nufile.h"
#include "nu2api/wavreader.h"
#include <string.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

extern "C" void PCDecoderDiagnosticNoOp(...) {
}

WavReader::WavReader(void) {
    file = NULL;
}

WavReader::~WavReader(void) {
    if (file != NULL) {
        CloseHandle(file);
        file = NULL;
    }
}

HRESULT WavReader::Unknown08(u32 unused0, u32 unused1) {
    return E_FAIL;
}

WAVEFORMATEX *WavReader::GetFormat(void) {
    return &format;
}

i32 WavReader::GetSize(void) {
    if (file != NULL) {
        return (end_sample - first_sample) * format.nBlockAlign;
    }
    return 0;
}

HRESULT WavReader::Reset(void) {
    if (file != NULL) {
        current_sample = first_sample;
        return S_OK;
    }
    return E_FAIL;
}

HRESULT WavReader::Close(void) {
    if (file != NULL) {
        CloseHandle(file);
        file = NULL;
        return S_OK;
    }
    return E_FAIL;
}

i32 WavReader::SeekTime(f32 time) {
    i32 sample = (i32)((f32)(format.nAvgBytesPerSec / format.nBlockAlign) * time);
    current_sample = sample;
    current_sample = first_sample > (end_sample < current_sample ? end_sample : current_sample)
                         ? first_sample
                         : (end_sample < current_sample ? end_sample : current_sample);
    return current_sample * format.nBlockAlign;
}

/* Uncalled. SetFilePointerEx with an optional result. */
BOOL __stdcall WavReaderSetFilePointer(HANDLE file, LARGE_INTEGER distance, LARGE_INTEGER *new_position, DWORD method) {
    BOOL result = SetFilePointerEx(file, distance, &distance, method);
    if (new_position != NULL) {
        *new_position = distance;
    }
    return result;
}

u32 WavReader::FourCc(const char *text) {
    return ((u32)(i32)text[3] << 24) | ((u32)(i32)text[2] << 16) | ((u32)(i32)text[1] << 8) | (u32)(i32)text[0];
}

i32 WavReader::FindChunk(HANDLE input, const char *name, PC_WAVE_CHUNK *chunk) {
    u32 wanted = FourCc(name);
    DWORD bytes;
    LARGE_INTEGER move;
    LARGE_INTEGER position;
    while (ReadFile(input, chunk, 8, &bytes, NULL) && bytes == 8) {
        if (chunk->kind == wanted) {
            move.QuadPart = 0;
            SetFilePointerEx(input, move, &position, FILE_CURRENT);
            chunk->offset = (i32)(position.LowPart - (u32)base_position);
            return 1;
        }
        move.QuadPart = chunk->bytes;
        if (SetFilePointerEx(input, move, &position, FILE_CURRENT) == -1) {
            return 0;
        }
    }
    return 0;
}

i32 WavReader::SkipChunk(HANDLE input, const PC_WAVE_CHUNK *chunk) {
    LARGE_INTEGER move;
    LARGE_INTEGER position;
    move.QuadPart = base_position + (i64)(u32)chunk->offset + chunk->bytes;
    return SetFilePointerEx(input, move, &position, FILE_BEGIN) != -1;
}

HRESULT WavReader::Open(NUDATHDR *header, char *path, WAVEFORMATEX *output) {
    file = NULL;
    base_position = 0;
    i32 archive_size;
    LARGE_INTEGER move;
    LARGE_INTEGER position;
    if (header != NULL) {
        if (NuDatGetFileInfo(header, path, &base_position, &archive_size)) {
            file = CreateFileA(header->name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (file != INVALID_HANDLE_VALUE) {
                move.QuadPart = base_position;
                SetFilePointerEx(file, move, &position, FILE_BEGIN);
            } else {
                PCDecoderDiagnosticNoOp(header->name);
            }
        }
    } else {
        PCDecoderDiagnosticNoOp(path);
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0x08000001, NULL);
    }
    if (file != INVALID_HANDLE_VALUE) {
        struct {
            u32 riff;
            u32 bytes;
            u32 wave;
        } riff;

        DWORD bytes;
        PC_WAVE_CHUNK chunk;
        if (!ReadFile(file, &riff, 12, &bytes, NULL) || bytes != 12 || riff.riff != 0x46464952 || riff.wave != 0x45564157) {
            goto fail;
        }
        if (!FindChunk(file, "fmt ", &chunk) || chunk.bytes < 16) {
            goto fail;
        }
        memset(&format, 0, sizeof(format));
        if (!ReadFile(file, &format, 16, &bytes, NULL) || bytes != 16) {
            goto fail;
        }
        format.cbSize = 0;
        if (output != NULL) {
            *output = format;
        }
        if (format.wFormatTag != 1) {
            goto fail;
        }
        SkipChunk(file, &chunk);
        if (!FindChunk(file, "data", &chunk)) {
            goto fail;
        }
        data_offset = chunk.offset;
        data_bytes = chunk.bytes;
        if (data_bytes == 0) {
            goto fail;
        }
        current_sample = first_sample = 0;
        end_sample = (i32)data_bytes / format.nBlockAlign - 1;
        return S_OK;
    fail:
        CloseHandle(file);
        file = NULL;
        return E_FAIL;
    }
    PCDecoderDiagnosticNoOp(path);
    return E_FAIL;
}

HRESULT WavReader::Read(void *output, u32 requested, u32 *read_count) {
    if (file != NULL) {
        i32 count = requested / format.nBlockAlign;
        if (count >= end_sample - current_sample) {
            count = end_sample - current_sample;
        }
        i32 offset = current_sample * format.nBlockAlign;
        i32 amount = count * format.nBlockAlign;
        if ((u32)amount != requested) {
            PCDecoderDiagnosticNoOp();
            PCDecoderDiagnosticNoOp(requested, amount);
        }
        LARGE_INTEGER move;
        LARGE_INTEGER position;
        move.QuadPart = base_position + (i64)offset + data_offset;
        DWORD bytes;
        if (SetFilePointerEx(file, move, &position, FILE_BEGIN)) {
            if (ReadFile(file, output, amount, &bytes, NULL) && (u32)amount == bytes) {
                if (read_count != NULL) {
                    *read_count = bytes;
                }
                current_sample += count;
                return S_OK;
            }
            PCDecoderDiagnosticNoOp();
            PCDecoderDiagnosticNoOp(amount);
            PCDecoderDiagnosticNoOp(bytes);
            PCDecoderDiagnosticNoOp(requested);
        } else {
            PCDecoderDiagnosticNoOp();
            PCDecoderDiagnosticNoOp(offset);
            PCDecoderDiagnosticNoOp(data_offset);
            PCDecoderDiagnosticNoOp(GetSize());
        }
    }
    if (read_count != NULL) {
        *read_count = 0;
    }
    return E_FAIL;
}
