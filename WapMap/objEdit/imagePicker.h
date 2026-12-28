#ifndef H_C_OE_IMAGE_PICKER
#define H_C_OE_IMAGE_PICKER

#include "../games/game.h"
#include "../../shared/gcnWidgets/wContainer.h"
#include "../../shared/gcnWidgets/wScrollArea.h"
#include "../../shared/gcnWidgets/wTabbedArea.h"
#include <memory>
#include <set>
#include <string>
#include <vector>

class cBankImageSet;
class cSprBankAsset;
class cSprBankAssetIMG;

namespace ObjEdit {
    // A browser of all loaded images, divided into tabs, for fields of the Image kind.
    class cImagePicker : public SHR::Container, public gcn::MouseListener {
    public:
        static constexpr int CELL = 64, COLUMNS = 5, GRID_HEIGHT = 320, TABS_HEIGHT = 25;
        static constexpr int WIDTH = CELL * COLUMNS + 15, HEIGHT = TABS_HEIGHT + GRID_HEIGHT;

        explicit cImagePicker(cBankImageSet *bank);

        ~cImagePicker() override;

        // Shows the tab with the picked image only when "reveal" is set.
        void SetField(const Games::Field &field, bool reveal);

        const std::string &GetPicked() const { return picked; }

        void draw(gcn::Graphics *graphics) override;

        void mousePressed(gcn::MouseEvent &mouseEvent) override;
#ifdef WAPMAP_ENABLE_IMGUI
        // Within the current window. Returns true when an image was picked.
        bool DrawImGui(float x, float y);
#endif

    private:
        class Grid;

        struct Cell {
            cSprBankAsset *set;
            cSprBankAssetIMG *image; // a single one, or null for the whole set

            std::string GetValue() const;
            std::string GetName() const;
        };

        size_t GetGroup(const std::string &imageSet) const;

        std::vector<Cell> GetCells(size_t group) const;

        cSprBankAssetIMG *GetImage(const Cell &cell) const; // to show right now, may be null

        void Reveal();

        void SelectTab(size_t index);

        cBankImageSet *bank;
        std::vector<Games::Field::Group> groups;
        std::set<std::string> separate;
        std::string picked;
        std::vector<int> scroll; // of each tab, kept when switching between them
        size_t tab = 0;
        SHR::TabbedArea tabs;
        SHR::ScrollArea scrollArea;
        std::unique_ptr<Grid> grid;
        bool reveal = false;
    };
}

#endif
