#ifndef H_WIN_BRUSHPICKER
#define H_WIN_BRUSHPICKER

#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wSlider.h"

#include "window.h"

#ifdef WAPMAP_ENABLE_IMGUI
#include "guichanControls.h"
#endif

class cTileImageSet;

// Brushes of the tileset on the active plane and settings of the chosen one. It's open as long as the brush tool is used,
// and follows the active map. The tileset remembers which brush is chosen.
class winBrushPicker : public cWindow {
private:
    SHR::But *butReload;
    SHR::Lab *labReload;
    SHR::Slider *sliList;
    SHR::Container *conSettings;
    WIDG::Viewport *vp;
    int shownBrush = 0; // the one whose settings are in conSettings
    bool reload = false;

#ifdef WAPMAP_ENABLE_IMGUI
    bool open = false, positionOnOpen = false, stopRequested = false;
    int scrolledTo = 0;
    WapMapImGui::Drafts drafts;
#endif

    static cTileImageSet *GetSet();

    void Pick(cTileImageSet *set, int brush);

    void Layout();

public:
    winBrushPicker();

    void Open() override;

    void Think() override;

    void Draw(int piCode) override;

    void action(const gcn::ActionEvent &actionEvent) override;

#ifdef WAPMAP_ENABLE_IMGUI
    void Close() override;

    void DrawImGui() override;

    bool isOpened() override { return open; }
#endif
};

#endif // H_WIN_BRUSHPICKER
