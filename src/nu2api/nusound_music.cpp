#include "globals.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/render/core/gameliball.h"
#include "nu2api/nu3d/nuqfnt.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nufile/nufpar.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numusic/numusic.h"
#include "nu2api/numusic_gen.h"
#include "nu2api/nusound/nusound.h"
#include "nu2api/nusound/nusound3_include.h"

#include <string.h>
#include <float.h>
#include <stdarg.h>
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()

static NuMusic *the_music_player = 0;

void NuMusic::SetFader(f32 target, f32 fade_seconds) {
    if (this == NULL || the_music_player == NULL) {
        return;
    }

    if (fade_seconds != 0.0f) {
        fader_rate = 1.0f / fade_seconds;
        fader_target = target;
        return;
    }

    fader_target = target;
    fader_current = target;
    fader_rate = 0.0f;
}

void NuMusic::SetMasterVolume(f32 volume) {
    if (this == NULL || the_music_player == NULL) {
        return;
    }

    master_volume = MAX(0.0f, MIN(1.0f, volume));
}

i32 NuMusic::GetAlbumHandle(const char *name) {
    i32 i;

    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    for (i = 0; i < album_count; i++) {
        if (NuStrICmp(albums[i].name, name) == 0) {
            return i + 0x12345678;
        }
    }
    return 0;
}

i32 NuMusic::SetAlbum(i32 handle) {
    if (this != NULL && the_music_player != NULL && handle >= 0x12345678) {
        i32 index = handle - 0x12345678;
        if (index < album_count) {
            album = &albums[index];
            return 1;
        }
    }
    return 0;
}

void NuMusic::SetClassVolume(u32 class_mask, f32 volume) {
    if (this == NULL || the_music_player == NULL) {
        return;
    }

    volume = MAX(0.0f, MIN(1.0f, volume));

    if ((class_mask & 0x01) != 0) {
        class_volumes[0] = volume;
    }
    if ((class_mask & 0x02) != 0) {
        class_volumes[1] = volume;
    }
    if ((class_mask & 0x04) != 0) {
        class_volumes[2] = volume;
    }
    if ((class_mask & 0x08) != 0) {
        class_volumes[3] = volume;
    }
    if ((class_mask & 0x10) != 0) {
        class_volumes[4] = volume;
    }
    if ((class_mask & 0x20) != 0) {
        class_volumes[5] = volume;
    }
}

void NuMusic::GetSoundFiles(nusound_filename_info_s **files, i32 *count) {
    if (this != NULL) {
        if (files != NULL) {
            *files = fileinfo;
        }
        if (count != NULL) {
            *count = file_count;
        }
    } else {
        if (files != NULL) {
            *files = NULL;
        }
        if (count != NULL) {
            *count = 0;
        }
    }
}

extern "C" f32 numusicGetDuckVolume(void) {
    f32 volume;

    if (the_music_player != NULL) {
        volume = the_music_player->duck_current;
    } else {
        volume = 1.0f;
    }
    return volume;
}

i32 NuMusic::ClassToIX(u32 class_mask) {
    for (i32 index = 0; index < 6; index++) {
        if (class_mask == (1u << index)) {
            return index;
        }
    }
    return -1;
}

const char *NuMusic::ClassToName(u32 class_mask) {
    return "UNKNOWN";
}

void NuMusic::Voice::SetStatusFn(i32 new_status, i32 tag) {
    if (new_status != status) {
        status = new_status;
        play_time = 0.0f;
    }
}

void NuMusic::Track::SetEntryTime(f32 time) {
    start_offset = time;
}

NuMusic::Track *NuMusic::Album::GetTrack(u32 class_mask) {
    i32 index = ClassToIX(class_mask);
    if (index != -1) {
        return tracks[index];
    }
    return NULL;
}

void NuMusic::Track::ManageEntryTime(void) {
    if (entry_count != 0) {
        entry_index = (entry_index + 1) % entry_count;
        start_offset = entry_times[entry_index];
    } else {
        start_offset = 0.0f;
    }
}

NuMusic::Voice *NuMusic::FindVoiceByTrack(Track *track) {
    i32 index;

    if (track != NULL) {
        for (index = 0; index < 2; index++) {
            if (voices[index].tracks[voices[index].track_index] == track) {
                return &voices[index];
            }
        }
    }
    return NULL;
}

NuMusic::Voice *NuMusic::FindVoiceByClass(u32 class_mask) {
    i32 index;

    for (index = 0; index < 2; index++) {
        Track *track = voices[index].tracks[voices[index].track_index];
        if (track != NULL && track->clazz == class_mask) {
            return &voices[index];
        }
    }
    return NULL;
}

NuMusic::Voice *NuMusic::FindVoiceByClassAndStatus(u32 class_mask, u32 status) {
    i32 index;

    for (index = 0; index < 2; index++) {
        Track *track = voices[index].tracks[voices[index].track_index];
        if (track != NULL && track->clazz == class_mask && (u32)voices[index].status == status) {
            return &voices[index];
        }
    }
    return NULL;
}

NuMusic::Voice *NuMusic::FindIdleVoice(void) {
    i32 index;

    for (index = 0; index < 2; index++) {
        if (voices[index].status == NUMUSIC_VOICE_IDLE) {
            return &voices[index];
        }
    }
    for (index = 0; index < 2; index++) {
        if (voices[index].status == NUMUSIC_VOICE_PAUSED) {
            return &voices[index];
        }
    }
    return NULL;
}

i32 NuMusic::StopAll(i32 mode) {
    Voice *voice;
    i32 voice_index;

    for (voice_index = 0, voice = voices; voice_index < 2; ++voice_index, ++voice) {
        if (voice->status != NUMUSIC_VOICE_IDLE_PENDING && voice->status != NUMUSIC_VOICE_IDLE) {
            NuSound3StopStereoStream(voice->stream_index * 2);
            if (voice->status != NUMUSIC_VOICE_IDLE) {
                voice->play_time = 0.0f;
                voice->status = NUMUSIC_VOICE_IDLE;
            }
            voice->track_index = 0;
            memset(voice->tracks, 0, sizeof(voice->tracks));
            voice->fade_rate = 0.0f;
            voice->gain = 0.0f;
        }
    }
    return 1;
}

i32 NuMusic::Album::GetTracks(u32 class_mask, Track **out_tracks) {
    i32 count = 0;
    i32 index;

    for (index = 0; index < 6; index++) {
        if ((class_mask & (1u << index)) != 0) {
            out_tracks[index] = tracks[index];
            count++;
        } else {
            out_tracks[index] = NULL;
        }
    }
    return count;
}

void NuMusic::Album::Initialise(void) {
    i32 class_index;

    for (class_index = 0; class_index < 6; class_index++) {
        i32 track_index;

        tracks[class_index] = NULL;
        for (track_index = 0; track_index < tracks_count; track_index++) {
            if (tracks_source[track_index].clazz == (1u << class_index)) {
                tracks[class_index] = &tracks_source[track_index];
                break;
            }
        }
    }
}

