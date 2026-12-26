#pragma once

/* The editor's property controls. The light registration (gameapi/rtl.cpp) creates some of them too and defines
 * EdValueControl's members. */

#include "editor/edclass.h"
#include "gameapi/edtools/edui.h"
#include "nu2api/nucore/nucore_includes.h"
#include "nu2api/nucore/nustring.h"

#ifdef __cplusplus
/* Property-menu control bound to one EdRef of an edited object. Controls live
 * in theMemoryManager's size-class pools. */
class EdControl { // size 0x10
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdControl));
    }

    EdControl() {
    }

    virtual ~EdControl() {
    }

    virtual void Refresh();
    virtual void Process(EdInputContext &input);
    virtual void Render();
    virtual void AddMenuItem(struct eduimenu_s *menu, EdRef *reference, void *object);
    virtual void SetMenuItemAttr(i32 state, struct eduiitem_s *item, struct eduiiattr_s *normal, struct eduiiattr_s *highlighted);
    i32 SelectSubObject();
    static void cbSelected(struct eduimenu_s *menu, struct eduiitem_s *item, u32);
    struct eduiitem_s *item; // 0x4
    EdRef *reference;        // 0x8
    void *object;            // 0xc

    /* Drags the row's value by the cursor and analogue pad. */
    template <class T> static void Drag(eduiitem_s *item) {
        edui_prop_s *property = reinterpret_cast<edui_prop_s *>(item);
        property->button_latched = 1;
        FRAME_PAD *pad = T::Input->pad;
        f32 value = NuAToF(property->property_text);
        f32 dx;
        f32 dy;
        eduiGetCursorDelta(&dx, &dy);
        value -= dy * 100.0;
        dy = eduiGetAnalougePadValue(pad);
        value -= dy;
        char text[128];
        NuSPrintf(text, "%.2f", value);
        eduiItemPropSetText(property, text);
    }

    static EdInputContext *Input;
};

/* Numeric property row clamped to [minimum, maximum]; the button drags the
 * value with the cursor or the analogue sticks. */
/* Layout with T = f32 or i32: value_type at 0x10, format at 0x14, minimum at 0x18, maximum at 0x1c, size 0x20. */
template <class T> class EdValueControl : public EdControl {
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdValueControl));
    }

    EdValueControl(T minimum = 0, T maximum = 0) : minimum(minimum), maximum(maximum) {
    }

    virtual void AddMenuItem(eduimenu_s *menu, EdRef *member, void *target);
    virtual void Refresh();

    void GetVal(T *value) {
        reference->GetMemberData(object, value_type, value, 0);
    }

    void SetVal(T *value) {
        reference->SetMemberData(object, value_type, value, 0, NULL);
    }

    /* Drag step per unit of stick or cursor travel; finer for narrow ranges. */
    static f32 GetSensitivity(eduiitem_s *item);

    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbButton(eduimenu_s *menu, eduiitem_s *item, u32 flags);

    static f32 MouseScale;

    i32 value_type;
    char *format;
    T minimum;
    T maximum;
};

template <class T> f32 EdValueControl<T>::GetSensitivity(eduiitem_s *item) {
    EdValueControl *control = static_cast<EdValueControl *>(item->data_ptr);
    f32 sensitivity = 0.01f;
    T range = control->maximum - control->minimum;
    if (range < 5) {
        sensitivity = 0.001f;
    }
    return sensitivity;
}

class EdIntControl : public EdValueControl<i32> {
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdIntControl));
    }

    EdIntControl(i32 minimum, i32 maximum) : EdValueControl<i32>(minimum, maximum) {
        value_type = EdType_Int;
        format = "%d";
    }
};

class EdFloatControl : public EdValueControl<f32> {
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdFloatControl));
    }

    EdFloatControl() : EdValueControl<f32>(-1000000000.0f, 1000000000.0f) {
        value_type = EdType_Float;
        format = "%.2f";
    }

    EdFloatControl(f32 minimum, f32 maximum) : EdValueControl<f32>(minimum, maximum) {
        value_type = EdType_Float;
        format = "%.2f";
    }
};

/* Three "%.2f" rows (x, y, z) under an expander for a VuVec member. */
class EdVectorControl : public EdControl { // size 0x1c
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);

    EdVectorControl();

    virtual ~EdVectorControl() {
        Destroy();
    }

    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Refresh();
    void Destroy();

    void GetVal(VuVec &value) {
        reference->GetMemberData(object, EdType_VuVec, &value, 0);
    }

    void SetVal(VuVec &value) {
        reference->SetMemberData(object, EdType_VuVec, &value, 0, NULL);
    }

    static void cbButton(eduimenu_s *menu, eduiitem_s *item, u32 value);
    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbSelected(eduimenu_s *menu, eduiitem_s *item, u32);

    eduiitem_s *components[3]; // 0x10
};

