#pragma once

/* The placeable objects of the level editor: splines and scene objects. */

#include "editor/edbaseeditor.h"
#include "editor/edcontrols.h"
#include "editor/edsplineblock.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nucore/NuDynamicLight.h"

#ifdef __cplusplus
/* Base interface for placeable scene objects; scene_id is the object-type ID
 * PlaceableHelper::RegisterObjectType assigns (-1 until registered). */
class PlaceableInterface : public EdClassInterface { // size 0xc
  public:
    PlaceableInterface() : scene_id(-1) {
    }

    i32 GetObjectTypeId() {
        return scene_id;
    }

    i32 OwnsObject(Placeable *object) {
        return scene_id == object->GetSceneId();
    }

    virtual ~PlaceableInterface() {
    }

    Placeable *Find(char *name);
    i32 Find(char *name, Placeable **objects, i32 capacity);
    i32 DebugOutputObjects();

    i32 scene_id; // 0x8
};

/* Property control for a sound effect name: the button lists every sound
 * effect, and picking one plays it and stores its name. */
class EdSfxNameControl : public EdStringControl { // size 0x10
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdSfxNameControl));
    }

    EdSfxNameControl();
    virtual ~EdSfxNameControl();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    static void cbChanged(eduimenu_s *, eduiitem_s *, u32);
    static void cbButton(eduimenu_s *menu, eduiitem_s *item, u32);
    static void cbSelectSfx(eduimenu_s *menu, eduiitem_s *item, u32);
};

/* A string member naming a placeable: the button lists every placeable,
 * and holding the pick input over an editor object names that object. */
class PlaceableNameControl : public EdStringControl { // size 0x14
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(PlaceableNameControl));
    }

    PlaceableNameControl();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Process(EdInputContext &input);
    virtual void Render();
    static void cbButton(eduimenu_s *parent, eduiitem_s *item, u32);
    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbSelectObject(eduimenu_s *, eduiitem_s *item, u32);

    i32 reserved_10; // 0x10
};

struct SplinePointList : public CSList<SplinePointBlock> {
    SplinePointList() {
    }

    ~SplinePointList() {
        SplinePointBlock *block;
        while ((block = First()) != NULL) {
            Remove(block);
            delete block;
        }
    }

    i32 GetNumPoints();
    i32 GetPoint(i32 index, VuVec &point);
    void AddPoint(VuVec &point);
    void Clear();
    void Draw();
};

/* One spline control point: its position and the two tangent handles. */
struct SplineKnot : public CSListLink<SplineKnot> { // size 0x50

    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(SplineKnot));
    }

    VuVec position;       // 0x10
    VuVec in_tangent;     // 0x20
    VuVec out_tangent;    // 0x30
    SplineObject *spline; // 0x40
    i16 led_file;         // 0x44

    SplineKnot() {
        led_file = Placeable::CurrentLedFile;
    }

    void Smooth();
};

struct SplineKnotList : public CSList<SplineKnot> {
    SplineKnotList() {
    }

    ~SplineKnotList() {
        SplineKnot *knot;
        while ((knot = first) != NULL) {
            Remove(knot);
            delete knot;
        }
    }

    i32 GetPoint(i32 index, VuVec &point);
};

/* A named editor spline; the knot list is followed by its generated points. */
class SplineObject : public CSListLink<SplineObject> { // size 0x58
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(SplineObject));
    }

    SplineObject() {
        led_file = Placeable::CurrentLedFile;
    }

    virtual ~SplineObject() {
    }

    char *GetName() {
        return name;
    }

    char name[32];          // 0x0c
    SplineKnotList knots;   // 0x2c
    SplinePointList points; // 0x38
    i16 led_file;           // 0x44
    u16 reserved_46;        // 0x46
    f32 step;               // 0x48
    f32 height;             // 0x4c
    i32 drop;               // 0x50
    i32 closed;             // 0x54

    /* The terrain ray is never cast here; a dropping spline is just
     * lowered by 10. */
    void DropPoint(VuVec &point);
    void Draw(i32 selected, i32 straight, i32 show_points, f32);
    void GenBezierPoints();
    void GenLinearPoints();

    void GenPoints() {
        if (step < SplineMinStep) {
            GenLinearPoints();
        } else {
            GenBezierPoints();
        }
    }

    void ReverseKnots();
    void SmoothKnots();
    SplineObject *Clone();
};

/* The splines of the level, in creation order. */
struct SplineObjectList : public CSList<SplineObject> {
    SplineObjectList() {
    }
};

