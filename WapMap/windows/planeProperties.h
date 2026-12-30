#pragma once
#ifdef WAPMAP_ENABLE_IMGUI
#include "draftWindow.h"
#include <array>
#include <vector>
#include <string>

struct cPlanePropertiesDraft {
    struct TileSets : gcn::ListModel {
        std::vector<std::string> names;
        int getNumberOfElements() override { return static_cast<int>(names.size()); }
        std::string getElementAt(int index) override { return names.at(index); }
    } tileSets;
    WWD::Plane* plane{};
    int selected{}, tileSet{}, anchor{5}, planeCount{};
    std::array<std::array<char, 257>, 10> fields{};
    std::array<bool, 5> flags{};
    // as loaded from the map
    std::array<std::string, 10> savedFields;
    std::array<bool, 5> savedFlags{};
    std::string savedTileSet;
    std::string GetTileSet() const { return tileSet >= 0 && tileSet < tileSets.names.size() ? tileSets.names[tileSet] : ""; }
    bool IsChanged() const;
};

class winPlaneProperties : public cDraftWindow<cPlanePropertiesDraft> {
    int pending{};
    bool busy{};
    void load(int index);
    void ListTileSets();
    void Attach() override;
public:
    winPlaneProperties();
    void Open() override;
    void Close() override;
    void DrawImGui() override;
    void Think() override;
};
#endif
