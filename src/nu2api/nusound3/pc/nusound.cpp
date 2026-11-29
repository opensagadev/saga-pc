#include "decomp.h"
#include "gameapi/edtools/edui.h"
#include "globals.h"
#include "legoapi/render/core/gameliball.h"
#include "nu2api/huffdecode.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nucore/nuapi.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numusic_gen.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/wavreader.h"
/* vorbisfile.h's static seek callback (the OV_CALLBACKS tables use it): each unit including the header carries
 * its own copy; this one is named apart from the other units' copies. */
// NOLINTNEXTLINE(readability-identifier-naming): vorbisfile.h names the static
#define _ov_header_fseek_wrap NusoundOvHeaderFseekWrap
#include "vorbis/vorbisfile.h"
#undef _ov_header_fseek_wrap
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <stdarg.h>
#include <string.h>

static i32 PCSoundLoopVoiceCount = 0;
static i32 PCSoundOneShotVoiceCount = 0;
extern "C" {
    /* The sound error report; callers pass a path, an index, an HRESULT or nothing. Its print is compiled out of the shipped build; what is
     * left stores through a pointer to its own local, which emits nothing but keeps every call. */
    void PCSoundFailure(...) {
        i32 length;
        i32 *out = &length;
        *out = 0;
    }

    HANDLE PCSoundMixEvent = 0;
    HANDLE PCSoundSampleWorkerHandle = 0;
    volatile u8 PCSoundSampleWorkerStop = 0;
    NUDATHDR *NuSoundDat = 0;
    PC_SOUND_COMMIT *PCSoundCommitTarget = 0;
    NUMTX *NuSound3Listener = 0;
    i32 NuSound3SfxLoading = 0;
}
static i32 PCSoundUpdateClock = 0;
extern "C" {
    CRITICAL_SECTION SoundSampleCriticalSection = {0};
}
static SFX_FILE_INFO *PCStereoSampleMetadata = 0;
extern "C" {
    CRITICAL_SECTION SoundVoiceCriticalSection = {0};
}
static i32 SoundSampleCount = 0;
extern "C" {
    void *PCSoundMixSource = 0;
    i32 PCSoundMixSampleCount = 0;
    void *PCSoundMixDestination = 0;
    i32 PCStereoChannel0A = 0;
    i32 PCSoundSampleLimit = 0;
}
SoundQueue *NuSound3StereoStreams[2] = {0};
extern "C" {
    i32 PCSoundStorageLockReady = 0;
    i32 PCSoundStartedOneShotCount = 0;
    i32 PCSoundStartedLoopCount = 0;
    i32 PCSoundUpdatedLoopCount = 0;
}

extern "C" void PCSoundAlreadyPlayingHook(...) {
}

extern "C" void fun_00696aa0(void) {
}

extern "C" void NuSound3FlushLoops(void) {
}

extern "C" void fun_006987d0(void) {
}

extern "C" void fun_006987e0(void) {
}

extern "C" void fun_00698800(void) {
}

extern "C" void fun_00698810(void) {
}

extern "C" void NuSound3SetDPL(i32 mode, i32 unused) {
}

extern "C" void fun_00698850(void) {
}

extern "C" void fun_00698860(void) {
}

extern "C" void fun_00698870(void) {
}

extern "C" void fun_00698880(void) {
}

extern "C" void fun_00698890(void) {
}

extern "C" void fun_006988a0(void) {
}

extern "C" void fun_006988b0(void) {
}

extern "C" void fun_006988f0(void) {
}

extern "C" {
    static i32 PCSoundVolumeMultiplier = 0x4000;
}

