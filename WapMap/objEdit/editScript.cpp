#include "editScript.h"
#include "../globals.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../cObjectUserData.h"
#include "../databanks/imageSets.h"
#include "../databanks/sounds.h"
#include "../games/editor.h"
#include "../../shared/gcnWidgets/wInventory.h"
#include "../../shared/gcnWidgets/wTextDropDown.h"
#include "winInventoryPickbox.h"
#include "pickRectGeometry.h"
#include "cannonGeometry.h"
#include <algorithm>
#ifdef WAPMAP_ENABLE_IMGUI
#include "nativeInventoryUi.h"
#include "../windows/assetBrowserUi.h"
#endif

extern HGE *hge;

namespace {
    using Games::Field;
    using Numbers = std::vector<int>;

    constexpr int MARGIN = 5, ROW_HEIGHT = 25, FIELD_WIDTH = 75, IMAGE_SIZE = 48, SLOT_SIZE = 50;

    class OptionsModel : public gcn::ListModel {
    public:
        std::vector<std::string> texts;

        std::string getElementAt(int i) override { return i < 0 || i >= getNumberOfElements() ? "" : texts[i]; }
        int getNumberOfElements() override { return static_cast<int>(texts.size()); }
    };

    int GetNumber(const Games::Value &value) {
        const auto *number = std::get_if<int>(&value);
        return number ? *number : 0;
    }

    int GetNumber(const Games::Value &value, size_t index) {
        const auto *numbers = std::get_if<Numbers>(&value);
        return numbers && index < numbers->size() ? (*numbers)[index] : 0;
    }

    std::string GetString(const Games::Value &value) {
        const auto *text = std::get_if<std::string>(&value);
        return text ? *text : "";
    }

    int GetSelected(const Field &field) {
        for (size_t i = 0; i < field.options.size(); ++i)
            if (field.options[i].value == field.value) return static_cast<int>(i);
        return -1;
    }

    // Options may be told apart by icons only.
    bool HasIcons(const Field &field) {
        return !field.options.empty() && std::ranges::all_of(field.options, [](const auto &o) { return !o.icon.empty(); });
    }

    template <typename T>
    bool SetTextOf(T &widget, const std::string &text) {
        if (widget.getText() == text) return false;
        widget.setText(text);
        return true;
    }

#ifdef WAPMAP_ENABLE_IMGUI
    ImU32 ToImGui(DWORD color) { return IM_COL32(GETR(color), GETG(color), GETB(color), GETA(color)); }
#endif

    int GetTextWidth(const std::string &text) { return static_cast<int>(GV->fntMyriad16->GetStringWidth(text.c_str())); }
}

namespace ObjEdit {
    struct cEditObjScript::Control {
        Field field;
        std::vector<std::unique_ptr<gcn::Widget>> widgets; // owns those below
        OptionsModel model;

        SHR::Lab *label = nullptr;
        SHR::CBox *check = nullptr;
        SHR::But *button = nullptr; // also "pick"
        SHR::DropDown *dropDown = nullptr;
        SHR::TextDropDown *sound = nullptr;
        std::vector<SHR::RadBut *> radios;
        std::vector<SHR::But *> icons;
        std::vector<SHR::TextField *> texts;
        std::vector<SHR::InvTab *> slots;

        // Of a grid of images or a separator line, within the window's content.
        int x = 0, y = 0, columns = 1, cellWidth = 0, cellHeight = 0;
        int hintY = -1;
        std::vector<std::string> captions; // of images
    };

    cEditObjScript::cEditObjScript(WWD::Object *obj, State::EditingWW *st, Games::Game &game) : cObjEdit(obj, st) {
        iType = enScript;
        const auto object = Games::ToScript(*hTempObj);
        hForm = game.OpenEditor(object, st->GetScriptContext(object.params[Games::ParamX], object.params[Games::ParamY]));

        win = new SHR::Win(&GV->gcnParts, hForm ? Games::GetText(hForm->GetTitle()) : "");
        win->setClose(true);
        win->addActionListener(hAL);
        win->setShadow(false);
        st->conMain->add(win, st->vPort->GetX(), 0);
        win->add(vpAdv);
        win->add(_butAddNext);
        win->add(_butSave);
        if (hForm) {
            ApplyObject();
            Build();
        } else {
            bKill = true; // the reason is in the console
        }
        win->setY(std::max(0, st->vPort->GetY() + st->vPort->GetHeight() - win->getHeight()));
        if (hInventory) hInventory->SetPosition(win->getX() + win->getWidth(), win->getY() + win->getHeight() - hInventory->GetHeight());
#ifdef WAPMAP_ENABLE_IMGUI
        nativeWindow = true;
        win->setVisible(false);
#endif
    }

    cEditObjScript::~cEditObjScript() {
        Clear();
        hInventory.reset();
        delete win;
        hState->vPort->MarkToRedraw();
    }

    void cEditObjScript::Clear() {
#ifdef WAPMAP_ENABLE_IMGUI
        nativeIntegers.clear();
        nativeTexts.clear();
        nativeAction = nullptr;
        nativeInventoryTarget = nullptr;
#endif
        hPlayer.reset();
        labNext.reset();
        vControls.clear();
    }