i32 NuMusic::PauseTrack(u32 class_mask) {
    i32 changed = 0;
    Track *tracks_to_pause[6];
    i32 track_index;
    Voice *voice;

    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    if (album == NULL) {
        return 0;
    }
    if (album->GetTracks(class_mask, tracks_to_pause) != 0) {
        for (track_index = 0; track_index < 6; track_index++) {
            if (tracks_to_pause[track_index] != NULL) {
                voice = FindVoiceByTrack(tracks_to_pause[track_index]);
                if (voice != NULL && (voice->status == NUMUSIC_VOICE_PLAYPENDING || voice->status == NUMUSIC_VOICE_PLAYING) &&
                    (voice->flags_word & 2) == 0) {
                    NuSound3PauseStereoStream(voice->stream_index * 2);
                    voice->flags_word |= 2;
                    changed = 1;
                }
            }
        }
    }
    return changed;
}

i32 NuMusic::ResumeTrack(u32 class_mask) {
    i32 changed = 0;
    Track *tracks_to_resume[6];
    i32 track_index;
    Voice *voice;

    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    if (album == NULL) {
        return 0;
    }
    if (album->GetTracks(class_mask, tracks_to_resume) != 0) {
        for (track_index = 0; track_index < 6; track_index++) {
            if (tracks_to_resume[track_index] != NULL) {
                voice = FindVoiceByTrack(tracks_to_resume[track_index]);
                if (voice != NULL && (voice->status == NUMUSIC_VOICE_PLAYPENDING || voice->status == NUMUSIC_VOICE_PLAYING) &&
                    (voice->flags_word & 2) != 0) {
                    NuSound3ResumeStereoStream(voice->stream_index * 2);
                    voice->flags_word &= ~2U;
                    changed = 1;
                }
            }
        }
    }
    return changed;
}

i32 NuMusic::SelectTrack(u32 class_mask, const char *name) {
    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    return SelectTrackByHandle(class_mask, GetTrackHandle(class_mask, name));
}

i32 NuMusic::SelectTrackByHandle(u32 class_mask, i32 handle) {
    if (this != NULL && the_music_player != NULL && album != NULL) {
        i32 class_index = ClassToIX(class_mask);
        if (class_index >= 0 && class_index < 6) {
            if (handle != -1) {
                i32 track_index = handle & 0x7ff;
                i32 handle_album_index = handle >> 11;
                if (handle_album_index == (album - albums)) {
                    if (track_index >= 0 && track_index < album->tracks_count) {
                        album->tracks[class_index] = &album->tracks_source[track_index];
                        return 1;
                    }
                } else if (handle_album_index == album_count) {
                    if (track_index >= 0 && track_index < extra_track_count) {
                        album->tracks[class_index] = &extra_tracks[track_index];
                        return 1;
                    }
                }
            } else {
                /* Clears the slot but still reports failure. */
                album->tracks[class_index] = NULL;
            }
        }
    }
    return 0;
}

/* Empty diagnostic hook; called with the track name when a name lookup fails. */
extern "C" void PCMusicTrackNotFound(...) {
}

f32 NuMusic::GetDuck() {
    if (this != NULL) {
        return duck_current;
    }
    return 1.0f;
}

NuMusic *NuMusic::GetPlayer() {
    return the_music_player;
}

NuMusic::NuMusic() {
    albums = NULL;
    album_count = 0;
    fileinfo = NULL;
    file_count = 0;
    track_index = 0;
    for (i32 i = 0; i < 6; i++) {
        class_volumes[i] = 1.0f;
    }
}

NuMusic::~NuMusic() {
}

void NuMusic::NoMusic(i32 no_music) {
    if (this != NULL && the_music_player != NULL) {
        track_index = no_music != 0;
    }
}

i32 NuMusic::GetTrackHandle(u32 class_mask, const char *name) {
    i32 index;

    if (this == NULL) {
        return -1;
    }
    if (the_music_player == NULL) {
        return -1;
    }

    if (album != NULL) {
        if (name != NULL) {
            for (index = 0; index < album->tracks_count; index++) {
                if (album->tracks_source[index].clazz == class_mask && album->tracks_source[index].ident != NULL &&
                    NuStrICmp(album->tracks_source[index].ident, name) == 0) {
                    return ((album - albums) << 11) | index;
                }
            }
            PCMusicTrackNotFound(name);
        } else {
            index = ClassToIX(class_mask);
            if (index == -1 || album->tracks[index] == NULL) {
                return -1;
            }
            return (album->tracks[index] - album->tracks_source) | ((album - albums) << 11);
        }
    }

    if (name != NULL) {
        for (i32 extra = 0; extra < extra_track_count; extra++) {
            if (extra_tracks[extra].clazz == class_mask && extra_tracks[extra].ident != NULL &&
                NuStrICmp(extra_tracks[extra].ident, name) == 0) {
                return (album_count << 11) | extra;
            }
        }
        PCMusicTrackNotFound(name);
    }
    return -1;
}

i32 NuMusic::GetStatus(u32 class_mask, i32 *per_class_status) {
    i32 result;
    i32 voice_status;
    i32 voice_index;
    i32 index;
    Voice *voice;

    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    voice_status = 0;
    result = 0;

    if (per_class_status != NULL) {
        for (index = 0; index < 6; index++) {
            per_class_status[index] = 0;
        }
    }

    for (voice_index = 0, voice = voices; voice_index < 2; voice_index++, voice++) {
        if (voice->tracks[voice->track_index] != NULL && (voice->tracks[voice->track_index]->clazz & class_mask) != 0) {
            switch (voice->status) {
                case NUMUSIC_VOICE_IDLE:
                    voice_status = 0;
                    break;
                case NUMUSIC_VOICE_IDLE_PENDING:
                case NUMUSIC_VOICE_PAUSED_PENDING:
                case NUMUSIC_VOICE_SEEKING_PENDING:
                case NUMUSIC_VOICE_SEEKING:
                case NUMUSIC_VOICE_PLAYPENDING:
                    voice_status = 1;
                    break;
                case NUMUSIC_VOICE_PAUSED:
                    voice_status = 2;
                    break;
                case NUMUSIC_VOICE_PLAYING:
                    voice_status = 4;
                    break;
            }
            result |= voice_status;
            index = ClassToIX(voice->tracks[voice->track_index]->clazz);
            if (per_class_status != NULL && index != -1) {
                per_class_status[index] |= voice_status;
            }
        }
    }
    return result;
}

extern "C" {
    const char *NuMusicVoiceStatusText[8] = {"IDLE_PENDING",    "IDLE",    "PAUSED_PENDING", "PAUSED",
                                             "SEEKING_PENDING", "SEEKING", "PLAYPENDING",    "PLAYING"};
    u32 NuMusicDebugColour = 0x80ffffff;
}

