#pragma once
#include "globals.h"
#include "imguiTheme.h"
#include "platform/platform.h"
#include "../shared/gcnWidgets/wContext.h"
#include <cmath>
#include <cstdint>

namespace WapMapImGui {
// Of all menus. Rows are as high as in SHR::Context.
constexpr float MenuRowHeight=24.f;
constexpr float MenuRowSpacing=6.f;
// From the border to the highlighted row, the same on each side.
constexpr float MenuGap=4.f;
constexpr float MenuRounding=8.f;
constexpr int MenuBorder=0x45;
constexpr ImU32 MenuBackground=IM_COL32(0x0f,0x0f,0x0f,0xff);
constexpr ImU32 MenuHighlight=IM_COL32(0x17,0x8c,0xe1,0xff);

// Has to last from opening the popup until its end.
struct MenuStyle {
    MenuStyle() {
        // ImGui frames submenus unlike menus, so all borders are drawn by MenuFrame.
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize,0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding,MenuRounding);
        // Highlights of rows take half of the spacing around them, see also EndRows.
        const float rowSpacing=MenuRowHeight-ImGui::GetFontSize();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{1.f+MenuGap+MenuRowSpacing/2,1.f+MenuGap+std::floor(rowSpacing/2)});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{MenuRowSpacing,rowSpacing});
        ImGui::PushStyleColor(ImGuiCol_PopupBg,MenuBackground);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,MenuHighlight);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive,MenuHighlight);
    }
    ~MenuStyle() {
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar(5);
    }
    MenuStyle(const MenuStyle&)=delete;
    MenuStyle& operator=(const MenuStyle&)=delete;
};

// The border of the menu that has just begun.
inline void MenuFrame() {
    const auto min=ImGui::GetWindowPos(),size=ImGui::GetWindowSize();
    const ImVec2 max{min.x+size.x,min.y+size.y};
    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(min,max);
    draw->AddRect(min,max,IM_COL32(MenuBorder,MenuBorder,MenuBorder,0xff),MenuRounding);
    draw->PopClipRect();
    // A menu that sticks out of the main window has its own one, which only the system can round.
    const auto* viewport=ImGui::GetWindowViewport();
    if(viewport!=ImGui::GetMainViewport() && viewport->PlatformHandle &&
       viewport->Pos.x==min.x && viewport->Pos.y==min.y && viewport->Size.x==size.x && viewport->Size.y==size.y)
        Platform::SetWindowRounded(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(viewport->PlatformHandle)),true,MenuBorder);
}

// These two are used with MenuStyle and ended as in ImGui.
inline bool BeginMenuPopup(const char* id) {
    const bool opened=ImGui::BeginPopup(id);
    if(opened) MenuFrame();
    return opened;
}
inline bool BeginSubmenu(const char* label,bool enabled) {
    // Beside its parent, not over the border of it.
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,{0.f,ImGui::GetStyle().ItemInnerSpacing.y});
    const bool opened=ImGui::BeginMenu(label,enabled);
    ImGui::PopStyleVar();
    if(opened) MenuFrame();
    return opened;
}

// An odd spacing can't be halved, and the lower half is the bigger one. Without this the last row would be closer to the border.
inline void EndRows() {
    const float spacing=ImGui::GetStyle().ItemSpacing.y;
    ImGui::SetCursorPosY(ImGui::GetCursorPosY()-2*std::floor(spacing/2));
    ImGui::Dummy({0.f,0.f});
}

template<class QueueAction>
void ContextMenu(SHR::Context* context, HGE& renderer, const QueueAction& queue, int depth=0) {
    if(!context || depth>16) return;
    ImGui::PushID(context);
    for(int i=0;i<context->GetElementsCount();++i) {
        auto* entry=context->GetElementAt(i);
        if(context->HasSeparatorBefore(i)) ImGui::Separator();
        ImGui::PushID(i);
        const auto label="        "+std::string(entry->GetCaption());
        auto* draw=ImGui::GetWindowDrawList();
        const auto drawIcons=[&] {
            const auto p=ImGui::GetItemRectMin(),end=ImGui::GetItemRectMax();
            for(int slot=0;slot<2;++slot) {
                if(auto* icon=entry->GetIcon(slot)) {
                    const float x=slot?end.x-40.f:p.x+4.f;
                    const int alpha=static_cast<int>(255.f*(entry->IsEnabled()?1.f:ImGui::GetStyle().DisabledAlpha));
                    Icon(draw,renderer,icon,{x,p.y},{16.f,end.y-p.y},IM_COL32(255,255,255,alpha));
                }
            }
        };
        if(auto* cascade=entry->GetCascade()) {
            const bool opened=BeginSubmenu(label.c_str(),entry->IsEnabled());
            drawIcons();
            if(opened) {
                ContextMenu(cascade,renderer,queue,depth+1);
                ImGui::EndMenu();
            }
        } else {
            if(ImGui::MenuItem(label.c_str(),nullptr,false,entry->IsEnabled())) queue(context,entry->GetID());
            drawIcons();
        }
        ImGui::PopID();
    }
    EndRows();
    ImGui::PopID();
}
}