    // Fields for "add next" are laid out last.
    std::vector<const Field *> cEditObjScript::GetOrderedFields() const {
        std::vector<const Field *> result;
        for (const bool next : {false, true})
            for (const auto &field : hForm->GetFields()) if (field.forNext == next) result.push_back(&field);
        return result;
    }

    // Whether the widgets still fit the fields, regardless of what's in them.
    bool cEditObjScript::MatchesFields() const {
        return std::ranges::equal(vControls, GetOrderedFields(), [](const auto &control, const Field *field) {
            const auto &a = control->field, &b = *field;
            return a.kind == b.kind && a.id == b.id && a.label == b.label && a.min == b.min && a.max == b.max &&
                   a.forNext == b.forNext && a.pickHeight == b.pickHeight && a.unusable == b.unusable &&
                   std::ranges::equal(a.options, b.options, [](const auto &x, const auto &y) {
                       return x.label == y.label && x.icon == y.icon && x.imageSet == y.imageSet && x.hint == y.hint;
                   });
        });
    }

    // The widget that caused a change may still be on the call stack, so widgets are only replaced later.
    void cEditObjScript::Update(const Control *edited) {
        if (!MatchesFields()) bRebuild = true;
        else if (!bRebuild) Refresh(edited);
    }

    void cEditObjScript::Build() {
        Clear();
        bRebuild = false;
        const auto &fields = hForm->GetFields();
        const auto isKind = [](Field::Kind kind) { return [kind](const Field &field) { return field.kind == kind; }; };
        const bool hasSound = std::ranges::any_of(fields, isKind(Field::Sound));
        const int width = hasSound ? 361 : 330, end = width - MARGIN;

        // Fields with short inputs are aligned in a column.
        int column = 0;
        for (const auto &field : fields)
            if (!field.label.empty() && !field.forNext && (field.kind == Field::Number || field.kind == Field::Text ||
                field.kind == Field::Choice || field.kind == Field::Point))
                column = std::max(column, GetTextWidth(Games::GetText(field.label)) + MARGIN + 10);
        column = std::clamp(column, 90, 170);

        const auto add = [&]<typename T>(Control &control, T *widget, int x, int y) {
            control.widgets.emplace_back(widget);
            if constexpr (!std::is_same_v<T, SHR::Lab>) widget->addActionListener(hAL);
            win->add(widget, x, y);
            return widget;
        };
        const auto addLabel = [&](Control &control, const std::string &text, int x, int y) {
            auto *label = add(control, new SHR::Lab(text), x, y);
            label->adjustSize();
            return label;
        };
        const auto addNumber = [&](Control &control, int x, int y, bool negative, int fieldWidth = FIELD_WIDTH) {
            auto *text = add(control, new SHR::TextField(), x, y);
            text->setDimension(gcn::Rectangle(x, y, fieldWidth, 20));
            text->SetNumerical(true, negative);
            control.texts.push_back(text);
        };
        const auto addButton = [&](Control &control, const std::string &text, int x, int y, int minWidth) {
            auto *button = add(control, new SHR::But(GV->hGfxInterface, text), x, y);
            button->setDimension(gcn::Rectangle(x, y, std::max(minWidth, GetTextWidth(text) + 16), 24));
            return button;
        };
        const std::string pick = GETL2S("EditObj_Warp", "Pick");
        const int pickWidth = std::max({60, GetTextWidth(pick) + 16, GetTextWidth(GETL2S("EditObj_Warp", "Unpick")) + 16});

        int y = 8, lastX = 0, lastY = 0; // the end of the last row
        const auto build = [&](const Field &field) {
            auto &control = *vControls.emplace_back(std::make_unique<Control>());
            control.field = field;
            const std::string label = Games::GetText(field.label);
            int rowEnd = 0;
            const auto labelInColumn = [&] {
                if (label.empty()) return MARGIN;
                control.label = addLabel(control, label, MARGIN, y + 1);
                return std::max(column, MARGIN + control.label->getWidth() + 10);
            };
            switch (field.kind) {
                case Field::Label:
                    control.label = addLabel(control, label, MARGIN, y + 1);
                    y += 22;
                    break;
                case Field::Separator:
                    control.y = y + 4;
                    y += 14;
                    break;
                case Field::Checkbox:
                    control.check = add(control, new SHR::CBox(GV->hGfxInterface, label), MARGIN, y);
                    control.check->adjustSize();
                    rowEnd = MARGIN + control.check->getWidth();
                    y += ROW_HEIGHT;
                    break;
                case Field::Number: {
                    const bool negative = field.min < 0 || (!field.min && !field.max);
                    int x = MARGIN, top = y;
                    if (label.empty() && lastX && lastX + 10 + FIELD_WIDTH <= end) { // belongs to the one before
                        x = lastX + 10;
                        top = lastY;
                    } else {
                        x = labelInColumn();
                        y += ROW_HEIGHT;
                    }
                    addNumber(control, x, top, negative);
                    if (field.pickHeight) control.button = addButton(control, pick, x + FIELD_WIDTH + 10, top - 2, pickWidth);
                    break;
                }
                case Field::Text: {
                    const int x = labelInColumn();
                    auto *text = add(control, new SHR::TextField(), x, y);
                    text->setDimension(gcn::Rectangle(x, y, end - x, 20));
                    text->SetNumerical(false);
                    control.texts.push_back(text);
                    y += ROW_HEIGHT;
                    break;
                }
                case Field::Choice: {
                    for (const auto &option : field.options) control.model.texts.push_back(Games::GetText(option.label));
                    const auto &texts = control.model.texts;
                    if (HasIcons(field)) {
                        int x = labelInColumn();
                        if (control.label) control.label->setY(y + 8);
                        for (size_t i = 0; i < field.options.size(); ++i, x += 35) {
                            auto *icon = add(control, new SHR::But(GV->hGfxInterface, GV->sprIcons[Games::GetIcon(field.options[i].icon)]), x, y);
                            icon->setDimension(gcn::Rectangle(x, y, 32, 32));
                            control.icons.push_back(icon);
                        }
                        y += 37;
                        break;
                    }
                    if (field.options.size() > 4) {
                        int x = labelInColumn();
                        // Long texts get a row of their own.
                        int longest = 0;
                        for (const auto &text : texts) longest = std::max(longest, GetTextWidth(text) + 30);
                        if (control.label && x + longest > end) {
                            x = MARGIN;
                            y += 20;
                        }
                        control.dropDown = add(control, new SHR::DropDown(), x, y);
                        control.dropDown->setListModel(&control.model);
                        control.dropDown->setDimension(gcn::Rectangle(x, y, end - x, 20));
                        control.dropDown->SetGfx(&GV->gcnParts);
                        control.dropDown->adjustHeight();
                        y += ROW_HEIGHT;
                        break;
                    }
                    const std::string group = std::to_string(reinterpret_cast<std::uintptr_t>(this)) + "_" + std::to_string(vControls.size());
                    int total = 0;
                    for (const auto &text : texts) {
                        auto *radio = new SHR::RadBut(GV->hGfxInterface, text, group);
                        radio->adjustSize();
                        control.radios.push_back(radio);
                        total += radio->getWidth() + 12;
                    }
                    int x = labelInColumn();
                    const bool inRow = MARGIN + total <= end;
                    if (control.label && (x + total > end || !inRow)) {
                        x = MARGIN;
                        y += 20;
                    }
                    for (auto *radio : control.radios) {
                        add(control, radio, x, y);
                        rowEnd = x + radio->getWidth();
                        lastY = y;
                        if (inRow) x = rowEnd + 12;
                        else y += 22;
                    }
                    y += inRow ? ROW_HEIGHT : 3;
                    lastX = rowEnd;
                    return;
                }
                case Field::ImageChoice: {
                    const bool hasHints = std::ranges::any_of(field.options, [](const auto &o) { return !o.hint.empty(); });
                    if (!label.empty() && !hasHints) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    int captionWidth = 0;
                    for (const auto &option : field.options) {
                        control.captions.push_back(Games::GetText(option.label));
                        captionWidth = std::max(captionWidth, GetTextWidth(control.captions.back()));
                    }
                    control.x = MARGIN;
                    control.y = y;
                    control.cellWidth = std::max(IMAGE_SIZE + 6, captionWidth + 8);
                    control.cellHeight = IMAGE_SIZE + 6 + (captionWidth ? 20 : 0);
                    const int count = static_cast<int>(field.options.size());
                    control.columns = std::clamp((end - MARGIN) / control.cellWidth, 1, std::max(1, count));
                    y += (count + control.columns - 1) / control.columns * control.cellHeight + 4;
                    if (hasHints) {
                        control.hintY = y;
                        y += 2 * static_cast<int>(GV->fntMyriad16->GetHeight()) + 6;
                    }
                    break;
                }
                case Field::Point:
                case Field::Area: {
                    const bool area = field.kind == Field::Area;
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    const char *names[] = {area ? "X1:" : "X:", area ? "Y1:" : "Y:", "X2:", "Y2:"};
                    for (int i = 0; i < (area ? 4 : 2); ++i) {
                        const int x = MARGIN + i % 2 * (FIELD_WIDTH + 38), top = y + i / 2 * ROW_HEIGHT;
                        addLabel(control, names[i], x, top + 1);
                        addNumber(control, x + 26, top, !area);
                    }
                    control.button = addButton(control, pick, MARGIN + 2 * (FIELD_WIDTH + 38), y - 2, pickWidth);
                    if (area) control.button->setHeight(ROW_HEIGHT + 24);
                    y += (area ? 2 : 1) * ROW_HEIGHT + 3;
                    break;
                }
                case Field::Vector: // on the map only
                    break;
                case Field::Items: {
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    constexpr int columns = 6;
                    for (int i = 0; i < field.max; ++i) {
                        auto *slot = add(control, new SHR::InvTab(&GV->gcnParts), MARGIN + i % columns * (SLOT_SIZE + 3),
                                         y + i / columns * (SLOT_SIZE + 3));
                        slot->SetUnusable(field.unusable);
                        control.slots.push_back(slot);
                    }
                    y += (field.max + columns - 1) / columns * (SLOT_SIZE + 3) + 4;
                    break;
                }
                case Field::Sound: {
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    control.sound = add(control, new SHR::TextDropDown("", hState->hSndBank), MARGIN, y);
                    control.sound->setDimension(gcn::Rectangle(MARGIN, y, end - MARGIN, 20));
                    control.sound->SetGfx(&GV->gcnParts);
                    y += ROW_HEIGHT;
                    hPlayer = std::make_unique<cSoundPlayer>(win, MARGIN, y, nullptr, GETL2S("EditObj_Dialog", "Preview"));
                    strSound.clear();
                    y += 80;
                    break;
                }
                case Field::Button:
                    control.button = addButton(control, label, MARGIN, y, 100);
                    y += 30;
                    break;
            }
            lastX = rowEnd;
            lastY = rowEnd ? y - ROW_HEIGHT : y;
        };

        const bool hasNext = std::ranges::any_of(fields, [](const Field &field) { return field.forNext; });
        for (const auto &field : fields) if (!field.forNext) build(field);
        if (hasNext) {
            labNext = std::make_unique<SHR::Lab>(std::string(GETL2S("WinAddObjBatch", "AddNext")) + ":");
            labNext->adjustSize();
            y += 8;
            win->add(labNext.get(), MARGIN, y);
            y += 22;
            for (const auto &field : fields) if (field.forNext) build(field);
        }

        y += 4;
        _butAddNext->setPosition(end - 205, y);
        _butSave->setPosition(end - 100, y);
#ifdef WAPMAP_ENABLE_IMGUI
        const int titleHeight = static_cast<int>(ImGui::GetFrameHeight());
#else
        const int titleHeight = win->getChildrenArea().y;
#endif
        const int height = titleHeight + y + _butSave->getHeight() + MARGIN;
        const int bottom = win->getY() + win->getHeight();
        const bool resized = win->getHeight() && (win->getHeight() != height || win->getWidth() != width);
        win->setDimension(gcn::Rectangle(win->getX(), resized ? std::max(0, bottom - height) : win->getY(), width, height));
#ifdef WAPMAP_ENABLE_IMGUI
        nativeMoved |= resized;
#endif

        const auto items = std::ranges::find_if(fields, isKind(Field::Items));
        if (items == fields.end()) {
            hInventory.reset();
#ifdef WAPMAP_ENABLE_IMGUI
            nativeInventorySelection = -1;
#endif
        } else if (!hInventory) {
            hInventory = std::make_unique<cInvPickbox>(items->unusable);
            hInventory->SetPosition(win->getX() + win->getWidth(), win->getY() + win->getHeight() - hInventory->GetHeight());
            hInventory->SetVisible(true);
#ifdef WAPMAP_ENABLE_IMGUI
            hInventory->UseNative();
#endif
        }
        Refresh();
    }

