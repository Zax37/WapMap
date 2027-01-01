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

#define BRUSH_PICKER_WIDTH 290
#define BRUSH_ICON 64
#define BRUSH_ROW (BRUSH_ICON + 4)
#define SETTING_ROW 25
#define SETTING_X 125
#define RELOAD_HEIGHT 42
#define SLIDERS_Y 36 // below the buttons with shapes
#define SLIDER_ROW 40
#define LIST_Y (SLIDERS_Y + SLIDER_ROW + 4)
#define TOOLS_X 6
#define SHAPES_X 96 // after the buttons of tools
#define BUTTON_STEP 35
#define NO_TILE -1000 // only the frame of a tile

// The key that chooses a brush, see BrushHotkeys.
static std::string GetKeyName(int brush) {
    return brush < 9 ? std::to_string(brush + 1) : brush == 9 ? "0" : "";
}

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
    myWin.add(conSettings, 5, 0);

    const auto dropDown = [this](std::initializer_list<const wchar_t *> options) {
        auto *model = new cDynamicListModel();
        for (const wchar_t *option : options) model->Add(GETL2SV("BrushPicker", option));
        auto *widget = new SHR::DropDown();
        widget->SetGfx(&GV->gcnParts);
        widget->adjustHeight();
        widget->setWidth(BRUSH_PICKER_WIDTH - SETTING_X - 15);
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
    conSliders->setDimension(gcn::Rectangle(8, SLIDERS_Y, BRUSH_PICKER_WIDTH - 16, SLIDER_ROW));
    myWin.add(conSliders);

    butReload = new SHR::But(GV->hGfxInterface, GV->sprIcons[Icon_Reload]);
    butReload->setDimension(gcn::Rectangle(0, 0, 32, 32));
    butReload->addActionListener(this);
    myWin.add(butReload, 5, 0);
    labReload = new SHR::Lab(GETL2S("TilePicker", "ReloadBrushes"));
    labReload->adjustSize();
    myWin.add(labReload, 40, 0);
}

cTileImageSet *winBrushPicker::GetSet() {
    auto *es = GV->editState;
    if (!es->hParser || !es->hTileset || !es->MDI->GetActiveDoc() || !es->GetActivePlane()) return nullptr;
    return es->hTileset->GetSet(es->GetActivePlane()->GetImageSet(0));
}

std::vector<winBrushPicker::PicturePart> winBrushPicker::GetPictureParts(cBrush *brush, cTileImageSet *set, float x, float y) {
    const auto &[width, tiles] = brush->GetPicture();
    if (width <= 0 || tiles.empty()) return {};
    const int height = (int(tiles.size()) + width - 1) / width;
    auto *plane = GV->editState->GetActivePlane();
    const float tileWidth = plane->GetTileWidth(), tileHeight = plane->GetTileHeight();
    const float scale = std::min({BRUSH_ICON / (width * tileWidth), BRUSH_ICON / (height * tileHeight), 1.f});
    x += (BRUSH_ICON - width * tileWidth * scale) / 2;
    y += (BRUSH_ICON - height * tileHeight * scale) / 2;
    std::vector<PicturePart> parts;
    for (int i = 0; i < int(tiles.size()); ++i) {
        auto *tile = tiles[i] >= 0 ? set->GetTile(tiles[i]) : nullptr;
        if (!tile || !tile->GetImage()) continue;
        // Whole pixels, so that there are no lines between tiles.
        const auto at = [&](float start, float size, int n) { return std::round(start + size * scale * n); };
        const int column = i % width, row = i / width;
        parts.push_back({tile->GetImage(), at(x, tileWidth, column), at(y, tileHeight, row), at(x, tileWidth, column + 1), at(y, tileHeight, row + 1)});
    }
    return parts;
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
    return HasTool(GetSet(), tool) ? tool : BrushToolPaint;
}