void NuMusic::Debug(i32 unused, i32 y) {
    const char *class_names[] = {"INVALID", "QUIET", "ACTION", "SIGNATURE", "OVERLAY", "CUTSCENE", "NOMUSIC"};

    struct StreamPlaybackInfo { // size 0x10
        u32 unknown_0000[3];
        f32 playback_position; // 0xc
    } stream_info;

    NuQFntPushPrintMode(NUQFNT_MODE_2D);
    NuQFntPushCoordinateSystem(NUQFNT_CS_SIXTEENTHS);
    NuQFntSet(system_qfont);
    NuQFntSetPointSize(system_qfont, 1.0f, 1.0f);
    NuQFntSetScale(system_qfont, 0.8f, 0.8f);
    NuQFntSetColour(system_qfont, NuMusicDebugColour);

    for (i32 i = 0; i < 2; i++) {
        NuSound3GetStreamInfo(voices[i].stream_index * 2, &stream_info);
        NuQFntPrintEx(system_qfont, 4800, y, 0x10, "VOICE:%d", i);
        y += (i32)NuQFntHeight(system_qfont);
        if (voices[i].tracks[voices[i].track_index] != NULL) {
            NuQFntPrintEx(system_qfont, 4800, y, 0x10, "TRACK:%s",
                          voices[i].tracks[voices[i].track_index]->filenames[voices[i].track_sub[voices[i].track_index]]);
            y += (i32)NuQFntHeight(system_qfont);
            NuQFntPrintEx(system_qfont, 4800, y, 0x10, "CLASS:%s",
                          class_names[ClassToIX(voices[i].tracks[voices[i].track_index]->clazz) + 1]);
        } else {
            NuQFntPrintEx(system_qfont, 4800, y, 0x10, "TRACK:NONE");
            y += (i32)NuQFntHeight(system_qfont);
            NuQFntPrintEx(system_qfont, 4800, y, 0x10, "CLASS:NONE");
        }
        y += (i32)NuQFntHeight(system_qfont);
        NuQFntPrintEx(system_qfont, 4800, y, 0x10, "STATUS:%s", NuMusicVoiceStatusText[voices[i].status]);
        y += (i32)NuQFntHeight(system_qfont);
        NuQFntPrintEx(system_qfont, 4800, y, 0x10, "VOLUME:%f (%f)", voices[i].gain, voices[i].last_volume);
        y += (i32)NuQFntHeight(system_qfont);
        NuQFntPrintEx(system_qfont, 4800, y, 0x10, "FADE:%f", voices[i].fade_rate);
        y += (i32)NuQFntHeight(system_qfont);
        NuQFntPrintEx(system_qfont, 4800, y, 0x10, "POS:%f", stream_info.playback_position);
        y += (i32)NuQFntHeight(system_qfont);
    }
    NuQFntPopPrintMode();
}

extern "C" f32 PCMusicDuckOverride;

extern "C" i32 NuSound3PlayStereoV(i32 token, ...) {
    va_list arguments;
    PC_STEREO_PLAY_PACKET packet;
    if (NuSound3Initialized == 0) {
        return 0;
    }
    packet.stream_index = 0;
    packet.reserved = -1;
    packet.first_sample = packet.last_sample = -1;
    packet.volume_left = packet.volume_right = 0x3fff;
    packet.option9_mode = -1;
    packet.start_offset = 0.0f;
    va_start(arguments, token);
    while (token != NUSOUND3_TAG_END) {
        switch (token) {
            case NUSOUND3_TAG_NONE:
                break;
            case NUSOUND3_TAG_STREAM:
                packet.stream_index = va_arg(arguments, i32);
                break;
            case NUSOUND3_TAG_SAMPLE:
                packet.first_sample = va_arg(arguments, i32);
                packet.last_sample = packet.first_sample + 1;
                break;
            case NUSOUND3_TAG_FIRST_SAMPLE:
                packet.first_sample = va_arg(arguments, i32);
                break;
            case NUSOUND3_TAG_LAST_SAMPLE:
                packet.last_sample = va_arg(arguments, i32);
                break;
            case NUSOUND3_TAG_VOLUME:
                packet.volume_left = packet.volume_right = va_arg(arguments, i32);
                break;
            case NUSOUND3_TAG_VOLUME_LEFT:
                packet.volume_left = va_arg(arguments, i32);
                break;
            case NUSOUND3_TAG_VOLUME_RIGHT:
                packet.volume_right = va_arg(arguments, i32);
                break;
            case 9:
                packet.option9_mode = va_arg(arguments, i32);
                break;
            case NUSOUND3_TAG_START_OFFSET:
                packet.start_offset = (f32)va_arg(arguments, f64);
                break;
            case 11:
                packet.option11 = va_arg(arguments, i32);
                break;
            case 12:
                packet.option9_mode = 0;
                break;
            default:
                PCStereoUnknownToken();
                break;
        }
        token = va_arg(arguments, i32);
    }
    if (packet.last_sample == -1) {
        packet.last_sample = packet.first_sample + 1;
    }
    va_end(arguments);
    PCStereoStartPacket(&packet);
    return 1;
}

extern "C" void PCStereoUnknownToken(...) {
}

i32 NuMusic::Voice::Unload(void) {
    if (tracks[track_index] == NULL || track_index == 0) {
        return 0;
    }
    if (tracks[track_index]->clazz == 8) {
        --track_index;
        if (tracks[track_index] != NULL) {
            gain = 0.0f;
            NuSound3StopStereoStream(stream_index * 2);
            i32 result = NuSound3PlayStereoV(NUSOUND3_TAG_STREAM, stream_index, NUSOUND3_TAG_SAMPLE,
                                             tracks[track_index]->file_indexes[track_sub[track_index]], 9, 0, NUSOUND3_TAG_VOLUME, 0,
                                             NUSOUND3_TAG_START_OFFSET, tracks[track_index]->start_offset, NUSOUND3_TAG_END);
            last_volume = 0.0f;
            tracks[track_index]->ManageEntryTime();
            if (result != 0 && status != NUMUSIC_VOICE_SEEKING_PENDING) {
                status = NUMUSIC_VOICE_SEEKING_PENDING;
                play_time = 0.0f;
            }
        } else {
            if (status != NUMUSIC_VOICE_IDLE_PENDING) {
                status = NUMUSIC_VOICE_IDLE_PENDING;
                play_time = 0.0f;
            }
            tracks[track_index] = NULL;
        }
    }
    return 1;
}

extern "C" {
    f32 PCMusicDuckOverride = 1.0f;
}

