#include "cAppMenu.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "states/editing_ww.h"
#include "cInterfaceSheet.h"
#include "nativeContextMenu.h"
#include "langID.h"
#include <cmath>

extern HGE* hge;

void cAppMenu::QueueNativeAction(SHR::Context* context,SHR::ContextEl* entry,int plane) {
    nativeActionContext=context;
    nativeActionID=entry->GetID();
    nativeActionCaption=entry->GetCaption();
    nativeActionValue=context==conOpenMRU?GV->editState->hMruList->GetRecentlyUsedFile(entry->GetID()):"";
    nativeActionPlane=plane;
    nativeDocument=GV->editState->hParser;
    nativeReleaseFocus=true;
}
bool cAppMenu::ThinkNative() {
    if(nativeBusy) return true;
    if(!nativeActionContext) return false;
    auto* context=nativeActionContext;
    nativeActionContext=nullptr;
    if(!GV->editState->_isOnTop() || nativeDocument!=GV->editState->hParser || !bEnabled || !mEnabled) return false;
    bool reachable=false;
    const auto find=[&](auto&& self,SHR::Context* root,int depth)->bool {
        if(depth>8) return false;
        if(root==context) return true;
        for(int i=0;i<root->GetElementsCount();++i) {
            auto* entry=root->GetElementAt(i);
            if(entry->IsEnabled() && entry->GetCascade() && self(self,entry->GetCascade(),depth+1)) return true;
        }
        return false;
    };
    for(auto* entry:hEntries) if(entry->IsEnabled() && find(find,entry->GetContext(),0)) reachable=true;
    if(!reachable) return false;
    auto* selected=context->GetElementByID(nativeActionID);
    if(!selected || !selected->IsEnabled() || nativeActionCaption!=selected->GetCaption()) return false;
    if(context==conOpenMRU && (nativeActionID<0 || nativeActionID>=GV->editState->hMruList->GetFilesCount() ||
        nativeActionValue!=GV->editState->hMruList->GetRecentlyUsedFile(nativeActionID))) return false;
    if(nativeActionPlane>=0) {
        auto* parser=GV->editState->hParser;
        if(!parser || nativeActionPlane>=parser->GetPlanesCount()) return false;
        for(int i=0;i<conPlanesVisibilityList->GetElementsCount();++i)
            if(conPlanesVisibilityList->GetElementAt(i)->GetID()==nativeActionPlane) conPlanesVisibilityList->SetSelectedIt(i);
        SyncPlaneSelectedVisibility();
        if(!selected->IsEnabled()) return false;
    }
    nativeBusy=true;
    context->EmulateClickID(nativeActionID);
    // Plane actions may request a legacy submenu. Native popups own visibility.
    for(auto* entry:hEntries) entry->GetContext()->setVisible(false);
    conOpenMRU->setVisible(false);
    conPlanesVisibilityList->setVisible(false);
    conPlaneVisibility->setVisible(false);
    conLevels->setVisible(false);
    iSelected=iHovered=iOpened=-1;
    nativeBusy=false;
    return true;
}
void cAppMenu::DrawNativeContext(SHR::Context* context,int plane,int depth) {
    if(depth>8) return;
    for(int i=0;i<context->GetElementsCount();++i) {
        auto* entry=context->GetElementAt(i);
        if(context->HasSeparatorBefore(i)) ImGui::Separator();
        ImGui::PushID(entry->GetID());
        const std::string caption=entry->GetCaption();
        const auto label="        "+caption;
        const bool enabled=entry->IsEnabled() && !nativeActionContext;
        auto* parentDraw=ImGui::GetWindowDrawList();
        const auto drawIcon=[&] {
            if(auto* icon=entry->GetIcon()) {
                const auto p=ImGui::GetItemRectMin(),end=ImGui::GetItemRectMax();
                const float iconY=std::round(p.y+(end.y-p.y-icon->GetHeight())/2);
                WapMapImGui::Sprite(parentDraw,*hge,icon,{p.x+4,iconY});
            }
        };
        if(context==conPlanesVisibilityList && GV->editState->hParser && entry->GetID()<GV->editState->hParser->GetPlanesCount()) {
            const bool opened=WapMapImGui::BeginSubmenu(label.c_str(),enabled);
            drawIcon();
            if(opened) {
                const int id=entry->GetID();
                auto* parser=GV->editState->hParser;
                if(parser && id>=0 && id<parser->GetPlanesCount()) {
                    conPlanesVisibilityList->SetSelectedIt(i);
                    SyncPlaneSelectedVisibility();
                    const bool visible=GV->editState->hPlaneData[id]->bDraw;
                    const std::string visibleLabel="        "+std::string(GETL2S("AppMenuNative","PlaneVisible"));
                    if(ImGui::MenuItem(visibleLabel.c_str(),nullptr,visible)) QueueNativeAction(context,entry,id);
                    ImGui::Separator();
                    ImGui::BeginDisabled(!visible);
                    DrawNativeContext(conPlaneVisibility,id,depth+1);
                    ImGui::EndDisabled();
                }
                ImGui::EndMenu();
            }
        } else if(entry->GetCascade()) {
            const bool opened=WapMapImGui::BeginSubmenu(label.c_str(),enabled);
            drawIcon();
            if(opened) {
                DrawNativeContext(entry->GetCascade(),plane,depth+1);
                ImGui::EndMenu();
            }
        } else {
            if(ImGui::MenuItem(label.c_str(),nullptr,entry->GetIcon(true)!=nullptr,enabled)) QueueNativeAction(context,entry,plane);
            drawIcon();
        }
        ImGui::PopID();
    }
    WapMapImGui::EndRows();
}
// As in cAppMenu_Entry::GetWidth.
static constexpr float MenuEntryPadding=10.f;
static constexpr float MenuRaise=2.f;
int cAppMenu::GetNativeMenuWidth() const {
    if(!ImGui::GetCurrentContext()) return GetMenuWidth()-LAY_APPMENU_X;
    float width=0;
    for(int i=0;i<AppMenu_EntryCount;++i) {
        const std::string caption=hEntries[i]->GetLabel();
        width+=ImGui::CalcTextSize(caption.c_str()).x+MenuEntryPadding*2;
    }
    return static_cast<int>(std::ceil(width));
}
void cAppMenu::DrawImGui() {
    const bool interactive=GV->editState->_isOnTop() && !nativeBusy;
    if(!interactive) nativeFocus=false;
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos({viewport->Pos.x+LAY_APPMENU_X,viewport->Pos.y+LAY_APPMENU_Y},ImGuiCond_Always);
    const float menuHeight=static_cast<float>(LAY_APPMENU_H-1);
    const float menuFramePaddingY=(menuHeight-ImGui::GetFontSize())*0.5f;
    ImGui::SetNextWindowSize({static_cast<float>(GetNativeMenuWidth()),menuHeight},ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{1,1});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{MenuEntryPadding/2,menuFramePaddingY});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha,GV->editState->_isOnTop()?ImGui::GetStyle().DisabledAlpha:1.f);
    ImGui::PushStyleColor(ImGuiCol_MenuBarBg,IM_COL32(0x2f,0x2f,0x2f,0xff));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,IM_COL32(0x45,0x45,0x45,0xff));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,IM_COL32(0x45,0x45,0x45,0xff));
    const bool shown=ImGui::Begin("###WapMapApplicationMenu",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_MenuBar|ImGuiWindowFlags_NoBringToFrontOnFocus);
    if(shown && ImGui::BeginMenuBar()) {
        ImGui::BeginDisabled(!interactive);
        if(interactive && nativeReleaseFocus) { ImGui::SetWindowFocus(nullptr); nativeReleaseFocus=false; }
        const bool focus=interactive && (nativeFocus || (ImGui::IsKeyPressed(ImGuiKey_F10) && !ImGui::GetIO().WantTextInput));
        bool focused=false;
        bool anyMenuOpen=false;
        const float barSpacing=ImGui::GetStyle().ItemSpacing.y;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX()-1);
        for(int i=0;i<AppMenu_EntryCount;++i) {
            const bool enabled=bEnabled && mEnabled && hEntries[i]->IsEnabled();
            if(focus && enabled && !focused) { ImGui::SetWindowFocus(); ImGui::SetKeyboardFocusHere(); focused=true; }
            ImGui::PushID(i);
            const std::string caption=hEntries[i]->GetLabel();
            const WapMapImGui::MenuStyle menuStyle;
            // The entry itself belongs to the bar.
            const ImU32 header=IM_COL32(0x45,0x45,0x45,0xff);
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{MenuEntryPadding,barSpacing});
            ImGui::PushStyleColor(ImGuiCol_Header,header);
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered,header);
            ImGui::PushStyleColor(ImGuiCol_HeaderActive,header);
            // The menu opens under the visible part of the bar, so cutting it brings the menu closer to the entry.
            const auto barPos=ImGui::GetWindowPos(),barSize=ImGui::GetWindowSize();
            ImGui::PushClipRect(barPos,{barPos.x+barSize.x,barPos.y+barSize.y-MenuRaise},true);
            const bool opened=ImGui::BeginMenu(caption.c_str(),enabled);
            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar();
            if(opened) {
                anyMenuOpen=true;
                WapMapImGui::MenuFrame();
                DrawNativeContext(hEntries[i]->GetContext());
                ImGui::EndMenu();
            }
            ImGui::PopClipRect();
            ImGui::PopID();
        }
        nativeFocus=false;
        ImGui::EndDisabled();
        ImGui::EndMenuBar();
        if(interactive && (nativeReleaseFocus || (!anyMenuOpen && ImGui::IsWindowFocused() &&
            (ImGui::IsKeyPressed(ImGuiKey_Escape) || (!focus && (ImGui::IsKeyReleased(ImGuiKey_LeftAlt) || ImGui::IsKeyReleased(ImGuiKey_RightAlt))) ||
             (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsWindowHovered()))))) {
            ImGui::SetWindowFocus(nullptr);
            nativeReleaseFocus=false;
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(6);
    const int buttonsLeft = hge->System_GetState(HGE_SCREENWIDTH) -
        LAY_APP_BUTTONS_COUNT * LAY_APP_BUTTON_W - GV->editState->bMaximized * 2;
    const float menuRight = viewport->Pos.x + LAY_APPMENU_X + GetNativeMenuWidth();
    if (menuRight < viewport->Pos.x + buttonsLeft) {
        // Below the dimming of dialogs.
        ImGui::GetBackgroundDrawList()->AddRectFilled(
            {menuRight, viewport->Pos.y + LAY_APPMENU_Y},
            {viewport->Pos.x + buttonsLeft, viewport->Pos.y + LAY_APPMENU_Y + menuHeight},
            IM_COL32(0x2f,0x2f,0x2f,0xff));
    }
    if(!GV->editState->bMaximized) {
        auto* draw=ImGui::GetForegroundDrawList();
        const auto min=viewport->Pos;
        const auto max=ImVec2(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
        const auto color=ImGui::GetColorU32(ImGuiCol_Border);
        draw->AddLine({min.x+0.5f,min.y+0.5f},{max.x-0.5f,min.y+0.5f},color);
        draw->AddLine({min.x+0.5f,min.y+0.5f},{min.x+0.5f,max.y-0.5f},color);
        draw->AddLine({min.x+0.5f,max.y-0.5f},{max.x-0.5f,max.y-0.5f},color);
        draw->AddLine({max.x-0.5f,min.y+0.5f},{max.x-0.5f,max.y-0.5f},color);
    }
}
#endif