/* Position, rotation and scale rows (x, y, z each) under an expander for a
 * VuMtx member; the member's attributes 8, 0x10 and 0x20 pick the groups. */
class EdMatrixControl : public EdControl { // size 0x34
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);

    EdMatrixControl();

    virtual ~EdMatrixControl() {
        Destroy();
    }

    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Refresh();
    virtual void SetMenuItemAttr(i32 mask, eduiitem_s *menu_item, eduiiattr_s *selected, eduiiattr_s *unselected);
    void Destroy();

    void GetVal(VuMtx &value) {
        reference->GetMemberData(object, EdType_VuMtx, &value, 0);
    }

    void SetVal(VuMtx &value) {
        reference->SetMemberData(object, EdType_VuMtx, &value, 0, NULL);
    }

    static void cbButton(eduimenu_s *menu, eduiitem_s *item, u32 value);
    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbSelected(eduimenu_s *menu, eduiitem_s *item, u32);

    eduiitem_s *components[9]; // 0x10
};

class EdEnumControl : public EdControl { // size 0x14
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    struct Item {
        char *name;
        i32 value;
    };

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdEnumControl));
    }

    EdEnumControl(Item *items) : items(items) {
    }

    virtual void AddMenuItem(struct eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Refresh();
    char *GetEnumString(i32 value);
    i32 FindItemValue(char *name);

    void GetVal(i32 &value) {
        reference->GetMemberData(object, EdType_Int, &value, 0);
    }

    void SetVal(i32 &value) {
        reference->SetMemberData(object, EdType_Int, &value, 0, NULL);
    }

    static void cbChanged(struct eduimenu_s *, struct eduiitem_s *item, u32);
    static void cbButton(struct eduimenu_s *menu, struct eduiitem_s *item, u32);
    static void cbSelectItem(struct eduimenu_s *menu, struct eduiitem_s *item, u32);
    static Item YesNoItems[];
    Item *items; // 0x10
};

class EdBitControl : public EdEnumControl { // size 0x18
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdBitControl));
    }

    EdBitControl(u32 bit_mask, Item *items) : EdEnumControl(items), bit_mask(bit_mask) {
    }

    void GetVal(i32 &value) {
        reference->GetMemberData(object, EdType_Int, &value, 0);
    }

    void SetVal(i32 &value) {
        reference->SetMemberData(object, EdType_Int, &value, 0, NULL);
    }

    virtual void AddMenuItem(struct eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Refresh();
    static void cbChanged(struct eduimenu_s *, struct eduiitem_s *item, u32);
    static void cbButton(struct eduimenu_s *menu, struct eduiitem_s *item, u32);
    static void cbSelectItem(struct eduimenu_s *menu, struct eduiitem_s *item, u32);

    u32 bit_mask; // 0x14
};

/* Property control for EdType_String members: the text is edited in place
 * and the button opens a text picker on it. */
class EdStringControl : public EdControl { // size 0x10
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory) {
        theMemoryManager.FreePool(memory, sizeof(EdStringControl));
    }

    EdStringControl();
    virtual ~EdStringControl();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Refresh();
    void GetVal(char *value, i32 capacity);
    void SetVal(char const *value);
    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbPress(eduimenu_s *menu, eduiitem_s *item, u32);
};

/* Property control for EdType_Colour3 members: "r g b" text, the property
 * button shows the colour and opens a colour picker. */
class EdColourControl : public EdControl { // size 0x10
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);

    EdColourControl();
    virtual ~EdColourControl();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    virtual void Refresh();

    void GetVal(NUVEC &value) {
        reference->GetMemberData(object, EdType_Colour3, &value, 0);
    }

    void SetVal(NUVEC &value) {
        reference->SetMemberData(object, EdType_Colour3, &value, 0, NULL);
    }

    static void cbButton(eduimenu_s *menu, eduiitem_s *item, u32);
    static void cbChanged(eduimenu_s *, eduiitem_s *item, u32);
    static void cbColourSelected(eduimenu_s *menu, eduiitem_s *item, u32 flags);
};

/* Property control for a sound effect name: the button lists every sound
 * effect, and picking one plays it and stores its name. */
class EdSfxNameControl : public EdStringControl { // size 0x10
  public:
    static void *operator new(size_t size) {
        return theMemoryManager.AllocPool(size, 1);
    }

    static void operator delete(void *memory);

    EdSfxNameControl();
    virtual ~EdSfxNameControl();
    virtual void AddMenuItem(eduimenu_s *menu, EdRef *reference, void *object);
    static void cbChanged(eduimenu_s *, eduiitem_s *, u32);
    static void cbButton(eduimenu_s *menu, eduiitem_s *item, u32);
    static void cbSelectSfx(eduimenu_s *menu, eduiitem_s *item, u32);
};
#endif
