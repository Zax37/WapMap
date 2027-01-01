#include "brushPicker.h"
#include "tilePicker.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../databanks/tiles.h"
#include "../cBrush.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#endif

#include <algorithm>
#include <cmath>

#define SLOTS_WIDTH 56 // on the left, like in the tile picker
#define SLOT_SIZE 48
#define SLOT_STEP (SLOT_SIZE + 3)
#define BRUSH_PICKER_WIDTH (SLOTS_WIDTH + 290)
#define BRUSH_PICKER_HEIGHT (30 + BRUSH_SLOTS * SLOT_STEP) // the least one
#define BRUSH_ICON 64
#define BRUSH_ROW (BRUSH_ICON + 4)
#define SETTING_ROW 25
#define SETTING_X 125
#define RELOAD_HEIGHT 42
#define SLIDERS_Y 36 // below the buttons with shapes
#define SLIDER_ROW 40
#define LIST_Y (SLIDERS_Y + SLIDER_ROW + 4)
#define TOOLS_X (SLOTS_WIDTH + 6)
#define SHAPES_X (SLOTS_WIDTH + 96) // after the buttons of tools
#define BUTTON_STEP 35
#define NO_TILE -1000 // only the frame of a tile

winBrushPicker::winBrushPicker() : cWindow(GETL2S("BrushPicker", "WinCaption"), BRUSH_PICKER_WIDTH, 300) {
    vp = new WIDG::Viewport(this, 0);
    myWin.add(vp, 0, 0);

    sliList = new SHR::Slider(0);
    sliList->setOrientation(SHR::Slider::VERTICAL);
    sliList->setDimension(gcn::Rectangle(0, 0, 15, 100));
    sliList->setMarkerLength(40);
    myWin.add(sliList, BRUSH_PICKER_WIDTH - 20, LIST_Y + 2);

    conSettings = new SHR::Container();
    conSettings->setOpaque(false);
    myWin.add(conSettings, SLOTS_WIDTH + 5, 0);

    const auto dropDown = [this](std::initializer_list<const wchar_t *> options) {
        auto *model = new cDynamicListModel();
        for (const wchar_t *option : options) model->Add(GETL2SV("BrushPicker", option));
        auto *widget = new SHR::DropDown();
        widget->SetGfx(&GV->gcnParts);
        widget->adjustHeight();
        widget->setWidth(BRUSH_PICKER_WIDTH - SLOTS_WIDTH - SETTING_X - 15);
        widget->setListModel(model);
        widget->setSelected(0);
        return widget;
    };
    const auto label = [](const wchar_t *key) {
        auto *widget = new SHR::Lab(GETL2SV("BrushPicker", key));
        widget->adjustSize();
        return widget;
    };
    const Gfx32Icons shapeIcons[] = {Icon_Point, Icon_Line, Icon_Rect};
    for (int i = 0; i < 3; ++i) {
        butShapes[i] = new SHR::But(GV->hGfxInterface, GV->sprIcons[shapeIcons[i]]);
        butShapes[i]->setDimension(gcn::Rectangle(0, 0, 32, 32));
        butShapes[i]->addActionListener(this);
        myWin.add(butShapes[i], SHAPES_X + i * BUTTON_STEP, 2);
    }
    const Gfx32Icons toolIcons[] = {Icon_Select, Icon_Erase};
    for (int i = 0; i < 2; ++i) {
        butTools[i] = new SHR::But(GV->hGfxInterface, GV->sprIcons[toolIcons[i]]);
        butTools[i]->setDimension(gcn::Rectangle(0, 0, 32, 32));
        butTools[i]->addActionListener(this);
        myWin.add(butTools[i], TOOLS_X + i * BUTTON_STEP, 2);
    }
    labPaintOn = label(L"PaintOn");
    ddPaintOn = dropDown({L"PaintEverywhere", L"PaintOnEmpty", L"PaintOnTiles"});
    labSwitching = label(L"Switching");
    labMoving = label(L"Moving");
    labAgain = label(L"Again");
    labDeleting = label(L"Deleting");

    conSliders = new SHR::Container();
    conSliders->setOpaque(false);
    conSliders->setDimension(gcn::Rectangle(SLOTS_WIDTH + 8, SLIDERS_Y, BRUSH_PICKER_WIDTH - SLOTS_WIDTH - 16, SLIDER_ROW));
    myWin.add(conSliders);

    butReload = new SHR::But(GV->hGfxInterface, GV->sprIcons[Icon_Reload]);
    butReload->setDimension(gcn::Rectangle(0, 0, 32, 32));
    butReload->addActionListener(this);
    myWin.add(butReload, SLOTS_WIDTH + 5, 0);
    labReload = new SHR::Lab(GETL2S("TilePicker", "ReloadBrushes"));
    labReload->adjustSize();
    myWin.add(labReload, SLOTS_WIDTH + 40, 0);
}

