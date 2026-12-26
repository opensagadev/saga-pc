#pragma once

/* The level editor and the registry of its classes. */

#include "editor/edbaseeditor.h"
#include "gameapi/edtools/edcam.h"

#ifdef __cplusplus
struct EdDefunctList : public CSList<EdDefunctListEntry> { // size 0xc

    EdDefunctList();
    void ReviveAll(i32 flags);
};

struct EdDefunctListEntry : public CSListLink<EdDefunctListEntry> { // size 0x10
    EdClass *object_class;                                          // 0x8
    void *object;                                                   // 0xc
};

/* The editor's type/class registry, theRegistry. */
struct EdRegistry { // size 0x44

    struct NameMapping {
        char *source;
        char *destination;
    };

    i32 initialised;               // 0x00
    EdType *types;                 // 0x04
    EdClass *classes;              // 0x08
    NameMapping *mappings;         // 0x0c
    EdObjectNotifier **notifiers;  // 0x10
    i32 (*create_object_guid)();   // 0x14
    i32 type_capacity;             // 0x18
    i32 type_count;                // 0x1c
    i32 class_capacity;            // 0x20
    i32 class_count;               // 0x24
    i32 mapping_capacity;          // 0x28
    i32 object_count;              // 0x2c
    i32 notifier_capacity;         // 0x30
    i32 notifier_count;            // 0x34
    EdDefunctList defunct_objects; // 0x38

    void Initialise(VARIPTR &buffer, VARIPTR &, i32 max_classes, i32 max_types, i32 max_mappings, i32 max_notifiers);
    void Flush();
    i32 RegisterType(char *name, i32 size, void (*serialise)(EdStream &, void *, i32));
    void RegisterBaseTypes();
#pragma push_macro("RegisterClass")
#undef RegisterClass
    EdClass *RegisterClass(char *name, EdClassInterface *object_interface, i32 flags);
#pragma pop_macro("RegisterClass")
    i32 AddMapping(char *source, char *destination);
    char *MapName(char *name);
    i32 GetTypeId(char *name);
    EdType *GetType(char *name);
    EdType *GetType(i32 index);
    i32 GetClassId(char *name);
    i32 GetClassId(EdClass *object_class);
    EdClass *GetClass(char *name);
    EdClass *GetClass(i32 index);

    i32 GetClassCount() {
        return class_count;
    }

    void ClassIFaceProcess(i32 class_id, void *object, EdInputContext &context);
    void ClassIFaceProcess(EdClass *object_class, void *object, EdInputContext &context);
    void ClassIFaceRender(i32 class_id, void *object, i32 flags);
    void ClassIFaceRender(EdClass *object_class, void *object, i32 flags);
    void AddObjectNotifier(EdObjectNotifier *notifier);
    void NotifyCreateObject(void *object, EdClass *object_class, void *source, i32 index, i32 context, i32 flags);
    void NotifyDestroyObject(void *object, EdClass *object_class, i32 index, i32 flags);
    void NotifyDefunctObject(void *object, EdClass *object_class, i32 flags);
    void NotifyReviveObject(void *object, EdClass *object_class, i32 flags);
    void *CreateObject(EdClassInterface *object_interface, void *source, i32 index, i32 guid, i32 flags);
    void *CreateObject(EdClassInterface *object_interface, void *source, i32 flags);
    void DestroyObject(EdClassInterface *object_interface, void *object, i32 index, i32 flags);
    void DefunctObject(EdClassInterface *object_interface, void *object, i32 index, i32 flags);
    void GetStreamClassMapping(EdStream &stream, i32 *mapping, i32 &count, i32 capacity);
    void Serialise(EdStream &stream);
    void SerialiseObjects(EdStream &stream, EdRegistry *source_registry);
};

extern EdRegistry theRegistry;

extern ClassEditor theClassEditor;

/* The level editor thing, theLevelEditor. */
class LevelEditor : public BaseThing { // size 0x10b0
  public:
    LevelEditor();

    virtual char const *GetName() {
        return "LevelEditor";
    }

    virtual void ProcessEvenWhenPaused(struct ThingProcessData *);
    virtual void Display(ThingRenderData *);

    void SetPadText(i32 buttons, char *text);
    void RegisterEditor(BaseEditor &editor);
    void ClearLevel(i32 index);
    void Initalise(variptr_u &buffer, variptr_u &buffer_end, i32 from_front);
    void AddInfoText(char *text);

