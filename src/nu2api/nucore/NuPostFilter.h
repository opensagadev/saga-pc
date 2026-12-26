#pragma once

#include "nu2api/nucore/common.h"

#include "nu2api/nucore/NuPostFilterGen.h"

#ifdef __cplusplus

class NuPostFilter : public NuPostFilterGen { // size 0xc
  public:
    NuPostFilter();

    virtual ~NuPostFilter() {
    }
};

#endif
