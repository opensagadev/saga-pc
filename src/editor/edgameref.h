#pragma once

/* The level editor's references to members of lights and fog zones, which are not plain fields. */

#include "editor/edclass.h"
#include "nu2api/nucore/common.h"

#ifdef __cplusplus
/* Editor member references into a light. member_offset carries a pseudo id
 * (0x80000002 up) instead of a byte offset. */
class EdRefRTL : public EdRef {
  public:
    static void *operator new(size_t size);

    EdRefRTL(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control);

    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;
};

/* Editor member references into a fog zone; colours are edited as 0..1
 * vectors, alphas and the low-quality density as 0..1 against 128. */
class EdRefFog : public EdRef {
  public:
    static void *operator new(size_t size);

    EdRefFog(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control);

    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;
};

inline void *EdRefRTL::operator new(size_t size) {
    return theMemoryManager.AllocPool(size, 1);
}

inline void *EdRefFog::operator new(size_t size) {
    return theMemoryManager.AllocPool(size, 1);
}
#endif
