#include "history.h"
#include "../cMDI.h"
#include "../cUndoManager.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#endif

#define HISTORY_WIN_WIDTH 260
#define HISTORY_WIN_HEIGHT 360

winHistory::winHistory() : cWindow(GETL2S("History", "WinCaption"), HISTORY_WIN_WIDTH, HISTORY_WIN_HEIGHT) {
    lbSteps = new SHR::ListBox(this);
    lbSteps->setDimension(gcn::Rectangle(0, 0, HISTORY_WIN_WIDTH - 4, HISTORY_WIN_HEIGHT - 28));
    lbSteps->addActionListener(this);
    saSteps = new SHR::ScrollArea(lbSteps, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_AUTO);
    saSteps->setDimension(gcn::Rectangle(0, 0, HISTORY_WIN_WIDTH - 4, HISTORY_WIN_HEIGHT - 28));
    myWin.add(saSteps, 1, 1);
}

cUndoManager *winHistory::GetHistory() {
    auto *document = GV->editState && GV->editState->MDI ? GV->editState->MDI->GetActiveDoc() : nullptr;
    return document ? document->hUndoMgr : nullptr;
}

int winHistory::getNumberOfElements() {
    const auto *history = GetHistory();
    return history ? int(history->GetStepsCount()) + 1 : 0;
}

std::string winHistory::getElementAt(int i) {
    const auto *history = GetHistory();
    if (!history || i < 0 || i > int(history->GetStepsCount())) return "";
    return i ? std::to_string(i) + ". " + history->GetLabel(i - 1) : GETL2S("History", "Oldest");
}

void winHistory::Toggle() {
    if (isOpened()) {
        Close();
        return;
    }
    Open();
#ifndef WAPMAP_ENABLE_IMGUI
    myWin.setPosition(30, LAY_VIEWPORT_Y + 40);
#endif
}

void winHistory::Restore() {
    Open();
#ifdef WAPMAP_ENABLE_IMGUI
    positionOnOpen = false;
#endif
}

void winHistory::Think() {
#ifdef WAPMAP_ENABLE_IMGUI
    if (requested >= 0 && GV->editState->_isOnTop()) GV->editState->GoToHistoryStep(requested);
    requested = -1;
#else
    if (!isOpened()) return;
    const auto *history = GetHistory();
    const size_t position = history ? history->GetPosition() : 0, count = history ? history->GetStepsCount() : 0;
    if (position != shownPosition || count != shownCount || lbSteps->getSelected() != int(position)) {
        shownPosition = position;
        shownCount = count;
        lbSteps->adjustSize();
        lbSteps->setSelected(int(position), false);
    }
    lbSteps->setEnabled(history && GV->editState->CanUseHistory());
#endif
}

void winHistory::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() == lbSteps) GV->editState->GoToHistoryStep(lbSteps->getSelected());
}

#ifdef WAPMAP_ENABLE_IMGUI
void winHistory::Open() { open = positionOnOpen = true; }

void winHistory::Close() {
    open = false;
    requested = -1;
}

void winHistory::DrawImGui() {
    if (!open) return;
    auto &e = *GV->editState;
    if (!e.MDI || !e.MDI->GetActiveDoc() || !e._isOnTop()) return;
    if (positionOnOpen) {
        ImGui::SetNextWindowPos({e.MDI->GetActiveDoc()->fViewportX + 30.f, e.MDI->GetActiveDoc()->fViewportY + 30.f},
                                ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowFocus();
        positionOnOpen = false;
        shownCount = size_t(-1);
    }
    ImGui::SetNextWindowSize({HISTORY_WIN_WIDTH, HISTORY_WIN_HEIGHT}, ImGuiCond_Always);
    const auto caption = cMDI::GetWindowCaption(GETL2S("History", "WinCaption"), HISTORY_WIN_WIDTH);
    const auto title = caption + "###WapMapHistory";
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                                                               ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoFocusOnAppearing)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, caption.c_str());
        ImGui::SetCursorPos({2, 25});
        ImGui::PushStyleColor(ImGuiCol_ChildBg, WapMapImGui::Grey(0x13));
        ImGui::PushStyleColor(ImGuiCol_Header, {0.08f, 0.52f, 0.89f, 1.f});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        ImGui::BeginDisabled(!e.CanUseHistory());
        if (ImGui::BeginChild("steps", {HISTORY_WIN_WIDTH - 4, HISTORY_WIN_HEIGHT - 27})) {
            const auto *history = GetHistory();
            const size_t position = history->GetPosition(), count = history->GetStepsCount();
            for (int i = 0; i < getNumberOfElements(); ++i) {
                ImGui::PushID(i);
                const auto p = ImGui::GetCursorScreenPos();
                const bool current = i == int(position);
                if (ImGui::Selectable("##step", current, ImGuiSelectableFlags_None, {0, 20})) requested = i;
                if (current && (position != shownPosition || count != shownCount)) ImGui::SetScrollHereY();
                WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, {p.x + 4, p.y + 2},
                                        getElementAt(i).c_str(),
                                        i > int(position) ? IM_COL32(140, 140, 140, 255) : IM_COL32_WHITE);
                ImGui::PopID();
            }
            shownPosition = position;
            shownCount = count;
        }
        ImGui::EndChild();
        ImGui::EndDisabled();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) visible = false;
            // the editor doesn't get keys when this window is focused
            const int position = int(GetHistory()->GetPosition());
            if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z)) requested = position - 1;
            if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) ||
                ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)) requested = position + 1;
        }
    }
    ImGui::End();
    if (!visible) Close();
}
#endif