cTileImageSet *winBrushPicker::GetSet() {
    auto *es = GV->editState;
    if (!es->hParser || !es->hTileset || !es->MDI->GetActiveDoc() || !es->GetActivePlane()) return nullptr;
    return es->hTileset->GetSet(es->GetActivePlane()->GetImageSet(0));
}

std::vector<winBrushPicker::PicturePart> winBrushPicker::GetPictureParts(cBrush *brush, cTileImageSet *set, float x, float y, float size) {
    const auto &[width, tiles] = brush->GetPicture();
    if (width <= 0 || tiles.empty()) return {};
    const int height = (int(tiles.size()) + width - 1) / width;
    auto *plane = GV->editState->GetActivePlane();
    const float tileWidth = plane->GetTileWidth(), tileHeight = plane->GetTileHeight();
    const float scale = std::min({size / (width * tileWidth), size / (height * tileHeight), 1.f});
    x += (size - width * tileWidth * scale) / 2;
    y += (size - height * tileHeight * scale) / 2;
    std::vector<PicturePart> parts;
    for (int i = 0; i < int(tiles.size()); ++i) {
        auto *tile = tiles[i] >= 0 ? set->GetTile(tiles[i]) : nullptr;
        if (!tile || !tile->GetImage()) continue;
        // Whole pixels, so that there are no lines between tiles.
        const auto at = [&](float start, float tileSize, int n) { return std::round(start + tileSize * scale * n); };
        const int column = i % width, row = i / width;
        parts.push_back({tile->GetImage(), at(x, tileWidth, column), at(y, tileHeight, row), at(x, tileWidth, column + 1), at(y, tileHeight, row + 1)});
    }
    return parts;
}

winBrushPicker::SlotPicture winBrushPicker::GetSlotPicture(cTileImageSet *set, int slot) {
    const int choice = set ? set->GetBrushSlot(slot).choice : 0;
    if (choice == -BrushToolErase && HasTool(set, BrushToolErase)) return {EWW_TILE_ERASE};
    if (choice == -BrushToolSelect && HasTool(set, BrushToolSelect)) return {NO_TILE, GV->sprIcons[Icon_Select]};
    if (!set || choice < 0 || choice >= set->GetBrushesCount()) return {NO_TILE};
    auto *brush = set->GetBrushByIterator(choice);
    const auto &picture = brush->GetPicture();
    return {picture.width > 0 && !picture.tiles.empty() ? NO_TILE : brush->GetIcon(), nullptr, brush};
}

void winBrushPicker::SetShape(enBrushShape newShape) {
    shape = newShape;
    GV->editState->vTileGhosting.clear();
    GV->editState->vPort->MarkToRedraw();
}

bool winBrushPicker::HasTool(cTileImageSet *set, enBrushTool which) {
    if (which == BrushToolPaint) return true;
    auto *eraser = set ? set->GetEraser() : nullptr;
    return eraser && (which == BrushToolErase || eraser->HasStructures());
}

enBrushTool winBrushPicker::GetTool() {
    auto *set = GetSet();
    const int choice = set ? set->GetBrushSlot(set->GetBrushSlotIndex()).choice : 0;
    return choice < 0 && HasTool(set, enBrushTool(-choice)) ? enBrushTool(-choice) : BrushToolPaint;
}

void winBrushPicker::SetTool(enBrushTool newTool) {
    auto *set = GetSet();
    if (!set) return;
    const int choice = newTool == BrushToolPaint ? set->GetBrushSlot(set->GetBrushSlotIndex()).brush : -newTool;
    if (newTool == BrushToolPaint && choice < 0) return; // there was no brush in this slot yet
    Pick(set, choice);
}

void winBrushPicker::ToggleTool(enBrushTool which) {
    SetTool(GetTool() == which ? BrushToolPaint : which);
}