void NuMusic::Process(f32 delta) {
    if (this == NULL || the_music_player == NULL) {
        return;
    }
    if (fader_current != fader_target) {
        if (fader_current < fader_target) {
            fader_current = delta * fader_rate + fader_current;
            if (fader_current >= fader_target) {
                fader_rate = 0.0f;
                fader_current = fader_target;
            }
        } else {
            fader_current = fader_current - delta * fader_rate;
            if (fader_current <= fader_target) {
                fader_rate = 0.0f;
                fader_current = fader_target;
            }
        }
    }
    duck_gain = 1.0f;
    duck_rate = 1.0f;
    Voice *voice = voices;
    for (i32 index = 0; index < 2; ++index) {
        Track *track = voice[index].tracks[voice[index].track_index];
        if (track != NULL && voice[index].status == NUMUSIC_VOICE_PLAYING) {
            duck_gain = MIN(duck_gain, track->duck_volume);
            duck_rate = 1.0f / track->duck_fade > duck_rate ? 1.0f / track->duck_fade : duck_rate;
        }
    }
    if (duck_gain < duck_current) {
        f64 current = duck_current - duck_rate * delta;
        duck_current = current < duck_gain ? duck_gain : current;
    } else if (duck_gain > duck_current) {
        f64 current = duck_rate * delta + duck_current;
        duck_current = current > duck_gain ? duck_gain : current;
    }
    for (i32 index = 0; index < 2; ++index, ++voice) {
        Track *current_track = voice->tracks[voice->track_index];
        if (delta != 0.0f) {
            i32 stream_status = NuSound3GetStereoStreamStatus(voice->stream_index * 2);
            if (voice->status == NUMUSIC_VOICE_PLAYING && voice->fade_rate != 0.0f) {
                voice->gain += voice->fade_rate * delta;
                voice->gain = MAX(0.0f, MIN(1.0f, voice->gain));
                if (voice->gain == 0.0f) {
                    voice->fade_rate = 0.0f;
                    if ((voice->flags & 1) != 0) {
                        NuSound3StopStereoStream(voice->stream_index * 2);
                        if (voice->status != NUMUSIC_VOICE_IDLE_PENDING) {
                            voice->status = NUMUSIC_VOICE_IDLE_PENDING;
                            voice->play_time = 0.0f;
                        }
                        voice->flags_word &= ~1U;
                    } else if (current_track->entry_count != 0) {
                        i32 result = NuSound3PlayStereoV(NUSOUND3_TAG_STREAM, voice->stream_index, NUSOUND3_TAG_SAMPLE,
                                                         current_track->file_indexes[voice->track_sub[voice->track_index]], 9, 0,
                                                         NUSOUND3_TAG_VOLUME, 0, NUSOUND3_TAG_START_OFFSET, current_track->start_offset,
                                                         NUSOUND3_TAG_END);
                        voice->last_volume = 0.0f;
                        current_track->ManageEntryTime();
                        if (result != 0 && voice->status != NUMUSIC_VOICE_SEEKING_PENDING) {
                            voice->status = NUMUSIC_VOICE_SEEKING_PENDING;
                            voice->play_time = 0.0f;
                        }
                    } else {
                        NuSound3PauseStereoStream(voice->stream_index * 2);
                        if (voice->status != NUMUSIC_VOICE_PAUSED) {
                            voice->status = NUMUSIC_VOICE_PAUSED;
                            voice->play_time = 0.0f;
                        }
                    }
                } else if (voice->gain == 1.0f) {
                    voice->fade_rate = 0.0f;
                }
            }
            switch (voice->status) {
                case NUMUSIC_VOICE_IDLE_PENDING:
                    if (stream_status == 0) {
                        voice->play_time = 0.0f;
                        voice->status = NUMUSIC_VOICE_IDLE;
                        voice->fade_rate = 0.0f;
                        voice->track_index = 0;
                        voice->gain = 0.0f;
                        voice->tracks[0] = NULL;
                    }
                    break;
                case NUMUSIC_VOICE_SEEKING_PENDING:
                    if (stream_status == 2) {
                        voice->play_time = 0.0f;
                        voice->status = NUMUSIC_VOICE_SEEKING;
                    } else if (stream_status == 0 && voice->play_time > 0.25f) {
                        voice->play_time = 0.0f;
                        voice->status = NUMUSIC_VOICE_SEEKING;
                    }
                    break;
                case NUMUSIC_VOICE_SEEKING:
                    if (stream_status != 2) {
                        voice->play_time = 0.0f;
                        voice->status = NUMUSIC_VOICE_PAUSED;
                    }
                    break;
                case NUMUSIC_VOICE_PLAYPENDING:
                    if (stream_status == 1) {
                        voice->play_time = 0.0f;
                        voice->status = NUMUSIC_VOICE_PLAYING;
                    }
                    break;
                case NUMUSIC_VOICE_PLAYING:
                    if (stream_status == 0) {
                        voice->play_time = 0.0f;
                        voice->status = NUMUSIC_VOICE_PAUSED;
                        if (voice->tracks[voice->track_index] != NULL) {
                            NuSound3StopStereoStream(voice->stream_index * 2);
                            if (voice->tracks[voice->track_index]->clazz == 8) {
                                voice->Unload();
                            }
                        }
                    }
                    break;
            }
            f32 duck = duck_current;
            f32 class_volume = 1.0f;
            f32 attenuation = 1.0f;
            if (current_track != NULL) {
                if ((current_track->flags & 1) != 0 || current_track->duck_volume != 1.0f) {
                    duck = 1.0f;
                }
                class_volume = class_volumes[ClassToIX(current_track->clazz)];
                attenuation = current_track->attenuation;
            }
            f32 volume = master_volume * duck * voice->gain * class_volume * fader_current * attenuation * global_attenuation;
            voice->volume = volume;
            if (voice->last_volume != volume) {
                NuSound3SetStreamVolume(voice->stream_index * 2, (i32)((f64)volume * 16383.0));
                voice->last_volume = voice->volume;
            }
        }
        voice->play_time += delta;
    }
    if (PCMusicDuckOverride != 1.0f) {
        duck_current = PCMusicDuckOverride;
    }
}

void NuMusic::InitVoiceManager(void) {
    Voice *voice;
    i32 i;

    for (i = 0, voice = voices; i < 2; ++i, ++voice) {
        memset(voice, 0, sizeof(*voice));
        voice->flags_word &= ~1U;
        voice->fade_rate = 0.0f;
        voice->gain = 1.0f;
        voice->stream_index = i;
        voice->status = NUMUSIC_VOICE_IDLE;
        voice->last_volume = -1.0f;
        voice->play_time = 0.0f;
    }
}