    cEditObjScript::Control *cEditObjScript::GetPicked() {
        if (strPicked.empty()) return nullptr;
        for (auto &control : vControls) if (control->field.id == strPicked) return control.get();
        return nullptr;
    }

    // Brings the widgets up to date with the script. The text being typed is left alone.
    void cEditObjScript::Refresh(const Control *edited) {
        const auto fields = GetOrderedFields();
        const auto *picked = GetPicked();
        for (auto &pointer : vControls) {
            auto &control = *pointer;
            control.field = *fields[&pointer - vControls.data()];
            const auto &field = control.field;
            const bool enabled = field.enabled && (!picked || picked == &control);
            for (auto &widget : control.widgets) {
                if (dynamic_cast<SHR::Lab *>(widget.get())) continue;
                widget->setEnabled(enabled && (!picked || widget.get() == control.button));
            }
            if (control.label) control.label->setColor(SETA(GV->colFontWhite, field.enabled ? 0xFF : 0x77));
            const int selected = GetSelected(field);

            if (control.check) control.check->setSelected(field.value == Games::Value(true));
            for (size_t i = 0; i < control.radios.size(); ++i) control.radios[i]->setSelected(static_cast<int>(i) == selected);
            for (size_t i = 0; i < control.icons.size(); ++i) control.icons[i]->setHighlight(static_cast<int>(i) == selected);
            if (control.dropDown && control.dropDown->getSelected() != selected) control.dropDown->setSelected(selected, false);
            if (control.button && field.kind != Field::Button)
                control.button->setCaption(picked == &control ? GETL2S("EditObj_Warp", "Unpick") : GETL2S("EditObj_Warp", "Pick"));

            for (size_t i = 0; i < control.texts.size(); ++i) {
                auto &text = *control.texts[i];
                if (&control != edited) {
                    const bool changed = SetTextOf(text, field.kind == Field::Text ? GetString(field.value)
                        : std::to_string(field.kind == Field::Number ? GetNumber(field.value) : GetNumber(field.value, i)));
                    (void) changed;
#ifdef WAPMAP_ENABLE_IMGUI
                    if (changed) nativeIntegers.erase(&text);
#endif
                }
                text.setMarkedInvalid(field.invalid && field.enabled);
            }
            for (size_t i = 0; i < control.slots.size(); ++i) {
                const int item = GetNumber(field.value, i);
                control.slots[i]->SetItem(item ? hState->hInvCtrl->GetItemByID(item) : cInventoryItem("", -1));
                control.slots[i]->SetBackground(static_cast<int>(i) < field.count ? field.imageSet : "");
            }
            if (control.sound) {
                if (&control != edited) SetTextOf(*control.sound, GetString(field.value));
                control.sound->setMarkedInvalid(field.invalid && field.enabled);
                const std::string sound = field.enabled ? GetString(field.value) : hTempObj->GetAnim();
                if (sound != strSound) {
                    strSound = sound;
                    hPlayer->SetAsset(hState->hSndBank->GetAssetByID(sound.c_str()), false);
                }
            }
        }
    }