void winBrushPicker::SetTool(enBrushTool newTool) {
    tool = newTool;
    GV->editState->ForgetStructures();
    GV->editState->vTileGhosting.clear();
    GV->editState->vPort->MarkToRedraw();
    GV->SetCursor(DEFAULT);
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

void winBrushPicker::Pick(cTileImageSet *set, int brush) {
    set->PickBrush(brush);
    SetTool(BrushToolPaint);
    GV->editState->vTileGhosting.clear();
    GV->editState->vPort->MarkToRedraw();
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
    conSettings->setDimension(gcn::Rectangle(5, settingsY, BRUSH_PICKER_WIDTH - 12, settingsHeight ? bottom - settingsY : 0));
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
        hge->Gfx_RenderLine(dx, y, right, y, GV->colLineDark);
        hge->Gfx_RenderLine(dx, y + 1, right, y + 1, GV->colLineBright);
    };
    line(top - 3);
    if (settingsHeight) line(dy + 17 + conSettings->getY() - 5);
    line(dy + 17 + butReload->getY() - 5);

    auto *set = GetSet();
    if (!set) return;
    if (!set->GetBrushesCount()) {
        GV->fntMyriad16->SetColor(0xFFe1e1e1);
        GV->fntMyriad16->printf(dx + myWin.getWidth() / 2, top + height / 2, HGETEXT_CENTER, GETL(Lang_NoBrushes), 0);
        return;
    }
    hge->Gfx_SetClipping(dx + 2, top, myWin.getWidth() - 24, height);
    const bool overList = hasMouse && mx > dx && mx < right - 22 && my > top && my < top + height;
    if (sliList->isEnabled() && overList) sliList->setValue(sliList->getValue() - 100 * hge->Input_GetMouseWheel());
    const int scroll = sliList->getValue();
    for (int i = scroll / BRUSH_ROW; i < set->GetBrushesCount() && i * BRUSH_ROW < scroll + height; ++i) {
        const int x = dx + 6, y = top + 4 + i * BRUSH_ROW - scroll;
        auto *brush = set->GetBrushByIterator(i);
        DWORD color = GV->colLineBright;
        if (overList && my >= y && my < y + BRUSH_ROW) {
            color = TILE_HIGHLIGHT_COLOR;
            if (hge->Input_KeyDown(HGEK_LBUTTON)) Pick(set, i);
        } else if (i == set->GetPickedBrushIndex() && GetTool() == BrushToolPaint) {
            color = TILE_PICK_COLOR;
        }
        const auto parts = GetPictureParts(brush, set, x, y);
        es->hwinTilePicker->RenderSingleTile(parts.empty() ? brush->GetIcon() : NO_TILE, x, y, BRUSH_ICON, color, false, true);
        for (const auto &part : parts) {
            part.sprite->SetFlip(0, 0);
            part.sprite->SetHotSpot(0, 0);
            part.sprite->SetColor(0xFFFFFFFF);
            part.sprite->RenderStretch(part.x1, part.y1, part.x2, part.y2);
        }
        if (const auto key = GetKeyName(i); !key.empty()) {
            GV->fntMyriad16->SetColor(0xFF000000);
            GV->fntMyriad16->Render(x + 4, y + 3, HGETEXT_LEFT, key.c_str(), 0);
            GV->fntMyriad16->SetColor(0xFFFFFFFF);
            GV->fntMyriad16->Render(x + 3, y + 2, HGETEXT_LEFT, key.c_str(), 0);
        }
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
    ImGui::SetNextWindowSizeConstraints({BRUSH_PICKER_WIDTH, 360}, {FLT_MAX, FLT_MAX});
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
            ImGui::SetCursorPos({9, 26.f + SLIDERS_Y});
            WapMapImGui::GuichanControl(setting->labDesc, drafts);
            ImGui::SetCursorPos({9, 46.f + SLIDERS_Y});
            if (WapMapImGui::GuichanControl(setting->hWidg, drafts)) {
                UpdateSlider(setting);
                e.vPort->MarkToRedraw();
            }
        }
        draw->AddLine({origin.x, origin.y + LIST_Y + 24}, {origin.x + size.x, origin.y + LIST_Y + 24}, IM_COL32(86, 86, 86, 128));
        ImGui::SetCursorPos({4, 27 + LIST_Y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        if (ImGui::BeginChild("brushes", {size.x - 6, settingsY - 31 - LIST_Y}, ImGuiChildFlags_NavFlattened)) {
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
                const auto parts = GetPictureParts(brush, set, p.x + 2, p.y + 2);
                e.hwinTilePicker->DrawTileImGui(parts.empty() ? brush->GetIcon() : NO_TILE, {p.x + 2, p.y + 2}, BRUSH_ICON, selected, hovered, false, true);
                for (const auto &part : parts)
                    WapMapImGui::StretchSprite(list, *hge, part.sprite, {part.x1, part.y1}, {part.x2, part.y2}, IM_COL32_WHITE);
                if (const auto key = GetKeyName(i); !key.empty()) {
                    WapMapImGui::BitmapText(list, *hge, font, {p.x + 6, p.y + 5}, key.c_str(), IM_COL32_BLACK);
                    WapMapImGui::BitmapText(list, *hge, font, {p.x + 5, p.y + 4}, key.c_str(), IM_COL32_WHITE);
                }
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
            draw->AddLine({origin.x, origin.y + y}, {origin.x + size.x, origin.y + y}, IM_COL32(86, 86, 86, 128));
        };
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4, 1});
        if (!rows.empty()) {
            line(settingsY);
            float y = settingsY + 7;
            for (const auto &[label, control] : rows) {
                ImGui::SetCursorPos({8, y + 2});
                WapMapImGui::GuichanControl(label, drafts);
                ImGui::SetCursorPos({SETTING_X + 8, y});
                if (control && WapMapImGui::GuichanControl(control, drafts)) e.vPort->MarkToRedraw();
                y += SETTING_ROW;
            }
        }
        line(reloadY);
        ImGui::SetCursorPos({5, reloadY + 5});
        if (WapMapImGui::GuichanControl(butReload, drafts)) reload = true;
        ImGui::SetCursorPos({44, reloadY + 12});
        WapMapImGui::GuichanControl(labReload, drafts);
        ImGui::PopStyleVar();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape))
            stopRequested = true;
    }
    ImGui::End();
    if (!visible) stopRequested = true;
}
#endif
