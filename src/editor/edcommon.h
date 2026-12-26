#pragma once

#include "nu2api/nucore/common.h"

#include "gameapi/edtools/EdObjectNotifier.h"
#include "globals.h"
#include "legoapi/legoapi_types.h"
#include "nu2api/nucore/nuvuvectype.h"
#include "nu2api/numath/nuvec.h"

struct LevelEditorScene;
struct numtl_s;

struct FRAME_PAD;
struct eduiiattr_s;
struct eduiitem_s;
struct eduimenu_s;
struct nucamera_s;
struct numtx_s;
struct VuVec;

/* NewPrim: the primitive the editor's immediate drawing has open (EdDrawBegin, EdDrawLineSegment, EdDrawPolyTri). */
#define EDDRAW_PRIM_NONE 0
#define EDDRAW_PRIM_PENDING 1 /* EdDrawBegin set the material, NuPrim3DBegin not called yet */
#define EDDRAW_PRIM_LINES 2
#define EDDRAW_PRIM_TRIANGLES 3

#ifdef __cplusplus
extern "C" {
#endif
    void EdDrawBegin(i32 index);
    void EdDrawEnd(void);
    void EdDrawPolyCylinder(struct numtx_s *matrix, f32 half_height, f32 radius, f32 top_radius, i32 segments, i32 colour, i32 cap_bottom,
                            i32 cap_top);
    extern struct numtl_s *edLevel2dMtl;
    extern struct numtl_s *edLevel3dMtl;
    extern struct numtl_s *edLevelTexMtl;
    extern struct eduimenu_s *edLevelActiveMenu;
    extern struct eduimenu_s *edLevelDestroyThisMenu2;
    extern struct eduimenu_s *edLevelDestroyThisMenu;
    extern struct eduimenu_s *edLevelNextMenu;
    extern struct eduimenu_s *edLevelPinnedMenu;
    extern i32 EdLevelFnt;
    extern i32 EdLevelFntScale;
    extern i32 NewPrim;
    extern i32 edLevelDestroyActiveMenu;
    extern i32 edlevel_mouseandkeyboard;
    extern i32 pad_disabled;
    extern struct eduiiattr_s EdLevelAttr;
    void EdDrawLineArrow(NUMTX *transform, f32 size, i32 colour);
    void EdDrawLineCircleX(struct VuVec *centre, f32 radius, i32 colour, i32 segments);
    void EdDrawLineCircleY(struct VuVec *centre, f32 radius, i32 colour, i32 segments);
    void EdDrawLineCircleZ(struct VuVec *centre, f32 radius, i32 colour, i32 segments);
    void EdDrawLineCross(NUVEC *position, f32 size, i32 colour);
    void EdDrawLineCube(NUMTX *transform, f32 size, i32 colour);
    void EdDrawLineSegment(NUVEC *a, NUVEC *b, i32 colour);
    void EdDrawLineSphere(NUVEC *center, f32 radius, f32 scale, i32 colour);
    void EdDrawMtx(NUMTX *matrix);
    void EdDrawPolyArrow(struct VuVec *from, struct VuVec *to, i32 segments, i32 colour, f32 min_radius, f32 max_radius, f32 radius_scale,
                         f32 radius_bias);
    void EdDrawPolyAxis(NUMTX *transform, f32 size, i32 opacity);
    void EdDrawPolyCylinderEx(struct VuVec *start, struct VuVec *end, i32 sides, i32 colour, i32 cap_colour, f32 radius, f32 limit,
                              f32 offset);
    void EdDrawPolySector(NUVEC *center, f32 radius, i32 axis, i32 first_angle, i32 last_angle, i32 colour, i32 segments);
    void EdDrawPolyTri(NUVEC *a, NUVEC *b, NUVEC *c, i32 colour);
    extern f32 rtl_helper_radius;
    void cbRtlHelperModifiers(struct eduimenu_s *parent, struct eduiitem_s *item, u32 data);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
struct DATAPTR;
struct EdClass;
struct EdInputContext;
struct EdMember;
class EdControl;
class EdRef;
struct ClassObject;
struct ClassObjectList;
struct ClassObjectListEntry;
class SceneObject;
class Placeable;
class EdStream;
class EdFileOutputStream;
class EdFileInputStream;
struct MemoryBuffer;

void EdTrace(...);
class BaseEditor;
struct EdDefunctListEntry;
extern i32 EdType_Char;
extern i32 EdType_Short;
extern i32 EdType_Int;
extern i32 EdType_Float;
extern i32 EdType_VuVec;
extern i32 EdType_VuMtx;
extern i32 EdType_NuVec;
extern i32 EdType_NuMtx;
extern i32 EdType_Colour3;
extern i32 EdType_NuHSpecial;

struct EdManipulator;
class SplineObject;
class SplinePointBlock;
class SceneInstance;
class EdSubSystem;
extern f32 SplineMinStep;
#endif

#ifdef __cplusplus

/* Editor object-class interface. MSVC lays
 * overloaded virtuals out in reverse declaration order, so the filtered
 * GetNextObject sits in slot 4 and the two-vector DistanceToObject in slot 27. */
class EdClassInterface { // size 0x8
  public:
    EdClassInterface() : object_class(NULL) {
    }

    virtual ~EdClassInterface() {
    }

    virtual void ClearLevel(i32) {
    }

    virtual void Flush() = 0;
    virtual i32 GetNumObjects() = 0;
    virtual void *GetNextObject(void *object) = 0;
    virtual void *GetNextObject(void *object, i32 (*filter)(void *));
    virtual void *CreateObject(void *data, i32 guid, i32 flags) = 0;
    virtual void DestroyObject(void *object, i32 flags) = 0;

    virtual void DefunctObject(void *) {
    }

    virtual void ReviveObject(void *) {
    }

    virtual void SetObjectGuid(void *, i32) {
    }

    virtual i32 GetObjectGuid(void *) {
        return 0;
    }

    virtual i32 GetConstructorData(void *, void *, i32) {
        return 0;
    }

    virtual void Construct(void *, void *) {
    }

    virtual void Process(void *, EdInputContext &) {
    }

    virtual void Render(void *, i32) {
    }

    virtual void EnterEditor() {
    }

    virtual void ExitEditor() {
    }

    virtual void EnterLevel() {
    }

    virtual void ExitLevel() {
    }

    virtual void UpdateLists(MemoryBuffer *, MemoryBuffer *) {
    }

    virtual void PreLoadInitialisation(MemoryBuffer *, MemoryBuffer *) {
    }

    virtual void PostLoadInitialisation(MemoryBuffer *, MemoryBuffer *) {
    }

    virtual void PreSaveInitialisation() {
    }

    virtual void PostSaveInitialisation() {
    }

    virtual void SerialiseObject(EdStream &, void *) {
    }

    virtual f32 DistanceToObject(VuVec &start, VuVec &end, void *object, EdRef **reference);
    virtual f32 DistanceToObject(VuVec &position, void *object, EdRef **reference);

    virtual void AddMenuItems(struct eduimenu_s *) {
    }

    virtual void Import() {
    }

    EdClass *object_class; // 0x4
};

/* Intrusive list link; non-polymorphic, so it sits
 * after the vtable pointer of the classes that derive from it. */
template <class T> class CSListLink {
  public:
    /* Retail's standalone copies of this constructor (0x6c1260, 0x6c6400, ...)
     * test this against NULL before clearing the links. */
    CSListLink() {
        CSListLink *link = this;
        if (link != NULL) {
            link->next = NULL;
            link->previous = NULL;
        }
    }

    T *Next() {
        return next;
    }

    T *Next() const {
        return next;
    }

    T *Previous() {
        return previous;
    }

    T *next;
    T *previous;
};

/* Doubly linked list of CSListLink<T> entries with a count. The editor's
 * named lists derive from it. */
template <class T> class CSList {
  public:
    CSList() : first(NULL), last(NULL), count(0) {
    }

    T *First() {
        return first;
    }

    T *First() const {
        return first;
    }

    T *Last() {
        return last;
    }

    /* Forgets the entries without unlinking them. */
    void Clear() {
        last = NULL;
        first = NULL;
        count = 0;
    }

    /* A NULL position puts the entry at the head. */
    void InsertBefore(T *entry, T *position) {
        if (position != NULL) {
            entry->next = position;
            entry->previous = position->previous;
            if (position->previous != NULL) {
                position->previous->next = entry;
            } else {
                first = entry;
            }
            position->previous = entry;
            count++;
        } else {
            entry->next = first;
            entry->previous = NULL;
            if (first != NULL) {
                first->previous = entry;
            }
            if (last == NULL) {
                last = entry;
            }
            count++;
            first = entry;
        }
    }

    /* A NULL position appends the entry. */
    void InsertAfter(T *entry, T *position) {
        if (position != NULL) {
            entry->previous = position;
            entry->next = position->next;
            if (position->next != NULL) {
                position->next->previous = entry;
            } else {
                last = entry;
            }
            position->next = entry;
            count++;
        } else {
            entry->next = NULL;
            entry->previous = last;
            if (last != NULL) {
                last->next = entry;
            }
            last = entry;
            if (first == NULL) {
                first = entry;
            }
            count++;
        }
    }

    void Remove(T *entry) {
        if (entry->next != NULL) {
            entry->next->previous = entry->previous;
        } else {
            last = entry->previous;
        }
        if (entry->previous != NULL) {
            entry->previous->next = entry->next;
        } else {
            first = entry->next;
        }
        entry->next = NULL;
        entry->previous = NULL;
        count--;
    }

    i32 Count() {
        return count;
    }

    T *first;
    T *last;
    i32 count;
};
#endif
