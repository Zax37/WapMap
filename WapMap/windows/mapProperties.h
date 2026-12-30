#pragma once
#ifdef WAPMAP_ENABLE_IMGUI
#include "draftWindow.h"
#include <array>

struct cMapPropertiesDraft {
    bool compression{}, useZ{}, savedCompression{}, savedUseZ{};
    std::array<std::array<char, 1025>, 7> fields{};
    std::array<std::string, 7> savedFields;
    bool IsChanged() const;
};

class winMapProperties : public cDraftWindow<cMapPropertiesDraft> {
public:
    winMapProperties();
    void Open() override;
    void Close() override;
    void DrawImGui() override;
};
#endif
