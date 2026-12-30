#include "mapShotOptions.h"
#include "mapShotValidation.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../states/editing_ww.h"
#include "../cInterfaceSheet.h"
#include "../cColorPicker.h"
#include "../imguiTheme.h"
#include "../platform/platform.h"
#include "../../shared/fileUtils.h"
#include "../langID.h"
#include "../states/dialog.h"
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

winMapShotOptions::winMapShotOptions() : cWindow(GETL(Lang_MapShot)) {}
// The list is shared by all maps, so it would keep the layer chosen for another one.
static void SelectActivePlane() {
    auto& e = *GV->editState;
    e.ddmsPlane->setSelected(e.GetActivePlaneID(), false);
    e.mainListener->action(gcn::ActionEvent(e.ddmsPlane, ""));
}
void winMapShotOptions::Open() {
    auto& e = *GV->editState;
    if (!e.hParser) return;
    document = e.hParser;
    open = positionOnOpen = true;
    browseRequested = saveRequested = false;
    const std::string text = e.tfmsSaveAs->getText();
    std::snprintf(path.data(), path.size(), "%s", text.c_str());
    e.winMapShot->setVisible(false);
    SelectActivePlane();
}
void winMapShotOptions::Close() {
    open = browseRequested = saveRequested = false;
    document = nullptr;
    cWindow::Close();
}
void winMapShotOptions::OnDocumentChange() {
    if (!open) return;
    browseRequested = saveRequested = false;
    if (document == GV->editState->hParser) { // only its assets were replaced
        GV->editState->tfmsSaveAs->setText(path.data(), true);
        return;
    }
    document = GV->editState->hParser;
    std::snprintf(path.data(), path.size(), "%s", GV->editState->tfmsSaveAs->getText().c_str());
    if (document) SelectActivePlane();
}
void winMapShotOptions::Think() {
    if (!open || busy) return;
    auto& e = *GV->editState;
    if (document != e.hParser || !e.hParser) { Close(); return; }
    if (!e._isOnTop()) return;
    if (browseRequested) {
        browseRequested = false;
        busy = true;
        const auto* edited = document;
        const auto file = Platform::SaveFile({{"PNG (*.png)", "png"}, {"JPEG (*.jpg;*.jpeg)", "jpg;jpeg"}},
                                             std::filesystem::u8path(path.data()));
        busy = false;
        if (file && edited == document) {
            const auto utf8 = file->u8string();
            std::snprintf(path.data(), path.size(), "%s", reinterpret_cast<const char*>(utf8.c_str()));
            e.tfmsSaveAs->setText(path.data(), true);
        }
    }
    if (saveRequested) {
        saveRequested = false;
        const std::string output = path.data();
        const int plane = e.ddmsPlane->getSelected();
        if (output.empty() || plane < 0 || plane >= e.hParser->GetPlanesCount() || !e.butmsSave->isLocallyEnabled()) return;
        auto* selectedPlane = e.hParser->GetPlane(plane);
        if (!MapShotValidation::CanSave(output) || !MapShotValidation::Dimensions(selectedPlane->GetPlaneWidthPx(), selectedPlane->GetPlaneHeightPx(), e.slimsScale->getValue())) return;
        if (SHR::PathExists(output)) {
            busy = true;
            const auto* edited = document;
            const int result = State::MessageBox(GETL(Lang_MapShot), GETL2S("MapshotNative", "Overwrite"), ST_DIALOG_ICON_QUESTION, ST_DIALOG_BUT_YESNO);
            busy = false;
            if (result != RETURN_YES || edited != e.hParser) return;
        }
        e.tfmsSaveAs->setText(output);
        // Existing progress/export state remains the owner of rendering and IO.
        e.mainListener->action(gcn::ActionEvent(e.butmsSave, ""));
    }
}
// The same controls as in cColorPicker.
void winMapShotOptions::DrawBackgroundColor(float x, float y) {
    auto* picker = GV->editState->cpmsPicker;
    const auto& font = *GV->fntMyriad16;
    auto* draw = ImGui::GetWindowDrawList();
    const auto window = ImGui::GetWindowPos();
    const ImVec2 origin{window.x + x, window.y + y};
    const char* caption = GETL2("Mapshot", Lang_Ms_BackgroundColor);
    draw->AddRectFilled(origin, {origin.x + 250, origin.y + 22}, IM_COL32(0x37, 0x37, 0x37, 255));
    draw->AddRect(origin, {origin.x + 250, origin.y + 131}, IM_COL32(0x56, 0x56, 0x56, 255));
    WapMapImGui::BitmapText(draw, *hge, font, {origin.x + (250 - font.GetStringWidth(caption)) / 2, origin.y + 3}, caption);
    const DWORD color = picker->GetColor();
    int channels[] = {static_cast<int>(GETR(color)), static_cast<int>(GETG(color)), static_cast<int>(GETB(color))};
    const char* names[] = {"R:", "G:", "B:"};
    bool changed = false;
    constexpr float contentTop = 15;
    for (int i = 0; i < 3; ++i) {
        const float row = y + contentTop + 11 + 25 * i;
        ImGui::PushID(i);
        WapMapImGui::BitmapText(draw, *hge, font, {origin.x + 6, window.y + row + 2}, names[i]);
        ImGui::SetCursorPos({x + 26, row + 5});
        float value = static_cast<float>(channels[i]);
        if (WapMapImGui::BitmapSlider(*hge, *GV->hGfxInterface, "##slider", value, 0, 255, 158, 0)) {
            channels[i] = static_cast<int>(std::round(value));
            changed = true;
        }
        ImGui::SetCursorPos({x + 191, row}); ImGui::SetNextItemWidth(50);
        if (ImGui::InputScalar("##value", ImGuiDataType_S32, &channels[i])) {
            channels[i] = std::clamp(channels[i], 0, 255);
            changed = true;
        }
        ImGui::PopID();
    }
    const float row = y + contentTop + 86;
    WapMapImGui::BitmapText(draw, *hge, font, {origin.x + 6, window.y + row + 2}, "#");
    char hex[7];
    std::snprintf(hex, sizeof(hex), "%02X%02X%02X", channels[0], channels[1], channels[2]);
    ImGui::SetCursorPos({x + 26, row}); ImGui::SetNextItemWidth(75);
    unsigned int parsed;
    if (ImGui::InputText("##hex", hex, sizeof(hex), ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase) &&
        std::strlen(hex) == 6 && std::sscanf(hex, "%x", &parsed) == 1) {
        channels[0] = parsed >> 16; channels[1] = parsed >> 8 & 0xFF; channels[2] = parsed & 0xFF;
        changed = true;
    }
    draw->AddRectFilled({origin.x + 104, window.y + row}, {origin.x + 241, window.y + row + 21},
                        IM_COL32(channels[0], channels[1], channels[2], 255));
    if (changed) picker->SetColor(ARGB(255, channels[0], channels[1], channels[2]));
}
void winMapShotOptions::DrawImGui() {
    if (!open || busy) return;
    auto& e = *GV->editState;
    if (document != e.hParser || !e.hParser) { Close(); return; }
    if (!e._isOnTop()) return;
    if (positionOnOpen) {
        auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_FirstUseEver, {0.5f, 0.5f});
        ImGui::SetNextWindowFocus(); positionOnOpen = false;
    }
    ImGui::SetNextWindowSize({500, 300}, ImGuiCond_Always);
    const auto caption = cMDI::GetWindowCaption(GETL(Lang_MapShot), 500);
    const auto title = caption + "###WapMapMapshotOptions";
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, caption.c_str());
        const auto label = [&](const char* text, float x, float y) {
            ImGui::SetCursorPos({x, y});
            WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, ImGui::GetCursorScreenPos(), text);
        };
        // Positions of the widgets in winMapShot, which is what the legacy interface shows.
        constexpr float left = 1, top = 15;
        const auto& font = *GV->fntMyriad16;
        const auto& skin = *GV->hGfxInterface;
        const auto place = [&](float x, float y) { ImGui::SetCursorPos({left + x, top + y}); };
        const auto notify = [&](gcn::Widget* widget) { e.mainListener->action(gcn::ActionEvent(widget, "")); };
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4.f, 2.f});
        label(GETL(Lang_SaveAs), left + 5, top + 15);
        place(100, 15); ImGui::SetNextItemWidth(348);
        const bool edited = [&] {
            ImGui::PushID(document); // a path being edited must not carry over to another map
            const bool changed = ImGui::InputText("##path", path.data(), path.size());
            ImGui::PopID();
            return changed;
        }();
        if (edited) e.tfmsSaveAs->setText(path.data(), true);
        place(458, 9);
        if (WapMapImGui::BitmapButton(*hge, font, skin, "", {32, 32})) browseRequested = true;
        const auto browse = ImGui::GetItemRectMin();
        const auto* icon = GV->sprIcons[Icon_Open];
        WapMapImGui::Sprite(ImGui::GetWindowDrawList(), *hge, icon,
            {browse.x + (32 - icon->GetWidth()) / 2, browse.y + (32 - icon->GetHeight()) / 2});

        label(e.labmsScale->getCaption().c_str(), left + 5, top + 47);
        place(100, 50);
        float scale = e.slimsScale->getValue();
        if (WapMapImGui::BitmapSlider(*hge, skin, "##scale", scale, 0.1f, 100.f, 390, 0)) {
            e.slimsScale->setValue(scale);
            notify(e.slimsScale);
        }
        label(GETL(Lang_Plane), left + 5, top + 75);
        place(100, 72); ImGui::SetNextItemWidth(250);
        auto* model = e.ddmsPlane->getListModel();
        const int index = e.ddmsPlane->getSelected();
        const auto preview = index >= 0 && index < model->getNumberOfElements() ? std::string(model->getElementAt(index)) : std::string{};
        if (WapMapImGui::BeginCombo(*hge, skin.sprDropDownBarArrow, "##plane", preview.c_str())) {
            for (int i = 0; i < model->getNumberOfElements(); ++i) {
                const std::string text = model->getElementAt(i);
                if (ImGui::Selectable(text.c_str(), i == index)) {
                    e.ddmsPlane->setSelected(i);
                    notify(e.ddmsPlane);
                }
            }
            ImGui::EndCombo();
        }
        place(360, 72);
        ImGui::BeginDisabled(index < 0 || index >= e.hParser->GetPlanesCount() || e.hParser->GetPlane(index)->GetObjectsCount() == 0);
        bool drawObjects = e.cbmsDrawObjects->isSelected();
        if (WapMapImGui::BitmapCheckbox(*hge, font, skin, e.cbmsDrawObjects->getCaption().c_str(), drawObjects)) e.cbmsDrawObjects->setSelected(drawObjects);
        ImGui::EndDisabled();
        label(e.labmsDimensions->getCaption().c_str(), left + 5, top + 97);

        DrawBackgroundColor(left + 5, top + 120);
        if (e.slimsCompression->isLocallyVisible()) {
            label(e.labmsCompression->getCaption().c_str(), left + 260, top + 120);
            place(260, 145);
            float compression = e.slimsCompression->getValue();
            const float start = e.slimsCompression->getScaleStart(), end = e.slimsCompression->getScaleEnd();
            if (WapMapImGui::BitmapSlider(*hge, skin, "##compression", compression, start, end, 230, 1, 4)) {
                e.slimsCompression->setValue(std::round(compression));
                notify(e.slimsCompression);
            }
            place(260, 160);
            WapMapImGui::WrappedBitmapMarkupText(*hge, font, e.labmsCompDisc->getCaption().c_str(), 230);
        }
        ImGui::PopStyleVar();
        place(5, 255);
        bool directory = e.cbmsOpenFileDirectory->isSelected();
        if (WapMapImGui::BitmapCheckbox(*hge, font, skin, e.cbmsOpenFileDirectory->getCaption().c_str(), directory)) e.cbmsOpenFileDirectory->setSelected(directory);
        place(390, 245);
        const bool validSize = index >= 0 && index < e.hParser->GetPlanesCount() && MapShotValidation::Dimensions(
            e.hParser->GetPlane(index)->GetPlaneWidthPx(), e.hParser->GetPlane(index)->GetPlaneHeightPx(), scale).has_value();
        ImGui::BeginDisabled(!e.butmsSave->isLocallyEnabled() || !validSize);
        if (WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, GETL(Lang_Save), {100, 33})) saveRequested = true;
        ImGui::EndDisabled();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) visible = false;
    }
    ImGui::End();
    if (!visible) Close();
}
#endif
