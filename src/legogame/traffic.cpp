#include <new>
#include "gamelib/util/Utilities.h"
#include "legoapi/characters/motion/gameanim.h"
#include "legoapi/core/input/qrand.h"
#include "legoapi/items/objects/legoapi_traffic.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/misc/gamemain.h"
#include "legoapi/world/world.h"
#include "legoapi/world/world_shared.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d/nuportal.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/nuanim3.h"
#include "nu2api/nucore/nulist.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nufile/nufpar.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nurand.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/nucore/nuvuvec.h"

/* Vehicle models a traffic system and one animation can name (TRAFFICANIMSYS_s.vehicles, TRAFFICANIM_s.vehicle_indices). */
enum traffic_limits { TRAFFIC_MAX_VEHICLES = 16 };

/* Room mask of a vehicle in every room: a room byte of 0xff in TRAFFICANIM_s.rooms. */
static const u32 TRAFFIC_ALL_ROOMS = 0xffffffffU;

extern "C" void TrafficNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

static TRAFFICANIM_s *parse_trafficanim = 0;

static void TrafficAnim_yoffset(NUFPAR *parser) {
    if (parse_trafficanim != NULL) {
        parse_trafficanim->y_offset = NuFParGetFloat(parser);
    }
}

static WORLDINFO *parse_worldinfo = 0;

static TRAFFICANIMSYS_s *parse_trafficanimsys = 0;

static TRAFFICANIM_s reference_trafficanim = {0};

static NUFPCOMJMP TrafficAnim_ConfigKeywords[] = {{"yoffset", TrafficAnim_yoffset}, {NULL, NULL}};

static void Traffic_animobj(NUFPAR *parser) {
    nuhspecial_s special;
    NUINSTANIM *instance;
    TRAFFICANIM_s *animation;
    if (NuFParGetWord(parser) == 0) {
        return;
    }
    if (NuSpecialFind(parse_worldinfo->current_gscn, &special, parser->word_buffer_ptr, 1) == 0) {
        return;
    }
    instance = (NUINSTANIM *)NuSpecialGetInstAnim(&special);
    if (instance == NULL || parse_trafficanimsys->animation_count >= 64) {
        return;
    }
    animation = &parse_trafficanimsys->animations[parse_trafficanimsys->animation_count++];
    *animation = reference_trafficanim;
    animation->special = special;
    animation->tfactor = instance->tfactor;
    animation->animation = animation->special.scene->instance_animation_data[instance->animation_index];
    parse_trafficanim = animation;
    NuFParPushCom(parser, TrafficAnim_ConfigKeywords);
    while (NuFParGetWord(parser) != 0) {
        NuFParInterpretWord(parser);
    }
    NuFParPopCom(parser);
}

static void Traffic_frame_interval(NUFPAR *parser) {
    reference_trafficanim.frame_interval = NuFParGetFloat(parser);
}

static void Traffic_rand_interval(NUFPAR *parser) {
    reference_trafficanim.random_interval = NuFParGetFloat(parser);
}

static void Traffic_tfactor(NUFPAR *parser) {
    reference_trafficanim.tfactor = NuFParGetFloat(parser);
}

static i32 Traffic_FindVehicle(char *name) {
    i32 i;
    if (name != NULL && parse_worldinfo != NULL && parse_trafficanimsys != NULL) {
        for (i = 0; i < parse_trafficanimsys->vehicle_count; ++i) {
            if (NuStrICmp(name, NuSpecialGetName(&parse_trafficanimsys->vehicles[i])) == 0) {
                return i;
            }
        }
        if (parse_trafficanimsys->vehicle_count >= TRAFFIC_MAX_VEHICLES) {
            return -1;
        }
        if (NuSpecialFind(parse_worldinfo->current_gscn, &parse_trafficanimsys->vehicles[parse_trafficanimsys->vehicle_count], name, 1) !=
            0) {
            parse_trafficanimsys->vehicle_count++;
            return parse_trafficanimsys->vehicle_count - 1;
        }
    }
    return -1;
}

static void Traffic_vehicle(NUFPAR *parser) {
    i32 index;
    if (NuFParGetWord(parser) == 0 || parse_trafficanimsys == NULL || reference_trafficanim.vehicle_count >= TRAFFIC_MAX_VEHICLES) {
        return;
    }
    index = Traffic_FindVehicle(parser->word_buffer_ptr);
    if (index >= 0) {
        reference_trafficanim.vehicle_indices[reference_trafficanim.vehicle_count++] = (i8)index;
    }
}

i32 traffic_portalling = 1;

static NUFPCOMJMP Traffic_ConfigKeywords[] = {{"animobj", Traffic_animobj},
                                              {"frame_interval", Traffic_frame_interval},
                                              {"rand_interval", Traffic_rand_interval},
                                              {"tfactor", Traffic_tfactor},
                                              {"vehicle", Traffic_vehicle},
                                              {NULL, NULL}};

