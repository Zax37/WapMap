#ifndef H_WIN_TILEPICKER
#define H_WIN_TILEPICKER

#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wSlider.h"
#include "../../shared/gcnWidgets/wCheckbox.h"

#include "window.h"

#ifdef WAPMAP_ENABLE_IMGUI
#include "guichanControls.h"
#endif

class winTilePicker : public cWindow {
private:
    SHR::But *MakeButton(int x, int y, Gfx32Icons icon);
    SHR::But *butSpray, *butPoint, *butLine, *butRect, *butEllipse, *butFlood, *butPipette;
    SHR::Lab *labPointSize, *labSpraySize, *labSprayDensity, *labLineThickness;
    SHR::CBox *cbRectFilled, *cbEllipseFilled;
    SHR::Slider *sliPointSize, *sliSpraySize, *sliSprayDensity, *sliLineThickness;
    SHR::CBox *cbShowTileID, *cbShowProperties;
    SHR::Slider *sliPicker;
    int iTilePickerOffUp, iTilePickerOffDown;
    int iTileDim = 64;
    int iInventorySeparator = 56;
    WIDG::Viewport *vp;

#ifdef WAPMAP_ENABLE_IMGUI
    bool open{}, positionOnOpen{}, stopRequested{};
    int previousHeight{};
    WWD::Parser *document{};
    gcn::Widget *pendingAction{};
    WapMapImGui::Drafts drafts;
    bool Eligible() const;
#endif

public:
    winTilePicker();

    void Draw(int piCode) override;

    // A tile of the active plane, or erasing and filling, with a border around it.
    void RenderSingleTile(int i, int x, int y, int d, DWORD borderColor, bool drawInfo, bool byTileID = 0);

    void OnDocumentChange() override;

    void Open() override;

    void Think() override;

#ifdef WAPMAP_ENABLE_IMGUI
    void Close() override;

    void DrawTileImGui(int tile, ImVec2 p, float size, bool selected, bool hovered, bool info, bool byTileID = false);

    void DrawImGui() override;

    bool isOpened() override { return open; }
#endif

    void action(const ActionEvent &actionEvent) override;
    
    void Rebuild(bool forceSliderRefresh = false);

    void RefreshSlider(bool forceSliderRefresh = false);

    double GetPointSize() { return sliPointSize->getValue(); }

    double GetSpraySize() { return sliSpraySize->getValue(); }

    double GetSprayDensity() { return sliSprayDensity->getValue(); }

    double GetLineThickness() { return sliLineThickness->getValue(); }

    bool GetRectFill() { return cbRectFilled->isSelected(); }

    bool GetEllipseFill() { return cbEllipseFilled->isSelected(); }
};

#endif // H_WIN_TILEPICKER
