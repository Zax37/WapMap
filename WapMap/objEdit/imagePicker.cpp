#include "imagePicker.h"
#include "../globals.h"
#include "../langID.h"
#include "../databanks/imageSets.h"
#include "../games/editor.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#include "../legacyText.h"
#include "../windows/assetBrowserUi.h"
#endif
#include <algorithm>
#include <cmath>

extern HGE *hge;

namespace ObjEdit {
    // The content of the scroll area; only the cells in view are drawn.
    class cImagePicker::Grid : public gcn::Widget {
    public:
        explicit Grid(cImagePicker &picker) : picker(picker) {}

        int GetHovered(const std::vector<Cell> &cells) const {
            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            int x, y, left, top;
            getAbsolutePosition(x, y);
            picker.scrollArea.getAbsolutePosition(left, top);
            if (my < top || my >= top + GRID_HEIGHT || mx < x || mx >= x + COLUMNS * CELL) return -1;
            const int index = (static_cast<int>(my) - y) / CELL * COLUMNS + (static_cast<int>(mx) - x) / CELL;
            return index < static_cast<int>(cells.size()) ? index : -1;
        }

        void draw(gcn::Graphics *) override {
            const auto cells = picker.GetCells(picker.tab);
            const int height = static_cast<int>((cells.size() + COLUMNS - 1) / COLUMNS) * CELL;
            if (getHeight() != height) setHeight(height);
            int left, top;
            getAbsolutePosition(left, top);
            if (cells.empty()) {
                GV->fntMyriad16->SetColor(0xFFe1e1e1);
                GV->fntMyriad16->Render(left + COLUMNS * CELL / 2, top + GRID_HEIGHT / 2, HGETEXT_CENTER | HGETEXT_MIDDLE,
                                        GETL2S("EditObj_Candy", "NoImages"));
            }
            const int hovered = hasMouse ? GetHovered(cells) : -1;
            const int scrolled = picker.scrollArea.getVerticalScrollAmount();
            const int end = std::min(static_cast<int>(cells.size()), ((scrolled + GRID_HEIGHT) / CELL + 1) * COLUMNS);
            for (int i = scrolled / CELL * COLUMNS; i < end; ++i) {
                const float x = left + i % COLUMNS * CELL, y = top + i / COLUMNS * CELL;
                const DWORD color = cells[i].GetValue() == picker.picked ? GV->colActive : i == hovered ? GV->colFontWhite : GV->colLineDark;
                hge->Gfx_RenderLine(x + 1, y + 1, x + CELL - 2, y + 1, color);
                hge->Gfx_RenderLine(x + 1, y + 1, x + 1, y + CELL - 2, color);
                hge->Gfx_RenderLine(x + CELL - 1, y + 1, x + CELL - 1, y + CELL - 2, color);
                hge->Gfx_RenderLine(x + 1, y + CELL - 1, x + CELL - 2, y + CELL - 1, color);
                GV->sprCheckboard->SetColor(0xFFFFFFFF);
                GV->sprCheckboard->RenderStretch(x + 1, y + 1, x + CELL - 2, y + CELL - 2);
                auto *image = picker.GetImage(cells[i]);
                auto *sprite = image && image->GetSprite() ? image->GetSprite() : GV->sprSmiley;
                sprite->SetColor(0xFFFFFFFF);
                if (image && image->GetSprite()) image->RenderFitted(x + CELL / 2, y + CELL / 2, CELL - 4, !cells[i].image);
                else sprite->RenderEx(x + CELL / 2, y + CELL / 2, 0);
            }
            const std::string name = hovered < 0 ? "" : cells[hovered].GetName();
            if (name != hoveredName) {
                hoveredName = name;
                UpdateTooltip(false);
                SetTooltip(name.c_str());
            }
            UpdateTooltip(hovered >= 0);
        }

        bool hasMouse = true;

    private:
        cImagePicker &picker;
        std::string hoveredName;
    };