void winBrushPicker::ToggleShape(enBrushShape which) {
    // Selecting has no shapes, so the key means painting.
    const bool selecting = GetTool() == BrushToolSelect;
    if (selecting) SetTool(BrushToolPaint);
    SetShape(shape == which && !selecting ? BrushShapePoint : which);
}

cBrush *winBrushPicker::GetBrush(cTileImageSet *set) {
    const auto current = GetTool();
    return !set || current == BrushToolSelect ? nullptr : current == BrushToolErase ? set->GetEraser() : set->GetPickedBrush();
}

cBrushSetting *winBrushPicker::GetSlider(cBrush *brush) {
    return brush && shape != BrushShapeRectangle ? brush->GetSlider() : nullptr;
}

void winBrushPicker::RestoreSliders(cBrush *brush) {
    if (!brush) return;
    for (auto *setting : brush->GetSettings()) {
        if (setting->iType != BrushSetSlider) continue;
        auto *slider = static_cast<SHR::Slider *>(setting->hWidg);
        if (const auto known = sliderValues.find(setting->strName); known != sliderValues.end())
            slider->setValue(std::clamp<double>(known->second, slider->getScaleStart(), slider->getScaleEnd()));
    }
}

void winBrushPicker::UpdateSlider(cBrushSetting *setting) {
    const int value = std::lround(static_cast<SHR::Slider *>(setting->hWidg)->getValue());
    sliderValues[setting->strName] = value;
    const std::string caption = setting->strName + ": " + std::to_string(value);
    if (setting->labDesc->getCaption() == caption) return;
    setting->labDesc->setCaption(caption.c_str());
    setting->labDesc->adjustSize();
}

std::vector<std::pair<SHR::Lab *, gcn::Widget *>> winBrushPicker::GetRows(cBrush *brush) {
    std::vector<std::pair<SHR::Lab *, gcn::Widget *>> rows;
    if (GetTool() == BrushToolSelect) {
        rows.emplace_back(labMoving, nullptr);
        rows.emplace_back(labAgain, nullptr);
        rows.emplace_back(labDeleting, nullptr);
        rows.emplace_back(labSwitching, nullptr);
    }
    if (!brush) return rows;
    for (auto *setting : brush->GetSettings())
        if (setting->iType != BrushSetSlider) rows.emplace_back(setting->labDesc, setting->hWidg);
    if (!brush->IsEraser()) rows.emplace_back(labPaintOn, ddPaintOn);
    rows.emplace_back(labSwitching, nullptr);
    return rows;
}

void winBrushPicker::Pick(cTileImageSet *set, int choice) {
    set->PickBrush(choice);
    PickSlot(set, set->GetBrushSlotIndex());
}

void winBrushPicker::PickSlot(cTileImageSet *set, int slot) {
    set->SetBrushSlot(slot);
    GV->editState->ForgetStructures();
    GV->editState->vTileGhosting.clear();
    GV->editState->vPort->MarkToRedraw();
    GV->SetCursor(DEFAULT);
}

void winBrushPicker::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() == butReload) reload = true;
    for (int i = 0; i < 3; ++i)
        if (actionEvent.getSource() == butShapes[i]) SetShape(enBrushShape(i));
    for (int i = 0; i < 2; ++i)
        if (actionEvent.getSource() == butTools[i]) ToggleTool(enBrushTool(i + 1));
}

#ifndef WAPMAP_ENABLE_IMGUI
void winBrushPicker::Open() {
    Layout();
    myWin.setPosition(GV->editState->vPort->GetX(), GV->editState->vPort->GetY());
    myWin.setVisible(true);
    myWin.getParent()->moveToTop(&myWin);
}

