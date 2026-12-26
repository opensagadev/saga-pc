#pragma once

/* The editors of the level editor and the base of the objects they place. */

#include "editor/edtool.h"

#ifdef __cplusplus
/* LevelEditor's editors, in registration order. */
class BaseEditorList : public CSList<BaseEditor> {}; // size 0xc

class BaseEditor : public CSListLink<BaseEditor> { // size 0x10
  public:
    BaseEditor() {
    }

    virtual ~BaseEditor() {
    }

    virtual void Initialise(variptr_u &, variptr_u &, i32);

    virtual char const *GetName() {
        return "";
    }

    virtual i32 ReadBlock(DATAPTR *) {
        return 0;
    }

    virtual void WriteBlock(i32) {
    }

    virtual void Serialise(EdStream &) {
    }

    virtual void ClearLevel(i32) {
    }

    virtual void Flush() {
    }

    virtual void Enter() {
    }

    virtual void Exit() {
    }

    virtual void Process(struct EdInputContext &) {
    }

    virtual void Render() {
    }

    virtual void AddMenuItems(struct eduimenu_s *) {
    }

    /* Editor file blocks: a 16-byte header (type, size, two spare words) whose
     * size is patched in when the block ends, padded to 16 bytes. */
    static void WriteBeginBlock(NUFILE file, i32 type);

    static void WriteEndBlock(NUFILE file);
    static void WriteMetaData(NUFILE file, i32 type, i32 version, i32 count);
    void ReadBuffer(void **destination, void *source, i32 size);

    i32 id; // 0xc
    static i32 blockStart[8];
    static i32 blockDepth;
};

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

    i32 GetSelectedAttribute() {
        return selected_attribute;
    }

    VuVec &GetCursor() {
        return cursor;
    }

    void GetAxisLocators(VuVec &origin, VuVec *points, VuMtx *matrix);
    void DrawAxis(VuVec &origin, VuMtx *matrix);
    void DrawRotator(VuVec &origin);
    i32 SelectAxis(EdInputContext &input, VuVec &origin, VuVec &first, VuVec &second, VuMtx *matrix);
    i32 SelectRotator(EdInputContext &input, VuVec &center, VuVec &plane);
};

/* The class/object editor, theClassEditor. */
class ClassEditor : public BaseEditor { // size 0x70
  public:
    ClassEditor();

    virtual ~ClassEditor() {
    }

    virtual void Initialise(variptr_u &, variptr_u &, i32);

    virtual char const *GetName() {
        return "Class Editor";
    }

    virtual i32 ReadBlock(DATAPTR *);
    virtual void WriteBlock(i32);
    virtual void Serialise(EdStream &);
    virtual void ClearLevel(i32);
    virtual void Flush();
    virtual void Enter();
    virtual void Exit();
    virtual void Process(struct EdInputContext &);
    virtual void Render();
    virtual void AddMenuItems(struct eduimenu_s *);

    EdToolList tools;                 // 0x10
    EdTool *active_tool;              // 0x1c
    EdManipulator *manipulator;       // 0x20
    ClassObjectList selected_objects; // 0x24
    ClassObject current_object;       // 0x30
    i32 sphere_colour;                // 0x3c
    ClassObject pending_object;       // 0x40
    struct eduimenu_s *menu;          // 0x4c
    VuVec snap_ray;                   // 0x50
    f32 snap_distance;                // 0x60
    i32 snap_mode;                    // 0x64
    i32 mode;                         // 0x68
    i32 class_filter;                 // 0x6c

