#pragma once

#include "nu2api/nucore/common.h"

struct GIZSPINNER_s;
struct addgizmotype_s;

#ifdef __cplusplus
extern "C" {
#endif
    extern i32 spinner_gizmotype_id;
    extern i16 GizSpinnerGDeb_Fail[3];
    extern i32 LEGOTHINGSSCENE_TER_SPINBASE;
    extern i32 LEGOTHINGSSCENE_TER_SPINARM;
    void GizSpinner_Update(struct GIZSPINNER_s *spinner);
    struct addgizmotype_s *Spinner_RegisterGizmo(i32 type_id);
#ifdef __cplusplus
}
#endif
