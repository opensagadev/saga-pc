#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus
extern "C" {
#endif
    void Movies_ConfigureList(char *, VARIPTR *, VARIPTR *);
    void MoviesListNoOp(char *path, ...);
#ifdef __cplusplus
}
#endif