void TrafficAnimSys_Configure(WORLDINFO *world, char *config) {
    NUFPAR *parser;
    VARIPTR old_buffer;
    VARIPTR old_end;
    i32 parsing;
    i32 i;
    i32 frame;
    TRAFFICANIM_s *animation;
    NUMTX matrix;
    i16 room;
    f32 end_frame;
    world->trafficanim_sys = NULL;
    if (world->current_gscn == NULL) {
        return;
    }
    parser = NuFParCreateMem("Traffic", config, 0xffff);
    if (parser == NULL) {
        return;
    }
    old_buffer = world->giz_buffer;
    old_end = world->buffer_end;
    world->trafficanim_sys = (TRAFFICANIMSYS_s *)GameBufferAlloc(&world->giz_buffer, &world->buffer_end, sizeof(TRAFFICANIMSYS_s));
    if (world->trafficanim_sys == NULL) {
        return;
    }
    parse_worldinfo = world;
    parse_trafficanimsys = world->trafficanim_sys;
    memset(&reference_trafficanim, 0, sizeof(reference_trafficanim));
    NuFParPushCom(parser, Traffic_ConfigKeywords);
    parsing = 0;
    while (NuFParGetLine(parser) != 0) {
        if (NuFParGetWord(parser) == 0) {
            continue;
        }
        if (parsing) {
            if (NuStrICmp(parser->word_buffer_ptr, "traffic_end") == 0) {
                parsing = 0;
            } else {
                NuFParInterpretWord(parser);
            }
        } else if (NuStrICmp(parser->word_buffer_ptr, "traffic_start") == 0) {
            parsing = 1;
            memset(&reference_trafficanim, 0, sizeof(reference_trafficanim));
            reference_trafficanim.frame_interval = 15.0f;
            reference_trafficanim.random_interval = 5.0f;
            reference_trafficanim.tfactor = 1.0f;
        }
    }
    NuFParPopCom(parser);
    NuFParDestroy(parser);
    if (parse_trafficanimsys->animation_count != 0) {
        animation = parse_trafficanimsys->animations;
        for (i = 0; i < parse_trafficanimsys->animation_count; ++i, ++animation) {
            if (animation->animation == NULL) {
                continue;
            }
            end_frame = NuAnimEndFrameOld(animation->animation);
            animation->end_frame = end_frame;
            animation->room_frame_interval = (f32)(((f64)end_frame - 1.0) * (1.0 / 256.0));
            for (frame = 0; frame < 256; ++frame) {
                EvalAnim(&animation->special, (f32)((f32)frame * animation->room_frame_interval + 1.0), &matrix, 1);
                matrix.m31 += animation->y_offset;
                animation->rooms[frame] = -1;
                room = NuPortalWhichRoom(world->current_gscn, &matrix.translation);
                if (room >= 64) {
                    room = -1;
                }
                if (room >= 0) {
                    animation->rooms[frame] = (i8)room;
                }
            }
        }
    } else {
        world->giz_buffer = old_buffer;
        world->buffer_end = old_end;
        world->trafficanim_sys = NULL;
    }
    parse_trafficanimsys = NULL;
    parse_worldinfo = NULL;
}

/* Moves an instance from the free list to the active list and starts it on the animation at the given frame; a
   vehicle index outside 0..15 picks a random vehicle of the animation. NULL when there is nothing to spawn. */
static TRAFFICANIMINSTANCE_s *TrafficAnimSys_Spawn(TRAFFICANIMSYS_s *system, TRAFFICANIM_s *animation, i32 vehicle_index, f32 frame) {
    TRAFFICANIMINSTANCE_s *instance = NULL;
    if (system != NULL && animation != NULL && animation->vehicle_count != 0) {
        instance = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetHead(&system->free_instances));
        if (instance != NULL) {
            NuLinkedListRemove(&system->free_instances, &instance->link);
            NuLinkedListAppend(&system->active_instances, &instance->link);
            instance->frame = frame;
            if (vehicle_index < 0 || vehicle_index >= TRAFFIC_MAX_VEHICLES) {
                vehicle_index = qrand() / (0xffff / animation->vehicle_count + 1);
            }
            instance->animation = animation;
            instance->vehicle_index = vehicle_index;
        }
    }
    return instance;
}

/* Returns an active instance to the free list. */
static TRAFFICANIMINSTANCE_s *TrafficAnimSys_Free(TRAFFICANIMSYS_s *system, TRAFFICANIMINSTANCE_s *instance) {
    if (system != NULL && instance != NULL) {
        NuLinkedListRemove(&system->active_instances, &instance->link);
        instance->link.next = NULL;
        NuLinkedListAppend(&system->free_instances, &instance->link);
    }
    return instance;
}