i32 NuMusic::Initialise(const char *file, char *language_, VARIPTR *cursor, VARIPTR end) {
    if (the_music_player != NULL) {
        PCStereoUnknownToken();
    }
    language = language_;
    the_music_player = this;
    pitch_default = 0x1000;
    current_path[0] = 0;
    strict_mode = 0;
    InitVoiceManager();
    InitData(file, cursor, end);
    master_volume = 1.0f;
    fader_current = 1.0f;
    fader_target = 1.0f;
    album = albums;
    fader_rate = 0.0f;
    duck_gain = 1.0f;
    duck_current = 1.0f;
    duck_rate = 0.5f;
    global_attenuation = 1.0f;
    return 1;
}

char *NuMusic::RemovePath(char *str) {
    char *last = NULL;
    for (char *p = str; *p != 0; ++p) {
        if (*p == '\\' || *p == '/') {
            last = p;
        }
    }
    return last == NULL ? str : last + 1;
}

char *NuMusic::FindString(const char *str) {
    for (char *p = string_pool_start; p < string_pool_end; p += NuStrLen(p) + 1) {
        if (NuStrICmp(p, str) == 0) {
            return p;
        }
    }
    return NULL;
}

char *NuMusic::AllocString(const char *str) {
    char *p = FindString(str);
    if (p == NULL) {
        p = string_pool_end;
        string_pool_end += NuStrLen(str) + 1;
        NuStrCpy(p, str);
    }
    return p;
}

void NuMusic::SubstituteString(char *dst, char *src, char *find, char *subst) {
    char *hit;
    while ((hit = NuStrIStr(src, find)) != NULL) {
        NuStrNCpy(dst, src, hit - src + 1);
        dst += hit - src;
        NuStrCpy(dst, subst);
        src = hit + NuStrLen(find);
        dst += NuStrLen(subst);
    }
    NuStrCpy(dst, src);
}

i32 NuMusic::FindOrCreateSoundFile(nusound_filename_info_s *files, i32 *count, const char *name, i32 streaming, i32 pitch_) {
    if (name == NULL) {
        return -1;
    }
    i32 index = 0;
    for (; index < *count; ++index) {
        if (NuStrICmp(files[index].filename, name) == 0) {
            return index;
        }
    }
    files[index].filename = (char *)name;
    files[index].pitch = pitch_;
    files[index].static_sample = streaming == 0;
    files[index].index = index;
    files[index].stream_handle = 0;
    ++*count;
    return index;
}

void NuMusic::BuildSoundTable(VARIPTR *cursor, VARIPTR end) {
    i32 count;
    i32 i;

    fileinfo = (nusound_filename_info_s *)cursor->void_ptr;
    count = 0;
    for (i = 0; i < extra_track_count; ++i) {
        /* Bit 1 of the track flags is read as a signed one-bit field (0 or -1). */
        extra_tracks[i].file_indexes[0] = FindOrCreateSoundFile(fileinfo, &count, extra_tracks[i].filenames[0],
                                                                (i32)(extra_tracks[i].flags << 30) >> 31, extra_tracks[i].pitch);
        extra_tracks[i].file_indexes[1] = FindOrCreateSoundFile(fileinfo, &count, extra_tracks[i].filenames[1],
                                                                (i32)(extra_tracks[i].flags << 30) >> 31, extra_tracks[i].pitch);
    }
    fileinfo[count].filename = NULL;
    fileinfo[count].pitch = 0;
    fileinfo[count].static_sample = 0;
    fileinfo[count].index = -1;
    count++;
    cursor->void_ptr = &fileinfo[count];
}

void NuMusic::InitData(const char *file, VARIPTR *cursor, VARIPTR end) {
    VARIPTR original = *cursor;
    string_pool_start = string_pool_end = (char *)cursor->void_ptr;
    cursor->addr += 0x10000;
    albums = (Album *)((cursor->addr + 3) & ~3u);
    cursor->addr = (cursor->addr + 3) & ~3u;
    cursor->addr += 0x4800;
    extra_tracks = (Track *)((cursor->addr + 3) & ~3u);
    cursor->addr = (cursor->addr + 3) & ~3u;
    cursor->addr += 0x1e000;
    indexes = (f32 *)((cursor->addr + 3) & ~3u);
    cursor->addr = (cursor->addr + 3) & ~3u;
    cursor->addr += 0x2000;
    index_count = extra_track_count = album_count = 0;
    NuFParSetInterpreterErrorHandler(NULL);
    NUFPAR *parser = NuFParCreate((char *)file);
    if (parser != NULL) {
        NuFParPushComCTX(parser, top_jmp_tab);
        NuFParGetLine(parser);
        while (*parser->line_buffer_ptr != 0) {
            NuFParGetWord(parser);
            NuFParInterpretWordCTX(parser, this);
            NuFParGetLine(parser);
        }
        NuFParDestroy(parser);
    }
    NuFParSetInterpreterErrorHandler(NULL);
    if (album_count == 0 || extra_track_count == 0) {
        *cursor = original;
        albums = NULL;
        album_count = 0;
        extra_tracks = NULL;
        extra_track_count = 0;
        return;
    }
    Album *new_albums = (Album *)(((u32)string_pool_end + 3) & ~3u);
    if (new_albums != albums) {
        PCByteCopy(new_albums, albums, album_count * sizeof(Album));
        albums = new_albums;
    }
    Track *old_tracks = extra_tracks;
    Track *new_tracks = (Track *)(((u32)(albums + album_count) + 3) & ~3u);
    if (new_tracks != old_tracks) {
        if (extra_track_count != 0) {
            PCByteCopy(new_tracks, old_tracks, extra_track_count * sizeof(Track));
        }
        i32 delta = (char *)new_tracks - (char *)old_tracks;
        extra_tracks = new_tracks;
        for (i32 i = 0; i < album_count; ++i) {
            if (albums[i].tracks_source != NULL) {
                albums[i].tracks_source = (Track *)((char *)albums[i].tracks_source + delta);
            }
        }
    }
    f32 *old_indexes = indexes;
    f32 *new_indexes = (f32 *)(((u32)(extra_tracks + extra_track_count) + 3) & ~3u);
    if (new_indexes != old_indexes) {
        if (index_count != 0) {
            PCByteCopy(new_indexes, old_indexes, index_count * sizeof(f32));
        }
        i32 delta = (char *)new_indexes - (char *)old_indexes;
        indexes = new_indexes;
        for (i32 i = 0; i < extra_track_count; ++i) {
            if (extra_tracks[i].entry_times != NULL) {
                extra_tracks[i].entry_times = (f32 *)((char *)extra_tracks[i].entry_times + delta);
            }
        }
    }
    cursor->void_ptr = indexes + index_count;
    for (i32 i = 0; i < album_count; ++i) {
        albums[i].Initialise();
    }
    BuildSoundTable(cursor, end);
}

void NuMusic::GlobalParseErrorFn(NUFPAR *parser) {
    PCStereoUnknownToken(parser->word_buffer_ptr, parser->line_number, parser->file_name);
}