    void CreateMenu();
    void CreateEditorList(struct eduimenu_s *parent, struct eduiitem_s *item);
    void Enter();
    void Exit();
    struct NUGSCN_s *GetScene(i32 index);
    struct LevelEditorScene *GetEdScene(i32 index);
    void Flush();
    i32 WriteStream(EdFileOutputStream &stream);
    i32 ReadStream(EdFileInputStream &stream);
    i32 Save();
    void BeginMultiLoad(variptr_u *buffer, variptr_u *buffer_end);
    void EndMultiLoad(variptr_u *buffer, variptr_u *buffer_end);
    i32 SaveState(i32 scene_index, variptr_u *buffer, variptr_u *buffer_end);
    i32 SaveState(variptr_u *buffer, variptr_u *buffer_end);
    void SetSaveFilename(char *name);
    void Reset();
    i32 AddScene(char *name, struct NUGSCN_s *scene, i32 active);
    i32 FindSceneId(char *name);
    i32 IsEditable(i32 index);
    i32 Load(char *filename, variptr_u *buffer, variptr_u *buffer_end, i32 flags);
    i32 LoadState(variptr_u *buffer, variptr_u *buffer_end, variptr_u *scratch_begin, variptr_u *scratch_end, variptr_u *file_begin,
                  variptr_u *file_end);
    void DrawInfoText(char **lines, i32 count, i32 x, i32 y, i32 available_width, i32 available_height, i32 text_colour, i32 background);

    void SetMultiLoadActive(bool value) {
        multi_load_active = value;
    }

    void SetLoading(u8 value) {
        loading = value;
    }

    void SetDestroyingObjects(u8 value) {
        destroying_objects = value;
    }

    i16 GetCurrentLedFile() {
        return current_led_file;
    }

    void SetCurrentLedFile(i16 value) {
        current_led_file = value;
    }

    i32 GetResetPending() {
        return reset_pending;
    }

    void SetCameraPosition(VuVec &position) {
        VuVec &camera = *reinterpret_cast<VuVec *>(camera_position);
        camera = position;
        edcamSetPos(&camera.xyz);
    }

    f32 *GetCameraPosition() {
        return camera_position;
    }

    void SetCursorColour(i32 value) {
        cursor_colour = value;
    }

    i32 GetPickingEnabled() {
        return picking_enabled;
    }

    void SetPickingEnabled(i32 value) {
        picking_enabled = value;
    }

    void SetMenuButtonEnabled(i32 value) {
        menu_button_enabled = value;
    }

    i32 IsMenuActive() {
        return edLevelActiveMenu != NULL;
    }

    i32 GetCameraEnabled() {
        return camera_enabled;
    }

    void SetActiveEditor(BaseEditor *editor) {
        active_editor = editor;
    }

    struct NUGSCN_s *FindScene(char *name);
    i32 IsSceneActive(struct NUGSCN_s *scene);
    void SetNextMenu(struct eduimenu_s *menu);
    char *StoreText(char *text);

    f32 camera_position[4];       // 0x0010
    i32 camera_angle_x;           // 0x0020
    i32 camera_angle_y;           // 0x0024
    i32 camera_enabled;           // 0x0028
    i32 cursor_colour;            // 0x002c
    i32 picking_enabled;          // 0x0030
    f32 overlay_alpha;            // 0x0034
    i32 menu_button_enabled;      // 0x0038
    i32 editor_buffer_from_front; // 0x003c
    EdInputContext input;         // 0x0040
    u8 loading;                   // 0x02a0
    u8 destroying_objects;        // 0x02a1
    u8 reserved_0x2a2[2];         // 0x02a2
    i32 editable_scene_count;     // 0x02a4
    i32 reset_pending;            // 0x02a8
    LevelEditorScene scenes[10];  // 0x02ac
    BaseEditorList editors;       // 0x093c
    BaseEditor *active_editor;    // 0x0948
    char save_filename[0x80];     // 0x094c
    char editor_filename[0x80];   // 0x09cc
    i32 file_version;             // 0x0a4c
    i32 multi_load_active;        // 0x0a50
    i16 current_led_file;         // 0x0a54
    u8 reserved_0xa56[2];         // 0x0a56
    VARIPTR editor_buffer_cursor; // 0x0a58
    VARIPTR editor_buffer_begin;  // 0x0a5c
    VARIPTR editor_buffer_end;    // 0x0a60
    char text_buffer[0x400];      // 0x0a64
    i32 text_length;              // 0x0e64
    char *info_text[32];          // 0x0e68
    i32 info_x;                   // 0x0ee8
    i32 info_y;                   // 0x0eec
    i32 info_width;               // 0x0ef0
    i32 info_height;              // 0x0ef4
    u32 info_colour;              // 0x0ef8
    u32 info_background;          // 0x0efc
    u8 reserved_0xf00[0x100];     // 0x0f00
    i32 button_text_x;            // 0x1000
    i32 button_text_y;            // 0x1004
    i32 button_text_width;        // 0x1008
    i32 button_text_height;       // 0x100c
    u32 button_text_background;   // 0x1010
    u32 button_text_colour;       // 0x1014
    u8 reserved_0x1018[4];        // 0x1018
    char *button_text[32];        // 0x101c
    EditorSettings settings;      // 0x109c
    i32 editors_entered;          // 0x10a8
    i32 active;                   // 0x10ac
};

extern LevelEditor theLevelEditor;
extern EdManipulator theDefaultManipulator;
i32 LineToPlaneIntersecion(VuVec &origin, VuVec &direction, VuVec &plane, VuVec *intersection);
void cbEdLevelDestroy(eduimenu_s *menu, eduimenu_s *);
#endif
