#ifndef H_WIN_TILEBROWSER
#define H_WIN_TILEBROWSER

#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wSlider.h"
#include "../../shared/gcnWidgets/wScrollArea.h"

#include "window.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "assetBrowserUi.h"
#endif

class cTile;
class cTileImageSet;

class winTileBrowser : public cWindow {
private:
    SHR::Lab *labTileSets, *labTileSetName, *labTileSetChecksum, *labTileCount, *labTileSize,
            *labTileSetNameV, *labTileSetChecksumV, *labTileCountV, *labTileSizeV;
    SHR::ScrollArea *saTiles, *saTileSets;
    SHR::Container *conTiles, *conTileSets;
    WIDG::Viewport *vpTileBrowser;
    SHR::But *butImportTileSet, *butDeleteTileSet, *butRenameTileSet, *butBrowseFolder, *butDeleteTile, *butChangeTileID, *butImageDetails,
            *butAddTiles;
    SHR::Lab *labTileID, *labTileModDate, *labTileChecksum, *labTileOrigin,
            *labTileIDV, *labTileModDateV, *labTileChecksumV, *labTileOriginV;
    int iSelectedTileSet, iSelectedTile, iHighlightedTS, iHighlightedT;
#ifdef WAPMAP_ENABLE_IMGUI
    AssetBrowserUi::State native;
    std::string selectedSet; // to find the same tile in another map
    int selectedTileID = -1;
    void ThinkNative();
    void DrawImGui() override;
#endif

    bool bSingleGroup;
    std::vector<cTile *> *hSingleGroup;
    std::vector<cTile *> vtGroups[3];
    int m_iGroupTilesW, m_iGroupTilesH;

    SHR::Lab *MakeLabel(const wchar_t* lstr, int x, int y);

    SHR::But *MakeButton(const wchar_t* lstr, Gfx16Icons icon, int x, int y, int w = 150, int h = 20);

    void RenameTileSet(cTileImageSet* ts);

    void ChangeTileID(cTileImageSet* ts);

    int MouseHandleGroup(std::vector<cTile *> tiles, int x, int y, int tilesPerRow);

    void RenderTileGroup(std::vector<cTile *> tiles, int x, int y);

public:
    winTileBrowser();

    void Draw(int piCode) override;

    void Think() override;

    void OnDocumentChange() override;

    void Open() override;
    void Close() override;
#ifdef WAPMAP_ENABLE_IMGUI
    bool isOpened() override { return native.open; }
#endif

    void action(const ActionEvent &actionEvent) override;

    void Synchronize();
};

#endif // H_WIN_TILEBROWSER