void winBrushPicker::Layout() {
    auto *es = GV->editState;
    auto *set = GetSet();
    auto *brush = GetBrush(set);
    const int id = GetTool() == BrushToolSelect ? -1 : brush ? brush->GetID() : 0;
    for (int i = 0; i < 2; ++i) {
        butTools[i]->setEnabled(HasTool(set, enBrushTool(i + 1)));
        butTools[i]->setHighlight(GetTool() == i + 1);
    }
    for (int i = 0; i < 3; ++i) {
        butShapes[i]->setEnabled(GetTool() != BrushToolSelect);
        butShapes[i]->setHighlight(GetTool() != BrushToolSelect && i == shape);
    }
    myWin.setHeight(es->vPort->GetHeight());
    if (id != shownBrush) {
        // A deleted brush has already taken its settings out.
        shownBrush = id;
        conSettings->clear();
        conSliders->clear();
        RestoreSliders(brush);
        if (auto *setting = brush ? brush->GetSlider() : nullptr) {
            conSliders->add(setting->labDesc, 0, 0);
            conSliders->add(setting->hWidg, 0, 20);
        }
        int y = 0;
        for (const auto &[label, control] : GetRows(brush)) {
            conSettings->add(label, 0, y);
            if (control) conSettings->add(control, SETTING_X, y);
            y += SETTING_ROW;
        }
        settingsHeight = y;
    }
    auto *slider = GetSlider(brush);
    conSliders->setVisible(slider != nullptr);
    if (slider) UpdateSlider(slider);
    const int bottom = myWin.getHeight() - 20, settings = settingsHeight ? settingsHeight + 8 : 0;
    butReload->setY(bottom - RELOAD_HEIGHT + 4);
    labReload->setY(bottom - RELOAD_HEIGHT + 10);
    // It goes on below, next to the reload button, so that lists have where to unfold.
    const int settingsY = bottom - RELOAD_HEIGHT - settings + 4;
    conSettings->setDimension(gcn::Rectangle(SLOTS_WIDTH + 5, settingsY, BRUSH_PICKER_WIDTH - SLOTS_WIDTH - 12, settingsHeight ? bottom - settingsY : 0));
    sliList->setHeight(std::max(40, bottom - RELOAD_HEIGHT - settings - 4 - LIST_Y));
    const int scroll = set ? set->GetBrushesCount() * BRUSH_ROW + 4 - sliList->getHeight() : 0;
    sliList->setEnabled(scroll > 0);
    if (scroll > 0) sliList->setScaleEnd(scroll);
    if (scroll <= 0 || sliList->getValue() > scroll) sliList->setValue(std::max(0, scroll));
}

void winBrushPicker::Think() {
    if (!myWin.isVisible()) return;
    auto *es = GV->editState;
    if (!es->MDI->GetActiveDoc()) {
        myWin.setVisible(false);
        return;
    }
    if (reload) {
        reload = false;
        es->hTileset->ReloadBrushes();
        es->gui->focusNone();
    }
    Layout();
}
#endif