extern "C" {
    extern const GUID SoundVoice3DBufferIID = {
        0x279afa86,
        0x4981,
        0x11ce,
        {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60},
    };
    extern const IID PCSoundListenerIID = {0x279afa84, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
}
extern "C" i32 PCSampleLoadEnabled;
extern "C" i32 PCSoundSampleLimit;
extern "C" const GUID PCSampleBufferAlgorithm;
extern "C" char *PCSampleFilenameExtension;
extern "C" {
    extern const GUID PCSampleBufferAlgorithm = {0x00000000, 0x0000, 0x0000, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};
}
extern "C" f32 NuSound3VolumeTable[0x4000];
extern "C" i32 NuSound3VolumeOffset;

extern "C" {
    i32 NuSound3Initialized = 0;
}

extern "C" void NuSound3ResumeAfterFocus(void) {
    if (NuSound3Initialized != 0) {
        NuSound3StereoStreams[0]->CancelPause();
        NuSound3StereoStreams[1]->CancelPause();
    }
}

extern "C" {
    f32 NuSound3VolumeTable[0x4000] = {0};

    f32 PCSoundVolumeLookup(i32 index) {
        /* Checks only the upper bound; keeps its negative-index behavior. */
        if (index > 0x3fff) {
            index = 0;
        }

        return NuSound3VolumeTable[index];
    }

    i32 SoundVoiceVolumeOffset = -300;

    HRESULT PCSoundSetRawVolume(IDirectSoundBuffer *buffer, i32 volume) {
        volume += SoundVoiceVolumeOffset;
        volume = volume > 0 ? 0 : volume;
        if (volume < -10000) {
            volume = -10000;
        }

        return buffer->vtable->set_volume(buffer, volume);
    }

    HRESULT PCSoundSetLinearVolume(IDirectSoundBuffer *buffer, f32 volume) {
        i32 raw_volume = (i32)volume + SoundVoiceVolumeOffset;

        raw_volume = raw_volume > 0 ? 0 : raw_volume;
        if (raw_volume < -10000) {
            raw_volume = -10000;
        }

        return buffer->vtable->set_volume(buffer, raw_volume);
    }
}

void SoundVoiceManagerPC::SetOptionD14(u8 mode) {
    option_d14 = mode;
}

IDirectSound8 *SoundVoiceManagerPC::GetFactory(void) {
    return factory;
}

extern "C" void NuSound3SetListener(NUMTX *listener) {
    NuSound3Listener = listener;
}

extern "C" NUMTX *NuSound3GetListener(void) {
    extern NUMTX *NuSound3Listener;

    return NuSound3Listener != NULL ? NuSound3Listener : &global_camera.mtx;
}

/* A voice's playback frequency: the pitch parameter is 4.12 fixed point, scaled from the sample rate to 48 kHz. */
static i32 PCSoundVoiceFrequency(i32 parameter, i32 sample_frequency) {
    return abs(parameter) * sample_frequency / 4096 * 48 / (sample_frequency / 1000);
}

extern "C" {
    CRITICAL_SECTION PCSoundStorageLock = {0};
}

SoundVoiceManagerPC::SoundVoiceManagerPC() {
    memset(this, 0, sizeof(*this));
    if (PCSoundStorageLockReady == 0) {
        InitializeCriticalSection(&PCSoundStorageLock);
        PCSoundStorageLockReady = 1;
    }
}

void SoundVoiceManagerPC::UnloadSample(i32 index) {
    EnterCriticalSection(&SoundVoiceCriticalSection);
    if (samples[index].buffer != NULL) {
        samples[index].buffer->vtable->release(samples[index].buffer);
        samples[index].buffer = NULL;
    }
    samples[index].buffer = NULL;
    samples[index].valid_byte = 0;
    LeaveCriticalSection(&SoundVoiceCriticalSection);
}

// Plain .bss: VC8 drops the constructor's memset only for an object it knows is zero-filled.
SoundVoiceManagerPC SoundVoiceManager;

void SoundVoiceManagerPC::Init(i32 unused, u8 option5_value, u8 option6_value) {
    option5 = option5_value;
    option6 = option6_value;
    if (FAILED(DirectSoundCreate8(NULL, &factory, NULL))) {
        return;
    }
    factory->vtable->set_cooperative_level(factory, PCInputInstance, 2);
    caps.size = sizeof(caps);
    factory->vtable->get_caps(factory, &caps);
    factory->vtable->get_speaker_config(factory, &speaker_config);
    memset(&primary_desc, 0, sizeof(primary_desc));
    primary_desc.size = sizeof(primary_desc);
    primary_desc.bytes = 0;
    primary_desc.format = NULL;
    primary_desc.flags = 0x11;
    factory->vtable->create_sound_buffer(factory, &primary_desc, &primary_buffer, NULL);
    if (primary_buffer != NULL) {
        WAVEFORMATEX format;
        format.wFormatTag = 1;
        format.nChannels = 2;
        format.wBitsPerSample = 16;
        format.nSamplesPerSec = 44100;
        format.nBlockAlign = 4;
        format.nAvgBytesPerSec = 176400;
        format.cbSize = 0;
        primary_buffer->vtable->set_format(primary_buffer, &format);
    }
    primary_buffer->vtable->query_interface(primary_buffer, PCSoundListenerIID, (void **)&PCSoundCommitTarget);
    if (PCSoundCommitTarget != NULL) {
        PC_SOUND_COMMIT *listener = PCSoundCommitTarget;
        listener->vtable->set_position(listener, 0, 0, 0, 1);
        listener = PCSoundCommitTarget;
        listener->vtable->set_orientation(listener, 0, 0, 1, 0, 1, 0, 1);
        listener = PCSoundCommitTarget;
        listener->vtable->set_rolloff_factor(listener, 0, 1);
        listener = PCSoundCommitTarget;
        listener->vtable->commit_deferred_settings(listener);
    }
    memset(voices, 0, sizeof(voices));
    NuSound3StereoStreams[0] = new SoundQueue(SoundVoiceManager.factory, 6);
    NuSound3StereoStreams[1] = new SoundQueue(SoundVoiceManager.factory, 6);
}

extern "C" {
    const char *PCSoundOggExtension = ".ogg";
}

void SoundVoiceManagerPC::SetSampleName(const char *name, i32 sample_index) {
    i32 name_length;

    this->samples[sample_index].valid_byte = 1;
    NuStrCpy(this->samples[sample_index].file_name, name);
    NuStrLwr(this->samples[sample_index].file_name, this->samples[sample_index].file_name);
    name_length = NuStrLen(name);
    if (name_length > 2 && this->samples[sample_index].file_name[name_length - 1] == 'l' &&
        this->samples[sample_index].file_name[name_length - 2] == '_') {
        this->samples[sample_index].file_name[name_length - 2] = '\0';
    }
    NuStrCat(this->samples[sample_index].file_name, PCSoundOggExtension);
}

extern "C" {
    i32 PCSampleLoadEnabled = 1;
}

i32 SoundVoiceManagerPC::LoadWavSample(const char *name, i32 index) {
    WavReader reader;
    WAVEFORMATEX format;
    PC_DS_BUFFER_DESC descriptor;
    char path[0x104];
    char directory[0x104];
    void *first;
    void *second;
    DWORD first_bytes;
    DWORD second_bytes;
    u32 read_bytes;
    if (PCSampleLoadEnabled == 0) {
        return -1;
    }
    if (index > PCSoundSampleLimit) {
        PCSoundAlreadyPlayingHook();
    }
    if (factory != NULL) {
        if (NuSoundDat != NULL) {
            sprintf(path, "%s", name);
        } else {
            NuFileGetCurrentDirectory(directory);
            sprintf(path, "%s%s", directory, name);
        }
        if (reader.Open(NuSoundDat, path, &format) >= 0) {
            memset(&descriptor, 0, sizeof(descriptor));
            descriptor.size = sizeof(descriptor);
            descriptor.flags = 0xb8;
            descriptor.algorithm = PCSampleBufferAlgorithm;
            descriptor.bytes = reader.GetSize();
            descriptor.format = &format;
            if (descriptor.bytes > 0x0fffffff) {
                PCSoundAlreadyPlayingHook(path, 0x0fffffff);
            }
            if (descriptor.bytes < 4) {
                PCSoundAlreadyPlayingHook(path, 4);
            }
            samples[index].frequency = format.nSamplesPerSec;
            HRESULT result = factory->vtable->create_sound_buffer(factory, &descriptor, &samples[index].buffer, NULL);
            if (result < 0) {
                PCSoundFailure(path);
                reader.Close();
                samples[index].failed_byte = 1;
                return 0;
            }
            result = samples[index].buffer->vtable->lock(samples[index].buffer, 0, descriptor.bytes, &first, &first_bytes, &second,
                                                         &second_bytes, 0);
            if (result >= 0) {
                result = reader.Read(first, first_bytes, &read_bytes);
                if (result < 0 || read_bytes != descriptor.bytes) {
                    PCSoundFailure(path);
                    samples[index].failed_byte = 1;
                }
                samples[index].buffer->vtable->unlock(samples[index].buffer, first, first_bytes, second, second_bytes);
                reader.Close();
                samples[index].valid_byte = 1;
                return 1;
            }
            PCSoundFailure(path);
            reader.Close();
        }
    }
    samples[index].failed_byte = 1;
    return 0;
}

extern "C" {
    char *PCSampleFilenameExtension = ".wav";
}

void SoundVoiceManagerPC::LoadSample(const char *name, i32 index) {
    if (NuStrICmp(".wav", PCSampleFilenameExtension) == 0) {
        LoadWavSample(name, index);
    } else {
        PCSoundAlreadyPlayingHook(PCSampleFilenameExtension);
    }
}

/* Uncalled: starts a loaded sample's own buffer, looping or once. */
void SoundVoiceManagerPC::PlaySample(i32 sample_index, u8 loop) {
    u32 flags = 0;
    if (loop) {
        flags = 1;
    }
    SoundSamplePC *sample = &samples[sample_index];
    sample->buffer->vtable->play(sample->buffer, 0, 0, flags);
}

u8 SoundVoiceManagerPC::IsSampleValid(i32 sample_index) {
    if (samples != NULL) {
        return samples[sample_index].valid_byte;
    }
    return 0;
}

u8 SoundVoiceManagerPC::IsSampleFailed(i32 sample_index) {
    if (samples != NULL) {
        return samples[sample_index].failed_byte;
    }
    return 0;
}

void SoundVoiceManagerPC::ClearSamples(void) {
    i32 i;
    EnterCriticalSection(&SoundSampleCriticalSection);
    for (i = 0; i < 64; ++i) {
        if (voices[i].voice != NULL) {
            voices[i].voice->vtable->release(voices[i].voice);
            voices[i].voice = NULL;
        }
    }
    for (i = 0; i < PCSoundSampleLimit; ++i) {
        if (samples[i].buffer != NULL) {
            samples[i].buffer->vtable->release(samples[i].buffer);
            samples[i].buffer = NULL;
        }
        samples[i].valid_byte = 0;
        samples[i].failed_byte = 0;
    }
    active_count = 0;
    state_000 = 0;
    LeaveCriticalSection(&SoundSampleCriticalSection);
}

i32 SoundVoiceManagerPC::AllocateVoice(i32 sample_id, i32 bank) {
    i32 first_voice;
    i32 last_voice;
    i32 voice_id;
    HRESULT result;

    if (factory == NULL) {
        return -1;
    }
    if (SoundVoiceEnabledGate == 0) {
        return -1;
    }
    if (samples == NULL) {
        return -1;
    }
    if (samples[sample_id].valid_byte == 0) {
        return -1;
    }

    if (bank) {
        first_voice = 32;
        last_voice = 64;
    } else {
        first_voice = 0;
        last_voice = 32;
    }
    for (voice_id = first_voice; voice_id < last_voice; ++voice_id) {
        if (voices[voice_id].voice == NULL) {
            result = E_FAIL;
            EnterCriticalSection(&SoundVoiceCriticalSection);
            if (samples[sample_id].buffer != NULL) {
                result = factory->vtable->duplicate_sound_buffer(factory, samples[sample_id].buffer, &voices[voice_id].voice);
            }
            LeaveCriticalSection(&SoundVoiceCriticalSection);
            if (result >= 0) {
                /* PC stores the sample-table index here; the second argument selects a voice bank. */
                voices[voice_id].sample_id = sample_id;
                voices[voice_id].sample = &samples[sample_id];
                ++active_count;
                return voice_id;
            }
            PCSoundFailure();
            return -1;
        }
    }
    return -1;
}

void SoundVoiceManagerPC::SetVoice(i32 voice_id, i32 spatial, f32 volume, i32 parameter) {
    IDirectSoundBuffer *voice = voices[voice_id].voice;
    i32 volume_level;
    i32 status;
    i32 sample_frequency;
    i32 frequency;
    HRESULT result;

    if (voice == NULL) {
        return;
    }

    voices[voice_id].is_spatial = 0;
    if ((u8)spatial != 0) {
        voices[voice_id].is_spatial = 1;
    }

    volume_level = (i32)volume + SoundVoiceVolumeOffset;
    volume_level = volume_level > 0 ? 0 : volume_level;
    if (volume_level < -10000) {
        volume_level = -10000;
    }
    result = voice->vtable->set_volume(voice, volume_level);
    if (result < 0) {
        PCSoundFailure(result);
    }

    voices[voice_id].parameter = parameter;
    sample_frequency = samples[voices[voice_id].sample_id].frequency;
    frequency = PCSoundVoiceFrequency(parameter, sample_frequency);
    voices[voice_id].voice->vtable->set_frequency(voices[voice_id].voice, (DWORD)frequency);

    voices[voice_id].voice->vtable->get_status(voices[voice_id].voice, (DWORD *)&status);
    if ((status & 1) == 0) {
        voices[voice_id].voice->vtable->play(voices[voice_id].voice, 0, 0, voices[voice_id].is_spatial);
    } else {
        PCSoundAlreadyPlayingHook();
    }
}

void SoundVoiceManagerPC::StopVoice(i32 voice_id) {
    if (voices[voice_id].voice != NULL) {
        if (voices[voice_id].aux != NULL) {
            voices[voice_id].aux->vtable->release(voices[voice_id].aux);
        }
        voices[voice_id].voice->vtable->stop(voices[voice_id].voice);
        voices[voice_id].voice->vtable->release(voices[voice_id].voice);
        voices[voice_id].voice = NULL;
        voices[voice_id].aux = NULL;
        --active_count;
    }
    memset(&voices[voice_id], 0, sizeof(voices[voice_id]));
}

extern "C" {
    // PC NuSound3 state and loop-hold conversion constants.
    i32 NuSound3LoopHoldTime = 133;
}

void SoundVoiceManagerPC::StartFade(i32 voice_id, i32 sound_key, i32, f32 unknown_1c, f32 unknown_20, i32 volume_index) {
    voices[voice_id].fade_start = unknown_1c;
    voices[voice_id].fade_end = unknown_20;
    voices[voice_id].sound_key = sound_key;
    voices[voice_id].volume_index = volume_index;
    voices[voice_id].start_clock = PCSoundUpdateClock;
    voices[voice_id].fading = 1;
    voices[voice_id].hold_time = NuSound3LoopHoldTime;
}

bool SoundVoiceManagerPC::FindLoopVoice(NUVEC *position, i32 sample_id, i32 *voice_id) {
    i32 index;

    if (SoundVoiceEnabledGate == 0) {
        *voice_id = -1;
        return false;
    }
    for (index = 0; index < 64; ++index) {
        if (voices[index].sample_id == sample_id && voices[index].sound_key == (i32)position && voices[index].hold_expired == 0) {
            *voice_id = index;
            return true;
        }
    }
    *voice_id = AllocateVoice(sample_id, 1);
    return false;
}

extern "C" {
    f32 nusound_fade_end = 15.0f;
    f32 nusound_fade_start = 2.0f;

    static i32 PCSoundPositionVolume(NUVEC *relative, NUVEC *position, i32 volume) {
        f32 distance_squared;
        f32 distance;
        f32 scale;

        if (NuSound3Listener == NULL) {
            NuSound3Listener = &global_camera.mtx;
        }
        if (nusound_fade_start >= nusound_fade_end) {
            nusound_fade_end = nusound_fade_start;
        }
        NuVecInvMtxTransform(relative, position, NuSound3Listener);
        distance_squared = NuVecMagSqr(relative);
        if (distance_squared > nusound_fade_end * nusound_fade_end) {
            return 0;
        }
        distance = NuFsqrt(distance_squared);
        if (distance > nusound_fade_start) {
            scale = (nusound_fade_end - distance) / (nusound_fade_end - nusound_fade_start);
        } else {
            scale = 1.0f;
        }
        return (i32)(volume * scale);
    }
}

void SoundVoiceManagerPC::Setup3DVoice(i32 voice_id, const NUVEC *position, i32 update_mode) {
    SoundVoiceSlotPC *slot = &voices[voice_id];
    DWORD update_flag = update_mode == 0;
    HRESULT result;

    if (slot->aux == NULL) {
        result = slot->voice->vtable->query_interface(slot->voice, SoundVoice3DBufferIID, (void **)&slot->aux);
        if (result < 0) {
            return;
        }
        slot->aux->vtable->set_max_distance(slot->aux, 1.0e9f, update_flag);
        slot->aux->vtable->set_min_distance(slot->aux, 1.0e9f, update_flag);
        slot->aux->vtable->set_mode(slot->aux, 1, update_flag);
    }

    slot->aux->vtable->set_position(slot->aux, position->x, position->y, position->z, update_flag);
}

void SoundVoiceManagerPC::SetVolumeTableIndex(i32 voice_id, i32 volume_index) {
    IDirectSoundBuffer *voice = voices[voice_id].voice;
    i32 table_index;
    i32 volume_level;
    HRESULT result;

    voices[voice_id].volume_index = volume_index;
    if (voice == NULL) {
        return;
    }
    table_index = volume_index;
    if (table_index > 0x3fff) {
        table_index = 0;
    }
    volume_level = (i32)NuSound3VolumeTable[table_index] + SoundVoiceVolumeOffset;
    volume_level = volume_level > 0 ? 0 : volume_level;
    if (volume_level < -10000) {
        volume_level = -10000;
    }

    result = voice->vtable->set_volume(voice, volume_level);
    if (result < 0) {
        PCSoundFailure(result);
    }
}

void SoundVoiceManagerPC::SetFrequencyParameter(i32 voice_id, i32 parameter) {
    i32 sample_frequency;
    i32 frequency;

    if (voices[voice_id].voice == NULL) {
        return;
    }
    if (parameter < 0 && voices[voice_id].parameter < 0) {
        return;
    }
    if (voices[voice_id].parameter == parameter) {
        return;
    }

    voices[voice_id].parameter = parameter;
    sample_frequency = samples[voices[voice_id].sample_id].frequency;
    frequency = PCSoundVoiceFrequency(parameter, sample_frequency);
    voices[voice_id].voice->vtable->set_frequency(voices[voice_id].voice, (DWORD)frequency);
}

extern "C" IDirectSound8 *NuFmvGetSoundFactory(void) {
    return SoundVoiceManager.factory;
}

extern "C" {

    i32 NuSound3SetReverb(i32 enable) {
        i32 previous = SoundVoiceManager.option_d14;
        SoundVoiceManager.option_d14 = enable != 0;
        return previous;
    }
}

void NuSound3SetSampleTable(SFX_FILE_INFO *info, VARIPTR *cursor, VARIPTR end) {
    char directory[0x800];
    char filename[0x800];
    i32 i;
    f32 value;
    if (PCStereoSampleMetadata == NULL) {
        SoundVoiceManager.Init(0, 0, 1);
    } else {
        SoundVoiceManager.ClearSamples();
    }
    PCStereoSampleMetadata = info;
    for (SoundSampleCount = 0; info[SoundSampleCount].index != -1; ++SoundSampleCount) {
        if (SoundSampleCount >= PCSoundSampleLimit) {
            PCSoundFailure();
            break;
        }
    }
    for (i = 0; i <= 0x3fff; ++i) {
        if (i == 0) {
            NuSound3VolumeTable[i] = -10000.0f;
        } else {
            value = (f32)(i / 16383.0);
            value = (f32)log10((f64)value);
            NuSound3VolumeTable[i] = (f32)(value * 2000.0);
        }
    }
    for (i = 0; i < SoundSampleCount; ++i) {
        NuStrLen(PCStereoSampleMetadata[i].filename);
        NuFileGetCurrentDirectory(directory);
        sprintf(filename, "%s%s", directory, PCStereoSampleMetadata[i].filename);
        if (PCStereoSampleMetadata[i].index < 0x1000) {
            SoundVoiceManager.SetSampleName(filename, i);
        }
    }
}

extern "C" {

    static DWORD WINAPI PCSoundSampleWorker(void *unused) {
        char directory[0x104];
        char filename[0x104];
        i32 i;
        u8 requested;
        u8 loaded;
        const char *name;
        do {
            WaitForSingleObject(PCSoundMixEvent, INFINITE);
            if (PCSoundSampleWorkerStop != 0) {
                break;
            }
            if (PCSoundMixDestination != NULL) {
                EnterCriticalSection(&SoundSampleCriticalSection);
                for (i = 0; i < SoundSampleCount; ++i) {
                    if (PCSoundSampleWorkerStop != 0) {
                        break;
                    }
                    requested = (((u16 *)PCSoundMixDestination)[i / 16] & (1 << (i & 15))) != 0;
                    loaded = SoundVoiceManager.samples != NULL ? SoundVoiceManager.samples[i].valid_byte : 0;
                    if (requested == loaded) {
                        continue;
                    }
                    if (requested != 0) {
                        if (SoundVoiceManager.samples != NULL && SoundVoiceManager.samples[i].failed_byte != 0) {
                            continue;
                        }
                        NuFileGetCurrentDirectory(directory);
                        sprintf(filename, "%s%s", directory, PCStereoSampleMetadata[i].filename);
                        if (PCStereoSampleMetadata[i].index < 0x1000) {
                            continue;
                        }
                        name = PCStereoSampleMetadata[i].filename;
                        SoundVoiceManager.LoadSample(name, i);
                        if (SoundVoiceManager.samples != NULL && SoundVoiceManager.samples[i].failed_byte != 0) {
                            PCSoundFailure(i);
                        }
                    } else if (PCStereoSampleMetadata[i].index >= 0x1000) {
                        SoundVoiceManager.UnloadSample(i);
                    }
                }
                LeaveCriticalSection(&SoundSampleCriticalSection);
            }
        } while (PCSoundSampleWorkerStop == 0);
        PCSoundSampleWorkerHandle = NULL;
        return 0;
    }

    i32 PCSoundInitialize(PC_SOUND_INIT_CONFIG *config) {
        VARIPTR zero;
        SoundVoiceManager.samples = (SoundSamplePC *)((config->cursor->addr + 3) & ~3u);
        config->cursor->addr = (config->cursor->addr + 3) & ~3u;
        config->cursor->addr += config->sample_capacity * sizeof(SoundSamplePC);
        if (config->cursor->addr > config->end.addr) {
            PCSoundAlreadyPlayingHook();
        }
        memset(SoundVoiceManager.samples, 0, config->sample_capacity * sizeof(SoundSamplePC));
        PCSoundSampleLimit = config->sample_capacity;
        zero.addr = 0;
        if (config->sample_table != NULL) {
            NuSound3SetSampleTable(config->sample_table, NULL, zero);
        }
        InitializeCriticalSection(&SoundVoiceCriticalSection);
        InitializeCriticalSection(&SoundSampleCriticalSection);
        PCSoundMixEvent = CreateEventA(NULL, FALSE, FALSE, "SpotManager Event");
        if (PCSoundMixEvent != NULL) {
            PCSoundSampleWorkerHandle = CreateThread(NULL, 0, PCSoundSampleWorker, NULL, CREATE_SUSPENDED, NULL);
            if (PCSoundSampleWorkerHandle == NULL) {
                PCSoundFailure();
                DeleteObject(PCSoundMixEvent);
                PCSoundMixEvent = NULL;
            }
            SetThreadPriority(PCSoundSampleWorkerHandle, THREAD_PRIORITY_LOWEST);
            ResumeThread(PCSoundSampleWorkerHandle);
        } else {
            PCSoundFailure();
        }
        NuSound3Initialized = 1;
        return 1;
    }
}

extern "C" void NuSound3ShutdownStreams(void) {
    if (NuSound3Initialized) {
        if (NuSound3StereoStreams[1] != NULL) {
            delete NuSound3StereoStreams[1];
        }
        if (NuSound3StereoStreams[0] != NULL) {
            delete NuSound3StereoStreams[0];
        }
        NuSound3StereoStreams[1] = NULL;
        NuSound3StereoStreams[0] = NULL;
        if (PCSoundMixEvent != NULL && PCSoundSampleWorkerHandle != NULL) {
            PCSoundSampleWorkerStop = 1;
            SetEvent(PCSoundMixEvent);
            while (PCSoundSampleWorkerHandle != NULL) {
                Sleep(10);
            }
            DeleteObject(PCSoundMixEvent);
            PCSoundMixEvent = NULL;
            PCSoundSampleWorkerHandle = NULL;
        }
        if (PCSoundMixDestination != NULL) {
            NuFree(PCSoundMixDestination, ".\\pc\\nusound.cpp", 0x72f);
        }
        PCSoundMixDestination = NULL;
        NuSound3Initialized = 0;
    }
}

/* Uncalled: the sound master volume, 0 to 1, as the 1.15 fixed-point multiplier of every voice volume. */
extern "C" void PCSoundSetMasterVolume(f32 volume) {
    if (volume > 1.0f) {
        volume = 1.0f;
    }
    if (volume < 0.0) {
        volume = 0.0f;
    } else if (volume > 1.0f) {
        volume = 1.0f;
    }
    PCSoundVolumeMultiplier = volume * 16384.0;
}

/* Scales a left and right volume (either may be absent) by the master volume multiplier. */
static void PCSoundScaleVolumes(i32 *left, i32 *right) {
    i32 multiplier = PCSoundVolumeMultiplier;
    if (multiplier != 0x4000) {
        if (left != NULL) {
            *left = (*left * multiplier) >> 15;
        }
        if (right != NULL) {
            *right = (*right * multiplier) >> 15;
        }
    }
}

extern "C" void PCSoundPlayUnpositioned(i32 sample_id, i32 volume_index, i32 arg3, i32 arg4, f32 arg5, i32 arg6, f32 arg7, f32 arg8,
                                        i32 arg9) {
    SoundSamplePC *sample;
    i32 scaled_volume;
    i32 voice_id;
    i32 table_index;

    if (SoundVoiceManager.samples == NULL) {
        return;
    }

    sample = &SoundVoiceManager.samples[sample_id];
    if (sample->valid_byte == 0) {
        return;
    }

    PCSoundScaleVolumes(&volume_index, NULL);
    scaled_volume = volume_index;

    voice_id = SoundVoiceManager.AllocateVoice(sample_id, 0);
    if (voice_id <= -1) {
        return;
    }

    table_index = scaled_volume;
    if (table_index > 0x3fff) {
        table_index = 0;
    }

    SoundVoiceManager.SetVoice(voice_id, 0, NuSound3VolumeTable[table_index], 0);
}

extern "C" void PCSoundPlayUnpositionedWrapper(i32 arg1, i32 arg2, i32 arg3, i32 arg4, f32 arg5, i32 arg6, f32 arg7, f32 arg8) {
    PCSoundPlayUnpositioned(arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, 0);
}

extern "C" void PCSoundPlayPositioned(NUVEC *position, i32 sample_id, i32 volume_left, i32 volume_right, i32 pitch, f32 buzz_timer,
                                      i32 rumble_strength, f32 rumble_sustain, f32 rumble_release, i32 priority) {
    NUVEC relative;
    i32 scaled_volume;
    i32 attenuated_volume;
    i32 table_index;
    i32 voice_id;

    if (SoundVoiceManager.samples == NULL) {
        return;
    }
    if (SoundVoiceManager.samples[sample_id].valid_byte == 0) {
        return;
    }
    if (position >= &nusound_special_positions[1] && position <= &nusound_special_positions[4] &&
        position->x == nusound_special_positions[0].x && position->y == nusound_special_positions[0].y &&
        position->z == nusound_special_positions[0].z) {
        return;
    }
    if (PCSoundVolumeMultiplier != 0x4000) {
        scaled_volume = (PCSoundVolumeMultiplier * volume_left) >> 15;
    } else {
        scaled_volume = volume_left;
    }
    attenuated_volume = PCSoundPositionVolume(&relative, position, scaled_volume);
    if (attenuated_volume == 0) {
        return;
    }
    voice_id = SoundVoiceManager.AllocateVoice(sample_id, 0);
    if (voice_id <= -1) {
        return;
    }
    SoundVoiceManager.Setup3DVoice(voice_id, &relative, 1);
    table_index = attenuated_volume;
    if (table_index > 0x3fff) {
        table_index = 0;
    }
    SoundVoiceManager.SetVoice(voice_id, 0, NuSound3VolumeTable[table_index], pitch);
    ++PCSoundStartedOneShotCount;
}

extern "C" void PCSoundPlayPositionedWrapper(NUVEC *position, i32 sample_id, i32 volume_left, i32 volume_right, i32 pitch, f32 buzz_timer,
                                             i32 rumble_strength, f32 rumble_sustain, f32 rumble_release) {
    PCSoundPlayPositioned(position, sample_id, volume_left, volume_right, pitch, buzz_timer, rumble_strength, rumble_sustain,
                          rumble_release, 0);
}

extern "C" void PCSoundPlayPositionedLoop(NUVEC *position, i32 sample_id, i32 volume_left, i32 volume_right, i32 pitch, f32 buzz_timer,
                                          i32 rumble_strength, f32 rumble_sustain, f32 rumble_release) {
    NUVEC relative;
    i32 scaled_volume;
    i32 attenuated_volume;
    i32 table_index;
    i32 voice_id;
    bool reused;
    SoundVoiceSlotPC *slot;

    if (SoundVoiceManager.samples == NULL) {
        return;
    }
    if (SoundVoiceManager.samples[sample_id].valid_byte == 0) {
        return;
    }
    if (position >= &nusound_special_positions[1] && position <= &nusound_special_positions[4] &&
        position->x == nusound_special_positions[0].x && position->y == nusound_special_positions[0].y &&
        position->z == nusound_special_positions[0].z) {
        return;
    }
    if (PCSoundVolumeMultiplier != 0x4000) {
        scaled_volume = (PCSoundVolumeMultiplier * volume_left) >> 15;
    } else {
        scaled_volume = volume_left;
    }
    attenuated_volume = PCSoundPositionVolume(&relative, position, scaled_volume);
    if (attenuated_volume == 0) {
        return;
    }
    reused = SoundVoiceManager.FindLoopVoice(position, sample_id, &voice_id);
    if (voice_id <= -1) {
        return;
    }
    slot = &SoundVoiceManager.voices[voice_id];
    slot->start_clock = PCSoundUpdateClock;
    slot->fade_start = nusound_fade_start;
    slot->fade_end = nusound_fade_end;
    slot->sound_key = (i32)position;
    slot->fading = 1;
    slot->volume_index = scaled_volume;
    slot->hold_time = NuSound3LoopHoldTime;
    if (!reused) {
        SoundVoiceManager.Setup3DVoice(voice_id, &relative, 1);
        table_index = attenuated_volume;
        if (table_index > 0x3fff) {
            table_index = 0;
        }
        SoundVoiceManager.SetVoice(voice_id, 1, NuSound3VolumeTable[table_index], pitch);
        ++PCSoundStartedLoopCount;
    } else {
        SoundVoiceManager.Setup3DVoice(voice_id, &relative, 0);
        SoundVoiceManager.SetVolumeTableIndex(voice_id, attenuated_volume);
        SoundVoiceManager.SetFrequencyParameter(voice_id, pitch);
        ++PCSoundUpdatedLoopCount;
    }
}

extern "C" void NuSound3StopStereoStream(i32 index) {
    if (index != 0) {
        index = 1;
    }
    NuSound3StereoStreams[index]->Stop();
}

extern "C" void NuSound3ResumeStereoStream(i32 index) {
    if (index != 0) {
        index = 1;
    }
    NuSound3StereoStreams[index]->Resume();
}

extern "C" void NuSound3PauseStereoStream(i32 index) {
    if (index != 0) {
        index = 1;
    }
    NuSound3StereoStreams[index]->Pause();
}

extern "C" {
    i32 NuSound3VolumeOffset = -300;
}

extern "C" i32 NuSound3SetStreamVolume(i32 index, i32 volume) {
    if (index != 0) {
        index = 1;
    }
    if (volume > 0x3fff) {
        volume = 0;
    }
    i32 level = (i32)NuSound3VolumeTable[volume] + NuSound3VolumeOffset;
    if (level < -10000) {
        level = -10000;
    }
    return NuSound3StereoStreams[index]->SetVolume(level);
}

extern "C" void fun_006984b0(void) {
}

extern "C" i32 NuSound3GetStereoStreamStatus(i32 index) {
    if (index != 0) {
        index = 1;
    }
    return NuSound3StereoStreams[index]->GetStatus();
}

extern "C" {
    i32 PCStereoChannel1A = 2;
}

extern "C" i32 NuSoundGetStereoStreamStatus(i32 stream) {
    if (stream == 0) {
        return NuSound3GetStereoStreamStatus(PCStereoChannel0A);
    }
    return NuSound3GetStereoStreamStatus(PCStereoChannel1A);
}

extern "C" {
    i32 PCStereoChannel0B = 1;
    i32 PCStereoChannel1B = 3;
}

extern "C" void PCStereoStartPacket(PC_STEREO_PLAY_PACKET *packet) {
    i32 channel_a;
    i32 channel_b;
    if (packet->stream_index != 0) {
        channel_a = PCStereoChannel1A;
        channel_b = PCStereoChannel1B;
    } else {
        channel_a = PCStereoChannel0A;
        channel_b = PCStereoChannel0B;
    }
    if (packet->last_sample == -1) {
        packet->last_sample = packet->first_sample + 1;
    }
    if (channel_a != -1 && channel_b != -1) {
        i32 flags = 0;
        if (packet->option9_mode == 0) {
            flags = 2;
        }
        if (PCStereoSampleMetadata != NULL && PCStereoSampleMetadata[packet->first_sample].static_sample == 0) {
            flags |= 1;
        }
        NuSound3StereoStreams[packet->stream_index]->Stop();
        NuSound3StereoStreams[packet->stream_index]->SetStreamFile(SoundVoiceManager.samples[packet->first_sample].file_name,
                                                                   packet->start_offset);
        NuSound3StereoStreams[packet->stream_index]->SetStreamFlags(flags);
    }
}

extern "C" {

    void fun_006985e0(void) {
        PCSoundAlreadyPlayingHook();
    }

    void fun_006985f0(void) {
        PCSoundAlreadyPlayingHook();
    }
}

extern "C" i32 fun_00698600(void) {
    return 1;
}

extern "C" {

    i32 fun_00698610(void) {
        PCSoundAlreadyPlayingHook();
        return 0;
    }
}

extern "C" i32 fun_00698630(void) {
    return 0;
}

extern "C" i32 fun_00698640(void) {
    return 0;
}

extern "C" i32 fun_00698650(void) {
    return 0;
}

extern "C" i32 fun_00698660(void) {
    return 1;
}

extern "C" i32 fun_00698670(void) {
    return 1;
}

extern "C" i32 fun_006986a0(void) {
    return 1;
}

extern "C" i32 fun_006986b0(void) {
    return 1;
}

extern "C" i32 fun_006986c0(void) {
    return 1;
}

extern "C" {

    void NuSound3SetDat(NUDATHDR *header) {
        NuSoundDat = header;
    }
}

extern "C" void fun_006986e0(void) {
}

extern "C" void fun_006986f0(void) {
}

extern "C" void fun_00698700(void) {
}

void NuSound3SetRequestTable(u16 *request_bits, i32 short_count) {
    SAGA_SOUND_SETTER_BEGIN();
    if (PCSoundMixSampleCount != short_count) {
        if (PCSoundMixDestination != NULL) {
            PCSoundAlreadyPlayingHook();
        }
        PCSoundMixDestination = (u16 *)NuAlloc(short_count * 2, ".\\pc\\nusound.cpp", 0x8c4);
        memset(PCSoundMixDestination, 0, short_count * 2);
    }
    PCSoundMixSampleCount = short_count;
    PCSoundMixSource = request_bits;
    SAGA_SOUND_SETTER_END(request_bits, short_count, PCSoundMixDestination);
}

extern "C" {

    void fun_006987b0(void) {
        PCSoundAlreadyPlayingHook();
    }

    void fun_006987c0(void) {
        PCSoundAlreadyPlayingHook();
    }

    void fun_006987f0(void) {
        PCSoundAlreadyPlayingHook();
    }

    void fun_00698830(void) {
        PCSoundAlreadyPlayingHook();
    }

    void fun_00698840(void) {
        PCSoundAlreadyPlayingHook();
    }

    void fun_006988c0(void) {
        PCSoundAlreadyPlayingHook();
    }

    i32 fun_006988d0(void) {
        PCSoundAlreadyPlayingHook();
        return 0;
    }

    i32 fun_006988e0(void) {
        PCSoundAlreadyPlayingHook();
        return 0;
    }

    void NuSound3AddRumble(void *pad, f32 strength, i32 duration, f32 priority, f32 buzz) {
    }

    void NuSound3StopRumble(void) {
    }

    void NuSound3UpdateRumble(f32 frame_time) {
    }

    void NuSound3SetRumblePads(void *pad_0, void *pad1) {
    }

    i32 fun_00698940(void) {
        return 1;
    }

    i32 fun_00698950(void) {
        return 1;
    }

    i32 fun_00698960(void) {
        return 1;
    }

    i32 fun_00698970(void) {
        return 0;
    }

    i32 fun_00698980(void) {
        return 0;
    }

    i32 NuSound3LoadingSfx(void) {
        return NuSound3SfxLoading != 0;
    }
}

extern "C" void PCSoundStopStereoChannel(i32 channel) {
    char message[64];
    sprintf(message, ">>> NuSoundStopStereo %d", channel);
    SoundQueue *stream = NuSound3StereoStreams[0];
    if (channel != PCStereoChannel0A) {
        stream = NuSound3StereoStreams[1];
    }
    stream->Stop();
}

extern "C" {

    void NuSound3SetLoopHoldTime(f32 time) {
        NuSound3LoopHoldTime = (i32)(time * 1000.0);
    }
}

/* A bare return that reads neither argument. */
extern "C" void NuSound3ClearLoopHold(NUVEC *position, i32 mode) {
}

extern "C" void fun_00698a30(void) {
}

extern "C" void NuSound3GetStreamInfo(i32 stream_index, void *info) {
}

extern "C" i32 NuStreamGetStatusText(i32 stream, i32 alternate, char *text, i32 size) {
    i32 status;
    if (alternate) {
        stream += 0x18;
    }
    if (stream != 0) {
        stream = 1;
    }
    status = NuSound3StereoStreams[stream]->GetStatus();
    if (status == 0) {
        NuStrNCpy(text, "Free", size);
        return 1;
    }
    if (status == 1) {
        NuStrNCpy(text, "Playing", size);
        return 2;
    }
    if (status == 2) {
        NuStrNCpy(text, "Busy", size);
        return 2;
    }
    NuStrNCpy(text, "unknown status", size);
    return 2;
}

extern "C" i32 fun_00698b00(void) {
    return 0;
}

extern "C" i32 fun_00698b10(void) {
    return 0;
}

extern "C" i32 fun_00698b20(void) {
    return 0;
}

extern "C" i32 fun_00698b30(void) {
    return 0;
}

extern "C" i32 fun_00698b40(void) {
    return 0;
}

extern "C" i32 fun_00698b50(void) {
    return 0;
}

extern "C" void NuSound3DestroyStereoStreams(void) {
    NuSound3StereoStreams[0]->~SoundQueue();
    NuSound3StereoStreams[1]->~SoundQueue();
}

void SoundVoiceManagerPC::StopAllVoices(void) {
    SoundVoiceSlotPC *slot = voices;
    i32 count = 64;

    do {
        if (slot->voice != NULL) {
            if (slot->aux != NULL) {
                slot->aux->vtable->release(slot->aux);
            }
            slot->voice->vtable->stop(slot->voice);
            slot->voice->vtable->release(slot->voice);
            slot->voice = NULL;
            slot->aux = NULL;
            --active_count;
        }
        memset(slot, 0, sizeof(*slot));
        ++slot;
        --count;
    } while (count != 0);
}

void SoundVoiceManagerPC::UpdateVoices(void) {
    i32 voice_id;
    DWORD status;

    PCSoundLoopVoiceCount = 0;
    PCSoundOneShotVoiceCount = 0;
    PCSoundUpdateClock = (i32)(timeGetTime() & 0x7fffffff);

    for (voice_id = 32; voice_id < 64; ++voice_id) {
        if (voices[voice_id].voice != NULL) {
            ++PCSoundLoopVoiceCount;
            voices[voice_id].voice->vtable->get_status(voices[voice_id].voice, &status);
            if (voices[voice_id].sound_key != 0 && (status & 4) != 0) {
                i32 elapsed = (i32)((u32)PCSoundUpdateClock - (u32)voices[voice_id].start_clock);
                if (elapsed < 0) {
                    elapsed = (i32)((u32)elapsed - 0x80000000u);
                }
                voices[voice_id].hold_expired = elapsed > voices[voice_id].hold_time;
                if (voices[voice_id].hold_expired != 0) {
                    LONG volume = 0;
                    voices[voice_id].voice->vtable->get_volume(voices[voice_id].voice, &volume);
                    volume += (i32)(nuapi.frame_time * -3500.0);
                    if (volume < -7000) {
                        StopVoice(voice_id);
                    } else {
                        PCSoundSetRawVolume(voices[voice_id].voice, volume);
                    }
                }
                voices[voice_id].fading = 0;
            }
        }
    }

    for (voice_id = 0; voice_id < 32; ++voice_id) {
        if (voices[voice_id].voice != NULL) {
            ++PCSoundOneShotVoiceCount;
            voices[voice_id].voice->vtable->get_status(voices[voice_id].voice, &status);
            if ((status & 1) == 0) {
                StopVoice(voice_id);
            }
        }
    }
}

extern "C" void PCSoundMixCopy(i32 signal) {
    if (PCSoundMixDestination != NULL) {
        if (PCSoundMixSource != NULL && PCSoundMixSampleCount != 0) {
            memcpy(PCSoundMixDestination, PCSoundMixSource, (u32)PCSoundMixSampleCount * 2u);
        }
        if (PCSoundMixEvent != NULL && signal) {
            SetEvent(PCSoundMixEvent);
        }
        if (PCSoundCommitTarget != NULL) {
            PCSoundCommitTarget->vtable->commit_deferred_settings(PCSoundCommitTarget);
        }
        SoundVoiceManager.UpdateVoices();
    }
}

extern "C" void NuSound3Update(void) {
    SAGA_SOUND_CHECK("NuSound3Update before request copy");
    if (PCSoundMixDestination != NULL) {
        if (PCSoundMixSource != NULL && PCSoundMixSampleCount != 0) {
            memcpy(PCSoundMixDestination, PCSoundMixSource, (u32)PCSoundMixSampleCount * 2u);
        }
        if (PCSoundMixEvent != NULL) {
            SetEvent(PCSoundMixEvent);
        }
        if (PCSoundCommitTarget != NULL) {
            PCSoundCommitTarget->vtable->commit_deferred_settings(PCSoundCommitTarget);
        }
        SoundVoiceManager.UpdateVoices();
    }
}

extern "C" void NuSound3KillAllAudio(void) {
    NuSound3StereoStreams[0]->Stop();
    NuSound3StereoStreams[1]->Stop();
    SoundVoiceManager.StopAllVoices();
}

extern "C" void NuSound3KillAllAudioWaitEx(void) {
    NuSound3StereoStreams[0]->Stop();
    NuSound3StereoStreams[1]->Stop();
    SoundVoiceManager.StopAllVoices();
}

extern "C" void NuSound3StopSFX(void) {
    SoundVoiceManager.StopAllVoices();
}

extern "C" void NuFmvStopSound(i32 wait) {
    SoundVoiceManager.StopAllVoices();
    if (wait != 0) {
        PCSoundStopStereoChannel(PCStereoChannel0A);
        PCSoundStopStereoChannel(PCStereoChannel1A);
        while (NuSound3GetStereoStreamStatus(PCStereoChannel0A) != 0 || NuSound3GetStereoStreamStatus(PCStereoChannel1A) != 0) {
            Sleep(10);
        }
    }
}

extern "C" void NuSound3SuspendForFocus(void) {
    if (NuSound3Initialized != 0) {
        SoundVoiceManager.StopAllVoices();
        NuSound3StereoStreams[0]->SuspendForFocus();
        NuSound3StereoStreams[1]->SuspendForFocus();
    }
}

extern "C" void fun_00698620(void) {
}

extern "C" void fun_00698680(void) {
}

extern "C" void fun_00698690(void) {
}

extern "C" void fun_00698780(void) {
}

extern "C" void NuSound3SetSFXPitch(i32 pitch) {
}

extern "C" void NuSound3CancelCheckStereo(void) {
}
