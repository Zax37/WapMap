#include "rooms.h"
#include "../cMDI.h"
#include "../games/editor.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#endif

#define ROOMS_WIN_WIDTH 330
#define ROOMS_WIN_HEIGHT 360

winRooms::winRooms() : cWindow(GETL2S("Win_Rooms", "WinCaption"), ROOMS_WIN_WIDTH, ROOMS_WIN_HEIGHT) {
    lbRooms = new SHR::ListBox(this);
    lbRooms->setDimension(gcn::Rectangle(0, 0, ROOMS_WIN_WIDTH - 4, ROOMS_WIN_HEIGHT - 28));
    lbRooms->addActionListener(this);
    saRooms = new SHR::ScrollArea(lbRooms, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_AUTO);
    saRooms->setDimension(gcn::Rectangle(0, 0, ROOMS_WIN_WIDTH - 4, ROOMS_WIN_HEIGHT - 28));
    myWin.add(saRooms, 1, 1);
}

void winRooms::Refresh() {
    names.clear();
    numbers.clear();
    current = -1;
    auto *parser = GV->editState ? GV->editState->hParser : nullptr;
    if (auto *format = parser ? parser->GetFormat() : nullptr) {
        auto *game = GV->games.FindByWwdGame(parser->GetGame());
        const auto rooms = format->GetRooms();
        const int count = static_cast<int>(rooms.size());
        const int first = count && rooms.back().name.empty() ? count - 1 : 0; // the one with the whole map
        for (int place = 0; place < count; ++place) {
            const int i = (first + place) % count;
            if (i == format->GetRoom()) current = place;
            numbers.push_back(i);
            names.push_back(game ? Games::GetText(game->GetRoomLabel(Games::ToScript(rooms[i], i, *parser))) : rooms[i].name);
        }
    }
    lbRooms->adjustSize();
    lbRooms->setSelected(current, false);
#ifdef WAPMAP_ENABLE_IMGUI
    showCurrent = true;
#endif
    if (!HasRooms() && parser && isOpened()) Close();
}

void winRooms::Toggle() {
    if (isOpened()) {
        Close();
        return;
    }
    Refresh();
    if (!HasRooms()) return;
    Open();
#ifndef WAPMAP_ENABLE_IMGUI
    myWin.setPosition(30, LAY_VIEWPORT_Y + 40);
#endif
}

void winRooms::Restore() {
    Open();
#ifdef WAPMAP_ENABLE_IMGUI
    positionOnOpen = false;
#endif
}

void winRooms::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() != lbRooms) return;
    const int room = lbRooms->getSelected();
    if (room >= 0 && room != current) GV->editState->NavigateToRoom(numbers[room]);
}

#ifdef WAPMAP_ENABLE_IMGUI
void winRooms::Think() {
    if (requested >= 0 && requested != current && GV->editState->_isOnTop()) GV->editState->NavigateToRoom(numbers[requested]);
    requested = -1;
}

void winRooms::Open() { open = positionOnOpen = showCurrent = true; }

void winRooms::Close() {
    open = false;
    requested = -1;
}

void winRooms::DrawImGui() {
    if (!open || !HasRooms()) return;
    auto &e = *GV->editState;
    if (!e.MDI || !e.MDI->GetActiveDoc() || !e._isOnTop()) return;
    if (positionOnOpen) {
        ImGui::SetNextWindowPos({e.MDI->GetActiveDoc()->fViewportX + 30.f, e.MDI->GetActiveDoc()->fViewportY + 30.f},
                                ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowFocus();
        positionOnOpen = false;
    }
    ImGui::SetNextWindowSize({ROOMS_WIN_WIDTH, ROOMS_WIN_HEIGHT}, ImGuiCond_Always);
    const char *caption = GETL2S("Win_Rooms", "WinCaption");
    const auto title = std::string(caption) + "###WapMapRooms";
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                                                               ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoFocusOnAppearing)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, caption);
        ImGui::SetCursorPos({2, 25});
        ImGui::PushStyleColor(ImGuiCol_ChildBg, WapMapImGui::Grey(0x13));
        ImGui::PushStyleColor(ImGuiCol_Header, {0.08f, 0.52f, 0.89f, 1.f});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        if (ImGui::BeginChild("rooms", {ROOMS_WIN_WIDTH - 4, ROOMS_WIN_HEIGHT - 27})) {
            for (int i = 0; i < getNumberOfElements(); ++i) {
                ImGui::PushID(i);
                const auto p = ImGui::GetCursorScreenPos();
                if (ImGui::Selectable("##room", i == current, ImGuiSelectableFlags_None, {0, 20})) requested = i;
                if (i == current && showCurrent) ImGui::SetScrollHereY();
                WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, {p.x + 4, p.y + 2},
                                        names[i].c_str(), IM_COL32_WHITE);
                ImGui::PopID();
            }
            showCurrent = false;
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) visible = false;
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) requested = current - 1;
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && current + 1 < getNumberOfElements()) requested = current + 1;
        }
    }
    ImGui::End();
    if (!visible) Close();
}
#endif
