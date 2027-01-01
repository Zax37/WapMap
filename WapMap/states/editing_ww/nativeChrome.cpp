#include "../editing_ww.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../../cAppMenu.h"
#include "../../cModeMenuBar.h"
#include "../../cInterfaceSheet.h"
#include "../../imguiTheme.h"
#include "../../nativeContextMenu.h"
#include "../../langID.h"
#include "../../../shared/gcnWidgets/wComboButton.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cmath>
#include <numeric>
#include <SDL3/SDL_opengl.h>

extern HGE* hge;
struct State::EditingWW::NativeChrome {
    SHR::Container* models = nullptr;
    std::vector<gcn::Widget*> widgets;
    gcn::Widget* action = nullptr;
    WWD::Parser* document = nullptr;
    float value = 0;
    bool busy = false;
    SHR::Context* context = nullptr;
    SHR::Context* contextAction = nullptr;
    int contextActionId = -1;
    WWD::Parser* contextDocument = nullptr;
    int ownObject = -1; // whose name is being edited
    WWD::Parser* ownObjectDocument = nullptr;
    std::array<char,128> ownObjectName{};
};
namespace {
bool BeginStrip(const char* name,int y,int height) {
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos({viewport->Pos.x,viewport->Pos.y+y},ImGuiCond_Always);
    ImGui::SetNextWindowSize({viewport->Size.x,static_cast<float>(height)},ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize,{1,1});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    const bool shown=ImGui::Begin(name,nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|
        ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoBringToFrontOnFocus);
    if(shown) {
        const auto p=ImGui::GetWindowPos();
        ImGui::GetWindowDrawList()->AddRectFilled(
            p, {p.x+viewport->Size.x, p.y+static_cast<float>(height)},
            IM_COL32(0x2f,0x2f,0x2f,0xff));
        ImGui::GetWindowDrawList()->AddRectFilled(p,{p.x+viewport->Size.x,p.y+1},IM_COL32(0x58,0x58,0x58,255));
    }
    return shown;
}
void EndStrip(bool interactive) {
    if(interactive && ImGui::IsWindowFocused() && !ImGui::IsAnyItemActive() &&
       !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId) &&
       (ImGui::IsMouseReleased(ImGuiMouseButton_Left)||ImGui::IsKeyPressed(ImGuiKey_Escape))) ImGui::SetWindowFocus(nullptr);
    ImGui::End(); ImGui::PopStyleVar(3);
}
void Tooltip(gcn::Widget* widget) {
    if(widget->GetTooltip() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        const std::string text=widget->GetTooltip();
        ImGui::SetTooltip("%s",text.c_str());
    }
}
bool DrawToolButton(SHR::But* button,int offsetY,bool interactive) {
    if(!button->isLocallyVisible()) return false;
    ImGui::PushID(button);
    ImGui::SetCursorPos({static_cast<float>(button->getX()),static_cast<float>(button->getY()-offsetY)});
    ImGui::BeginDisabled(!interactive || !button->isLocallyEnabled());
    const ImVec2 size{static_cast<float>(button->getWidth()),static_cast<float>(button->getHeight())};
    const bool background=button->isRenderingBG();
    const bool hit=background?WapMapImGui::BitmapButton(*hge,*GV->fntMyriad16,*GV->hGfxInterface,"",size,button->isHighlighted()):ImGui::InvisibleButton("##button",size,ImGuiButtonFlags_EnableNav);
    auto* draw=ImGui::GetWindowDrawList();
    const auto p=ImGui::GetItemRectMin(),end=ImGui::GetItemRectMax();
    if(auto* icon=button->getIcon()) {
        const auto color=button->getIconColor();
        const bool enabled=interactive && button->isLocallyEnabled();
        const float alpha=(!button->isLocallyEnabled() && !background?0.33f:1.f)*GETA(color);
        const ImVec2 position{p.x,p.y-1};
        WapMapImGui::Icon(draw,*hge,icon,position,size,IM_COL32(GETR(color),GETG(color),GETB(color),static_cast<int>(alpha)));
        if(enabled && (button->isHighlighted() || ImGui::IsItemHovered() || ImGui::IsItemActive() || WapMapImGui::IsKeyboardFocused())) {
            // The icon is added to itself, which is how SHR::But lights it up.
            draw->AddCallback([](const ImDrawList*,const ImDrawCmd*) { glBlendFunc(GL_SRC_ALPHA,GL_ONE); },nullptr);
            WapMapImGui::Icon(draw,*hge,icon,position,size);
            draw->AddCallback(ImGui::GetPlatformIO().DrawCallback_ResetRenderState,nullptr);
        }
    }
    if(WapMapImGui::IsKeyboardFocused()) draw->AddRect(p,end,ImGui::GetColorU32(ImGuiCol_NavCursor));
    Tooltip(button);
    ImGui::EndDisabled(); ImGui::PopID();
    return hit;
}
}
void State::EditingWW::InitNativeChrome() {
    if(nativeChrome) return;
    nativeChrome=new NativeChrome;
    auto& n=*nativeChrome;
    n.models=new SHR::Container;
    n.models->setVisible(false);
    conMain->add(n.models,0,0);
    const auto mainBounds=conMain->getDimension();
    n.widgets={cbutActiveMode,hmbTile->ddActivePlane,hmbTile->butIconSelect,hmbTile->butIconPencil,hmbTile->butIconBrush,
        hmbTile->butIconFill,hmbTile->butIconWriteID,hmbTile->butZoom,butMicroTileCB,butMicroObjectCB,sliZoom};
    for(auto* button:hmbObject->vButtons) n.widgets.push_back(button);
    for(auto* widget:n.widgets) {
        const auto position=widget->getDimension();
        conMain->remove(widget); n.models->add(widget,position.x,position.y);
    }
    conMain->setDimension(mainBounds);
}
void State::EditingWW::DestroyNativeChrome() {
    if(!nativeChrome) return;
    for(auto* widget:nativeChrome->widgets) {
        const auto position=widget->getDimension();
        nativeChrome->models->remove(widget); conMain->add(widget,position.x,position.y);
    }
    conMain->remove(nativeChrome->models);
    delete nativeChrome->models;
    delete nativeChrome; nativeChrome=nullptr;
}
bool State::EditingWW::ThinkNativeChrome() {
    InitNativeChrome();
    auto& n=*nativeChrome;
    if (MDI) {
        // Switches to the clicked map first, so that its coordinates are used.
        MDI->ProcessImGuiActions();
        MDI->RouteImGuiInput();
    }
    if(n.busy) return true;
    if(n.contextAction) {
        auto* source=n.contextAction;
        n.contextAction=nullptr;
        if(!_isOnTop() || !hParser || n.contextDocument!=hParser) return false;
        auto* entry=source->GetElementByID(n.contextActionId);
        if(!entry || !entry->IsEnabled()) return false;
        n.busy=true;
        source->EmulateClickID(n.contextActionId);
        n.busy=false;
        return true;
    }
    if(!n.action) return false;
    auto* source=n.action; n.action=nullptr;
    if(std::find(n.widgets.begin(),n.widgets.end(),source)==n.widgets.end()) return false;
    if(!_isOnTop() || n.document!=hParser || !hParser || !std::isfinite(n.value) || !source->isLocallyEnabled() || !source->isLocallyVisible()) return false;
    if(source==cbutActiveMode) cbutActiveMode->setSelectedEntryID(static_cast<int>(n.value));
    else if(source==hmbTile->ddActivePlane) {
        const int plane=static_cast<int>(n.value);
        if(plane<0 || plane>=static_cast<int>(GetLayerChoices().size())) return false;
        hmbTile->ddActivePlane->setSelected(plane,false);
    } else if(source==sliZoom) sliZoom->setValue(n.value);
    n.busy=true;
    source->simulateAction();
    n.busy=false;
    return source!=sliZoom;
}
void State::EditingWW::DrawOwnObjectPopup() {
    auto& n=*nativeChrome;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{8,8});
    const bool opened=ImGui::BeginPopup("###WapMapOwnObject");
    ImGui::PopStyleVar();
    if(!opened) return;
    const auto& objects=MDI->GetActiveDoc()->vOwnObjects;
    if(n.ownObjectDocument!=hParser || n.ownObject>=static_cast<int>(objects.size())) ImGui::CloseCurrentPopup();
    else {
        ImGui::TextUnformatted(GETL2S("OwnObject","Name"));
        if(ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(240);
        bool done=ImGui::InputText("##name",n.ownObjectName.data(),n.ownObjectName.size(),ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_AutoSelectAll);
        done|=ImGui::Button(GETL2S("OwnObject","Save"));
        ImGui::SameLine();
        if(ImGui::Button(GETL2S("OwnObject","Remove"))) {
            hmbObject->RemoveOwnObject(n.ownObject);
            ImGui::CloseCurrentPopup();
        } else if(done) {
            if(n.ownObjectName[0]) hmbObject->RenameOwnObject(n.ownObject,n.ownObjectName.data());
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndPopup();
}
void State::EditingWW::DrawNativeChrome() {
    if (!hParser || !MDI || MDI->GetDocsCount() == 0) {
        hge->Input_SetKeyboardCaptureOverride(false);
        hge->Input_SetSharedKeys({});
    }
    InitNativeChrome();
    auto& n=*nativeChrome;
    const bool interactive=_isOnTop() && !n.busy && !n.action;
    // A modal backdrop keeps its normal contrast; one dim layer is enough.
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha,_isOnTop()?ImGui::GetStyle().DisabledAlpha:1.f);
    const auto queue=[&](gcn::Widget* source,float value=0) {
        if(interactive) { n.action=source; n.value=value; n.document=hParser; }
    };
    const int width=hge->System_GetState(HGE_SCREENWIDTH),height=hge->System_GetState(HGE_SCREENHEIGHT);
    const auto* viewport=ImGui::GetMainViewport();
    const auto openOwnObject=[&](int index,float x) {
        const auto& objects=MDI->GetActiveDoc()->vOwnObjects;
        if(index>=static_cast<int>(objects.size())) return;
        n.ownObject=index;
        n.ownObjectDocument=hParser;
        std::snprintf(n.ownObjectName.data(),n.ownObjectName.size(),"%s",objects[index].name.c_str());
        ImGui::OpenPopup("###WapMapOwnObject");
        const float right=x>=0?x:hmbObject->GetOwnObjectX(index);
        ImGui::SetNextWindowPos({viewport->Pos.x+right,viewport->Pos.y+LAY_MODEBAR_Y+LAY_MODEBAR_H},ImGuiCond_Always);
    };
    const bool toolbarShown=hParser && BeginStrip("###WapMapToolbar",LAY_MODEBAR_Y,LAY_MODEBAR_H);
    if(toolbarShown) {
        if(hParser) {
            ImGui::PushID(cbutActiveMode);
            const auto& entries=cbutActiveMode->getEntries();
            const bool enabled=cbutActiveMode->isLocallyEnabled();
            auto* draw=ImGui::GetWindowDrawList();
            // Drawn like SHR::ComboBut: one frame, the selected part is pressed in.
            const ImVec2 origin{viewport->Pos.x+cbutActiveMode->getX(),viewport->Pos.y+cbutActiveMode->getY()};
            const ImVec2 corner{origin.x+cbutActiveMode->getWidth(),origin.y+cbutActiveMode->getHeight()};
            WapMapImGui::ButtonFrame(draw,*hge,*GV->hGfxInterface,2,{origin.x+1,origin.y+1},{corner.x-1,corner.y-1},IM_COL32_WHITE);
            float left=origin.x,textX=origin.x+6;
            for(size_t i=0;i<entries.size();++i) {
                ImGui::PushID(static_cast<int>(i));
                const bool last=i+1==entries.size();
                const float right=last?corner.x:left+entries[i].GetWidth()+(i==0?3.f:0.f);
                ImGui::SetCursorScreenPos({left,origin.y});
                ImGui::BeginDisabled(!interactive || !enabled);
                const bool clicked=ImGui::InvisibleButton("##mode",{right-left,corner.y-origin.y},ImGuiButtonFlags_EnableNav);
                const bool hovered=ImGui::IsItemHovered(),focused=WapMapImGui::IsKeyboardFocused();
                ImGui::EndDisabled();
                draw->PushClipRect({left,origin.y},{right,corner.y},true);
                if(cbutActiveMode->getSelectedEntryID()==static_cast<int>(i))
                    WapMapImGui::ButtonFrame(draw,*hge,*GV->hGfxInterface,0,origin,corner,IM_COL32(255,255,255,170));
                else if(hovered) draw->AddRectFilled({origin.x+2,origin.y+2},{corner.x-2,corner.y-2},IM_COL32(255,255,255,18));
                if(focused) WapMapImGui::ButtonFrame(draw,*hge,*GV->hGfxInterface,3,origin,corner,IM_COL32(255,255,255,125));
                draw->PopClipRect();
                if(auto* icon=entries[i].GetIcon()) {
                    if(i>0) textX+=1;
                    WapMapImGui::Sprite(draw,*hge,icon,{textX,origin.y+std::floor((corner.y-origin.y-icon->GetHeight())/2)-1});
                    textX+=17;
                } else textX+=i>0?3.f:1.f;
                const std::string caption=entries[i].GetCaption();
                WapMapImGui::BitmapText(draw,*hge,*GV->fntMyriad16,
                    {textX,origin.y+(corner.y-origin.y)/2-1-GV->fntMyriad16->GetHeight()/2},caption.c_str(),IM_COL32(0xe1,0xe1,0xe1,enabled?255:117));
                textX+=GV->fntMyriad16->GetStringWidth(caption.c_str())+(i==0?8:7);
                if(clicked) queue(cbutActiveMode,static_cast<float>(i));
                left=right; ImGui::PopID();
            }
            ImGui::PopID();
            if(auto* combo=hmbTile->ddActivePlane; combo->isLocallyVisible()) {
                const auto choices=GetLayerChoices();
                ImGui::SetCursorScreenPos({viewport->Pos.x+static_cast<float>(combo->getX()),
                                           viewport->Pos.y+static_cast<float>(combo->getY())});
                ImGui::SetNextItemWidth(static_cast<float>(combo->getWidth()));
                const int selected=combo->getSelected();
                const auto label=selected>=0 && selected<static_cast<int>(choices.size())?choices[selected].label:std::string();
                const ImVec2 min=ImGui::GetCursorScreenPos(),max{min.x+combo->getWidth(),min.y+combo->getHeight()};
                const bool comboEnabled=combo->isLocallyEnabled();
                auto* comboDraw=ImGui::GetWindowDrawList();
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{4,(combo->getHeight()-ImGui::GetFontSize())/2});
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0);
                for(const int color:{ImGuiCol_FrameBg,ImGuiCol_FrameBgHovered,ImGuiCol_FrameBgActive}) ImGui::PushStyleColor(color,IM_COL32_BLACK_TRANS);
                ImGui::BeginDisabled(!interactive || !comboEnabled);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{6,6});
                const bool comboOpen=ImGui::BeginCombo("##active-plane",nullptr,ImGuiComboFlags_NoArrowButton|ImGuiComboFlags_HeightLarge);
                ImGui::PopStyleVar();
                WapMapImGui::FieldFrame(comboDraw,*hge,*GV->hGfxInterface,comboOpen,min,max,IM_COL32_WHITE);
                const float arrowTop=min.y+7,arrowBottom=arrowTop+GV->hGfxInterface->sprDropDownBarArrow->GetHeight();
                WapMapImGui::StretchSprite(comboDraw,*hge,GV->hGfxInterface->sprDropDownBarArrow,
                    {max.x-16,comboOpen?arrowBottom:arrowTop},{max.x-16+GV->hGfxInterface->sprDropDownBarArrow->GetWidth(),comboOpen?arrowTop:arrowBottom},
                    comboEnabled?IM_COL32_WHITE:IM_COL32(0x5e,0x5e,0x5e,255));
                comboDraw->PushClipRect(min,{max.x-18,max.y},true);
                comboDraw->AddText({min.x+6,min.y+3},IM_COL32(0xe1,0xe1,0xe1,comboEnabled?255:119),label.c_str());
                comboDraw->PopClipRect();
                if(comboOpen) {
                    std::vector<int> order(choices.size());
                    std::iota(order.begin(),order.end(),0);
                    std::ranges::stable_sort(order,{},[&](int i) { return choices[i].order; });
                    for(const int i:order) {
                        ImGui::PushID(i);
                        if(ImGui::Selectable(choices[i].label.c_str(),i==selected)) queue(combo,static_cast<float>(i));
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
                Tooltip(combo); ImGui::EndDisabled(); ImGui::PopStyleColor(3); ImGui::PopStyleVar(2);
            }
        }
        if(hmbTile->IsVisible()) {
            for(auto* button:{hmbTile->butIconSelect,hmbTile->butIconPencil,hmbTile->butIconBrush,hmbTile->butIconFill,hmbTile->butIconWriteID,hmbTile->butZoom})
                if(DrawToolButton(button,LAY_MODEBAR_Y,interactive && !n.action)) queue(button);
        }
        if(hmbObject->IsVisible()) for(auto* button:hmbObject->vButtons) {
            if(DrawToolButton(button,LAY_MODEBAR_Y,interactive && !n.action)) queue(button);
            if(const int own=hmbObject->GetOwnObject(button); own>=0 && button->isLocallyVisible() && interactive && ImGui::IsItemClicked(ImGuiMouseButton_Right))
                openOwnObject(own,static_cast<float>(button->getX()));
        }
        if(const int own=hmbObject->TakeEditedOwnObject(); own>=0) openOwnObject(own,-1);
        DrawOwnObjectPopup();
        if(hmbActive) for(const int x:hmbActive->vSeparators) {
            const auto origin=ImGui::GetWindowPos(); ImGui::GetWindowDrawList()->AddRectFilled({origin.x+x-1,origin.y+2},{origin.x+x,origin.y+LAY_MODEBAR_H-3},IM_COL32(0x3e,0x3e,0x3e,255));
        }
    }
    if(toolbarShown) {
        const auto origin=ImGui::GetWindowPos();
        ImGui::GetWindowDrawList()->AddRectFilled({origin.x,origin.y+LAY_MODEBAR_H-1},{origin.x+width,origin.y+LAY_MODEBAR_H},IM_COL32(0x58,0x58,0x58,255));
        EndStrip(interactive);
    }
    const int statusY=height-LAY_STATUS_H;
    if(BeginStrip("###WapMapStatus",statusY,LAY_STATUS_H)) {
        for(auto* button:{butMicroTileCB,butMicroObjectCB}) if(DrawToolButton(button,statusY,interactive && !n.action)) queue(button);
        if(hParser) {
            int wx=-1,wy=-1,tx=-1,ty=-1; float mx,my; hge->Input_GetMousePos(&mx,&my);
            if(interactive && hge->Input_IsMouseOver() && conMain->getWidgetAt(mx,my)==vPort->GetWidget()) {
                auto* plane=GetActivePlane();
                wx=Scr2WrdX(plane,mx); wy=Scr2WrdY(plane,my);
                if(plane->GetTileWidth()>0 && plane->GetPlaneWidth()>0) tx=(wx/plane->GetTileWidth())%plane->GetPlaneWidth();
                if(plane->GetTileHeight()>0 && plane->GetPlaneHeight()>0) ty=(wy/plane->GetTileHeight())%plane->GetPlaneHeight();
            }
            const std::string zoomLabel=GETL2S("Various","Zoom");
            const float zoomLabelX=width-200.f-ImGui::CalcTextSize(zoomLabel.c_str()).x;
            const ImU32 captionColor=IM_COL32(0xe1,0xe1,0xe1,0xaa);
            const float stripTop=ImGui::GetWindowPos().y;
            ImGui::SetCursorPos({68,5});
            std::string statusText;
            if(ImGui::BeginChild("values",{std::max(1.f,zoomLabelX-78.f),22},ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_NoNavInputs)) {
                const std::pair<const char*,std::string> fields[]{
                    {GETL2S("Various","TilesOnScreen"),std::to_string(iTilesOnScreen)},
                    {GETL2S("Various","ObjectsOnScreen"),std::to_string(iObjectsOnScreen)},
                    {GETL2S("Various","WorldMousePosition"),std::to_string(wx)+"x"+std::to_string(wy)},
                    {GETL2S("Various","TileMousePosition"),std::to_string(tx)+"x"+std::to_string(ty)},
                    {"FPS:",std::to_string(hge->Timer_GetFPS())}};
                for(size_t i=0;i<std::size(fields);++i) {
                    if(i) ImGui::SameLine(0,20);
                    const auto caption=std::string(fields[i].first)+" ";
                    const auto text=caption+fields[i].second;
                    if(!statusText.empty()) statusText+='\n';
                    statusText+=text;
                    ImGui::PushStyleColor(ImGuiCol_Text,captionColor);
                    ImGui::TextUnformatted(caption.c_str());
                    ImGui::PopStyleColor(); ImGui::SameLine(0,0);
                    ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32_WHITE);
                    ImGui::TextUnformatted(fields[i].second.c_str());
                    ImGui::PopStyleColor();
                    // The lines span the whole strip, not just the text.
                    const float x=std::floor(ImGui::GetItemRectMax().x+10);
                    const auto childMin=ImGui::GetWindowPos();
                    auto* draw=ImGui::GetWindowDrawList();
                    draw->PushClipRect({childMin.x,stripTop},{childMin.x+ImGui::GetWindowWidth(),stripTop+LAY_STATUS_H});
                    draw->AddRectFilled({x,stripTop+2},{x+1,stripTop+LAY_STATUS_H-3},IM_COL32(0x56,0x56,0x56,0x7f));
                    draw->PopClipRect();
                }
            }
            ImGui::EndChild();
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s",statusText.c_str());
            char zoomText[16]; std::snprintf(zoomText,sizeof(zoomText),"%.1fx",fZoom);
            ImGui::PushStyleColor(ImGuiCol_Text,captionColor);
            ImGui::SetCursorPos({zoomLabelX,5}); ImGui::TextUnformatted(zoomLabel.c_str());
            ImGui::SetCursorPos({width-170.f-ImGui::CalcTextSize(zoomText).x,5}); ImGui::TextUnformatted(zoomText);
            ImGui::PopStyleColor();
        }
        if(sliZoom->isLocallyVisible()) {
            float value=static_cast<float>(sliZoom->getValue());
            ImGui::SetCursorPos({static_cast<float>(sliZoom->getX()),static_cast<float>(sliZoom->getY()-statusY)});
            ImGui::BeginDisabled(!interactive || !sliZoom->isLocallyEnabled());
            if(WapMapImGui::BitmapSlider(*hge,*GV->hGfxInterface,"##zoom",value,-5,5,static_cast<float>(sliZoom->getWidth()),1,11)) queue(sliZoom,value);
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
                const std::string label=GETL2S("Various","Zoom");
                ImGui::SetTooltip("%s %.2fx",label.c_str(),fZoom);
            }
            ImGui::EndDisabled();
        }
    }
    EndStrip(interactive);
    if(hParser && MDI->GetDocsCount() > 0) {
        const float dockY=static_cast<float>(LAY_MDI_Y);
        const float dockHeight=std::max(1.f,static_cast<float>(height)-dockY-LAY_STATUS_H);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::SetNextWindowPos({viewport->Pos.x,viewport->Pos.y+dockY},ImGuiCond_Always);
        ImGui::SetNextWindowSize({viewport->Size.x,dockHeight},ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
        const auto dockFlags=ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoCollapse|
            ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|
            ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoBringToFrontOnFocus|
            ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|
            ImGuiWindowFlags_NoBackground;
        ImGui::Begin("###WapMapMapDockspaceHost",nullptr,dockFlags);
        const ImGuiID dockspaceId=ImGui::GetID("WapMapMapDockspace");
        ImGui::PushStyleColor(ImGuiCol_TitleBg,WapMapImGui::Grey(0x2f));
        ImGui::PushStyleColor(ImGuiCol_TitleBgActive,WapMapImGui::Grey(0x2f));
        ImGui::DockSpace(dockspaceId,{0,0},ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::PopStyleColor(2);
        ImGui::End();
        ImGui::PopStyleVar(2);
        MDI->DrawImGuiViews(dockspaceId);
        const bool showWelcome = !MDI->HasDockedMainViewportDoc();
        winWelcome->setVisible(showWelcome);
        if (showWelcome) {
            const int welcomeX = (width - winWelcome->getWidth()) / 2;
            const int canvasTop = LAY_MDI_Y;
            const int canvasHeight = height - canvasTop - LAY_STATUS_H;
            const int welcomeY = canvasTop + (canvasHeight - winWelcome->getHeight()) / 2;
            winWelcome->setPosition(welcomeX, welcomeY);
        }
    }
    // Legacy context widgets are covered by the native map image. Use their
    // models and action listeners, but let ImGui own drawing and mouse capture.
    for(auto* context : {objContext,tilContext}) {
        if(_isOnTop() && context->isVisible()) {
            n.context=context;
            n.contextDocument=hParser;
            context->hide();
            ImGui::OpenPopup("###WapMapContext");
            ImGui::SetNextWindowPos(ImGui::GetMousePos(),ImGuiCond_Appearing);
        }
    }
    const WapMapImGui::MenuStyle menuStyle;
    if(WapMapImGui::BeginMenuPopup("###WapMapContext")) {
        if(!hParser || n.contextDocument!=hParser || !_isOnTop()) {
            ImGui::CloseCurrentPopup();
        } else {
            WapMapImGui::ContextMenu(n.context,*hge,[&](SHR::Context* context,int id) {
                n.contextAction=context;
                n.contextActionId=id;
            });
        }
        ImGui::EndPopup();
    }
    if(draggedFilesIn) {
        // Same list as in Render(), which the native map image would cover.
        auto* draw=ImGui::GetForegroundDrawList(const_cast<ImGuiViewport*>(viewport));
        const auto& font=*GV->fntMyriad16;
        const auto& files=hge->System_GetDraggedFiles();
        const size_t shown=std::min<size_t>(files.size(),IM_ARRAYSIZE(sprDraggedFileIcon));
        const auto text=[&](float x,float y,const char* value) {
            WapMapImGui::BitmapText(draw,*hge,font,{viewport->Pos.x+x,viewport->Pos.y+y},value,IM_COL32_WHITE);
        };
        const auto centered=[&](float y,const char* value) {
            text(static_cast<float>(width/2-static_cast<int>(font.GetStringWidth(value,false))/2),y,value);
        };
        draw->AddRectFilled({viewport->Pos.x,viewport->Pos.y+LAY_VIEWPORT_Y},
                            {viewport->Pos.x+width,viewport->Pos.y+height},IM_COL32(0,0,0,0xEE));
        float y=static_cast<float>(height/2+18);
        if(files.empty()) centered(y,GETL(Lang_FilesDragged_Unsupported));
        else {
            constexpr int maximum=500;
            int listWidth=0;
            for(const auto& file:files)
                listWidth=std::max(listWidth,static_cast<int>(font.GetStringWidth(file.c_str(),false)));
            listWidth=std::min(listWidth,maximum);
            y-=static_cast<float>(shown*9);
            centered(y,GETL(Lang_FilesDragged_MapsToOpen));
            y+=36;
            const float x=static_cast<float>(width/2-listWidth/2-10);
            for(size_t i=0;i<shown;++i,y+=18) {
                WapMapImGui::Sprite(draw,*hge,sprDraggedFileIcon[i],{viewport->Pos.x+x,viewport->Pos.y+y});
                std::string name=files[i];
                if(font.GetStringWidth(name.c_str(),false)>maximum) {
                    while(name.size()>5 && font.GetStringWidth(name.c_str(),false)>maximum-10) name.erase(0,5);
                    name.insert(0,"(...)");
                }
                text(x+20,y,name.c_str());
            }
            if(files.size()>shown) {
                char more[256];
                std::snprintf(more,sizeof more,GETL(Lang_FilesDragged_AndMore),static_cast<int>(files.size()-shown));
                centered(y,more);
            }
        }
    }
    ImGui::PopStyleVar();
}
#endif
