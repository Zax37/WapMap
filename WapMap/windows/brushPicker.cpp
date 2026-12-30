#include "brushPicker.h"
#include "tilePicker.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../databanks/tiles.h"
#include "../cBrush.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#endif

#define BRUSH_PICKER_WIDTH 290
#define BRUSH_ICON 64
#define BRUSH_ROW (BRUSH_ICON + 4)
#define SETTING_ROW 25
#define SETTING_X 125
#define RELOAD_HEIGHT 42

winBrushPicker::winBrushPicker() : cWindow(GETL2S("BrushPicker", "WinCaption"), BRUSH_PICKER_WIDTH, 300) {
    vp = new WIDG::Viewport(this, 0);
    myWin.add(vp, 0, 0);

    sliList = new SHR::Slider(0);
    sliList->setOrientation(SHR::Slider::VERTICAL);
    sliList->setDimension(gcn::Rectangle(0, 0, 15, 100));
    sliList->setMarkerLength(40);
    myWin.add(sliList, BRUSH_PICKER_WIDTH - 20, 2);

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
    labShape = label(L"Shape");
    ddShape = dropDown({L"ShapePoint", L"ShapeLine", L"ShapeRectangle"});
    labPaintOn = label(L"PaintOn");
    ddPaintOn = dropDown({L"PaintEverywhere", L"PaintOnEmpty", L"PaintOnTiles"});
    labRemoving = label(L"Removing");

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

std::vector<std::pair<SHR::Lab *, gcn::Widget *>> winBrushPicker::GetRows(cBrush *brush) {
    std::vector<std::pair<SHR::Lab *, gcn::Widget *>> rows;
    if (!brush) return rows;
    for (auto *setting : brush->GetSettings()) rows.emplace_back(setting->labDesc, setting->hWidg);
    rows.emplace_back(labShape, ddShape);
    rows.emplace_back(labPaintOn, ddPaintOn);
    if (brush->HasTools()) rows.emplace_back(labRemoving, nullptr);
    return rows;
}

void winBrushPicker::Pick(cTileImageSet *set, int brush) {
    set->PickBrush(brush);
    GV->editState->vTileGhosting.clear();
    GV->editState->vPort->MarkToRedraw();
}

void winBrushPicker::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() == butReload) reload = true;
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
    auto *brush = set ? set->GetPickedBrush() : nullptr;
    const int id = brush ? brush->GetID() : 0;
    myWin.setHeight(es->vPort->GetHeight());
    if (id != shownBrush) {
        // A deleted brush has already taken its settings out.
        shownBrush = id;
        conSettings->clear();
        int y = 0;
        for (const auto &[label, control] : GetRows(brush)) {
            conSettings->add(label, 0, y);
            if (control) conSettings->add(control, SETTING_X, y);
            y += SETTING_ROW;
        }
        settingsHeight = y;
    }
    const int bottom = myWin.getHeight() - 20, settings = settingsHeight ? settingsHeight + 8 : 0;
    butReload->setY(bottom - RELOAD_HEIGHT + 4);
    labReload->setY(bottom - RELOAD_HEIGHT + 10);
    // It goes on below, next to the reload button, so that lists have where to unfold.
    const int settingsY = bottom - RELOAD_HEIGHT - settings + 4;
    conSettings->setDimension(gcn::Rectangle(5, settingsY, BRUSH_PICKER_WIDTH - 12, settingsHeight ? bottom - settingsY : 0));
    sliList->setHeight(std::max(40, bottom - RELOAD_HEIGHT - settings - 4));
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
    const int right = dx + myWin.getWidth() - 1, top = dy + 19, height = sliList->getHeight();
    const auto line = [&](int y) {
        hge->Gfx_RenderLine(dx, y, right, y, GV->colLineDark);
        hge->Gfx_RenderLine(dx, y + 1, right, y + 1, GV->colLineBright);
    };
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
        } else if (i == set->GetPickedBrushIndex()) {
            color = TILE_PICK_COLOR;
        }
        es->hwinTilePicker->RenderSingleTile(brush->GetIcon(), x, y, BRUSH_ICON, color, false, true);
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
    ImGui::SetNextWindowSizeConstraints({BRUSH_PICKER_WIDTH, 320}, {FLT_MAX, FLT_MAX});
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
        auto *picked = set ? set->GetPickedBrush() : nullptr;
        if (const int id = picked ? picked->GetID() : 0; id != shownBrush) {
            shownBrush = id;
            drafts.clear();
        }

        const auto rows = GetRows(picked);
        const float settings = rows.empty() ? 0 : rows.size() * float(SETTING_ROW) + 10;
        const float reloadY = size.y - RELOAD_HEIGHT, settingsY = reloadY - settings;
        ImGui::SetCursorPos({4, 27});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        if (ImGui::BeginChild("brushes", {size.x - 6, settingsY - 31}, ImGuiChildFlags_NavFlattened)) {
            if (set && !set->GetBrushesCount())
                WapMapImGui::WrappedBitmapText(*hge, font, GETL(Lang_NoBrushes), ImGui::GetContentRegionAvail().x);
            const float width = ImGui::GetContentRegionAvail().x;
            ImDrawList *list = ImGui::GetWindowDrawList();
            for (int i = 0; set && i < set->GetBrushesCount(); ++i) {
                auto *brush = set->GetBrushByIterator(i);
                const bool selected = i == set->GetPickedBrushIndex();
                ImGui::PushID(i);
                ImGui::SetCursorPos({0, float(i * BRUSH_ROW)});
                const auto p = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton("##brush", {width, BRUSH_ROW}, ImGuiButtonFlags_EnableNav)) Pick(set, i);
                const bool hovered = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
                if (selected || hovered)
                    list->AddRectFilled(p, {p.x + width, p.y + BRUSH_ROW}, ImGui::GetColorU32(WapMapImGui::Grey(selected ? 0x3e : 0x37)));
                e.hwinTilePicker->DrawTileImGui(brush->GetIcon(), {p.x + 2, p.y + 2}, BRUSH_ICON, selected, hovered, false, true);
                WapMapImGui::BitmapText(list, *hge, font, {p.x + BRUSH_ICON + 10, p.y + BRUSH_ICON / 2 - 8}, brush->GetName());
                if (selected && scrolledTo != i) {
                    ImGui::SetScrollHereY();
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
