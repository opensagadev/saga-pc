#pragma once

/* The class editor's tools and the property menus. */

#include "editor/edcontrols.h"
#include "editor/edtool.h"

#ifdef __cplusplus
/* A string member naming an editor object as "Class.Object": the button
 * picks a registered class, then one of its named objects. */
class EdClassObjectNameControl : public EdStringControl { // size 0x1c
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);
    EdClassObjectNameControl();
    virtual ~EdClassObjectNameControl();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Process(EdInputContext &input);
    virtual void Render();
    static void cbButton(eduimenu_s *parent, eduiitem_s *item, u32);
    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbSelectClass(eduimenu_s *parent, eduiitem_s *item, u32);
    static void cbSelectObject(eduimenu_s *menu, eduiitem_s *item, u32);

    ClassObject selected; // 0x10
};

/* Property menu of the objects that share one editor class. */
class PropertyMenu : public CSListLink<PropertyMenu> { // size 0x78
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(PropertyMenu));
    }

    eduimenu_s *menu;       // 0x08
    EdControl *control;     // 0x0c
    ClassObject objects[8]; // 0x10
    i32 object_count;       // 0x70
    i32 order;              // 0x74

    ~PropertyMenu() {
        Destroy();
    }

    void Destroy();
    i32 ContainsObject(ClassObject &object);
    i32 ContainsObject(void *object);
    void AddObject(ClassObject &object);
    void ClearObjecs();
    void SelectAttr(i32 selected);
};

class PropertyMenuList : public CSList<PropertyMenu> {
  public:
    PropertyMenuList();

    /* Keeps the list ordered by PropertyMenu::order. */
    void InsertSorted(PropertyMenu *menu) {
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
};

struct PropertyMenuMetrics {
    i32 x;
    i32 y;
    i32 width;
    i32 height;
};

/* Edits the properties of the class editor's selected objects through one
 * floating menu per object, thePropertyTool. */
class PropertyTool : public EdTool { // size 0x4c
  public:
    PropertyTool() {
        show_type_names = 1;
        menu_attr.background = 0x80000000;
        menu_attr.text = 0x80ff0000;
        menu_attr.highlight = 0x80804040;
        menu_attr.disabled = 0x80404040;
        selected_attr.background = 0x80000000;
        selected_attr.text = 0x80ff0000;
        selected_attr.highlight = 0x80406080;
        selected_attr.disabled = 0x80404040;
        unselected_attr.background = 0x80000000;
        unselected_attr.text = 0x80ff0000;
        unselected_attr.highlight = 0x80707080;
        unselected_attr.disabled = 0x80808080;
    }

    virtual ~PropertyTool() {
    }

    virtual void Initialise(variptr_u &, variptr_u &, i32);

    virtual char const *GetName() {
        return "Property Tool";
    }

    virtual i32 Process(EdInputContext &input);
    virtual void Render();
    void SelectAttr(i32 selected);
    void GetTypeName(EdRef *reference, char *name);
#pragma push_macro("GetClassName")
#undef GetClassName
    void GetClassName(EdRef *reference, char *name);
#pragma pop_macro("GetClassName")

    PropertyMenuList menus;      // 0x0c
    i32 show_type_names;         // 0x18
    eduiiattr_s menu_attr;       // 0x1c
    eduiiattr_s selected_attr;   // 0x2c
    eduiiattr_s unselected_attr; // 0x3c

    void AddPropertyMenuItems(eduimenu_s *menu, EdClass *ed_class, void *object, eduiitem_s *parent);
    void AutoLocateMenu(PropertyMenu *property_menu);
    PropertyMenuMetrics ediGetMenuStartMetrics();
    void SetMenuControl(eduimenu_s *menu, EdControl *control);
    bool HasActiveMenu();
    void ediMenuStoreMetrics(eduimenu_s *menu);
    void ediMenuRetrieveMetrics(eduimenu_s *menu);
    PropertyMenu *CreatePropertyMenu(ClassObject &object);
    PropertyMenu *CreateMenuFor(ClassObject &object, i32);
    PropertyMenu *FindItemMenu(PropertyMenu *menu, ClassObjectListEntry *entry);
    void BringToFront(PropertyMenu *menu);
    PropertyMenu *GetActiveMenu(PropertyMenu *menu);
    PropertyMenu *GetNextActiveMenu();
    eduimenu_s *GetNextDefaultActiveMenu(eduimenu_s *menu);
    i32 ProcessControls(EdInputContext &input);
    i32 ProcessMenu(EdInputContext &input);
    void RefreshMenuControls(PropertyMenu *property_menu);
    void RenderMenu(PropertyMenu *property_menu);
    void SetDefaultActiveMenu(PropertyMenu *menu);
    void ToggleActiveMenu();
};

/* The class editor's default tool: picks, creates and deletes objects
 * under the cursor ray. */
class CursorTool : public EdTool { // size 0xc
  public:
    virtual ~CursorTool() {
    }

    virtual void Initialise(variptr_u &, variptr_u &, i32);

    virtual char const *GetName() {
        return "Cursor Tool";
    }

    virtual i32 Process(EdInputContext &input);
    virtual void Render();
};

/* Spline editing tool; its own processing is empty. */
class SplineTool : public PropertyTool { // size 0x4c
  public:
    virtual ~SplineTool() {
    }

    virtual void Initialise(variptr_u &, variptr_u &, i32);

    virtual char const *GetName() {
        return "Spline Tool";
    }

    virtual i32 Process(EdInputContext &);
    virtual void Render();
};
#endif
