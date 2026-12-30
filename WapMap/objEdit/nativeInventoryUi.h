#pragma once
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#include "../globals.h"
#include "../states/editing_ww.h"
#include "../cMDI.h"
#include "../databanks/imageSets.h"
extern HGE* hge;

namespace NativeInventoryUi {
inline constexpr const char* Payload = "WapMapInventoryItem";
// The map is drawn off screen, so its viewport, from which the forms compute
// their positions, starts at (0, 0) instead of its place in the window.
inline ImVec2 MapOrigin() {
    const auto* document = GV->editState->MDI->GetActiveDoc();
    return document ? ImVec2{document->fViewportX, document->fViewportY} : ImGui::GetMainViewport()->Pos;
}
inline void Image(const cInventoryItem& item, ImVec2 p, float size, bool warn = false, bool animated = true) {
    if (item.first.empty()) return;
    auto* bank = GV->editState->SprBank;
    auto* asset = bank ? bank->GetAssetByID(item.first.c_str()) : nullptr;
    auto* sprite = GV->sprSmiley;
    cImagePlace place{std::max(0.f, (size - sprite->GetWidth()) / 2), std::max(0.f, (size - sprite->GetHeight()) / 2),
        std::min(1.f, size / std::max(sprite->GetWidth(), sprite->GetHeight()))};
    if (asset && asset->GetSpritesCount() > 0) {
        auto* image = asset->GetIMGByIterator(animated ? GV->editState->hInvCtrl->GetAnimFrame() % asset->GetSpritesCount() : 0);
        if (image && image->GetSprite()) sprite = image->GetSprite(), place = image->Fit(size, animated);
    }
    if (!sprite || sprite->GetWidth() <= 0 || sprite->GetHeight() <= 0) return;
    const float width = sprite->GetWidth() * place.scale, height = sprite->GetHeight() * place.scale;
    const ImVec2 start{p.x + place.left, p.y + place.top};
    WapMapImGui::StretchSprite(ImGui::GetWindowDrawList(), *hge, sprite, start,
        {start.x + width, start.y + height}, IM_COL32(255, warn ? 85 : 255, warn ? 85 : 255, static_cast<int>(255 * ImGui::GetStyle().Alpha)));
}
inline int Item(const ImGuiPayload* payload) {
    return payload && payload->IsDataType(Payload) && payload->DataSize == sizeof(int) ? *static_cast<const int*>(payload->Data) : -1;
}
inline void PreviewPayload() {
    const int id = Item(ImGui::GetDragDropPayload());
    if (id < 0) return;
    ImGui::BeginTooltip();
    Image(GV->editState->hInvCtrl->GetItemByID(id), ImGui::GetCursorScreenPos(), 48);
    ImGui::Dummy({48, 48});
    ImGui::EndTooltip();
}
}
#endif