/* The spline object class, theSplineHelper. */
class SplineHelper : public EdClassInterface { // size 0x18
  public:
    virtual ~SplineHelper() {
    }

    SplineHelper();
    virtual void ClearLevel(i32 level);

    virtual void Flush() {
        objects.Clear();
    }

    virtual i32 GetNumObjects();
    virtual void *GetNextObject(void *object);
    virtual void *CreateObject(void *data, i32 guid, i32 flags);
    virtual void DestroyObject(void *object, i32 flags);
    virtual void Process(void *object, EdInputContext &input);
    virtual void Render(void *object, i32 selected);

    virtual void PreLoadInitialisation(MemoryBuffer *, MemoryBuffer *);
    virtual void PostLoadInitialisation(MemoryBuffer *, MemoryBuffer *);
    virtual void SerialiseObject(EdStream &stream, void *object);
    virtual void AddMenuItems(eduimenu_s *menu);
    using EdClassInterface::GetNextObject;
    void Initialise();
    SplineObject *Find(char *name);
    i32 Find(char *name, SplineObject **objects, i32 capacity);

    SplineObjectList objects; // 0x08
    i32 auto_generate_points; // 0x14

    static void cbEdSplineAutoGenPoints(eduimenu_s *menu, eduiitem_s *item, u32 buttons);
    static void cbEdSplineReGenPoints(eduimenu_s *menu, eduiitem_s *item, u32 buttons);
    static void cbEdSplineReverseSpline(eduimenu_s *menu, eduiitem_s *item, u32 buttons);
    static void cbEdSplineSmoothKnot(eduimenu_s *menu, eduiitem_s *item, u32 buttons);
    static void cbEdSplineSmoothSpline(eduimenu_s *menu, eduiitem_s *item, u32 buttons);
};

/* Spline knot editing: position and tangent references of the knot class. */
class KnotHelper : public EdClassInterface { // size 0x14
  public:
    virtual ~KnotHelper() {
    }

    KnotHelper() {
    }

    virtual void Flush() {
    }

    virtual i32 GetNumObjects();
    virtual void *GetNextObject(void *object);
    virtual void *CreateObject(void *data, i32 guid, i32 flags);
    virtual void DestroyObject(void *object, i32 flags);
    virtual void Process(void *object, EdInputContext &input);
    virtual void Render(void *object, i32 selected);
    virtual f32 DistanceToObject(VuVec &start, VuVec &end, void *object, EdRef **reference);
    using EdClassInterface::DistanceToObject;

    EdRef *position_ref;    // 0x08
    EdRef *in_tangent_ref;  // 0x0c
    EdRef *out_tangent_ref; // 0x10
};

struct MemBufferAllocator {};

/* Editor subsystem; storage is owned by the level editor buffer, so the
 * deleting destructor never frees. */
class EdSubSystem : public MemBufferAllocator, public CSListLink<EdSubSystem> { // size 0xc
  public:
    static void operator delete(void *) {
    }

    virtual ~EdSubSystem() {
    }

    virtual void SubInitialise(variptr_u &, variptr_u &, i32) {
    }

    virtual void SubReset() {
    }

    virtual void SubProcess(f32) {
    }

    virtual void SubRender() {
    }
};

/* The registered editor subsystems, in registration order. */
struct EdSubSystemList : public CSList<EdSubSystem> {
    EdSubSystemList();
};

/* A special object of a loaded scene, edited through its handle. */
class SpecialObject : public Placeable { // size 0x24
  public:
    SpecialObject();
    virtual const char *GetName() const;
    virtual f32 GetRadius() const;
    virtual const VuMtx *GetInitialTransform() const;
    virtual void SetInitialTransform(const VuMtx *matrix);
    virtual const VuMtx *GetCurrentTransform() const;
    virtual void SetCurrentTransform(const VuMtx *matrix);
    virtual const VuVec *GetInitialPosition() const;
    virtual void SetInitialPosition(const VuVec *position);
    virtual const VuVec *GetCurrentPosition() const;
    virtual void SetCurrentPosition(const VuVec *position);
    virtual void Render(const VuMtx *matrix) const;
    virtual nuhspecial_s *GetNuHSpecial();
    virtual i32 Exists() const;
    virtual i32 GetNumMtls() const;
    virtual NUMTL *GetMtl(i32 index) const;
    virtual i32 GetVisibility() const;
    virtual void SetVisibility(i32 visible);
    virtual i32 GetCollision() const;
    virtual void SetCollision(i32 enabled);

    /* The engine's special handle; its accessors take a non-const pointer. */
    mutable nuhspecial_s special; // 0x18
};

