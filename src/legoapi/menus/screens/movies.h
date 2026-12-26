#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
extern "C" {
#endif
    void Movies_ConfigureList(char *, VARIPTR *, VARIPTR *);
    void MoviesListNoOp(char *path, ...);
    i32 Movie_Play(char *name, VARIPTR *buffer, VARIPTR *buffer_end, f32 frame_time, i32 (*input_fn)(void), f32 volume);
#ifdef __cplusplus
}
#endif
