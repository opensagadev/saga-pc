#pragma once

/* The base of the editor tools and the objects they select. */

#include "editor/edclass.h"

#ifdef __cplusplus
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
    void ReviveAll(i32 flags);
};

/* ClassEditor's tools, in registration order. */
class EdToolList : public CSList<EdTool> {}; // size 0xc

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
    i32 GetAveragePosition(struct VuVec &average);
    i32 GetAveragePosition(struct VuVec &average, f32 &radius);
    i32 IsInList(ClassObject object);
    i32 IsInList(void *object, EdRef *reference);
    i32 IsInList(struct EdClass *object_class);
};
#endif
