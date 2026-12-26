#include "MechInputTouch/MechInputTouch_types.h"
#include "gameapi/edtools/EdObjectNotifier.h"
#include "gameapi/edtools/edcam.h"
#include "gameapi/edtools/edfile.h"
#include "gameapi/edtools/edtoolsall.h"
#include "gameapi/edtools/edui.h"
#include "gamelib/util/Refpack.h"
#include "globals.h"
#include "legoapi/items/collect/bolts.h"
#include "legoapi/legoapi_types.h"
#include "legoapi/misc/supportall.h"
#include "legoapi/render/core/gameliball.h"
#include "legoapi/render/core/terrain.h"
#include "nu2api/PCInput.h"
#include "nu2api/nu3d/nu3d_includes.h"
#include "nu2api/nu3d/nucamera.h"
#include "nu2api/nu3d/nugscn.h"
#include "nu2api/nu3d/nuhspecial.h"
#include "nu2api/nu3d/numtl.h"
#include "nu2api/nu3d/nuprim.h"
#include "nu2api/nu3d/nuqfnt.h"
#include "nu2api/nu3d/nurndr.h"
#include "nu2api/nuanimation_gen.h"
#include "nu2api/nucore/NuDynamicLight.h"
#include "nu2api/nucore/nucore_includes.h"
#include "nu2api/nucore/nukeyboard.h"
#include "nu2api/nucore/numouse.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/nugscn_gen.h"
#include "nu2api/numath/nuang.h"
#include "nu2api/numath/nufloat.h"
#include "nu2api/numath/numath_includes.h"
#include "nu2api/numath/numtx.h"
#include "nu2api/numath/nurand.h"
#include "nu2api/numath/nutrig.h"
#include "nu2api/numath/nuvec.h"
#include "nu2api/numath/nuvec4.h"
#include "nu2api/nustencilshadows_PC.h"
#include <new>
#include <string.h>
#include <stdio.h>
#include "nu2api/nucore/nuvuvec.h"

/* In the order in which the compiled classes follow each other. */
#include "editor/edcommon.h"
#include "editor/edvumath.h"
#include "editor/edmembuffer.h"
#include "editor/edstream.h"
#include "editor/edfilestream.h"
#include "editor/edclass.h"
#include "editor/edcontrols.h"
#include "editor/edsplineblock.h"
#include "editor/edtool.h"
#include "editor/edproptool.h"
#include "editor/edbaseeditor.h"
#include "editor/edplaceable.h"
#include "editor/edlevelall.h"

void cbEdLevelSave(eduimenu_s *parent, eduiitem_s *item, u32);
f32 BezierLineLength(VuVec &start, VuVec &first_control, VuVec &end, VuVec &second_control);
i32 BezierLinePos(VuVec &result, VuVec &start, VuVec &first_control, VuVec &end, VuVec &second_control, f32 distance);
void DrawBezierLine(VuVec &start, VuVec &start_control, VuVec &end, VuVec &end_control, NUMTL *material, i32 colour);
static inline void AddKnotVector(VuVec &vector, const VuVec &delta);

#undef RegisterClass
#undef GetClassName

SAGA_DEFINE_VUVEC_CONSTANTS()

/* Level editor. The unit is C++ and also holds the EdDraw primitives. */

static i32 EdStreamIncludesMember(EdStream &stream, EdRef *member, i32 *class_mapping);
static i32 EdStreamIncludesClass(EdStream &stream, EdClass *object_class);
void SerialiseVuVec(EdStream &stream, void *data, i32);
void SerialiseVuMtx(EdStream &stream, void *data, i32);
void SerialiseNuVec(EdStream &stream, void *data, i32);
void SerialiseNuMtx(EdStream &stream, void *data, i32);
void SerialiseString(EdStream &stream, void *data, i32 count);
void SerialiseColour3(EdStream &stream, void *data, i32);
void SerialiseNuHSpecial(EdStream &stream, void *data, i32);
void cbEdLevelDestroyOnSelect(eduimenu_s *menu, eduiitem_s *, u32);
i32 edGetPadDisabled();
void eduiSetPinnedMenu(eduimenu_s *menu);
i32 EdTerrRay(VuVec &start, VuVec &direction);
eduimenu_s *GetMenuActiveChild(eduimenu_s *menu);
f32 LineToPointDistance(VuVec &origin, VuVec &direction, VuVec &point, VuVec *closest);
i32 LineToSphereIntersection(VuVec &origin, VuVec &direction, VuVec &center, f32 radius, VuVec *far_intersection, VuVec *near_intersection);

/* The original keeps standalone copies of the stack and list members no caller uses. */
template i32 CSList<EdRef>::Count();

/* The move, rotate and scale gizmos; each edits a different attribute. */
class EdManMove : public EdManipulator {
  public:
    EdManMove();
    virtual i32 Process(EdInputContext &input, ClassObjectList &objects);
    virtual void Render(ClassObjectList &objects);
};

class EdManRotate : public EdManipulator {
  public:
    EdManRotate();
    virtual i32 Process(EdInputContext &input, ClassObjectList &objects);
    virtual void Render(ClassObjectList &objects);
    i32 RotateItem(EdInputContext &input, ClassObjectList &objects, i32 angle, i32 axis);
};

class EdManScale : public EdManipulator {
  public:
    EdManScale();
    virtual i32 Process(EdInputContext &input, ClassObjectList &objects);
    virtual void Render(ClassObjectList &objects);
};

ClassEditor theClassEditor;
CursorTool theCursorTool;
extern "C" {
    NUMTL *EdDrawMtl[2] = {0};
}
static i32 class_editor_create_pending = 0;
i32 BaseEditor::blockStart[8];
i32 BaseEditor::blockDepth;
LevelEditor theLevelEditor;
PropertyTool thePropertyTool;
EdManipulator theDefaultManipulator;
EdManMove theMoveManipulator;
EdManRotate theRotateManipulator;
EdManScale theScaleManipulator;
PropertyMenuMetrics menu_startmetrics = {20, 5, 200, 400};

/* EdDraw: the editor's debug primitives. C linkage, as the C units that call
 * them declare them. */

char *EdLevelFileExtension = ".led";

u8 EdInputUseMouse;
f32 EdInputMouseY = 0.5f;
f32 EdInputMouseX = 0.5f;

extern SceneObjectHelper theSceneObjectHelper;

/* Member references into a special object: handle, visibility, collision. */
class EdRefSpecialObject : public EdRef {
  public:
    EdRefSpecialObject(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control);

    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;
};

/* The editor subsystems; each one is initialised, processed and rendered
 * with the level editor. */
class EdSystem { // size 0xc
  public:
    EdSystem();
    void RegisterSubSystem(EdSubSystem *subsystem);
    void Initalise(variptr_u &buffer, variptr_u &buffer_end, i32 from_front);
    void Reset();
    void Process(f32 delta_time);
    void Render();

    EdSubSystemList subsystems; // 0x0
};

EdSystem theEdSystem;

i16 Placeable::CurrentLedFile;

/* Layouts of the editor classes declared in the editor headers, checked here rather than
 * in the header (assert typedefs there shift codegen in unrelated units). */

EdRegistry theRegistry;

i32 EdType_Char = 0;
i32 EdType_Short;
i32 EdType_Int = 0;
i32 EdType_Float;
i32 EdType_VuVec;
i32 EdType_VuMtx;
i32 EdType_Enumeration = 0;
i32 EdType_String;
i32 EdType_Colour3 = 0;
i32 EdType_NuHSpecial = 0;
i32 EdType_NuVec;
i32 EdType_NuMtx;

/* Member references of the "Placeable" base class; member_offset carries a
 * pseudo id (0x80000001 up) instead of a byte offset. */
class EdRefPlaceable : public EdRef { // size 0x28
  public:
    EdRefPlaceable(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control);

    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;
};

/* Bezier subdivision tolerances and the step below which splines use
 * straight segments. */
f32 BezierLineTolerance = 0.01f;
i32 BezierLineMaxDepth = 2;
f32 SplineMinStep = 0.1f;

extern SplineHelper theSplineHelper;

/* Member references of the "Spline" class; member_offset carries a pseudo
 * id: 0x80000001 step, 2 height, 3 drop, 4 closed. */
class EdRefSpline : public EdRef { // size 0x28
  public:
    EdRefSpline(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control);

    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;
};

/* Member references of the "Knot" class: 0x80000001 spline name, 2 pick
 * radius, 3 position, 4 in tangent, 5 out tangent. */
class EdRefKnot : public EdRef { // size 0x28
  public:
    EdRefKnot(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control);

    virtual void GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const;
    virtual void SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const;
};

KnotHelper theKnotHelper;

f32 EdManipulator::Scale = 2.0f;
f32 KnotHelperRadius = 0.25f;

static i32 bezierline_depth = 0;
/* Nothing in the executable sets it; the name is not known. */
static i32 edterr_shadow_disabled = 0;
extern "C" i32 dat_02973b10 = 0;

f32 BezierDrawTolerance = 0.001f;
static i32 bezierdraw_depth = 0;

SplineHelper theSplineHelper;
SplineTool theSplineTool;

/* The placeable object types: every placeable helper registers its
 * interface here so tools can walk all placeables. */
class PlaceableHelper { // size 0x88
  public:
    struct ObjectType {                       // size 0x8
        char *name;                           // 0x08
        PlaceableInterface *object_interface; // 0x0c
    };

    i32 object_type_count;       // 0x00
    i32 iteration_object_type;   // 0x04
    ObjectType object_types[16]; // 0x08

    PlaceableHelper();
    void RegisterObjectType(char *name, PlaceableInterface *object_interface);
    Placeable *FindObject(char *name);
    void *GetNextObject(void *object, i32 (*filter)(void *));
    Placeable *Find(char *name);
    i32 Find(char *name, Placeable **objects, i32 capacity);
    i32 IsEditorObject(ClassObject &object);
    void Initialise();

    void *GetNextObject(void *object);
};

PlaceableHelper thePlaceableHelper;
SceneObjectHelper theSceneObjectHelper;

/* Arrow-head shape of the facing arrow DrawObjectSphere draws. */
f32 ClassEditorArrowMinRadius = 0.1f;
f32 ClassEditorArrowMaxRadius = 0.1f;
f32 ClassEditorArrowRadiusScale = 0.1f;
f32 ClassEditorArrowRadiusBias = 0.1f;

EdInputContext *EdControl::Input = NULL;

/* Gizmo proportions, scaled by EdManipulator::Scale. */
f32 ManipulatorAxisLength = 1.0f;
f32 ManipulatorHandleRadius = 0.25f;
f32 ManipulatorBoxSize = 0.1f;
f32 ManipulatorRotatorPickDistance = 0.05f;

i32 EdManipulator::AxisColour[8] = {(i32)0xffffffff, (i32)0xff0000ff, (i32)0xff00ff00, (i32)0xffff0000,
                                    (i32)0xff00ffff, (i32)0xffff00ff, (i32)0xffffff00, (i32)0xffffffff};

/* Where the rotate gizmo's sphere was last hit (debug output). */
VuVec SpherePos1;
VuVec SpherePos2;

extern "C" {
    i32 EdLevelFntScale = 24;
    struct eduiiattr_s EdLevelAttr = {0x80000000, 0x80ff0000, 0x80808080, 0x80404040};
}
static i32 rotation_axis = 1;

static EdEnumControl *active_enum_control;
static EdBitControl *edBitControl;
static edui_prop_s *edBitItem;
static i32 edBitIndex;

static EdColourControl *edColourControl;
extern "C" {
    i32 NewPrim = 0;
    static i32 NewMtl = 0;
    static NUMTX *NewMtx = 0;
    NUMTL *edLevel2dMtl = 0;
    NUMTL *edLevel3dMtl = 0;
    NUMTL *edLevelTexMtl = 0;
    i32 EdLevelFnt = 0;
    struct eduimenu_s *edLevelActiveMenu = 0;
    struct eduimenu_s *edLevelPinnedMenu = 0;
    struct eduimenu_s *edLevelNextMenu = 0;
    i32 edLevelDestroyActiveMenu = 0;
    struct eduimenu_s *edLevelDestroyThisMenu = 0;
    struct eduimenu_s *edLevelDestroyThisMenu2 = 0;
    i32 pad_disabled = 0;
    i32 edlevel_mouseandkeyboard = 0;
}
EdSfxNameControl *sfxNameControl;
static EdStringControl *edObjectNameControl;
static EdClassObjectNameControl *edClassObjectNameControl;

EdEnumControl::Item EdEnumControl::YesNoItems[] = {{"Yes", 1}, {"No", 0}, {NULL, 0}};
EdEnumControl::Item OnOffItems[] = {{"On", 1}, {"Off", 0}, {NULL, 0}};
EdEnumControl::Item OpenClosedItems[] = {{"Open", 1}, {"Closed", 0}, {NULL, 0}};

i32 EdStream::GetMode() {
    return mode;
}

i32 EdStream::HasFlags(i32 mask) {
    return (flags & mask) != 0;
}

void EdStream::SetMemoryBuffer(MemoryBuffer *buffer) {
    memory_buffer = buffer;
}

void ClassEditor::cbEdClassFileMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    for (i32 index = 0; index < 10; index++) {
        LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
        if (scene != NULL && scene->active) {
            eduiMenuAddItem(menu, eduiItemToggleCreate(index << 6, &EdLevelAttr, scene->editable, 1, cbEdFilterLED, scene->name));
        }
    }
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelSave, "Save"));
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

void EdClassObjectNameControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdClassObjectNameControl *control = new EdClassObjectNameControl;
    if (control == NULL) {
        return;
    }
    control->reference = member;
    control->object = target;
    char value[128];
    control->GetVal(value, sizeof(value));
    control->item = eduiItemPropCreate((u32)control, &EdLevelAttr, EdControl::cbSelected, cbChanged, cbButton, 1, member->name, value);
    control->item->flags |= 4;
    eduiMenuAddItem(menu, control->item);
}

void CursorTool::Render() {
    thePropertyTool.Render();
}

extern "C" void EdLevelCreateMenu(void) {
    theLevelEditor.CreateMenu();
}

/* Per-frame editor update: counts the editable scenes, handles the pending
 * menu swaps, updates the input context and camera, runs the active menu and
 * the active editor, and saves on request. */
void LevelEditor::ProcessEvenWhenPaused(ThingProcessData *data) {
    if (!editors_entered) {
        return;
    }
    f32 t = data->frame_time;
    FRAME_PAD *pad = data->pads[0];
    text_length = 0;
    memset(info_text, 0, sizeof(info_text));
    memset(reserved_0xf00, 0, 0x80);
    memset(reserved_0xf00 + 0x80, 0, 0x80);
    cursor_colour = -1;
    editable_scene_count = 0;
    for (i32 i = 0; i < 10; i++) {
        if (scenes[i].editable) {
            editable_scene_count++;
        }
    }
    if (edLevelActiveMenu == NULL && menu_button_enabled != 0 && input.GetPress(4) != 0.0f) {
        eduiSetCameraEnabled(0);
        eduiSetDefaultActiveMenu(eduiGetActiveMenu());
        theLevelEditor.CreateMenu();
    }
    if (edLevelDestroyActiveMenu != 0) {
        eduiMenuDestroy(edLevelActiveMenu);
        edLevelActiveMenu = NULL;
        edLevelDestroyActiveMenu = 0;
    }
    if (edLevelDestroyThisMenu != NULL) {
        eduiMenuDestroy(edLevelDestroyThisMenu);
        edLevelDestroyThisMenu = NULL;
    }
    if (edLevelDestroyThisMenu2 != NULL) {
        eduiMenuDestroy(edLevelDestroyThisMenu2);
        edLevelDestroyThisMenu2 = NULL;
    }
    if (edLevelNextMenu != NULL) {
        if (theLevelEditor.IsMenuActive()) {
            eduiMenuDestroy(edLevelActiveMenu);
        }
        edLevelActiveMenu = edLevelNextMenu;
        edLevelNextMenu = NULL;
    }
    NUCAMERA *camera;
    if (GetCameraEnabled() != 0) {
        camera = edmainGetCamera();
    } else {
        camera = &global_camera;
    }
    input.Update(camera, pad, t, thePropertyTool.HasActiveMenu());
    if (edmainGetCursorEnabled()) {
        eduiProcessCursor(0.0f, pad);
    }
    if (GetCameraEnabled() != 0 && eduiGetCameraEnabled()) {
        if (edlevel_mouseandkeyboard != 0) {
            edcamMove(NULL);
        } else {
            edcamMove(pad);
        }
        edcamGetPosAng(reinterpret_cast<NUVEC *>(camera_position), &camera_angle_x, &camera_angle_y);
    }
    if (input.GetPress(17) != 0.0f) {
        overlay_alpha += 0.1f;
        eduiSetFontScale(overlay_alpha, overlay_alpha);
    }
    if (input.GetPress(18) != 0.0f && (f32)EdLevelFntScale > 0.1f) {
        overlay_alpha -= 0.1f;
        eduiSetFontScale(overlay_alpha, overlay_alpha);
    }
    if (theLevelEditor.IsMenuActive()) {
        NuFntSet(EdLevelFnt);
        NuFntScale(EdLevelFntScale, EdLevelFntScale);
        i32 used = eduiMenuProcess(edLevelActiveMenu, t, pad);
        if (used != 0) {
            input.Clear(3);
        }
        if (edLevelActiveMenu != edLevelPinnedMenu && used == 0) {
            if (input.GetPress(3) != 0.0f) {
                eduiSetCameraEnabled(1);
                eduiMenuDestroy(edLevelActiveMenu);
                edLevelActiveMenu = NULL;
                eduiSetDefaultActiveMenu(NULL);
            }
            if (input.GetPress(4) != 0.0f) {
                eduiMenuDestroy(edLevelActiveMenu);
                edLevelActiveMenu = NULL;
                theLevelEditor.CreateMenu();
            }
        }
    } else if (edLevelPinnedMenu != NULL && !thePropertyTool.HasActiveMenu()) {
        NuFntSet(EdLevelFnt);
        NuFntScale(EdLevelFntScale, EdLevelFntScale);
        if (eduiMenuProcess(edLevelPinnedMenu, t, pad) != 0) {
            return;
        }
    }
    if (active_editor != NULL) {
        active_editor->Process(input);
    }
    if (input.GetPress(23) != 0.0f) {
        theLevelEditor.Save();
    }
}

/* Creates a copy of source (or, for a singleton class, re-creates it). */
i32 ClassEditor::CreateObject(ClassObject &source) {
    ClassObject created;
    created.ed_class = source.ed_class;
    if (theLevelEditor.GetCurrentLedFile() == -1) {
        SelectLED(-1);
        return 1;
    }
    Placeable::CurrentLedFile = theLevelEditor.GetCurrentLedFile();
    EdClassInterface *object_interface = source.ed_class->object_interface;
    if (source.ed_class->flags & EDCLASS_CLONE_ONLY) {
        created.object = theRegistry.CreateObject(object_interface, source.object, 4, 0, 2);
    } else {
        created.object = theRegistry.CreateObject(object_interface, NULL, 4, 0, 2);
    }
    if (created.object != NULL) {
        if (source.ed_class->flags & EDCLASS_CLONE_ONLY) {
            i32 flags = 0x4000000;
            created.SetAttributeData(1, EdType_Int, &flags, 0);
        } else {
            created.ed_class->CopyObject(created.object, source.object);
            created.ed_class->object_interface->Construct(created.object, source.object);
        }
        InitialiseObject(created);
        theRegistry.NotifyCreateObject(created.object, created.ed_class, NULL, 0, 0, 0);
        SelectObject(created, 0);
        return 1;
    }
    return 0;
}

i32 ClassEditor::cbEdCopySelectedObject(EdInputContext &) {
    if (theClassEditor.SelectedObjects().First() != NULL) {
        return theClassEditor.CreateObject(theClassEditor.SelectedObjects().First()->item);
    }
    return 0;
}

ClassObjectListEntry::ClassObjectListEntry() {
}

/* The scene toggles sit just above the clicked item, one per active scene
 * from the last scene back. */
void ClassEditor::cbEdLevelSelectAll(eduimenu_s *, eduiitem_s *item, u32) {
    for (i32 index = 0; index < 10; index++) {
        LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
        if (scene != NULL && scene->active) {
            item = item->previous;
            scene->editable = 1;
            item->highlighted = 1;
        }
    }
}

void ClassEditor::cbEdLevelDeselectAll(eduimenu_s *, eduiitem_s *item, u32) {
    for (i32 index = 0; index < 10; index++) {
        LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
        if (scene != NULL && scene->active) {
            item = item->previous;
            scene->editable = 0;
            item->highlighted = 0;
        }
    }
}

/* Removes placeables that share a type, a position within 0.1 and a name
 * that contains the other's. */
void ClassEditor::cbEdClassRemoveDuplicates(eduimenu_s *, eduiitem_s *, u32) {
    Placeable *objects[256];
    i32 count = 0;
    for (Placeable *object = (Placeable *)thePlaceableHelper.GetNextObject(NULL); object != NULL && count < 256;
         object = (Placeable *)thePlaceableHelper.GetNextObject(object)) {
        objects[count++] = object;
    }
    for (i32 first = 0; first < count; first++) {
        Placeable *object = objects[first];
        if (object == NULL) {
            continue;
        }
        const char *name = object->GetName();
        VuVec first_position;
        first_position.xyz = object->GetInitialPosition()->xyz;
        i32 object_type;
        for (object_type = 0; object_type < thePlaceableHelper.object_type_count; object_type++) {
            if (thePlaceableHelper.object_types[object_type].object_interface->OwnsObject(object)) {
                break;
            }
        }
        if (!(VuVecLength(first_position) > 0.1f)) {
            continue;
        }
        for (i32 second = first + 1; second < count; second++) {
            Placeable *other = objects[second];
            if (other == NULL) {
                continue;
            }
            const char *other_name = other->GetName();
            VuVec second_position;
            second_position.xyz = other->GetInitialPosition()->xyz;
            i32 other_type;
            for (other_type = 0; other_type < thePlaceableHelper.object_type_count; other_type++) {
                if (thePlaceableHelper.object_types[other_type].object_interface->OwnsObject(other)) {
                    break;
                }
            }
            if (!(VuVecLength(first_position) > 0.1f)) {
                continue;
            }
            VuVec offset;
            offset.x = first_position.x - second_position.x;
            offset.y = first_position.y - second_position.y;
            offset.z = first_position.z - second_position.z;
            if (VuVecLength(offset) < 0.1f && object_type == other_type &&
                (NuStrStr((char *)name, other_name) != NULL || NuStrStr((char *)other_name, name) != NULL)) {
                thePlaceableHelper.object_types[other_type].object_interface->DestroyObject(other, 0);
                objects[second] = NULL;
            }
        }
    }
}

void ClassEditor::cbEdClassToolsMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdClassRemoveDuplicates, "Remove Duplicates"));
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

void ClassEditor::cbEdClassSnapMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemToggleCreate(1, &EdLevelAttr, theClassEditor.snap_mode == 1, 1, cbEdClassSetSnap, "Height"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(2, &EdLevelAttr, theClassEditor.snap_mode == 2, 1, cbEdClassSetSnap, "Ray"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(0, &EdLevelAttr, theClassEditor.snap_mode == 0, 1, cbEdClassSetSnap, "Off"));
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

/* Toggles whether the LED scene behind a filter menu item is editable. */
void ClassEditor::cbEdFilterLED(eduimenu_s *, eduiitem_s *item, u32) {
    if (item == NULL) {
        return;
    }
    LevelEditorScene *scene = theLevelEditor.GetEdScene(item->data >> 6);
    if (scene == NULL) {
        return;
    }
    theLevelEditor.SetCurrentLedFile(-1);
    scene->editable = 1 - scene->editable;
    item->highlighted = scene->editable;
}

/* Pinning keeps the menu open when it loses the focus; unpinning closes it. */
void ClassEditor::cbEdClassSetPinned(eduimenu_s *menu, eduiitem_s *item, u32) {
    menu->pinned = !menu->pinned;
    item->highlighted = !item->highlighted;
    if (menu->pinned) {
        eduiMenuDetach(menu);
        eduiSetPinnedMenu(menu);
    } else {
        eduiMenuDetach(menu);
        eduiMenuDestroy(menu);
        if (menu == edLevelActiveMenu) {
            edLevelActiveMenu = NULL;
        }
        eduiSetPinnedMenu(NULL);
    }
}

/* Shows or hides the LED scenes and, per class, the objects in the view. */
void ClassEditor::cbEdClassViewMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    i32 shortcuts[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 0};
    char label[128];
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemCheckCreate(0, &EdLevelAttr, 0, 0, cbEdClassSetPinned, "Pinned"));
    menu->flags &= ~EDUI_MENU_PINNED;
    for (i32 index = 0; index < 10; index++) {
        LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
        if (scene != NULL && scene->active) {
            eduiMenuAddItem(menu, eduiItemToggleCreate(index << 6, &EdLevelAttr, scene->editable, 1, cbEdFilterLED, scene->name));
        }
    }
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassSetView, "All"));
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdClassSetView, "None"));
    eduiMenuAddItem(menu, eduiItemSelCreate(2, &EdLevelAttr, 0, 0, cbEdClassSetView, "Invert"));
    if (theRegistry.class_count > 0) {
        for (i32 index = 0; index < theRegistry.class_count; index++) {
            EdClass *ed_class = &theRegistry.classes[index];
            if (ed_class->flags & EDCLASS_HIDDEN) {
                continue;
            }
            if (index < 10) {
                NuSPrintf(label, "%d %s", shortcuts[index], ed_class->name);
            } else {
                NuSPrintf(label, "   %s", ed_class->name);
            }
            eduiMenuAddItem(menu, eduiItemCheckCreate(index + 3, &EdLevelAttr, (theClassEditor.class_filter & 1 << index) != 0, 0,
                                                      cbEdClassSetView, label));
        }
    } else {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No Registered Classes"));
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

/* Samples the camera, the cursor ray and every logical input for this frame.
 * While a property text field is being edited every input is released. */
i32 ClassObjectList::IsInList(ClassObject object) {
    for (ClassObjectListEntry *entry = First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.object == object.object && entry->item.reference == object.reference) {
            return 1;
        }
    }
    return 0;
}

/* A NULL reference matches the object picked by any member. */
i32 ClassObjectList::IsInList(void *object, EdRef *reference) {
    for (ClassObjectListEntry *entry = First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.object == object && (reference == NULL || entry->item.reference == reference)) {
            return 1;
        }
    }
    return 0;
}

i32 ClassObjectList::IsInList(EdClass *object_class) {
    for (ClassObjectListEntry *entry = First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class == object_class) {
            return 1;
        }
    }
    return 0;
}

inline PropertyMenu::~PropertyMenu() {
    Destroy();
}

inline void PropertyMenuList::InsertSorted(PropertyMenu *menu) {
    PropertyMenu *position = first;
    while (position != NULL && menu->order >= position->order) {
        position = position->Next();
    }
    if (position != NULL) {
        InsertBefore(menu, position);
    } else {
        InsertAfter(menu, NULL);
    }
}

inline ClassEditor::ClassEditor() {
    snap_distance = 10.0f;
    manipulator = &theDefaultManipulator;
    class_filter = -1;
}

EdTool *ClassEditor::GetFirstTool() {
    return tools.First();
}

f32 &ClassEditor::SnapDistance() {
    return snap_distance;
}

inline SplineObjectList::SplineObjectList() {
}

inline SplinePointList::SplinePointList() {
}

inline SplinePointList::~SplinePointList() {
    SplinePointBlock *block;
    while ((block = First()) != NULL) {
        Remove(block);
        delete block;
    }
}

inline SplineKnot::SplineKnot() {
    led_file = Placeable::CurrentLedFile;
}

inline SplineKnotList::SplineKnotList() {
}

inline SplineKnotList::~SplineKnotList() {
    SplineKnot *knot;
    while ((knot = first) != NULL) {
        Remove(knot);
        delete knot;
    }
}

SplineHelper::SplineHelper() : auto_generate_points(1) {
}

/* Copies the spline with its knots; the points are regenerated on this
 * spline, not on the copy. */
SplineObject *SplineObject::Clone() {
    SplineObject *clone = new SplineObject;
    NuStrCpy(clone->name, name);
    SplineKnot *source = knots.First();
    for (i32 index = 0; index < knots.count; index++) {
        SplineKnot *knot = new SplineKnot;
        knot->spline = clone;
        knot->next = NULL;
        knot->previous = clone->knots.last;
        if (clone->knots.last != NULL) {
            clone->knots.last->next = knot;
        }
        clone->knots.last = knot;
        if (clone->knots.First() == NULL) {
            clone->knots.first = knot;
        }
        clone->knots.count++;
        knot->position = source->position;
        knot->in_tangent = source->in_tangent;
        knot->out_tangent = source->out_tangent;
        source = source->Next();
    }
    clone->step = step;
    clone->height = height;
    clone->drop = drop;
    clone->closed = closed;
    GenPoints();
    return clone;
}

/* Moving a knot carries its unselected tangents along (snapped); the spline
 * name and pick radius are read-only. */
void EdRefKnot::SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const {
    SplineKnot *knot = static_cast<SplineKnot *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_KNOT_SPLINE:
        case EDREF_KNOT_RADIUS:
            return;
        case EDREF_KNOT_POS: {
            VuVec *position = static_cast<VuVec *>(data);
            VuVec delta;
            delta.x = position->x - knot->position.x;
            delta.y = position->y - knot->position.y;
            delta.z = position->z - knot->position.z;
            VuVec &moved = knot->position;
            moved.x += delta.x;
            moved.y += delta.y;
            moved.z += delta.z;
            knot->position.w = 1.0f;
            if (!theClassEditor.IsSelectedObject(knot, theKnotHelper.in_tangent_ref)) {
                AddKnotVector(knot->in_tangent, delta);
                theClassEditor.SnapPoint(knot->in_tangent);
            }
            if (!theClassEditor.IsSelectedObject(knot, theKnotHelper.out_tangent_ref)) {
                AddKnotVector(knot->out_tangent, delta);
                theClassEditor.SnapPoint(knot->out_tangent);
            }
            if (theSplineHelper.auto_generate_points && knot->spline != NULL) {
                knot->spline->points.Clear();
            }
            break;
        }
        case EDREF_KNOT_IN:
            knot->in_tangent = *static_cast<VuVec *>(data);
            if (theSplineHelper.auto_generate_points && knot->spline != NULL) {
                knot->spline->points.Clear();
            }
            break;
        case EDREF_KNOT_OUT:
            knot->out_tangent = *static_cast<VuVec *>(data);
            if (theSplineHelper.auto_generate_points && knot->spline != NULL) {
                knot->spline->points.Clear();
            }
            break;
        default:
            EdRef::GetMemberData(object, requested_type, data, data_size);
            break;
    }
}

void SplineHelper::Initialise() {
    EdClass *spline_class = theRegistry.RegisterClass("Spline", this, EDCLASS_RENDER_ALL | EDREF_ATTR_NOT_IN_STATE | EDREF_ATTR_LED_FILE);
    spline_class->AddType(new EdRef("String", "Spline", 0xc, 0x20, 2, new EdStringControl, 0));
    spline_class->AddType(new EdRef("Short", "LEDFile", 0x44, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_LED_FILE, NULL, 0));
    spline_class->AddType(new EdRefSpline("Float", "Height", EDREF_SPLINE_HEIGHT, 0, 0, new EdFloatControl));
    spline_class->AddType(new EdRefSpline("Float", "Step", EDREF_SPLINE_STEP, 0, 0, new EdFloatControl(0.0f, 1000.0f)));
    spline_class->AddType(new EdRefSpline("Int", "Drop", EDREF_SPLINE_DROP, 0, 0, new EdEnumControl(EdEnumControl::YesNoItems)));
    spline_class->AddType(new EdRefSpline("Int", "Closed", EDREF_SPLINE_CLOSED, 0, 0, new EdEnumControl(EdEnumControl::YesNoItems)));

    EdClass *knot_class =
        theRegistry.RegisterClass("Knot", &theKnotHelper, EDREF_ATTR_NOT_IN_FILE | EDCLASS_RENDER_ALL | EDREF_ATTR_NOT_IN_STATE);
    theKnotHelper.position_ref = new EdRefKnot("VuVec", "Pos", EDREF_KNOT_POS, 0, EDREF_ATTR_POSITION, new EdVectorControl);
    theKnotHelper.in_tangent_ref = new EdRefKnot("VuVec", "In", EDREF_KNOT_IN, 0, EDREF_ATTR_POSITION, new EdVectorControl);
    theKnotHelper.out_tangent_ref = new EdRefKnot("VuVec", "Out", EDREF_KNOT_OUT, 0, EDREF_ATTR_POSITION, new EdVectorControl);
    knot_class->AddType(
        new EdRefKnot("String", "Spline", EDREF_KNOT_SPLINE, 0x20, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_NAME, new EdStringControl));
    knot_class->AddType(new EdRef("Short", "LEDFile", 0x44, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_LED_FILE, NULL, 0));
    knot_class->AddType(theKnotHelper.position_ref);
    knot_class->AddType(theKnotHelper.in_tangent_ref);
    knot_class->AddType(theKnotHelper.out_tangent_ref);
    knot_class->AddType(new EdRefKnot("Float", "Radius", EDREF_KNOT_RADIUS, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_RADIUS, NULL));
}

void SplineHelper::PostLoadInitialisation(MemoryBuffer *, MemoryBuffer *) {
    for (SplineObject *spline = objects.First(); spline != NULL; spline = spline->Next()) {
        spline->GenPoints();
    }
}

/* Regenerates a spline's points once its knots stop being dragged. */
void SplineHelper::Process(void *object, EdInputContext &input) {
    SplineObject *spline = static_cast<SplineObject *>(object);
    if (input.GetHold(3) != 0.0f) {
        return;
    }
    if (spline->points.Count() != 0) {
        return;
    }
    spline->GenPoints();
}

void SplineHelper::cbEdSplineReGenPoints(eduimenu_s *, eduiitem_s *, u32) {
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class == theSplineHelper.object_class) {
            static_cast<SplineObject *>(entry->item.object)->GenPoints();
        }
    }
}

void SplineHelper::cbEdSplineReverseSpline(eduimenu_s *, eduiitem_s *, u32) {
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class == theSplineHelper.object_class) {
            SplineObject *spline = static_cast<SplineObject *>(entry->item.object);
            spline->ReverseKnots();
            if (theSplineHelper.auto_generate_points) {
                spline->GenPoints();
            }
        }
    }
}

void SplineHelper::cbEdSplineSmoothSpline(eduimenu_s *, eduiitem_s *, u32) {
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class == theSplineHelper.object_class) {
            SplineObject *spline = static_cast<SplineObject *>(entry->item.object);
            for (SplineKnot *knot = spline->knots.First(); knot != NULL; knot = knot->Next()) {
                knot->Smooth();
            }
            if (theSplineHelper.auto_generate_points) {
                spline->GenPoints();
            }
        }
    }
}

/* Smooths the selected knots, then regenerates each touched spline once. */
void SplineHelper::cbEdSplineSmoothKnot(eduimenu_s *, eduiitem_s *, u32) {
    SplineObject *changed[64];
    i32 changed_count = 0;
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class != theKnotHelper.object_class) {
            continue;
        }
        SplineKnot *knot = static_cast<SplineKnot *>(entry->item.object);
        knot->Smooth();
        if (!theSplineHelper.auto_generate_points || knot->spline == NULL) {
            continue;
        }
        i32 index;
        for (index = 0; index < changed_count; index++) {
            if (changed[index] == knot->spline) {
                break;
            }
        }
        if (index == changed_count) {
            changed[changed_count++] = knot->spline;
        }
    }
    for (i32 index = 0; index < changed_count; index++) {
        changed[index]->GenPoints();
    }
}

void SplineHelper::AddMenuItems(eduimenu_s *menu) {
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdSplineSmoothKnot, "Smooth Knot"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdSplineSmoothSpline, "Smooth Spline"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdSplineReverseSpline, "Reverse Spline"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdSplineReGenPoints, "Re-Gen Points"));
    eduiMenuAddItem(menu, eduiItemCheckCreate(0, &EdLevelAttr, auto_generate_points, 0, cbEdSplineAutoGenPoints, "Auto-Gen Points"));
}

/* Adds a knot after the selected knot (or at the end) of the selected
 * spline, creating a new spline when none is selected. */
void *KnotHelper::CreateObject(void *, i32, i32) {
    SplineObject *spline = NULL;
    SplineKnot *selected_knot = NULL;
    SplineKnot *knot = NULL;
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (spline == NULL && entry->item.ed_class == theSplineHelper.object_class) {
            spline = (SplineObject *)entry->item.object;
        }
        if (selected_knot == NULL && entry->item.ed_class == theKnotHelper.object_class) {
            selected_knot = (SplineKnot *)entry->item.object;
        }
        if (selected_knot != NULL && spline != NULL) {
            break;
        }
    }
    if (spline == NULL) {
        spline = new SplineObject;
        if (spline != NULL) {
            theClassEditor.MakeUniqueName("NewSpline", spline->name, sizeof(spline->name));
            theSplineHelper.objects.InsertAfter(spline, NULL);
        }
    }
    if (spline != NULL) {
        knot = new SplineKnot;
        if (knot != NULL) {
            knot->spline = spline;
            spline->knots.InsertAfter(knot, selected_knot);
            knot->Smooth();
        }
    }
    return knot;
}

/* Picking a knot selects its spline unless the spline is already selected. */
void KnotHelper::Process(void *object, EdInputContext &) {
    SplineKnot *knot = (SplineKnot *)object;
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.object == knot->spline) {
            return;
        }
    }
    ClassObject spline_object;
    spline_object.Assign(theSplineHelper.object_class, knot->spline);
    theClassEditor.SelectObject(spline_object, 1);
}

void BaseEditor::Initialise(variptr_u &, variptr_u &, i32 id) {
    this->id = id;
}

void BaseEditor::WriteBeginBlock(NUFILE file, i32 type) {
    blockStart[blockDepth++] = NuFilePos(file);
    NuFileWriteInt(file, type);
    NuFileWriteInt(file, 0);
    NuFileWriteInt(file, 0);
    NuFileWriteInt(file, 0);
}

void BaseEditor::WriteEndBlock(NUFILE file) {
    blockDepth--;
    NuFileAlign(file, 15);
    i32 end = NuFilePos(file);
    NuFileSeek(file, blockStart[blockDepth] + 4, 0);
    NuFileWriteInt(file, end - blockStart[blockDepth]);
    NuFileSeek(file, end, 0);
}

void BaseEditor::WriteMetaData(NUFILE file, i32 type, i32 version, i32 count) {
    NuFileWriteInt(file, 1);
    NuFileWriteInt(file, type);
    NuFileWriteInt(file, version);
    NuFileWriteInt(file, count);
}

/* Data read from a loaded block is copied out when the editor owns its
 * buffer, otherwise referenced in place. */
void BaseEditor::ReadBuffer(void **destination, void *source, i32 size) {
    if (id != 0) {
        memcpy(*destination, source, size);
    } else {
        *destination = source;
    }
}

i32 ClassEditor::ReadBlock(DATAPTR *) {
    return 0;
}

void ClassEditor::WriteBlock(i32) {
}

void ClassEditor::ClearLevel(i32 level) {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        if (theRegistry.classes[i].object_interface != NULL) {
            theRegistry.classes[i].object_interface->ClearLevel(level);
        }
    }
}

void ClassEditor::Flush() {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        if (theRegistry.classes[i].object_interface != NULL) {
            theRegistry.classes[i].object_interface->Flush();
        }
    }
}

void ClassEditor::Enter() {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        if (theRegistry.classes[i].object_interface != NULL) {
            theRegistry.classes[i].object_interface->EnterEditor();
        }
    }
}

void ClassEditor::Exit() {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        if (theRegistry.classes[i].object_interface != NULL) {
            theRegistry.classes[i].object_interface->ExitEditor();
        }
    }
}

void ClassEditor::UpdateLists(MemoryBuffer *first, MemoryBuffer *second) {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        EdClass *object_class = &theRegistry.classes[i];
        if (object_class->object_interface != NULL) {
            object_class->object_interface->UpdateLists(first, second);
        }
    }
}

void ClassEditor::PreLoadInitialisation(MemoryBuffer *first, MemoryBuffer *second) {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        EdClass *object_class = &theRegistry.classes[i];
        if (object_class->object_interface != NULL) {
            object_class->object_interface->PreLoadInitialisation(first, second);
        }
    }
}

void ClassEditor::PostLoadInitialisation(MemoryBuffer *first, MemoryBuffer *second) {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        EdClass *object_class = &theRegistry.classes[i];
        if (object_class->object_interface != NULL) {
            object_class->object_interface->PostLoadInitialisation(first, second);
        }
    }
}

void ClassEditor::PreSaveInitialisation() {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        EdClass *object_class = &theRegistry.classes[i];
        if (object_class->object_interface != NULL) {
            object_class->object_interface->PreSaveInitialisation();
        }
    }
}

void ClassEditor::PostSaveInitialisation() {
    i32 i;
    for (i = 0; i < theRegistry.class_count; i++) {
        EdClass *object_class = &theRegistry.classes[i];
        if (object_class->object_interface != NULL) {
            object_class->object_interface->PostSaveInitialisation();
        }
    }
}

void ClassEditor::UpdateSnapRay(VuVec &position) {
    if (snap_mode == 1) {
        snap_ray.x = 0.0f;
        snap_ray.y = -1000.0f;
        snap_ray.z = 0.0f;
    }
    if (snap_mode == 2) {
        snap_ray.x = position.x;
        snap_ray.y = position.y;
        snap_ray.z = position.z;
        snap_ray.w = position.w;
    }
}

extern "C" i32 fun_006b9510(void) {
    return 0;
}

void ClassEditor::cbDestroyMenu(eduimenu_s *menu, eduimenu_s *) {
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
    if (menu == theClassEditor.menu) {
        theClassEditor.menu = NULL;
    }
}

extern "C" void fun_006b9550(void) {
}

extern "C" void fun_006b9560(void) {
}

void ClassEditor::cbEdClassSetSnap(eduimenu_s *menu, eduiitem_s *item, u32) {
    theClassEditor.snap_mode = item->data;
    eduiMenuHighlight(menu, item);
}

void ClassEditor::SetViewMenuHilight(eduimenu_s *menu) {
    for (eduiitem_s *item = menu->first; item != NULL; item = item->next) {
        i32 index = item->data;
        if ((u32)(index - 3) <= 60) {
            item->highlighted = (theClassEditor.class_filter & 1 << (index - 3)) != 0;
        }
    }
}

void ClassEditor::cbEdClassSetView(eduimenu_s *menu, eduiitem_s *item, u32) {
    switch (item->data) {
        case 0:
            theClassEditor.class_filter = -1;
            break;
        case 1:
            theClassEditor.class_filter = 0;
            break;
        case 2:
            theClassEditor.class_filter = ~theClassEditor.class_filter;
            break;
        default: {
            i32 index = item->data - 3;
            if (index >= 0) {
                theClassEditor.class_filter ^= 1 << index;
            }
            break;
        }
    }
    SetViewMenuHilight(menu);
}

EdStringControl::~EdStringControl() {
}

inline EdRef::EdRef() {
}

inline i32 EdMember::GetAttributeValue(i32 attribute, i32 requested_type, void *data, i32 data_size) {
    return reference->GetAttributeData(object, attribute, requested_type, data, data_size);
}

inline i32 EdMember::SetAttributeValue(i32 attribute, i32 requested_type, void *data, i32 data_size) {
    return reference->SetAttributeData(object, attribute, requested_type, data, data_size);
}

inline void EdInputContext::SetInput(i32 input, i32 value, f32 repeat_delay) {
    Set(input, value, repeat_delay);
}

void EdClassObjectNameControl::Render() {
}

EdInputContext::EdInputContext() {
}

void EdInputContext::Set(i32 input, f32 value, f32 repeat_delay) {
    if (value != 0.0f) {
        pressed[input] = held[input] == 0;
        held[input] = 1;
        values[input] = value;
        if (repeat_times[input] >= repeat_window + current_time) {
            repeat_times[input] = current_time;
            repeated[input] = 1;
        } else if (repeat_times[input] == 0.0f) {
            repeated[input] = 1;
        }
        repeat_times[input] += repeat_delay;
    } else {
        released[input] = held[input] != 0;
        held[input] = 0;
        values[input] = value;
        repeat_times[input] = 0.0f;
    }
}

void EdInputContext::Clear(i32 input) {
    if (input >= 0 && input <= 39) {
        cleared[input] = 1;
        values[input] = 0.0f;
    }
}

f32 EdInputContext::Get(i32 input) {
    if (input >= 0 && input <= 39) {
        return values[input];
    }
    return 0.0f;
}

f32 EdInputContext::GetPress(i32 input) {
    if (input >= 0 && input <= 39 && pressed[input] != 0) {
        return values[input];
    }
    return 0.0f;
}

f32 EdInputContext::GetRelease(i32 input) {
    if (input >= 0 && input <= 39 && released[input] != 0) {
        return values[input];
    }
    return 0.0f;
}

f32 EdInputContext::GetHold(i32 input) {
    if (input >= 0 && input <= 39 && held[input] != 0) {
        return values[input];
    }
    return 0.0f;
}

f32 EdInputContext::GetRepeat(i32 input) {
    if (input >= 0 && input <= 39 && repeated[input] != 0) {
        return values[input];
    }
    return 0.0f;
}

void EdControl::Refresh() {
}

void EdControl::Process(EdInputContext &) {
}

void EdControl::Render() {
}

EdVectorControl::EdVectorControl() {
}

void EdVectorControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(EdVectorControl));
}

void EdVectorControl::Destroy() {
    if (components[0] != NULL) {
        components[0]->data_ptr = NULL;
    }
    if (components[1] != NULL) {
        components[1]->data_ptr = NULL;
    }
    if (components[2] != NULL) {
        components[2]->data_ptr = NULL;
    }
}

/* Stores the edited row back into the member; w is always 1. */
void EdVectorControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdVectorControl *control = static_cast<EdVectorControl *>(item->data_ptr);
    VuVec vector;
    f32 value = 0.0f;
    control->GetVal(vector);
    if (item == control->components[0]) {
        value = NuAToF(reinterpret_cast<edui_prop_s *>(item)->property_text);
        vector.x = value;
    }
    if (item == control->components[1]) {
        value = NuAToF(reinterpret_cast<edui_prop_s *>(item)->property_text);
        vector.y = value;
    }
    if (item == control->components[2]) {
        value = NuAToF(reinterpret_cast<edui_prop_s *>(item)->property_text);
        vector.z = value;
    }
    vector.w = 1.0f;
    control->SetVal(vector);
    char text[128];
    NuSPrintf(text, "%.2f", value);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), text);
}

void EdVectorControl::Refresh() {
    VuVec vector;
    GetVal(vector);
    char value[128];
    NuSPrintf(value, "%.2f", vector.x);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[0]), value);
    NuSPrintf(value, "%.2f", vector.y);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[1]), value);
    NuSPrintf(value, "%.2f", vector.z);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[2]), value);
}

EdMatrixControl::EdMatrixControl() {
}

void EdMatrixControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(EdMatrixControl));
}

/* The editor message hooks; the format strings were compiled out, leaving
 * empty variadic bodies. */

template <class T> static void VuMtxSetIdentity(T &matrix) {
    VuMtxCopy(matrix, *(const VuMtx *)&ANI3_EVAL_IDENTITY_MATRIX);
}

void EdMatrixControl::Destroy() {
    if (components[0] != NULL) {
        components[0]->data_ptr = NULL;
    }
    if (components[1] != NULL) {
        components[1]->data_ptr = NULL;
    }
    if (components[2] != NULL) {
        components[2]->data_ptr = NULL;
    }
    if (components[3] != NULL) {
        components[3]->data_ptr = NULL;
    }
    if (components[4] != NULL) {
        components[4]->data_ptr = NULL;
    }
    if (components[5] != NULL) {
        components[5]->data_ptr = NULL;
    }
    if (components[6] != NULL) {
        components[6]->data_ptr = NULL;
    }
    if (components[7] != NULL) {
        components[7]->data_ptr = NULL;
    }
    if (components[8] != NULL) {
        components[8]->data_ptr = NULL;
    }
}

/* Rotation rows show degrees; scale rows show each axis row's length. */
void EdMatrixControl::Refresh() {
    VuMtx matrix;
    GetVal(matrix);
    char value[128];
    if (components[0] != NULL) {
        NuSPrintf(value, "%.2f", matrix.matrix.m30);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[0]), value);
    }
    if (components[1] != NULL) {
        NuSPrintf(value, "%.2f", matrix.matrix.m31);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[1]), value);
    }
    if (components[2] != NULL) {
        NuSPrintf(value, "%.2f", matrix.matrix.m32);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[2]), value);
    }
    if (components[3] != NULL || components[4] != NULL || components[5] != NULL) {
        NUANG x;
        NUANG y;
        NUANG z;
        NuMtxGetEulerXYZ(&matrix.matrix, &x, &y, &z);
        if (components[3] != NULL) {
            NuSPrintf(value, "%.2f", x * (360.0f / 65536.0f));
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[3]), value);
        }
        if (components[4] != NULL) {
            NuSPrintf(value, "%.2f", y * (360.0f / 65536.0f));
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[4]), value);
        }
        if (components[5] != NULL) {
            NuSPrintf(value, "%.2f", z * (360.0f / 65536.0f));
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[5]), value);
        }
    }
    if (components[6] != NULL) {
        f32 length = VuVecLength(*reinterpret_cast<VuVec *>(&matrix.matrix.m00));
        NuSPrintf(value, "%.2f", length);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[6]), value);
    }
    if (components[7] != NULL) {
        f32 length = VuVecLength(*reinterpret_cast<VuVec *>(&matrix.matrix.m10));
        NuSPrintf(value, "%.2f", length);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[7]), value);
    }
    if (components[8] != NULL) {
        f32 length = VuVecLength(*reinterpret_cast<VuVec *>(&matrix.matrix.m20));
        NuSPrintf(value, "%.2f", length);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(components[8]), value);
    }
}

/* Each group's rows are drawn unselected while its manipulator (mask bit
 * 8 move, 0x10 rotate, 0x20 scale) is active. */
void EdMatrixControl::SetMenuItemAttr(i32 mask, eduiitem_s *menu_item, eduiiattr_s *selected, eduiiattr_s *unselected) {
    if (menu_item == components[0] || menu_item == components[1] || menu_item == components[2]) {
        if (mask & 8) {
            memcpy(menu_item->colours, unselected, sizeof(eduiiattr_s));
        } else {
            memcpy(menu_item->colours, selected, sizeof(eduiiattr_s));
        }
    }
    if (menu_item == components[3] || menu_item == components[4] || menu_item == components[5]) {
        if (mask != 0 && (mask & 0x10)) {
            memcpy(menu_item->colours, unselected, sizeof(eduiiattr_s));
        } else {
            memcpy(menu_item->colours, selected, sizeof(eduiiattr_s));
        }
    }
    if (menu_item == components[6] || menu_item == components[7] || menu_item == components[8]) {
        if (mask != 0 && (mask & 0x20)) {
            memcpy(menu_item->colours, unselected, sizeof(eduiiattr_s));
        } else {
            memcpy(menu_item->colours, selected, sizeof(eduiiattr_s));
        }
    }
}

/* Accepts a typed choice by name or by number; anything else restores the
 * member's current value. */
void EdEnumControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdEnumControl *control = static_cast<EdEnumControl *>(item->data_ptr);
    edui_prop_s *property = reinterpret_cast<edui_prop_s *>(item);
    Item *entry;
    for (entry = control->items; entry->name != NULL; entry++) {
        if (NuStrICmp(entry->name, property->property_text) == 0) {
            eduiItemPropSetText(property, entry->name);
            return;
        }
    }
    i32 value = NuAToI(property->property_text);
    for (entry = control->items; entry->name != NULL; entry++) {
        if (entry->value == value) {
            eduiItemPropSetText(property, entry->name);
            return;
        }
    }
    control->GetVal(value);
    char text[128];
    NuSPrintf(text, "%d", value);
    eduiItemPropSetText(property, text);
}

char *EdEnumControl::GetEnumString(i32 value) {
    for (Item *entry = items; entry->name != NULL; entry++) {
        if (entry->value == value) {
            return entry->name;
        }
    }
    return "Unknown";
}

i32 EdEnumControl::FindItemValue(char *name) {
    for (Item *entry = items; entry->name != NULL; entry++) {
        if (NuStrICmp(entry->name, name)) {
            return entry->value;
        }
    }
    return 0;
}

void EdEnumControl::Refresh() {
    i32 value;
    GetVal(value);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), GetEnumString(value));
}

void EdBitControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdBitControl *control = static_cast<EdBitControl *>(item->data_ptr);
    edui_prop_s *property = reinterpret_cast<edui_prop_s *>(item);
    Item *entry;
    for (entry = control->items; entry->name != NULL; entry++) {
        if (NuStrICmp(entry->name, property->property_text) == 0) {
            eduiItemPropSetText(property, entry->name);
            return;
        }
    }
    i32 value = NuAToI(property->property_text);
    for (entry = control->items; entry->name != NULL; entry++) {
        if (entry->value == value) {
            eduiItemPropSetText(property, entry->name);
            return;
        }
    }
    control->GetVal(value);
    char text[128];
    NuSPrintf(text, "%d", value);
    eduiItemPropSetText(property, text);
}

void EdBitControl::Refresh() {
}

EdStringControl::EdStringControl() {
}

void EdStringControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(EdStringControl));
}

void EdStringControl::GetVal(char *value, i32 capacity) {
    if (reference->type_id == EdType_String) {
        reference->GetMemberData(object, EdType_String, value, capacity);
    }
}

void EdStringControl::SetVal(char const *value) {
    if (reference->type_id == EdType_String) {
        char copy[128];
        NuStrNCpy(copy, value, reference->size);
        reference->SetMemberData(object, EdType_String, copy, 0, NULL);
    }
}

void EdStringControl::Refresh() {
    char value[128];
    GetVal(value, sizeof(value));
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), value);
}

void EdStringControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    static_cast<EdStringControl *>(item->data_ptr)->SetVal(reinterpret_cast<edui_prop_s *>(item)->property_text);
}

void EdInputContext::Update(NUCAMERA *camera, FRAME_PAD *new_pad, f32 elapsed, bool) {
    f32 cursor_x = 0.5f;
    f32 cursor_y = 0.5f;
    VuVec ray_end;
    i32 i;

    pad = new_pad;
    view_position.x = camera->mtx.m30;
    view_position.y = camera->mtx.m31;
    view_position.z = camera->mtx.m32;
    view_direction.x = camera->mtx.m10;
    view_direction.y = camera->mtx.m11;
    view_direction.z = camera->mtx.m12;
    view_direction.x *= 1000.0;
    view_direction.y *= 1000.0;
    view_direction.z *= 1000.0;
    if (eduiUsedAlgPad(new_pad) > 0) {
        eduiSetCursorCoords(0.5f, 0.5f);
        EdInputUseMouse = 0;
        cursor_x = cursor_y = 0.5f;
    } else {
        f32 mouse_x;
        f32 mouse_y;
        PcGetMousePosition(&mouse_x, &mouse_y);
        if (mouse_x != EdInputMouseX || mouse_y != EdInputMouseY) {
            EdInputUseMouse = 1;
            EdInputMouseX = mouse_x;
            EdInputMouseY = mouse_y;
        }
        if (EdInputUseMouse) {
            cursor_x = EdInputMouseX;
            cursor_y = EdInputMouseY;
        }
    }
    NuCameraCalcRay(cursor_x, cursor_y, &ray_start.xyz, &ray_end.xyz, camera);
    ray_direction = ray_end - ray_start;
    delta_time = elapsed;

    if (eduiPropTextPos < 0) {
        i32 shift = NuKeyboard(0x2a) | NuKeyboard(0x36) | NuKeyboard(0x1f);
        i32 alt = NuKeyboard(0x38) | NuKeyboard(0xb8) | NuKeyboard(0x39);
        i32 control = NuKeyboard(0x1d) | NuKeyboard(0x9d) | NuKeyboard(0x2e);
        i32 left_click = NuMouseReadButtons() == 1 || (pad->digital_buttons & PAD_BUTTON_START);
        i32 square = 0;
        i32 left_select = left_click && !alt && !control;
        i32 right_click;
        f32 mouse_dx = NuMouseReadXVel();
        f32 mouse_dy = NuMouseReadYVel();
        f32 mouse_dz = NuMouseReadZVel();
        if (!edGetPadDisabled()) {
            if (eduiGetActiveMenu() == NULL) {
                u32 buttons = pad->digital_buttons;
                square = buttons & PAD_BUTTON_SQUARE;
                SetInput(38, static_cast<i32>(buttons & PAD_BUTTON_CROSS), elapsed);
            }
            right_click = NuMouseReadButtons() == 2 || (pad->digital_buttons & PAD_BUTTON_CIRCLE);
        } else {
            right_click = NuMouseReadButtons() == 2;
        }
        Set(0, mouse_dx, elapsed);
        Set(1, mouse_dy, elapsed);
        Set(2, mouse_dz, elapsed);
        SetInput(3, left_select, elapsed);
        SetInput(4, right_click && !alt && !control, elapsed);
        i32 key_q = NuKeyboard(0x10);
        SetInput(5, key_q, elapsed);
        i32 key_w = NuKeyboard(0x11);
        SetInput(6, key_w, elapsed);
        i32 key_e = NuKeyboard(0x12);
        SetInput(7, key_e, elapsed);
        i32 key_r = NuKeyboard(0x13);
        SetInput(8, key_r, elapsed);
        i32 key_f = NuKeyboard(0x21);
        SetInput(9, key_f, elapsed);
        i32 key_g = NuKeyboard(0x22);
        SetInput(10, key_g, elapsed);
        i32 key_insert = NuKeyboard(0xd2);
        SetInput(11, key_insert, elapsed);
        i32 key_del = NuKeyboard(0xd3);
        SetInput(12, key_del, elapsed);
        SetInput(13, alt, elapsed);
        i32 key_plus = NuKeyboard(0x0d);
        SetInput(14, key_plus, elapsed);
        i32 key_minus = NuKeyboard(0x0c);
        SetInput(15, key_minus, elapsed);
        SetInput(16, shift, elapsed);
        i32 key_right_bracket = NuKeyboard(0x1b);
        SetInput(17, key_right_bracket, elapsed);
        i32 key_left_bracket = NuKeyboard(0x1a);
        SetInput(18, key_left_bracket, elapsed);
        i32 key_right = NuKeyboard(0xcd);
        SetInput(19, key_right, elapsed);
        i32 key_left = NuKeyboard(0xcb);
        SetInput(20, key_left, elapsed);
        SetInput(21, shift, elapsed);
        SetInput(22, control, elapsed);
        SetInput(23, NuKeyboard(0x1f) && control, elapsed);
        i32 key_escape = NuKeyboard(0x01);
        SetInput(24, key_escape, elapsed);
        SetInput(25, left_click && !alt && control, elapsed);
        i32 key_1 = NuKeyboard(2);
        SetInput(26, key_1, elapsed);
        i32 key_2 = NuKeyboard(3);
        SetInput(27, key_2, elapsed);
        i32 key_3 = NuKeyboard(4);
        SetInput(28, key_3, elapsed);
        i32 key_4 = NuKeyboard(5);
        SetInput(29, key_4, elapsed);
        i32 key_5 = NuKeyboard(6);
        SetInput(30, key_5, elapsed);
        i32 key_6 = NuKeyboard(7);
        SetInput(31, key_6, elapsed);
        i32 key_7 = NuKeyboard(8);
        SetInput(32, key_7, elapsed);
        i32 key_8 = NuKeyboard(9);
        SetInput(33, key_8, elapsed);
        i32 key_9 = NuKeyboard(10);
        SetInput(34, key_9, elapsed);
        i32 key_0 = NuKeyboard(11);
        SetInput(35, key_0, elapsed);
        SetInput(37, square, elapsed);
        SetInput(39, static_cast<i32>(pad->digital_buttons & PAD_BUTTON_START), elapsed);
    } else {
        for (i = 0; i < 40; i++) {
            Set(i, 0.0f, elapsed);
        }
    }
    memset(cleared, 0, sizeof(cleared));
}

/* Members the active manipulator edits (mask) are drawn unselected unless
 * another member of the same object is the selected sub-object. */
void EdControl::SetMenuItemAttr(i32 mask, eduiitem_s *menu_item, eduiiattr_s *selected, eduiiattr_s *unselected) {
    if (reference->attributes & mask) {
        ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First();
        i32 subobject_count = 0;
        if (entry != NULL) {
            for (; entry != NULL; entry = entry->Next()) {
                if (entry->item.object == object && entry->item.reference != NULL) {
                    subobject_count++;
                    if (entry->item.reference == reference) {
                        break;
                    }
                }
            }
            if (entry == NULL && subobject_count != 0) {
                memcpy(menu_item->colours, selected, sizeof(eduiiattr_s));
                return;
            }
        }
        memcpy(menu_item->colours, unselected, sizeof(eduiiattr_s));
        return;
    }
    memcpy(menu_item->colours, selected, sizeof(eduiiattr_s));
}

void EdVectorControl::cbButton(eduimenu_s *menu, eduiitem_s *item, u32 value) {
    Drag<EdVectorControl>(item);
    cbChanged(menu, item, value);
}

/* Stores the edited row back into the member. Editing any rotation or scale
 * row rebuilds the 3x3 part from all rotation (and, when present, scale)
 * rows. */
void EdMatrixControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdMatrixControl *control = static_cast<EdMatrixControl *>(item->data_ptr);
    VuMtx matrix;
    control->GetVal(matrix);
    f32 value = NuAToF(reinterpret_cast<edui_prop_s *>(item)->property_text);
    if (item == control->components[0]) {
        matrix.matrix.m30 = value;
    }
    if (item == control->components[1]) {
        matrix.matrix.m31 = value;
    }
    if (item == control->components[2]) {
        matrix.matrix.m32 = value;
    }
    if (control->components[3] != NULL || control->components[4] != NULL || control->components[5] != NULL ||
        control->components[6] != NULL || control->components[7] != NULL || control->components[8] != NULL) {
        VuMtx rebuilt;
        VuMtxSetIdentity(rebuilt);
        if (control->components[6] != NULL && control->components[7] != NULL && control->components[8] != NULL) {
            VuVec scale;
            scale.x = NuAToF(reinterpret_cast<edui_prop_s *>(control->components[6])->property_text);
            scale.y = NuAToF(reinterpret_cast<edui_prop_s *>(control->components[7])->property_text);
            scale.z = NuAToF(reinterpret_cast<edui_prop_s *>(control->components[8])->property_text);
            scale.w = 1.0f;
            NuMtxScale(&rebuilt.matrix, &scale.xyz);
        }
        i32 x = (i32)(NuAToF(reinterpret_cast<edui_prop_s *>(control->components[3])->property_text) * (65536.0f / 360.0f));
        i32 y = (i32)(NuAToF(reinterpret_cast<edui_prop_s *>(control->components[4])->property_text) * (65536.0f / 360.0f));
        i32 z = (i32)(NuAToF(reinterpret_cast<edui_prop_s *>(control->components[5])->property_text) * (65536.0f / 360.0f));
        VuMtxRotateX(rebuilt, x);
        VuMtxRotateY(rebuilt, y);
        VuMtxRotateZ(rebuilt, z);
        matrix.matrix.m00 = rebuilt.matrix.m00;
        matrix.matrix.m01 = rebuilt.matrix.m01;
        matrix.matrix.m02 = rebuilt.matrix.m02;
        matrix.matrix.m03 = rebuilt.matrix.m03;
        matrix.matrix.m10 = rebuilt.matrix.m10;
        matrix.matrix.m11 = rebuilt.matrix.m11;
        matrix.matrix.m12 = rebuilt.matrix.m12;
        matrix.matrix.m13 = rebuilt.matrix.m13;
        matrix.matrix.m20 = rebuilt.matrix.m20;
        matrix.matrix.m21 = rebuilt.matrix.m21;
        matrix.matrix.m22 = rebuilt.matrix.m22;
        matrix.matrix.m23 = rebuilt.matrix.m23;
    }
    matrix.matrix.m33 = 1.0f;
    control->SetVal(matrix);
    char text[128];
    NuSPrintf(text, "%.2f", value);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), text);
}

void EdEnumControl::cbSelectItem(eduimenu_s *menu, eduiitem_s *item, u32 flags) {
    if (active_enum_control != NULL) {
        Item *choice = static_cast<Item *>(item->data_ptr);
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(active_enum_control->item), active_enum_control->GetEnumString(choice->value));
        active_enum_control->SetVal(choice->value);
        cbEdLevelDestroyOnSelect(menu, item, flags);
    }
}

/* Pops up the list of choices next to the item. */
void EdEnumControl::cbButton(eduimenu_s *menu, eduiitem_s *item, u32) {
    active_enum_control = static_cast<EdEnumControl *>(item->data_ptr);
    eduimenu_s *choices =
        eduiMenuCreate(item->x + menu->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (choices == NULL) {
        return;
    }
    for (Item *entry = active_enum_control->items; entry->name != NULL; entry++) {
        eduiMenuAddItem(choices, eduiItemSelCreate((u32)entry, item->colours, 0, 0, cbSelectItem, entry->name));
    }
    choices->flags |= EDUI_MENU_FIXED;
    eduiMenuAttach(menu, choices);
    eduiMenuFitWidth(choices, 5);
    eduiMenuFitOnScreen(choices, 30);
    reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
}

void EdBitControl::cbSelectItem(eduimenu_s *menu, eduiitem_s *item, u32 flags) {
    if (edBitControl != NULL) {
        Item *choice = static_cast<Item *>(item->data_ptr);
        eduiItemPropSetText(edBitItem, edBitControl->GetEnumString(choice->value));
        i32 value;
        edBitControl->GetVal(value);
        if (choice->value != 0) {
            value |= 1 << edBitIndex;
        } else {
            value &= ~(1 << edBitIndex);
        }
        edBitControl->SetVal(value);
        cbEdLevelDestroyOnSelect(menu, item, flags);
    }
}

void EdBitControl::cbButton(eduimenu_s *menu, eduiitem_s *item, u32) {
    edBitItem = reinterpret_cast<edui_prop_s *>(item);
    edBitControl = static_cast<EdBitControl *>(item->data_ptr);
    edBitIndex = edBitItem->extra_data;
    eduimenu_s *choices =
        eduiMenuCreate(item->x + menu->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (choices == NULL) {
        return;
    }
    for (Item *entry = edBitControl->items; entry->name != NULL; entry++) {
        eduiMenuAddItem(choices, eduiItemSelCreate((u32)entry, item->colours, 0, 0, cbSelectItem, entry->name));
    }
    choices->flags |= EDUI_MENU_FIXED;
    eduiMenuAttach(menu, choices);
    eduiMenuFitWidth(choices, 5);
    reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
}

void EdStringControl::cbPress(eduimenu_s *menu, eduiitem_s *item, u32) {
    eduiAddPropTextPickEnt(menu, item);
}

EdColourControl::EdColourControl() {
}

void EdColourControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(EdColourControl));
}

void EdColourControl::cbColourSelected(eduimenu_s *menu, eduiitem_s *item, u32 flags) {
    NUVEC colour;
    edui_colour_pick_s *picker = reinterpret_cast<edui_colour_pick_s *>(item);
    colour.x = picker->red;
    edui_prop_s *property = reinterpret_cast<edui_prop_s *>(edColourControl->item);
    colour.y = picker->green;
    colour.z = picker->blue;
    edColourControl->SetVal(colour);
    char value[128];
    NuSPrintf(value, "%.2f %.2f %.2f", colour.x, colour.y, colour.z);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(edColourControl->item), value);
    i32 packed = (i32)(colour.z * 255.0);
    packed |= 0xffffff00;
    packed <<= 8;
    packed |= (i32)(colour.y * 255.0) & 0xff;
    packed <<= 8;
    packed |= (i32)(colour.x * 255.0) & 0xff;
    property->button_colour = packed;
    cbEdLevelDestroyOnSelect(menu, item, flags);
}

void EdColourControl::cbButton(eduimenu_s *menu, eduiitem_s *item, u32) {
    edColourControl = static_cast<EdColourControl *>(item->data_ptr);
    eduimenu_s *picker_menu =
        eduiMenuCreate(item->x + menu->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (picker_menu == NULL) {
        return;
    }
    NUVEC colour;
    edColourControl->GetVal(colour);
    eduiitem_s *picker = eduiItemColourPickCreate(0, item->colours, cbColourSelected, "Colour");
    eduiItemColourPickSetRGB(reinterpret_cast<edui_colour_pick_s *>(picker), colour.x, colour.y, colour.z);
    eduiMenuAddItem(picker_menu, picker);
    eduiMenuAttach(menu, picker_menu);
    reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
}

EdColourControl::~EdColourControl() {
}

void EdColourControl::Refresh() {
    edui_prop_s *property = reinterpret_cast<edui_prop_s *>(item);
    NUVEC colour;
    GetVal(colour);
    char value[128];
    NuSPrintf(value, "%.2f %.2f %.2f", colour.x, colour.y, colour.z);
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), value);
    i32 packed = (i32)(colour.z * 255.0);
    packed |= 0xffffff00;
    packed <<= 8;
    packed |= (i32)(colour.y * 255.0) & 0xff;
    packed <<= 8;
    packed |= (i32)(colour.x * 255.0) & 0xff;
    property->button_colour = packed;
}

void EdColourControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    edui_prop_s *property = reinterpret_cast<edui_prop_s *>(item);
    EdColourControl *control = static_cast<EdColourControl *>(item->data_ptr);
    NUVEC colour;
    control->GetVal(colour);
    sscanf(property->property_text, "%f %f %f", &colour.x, &colour.y, &colour.z);
    control->SetVal(colour);
    char value[128];
    NuSPrintf(value, "%.2f %.2f %.2f", colour.x, colour.y, colour.z);
    eduiItemPropSetText(property, value);
    i32 packed = (i32)(colour.z * 255.0);
    packed |= 0xffffff00;
    packed <<= 8;
    packed |= (i32)(colour.y * 255.0) & 0xff;
    packed <<= 8;
    packed |= (i32)(colour.x * 255.0) & 0xff;
    property->button_colour = packed;
}

EdSfxNameControl::EdSfxNameControl() {
}

void EdSfxNameControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(EdSfxNameControl));
}

EdSfxNameControl::~EdSfxNameControl() {
}

/* The name is only set through the sound effect list. */
void EdSfxNameControl::cbChanged(eduimenu_s *, eduiitem_s *, u32) {
}

void EdSfxNameControl::cbSelectSfx(eduimenu_s *menu, eduiitem_s *item, u32) {
    if (sfxNameControl != NULL) {
        PlaySfxById(item->data, NULL);
        char *name = GetSfxName(item->data);
        if (name == NULL) {
            name = "None";
        }
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(sfxNameControl->item), name);
        sfxNameControl->SetVal(name);
        eduiMenuDetach(menu);
        eduiMenuDestroy(menu);
    }
}

void CursorTool::Initialise(variptr_u &, variptr_u &, i32) {
}

void EdDrawBegin(i32 index) {
    if (EdDrawMtl[0] == NULL) {
        EdDrawMtl[0] = NuMtlCreate3D(1);
        EdDrawMtl[0]->attribs.cull_mode = NUMTL_CULL_NONE;
        EdDrawMtl[0]->attribs.alpha_mode = NUMTL_ALPHA_BLEND;
        NuMtlUpdate(EdDrawMtl[0]);
        EdDrawMtl[1] = NuMtlCreate3D(1);
        EdDrawMtl[1]->attribs.cull_mode = NUMTL_CULL_NONE;
        EdDrawMtl[1]->attribs.z_mode = NUMTL_ZMODE_OFF;
        EdDrawMtl[1]->attribs.alpha_mode = NUMTL_ALPHA_BLEND;
        NuMtlUpdate(EdDrawMtl[1]);
    }
    NewMtl = index;
    NewPrim = EDDRAW_PRIM_PENDING;
}

void EdDrawEnd(void) {
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
}

void EdDrawMtx(NUMTX *matrix) {
    EdDrawEnd();
    EdDrawBegin(0);
    NewMtx = matrix;
}

void EdDrawLineSegment(NUVEC *a, NUVEC *b, i32 colour) {
    i32 vertex_colour = colour;
    if (NewPrim == EDDRAW_PRIM_PENDING) {
        NuPrim3DBegin(0xe, 5, EdDrawMtl[NewMtl], NewMtx);
        NewPrim = EDDRAW_PRIM_LINES;
    }
    EdDrawSetVertexColour(vertex_colour);
    EdDrawAddXYZ(a->x, a->y, a->z);
    EdDrawSetVertexColour(vertex_colour);
    EdDrawAddXYZ(b->x, b->y, b->z);
}

void EdDrawLineCross(NUVEC *position, f32 size, i32 colour) {
    NUVEC4 start;
    __declspec(align(16)) NUVEC4 end;
    start.y = end.y = position->y;
    start.z = end.z = position->z;
    start.x = position->x - size;
    end.x = position->x + size;
    EdDrawLineSegment(&start.xyz, &end.xyz, colour);
    start.x = end.x = position->x;
    start.y = position->y - size;
    end.y = position->y + size;
    EdDrawLineSegment(&start.xyz, &end.xyz, colour);
    start.y = end.y = position->y;
    start.z = position->z - size;
    end.z = position->z + size;
    EdDrawLineSegment(&start.xyz, &end.xyz, colour);
}

void EdDrawLineCircleX(VuVec *centre, f32 radius, i32 colour, i32 segments) {
    VuVec &origin = *centre;
    VuVec base;
    VuVec point;
    i32 segments_local = segments;
    VuVec previous;
    i32 i;
    base.x = 0.0f;
    base.y = 0.0f;
    base.z = radius;
    point = base + origin;
    for (i = 1; i <= segments_local; i++) {
        previous = point;
        NuVecRotateX(&point.xyz, &base.xyz, i * (0x10000 / segments_local));
        point = point + origin;
        EdDrawLineSegment(&previous.xyz, &point.xyz, colour);
    }
}

void EdSfxNameControl::cbButton(eduimenu_s *menu, eduiitem_s *item, u32) {
    sfxNameControl = static_cast<EdSfxNameControl *>(item->data_ptr);
    eduimenu_s *choices =
        eduiMenuCreate(item->x + menu->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (choices != NULL) {
        char value[128];
        sfxNameControl->GetVal(value, sizeof(value));
        eduiMenuAddItem(choices, eduiItemSelCreate((u32)-1, item->colours, 0, 0, cbSelectSfx, "None"));
        for (i32 id = 0;; id++) {
            char *name = GetSfxName(id);
            if (name == NULL) {
                break;
            }
            eduiMenuAddItem(choices, eduiItemSelCreate(id, item->colours, 0, 0, cbSelectSfx, name));
        }
        choices->flags |= EDUI_MENU_FIXED;
        eduiMenuAttach(menu, choices);
        eduiMenuFitWidth(choices, 5);
        reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
    }
}

BaseEditorList::BaseEditorList() {
}

void LevelEditor::RegisterEditor(BaseEditor &editor) {
    editors.InsertAfter(&editor, NULL);
}

void EdDrawLineCircleY(VuVec *centre, f32 radius, i32 colour, i32 segments) {
    VuVec &origin = *centre;
    VuVec base;
    VuVec point;
    i32 segments_local = segments;
    VuVec previous;
    i32 i;
    base.x = 0.0f;
    base.y = 0.0f;
    base.z = radius;
    point = base + origin;
    for (i = 1; i <= segments_local; i++) {
        previous = point;
        NuVecRotateY(&point.xyz, &base.xyz, i * (0x10000 / segments_local));
        point = point + origin;
        EdDrawLineSegment(&previous.xyz, &point.xyz, colour);
    }
}

void EdDrawLineCircleZ(VuVec *centre, f32 radius, i32 colour, i32 segments) {
    i32 colour_local = colour;
    VuVec &origin = *centre;
    VuVec base;
    VuVec point;
    VuVec previous;
    i32 i;
    base.x = 0.0f;
    base.y = radius;
    base.z = 0.0f;
    point = base + origin;
    for (i = 1; i <= segments; i++) {
        previous = point;
        NuVecRotateZ(&point.xyz, &base.xyz, i * (0x10000 / segments));
        point = point + origin;
        EdDrawLineSegment(&previous.xyz, &point.xyz, colour_local);
    }
}

EdToolList::EdToolList() {
}

SceneInstanceList::SceneInstanceList() {
}

EdSubSystemList::EdSubSystemList() {
}

void ClassEditor::RegisterTool(EdTool &tool) {
    tools.InsertAfter(&tool, NULL);
}

/* Picks the handle nearest the cursor ray and returns its index (0 for
 * none) with the axes it moves along; a drag keeps the pressed handle. */
i32 EdManipulator::SelectAxis(EdInputContext &input, VuVec &origin, VuVec &first, VuVec &second, VuMtx *matrix) {
    VuVec points[8];
    first.SetOrigin();
    second.SetOrigin();
    i32 nearest = 0;
    GetAxisLocators(origin, points, matrix);
    f32 nearest_distance = 3.402823466e38f;
    for (i32 index = 1; index < 8; index++) {
        f32 distance = LineToPointDistance(input.ray_start, input.ray_direction, points[index], NULL);
        f32 radius;
        if (index < 4) {
            radius = ManipulatorHandleRadius * Scale;
        } else {
            radius = ManipulatorBoxSize * Scale;
        }
        if (distance < radius && distance < nearest_distance) {
            nearest_distance = distance;
            nearest = index;
        }
    }
    switch (nearest) {
        case 1:
            first.SetUnitX();
            break;
        case 2:
            first.SetUnitY();
            break;
        case 3:
            first.SetUnitZ();
            break;
        case 4:
            first.SetUnitX();
            second.SetUnitY();
            break;
        case 5:
            first.SetUnitX();
            second.SetUnitZ();
            break;
        case 6:
        case 7:
            first.SetUnitY();
            second.SetUnitZ();
            break;
    }
    if (matrix != NULL) {
        VuMtxRotateVec(first, first, *matrix);
        VuMtxRotateVec(second, second, *matrix);
        VuVecNormalise(first, first);
        VuVecNormalise(second, second);
    }
    if (input.GetPress(3) != 0.0f) {
        selected_axis = nearest;
        first_axis = first;
        second_axis = second;
        return nearest;
    }
    if (input.GetHold(3) != 0.0f) {
        nearest = selected_axis;
        first = first_axis;
        second = second_axis;
        return nearest;
    }
    selected_axis = 0;
    VuVecSetOrigin(first_axis);
    VuVecSetOrigin(second_axis);
    return nearest;
}

/* The move/scale gizmo: spheres at the axis tips, boxes on the planes and
 * the centre, and arrows along the axes; grey when nothing editable is
 * selected. */
void EdManipulator::DrawAxis(VuVec &origin, VuMtx *matrix) {
    VuVec points[8];
    VuMtx box;
    GetAxisLocators(origin, points, matrix);
    EdDrawBegin(1);
    EdDrawLineSphere(&points[1].xyz, ManipulatorHandleRadius * Scale, 1.0f, attribute_selected ? AxisColour[1] : 0xff808080);
    EdDrawLineSphere(&points[2].xyz, ManipulatorHandleRadius * Scale, 1.0f, attribute_selected ? AxisColour[2] : 0xff808080);
    EdDrawLineSphere(&points[3].xyz, ManipulatorHandleRadius * Scale, 1.0f, attribute_selected ? AxisColour[3] : 0xff808080);
    VuMtxSetIdentity(box);
    VuMtxSetTranslation(box, points[4]);
    EdDrawLineCube(&box.matrix, ManipulatorBoxSize * Scale, attribute_selected ? AxisColour[4] : 0xff808080);
    VuMtxSetTranslation(box, points[5]);
    EdDrawLineCube(&box.matrix, ManipulatorBoxSize * Scale, attribute_selected ? AxisColour[5] : 0xff808080);
    VuMtxSetTranslation(box, points[6]);
    EdDrawLineCube(&box.matrix, ManipulatorBoxSize * Scale, attribute_selected ? AxisColour[6] : 0xff808080);
    VuMtxSetTranslation(box, points[7]);
    EdDrawLineCube(&box.matrix, ManipulatorBoxSize * Scale, attribute_selected ? AxisColour[7] : 0xff808080);
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
    EdDrawBegin(0);
    f32 size = ManipulatorHandleRadius * Scale;
    VuVec start;
    VuVec end;
    VuVec offset = points[1] - points[7];
    start = points[1] - offset * size * 0.5f;
    end = points[1] + offset * size * 0.5f;
    EdDrawPolyArrow(&start, &end, 8, attribute_selected ? AxisColour[1] : 0xff808080, size * 0.2f, size * 0.2f, 0.5f, 0.0f);
    offset = points[2] - points[7];
    start = points[2] - offset * size * 0.5f;
    end = points[2] + offset * size * 0.5f;
    EdDrawPolyArrow(&start, &end, 8, attribute_selected ? AxisColour[2] : 0xff808080, size * 0.2f, size * 0.2f, 0.2f, 0.0f);
    offset = points[3] - points[7];
    start = points[3] - offset * size * 0.5f;
    end = points[3] + offset * size * 0.5f;
    EdDrawPolyArrow(&start, &end, 8, attribute_selected ? AxisColour[3] : 0xff808080, size * 0.2f, size * 0.2f, 0.2f, 0.0f);
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
}

/* Picks the rotation circle under the cursor; while dragging, tracks the
 * angle swept around the picked axis in angle_delta. */
i32 EdManipulator::SelectRotator(EdInputContext &input, VuVec &center, VuVec &plane) {
    VuVec hits[2];
    VuVec normals[3];
    VuVec chosen;
    VuVec projection;
    VuVec screen_point;
    f32 distance = ManipulatorAxisLength * Scale;
    f32 nearest_distance = 3.402823466e38f;
    i32 axis = 0;
    i32 angle = 0;
    if (input.GetPress(3) == 0.0f && input.GetHold(3) != 0.0f) {
        axis = selected_axis;
        plane = first_axis;
        if (LineToPlaneIntersecion(input.ray_start, input.ray_direction, plane, &chosen)) {
            VuVec difference = chosen - center;
            switch (axis) {
                case 1:
                    angle = NuAtan2DA(difference.y, difference.z);
                    break;
                case 2:
                    angle = NuAtan2DA(difference.x, -difference.z);
                    break;
                case 3:
                    angle = NuAtan2DA(difference.x, difference.y);
                    break;
            }
            angle_delta = VuAngleDifference(last_angle, angle);
            last_angle = angle;
            return axis;
        }
        angle_delta = 0;
        return axis;
    }
    normals[0] = VuVec(1.0f, 0.0f, 0.0f, -center.x);
    normals[1] = VuVec(0.0f, 1.0f, 0.0f, -center.y);
    normals[2] = VuVec(0.0f, 0.0f, 1.0f, -center.z);
    if (LineToSphereIntersection(input.ray_start, input.ray_direction, center, distance + 0.01f, &hits[0], &hits[1])) {
        SpherePos1 = hits[0];
        SpherePos2 = hits[1];
        for (i32 candidate = 0; candidate < 3; candidate++) {
            for (i32 hit = 0; hit < 2; hit++) {
                VuVec &point = hits[hit];
                f32 distance_to_plane = VuVecDot(normals[candidate], point) + normals[candidate].w;
                projection = point - normals[candidate] * distance_to_plane;
                NuCameraTransformScreenClip(&projection.xyz, &projection.xyz, 1, NULL);
                NuCameraTransformScreenClip(&screen_point.xyz, &point.xyz, 1, NULL);
                distance = VuVecLength(screen_point - projection);
                if (distance < ManipulatorRotatorPickDistance && distance < nearest_distance) {
                    nearest_distance = distance;
                    chosen.x = point.x;
                    chosen.y = point.y;
                    chosen.z = point.z;
                    axis = candidate + 1;
                }
            }
        }
    }
    VuVec difference = chosen - center;
    switch (axis) {
        case 1:
            plane = VuVec(1.0f, 0.0f, 0.0f, 1.0f);
            plane.w = -center.x;
            angle = NuAtan2DA(difference.y, difference.z);
            break;
        case 2:
            plane = VuVec(0.0f, 1.0f, 0.0f, 1.0f);
            plane.w = -center.y;
            angle = NuAtan2DA(difference.x, -difference.z);
            break;
        case 3:
            plane = VuVec(0.0f, 0.0f, 1.0f, 1.0f);
            plane.w = -center.z;
            angle = NuAtan2DA(difference.x, difference.y);
            break;
    }
    if (input.GetPress(3) != 0.0f) {
        selected_axis = axis;
        first_axis = plane;
        start_angle = angle;
        last_angle = angle;
        angle_delta = 0;
        return axis;
    }
    selected_axis = 0;
    VuVecSetOrigin(first_axis);
    VuVecSetOrigin(second_axis);
    start_angle = 0;
    last_angle = 0;
    angle_delta = 0;
    return axis;
}

void EdDrawLineArrow(NUMTX *transform, f32 size, i32 colour) {
    VuVec points[4];
    VuVec point;
    i32 i;
    point.x = 0.0f;
    point.y = 0.0f;
    point.z = -size;
    point.w = 0.0f;
    points[0] = point;
    point.x = 0.0f;
    point.y = 0.0f;
    point.z = size;
    point.w = 0.0f;
    points[1] = point;
    point.x = size * 0.5f;
    point.y = 0.0f;
    point.z = 0.0f;
    point.w = 0.0f;
    points[2] = point;
    point.x = -size * 0.5f;
    point.y = 0.0f;
    point.z = 0.0f;
    point.w = 0.0f;
    points[3] = point;
    for (i = 0; i < 4; i++) {
        VuVecMtxTransform(points[i], points[i], transform);
    }
    EdDrawLineSegment(&points[0].xyz, &points[1].xyz, colour);
    EdDrawLineSegment(&points[1].xyz, &points[2].xyz, colour);
    EdDrawLineSegment(&points[1].xyz, &points[3].xyz, colour);
    EdDrawLineSegment(&points[2].xyz, &points[3].xyz, colour);
}

void EdDrawLineCube(NUMTX *transform, f32 size, i32 colour) {
    VuVec points[9];
    VuVec point;
    i32 i;
    point.x = size;
    point.y = size;
    point.z = -size;
    point.w = 0.0f;
    points[0] = point;
    point.x = size;
    point.y = size;
    point.z = size;
    point.w = 0.0f;
    points[1] = point;
    point.x = -size;
    point.y = size;
    point.z = size;
    point.w = 0.0f;
    points[2] = point;
    point.x = -size;
    point.y = size;
    point.z = -size;
    point.w = 0.0f;
    points[3] = point;
    point.x = size;
    point.y = -size;
    point.z = -size;
    point.w = 0.0f;
    points[4] = point;
    point.x = size;
    point.y = -size;
    point.z = size;
    point.w = 0.0f;
    points[5] = point;
    point.x = -size;
    point.y = -size;
    point.z = size;
    point.w = 0.0f;
    points[6] = point;
    point.x = -size;
    point.y = -size;
    point.z = -size;
    point.w = 0.0f;
    points[7] = point;
    point.x = 0.0f;
    point.y = 0.0f;
    point.z = size;
    point.w = 0.0f;
    points[8] = point;
    for (i = 0; i < 9; i++) {
        VuVecMtxTransform(points[i], points[i], transform);
    }
    EdDrawLineSegment(&points[0].xyz, &points[1].xyz, colour);
    EdDrawLineSegment(&points[1].xyz, &points[2].xyz, colour);
    EdDrawLineSegment(&points[2].xyz, &points[3].xyz, colour);
    EdDrawLineSegment(&points[3].xyz, &points[0].xyz, colour);
    EdDrawLineSegment(&points[0].xyz, &points[2].xyz, colour);
    EdDrawLineSegment(&points[1].xyz, &points[3].xyz, colour);
    EdDrawLineSegment(&points[4].xyz, &points[5].xyz, colour);
    EdDrawLineSegment(&points[5].xyz, &points[6].xyz, colour);
    EdDrawLineSegment(&points[6].xyz, &points[7].xyz, colour);
    EdDrawLineSegment(&points[7].xyz, &points[4].xyz, colour);
    EdDrawLineSegment(&points[0].xyz, &points[4].xyz, colour);
    EdDrawLineSegment(&points[1].xyz, &points[5].xyz, colour);
    EdDrawLineSegment(&points[2].xyz, &points[6].xyz, colour);
    EdDrawLineSegment(&points[3].xyz, &points[7].xyz, colour);
    EdDrawLineSegment(&points[5].xyz, &points[8].xyz, colour);
    EdDrawLineSegment(&points[6].xyz, &points[8].xyz, colour);
}

void EdDrawLineSphere(NUVEC *center, f32 radius, f32 scale, i32 colour) {
    VuVec first;
    VuVec second;
    f64 radius_squared = radius * radius;
    f32 first_radius;
    f32 second_radius;
    f32 first_height;
    f32 second_height;
    i32 latitude;
    i32 angle;
    f32 cosine;
    f32 sine;
    for (latitude = 0; latitude < 8; latitude++) {
        if (latitude < 4) {
            first_radius = radius * NU_SIN_LUT(latitude * 0x1000);
        } else {
            first_radius = radius * NU_SIN_LUT((8 - latitude) * 0x1000);
        }
        if (latitude < 3) {
            second_radius = radius * NU_SIN_LUT((latitude + 1) * 0x1000);
        } else {
            second_radius = radius * NU_SIN_LUT((7 - latitude) * 0x1000);
        }
        first_height = NuFsqrt(radius_squared - first_radius * first_radius) * scale;
        second_height = NuFsqrt(radius_squared - second_radius * second_radius) * scale;
        if (latitude > 4) {
            first_height = -first_height;
        }
        if (latitude > 3) {
            second_height = -second_height;
        }
        first_height += center->y;
        second_height += center->y;
        for (angle = 0; angle < 0x10000; angle += 0x2000) {
            cosine = NU_COS_LUT(angle);
            sine = NU_SIN_LUT(angle);
            first = VuVec(center->x + first_radius * cosine, first_height, center->z + first_radius * sine, 1.0f);
            second = VuVec(center->x + second_radius * cosine, second_height, center->z + second_radius * sine, 1.0f);
            EdDrawLineSegment(&first.xyz, &second.xyz, colour);
            if (latitude != 0) {
                second = VuVec(center->x + first_radius * NU_COS_LUT(angle + 0x2000), first_height,
                               center->z + first_radius * NU_SIN_LUT(angle + 0x2000), 1.0f);
                EdDrawLineSegment(&first.xyz, &second.xyz, colour);
            }
        }
    }
}

void EdDrawPolyTri(NUVEC *a, NUVEC *b, NUVEC *c, i32 colour) {
    i32 vertex_colour = colour;
    if (NewPrim == EDDRAW_PRIM_PENDING) {
        NuPrim3DBegin(0xc, 5, EdDrawMtl[NewMtl], NewMtx);
        NewPrim = EDDRAW_PRIM_TRIANGLES;
    }
    EdDrawSetVertexColour(vertex_colour);
    EdDrawAddXYZ(a->x, a->y, a->z);
    EdDrawSetVertexColour(vertex_colour);
    EdDrawAddXYZ(b->x, b->y, b->z);
    EdDrawSetVertexColour(vertex_colour);
    EdDrawAddXYZ(c->x, c->y, c->z);
}

void EdDrawPolySector(NUVEC *center, f32 radius, i32 axis, i32 first_angle, i32 last_angle, i32 colour, i32 segments) {
    VuVec first;
    VuVec second;
    i32 step;
    i32 angle;
    i32 remaining;
    if (segments == 0) {
        segments = 16;
    }
    step = 0x10000 / segments;
    if (first_angle < last_angle) {
        remaining = VuAngleDifference(last_angle, first_angle);
        angle = first_angle;
    } else {
        remaining = VuAngleDifference(first_angle, last_angle);
        angle = last_angle;
    }
    if (remaining <= 0) {
        return;
    }
    do {
        i32 delta;
        if (remaining > step) {
            delta = step;
            remaining -= step;
        } else {
            delta = remaining;
            remaining = 0;
        }
        i32 next_angle = angle + delta;
        switch (axis) {
            case 1:
                first.SetUnitZ();
                VuVecScale(first, first, -radius);
                NuVecRotateY(&first.xyz, &first.xyz, -angle);
                second.SetUnitZ();
                VuVecScale(second, second, -radius);
                NuVecRotateY(&second.xyz, &second.xyz, -next_angle);
                break;
            case 2:
                first.SetUnitY();
                VuVecScale(first, first, radius);
                NuVecRotateZ(&first.xyz, &first.xyz, -angle);
                second.SetUnitY();
                VuVecScale(second, second, radius);
                NuVecRotateZ(&second.xyz, &second.xyz, -next_angle);
                break;
            case 0:
                first.SetUnitZ();
                VuVecScale(first, first, radius);
                NuVecRotateX(&first.xyz, &first.xyz, -angle);
                second.SetUnitZ();
                VuVecScale(second, second, radius);
                NuVecRotateX(&second.xyz, &second.xyz, -next_angle);
                break;
        }
        first.x += center->x;
        first.y += center->y;
        first.z += center->z;
        second.x += center->x;
        second.y += center->y;
        second.z += center->z;
        EdDrawPolyTri(center, &first.xyz, &second.xyz, colour);
        angle = next_angle;
    } while (remaining > 0);
}

void EdDrawPolyCylinder(NUMTX *matrix, f32 half_height, f32 radius, f32 top_radius, i32 segments, i32 colour, i32 cap_bottom, i32 cap_top) {
    VuVec a;
    VuVec b;
    VuVec c;
    i32 tri_colour = 0;
    f32 scale = top_radius / radius;
    i32 dark = (((((u8)(((colour >> 16) & 0xff) * 0xdc / 256)) << 8) | ((u8)(((colour >> 8) & 0xff) * 0xdc / 256))) << 8) |
               (((colour & 0xff) * 0xdc / 256) & 0xff) | (colour & 0xff000000);
    f32 s0;
    f32 c0;
    f32 s1;
    f32 c1;
    f32 s2;
    f32 c2;
    i32 i;

    EdDrawMtx(matrix);
    s0 = NU_SIN_LUT(0) * radius;
    c0 = NU_COS_LUT(0) * radius;
    for (i = 0; i < segments; i++) {
        i32 angle;
        tri_colour = (i & 1) ? dark : colour;
        angle = ((i + 1) << 16) / segments;
        s1 = NU_SIN_LUT(angle) * radius;
        c1 = NU_COS_LUT(angle) * radius;
        a = VuVec(s0 * scale, c0 * scale, half_height, 1.0f);
        b = VuVec(s1 * scale, c1 * scale, half_height, 1.0f);
        c = VuVec(s1, c1, -half_height, 1.0f);
        EdDrawPolyTri(&a.xyz, &b.xyz, &c.xyz, tri_colour);
        a = VuVec(s0 * scale, c0 * scale, half_height, 1.0f);
        b = VuVec(s1, c1, -half_height, 1.0f);
        c = VuVec(s0, c0, -half_height, 1.0f);
        EdDrawPolyTri(&a.xyz, &b.xyz, &c.xyz, tri_colour);
        s0 = s1;
        c0 = c1;
    }
    if (cap_bottom != 0 || cap_top != 0) {
        i32 angle = 0x10000 / segments;
        s0 = NU_SIN_LUT(0) * radius;
        c0 = NU_COS_LUT(0) * radius;
        s1 = NU_SIN_LUT(angle) * radius;
        c1 = NU_COS_LUT(angle) * radius;
        for (i = 0; i < segments - 2; i++) {
            angle = ((i + 2) << 16) / segments;
            s2 = NU_SIN_LUT(angle) * radius;
            c2 = NU_COS_LUT(angle) * radius;
            if (cap_top != 0) {
                a = VuVec(s0 * scale, c0 * scale, half_height, 1.0f);
                b = VuVec(s2 * scale, c2 * scale, half_height, 1.0f);
                c = VuVec(s1 * scale, c1 * scale, half_height, 1.0f);
                EdDrawPolyTri(&a.xyz, &b.xyz, &c.xyz, tri_colour);
            }
            if (cap_bottom != 0) {
                a = VuVec(s0, c0, -half_height, 1.0f);
                b = VuVec(s1, c1, -half_height, 1.0f);
                c = VuVec(s2, c2, -half_height, 1.0f);
                EdDrawPolyTri(&a.xyz, &b.xyz, &c.xyz, tri_colour);
            }
            s1 = s2;
            c1 = c2;
        }
    }
    EdDrawMtx(NULL);
}

void EdDrawPolyCylinderEx(VuVec *start, VuVec *end, i32 sides, i32 colour, i32 cap_colour, f32 radius, f32 limit, f32 offset) {
    __declspec(align(16)) NUMTX transform;
    VuVec direction;
    VuVec center;
    NUANGVEC angles;
    f32 length;
    f32 half_length;
    f32 first_radius;
    f32 second_radius;
    direction = *end - *start;
    length = NuFsqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    if (length > 0.0f) {
        f32 inverse_length = 1.0f / length;
        direction.x *= inverse_length;
        direction.y *= inverse_length;
        direction.z *= inverse_length;
        if (direction.x == 0.0f && direction.z == 0.0f) {
            angles.x = 0x2000;
            angles.y = 0;
        } else {
            angles.y = NuAtan2D(direction.x, direction.z);
            NuVecRotateY(&direction.xyz, &direction.xyz, -angles.y);
            angles.x = -NuAtan2D(direction.y, direction.z);
        }
        angles.z = 0;
        center = (*end + *start) * 0.5f;
        NuMtxSetRotateXYZVU0(&transform, &angles);
        NuMtxTranslate(&transform, &center.xyz);
        half_length = length * 0.5f;
        first_radius = radius * half_length;
        second_radius = first_radius * 0.1f;
        if (limit > first_radius) {
            first_radius = limit;
        }
        if (first_radius > offset) {
            first_radius = offset;
        }
        if (limit > second_radius) {
            second_radius = limit;
        }
        if (second_radius > offset) {
            second_radius = offset;
        }
        EdDrawPolyCylinder(&transform, half_length, first_radius, second_radius, sides, colour, 1, 1);
    }
}

void EdDrawPolyArrow(VuVec *from, VuVec *to, i32 segments, i32 colour, f32 min_radius, f32 max_radius, f32 radius_scale, f32 radius_bias) {
    __declspec(align(16)) NUMTX matrix;
    VuVec rotated;
    VuVec position;
    NUANGVEC angles;
    f32 length;
    f32 half_length;
    f32 radius;

    VuVec delta = *to - *from;
    length = NuFsqrt(delta.y * delta.y + delta.x * delta.x + delta.z * delta.z);
    if (length > 0.0f) {
        rotated = delta.DividedBy(length);
        half_length = length * (f64)0.4f;
        radius = half_length * radius_scale + radius_bias;
        if (rotated.x == 0.0f && rotated.z == 0.0f) {
            angles.x = -0x4000;
            angles.y = 0;
        } else {
            angles.y = NuAtan2D(rotated.x, rotated.z);
            NuVecRotateY(&rotated.xyz, &rotated.xyz, -angles.y);
            angles.x = -NuAtan2D(rotated.y, rotated.z);
        }
        angles.z = 0;
        if (radius < min_radius) {
            radius = min_radius;
        }
        if (radius > max_radius) {
            radius = max_radius;
        }
        position = *from + delta * 0.4f;
        NuMtxSetRotateXYZVU0(&matrix, &angles);
        NuMtxTranslate(&matrix, &position.xyz);
        EdDrawPolyCylinder(&matrix, half_length, radius, radius, segments, colour, 1, 0);
        NuMtxTranslateNeg(&matrix, &position.xyz);
        position = *to - delta * 0.1f;
        NuMtxTranslate(&matrix, &position.xyz);
        radius *= (f64)1.6f;
        half_length *= 0.25f;
        EdDrawPolyCylinder(&matrix, half_length, radius, 0.0f, segments, colour, 1, 0);
    }
}

void EdDrawPolyAxis(NUMTX *transform, f32 size, i32 opacity) {
    VuVec *origin = reinterpret_cast<VuVec *>(&transform->translation);
    VuVec tip = *reinterpret_cast<VuVec *>(&transform->m00) * size;
    tip = *origin + tip;
    f32 width = size * 0.02f;
    EdDrawPolyArrow(origin, &tip, 8, ((opacity & 0xff) | 0xff000000), width, width, 0.02f, 0.0f);
    tip = *origin + *reinterpret_cast<VuVec *>(&transform->m10) * size;
    EdDrawPolyArrow(origin, &tip, 8, (((opacity & 0xff) << 8) | 0xff000000), width, width, 0.02f, 0.0f);
    tip = *origin + *reinterpret_cast<VuVec *>(&transform->m20) * size;
    EdDrawPolyArrow(origin, &tip, 8, (((opacity & 0xff) << 16) | 0xff000000), width, width, 0.02f, 0.0f);
}

void eduiSetPinnedMenu(eduimenu_s *menu) {
    edLevelPinnedMenu = menu;
}

void edSetPadDisabled(i32 disabled) {
    pad_disabled = disabled;
}

i32 edGetPadDisabled() {
    return pad_disabled;
}

/* Loads a .led image already in memory (file_begin..file_end). */
i32 LevelEditor::LoadState(variptr_u *buffer, variptr_u *buffer_end, variptr_u *scratch_begin, variptr_u *scratch_end,
                           variptr_u *file_begin, variptr_u *file_end) {
    i32 result;
    SetLoading(1);
    MemoryBuffer source;
    MemoryBuffer scratch;
    scratch.Set(scratch_begin, scratch_end);
    result = 0;
    if (!multi_load_active) {
        theClassEditor.PreLoadInitialisation(&source, &scratch);
    }
    i32 file_size = file_end->addr - file_begin->addr;
    NUFILE file = NuMemFileOpen(file_begin->void_ptr, file_size, 0);
    if (file) {
        EdFileInputStream stream(&source, &scratch);
        stream.Open(file, 4);
        stream.flags = EDSTREAM_STATE;
        result = ReadStream(stream);
        stream.Close();
        NuFileClose(file);
    }
    if (!multi_load_active) {
        theClassEditor.PostLoadInitialisation(&source, &scratch);
    }
    SetLoading(0);
    return result;
}

PlaceableNameControl::PlaceableNameControl() : reserved_10(0) {
}

PropertyMenuList::PropertyMenuList() {
}

/* Property labels: "<type> <member>" when type names are shown. */
void PropertyTool::GetTypeName(EdRef *reference, char *name) {
    if (show_type_names != 0) {
        EdType *type = theRegistry.GetType(reference->type_id);
        if (type != NULL) {
            NuSPrintf(name, "%s %s", type->name, reference->name);
        } else {
            NuStrCpy(name, reference->name);
        }
    } else {
        NuStrCpy(name, reference->name);
    }
}

void PropertyTool::GetClassName(EdRef *reference, char *name) {
    if (show_type_names != 0) {
        EdClass *ed_class = theRegistry.GetClass(reference->type_id);
        if (ed_class != NULL) {
            NuSPrintf(name, "%s %s", ed_class->name, reference->name);
        } else {
            NuStrCpy(name, reference->name);
        }
    } else {
        NuStrCpy(name, reference->name);
    }
}

void PropertyTool::SelectAttr(i32 selected) {
    for (PropertyMenu *property_menu = menus.First(); property_menu != NULL; property_menu = property_menu->Next()) {
        property_menu->SelectAttr(selected);
    }
}

void PropertyTool::SetMenuControl(eduimenu_s *menu, EdControl *control) {
    for (PropertyMenu *property_menu = menus.First(); property_menu != NULL; property_menu = property_menu->Next()) {
        if (property_menu->menu == menu) {
            property_menu->control = control;
            return;
        }
    }
}

void PropertyTool::AddPropertyMenuItems(eduimenu_s *menu, EdClass *ed_class, void *object, eduiitem_s *parent) {
    for (EdRef *member = ed_class->members.First(); member != NULL; member = member->Next()) {
        if (member->attributes & EDREF_ATTR_CLASS) {
            eduiitem_s *expander = eduiItemExpanderCreate(0, &EdLevelAttr, NULL, member->name);
            if (parent != NULL) {
                eduiItemExpanderAddChild(parent, expander);
            } else {
                eduiMenuAddItem(menu, expander);
            }
            i32 class_id = member->type_id;
            EdClass *member_class = class_id >= 0 && class_id < theRegistry.class_count ? &theRegistry.classes[class_id] : NULL;
            void *member_object = member->GetMemberObject(object);
            AddPropertyMenuItems(menu, member_class, member_object, expander);
        } else if (member->control != NULL) {
            eduiitem_s *last = menu->last;
            member->control->AddMenuItem(menu, member, object);
            if (parent != NULL) {
                eduiitem_s *item = last != NULL ? last->next : menu->first;
                while (item != NULL) {
                    eduiitem_s *next = item->next;
                    eduiMenuRemoveItem(menu, item);
                    eduiItemExpanderAddChild(parent, item);
                    item = next;
                }
            }
        }
    }
}

/* Places a new menu right of the others, wrapping back to the left edge. */
void PropertyTool::AutoLocateMenu(PropertyMenu *property_menu) {
    f64 border = 0.0;
    eduimenu_s *menu = property_menu->menu;
    bool use_stored_metrics = true;
    i32 placed;
    menu->x = 20;
    menu->y = 5;
    do {
        placed = 1;
        for (PropertyMenu *other = menus.First(); other != NULL; other = other->Next()) {
            if (other->menu != menu) {
                use_stored_metrics = false;
                if (menu->x + menu->width >= other->menu->x && menu->x <= other->menu->x + other->menu->width) {
                    placed = 0;
                    menu->x += 10;
                    break;
                }
            }
        }
        if (use_stored_metrics) {
            ediMenuRetrieveMetrics(menu);
        }
        if (menu->x + menu->width > 640.0 - border) {
            menu->x = 20;
            menu->y = 5;
            return;
        }
    } while (!placed);
}

inline PropertyMenu::PropertyMenu() {
}

PropertyMenu *PropertyTool::FindItemMenu(PropertyMenu *menu, ClassObjectListEntry *entry) {
    for (; menu != NULL; menu = menu->Next()) {
        if (menu->ContainsObject(entry->item.object)) {
            return menu;
        }
    }
    return NULL;
}

/* Rebuilds the menu list from the class editor's selection, keeping the
 * menus of objects that stay selected, then lets the menus take the input. */
i32 PropertyTool::ProcessMenu(EdInputContext &input) {
    PropertyMenuList list;
    i32 order = 0;
    PropertyMenu *menu;
    menu = menus.First();
    while (menu != NULL) {
        menu->order = order++;
        menu = menu->Next();
    }
    ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First();
    while (entry != NULL) {
        menu = FindItemMenu(menus.First(), entry);
        if (menu != NULL) {
            menu->ClearObjecs();
            menu->AddObject(entry->item);
            menus.Remove(menu);
            list.InsertSorted(menu);
        } else {
            PropertyMenu *listed = FindItemMenu(list.First(), entry);
            if (listed != NULL) {
                listed->AddObject(entry->item);
                // MATCH-EXCEPTION: assumed test, always true here; without it VC8 inlines the second InsertSorted.
            } else if (menu == NULL) {
                PropertyMenu *other = menus.First();
                while (other != NULL) {
                    ediMenuStoreMetrics(other->menu);
                    other = other->Next();
                }
                menu = CreatePropertyMenu(entry->item);
                ediMenuRetrieveMetrics(menu->menu);
                menu->order = -1;
                list.InsertSorted(menu);
            }
        }
        entry = entry->Next();
    }
    while ((menu = menus.First()) != NULL) {
        menus.Remove(menu);
        delete menu;
    }
    menus = list;
    if (theLevelEditor.IsMenuActive()) {
        return 0;
    }
    EdControl::Input = &input;
    PropertyMenu *active = GetActiveMenu(menus.First());
    if (active != NULL) {
        RefreshMenuControls(active);
        if (eduiMenuProcess(active->menu, input.delta_time, input.pad) != 0) {
            return 1;
        }
    }
    for (menu = menus.First(); menu != NULL;) {
        PropertyMenu *next = menu->Next();
        if (menu != active) {
            RefreshMenuControls(menu);
            if (eduiMenuProcess(menu->menu, input.delta_time, input.pad) != 0) {
                return 1;
            }
        }
        menu = next;
    }
    if (input.pad->digital_buttons_pressed & PAD_BUTTON_SELECT) {
        ToggleActiveMenu();
    }
    EdControl::Input = NULL;
    return 0;
}

i32 PropertyTool::Process(EdInputContext &input) {
    i32 result = ProcessMenu(input);
    ProcessControls(input);
    return result;
}

/* Moves a menu ahead of every ordered and new (-1) menu. */
void PropertyTool::BringToFront(PropertyMenu *menu) {
    menus.Remove(menu);
    menu->order = -2;
    menus.InsertSorted(menu);
}

PropertyMenu *PropertyTool::GetActiveMenu(PropertyMenu *menu) {
    if (menu == NULL) {
        return NULL;
    }
    if (menu->menu == eduiGetActiveMenuParent()) {
        return menu;
    }
    menu = menu->Next();
    return GetActiveMenu(menu);
}

PropertyMenu *PropertyTool::GetNextActiveMenu() {
    PropertyMenu *next = NULL;
    PropertyMenu *menu = GetActiveMenu(menus.First());
    if (menu != NULL) {
        next = menu->Next();
    }
    return next;
}

void PropertyTool::SetDefaultActiveMenu(PropertyMenu *menu) {
    if (menu != NULL && menu->menu != NULL) {
        eduiSetActiveMenu(GetMenuActiveChild(menu->menu));
    } else {
        eduiSetActiveMenu(edLevelActiveMenu != NULL ? edLevelActiveMenu : edLevelPinnedMenu);
    }
}

i32 PropertyTool::ProcessControls(EdInputContext &input) {
    for (PropertyMenu *menu = menus.First(); menu != NULL; menu = menu->Next()) {
        if (menu->control != NULL) {
            menu->control->Process(input);
        }
    }
    return 0;
}

bool PropertyTool::HasActiveMenu() {
    return menus.First() ? true : false;
}

ClassObjectList::ClassObjectList() {
}

void SerialiseChar(EdStream &stream, void *data, i32) {
    stream.Serialise(*static_cast<char *>(data));
}

void SerialiseShort(EdStream &stream, void *data, i32) {
    stream.Serialise(*static_cast<i32 *>(data));
}

void SerialiseInt(EdStream &stream, void *data, i32) {
    stream.Serialise(*static_cast<i32 *>(data));
}

void SerialiseFloat(EdStream &stream, void *data, i32) {
    stream.Serialise(*static_cast<f32 *>(data));
}

EdRef::EdRef(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes, EdControl *member_control, i32 group) {
    char direct_type[32];
    i32 length;
    attributes = 0;
    length = NuStrLen(type_name);
    if (length > 0 && type_name[length - 1] == '*') {
        NuStrCpy(direct_type, type_name);
        attributes |= EDREF_ATTR_POINTER;
        direct_type[length - 1] = '\0';
        type_name = direct_type;
    }
    type_id = theRegistry.GetTypeId(type_name);
    if (type_id >= 0) {
        EdType *type = theRegistry.GetType(type_id);
        if (type->size < 0 && member_size <= 0) {
            EdTrace(type->name);
        }
    } else {
        type_id = theRegistry.GetClassId(type_name);
        attributes |= EDREF_ATTR_CLASS;
    }
    name = member_name;
    member_offset = offset;
    size = member_size;
    attributes |= member_attributes;
    control = member_control;
    replication_group = group;
}

/* Writes (or reads) one member description; version 0 streams carry no
 * size. Class-typed members are written with their stream class index. */
void EdRef::Serialise(EdStream &stream, i32 *class_mapping) {
    if (stream.GetVersion() == 0) {
        stream.Serialise(type_id);
        stream.SerialiseString(&name);
        stream.Serialise(member_offset);
        stream.Serialise(attributes);
        return;
    }
    if ((attributes & EDREF_ATTR_CLASS) && class_mapping != NULL) {
        stream.Serialise(class_mapping[type_id]);
    } else {
        stream.Serialise(type_id);
    }
    stream.SerialiseString(&name);
    stream.Serialise(member_offset);
    stream.Serialise(size);
    stream.Serialise(attributes);
}

void EdRef::CheckType(i32 requested_type) const {
    if (requested_type == type_id || (type_id == EdType_NuVec && requested_type == EdType_VuVec) ||
        (type_id == EdType_NuMtx && requested_type == EdType_VuMtx)) {
        return;
    }
    EdType *requested = theRegistry.GetType(requested_type);
    EdType *actual = theRegistry.GetType(type_id);
    EdTrace(requested->name, actual->name);
}

i32 EdRef::GetTypeSize(i32 requested_type, i32 data_size) const {
    CheckType(requested_type);
    i32 type_size = size > 0 ? size : theRegistry.GetType(type_id)->size;
    if (data_size > 0 && type_size > data_size) {
        EdTrace(theRegistry.GetType(type_id)->name, type_size);
    }
    return type_size;
}

void EdRef::GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const {
    void *member = static_cast<u8 *>(object) + member_offset;
    i32 type_size = GetTypeSize(requested_type, data_size);
    if (member != NULL) {
        if (attributes & EDREF_ATTR_POINTER) {
            member = *static_cast<void **>(member);
        }
        PCByteCopy(data, member, type_size);
    }
}

void EdRef::SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const {
    void *member = static_cast<u8 *>(object) + member_offset;
    i32 type_size = GetTypeSize(requested_type, data_size);
    if (member != NULL) {
        if (attributes & EDREF_ATTR_POINTER) {
            member = *static_cast<void **>(member);
        }
        PCByteCopy(member, data, type_size);
    }
}

void EdRegistry::RegisterBaseTypes() {
    EdType_Char = RegisterType("Char", 1, SerialiseChar);
    EdType_Short = RegisterType("Short", 2, SerialiseShort);
    EdType_Int = RegisterType("Int", 4, SerialiseInt);
    EdType_Float = RegisterType("Float", 4, SerialiseFloat);
    EdType_VuVec = RegisterType("VuVec", 16, SerialiseVuVec);
    EdType_VuMtx = RegisterType("VuMtx", 64, SerialiseVuMtx);
    EdType_Enumeration = RegisterType("Enum", 4, SerialiseInt);
    EdType_String = RegisterType("String", -1, SerialiseString);
    EdType_Colour3 = RegisterType("Colour3", 12, SerialiseColour3);
    EdType_NuHSpecial = RegisterType("NuHSpecial", 12, SerialiseNuHSpecial);
    EdType_NuVec = RegisterType("NuVec", 12, SerialiseNuVec);
    EdType_NuMtx = RegisterType("NuMtx", 64, SerialiseNuMtx);
}

void *EdRegistry::CreateObject(EdClassInterface *object_interface, void *source, i32 index, i32 guid, i32 flags) {
    if (guid == 0 && create_object_guid != NULL) {
        guid = create_object_guid();
    }
    void *object = object_interface->CreateObject(source, index, flags);
    if (object != NULL) {
        object_interface->SetObjectGuid(object, guid);
        if (!(flags & 2)) {
            NotifyCreateObject(object, object_interface->object_class, source, index, guid, flags);
        }
    }
    return object;
}

void EdRegistry::DestroyObject(EdClassInterface *object_interface, void *object, i32 index, i32 flags) {
    theLevelEditor.SetDestroyingObjects(1);
    if (object != NULL) {
        if (!(flags & 2)) {
            NotifyDestroyObject(object, object_interface->object_class, index, flags);
        }
        object_interface->DestroyObject(object, flags);
    }
    theLevelEditor.SetDestroyingObjects(0);
}

inline EdDefunctListEntry::EdDefunctListEntry() {
}

/* Revives every defunct object, oldest first, and empties the list. */
void EdDefunctList::ReviveAll(i32 flags) {
    for (EdDefunctListEntry *entry = first; entry != NULL; entry = first) {
        entry->object_class->object_interface->ReviveObject(entry->object);
        if (!(flags & 2)) {
            theRegistry.NotifyReviveObject(entry->object, entry->object_class, flags);
        }
        Remove(entry);
        delete entry;
    }
}

void EdType::Serialise(EdStream &stream) {
    if (stream.BeginBlock("Type")) {
        stream.SerialiseString(&name);
        stream.Serialise(size);
        stream.EndBlock();
    }
}

void EdClass::SerialiseObject(EdStream &stream, void *object) {
    if (stream.BeginBlock("Object") == NULL) {
        return;
    }
    if (object != NULL) {
        u8 data[256];
        for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
            if (!EdStreamIncludesMember(stream, member, NULL)) {
                continue;
            }
            if (member->attributes & EDREF_ATTR_CLASS) {
                EdClass *member_class = theRegistry.GetClass(member->type_id);
                member_class->SerialiseObject(stream, member->GetMemberObject(object));
            } else {
                EdType *type = theRegistry.GetType(member->type_id);
                i32 type_size = member->size > 0 ? member->size : type->size;
                if (stream.mode == 2) {
                    member->GetMemberData(object, member->type_id, data, sizeof(data));
                }
                type->serialise(stream, data, type_size);
                if (stream.mode == 1) {
                    member->SetMemberData(object, member->type_id, data, sizeof(data), NULL);
                }
            }
        }
        if (object_interface != NULL) {
            object_interface->SerialiseObject(stream, object);
        }
    }
    stream.EndBlock();
}

/* Writes (or reads) the byte saying whether an object follows. */
i32 EdClass::SerialiseObjectHeader(EdStream &stream, void *object) {
    u8 present = 0;
    if (stream.mode == 2 && object != NULL) {
        present = 1;
    }
    stream.Serialise(present);
    return present;
}

/* Copies every plain member from source to destination, recursing into
 * embedded objects. */
void EdClass::CopyObject(void *destination, void *source) {
    for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
        if (member->attributes & 0x1800000) {
            continue;
        }
        if (member->attributes & EDREF_ATTR_CLASS) {
            EdClass *member_class = theRegistry.GetClass(member->type_id);
            void *source_member = member->GetMemberObject(source);
            void *destination_member = member->GetMemberObject(destination);
            member_class->CopyObject(destination_member, source_member);
        } else {
            u8 data[256];
            member->GetMemberData(source, member->type_id, data, sizeof(data));
            member->SetMemberData(destination, member->type_id, data, sizeof(data), NULL);
        }
    }
}

/* Appends a member and folds its attribute flags into the class's. */
void EdClass::AddType(EdRef *member) {
    members.InsertAfter(member, NULL);
    flags |= member->attributes & EDREF_ATTR_CLASS_MEMBER;
    if (member->attributes & EDREF_ATTR_CLASS) {
        flags |= theRegistry.GetClass(member->type_id)->flags & EDREF_ATTR_CLASS_MEMBER;
    }
}

/* Collects this class and every class-typed member class the stream keeps. */
i32 EdClass::GetStreamClasses(EdStream &stream, i32 *stream_classes, i32 &count, i32 capacity) {
    i32 result = 0;
    if (count < capacity) {
        stream_classes[count] = theRegistry.GetClassId(this);
        count++;
    }
    for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
        if (!(member->attributes & EDREF_ATTR_CLASS)) {
            continue;
        }
        if (!EdStreamIncludesMember(stream, member, NULL)) {
            continue;
        }
        theRegistry.GetClass(member->type_id)->GetStreamClasses(stream, stream_classes, count, capacity);
        result = 1;
    }
    return result;
}

/* Kept out of line: SerialiseObject calls it. */
EdRef *EdClass::FindTypeRef(char *member_name, i32 recursive) {
    for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
        if (member->attributes & EDREF_ATTR_CLASS) {
            if (recursive) {
                EdRef *reference = theRegistry.GetClass(member->type_id)->FindTypeRef(member_name, 1);
                if (reference != NULL) {
                    return reference;
                }
            } else if (NuStrICmp(member->name, member_name) == 0) {
                return member;
            }
        } else if (NuStrICmp(member->name, member_name) == 0) {
            return member;
        }
    }
    return NULL;
}

/* First member carrying one of the attribute bits, searching embedded
 * classes when recursive. */
EdRef *EdClass::FindTypeRef(i32 attributes, i32 recursive) {
    for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
        if (member->attributes & EDREF_ATTR_CLASS) {
            if (recursive) {
                EdRef *reference = theRegistry.GetClass(member->type_id)->FindTypeRef(attributes, 1);
                if (reference != NULL) {
                    return reference;
                }
            }
        } else if (member->attributes & attributes) {
            return member;
        }
    }
    return NULL;
}

/* Finds the first member carrying any of the attributes, descending into
 * class-typed members when recursive. */
i32 EdClass::FindMember(EdMember *result, void *object, i32 attributes, i32 recursive) {
    EdRef *member;
    for (member = members.First(); member != NULL; member = member->Next()) {
        if (member->attributes & EDREF_ATTR_CLASS) {
            if (recursive) {
                EdClass *member_class;
                void *member_object;
                i32 id = member->type_id;
                if (id >= 0 && id < theRegistry.class_count) {
                    member_class = &theRegistry.classes[id];
                } else {
                    member_class = NULL;
                }
                member_object = member->GetMemberObject(object);
                if (member_class->FindMember(result, member_object, attributes, 1)) {
                    return 1;
                }
            }
        } else if (member->attributes & attributes) {
            result->object = object;
            result->reference = member;
            return 1;
        }
    }
    return 0;
}

void EditorSettings::Serialise(EdStream &stream) {
    stream.Serialise(cursor_radius);
    stream.Serialise(snap_terrain);
}

SpecialObject::SpecialObject() {
    NuSpecialClear(&special);
}

nuhspecial_s *SpecialObject::GetNuHSpecial() {
    return &special;
}

inline EdRefSpecialObject::EdRefSpecialObject(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes,
                                              EdControl *member_control)
    : EdRef(type_name, member_name, offset, member_size, member_attributes, member_control, 0) {
}

void EdRefSpecialObject::GetMemberData(void *object, i32 requested_type, void *data, i32) const {
    SpecialObject *special_object = static_cast<SpecialObject *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_SPECIAL_OBJECT_OBJECT:
            *static_cast<nuhspecial_s *>(data) = special_object->special;
            break;
        case EDREF_SPECIAL_OBJECT_VISIBLE:
            *static_cast<i32 *>(data) = NuSpecialGetVisibilityFn(&special_object->special);
            break;
        case EDREF_SPECIAL_OBJECT_COLLISION:
            *static_cast<i32 *>(data) = NuSpecialGetCollision(&special_object->special);
            break;
    }
}

void EdRefSpecialObject::SetMemberData(void *object, i32 requested_type, void *data, i32, i16 *) const {
    SpecialObject *special_object = static_cast<SpecialObject *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_SPECIAL_OBJECT_OBJECT:
            special_object->special = *static_cast<nuhspecial_s *>(data);
            break;
        case EDREF_SPECIAL_OBJECT_VISIBLE:
            NuSpecialSetVisibility(&special_object->special, *static_cast<i32 *>(data));
            break;
        case EDREF_SPECIAL_OBJECT_COLLISION:
            NuSpecialSetCollision(&special_object->special, *static_cast<i32 *>(data));
            break;
    }
}

SceneObject::SceneObject() {
    scene_id = (i16)theSceneObjectHelper.GetObjectTypeId();
    editor_owned = 0;
}

void SceneObject::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(SceneObject));
}

/* Copies a scene object into a new editor-owned instance. */
Placeable *SceneObject::Clone(i32 attributes) const {
    SceneInstance *copy = static_cast<SceneInstance *>(theSceneObjectHelper.CreateObject(NULL, 0, 0));
    if (copy != NULL) {
        theSceneObjectHelper.object_class->CopyObject(copy, const_cast<SceneObject *>(this));
        char unique_name[128];
        theClassEditor.MakeUniqueName(copy->GetName(), unique_name, sizeof(unique_name));
        copy->SetName(unique_name);
        copy->attributes = attributes;
    }
    return copy;
}

SceneObject::~SceneObject() {
}

SceneInstance::SceneInstance() {
    scene_id = (i16)theSceneObjectHelper.GetObjectTypeId();
    editor_owned = 1;
    VuMtxSetIdentity(initial_transform);
    VuMtxSetIdentity(current_transform);
    visibility = 1;
}

void SceneObjectHelper::Flush() {
    for (i32 i = 0; i < 10; i++) {
        scenes[i] = NULL;
        scene_counts[i] = 0;
    }
    owned.Clear();
}

/* Builds a SceneObject for every special of each loaded scene, in linear
 * memory, the first time the scene is seen. */
void SceneObjectHelper::PreLoadInitialisation(MemoryBuffer *, MemoryBuffer *) {
    for (i32 level = 0; level < 10; level++) {
        NUGSCN *scene = theLevelEditor.GetScene(level);
        if (scene != NULL && scene_counts[level] == 0) {
            scene_counts[level] = NuGScnNumSpecials(scene);
            u32 bytes = scene_counts[level] * sizeof(SceneObject);
            SceneObject *objects = NULL;
            MEMORYMANAGER *manager = &theMemoryManager;
            if (bytes < *manager->end_anchor - *manager->start_anchor) {
                *manager->start_anchor = (*manager->start_anchor + 15) & ~15;
                objects = (SceneObject *)*manager->start_anchor;
                *manager->start_anchor += bytes;
                memset(objects, 0, bytes);
                manager->allocated_bytes += bytes;
                manager->size -= bytes;
                manager->last_end = *manager->start_anchor;
            }
            if (objects == NULL && MemoryManagerTraceFailures) {
                EdTrace();
            }
            scenes[level] = objects;
            for (i32 index = 0; index < scene_counts[level]; index++) {
                new (&scenes[level][index]) SceneObject;
            }
        }
    }
    scene_object_count = 0;
    for (i32 level = 0; level < 10; level++) {
        SceneObject *object = scenes[level];
        NUGSCN *scene = theLevelEditor.GetScene(level);
        if (scene != NULL) {
            i32 count = scene_counts[level];
            for (i32 index = 0; index < count; index++) {
                NuGScnGetSpecial(&object->special, scene, index);
                object->attributes = 0x12400000;
                object->led_file = (i16)level;
                char *name = NuSpecialGetName(&object->special);
                if (name != NULL) {
                    NuStrICmp(name, "reflectport");
                }
                scene_object_count++;
                object++;
            }
        }
    }
}

SplinePointBlock::SplinePointBlock() {
    capacity = 16;
    points = (VuVec *)theMemoryManager.AllocPool(capacity * sizeof(VuVec), 1);
}

SplinePointBlock::SplinePointBlock(i32 requested_capacity) {
    capacity = requested_capacity;
    points = (VuVec *)theMemoryManager.AllocPool(requested_capacity * sizeof(VuVec), 1);
}

/* The point count of the last block. */
i32 SplinePointList::GetNumPoints() {
    i32 point_count = 0;
    for (SplinePointBlock *block = First(); block != NULL; block = block->Next()) {
        point_count = block->point_count;
    }
    return point_count;
}

/* Copies a point of the first block that holds more than index points. */
i32 SplinePointList::GetPoint(i32 index, VuVec &point) {
    for (SplinePointBlock *block = First(); block != NULL; block = block->Next()) {
        if (index < block->point_count) {
            point = block->points[index];
            return 1;
        }
    }
    return 0;
}

/* Appends to the first block with room, or to a new block. */
void SplinePointList::AddPoint(VuVec &point) {
    SplinePointBlock *block;
    VuVec *slot;
    block = First();
    while (block != NULL) {
        if (block->point_count < block->capacity) {
            slot = &block->points[block->point_count++];
            slot->x = point.x;
            slot->y = point.y;
            slot->z = point.z;
            slot->w = point.w;
            return;
        }
        block = block->Next();
    }
    block = new SplinePointBlock;
    if (block != NULL) {
        slot = &block->points[block->point_count++];
        slot->x = point.x;
        slot->y = point.y;
        slot->z = point.z;
        slot->w = point.w;
        InsertAfter(block, NULL);
    }
}

/* Frees the default-sized blocks and empties the others. */
void SplinePointList::Clear() {
    SplinePointBlock *next;
    for (SplinePointBlock *block = First(); block != NULL; block = next) {
        next = block->Next();
        if (block->capacity == 16) {
            Remove(block);
            delete block;
        } else {
            block->point_count = 0;
        }
    }
}

void SplinePointList::Draw() {
    for (SplinePointBlock *block = First(); block != NULL; block = block->Next()) {
        block->Draw();
    }
}

/* Copies the position of the index-th knot. */
i32 SplineKnotList::GetPoint(i32 index, VuVec &point) {
    SplineKnot *knot = first;
    while (index != 0) {
        if (knot == NULL) {
            return 0;
        }
        index--;
        knot = knot->Next();
    }
    if (knot != NULL) {
        point = knot->position;
        return 1;
    }
    return 0;
}

void SplineObject::ReverseKnots() {
    SplineKnotList reversed = knots;
    knots.Clear();
    SplineKnot *knot;
    while ((knot = reversed.Last()) != NULL) {
        reversed.Remove(knot);
        knot->previous = knots.last;
        if (knots.last != NULL) {
            knots.last->next = knot;
        }
        knots.last = knot;
        if (knots.First() == NULL) {
            knots.first = knot;
        }
        knots.count++;
    }
}

/* One point per knot (and the first again for a closed spline). */
void SplineObject::GenLinearPoints() {
    points.Clear();
    VuVec point;
    SplineKnot *knot;
    for (knot = knots.First(); knot != NULL; knot = knot->Next()) {
        point = knot->position;
        DropPoint(point);
        point.y += height;
        points.AddPoint(point);
    }
    if (closed != 0 && knots.First() != NULL) {
        knot = knots.First();
        point = knot->position;
        DropPoint(point);
        point.y += height;
        points.AddPoint(point);
    }
}

/* Points every step along the Bezier segments between the knots. */
void SplineObject::GenBezierPoints() {
    i32 closing = 0;
    points.Clear();
    f32 distance = 0.0f;
    SplineKnot *start = knots.First();
    if (start == NULL) {
        return;
    }
    SplineKnot *end = start->Next();
    while (start != NULL && end != NULL) {
        f32 length = BezierLineLength(start->position, start->out_tangent, end->position, end->in_tangent);
        for (; distance < length; distance += step) {
            VuVec point;
            BezierLinePos(point, start->position, start->out_tangent, end->position, end->in_tangent, distance);
            DropPoint(point);
            point.y += height;
            points.AddPoint(point);
        }
        distance -= length;
        start = end;
        end = end->Next();
        if (closing) {
            return;
        }
        if (end == NULL && closed != 0) {
            end = knots.First();
            closing = 1;
        }
    }
}

void SplineObject::Draw(i32 selected, i32 straight, i32 show_points, f32) {
    i32 colour = selected ? 0x80008080 : 0x80808080;
    EdDrawBegin(0);
    SplineKnot *knot = knots.First();
    if (knot != NULL) {
        SplineKnot *next = knot->Next();
        while (knot != NULL && next != NULL) {
            if (straight != 0 || step < SplineMinStep) {
                EdDrawLineSegment(&knot->position.xyz, &next->position.xyz, colour);
            } else {
                DrawBezierLine(knot->position, knot->out_tangent, next->position, next->in_tangent, edLevel3dMtl, colour);
            }
            knot = next;
            next = next->Next();
        }
    }
    if (show_points != 0 && step > SplineMinStep) {
        points.Draw();
    }
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
}

void EdRefSpline::GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const {
    SplineObject *spline = static_cast<SplineObject *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_SPLINE_STEP:
            *static_cast<f32 *>(data) = spline->step;
            break;
        case EDREF_SPLINE_HEIGHT:
            *static_cast<f32 *>(data) = spline->height;
            break;
        case EDREF_SPLINE_DROP:
            *static_cast<i32 *>(data) = spline->drop != 0;
            break;
        case EDREF_SPLINE_CLOSED:
            *static_cast<i32 *>(data) = spline->closed;
            break;
        default:
            EdRef::GetMemberData(object, requested_type, data, data_size);
            break;
    }
}

/* Each change drops the generated points when they regenerate
 * automatically; other members are read back. */
void EdRefSpline::SetMemberData(void *object, i32 requested_type, void *data, i32 data_size, i16 *) const {
    SplineObject *spline = static_cast<SplineObject *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_SPLINE_STEP:
            spline->step = *static_cast<f32 *>(data);
            if (theSplineHelper.auto_generate_points) {
                spline->points.Clear();
            }
            break;
        case EDREF_SPLINE_HEIGHT:
            spline->height = *static_cast<f32 *>(data);
            if (theSplineHelper.auto_generate_points) {
                spline->points.Clear();
            }
            break;
        case EDREF_SPLINE_DROP:
            spline->drop = *static_cast<i32 *>(data) != 0;
            if (theSplineHelper.auto_generate_points) {
                spline->points.Clear();
            }
            break;
        case EDREF_SPLINE_CLOSED:
            spline->closed = *static_cast<i32 *>(data);
            if (theSplineHelper.auto_generate_points) {
                spline->points.Clear();
            }
            break;
        default:
            EdRef::GetMemberData(object, requested_type, data, data_size);
            break;
    }
}

void EdRefKnot::GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const {
    SplineKnot *knot = static_cast<SplineKnot *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_KNOT_SPLINE:
            NuStrNCpy(static_cast<char *>(data), knot->spline->GetName(), data_size);
            break;
        case EDREF_KNOT_RADIUS:
            *static_cast<f32 *>(data) = KnotHelperRadius * EdManipulator::Scale;
            break;
        case EDREF_KNOT_POS:
            *static_cast<VuVec *>(data) = knot->position;
            break;
        case EDREF_KNOT_IN:
            *static_cast<VuVec *>(data) = knot->in_tangent;
            break;
        case EDREF_KNOT_OUT:
            *static_cast<VuVec *>(data) = knot->out_tangent;
            break;
        default:
            EdRef::GetMemberData(object, requested_type, data, data_size);
            break;
    }
}

/* Writes the knot count and knots; reading recreates the knots. */
void SplineHelper::SerialiseObject(EdStream &stream, void *object) {
    SplineObject *spline = static_cast<SplineObject *>(object);
    i32 knot_count;
    if (stream.mode == 2) {
        knot_count = spline->knots.count;
        stream.Serialise(knot_count);
        for (SplineKnot *knot = spline->knots.First(); knot != NULL; knot = knot->Next()) {
            theKnotHelper.object_class->SerialiseObject(stream, knot);
        }
    }
    if (stream.mode == 1) {
        stream.Serialise(knot_count);
        for (i32 index = 0; index < knot_count; index++) {
            SplineKnot *knot = new SplineKnot;
            theKnotHelper.object_class->SerialiseObject(stream, knot);
            if (knot != NULL) {
                knot->spline = spline;
                knot->next = NULL;
                knot->previous = spline->knots.last;
                if (spline->knots.last != NULL) {
                    spline->knots.last->next = knot;
                }
                spline->knots.last = knot;
                if (spline->knots.First() == NULL) {
                    spline->knots.first = knot;
                }
                spline->knots.count++;
            }
        }
    }
}

i32 SplineHelper::GetNumObjects() {
    return objects.Count();
}

void *SplineHelper::GetNextObject(void *object) {
    if (object == NULL) {
        return objects.First();
    }
    return static_cast<SplineObject *>(object)->next;
}

void *SplineHelper::CreateObject(void *, i32, i32) {
    void *memory = theMemoryManager.AllocPool(sizeof(SplineObject), 1);
    if (memory != NULL) {
        SplineObject *spline = ::new (memory) SplineObject;
        objects.InsertAfter(spline, NULL);
        return spline;
    }
    return NULL;
}

/* Only a spline whose knots are all gone is destroyed. */
void SplineHelper::DestroyObject(void *object, i32) {
    theLevelEditor.SetDestroyingObjects(1);
    SplineObject *spline = static_cast<SplineObject *>(object);
    for (SplineObject *other = objects.First(); other != NULL; other = other->Next()) {
        if (other == spline && spline->knots.Count() == 0) {
            objects.Remove(spline);
            delete spline;
            return;
        }
    }
}

void SplineHelper::Render(void *object, i32 selected) {
    static_cast<SplineObject *>(object)->Draw(selected, selected == 0, selected, 0.0f);
}

SplineObject *SplineHelper::Find(char *name) {
    for (SplineObject *spline = objects.First(); spline != NULL; spline = spline->Next()) {
        if (NuStrICmp(name, spline->name) == 0) {
            return spline;
        }
    }
    return NULL;
}

/* Collects up to capacity splines whose name contains the given text. */
i32 SplineHelper::Find(char *name, SplineObject **objects, i32 capacity) {
    i32 count = 0;
    for (SplineObject *spline = this->objects.First(); spline != NULL && count < capacity; spline = spline->Next()) {
        if (NuStrIStr(spline->name, name) != NULL) {
            objects[count++] = spline;
        }
    }
    return count;
}

i32 KnotHelper::GetNumObjects() {
    i32 count = 0;
    for (SplineObject *spline = theSplineHelper.objects.First(); spline != NULL; spline = spline->Next()) {
        count += spline->knots.Count();
    }
    return count;
}

/* Walks the knots of every spline in order. */
void *KnotHelper::GetNextObject(void *current) {
    SplineKnot *next = NULL;
    if (current == NULL) {
        for (SplineObject *spline = theSplineHelper.objects.First(); spline != NULL; spline = spline->Next()) {
            if (spline->knots.Count() != 0) {
                return spline->knots.First();
            }
        }
    } else {
        next = static_cast<SplineKnot *>(current)->next;
        if (next == NULL) {
            for (SplineObject *spline = static_cast<SplineKnot *>(current)->spline->next; spline != NULL; spline = spline->Next()) {
                if (spline->knots.Count() != 0) {
                    return spline->knots.First();
                }
            }
            return NULL;
        }
    }
    return next;
}

/* Unlinks and frees a knot; a spline left without knots is destroyed too. */
void KnotHelper::DestroyObject(void *object, i32) {
    SplineKnot *knot = static_cast<SplineKnot *>(object);
    theLevelEditor.SetDestroyingObjects(1);
    SplineObject *spline = knot->spline;
    spline->knots.Remove(knot);
    delete knot;
    if (spline->knots.Count() == 0) {
        theSplineHelper.objects.Remove(spline);
        delete spline;
    }
}

/* Nearest of the knot's three handles to the ray, less the handle radius. */
f32 KnotHelper::DistanceToObject(VuVec &start, VuVec &end, void *object, EdRef **reference) {
    SplineKnot *knot = static_cast<SplineKnot *>(object);
    f32 distance = LineToPointDistance(start, end, knot->position, NULL);
    EdRef *nearest = position_ref;
    f32 handle = LineToPointDistance(start, end, knot->in_tangent, NULL);
    if (handle < distance) {
        distance = handle;
        nearest = in_tangent_ref;
    }
    handle = LineToPointDistance(start, end, knot->out_tangent, NULL);
    if (handle < distance) {
        distance = handle;
        nearest = out_tangent_ref;
    }
    distance -= KnotHelperRadius * EdManipulator::Scale;
    distance = distance < 0.0f ? 0.0f : distance;
    if (reference != NULL) {
        *reference = nearest;
    }
    return distance;
}

/* A string longer than the caller's buffer is read through a scratch buffer,
 * truncated and reported. */
i32 EdInputStream::SerialiseString(char *text, i32 count) {
    i32 length;
    char buffer[256];
    Serialise(length);
    if (length > count) {
        SerialiseBuffer(buffer, 1, sizeof(buffer));
        NuStrNCpy(text, buffer, count);
        text[count - 1] = 0;
        EdMessage(buffer, text);
        return count;
    }
    return SerialiseBuffer(text, 1, length);
}

i32 EdInputStream::SerialiseString(char **text) {
    i32 length;
    Serialise(length);
    char *allocation = (char *)memory_buffer->Allocate(length);
    *text = allocation;
    return SerialiseBuffer(allocation, 1, length);
}

i32 EdOutputStream::SerialiseString(char *text, i32) {
    i32 length;
    i32 written;
    if (text == NULL) {
        text = (char *)"(NULL)";
    }
    length = NuStrLen(text) + 1;
    written = Serialise(length);
    return written + SerialiseBuffer(text, 1, length);
}

/* A version mismatch is reported with the two numbers only. */
void EdFileInputStream::Open(NUFILE handle, i32 stream_version) {
    file = handle;
    version = 0;
    if (BeginBlock("StreamInfo")) {
        Serialise(version);
        EndBlock();
    }
    if (version != stream_version) {
        EdMessage((char const *)version, stream_version);
    }
}

/* Reports through EdMessage with the block names alone; the format strings
 * are compiled out. */
char const *EdFileInputStream::BeginBlock(char const *name) {
    i32 position = (i32)NuFilePos(file);
    char *block_name;
    if (blocks.Count() > 0) {
        EdStack<Block, 8> *stack = &blocks;
        if (stack->count < 1) {
            EdTrace();
        }
        Block &parent = stack->Top();
        if (position >= parent.position + parent.size) {
            EdMessage(block_names + parent.name_offset);
            return NULL;
        }
    }
    if (!pending) {
        pending_block.position = position;
        pending_block.name_offset = name_length;
        pending = 1;
        Serialise(pending_block.size);
        block_name = block_names + name_length;
        SerialiseString(block_name, sizeof(block_names) - name_length);
        name_length += NuStrLen(block_name) + 1;
    } else {
        block_name = block_names + pending_block.name_offset;
    }
    if (name != NULL && NuStrICmp(name, block_name)) {
        EdMessage(name, block_name);
        return NULL;
    }
    Block block = pending_block;
    blocks.Push(block);
    pending = 0;
    return block_name;
}

void EdFileInputStream::EndBlock() {
    Block block = blocks.Pop();
    i32 end = block.position + block.size;
    if ((i32)NuFilePos(file) != end) {
        NuFileSeek(file, end, 0);
    }
    name_length = block.name_offset;
}

void LevelEditor::SetPadText(i32 buttons, char *text) {
    i32 i;
    for (i = 0; i < 32; i++) {
        if (buttons & (1 << i)) {
            button_text[i] = text;
        }
    }
}

/* Several scenes load between these two calls: the class editor's load
 * initialisation runs once around the whole batch. */
void LevelEditor::BeginMultiLoad(variptr_u *buffer, variptr_u *buffer_end) {
    MemoryBuffer source;
    MemoryBuffer scratch;
    source.Set(buffer, buffer_end);
    if (editor_buffer_from_front == 0) {
        editor_buffer_end = *buffer_end;
        editor_buffer_begin.addr = buffer_end->addr - 0x20000;
    }
    editor_buffer_cursor = editor_buffer_begin;
    scratch.Set(&editor_buffer_cursor, &editor_buffer_end);
    SetMultiLoadActive(true);
    theClassEditor.PreLoadInitialisation(&source, &scratch);
}

void LevelEditor::EndMultiLoad(variptr_u *buffer, variptr_u *buffer_end) {
    MemoryBuffer source;
    MemoryBuffer scratch;
    source.Set(buffer, buffer_end);
    if (editor_buffer_from_front == 0) {
        editor_buffer_end = *buffer_end;
        editor_buffer_begin.addr = buffer_end->addr - 0x20000;
    }
    editor_buffer_cursor = editor_buffer_begin;
    scratch.Set(&editor_buffer_cursor, &editor_buffer_end);
    theClassEditor.PostLoadInitialisation(&source, &scratch);
    SetMultiLoadActive(false);
    current_led_file = -1;
}

/* The per-scene state load is not supported here. */
i32 LoadState(i32, variptr_u *, variptr_u *, variptr_u *, variptr_u *, variptr_u *, variptr_u *) {
    return 0;
}

void LevelEditor::SetSaveFilename(char *name) {
    if (name != NULL) {
        NuStrCpy(save_filename, name);
        NuStrCpy(editor_filename, save_filename);
        char *extension = NuStrRChr(editor_filename, '.');
        if (extension != NULL) {
            *extension = 0;
        }
        NuStrCat(editor_filename, EdLevelFileExtension);
    } else {
        save_filename[0] = 0;
        editor_filename[0] = 0;
    }
}

void LevelEditor::Reset() {
    reset_pending = 0;
}

/* Registers a loaded scene by name (reusing its slot when the name is
 * known) and returns its index; 0 once all ten slots are taken. */
i32 LevelEditor::AddScene(char *name, NUGSCN *scene, i32 active) {
    i32 result = 0;
    for (i32 index = 0; index < reset_pending; index++) {
        if (NuStrICmp(scenes[index].name, name) == 0) {
            scenes[index].scene = scene;
            scenes[index].active = active;
            return index;
        }
    }
    if (reset_pending < 10) {
        result = reset_pending++;
        NuStrNCpy(scenes[result].name, name, sizeof(scenes[result].name));
        scenes[result].scene = scene;
        scenes[result].active = active;
    }
    return result;
}

i32 LevelEditor::FindSceneId(char *name) {
    for (i32 i = 0; i < 10; i++) {
        if (NuStrICmp(scenes[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

NUGSCN *LevelEditor::FindScene(char *name) {
    for (i32 i = 0; i < reset_pending; i++) {
        if (NuStrICmp(name, scenes[i].name) == 0) {
            return scenes[i].scene;
        }
    }
    return NULL;
}

NUGSCN *LevelEditor::GetScene(i32 index) {
    if ((u32)index <= 9) {
        return scenes[index].scene;
    }
    return NULL;
}

LevelEditorScene *LevelEditor::GetEdScene(i32 index) {
    if (index >= 0 && index < 10) {
        return &scenes[index];
    }
    return NULL;
}

i32 LevelEditor::IsSceneActive(NUGSCN *scene) {
    for (i32 i = 0; i < reset_pending; i++) {
        if (scene == scenes[i].scene) {
            return scenes[i].active;
        }
    }
    return 0;
}

/* Scene -1 (no scene) is always editable; an inactive scene is too. */
i32 LevelEditor::IsEditable(i32 index) {
    if (index == -1) {
        return 1;
    }
    if ((u32)index <= 9 && (scenes[index].editable || !scenes[index].active)) {
        return 1;
    }
    return 0;
}

/* Menu close callback for the level editor's menus: tears the menu down,
 * re-enables the camera and falls back to the pinned menu. */
void cbEdLevelDestroy(eduimenu_s *menu, eduimenu_s *) {
    if (menu->flags & EDUI_MENU_PINNED) {
        return;
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
    eduiSetCameraEnabled(1);
    if (menu == edLevelActiveMenu) {
        edLevelActiveMenu = NULL;
    }
    if (menu == edLevelPinnedMenu) {
        edLevelPinnedMenu = NULL;
    } else if (edLevelPinnedMenu != NULL && edLevelActiveMenu == NULL) {
        edLevelActiveMenu = edLevelPinnedMenu;
    }
}

/* Item callback that closes the menu it belongs to. */
void cbEdLevelDestroyOnSelect(eduimenu_s *menu, eduiitem_s *, u32) {
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
    if (menu == edLevelActiveMenu) {
        edLevelActiveMenu = NULL;
    }
    if (menu == edLevelPinnedMenu) {
        edLevelPinnedMenu = NULL;
    }
}

void cbEdLevelSetSliderFloat(eduimenu_s *, eduiitem_s *item, u32) {
    *static_cast<f32 *>(item->data_ptr) = reinterpret_cast<edui_slider_s *>(item)->value;
}

void cbEdLevelSetSliderInt(eduimenu_s *, eduiitem_s *item, u32) {
    *static_cast<i32 *>(item->data_ptr) = static_cast<i32>(reinterpret_cast<edui_slider_s *>(item)->value);
}

void cbEdLevelSetText(eduimenu_s *, eduiitem_s *item, u32) {
    strcpy(static_cast<char *>(item->data_ptr), reinterpret_cast<edui_textpicker_s *>(item)->value);
}

void cbEdLevelToggleInt(eduimenu_s *, eduiitem_s *item, u32) {
    i32 *value = static_cast<i32 *>(item->data_ptr);
    *value ^= 1;
    item->highlighted = *value;
}

void cbEdLevelEditorSelect(eduimenu_s *, eduiitem_s *item, u32) {
    theLevelEditor.SetActiveEditor(static_cast<BaseEditor *>(item->data_ptr));
    edLevelDestroyActiveMenu = 1;
}

extern "C" void edLevelCloseActiveMenu(void) {
    eduiSetCameraEnabled(1);
    if (theLevelEditor.IsMenuActive()) {
        if (edLevelActiveMenu->parent != NULL) {
            edLevelActiveMenu->parent->child = NULL;
        }
        if (edLevelActiveMenu->child != NULL) {
            edLevelActiveMenu->child->parent = NULL;
        }
    }
    edLevelDestroyActiveMenu = 1;
}

void LevelEditor::SetNextMenu(eduimenu_s *menu) {
    edLevelNextMenu = menu;
}

/* Copies the text into the editor's text pool and returns the copy. */
char *LevelEditor::StoreText(char *text) {
    i32 length = NuStrLen(text) + 1;
    char *copy = &text_buffer[text_length];
    NuStrCpy(copy, text);
    text_length += length;
    return copy;
}

void LevelEditor::AddInfoText(char *text) {
    for (i32 i = 0; i < 32; i++) {
        if (info_text[i] == NULL) {
            i32 size = NuStrLen(text) + 1;
            char *line = text_buffer + text_length;
            NuStrCpy(line, text);
            text_length += size;
            info_text[i] = line;
            return;
        }
    }
}

/* Draws the non-NULL lines in a box; a x of -1 right-aligns it and a y
 * of -1 puts it at the top. */
void LevelEditor::DrawInfoText(char **lines, i32 count, i32 x, i32 y, i32 available_width, i32, i32 text_colour, i32 background) {
    i32 height = 0;
    i32 width = 0;
    i32 line_height;
    i32 text_offset;
    i32 i;

    NuQFntPushPrintMode(NUQFNT_MODE_2D);
    NuQFntPushCoordinateSystem(NUQFNT_CS_SIXTEENTHS);
    NuQFntSet(system_qfont);
    line_height = static_cast<i32>(NuQFntHeight(system_qfont) * 0.15625);
    text_offset = static_cast<i32>(NuQFntHeight(system_qfont) * 0.125 + NuQFntBaseline(system_qfont));
    for (i = 0; i < count; i++) {
        if (lines[i] != NULL) {
            i32 line_width = static_cast<i32>(NuQFntPrintLenU(system_qfont, lines[i])) >> 4;
            if (line_width > width) {
                width = line_width;
            }
            height += line_height;
        }
    }
    NuQFntPopCoordinateSystem();
    NuQFntPopPrintMode();
    if (height > 0) {
        if (x <= -1) {
            x = available_width - width - 5;
        }
        if (y <= -1) {
            y = 5;
        }
        NuRndrRect2di(x << 4, y << 3, width << 4, height << 3, background, edLevel2dMtl);
        NuQFntPushPrintMode(NUQFNT_MODE_2D);
        NuQFntPushCoordinateSystem(NUQFNT_CS_SIXTEENTHS);
        NuQFntSet(system_qfont);
        NuQFntSetColour(system_qfont, text_colour);
        for (i = 0; i < count; i++) {
            if (lines[i] != NULL) {
                NuQFntPrintEx(system_qfont, x << 4, text_offset + y * 8, 0x10, lines[i]);
                y += line_height;
            }
        }
        NuQFntPopCoordinateSystem();
        NuQFntPopPrintMode();
    }
}

/* Editor overlay: the current LED scene name, the camera target cross, the
 * active editor, the info box at the cursor, the menus and the cursor. */
void LevelEditor::Display(ThingRenderData *) {
    f32 cursor_x = 0.1f;
    f32 cursor_y = 0.9f;

    if (editors_entered) {
        if (theLevelEditor.GetCurrentLedFile() != 0xff) {
            LevelEditorScene *scene;
            i32 id = theLevelEditor.GetCurrentLedFile();
            if (id >= 0 && id < 10) {
                scene = &theLevelEditor.scenes[id];
            } else {
                scene = NULL;
            }
            if (scene != NULL) {
                char *name = scene->name;
                DrawInfoText(&name, 1, static_cast<i32>(640.0f * cursor_x), static_cast<i32>(448.0f * cursor_y), info_width, info_height,
                             info_colour, info_background);
            }
        }
        if (edmainGetCursorEnabled()) {
            eduiFlushInteracts();
        }
        if (GetCameraEnabled()) {
            NUCAMERA *camera = edmainGetCamera();
            f32 distance = edcamGetDist();
            if (global_camera.far_clip < distance + distance) {
                camera->far_clip = distance + distance;
            }
            edcamSet();
            EdDrawBegin(0);
            EdDrawLineCross(reinterpret_cast<NUVEC *>(camera_position), 1.0f, 0xff000000);
            if (NewPrim != EDDRAW_PRIM_NONE) {
                if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
                    NuPrim3DEnd();
                }
                NewPrim = EDDRAW_PRIM_NONE;
            }
        }
        if (active_editor != NULL) {
            active_editor->Render();
        }
        NuRndrLine3dDbgFlush();
        eduiGetCursorCoords(&cursor_x, &cursor_y);
        DrawInfoText(info_text, 32, static_cast<i32>((1.0f + cursor_x) * 640.0), static_cast<i32>((cursor_y + 1.0f) * 448.0), info_width,
                     info_height, info_colour, info_background);
        if (theLevelEditor.IsMenuActive()) {
            NuFntSet(EdLevelFnt);
            NuFntScale(EdLevelFntScale, EdLevelFntScale);
            eduiMenuRender(edLevelActiveMenu);
        }
        if (edLevelPinnedMenu != NULL) {
            NuFntSet(EdLevelFnt);
            NuFntScale(EdLevelFntScale, EdLevelFntScale);
            eduiMenuRender(edLevelPinnedMenu);
        }
        eduiSetCursorColour(cursor_colour);
        if (edmainGetCursorEnabled()) {
            eduiRenderCursor();
        }
    }
}

EdManipulator::EdManipulator() {
}

/* Handle positions: 0 origin, 1-3 axis tips, 4-6 plane boxes, 7 centre. */
void EdManipulator::GetAxisLocators(VuVec &origin, VuVec *points, VuMtx *matrix) {
    f32 length = ManipulatorAxisLength * Scale;
    points[0] = points[7] = points[1] = points[2] = points[3] = VuVec(0.0f, 0.0f, 0.0f, 1.0f);
    points[1].x += length;
    points[2].y += length;
    points[3].z += length;
    points[4] = (points[1] + points[2]) * 0.5f;
    points[5] = (points[1] + points[3]) * 0.5f;
    points[6] = (points[2] + points[3]) * 0.5f;
    if (matrix != NULL) {
        for (i32 index = 0; index < 8; index++) {
            VuMtxRotateVec(points[index], points[index], *matrix);
        }
    }
    for (i32 index = 0; index < 8; index++) {
        points[index] += origin;
    }
}

/* The rotate gizmo: one circle per axis and the swept sector of a drag. */
void EdManipulator::DrawRotator(VuVec &origin) {
    f32 radius = ManipulatorAxisLength * Scale;
    EdDrawBegin(1);
    EdDrawLineCircleX(&origin, radius, attribute_selected ? AxisColour[1] : 0xff808080, 32);
    EdDrawLineCircleY(&origin, radius, attribute_selected ? AxisColour[2] : 0xff808080, 32);
    EdDrawLineCircleZ(&origin, radius, attribute_selected ? AxisColour[3] : 0xff808080, 32);
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
    if (start_angle != last_angle && selected_axis != 0) {
        EdDrawBegin(1);
        EdDrawPolySector(&origin.xyz, radius, selected_axis - 1, start_angle, last_angle, 0x80808080, 32);
        if (NewPrim != EDDRAW_PRIM_NONE) {
            if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
                NuPrim3DEnd();
            }
            NewPrim = EDDRAW_PRIM_NONE;
        }
    }
}

EdManMove::EdManMove() {
    selected_attribute = 8;
}

EdManRotate::EdManRotate() {
    selected_attribute = 0x10;
}

EdManScale::EdManScale() {
    selected_attribute = 0x20;
}

EdString::~EdString() {
    if (data != NULL) {
        theMemoryManager.FreePool(data, data[0]);
    }
}

void EdString::Set(const char *value) {
    if (value != NULL) {
        i32 size = NuStrLen(value) + 2;
        if (data != NULL && size > data[0]) {
            theMemoryManager.FreePool(data, data[0]);
            data = NULL;
        }
        if (data == NULL) {
            data = static_cast<char *>(theMemoryManager.AllocPool(size, 1));
            data[0] = static_cast<char>(RoundedCapacity(size));
        }
        NuStrNCpy(data + 1, value, 250);
    } else if (data != NULL) {
        theMemoryManager.FreePool(data, data[0]);
        data = NULL;
    }
}

const VuVec *Placeable::GetInitialPosition() const {
    const VuMtx *matrix = GetInitialTransform();
    return matrix ? reinterpret_cast<const VuVec *>(&matrix->matrix.m30) : NULL;
}

/* Only a scratch copy is translated; the object is left unchanged. */
void Placeable::SetInitialPosition(const VuVec *position) {
    NUMTX matrix;
    const VuMtx *initial = GetInitialTransform();
    if (initial) {
        matrix = initial->matrix;
        NuMtxTranslate(&matrix, const_cast<NUVEC *>(&position->xyz));
    } else {
        NuMtxSetTranslation(&matrix, const_cast<NUVEC *>(&position->xyz));
    }
}

const VuVec *Placeable::GetCurrentPosition() const {
    const VuMtx *matrix = GetCurrentTransform();
    return matrix ? reinterpret_cast<const VuVec *>(&matrix->matrix.m30) : NULL;
}

void Placeable::SetCurrentPosition(const VuVec *position) {
    NUMTX matrix;
    const VuMtx *current = GetCurrentTransform();
    if (current) {
        matrix = current->matrix;
        NuMtxTranslate(&matrix, const_cast<NUVEC *>(&position->xyz));
    } else {
        NuMtxSetTranslation(&matrix, const_cast<NUVEC *>(&position->xyz));
    }
}

Placeable *PlaceableInterface::Find(char *name) {
    for (Placeable *object = static_cast<Placeable *>(GetNextObject(NULL)); object != NULL;
         object = static_cast<Placeable *>(GetNextObject(object))) {
        if (NuStrICmp(name, (char *)object->GetName()) == 0) {
            return object;
        }
    }
    return NULL;
}

/* Collects up to capacity objects whose name contains the given text. */
i32 PlaceableInterface::Find(char *name, Placeable **objects, i32 capacity) {
    Placeable *object = static_cast<Placeable *>(GetNextObject(NULL));
    i32 count = 0;
    while (object != NULL && count < capacity) {
        if (NuStrIStr((char *)object->GetName(), name) != NULL) {
            objects[count++] = object;
        }
        object = static_cast<Placeable *>(GetNextObject(object));
    }
    return count;
}

i32 PlaceableInterface::DebugOutputObjects() {
    void *object = GetNextObject(NULL);
    i32 count = 0;
    while (object != NULL) {
        count++;
        object = GetNextObject(object);
    }
    return count;
}

PlaceableHelper::PlaceableHelper() {
    object_type_count = 0;
}

void PlaceableHelper::RegisterObjectType(char *name, PlaceableInterface *object_interface) {
    ObjectType *type = &object_types[object_type_count++];
    type->name = name;
    type->object_interface = object_interface;
    object_interface->scene_id = object_type_count;
}

Placeable *PlaceableHelper::FindObject(char *name) {
    for (i32 index = 0; index < object_type_count; index++) {
        PlaceableInterface *object_interface = object_types[index].object_interface;
        for (Placeable *object = static_cast<Placeable *>(object_interface->GetNextObject(NULL)); object != NULL;
             object = static_cast<Placeable *>(object_interface->GetNextObject(object))) {
            if (NuStrICmp((char *)object->GetName(), name) == 0) {
                return object;
            }
        }
    }
    return NULL;
}

void *PlaceableHelper::GetNextObject(void *object) {
    void *next = NULL;
    if (object == NULL) {
        iteration_object_type = 0;
    }
    if (iteration_object_type < object_type_count) {
        while (next == NULL && iteration_object_type < object_type_count) {
            next = object_types[iteration_object_type].object_interface->GetNextObject(object);
            if (next == NULL) {
                iteration_object_type++;
                object = NULL;
            }
        }
    }
    return next;
}

void *PlaceableHelper::GetNextObject(void *object, i32 (*filter)(void *)) {
    for (object = GetNextObject(object); object != NULL; object = GetNextObject(object)) {
        if (filter(object) != 0) {
            break;
        }
    }
    return object;
}

Placeable *PlaceableHelper::Find(char *name) {
    for (i32 index = 0; index < object_type_count; index++) {
        Placeable *object = object_types[index].object_interface->Find(name);
        if (object != NULL) {
            return object;
        }
    }
    return NULL;
}

i32 PlaceableHelper::Find(char *name, Placeable **objects, i32 capacity) {
    i32 count = 0;
    for (i32 index = 0; index < object_type_count; index++) {
        PlaceableInterface *object_interface = object_types[index].object_interface;
        count += object_interface->Find(name, objects + count, capacity - count);
    }
    return count;
}

/* True for an object of one of the registered placeable classes. */
i32 PlaceableHelper::IsEditorObject(ClassObject &object) {
    if (object.object != NULL) {
        for (i32 index = 0; index < object_type_count; index++) {
            if (object_types[index].object_interface->object_class == object.ed_class) {
                return 1;
            }
        }
    }
    return 0;
}

/* Snapping onto the terrain along snap_ray: only the ray normalisation
 * remains; the terrain test and the point update are compiled out. */
void ClassEditor::SnapPoint(VuVec &point) {
    if (snap_mode == 1 || snap_mode == 2) {
        VuVec ray = snap_ray;
        NuVecNorm(&ray.xyz, &ray.xyz);
        EdTerrRay(point, ray);
    }
}

/* Number keys 1-0 toggle the first ten classes' visibility (with the modifier
 * held, show only that class); the invert key inverts or resets the filter. */
void ClassEditor::UpdateClassFilter(EdInputContext &input) {
    i32 count = theRegistry.class_count < 10 ? theRegistry.class_count : 10;
    for (i32 index = 0; index < count; index++) {
        if (input.GetPress(index + 26) != 0.0f) {
            if (input.GetHold(22) != 0.0f) {
                class_filter = 1 << index;
            } else {
                class_filter ^= 1 << index;
            }
        }
    }
    if (input.GetPress(36) != 0.0f) {
        if (input.GetHold(22) != 0.0f) {
            class_filter = -1;
        } else {
            class_filter = ~class_filter;
        }
    }
}

void PlaceableNameControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(PlaceableNameControl));
}

void EdFileOutputStream::Open(NUFILE handle, i32 stream_version) {
    file = handle;
    version = stream_version;
    if (BeginBlock("StreamInfo")) {
        Serialise(version);
        EndBlock();
    }
}

/* The overflow paths of BeginBlock/EndBlock keep an argument-less EdTrace
 * call; with EdTrace's empty body in this unit the compiler drops it. */
char const *EdFileOutputStream::BeginBlock(char const *name) {
    i32 position = (i32)NuFilePos(file);
    block_positions.Push(position);
    Serialise(position);
    SerialiseString((char *)name, 0);
    return name;
}

void EdFileOutputStream::EndBlock() {
    i32 position;
    i32 end;
    i32 size;
    position = block_positions.Pop();
    end = (i32)NuFilePos(file);
    size = end - position;
    NuFileSeek(file, position, 0);
    Serialise(size);
    NuFileSeek(file, end, 0);
}

inline EdSystem::EdSystem() {
}

void EdSystem::RegisterSubSystem(EdSubSystem *subsystem) {
    subsystems.InsertAfter(subsystem, NULL);
}

void EdSystem::Initalise(variptr_u &buffer, variptr_u &buffer_end, i32 from_front) {
    for (EdSubSystem *subsystem = subsystems.First(); subsystem != NULL; subsystem = subsystem->Next()) {
        subsystem->SubInitialise(buffer, buffer_end, from_front);
    }
}

void EdSystem::Reset() {
    for (EdSubSystem *subsystem = subsystems.First(); subsystem != NULL; subsystem = subsystem->Next()) {
        subsystem->SubReset();
    }
}

void EdSystem::Process(f32 delta_time) {
    for (EdSubSystem *subsystem = subsystems.First(); subsystem != NULL; subsystem = subsystem->Next()) {
        subsystem->SubProcess(delta_time);
    }
}

void EdSystem::Render() {
    for (EdSubSystem *subsystem = subsystems.First(); subsystem != NULL; subsystem = subsystem->Next()) {
        subsystem->SubRender();
    }
}

/* Attribute access through the first member of the class that carries it. */
i32 EdClass::GetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size) {
    EdMember member;
    if (FindMember(&member, object, attribute, 1)) {
        return member.GetAttributeValue(attribute, requested_type, data, data_size);
    }
    return 0;
}

i32 EdClass::SetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size) {
    EdMember member;
    if (FindMember(&member, object, attribute, 1)) {
        return member.SetAttributeValue(attribute, requested_type, data, data_size);
    }
    return 0;
}

/* Creates an object with a fresh guid (index 4). */
void *EdRegistry::CreateObject(EdClassInterface *object_interface, void *source, i32 flags) {
    return CreateObject(object_interface, source, 4, 0, flags);
}

void ClassObject::CopyObject(ClassObject &source) {
    ed_class->CopyObject(object, source.object);
}

/* Reads an attribute through the picked member first, then through the
 * first class member that carries it. */
i32 ClassObject::GetAttributeData(i32 attribute, i32 requested_type, void *data, i32 data_size) {
    if (reference != NULL && reference->GetAttributeData(object, attribute, requested_type, data, data_size)) {
        return 1;
    }
    return ed_class->GetAttributeData(object, attribute, requested_type, data, data_size);
}

i32 ClassObject::SetAttributeData(i32 attribute, i32 requested_type, void *data, i32 data_size) {
    if (reference != NULL && reference->SetAttributeData(object, attribute, requested_type, data, data_size)) {
        return 1;
    }
    return ed_class->SetAttributeData(object, attribute, requested_type, data, data_size);
}

inline EdRefPlaceable::EdRefPlaceable(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes,
                                      EdControl *member_control)
    : EdRef(type_name, member_name, offset, member_size, member_attributes, member_control, 0) {
}

inline EdRefSpline::EdRefSpline(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes,
                                EdControl *member_control)
    : EdRef(type_name, member_name, offset, member_size, member_attributes, member_control, 0) {
}

inline EdRefKnot::EdRefKnot(char *type_name, char *member_name, i32 offset, i32 member_size, i32 member_attributes,
                            EdControl *member_control)
    : EdRef(type_name, member_name, offset, member_size, member_attributes, member_control, 0) {
}

char const *ClassEditor::GetName() {
    return "Class Editor";
}

void ClassEditor::Initialise(variptr_u &first, variptr_u &second, i32) {
    theRegistry.Initialise(first, second, 32, 32, 10, 1);
    theRegistry.RegisterBaseTypes();
    RegisterTool(theCursorTool);
    RegisterTool(theSplineTool);
    SetActiveTool(&theCursorTool);
}

/* A class is editable when its filter bit is set; an object when it belongs
 * to no scene or to an editable (or inactive) scene. */
i32 ClassEditor::Editable(void *object, EdClass *object_class, i32 index) {
    i16 scene = 0;
    if (object != NULL) {
        object_class->GetAttributeData(object, EDREF_ATTR_LED_FILE, EdType_Short, &scene, 0);
        if (theLevelEditor.IsEditable(scene)) {
            return 1;
        }
    } else if (class_filter & (1 << index)) {
        return 1;
    }
    return 0;
}

void ClassEditor::SetMode(i32 new_mode) {
    mode = new_mode;
    switch (new_mode) {
        case 0:
        case 1:
        case 2:
            manipulator = &theDefaultManipulator;
            break;
        case 3:
            manipulator = &theMoveManipulator;
            break;
        case 4:
            manipulator = &theRotateManipulator;
            break;
        case 5:
            manipulator = &theScaleManipulator;
            break;
    }
    thePropertyTool.SelectAttr(manipulator->selected_attribute);
}

/* The object of a filtered class whose position is nearest the point; with
 * filter set, only one within its radius attribute (1 by default). */
i32 ClassEditor::FindNearestObject(VuVec &point, ClassObject &nearest, i32 filter) {
    f32 best_distance = 3.402823466e38f;
    EdClass *best_class = NULL;
    void *best_object = NULL;
    EdMember member;
    f32 radius;
    for (i32 class_index = 0; class_index < theRegistry.class_count; class_index++) {
        EdClass *object_class = &theRegistry.classes[class_index];
        if (!Editable(NULL, object_class, class_index) || !(object_class->flags & EDREF_ATTR_POSITION)) {
            continue;
        }
        for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
             object = object_class->object_interface->GetNextObject(object)) {
            if (!object_class->FindMember(&member, object, EDREF_ATTR_POSITION, 1)) {
                continue;
            }
            VuVec position;
            member.GetAttributeValue(8, EdType_VuVec, &position, 0);
            VuVec delta = position - point;
            f32 distance = delta.y * delta.y + delta.x * delta.x + delta.z * delta.z;
            if (distance < best_distance) {
                best_distance = distance;
                best_object = object;
                best_class = object_class;
            }
        }
    }
    if (best_object != NULL) {
        if (filter != 0) {
            f32 distance = NuFsqrt(best_distance);
            radius = 1.0f;
            if ((best_class->flags & EDREF_ATTR_RADIUS) && best_class->FindMember(&member, best_object, EDREF_ATTR_RADIUS, 1)) {
                member.GetAttributeValue(EDREF_ATTR_RADIUS, EdType_Float, &radius, 0);
            }
            if (distance > radius) {
                best_object = NULL;
            }
        }
    }
    if (best_object != NULL) {
        nearest.Assign(best_class, best_object);
        return 1;
    }
    nearest.ClearObject();
    return 0;
}

/* Cycles through the editable objects whose radius (1 by default) holds the
 * point: returns the one after `after`, or the first. */
i32 ClassEditor::FindNearestObject(VuVec &point, ClassObject &nearest, ClassObject &after, i32) {
    EdClass *candidate_classes[16] = {NULL};
    void *candidate_objects[16] = {NULL};
    i32 count = 0;
    for (i32 class_index = 0; class_index < theRegistry.class_count; class_index++) {
        EdClass *object_class = &theRegistry.classes[class_index];
        if (!Editable(NULL, object_class, class_index) || !(object_class->flags & EDREF_ATTR_POSITION)) {
            continue;
        }
        for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
             object = object_class->object_interface->GetNextObject(object)) {
            EdMember member;
            if (!Editable(object, object_class, -1) || !object_class->FindMember(&member, object, EDREF_ATTR_POSITION, 1)) {
                continue;
            }
            VuVec position;
            member.GetAttributeValue(8, EdType_VuVec, &position, 0);
            VuVec delta;
            delta.x = position.x - point.x;
            delta.y = position.y - point.y;
            delta.z = position.z - point.z;
            f32 distance = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            f32 radius = 1.0f;
            if (object_class->FindMember(&member, object, EDREF_ATTR_RADIUS, 1)) {
                member.GetAttributeValue(0x40, EdType_Float, &radius, 0);
            }
            if (distance < radius * radius && count < 16) {
                candidate_objects[count] = object;
                candidate_classes[count] = object_class;
                count++;
            }
        }
    }
    if (candidate_objects[0] == NULL) {
        return 0;
    }
    for (i32 i = 0; i <= count; i++) {
        if (candidate_objects[i] == after.object) {
            if (i < count - 1) {
                nearest.Assign(candidate_classes[i + 1], candidate_objects[i + 1]);
                return 1;
            }
            break;
        }
    }
    nearest.object = candidate_objects[0];
    nearest.ed_class = candidate_classes[0];
    return 1;
}

/* The editable object nearest along the ray; with filter set, only one the
 * ray actually hits. */
i32 ClassEditor::FindNearestObject(VuVec &origin, VuVec &direction, ClassObject &nearest, i32 filter) {
    ClassObject best;
    best.ClearObject();
    f32 best_distance = 3.402823466e38f;
    for (i32 class_index = 0; class_index < theRegistry.class_count; class_index++) {
        EdClass *object_class = &theRegistry.classes[class_index];
        if (!Editable(NULL, object_class, class_index) || object_class->object_interface == NULL ||
            !(object_class->flags & EDREF_ATTR_POSITION)) {
            continue;
        }
        for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
             object = object_class->object_interface->GetNextObject(object)) {
            if (!Editable(object, object_class, -1)) {
                continue;
            }
            EdRef *reference;
            f32 distance = object_class->object_interface->DistanceToObject(origin, direction, object, &reference);
            if (distance < best_distance) {
                best_distance = distance;
                best.Assign(object_class, object);
                best.reference = reference;
            }
        }
    }
    if (filter != 0 && best_distance > 0.0f) {
        best.ClearObject();
    }
    nearest = best;
    return nearest.object != NULL;
}

/* Like the above, but cycles through every object the ray hits: returns the
 * one after `after`, or the first. */
i32 ClassEditor::FindNearestObject(VuVec &origin, VuVec &direction, ClassObject &nearest, ClassObject &after, i32 filter) {
    __declspec(align(16)) ClassObject candidates[16];
    i32 count = 0;
    for (i32 class_index = 0; class_index < theRegistry.class_count; class_index++) {
        EdClass *object_class = &theRegistry.classes[class_index];
        if (!Editable(NULL, object_class, class_index) || object_class->object_interface == NULL ||
            !(object_class->flags & EDREF_ATTR_POSITION)) {
            continue;
        }
        for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
             object = object_class->object_interface->GetNextObject(object)) {
            if (!Editable(object, object_class, -1)) {
                continue;
            }
            EdRef *reference;
            f32 distance = object_class->object_interface->DistanceToObject(origin, direction, object, &reference);
            if (distance < 0.01f && count < 16) {
                candidates[count].ed_class = object_class;
                candidates[count].object = object;
                candidates[count].reference = reference;
                count++;
            }
        }
    }
    if (count == 0) {
        return 0;
    }
    for (i32 i = 0; i <= count; i++) {
        if (candidates[i].object == after.object) {
            if (i < count - 1) {
                nearest = candidates[i + 1];
            } else {
                nearest = candidates[0];
            }
            return 1;
        }
    }
    nearest = candidates[0];
    return 1;
}

/* Outlines an object with a sphere of its radius attribute (1 by default) and,
 * when it has a transform, an arrow down its facing axis. */
void ClassEditor::DrawObjectSphere(ClassObject &selected, i32 colour) {
    f32 radius;
    VuMtx transform;
    VuVec position;

    if (selected.object == NULL) {
        return;
    }
    if (!selected.GetAttributeData(0x40, EdType_Float, &radius, 0)) {
        radius = 1.0f;
    }
    if (selected.GetAttributeData(0x10, EdType_VuMtx, &transform, 0)) {
        VuVec difference;
        EdDrawBegin(0);
        EdDrawLineSphere(&transform.matrix.translation, radius, 1.0f, colour);
        {
            VuVec scaled;
            scaled.x = transform.matrix.m20 * radius;
            scaled.y = transform.matrix.m21 * radius;
            scaled.z = transform.matrix.m22 * radius;
            difference.x = transform.matrix.m30 - scaled.x;
            difference.y = transform.matrix.m31 - scaled.y;
            difference.z = transform.matrix.m32 - scaled.z;
        }
        /* The difference's unset w is copied along with it. */
        {
            VuVec tip;
            tip.x = difference.x;
            tip.y = difference.y;
            tip.z = difference.z;
            tip.w = difference.w;
            EdDrawPolyArrow(reinterpret_cast<VuVec *>(&transform.matrix.translation), &tip, 4, colour, ClassEditorArrowMinRadius,
                            ClassEditorArrowMaxRadius, ClassEditorArrowRadiusScale, ClassEditorArrowRadiusBias);
        }
    } else {
        if (!selected.GetAttributeData(8, EdType_VuVec, &position, 0)) {
            return;
        }
        EdDrawBegin(0);
        EdDrawLineSphere(&position.xyz, radius, 1.0f, colour);
    }
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
}

/* Whether no named object of any named class uses this name. */
i32 ClassEditor::IsUniqueName(char *name) {
    EdMember member;
    char object_name[128];
    for (i32 i = 0; i < theRegistry.class_count; i++) {
        EdClass *object_class = &theRegistry.classes[i];
        if (object_class->object_interface == NULL || !(object_class->flags & EDREF_ATTR_NAME)) {
            continue;
        }
        for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
             object = object_class->object_interface->GetNextObject(object)) {
            if (object_class->FindMember(&member, object, EDREF_ATTR_NAME, 1)) {
                member.GetAttributeValue(2, EdType_String, object_name, sizeof(object_name));
                if (NuStrICmp(name, object_name) == 0) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

/* Writes name with its trailing number (or "00") bumped until the result is
 * unique. */
void ClassEditor::MakeUniqueName(char const *name, char *destination, i32 size) {
    i32 digits = 0;
    i32 number = 0;
    i32 length = NuStrLen((char *)name);
    char const *cursor = name + length - 1;
    while (*cursor >= '0' && *cursor <= '9') {
        cursor--;
        digits++;
    }
    if (digits > 0) {
        length -= digits;
        number = NuAToI((char *)name + length);
    } else {
        digits = 2;
    }
    if (length + digits >= size) {
        length = size - digits - 1;
    }
    NuStrNCpy(destination, name, length + 1);
    char *suffix = destination + length;
    char format[16];
    NuSPrintf(format, "%%.%dd", digits);
    do {
        number++;
        NuSPrintf(suffix, format, number);
    } while (!IsUniqueName(destination));
}

/* Gives a new object a unique name and puts it at the manipulator cursor. */
void ClassEditor::InitialiseObject(ClassObject &object) {
    EdMember member;
    if (object.ed_class->FindMember(&member, object.object, EDREF_ATTR_NAME, 1)) {
        char name[128];
        char unique_name[128];
        member.GetAttributeValue(2, EdType_String, name, sizeof(name));
        MakeUniqueName(name, unique_name, sizeof(unique_name));
        member.SetAttributeValue(2, EdType_String, unique_name, 0);
    }
    if (object.ed_class->FindMember(&member, object.object, EDREF_ATTR_POSITION, 1)) {
        member.SetAttributeValue(8, EdType_VuVec, &manipulator->cursor, 0);
    }
}

/* Removes the selected objects: each leaves the selection and is destroyed
 * through the registry. */
void ClassEditor::DestroySelectedObjectsNow() {
    ClassObjectListEntry *entry = selected_objects.First();
    while (entry != NULL) {
        if (IsCurrentObject(entry->item)) {
            current_object.ClearObject();
        }
        theRegistry.DestroyObject(entry->item.ed_class->object_interface, entry->item.object, 0, 0);
        selected_objects.Remove(entry);
        delete entry;
        entry = selected_objects.First();
    }
}

void ClassEditor::cbDestroyObject(eduimenu_s *, eduiitem_s *item, u32) {
    if (item->data != 0) {
        theClassEditor.DestroySelectedObjectsNow();
    }
    eduiSetCameraEnabled(1);
    if (theLevelEditor.IsMenuActive()) {
        if (edLevelActiveMenu->parent != NULL) {
            edLevelActiveMenu->parent->child = NULL;
        }
        if (edLevelActiveMenu->child != NULL) {
            edLevelActiveMenu->child->parent = NULL;
        }
    }
    edLevelDestroyActiveMenu = 1;
}

/* Asks for confirmation in a menu at the cursor before destroying. */
void ClassEditor::DestroySelectedObjects() {
    char title[128];
    f32 x;
    f32 y;
    NuStrCpy(title, "Destroy Selected Objects");
    eduiGetCursorCoords(&x, &y);
    x *= 640.0;
    y *= 448.0;
    eduimenu_s *menu = eduiMenuCreate((i32)x, (i32)y, 300, 50, reinterpret_cast<VUFNT *>(EdLevelFnt), cbDestroyMenu, title);
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbDestroyObject, "Yes"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbDestroyObject, "No"));
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    edLevelNextMenu = menu;
}

/* mode 1 toggles the object (and its picked member) in the selection, mode 2
 * replaces every entry for the same object, anything else replaces the whole
 * selection. Returns whether the object ends up selected. */
i32 ClassEditor::SelectObject(ClassObject &object, i32 mode) {
    i32 selected = 0;
    ClassObjectListEntry *entry;
    if (mode == 1) {
        if (object.object == NULL) {
            goto done;
        }
        ClassObjectList *list = &selected_objects;
        entry = selected_objects.First();
        while (entry != NULL && !entry->item.IsSameObject(object)) {
            entry = entry->Next();
        }
        if (entry != NULL) {
            list->Remove(entry);
            delete entry;
            goto done;
        }
        entry = new ClassObjectListEntry;
        if (entry != NULL) {
            entry->item = object;
            list->InsertAfter(entry, NULL);
        }
    } else {
        if (mode == 2) {
            ClassObjectListEntry *next;
            for (entry = selected_objects.First(); entry != NULL; entry = next) {
                next = entry->Next();
                if (entry->item.object == object.object) {
                    selected_objects.Remove(entry);
                    delete entry;
                }
            }
        } else {
            while ((entry = selected_objects.First()) != NULL) {
                selected_objects.Remove(entry);
                delete entry;
            }
        }
        if (object.object != NULL) {
            entry = new ClassObjectListEntry;
            if (entry != NULL) {
                entry->item = object;
                selected_objects.InsertAfter(entry, NULL);
            }
        }
    }
    selected = 1;
done:
    thePropertyTool.SelectAttr(manipulator->selected_attribute);
    return selected;
}

i32 ClassEditor::IsSelectedObject(ClassObject &object) {
    return selected_objects.IsInList(object);
}

void SceneInstance::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(SceneInstance));
}

const char *SceneInstance::GetName() const {
    return name.GetText();
}

/* A NULL reference matches the object picked by any member. */
i32 ClassEditor::IsSelectedObject(void *object, EdRef *reference) {
    return selected_objects.IsInList(object, reference);
}

i32 ClassEditor::IsSelectedClass(EdClass *object_class) {
    return selected_objects.IsInList(object_class);
}

void ClassEditor::cbEdClassSetMode(eduimenu_s *menu, eduiitem_s *item, u32) {
    theClassEditor.SetMode(item->data);
    eduiMenuHighlight(menu, item);
}

void SceneInstance::SetName(const char *value) {
    name.Set(value);
}

void ClassEditor::cbEdClassModeMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemToggleCreate(0, &EdLevelAttr, theClassEditor.mode == 0, 1, cbEdClassSetMode, "Select"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(1, &EdLevelAttr, theClassEditor.mode == 1, 1, cbEdClassSetMode, "Create"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(2, &EdLevelAttr, theClassEditor.mode == 2, 1, cbEdClassSetMode, "Delete"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(3, &EdLevelAttr, theClassEditor.mode == 3, 1, cbEdClassSetMode, "Move"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(4, &EdLevelAttr, theClassEditor.mode == 4, 1, cbEdClassSetMode, "Rotate"));
    eduiMenuAddItem(menu, eduiItemToggleCreate(5, &EdLevelAttr, theClassEditor.mode == 5, 1, cbEdClassSetMode, "Scale"));
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

void cbCEDeleteConfirmed(eduimenu_s *menu, eduiitem_s *item, u32 buttons) {
    EdTrace();
    theClassEditor.DestroySelectedObjectsNow();
    cbEdLevelDestroyOnSelect(menu, item, buttons);
}

void ClassEditor::cbEdClassDeleteObject(eduimenu_s *, eduiitem_s *, u32) {
    theClassEditor.DestroySelectedObjects();
}

/* Steps the manipulator through move, rotate and scale (modes 3, 4, 5); any
 * other mode is just re-applied. Unreferenced. */
void cbEdClassCycleMode(eduimenu_s *, eduiitem_s *, u32) {
    switch (theClassEditor.mode) {
        case 3:
            theClassEditor.mode = 4;
            break;
        case 4:
            theClassEditor.mode = 5;
            break;
        case 5:
            theClassEditor.mode = 3;
            break;
    }
    theClassEditor.SetMode(theClassEditor.mode);
}

/* Looks up "Class.Object": the class by name, then its first object whose
 * name member matches. */
void ClassObject::Set(char *name) {
    ed_class = NULL;
    object = NULL;
    char *separator = NuStrChr(name, '.');
    if (separator == NULL) {
        return;
    }
    char class_name[128];
    char object_name[128];
    char candidate_name[128];
    EdMember member;
    *separator = '\0';
    NuStrCpy(class_name, name);
    *separator = '.';
    NuStrCpy(object_name, separator + 1);
    ed_class = theRegistry.GetClass(class_name);
    if (ed_class == NULL || !(ed_class->flags & EDREF_ATTR_NAME) || ed_class->object_interface == NULL) {
        return;
    }
    for (object = ed_class->object_interface->GetNextObject(NULL); object != NULL;
         object = ed_class->object_interface->GetNextObject(object)) {
        if (ed_class->FindMember(&member, object, EDREF_ATTR_NAME, 1)) {
            member.GetAttributeValue(EDREF_ATTR_NAME, EdType_String, candidate_name, sizeof(candidate_name));
            if (NuStrICmp(object_name, candidate_name) == 0) {
                break;
            }
        }
    }
}

/* Writes "Class.Object" ("None" without an object). */
void ClassObject::GetName(char *destination, i32 size) {
    if (object != NULL) {
        char name[128];
        if (!GetAttributeData(2, EdType_String, name, sizeof(name))) {
            NuStrCpy(name, "NoName");
        }
        sprintf(destination, "%s.%s", ed_class->name, name);
    } else {
        NuStrNCpy(destination, "None", size);
    }
}

i32 ClassObjectList::GetAveragePosition(VuVec &average) {
    average.x = 0.0f;
    average.y = 0.0f;
    average.z = 0.0f;
    average.w = 1.0f;
    i32 count = 0;
    for (ClassObjectListEntry *entry = First(); entry != NULL; entry = entry->Next()) {
        VuVec position;
        if (entry->item.GetAttributeData(8, EdType_VuVec, &position, 0)) {
            average.x += position.x;
            average.y += position.y;
            average.z += position.z;
            count++;
        }
    }
    if (count > 0) {
        f32 scale = 1.0f / count;
        average.x *= scale;
        average.y *= scale;
        average.z *= scale;
    }
    return count;
}

/* The average position of up to 64 objects and the radius of the sphere
 * around it that holds every object's own sphere. */
i32 ClassObjectList::GetAveragePosition(VuVec &average, f32 &radius) {
    VuVec positions[64];
    VuVec &sum = average;
    __declspec(align(16)) f32 radii[64];
    i32 count = 0;
    sum.x = 0.0f;
    sum.y = 0.0f;
    sum.z = 0.0f;
    sum.w = 1.0f;
    for (ClassObjectListEntry *entry = First(); entry != NULL && count < 64; entry = entry->Next()) {
        if (entry->item.GetAttributeData(8, EdType_VuVec, &positions[count], 0)) {
            sum.x += positions[count].x;
            sum.y += positions[count].y;
            sum.z += positions[count].z;
            radii[count] = 1.0f;
            entry->item.GetAttributeData(0x40, EdType_Float, &radii[count], 0);
            count++;
        }
    }
    if (count > 0) {
        f32 scale = 1.0f / count;
        average.x *= scale;
        average.y *= scale;
        average.z *= scale;
        radius = 0.0f;
        for (i32 i = 0; i < count; i++) {
            VuVec difference;
            difference = average - positions[i];
            f32 length = NuFsqrt(difference.y * difference.y + difference.x * difference.x + difference.z * difference.z);
            if (radii[i] + length > radius) {
                radius = radii[i] + length;
            }
        }
    }
    return count;
}

/* Accepts a typed "Class.Object" name, normalised through the lookup. */
void EdClassObjectNameControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdClassObjectNameControl *control = static_cast<EdClassObjectNameControl *>(item->data_ptr);
    ClassObject selected;
    selected.Set(reinterpret_cast<edui_prop_s *>(item)->property_text);
    char name[128];
    selected.GetName(name, sizeof(name));
    eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(control->item), name);
    control->SetVal(name);
}

void EdClassObjectNameControl::cbSelectObject(eduimenu_s *menu, eduiitem_s *item, u32) {
    EdClassObjectNameControl *control = edClassObjectNameControl;
    if (control != NULL) {
        control->selected.object = item->data_ptr;
        if (control->selected.object != NULL) {
            char name[128];
            control->selected.GetName(name, sizeof(name));
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(edClassObjectNameControl->item), name);
            edClassObjectNameControl->SetVal(name);
        } else {
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(edClassObjectNameControl->item), "None");
            edClassObjectNameControl->SetVal("None");
        }
    }
    edLevelDestroyThisMenu = menu;
    edLevelDestroyThisMenu2 = menu->parent;
}

/* Lists the named objects of the picked class. */
void EdClassObjectNameControl::cbSelectClass(eduimenu_s *parent, eduiitem_s *item, u32) {
    EdClass *object_class = theRegistry.GetClass(item->data);
    edClassObjectNameControl->selected.ed_class = object_class;
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    EdRef *name_reference = object_class->FindTypeRef(2, 1);
    if (name_reference != NULL) {
        for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
             object = object_class->object_interface->GetNextObject(object)) {
            char name[128];
            if (name_reference->GetAttributeData(object, EDREF_ATTR_NAME, EdType_String, name, sizeof(name))) {
                eduiMenuAddItem(menu, eduiItemSelCreate((u32)object, &EdLevelAttr, 0, 0, cbSelectObject, name));
            }
        }
    }
    if (menu->first == NULL) {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No Object"));
    }
    menu->flags |= EDUI_MENU_FIXED;
    eduiMenuAttach(parent, menu);
    eduiSetActiveMenu(menu);
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 5);
}

/* Lists every registered class that has objects. */
void EdClassObjectNameControl::cbButton(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    edClassObjectNameControl = static_cast<EdClassObjectNameControl *>(item->data_ptr);
    if (menu == NULL) {
        return;
    }
    i32 class_count = theRegistry.class_count;
    for (i32 index = 0; index < class_count; index++) {
        EdClass *object_class = theRegistry.GetClass(index);
        if (!(object_class->flags & EDCLASS_HIDDEN) && object_class->object_interface != NULL) {
            eduiMenuAddItem(menu, eduiItemSelCreate(index, &EdLevelAttr, 0, 0, cbSelectClass, object_class->name));
        }
    }
    if (menu->first == NULL) {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No Registered Classes"));
    }
    menu->flags |= EDUI_MENU_FIXED;
    eduiMenuAttach(parent, menu);
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 5);
    reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
}

/* While the pick input is held, pressing select takes the hovered object's
 * name. */
void EdClassObjectNameControl::Process(EdInputContext &input) {
    if (input.GetHold(22) != 0.0f) {
        ClassObject hovered = theClassEditor.CurrentObject();
        theClassEditor.SetSphereColour(0xff008000);
        if (input.GetPress(25) != 0.0f) {
            char name[128];
            hovered.GetName(name, sizeof(name));
            SetVal(name);
        }
    }
}

/* Selects the member this control edits as the class editor's sub-object;
 * the select button held toggles it instead. */
i32 EdControl::SelectSubObject() {
    ClassObjectListEntry *entry;
    for (entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.object == object) {
            break;
        }
    }
    if (entry == NULL) {
        return 1;
    }
    ClassObject selection(entry->item.ed_class, entry->item.object);
    selection.reference = entry->item.reference;
    if (selection.object != NULL) {
        i32 mode = static_cast<i32>(Input->GetHold(16)) != 0 ? 1 : 2;
        selection.reference = reference;
        theClassEditor.SelectObject(selection, mode);
        for (entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
            if (entry->item.object == object) {
                return 1;
            }
        }
        theClassEditor.SelectObject(selection, 1);
    }
    return 1;
}

void EdVectorControl::cbSelected(eduimenu_s *menu, eduiitem_s *item, u32) {
    EdVectorControl *control = static_cast<EdVectorControl *>(item->data_ptr);
    control->item = item;
    if (control->SelectSubObject() != 0) {
        theClassEditor.SetMode(3);
    } else {
        theClassEditor.SetMode(0);
    }
    thePropertyTool.SetMenuControl(menu, control);
}

void EdVectorControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdVectorControl *control = new EdVectorControl;
    if (control == NULL) {
        return;
    }
    control->reference = member;
    control->object = target;
    VuVec vector;
    member->GetMemberData(control->object, EdType_VuVec, &vector, 0);
    control->item = eduiItemExpanderCreate((u32)control, &EdLevelAttr, cbSelected, member->name);
    eduiMenuAddItem(menu, control->item);
    char value[128];
    NuSPrintf(value, "%.2f", vector.x);
    control->components[0] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "tx", value);
    control->components[0]->colour_index = 1;
    eduiItemExpanderAddChild(control->item, control->components[0]);
    NuSPrintf(value, "%.2f", vector.y);
    control->components[1] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "ty", value);
    control->components[1]->colour_index = 2;
    eduiItemExpanderAddChild(control->item, control->components[1]);
    NuSPrintf(value, "%.2f", vector.z);
    control->components[2] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "tz", value);
    control->components[2]->colour_index = 3;
    eduiItemExpanderAddChild(control->item, control->components[2]);
}

/* Picks the manipulator for the row's group: move, rotate or scale. */
void EdMatrixControl::cbSelected(eduimenu_s *menu, eduiitem_s *item, u32) {
    EdMatrixControl *control = static_cast<EdMatrixControl *>(item->data_ptr);
    control->SelectSubObject();
    if (item == control->item || item == control->components[0] || item == control->components[1] || item == control->components[2]) {
        theClassEditor.SetMode(3);
    }
    if (item == control->components[3] || item == control->components[4] || item == control->components[5]) {
        theClassEditor.SetMode(4);
    }
    if (item == control->components[6] || item == control->components[7] || item == control->components[8]) {
        theClassEditor.SetMode(5);
    }
    thePropertyTool.SetMenuControl(menu, control);
}

void EdMatrixControl::cbButton(eduimenu_s *menu, eduiitem_s *item, u32 value) {
    Drag<EdMatrixControl>(item);
    cbChanged(menu, item, value);
}

void EdMatrixControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdMatrixControl *control = new EdMatrixControl;
    if (control == NULL) {
        return;
    }
    control->reference = member;
    control->object = target;
    VuMtx matrix;
    member->GetMemberData(control->object, EdType_VuMtx, &matrix, 0);
    control->item = eduiItemExpanderCreate((u32)control, &EdLevelAttr, cbSelected, member->name);
    eduiMenuAddItem(menu, control->item);
    char value[128];
    if (member->attributes & EDREF_ATTR_POSITION) {
        NuSPrintf(value, "%.2f", matrix.matrix.m30);
        control->components[0] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "pos x", value);
        control->components[0]->colour_index = 1;
        eduiItemExpanderAddChild(control->item, control->components[0]);
        NuSPrintf(value, "%.2f", matrix.matrix.m31);
        control->components[1] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "pos y", value);
        control->components[1]->colour_index = 2;
        eduiItemExpanderAddChild(control->item, control->components[1]);
        NuSPrintf(value, "%.2f", matrix.matrix.m32);
        control->components[2] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "pos z", value);
        control->components[2]->colour_index = 3;
        eduiItemExpanderAddChild(control->item, control->components[2]);
    }
    if (member->attributes & EDREF_ATTR_ROTATION) {
        NUANG x;
        NUANG y;
        NUANG z;
        NuMtxGetEulerXYZ(&matrix.matrix, &x, &y, &z);
        NuSPrintf(value, "%.2f", x * (360.0f / 65536.0f));
        control->components[3] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "rot x", value);
        control->components[3]->colour_index = 1;
        eduiItemExpanderAddChild(control->item, control->components[3]);
        NuSPrintf(value, "%.2f", y * (360.0f / 65536.0f));
        control->components[4] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "rot y", value);
        control->components[4]->colour_index = 2;
        eduiItemExpanderAddChild(control->item, control->components[4]);
        NuSPrintf(value, "%.2f", z * (360.0f / 65536.0f));
        control->components[5] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "rot z", value);
        control->components[5]->colour_index = 3;
        eduiItemExpanderAddChild(control->item, control->components[5]);
    }
    if (member->attributes & EDREF_ATTR_SCALE) {
        f32 x = VuVecLength(*reinterpret_cast<VuVec *>(&matrix.matrix.m00));
        f32 y = VuVecLength(*reinterpret_cast<VuVec *>(&matrix.matrix.m10));
        f32 z = VuVecLength(*reinterpret_cast<VuVec *>(&matrix.matrix.m20));
        NuSPrintf(value, "%.2f", x);
        control->components[6] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "scale x", value);
        control->components[6]->colour_index = 1;
        eduiItemExpanderAddChild(control->item, control->components[6]);
        NuSPrintf(value, "%.2f", y);
        control->components[7] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "scale y", value);
        control->components[7]->colour_index = 2;
        eduiItemExpanderAddChild(control->item, control->components[7]);
        NuSPrintf(value, "%.2f", z);
        control->components[8] = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 2, "scale z", value);
        control->components[8]->colour_index = 3;
        eduiItemExpanderAddChild(control->item, control->components[8]);
    }
}

/* Labels every pad button whose bit is set in the mask. */
LevelEditor::LevelEditor() : active(0) {
    reset_pending = 0;
    VuVecSet(reinterpret_cast<VuVec *>(camera_position), 0.0f, 0.0f, 0.0f, 1.0f);
    overlay_alpha = 0.6f;
    camera_angle_x = 0;
    camera_angle_y = 0;
    camera_enabled = 1;
    picking_enabled = 1;
    menu_button_enabled = 1;
    info_x = 0;
    info_y = 0;
    info_width = 640;
    info_height = 448;
    info_colour = 0x80808080;
    info_background = 0x40000000;
    button_text_x = 0;
    button_text_y = 0;
    button_text_width = 640;
    button_text_height = 448;
    button_text_background = 0x80000000;
    button_text_colour = 0x80808080;
    SetPadText(PAD_BUTTON_UP, "D-Up");
    SetPadText(PAD_BUTTON_DOWN, "D-Down");
    SetPadText(PAD_BUTTON_LEFT, "D-Left");
    SetPadText(PAD_BUTTON_RIGHT, "D-Right");
    SetPadText(PAD_BUTTON_TRIANGLE, "Triangle");
    SetPadText(PAD_BUTTON_CROSS, "Cross");
    SetPadText(PAD_BUTTON_SQUARE, "Square");
    SetPadText(PAD_BUTTON_CIRCLE, "Circle");
    SetPadText(PAD_BUTTON_L1, "L1");
    SetPadText(PAD_BUTTON_L2, "L2");
    SetPadText(PAD_BUTTON_R1, "R1");
    SetPadText(PAD_BUTTON_R2, "R2");
    SetPadText(PAD_BUTTON_L3, "L3");
    SetPadText(PAD_BUTTON_R3, "R1");
    SetPadText(PAD_BUTTON_START, "START");
    SetPadText(PAD_BUTTON_SELECT, "SELECT");
}

/* Carves the editor's 128 KB work buffer from the front of the level buffer
 * when asked, initialises every editor and subsystem, then builds the
 * overlay, line and textured materials. */
void LevelEditor::Initalise(variptr_u &buffer, variptr_u &buffer_end, i32 from_front) {
    editor_buffer_from_front = from_front;
    if (from_front != 0) {
        editor_buffer_begin.addr = (buffer.addr + 0xf) & ~0xf;
        buffer.addr = ((buffer.addr + 0xf) & ~0xf) + 0x20000;
        editor_buffer_end = buffer;
    }
    RegisterEditor(theClassEditor);
    for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
        editor->Initialise(buffer, buffer_end, from_front);
    }
    active_editor = &theClassEditor;
    theEdSystem.Initalise(buffer, buffer_end, from_front);

    edLevel2dMtl = NuMtlCreate(1);
    edLevel2dMtl->diffuse_r = 0.5f;
    edLevel2dMtl->diffuse_g = 0.5f;
    edLevel2dMtl->diffuse_b = 0.5f;
    edLevel2dMtl->attribs.cull_mode = NUMTL_CULL_NONE;
    edLevel2dMtl->attribs.z_mode = NUMTL_ZMODE_OFF;
    edLevel2dMtl->opacity = 1.0f;
    edLevel2dMtl->attribs.alpha_mode = NUMTL_ALPHA_BLEND;
    edLevel2dMtl->attribs.vertex_colour = 1;
    NuMtlUpdate(edLevel2dMtl);

    edLevel3dMtl = NuMtlCreate(1);
    edLevel3dMtl->diffuse_r = 0.5f;
    edLevel3dMtl->diffuse_g = 0.5f;
    edLevel3dMtl->diffuse_b = 0.5f;
    edLevel3dMtl->opacity = 1.0f;
    edLevel3dMtl->attribs.alpha_mode = NUMTL_ALPHA_OPAQUE;
    edLevel3dMtl->attribs.lighting = NUMTL_LIGHTING_NONE;
    edLevel3dMtl->attribs.vertex_colour = 1;
    NuMtlUpdate(edLevel3dMtl);

    edLevelTexMtl = NuMtlCreate(1);
    edLevelTexMtl->diffuse_r = 0.5f;
    edLevelTexMtl->diffuse_g = 0.5f;
    edLevelTexMtl->diffuse_b = 0.5f;
    edLevelTexMtl->attribs.cull_mode = NUMTL_CULL_NONE;
    edLevelTexMtl->attribs.z_mode = NUMTL_ZMODE_OFF;
    edLevelTexMtl->opacity = 1.0f;
    edLevelTexMtl->attribs.alpha_mode = NUMTL_ALPHA_OPAQUE;
    edLevelTexMtl->attribs.vertex_colour = 1;
    NuMtlUpdate(edLevelTexMtl);

    NuFntSet(EdLevelFnt);
    NuFntScale(EdLevelFntScale, EdLevelFntScale);
    EdDrawBegin(0);
    EdDrawEnd();
}

/* Reads FileInfo, Settings and every editor block that names a registered
 * editor; unknown editor blocks are skipped. */
i32 LevelEditor::ReadStream(EdFileInputStream &stream) {
    if (stream.BeginBlock("FileInfo")) {
        stream.Serialise(file_version);
        stream.EndBlock();
    }
    if (stream.BeginBlock("Settings")) {
        stream.Serialise(settings.cursor_radius);
        stream.Serialise(settings.snap_terrain);
        stream.EndBlock();
    }
    if (stream.BeginBlock("Editors")) {
        i32 count;
        stream.Serialise(count);
        for (i32 index = 0; index < count; index++) {
            char const *name = stream.BeginBlock(NULL);
            for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
                if (NuStrICmp(editor->GetName(), name) == 0) {
                    editor->Serialise(stream);
                    break;
                }
            }
            stream.EndBlock();
        }
        stream.EndBlock();
    }
    return 1;
}

/* Writes the file header, the editor settings and every editor's block. */
i32 LevelEditor::WriteStream(EdFileOutputStream &stream) {
    i32 count;
    BaseEditor *editor;
    ++file_version;
    stream.BeginBlock("FileInfo");
    stream.Serialise(file_version);
    stream.EndBlock();
    stream.BeginBlock("Settings");
    stream.Serialise(settings.cursor_radius);
    stream.Serialise(settings.snap_terrain);
    stream.EndBlock();
    stream.BeginBlock("Editors");
    count = editors.count;
    stream.Serialise(count);
    for (editor = editors.first; editor != NULL; editor = editor->next) {
        stream.BeginBlock(editor->GetName());
        editor->Serialise(stream);
        stream.EndBlock();
    }
    stream.EndBlock();
    return 1;
}

void cbEdLevelEditorList(eduimenu_s *menu, eduiitem_s *item, u32) {
    theLevelEditor.CreateEditorList(menu, item);
}

/* Scales the gizmo with the zoom inputs and tracks the cursor ray at the
 * selection's depth. */
i32 EdManipulator::Process(EdInputContext &input, ClassObjectList &objects) {
    f32 step = 1.0f;
    if (input.GetHold(21) != 0.0f) {
        step = 3.0f;
    }
    if (input.GetHold(14) != 0.0f) {
        Scale += step * input.delta_time;
    }
    if (input.GetHold(15) != 0.0f) {
        if (Scale > 0.1f) {
            Scale -= step * input.delta_time;
        } else {
            Scale = 0.1f;
        }
    }
    VuVec point;
    f32 distance = 0.0f;
    if (objects.GetAveragePosition(point)) {
        VuVec offset;
        offset.x = point.x - input.ray_start.x;
        offset.y = point.y - input.ray_start.y;
        offset.z = point.z - input.ray_start.z;
        f32 length_squared = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
        distance = NuFsqrt(length_squared);
    }
    VuVec direction = input.ray_direction;
    NuVecNorm(&direction.xyz, &direction.xyz);
    direction.w = 1.0f;
    {
        VuVec scaled;
        scaled.x = direction.x * distance;
        scaled.y = direction.y * distance;
        scaled.z = direction.z * distance;
        point.x = input.ray_start.x + scaled.x;
        point.y = input.ray_start.y + scaled.y;
        point.z = input.ray_start.z + scaled.z;
    }
    if (input.GetPress(3) != 0.0f) {
        delta.x = 0.0f;
        delta.y = 0.0f;
        delta.z = 0.0f;
        delta.w = 1.0f;
        last_point.x = point.x;
        last_point.y = point.y;
        last_point.z = point.z;
        last_point.w = point.w;
    } else {
        VuVec difference;
        difference.x = point.x - last_point.x;
        difference.y = point.y - last_point.y;
        difference.z = point.z - last_point.z;
        delta.x = difference.x;
        delta.y = difference.y;
        delta.z = difference.z;
        delta.w = difference.w;
        last_point.x = point.x;
        last_point.y = point.y;
        last_point.z = point.z;
        last_point.w = point.w;
    }
    VuVec *target = &cursor;
    target->x = input.view_position.x;
    target->y = input.view_position.y;
    target->z = input.view_position.z;
    target->w = input.view_position.w;
    target->x = last_point.x;
    target->y = last_point.y;
    target->z = last_point.z;
    target->w = last_point.w;
    attribute_selected = 0;
    last_point.w = 1.0f;
    delta.w = 1.0f;
    cursor.w = 1.0f;
    for (ClassObjectListEntry *entry = objects.First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class->FindTypeRef(selected_attribute, 1) != NULL) {
            attribute_selected = 1;
            break;
        }
    }
    return 0;
}

void LevelEditor::ClearLevel(i32 index) {
    scenes[index].active = 0;
    scenes[index].scene = NULL;
    for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
        editor->ClearLevel(index);
    }
}

void EdManipulator::Render(ClassObjectList &objects) {
    for (ClassObjectListEntry *entry = objects.First(); entry != NULL; entry = entry->Next()) {
        ClassObject &object = entry->item;
        theClassEditor.DrawObjectSphere(object, 0xff800000);
    }
}

/* Moves the selected objects along the picked axis or plane; with the snap
 * input held, the centre handle drops them at the cursor position. */
i32 EdManMove::Process(EdInputContext &input, ClassObjectList &objects) {
    EdManipulator::Process(input, objects);
    VuVec position;
    if (objects.GetAveragePosition(position)) {
        VuVec first;
        VuVec second;
        i32 axis = SelectAxis(input, position, first, second, NULL);
        theLevelEditor.SetCursorColour(AxisColour[axis]);
        if (input.GetHold(3) == 0.0f && input.GetHold(38) == 0.0f) {
            return axis != 0;
        }
        for (ClassObjectListEntry *entry = objects.First(); entry != NULL; entry = entry->Next()) {
            ClassObject *object = &entry->item;
            i32 moved;
            VuVecSetOrigin(position);
            object->GetAttributeData(8, EdType_VuVec, &position, 0);
            moved = 0;
            switch (axis) {
                case 1:
                case 2:
                case 3: {
                    f32 amount = first.DotPc(delta);
                    if (amount != 0.0f) {
                        position += first * amount;
                        moved = 1;
                    }
                    break;
                }
                case 4:
                case 5:
                case 6: {
                    f32 amount = first.DotPc(delta);
                    if (amount != 0.0f) {
                        position += first * amount;
                        moved = 1;
                    }
                    amount = second.DotPc(delta);
                    if (amount != 0.0f) {
                        position += second * amount;
                        moved = 1;
                    }
                    break;
                }
                case 7:
                    if (input.GetHold(38) != 0.0f) {
                        position.x = theLevelEditor.GetCameraPosition()[0];
                        position.y = theLevelEditor.GetCameraPosition()[1];
                        position.z = theLevelEditor.GetCameraPosition()[2];
                        position.w = theLevelEditor.GetCameraPosition()[3];
                        moved = 1;
                    }
                    break;
            }
            if (moved) {
                if (theClassEditor.snap_mode == 1 || theClassEditor.snap_mode == 2) {
                    /* The terrain snap of the other builds is compiled out; only
                     * the ray normalisation is left. */
                    VuVec ray = theClassEditor.snap_ray;
                    NuVecNorm(&ray.xyz, &ray.xyz);
                }
                object->SetAttributeData(8, EdType_VuVec, &position, 0);
            }
        }
        return axis != 0;
    }
    return 0;
}

void EdManMove::Render(ClassObjectList &objects) {
    VuVec position;
    if (objects.count > 2) {
        EdManipulator::Render(objects);
    }
    if (objects.GetAveragePosition(position)) {
        DrawAxis(position, NULL);
    }
}

void LevelEditor::Flush() {
    for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
        editor->Flush();
    }
    reset_pending = 0;
    memset(scenes, 0, sizeof(scenes));
}

/* Lists every registered editor in a submenu next to the selected item. */
void LevelEditor::CreateEditorList(eduimenu_s *parent, eduiitem_s *item) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, "Editor List");
    if (menu == NULL) {
        return;
    }
    for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
        eduiMenuAddItem(menu,
                        eduiItemSelCreate((u32)editor, &EdLevelAttr, 0, 0, cbEdLevelEditorSelect, const_cast<char *>(editor->GetName())));
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

/* Gives the editor menus the focus and enters every registered editor. */
void LevelEditor::Enter() {
    edLevelActiveMenu = NULL;
    eduiSetUsingMenuFocus(1);
    editors_entered = 1;
    active = 1;
    for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
        editor->Enter();
    }
}

void LevelEditor::Exit() {
    active = 0;
    eduiSetUsingMenuFocus(0);
    if (editors_entered) {
        for (BaseEditor *editor = editors.first; editor != NULL; editor = editor->next) {
            editor->Exit();
        }
        editors_entered = 0;
    }
}

/* Turns every selected object's transform about one axis, keeping its
 * position. */
i32 EdManRotate::RotateItem(EdInputContext &, ClassObjectList &objects, i32 angle, i32 axis) {
    ClassObjectListEntry *entry = objects.First();
    VuVec position;
    objects.GetAveragePosition(position);
    if (angle == 0 || entry == NULL) {
        return axis;
    }
    for (; entry != NULL; entry = entry->Next()) {
        ClassObject *object = &entry->item;
        VuMtx matrix;
        VuMtxSetIdentity(matrix);
        if (!object->GetAttributeData(0x10, EdType_VuMtx, &matrix, 0)) {
            continue;
        }
        switch (axis) {
            case 1:
                position.x = matrix.matrix.m30;
                position.y = matrix.matrix.m31;
                position.z = matrix.matrix.m32;
                position.w = matrix.matrix.m33;
                VuMtxRotateX(matrix, angle);
                break;
            case 2:
                position.x = matrix.matrix.m30;
                position.y = matrix.matrix.m31;
                position.z = matrix.matrix.m32;
                position.w = matrix.matrix.m33;
                VuMtxRotateY(matrix, angle);
                break;
            case 3:
                position.x = matrix.matrix.m30;
                position.y = matrix.matrix.m31;
                position.z = matrix.matrix.m32;
                position.w = matrix.matrix.m33;
                VuMtxRotateZ(matrix, angle);
                break;
            default:
                continue;
        }
        matrix.matrix.m30 = position.x;
        matrix.matrix.m31 = position.y;
        matrix.matrix.m32 = position.z;
        matrix.matrix.m33 = position.w;
        object->SetAttributeData(0x10, EdType_VuMtx, &matrix, 0);
    }
    return axis;
}

/* Drags rotate about the picked circle; the analog pad (with its button
 * cycling the axis) rotates about rotation_axis. */
i32 EdManRotate::Process(EdInputContext &input, ClassObjectList &objects) {
    EdManipulator::Process(input, objects);
    VuVec position;
    if (!objects.GetAveragePosition(position)) {
        return 0;
    }
    eduiSetCameraEnabled(1);
    if (input.pad->digital_buttons_pressed & PAD_BUTTON_TRIANGLE) {
        if (++rotation_axis == 4) {
            rotation_axis = 1;
        }
    }
    if (input.GetHold(38) != 0.0f) {
        eduiSetCameraEnabled(0);
        return RotateItem(input, objects, (i32)(eduiGetAnalougePadValue(input.pad) * 400.0), rotation_axis);
    }
    if (input.GetHold(3) == 0.0f) {
        return 0;
    }
    VuVec plane;
    i32 axis = SelectRotator(input, position, plane);
    theLevelEditor.SetCursorColour(AxisColour[axis]);
    return RotateItem(input, objects, angle_delta, axis);
}

void SplineObject::DropPoint(VuVec &point) {
    if (drop != 0) {
        VuVec start;
        start = point;
        point.y -= 10.0;
    }
}

void EdManRotate::Render(ClassObjectList &objects) {
    VuVec position;
    if (objects.count > 2) {
        EdManipulator::Render(objects);
    }
    if (objects.GetAveragePosition(position)) {
        DrawRotator(position);
    }
}

/* Scales the selected objects' scale matrices along the picked axis or
 * plane, or uniformly with the analog inputs on the centre handle. */
i32 EdManScale::Process(EdInputContext &input, ClassObjectList &objects) {
    EdManipulator::Process(input, objects);
    VuVec position;
    VuVec first;
    VuVec second;
    VuVec scale;
    if (objects.GetAveragePosition(position)) {
        VuMtx transform;
        objects.first->item.GetAttributeData(0x10, EdType_VuMtx, &transform, 0);
        i32 axis = SelectAxis(input, position, first, second, &transform);
        theLevelEditor.cursor_colour = AxisColour[axis];
        if (input.GetHold(3) == 0.0f) {
            return axis != 0;
        }
        for (ClassObjectListEntry *entry = objects.First(); entry != NULL; entry = entry->Next()) {
            VuMtx scaling;
            VuVec &translation = transform[3];
            f32 movement;
            f32 length;
            entry->item.GetAttributeData(0x20, EdType_VuMtx, &transform, 0);
            switch (axis) {
                case 1:
                case 2:
                case 3: {
                    VuMtxRotateVec(scale, first, transform);
                    length = VuVecLength(scale) * Scale;
                    movement = delta.DotPc(first);
                    if (movement == 0.0f) {
                        continue;
                    }
                    VuMtxInvRotateVec(transform, first, first);
                    VuVecNormalise(first, first);
                    length = (movement + length) / length;
                    movement = length - 1.0f;
                    scale = first * movement + VuVec(1.0f, 1.0f, 1.0f, 1.0f);
                    scaling.SetScale(scale);
                    scaling[3].w = 1.0f;
                    position = translation;
                    transform = scaling * transform;
                    translation = position;
                    break;
                }
                case 4:
                case 5:
                case 6: {
                    VuMtxRotateVec(scale, first, transform);
                    length = VuVecLength(scale) * Scale;
                    movement = delta.DotPc(second) + delta.DotPc(first);
                    if (movement == 0.0f) {
                        continue;
                    }
                    VuMtxInvRotateVec(transform, first, first);
                    VuVecNormalise(first, first);
                    length = (movement + length) / length;
                    movement = length - 1.0f;
                    scale = first * movement + second * movement + VuVec(1.0f, 1.0f, 1.0f, 1.0f);
                    scaling.SetScale(scale);
                    scaling[3].w = 1.0f;
                    position = translation;
                    transform = scaling * transform;
                    translation = position;
                    break;
                }
                case 7: {
                    movement = input.Get(1) - input.Get(0) + input.Get(2);
                    if (movement == 0.0f) {
                        continue;
                    }
                    movement = movement * 0.005f;
                    scale = VuVec(movement, movement, movement, 1.0f) + VuVec(1.0f, 1.0f, 1.0f, 1.0f);
                    scaling.SetScale(scale);
                    scaling[3].w = 1.0f;
                    position = translation;
                    transform = scaling * transform;
                    translation = position;
                    break;
                }
                default:
                    continue;
            }
            entry->item.SetAttributeData(0x20, EdType_VuMtx, &transform, 0);
        }
        return axis != 0;
    }
    return 0;
}

void EdManScale::Render(ClassObjectList &objects) {
    VuVec position;
    VuMtx transform;
    if (objects.count > 2) {
        EdManipulator::Render(objects);
    }
    if (objects.GetAveragePosition(position)) {
        objects.First()->item.GetAttributeData(0x20, EdType_VuMtx, &transform, 0);
        DrawAxis(position, &transform);
    }
}

/* Average position of the objects that have one; returns how many had. */
/* Registers the "Placeable" base class every placeable object type shares:
 * LED file, attributes, name, parameters and transform. */
void PlaceableHelper::Initialise() {
    EdClass *object_class = theRegistry.RegisterClass("Placeable", NULL, 0);
    EdRefPlaceable *reference =
        new EdRefPlaceable("Short", "LEDFile", EDREF_PLACEABLE_LEDFILE, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_LED_FILE, NULL);
    object_class->AddType(reference);
    reference = new EdRefPlaceable("Int", "Attributes", EDREF_PLACEABLE_ATTRIBUTES, 0, EDREF_ATTR_FLAGS, NULL);
    object_class->AddType(reference);
    reference = new EdRefPlaceable("String", "Name", EDREF_PLACEABLE_NAME, 250, 2, new EdStringControl);
    object_class->AddType(reference);
    reference = new EdRefPlaceable("String", "Params", EDREF_PLACEABLE_PARAMS, 250, 0, new EdStringControl);
    object_class->AddType(reference);
    reference = new EdRefPlaceable("VuMtx", "Mtx", 0x80000006, 0, EDREF_ATTR_SCALE | EDREF_ATTR_ROTATION | EDREF_ATTR_POSITION,
                                   new EdMatrixControl);
    object_class->AddType(reference);
}

void EdRefPlaceable::GetMemberData(void *object, i32 requested_type, void *data, i32 data_size) const {
    Placeable *placeable = static_cast<Placeable *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_PLACEABLE_LEDFILE:
            *static_cast<i16 *>(data) = placeable->GetLedFile();
            break;
        case EDREF_PLACEABLE_ATTRIBUTES:
            *static_cast<i32 *>(data) = placeable->GetAttributes();
            break;
        case EDREF_PLACEABLE_NAME: {
            const char *object_name = placeable->GetName();
            if (object_name != NULL) {
                NuStrNCpy(static_cast<char *>(data), object_name, data_size);
            } else {
                NuStrNCpy(static_cast<char *>(data), "", data_size);
            }
            break;
        }
        case EDREF_PLACEABLE_PARAMS: {
            /* Tests the reference's own name, not the parameter text. */
            const char *params = placeable->GetParams();
            if (name != NULL) {
                NuStrNCpy(static_cast<char *>(data), params, data_size);
            } else {
                NuStrNCpy(static_cast<char *>(data), "", data_size);
            }
            break;
        }
        case 0x80000006: {
            const VuMtx *matrix = placeable->GetCurrentTransform();
            if (matrix != NULL) {
                static_cast<VuMtx *>(data)->matrix = matrix->matrix;
            }
            break;
        }
        case 0x80000007:
            *static_cast<f32 *>(data) = placeable->GetRadius();
            break;
    }
}

void EdRefPlaceable::SetMemberData(void *object, i32 requested_type, void *data, i32, i16 *) const {
    Placeable *placeable = static_cast<Placeable *>(object);
    CheckType(requested_type);
    switch (member_offset) {
        case EDREF_PLACEABLE_LEDFILE:
            placeable->SetLedFile(*static_cast<i16 *>(data));
            break;
        case EDREF_PLACEABLE_ATTRIBUTES:
            placeable->SetAttributes(*static_cast<i32 *>(data));
            break;
        case EDREF_PLACEABLE_NAME:
            if (NuStrLen(static_cast<char *>(data)) > 0) {
                placeable->SetName(static_cast<char *>(data));
            } else {
                placeable->SetName(NULL);
            }
            break;
        case EDREF_PLACEABLE_PARAMS:
            if (NuStrLen(static_cast<char *>(data)) > 0) {
                placeable->SetParams(static_cast<char *>(data));
            } else {
                placeable->SetParams(NULL);
            }
            break;
        case 0x80000006:
            placeable->SetInitialTransform(static_cast<VuMtx *>(data));
            placeable->SetCurrentTransform(static_cast<VuMtx *>(data));
            break;
    }
}

/* Accepts a typed name only when a placeable has it. */
void PlaceableNameControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdStringControl *control = static_cast<EdStringControl *>(item->data_ptr);
    for (Placeable *object = (Placeable *)thePlaceableHelper.GetNextObject(NULL); object != NULL;
         object = (Placeable *)thePlaceableHelper.GetNextObject(object)) {
        if (NuStrICmp(reinterpret_cast<edui_prop_s *>(item)->property_text, (char *)object->GetName()) == 0) {
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), (char *)object->GetName());
            control->SetVal(object->GetName());
            return;
        }
    }
}

i32 SceneObjectHelper::GetNumObjects() {
    return owned.Count() + scene_object_count;
}

/* Scene objects of every loaded scene that pass the name filter, then the
 * editor-owned instances. */
void *SceneObjectHelper::GetNextObject(void *object) {
    if (object == NULL) {
        iteration_object_index = 0;
        iteration_scene_index = 0;
    } else {
        iteration_object_index++;
    }
    while (iteration_scene_index < 10) {
        while (iteration_object_index < scene_counts[iteration_scene_index]) {
            if (scenes[iteration_scene_index][iteration_object_index].hidden == 0) {
                if (scene_filter[0] == 0 ||
                    NuStrIStr((char *)scenes[iteration_scene_index][iteration_object_index].GetName(), scene_filter) == NULL) {
                    return &scenes[iteration_scene_index][iteration_object_index];
                }
            }
            iteration_object_index++;
        }
        iteration_scene_index++;
        iteration_object_index = 0;
    }
    if (object != NULL) {
        if (static_cast<SceneObject *>(object)->IsEditorOwned() == 0) {
            return owned.First();
        }
        return static_cast<SceneInstance *>(object)->next;
    }
    return NULL;
}

void *SceneObjectHelper::CreateObject(void *, i32, i32) {
    SceneInstance *object = new SceneInstance;
    if (object != NULL) {
        owned.InsertAfter(object, NULL);
        object->SetName("object");
    }
    return object;
}

void SceneObjectHelper::DestroyObject(void *object, i32) {
    SceneInstance *instance = static_cast<SceneInstance *>(object);
    theLevelEditor.SetDestroyingObjects(1);
    if (instance->IsEditorOwned() == 0) {
        return;
    }
    owned.Remove(instance);
    delete instance;
}

void PlaceableNameControl::cbSelectObject(eduimenu_s *, eduiitem_s *item, u32) {
    if (edObjectNameControl != NULL) {
        Placeable *object = static_cast<Placeable *>(item->data_ptr);
        const char *name = object != NULL ? object->GetName() : "None";
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(edObjectNameControl->item), (char *)name);
        edObjectNameControl->SetVal(name);
    }
}

/* Opens a menu of every placeable, with the current name selected. */
void PlaceableNameControl::cbButton(eduimenu_s *parent, eduiitem_s *item, u32) {
    edObjectNameControl = static_cast<EdStringControl *>(item->data_ptr);
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    char value[128];
    edObjectNameControl->GetVal(value, sizeof(value));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, item->colours, 0, 0, cbSelectObject, "None"));
    for (Placeable *object = (Placeable *)thePlaceableHelper.GetNextObject(NULL); object != NULL;
         object = (Placeable *)thePlaceableHelper.GetNextObject(object)) {
        eduiMenuAddItem(menu, eduiItemSelCreate((u32)object, item->colours, 0, 0, cbSelectObject, (char *)object->GetName()));
        if (NuStrICmp(value, (char *)object->GetName()) == 0) {
            menu->selected = edui_last_item;
        }
    }
    menu->flags |= EDUI_MENU_FIXED;
    eduiMenuAttach(parent, menu);
    eduiMenuFitWidth(menu, 5);
    reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
}

/* While the pick input is held the hovered object is highlighted green when
 * it is a placeable (red otherwise); pressing select takes its name. */
void PlaceableNameControl::Process(EdInputContext &input) {
    if (input.GetHold(22) != 0.0f) {
        ClassObject object = theClassEditor.CurrentObject();
        if (thePlaceableHelper.IsEditorObject(object)) {
            theClassEditor.SetSphereColour(0xff008000);
            if (input.GetPress(25) != 0.0f) {
                SetVal(static_cast<Placeable *>(object.object)->GetName());
            }
        } else {
            theClassEditor.SetSphereColour(0xff000080);
        }
    }
}

void PlaceableNameControl::Render() {
}

/* Deletes the controls of the menu's items with the menu. */
void PropertyMenu::Destroy() {
    eduicbMenuCloseAllexpanders(menu);
    if (menu != NULL) {
        for (eduiitem_s *item = menu->first; item != NULL; item = item->next) {
            delete static_cast<EdControl *>(item->data_ptr);
        }
    }
    eduiMenuDestroy(menu);
}

i32 PropertyMenu::ContainsObject(ClassObject &object) {
    for (i32 i = 0; i < object_count; i++) {
        if (object.object == objects[i].object && object.reference == objects[i].reference) {
            return 1;
        }
    }
    return 0;
}

i32 PropertyMenu::ContainsObject(void *object) {
    for (i32 i = 0; i < object_count; i++) {
        if (object == objects[i].object) {
            return 1;
        }
    }
    return 0;
}

void PropertyMenu::AddObject(ClassObject &object) {
    if (object_count < 8) {
        objects[object_count++] = object;
    }
}

void PropertyMenu::ClearObjecs() {
    object_count = 0;
}

void PropertyMenu::SelectAttr(i32 selected) {
    for (eduiitem_s *item = menu->first; item != NULL; item = item->next) {
        EdControl *control = static_cast<EdControl *>(item->data_ptr);
        if (control != NULL) {
            control->SetMenuItemAttr(selected, item, &thePropertyTool.selected_attr, &thePropertyTool.unselected_attr);
        }
    }
}

void PropertyTool::Initialise(variptr_u &, variptr_u &, i32) {
}

void PropertyTool::RefreshMenuControls(PropertyMenu *property_menu) {
    eduiitem_s *item = property_menu->menu->first_visible;
    NuFntSet(EdLevelFnt);
    NuFntScale(EdLevelFntScale, EdLevelFntScale);
    for (; item != NULL; item = item->next) {
        EdControl *control = static_cast<EdControl *>(item->data_ptr);
        if (control != NULL) {
            control->Refresh();
        }
        if (item == property_menu->menu->last_visible) {
            break;
        }
    }
}

eduimenu_s *PropertyTool::GetNextDefaultActiveMenu(eduimenu_s *menu) {
    if (menu == NULL) {
        return edLevelActiveMenu;
    }
    if (menu == edLevelActiveMenu) {
        return edLevelPinnedMenu;
    }
    if (menu == edLevelPinnedMenu) {
        return NULL;
    }
    return NULL;
}

eduimenu_s *GetMenuActiveChild(eduimenu_s *menu) {
    if (menu == NULL) {
        return NULL;
    }
    if (menu->child != NULL) {
        return GetMenuActiveChild(menu->child);
    }
    return menu;
}

PropertyMenuMetrics PropertyTool::ediGetMenuStartMetrics() {
    return menu_startmetrics;
}

/* Remembers where the menu is, falling back to 20, 5 off screen. */
void PropertyTool::ediMenuStoreMetrics(eduimenu_s *menu) {
    menu_startmetrics.x = menu->x > 0 ? menu->x : 20;
    menu_startmetrics.y = menu->y > 0 ? menu->y : 5;
    menu_startmetrics.width = menu->width;
    menu_startmetrics.height = menu->height;
}

void PropertyTool::ediMenuRetrieveMetrics(eduimenu_s *menu) {
    menu->x = menu_startmetrics.x;
    menu->y = menu_startmetrics.y;
    menu->width = menu_startmetrics.width;
    menu->height = menu_startmetrics.height;
}

void SerialiseVuVec(EdStream &stream, void *data, i32) {
    stream.SerialiseBuffer(data, 4, 3);
}

void SerialiseVuMtx(EdStream &stream, void *data, i32) {
    stream.SerialiseBuffer(data, 4, 16);
}

void SerialiseNuVec(EdStream &stream, void *data, i32) {
    stream.SerialiseBuffer(data, 4, 3);
}

void SerialiseNuMtx(EdStream &stream, void *data, i32) {
    stream.SerialiseBuffer(data, 4, 16);
}

void SerialiseString(EdStream &stream, void *data, i32 count) {
    stream.SerialiseString(static_cast<char *>(data), count);
}

void SerialiseStringAddr(EdStream &stream, void *data, i32 count) {
    stream.SerialiseString(static_cast<char **>(data), count);
}

void SerialiseColour3(EdStream &stream, void *data, i32) {
    stream.SerialiseBuffer(data, 4, 3);
}

/* Writes a special's name, or reads one back and looks it up in every
 * loaded scene. */
void SerialiseNuHSpecial(EdStream &stream, void *data, i32) {
    nuhspecial_s *special = static_cast<nuhspecial_s *>(data);
    if (stream.mode == 2) {
        char *name = NuSpecialGetName(special);
        stream.SerialiseString(name, 0);
    }
    if (stream.mode == 1) {
        char name[128];
        stream.SerialiseString(name, 128);
        NuSpecialFind(NULL, special, name, 0);
        for (i32 index = 0; index < theLevelEditor.GetResetPending(); index++) {
            if (NuSpecialFind(theLevelEditor.GetScene(index), special, name, 0)) {
                break;
            }
        }
    }
}

/* Returns the next object after current that the filter accepts. */
void *EdClassInterface::GetNextObject(void *current, i32 (*filter)(void *)) {
    void *next = GetNextObject(current);
    while (next != NULL && filter(next) == 0) {
        next = GetNextObject(next);
    }
    return next;
}

void *EdRef::GetMemberObject(void *object) const {
    void *member = static_cast<u8 *>(object) + member_offset;
    if (member != NULL) {
        if (attributes & EDREF_ATTR_POINTER) {
            return *static_cast<void **>(member);
        }
        return member;
    }
    return NULL;
}

/* Attribute-tagged access: 8 asks a matrix member for its translation and 0x100
 * reads a short-sized member. */
i32 EdRef::GetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size) {
    if (attributes & attribute) {
        if ((attribute & 8) && type_id == EdType_VuMtx) {
            __declspec(align(16)) NUMTX matrix;
            GetMemberData(object, EdType_VuMtx, &matrix, 0);
            PCByteCopy(data, &matrix.m30, sizeof(VuVec));
            return 1;
        }
        if (attribute & 0x100) {
            i16 value;
            GetMemberData(object, EdType_Short, &value, 0);
            PCByteCopy(data, &value, sizeof(i16));
            return 1;
        }
        GetMemberData(object, requested_type, data, data_size);
        return 1;
    }
    return 0;
}

i32 EdRef::SetAttributeData(void *object, i32 attribute, i32 requested_type, void *data, i32 data_size) {
    if (!(attributes & attribute)) {
        return 0;
    }
    if ((attribute & 8) && type_id == EdType_VuMtx) {
        __declspec(align(16)) NUMTX matrix;
        GetMemberData(object, EdType_VuMtx, &matrix, 0);
        PCByteCopy(&matrix.m30, data, sizeof(VuVec));
        SetMemberData(object, EdType_VuMtx, &matrix, 0, NULL);
        return 1;
    }
    if (attribute & 0x100) {
        SetMemberData(object, EdType_Short, &data, sizeof(i16), NULL);
        return 0;
    }
    SetMemberData(object, requested_type, data, data_size, NULL);
    return 1;
}

void EdRegistry::Initialise(VARIPTR &buffer, VARIPTR &, i32 max_classes, i32 max_types, i32 max_mappings, i32 max_notifiers) {
    type_capacity = max_types;
    class_capacity = max_classes;
    mapping_capacity = max_mappings;
    notifier_capacity = max_notifiers;
    type_count = 0;
    class_count = 0;
    object_count = 0;
    notifier_count = 0;
    types = reinterpret_cast<EdType *>((buffer.addr + 15) & ~15);
    buffer.addr = (buffer.addr + 15) & ~15;
    buffer.addr += sizeof(EdType) * type_capacity;
    memset(types, 0, sizeof(EdType) * type_capacity);
    classes = reinterpret_cast<EdClass *>((buffer.addr + 15) & ~15);
    buffer.addr = (buffer.addr + 15) & ~15;
    buffer.addr += sizeof(EdClass) * class_capacity;
    memset(classes, 0, sizeof(EdClass) * class_capacity);
    mappings = reinterpret_cast<NameMapping *>((buffer.addr + 15) & ~15);
    buffer.addr = (buffer.addr + 15) & ~15;
    buffer.addr += sizeof(NameMapping) * mapping_capacity;
    memset(mappings, 0, sizeof(NameMapping) * mapping_capacity);
    notifiers = reinterpret_cast<EdObjectNotifier **>((buffer.addr + 15) & ~15);
    buffer.addr = (buffer.addr + 15) & ~15;
    buffer.addr += sizeof(EdObjectNotifier *) * notifier_capacity;
    memset(notifiers, 0, sizeof(EdObjectNotifier *) * notifier_capacity);
    initialised = 1;
}

void EdRegistry::Flush() {
    type_count = 0;
    class_count = 0;
    object_count = 0;
}

/* Serialises one object's members as described by its own class. */
/* Whether a class belongs in the stream: state streams leave out NOT_IN_STATE classes, file streams NOT_IN_FILE
 * ones. */
static i32 EdStreamIncludesClass(EdStream &stream, EdClass *object_class) {
    i32 result = 1;
    if (stream.flags & EDSTREAM_STATE) {
        if (object_class->flags & EDREF_ATTR_NOT_IN_STATE) {
            result = 0;
        }
    } else if (object_class->flags & EDREF_ATTR_NOT_IN_FILE) {
        result = 0;
    }
    return result;
}

i32 EdRegistry::RegisterType(char *name, i32 size, void (*serialise)(EdStream &, void *, i32)) {
    i32 index = type_count++;
    EdType *type = &types[index];
    type->name = name;
    type->size = size;
    type->serialise = serialise;
    return index;
}

EdClass *EdRegistry::RegisterClass(char *name, EdClassInterface *object_interface, i32 flags) {
    i32 index = class_count++;
    EdClass *object_class = &classes[index];
    object_class->name = name;
    object_class->object_interface = object_interface;
    object_class->flags = flags;
    if (object_interface != NULL) {
        object_interface->object_class = object_class;
    }
    return object_class;
}

i32 EdRegistry::AddMapping(char *source, char *destination) {
    NameMapping *mapping = &mappings[object_count++];
    mapping->source = source;
    mapping->destination = destination;
    return 1;
}

char *EdRegistry::MapName(char *name) {
    for (i32 index = 0; index < object_count; index++) {
        if (NuStrICmp(mappings[index].source, name) == 0) {
            return mappings[index].destination;
        }
    }
    return name;
}

i32 EdRegistry::GetTypeId(char *name) {
    for (i32 index = 0; index < type_count; index++) {
        if (NuStrICmp(types[index].name, name) == 0) {
            return index;
        }
    }
    return -1;
}

EdType *EdRegistry::GetType(char *name) {
    for (i32 index = 0; index < type_count; index++) {
        if (NuStrICmp(types[index].name, name) == 0) {
            return &types[index];
        }
    }
    return NULL;
}

EdType *EdRegistry::GetType(i32 index) {
    if (index < 0 || index >= type_count) {
        return NULL;
    }
    return &types[index];
}

i32 EdRegistry::GetClassId(char *name) {
    for (i32 index = 0; index < class_count; index++) {
        if (NuStrICmp(classes[index].name, name) == 0) {
            return index;
        }
    }
    return -1;
}

i32 EdRegistry::GetClassId(EdClass *object_class) {
    return object_class - classes;
}

EdClass *EdRegistry::GetClass(char *name) {
    for (i32 index = 0; index < class_count; index++) {
        if (NuStrICmp(classes[index].name, name) == 0) {
            return &classes[index];
        }
    }
    return NULL;
}

EdClass *EdRegistry::GetClass(i32 index) {
    if (index < 0 || index >= class_count) {
        return NULL;
    }
    return &classes[index];
}

void EdRegistry::ClassIFaceProcess(i32 class_id, void *object, EdInputContext &context) {
    EdClass *object_class = GetClass(class_id);
    if (object_class != NULL && object_class->object_interface != NULL) {
        object_class->object_interface->Process(object, context);
    }
}

void EdRegistry::ClassIFaceProcess(EdClass *object_class, void *object, EdInputContext &context) {
    if (object_class != NULL && object_class->object_interface != NULL) {
        object_class->object_interface->Process(object, context);
    }
}

void EdRegistry::ClassIFaceRender(i32 class_id, void *object, i32 flags) {
    EdClass *object_class = GetClass(class_id);
    if (object_class != NULL && object_class->object_interface != NULL) {
        object_class->object_interface->Render(object, flags);
    }
}

void EdRegistry::ClassIFaceRender(EdClass *object_class, void *object, i32 flags) {
    if (object_class != NULL && object_class->object_interface != NULL) {
        object_class->object_interface->Render(object, flags);
    }
}

void EdRegistry::AddObjectNotifier(EdObjectNotifier *notifier) {
    if (notifier_count < notifier_capacity) {
        notifiers[notifier_count++] = notifier;
    }
}

void EdRegistry::NotifyCreateObject(void *object, EdClass *object_class, void *source, i32 index, i32 context, i32 flags) {
    for (i32 i = 0; i < notifier_count; i++) {
        notifiers[i]->NotifyCreateObject(object, object_class, source, index, context, flags);
    }
}

void EdRegistry::NotifyDestroyObject(void *object, EdClass *object_class, i32 index, i32 flags) {
    for (i32 i = 0; i < notifier_count; i++) {
        notifiers[i]->NotifyDestroyObject(object, object_class, index, flags);
    }
}

void EdRegistry::NotifyDefunctObject(void *object, EdClass *object_class, i32 flags) {
    for (i32 i = 0; i < notifier_count; i++) {
        notifiers[i]->NotifyDefunctObject(object, object_class, flags);
    }
}

void EdRegistry::NotifyReviveObject(void *object, EdClass *object_class, i32 flags) {
    for (i32 i = 0; i < notifier_count; i++) {
        notifiers[i]->NotifyReviveObject(object, object_class, flags);
    }
}

/* The same for a member; a file stream also leaves out class members whose class the mapping drops. */
static i32 EdStreamIncludesMember(EdStream &stream, EdRef *member, i32 *class_mapping) {
    i32 result = 1;
    if (stream.flags & EDSTREAM_STATE) {
        if (member->attributes & EDREF_ATTR_NOT_IN_STATE) {
            result = 0;
        }
    } else {
        if (member->attributes & EDREF_ATTR_NOT_IN_FILE) {
            result = 0;
        }
        if ((member->attributes & EDREF_ATTR_CLASS) && class_mapping != NULL && class_mapping[member->type_id] == -1) {
            result = 0;
        }
    }
    return result;
}

EditorSettings::EditorSettings() {
    cursor_radius = 1.0f;
    snap_terrain = 1;
}

void EditorSettings::AddMenuItems(eduimenu_s *menu) {
    eduiMenuAddItem(menu, eduiItemSliderCreate((u32)&cursor_radius, &EdLevelAttr, 0, cbEdLevelSetSliderFloat, 1.0f, 50.0f, cursor_radius,
                                               "Cursor Radius"));
    eduiMenuAddItem(menu, eduiItemCheckCreate((size_t)&snap_terrain, &EdLevelAttr, snap_terrain, 0, cbEdLevelToggleInt, "Snap Terrain"));
    edui_last_item->highlighted = snap_terrain & 1;
}

i32 SpecialObject::Exists() const {
    return NuSpecialExistsFn(&special);
}

const char *SpecialObject::GetName() const {
    return NuSpecialGetName(&special);
}

i32 SpecialObject::GetNumMtls() const {
    return NuSpecialNumMtls(&special);
}

NUMTL *SpecialObject::GetMtl(i32 index) const {
    return NuSpecialGetMtl(&special, index);
}

i32 SpecialObject::GetVisibility() const {
    return NuSpecialGetVisibilityFn(&special);
}

void SpecialObject::SetVisibility(i32 visible) {
    NuSpecialSetVisibility(&special, visible);
}

i32 SpecialObject::GetCollision() const {
    return NuSpecialGetCollision(&special) != 0;
}

void SpecialObject::SetCollision(i32 enabled) {
    NuSpecialSetCollision(&special, enabled);
}

f32 SpecialObject::GetRadius() const {
    f32 radius = 1.0f;
    NUVEC centre;
    if (NuSpecialExistsFn(&special)) {
        NuSpecialGetRadius(&special, &centre, &radius);
    }
    return radius;
}

const VuMtx *SpecialObject::GetInitialTransform() const {
    return (const VuMtx *)NuSpecialGetMtx(&special);
}

void SpecialObject::SetInitialTransform(const VuMtx *matrix) {
    NuSpecialSetMtx(&special, &matrix->matrix);
}

const VuMtx *SpecialObject::GetCurrentTransform() const {
    return (const VuMtx *)NuSpecialGetDrawMtx(&special);
}

void SpecialObject::SetCurrentTransform(const VuMtx *matrix) {
    NuSpecialSetDrawMtx(&special, const_cast<NUMTX *>(&matrix->matrix));
}

const VuVec *SpecialObject::GetInitialPosition() const {
    return (const VuVec *)NuSpecialGetPos(&special);
}

void SpecialObject::SetInitialPosition(const VuVec *) {
}

const VuVec *SpecialObject::GetCurrentPosition() const {
    return (const VuVec *)NuSpecialGetDrawPos(&special);
}

void SpecialObject::SetCurrentPosition(const VuVec *position) {
    NuSpecialSetDrawPos(&special, const_cast<NUVEC *>(&position->xyz));
}

void SpecialObject::Render(const VuMtx *matrix) const {
    if (matrix != NULL) {
        NuSpecialDrawAt(&special, const_cast<NUMTX *>(&matrix->matrix));
    } else {
        NuSpecialDrawAt(&special, NuSpecialGetDrawMtx(&special));
    }
}

i32 SceneInstance::GetVisibility() const {
    return visibility;
}

void SceneInstance::SetVisibility(i32 visible) {
    visibility = visible;
}

const VuMtx *SceneInstance::GetInitialTransform() const {
    return &initial_transform;
}

void SceneInstance::SetInitialTransform(const VuMtx *matrix) {
    VuMtxCopy(initial_transform, *matrix);
}

const VuMtx *SceneInstance::GetCurrentTransform() const {
    return &current_transform;
}

void SceneInstance::SetCurrentTransform(const VuMtx *matrix) {
    VuMtxCopy(current_transform, *matrix);
}

const VuVec *SceneInstance::GetInitialPosition() const {
    return (const VuVec *)&initial_transform.matrix.m30;
}

/* The current translation is written here too. */
void SceneInstance::SetInitialPosition(const VuVec *position) {
    current_transform.matrix.m30 = position->x;
    current_transform.matrix.m31 = position->y;
    current_transform.matrix.m32 = position->z;
    current_transform.matrix.m33 = position->w;
}

const VuVec *SceneInstance::GetCurrentPosition() const {
    return (const VuVec *)&current_transform.matrix.m30;
}

void SceneInstance::SetCurrentPosition(const VuVec *position) {
    current_transform.matrix.m30 = position->x;
    current_transform.matrix.m31 = position->y;
    current_transform.matrix.m32 = position->z;
    current_transform.matrix.m33 = position->w;
}

void SceneInstance::Render(const VuMtx *) const {
    NuSpecialDrawAt(&special, const_cast<NUMTX *>(&current_transform.matrix));
}

void SceneObjectHelper::ClearLevel(i32 level) {
    SceneObject *object = static_cast<SceneObject *>(GetNextObject(NULL));
    while (object != NULL) {
        SceneObject *next_object = static_cast<SceneObject *>(GetNextObject(object));
        if (object->led_file == level) {
            DestroyObject(object, 0);
        }
        object = next_object;
    }
    for (i32 i = 0; i < 10; i++) {
        if (level == i) {
            scenes[i] = NULL;
            scene_counts[i] = 0;
            return;
        }
    }
}

void SceneObjectHelper::PostLoadInitialisation(MemoryBuffer *, MemoryBuffer *) {
}

void SceneObjectHelper::UpdateLists(MemoryBuffer *first, MemoryBuffer *second) {
    PreLoadInitialisation(first, second);
}

void SceneObjectHelper::cbEdSceneObjectShowHiddenSolid(eduimenu_s *, eduiitem_s *item, u32) {
    theSceneObjectHelper.show_hidden_solid ^= 1;
    item->highlighted = theSceneObjectHelper.show_hidden_solid;
}

void SceneObjectHelper::cbEdSceneObjectShowHiddenWire(eduimenu_s *, eduiitem_s *item, u32) {
    theSceneObjectHelper.show_hidden_wire ^= 1;
    item->highlighted = theSceneObjectHelper.show_hidden_wire;
}

void SceneObjectHelper::cbEdSceneObjectShowOwnedObjects(eduimenu_s *, eduiitem_s *item, u32) {
    theSceneObjectHelper.show_owned_objects ^= 1;
    item->highlighted = theSceneObjectHelper.show_owned_objects;
}

void SceneObjectHelper::AddMenuItems(eduimenu_s *menu) {
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    eduiMenuAddItem(menu, eduiItemCheckCreate(0, &EdLevelAttr, show_hidden_solid, 0, cbEdSceneObjectShowHiddenSolid, "Show Hidden Solid"));
    eduiMenuAddItem(menu, eduiItemCheckCreate(0, &EdLevelAttr, show_hidden_wire, 0, cbEdSceneObjectShowHiddenWire, "Show Hidden Wire"));
    eduiMenuAddItem(menu, eduiItemCheckCreate(0, &EdLevelAttr, show_owned_objects, 0, cbEdSceneObjectShowOwnedObjects, "Show Owned Obj"));
}

void SceneObjectHelper::SetSceneFilter(char *filter) {
    if (filter != NULL) {
        NuStrCpy(scene_filter, filter);
    }
}

/* Placeables that are scene objects. */
static i32 SpecialObjectFilter(void *object) {
    return theSceneObjectHelper.OwnsObject(static_cast<Placeable *>(object));
}

EdSpecialObjectControl::EdSpecialObjectControl() {
    highlighted_object = NULL;
}

void EdSpecialObjectControl::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(EdSpecialObjectControl));
}

EdSpecialObjectControl::~EdSpecialObjectControl() {
}

void EdSpecialObjectControl::cbChanged(eduimenu_s *, eduiitem_s *item, u32) {
    EdSpecialObjectControl *control = static_cast<EdSpecialObjectControl *>(item->data_ptr);
    nuhspecial_s selected;
    NuSpecialClear(&selected);
    for (Placeable *object = (Placeable *)thePlaceableHelper.GetNextObject(NULL, SpecialObjectFilter); object != NULL;
         object = (Placeable *)thePlaceableHelper.GetNextObject(object, SpecialObjectFilter)) {
        if (NuStrICmp(reinterpret_cast<edui_prop_s *>(item)->property_text, (char *)object->GetName()) == 0) {
            selected = *static_cast<SpecialObject *>(object)->GetNuHSpecial();
            break;
        }
    }
    if (NuSpecialExistsFn(&selected) != 0) {
        eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(item), NuSpecialGetName(&selected));
        control->SetVal(selected);
    }
}

extern "C" i32 dat_02973af8[3] = {0};
static EdSpecialObjectControl *active_special_object_control;

/* Item data -1 is the "None" entry. */
void EdSpecialObjectControl::cbSelectObject(eduimenu_s *, eduiitem_s *item, u32) {
    if (active_special_object_control == NULL) {
        return;
    }
    SpecialObject *object = static_cast<SpecialObject *>(item->data_ptr);
    if (object != (SpecialObject *)-1) {
        char *name = NuSpecialGetName(&object->special);
        if (name != NULL) {
            eduiItemPropSetText(reinterpret_cast<edui_prop_s *>(active_special_object_control->item), name);
        }
        active_special_object_control->SetVal(object->special);
    } else {
        nuhspecial_s cleared;
        NuSpecialClear(&cleared);
        active_special_object_control->SetVal(cleared);
    }
}

void EdSpecialObjectControl::cbButton(eduimenu_s *parent, eduiitem_s *item, u32) {
    active_special_object_control = static_cast<EdSpecialObjectControl *>(item->data_ptr);
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    nuhspecial_s selected;
    active_special_object_control->GetVal(selected);
    eduiMenuAddItem(menu, eduiItemSelCreate((u32)-1, item->colours, 0, 0, cbSelectObject, "None"));
    Placeable *object = (Placeable *)thePlaceableHelper.GetNextObject(NULL, SpecialObjectFilter);
    while (object != NULL) {
        SpecialObject *special_object = static_cast<SpecialObject *>(object);
        eduiMenuAddItem(menu, eduiItemSelCreate((u32)object, item->colours, 0, 0, cbSelectObject, (char *)object->GetName()));
        object = (Placeable *)thePlaceableHelper.GetNextObject(object, SpecialObjectFilter);
        if (NuSpecialCompare(&special_object->special, &selected) != 0) {
            menu->selected = edui_last_item;
        }
    }
    eduiMenuSortItemsByTxt(menu);
    menu->flags |= EDUI_MENU_FIXED;
    eduiMenuAttach(parent, menu);
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 30);
    reinterpret_cast<edui_prop_s *>(item)->button_held = 0;
}

void EdSpecialObjectControl::Process(EdInputContext &) {
}

/* Marks the highlighted object with a wire sphere. */
void EdSpecialObjectControl::Render() {
    if (highlighted_object != NULL) {
        VuVec position;
        position.xyz = highlighted_object->GetInitialPosition()->xyz;
        f32 radius = highlighted_object->GetRadius();
        EdDrawBegin(0);
        EdDrawLineSphere(&position.xyz, radius, 1.0f, 0x80808080);
        EdDrawEnd();
    }
}

/* Length of a cubic Bezier segment: the chord once the de Casteljau midpoint
 * lies within BezierLineTolerance of it, otherwise the sum of both halves. */
f32 BezierLineLength(VuVec &start, VuVec &first_control, VuVec &end, VuVec &second_control) {
    VuVec points[6];
    points[0] = (first_control + second_control) * 0.5f;
    points[1] = (start + first_control) * 0.5f;
    points[2] = (end + second_control) * 0.5f;
    points[3] = (points[1] + points[0]) * 0.5f;
    points[4] = (points[0] + points[2]) * 0.5f;
    points[5] = (points[3] + points[4]) * 0.5f;
    VuVec error = (start + end) * 0.5f - points[5];
    f32 length = NuFsqrt(error.x * error.x + error.y * error.y + error.z * error.z);
    if (!(length < BezierLineTolerance) && bezierline_depth < BezierLineMaxDepth) {
        bezierline_depth++;
        length = BezierLineLength(start, points[1], points[5], points[3]);
        length += BezierLineLength(points[5], points[4], end, points[2]);
        bezierline_depth--;
    } else {
        VuVec chord = start - end;
        length = NuFsqrt(chord.x * chord.x + chord.y * chord.y + chord.z * chord.z);
    }
    return length;
}

/* Length of the segment from its start to parameter t. */
f32 BezierLineLength(VuVec &start, VuVec &first_control, VuVec &end, VuVec &second_control, f32 t) {
    VuVec points[6];
    VuVecCopy(points[0], first_control * t + second_control * (1.0f - t));
    VuVecCopy(points[1], start * t + first_control * (1.0f - t));
    VuVecCopy(points[2], second_control * t + end * (1.0f - t));
    VuVecCopy(points[3], points[1] * t + points[0] * (1.0f - t));
    VuVecCopy(points[4], points[0] * t + points[2] * (1.0f - t));
    VuVecCopy(points[5], points[3] * t + points[4] * (1.0f - t));
    return BezierLineLength(start, points[1], points[5], points[3]);
}

/* Binary search along the segment for the point distance along it. */
i32 BezierLinePos(VuVec &result, VuVec &start, VuVec &first_control, VuVec &end, VuVec &second_control, f32 distance) {
    f32 t = 0.5f;
    f32 step = 0.25f;
    VuVec points[6];
    for (i32 count = 0; count < 256; count++) {
        VuVecCopy(points[0], first_control * t + second_control * (1.0f - t));
        VuVecCopy(points[1], start * t + first_control * (1.0f - t));
        VuVecCopy(points[2], second_control * t + end * (1.0f - t));
        VuVecCopy(points[3], points[1] * t + points[0] * (1.0f - t));
        VuVecCopy(points[4], points[0] * t + points[2] * (1.0f - t));
        VuVecCopy(points[5], points[3] * t + points[4] * (1.0f - t));
        points[5].w = 1.0f;
        f32 length = BezierLineLength(start, points[1], points[5], points[3]);
        f32 difference = distance - length;
        if (difference < 0.0f) {
            difference = -difference;
        }
        if (!(difference > BezierLineTolerance)) {
            break;
        }
        if (distance < length) {
            t += step;
        } else {
            t -= step;
        }
        step *= 0.5;
    }
    result.x = points[5].x;
    result.y = points[5].y;
    result.z = points[5].z;
    result.w = points[5].w;
    return 1;
}

/* Point at parameter along on the segment, from the Bernstein weights. */
void BezierLineEval(VuVec &result, VuVec &start, VuVec &first_control, VuVec &end, VuVec &second_control, f32 along) {
    f32 squared = along * along;
    f32 complement = 1.0f - along;
    f32 complement_squared = complement * complement;
    f32 start_weight = complement_squared * complement;
    f32 first_weight = (along * 3.0) * complement_squared;
    f32 second_weight = (3.0 * squared) * complement;
    f32 end_weight = squared * along;
    VuVec point = start * start_weight + first_control * first_weight + second_control * second_weight + end * end_weight;
    result.x = point.x;
    result.y = point.y;
    result.z = point.z;
    result.w = point.w;
}

/* Draws a Bezier segment, subdividing until a piece is short relative to
 * its distance from the camera. */
void DrawBezierLine(VuVec &start, VuVec &start_control, VuVec &end, VuVec &end_control, NUMTL *material, i32 colour) {
    NUVEC *camera_position = &global_camera.mtx.translation;
    VuVec camera;
    camera.xyz = *camera_position;
    VuVec offset = start - camera;
    f32 distance = (offset.x * offset.x + offset.y * offset.y) + offset.z * offset.z;
    VuVec end_offset = end - camera;
    f32 end_distance = (end_offset.x * end_offset.x + end_offset.y * end_offset.y) + end_offset.z * end_offset.z;
    if (end_distance < distance) {
        distance = end_distance;
    }
    if (distance < 5.5f) {
        distance = 5.5f;
    }
    VuVec chord = end - start;
    f32 length_squared = (chord.x * chord.x + chord.y * chord.y) + chord.z * chord.z;
    f64 limit = BezierDrawTolerance * distance;
    if (length_squared > limit && bezierdraw_depth < 16) {
        bezierdraw_depth++;
        VuVec points[6];
        points[0] = (start_control + end_control) * 0.5f;
        points[1] = (start + start_control) * 0.5f;
        points[2] = (end + end_control) * 0.5f;
        points[3] = (points[1] + points[0]) * 0.5f;
        points[4] = (points[0] + points[2]) * 0.5f;
        points[5] = (points[3] + points[4]) * 0.5f;
        DrawBezierLine(start, points[1], points[5], points[3], material, colour);
        DrawBezierLine(points[5], points[4], end, points[2], material, colour);
        bezierdraw_depth--;
        return;
    }
    EdDrawLineSegment(&start.xyz, &end.xyz, colour);
}

SplinePointBlock::~SplinePointBlock() {
    if (points != NULL) {
        theMemoryManager.FreePool(points, capacity * sizeof(VuVec));
    }
}

void SplinePointBlock::operator delete(void *memory) {
    theMemoryManager.FreePool(memory, sizeof(SplinePointBlock));
}

void SplinePointBlock::Draw() {
    for (i32 index = 0; index < point_count; index++) {
        EdDrawLineCross(&points[index].xyz, 0.5f, -1);
    }
}

void SplineHelper::ClearLevel(i32 level) {
    if (level == -1) {
        return;
    }
    SplineObject *next;
    for (SplineObject *spline = (SplineObject *)GetNextObject(NULL); spline != NULL; spline = next) {
        next = (SplineObject *)GetNextObject(spline);
        if (spline->led_file == level) {
            DestroyObject(spline, 0);
        }
    }
}

void SplineHelper::PreLoadInitialisation(MemoryBuffer *, MemoryBuffer *) {
}

void SplineHelper::cbEdSplineAutoGenPoints(eduimenu_s *, eduiitem_s *item, u32) {
    theSplineHelper.auto_generate_points ^= 1;
    item->highlighted = theSplineHelper.auto_generate_points & 1;
}

/* Draws the knot's three handles and the tangent lines. */
void KnotHelper::Render(void *object, i32) {
    SplineKnot *knot = static_cast<SplineKnot *>(object);
    i32 colours[3];
    colours[0] = 0x80808080;
    colours[1] = 0x80800000;
    colours[2] = 0x80000080;
    EdDrawBegin(0);
    VuVec *handles = &knot->position;
    for (i32 index = 0; index < 3; index++) {
        EdDrawLineCircleY(&handles[index], KnotHelperRadius * EdManipulator::Scale, colours[index], 8);
    }
    EdDrawLineSegment(&knot->position.xyz, &knot->in_tangent.xyz, -1);
    EdDrawLineSegment(&knot->position.xyz, &knot->out_tangent.xyz, -1);
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
}

void SplineTool::Initialise(variptr_u &, variptr_u &, i32) {
}

i32 SplineTool::Process(EdInputContext &) {
    return 0;
}

void SplineTool::Render() {
}

EdStream::EdStream() {
    memory_buffer = NULL;
    secondary_buffer = NULL;
    mode = 0;
    swap_endianness = 0;
    flags = 0;
}

EdStream::EdStream(MemoryBuffer *buffer) {
    memory_buffer = buffer;
    secondary_buffer = NULL;
    mode = 0;
    swap_endianness = 0;
    flags = 0;
}

EdStream::EdStream(MemoryBuffer *buffer, MemoryBuffer *secondary) {
    memory_buffer = buffer;
    secondary_buffer = secondary;
    mode = 0;
    swap_endianness = 0;
    flags = 0;
}

i32 EdInputStream::SerialiseString(char **text, i32 count) {
    if (*text != NULL) {
        return SerialiseString(*text, count);
    }
    return SerialiseString(text);
}

i32 EdOutputStream::SerialiseString(char **text) {
    return SerialiseString(*text, 0);
}

i32 EdOutputStream::SerialiseString(char **text, i32) {
    return SerialiseString(*text, 0);
}

i32 EdFileInputStream::Eat(i32 size, i32 count) {
    return (i32)NuFileSeek(file, size * count, 1);
}

i32 EdFileInputStream::SerialiseBuffer(void *data, i32 size, i32 count) {
    i32 result;
    u8 *cursor;
    i32 i;
    result = NuFileRead(file, data, size * count);
    if (swap_endianness && size > 1) {
        cursor = (u8 *)data;
        for (i = 0; i < count; i++) {
            switch (size) {
                case 2:
                    EdFileSwapEndianess16(cursor);
                    break;
                case 4:
                    EdFileSwapEndianess32(cursor);
                    break;
            }
            cursor += size;
        }
    }
    return result;
}

i32 EdFileOutputStream::Eat(i32, i32) {
    return 0;
}

i32 EdFileOutputStream::SerialiseBuffer(void *data, i32 size, i32 count) {
    i32 result;
    u8 *cursor;
    i32 i;
    if (swap_endianness && size > 1) {
        cursor = (u8 *)data;
        for (i = 0; i < count; i++) {
            switch (size) {
                case 2:
                    EdFileSwapEndianess16(cursor);
                    break;
                case 4:
                    EdFileSwapEndianess32(cursor);
                    break;
            }
            cursor += size;
        }
    }
    result = NuFileWrite(file, data, size * count);
    if (swap_endianness && size > 1) {
        cursor = (u8 *)data;
        for (i = 0; i < count; i++) {
            switch (size) {
                case 2:
                    EdFileSwapEndianess16(cursor);
                    break;
                case 4:
                    EdFileSwapEndianess32(cursor);
                    break;
            }
            cursor += size;
        }
    }
    return result;
}

/* Editor terrain hooks: the PC build only keeps the shadow query. */
void EdTerrInit(void *, void *) {
}

/* The height is left unset while shadows are disabled. */
f32 EdTerrShadow(NUVEC *position, f32 height_above, f32 height_below, i32 terrain_mask) {
    f32 height;
    if (edterr_shadow_disabled == 0) {
        height = NewShadow(position, height_above, height_below, terrain_mask);
    }
    return height;
}

i32 EdTerrRay(VuVec &, VuVec &) {
    return 0;
}

/* Distance from point to the segment origin..origin+direction; optionally
 * returns the closest point on the segment. */
f32 LineToPointDistance(VuVec &origin, VuVec &direction, VuVec &point, VuVec *closest) {
    f32 length = NuFsqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    f32 inverse_length = 1.0f / length;
    VuVec normal;
    VuVec offset;
    f32 projection;
    f32 distance;
    normal.x = direction.x * inverse_length;
    normal.y = direction.y * inverse_length;
    normal.z = direction.z * inverse_length;
    offset.x = point.x - origin.x;
    offset.y = point.y - origin.y;
    offset.z = point.z - origin.z;
    projection = offset.x * normal.x + offset.y * normal.y + offset.z * normal.z;
    if (projection <= 0.0f) {
        normal.x = origin.x;
        normal.y = origin.y;
        normal.z = origin.z;
        normal.w = origin.w;
    } else {
        if (projection >= length) {
            offset.x = origin.x + direction.x;
            offset.y = origin.y + direction.y;
            offset.z = origin.z + direction.z;
        } else {
            normal.x *= projection;
            normal.y *= projection;
            normal.z *= projection;
            offset.x = origin.x + normal.x;
            offset.y = origin.y + normal.y;
            offset.z = origin.z + normal.z;
        }
        normal.x = offset.x;
        normal.y = offset.y;
        normal.z = offset.z;
        normal.w = offset.w;
    }
    offset.x = normal.x - point.x;
    offset.y = normal.y - point.y;
    offset.z = normal.z - point.z;
    distance = NuFsqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
    if (closest != NULL) {
        closest->x = normal.x;
        closest->y = normal.y;
        closest->z = normal.z;
        closest->w = normal.w;
    }
    return distance;
}

EdDefunctList::EdDefunctList() {
}

PropertyMenu *PropertyTool::CreatePropertyMenu(ClassObject &object) {
    PropertyMenu *property_menu = new PropertyMenu;
    if (property_menu != NULL) {
        PropertyMenuMetrics metrics = ediGetMenuStartMetrics();
        char name[64];
        char title[128];
        if (!object.GetAttributeData(2, EdType_String, name, sizeof(name))) {
            NuStrCpy(name, "no name");
        }
        NuSPrintf(title, "%s - %s", object.ed_class->name, name);
        eduimenu_s *menu =
            eduiMenuCreate(metrics.x, metrics.y, metrics.width, metrics.height, reinterpret_cast<VUFNT *>(EdLevelFnt), NULL, title);
        if (menu != NULL) {
            AddPropertyMenuItems(menu, object.ed_class, object.object, NULL);
            menu->selected = menu->first;
            eduiMenuFitWidth(menu, 5);
        }
        eduiMenuSetAttr(menu, &selected_attr.background);
        property_menu->menu = menu;
        property_menu->objects[0] = object;
        property_menu->object_count = 1;
        property_menu->control = NULL;
        property_menu->SelectAttr(theClassEditor.GetSelectedAttribute());
    }
    return property_menu;
}

void PropertyTool::ToggleActiveMenu() {
    PropertyMenu *menu = GetActiveMenu(menus.First());
    if (menu == NULL) {
        if (GetNextDefaultActiveMenu(eduiGetActiveMenu()) == NULL) {
            SetDefaultActiveMenu(menus.First());
        }
    } else if (menu == menus.Last()) {
        eduiSetActiveMenu(NULL);
    } else {
        SetDefaultActiveMenu(GetNextActiveMenu());
    }
}

PropertyMenu *PropertyTool::CreateMenuFor(ClassObject &object, i32) {
    return CreatePropertyMenu(object);
}

void PropertyTool::RenderMenu(PropertyMenu *property_menu) {
    eduimenu_s *menu = property_menu->menu;
    VuVec start;
    VuVec end;
    if (property_menu->order == -1) {
        AutoLocateMenu(property_menu);
    }
    f32 x = menu->x + menu->width * 0.5;
    f32 y = menu->y + menu->height * 0.125;
    NuCameraCalcRay((f32)(x / 640.0), (f32)(y / 448.0), &start.xyz, &end.xyz, NULL);
    property_menu->objects[0].GetAttributeData(8, EdType_VuVec, &end, 0);
    EdDrawBegin(0);
    EdDrawLineSegment(&start.xyz, &end.xyz, (i32)&selected_attr);
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
    if (property_menu->menu != NULL) {
        eduiMenuRender(menu);
    }
    if (menu->selected != NULL) {
        EdControl *control = static_cast<EdControl *>(menu->selected->data_ptr);
        if (control != NULL) {
            control->Render();
        }
    }
}

inline EdRegistry::EdRegistry() {
}

/* Distance from the cursor ray to the object's position sphere (attribute 8
 * position, attribute 0x40 radius, default radius 1). */
f32 EdClassInterface::DistanceToObject(VuVec &origin, VuVec &direction, void *object, EdRef **reference) {
    VuVec position;
    f32 radius = 1.0f;
    EdMember member;
    f32 distance = 3.402823466e38f;
    if (object_class->FindMember(&member, object, EDREF_ATTR_POSITION, 1)) {
        member.GetAttributeValue(8, EdType_VuVec, &position, 0);
        if (object_class->FindMember(&member, object, EDREF_ATTR_RADIUS, 1)) {
            member.GetAttributeValue(0x40, EdType_Float, &radius, 0);
        }
        f32 line_distance = LineToPointDistance(origin, direction, position, NULL);
        distance = line_distance - radius;
        if (distance < 0.0f) {
            distance = 0.0f;
        }
    }
    if (reference != NULL) {
        *reference = NULL;
    }
    return distance;
}

/* Distance from a point to the object's position sphere (default radius 0). */
f32 EdClassInterface::DistanceToObject(VuVec &point, void *object, EdRef **reference) {
    VuVec position;
    f32 radius = 0.0f;
    EdMember member;
    f32 distance = 3.402823466e38f;
    if (object_class->FindMember(&member, object, EDREF_ATTR_POSITION, 1)) {
        VuVec delta;
        member.GetAttributeValue(8, EdType_VuVec, &position, 0);
        if (object_class->FindMember(&member, object, EDREF_ATTR_RADIUS, 1)) {
            member.GetAttributeValue(0x40, EdType_Float, &radius, 0);
        }
        delta = point - position;
        f32 length = NuFsqrt(delta.y * delta.y + delta.x * delta.x + delta.z * delta.z);
        distance = length - radius;
        if (distance < 0.0f) {
            distance = 0.0f;
        }
    }
    if (reference != NULL) {
        *reference = NULL;
    }
    return distance;
}

/* Numbers the classes that the stream will write; skipped classes map to -1. */
void EdRegistry::GetStreamClassMapping(EdStream &stream, i32 *mapping, i32 &count, i32) {
    i32 used_classes[64];
    memset(used_classes, 0, sizeof(used_classes));
    for (i32 index = 0; index < class_count; index++) {
        EdClass *object_class = &classes[index];
        if (!EdStreamIncludesClass(stream, object_class)) {
            continue;
        }
        i32 stream_classes[64];
        i32 stream_class_count = 0;
        object_class->GetStreamClasses(stream, stream_classes, stream_class_count, 64);
        for (i32 stream_class = 0; stream_class < stream_class_count; stream_class++) {
            used_classes[stream_classes[stream_class]] = 1;
        }
    }
    count = 0;
    for (i32 index = 0; index < class_count; index++) {
        if (used_classes[index]) {
            mapping[index] = count;
            count++;
        } else {
            mapping[index] = -1;
        }
    }
}

/* Whether an object belongs in the stream: its replication group must match
 * and its flags must not exclude it. */
static i32 IsStreamObject(EdStream &stream, EdClass *object_class, void *object) {
    i16 group = 0;
    i32 object_flags = 0;
    i32 result = 1;
    object_class->GetAttributeData(object, EDREF_ATTR_FLAGS, EdType_Int, &object_flags, 0);
    object_class->GetAttributeData(object, EDREF_ATTR_LED_FILE, EdType_Short, &group, 0);
    if (stream.led_file != group) {
        result = 0;
    }
    if (stream.flags & EDSTREAM_STATE) {
        if (object_flags & EDREF_ATTR_NOT_IN_STATE) {
            result = 0;
        }
    } else if (object_flags & EDREF_ATTR_NOT_IN_FILE) {
        result = 0;
    }
    return result;
}

void EdRegistry::DefunctObject(EdClassInterface *object_interface, void *object, i32, i32 flags) {
    if (object != NULL) {
        if (!(flags & 2)) {
            NotifyDefunctObject(object, object_interface->object_class, flags);
        }
        object_interface->DefunctObject(object);
        EdDefunctListEntry *entry = new EdDefunctListEntry;
        entry->object_class = object_interface->object_class;
        entry->object = object;
        defunct_objects.InsertAfter(entry, NULL);
    }
}

/* Writes the class description (or reads it into members allocated from the
 * stream's secondary buffer). */
void EdClass::Serialise(EdStream &stream, i32 *class_mapping) {
    i32 count;
    if (stream.BeginBlock("Class") == NULL) {
        return;
    }
    stream.SerialiseString(&name);
    if (stream.GetVersion() == 0) {
        i32 version_count;
        stream.Serialise(version_count);
    }
    if (stream.mode == 2) {
        count = 0;
        for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
            if (!EdStreamIncludesMember(stream, member, class_mapping)) {
                continue;
            }
            count++;
        }
        stream.Serialise(count);
        for (EdRef *member = members.First(); member != NULL; member = member->Next()) {
            if (!EdStreamIncludesMember(stream, member, class_mapping)) {
                continue;
            }
            member->Serialise(stream, class_mapping);
        }
    }
    if (stream.mode == 1) {
        if (stream.GetVersion() < 3) {
            stream.Serialise(count);
            for (i32 index = 0; index < count; index++) {
                EdRef *member = new (stream.secondary_buffer->Allocate(sizeof(EdRef))) EdRef;
                member->Serialise(stream, NULL);
                AddType(member);
            }
        }
        stream.Serialise(count);
        for (i32 index = 0; index < count; index++) {
            EdRef *member = new (stream.secondary_buffer->Allocate(sizeof(EdRef))) EdRef;
            if (member != NULL) {
                member->Serialise(stream, NULL);
                AddType(member);
            } else {
                EdTrace();
            }
        }
    }
    stream.EndBlock();
}

/* Serialises an object against the class description it was written with,
 * skipping members this build no longer has. */
void EdClass::SerialiseObject(EdStream &stream, void *object, EdClass *schema, EdRegistry *registry) {
    if (stream.BeginBlock("Object") == NULL) {
        return;
    }
    if (object != NULL) {
        u8 data[256];
        for (EdRef *source = schema->members.First(); source != NULL; source = source->Next()) {
            EdRef *member = FindTypeRef(source->name, 0);
            if (member != NULL) {
                if (stream.mode != 1) {
                    if (stream.mode != 2) {
                        continue;
                    }
                    i32 skip = 0;
                    if (stream.flags & EDSTREAM_STATE) {
                        if (member->attributes & EDREF_ATTR_NOT_IN_STATE) {
                            skip = 1;
                        }
                    } else if (member->attributes & EDREF_ATTR_NOT_IN_FILE) {
                        skip = 1;
                    }
                    if (skip) {
                        continue;
                    }
                }
                if (member->attributes & EDREF_ATTR_CLASS) {
                    EdClass *source_class = registry->GetClass(source->type_id);
                    EdClass *member_class = theRegistry.GetClass(member->type_id);
                    void *member_object = member->GetMemberObject(object);
                    member_class->SerialiseObject(stream, member_object, source_class, registry);
                } else {
                    EdType *type = theRegistry.GetType(member->type_id);
                    i32 type_size = member->size > 0 ? member->size : type->size;
                    if (stream.mode == 2) {
                        member->GetMemberData(object, member->type_id, data, sizeof(data));
                    }
                    type->serialise(stream, data, type_size);
                    if (stream.mode == 1) {
                        member->SetMemberData(object, member->type_id, data, sizeof(data), NULL);
                    }
                }
            } else {
                EdType *type = registry->GetType(source->type_id);
                if (source->size > 0) {
                    if (NuStrICmp(type->name, "String") == 0) {
                        i32 length;
                        stream.Serialise(length);
                        stream.Eat(length, 1);
                    } else {
                        stream.Eat(source->size, 1);
                    }
                } else {
                    stream.Eat(type->size, 1);
                }
            }
        }
        if (object_interface != NULL) {
            object_interface->SerialiseObject(stream, object);
        }
    }
    stream.EndBlock();
}

/* Finds an object of this class by its name attribute. */
void *EdClass::FindObject(char *object_name) {
    for (void *object = object_interface->GetNextObject(NULL); object != NULL; object = object_interface->GetNextObject(object)) {
        char name[256];
        if (GetAttributeData(object, EDREF_ATTR_NAME, EdType_String, name, sizeof(name)) && NuStrICmp(object_name, name) == 0) {
            return object;
        }
    }
    return NULL;
}

/* Signed distance from plane (xyz normal, w offset) to the segment
 * origin..origin+direction: the nearer end's, or 0 when it crosses. */
f32 LineToPlaneDistance(VuVec &origin, VuVec &direction, VuVec &plane) {
    VuVec end;
    f32 dot;
    f32 start_distance;
    f32 end_distance;
    end.x = origin.x + direction.x;
    end.y = direction.y + origin.y;
    end.z = direction.z + origin.z;
    dot = (origin.x * plane.x) + (origin.y * plane.y) + (origin.z * plane.z);
    start_distance = dot + plane.w;
    dot = (plane.x * end.x) + (end.y * plane.y) + (end.z * plane.z);
    end_distance = dot + plane.w;
    if (start_distance < 0.0f && end_distance < 0.0f) {
        return start_distance > end_distance ? start_distance : end_distance;
    }
    if (start_distance > 0.0f && end_distance > 0.0f) {
        return start_distance < end_distance ? start_distance : end_distance;
    }
    return 0.0f;
}

/* Intersects the segment origin..origin+direction with plane (xyz normal,
 * w offset); returns 0 when both ends lie on the same side. */
i32 LineToPlaneIntersecion(VuVec &origin, VuVec &direction, VuVec &plane, VuVec *intersection) {
    VuVec end;
    f32 dot;
    f32 start_distance;
    f32 end_distance;
    end.x = origin.x + direction.x;
    end.y = origin.y + direction.y;
    end.z = origin.z + direction.z;
    dot = (origin.x * plane.x) + (origin.y * plane.y) + (origin.z * plane.z);
    start_distance = dot + plane.w;
    dot = (plane.x * end.x) + (end.y * plane.y) + (end.z * plane.z);
    end_distance = dot + plane.w;
    if (start_distance * end_distance < 0.0) {
        if (intersection != NULL) {
            f32 t = -start_distance / (end_distance - start_distance);
            end.x = direction.x * t;
            end.y = direction.y * t;
            end.z = direction.z * t;
            intersection->x = end.x;
            intersection->y = end.y;
            intersection->z = end.z;
            intersection->w = end.w;
            intersection->x += origin.x;
            intersection->y += origin.y;
            intersection->z += origin.z;
        }
        return 1;
    }
    return 0;
}

/* Registers the "SceneObject" class (the special handle, visibility,
 * collision and the placeable members) and the subsystem. */
void SceneObjectHelper::Initialise() {
    EdClass *object_class = theRegistry.RegisterClass("SceneObject", this, EDREF_ATTR_LED_FILE);
    object_class->AddType(new EdRef("Placeable", "Placeable", 0, 0, 0, NULL, 0));
    object_class->AddType(new EdRefSpecialObject("NuHSpecial", "Object", EDREF_SPECIAL_OBJECT_OBJECT, 0, 0, new EdSpecialObjectControl));
    object_class->AddType(
        new EdRefSpecialObject("Int", "Visible", EDREF_SPECIAL_OBJECT_VISIBLE, 0, 0, new EdEnumControl(EdEnumControl::YesNoItems)));
    object_class->AddType(
        new EdRefSpecialObject("Int", "Collision", EDREF_SPECIAL_OBJECT_COLLISION, 0, 0, new EdEnumControl(EdEnumControl::YesNoItems)));
    object_class->AddType(
        new EdRefPlaceable("Int", "Attributes", EDREF_PLACEABLE_ATTRIBUTES, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_NOT_IN_STATE, NULL));
    object_class->AddType(
        new EdRefPlaceable("Short", "LEDFile", EDREF_PLACEABLE_LEDFILE, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_NOT_IN_STATE, NULL));
    object_class->AddType(
        new EdRefPlaceable("String", "Name", EDREF_PLACEABLE_NAME, 250, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_NOT_IN_STATE, NULL));
    object_class->AddType(new EdRefPlaceable("VuMtx", "Pos", 0x80000006, 0, EDREF_ATTR_NOT_IN_FILE | EDREF_ATTR_NOT_IN_STATE, NULL));
    thePlaceableHelper.RegisterObjectType("Scene Object", this);
    theEdSystem.RegisterSubSystem(this);
    for (i32 i = 0; i < 10; i++) {
        scene_counts[i] = 0;
    }
}

/* Draws the visible editor-owned instances; hidden ones are drawn solid or
 * as a wire sphere while the editors are entered, as the menu options say. */
void SceneObjectHelper::SubRender() {
    for (SceneInstance *object = owned.First(); object != NULL; object = object->Next()) {
        if (object->hidden != 0) {
            continue;
        }
        if (object->visibility == 0 && (show_hidden_solid == 0 || theLevelEditor.editors_entered == 0)) {
            if (show_hidden_wire != 0 && theLevelEditor.editors_entered != 0) {
                ClassObject selection(object_class, object);
                theClassEditor.DrawObjectSphere(selection, 0x80808080);
            }
            continue;
        }
        EdDrawBegin(0);
        object->Render(NULL);
        EdDrawEnd();
    }
}

/* Sets both tangents to a tenth of the neighbour-to-neighbour vector; a
 * spline that drops onto the terrain lowers them by 10. */
void SplineKnot::Smooth() {
    VuVec before;
    VuVec after;
    VuVec centre;
    VuVec out;
    VuVec in;
    before.x = 0.0f;
    before.y = 0.0f;
    before.z = 0.0f;
    after.x = 0.0f;
    after.y = 0.0f;
    after.z = 0.0f;
    centre = position;
    if (Previous() != NULL && next != NULL) {
        before = next->position;
        after = Previous()->position;
    } else {
        if (next != NULL) {
            before = next->position;
            after = position;
        }
        if (Previous() != NULL) {
            before = position;
            after = Previous()->position;
        }
    }
    VuVec delta = (before - after) * 0.1f;
    out = delta + centre;
    in = centre - delta;
    if (spline != NULL) {
        if (spline->drop) {
            out.y = out.y - 10.0;
        }
        if (spline->drop) {
            in.y = in.y - 10.0;
        }
    }
    out_tangent = out;
    in_tangent = in;
}

void SplineObject::SmoothKnots() {
    for (SplineKnot *knot = knots.First(); knot != NULL; knot = knot->Next()) {
        knot->Smooth();
    }
}

/* Finds a member by name, descending into class-typed members when
 * recursive. */
static inline void AddKnotVector(VuVec &vector, const VuVec &delta) {
    vector.x += delta.x;
    vector.y += delta.y;
    vector.z += delta.z;
}

/* Moves the camera to the selection and backs off until it all fits. */
void ClassEditor::FocusSelected() {
    VuVec position;
    f32 radius;
    if (selected_objects.GetAveragePosition(position, radius)) {
        theLevelEditor.SetCameraPosition(position);
        NUCAMERA *camera = edmainGetCamera();
        f32 half_fov = camera->fov * 0.5;
        i32 angle = static_cast<i32>(half_fov * 10430.3779296875);
        f32 distance = radius * static_cast<f64>(1.2f) * (NuTrigTable[(angle + 0x4000) >> 1 & 0x7fff] / NuTrigTable[angle >> 1 & 0x7fff]);
        edcamSetDist(-distance);
    }
}

void ClassEditor::ViewSelected() {
    VuVec position;
    if (selected_objects.GetAveragePosition(position)) {
        theLevelEditor.SetCameraPosition(position);
    }
}

i32 ClassEditor::CreateObject(EdClass *object_class) {
    if (object_class != NULL && object_class->object_interface != NULL) {
        void *object = theRegistry.CreateObject(object_class->object_interface, NULL, 4, 0, 2);
        if (object != NULL) {
            ClassObject created(object_class, object);
            InitialiseObject(created);
            theRegistry.NotifyCreateObject(created.object, created.ed_class, NULL, 0, 0, 0);
            SelectObject(created, 0);
            return 1;
        }
    }
    return 0;
}

/* Kept out of line: both callers call it. */
__declspec(noinline) i32 ClassEditor::CreateObject(i32 class_id) {
    if (theLevelEditor.GetCurrentLedFile() == -1) {
        SelectLED(class_id);
        return 1;
    }
    Placeable::CurrentLedFile = theLevelEditor.GetCurrentLedFile();
    EdClass *object_class = theRegistry.GetClass(class_id);
    if (object_class == NULL || (object_class->flags & EDCLASS_CLONE_ONLY)) {
        return 0;
    }
    return CreateObject(object_class);
}

void ClassEditor::cbEdClassSelectObject(eduimenu_s *, eduiitem_s *item, u32) {
    theClassEditor.pending_object.object = item->data_ptr;
    if (theClassEditor.pending_object.object == NULL) {
        return;
    }
    theClassEditor.SelectObject(theClassEditor.pending_object, 0);
    theClassEditor.FocusSelected();
    eduiSetCameraEnabled(1);
    if (theLevelEditor.IsMenuActive()) {
        if (edLevelActiveMenu->parent != NULL) {
            edLevelActiveMenu->parent->child = NULL;
        }
        if (edLevelActiveMenu->child != NULL) {
            edLevelActiveMenu->child->parent = NULL;
        }
    }
    edLevelDestroyActiveMenu = 1;
}

void ClassEditor::cbEdClassSelectObjectMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    char name[128];
    EdClass *object_class = theRegistry.GetClass(item->data);
    theClassEditor.pending_object.ed_class = object_class;
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    EdRef *name_reference = object_class->FindTypeRef(2, 1);
    for (void *object = object_class->object_interface->GetNextObject(NULL); object != NULL;
         object = object_class->object_interface->GetNextObject(object)) {
        if (name_reference == NULL || !name_reference->GetAttributeData(object, EDREF_ATTR_NAME, EdType_String, name, sizeof(name))) {
            NuStrCpy(name, object_class->name);
        }
        if (theClassEditor.Editable(object, object_class, -1)) {
            eduiMenuAddItem(menu, eduiItemSelCreate(reinterpret_cast<i32>(object), &EdLevelAttr, 0, 0, cbEdClassSelectObject, name));
        }
    }
    if (menu->first == NULL) {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No Object"));
    } else {
        eduiMenuAddItemFirst(menu, eduiItemFilterCreate(0, &EdLevelAttr, "FILTER", ""));
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
    eduiMenuSortItemsByTxt(menu);
}

void ClassEditor::cbEdClassSelectClassMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    for (i32 index = 0; index < 10; index++) {
        LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
        if (scene != NULL && scene->active) {
            eduiMenuAddItem(menu, eduiItemToggleCreate(index << 6, &EdLevelAttr, scene->editable, 1, cbEdFilterLED, scene->name));
        }
    }
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    for (i32 index = 0; index < theRegistry.class_count; index++) {
        EdClass *object_class = &theRegistry.classes[index];
        if (!(object_class->flags & EDCLASS_HIDDEN) && object_class->object_interface != NULL) {
            eduiMenuAddItem(menu, eduiItemSelCreate(index, &EdLevelAttr, 0, 0, cbEdClassSelectObjectMenu, object_class->name));
        }
    }
    if (menu->first == NULL) {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No Registered Classes"));
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
    eduiMenuSortItemsByTxt(menu);
}

void ClassEditor::cbFileSelected(eduimenu_s *, eduiitem_s *item, u32) {
    if (item == NULL) {
        return;
    }
    theLevelEditor.SetCurrentLedFile(static_cast<i16>(item->data));
    if (class_editor_create_pending == -1) {
        if (theClassEditor.SelectedObjects().First() != NULL) {
            theClassEditor.CreateObject(theClassEditor.SelectedObjects().First()->item);
        }
    } else {
        theClassEditor.CreateObject(class_editor_create_pending);
    }
    eduiSetCameraEnabled(1);
    if (theLevelEditor.IsMenuActive()) {
        if (edLevelActiveMenu->parent != NULL) {
            edLevelActiveMenu->parent->child = NULL;
        }
        if (edLevelActiveMenu->child != NULL) {
            edLevelActiveMenu->child->parent = NULL;
        }
    }
    edLevelDestroyActiveMenu = 1;
}

void EdControl::cbSelected(eduimenu_s *menu, eduiitem_s *item, u32) {
    EdControl *control = static_cast<EdControl *>(item->data_ptr);
    i32 selected = control->SelectSubObject();
    theClassEditor.mode = 0;
    theClassEditor.manipulator = &theDefaultManipulator;
    thePropertyTool.SelectAttr(theClassEditor.manipulator->selected_attribute);
    if (selected != 0) {
        *reinterpret_cast<eduiiattr_s *>(item->colours) = thePropertyTool.unselected_attr;
    }
    thePropertyTool.SetMenuControl(menu, control);
}

void EdControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdControl *control = new EdControl;
    if (control != NULL) {
        control->reference = member;
        control->object = target;
        control->item = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, NULL, NULL, 0, member->name, NULL);
        eduiMenuAddItem(menu, control->item);
    }
}

void EdEnumControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdEnumControl *control = new EdEnumControl(items);
    if (control != NULL) {
        control->reference = member;
        control->object = target;
        i32 value;
        member->GetMemberData(target, EdType_Int, &value, 0);
        control->item =
            eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 1, member->name, GetEnumString(value));
        eduiMenuAddItem(menu, control->item);
    }
}

/* One expander with a child property per bit of the mask. */
void EdBitControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdBitControl *control = new EdBitControl(bit_mask, items);
    if (control != NULL) {
        control->reference = member;
        control->object = target;
        i32 value;
        member->GetMemberData(control->object, EdType_Int, &value, 0);
        control->item = eduiItemExpanderCreate((u32)control, &EdLevelAttr, cbSelected, member->name);
        eduiMenuAddItem(menu, control->item);
        for (i32 bit = 0; bit < 32; bit++) {
            u32 mask = 1 << bit;
            if (control->bit_mask & mask) {
                char bit_name[32];
                NuSPrintf(bit_name, "%d", bit);
                i32 set = (value & mask) != 0;
                eduiItemExpanderAddChild(control->item, eduiItemPropCreateEx((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 1,
                                                                             bit_name, GetEnumString(set), bit));
            }
        }
    }
}

void EdStringControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdStringControl *control = new EdStringControl;
    if (control != NULL) {
        control->reference = member;
        control->object = target;
        char value[128];
        control->GetVal(value, sizeof(value));
        control->item = eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbPress, 1, member->name, value);
        eduiMenuAddItem(menu, control->item);
    }
}

void EdColourControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdColourControl *control = new EdColourControl;
    if (control != NULL) {
        control->reference = member;
        control->object = target;
        NUVEC colour;
        member->GetMemberData(control->object, EdType_Colour3, &colour, 0);
        char name[128];
        NuSPrintf(name, "%s", member->name);
        char value[128];
        NuSPrintf(value, "%.2f %.2f %.2f", colour.x, colour.y, colour.z);
        edui_prop_s *property = reinterpret_cast<edui_prop_s *>(
            eduiItemPropCreate((u32)control, &EdLevelAttr, cbSelected, cbChanged, cbButton, 3, name, value));
        control->item = &property->base;
        i32 packed = (i32)(colour.z * 255.0);
        packed |= 0xffffff00;
        packed <<= 8;
        packed |= (i32)(colour.y * 255.0) & 0xff;
        packed <<= 8;
        packed |= (i32)(colour.x * 255.0) & 0xff;
        property->button_colour = packed;
        eduiMenuAddItem(menu, control->item);
    }
}

void EdSfxNameControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdSfxNameControl *control = new EdSfxNameControl;
    if (control != NULL) {
        control->reference = member;
        control->object = target;
        char value[128];
        control->GetVal(value, sizeof(value));
        control->item = eduiItemPropCreate((u32)control, &EdLevelAttr, EdControl::cbSelected, cbChanged, cbButton, 1, member->name, value);
        eduiMenuAddItem(menu, control->item);
    }
}

/* Loads <name>.led into the scene of the same name: objects go to buffer,
 * the file image and scratch data to the editor buffer. Returns the scene
 * index, or -1. */
i32 LevelEditor::Load(char *filename, variptr_u *buffer, variptr_u *buffer_end, i32 flags) {
    MemoryBuffer source;
    MemoryBuffer scratch;
    i32 result = -1;
    source.Set(buffer, buffer_end);
    if (editor_buffer_from_front == 0) {
        editor_buffer_end = *buffer_end;
        editor_buffer_begin.addr = buffer_end->addr - 0x20000;
    }
    char *basename = NuStrRChr(filename, '/') + 1;
    i32 basename_length = NuStrLen(basename);
    char scene_name[32];
    char directory[128];
    NuStrNCpy(scene_name, basename, basename_length - 3);
    NuStrNCpy(directory, filename, NuStrLen(filename) - basename_length);
    Placeable::CurrentLedFile = (i16)FindSceneId(scene_name);
    if (Placeable::CurrentLedFile != -1) {
        NuStrCpy(scenes[Placeable::CurrentLedFile].directory, directory);
    }
    current_led_file = Placeable::CurrentLedFile;
    editor_buffer_cursor = editor_buffer_begin;
    scratch.Set(&editor_buffer_cursor, &editor_buffer_end);
    SetSaveFilename(filename);
    if (!multi_load_active) {
        theClassEditor.PreLoadInitialisation(&source, &scratch);
    }
    void *file_data = scratch.GetPosition()->void_ptr;
    i32 file_size = NuFileLoadBuffer(save_filename, file_data, scratch.GetRemaining());
    if (file_size > 0) {
        scratch.Allocate(file_size, 1, 0);
        NUFILE file = NuMemFileOpen(file_data, file_size, 0);
        if (file) {
            EdFileInputStream stream(&source, &scratch);
            if (flags) {
                stream.flags = 0x200000;
            }
            stream.Open(file, 4);
            i32 loaded = ReadStream(stream);
            stream.Close();
            NuFileClose(file);
            if (loaded) {
                scenes[Placeable::CurrentLedFile].editable = 1;
                result = Placeable::CurrentLedFile;
                Placeable::CurrentLedFile = -1;
            } else {
                result = -1;
            }
        } else {
            EdMessage(save_filename);
        }
    } else {
        EdMessage(save_filename);
    }
    if (!multi_load_active) {
        theClassEditor.PostLoadInitialisation(&source, &scratch);
    }
    return result;
}

/* Saves every editable scene to <directory>/<name>.led through a memory
 * file in the editor buffer; returns whether any scene was written. */
i32 LevelEditor::Save() {
    i32 saved_any;
    i32 i;
    if (!active) {
        return 0;
    }
    saved_any = 0;
    for (i = 0; i < 10; i++) {
        theClassEditor.PreSaveInitialisation();
        sprintf(save_filename, "%s/%s.led", scenes[i].directory, scenes[i].name);
        if (scenes[i].editable && save_filename) {
            editor_buffer_cursor = editor_buffer_begin;
            MemoryBuffer scratch;
            scratch.Set(&editor_buffer_cursor, &editor_buffer_end);
            void *file_data = scratch.GetPosition()->void_ptr;
            NUFILE memory_file = NuMemFileOpen(file_data, scratch.GetRemaining(), 1);
            if (memory_file) {
                EdFileOutputStream stream;
                i32 size;
                NUFILE output_file;
                stream.Open(memory_file, 4);
                stream.led_file = i;
                WriteStream(stream);
                size = (i32)NuFilePos(memory_file);
                stream.Close();
                NuFileClose(memory_file);
                output_file = NuFileOpen(save_filename, 1);
                if (output_file) {
                    NuFileWrite(output_file, file_data, size);
                    NuFileClose(output_file);
                    scenes[i].saved = 1;
                    saved_any = 1;
                    continue;
                }
                scenes[i].saved = 0;
            }
            EdMessage(save_filename);
        }
    }
    theClassEditor.PostSaveInitialisation();
    return saved_any;
}

/* Writes one scene into the memory buffer; returns the bytes written. */
i32 LevelEditor::SaveState(i32 scene_index, variptr_u *buffer, variptr_u *buffer_end) {
    i32 size = buffer_end->addr - buffer->addr;
    NUFILE file = NuMemFileOpen(buffer->void_ptr, size, 1);
    if (file) {
        SetLoading(1);
        EdFileOutputStream stream;
        stream.Open(file, 4);
        stream.flags = EDSTREAM_STATE;
        stream.led_file = scene_index;
        WriteStream(stream);
        size = (i32)NuFilePos(file);
        stream.Close();
        NuFileClose(file);
    } else {
        EdMessage(editor_filename);
    }
    SetLoading(0);
    return size;
}

/* Writes every scene into the memory buffer; returns WriteStream's result. */
i32 LevelEditor::SaveState(variptr_u *buffer, variptr_u *buffer_end) {
    i32 result = 0;
    i32 size = buffer_end->addr - buffer->addr;
    NUFILE file = NuMemFileOpen(buffer->void_ptr, size, 1);
    if (file) {
        SetLoading(1);
        EdFileOutputStream stream;
        stream.Open(file, 4);
        stream.flags = EDSTREAM_STATE;
        result = WriteStream(stream);
        NuFilePos(file);
        stream.Close();
        NuFileClose(file);
    } else {
        EdMessage(editor_filename);
    }
    SetLoading(0);
    return result;
}

/* Saves every editable scene and reports each result in a submenu. */
void cbEdLevelSave(eduimenu_s *parent, eduiitem_s *item, u32) {
    theLevelEditor.Save();
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, "Save File");
    char message[128];
    if (theLevelEditor.active) {
        for (i32 index = 0; index < theLevelEditor.GetResetPending(); index++) {
            LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
            if (scene != NULL && scene->active && scene->editable && scene->saved) {
                scene->saved = 0;
                if (menu != NULL) {
                    sprintf(message, "%s successfully saved", scene->name);
                    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, message));
                    eduiMenuFitWidth(menu, 5);
                    eduiMenuFitOnScreen(menu, 1);
                }
            } else if (menu != NULL && scene != NULL && scene->active && scene->editable) {
                sprintf(message, "%s : Save Failed, have you got the lock?", scene->name);
                eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, message));
                eduiMenuFitWidth(menu, 5);
                eduiMenuFitOnScreen(menu, 1);
            }
        }
    } else if (menu != NULL) {
        strcpy(message, "Saving not allowed in Debug Mode - change to Edit Mode");
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, message));
        eduiMenuFitWidth(menu, 5);
        eduiMenuFitOnScreen(menu, 1);
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

void cbEdLevelSettingsMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, "Options");
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelSave, "Save Data"));
    theLevelEditor.settings.AddMenuItems(menu);
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

/* Opens the top-level editor menu at the cursor: with Tab held the editor
 * list and options, otherwise the active editor's own items. */
void LevelEditor::CreateMenu() {
    f32 x;
    f32 y;
    eduimenu_s *menu;
    eduiGetCursorCoords(&x, &y);
    x *= 640.0f;
    y *= 448.0f;
    if (NuKeyboard(0x0f) != 0) {
        menu = eduiMenuCreate((i32)x, (i32)y, 100, 200, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, "Level Editor");
        if (menu != NULL) {
            eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelEditorList, "Editors..."));
            eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelSettingsMenu, "Options..."));
            eduiMenuFitWidth(menu, 5);
            eduiMenuFitOnScreen(menu, 1);
        }
    } else {
        menu = eduiMenuCreate((i32)x, (i32)y, 100, 200, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
        if (menu != NULL) {
            if (active_editor != NULL) {
                active_editor->AddMenuItems(menu);
            }
            eduiMenuFitWidth(menu, 5);
            eduiMenuFitOnScreen(menu, 1);
        }
    }
    edLevelActiveMenu = menu;
}

void PlaceableNameControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    PlaceableNameControl *control = new PlaceableNameControl;
    if (control == NULL) {
        return;
    }
    control->reference = member;
    control->object = target;
    char value[128];
    control->GetVal(value, sizeof(value));
    control->item = eduiItemPropCreate((u32)control, &EdLevelAttr, EdControl::cbSelected, cbChanged, cbButton, 1, member->name, value);
    eduiMenuAddItem(menu, control->item);
}

void PropertyTool::Render() {
    PropertyMenu *selected = NULL;
    for (PropertyMenu *menu = menus.Last(); menu != NULL; menu = menu->Previous()) {
        if (menu == GetActiveMenu(menus.First())) {
            selected = menu;
        } else {
            RenderMenu(menu);
        }
    }
    if (selected != NULL) {
        RenderMenu(selected);
    }
}

/* Writes the type and class descriptions. */
void EdRegistry::Serialise(EdStream &stream) {
    if (stream.BeginBlock("TypeList")) {
        stream.Serialise(type_count);
        for (i32 index = 0; index < type_count; index++) {
            EdType *type = &types[index];
            if (stream.BeginBlock("Type")) {
                stream.SerialiseString(&type->name);
                stream.Serialise(type->size);
                stream.EndBlock();
            }
        }
        stream.EndBlock();
    }
    if (stream.BeginBlock("ClassList")) {
        if (stream.mode == 2) {
            i32 count = 0;
            i32 mapping[64];
            GetStreamClassMapping(stream, mapping, count, 64);
            stream.Serialise(count);
            for (i32 index = 0; index < class_count; index++) {
                if (mapping[index] != -1) {
                    classes[index].Serialise(stream, mapping);
                }
            }
        }
        if (stream.mode == 1) {
            stream.Serialise(class_count);
            for (i32 index = 0; index < class_count; index++) {
                classes[index].Serialise(stream, NULL);
            }
        }
        stream.EndBlock();
    }
}

/* Writes every streamed object of every class, or reads them back against
 * the class descriptions in source_registry. */
void EdRegistry::SerialiseObjects(EdStream &stream, EdRegistry *source_registry) {
    char object_name[256];
    i32 count;
    i32 object_count;
    i32 object_flags;
    EdClass *source_class;
    EdClass *object_class;
    i32 object_index;
    i32 index;

    if (stream.mode == 2) {
        count = 0;
        for (i32 class_index = 0; class_index < class_count; class_index++) {
            object_class = &classes[class_index];
            if (object_class->object_interface == NULL) {
                continue;
            }
            if (!EdStreamIncludesClass(stream, object_class)) {
                continue;
            }
            count++;
        }
        stream.Serialise(count);
        for (index = 0; index < class_count; index++) {
            object_class = &classes[index];
            if (object_class->object_interface == NULL) {
                continue;
            }
            if (!EdStreamIncludesClass(stream, object_class)) {
                continue;
            }
            stream.BeginBlock("ObjectList");
            stream.SerialiseString(&object_class->name);
            object_count = 0;
            void *object;
            for (object = object_class->object_interface->GetNextObject(NULL); object != NULL;
                 object = object_class->object_interface->GetNextObject(object)) {
                if (IsStreamObject(stream, object_class, object)) {
                    object_count++;
                }
            }
            stream.Serialise(object_count);
            for (object = object_class->object_interface->GetNextObject(NULL); object != NULL;
                 object = object_class->object_interface->GetNextObject(object)) {
                if (!IsStreamObject(stream, object_class, object)) {
                    continue;
                }
                object_flags = 0;
                object_class->GetAttributeData(object, EDREF_ATTR_FLAGS, EdType_Int, &object_flags, 0);
                stream.Serialise(object_flags);
                if ((object_flags & 0x2000000) || (object_class->flags & EDCLASS_CLONE_ONLY)) {
                    object_class->GetAttributeData(object, 4, EdType_String, object_name, sizeof(object_name));
                    stream.SerialiseString(object_name, sizeof(object_name));
                }
                object_class->SerialiseObject(stream, object);
            }
            stream.EndBlock();
        }
    }

    if (stream.mode == 1) {
        if (stream.GetVersion() > 3) {
            stream.Serialise(count);
            for (i32 index = 0; index < count; index++) {
                if (stream.BeginBlock("ObjectList") != NULL) {
                    char class_name[128];
                    stream.SerialiseString(class_name, sizeof(class_name));
                    source_class = source_registry->GetClass(class_name);
                    object_class = GetClass(MapName(source_class->name));
                    if (object_class != NULL && object_class->object_interface != NULL) {
                        stream.Serialise(object_count);
                        for (object_index = 0; object_index < object_count; object_index++) {
                            void *object;
                            stream.Serialise(object_flags);
                            if (object_flags & 0x2000000) {
                                stream.SerialiseString(object_name, sizeof(object_name));
                                object = object_class->FindObject(object_name);
                            } else if (object_class->flags & EDCLASS_CLONE_ONLY) {
                                stream.SerialiseString(object_name, sizeof(object_name));
                                object = object_class->FindObject(object_name);
                                object = object != NULL ? theRegistry.CreateObject(object_class->object_interface, object, 4, 0, 2) : NULL;
                            } else {
                                object = theRegistry.CreateObject(object_class->object_interface, NULL, 4, 0, 2);
                            }
                            object_class->SerialiseObject(stream, object, source_class, source_registry);
                            if (object != NULL) {
                                theRegistry.NotifyCreateObject(object, object_class, NULL, 0, 0, 0);
                            }
                        }
                    }
                }
                stream.EndBlock();
            }
        } else {
            for (index = 0; index < source_registry->class_count; index++) {
                source_class = source_registry->GetClass(index);
                object_class = GetClass(MapName(source_class->name));
                if (object_class != NULL && object_class->object_interface != NULL) {
                    if (stream.BeginBlock("ObjectList") != NULL) {
                        stream.Serialise(object_count);
                        for (object_index = 0; object_index < object_count; object_index++) {
                            void *object;
                            stream.Serialise(object_flags);
                            if (object_flags & 0x2000000) {
                                stream.SerialiseString(object_name, sizeof(object_name));
                                object = object_class->FindObject(object_name);
                            } else if (object_class->flags & EDCLASS_CLONE_ONLY) {
                                stream.SerialiseString(object_name, sizeof(object_name));
                                object = object_class->FindObject(object_name);
                                object = object != NULL ? theRegistry.CreateObject(object_class->object_interface, object, 4, 0, 2) : NULL;
                            } else {
                                object = theRegistry.CreateObject(object_class->object_interface, NULL, 4, 0, 2);
                            }
                            object_class->SerialiseObject(stream, object, source_class, source_registry);
                            if (object != NULL) {
                                theRegistry.NotifyCreateObject(object, object_class, NULL, 0, 0, 0);
                            }
                        }
                    }
                    stream.EndBlock();
                }
            }
        }
    }
}

void EdSpecialObjectControl::AddMenuItem(eduimenu_s *menu, EdRef *member, void *target) {
    EdSpecialObjectControl *control = new EdSpecialObjectControl;
    if (control == NULL) {
        return;
    }
    control->reference = member;
    control->object = target;
    nuhspecial_s special;
    member->GetMemberData(target, EdType_NuHSpecial, &special, 0);
    char *name = NuSpecialGetName(&special);
    if (name == NULL) {
        name = "no name";
    }
    control->item = eduiItemPropCreate((u32)control, &EdLevelAttr, EdControl::cbSelected, cbChanged, cbButton, 1, member->name, name);
    eduiMenuAddItem(menu, control->item);
}

/* Saving writes the live registry; loading reads the file's schema into a
 * scratch registry in the secondary buffer and maps the objects through it. */
void ClassEditor::Serialise(EdStream &stream) {
    if (stream.mode == 2) {
        theRegistry.Serialise(stream);
        theRegistry.SerialiseObjects(stream, NULL);
    }
    if (stream.mode == 1) {
        MemoryBuffer *saved = stream.memory_buffer;
        stream.memory_buffer = stream.secondary_buffer;
        EdRegistry *source = ::CreateObject<EdRegistry>(stream.secondary_buffer);
        source->Initialise(*stream.secondary_buffer->GetPosition(), *stream.secondary_buffer->GetEnd(), 50, 50, 10, 1);
        source->Serialise(stream);
        stream.memory_buffer = saved;
        theRegistry.SerialiseObjects(stream, source);
    }
}

/* Drops selected objects that no longer exist and steps the selection
 * forwards or backwards through the class's objects. */
void ClassEditor::UpdateSelectedObjects(EdInputContext &input) {
    ClassObjectListEntry *entry;
    ClassObjectListEntry *next;
    for (entry = selected_objects.First(); entry != NULL; entry = next) {
        EdClassInterface *object_interface = entry->item.ed_class->object_interface;
        next = entry->Next();
        void *selected = entry->item.object;
        void *object = object_interface->GetNextObject(NULL);
        while (object != NULL && object != selected) {
            object = object_interface->GetNextObject(object);
        }
        if (object != NULL) {
            continue;
        }
        selected_objects.Remove(entry);
        delete entry;
    }
    entry = selected_objects.First();
    if (entry == NULL) {
        return;
    }
    void *object = NULL;
    if (input.GetPress(19) != 0.0f) {
        object = entry->item.object;
        i32 steps = 0;
        do {
            steps++;
            object = entry->item.ed_class->object_interface->GetNextObject(object);
            if (object == NULL) {
                object = entry->item.ed_class->object_interface->GetNextObject(NULL);
            }
        } while (!Editable(object, entry->item.ed_class, -1) && steps < 0x1000);
    }
    if (input.GetPress(20) != 0.0f) {
        void *current = entry->item.object;
        void *previous;
        i32 steps = 0;
        do {
            if (Editable(current, entry->item.ed_class, -1)) {
                previous = current;
            }
            current = entry->item.ed_class->object_interface->GetNextObject(current);
            if (current == NULL) {
                current = entry->item.ed_class->object_interface->GetNextObject(NULL);
            }
            steps++;
        } while (current != entry->item.object && steps < 0x1000);
        if (previous == NULL) {
            return;
        }
        object = previous;
    }
    if (object != NULL) {
        ClassObject selected(entry->item.ed_class, object);
        theClassEditor.SelectObject(selected, 0);
        theClassEditor.ViewSelected();
    }
}

/* Draws the tools, the selection (through the manipulator when there is one)
 * and every editable object of the classes that render or show spheres. */
void ClassEditor::Render() {
    ClassObject selected;
    thePropertyTool.Render();
    if (active_tool != NULL) {
        active_tool->Render();
    }
    if (current_object.object != NULL && !IsSelectedObject(current_object)) {
        DrawObjectSphere(current_object, sphere_colour);
    }
    if (selected_objects.Count() > 0) {
        ClassObjectListEntry *entry;
        if (manipulator != NULL) {
            manipulator->Render(selected_objects);
        } else {
            for (entry = selected_objects.First(); entry != NULL; entry = entry->Next()) {
                DrawObjectSphere(entry->item, 0xff800000);
            }
        }
        for (entry = selected_objects.First(); entry != NULL; entry = entry->Next()) {
            theRegistry.ClassIFaceRender(entry->item.ed_class, entry->item.object, 1);
        }
    }
    for (i32 index = 0; index < theRegistry.class_count; index++) {
        selected.ed_class = theRegistry.GetClass(index);
        if (!Editable(NULL, selected.ed_class, index)) {
            continue;
        }
        if (selected.ed_class->object_interface == NULL) {
            continue;
        }
        if (!selected.ed_class->HasFlags(0x8000080)) {
            continue;
        }
        for (selected.object = selected.ed_class->object_interface->GetNextObject(NULL); selected.object != NULL;
             selected.object = selected.ed_class->object_interface->GetNextObject(selected.object)) {
            if (!Editable(selected.object, selected.ed_class, -1)) {
                continue;
            }
            if (selected.ed_class->HasFlags(EDCLASS_RENDER_ALL) && !IsSelectedObject(selected)) {
                theRegistry.ClassIFaceRender(selected.ed_class, selected.object, 0);
            }
            if (selected.ed_class->HasFlags(EDCLASS_SELECTED_SPHERE) && IsSelectedObject(selected) &&
                selected.IsDifferentObject(current_object)) {
                DrawObjectSphere(selected, 0xff000080);
            }
        }
    }
    if (menu != NULL) {
        eduiMenuRender(menu);
    }
}

/* Intersects the line through origin along direction with a sphere. */
i32 LineToSphereIntersection(VuVec &origin, VuVec &direction, VuVec &center, f32 radius, VuVec *far_intersection,
                             VuVec *near_intersection) {
    VuVec &start = origin;
    VuVec end = origin + direction;
    VuVec delta = end - origin;
    f32 c = VuVecLengthSq(center);
    f32 a = (delta.z * delta.z) + (delta.x * delta.x + delta.y * delta.y);
    VuVec offset = origin - center;
    f32 b = 2 * VuVecDot(delta, offset);
    c += VuVecLengthSq(start);
    c -= 2.0 * VuVecDot(center, start);
    c -= radius * radius;
    f32 discriminant = b * b - 4.0 * a * c;
    if (VuFabs(a) < 1.1920929e-7f || discriminant < 0.0f) {
        return 0;
    }
    f32 far_t = (-b + NuFsqrt(discriminant)) / (2.0 * a);
    f32 near_t = (-b - NuFsqrt(discriminant)) / (2.0 * a);
    if (far_intersection != NULL) {
        *far_intersection = origin + direction * far_t;
    }
    if (near_intersection != NULL) {
        *near_intersection = origin + direction * near_t;
    }
    return 1;
}

/* Asks which LED file a new object goes in; cbFileSelected then creates it. */
void ClassEditor::SelectLED(i32 class_id) {
    f32 x;
    f32 y;
    eduiGetCursorCoords(&x, &y);
    x *= 640.0;
    y *= 448.0;
    class_editor_create_pending = class_id;
    eduimenu_s *menu = eduiMenuCreate(static_cast<i32>(x), static_cast<i32>(y), 300, 250, reinterpret_cast<VUFNT *>(EdLevelFnt),
                                      cbEdLevelDestroy, "Select LED File");
    if (menu == NULL) {
        return;
    }
    for (i32 index = 0; index < theLevelEditor.GetResetPending(); index++) {
        LevelEditorScene *scene = theLevelEditor.GetEdScene(index);
        if (scene != NULL && scene->editable) {
            eduiMenuAddItem(menu, eduiItemSelCreate(index, &EdLevelAttr, 0, 0, cbFileSelected, scene->name));
        }
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    edLevelNextMenu = menu;
}

/* Clones a selected object of the class if there is one, otherwise creates
 * a fresh object (singleton classes can only be cloned). */
i32 ClassEditor::cbEdCreateClassNewObject(i32 class_id) {
    EdClass *object_class = theRegistry.GetClass(class_id);
    i32 created = 0;
    for (ClassObjectListEntry *entry = theClassEditor.SelectedObjects().First(); entry != NULL; entry = entry->Next()) {
        if (entry->item.ed_class == object_class) {
            return theClassEditor.CreateObject(entry->item);
        }
    }
    if (!(object_class->flags & EDCLASS_CLONE_ONLY)) {
        created = theClassEditor.CreateObject(class_id);
    }
    return created;
}

void ClassEditor::cbEdClassNewObject(eduimenu_s *parent, eduiitem_s *item, u32) {
    EdClass *object_class = theRegistry.GetClass(item->data);
    if (cbEdCreateClassNewObject(item->data)) {
        eduiSetCameraEnabled(1);
        if (theLevelEditor.IsMenuActive()) {
            if (edLevelActiveMenu->parent != NULL) {
                edLevelActiveMenu->parent->child = NULL;
            }
            if (edLevelActiveMenu->child != NULL) {
                edLevelActiveMenu->child->parent = NULL;
            }
        }
        edLevelDestroyActiveMenu = 1;
        return;
    }
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, "Error!");
    if (menu == NULL) {
        return;
    }
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "Failed to create new object"));
    if (object_class == NULL) {
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "Unknown class id"));
    } else if (object_class->flags & EDCLASS_CLONE_ONLY) {
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No selected objects to clone"));
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

void ClassEditor::cbEdClassNewMenu(eduimenu_s *parent, eduiitem_s *item, u32) {
    eduimenu_s *menu =
        eduiMenuCreate(item->x + parent->width, item->y, 180, 250, reinterpret_cast<VUFNT *>(EdLevelFnt), cbEdLevelDestroy, NULL);
    if (menu == NULL) {
        return;
    }
    for (i32 index = 0; index < theRegistry.class_count; index++) {
        if (!(theRegistry.classes[index].flags & EDCLASS_HIDDEN)) {
            eduiMenuAddItem(menu, eduiItemSelCreate(index, &EdLevelAttr, 0, 0, cbEdClassNewObject, theRegistry.classes[index].name));
        }
    }
    if (menu->first == NULL) {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect, "No Registered Classes"));
    }
    eduiMenuFitWidth(menu, 5);
    eduiMenuFitOnScreen(menu, 1);
    eduiMenuAttach(parent, menu);
}

void ClassEditor::AddMenuItems(eduimenu_s *menu) {
    EdClass *classes[32];
    i32 class_count;
    i32 index;
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassFileMenu, "File"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassToolsMenu, "Tools"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassSnapMenu, "Snap"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassModeMenu, "Mode"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassViewMenu, "Show/Hide"));
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassSelectClassMenu, "Select"));
    eduiMenuAddItem(menu, eduiItemSeparatorCreate(0, &EdLevelAttr));
    if (selected_objects.Count() == 0) {
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassNewMenu, "New"));
        return;
    }
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassNewMenu, "New/Copy"));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdClassDeleteObject, "Delete"));
    class_count = 0;
    for (ClassObjectListEntry *entry = selected_objects.First(); entry != NULL; entry = entry->Next()) {
        for (index = 0; index < class_count; index++) {
            if (classes[index] == entry->item.ed_class) {
                break;
            }
        }
        if (index == class_count) {
            classes[class_count++] = entry->item.ed_class;
        }
    }
    for (index = 0; index < class_count; index++) {
        classes[index]->object_interface->AddMenuItems(menu);
    }
}

/* Picks objects under the cursor ray, creates copies and deletes. */
i32 CursorTool::Process(EdInputContext &input) {
    char name[128];
    char text[128];
    VuVec &start = input.ray_start;
    VuVec &direction = input.ray_direction;
    ClassObject hover;
    i32 extend = static_cast<i32>(input.GetHold(16)) != 0;
    VuVec end;
    end.x = direction.x + start.x;
    end.y = direction.y + start.y;
    end.z = direction.z + start.z;
    i32 colour = NuRandInt();
    EdDrawBegin(0);
    EdDrawLineSegment(&start.xyz, &end.xyz, colour);
    if (NewPrim != EDDRAW_PRIM_NONE) {
        if (NewPrim == EDDRAW_PRIM_LINES || NewPrim == EDDRAW_PRIM_TRIANGLES) {
            NuPrim3DEnd();
        }
        NewPrim = EDDRAW_PRIM_NONE;
    }
    if (!theLevelEditor.GetPickingEnabled()) {
        return 0;
    }
    ClassObject after;
    if (theClassEditor.SelectedObjects().Count() > 0) {
        after = theClassEditor.SelectedObjects().First()->item;
    } else {
        after.ClearObject();
    }
    if (theClassEditor.FindNearestObject(start, direction, hover, 1)) {
        theClassEditor.SetCurrentObject(hover);
        if (input.GetPress(3) != 0.0f) {
            theClassEditor.FindNearestObject(start, direction, hover, after, 1);
            theClassEditor.SelectObject(hover, extend);
        }
        if (hover.GetAttributeData(2, EdType_String, name, sizeof(name))) {
            sprintf(text, "object : %s", name);
            theLevelEditor.AddInfoText(text);
        } else {
            theLevelEditor.AddInfoText("object : no name");
        }
    } else {
        hover.ClearObject();
        theClassEditor.SetCurrentObject(hover);
        if (input.GetPress(11) != 0.0f && after.IsValid()) {
            theClassEditor.CreateObject(after);
        }
    }
    if (input.GetPress(12) != 0.0f) {
        theClassEditor.DestroySelectedObjects();
    }
    if (!hover.IsValid() && input.GetPress(3) != 0.0f) {
        hover.ClearObject();
        theClassEditor.SelectObject(hover, 0);
    }
    return 0;
}

void ClassEditor::Process(EdInputContext &input) {
    UpdateSnapRay(input.ray_direction);
    UpdateSelectedObjects(input);
    UpdateClassFilter(input);
    if (menu != NULL) {
        theLevelEditor.SetPickingEnabled(0);
        theLevelEditor.SetMenuButtonEnabled(0);
        NuFntSet(EdLevelFnt);
        NuFntScale(EdLevelFntScale, EdLevelFntScale);
        eduiMenuProcess(menu, input.delta_time, input.pad);
    }
    if (menu != NULL) {
        return;
    }
    if (input.GetHold(13) != 0.0f) {
        return;
    }
    theLevelEditor.SetPickingEnabled(1);
    theLevelEditor.SetMenuButtonEnabled(1);
    sphere_colour = 0xff808080;
    i32 handled = thePropertyTool.Process(input);
    if (!handled) {
        if (input.GetPress(5) != 0.0f) {
            SetMode(0);
        }
        if (input.GetPress(6) != 0.0f) {
            SetMode(3);
        }
        if (input.GetPress(7) != 0.0f) {
            SetMode(4);
        }
        if (input.GetPress(8) != 0.0f) {
            SetMode(5);
        }
        if (input.GetPress(37) != 0.0f) {
            ClassObject nearest;
            if (FindNearestObject(input.ray_start, input.ray_direction, nearest, 1)) {
                DestroySelectedObjects();
            } else {
                cbEdCopySelectedObject(input);
            }
        }
        if (manipulator == NULL) {
            manipulator = &theDefaultManipulator;
        }
        handled = manipulator->Process(input, selected_objects);
    }
    if (active_tool != NULL && !handled) {
        active_tool->Process(input);
    }
    if (selected_objects.Count() <= 0) {
        return;
    }
    if (input.GetPress(9) != 0.0f) {
        FocusSelected();
    }
    if (input.GetPress(10) != 0.0f) {
        ViewSelected();
    }
    ClassObjectListEntry *entry = selected_objects.First();
    while (entry != NULL) {
        theRegistry.ClassIFaceProcess(entry->item.ed_class, entry->item.object, input);
        entry = entry->Next();
    }
    if (input.GetPress(39) != 0.0f) {
        VuVec position;
        selected_objects.First()->item.GetAttributeData(8, EdType_VuVec, &position, 0);
        theLevelEditor.SetCameraPosition(position);
        thePropertyTool.Process(input);
        if (mode == 0) {
            mode = 3;
        }
        SetMode(mode);
        eduiSetActiveMenu(edLevelActiveMenu != NULL ? edLevelActiveMenu : edLevelPinnedMenu);
    }
}
