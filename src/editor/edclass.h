#pragma once

/* The editor's object classes and their members. */

#include "editor/edcommon.h"
#include "editor/edstream.h"

#ifdef __cplusplus
/* EdRef.member_offset pseudo ids (0x80000000 | n) of the editor classes whose members are not plain offsets; each
 * is named after the label its class registers ("Light" for EdRefRTL). */
#define EDREF_FOG_NAME 0x80000002
#define EDREF_FOG_FOG_COLOUR 0x80000003
#define EDREF_FOG_FOG_ALPHA 0x80000004
#define EDREF_FOG_HAZE_COLOUR 0x80000005
#define EDREF_FOG_HAZE_DENSITY 0x80000006
#define EDREF_FOG_BLUR_DENSITY 0x80000007
#define EDREF_FOG_DOF_F_STOP 0x80000008
#define EDREF_FOG_POSITION 0x80000009
#define EDREF_KNOT_SPLINE 0x80000001
#define EDREF_KNOT_RADIUS 0x80000002
#define EDREF_KNOT_POS 0x80000003
#define EDREF_KNOT_IN 0x80000004
#define EDREF_KNOT_OUT 0x80000005
#define EDREF_LIGHT_NAME 0x80000002
#define EDREF_LIGHT_POS_ROT 0x80000003
#define EDREF_LIGHT_TYPE 0x80000004
#define EDREF_LIGHT_CAST_SHADOWS 0x80000006
#define EDREF_LIGHT_SPECULAR 0x80000007
#define EDREF_LIGHT_INNER 0x80000008
#define EDREF_LIGHT_OUTER 0x80000009
#define EDREF_LIGHT_ASSOCIATE_IDS 0x8000000a
#define EDREF_LIGHT_EXCLUDE_IDS 0x8000000b
#define EDREF_LIGHT_USER_ID 0x8000000c
#define EDREF_LIGHT_GROUP_ID 0x8000000d
#define EDREF_LIGHT_MODIFIER_ID 0x8000000e
#define EDREF_PLACEABLE_LEDFILE 0x80000001
#define EDREF_PLACEABLE_ATTRIBUTES 0x80000002
#define EDREF_PLACEABLE_NAME 0x80000003
#define EDREF_PLACEABLE_PARAMS 0x80000005
#define EDREF_SPECIAL_OBJECT_OBJECT 0x80000008
#define EDREF_SPECIAL_OBJECT_VISIBLE 0x80000009
#define EDREF_SPECIAL_OBJECT_COLLISION 0x8000000a
#define EDREF_SPLINE_STEP 0x80000001
#define EDREF_SPLINE_HEIGHT 0x80000002
#define EDREF_SPLINE_DROP 0x80000003
#define EDREF_SPLINE_CLOSED 0x80000004

/* EdRef.attributes, the bits the EdRef constructor sets from the member's type name. */
#define EDREF_ATTR_POINTER 0x40000000 /* the type name ends in '*' */
#define EDREF_ATTR_CLASS 0x80000000   /* not a registered type: a registered class */
/* The attributes a class registers a member with; GetAttributeData and FindMember look a member up by one. */
#define EDREF_ATTR_FLAGS 0x1              /* "Attributes": the object's flag word */
#define EDREF_ATTR_NAME 0x2               /* the object's name (the knot's spline name) */
#define EDREF_ATTR_POSITION 0x8           /* "pos x/y/z" in the property editor */
#define EDREF_ATTR_ROTATION 0x10          /* "rot x/y/z" */
#define EDREF_ATTR_SCALE 0x20             /* "scale x/y/z" */
#define EDREF_ATTR_RADIUS 0x40            /* the object's radius (picking, the selection sphere) */
#define EDREF_ATTR_LED_FILE 0x100         /* "LEDFile": the scene the object belongs to */
#define EDREF_ATTR_NOT_IN_STATE 0x400000  /* left out of the state streams (SaveState, LoadState) */
#define EDREF_ATTR_NOT_IN_FILE 0x10000000 /* left out of the .led file streams */
/* EdClass.flags: the RegisterClass flags; AddType folds the members' EDREF_ATTR_CLASS_MEMBER bits in, so a class
 * flag EDREF_ATTR_POSITION means it has a position member. The NOT_IN_STATE and NOT_IN_FILE bits apply to the
 * whole class and also to an object whose flag word has them. */
#define EDREF_ATTR_CLASS_MEMBER 0x17a
#define EDCLASS_SELECTED_SPHERE 0x80 /* the editor draws a sphere around its selected objects */
#define EDCLASS_CLONE_ONLY 0x4000000 /* new objects are clones of the selected one, matched by name in a stream */
#define EDCLASS_RENDER_ALL 0x8000000 /* the editor renders its objects while they are not selected */
#define EDCLASS_HIDDEN 0x20000000    /* left out of the class menus */
/* EdStream.flags. */
#define EDSTREAM_STATE 0x400000 /* a state stream (SaveState, LoadState), not a .led file */

