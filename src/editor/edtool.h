#pragma once

/* The base of the editor tools and the objects they select. */

#include "editor/edclass.h"

#ifdef __cplusplus
/* Transform gizmo of the class editor. */
class EdManipulator { // size 0x80
  public:
    EdManipulator();
    virtual i32 Process(EdInputContext &input, ClassObjectList &objects);
    virtual void Render(ClassObjectList &objects);

    i32 selected_attribute; // 0x10
    i32 attribute_selected; // 0x14
    i32 selected_axis;      // 0x18
    VuVec first_axis;       // 0x20
    VuVec second_axis;      // 0x30
    VuVec last_point;       // 0x40
    VuVec delta;            // 0x50
    VuVec cursor;           // 0x60
    i32 start_angle;        // 0x70
    i32 last_angle;         // 0x74
    i32 angle_delta;        // 0x78

    static f32 Scale;
    static i32 AxisColour[8];

    void GetAxisLocators(VuVec &origin, VuVec *points, VuMtx *matrix);
    void DrawAxis(VuVec &origin, VuMtx *matrix);
    void DrawRotator(VuVec &origin);
    i32 SelectAxis(EdInputContext &input, VuVec &origin, VuVec &first, VuVec &second, VuMtx *matrix);
    i32 SelectRotator(EdInputContext &input, VuVec &center, VuVec &plane);
};

class EdTool : public CSListLink<EdTool> { // size 0xc
  public:
    EdTool() {
    }

    virtual ~EdTool() {
    }

    virtual void Initialise(variptr_u &, variptr_u &, i32) {
    }

    virtual char const *GetName() {
        return "";
    }

    virtual i32 Process(struct EdInputContext &) {
        return 0;
    }

    virtual void Render() {
    }
};

/* The objects the registry has defunct, oldest first. */
struct EdDefunctList : public CSList<EdDefunctListEntry> { // size 0xc

    EdDefunctList();
    void ReviveAll(i32 flags);
};

/* ClassEditor's tools, in registration order. */
class EdToolList : public CSList<EdTool> { // size 0xc
  public:
    EdToolList();
};

struct EdDefunctListEntry : public CSListLink<EdDefunctListEntry> { // size 0x10
    EdDefunctListEntry();
    EdClass *object_class; // 0x8
    void *object;          // 0xc
};

/* An editor object together with its class and the member it was picked by. */
struct ClassObject {   // size 0xc
    EdClass *ed_class; // 0x0
    void *object;      // 0x4
    EdRef *reference;  // 0x8

    ClassObject() : ed_class(NULL), object(NULL), reference(NULL) {
    }

    ClassObject(EdClass *object_class, void *object_data) : ed_class(object_class), object(object_data), reference(NULL) {
    }

    i32 GetAttributeData(i32 attribute, i32 requested_type, void *data, i32 data_size);
    i32 SetAttributeData(i32 attribute, i32 requested_type, void *data, i32 data_size);
    void CopyObject(ClassObject &source);

    void Assign(EdClass *object_class, void *object_data) {
        ed_class = object_class;
        object = object_data;
    }

    void ClearObject() {
        ed_class = NULL;
        object = NULL;
    }

    i32 IsValid() {
        return object != NULL;
    }

    bool IsSameObject(ClassObject &other) {
        return object == other.object && reference == other.reference;
    }

    bool IsDifferentObject(ClassObject &other) {
        if (object != other.object) {
            return true;
        }
        return false;
    }

    void Set(char *name);
    void GetName(char *destination, i32 size);
};

/* A selection list node. */
struct ClassObjectListEntry : public CSListLink<ClassObjectListEntry> { // size 0x14
    ClassObject item;                                                   // 0x08

    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(ClassObjectListEntry));
    }

    ClassObjectListEntry();
};

struct ClassObjectList : public CSList<ClassObjectListEntry> { // size 0xc

    ClassObjectList();
    i32 GetAveragePosition(struct VuVec &average);
    i32 GetAveragePosition(struct VuVec &average, f32 &radius);
    i32 IsInList(ClassObject object);
    i32 IsInList(void *object, EdRef *reference);
    i32 IsInList(struct EdClass *object_class);
};
#endif
