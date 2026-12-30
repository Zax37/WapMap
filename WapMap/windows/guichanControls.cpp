#include "guichanControls.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../globals.h"
#include "../legacyText.h"
#include "coordinateNavigation.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wCheckbox.h"
#include "../../shared/gcnWidgets/wDropDown.h"
#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wSlider.h"
#include "../../shared/gcnWidgets/wTextField.h"
#include <cmath>
#include <cstdio>

extern HGE *hge;

bool WapMapImGui::GuichanControl(gcn::Widget *widget, Drafts &drafts) {
    const auto &font = *GV->fntMyriad16;
    const float width = static_cast<float>(widget->getWidth()), height = static_cast<float>(widget->getHeight());
    bool changed = false;
    ImGui::PushID(widget);
    if (auto *label = dynamic_cast<SHR::Lab *>(widget)) {
        BitmapText(ImGui::GetWindowDrawList(), *hge, font, ImGui::GetCursorScreenPos(), label->getCaption().c_str());
    } else if (auto *button = dynamic_cast<SHR::But *>(widget)) {
        changed = BitmapButton(*hge, font, *GV->hGfxInterface, button->getCaption().c_str(), {width, height}, button->isHighlighted());
        const auto p = ImGui::GetItemRectMin();
        if (const auto *icon = button->getIcon())
            Sprite(ImGui::GetWindowDrawList(), *hge, icon, {p.x + (width - icon->GetWidth()) / 2, p.y + (height - icon->GetHeight()) / 2});
    } else if (auto *box = dynamic_cast<SHR::CBox *>(widget)) {
        bool value = box->isSelected();
        changed = BitmapCheckbox(*hge, font, *GV->hGfxInterface, box->getCaption().c_str(), value);
        if (changed) box->setSelected(value);
    } else if (auto *slider = dynamic_cast<SHR::Slider *>(widget)) {
        float value = static_cast<float>(std::lround(slider->getValue()));
        changed = BitmapSlider(*hge, *GV->hGfxInterface, "##value", value, static_cast<float>(slider->getScaleStart()),
                               static_cast<float>(slider->getScaleEnd()), width, 0);
        if (changed) slider->setValue(std::lround(value));
    } else if (auto *field = dynamic_cast<SHR::TextField *>(widget)) {
        auto [entry, added] = drafts.try_emplace(widget);
        auto &draft = entry->second;
        if (added || draft.legacy != field->getText()) {
            draft.legacy = field->getText();
            std::snprintf(draft.text.data(), draft.text.size(), "%s", draft.legacy.c_str());
        }
        ImGui::SetNextItemWidth(width);
        const bool typed = ImGui::InputText("##text", draft.text.data(), draft.text.size(),
                                            field->IsNumericalOnly() ? ImGuiInputTextFlags_CharsDecimal : ImGuiInputTextFlags_None);
        const auto encoded = LegacyText::MapText(draft.text.data(), 128);
        const bool valid = encoded && (!field->IsNumericalOnly() || CoordinateNavigation::Parse(*encoded).has_value());
        if (!valid)
            ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(220, 75, 75, 255));
        changed = typed && valid;
        if (changed) {
            field->setText(*encoded);
            draft.legacy = *encoded;
        }
    } else if (auto *dropdown = dynamic_cast<SHR::DropDown *>(widget)) {
        auto *model = dropdown->getListModel();
        const int selected = dropdown->getSelected();
        const auto text = model && selected >= 0 && selected < model->getNumberOfElements() ? std::string(model->getElementAt(selected)) : std::string{};
        ImGui::SetNextItemWidth(width);
        if (BeginCombo(*hge, GV->hGfxInterface->sprDropDownBarArrow, "##choice", text.c_str())) {
            for (int i = 0; model && i < model->getNumberOfElements(); ++i) {
                ImGui::PushID(i);
                const std::string label = model->getElementAt(i);
                if (ImGui::Selectable(label.c_str(), i == selected)) {
                    dropdown->setSelected(i);
                    changed = true;
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
    }
    ImGui::PopID();
    return changed;
}
#endif