/* A class's members, in declaration order. */
struct EdRefList : public CSList<EdRef> {}; // size 0xc

class EdRef : public CSListLink<EdRef> { // size 0x28
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void *operator new(size_t, void *memory) {
        return memory;
    }

    EdRef(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control, i32 group);

    EdRef();

    virtual void *GetMemberObject(void *object) const;
    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;

    i32 type_id;           // 0x0c
    char *name;            // 0x10
    i32 member_offset;     // 0x14
    i32 size;              // 0x18
    i32 attributes;        // 0x1c
    EdControl *control;    // 0x20
    i32 replication_group; // 0x24

    i32 GetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size);
    i32 SetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size);
    void CheckType(i32 requested_type) const;
    i32 GetTypeSize(i32 requested_type, i32 data_size) const;
    void Serialise(EdStream &stream, i32 *class_mapping);
};

/* A member reference bound to the object (or sub-object) that holds it. */
struct EdMember {     // size 0x8
    void *object;     // 0x0
    EdRef *reference; // 0x4

    i32 GetAttributeValue(i32 attribute, i32 requested_type, void *data, i32 data_size);

    i32 SetAttributeValue(i32 attribute, i32 requested_type, void *data, i32 data_size);
};

inline EdRef::EdRef() {
}

inline i32 EdMember::GetAttributeValue(i32 attribute, i32 requested_type, void *data, i32 data_size) {
    return reference->GetAttributeData(object, attribute, requested_type, data, data_size);
}

inline i32 EdMember::SetAttributeValue(i32 attribute, i32 requested_type, void *data, i32 data_size) {
    return reference->SetAttributeData(object, attribute, requested_type, data, data_size);
}

/* The editor's per-frame input state: the camera
 * view, the cursor ray and 40 logical inputs with press/release/repeat
 * edges. */
struct EdInputContext {    // size 0x260
    VuVec view_position;   // 0x000
    VuVec view_direction;  // 0x010
    VuVec ray_start;       // 0x020
    VuVec ray_direction;   // 0x030
    struct FRAME_PAD *pad; // 0x040
    f32 delta_time;        // 0x044
    f32 current_time;      // 0x048
    f32 repeat_window;     // 0x04c
    u8 held[40];           // 0x050
    u8 pressed[40];        // 0x078
    u8 released[40];       // 0x0a0
    u8 repeated[40];       // 0x0c8
    u8 cleared[40];        // 0x0f0
    f32 values[40];        // 0x118
    f32 repeat_times[40];  // 0x1b8
    u8 reserved_258[8];    // 0x258

    EdInputContext();
    void Set(i32 input, f32 value, f32 repeat_delay);

    void SetInput(i32 input, i32 value, f32 repeat_delay);

    void Clear(i32 input);
    f32 Get(i32 input);
    f32 GetPress(i32 input);
    f32 GetRelease(i32 input);
    f32 GetHold(i32 input);
    f32 GetRepeat(i32 input);
    void Update(struct nucamera_s *camera, struct FRAME_PAD *new_pad, f32 elapsed, bool menu_active);
};

inline void EdInputContext::SetInput(i32 input, i32 value, f32 repeat_delay) {
    Set(input, value, repeat_delay);
}

/* A registered editor value type. */
struct EdType {                                 // size 0xc
    char *name;                                 // 0x0
    i32 size;                                   // 0x4
    void (*serialise)(EdStream &, void *, i32); // 0x8

    void Serialise(EdStream &stream);
};

/* A registered editor class: its member list and object interface. */
struct EdClass {                                                                // size 0x18
    char *name;                                                                 // 0x00
    i32 flags;                                                                  // 0x04
    EdRefList members;                                                          // 0x08
    EdClassInterface *object_interface; /* "interface" is an objbase.h macro */ // 0x14

    i32 FindMember(EdMember *result, void *object, i32 attributes, i32 recursive);
    i32 GetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size);
    i32 SetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size);
    i32 SerialiseObjectHeader(EdStream &stream, void *object);
    void CopyObject(void *destination, void *source);
    void AddType(EdRef *member);
    EdRef *FindTypeRef(char *member_name, i32 recursive);
    EdRef *FindTypeRef(i32 attributes, i32 recursive);
    void *FindObject(char *object_name);
    i32 GetStreamClasses(EdStream &stream, i32 *stream_classes, i32 &count, i32 capacity);
    void Serialise(EdStream &stream, i32 *class_mapping);
    void SerialiseObject(EdStream &stream, void *object);
    void SerialiseObject(EdStream &stream, void *object, EdClass *schema, struct EdRegistry *registry);

    i32 HasFlags(i32 mask) {
        return (flags & mask) != 0;
    }
};
#endif