    std::string cImagePicker::Cell::GetValue() const {
        return image ? std::string(set->GetID()) + ":" + std::to_string(image->GetID()) : set->GetID();
    }

    std::string cImagePicker::Cell::GetName() const {
        return image ? std::string(set->GetID()) + " (" + std::to_string(image->GetID()) + ")" : set->GetID();
    }

    cImagePicker::cImagePicker(cBankImageSet *bank) : bank(bank), grid(std::make_unique<Grid>(*this)) {
        setOpaque(false);
        gcn::Widget::setDimension(gcn::Rectangle(0, 0, WIDTH, HEIGHT));
        tabs.setDimension(gcn::Rectangle(0, 0, WIDTH, TABS_HEIGHT));
        tabs.setSelectionChangeCallback([this] {
            if (tabs.getSelectedTabIndex() >= 0) SelectTab(tabs.getSelectedTabIndex());
        });
        add(&tabs, 0, 0);
        grid->setDimension(gcn::Rectangle(0, 0, COLUMNS * CELL, GRID_HEIGHT));
        grid->addMouseListener(this);
        scrollArea.setContent(grid.get());
        scrollArea.setScrollPolicy(SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_AUTO);
        scrollArea.setDimension(gcn::Rectangle(0, 0, WIDTH, GRID_HEIGHT));
        scrollArea.setOpaque(false);
        add(&scrollArea, 0, TABS_HEIGHT);
    }

    cImagePicker::~cImagePicker() {
        tabs.setSelectionChangeCallback({});
        clear();
    }

    void cImagePicker::SelectTab(size_t index) {
        if (index >= scroll.size()) return;
        if (tab < scroll.size()) scroll[tab] = scrollArea.getVerticalScrollAmount();
        tab = index;
        const int rows = static_cast<int>((GetCells(tab).size() + COLUMNS - 1) / COLUMNS);
        grid->setHeight(std::max(1, rows * CELL));
        scrollArea.setVerticalScrollAmount(scroll[tab]);
    }

    void cImagePicker::SetField(const Games::Field &field, bool revealPicked) {
        if (groups.empty()) {
            groups = field.groups;
            if (groups.empty()) groups.emplace_back();
            scroll.assign(groups.size(), 0);
            for (const auto &group : groups) tabs.addTab(Games::GetText(group.label));
        }
        separate = field.separate;
        const auto *value = std::get_if<std::string>(&field.value);
        picked = value ? *value : "";
        if (revealPicked) Reveal();
    }

    void cImagePicker::Reveal() {
        if (picked.empty()) return;
        const size_t group = GetGroup(picked.substr(0, picked.find(':')));
        const auto cells = GetCells(group);
        const auto cell = std::ranges::find_if(cells, [&](const Cell &c) { return c.GetValue() == picked; });
        if (cell == cells.end()) return;
        tabs.setSelectedTab(static_cast<unsigned int>(group));
        SelectTab(group);
        scroll[group] = std::max(0, static_cast<int>((cell - cells.begin()) / COLUMNS - 2) * CELL);
        scrollArea.setVerticalScrollAmount(scroll[group]);
        reveal = true;
    }

    size_t cImagePicker::GetGroup(const std::string &imageSet) const {
        for (size_t i = 0; i < groups.size(); ++i) {
            const auto &group = groups[i];
            if (group.imageSets.contains(imageSet) || (!group.prefix.empty() && imageSet.starts_with(group.prefix)) ||
                (group.imageSets.empty() && group.prefix.empty())) return i;
        }
        return groups.size();
    }

    std::vector<cImagePicker::Cell> cImagePicker::GetCells(size_t group) const {
        std::vector<Cell> result;
        for (int i = 0; i < bank->getNumberOfElements(); ++i) {
            auto *set = bank->GetAssetByIterator(i);
            if (set->GetSpritesCount() <= 0 || GetGroup(set->GetID()) != group) continue;
            if (!separate.contains(set->GetID())) result.push_back({set, nullptr});
            else for (int j = 0; j < set->GetSpritesCount(); ++j) result.push_back({set, set->GetIMGByIterator(j)});
        }
        return result;
    }