/* One special of a level scene; editor_owned marks the editor-created
 * SceneInstance copies, hidden ones are skipped by iteration and drawing. */
class SceneObject : public SpecialObject { // size 0x2c
  public:
    static void *operator new(size_t, void *memory) {
        return memory;
    }

    static void operator delete(void *memory);
    SceneObject();
    virtual ~SceneObject();
    virtual Placeable *Clone(i32 attributes) const;

    i32 IsEditorOwned() {
        return editor_owned;
    }

    i32 editor_owned; // 0x24
    i32 hidden;       // 0x28
};

/* Editor-created copy of a scene object with its own transforms. */
class SceneInstance : public SceneObject, public CSListLink<SceneInstance> { // size 0xd0
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);
    SceneInstance();
    virtual const char *GetName() const;
    virtual void SetName(const char *value);
    virtual const VuMtx *GetInitialTransform() const;
    virtual void SetInitialTransform(const VuMtx *matrix);
    virtual const VuMtx *GetCurrentTransform() const;
    virtual void SetCurrentTransform(const VuMtx *matrix);
    virtual const VuVec *GetInitialPosition() const;
    virtual void SetInitialPosition(const VuVec *position);
    virtual const VuVec *GetCurrentPosition() const;
    virtual void SetCurrentPosition(const VuVec *position);
    virtual void Render(const VuMtx *matrix) const;
    virtual i32 GetVisibility() const;
    virtual void SetVisibility(i32 visible);

    VuMtx initial_transform; // 0x40
    VuMtx current_transform; // 0x80
    i32 visibility;          // 0xc0
};

/* The scene instances the editor owns, in creation order. */
struct SceneInstanceList : public CSList<SceneInstance> {
    SceneInstanceList();
};

/* Editor class for the specials of the loaded scenes plus the instances the
 * editor creates from them. */
class SceneObjectHelper : public PlaceableInterface, public EdSubSystem { // size 0xb0
  public:
    SceneObjectHelper() : show_hidden_wire(1) {
    }

    virtual void ClearLevel(i32 level);
    virtual void Flush();
    virtual i32 GetNumObjects();
    virtual void *GetNextObject(void *object);
    virtual void *CreateObject(void *data, i32 guid, i32 flags);
    virtual void DestroyObject(void *object, i32 flags);
    virtual void UpdateLists(MemoryBuffer *first, MemoryBuffer *second);
    virtual void PreLoadInitialisation(MemoryBuffer *first, MemoryBuffer *second);
    virtual void PostLoadInitialisation(MemoryBuffer *, MemoryBuffer *);
    virtual void AddMenuItems(eduimenu_s *menu);
    virtual void SubRender();
    void SetSceneFilter(char *filter);
    void Initialise();
    using EdClassInterface::GetNextObject;

    static void cbEdSceneObjectShowHiddenSolid(eduimenu_s *, eduiitem_s *item, u32);
    static void cbEdSceneObjectShowHiddenWire(eduimenu_s *, eduiitem_s *item, u32);
    static void cbEdSceneObjectShowOwnedObjects(eduimenu_s *, eduiitem_s *item, u32);

    u32 reserved_18;            // 0x18
    SceneObject *scenes[10];    // 0x1c
    i32 scene_counts[10];       // 0x44
    i32 scene_object_count;     // 0x6c
    i32 iteration_object_index; // 0x70
    i32 iteration_scene_index;  // 0x74
    char scene_filter[32];      // 0x78
    SceneInstanceList owned;    // 0x98
    i32 show_hidden_solid;      // 0xa4
    i32 show_hidden_wire;       // 0xa8
    i32 show_owned_objects;     // 0xac
};

/* Property control of a special-object member: the button lists the
 * special objects of the loaded scenes, the typed name picks one by name. */
class EdSpecialObjectControl : public EdControl { // size 0x14
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);
    EdSpecialObjectControl();
    virtual ~EdSpecialObjectControl();
    virtual void Process(EdInputContext &input);
    virtual void Render();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);

    /* Takes the scene object with the typed name, if there is one. */
    void GetVal(nuhspecial_s &value) {
        reference->GetMemberData(object, EdType_NuHSpecial, &value, 0);
    }

    void SetVal(nuhspecial_s &value) {
        reference->SetMemberData(object, EdType_NuHSpecial, &value, 0, NULL);
    }

    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbSelectObject(eduimenu_s *, eduiitem_s *item, u32);
    static void cbButton(eduimenu_s *parent, eduiitem_s *item, u32);

    Placeable *highlighted_object; // 0x10
};

#endif
