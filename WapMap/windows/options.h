#ifndef H_WIN_OPTIONS
#define H_WIN_OPTIONS

#include "../../shared/gcnWidgets/wIconListbox.h"
#include "../../shared/gcnWidgets/wScrollArea.h"
#include "../shared/cWWD.h"
#include "window.h"
#include "../games/game.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include <array>
#endif

namespace SHR {
    class Lab;

    class But;

    class DropDown;

    class CBox;

    class TextField;
}

class cDynamicListModel;

class cListModelDisplay : public gcn::ListModel {
private:
    std::vector<std::string> m_vOpt;
public:
    cListModelDisplay(bool bCrazyHook = 0);

    ~cListModelDisplay();

    std::string getElementAt(int i);

    int getNumberOfElements();
};

class winOptions : public cWindow, SHR::IconListModel {
private:
    // The settings of one of the games. What's below the path is only there for games with launch options.
    struct GamePage {
        WWD::GAME game = WWD::Game_Unknown;
        const Games::Info *info = nullptr;
        SHR::TextField *path = nullptr;
        SHR::But *pickPath = nullptr;
        SHR::Lab *version = nullptr, *title = nullptr, *resolutionLabel = nullptr;
        SHR::DropDown *resolution = nullptr;
        std::vector<std::pair<std::string, SHR::CBox *>> checkboxes; // by the id of the option
    };

    std::vector<GamePage> gamePages; // the category of each is one further, after WapMap's own
    std::vector<gcn::Widget*> widgetsToDelete;
    std::vector<SHR::Container*> optionsForCategory;
    SHR::Lab *labChangesLang, *labLang, *labKeepBackups;
    SHR::TextField *tfKeepBackups;
    SHR::But *butSave;
    SHR::DropDown *ddoptLang;
    SHR::CBox *cbOptionsAlfaHigherPlanes, *cboptAutoUpdate, *cboptSmoothZooming, *cboptStartMaximized;
    WIDG::Viewport *vp;
    cDynamicListModel *lmLang;
    SHR::ScrollArea *scrollAreaCategories;
    SHR::ListBox *settingsCategoriesList;
#ifdef WAPMAP_ENABLE_IMGUI
    bool nativeOpen{}, positionOnOpen{}, busy{}, pendingProbe{};
    gcn::Widget* pendingAction{};
    std::vector<std::array<char, 4097>> paths;
    void UpdateNativePath(int index);
    void DrawImGui() override;
#endif
public:
    winOptions();

    ~winOptions() override;

    void Draw(int piCode) override;

    void Think() override;

    void Open(WWD::GAME game = WWD::Game_Unknown);

    void Close() override;
#ifdef WAPMAP_ENABLE_IMGUI
    bool isOpened() override { return nativeOpen; }
#endif

    void action(const ActionEvent &actionEvent) override;

    void SyncWithExe(WWD::GAME game);

    void UpdatedExePath(const GamePage &page, bool forceDetect = false);

    void PickAndSetGameLocation(WWD::GAME);

    std::string getElementAt(int i) override;

    hgeSprite* getIcon(int i) override;

    int getNumberOfElements() override { return static_cast<int>(gamePages.size()) + 1; }
};

#endif // H_WIN_TILEBROWSER
