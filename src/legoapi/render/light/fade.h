#pragma once

#include "nu2api/nucore/common.h"

#include "legoapi/legoapi_types.h"
#include "nu2api/nu3d/nuhspecial.h"

#ifdef __cplusplus
class Fade : public FadeBase {
  public:
    Fade() {
    }

    ~Fade() {
    }

    void Init(FADEINFO_s *state);
    void InitFade();
    void UpdateFade();
    void DrawFade();

    FADETYPE_VALUE GetFadeType() const {
        return FADE_TYPE_SCREEN;
    }
};

class FadeWipe : public FadeBase {
  public:
    FadeWipe() {
    }

    ~FadeWipe() {
    }

    void Init(FADEINFO_s *state);
    void InitFade();
    void UpdateFade();
    void DrawFade();

    FADETYPE_VALUE GetFadeType() const {
        return FADE_TYPE_WIPE;
    }
};

class FadeStillWipe : public FadeBase {
  public:
    FadeStillWipe() {
    }

    ~FadeStillWipe() {
    }

    void Init(FADEINFO_s *state);
    void InitFade();
    void UpdateFade();
    void DrawFade();

    FADETYPE_VALUE GetFadeType() const {
        return FADE_TYPE_STILL_WIPE;
    }
};

class FadeStill : public FadeBase {
  public:
    FadeStill() {
    }

    ~FadeStill() {
    }

    void Init(FADEINFO_s *state);
    void InitFade();
    void UpdateFade();
    void DrawFade();

    FADETYPE_VALUE GetFadeType() const {
        return FADE_TYPE_STILL;
    }
};

inline FadeSystem::FadeSystem() {
}

inline FadeSystem::~FadeSystem() {
}

extern "C" {
    extern Fade fade;
    extern FadeWipe fadeWipe;
    extern FadeStillWipe fadeStillWipe;
    extern FadeStill fadeStill;
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
    void FadeLoop_DrawObj(f32 alpha);
    extern struct NUGSCN_s *FadeLoop_ObjScene;
    void FadeLoop_SetObj(struct NUGSCN_s *scene, char *name);
    extern nuhspecial_s FadeLoop_ObjHSpecial;
#ifdef __cplusplus
}
#endif
