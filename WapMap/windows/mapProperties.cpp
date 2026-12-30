#include "mapProperties.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../states/editing_ww.h"
#include "../langID.h"
#include "../imguiTheme.h"
#include "../legacyText.h"
#include "../cInterfaceSheet.h"
#include <cstdio>

namespace {
constexpr size_t limits[] = {58, 63, 31, 255, 127, 127, 127};
}

bool cMapPropertiesDraft::IsChanged() const {
    for (size_t i = 0; i < fields.size(); ++i) if (savedFields[i] != fields[i].data()) return true;
    return compression != savedCompression || useZ != savedUseZ;
}

winMapProperties::winMapProperties() : cDraftWindow(GETL(Lang_MapProperties), 460, 290) {}

void winMapProperties::Open() {
    auto* editor = GV->editState;
    if (!editor->hParser) return;
    document = editor->hParser;
    editor->SyncWorldOptionsWithParser();
    const char* values[] = {document->GetName(), document->GetAuthor(), document->GetDate(),
        document->GetRezPath(), document->GetTilesPath(), document->GetPalettePath(), document->GetExePath()};
    for (int field = 0; field < 7; ++field) {
        const std::string text = values[field];
        std::snprintf(fields[field].data(), fields[field].size(), "%s", text.c_str());
        savedFields[field] = fields[field].data();
    }
    compression = savedCompression = document->GetFlag(WWD::Flag_w_Compress);
    useZ = savedUseZ = document->GetFlag(WWD::Flag_w_UseZCoords);
    editor->winWorld->setVisible(false);
    open = positionOnOpen = true;
}

void winMapProperties::Close() {
    if (open && document == GV->editState->hParser && document)
        GV->editState->SyncWorldOptionsWithParser();
    open = false;
    document = nullptr;
    cWindow::Close();
}

void winMapProperties::DrawImGui() {
    if (!open) return;
    auto* editor = GV->editState;
    if (!document || document != editor->hParser) { Close(); return; }
    // Validation dialogs and object-edit states must render above this panel.
    if (!editor->_isOnTop()) return;
    if (positionOnOpen) {
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowFocus();
        positionOnOpen = false;
    }
    const auto layout = editor->GetWorldLayout();
    const auto& rows = layout.rows;
    ImGui::SetNextWindowSize(ImVec2(460.f, static_cast<float>(layout.height)), ImGuiCond_Always);
    const auto caption = cMDI::GetWindowCaption(GETL(Lang_MapProperties), 460);
    const auto title = caption + "###WapMapMapProperties";
    bool visible = true;
    const bool drawContent = WapMapImGui::BeginFixedWindow(title.c_str(), &visible,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | AppearingFlags());
    bool save = false, cancel = !visible;
    std::array<std::optional<std::string>, 7> encoded;
    if (drawContent) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, caption.c_str());
        ImGui::PushID(document); // a field being edited must not carry its text over to another map
        const auto children = myWin.getChildrenArea();
        const auto origin = ImGui::GetWindowPos();
        const char* labels[] = {GETL(Lang_Name), GETL(Lang_Author), GETL(Lang_Date), GETL(Lang_PathREZ),
            GETL(Lang_PathTiles), GETL(Lang_PathPAL), GETL(Lang_Exe)};
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
            ImVec2(5.f, std::max(0.f, (20.f - GV->fntMyriad16->GetHeight()) * 0.5f)));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, WapMapImGui::Grey(0x23));
        bool valid = true;
        for (int field = 0; field < 7; ++field) {
            if (rows[field] < 0) continue;
            ImGui::PushID(field);
            WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16,
                ImVec2(origin.x + children.x + 5.f, origin.y + children.y + rows[field]), labels[field]);
            ImGui::SetCursorPos(ImVec2(children.x + 120.f, children.y + static_cast<float>(rows[field])));
            ImGui::SetNextItemWidth(330.f);
            ImGui::BeginDisabled(field == 2);
            ImGui::InputText("##field", fields[field].data(), limits[field] * 4 + 1);
            ImGui::EndDisabled();
            if (field != 2) {
                encoded[field] = LegacyText::MapText(fields[field].data(), limits[field]);
                if (!encoded[field]) {
                    valid = false;
                    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(220, 75, 75, 255));
                    if (ImGui::IsItemHovered()) {
                        const std::string message = GETL2S("MapProperties", "InvalidText");
                        ImGui::SetTooltip("%s (%zu)", message.c_str(), limits[field]);
                    }
                }
            }
            ImGui::PopID();
        }
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);
        auto* draw = ImGui::GetWindowDrawList();
        for (int separator : layout.separators) {
            draw->AddLine(ImVec2(origin.x, origin.y + children.y + separator),
                ImVec2(origin.x + 460.f, origin.y + children.y + separator), IM_COL32(7, 7, 7, 127));
            draw->AddLine(ImVec2(origin.x, origin.y + children.y + separator + 1.f),
                ImVec2(origin.x + 460.f, origin.y + children.y + separator + 1.f), IM_COL32(86, 86, 86, 127));
        }
        const auto checkbox = [&](int x, const char* id, const char* label, bool& value) {
            if (x < 0) return;
            ImGui::SetCursorPos(ImVec2(children.x + x, children.y + layout.checkboxes));
            ImGui::PushID(id);
            WapMapImGui::BitmapCheckbox(*hge, *GV->fntMyriad16, *GV->hGfxInterface, label, value);
            ImGui::PopID();
        };
        checkbox(layout.compression, "compression", GETL(Lang_Compress), compression);
        checkbox(layout.useZ, "z", GETL(Lang_ZCoord), useZ);
        const float buttons = children.y + layout.buttons;
        ImGui::BeginDisabled(!valid);
        ImGui::SetCursorPos(ImVec2(children.x + 240.f, buttons));
        ImGui::PushID("ok");
        save = WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, GETL(Lang_OK), ImVec2(100.f, 33.f));
        ImGui::PopID();
        ImGui::EndDisabled();
        ImGui::SetCursorPos(ImVec2(children.x + 350.f, buttons));
        ImGui::PushID("cancel");
        cancel |= WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, GETL(Lang_Cancel), ImVec2(100.f, 33.f));
        ImGui::PopID();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
            cancel |= ImGui::IsKeyPressed(ImGuiKey_Escape);
        ImGui::PopID();
    }
    ImGui::End();
    if (cancel) { Close(); return; }
    if (save) {
        SHR::TextField* targets[] = {editor->tfwpName, editor->tfwpAuthor, editor->tfwpDate,
            editor->tfwpREZ, editor->tfwpTiles, editor->tfwpPalette, editor->tfwpExe};
        for (int field = 0; field < 7; ++field)
            if (encoded[field]) targets[field]->setText(*encoded[field]);
        editor->cbwpCompress->setSelected(compression);
        editor->cbwpZCoord->setSelected(useZ);
        if (editor->SaveWorldOptions()) Close();
    }
}
#endif
