#include "tilePicker.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../states/editing_ww.h"
#include "../databanks/tiles.h"
#include "../cBrush.h"
#include "../games/editor.h"
#include "../imguiTheme.h"
#include "../legacyText.h"
#include "../langID.h"
#include "assetBrowserUi.h"
#include "coordinateNavigation.h"
#include "tilePropertyGeometry.h"
#include <cstdio>

// The guichan widgets of winTilePicker hold the state and the captions. This
// file shows them with ImGui; the guichan window itself stays hidden.
namespace {
void Attributes(WWD::TileAttrib* attribute, ImVec2 p, float size) {
    if (!attribute || !TilePropertyGeometry::ValidSize(attribute->getWidth(), attribute->getHeight(), attribute->getType() == WWD::AttribType_Mask)) return;
    const int w = attribute->getWidth(), h = attribute->getHeight();
    const float sx = size / w, sy = size / h;
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(p, {p.x + size, p.y + size}, true);
    const auto* game = GV->editState->GetGameScript();
    const auto paint = [&](int x1, int y1, int x2, int y2, WWD::TILE_ATTRIB value) {
        x1 = std::clamp(x1, 0, w); x2 = std::clamp(x2, 0, w);
        y1 = std::clamp(y1, 0, h); y2 = std::clamp(y2, 0, h);
        if (value == WWD::Attrib_Clear || x2 <= x1 || y2 <= y1) return;
        const auto* own = game ? game->GetInfo().GetCollision(value) : nullptr;
        const ImU32 color = own ? IM_COL32(own->color >> 16 & 255, own->color >> 8 & 255, own->color & 255, 119) :
            value == WWD::Attrib_Solid ? IM_COL32(0, 0, 255, 119) :
            value == WWD::Attrib_Ground ? IM_COL32(0, 255, 0, 119) :
            value == WWD::Attrib_Climb ? IM_COL32(255, 255, 0, 119) :
            value == WWD::Attrib_Death ? IM_COL32(255, 0, 0, 119) : IM_COL32(255, 255, 255, 119);
        draw->AddRectFilled({p.x + x1 * sx, p.y + y1 * sy}, {p.x + x2 * sx, p.y + y2 * sy}, color);
    };
    const auto* collision = game && attribute->getType() == WWD::AttribType_Single ?
        game->GetInfo().GetCollision(static_cast<WWD::SingleTileAttrib*>(attribute)->getAttrib()) : nullptr;
    if (collision) WapMapImGui::Ground(draw, p, size, collision->color, collision->left, collision->right);
    else if (attribute->getType() == WWD::AttribType_Single) paint(0, 0, w, h, static_cast<WWD::SingleTileAttrib*>(attribute)->getAttrib());
    else if (attribute->getType() == WWD::AttribType_Double) {
        auto* a = static_cast<WWD::DoubleTileAttrib*>(attribute); const auto r = a->getMask();
        const int x1 = std::clamp(r.x1, 0, w), y1 = std::clamp(r.y1, 0, h);
        const int x2 = static_cast<int>(std::clamp(std::int64_t(r.x2) + 1, std::int64_t(0), std::int64_t(w)));
        const int y2 = static_cast<int>(std::clamp(std::int64_t(r.y2) + 1, std::int64_t(0), std::int64_t(h)));
        paint(x1, y1, x2, y2, a->getInsideAttrib());
        paint(0, 0, w, y1, a->getOutsideAttrib()); paint(0, y2, w, h, a->getOutsideAttrib());
        paint(0, y1, x1, y2, a->getOutsideAttrib()); paint(x2, y1, w, y2, a->getOutsideAttrib());
    } else {
        const auto* data = static_cast<WWD::MaskTileAttrib*>(attribute)->getData();
        for (int y = 0; data && y < h; ++y) for (int x = 0; x < w;) {
            const int start = x; const auto value = data[y * w + x++];
            while (x < w && data[y * w + x] == value) ++x;
            paint(start, y, x, y + 1, value);
        }
    }
    draw->PopClipRect();
}
}