void NuMusic::TrackParseErrorFn(NUFPAR *parser) {
    PCStereoUnknownToken(parser->word_buffer_ptr, parser->line_number, parser->file_name);
}

void NuMusic::ParseTrack(u32 category, NUFPAR *parser) {
    NUFPCOMFN old_handler = NULL;
    char substituted[256];
    char path[256];

    if (extra_track_count >= 2048) {
        PCStereoUnknownToken();
    }
    current_track = &extra_tracks[extra_track_count++];
    if (current_album != NULL) {
        ++current_album->tracks_count;
    }
    memset(current_track, 0, sizeof(*current_track));
    current_track->entry_times = indexes + index_count;
    current_track->clazz = category;
    current_track->pitch = pitch_default;
    current_track->duck_volume = 1.0f;
    current_track->duck_fade = 1.0f;
    current_track->attenuation = 1.0f;
    if (category != 4 && category != 8 && category != 16) {
        current_track->flags |= 2;
    } else {
        current_track->flags &= ~2u;
    }
    NuFParGetWord(parser);
    NuStrCpy(path, current_path);
    NuStrCat(path, parser->word_buffer_ptr);
    SubstituteString(substituted, path, "$lang", language);
    current_track->filenames[0] = AllocString(substituted);
    current_track->ident = RemovePath(current_track->filenames[0]);
    if (strict_mode != 0) {
        old_handler = NuFParSetInterpreterErrorHandler(TrackParseErrorFn);
    }
    NuFParPushComCTX(parser, track_jmp_tab);
    while (*parser->word_buffer_ptr != 0 && *parser->word_buffer_ptr != ';') {
        NuFParGetWord(parser);
        NuFParInterpretWordCTX(parser, this);
    }
    NuFParPopCom(parser);
    if (strict_mode != 0) {
        NuFParSetInterpreterErrorHandler(old_handler);
    }
}

void NuMusic::xAlbum(NUFPAR *parser) {
    if (album_count > 512) {
        PCStereoUnknownToken();
    }
    current_album = &albums[album_count++];
    current_album->tracks_source = &extra_tracks[extra_track_count];
    current_album->tracks_count = 0;
    NuFParGetWord(parser);
    current_album->name = AllocString(parser->word_buffer_ptr);
}

void NuMusic::xIdent(NUFPAR *parser) {
    NuFParGetWord(parser);
    current_track->ident = AllocString(parser->word_buffer_ptr);
}

void NuMusic::xIndex(NUFPAR *parser) {
    if (index_count >= 2048) {
        PCStereoUnknownToken();
    }
    indexes[index_count] = NuFParGetFloatRDP(parser);
    current_track->entry_count++;
    index_count++;
}

void NuMusic::xNoMusic(NUFPAR *parser) {
    char substituted[256];
    NuFParGetWord(parser);
    SubstituteString(substituted, parser->word_buffer_ptr, "$lang", language);
    current_track->filenames[1] = AllocString(substituted);
}

void NuMusic::xNoDuck(NUFPAR *parser) {
    current_track->flags |= 1;
}

void NuMusic::xLooping(NUFPAR *parser) {
    current_track->flags |= 2;
}

void NuMusic::xNonLooping(NUFPAR *parser) {
    current_track->flags &= ~2u;
}

void NuMusic::xPath(NUFPAR *parser) {
    NuFParGetWord(parser);
    NuStrCpy(current_path, parser->word_buffer_ptr);
}

void NuMusic::xStrict(NUFPAR *parser) {
    strict_mode = 1;
    NuFParSetInterpreterErrorHandler(GlobalParseErrorFn);
}

void NuMusic::xAction(NUFPAR *parser) {
    ParseTrack(2, parser);
}

void NuMusic::xQuiet(NUFPAR *parser) {
    ParseTrack(1, parser);
}

void NuMusic::xOverlay(NUFPAR *parser) {
    ParseTrack(8, parser);
}

void NuMusic::xSignature(NUFPAR *parser) {
    ParseTrack(4, parser);
}

void NuMusic::xCutscene(NUFPAR *parser) {
    ParseTrack(16, parser);
}

void NuMusic::xNoMusicC(NUFPAR *parser) {
    ParseTrack(32, parser);
}

/* The inverse of NuMusicDecibelsToGain; uncalled. */
f32 NuMusicGainToDecibels(f32 gain) {
    if (gain <= 0.0f) {
        return -100.0f;
    }
    if (gain >= 1.0f) {
        return 0.0f;
    }
    return RenderPostLog(gain) * 20.0;
}

/* Converts a decibel attenuation to a linear gain: -100 dB and below is silence. */
static inline f32 NuMusicDecibelsToGain(f32 decibels) {
    if (decibels <= -100.0) {
        return 0.0f;
    }
    if (decibels >= 0.0f) {
        return 1.0f;
    }
    return NuExp10((f32)(decibels / 20.0));
}

void NuMusic::xDuck(NUFPAR *parser) {
    current_track->duck_volume = NuFParGetFloatRDP(parser);
    if (current_track->duck_volume < 0.0f) {
        current_track->duck_volume = NuMusicDecibelsToGain(current_track->duck_volume);
    }
    current_track->duck_fade = NuFParGetFloatRDP(parser);
}

void NuMusic::xAttenuation(NUFPAR *parser) {
    current_track->attenuation = NuFParGetFloatRDP(parser);
    if (current_track->attenuation < 0.0f) {
        current_track->attenuation = NuMusicDecibelsToGain(current_track->attenuation);
    }
}

void NuMusic::xGlobalAttenuation(NUFPAR *parser) {
    global_attenuation = NuFParGetFloatRDP(parser);
    if (global_attenuation < 0.0f) {
        global_attenuation = NuMusicDecibelsToGain(global_attenuation);
    }
}

i32 NuMusic::SetAlbum(const char *name) {
    i32 handle;
    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    handle = GetAlbumHandle(name);
    if (handle != 0) {
        SetAlbum(handle);
    }
    return handle;
}

void NuMusic::xsAlbum(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xAlbum(p);
}

void NuMusic::xsAction(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xAction(p);
}

void NuMusic::xsQuiet(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xQuiet(p);
}

void NuMusic::xsOverlay(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xOverlay(p);
}

void NuMusic::xsSignature(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xSignature(p);
}

void NuMusic::xsCutscene(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xCutscene(p);
}

void NuMusic::xsNoMusicC(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xNoMusicC(p);
}

void NuMusic::xsGlobalAttenuation(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xGlobalAttenuation(p);
}

void NuMusic::xsPath(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xPath(p);
}

void NuMusic::xsStrict(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xStrict(p);
}

void NuMusic::xsIdent(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xIdent(p);
}

void NuMusic::xsIndex(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xIndex(p);
}

void NuMusic::xsNoMusic(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xNoMusic(p);
}

void NuMusic::xsNoDuck(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xNoDuck(p);
}

