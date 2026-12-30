#pragma once
#include "globals.h"
#include "imguiTheme.h"
#include "../shared/gcnWidgets/wContext.h"
#include <cmath>

namespace WapMapImGui {
// Of all menus. Rows are as high as in SHR::Context.
constexpr float MenuRowHeight=24.f;
constexpr ImVec2 MenuPopupPadding{14.f,6.f};
constexpr ImU32 MenuBackground=IM_COL32(0x0f,0x0f,0x0f,0xff);
constexpr ImU32 MenuHighlight=IM_COL32(0x17,0x8c,0xe1,0xff);

// Has to last from opening the popup until its end.
struct MenuStyle {
    MenuStyle() {
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,MenuPopupPadding);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{ImGui::GetStyle().ItemSpacing.x,MenuRowHeight-ImGui::GetFontSize()});
        ImGui::PushStyleColor(ImGuiCol_PopupBg,MenuBackground);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,MenuHighlight);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive,MenuHighlight);
    }
    ~MenuStyle() {
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar(3);
    }
    MenuStyle(const MenuStyle&)=delete;
    MenuStyle& operator=(const MenuStyle&)=delete;
};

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
            const bool opened=ImGui::BeginMenu(label.c_str(),entry->IsEnabled());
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
    ImGui::PopID();
}
}