void winBrushPicker::Draw(int) {
#ifndef WAPMAP_ENABLE_IMGUI
    auto *es = GV->editState;
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    const bool hasMouse = es->conMain->getWidgetAt(mx, my) == &myWin;
    int dx, dy;
    myWin.getAbsolutePosition(dx, dy);
    const int right = dx + myWin.getWidth() - 1, top = dy + 19 + LIST_Y, height = sliList->getHeight();
    const auto line = [&](int y) {
        hge->Gfx_RenderLine(dx + SLOTS_WIDTH, y, right, y, GV->colLineDark);
        hge->Gfx_RenderLine(dx + SLOTS_WIDTH, y + 1, right, y + 1, GV->colLineBright);
    };
    line(top - 3);
    if (settingsHeight) line(dy + 17 + conSettings->getY() - 5);
    line(dy + 17 + butReload->getY() - 5);

    const int bottom = dy + myWin.getHeight() - 1;
    hge->Gfx_RenderLine(dx + SLOTS_WIDTH - 1, dy + 25, dx + SLOTS_WIDTH - 1, bottom, GV->colLineDark);
    hge->Gfx_RenderLine(dx + SLOTS_WIDTH, dy + 25, dx + SLOTS_WIDTH, bottom, GV->colLineBright);

    auto *set = GetSet();
    if (!set) return;
    const auto drawParts = [](const std::vector<PicturePart> &parts) {
        for (const auto &part : parts) {
            part.sprite->SetFlip(0, 0);
            part.sprite->SetHotSpot(0, 0);
            part.sprite->SetColor(0xFFFFFFFF);
            part.sprite->RenderStretch(part.x1, part.y1, part.x2, part.y2);
        }
    };
    for (int i = 0; i < BRUSH_SLOTS; ++i) {
        const int x = dx + 3, y = dy + 25 + i * SLOT_STEP;
        DWORD color = GV->colLineBright;
        if (i == set->GetBrushSlotIndex()) {
            color = TILE_PICK_COLOR;
        } else if (hasMouse && mx >= x && my >= y && mx <= x + SLOT_SIZE && my <= y + SLOT_SIZE) {
            color = TILE_HIGHLIGHT_COLOR;
            if (hge->Input_KeyDown(HGEK_LBUTTON)) PickSlot(set, i);
        }
        const auto picture = GetSlotPicture(set, i);
        es->hwinTilePicker->RenderSingleTile(picture.tile, x, y, SLOT_SIZE, color, false, true);
        if (picture.icon) picture.icon->Render(x + (SLOT_SIZE - 32) / 2, y + (SLOT_SIZE - 32) / 2);
        if (picture.brush) drawParts(GetPictureParts(picture.brush, set, x, y, SLOT_SIZE));
        const auto number = std::to_string(i + 1);
        GV->fntMyriad16->SetColor(0xFF000000);
        GV->fntMyriad16->Render(x + 4, y + 3, HGETEXT_LEFT, number.c_str(), 0);
        GV->fntMyriad16->SetColor(0xFFFFFFFF);
        GV->fntMyriad16->Render(x + 3, y + 2, HGETEXT_LEFT, number.c_str(), 0);
    }
    if (!set->GetBrushesCount()) {
        GV->fntMyriad16->SetColor(0xFFe1e1e1);
        GV->fntMyriad16->printf(dx + (SLOTS_WIDTH + myWin.getWidth()) / 2, top + height / 2, HGETEXT_CENTER, GETL(Lang_NoBrushes), 0);
        return;
    }
    hge->Gfx_SetClipping(dx + SLOTS_WIDTH + 2, top, myWin.getWidth() - SLOTS_WIDTH - 24, height);
    const bool overList = hasMouse && mx > dx + SLOTS_WIDTH && mx < right - 22 && my > top && my < top + height;
    if (sliList->isEnabled() && overList) sliList->setValue(sliList->getValue() - 100 * hge->Input_GetMouseWheel());
    const int scroll = sliList->getValue();
    for (int i = scroll / BRUSH_ROW; i < set->GetBrushesCount() && i * BRUSH_ROW < scroll + height; ++i) {
        const int x = dx + SLOTS_WIDTH + 6, y = top + 4 + i * BRUSH_ROW - scroll;
        auto *brush = set->GetBrushByIterator(i);
        DWORD color = GV->colLineBright;
        if (overList && my >= y && my < y + BRUSH_ROW) {
            color = TILE_HIGHLIGHT_COLOR;
            if (hge->Input_KeyDown(HGEK_LBUTTON)) Pick(set, i);
        } else if (i == set->GetPickedBrushIndex() && GetTool() == BrushToolPaint) {
            color = TILE_PICK_COLOR;
        }
        const auto parts = GetPictureParts(brush, set, x, y, BRUSH_ICON);
        es->hwinTilePicker->RenderSingleTile(parts.empty() ? brush->GetIcon() : NO_TILE, x, y, BRUSH_ICON, color, false, true);
        drawParts(parts);
        GV->fntMyriad16->SetColor(color == GV->colLineBright ? 0xFFe1e1e1 : color);
        GV->fntMyriad16->Render(x + BRUSH_ICON + 8, y + BRUSH_ICON / 2 - 10, HGETEXT_LEFT, brush->GetName(), 0);
    }
#endif
}

#ifdef WAPMAP_ENABLE_IMGUI
// The guichan window stays hidden, only settings of brushes are shared with it.
void winBrushPicker::Open() {
    if (!open) positionOnOpen = true;
    open = true;
    stopRequested = reload = false;
    scrolledTo = -1;
}

void winBrushPicker::Close() {
    open = stopRequested = reload = false;
    drafts.clear();
}

void winBrushPicker::Layout() {}

void winBrushPicker::Think() {
    if (!open || !GV->editState->_isOnTop()) return;
    if (stopRequested) {
        GV->editState->SetTool(EWW_TOOL_NONE);
        Close();
    } else if (reload) {
        reload = false;
        drafts.clear();
        shownBrush = 0;
        GV->editState->hTileset->ReloadBrushes();
        GV->editState->vPort->MarkToRedraw();
    }
}