void NuMusic::xsDuck(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xDuck(p);
}

void NuMusic::xsLooping(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xLooping(p);
}

void NuMusic::xsNonLooping(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xNonLooping(p);
}

void NuMusic::xsAttenuation(NUFPAR *p, void *ctx) {
    ((NuMusic *)ctx)->xAttenuation(p);
}

NUFPCOMJMPCTX NuMusic::top_jmp_tab[11] = {{"ALBUM", xsAlbum},
                                          {"ACTION", xsAction},
                                          {"QUIET", xsQuiet},
                                          {"OVERLAY", xsOverlay},
                                          {"SIGNATURE", xsSignature},
                                          {"CUTSCENE", xsCutscene},
                                          {"NOMUSIC", xsNoMusicC},
                                          {"GLOBALATTENUATION", xsGlobalAttenuation},
                                          {"PATH", xsPath},
                                          {"STRICT", xsStrict},
                                          {NULL, NULL}};
NUFPCOMJMPCTX NuMusic::track_jmp_tab[15] = {{"IDENT", xsIdent},
                                            {"ID", xsIdent},
                                            {"IDENT", xsIdent},
                                            {"INDEX", xsIndex},
                                            {"IX", xsIndex},
                                            {"NOMUSIC", xsNoMusic},
                                            {"STARTPOINT", xsIndex},
                                            {"NODUCK", xsNoDuck},
                                            {"DUCK", xsDuck},
                                            {"LOOPING", xsLooping},
                                            {"LOOP", xsLooping},
                                            {"NONLOOPING", xsNonLooping},
                                            {"NOLOOP", xsNonLooping},
                                            {"ATTENUATION", xsAttenuation},
                                            {NULL, NULL}};

i32 NuMusic::Voice::Load(Track *track, i32 subtrack) {
    if (track == tracks[track_index]) {
        return 0;
    }
    track_index = track->clazz == 8;
    NuSound3StopStereoStream(stream_index * 2);
    tracks[track_index] = track;
    track_sub[track_index] = subtrack;
    flags_word &= ~2U;
    if (status != NUMUSIC_VOICE_IDLE) {
        play_time = 0.0f;
        status = NUMUSIC_VOICE_IDLE;
    }
    return 1;
}

i32 NuMusic::Voice::Cue(void) {
    i32 result;

    if (tracks[track_index] == NULL) {
        return -4;
    }
    if (tracks[track_index]->file_indexes[track_sub[track_index]] == -1) {
        return -4;
    }
    if (status == NUMUSIC_VOICE_PLAYPENDING || status == NUMUSIC_VOICE_PLAYING || status == NUMUSIC_VOICE_SEEKING_PENDING ||
        status == NUMUSIC_VOICE_SEEKING) {
        return -5;
    }
    result = NuSound3PlayStereoV(NUSOUND3_TAG_STREAM, stream_index, NUSOUND3_TAG_SAMPLE,
                                 tracks[track_index]->file_indexes[track_sub[track_index]], 9, 0, NUSOUND3_TAG_VOLUME, 0,
                                 NUSOUND3_TAG_START_OFFSET, tracks[track_index]->start_offset, NUSOUND3_TAG_END);
    last_volume = 0.0f;
    tracks[track_index]->ManageEntryTime();
    if (result != 0) {
        if (status != NUMUSIC_VOICE_SEEKING_PENDING) {
            play_time = 0.0f;
            status = NUMUSIC_VOICE_SEEKING_PENDING;
        }
        return 1;
    }
    return -6;
}

i32 NuMusic::Voice::Play(void) {
    if (tracks[track_index] == NULL) {
        return -4;
    }
    if (tracks[track_index]->file_indexes[track_sub[track_index]] == -1) {
        return -4;
    }
    Voice *other = &the_music_player->voices[1 - stream_index];
    Track *other_track = other->tracks[other->track_index];
    f32 target_gain = 1.0f;
    fade_rate = 0.0f;
    flags_word &= ~1U;
    if (tracks[track_index]->clazz != 8 && (other_track == NULL || other_track->clazz != 8)) {
        if (other->status == NUMUSIC_VOICE_PLAYING) {
            other->fade_rate = -1.0f;
            fade_rate = 1.0f;
            other->flags_word &= ~1U;
            target_gain = gain;
        } else if (tracks[track_index]->start_offset != 0.0f) {
            if (status == NUMUSIC_VOICE_PLAYPENDING || status == NUMUSIC_VOICE_PLAYING) {
                fade_rate = 1.0f;
                target_gain = gain;
            } else {
                fade_rate = 1.0f;
                target_gain = 0.0f;
            }
        }
    }
    gain = target_gain;
    if (NuSound3GetStereoStreamStatus(stream_index * 2) == 0 && status == NUMUSIC_VOICE_PAUSED) {
        status = NUMUSIC_VOICE_IDLE;
    }
    if (status == NUMUSIC_VOICE_PAUSED) {
        NuSound3ResumeStereoStream(stream_index * 2);
        if (status != NUMUSIC_VOICE_PLAYPENDING) {
            play_time = 0.0f;
            status = NUMUSIC_VOICE_PLAYPENDING;
        }
        return 1;
    }
    if (status == NUMUSIC_VOICE_PLAYPENDING || status == NUMUSIC_VOICE_PLAYING) {
        return 1;
    }
    Track *track = tracks[track_index];
    i32 result =
        NuSound3PlayStereoV(NUSOUND3_TAG_STREAM, stream_index, NUSOUND3_TAG_SAMPLE, track->file_indexes[track_sub[track_index]], 9,
                            track->pitch, NUSOUND3_TAG_VOLUME, 0, NUSOUND3_TAG_START_OFFSET, track->start_offset, NUSOUND3_TAG_END);
    last_volume = 0.0f;
    tracks[track_index]->ManageEntryTime();
    if (result != 0) {
        if (status != NUMUSIC_VOICE_PLAYPENDING) {
            play_time = 0.0f;
            status = NUMUSIC_VOICE_PLAYPENDING;
        }
        return 1;
    }
    return -6;
}

i32 NuMusic::CueTrack(u32 class_mask) {
    Track *track;
    i32 selected_subtrack;
    Voice *voice;

    if (this == NULL) {
        return -1;
    }
    if (the_music_player == NULL) {
        return -1;
    }
    if (album == NULL) {
        return -2;
    }
    track = album->GetTrack(class_mask);
    if (track != NULL) {
        selected_subtrack = track_index;
        if (track->file_indexes[selected_subtrack] == -1) {
            return -3;
        }
        if (FindVoiceByTrack(track) != NULL) {
            return 1;
        }
        if (track->clazz == 8) {
            voice = FindVoiceByClass(8);
            if (voice != NULL) {
                if (voice->status == NUMUSIC_VOICE_PLAYPENDING || voice->status == NUMUSIC_VOICE_PLAYING) {
                    return -5;
                }
                if (voice->Load(track, selected_subtrack) != 0) {
                    return voice->Cue();
                }
            }
        }
        voice = FindIdleVoice();
        if (voice == NULL || voice->Load(track, track_index) == 0) {
            return -5;
        }
        return voice->Cue();
    }
    return -3;
}