void TrafficAnimSys_Reset(TRAFFICANIMSYS_s *system) {
    i32 i;
    struct TRAFFICANIM_s *animation;
    i32 animation_index;
    NULISTHDR *free_list;
    NULISTHDR *active_list;
    if (system == NULL) {
        return;
    }
    free_list = &system->free_instances;
    memset(free_list, 0, sizeof(*free_list));
    active_list = &system->active_instances;
    memset(active_list, 0, sizeof(*active_list));
    memset(system->instances, 0, sizeof(system->instances));

    for (i = 0; i < 500; ++i) {
        NuLinkedListAppend(free_list, &system->instances[i].link);
    }

    animation = system->animations;
    for (animation_index = 0; animation_index < system->animation_count; ++animation_index, ++animation) {
        f32 frame = 0.0f;
        while (frame < animation->end_frame) {
            if (TrafficAnimSys_Spawn(system, animation, -1, frame) == NULL) {
                break;
            }
            frame += animation->frame_interval - animation->random_interval + animation->random_interval * 2.0f * NuRandFloat();
        }

        animation->next_spawn_time =
            animation->frame_interval - animation->random_interval + animation->random_interval * 2.0f * NuRandFloat();
    }
}

extern "C" void TrafficAnimSys_Update(TRAFFICANIMSYS_s *system) {
    struct TRAFFICANIMINSTANCE_s *instance;
    struct TRAFFICANIM_s *animation;
    i32 animation_index;
    if (system == NULL) {
        return;
    }

    instance = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetHead(&system->active_instances));
    while (instance != NULL) {
        TRAFFICANIMINSTANCE_s *next = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetNext(&system->active_instances, &instance->link));
        TRAFFICANIM_s *animation = instance->animation;
        instance->frame += animation->tfactor * FRAMETIME * 60.0f;
        if (instance->frame > animation->end_frame) {
            TrafficAnimSys_Free(system, instance);
        }
        instance = next;
    }

    animation = system->animations;
    for (animation_index = 0; animation_index < system->animation_count; ++animation_index, ++animation) {
        animation->next_spawn_time -= animation->tfactor * FRAMETIME * 60.0f;
        if (animation->next_spawn_time <= 0.0f) {
            TrafficAnimSys_Spawn(system, animation, -1, 0.0f);

            animation->next_spawn_time =
                animation->frame_interval - animation->random_interval + animation->random_interval * 2.0f * NuRandFloat();
        }
    }
}

extern "C" void TrafficAnimSys_Draw(TRAFFICANIMSYS_s *system) {
    i32 room;
    NUMTX matrix;
    if (system == NULL) {
        return;
    }

    if (traffic_portalling != 0) {
        struct TRAFFICANIMINSTANCE_s *instance;
        u32 visible_rooms = 0;
        for (room = 0; room < WORLD->current_gscn->portal_info.num_rooms && room < 32; ++room) {
            if (WORLD->rooms_visible_ptr[room] != 0) {
                visible_rooms |= 1U << room;
            }
        }

        instance = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetHead(&system->active_instances));
        while (instance != NULL) {
            i32 frame_index = (i32)((instance->frame - 1.0f) / instance->animation->room_frame_interval);
            if (frame_index < 256) {
                u32 animation_rooms;
                u8 room = instance->animation->rooms[frame_index];
                if (room == 0xff) {
                    animation_rooms = TRAFFIC_ALL_ROOMS;
                } else {
                    animation_rooms = 1U << room;
                }
                room = instance->animation->rooms[frame_index + 1];
                if (room == 0xff) {
                    animation_rooms = TRAFFIC_ALL_ROOMS;
                } else {
                    animation_rooms |= 1U << room;
                }

                if (animation_rooms == TRAFFIC_ALL_ROOMS || (visible_rooms & animation_rooms) != 0) {
                    EvalAnim(&instance->animation->special, instance->frame, &matrix, 1);
                    matrix.m31 += instance->animation->y_offset;
                    NuSpecialDrawAt(&system->vehicles[instance->vehicle_index], &matrix);
                }
            }

            instance = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetNext(&system->active_instances, &instance->link));
        }
    } else {
        TRAFFICANIMINSTANCE_s *instance = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetHead(&system->active_instances));
        while (instance != NULL) {
            TRAFFICANIM_s *animation = instance->animation;
            if (animation->disabled == 0) {
                EvalAnim(&animation->special, instance->frame, &matrix, 1);
                matrix.m31 += instance->animation->y_offset;
                NuSpecialDrawAt(&system->vehicles[instance->vehicle_index], &matrix);
            }
            instance = (TRAFFICANIMINSTANCE_s *)(NuLinkedListGetNext(&system->active_instances, &instance->link));
        }
    }
}