    void cEditObjScript::ApplyObject() {
        const auto &object = hForm->GetObject();
        if (Games::ToScript(*hTempObj) == object) return;
        Games::FromScript(object, *hTempObj);
        GetUserDataFromObj(hTempObj)->SyncToObj();
        hState->hPlaneData[hState->GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(hTempObj);
        hState->vPort->MarkToRedraw();
    }

    bool cEditObjScript::SetValue(Control &control, const Games::Value &value, bool typed) {
        const bool accepted = hForm->Set(control.field.id, value);
        ApplyObject();
        hState->vPort->MarkToRedraw(); // a field may be shown on the map without being a part of the object yet
        Update(typed ? &control : nullptr);
        return accepted;
    }

    void cEditObjScript::SyncPosition() {
        const int x = hTempObj->GetParam(WWD::Param_LocationX), y = hTempObj->GetParam(WWD::Param_LocationY);
        const auto &object = hForm->GetObject();
        if (x == object.params[Games::ParamX] && y == object.params[Games::ParamY]) return;
        hForm->Move(x, y);
        ApplyObject();
        Update();
    }

    void cEditObjScript::ObjectMovedInsideEasyEdit(int, int) {
        if (hForm) SyncPosition();
    }

    void cEditObjScript::StartPicking(Control &control) {
        strPicked = control.field.id;
        hPickBackup = control.field.value;
        pickStart.reset();
        bAllowDragging = false;
        Refresh();
    }

    void cEditObjScript::StopPicking(bool accept) {
        auto *control = GetPicked();
        strPicked.clear();
        pickStart.reset();
        if (control && !accept) SetValue(*control, hPickBackup);
        if (!bRebuild) Refresh();
    }

    void cEditObjScript::ThinkPicking(bool mouseOnMap, int x, int y) {
        auto &control = *GetPicked();
        const auto set = [&](const Games::Value &value) {
            if (!(control.field.value == value)) SetValue(control, value);
        };
        if (control.field.kind == Field::Area) {
            if (pickStart) {
                if (!hge->Input_GetKeyState(HGEK_LBUTTON)) StopPicking(true);
                else if (mouseOnMap) {
                    const auto area = PickRectGeometry::FromDrag(pickStart->first, pickStart->second, x, y);
                    set(Numbers{area.x1, area.y1, area.x2, area.y2});
                }
            } else if (mouseOnMap && hge->Input_KeyDown(HGEK_LBUTTON)) {
                pickStart = {x, y};
                set(Numbers{x, y, x, y});
            }
            return;
        }
        if (!mouseOnMap) {
            set(hPickBackup);
            return;
        }
        if (control.field.kind == Field::Number) {
            int height = hTempObj->GetParam(WWD::Param_LocationY) - y;
            if (control.field.min || control.field.max) height = std::clamp(height, control.field.min, control.field.max);
            set(height);
        } else {
            set(Numbers{x, y});
        }
        if (hge->Input_KeyDown(HGEK_LBUTTON)) StopPicking(true);
    }

    void cEditObjScript::ThinkVector(Control &control, bool mouseOnMap, float mx, float my) {
        auto *plane = hState->GetActivePlane();
        const int x = GetUserDataFromObj(hTempObj)->GetX(), y = GetUserDataFromObj(hTempObj)->GetY();
        const bool mirrored = control.field.mirrored;
        if (bDraggingVector) {
            if (!hge->Input_GetKeyState(HGEK_LBUTTON)) {
                bDraggingVector = false;
                hState->vPort->MarkToRedraw();
                return;
            }
            if (!mouseOnMap) return;
            const auto vector = CannonGeometry::Drag(hState->Scr2WrdX(plane, mx), hState->Scr2WrdY(plane, my), x, y,
                                                     !mirrored, hge->Input_GetKeyState(HGEK_SHIFT));
            if (vector) {
                const Games::Value value = Numbers{vector->x, vector->y};
                if (!(control.field.value == value)) SetValue(control, value);
            }
            return;
        }
        if (!mouseOnMap || !control.field.enabled || !hge->Input_KeyDown(HGEK_LBUTTON)) return;
        const float dx = static_cast<float>(GetNumber(control.field.value, 0)), dy = static_cast<float>(GetNumber(control.field.value, 1));
        const float endX = hState->Wrd2ScrX(plane, x) + (mirrored ? -dx : dx) * hState->fZoom;
        const float endY = hState->Wrd2ScrY(plane, y) + dy * hState->fZoom;
        if (std::abs(mx - endX) < 30 * hState->fZoom && std::abs(my - endY) < 30 * hState->fZoom) {
            bDraggingVector = true;
            bAllowDragging = false;
            hState->vPort->MarkToRedraw();
        }
    }

    void cEditObjScript::_Think(bool bMouseConsumed) {
        if (!hForm) return;
        if (bRebuild) Build();
        if (hInventory) hInventory->Think();
        if (hPlayer) hPlayer->Update();
        SyncPosition();

        // The click that ends picking shouldn't start dragging the object.
        bAllowDragging = strPicked.empty() && !bDraggingVector;

        float mx, my;
        hge->Input_GetMousePos(&mx, &my);
        auto *hovered = hState->conMain->getWidgetAt(static_cast<int>(mx), static_cast<int>(my));
        const bool mouseOnMap = !bMouseConsumed && hovered == hState->vPort->GetWidget();
        auto *plane = hState->GetActivePlane();
        if (GetPicked()) ThinkPicking(mouseOnMap, hState->Scr2WrdX(plane, mx), hState->Scr2WrdY(plane, my));
        else if (!strPicked.empty()) strPicked.clear(); // the field is gone

        bool valid = hForm->CanSave() && strPicked.empty() && !bRebuild;
        for (size_t i = 0; i < vControls.size() && !bRebuild; ++i) {
            auto &control = *vControls[i];
            const auto &field = control.field;
            if (field.kind == Field::Vector && strPicked.empty() && !_bDragging) ThinkVector(control, mouseOnMap, mx, my);
            // Sounds are loaded in the background, so one may turn up after all.
            if (field.kind == Field::Sound && field.enabled && field.invalid &&
                hState->hSndBank->GetAssetByID(GetString(field.value).c_str())) {
                strSound.clear();
                SetValue(control, field.value, true);
            }
            for (auto *text : control.texts) if (field.enabled && text->isMarkedInvalid()) valid = false;
#ifdef WAPMAP_ENABLE_IMGUI
            if (nativeWindow) continue;
#endif
            if (field.kind == Field::ImageChoice && field.enabled && strPicked.empty() && hovered == win && hge->Input_KeyDown(HGEK_LBUTTON)) {
                const int option = GetHoveredOption(control, mx, my);
                if (option >= 0) SetValue(control, field.options[option].value);
            }
        }
        _butSave->setEnabled(valid);
    }

    void cEditObjScript::Action(const gcn::ActionEvent &actionEvent) {
        auto *source = actionEvent.getSource();
        if (source == win) {
            bKill = true;
            return;
        }
        if (!hForm || bRebuild) return;
        for (auto &pointer : vControls) {
            auto &control = *pointer;
            const auto &field = control.field;
            if (std::ranges::none_of(control.widgets, [&](const auto &widget) { return widget.get() == source; })) continue;

            if (source == control.button) {
                if (field.kind == Field::Button) SetValue(control, {});
                else if (strPicked.empty()) StartPicking(control);
                else StopPicking(false);
            } else if (source == control.check) {
                SetValue(control, control.check->isSelected());
            } else if (source == control.dropDown) {
                const int selected = control.dropDown->getSelected();
                if (selected >= 0 && selected < static_cast<int>(field.options.size())) SetValue(control, field.options[selected].value);
            } else if (source == control.sound) {
                SetValue(control, control.sound->getText(), true);
            } else if (!control.slots.empty()) {
                Numbers items;
                for (auto *slot : control.slots) items.push_back(std::max(0, slot->GetItem().second));
                SetValue(control, items);
            } else if (!control.texts.empty()) {
                if (field.kind == Field::Text) {
                    SetValue(control, control.texts[0]->getText(), true);
                    return;
                }
                Numbers numbers;
                for (auto *text : control.texts) {
                    const auto number = CoordinateNavigation::Parse(text->getText());
                    if (!number) {
                        text->setMarkedInvalid(true);
                        return;
                    }
                    numbers.push_back(*number);
                }
                const bool accepted = field.kind == Field::Number ? SetValue(control, numbers[0], true) : SetValue(control, numbers, true);
                if (!accepted) static_cast<SHR::TextField *>(source)->setMarkedInvalid(true);
            } else {
                for (size_t i = 0; i < field.options.size(); ++i)
                    if ((i < control.radios.size() && control.radios[i] == source) || (i < control.icons.size() && control.icons[i] == source)) {
                        SetValue(control, field.options[i].value);
                        break;
                    }
            }
            return;
        }
    }

    void cEditObjScript::Save() {
        if (hForm && hForm->Save()) ApplyObject();
        else _butSave->setEnabled(false);
    }

    void *cEditObjScript::GenerateNextObjectData() {
        return hForm && hForm->CanAddNext() && hForm->PrepareNext() ? hForm.release() : nullptr;
    }

    void cEditObjScript::ApplyDataFromPrevObject(void *ptr) {
        if (!ptr) return;
        hForm.reset(static_cast<Games::Form *>(ptr));
        hForm->Place(hTempObj->GetParam(WWD::Param_ID), hTempObj->GetParam(WWD::Param_LocationX),
                     hTempObj->GetParam(WWD::Param_LocationY));
        ApplyObject();
        Build();
    }

    void cEditObjScript::HandleEscape() {
        if (!strPicked.empty() && hState->hInvCtrl->IsClipboardEmpty()) StopPicking(false);
        else cObjEdit::HandleEscape();
    }

    void cEditObjScript::RenderObjectOverlay() {
        if (!hForm) return;
        hState->vPort->ClipScreen();
        auto *plane = hState->GetActivePlane();
        const float zoom = hState->fZoom;
        for (const auto &field : hForm->GetFields()) {
            const int vx = GetNumber(field.value, 0), vy = GetNumber(field.value, 1);
            if (field.kind == Field::Vector) {
                const float x = hState->Wrd2ScrX(plane, GetUserDataFromObj(hTempObj)->GetX());
                const float y = hState->Wrd2ScrY(plane, GetUserDataFromObj(hTempObj)->GetY());
                if (bDraggingVector) {
                    GV->sprArrowVerticalM->SetColor(COL_ORANGE_ARROW);
                    GV->sprArrowVerticalU->SetColor(COL_ORANGE_ARROW);
                }
                hState->RenderArrow(x, y, x + (field.mirrored ? -vx : vx) * zoom, y + vy * zoom, true, !bDraggingVector);
            } else if (field.kind == Field::Point && !field.imageSet.empty()) {
                float x = hState->Wrd2ScrX(plane, vx);
                const float y = hState->Wrd2ScrY(plane, vy);
                auto *bank = hState->SprBank->GetAssetByID(field.imageSet.c_str());
                auto *image = !bank || !bank->GetSpritesCount() ? nullptr : field.frame < 0 ? bank->GetIMGByIterator(0) : bank->GetIMGByID(field.frame);
                auto *sprite = image && image->GetSprite() ? image->GetSprite() : GV->sprSmiley;
                sprite->SetColor(0xBBFFFFFF);
                sprite->RenderEx(x, y, 0, zoom);
                x += (sprite->GetWidth() / 2 + 15) * zoom;
                const std::string label = Games::GetText(field.label);
                GV->fntMyriad16->printf(x + 1, y + 1, HGETEXT_LEFT, "~l~%s %d, %d", 0, label.c_str(), vx, vy);
                GV->fntMyriad16->printf(x, y, HGETEXT_LEFT, "~w~%s ~y~%d~w~, ~y~%d", 0, label.c_str(), vx, vy);
            }
        }
    }

    hgeSprite *cEditObjScript::GetOptionSprite(const Field::Option &option) const {
        auto *asset = option.imageSet.empty() ? nullptr : hState->SprBank->GetAssetByID(option.imageSet.c_str());
        if (!asset || asset->GetSpritesCount() <= 0) return GV->sprSmiley;
        auto *image = asset->GetIMGByIterator((option.index < 0 ? hState->hInvCtrl->GetAnimFrame() : option.index) % asset->GetSpritesCount());
        return image && image->GetSprite() ? image->GetSprite() : GV->sprSmiley;
    }

    int cEditObjScript::GetHoveredOption(const Control &control, float mx, float my) const {
        int dx, dy;
        win->getAbsolutePosition(dx, dy);
        const int x = static_cast<int>(mx) - dx - control.x, y = static_cast<int>(my) - dy - win->getChildrenArea().y - control.y;
        if (x < 0 || y < 0 || x >= control.columns * control.cellWidth) return -1;
        const int option = y / control.cellHeight * control.columns + x / control.cellWidth;
        return option < static_cast<int>(control.field.options.size()) ? option : -1;
    }

    std::string cEditObjScript::GetHint(const Control &control, int option) const {
        if (option < 0) option = GetSelected(control.field);
        if (option < 0) return "";
        const std::string label = Games::GetText(control.field.label), hint = Games::GetText(control.field.options[option].hint);
        return label.empty() || hint.empty() ? hint : label + ": " + hint;
    }

    void cEditObjScript::Draw() {
        int dx, dy;
        win->getAbsolutePosition(dx, dy);
        const int top = dy + win->getChildrenArea().y;
        const auto line = [&](int y) {
            hge->Gfx_RenderLine(dx, y, dx + win->getWidth(), y, GV->colLineDark);
            hge->Gfx_RenderLine(dx, y + 1, dx + win->getWidth(), y + 1, GV->colLineBright);
        };
        if (labNext) line(top + labNext->getY() - 6);
        float mx, my;
        hge->Input_GetMousePos(&mx, &my);
        const bool hovered = hState->conMain->getWidgetAt(static_cast<int>(mx), static_cast<int>(my)) == win;
        for (const auto &pointer : vControls) {
            const auto &control = *pointer;
            const auto &field = control.field;
            if (field.kind == Field::Separator) line(top + control.y);
            if (field.kind != Field::ImageChoice) continue;
            const int selected = GetSelected(field), hover = hovered ? GetHoveredOption(control, mx, my) : -1;
            for (int i = 0; i < static_cast<int>(field.options.size()); ++i) {
                const float x = dx + control.x + i % control.columns * control.cellWidth + control.cellWidth / 2;
                const float y = top + control.y + i / control.columns * control.cellHeight + IMAGE_SIZE / 2 + 2;
                const float half = IMAGE_SIZE / 2 + 2;
                const DWORD color = i == selected ? GV->colActive : i == hover ? GV->colFontWhite : GV->colLineBright;
                hge->Gfx_RenderLine(x - half, y - half, x + half, y - half, color);
                hge->Gfx_RenderLine(x + half, y - half, x + half, y + half, color);
                hge->Gfx_RenderLine(x + half, y + half, x - half, y + half, color);
                hge->Gfx_RenderLine(x - half, y + half, x - half, y - half, color);
                auto *sprite = GetOptionSprite(field.options[i]);
                sprite->SetColor(field.enabled ? 0xFFFFFFFF : 0x77FFFFFF);
                sprite->SetFlip(false, false, true);
                const float size = std::max(sprite->GetWidth(), sprite->GetHeight());
                sprite->RenderEx(x, y, 0, size > IMAGE_SIZE ? IMAGE_SIZE / size : 1.f);
                GV->fntMyriad16->SetColor(0xFFe1e1e1);
                if (!control.captions[i].empty())
                    GV->fntMyriad16->Render(x, y + half + 2, HGETEXT_CENTER, control.captions[i].c_str(), false);
            }
            if (control.hintY >= 0)
                GV->fntMyriad16->printfb(dx + MARGIN, top + control.hintY, win->getWidth() - 2 * MARGIN,
                                         2 * GV->fntMyriad16->GetHeight(), HGETEXT_LEFT, false, "%s", GetHint(control, hover).c_str());
        }
    }
#ifdef WAPMAP_ENABLE_IMGUI
    void cEditObjScript::DrawImGui() {
        if (!hForm || bRebuild) return;
        const auto main = ImGui::GetMainViewport()->Pos;
        if (nativeMoved && !nativePosition)
            ImGui::SetNextWindowPos({main.x + win->getX(), main.y + win->getY()}, ImGuiCond_Always);
        nativeMoved = false;
        nativeTextFields = true;
        // Before the first frame the position is relative to the map.
        const auto *viewport = ImGui::GetMainViewport();
        const float top = nativePosition && !nativeOnScreen ? NativeInventoryUi::MapOrigin().y + win->getY() : main.y + win->getY();
        nativeHeightLimit = std::max(180.f, viewport->WorkPos.y + viewport->WorkSize.y - top);
        if (!BeginNativeWindow()) return;

        const float title = ImGui::GetFrameHeight();
        nativeFooterY = ImGui::GetWindowHeight() - _butSave->getHeight() - MARGIN;
        const bool scroll = ImGui::GetWindowHeight() < win->getHeight();
        ImGui::SetCursorPos({0, title});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        if (!scroll) ImGui::SetNextWindowScroll({0, 0});
        ImGui::BeginChild("form", {0, nativeFooterY - title - 2}, ImGuiChildFlags_NavFlattened,
                          scroll ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        auto *draw = ImGui::GetWindowDrawList();
        const auto position = ImGui::GetWindowPos();
        const float formTop = position.y - ImGui::GetScrollY();
        const auto line = [&](float y) {
            draw->AddLine({position.x, y}, {position.x + win->getWidth(), y}, ToImGui(GV->colLineDark));
            draw->AddLine({position.x, y + 1}, {position.x + win->getWidth(), y + 1}, ToImGui(GV->colLineBright));
        };
        if (labNext) line(formTop + labNext->getY() - 6);
        DrawNativeControls(nullptr, 0, -static_cast<int>(title));

        for (const auto &pointer : vControls) {
            auto &control = *pointer;
            const auto &field = control.field;
            if (field.kind == Field::Separator) line(formTop + control.y);
            if (field.kind != Field::ImageChoice) continue;
            ImGui::PushID(&control);
            ImGui::BeginDisabled(nativeAction || !field.enabled || !strPicked.empty());
            const int selected = GetSelected(field);
            int hovered = -1, clicked = -1;
            for (int i = 0; i < static_cast<int>(field.options.size()); ++i) {
                ImGui::PushID(i);
                const float x = static_cast<float>(control.x + i % control.columns * control.cellWidth);
                const float y = static_cast<float>(control.y + i / control.columns * control.cellHeight);
                ImGui::SetCursorPos({x, y});
                if (ImGui::InvisibleButton("##image", {static_cast<float>(control.cellWidth), static_cast<float>(control.cellHeight)},
                                           ImGuiButtonFlags_EnableNav)) clicked = i;
                const bool hover = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
                if (hover) hovered = i;
                const float center = position.x + x + control.cellWidth / 2;
                AssetBrowserUi::Preview(*hge, GetOptionSprite(field.options[i]), {center - IMAGE_SIZE / 2, formTop + y + 2}, IMAGE_SIZE,
                                        false, false, selected == i, hover);
                const auto &caption = control.captions[i];
                if (!caption.empty())
                    WapMapImGui::BitmapText(draw, *hge, *GV->fntMyriad16,
                                            {std::floor(center - GetTextWidth(caption) / 2), formTop + y + IMAGE_SIZE + 5}, caption.c_str());
                ImGui::PopID();
            }
            ImGui::EndDisabled();
            ImGui::PopID();
            if (control.hintY >= 0) {
                ImGui::SetCursorPos({MARGIN, static_cast<float>(control.hintY)});
                WapMapImGui::WrappedBitmapText(*hge, *GV->fntMyriad16, GetHint(control, hovered).c_str(), win->getWidth() - 2.f * MARGIN);
            }
            if (clicked >= 0) SetValue(control, field.options[clicked].value);
            if (bRebuild) break;
        }
        ImGui::EndChild();
        if (hPlayer) hPlayer->DrawImGui();
        EndNativeWindow();
        if (hInventory) {
            hInventory->DrawImGui(nativeInventorySelection);
            NativeInventoryUi::PreviewPayload();
        }
    }
#endif
}