void winBrushPicker::DrawImGui() {
    auto &e = *GV->editState;
    if (!open || !e.MDI->GetActiveDoc() || !e._isOnTop()) return;
    auto *doc = e.MDI->GetActiveDoc();
    if (positionOnOpen) {
        ImGui::SetNextWindowPos({doc->fViewportX, doc->fViewportY}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({BRUSH_PICKER_WIDTH, std::min(700.f, float(e.vPort->GetHeight()))}, ImGuiCond_FirstUseEver);
        positionOnOpen = false;
    }
    ImGui::SetNextWindowSizeConstraints({BRUSH_PICKER_WIDTH, BRUSH_PICKER_HEIGHT}, {FLT_MAX, FLT_MAX});
    const char *caption = GETL2S("BrushPicker", "WinCaption");
    const auto title = std::string(caption) + "###WapMapBrushPicker";
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoCollapse)) {
        const auto &font = *GV->fntMyriad16;
        WapMapImGui::WindowChrome(*hge, font, GV->sprTabCloseButton, caption);
        auto *draw = ImGui::GetWindowDrawList();
        const auto origin = ImGui::GetWindowPos();
        const auto size = ImGui::GetWindowSize();
        auto *set = GetSet();
        auto *picked = GetBrush(set);
        if (const int id = GetTool() == BrushToolSelect ? -1 : picked ? picked->GetID() : 0; id != shownBrush) {
            shownBrush = id;
            drafts.clear();
            RestoreSliders(picked);
        }

        for (int i = 0; set && i < BRUSH_SLOTS; ++i) {
            ImGui::PushID(i);
            ImGui::SetCursorPos({3, 27.f + i * SLOT_STEP});
            const auto p = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##slot", {SLOT_SIZE, SLOT_SIZE}, ImGuiButtonFlags_EnableNav)) PickSlot(set, i);
            const auto picture = GetSlotPicture(set, i);
            e.hwinTilePicker->DrawTileImGui(picture.tile, p, SLOT_SIZE, i == set->GetBrushSlotIndex(),
                                            ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused(), false, true);
            if (picture.icon)
                WapMapImGui::Sprite(draw, *hge, picture.icon, {p.x + (SLOT_SIZE - 32) / 2, p.y + (SLOT_SIZE - 32) / 2});
            if (picture.brush)
                for (const auto &part : GetPictureParts(picture.brush, set, p.x, p.y, SLOT_SIZE))
                    WapMapImGui::StretchSprite(draw, *hge, part.sprite, {part.x1, part.y1}, {part.x2, part.y2}, IM_COL32_WHITE);
            const auto number = std::to_string(i + 1);
            WapMapImGui::BitmapText(draw, *hge, font, {p.x + 4, p.y + 3}, number.c_str(), IM_COL32_BLACK);
            WapMapImGui::BitmapText(draw, *hge, font, {p.x + 3, p.y + 2}, number.c_str(), IM_COL32_WHITE);
            ImGui::PopID();
        }
        draw->AddLine({origin.x + SLOTS_WIDTH, origin.y + 25}, {origin.x + SLOTS_WIDTH, origin.y + size.y}, IM_COL32(86, 86, 86, 255));

        const auto rows = GetRows(picked);
        const float settings = rows.empty() ? 0 : rows.size() * float(SETTING_ROW) + 10;
        const float reloadY = size.y - RELOAD_HEIGHT, settingsY = reloadY - settings;
        for (int i = 0; i < 2; ++i) {
            const auto which = enBrushTool(i + 1);
            butTools[i]->setEnabled(HasTool(set, which));
            butTools[i]->setHighlight(GetTool() == which);
            ImGui::SetCursorPos({TOOLS_X + 1 + i * float(BUTTON_STEP), 28});
            if (WapMapImGui::GuichanControl(butTools[i], drafts)) ToggleTool(which);
        }
        for (int i = 0; i < 3; ++i) {
            butShapes[i]->setEnabled(GetTool() != BrushToolSelect);
            butShapes[i]->setHighlight(GetTool() != BrushToolSelect && i == shape);
            ImGui::SetCursorPos({SHAPES_X + 1 + i * float(BUTTON_STEP), 28});
            if (WapMapImGui::GuichanControl(butShapes[i], drafts)) SetShape(enBrushShape(i));
        }
        const float betweenX = origin.x + (TOOLS_X + 2 * BUTTON_STEP + SHAPES_X) / 2.f;
        draw->AddLine({betweenX, origin.y + 31}, {betweenX, origin.y + 57}, IM_COL32(86, 86, 86, 255));
        if (auto *setting = GetSlider(picked)) {
            UpdateSlider(setting);
            ImGui::SetCursorPos({SLOTS_WIDTH + 9, 26.f + SLIDERS_Y});
            WapMapImGui::GuichanControl(setting->labDesc, drafts);
            ImGui::SetCursorPos({SLOTS_WIDTH + 9, 46.f + SLIDERS_Y});
            if (WapMapImGui::GuichanControl(setting->hWidg, drafts)) {
                UpdateSlider(setting);
                e.vPort->MarkToRedraw();
            }
        }
        draw->AddLine({origin.x + SLOTS_WIDTH, origin.y + LIST_Y + 24}, {origin.x + size.x, origin.y + LIST_Y + 24}, IM_COL32(86, 86, 86, 128));
        ImGui::SetCursorPos({SLOTS_WIDTH + 4, 27 + LIST_Y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        if (ImGui::BeginChild("brushes", {size.x - SLOTS_WIDTH - 6, settingsY - 31 - LIST_Y}, ImGuiChildFlags_NavFlattened)) {
            if (set && !set->GetBrushesCount())
                WapMapImGui::WrappedBitmapText(*hge, font, GETL(Lang_NoBrushes), ImGui::GetContentRegionAvail().x);
            const float width = ImGui::GetContentRegionAvail().x;
            ImDrawList *list = ImGui::GetWindowDrawList();
            for (int i = 0; set && i < set->GetBrushesCount(); ++i) {
                auto *brush = set->GetBrushByIterator(i);
                const bool selected = i == set->GetPickedBrushIndex() && GetTool() == BrushToolPaint;
                ImGui::PushID(i);
                ImGui::SetCursorPos({0, float(i * BRUSH_ROW)});
                const auto p = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton("##brush", {width, BRUSH_ROW}, ImGuiButtonFlags_EnableNav)) Pick(set, i);
                const bool hovered = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
                if (selected || hovered)
                    list->AddRectFilled(p, {p.x + width, p.y + BRUSH_ROW}, ImGui::GetColorU32(WapMapImGui::Grey(selected ? 0x3e : 0x37)));
                const auto parts = GetPictureParts(brush, set, p.x + 2, p.y + 2, BRUSH_ICON);
                e.hwinTilePicker->DrawTileImGui(parts.empty() ? brush->GetIcon() : NO_TILE, {p.x + 2, p.y + 2}, BRUSH_ICON, selected, hovered, false, true);
                for (const auto &part : parts)
                    WapMapImGui::StretchSprite(list, *hge, part.sprite, {part.x1, part.y1}, {part.x2, part.y2}, IM_COL32_WHITE);
                WapMapImGui::BitmapText(list, *hge, font, {p.x + BRUSH_ICON + 10, p.y + BRUSH_ICON / 2 - 8}, brush->GetName());
                if (selected && scrolledTo != i) {
                    // Only as far as it takes to see the whole row, so that a clicked one doesn't move away from the cursor.
                    const float top = float(i * BRUSH_ROW), bottom = top + BRUSH_ROW - ImGui::GetWindowHeight();
                    if (ImGui::GetScrollY() > top) ImGui::SetScrollY(top);
                    else if (ImGui::GetScrollY() < bottom) ImGui::SetScrollY(bottom);
                    scrolledTo = i;
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);

        const auto line = [&](float y) {
            draw->AddLine({origin.x + SLOTS_WIDTH, origin.y + y}, {origin.x + size.x, origin.y + y}, IM_COL32(86, 86, 86, 128));
        };
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4, 1});
        if (!rows.empty()) {
            line(settingsY);
            float y = settingsY + 7;
            for (const auto &[label, control] : rows) {
                ImGui::SetCursorPos({SLOTS_WIDTH + 8, y + 2});
                WapMapImGui::GuichanControl(label, drafts);
                ImGui::SetCursorPos({SLOTS_WIDTH + SETTING_X + 8, y});
                if (control && WapMapImGui::GuichanControl(control, drafts)) e.vPort->MarkToRedraw();
                y += SETTING_ROW;
            }
        }
        line(reloadY);
        ImGui::SetCursorPos({SLOTS_WIDTH + 5, reloadY + 5});
        if (WapMapImGui::GuichanControl(butReload, drafts)) reload = true;
        ImGui::SetCursorPos({SLOTS_WIDTH + 44, reloadY + 12});
        WapMapImGui::GuichanControl(labReload, drafts);
        ImGui::PopStyleVar();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape))
            stopRequested = true;
    }
    ImGui::End();
    if (!visible) stopRequested = true;
}
#endif
