#include "editScript.h"
#include "../globals.h"
#include "../langID.h"
#include "../version.h"
#include "../states/editing_ww.h"
#include "../cObjectUserData.h"
#include "../databanks/imageSets.h"
#include "../databanks/sounds.h"
#include "../databanks/anims.h"
#include "../states/dialog.h"
#include "../games/editor.h"
#include "../games/wwdObject.h"
#include "../../shared/gcnWidgets/wInventory.h"
#include "../../shared/gcnWidgets/wTextDropDown.h"
#include "../../shared/gcnWidgets/wListbox.h"
#include "../../shared/gcnWidgets/wTextBox.h"
#include "imagePicker.h"
#include "winInventoryPickbox.h"
#include "pickRectGeometry.h"
#include "cannonGeometry.h"
#include <algorithm>
#ifdef WAPMAP_ENABLE_IMGUI
#include "nativeInventoryUi.h"
#include "nativeTextInput.h"
#include "../legacyText.h"
#include "../windows/assetBrowserUi.h"
#endif

extern HGE *hge;

namespace {
    using Games::Field;
    using Numbers = std::vector<int>;

    constexpr int MARGIN = 5, ROW_HEIGHT = 25, FIELD_WIDTH = 75, IMAGE_SIZE = 48, SLOT_SIZE = 50, ICON_SIZE = 32;

    class OptionsModel : public gcn::ListModel {
    public:
        std::vector<std::string> texts;

        std::string getElementAt(int i) override { return i < 0 || i >= getNumberOfElements() ? "" : texts[i]; }
        int getNumberOfElements() override { return static_cast<int>(texts.size()); }
    };

    // Keeps its height when there are fewer rows than fit.
    class FixedListBox : public SHR::ListBox {
    public:
        FixedListBox(gcn::ListModel *model, int rows, int padding = 0) : SHR::ListBox(model), rows(rows), padding(padding) {}

        void logic() override { setHeight(GetFullHeight()); }
        void SetRows(int count) { rows = count; }
        int GetFullHeight() const { return rows * (static_cast<int>(getRowHeight()) + 3) + padding; }

    private:
        int rows, padding;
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
        return !field.options.empty() && std::ranges::all_of(field.options, [](const auto &o) { return o.gap || !o.icon.empty(); });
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
        SHR::But *unlink = nullptr;
        SHR::DropDown *dropDown = nullptr;
        SHR::TextDropDown *asset = nullptr; // a sound or an animation
        SHR::ListBox *list = nullptr;
        SHR::TextBox *box = nullptr; // for more than one line
        cImagePicker *images = nullptr;
#ifdef WAPMAP_ENABLE_IMGUI
        std::string nativeText; // of the box, in UTF-8
#endif
        std::vector<SHR::RadBut *> radios;
        std::vector<SHR::But *> icons; // null for a gap
        std::vector<SHR::TextField *> texts;
        std::vector<SHR::InvTab *> slots;

        // Of a grid of images or a separator line, within the window's content.
        int x = 0, y = 0, columns = 1, cellWidth = 0, cellHeight = 0;
        int hintY = -1;
        int selected = -1; // of the listed links
        std::vector<std::string> captions; // of images
    };

