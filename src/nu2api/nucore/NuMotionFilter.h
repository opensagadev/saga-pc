#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nucore/NuMotionFilterGen.h"

#ifdef __cplusplus

class NuMotionFilter : public NuMotionFilterGen { // size 0xa0
  public:
    NuMotionFilter();
    virtual ~NuMotionFilter();
};

#endif