i32 NuMusic::PlayTrackI(u32 class_mask, u32 prepare_only) {
    if (this == NULL) {
        return -1;
    }
    if (the_music_player == NULL) {
        return -1;
    }
    if (album == NULL) {
        return -2;
    }
    Track *track = album->GetTrack(class_mask);
    if (track == NULL || track->file_indexes[track_index] == -1) {
        return -3;
    }
    if (track->clazz != 0x10) {
        if (FindVoiceByClassAndStatus(0x10, NUMUSIC_VOICE_PLAYPENDING) != NULL) {
            return CueTrack(class_mask);
        }
        if (FindVoiceByClassAndStatus(0x10, NUMUSIC_VOICE_PLAYING) != NULL) {
            return CueTrack(class_mask);
        }
    }
    Voice *voice = FindVoiceByTrack(track);
    if (voice != NULL) {
        return voice->Play();
    }
    if (track->clazz == 8) {
        voice = FindVoiceByClass(8);
        if (voice != NULL) {
            if (voice->status != NUMUSIC_VOICE_IDLE && voice->status != NUMUSIC_VOICE_PAUSED) {
                return -5;
            }
            if (voice->Load(track, track_index) != 0) {
                return voice->Play();
            }
            return -5;
        }
    }
    if (track->clazz == 0x10) {
        StopAll(0);
    }
    voice = FindIdleVoice();
    if (voice == NULL || voice->Load(track, track_index) == 0 || prepare_only != 0) {
        return -5;
    }
    return voice->Play();
}

i32 NuMusic::PlayTrack(u32 class_mask, u32 prepare_only) {
    return PlayTrackI(class_mask, prepare_only);
}

i32 NuMusic::PlayTrack(u32 class_mask) {
    return PlayTrack(class_mask, 0);
}

extern "C" f32 NuSoundLog10(f32 value) {
    return (f32)log10((f64)value);
}

extern "C" i32 NuSoundAbs(i32 value) {
    return abs(value);
}

extern "C" f32 NuSoundLog10b(f32 value) {
    return (f32)log10((f64)value);
}

extern "C" {
    NUVEC nusound_special_positions[5] = {0};
}

extern "C" i32 NuSound3InitV(VARIPTR *cursor, VARIPTR end, i32 device_parameter, i32 token, ...) {
    PC_SOUND_INIT_CONFIG config;
    va_list args;
    i32 i;
    if (NuSound3Initialized != 0) {
        return 1;
    }
    for (i = 0; i < 5; ++i) {
        nusound_special_positions[i].x = FLT_MAX;
        nusound_special_positions[i].y = FLT_MAX;
        nusound_special_positions[i].z = FLT_MAX;
    }
    config.cursor = cursor;
    config.end = end;
    config.device_parameter = device_parameter;
    config.sample_table = NULL;
    config.sample_capacity = 64;
    config.option_14 = 0;
    config.option_18 = 0x1fff;
    config.option_1c = 1;
    config.option_20 = 0;
    config.option_24 = 0;
    va_start(args, token);
    while (token != 0) {
        switch (token) {
            case 1:
                config.sample_table = va_arg(args, SFX_FILE_INFO *);
                break;
            case 2:
                config.sample_capacity = va_arg(args, i32) + 16;
                break;
            case 3:
                config.option_14 = va_arg(args, i32);
                break;
            case 4:
                config.option_18 = va_arg(args, i32);
                break;
            case 5:
                config.option_1c = va_arg(args, i32);
                break;
            case 6:
                config.option_20 = va_arg(args, i32);
                /* Case 6 consumes two consecutive values. */
                config.option_24 = va_arg(args, i32);
                break;
            case 11:
                config.option_24 = va_arg(args, i32);
                break;
        }
        token = va_arg(args, i32);
    }
    va_end(args);
    return PCSoundInitialize(&config);
}

/* Both wrappers are uncalled. */
extern "C" i32 NuSound3InitTable(SFX_FILE_INFO *samples, i32 sample_count, i32 device_parameter) {
    VARIPTR end;
    end.void_ptr = NULL;
    return NuSound3InitV(NULL, end, device_parameter, 1, samples, 2, sample_count, 0);
}

extern "C" i32 NuSound3InitDefault(SFX_FILE_INFO *samples) {
    VARIPTR end;
    end.void_ptr = NULL;
    return NuSound3InitV(NULL, end, 3, 1, samples, 2, 400, 0);
}

i32 NuMusic::StopTrack(u32 class_mask, i32 fade) {
    i32 result = 0;
    Track *tracks[6];
    i32 i;
    Voice *voice;

    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    if (album == NULL) {
        return 0;
    }
    if (album->GetTracks(class_mask, tracks) != 0) {
        for (i = 0; i < 6; ++i) {
            if (tracks[i] != NULL) {
                voice = FindVoiceByTrack(tracks[i]);
                if (voice != NULL) {
                    if (voice->status == NUMUSIC_VOICE_PLAYPENDING || voice->status == NUMUSIC_VOICE_PLAYING) {
                        if ((fade & 1) != 0) {
                            voice->flags_word |= 1;
                            voice->fade_rate = -1.0f;
                        } else {
                            NuSound3StopStereoStream(voice->stream_index * 2);
                            if (voice->status != NUMUSIC_VOICE_IDLE_PENDING) {
                                voice->status = NUMUSIC_VOICE_IDLE_PENDING;
                                voice->play_time = 0.0f;
                            }
                        }
                        result = 1;
                    } else if (voice->status == NUMUSIC_VOICE_PAUSED_PENDING || voice->status == NUMUSIC_VOICE_PAUSED) {
                        NuSound3StopStereoStream(voice->stream_index * 2);
                        if (voice->status != NUMUSIC_VOICE_IDLE_PENDING) {
                            voice->status = NUMUSIC_VOICE_IDLE_PENDING;
                            voice->play_time = 0.0f;
                        }
                        result = 1;
                    }
                }
            }
        }
    }
    return result;
}

i32 NuMusic::SetTrackEntryTimeByClass(u32 class_mask, f32 time) {
    Album *selected_album;
    i32 index;

    if (this == NULL) {
        return 0;
    }
    if (the_music_player == NULL) {
        return 0;
    }
    selected_album = album;
    if (selected_album != NULL) {
        index = ClassToIX(class_mask);
        if (index != -1) {
            selected_album->tracks[index]->start_offset = MAX(0.0f, time);
            return 1;
        }
    }
    return 0;
}
