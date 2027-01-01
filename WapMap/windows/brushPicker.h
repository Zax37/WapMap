#ifndef H_WIN_BRUSHPICKER
#define H_WIN_BRUSHPICKER

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wSlider.h"

#include "../../shared/gcnWidgets/wDropDown.h"

#include "window.h"
#include "../cBrush.h"

#ifdef WAPMAP_ENABLE_IMGUI
#include "guichanControls.h"
#endif

class cTileImageSet;

enum enBrushShape {
    BrushShapePoint = 0,
    BrushShapeLine,
    BrushShapeRectangle
};

// What the mouse does on the map: paints with the chosen brush, takes what's already there, or removes it.
enum enBrushTool {
    BrushToolPaint = 0,
    BrushToolSelect,
    BrushToolErase
};

// Brushes of the tileset on the active plane and settings of the chosen one. It's open as long as the brush tool is used,
// and follows the active map. Brushes, selecting and the eraser are put in slots, like tiles in the tile picker, and the tileset
// remembers them.
class winBrushPicker : public cWindow {
private:
    SHR::But *butReload;
    SHR::Lab *labReload;
    SHR::Slider *sliList;
    SHR::Container *conSettings, *conSliders;
    // settings that all brushes have
    SHR::But *butShapes[3]; // in the order of enBrushShape
    SHR::But *butTools[2]; // selecting and the eraser
    SHR::Lab *labPaintOn, *labSwitching, *labMoving, *labAgain, *labDeleting;
    SHR::DropDown *ddPaintOn;
    enBrushShape shape = BrushShapePoint;
    std::map<std::string, int> sliderValues; // by name, so all brushes have the same size
    WIDG::Viewport *vp;
    int shownBrush = 0; // the one whose settings are in conSettings
    int settingsHeight = 0;
    bool reload = false;

    // One tile of a picture in the list and where it goes.
    struct PicturePart {
        hgeSprite *sprite;
        float x1, y1, x2, y2;
    };

    static std::vector<PicturePart> GetPictureParts(cBrush *brush, cTileImageSet *set, float x, float y, float size);

#ifdef WAPMAP_ENABLE_IMGUI
    bool open = false, positionOnOpen = false, stopRequested = false;
    int scrolledTo = 0;
    WapMapImGui::Drafts drafts;
#endif

    static cTileImageSet *GetSet();

    // What to draw in a slot: one of EWW_TILE_*, an icon of a tool, and a brush.
    struct SlotPicture {
        int tile;
        hgeSprite *icon = nullptr;
        cBrush *brush = nullptr;
    };

    static SlotPicture GetSlotPicture(cTileImageSet *set, int slot);

    void Layout();

    void SetShape(enBrushShape newShape);

    // The chosen brush, or the eraser. NULL when the mouse selects.
    cBrush *GetBrush(cTileImageSet *set);

    // Without an eraser there's only painting.
    static bool HasTool(cTileImageSet *set, enBrushTool which);

    // The slider of the chosen brush, usually its size, is at the top. A rectangle doesn't use it.
    cBrushSetting *GetSlider(cBrush *brush);

    // Gives the slider the value that it had in other brushes.
    void RestoreSliders(cBrush *brush);

    // Remembers a new value and shows it in the label.
    void UpdateSlider(cBrushSetting *slider);

    // Labels and controls of the chosen brush and those common to all of them, from top to bottom.
    std::vector<std::pair<SHR::Lab *, gcn::Widget *>> GetRows(cBrush *brush);

public:
    winBrushPicker();

    enBrushShape GetShape() { return shape; }

    // The one in the current slot.
    enBrushTool GetTool();

    // Puts it in the current slot. Painting takes back the last brush of this slot.
    void SetTool(enBrushTool newTool);

    // Whether the brushes of the active plane have it.
    bool HasTool(enBrushTool which) { return HasTool(GetSet(), which); }

    // Chooses it, or goes back to painting when it's already chosen.
    void ToggleTool(enBrushTool which);

    // Chooses it, or goes back to free drawing when it's already chosen.
    void ToggleShape(enBrushShape which);

    // Puts a brush, or a tool when it's negative, in the current slot.
    void Pick(cTileImageSet *set, int choice);

    void PickSlot(cTileImageSet *set, int slot);

    enBrushPaintOn GetPaintOn() { return enBrushPaintOn(std::max(0, ddPaintOn->getSelected())); }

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