bool winTilePicker::Eligible() const {
    auto& e = *GV->editState;
    return e.hParser && (e.iActiveTool == EWW_TOOL_PENCIL || e.iActiveTool == EWW_TOOL_FILL ||
        e.iActiveTool == EWW_TOOL_BRUSH || e.iActiveTool == EWW_TOOL_PIPETTE);
}
void winTilePicker::Open() {
    if (!Eligible()) return;
    if (!open || document != GV->editState->hParser) positionOnOpen = true;
    open = true; document = GV->editState->hParser;
    stopRequested = false; pendingAction = nullptr;
    previousHeight = GV->editState->vPort->GetHeight();
    myWin.setVisible(false);
}
void winTilePicker::Close() {
    open = stopRequested = false; pendingAction = nullptr;
    document = nullptr;
    drafts.clear(); cWindow::Close();
}
void winTilePicker::Think() {
    if (!Eligible()) { Close(); return; }
    if (!open) Open();
    auto& e = *GV->editState;
    if (document != e.hParser) { Close(); return; }
    if (!e._isOnTop()) return;
    if (stopRequested) { e.SetTool(EWW_TOOL_NONE); Close(); return; }
    if (pendingAction) {
        auto* source = pendingAction; pendingAction = nullptr;
        drafts.clear();
        action(gcn::ActionEvent(source, ""));
        myWin.setVisible(false);
    }
    if (!Eligible()) { Close(); return; }
    auto* doc = e.MDI->GetActiveDoc();
    auto* set = e.hTileset ? e.hTileset->GetSet(e.GetActivePlane()->GetImageSet(0)) : nullptr;
    if (e.iActiveTool == EWW_TOOL_BRUSH && doc->iBrushPicked != EWW_TILE_NONE &&
        (!set || doc->iBrushPicked < 0 || doc->iBrushPicked >= set->GetBrushesCount())) {
        doc->iBrushPicked = EWW_TILE_NONE; Rebuild(); drafts.clear();
    }
    if (previousHeight != e.vPort->GetHeight()) {
        previousHeight = e.vPort->GetHeight(); Rebuild();
        if (e.iActiveTool == EWW_TOOL_BRUSH && doc->iBrushPicked >= 0) HandleBrushSwitch(doc->iBrushPicked, doc->iBrushPicked);
    }
}
void winTilePicker::DrawTileImGui(const int tile, const ImVec2 p, const float size, const bool selected, const bool hovered, const bool info, const bool byTileID) {
    auto& e = *GV->editState;
    auto* draw = ImGui::GetWindowDrawList();
    auto* plane = e.GetActivePlane();
    auto* set = e.hTileset ? e.hTileset->GetSet(plane->GetImageSet(0)) : nullptr;
    auto* asset = tile >= 0 && set ? byTileID ? set->GetTile(tile) : set->GetTileByIterator(tile) : nullptr;
    hgeSprite* sprite = asset ? asset->GetImage() : tile >= 0 && set ? GV->sprUnknownTile : tile == EWW_TILE_NONE ? GV->gcnParts.sprIconError : nullptr;
    AssetBrowserUi::Preview(*hge, sprite, p, size, true, false, selected, hovered,
        asset ? AssetBrowserUi::TileScale(plane->GetTileWidth(), plane->GetTileHeight()) : ImVec2{1, 1});
    if (tile == EWW_TILE_ERASE) WapMapImGui::Sprite(draw, *hge, GV->sprIcons[Icon_Erase], {p.x + (size - 32) / 2, p.y + (size - 32) / 2});
    else if (tile == EWW_TILE_FILL && e.hDataCtrl->GetPalette()) {
        const DWORD color = e.hDataCtrl->GetPalette()->GetColor(std::clamp(plane->GetFillColor(), 0, 255));
        draw->AddRectFilled(p, {p.x + size, p.y + size}, IM_COL32(GETR(color), GETG(color), GETB(color), 255));
    }
    // The colors of the picker differ from those of the asset browsers.
    draw->AddRectFilled({p.x - 1, p.y - 1}, {p.x + size + 1, p.y}, IM_COL32(47, 47, 47, 255));
    draw->AddRectFilled({p.x - 1, p.y + size}, {p.x + size + 1, p.y + size + 1}, IM_COL32(47, 47, 47, 255));
    draw->AddRectFilled({p.x - 1, p.y}, {p.x, p.y + size}, IM_COL32(47, 47, 47, 255));
    draw->AddRectFilled({p.x + size, p.y}, {p.x + size + 1, p.y + size}, IM_COL32(47, 47, 47, 255));
    const DWORD border = hovered ? TILE_HIGHLIGHT_COLOR : selected ? TILE_PICK_COLOR : GV->colLineBright;
    draw->AddRect({p.x - 1, p.y - 1}, {p.x + size + 1, p.y + size + 1}, IM_COL32(GETR(border), GETG(border), GETB(border), GETA(border)));
    if (!asset || !info) return;
    if (cbShowProperties->isSelected() && plane->GetFlag(WWD::Flag_p_MainPlane) &&
        asset->GetID() >= 0 && asset->GetID() < document->GetTileAttribsCount())
        Attributes(document->GetTileAttribs(asset->GetID()), p, size);
    if (cbShowTileID->isSelected()) {
        const auto id = std::to_string(asset->GetID());
        const float x = p.x + (size - GV->fntMyriad16->GetStringWidth(id.c_str())) / 2, y = p.y + size * 0.75f;
        WapMapImGui::BitmapText(draw, *hge, *GV->fntMyriad16, {x + 1, y + 1}, id.c_str(), IM_COL32_BLACK);
        WapMapImGui::BitmapText(draw, *hge, *GV->fntMyriad16, {x, y}, id.c_str(), IM_COL32_WHITE);
    }
}
void winTilePicker::DrawImGui() {
    if (!Eligible()) { Close(); return; }
    if (!open) Open();
    auto& e = *GV->editState;
    if (document != e.hParser || !e._isOnTop()) return;
    auto* doc = e.MDI->GetActiveDoc();
    const auto title = std::string(GETL2S("TilePicker", "WinCaption")) + "###WapMapTilePicker";
    if (positionOnOpen) {
        ImGui::SetNextWindowPos({e.MDI->GetActiveDoc()->fViewportX, e.MDI->GetActiveDoc()->fViewportY}, ImGuiCond_FirstUseEver);
        positionOnOpen = false;
    }
    const float width = static_cast<float>(myWin.getWidth()), height = static_cast<float>(myWin.getHeight());
    ImGui::SetNextWindowSize({width, height}, ImGuiCond_Always);
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, GETL2S("TilePicker", "WinCaption"));
        const bool brushes = e.iActiveTool == EWW_TOOL_BRUSH;
        const auto origin = ImGui::GetWindowPos();
        for (int i = 0; i < TILE_INVENTORY_SLOTS; ++i) {
            ImGui::PushID(i); ImGui::SetCursorPos({3, 27.f + i * 51});
            const auto p = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##slot", {48, 48}, ImGuiButtonFlags_EnableNav)) {
                doc->iTileSlot = i; e.vTileGhosting.clear(); e.vPort->MarkToRedraw();
                if (brushes) pendingAction = butPoint;
            }
            DrawTileImGui(doc->iTilePicked[i], p, 48, !brushes && i == doc->iTileSlot, ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused(), false);
            const auto number = std::to_string(i + 1);
            WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, {p.x + 4, p.y + 3}, number.c_str(), IM_COL32_BLACK);
            WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, {p.x + 3, p.y + 2}, number.c_str(), IM_COL32_WHITE);
            ImGui::PopID();
        }
        const float left = static_cast<float>(iInventorySeparator);
        ImGui::GetWindowDrawList()->AddLine({origin.x + left, origin.y + 25}, {origin.x + left, origin.y + height}, IM_COL32(86, 86, 86, 255));
        // The tiles are set apart from the tool settings above and below them.
        for (const float y : {static_cast<float>(iTilePickerOffUp + 14), height - iTilePickerOffDown + 20})
            ImGui::GetWindowDrawList()->AddLine({origin.x + left, origin.y + y}, {origin.x + width, origin.y + y}, IM_COL32(86, 86, 86, 128));
        const auto area = myWin.getChildrenArea();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4, 1});
        for (auto* widget : myWin.getChildren()) {
            if (!widget->isLocallyVisible() || widget == vp || widget == sliPicker) continue;
            ImGui::PushID(widget);
            ImGui::SetCursorPos({static_cast<float>(area.x + widget->getX()), static_cast<float>(area.y + widget->getY())});
            if (widget == cbShowTileID) ImGui::SetCursorPos({left + 8, height - 44});
            if (widget == cbShowProperties) ImGui::SetCursorPos({left + 8, height - 24});
            if (widget == butReloadBrush) ImGui::SetCursorPos({left + 5, height - 40});
            if (widget == labReloadBrush) ImGui::SetCursorPos({left + 40, height - 34});
            ImGui::BeginDisabled(!widget->isLocallyEnabled() || pendingAction != nullptr);
            if (auto* label = dynamic_cast<SHR::Lab*>(widget)) WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, ImGui::GetCursorScreenPos(), label->getCaption().c_str());
            else if (auto* button = dynamic_cast<SHR::But*>(widget)) {
                if (WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, button->getCaption().c_str(), {static_cast<float>(button->getWidth()), static_cast<float>(button->getHeight())}, button->isHighlighted())) pendingAction = button;
                const auto p = ImGui::GetItemRectMin();
                if (const auto* icon = button->getIcon()) WapMapImGui::Sprite(ImGui::GetWindowDrawList(), *hge, icon, {p.x + (button->getWidth() - icon->GetWidth()) / 2, p.y + (button->getHeight() - icon->GetHeight()) / 2});
            } else if (auto* box = dynamic_cast<SHR::CBox*>(widget)) {
                bool value = box->isSelected();
                if (WapMapImGui::BitmapCheckbox(*hge, *GV->fntMyriad16, *GV->hGfxInterface, box->getCaption().c_str(), value)) box->setSelected(value);
            } else if (auto* slider = dynamic_cast<SHR::Slider*>(widget)) {
                float value = static_cast<float>(std::lround(slider->getValue()));
                if (WapMapImGui::BitmapSlider(*hge, *GV->hGfxInterface, "##value", value, static_cast<float>(slider->getScaleStart()), static_cast<float>(slider->getScaleEnd()), static_cast<float>(slider->getWidth()), 0)) { slider->setValue(std::lround(value)); pendingAction = slider; }
            } else if (auto* field = dynamic_cast<SHR::TextField*>(widget)) {
                auto [entry, added] = drafts.try_emplace(widget); auto& draft = entry->second;
                if (added || draft.legacy != field->getText()) { const std::string text = field->getText(); std::snprintf(draft.text.data(), draft.text.size(), "%s", text.c_str()); draft.legacy = field->getText(); }
                ImGui::SetNextItemWidth(static_cast<float>(field->getWidth()));
                const bool changed = ImGui::InputText("##text", draft.text.data(), draft.text.size(), field->IsNumericalOnly() ? ImGuiInputTextFlags_CharsDecimal : ImGuiInputTextFlags_None);
                const auto encoded = LegacyText::MapText(draft.text.data(), 128);
                const bool valid = encoded && (!field->IsNumericalOnly() || CoordinateNavigation::Parse(*encoded).has_value());
                if (!valid) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(220, 75, 75, 255));
                if (changed && valid) { field->setText(*encoded); draft.legacy = *encoded; }
            } else if (auto* dropdown = dynamic_cast<SHR::DropDown*>(widget)) {
                auto* model = dropdown->getListModel(); const int selected = dropdown->getSelected();
                const auto text = model && selected >= 0 && selected < model->getNumberOfElements() ? std::string(model->getElementAt(selected)) : std::string{};
                ImGui::SetNextItemWidth(static_cast<float>(dropdown->getWidth()));
                if (WapMapImGui::BeginCombo(*hge, GV->hGfxInterface->sprDropDownBarArrow, "##choice", text.c_str())) {
                    for (int i = 0; model && i < model->getNumberOfElements(); ++i) { ImGui::PushID(i); const std::string label = model->getElementAt(i); if (ImGui::Selectable(label.c_str(), i == selected)) dropdown->setSelected(i); ImGui::PopID(); }
                    ImGui::EndCombo();
                }
            }
            ImGui::EndDisabled(); ImGui::PopID();
        }
        ImGui::PopStyleVar();
        auto* set = e.hTileset ? e.hTileset->GetSet(e.GetActivePlane()->GetImageSet(0)) : nullptr;
        ImGui::SetCursorPos({left + 4, static_cast<float>(iTilePickerOffUp + 16)});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0}); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        ImGui::PushStyleColor(ImGuiCol_ChildBg, WapMapImGui::Grey(0x2f));
        int pickedBrush = doc->iBrushPicked;
        if (ImGui::BeginChild("tiles", {width - left - 6, static_cast<float>(std::max(40, sliPicker->getHeight()))}, ImGuiChildFlags_NavFlattened)) {
            // Erasing and filling precede the tiles of the set.
            const int count = set ? brushes ? set->GetBrushesCount() : set->GetTilesCount() + 2 : 0;
            const int columns = brushes ? 1 : 4;
            const float size = static_cast<float>(iTileDim), cell = size + 4;
            if (brushes && set && !count) WapMapImGui::WrappedBitmapText(*hge, *GV->fntMyriad16, GETL(Lang_NoBrushes), ImGui::GetContentRegionAvail().x);
            const auto start = ImGui::GetCursorPos(); ImGuiListClipper clipper; clipper.Begin((count + columns - 1) / columns, cell);
            while (clipper.Step()) for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                for (int column = 0; column < columns; ++column) {
                    const int item = row * columns + column; if (item >= count) break;
                    ImGui::PushID(item); ImGui::SetCursorPos({start.x + column * cell, start.y + row * cell});
                    const auto p = ImGui::GetCursorScreenPos();
                    const bool clicked = ImGui::InvisibleButton("##asset", {brushes ? ImGui::GetContentRegionAvail().x : cell, cell}, ImGuiButtonFlags_EnableNav);
                    bool hovered = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
                    if (brushes) {
                        auto* brush = set->GetBrushByIterator(item);
                        if (clicked) pickedBrush = item;
                        DrawTileImGui(brush->GetIcon(), {p.x + 2, p.y + 2}, size, item == doc->iBrushPicked, hovered, false, true);
                        WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, {p.x + size + 10, p.y + size / 2 - 8}, brush->GetName());
                        if (hovered) { const std::string text = brush->GetName(); ImGui::SetTooltip("%s", text.c_str()); }
                    } else {
                        const int tile = item == 0 ? EWW_TILE_ERASE : item == 1 ? EWW_TILE_FILL : item - 2;
                        auto& picked = doc->iTilePicked[doc->iTileSlot];
                        if (clicked) { picked = tile; e.vTileGhosting.clear(); e.vPort->MarkToRedraw(); }
                        hovered = hovered || (e.iActiveTool == EWW_TOOL_PIPETTE && e.iPipetteTileHL != EWW_TILE_NONE && e.iPipetteTileHL == tile);
                        DrawTileImGui(tile, {p.x + 2, p.y + 2}, size, tile == picked, hovered, true);
                    }
                    ImGui::PopID();
                }
                ImGui::SetCursorPos({start.x, start.y + (row + 1) * cell}); ImGui::Dummy({1, 0});
            }
        }
        ImGui::EndChild(); ImGui::PopStyleColor(); ImGui::PopStyleVar(2);
        if (pickedBrush != doc->iBrushPicked) {
            const int previous = doc->iBrushPicked; doc->iBrushPicked = pickedBrush;
            HandleBrushSwitch(previous, pickedBrush);
            e.vTileGhosting.clear(); e.vPort->MarkToRedraw(); drafts.clear();
        }
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) stopRequested = true;
    }
    ImGui::End(); if (!visible) stopRequested = true;
}
#endif
