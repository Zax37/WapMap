#pragma once
#ifdef WAPMAP_ENABLE_IMGUI
#include "draftWindow.h"
#include "../../shared/cWWD.h"
#include <array>
#include <memory>

struct cTilePropertiesDraft {
    std::unique_ptr<WWD::TileAttrib> draft, saved;
    int tileID{-1}, inside{}, outside{};
    std::array<std::array<char, 32>, 7> fields{};
    std::array<std::string, 7> savedFields;
    bool IsChanged() const;
    void Remember();
};

class winTileProperties : public cDraftWindow<cTilePropertiesDraft> {
    bool dragging{}, apply{};
    int dragX{}, dragY{};
    void Attach() override;
    void load(int id);
    void resize(int width, int height, int type);
public:
    winTileProperties();
    ~winTileProperties() override;
    void Open() override;
    void Close() override;
    void DrawImGui() override;
    void Think() override;
};
#endif