    void DrawObjectSphere(struct ClassObject &selected, i32 colour);
    static void cbEdFilterLED(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdLevelSelectAll(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdLevelDeselectAll(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    void PreSaveInitialisation();
    void PostSaveInitialisation();
    void UpdateLists(MemoryBuffer *first, MemoryBuffer *second);
    void UpdateSnapRay(struct VuVec &position);
    void PreLoadInitialisation(MemoryBuffer *first, MemoryBuffer *second);
    void PostLoadInitialisation(MemoryBuffer *first, MemoryBuffer *second);
    i32 SelectObject(struct ClassObject &object, i32 mode);
    i32 IsUniqueName(char *name);
    void MakeUniqueName(char const *name, char *destination, i32 size);
    i32 IsSelectedObject(struct ClassObject &object);
    i32 IsSelectedObject(void *object, EdRef *reference);
    i32 IsSelectedClass(struct EdClass *object_class);
    void SnapPoint(struct VuVec &point);
    i32 Editable(void *object, struct EdClass *object_class, i32 index);
    void SetMode(i32 new_mode);
    void UpdateClassFilter(struct EdInputContext &input);
    void UpdateSelectedObjects(struct EdInputContext &input);
    void DestroySelectedObjects();
    void DestroySelectedObjectsNow();
    void SelectLED(i32 class_id);
    void ViewSelected();
    void FocusSelected();
    void InitialiseObject(struct ClassObject &object);
    i32 CreateObject(struct ClassObject &object);
    i32 CreateObject(struct EdClass *object_class);
    i32 CreateObject(i32 class_id);
    i32 FindNearestObject(struct VuVec &point, struct ClassObject &nearest, i32 filter);
    i32 FindNearestObject(struct VuVec &point, struct ClassObject &nearest, ClassObject &after, i32 filter);
    i32 FindNearestObject(struct VuVec &origin, VuVec &direction, struct ClassObject &nearest, i32 filter);
    i32 FindNearestObject(struct VuVec &origin, VuVec &direction, struct ClassObject &nearest, ClassObject &after, i32 filter);
    static i32 cbEdCreateClassNewObject(i32 class_id);
    static i32 cbEdCopySelectedObject(struct EdInputContext &input);
    static void SetViewMenuHilight(struct eduimenu_s *menu);
    static void cbDestroyMenu(struct eduimenu_s *menu, struct eduimenu_s *);
    static void cbDestroyObject(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassDeleteObject(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassFileMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassModeMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassNewMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassNewObject(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassRemoveDuplicates(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSelectClassMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSelectObject(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSelectObjectMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSetMode(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSetPinned(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSetSnap(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSetView(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassSnapMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassToolsMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbEdClassViewMenu(struct eduimenu_s *parent, struct eduiitem_s *item, u32 buttons);
    static void cbFileSelected(struct eduimenu_s *menu, struct eduiitem_s *item, u32 buttons);

    i32 GetSelectedAttribute() {
        if (manipulator != NULL) {
            return manipulator->GetSelectedAttribute();
        }
        return 0;
    }

    void SetActiveTool(EdTool *tool) {
        active_tool = tool;
    }

    void SetCurrentObject(ClassObject &object) {
        current_object = object;
    }

    void SetSphereColour(i32 value) {
        sphere_colour = value;
    }

    i32 IsCurrentObject(ClassObject &object) {
        return current_object.IsSameObject(object);
    }

    ClassObjectList &SelectedObjects() {
        return selected_objects;
    }

    /* Appends the tool to the class editor's tool list. */
    void RegisterTool(EdTool &tool);

    ClassObject &CurrentObject() {
        return current_object;
    }
};

class EditorSettings { // size 0xc
  public:
    EditorSettings();

    virtual ~EditorSettings() {
    }

    void AddMenuItems(struct eduimenu_s *menu);
    void Serialise(EdStream &stream);
    f32 cursor_radius; // 0x4
    i32 snap_terrain;  // 0x8
};

/* Base of every placeable level-editor object. */
class Placeable { // size 0x18
  public:
    i16 scene_id;    // 0x04
    i16 led_file;    // 0x06
    i32 attributes;  // 0x08
    EdString name;   // 0x0c
    EdString params; // 0x10
    u32 reserved_14; // 0x14

    static i16 CurrentLedFile;

    Placeable() : scene_id(0), led_file(CurrentLedFile), attributes(0), reserved_14(0) {
    }

    virtual ~Placeable() {
    }

    virtual Placeable *Clone(i32) const {
        return NULL;
    }

    virtual void Reset() {
    }

    virtual const char *GetName() const {
        const char *value = name.GetText();
        return value ? value : "No Name";
    }

    void SetParams(const char *value) {
        params.Set(value);
    }

    virtual void SetName(const char *value) {
        name.Set(value);
    }

    virtual f32 GetRadius() const {
        return 1.0f;
    }

    virtual const struct VuMtx *GetInitialTransform() const {
        return NULL;
    }

    virtual void SetInitialTransform(const struct VuMtx *) {
    }

    virtual const struct VuMtx *GetCurrentTransform() const {
        return NULL;
    }

    virtual void SetCurrentTransform(const struct VuMtx *) {
    }

    virtual const struct VuVec *GetInitialPosition() const;
    virtual void SetInitialPosition(const struct VuVec *position);
    virtual const struct VuVec *GetCurrentPosition() const;
    virtual void SetCurrentPosition(const struct VuVec *position);

    virtual void Render(const struct VuMtx *) const {
    }

    i32 GetSceneId() {
        return scene_id;
    }

    i32 GetAttributes() {
        return attributes;
    }

    void SetAttributes(i32 value) {
        attributes = value;
    }

    char *GetParams() {
        return params.GetText();
    }

    i32 GetLedFile() {
        return led_file;
    }

    void SetLedFile(i16 value) {
        led_file = value;
    }
};
#endif