    cEditObjScript::cEditObjScript(WWD::Object *obj, State::EditingWW *st, Games::Game &game) : cObjEdit(obj, st) {
        const auto object = Games::ToScript(*hTempObj);
        auto context = st->GetScriptContext(object.params[Games::ParamX], object.params[Games::ParamY]);
        context.id = hOrigObj->GetParam(WWD::Param_ID); // the copy gets it when it's saved
        context.isNew = GV->tempObjBeingCreated != nullptr;
        hForm = game.OpenEditor(object, context);

        win = new SHR::Win(&GV->gcnParts, hForm ? Games::GetText(hForm->GetTitle()) : "");
        win->setClose(true);
        win->addActionListener(hAL);
        win->setShadow(false);
        st->conMain->add(win, st->vPort->GetX(), 0);
        win->add(vpAdv);
        win->add(_butSave);
        if (hForm) {
            if (!hForm->IsSingle()) win->add(_butAddNext);
            ApplyObject();
            vInitial = GetEdited();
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
        if (!ObjectSaved()) for (auto *object : vOthers) hState->GetActivePlane()->DeleteObject(object);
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
        hTooltip.UpdateTooltip(false);
        hHinted = nullptr;
        hPlayer.reset();
        labNext.reset();
        vControls.clear();
    }

    // Those in the window. Fields for "add next" are laid out last.
    std::vector<const Field *> cEditObjScript::GetOrderedFields() const {
        std::vector<const Field *> result;
        for (const bool next : {false, true})
            for (const auto &field : hForm->GetFields())
                if (field.forNext == next && field.kind != Field::Handle) result.push_back(&field);
        return result;
    }

    // Whether the widgets still fit the fields, regardless of what's in them.
    bool cEditObjScript::MatchesFields() const {
        return std::ranges::equal(vControls, GetOrderedFields(), [](const auto &control, const Field *field) {
            const auto &a = control->field, &b = *field;
            return a.kind == b.kind && a.id == b.id && a.label == b.label && a.min == b.min && a.max == b.max &&
                   a.forNext == b.forNext && a.pickHeight == b.pickHeight && a.pickTile == b.pickTile && a.unusable == b.unusable &&
                   a.rows == b.rows && a.columns == b.columns && a.upwards == b.upwards && a.sameRow == b.sameRow &&
                   (a.kind == Field::List || std::ranges::equal(a.options, b.options, [](const auto &x, const auto &y) {
                       return x.label == y.label && x.icon == y.icon && x.imageSet == y.imageSet && x.hint == y.hint && x.gap == y.gap;
                   }));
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
#ifndef WAPMAP_ENABLE_IMGUI
        const gcn::Rectangle before = win->getDimension(); // adding widgets can stretch the window
#endif
        const auto &fields = hForm->GetFields();
        const auto isKind = [](Field::Kind kind) { return [kind](const Field &field) { return field.kind == kind; }; };
        const bool hasSound = std::ranges::any_of(fields, isKind(Field::Sound));
        const bool hasImages = std::ranges::any_of(fields, isKind(Field::Image));
        // Many images to choose from get more columns, so that the window fits in the screen.
        const bool hasManyImages = std::ranges::any_of(fields, [](const auto &field) {
            return field.kind == Field::ImageChoice && field.options.size() > 20 && !field.columns;
        });
        int width = hasSound ? 361 : hasImages ? cImagePicker::WIDTH + 2 * MARGIN : hasManyImages ? 10 * (IMAGE_SIZE + 6) + 2 * MARGIN
            : 330;
#ifdef WAPMAP_ENABLE_IMGUI
        nativeLeastWidth = width = std::max(width, nativeLeastWidth);
        nativeBuiltWidth = nativeSize.width;
        nativeComplete = hForm->CanSave();
        width = std::max(width, nativeBuiltWidth);
#endif
        const int end = width - MARGIN;

        // Fields with short inputs are aligned in a column.
        int column = 0;
        for (const auto &field : fields)
            if (!field.label.empty() && !field.forNext && (field.kind == Field::Number || field.kind == Field::Text ||
                field.kind == Field::Choice || field.kind == Field::Point || field.kind == Field::Animation))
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

        int y = 8, lastX = 0, lastY = 0; // the end of the last row, if a number without a label can go there
        int rowX = 0, rowY = 0; // the end of the last row for fields that ask to be next to the one before
        const auto build = [&](const Field &field) {
            auto &control = *vControls.emplace_back(std::make_unique<Control>());
            control.field = field;
            const std::string label = Games::GetText(field.label);
            int rowEnd = 0;
            const auto getPlace = [&](int fieldWidth, int offset = 0) {
                std::pair place{MARGIN, y + offset};
                if (field.sameRow && rowX && rowX + 10 + fieldWidth <= end) place = {rowX + 10, rowY + offset};
                rowX = place.first + fieldWidth;
                rowY = place.second - offset;
                return place;
            };
            if (!field.sameRow) rowX = 0;
            const auto labelInColumn = [&] {
                if (label.empty()) return MARGIN;
                control.label = addLabel(control, label, MARGIN, y + 1);
                return std::max(column, MARGIN + control.label->getWidth() + 10);
            };
            switch (field.kind) {
                case Field::Label:
                    control.label = addLabel(control, label, MARGIN, y + 1);
                    y += std::max(22, control.label->getHeight() + 6);
                    break;
                case Field::Separator:
                    control.y = y + 4;
                    y += 14;
                    break;
                case Field::Checkbox: {
                    const auto place = getPlace(20 + GetTextWidth(label));
                    control.check = add(control, new SHR::CBox(GV->hGfxInterface, label), place.first, place.second);
                    control.check->adjustSize();
                    rowEnd = place.first + control.check->getWidth();
                    if (place.second == y) y += ROW_HEIGHT;
                    break;
                }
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
                    rowX = x + FIELD_WIDTH;
                    rowY = top;
                    addNumber(control, x, top, negative);
                    if (field.pickHeight || field.pickTile) control.button = addButton(control, pick, x + FIELD_WIDTH + 10, top - 2, pickWidth);
                    break;
                }
                case Field::Text: {
                    if (field.rows > 1) {
                        if (!label.empty()) {
                            control.label = addLabel(control, label, MARGIN, y + 1);
                            y += 22;
                        }
                        const int height = field.rows * (static_cast<int>(GV->fntMyriad16->GetHeight()) + 1) + 8;
                        auto *scroll = new SHR::ScrollArea();
                        control.widgets.emplace_back(scroll);
                        control.box = new SHR::TextBox();
                        control.widgets.emplace_back(control.box);
                        control.box->setFont(GV->gcnParts.gcnfntMyriad16);
                        control.box->setForegroundColor(0xFFFFFF);
                        control.box->setMinimalSize(end - MARGIN - 16, height - 8);
                        control.box->addActionListener(hAL);
                        scroll->setContent(control.box);
                        scroll->setBackgroundColor(0x3c3c3c);
                        scroll->setDimension(gcn::Rectangle(MARGIN, y, end - MARGIN, height));
                        win->add(scroll, MARGIN, y);
                        control.x = MARGIN;
                        control.y = y;
                        control.cellWidth = end - MARGIN;
                        control.cellHeight = height;
                        y += height + 6;
                        break;
                    }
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
                        const int left = labelInColumn();
                        if (control.label) control.label->setY(y + 8);
                        const int count = static_cast<int>(field.options.size()), columns = field.columns ? field.columns : count;
                        for (int i = 0; i < count; ++i) {
                            const auto &option = field.options[i];
                            const int x = left + i % columns * (ICON_SIZE + 3), top = y + i / columns * (ICON_SIZE + 3);
                            auto *icon = option.gap ? nullptr
                                : add(control, new SHR::But(GV->hGfxInterface, GV->sprIcons[Games::GetIcon(option.icon)]), x, top);
                            if (icon) icon->setDimension(gcn::Rectangle(x, top, ICON_SIZE, ICON_SIZE));
                            control.icons.push_back(icon);
                        }
                        y += (count + columns - 1) / columns * (ICON_SIZE + 3) + 2;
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
                case Field::List: {
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    for (const auto &option : field.options) control.model.texts.push_back(Games::GetText(option.label));
                    auto *list = add(control, new FixedListBox(&control.model, std::max(field.rows, static_cast<int>(field.options.size()))),
                                     MARGIN, y);
                    list->setDimension(gcn::Rectangle(MARGIN, y, end - MARGIN, list->GetFullHeight()));
                    control.list = list;
                    y += control.list->getHeight() + 6;
                    break;
                }
                case Field::Links: {
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    const int rows = field.rows ? field.rows : field.max == 1 ? 1 : 4;
                    auto *list = new FixedListBox(&control.model, rows, 12);
                    const int height = list->GetFullHeight();
#ifdef WAPMAP_ENABLE_IMGUI
                    add(control, list, MARGIN, y); // it scrolls by itself
#else
                    list->SetRows(field.max ? field.max : 100);
                    control.widgets.emplace_back(list);
                    list->addActionListener(hAL);
                    auto *scroll = new SHR::ScrollArea();
                    control.widgets.emplace_back(scroll);
                    scroll->setContent(list);
                    scroll->setBackgroundColor(0x3c3c3c);
                    scroll->setDimension(gcn::Rectangle(MARGIN, y, end - MARGIN, height));
                    win->add(scroll, MARGIN, y);
#endif
                    list->setDimension(gcn::Rectangle(MARGIN, y, end - MARGIN, height));
                    control.list = list;
                    y += height + 6;
                    const int linkWidth = std::max(GetTextWidth(GETL2S("Links", "Pick")), GetTextWidth(GETL2S("Links", "Finish"))) + 16;
                    control.button = addButton(control, GETL2S("Links", "Pick"), MARGIN, y, linkWidth);
                    control.unlink = addButton(control, GETL2S("Links", "Remove"), MARGIN + linkWidth + 10, y, 60);
                    y += 32;
                    break;
                }
                case Field::Image:
                    control.images = add(control, new cImagePicker(hState->SprBank), MARGIN, y);
                    control.images->SetField(field, true);
                    y += cImagePicker::HEIGHT + 6;
                    break;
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
                    control.columns = std::clamp((end - MARGIN) / control.cellWidth, 1, std::max(1, field.columns ? std::min(field.columns, count) : count));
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
                case Field::Handle: // on the map only
                case Field::Vector:
                    break;
                case Field::Items: {
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    const int columns = field.columns ? field.columns : 6, rows = (field.max + columns - 1) / columns;
                    for (int i = 0; i < field.max; ++i) {
                        auto *slot = add(control, new SHR::InvTab(&GV->gcnParts), MARGIN + i % columns * (SLOT_SIZE + 3),
                                         y + (field.upwards ? rows - 1 - i / columns : i / columns) * (SLOT_SIZE + 3));
                        slot->SetUnusable(field.unusable);
                        control.slots.push_back(slot);
                    }
                    y += rows * (SLOT_SIZE + 3) + 4;
                    break;
                }
                case Field::Animation: {
                    const int x = labelInColumn();
                    control.asset = add(control, new SHR::TextDropDown("", hState->hAniBank), x, y);
                    control.asset->setDimension(gcn::Rectangle(x, y, end - x, 20));
                    control.asset->SetGfx(&GV->gcnParts);
                    y += ROW_HEIGHT;
                    break;
                }
                case Field::Sound: {
                    if (!label.empty()) {
                        control.label = addLabel(control, label, MARGIN, y + 1);
                        y += 22;
                    }
                    control.asset = add(control, new SHR::TextDropDown("", hState->hSndBank), MARGIN, y);
                    control.asset->setDimension(gcn::Rectangle(MARGIN, y, end - MARGIN, 20));
                    control.asset->SetGfx(&GV->gcnParts);
                    y += ROW_HEIGHT;
                    hPlayer = std::make_unique<cSoundPlayer>(win, MARGIN, y, nullptr, GETL2S("EditObj_Dialog", "Preview"));
                    strSound.clear();
                    y += 80;
                    break;
                }
                case Field::Button: {
                    const auto place = getPlace(std::max(100, GetTextWidth(label) + 16));
                    control.button = addButton(control, label, place.first, place.second, 100);
                    if (place.second == y) y += 30;
                    break;
                }
            }
            lastX = rowEnd;
            lastY = rowEnd ? y - ROW_HEIGHT : y;
        };

        const bool hasNext = std::ranges::any_of(fields, [](const Field &field) { return field.forNext; });
        const auto ordered = GetOrderedFields();
        for (const auto *field : ordered) if (!field->forNext) build(*field);
        if (hasNext) {
            labNext = std::make_unique<SHR::Lab>(std::string(GETL2S("WinAddObjBatch", "AddNext")) + ":");
            labNext->adjustSize();
            y += 8;
            win->add(labNext.get(), MARGIN, y);
            y += 22;
            for (const auto *field : ordered) if (field->forNext) build(*field);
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
#ifdef WAPMAP_ENABLE_IMGUI
        win->setSize(width, height); // see PlaceNativeWindow
#else
        const int bottom = before.y + before.height;
        const bool resized = before.height && (before.height != height || before.width != width);
        win->setDimension(gcn::Rectangle(win->getX(), resized ? std::max(0, bottom - height) : win->getY(), width, height));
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
        if (const auto title = Games::GetText(hForm->GetTitle()); title != win->getCaption()) win->setCaption(title);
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
            for (size_t i = 0; i < control.icons.size(); ++i) {
                if (!control.icons[i]) continue;
                control.icons[i]->setHighlight(static_cast<int>(i) == selected);
                if (!field.options[i].enabled) control.icons[i]->setEnabled(false);
            }
            for (size_t i = 0; i < control.radios.size(); ++i)
                if (!field.options[i].enabled) control.radios[i]->setEnabled(false);
            if (field.kind == Field::Links) {
                if (control.label && field.invalid) control.label->setColor(0xFFFF7070);
                const auto *ids = std::get_if<Numbers>(&field.value);
                const auto *kind = hState->GetGameScript()->GetInfo().GetLinkKind(field.link);
                control.model.texts.clear();
                for (const int id : ids ? *ids : Numbers()) {
                    auto *object = kind ? hState->FindLinkedObject(*kind, field.incoming, id) : nullptr;
                    control.model.texts.push_back(!object ? "#" + std::to_string(id) + " - " + GETL2S("Links", "Missing")
                        : hState->GetObjectLabel(object) + " #" + std::to_string(id) + "  (" + std::to_string(object->GetX()) + ", " +
                          std::to_string(object->GetY()) + ")");
                }
                control.selected = std::min(control.selected, control.model.getNumberOfElements() - 1);
                if (control.list->getSelected() != control.selected) control.list->setSelected(control.selected, false);
                control.unlink->setEnabled(enabled && control.selected >= 0);
            } else if (control.list) {
                control.model.texts.clear();
                for (const auto &option : field.options) control.model.texts.push_back(Games::GetText(option.label));
                if (control.list->getSelected() != selected) control.list->setSelected(selected, false);
            }
            if (control.images) control.images->SetField(field, false);
            if (control.box && &control != edited && control.box->getText() != GetString(field.value)) {
                control.box->setText(GetString(field.value));
#ifdef WAPMAP_ENABLE_IMGUI
                control.nativeText = control.box->getText();
#endif
            }
            if (control.dropDown && control.dropDown->getSelected() != selected) control.dropDown->setSelected(selected, false);
            if (field.kind == Field::Links)
                control.button->setCaption(picked == &control ? GETL2S("Links", "Finish") : GETL2S("Links", "Pick"));
            else if (control.button && field.kind != Field::Button)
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
            if (control.asset) {
                if (&control != edited) SetTextOf(*control.asset, GetString(field.value));
                control.asset->setMarkedInvalid(field.invalid && field.enabled);
            }
            if (field.kind == Field::Sound) {
                const std::string sound = field.enabled ? GetString(field.value) : hTempObj->GetAnim();
                if (sound != strSound) {
                    strSound = sound;
                    hPlayer->SetAsset(hState->hSndBank->GetAssetByID(sound.c_str()), false);
                }
            }
        }
    }

    void cEditObjScript::ApplyOthers() {
        const auto &others = hForm->GetOthers();
        auto *plane = hState->GetActivePlane();
        while (vOthers.size() > others.size()) {
            plane->DeleteObject(vOthers.back());
            vOthers.pop_back();
        }
        for (size_t i = 0; i < others.size(); ++i) {
            const bool added = i == vOthers.size();
            if (added) {
                auto *object = new WWD::Object();
                plane->AddObjectAndCalcID(object);
                object->SetUserData(new cObjUserData(object));
                vOthers.push_back(object);
            }
            auto other = others[i];
            other.params[Games::ParamID] = vOthers[i]->GetParam(WWD::Param_ID);
            if (!added && Games::ToScript(*vOthers[i]) == other) continue;
            Games::FromScript(other, *vOthers[i]);
            GetUserDataFromObj(vOthers[i])->SyncToObj();
            hState->hPlaneData[hState->GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(vOthers[i]);
        }
    }

    void cEditObjScript::ApplyObject() {
        ApplyOthers();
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
        hLinkable = nullptr;
        // Every click is a separate link, so there's nothing to cancel.
        if (control && control->field.kind == Field::Links) hState->vPort->MarkToRedraw();
        else if (control && !accept) SetValue(*control, hPickBackup);
        if (!bRebuild) Refresh();
    }

    void cEditObjScript::ThinkLinking(Control &control, bool mouseOnMap, int x, int y) {
        auto *object = !mouseOnMap ? nullptr : hState->GetLinkableObjectAt(x, y, [&](auto *other) {
            return hForm->CanLink(control.field, Games::ToScript(*other)) ? State::EditingWW::LinkState::Possible
                                                                          : State::EditingWW::LinkState::Impossible;
        });
        if (object != hLinkable) {
            hLinkable = object;
            hState->vPort->MarkToRedraw();
        }
        if (!object || !hge->Input_KeyDown(HGEK_LBUTTON)) return;
        const int id = object->GetParam(WWD::Param_ID);
        const auto *links = std::get_if<Numbers>(&control.field.value);
        Numbers ids = links ? *links : Numbers();
        if (std::erase(ids, id) == 0) {
            if (control.field.max == 1) ids.clear();
            ids.push_back(id);
        }
        SetValue(control, ids);
    }

    void cEditObjScript::RenderLinks() {
        using LinkState = State::EditingWW::LinkState;
        for (const auto &control : vControls) {
            const auto &field = control->field;
            if (field.kind != Field::Links) continue;
            const auto *ids = std::get_if<Numbers>(&field.value);
            const auto isLinked = [&](WWD::Object *object) { return ids && std::ranges::find(*ids, object->GetParam(WWD::Param_ID)) != ids->end(); };
            if (strPicked == field.id) {
                hState->RenderLinkableObjects([&](auto *object) {
                    return !hForm->CanLink(field, Games::ToScript(*object)) ? LinkState::Impossible
                           : isLinked(object) ? LinkState::Linked : LinkState::Possible;
                }, hLinkable);
            } else if (strPicked.empty() && ids && control->selected >= 0 && control->selected < static_cast<int>(ids->size())) {
                const auto *kind = hState->GetGameScript()->GetInfo().GetLinkKind(field.link);
                auto *chosen = kind ? hState->FindLinkedObject(*kind, field.incoming, (*ids)[control->selected]) : nullptr;
                hState->RenderLinkableObjects([&](auto *object) { return object == chosen ? LinkState::Linked : LinkState::Impossible; }, nullptr);
            }
        }
    }

    // Links that other objects keep.
    void cEditObjScript::SaveLinks() {
        bool changed = false;
        for (const auto &change : hForm->GetLinkChanges()) {
            auto *holder = hState->FindLinkedObject(*change.kind, true, change.holder);
            if (!holder) continue;
            auto object = Games::ToScript(*holder);
            const int id = hOrigObj->GetParam(WWD::Param_ID);
            if (change.linked ? !Games::Link(*change.kind, object, id) : !Games::Unlink(*change.kind, object, id)) continue;
            Games::FromScript(object, *holder);
            changed = true;
        }
        if (changed) hState->MarkUnsaved();
    }

    void cEditObjScript::ThinkPicking(bool mouseOnMap, int x, int y) {
        auto &control = *GetPicked();
        if (control.field.kind == Field::Links) return ThinkLinking(control, mouseOnMap, x, y);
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
        if (control.field.pickTile) {
            auto *plane = hState->GetActivePlane();
            auto *tile = x < 0 || y < 0 ? nullptr : plane->GetTile(x / plane->GetTileWidth(), y / plane->GetTileHeight());
            const bool usable = tile && !tile->IsInvisible() && !tile->IsFilled() && tile->GetID() >= control.field.min &&
                                (!control.field.max || tile->GetID() <= control.field.max);
            set(usable ? Games::Value(tile->GetID()) : hPickBackup);
        } else if (control.field.kind == Field::Number) {
            int height = hTempObj->GetParam(WWD::Param_LocationY) - y;
            if (control.field.min || control.field.max) height = std::clamp(height, control.field.min, control.field.max);
            set(height);
        } else {
            set(Numbers{x, y});
        }
        if (hge->Input_KeyDown(HGEK_LBUTTON)) StopPicking(true);
    }

    // Handles that the object has also without the window. Only those with a field in the window can be used.
    bool cEditObjScript::ThinkNumberHandles(bool mouseOnMap, int x, int y) {
        if (hNumberHandle && !hge->Input_GetKeyState(HGEK_LBUTTON)) {
            hNumberHandle.reset();
            hState->vPort->MarkToRedraw();
            return true;
        }
        if (!hNumberHandle && (!strHandle.empty() || !mouseOnMap)) return false;
        if (!hNumberHandle) {
            const auto handles = hState->GetScriptHandles(hTempObj);
            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            const auto *handle = hState->FindScriptHandle(handles, mx, my);
            if (!handle || !std::ranges::all_of(handle->inputs, [&](const auto &input) {
                    return std::ranges::find(hForm->GetFields(), input, &Field::id) != hForm->GetFields().end();
                })) return false;
            hState->SetHandleCursor(handle->stepX, handle->stepY);
            if (!hge->Input_KeyDown(HGEK_LBUTTON)) return false;
            const auto [handleX, handleY] = handle->GetPlace();
            hNumberHandle = *handle;
            hNumberHandleObject = Games::ToScriptAsDrawn(*hTempObj);
            iHandleX = static_cast<int>(std::lround(handleX)) - x;
            iHandleY = static_cast<int>(std::lround(handleY)) - y;
            hState->vPort->MarkToRedraw();
            return true;
        }
        hState->SetHandleCursor(hNumberHandle->stepX, hNumberHandle->stepY);
        if (mouseOnMap) SetNumberHandle(x + iHandleX, y + iHandleY);
        return true;
    }

    void cEditObjScript::SetNumberHandle(double x, double y) {
        const auto numbers = hState->DragScriptHandle(hNumberHandleObject, *hNumberHandle, x, y);
        auto current = Games::ToScriptAsDrawn(*hTempObj);
        bool changed = false;
        for (size_t i = 0; i < numbers.size(); ++i)
            if (*Games::FindNumberField(current, hNumberHandle->fields[i]) != numbers[i] && hForm->Set(hNumberHandle->inputs[i], numbers[i]))
                changed = true;
        if (!changed) return;
        ApplyObject();
        hState->vPort->MarkToRedraw();
        Update();
    }

    bool cEditObjScript::ThinkHandles(bool mouseOnMap, int x, int y) {
        if (ThinkNumberHandles(mouseOnMap, x, y)) return true;
        // Setting a value replaces the fields, so they aren't kept.
        const auto set = [&](const Games::Value &value) {
            hForm->Set(strHandle, value);
            ApplyObject();
            hState->vPort->MarkToRedraw();
            Update();
        };
        if (!strHandle.empty()) {
            const auto &fields = hForm->GetFields();
            const auto handle = std::ranges::find(fields, strHandle, &Field::id);
            if (handle == fields.end() || !hge->Input_GetKeyState(HGEK_LBUTTON)) strHandle.clear();
            else if (mouseOnMap && !(handle->value == Games::Value(Numbers{x + iHandleX, y + iHandleY})))
                set(Numbers{x + iHandleX, y + iHandleY});
            return true;
        }
        if (!mouseOnMap || !hge->Input_KeyDown(HGEK_LBUTTON)) return false;
        // The size of the image, as if the object was in the place of the handle.
        const auto bounds = cObjEdit::GetDragArea();
        const int fromX = x + hTempObj->GetParam(WWD::Param_LocationX), fromY = y + hTempObj->GetParam(WWD::Param_LocationY);
        for (const auto &field : hForm->GetFields()) {
            if (field.kind != Field::Handle || !field.enabled) continue;
            const int handleX = GetNumber(field.value, 0), handleY = GetNumber(field.value, 1);
            if (fromX - handleX < bounds.x1 || fromX - handleX > bounds.x2 || fromY - handleY < bounds.y1 || fromY - handleY > bounds.y2)
                continue;
            strHandle = field.id;
            iHandleX = handleX - x;
            iHandleY = handleY - y;
            hPickBackup = field.value;
        }
        if (strHandle.empty()) return false;
        set(hPickBackup);
        return true;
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
        else if (!_bDragging && ThinkHandles(mouseOnMap, hState->Scr2WrdX(plane, mx), hState->Scr2WrdY(plane, my))) bAllowDragging = false;

        const auto *picking = GetPicked();
        bool valid = hForm->CanSave() && (!picking || picking->field.kind == Field::Links) && !bRebuild;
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
                if (field.kind == Field::Button) Press(control);
                else if (strPicked.empty()) StartPicking(control);
                else StopPicking(false);
            } else if (source == control.unlink) {
                const auto *links = std::get_if<Numbers>(&field.value);
                if (!links || control.selected < 0 || control.selected >= static_cast<int>(links->size())) return;
                Numbers ids = *links;
                ids.erase(ids.begin() + control.selected);
                SetValue(control, ids);
            } else if (source == control.list && field.kind == Field::Links) {
                control.selected = control.list->getSelected();
                Refresh();
                hState->vPort->MarkToRedraw();
            } else if (source == control.check) {
                SetValue(control, control.check->isSelected());
            } else if (source == control.dropDown) {
                const int selected = control.dropDown->getSelected();
                if (selected >= 0 && selected < static_cast<int>(field.options.size())) SetValue(control, field.options[selected].value);
            } else if (source == control.asset) {
                SetValue(control, control.asset->getText(), true);
            } else if (source == control.box) {
                SetValue(control, control.box->getText(), true);
            } else if (source == control.images) {
                SetValue(control, control.images->GetPicked());
            } else if (source == control.list) {
                const int selected = control.list->getSelected();
                if (selected >= 0 && selected < static_cast<int>(field.options.size())) SetValue(control, field.options[selected].value);
            } else if (!control.slots.empty()) {
                Numbers items;
                for (auto *slot : control.slots) {
                    const int item = slot->GetItem().second, before = GetNumber(field.value, items.size());
                    // An item the editor doesn't know looks like an empty slot, but stays until something else is put there.
                    const bool unknown = item <= 0 && before > 0 && hState->hInvCtrl->GetItemByID(before).second <= 0;
                    items.push_back(unknown ? before : std::max(0, item));
                }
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

    void cEditObjScript::Press(Control &control) {
        const Field field = control.field;
        if (field.saves && !hForm->CanSave()) return;
        if (!field.confirm.empty() && State::MessageBox(PRODUCT_NAME, Games::GetText(field.confirm).c_str(), ST_DIALOG_ICON_QUESTION,
                                                        ST_DIALOG_BUT_YESNO) == RETURN_NO) return;
        if (SetValue(control, {}) && field.saves) {
            _butSave->setEnabled(true);
            hAL->action(gcn::ActionEvent(_butSave, ""));
        }
    }

    // A disabled button tells that the object wasn't saved.
    void cEditObjScript::Save() {
        const std::string question = hForm ? hForm->GetQuestion() : "";
        if (!hForm || (!question.empty() && State::MessageBox(PRODUCT_NAME, Games::GetText(question).c_str(), ST_DIALOG_ICON_WARNING,
                                                              ST_DIALOG_BUT_YESNO) == RETURN_NO) || !hForm->Save()) {
            _butSave->setEnabled(false);
            return;
        }
        ApplyObject();
        SaveLinks();
        if (!vOthers.empty()) hState->MarkUnsaved();
    }

    std::vector<WWD::Object *> cEditObjScript::GetOtherObjects() const {
        return vOthers;
    }

    WWD::Rect cEditObjScript::GetDragArea() {
        WWD::Rect area = cObjEdit::GetDragArea();
        for (auto *object : vOthers) {
            const auto rect = hState->SprBank->GetObjectRenderRect(object);
            area.x1 = std::min(area.x1, rect.x1);
            area.y1 = std::min(area.y1, rect.y1);
            area.x2 = std::max(area.x2, rect.x1 + rect.x2);
            area.y2 = std::max(area.y2, rect.y1 + rect.y2);
        }
        return area;
    }

    std::string cEditObjScript::GetTooltip(const gcn::Widget *widget) const {
        for (const auto &control : vControls) {
            if (std::ranges::none_of(control->widgets, [&](const auto &w) { return w.get() == widget; })) continue;
            const auto &field = control->field;
            for (size_t i = 0; i < field.options.size(); ++i)
                if ((i < control->radios.size() && control->radios[i] == widget) || (i < control->icons.size() && control->icons[i] == widget))
                    if (!field.options[i].hint.empty()) return Games::GetText(field.options[i].hint);
            return Games::GetText(field.hint);
        }
        return "";
    }

    void *cEditObjScript::GenerateNextObjectData() {
        return hForm && hForm->CanAddNext() && hForm->PrepareNext() ? hForm.release() : nullptr;
    }

    void cEditObjScript::ApplyDataFromPrevObject(void *ptr) {
        if (!ptr) return;
        hForm.reset(static_cast<Games::Form *>(ptr));
        hForm->SetMapId(hOrigObj->GetParam(WWD::Param_ID));
        hForm->Place(hTempObj->GetParam(WWD::Param_ID), hTempObj->GetParam(WWD::Param_LocationX),
                     hTempObj->GetParam(WWD::Param_LocationY));
        ApplyObject();
        Build();
    }

    void cEditObjScript::HandleEscape() {
        if (hNumberHandle) {
            const auto [x, y] = hNumberHandle->GetPlace();
            SetNumberHandle(x, y);
            hNumberHandle.reset();
            hState->vPort->MarkToRedraw();
        } else if (!strHandle.empty()) {
            hForm->Set(strHandle, hPickBackup);
            strHandle.clear();
            ApplyObject();
            hState->vPort->MarkToRedraw();
            Update();
        } else if (!strPicked.empty() && hState->hInvCtrl->IsClipboardEmpty()) StopPicking(false);
        else cObjEdit::HandleEscape();
    }

    void cEditObjScript::Suspend() {
        // Where a handle or a vector was dragged to is kept, picking is cancelled.
        strHandle.clear();
        hNumberHandle.reset();
        bDraggingVector = false;
        if (!strPicked.empty()) StopPicking(false);
        if (hPlayer) hPlayer->SetAsset(nullptr, false);
        strSound.clear();
        if (hInventory) hInventory->SetVisible(false);
        cObjEdit::Suspend();
    }

    void cEditObjScript::Resume() {
        if (hInventory) hInventory->SetVisible(true);
        if (hForm && !bRebuild) {
            // Only the sound is missing, and what is typed into the fields stays, also when it isn't valid yet.
            for (const auto &control : vControls)
                if (control->field.kind == Field::Sound && hPlayer) {
                    strSound = control->field.enabled ? GetString(control->field.value) : hTempObj->GetAnim();
                    hPlayer->SetAsset(hState->hSndBank->GetAssetByID(strSound.c_str()), false);
                }
        }
        cObjEdit::Resume();
    }

    void cEditObjScript::AssetsReplaced() {
        Clear(); // the controls point to the old ones
        bRebuild = true;
    }

    std::vector<Games::Object> cEditObjScript::GetEdited() const {
        std::vector<Games::Object> result{Games::ToScript(*hTempObj)};
        for (auto *object : vOthers) result.push_back(Games::ToScript(*object));
        return result;
    }

    bool cEditObjScript::HasUnappliedChanges(bool creating) {
        return hForm && !ObjectSaved() && (creating || GetEdited() != vInitial || !hForm->GetLinkChanges().empty());
    }

    bool cEditObjScript::HasOverlay() const { return hForm && hForm->HasOverlay(); }

    void cEditObjScript::RenderObjectOverlay() {
        if (!hForm) return;
        if (hForm->HasOverlay()) hState->RenderScriptOverlay(hTempObj, hForm->GetOverlay());
        hState->RenderScriptOverlay(hTempObj, hForm->GetLinkArrows());
        RenderLinks();
        hState->vPort->ClipScreen();
        if (!IsMovingObject()) hState->RenderScriptHandles(hTempObj, hNumberHandle ? hNumberHandle->id : "");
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

    cSprBankAssetIMG *cEditObjScript::GetOptionImage(const Field::Option &option) const {
        auto *asset = hState->SprBank->GetAssetByID(option.imageSet.c_str());
        if (!asset || asset->GetSpritesCount() <= 0) return nullptr;
        auto *image = asset->GetIMGByIterator((option.index < 0 ? hState->hInvCtrl->GetAnimFrame() : option.index) % asset->GetSpritesCount());
        return image && image->GetSprite() ? image : nullptr;
    }

    int cEditObjScript::GetHoveredOption(const Control &control, float mx, float my) const {
        int dx, dy;
        win->getAbsolutePosition(dx, dy);
        const int x = static_cast<int>(mx) - dx - control.x, y = static_cast<int>(my) - dy - win->getChildrenArea().y - control.y;
        if (x < 0 || y < 0 || x >= control.columns * control.cellWidth) return -1;
        const int option = y / control.cellHeight * control.columns + x / control.cellWidth;
        return option < static_cast<int>(control.field.options.size()) && !control.field.options[option].gap ? option : -1;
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
        const auto *widget = hState->conMain->getWidgetAt(static_cast<int>(mx), static_cast<int>(my));
        const bool hovered = widget == win;
        if (hHinted != widget) {
            hHinted = widget;
            hTooltip.UpdateTooltip(false);
            hTooltip.SetTooltip(GetTooltip(widget).c_str());
        }
        hTooltip.UpdateTooltip(hTooltip.HasTooltip());
        for (const auto &pointer : vControls) {
            const auto &control = *pointer;
            const auto &field = control.field;
            if (field.kind == Field::Separator) line(top + control.y);
            if (field.kind != Field::ImageChoice) continue;
            const int selected = GetSelected(field), hover = hovered ? GetHoveredOption(control, mx, my) : -1;
            for (int i = 0; i < static_cast<int>(field.options.size()); ++i) {
                if (field.options[i].gap) continue;
                const float x = dx + control.x + i % control.columns * control.cellWidth + control.cellWidth / 2;
                const float y = top + control.y + i / control.columns * control.cellHeight + IMAGE_SIZE / 2 + 2;
                const float half = IMAGE_SIZE / 2 + 2;
                const DWORD color = i == selected ? GV->colActive : i == hover ? GV->colFontWhite : GV->colLineBright;
                hge->Gfx_RenderLine(x - half, y - half, x + half, y - half, color);
                hge->Gfx_RenderLine(x + half, y - half, x + half, y + half, color);
                hge->Gfx_RenderLine(x + half, y + half, x - half, y + half, color);
                hge->Gfx_RenderLine(x - half, y + half, x - half, y - half, color);
                if (const auto &option = field.options[i]; !option.imageSet.empty()) { // otherwise an empty place, for "nothing"
                    auto *image = GetOptionImage(option);
                    auto *sprite = image ? image->GetSprite() : GV->sprSmiley;
                    sprite->SetColor(field.enabled ? 0xFFFFFFFF : 0x77FFFFFF);
                    if (image) image->RenderFitted(x, y, IMAGE_SIZE, option.index < 0);
                    else sprite->RenderEx(x, y, 0);
                }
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
        if (!hForm || bRebuild || nativeBusy) return;
        nativeTextFields = true;
        if (!BeginNativeWindow()) return;

        const float title = ImGui::GetFrameHeight();
        // A docked window can be narrower than the content and even than both buttons, which are then one above the other.
        const bool stacked = win->getWidth() - static_cast<int>(ImGui::GetWindowWidth()) > _butAddNext->getX();
        nativeFooterY = ImGui::GetWindowHeight() - (_butSave->getHeight() + MARGIN) * (stacked ? 2 : 1);
        const bool high = nativeFooterY - title < win->getHeight() - title - _butSave->getHeight() - MARGIN;
        const bool wide = ImGui::GetWindowWidth() < win->getWidth() + (high ? ImGui::GetStyle().ScrollbarSize : 0);
        const bool scroll = high || wide;
        ImGui::SetCursorPos({0, title});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        if (!scroll) ImGui::SetNextWindowScroll({0, 0});
        ImGui::BeginChild("form", {0, std::max(1.f, nativeFooterY - title - 2)}, ImGuiChildFlags_NavFlattened,
                          wide ? ImGuiWindowFlags_HorizontalScrollbar : scroll ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        auto *draw = ImGui::GetWindowDrawList();
        auto position = ImGui::GetWindowPos();
        position.x -= ImGui::GetScrollX();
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
            if (control.box || control.images) {
                ImGui::PushID(&control);
                ImGui::BeginDisabled(nativeAction || !field.enabled || !strPicked.empty());
                const bool picked = control.images && control.images->DrawImGui(static_cast<float>(control.images->getX()),
                                                                                static_cast<float>(control.images->getY()));
                if (picked) nativeAction = control.images;
                if (control.box) {
                    ImGui::SetCursorPos({static_cast<float>(control.x), static_cast<float>(control.y)});
                    const bool edited = MapTextInput::Multiline("##text", control.nativeText, {static_cast<float>(control.cellWidth),
                                                                                              static_cast<float>(control.cellHeight)});
                    const auto encoded = LegacyText::MapText(control.nativeText, control.nativeText.size());
                    if (!encoded || (field.invalid && field.enabled)) {
                        nativeValid = false;
                        draw->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(220, 75, 75, 255));
                    }
                    if (edited && encoded) {
                        control.box->setText(*encoded);
                        nativeAction = control.box;
                    }
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            if (field.kind != Field::ImageChoice) continue;
            ImGui::PushID(&control);
            ImGui::BeginDisabled(nativeAction || !field.enabled || !strPicked.empty());
            const int selected = GetSelected(field);
            int hovered = -1, clicked = -1;
            for (int i = 0; i < static_cast<int>(field.options.size()); ++i) {
                if (field.options[i].gap) continue;
                ImGui::PushID(i);
                const float x = static_cast<float>(control.x + i % control.columns * control.cellWidth);
                const float y = static_cast<float>(control.y + i / control.columns * control.cellHeight);
                ImGui::SetCursorPos({x, y});
                if (ImGui::InvisibleButton("##image", {static_cast<float>(control.cellWidth), static_cast<float>(control.cellHeight)},
                                           ImGuiButtonFlags_EnableNav)) clicked = i;
                const bool hover = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
                if (hover) hovered = i;
                const float center = position.x + x + control.cellWidth / 2;
                const auto &option = field.options[i];
                auto *image = GetOptionImage(option);
                const auto place = image ? image->Fit(IMAGE_SIZE, option.index < 0) : cImagePlace();
                auto *sprite = image ? image->GetSprite() : option.imageSet.empty() ? nullptr : GV->sprSmiley; // nothing in an empty place
                AssetBrowserUi::Preview(*hge, sprite, {center - IMAGE_SIZE / 2, formTop + y + 2}, IMAGE_SIZE, false, false, selected == i,
                                        hover, {1, 1}, image ? &place : nullptr);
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
        if (hPlayer) hPlayer->DrawImGui(0);
        ImGui::EndChild();
        const auto formPosition = ImGui::GetWindowPos(), formSize = ImGui::GetWindowSize();
        EndNativeWindow();
        if (hInventory) {
            hInventory->DrawImGui(nativeInventorySelection, formPosition, formSize);
            NativeInventoryUi::PreviewPayload();
        }
        if (nativeComplete && nativeSize.height <= 0) nativeSize.height = nativeHeight;
        if (nativeSize.width != nativeBuiltWidth) bRebuild = true;
    }
#endif
}