    cSprBankAssetIMG *cImagePicker::GetImage(const Cell &cell) const {
        if (cell.image) return cell.image;
        const int count = cell.set->GetSpritesCount();
        return cell.set->GetIMGByIterator(static_cast<int>(std::fmod(std::max(0.0, hge->Timer_GetTime() * 5.0), count)));
    }

    void cImagePicker::draw(gcn::Graphics *graphics) {
        grid->hasMouse = isEnabled();
        SHR::Container::draw(graphics);
    }

    void cImagePicker::mousePressed(gcn::MouseEvent &mouseEvent) {
        if (mouseEvent.getSource() != grid.get() || mouseEvent.getButton() != gcn::MouseEvent::LEFT || !isEnabled()) return;
        const auto cells = GetCells(tab);
        const int hovered = grid->GetHovered(cells);
        if (hovered < 0) return;
        picked = cells[hovered].GetValue();
        distributeActionEvent();
    }
#ifdef WAPMAP_ENABLE_IMGUI
    bool cImagePicker::DrawImGui(float x, float y) {
        const size_t before = tab;
        ImGui::SetCursorPos({x, y});
        if (ImGui::BeginTabBar("groups")) {
            for (size_t i = 0; i < groups.size(); ++i) {
                const auto caption = std::string(Games::GetText(groups[i].label)) + "###" + std::to_string(i);
                if (ImGui::BeginTabItem(caption.c_str(), nullptr, reveal && before == i ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None)) {
                    if (!reveal) tab = i;
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
        ImGui::SetCursorPos({x, y + TABS_HEIGHT});
        if (reveal) ImGui::SetNextWindowScroll({0, static_cast<float>(scroll[tab])});
        reveal = false;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        bool clicked = false;
        const auto cells = GetCells(tab);
        if (ImGui::BeginChild(("images" + std::to_string(tab)).c_str(), {static_cast<float>(WIDTH), static_cast<float>(GRID_HEIGHT)},
                              ImGuiChildFlags_NavFlattened)) {
            const auto start = ImGui::GetCursorPos();
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>((cells.size() + COLUMNS - 1) / COLUMNS), CELL);
            while (clipper.Step()) for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                for (size_t i = row * COLUMNS; i < std::min<size_t>(cells.size(), (row + 1) * COLUMNS); ++i) {
                    const auto &cell = cells[i];
                    const std::string value = cell.GetValue();
                    ImGui::PushID(value.c_str());
                    ImGui::SetCursorPos({start.x + static_cast<float>(i % COLUMNS * CELL), start.y + static_cast<float>(row * CELL)});
                    const auto p = ImGui::GetCursorScreenPos();
                    if (ImGui::InvisibleButton("##image", {CELL, CELL}, ImGuiButtonFlags_EnableNav)) {
                        picked = value;
                        clicked = true;
                    }
                    const bool hovered = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
                    auto *image = GetImage(cell);
                    const bool known = image && image->GetSprite();
                    const auto place = known ? image->Fit(CELL - 4, !cell.image) : cImagePlace();
                    AssetBrowserUi::Preview(*hge, known ? image->GetSprite() : GV->sprSmiley, {p.x + 2, p.y + 2}, CELL - 4, false, true,
                                            value == picked, hovered, {1, 1}, known ? &place : nullptr);
                    if (hovered) ImGui::SetTooltip("%s", std::string(cell.GetName()).c_str());
                    ImGui::PopID();
                }
                ImGui::SetCursorPos({start.x, start.y + static_cast<float>((row + 1) * CELL)});
            }
            if (cells.empty()) {
                const auto p = ImGui::GetWindowPos();
                const char *text = GETL2S("EditObj_Candy", "NoImages");
                WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16,
                                        {std::floor(p.x + (WIDTH - GV->fntMyriad16->GetStringWidth(text)) / 2), p.y + 140}, text);
            }
            ImGui::Dummy({0, 0});
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        return clicked;
    }
#endif
}
