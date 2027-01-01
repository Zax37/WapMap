#ifndef H_STATE_EDIT_WW
#define H_STATE_EDIT_WW

#define DISTANCE(x1, y1, x2, y2) sqrt(pow((x2)-(x1), 2)+pow((y2)-(y1), 2))

#include "../../shared/cStateMgr.h"
#include "../../shared/cWWD.h"
#include "../../shared/gcnWidgets/wContainer.h"
#include "../../shared/gcnWidgets/wSlider.h"
#include "../../shared/gcnWidgets/wWin.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wScrollArea.h"
#include "../../shared/gcnWidgets/wCheckbox.h"
#include "../../shared/gcnWidgets/wDropDown.h"
#include "../../shared/gcnWidgets/wLink.h"
#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wTextBox.h"
#include "../../shared/gcnWidgets/wTextField.h"
#include "../../shared/gcnWidgets/wTabbedArea.h"
#include "../../shared/gcnWidgets/wRadioBut.h"
#include "../../shared/gcnWidgets/wContext.h"
#include "../../shared/gcnWidgets/wTree.h"
#include "../cMDI.h"
#include "../roomScene.h"
#include "../cSoundPlayer.h"
#include "../cColorPicker.h"
#include "../wViewport.h"
#include "../cTileGhost.h"
#include "../cBrush.h"
#include "../vpFocusWidg.h"
#include "guichan.hpp"
#include "../cAutoUpdater.h"
#include "../objQuadTree.h"
#include "../globals.h"
#include "../../shared/cPieChart.h"
#include "objedit.h"
#include "../cMRUList.h"
#include "../cInventoryController.h"
#include "../cModeMenuBar.h"
#include "hgesprite.h"
#include "../cControllerIPC.h"
#include "../states/mapshot.h"
#include "../cRulers.h"
#include "../cAppMenu.h"
#include "../windows/newMap.h"
#include "../windows/paletteBrowser.h"
#include "../windows/goToCoords.h"
#include "../windows/mapProperties.h"
#include "../windows/planeProperties.h"
#include "../windows/tileProperties.h"
#include "../windows/measureOptions.h"
#include "../windows/objectToolOptions.h"
#include "../windows/objectSearchWindow.h"
#include "../windows/logicBrowser.h"
#include "../windows/mapShotOptions.h"
#include "../windows/tilePicker.h"
#include "../windows/mediaBrowser.h"
#include "../windows/goToLocation.h"
#include "../windows/history.h"
#include "../windows/rooms.h"
#include "../windows/hotkeys.h"
#include "../../shared/platformTypes.h"
#include "../platform/platform.h"
#include <chrono>
#include <functional>

#ifndef byte
typedef unsigned char byte;
#endif

#define WORKSPACE_MARGINS_SIZE 1000

#define SIM_ROPE_DEFAULT_SPEED 3.000f //in seconds
#define SIM_TOGGLEPEG_DEFAULT_ON 1.500f //in secs
#define SIM_TOGGLEPEG_DEFAULT_OFF 1.500f //in secs
#define SIM_TOGGLEPEG_ADDITIONAL_DELAY 0.750f //in secs
#define SIM_EYECANDY_DELAY 0.100f //in seconds
#define DEFAULT_ELEVATOR_SPEED 125 //in pixels per second

#define COL_ORANGE_ARROW 0xFFffae00

#define TILE_PICK_COLOR         0x7700FF00
#define LOOPED_COPY_COLOR       0x90FFFFFF // of a looping room seen again beyond its edges
#define TILE_HIGHLIGHT_COLOR    0x77FFFF00

#define TILE_PICK_COLOR_SOLID       0xFF00FF00
#define TILE_HIGHLIGHT_COLOR_SOLID  0xFFFFFF00

#define TILE_ERASER_PREVIEW_COLOR_DARK 0xFF900000
#define TILE_ERASER_PREVIEW_COLOR_BRIGHT 0xFFFF3030

#define EWW_MODE_NONE       -1
#define EWW_MODE_TILE        0
#define EWW_MODE_OBJECT      1

#define EWW_TOOL_NONE            0  //no tool
#define EWW_TOOL_PENCIL          1  //tile mode pencil
#define EWW_TOOL_BRUSH           2  //tile mode lua brushes
#define EWW_TOOL_FILL            3  //tile mode flood feature
#define EWW_TOOL_WRITEID         4 //tile mode write id
#define EWW_TOOL_ZOOM            5 //zoom
#define EWW_TOOL_PIPETTE         6 //pipette

#define EWW_TOOL_DUPLICATE       9  //object duplication
#define EWW_TOOL_MOVEOBJECT      10  //moving objects, self-explaining
#define EWW_TOOL_BRUSHOBJECT     11  //object brush, self-explaining
#define EWW_TOOL_MEASURE         12  //measure tool, self-explaining
#define EWW_TOOL_OBJSELAREA      13  //Tool to select X and Y min and max object area. Simple hack to avoid switching states.
#define EWW_TOOL_EDITOBJ         14  //entry point for all object's easyedit applets
#define EWW_TOOL_ALIGNOBJ        15 //used to implement selection of which object user wants to align objects to
#define EWW_TOOL_SPACEOBJ        16 //object interval selection
#define EWW_TOOL_LINKOBJ         17 //linking the picked object with those clicked on the map

#define TOOL_OBJSA_NONE     0
#define TOOL_OBJSA_PICKMINX 1
#define TOOL_OBJSA_PICKMINY 2
#define TOOL_OBJSA_PICKMAXX 3
#define TOOL_OBJSA_PICKMAXY 4
#define TOOL_OBJSA_PICKALL  5

#define EWW_TILE_NONE       -1
#define EWW_TILE_FILL       -2
#define EWW_TILE_ERASE      -3
#define EWW_TILE_HIGHLIGHT  -4
#define EWW_TILE_UNKNOWN    -5

#define EWW_DRAW_POINT      0
#define EWW_DRAW_LINE       1
#define EWW_DRAW_RECT       2
#define EWW_DRAW_ELLIPSE    3
#define EWW_DRAW_SPRAY      4

#define VP_VIEWPORT         0
//unused                    1
//unused                    2
#define VP_WORLD            3
#define VP_LOAD             4
#define VP_DB               5
#define VP_WAR              6
#define VP_TILEPROP         7
#define VP_NAVI             8
#define VP_OBJSEARCH        11
#define VP_AUTOUPDATE       12
#define VP_FILLCOLOR        13
//unused                    14
#define VP_NEWMAP           15
#define VP_FIRSTRUN         16
#define VP_PLANEPROPERTIES  17
#define VP_WELCOMESCREEN    18
#define VP_CRASHRETRIEVE    19
#define VP_LOGICBROWSER     20
#define VP_TILEBROWSER      21

#define LMODEL_PLANES           0
#define LMODEL_SCALE            1
#define LMODEL_ASSETS           2
#define LMODEL_ASSETFRAMES      3
#define LMODEL_IMAGESETS        4
#define LMODEL_TILETYPE         5
#define LMODEL_TILEATRIB        6
#define LMODEL_LANGUAGES        7
#define LMODEL_SOUNDS           8
#define LMODEL_ANIMATIONS       9
#define LMODEL_ANIMFRAMES       10
#define LMODEL_ANIMSPEED        11
#define LMODEL_SOUNDS_CLEAR     12
#define LMODEL_SEARCHTERM       13
#define LMODEL_PLANESPROP       14
#define LMODEL_LAYERS           15

enum OBJMENU {
	PROPERTIES = 0,
	DUPLIC,
	MOVE,
	COPYTOCB,
	DELETE,
	CUT,
	COPY,
	PASTE,
	USEASBRUSH,
	SETSPAWNP,
	NEWOBJ,
	EDIT,
	EDITLOGIC,
    ADDFAVLOC,

	ZCOORD,
	ZC_INC,
	ZC_INC2,
	ZC_INC3,
	ZC_DEC,
	ZC_DEC2,
	ZC_DEC3,
	ZC_BACK,
	ZC_ACTION,
	ZC_FRONT,

	ALIGN,
	ALIGN_HOR,
	ALIGN_VERT,

    FLIP,
    FLIP_X,
    FLIP_Y,

	SPACE,
	SPACE_HOR,
	SPACE_VERT,

    SPECIFICPROP,
    LINK,
	TESTFROMHERE,

	FLAGS,
	FLAGS_DRAW,
	FLAGS_DRAW_NODRAW,
	FLAGS_DRAW_FLIPX,
	FLAGS_DRAW_FLIPY,
	FLAGS_DRAW_FLASH,

	FLAGS_DYNAMIC,
	FLAGS_DYNAMIC_NOHIT,
	FLAGS_DYNAMIC_ALWAYSACTIVE,
	FLAGS_DYNAMIC_SAFE,
	FLAGS_DYNAMIC_AUTOHITDAMAGE,

	FLAGS_ADDITIONAL,
	FLAGS_ADDITIONAL_DIFFICULT,
	FLAGS_ADDITIONAL_EYECANDY,
	FLAGS_ADDITIONAL_HIGHDETAIL,
	FLAGS_ADDITIONAL_MULTIPLAYER,
	FLAGS_ADDITIONAL_EXTRAMEMORY,
	FLAGS_ADDITIONAL_FASTCPU,

	ADV_WARP_GOTO,
	ADV_CONTAINER_RAND,

	PASSAGE_GOTO,
	ADDTOTOOLBAR,
	ROOM_GOTO = 1000, // and numbers of rooms
};

#define OBJMENU_PROPERTIES   OBJMENU::PROPERTIES
#define OBJMENU_DUPLICATE    OBJMENU::DUPLIC
#define OBJMENU_MOVE         OBJMENU::MOVE
#define OBJMENU_COPYTOCB     OBJMENU::COPYTOCB
#define OBJMENU_DELETE       OBJMENU::DELETE
#define OBJMENU_CUT          OBJMENU::CUT
#define OBJMENU_COPY         OBJMENU::COPY
#define OBJMENU_PASTE        OBJMENU::PASTE
#define OBJMENU_USEASBRUSH   OBJMENU::USEASBRUSH
#define OBJMENU_SETSPAWNP    OBJMENU::SETSPAWNP
#define OBJMENU_NEWOBJ       OBJMENU::NEWOBJ
#define OBJMENU_EDIT         OBJMENU::EDIT
#define OBJMENU_EDITLOGIC    OBJMENU::EDITLOGIC
#define OBJMENU_ADDFAVLOC    OBJMENU::ADDFAVLOC
#define OBJMENU_ADDTOTOOLBAR OBJMENU::ADDTOTOOLBAR

#define OBJMENU_ZCOORD       OBJMENU::ZCOORD
#define OBJMENU_ZC_INC       OBJMENU::ZC_INC
#define OBJMENU_ZC_INC2      OBJMENU::ZC_INC2
#define OBJMENU_ZC_INC3      OBJMENU::ZC_INC3
#define OBJMENU_ZC_DEC       OBJMENU::ZC_DEC
#define OBJMENU_ZC_DEC2      OBJMENU::ZC_DEC2
#define OBJMENU_ZC_DEC3      OBJMENU::ZC_DEC3
#define OBJMENU_ZC_BACK      OBJMENU::ZC_BACK
#define OBJMENU_ZC_ACTION    OBJMENU::ZC_ACTION
#define OBJMENU_ZC_FRONT     OBJMENU::ZC_FRONT

#define OBJMENU_ALIGN        OBJMENU::ALIGN
#define OBJMENU_ALIGN_HOR    OBJMENU::ALIGN_HOR
#define OBJMENU_ALIGN_VERT   OBJMENU::ALIGN_VERT

#define OBJMENU_FLIP         OBJMENU::FLIP
#define OBJMENU_FLIP_X       OBJMENU::FLIP_X
#define OBJMENU_FLIP_Y       OBJMENU::FLIP_Y

#define OBJMENU_SPACE        OBJMENU::SPACE
#define OBJMENU_SPACE_HOR    OBJMENU::SPACE_HOR
#define OBJMENU_SPACE_VERT   OBJMENU::SPACE_VERT

#define OBJMENU_SPECIFICPROP OBJMENU::SPECIFICPROP
#define OBJMENU_LINK OBJMENU::LINK
#define OBJMENU_TESTFROMHERE OBJMENU::TESTFROMHERE

#define OBJMENU_FLAGS        OBJMENU::FLAGS

#define OBJMENU_FLAGS_DRAW                    OBJMENU::FLAGS_DRAW
#define OBJMENU_FLAGS_DRAW_NODRAW             OBJMENU::FLAGS_DRAW_NODRAW
#define OBJMENU_FLAGS_DRAW_FLIPX              OBJMENU::FLAGS_DRAW_FLIPX
#define OBJMENU_FLAGS_DRAW_FLIPY              OBJMENU::FLAGS_DRAW_FLIPY
#define OBJMENU_FLAGS_DRAW_FLASH              OBJMENU::FLAGS_DRAW_FLASH

#define OBJMENU_FLAGS_DYNAMIC                 OBJMENU::FLAGS_DYNAMIC
#define OBJMENU_FLAGS_DYNAMIC_NOHIT           OBJMENU::FLAGS_DYNAMIC_NOHIT
#define OBJMENU_FLAGS_DYNAMIC_ALWAYSACTIVE    OBJMENU::FLAGS_DYNAMIC_ALWAYSACTIVE
#define OBJMENU_FLAGS_DYNAMIC_SAFE            OBJMENU::FLAGS_DYNAMIC_SAFE
#define OBJMENU_FLAGS_DYNAMIC_AUTOHITDAMAGE   OBJMENU::FLAGS_DYNAMIC_AUTOHITDAMAGE

#define OBJMENU_FLAGS_ADDITIONAL              OBJMENU::FLAGS_ADDITIONAL
#define OBJMENU_FLAGS_ADDITIONAL_DIFFICULT    OBJMENU::FLAGS_ADDITIONAL_DIFFICULT
#define OBJMENU_FLAGS_ADDITIONAL_EYECANDY     OBJMENU::FLAGS_ADDITIONAL_EYECANDY
#define OBJMENU_FLAGS_ADDITIONAL_HIGHDETAIL   OBJMENU::FLAGS_ADDITIONAL_HIGHDETAIL
#define OBJMENU_FLAGS_ADDITIONAL_MULTIPLAYER  OBJMENU::FLAGS_ADDITIONAL_MULTIPLAYER
#define OBJMENU_FLAGS_ADDITIONAL_EXTRAMEMORY  OBJMENU::FLAGS_ADDITIONAL_EXTRAMEMORY
#define OBJMENU_FLAGS_ADDITIONAL_FASTCPU      OBJMENU::FLAGS_ADDITIONAL_FASTCPU

#define OBJMENU_ADV_WARP_GOTO      OBJMENU::ADV_WARP_GOTO
#define OBJMENU_ADV_CONTAINER_RAND OBJMENU::ADV_CONTAINER_RAND

#define TILMENU_CUT     0
#define TILMENU_COPY    1
#define TILMENU_PASTE   2
#define TILMENU_DELETE  3

#define COLOR_SOLID     0x770000FF
#define COLOR_GROUND    0x7700FF00
#define COLOR_CLIMB     0X77FFFF00
#define COLOR_DEATH     0x77FF0000
#define COLOR_UNKNOWN   0x77FFFFFF

#define HINT_TIME 5

#define TILE_CLIPBOARD_CAPACITY 10
#define OBJ_CLIPBOARD_CAPACITY 10
#define CLIPBOARD_IS_EMPTY -1

//forward declarations
class cAppMenu;

class cRenderableItem;

class cNativeController;

class cWindow;

class winTileBrowser;

class winImageSetBrowser;

class winOptions;

class winAbout;

class winTilePicker;
class winBrushPicker;

namespace SHR {
    class ComboBut;
};

namespace WIDG {
    class Viewport;
};

void EditingWW_ObjDeletionCB(WWD::Object *obj, int i);

class cDynamicListModel : public gcn::ListModel {
private:
    std::vector<std::string> vOptions;
public:
    cDynamicListModel() {};

    ~cDynamicListModel() {};

    std::string getElementAt(int i) {
        if (i >= 0 && i < vOptions.size()) return vOptions[i];
        return "";
    };

    int getNumberOfElements() { return vOptions.size(); };

    void Add(std::string n) { vOptions.push_back(n); };
};

namespace State {

    bool ObjSortCoordX(WWD::Object *a, WWD::Object *b);

    bool ObjSortCoordY(WWD::Object *a, WWD::Object *b);

    bool ObjSortCoordZ(WWD::Object *a, WWD::Object *b);

    class Viewport;

    class cLayerRenderBuffer {
    private:
        HTARGET hTarget;
        hgeSprite *sprTarget;
        bool bRedraw;
        Viewport *vPort;
        WWD::Plane *hPlane;
        EditingWW *hOwner;
        int iEntityCnt;
    public:
        cLayerRenderBuffer(EditingWW *hown, Viewport *nvPort, WWD::Plane *npl);

        ~cLayerRenderBuffer();

        void Update();

        void Render(int x = 0, int y = 0, float fZoom = 1.0f);

        void Redraw() { bRedraw = true; };

        void GfxLost();

        int GetEntityCount(int x1, int y1, int x2, int y2);
    };

    struct stObjectData {
        bool bEmpty;
        cObjectQuadTree *hQuadTree;
    };

    struct PlaneData {
    public:
        bool bDraw;
        bool bDrawGrid;
        bool bDrawBoundary;
        bool bDrawObjects;
        byte iAlpha;
        stObjectData ObjectData;
        bool bUpdateBuffer;
        cLayerRenderBuffer *hRB;
    };

    class EditingWW;

    class EditingWWMainListener;

    class EditingWWvpCallback : public WIDG::VpCallback {
    private:
        EditingWW *m_hOwn;
    public:
        virtual void Draw(int iCode);

        EditingWWvpCallback(EditingWW *owner);
    };

    class EditingWWlModel : public gcn::ListModel {
    private:
        EditingWW *m_hOwn;
        int m_iType;
    public:
        EditingWWlModel(EditingWW *owner, int type);

        std::string getElementAt(int i);

        int getNumberOfElements();
    };

    class EditingWWMainListener : public gcn::ActionListener,
                                  public gcn::FocusListener,
                                  public gcn::KeyListener,
                                  public gcn::MouseListener {
    private:
        EditingWW *m_hOwn;
        bool lastPressedWasAlt;
        bool mTitleBarClickPending;
        std::chrono::steady_clock::time_point mTitleBarClickTime;
    public:
        explicit EditingWWMainListener(EditingWW *owner);

        void action(const gcn::ActionEvent &actionEvent) override;

        void focusLost(const FocusEvent &event) override;

        void stopAltMenu() { lastPressedWasAlt = false; }

        void keyPressed(KeyEvent &keyEvent) override;

        void keyReleased(KeyEvent &keyEvent) override;

        void mousePressed(MouseEvent& mouseEvent) override;
    };

    class Viewport {
    private:
        int iX, iY, iW, iH;
        HTARGET target;
#ifdef WAPMAP_ENABLE_IMGUI
        HTARGET compositeTarget = nullptr;
#endif
        hgeSprite *sprViewport;
        bool bRedrawViewport;
        float fDrawnCamX = 0, fDrawnCamY = 0, fDrawnZoom = 0; // what the picture in the target shows
        EditingWW *hOwn;
        vpFoc *hFocuser;
    public:
        void MarkToRedraw();

        // Also when the camera isn't where it was when this viewport was last drawn.
        bool NeedsRedraw() const;

        void Update();

#ifdef WAPMAP_ENABLE_IMGUI
        void SetCompositeEnabled(bool enabled);
        void UpdateComposite();
#endif

        void Render();

        Viewport(EditingWW *phOwn, int x, int y, int w, int h);

        ~Viewport();

        void Resize(int w, int h);
        // Temporary export geometry; leaves the editor target/widget intact.
        void SetRenderBounds(int x, int y, int w, int h) noexcept;

        void SetPos(int x, int y);

        int GetWidth() { return iW; };

        int GetHeight() { return iH; };

        int GetX() { return iX; };

        int GetY() { return iY; };

        vpFoc *GetWidget() { return hFocuser; };

        void GfxLost();

#ifdef WAPMAP_ENABLE_IMGUI
        unsigned int GetTextureHandle(bool composite = false) const;
#endif

        void ClipScreen();

        friend class State::MapShot;
    };

    struct win_FirstRun {
        SHR::Win *win;
        WIDG::Viewport *vp;
        SHR::But *setClawDir;
        SHR::But *website;
        bool bKill;
        bool updatedPosition = false;
#ifdef WAPMAP_ENABLE_IMGUI
        int nativeAction = 0;
#endif
    };

    class cTileClipboardEntry {
    public:
        cTileClipboardEntry(int w, int h, const char* _imageset) {
            imageset = new char[strlen(_imageset) + 1];
            strcpy(imageset, _imageset);
            tiles = new WWD::Tile[w*h];
            width = w; height = h;
        }

        ~cTileClipboardEntry() { delete[] tiles; delete[] imageset; }

        WWD::Tile *tiles;
        int width;
        int height;
        char* imageset;
    };

	class EditingWW : public SHR::cState, gcn::MouseListener {
    public:
        void mouseMoved(MouseEvent& mouseEvent) override;

        void mouseDragged(DragEvent& dragEvent) override;

        void mousePressed(MouseEvent& mouseEvent) override;

        void mouseReleased(MouseEvent& mouseEvent) override;

        void mouseExited(MouseEvent& mouseEvent) override;

        void showObjectModeContextMenu(MouseEvent& mouseEvent);

        // Frames and names of rooms that are open at once, and ways to those that aren't next to each other.
        void DrawRooms();

        // Adds the rooms that this place of the map leads to or from, and that aren't next to it.
        void AddRoomsToContext(SHR::Context *context, int x, int y);

        // False when the chosen element isn't one of them.
        bool GoToRoomFromContext(int id);

        int contextX, contextY;

        SHR::Context *objContext, *tilContext, *objZCoordContext, *objmAlignContext, *objmFlipContext, *objmSpaceContext; //basic contexts
        SHR::Context *objFlagContext, *objFlagDrawContext, *objFlagAddContext, *objFlagDynamicContext; //flags contexts
        SHR::Context *advcon_Warp, *advcon_Container; //advanced contexts (object specific)

        SHR::ContextModel *conmodObject, *conmodObjectMultiple, *conmodTilesSelected, *conmodTilesPaste, *conmodEditableObject;
        SHR::ContextModel *conmodAtEmptyPaste, *conmodSpawnPoint, *conmodAtEmpty;//, * conmodUseAsBrush;
        std::vector<TileGhost> vTileGhosting;

        //SHR::Container *conResizeUp, *conResizeLeft, *conResizeRight, *conResizeDown;
        SHR::But *butExtLayerLeft, *butExtLayerRight, *butExtLayerUp, *butExtLayerDown, *butExtLayerUR, *butExtLayerUL, *butExtLayerDL,
                *butExtLayerDR;

        gcn::Gui *gui;
        SHR::Slider *sliVer, *sliHor;

        cmmbTile *hmbTile;
        cmmbObject *hmbObject;

        cModeMenuBar *hmbActive;

        SHR::Container *conWriteID;
        SHR::TextField *tfWriteID;

        cAutoUpdater *hAU;

#ifdef WM_ADD_LUA_EXECUTER
        SHR::But * butIconLua;
#endif

        SHR::TextField *tfwpName, *tfwpAuthor, *tfwpDate, *tfwpREZ, *tfwpTiles, *tfwpPalette, *tfwpExe;
        /*        *tfwpMapVersion, *tfwpMapBuild, *tfwpWapVersion;
        SHR::TextBox *tbwpMapDescription;
        SHR::ScrollArea *sawpMapDescription;
        SHR::Lab *labwpMapVersion, *labwpMapBuild, *labwpMapDescription, *labwpWapVersion;*/

        SHR::But *butwpSave, *butwpCancel;

        cNativeController *hNativeController;

        SHR::DropDown *ddmsPlane;
        SHR::Slider *slimsScale, *slimsCompression;
        SHR::Lab *labmsSaveAs, *labmsScale, *labmsPlane, *labmsDimensions;
        SHR::TextField *tfmsSaveAs, *winobjseaName;
        SHR::But *butmsSaveAs, *butmsSave;
        SHR::Win *winWorld, *winMapShot, *winDB, *winSearchObj;
        SHR::CBox *cbmsOpenFileDirectory;
        SHR::CBox *cbwpCompress, *cbwpZCoord, *cbdbFlip, *cbdbAniAnimate, *cbdbBorderAni, *cbdbAniLoop;
        SHR::ScrollArea *sadbAssetsImg, *sadbFramesImg, *sadbAssetsAni, *sadbFramesAni, *sadbAssetsSnd;
        SHR::Lab *labwpName, *labwpAuthor, *labwpDate, *labwpREZ, *labwpTiles, *labwpPalette, *labwpExe, *labmsCompression,
                *labmsCompDisc;
        SHR::ListBox *dbAssetsImg, *dbFramesImg, *dbAssetsAni, *dbFramesAni, *dbAssetsSnd;

        SHR::Win *winSoundBrowser;
        SHR::ListBox *lbdbsSounds;
        SHR::Lab *labdbsDisplay;
        SHR::CBox *cbdbsOriginal, *cbdbsCustom;
        WIDG::Viewport *vpdbsDraw;
        SHR::But *butdbsAddSounds, *butdbsReload, *butdbsDelete;

        cSoundPlayer *spdbSounds;

        SHR::Win *winLogicBrowser;
        bool bLogicBrowserExpanded = false;

        SHR::ScrollArea *sabrlLogicList;
        SHR::ListBox *lbbrlLogicList;
        SHR::But *butbrlNew, *butbrlEdit, *butbrlDelete, *butbrlBrowseDir, *butbrlRename;
        SHR::Lab *labbrlLogics, *labbrlLogicName, *labbrlFilePath, *labbrlFileSize, *labbrlFileChecksum, *labbrlFileModDate,
                 *labbrlLogicNameV, *labbrlFilePathV, *labbrlFileSizeV, *labbrlFileChecksumV, *labbrlFileModDateV;

        void SyncLogicBrowser();

        void ExpandLogicBrowser();

        void FoldLogicBrowser();


        float fdbAniTimer;

        SHR::TabbedArea *tadbTabs;
        SHR::Container *condbTiles, *condbImages, *condbAnims, *condbSounds;
        SHR::Lab *labdbAnimSpeed, *labdbAniImageSet;
        SHR::DropDown *dddbAnimSpeed;
        SHR::TextField *tfdbAniImageSet;

        SHR::RadBut *rbdbisShow[3];
        SHR::Lab *labdbisSetChecksum, *labdbisSetFileSize, *labdbisSetFileCount,
                *labdbisFileChecksum, *labdbisFileSize, *labdbisFileDim, *labdbisFileOffset, *labdbisFileUserData,
                *labdbisFileID, *labdbisFileIndex, *labdbisFrameID;
        SHR::CBox *cbdbisFlipX, *cbdbisFlipY, *cbdbisOffsetBorder, *cbdbisBorder;
        int idbisMoveX, idbisMoveY;

        SHR::But *butObjSearchSelect, *butObjSearchSelectAll;
        SHR::DropDown *ddObjSearchTerm;
        SHR::CBox *cbObjSearchCaseSensitive;
        SHR::Slider *sliSearchObj;

        SHR::Win *winCamera;
        SHR::Lab *labcamCoordX, *labcamCoordY, *labObjSearchResults;
        SHR::TextField *tfcamSetToX, *tfcamSetToY;
        SHR::But *butcamSetTo, *butcamSetToSpawn;

        SHR::Win *winObjectBrush;
        SHR::Lab *labobrDistance, *labobrDispX, *labobrDispY;
        SHR::TextField *tfobrDispX, *tfobrDispY;
        SHR::Slider *sliobrDistance;
        SHR::CBox *cbobrApplyScatterSeparately, *cbobrUpdateRects;

        SHR::CBox *cbmsDrawObjects;
        SHR::Lab *labLoadLastOpened;
        SHR::Link *lnkLastOpened[10];

        SHR::Win *winDuplicate;
        SHR::Lab *labdTimes, *labdOffsetX, *labdOffsetY, *labobjseaInfo, *labdChangeZ;
        SHR::TextField *tfdTimes, *tfdOffsetX, *tfdOffsetY, *tfdChangeZ;
        SHR::But *butdOK;

        int iobjbrLastDrawnX, iobjbrLastDrawnY;

        SHR::Win *winTileProp;
        SHR::But *buttpPrev, *buttpNext, *buttpZoom, *buttpApply, *buttpShow;//, *buttpPipette;
        SHR::TextField *tftpTileID, *tftpW, *tftpH, *tftpX1, *tftpX2, *tftpY1, *tftpY2;
        SHR::RadBut *rbtpSingle, *rbtpDouble, *rbtpMask, *rbtpIn[5], *rbtpOut[5];
        WWD::TileAttrib *hTempAttrib = nullptr;
        bool btpDragDropMask;
        int itpDDx1, itpDDy1, itpDDx2, itpDDy2;
        int itpSelectedTile;
        bool btpZoomTile;

        WIDG::Viewport *vpobjseaRender, *vptpfcPalette;

        SHR::Win *winMeasureOpt;
        SHR::But *butmeasClear;
        SHR::CBox *cbmeasAbsoluteDistance;

        SHR::But *butMicroTileCB, *butMicroObjectCB, *butMicroCBPrev, *butMicroCBNext;

        bool bObjBrushDrawing;

        //std::vector<cObjectProp*> vObjectWins;
        WIDG::Viewport *vpMain, *vpWorld, *vpDB, *vpTileProp;
        char cScrollOrientation;
        bool bDragDropScroll;
        bool bDragDropScrollWithMiddle;
        int dragDropX, dragDropY;

        int iMode;
        int iActiveTool;

        int iPipetteTileHL;
        
        bool lockDrawing;

        bool bExit;

        float fade_fAlpha;
        float fade_fTimer;
        byte fade_iAction;

        bool bZPressedWithCtrl = false; // it was for undoing, so letting it go doesn't choose the zoom tool
        int lastbrushx, lastbrushy, iLastBrushPlacedX, iLastBrushPlacedY;

        friend class EditingWWMainListener;

        friend class EditingWWvpCallback;

        friend class EditingWWlModel;

        friend class Viewport;

        friend class winNewMap;

        friend class ::cRoomScene;

    public:

        EditingWW();

        EditingWW(WWD::Parser *phParser);

        virtual bool Opaque();

        virtual void Init();

        virtual void Destroy();

        virtual bool Think();

        virtual void PreRender();

        virtual bool Render();

        virtual void GainFocus(const ReturnCode& code, bool bFlipped);

        void ToggleFullscreen();

		void FixInterfacePositions();

        virtual bool PromptExit();

        virtual void GfxRestore();

        virtual void FileDraggedIn();

        virtual void FileDraggedOut();

        virtual void FileDropped();

        virtual void AppFocus(bool bGain);

        bool bWindowFocused;

        void DrawViewport();

        void DrawAbout();

        void DrawWorldP();

        void DrawLoad();

        void DrawDB();

        void DrawTileProperties();

        int GetActivePlaneID();

        WWD::Plane *GetActivePlane();

        void SetTool(int iNewTool);

        void OpenTool(int iNewTool);

        void CloseTool(int iNewTool);

        void FreeResources();

        void MarkUnsaved(WWD::Parser* context = 0);

        void SwitchPlane();

        void SetMode(int piMode);

        void EnterMode(int piMode);

        void ExitMode(int piMode);

        bool ObjectThink(bool pbConsumed);

        bool TileThink(bool pbConsumed);

        void PipetteTileHighlight();

        void TileClipboardGhostPreview(int mouseX, int mouseY);

        void FloodFill(int x, int y, int tile);

        void BrushThink(int hx, int hy);

        void StructureThink(int hx, int hy);

        void DrawStructures();

        // Stops dragging, or forgets what is selected. False when there was nothing to do.
        bool CancelStructure();

        void ForgetStructures();

        void DeletePickedStructure();

        void PencilThink(int hx, int hy, int hxUnwrapped, int hyUnwrapped);

        void WriteIDThink(int hx, int hy);

        bool PipetteThink();

        void PencilPointThink(int *hx, int *hy, int hxUnwrapped, int hyUnwrapped);

        void PencilLineThink(int hx, int hy);

        void PencilRectThink(int hx, int hy);

        void PencilEllipseThink(int hx, int hy);

        void AddTileToTileGhosting(int i, int x, int y, bool byID = 0);

        void PlacePencilTiles();

        void DrawTileAttributes(int tileId, float posX, float posY, float widthMod, float heightMod, unsigned char a = 255);

        char *ExportObject(WWD::Object *obj);

        void OpenObjectWindow(WWD::Object *obj, bool bMove = 0);

        void SynchronizeWithParser();

        void InitEmpty();

        void HandleToolsaClick();

        WWD::Object *GetObjUnderWorldPos(int mx, int my);

        SHR::But *MakeButton(int x, int y, Gfx16Icons icon, SHR::Container *dest, bool enable = 1, bool visible = 1,
                             gcn::ActionListener *actionListener = NULL);

        SHR::But *MakeButton(int x, int y, Gfx32Icons icon, SHR::Container *dest, bool enable = 1, bool visible = 1,
                             gcn::ActionListener *actionListener = NULL);

        void RenderToViewportBuffer(bool exportImage = false);

        bool bConstRedraw;


        int iTilePreviewX, iTilePreviewY;

        cBankTile *hTileset;
        cBankImageSet *SprBank;
        cDataController *hDataCtrl;

        void ShowAndUpdateDuplicateMenu();
        bool bDrawTileProperties;

        //camera coords calculation
        int Scr2WrdX(WWD::Plane *pl, int px); //screen to world X
        int Scr2WrdY(WWD::Plane *pl, int py); //screen to world Y
        int Wrd2ScrX(WWD::Plane *pl, int px); //world to screen X
        int Wrd2ScrY(WWD::Plane *pl, int py); //world to screen Y
        void MoveMouseToWorld(WWD::Plane *pl, int x, int y);
        int Wrd2ScrXrb(WWD::Plane *pl, int px); //world to screen X within renderbuffer
        int Wrd2ScrYrb(WWD::Plane *pl, int py); //world to screen Y within renderbuffer

        void UpdateScrollBars();

        void KeepCameraOnMap();

        WWD::Parser *hParser;

        void SyncAttribMenuWithTile();

        std::vector<std::pair<int, int> > m_vMeasurePoints;

        void DrawTileAttributes(WWD::TileAttrib *attrib, float posX, float posY, float widthMod, float heightMod, unsigned char a = 255);

        std::vector<WWD::Object *> GetObjectsInArea(WWD::Plane *plane, int x, int y, int w, int h);

        void DrawObjSearch();

        char *szObjSearchBuffer;

        std::vector<std::pair<int, int> > vObjSearchResults;

        int RenderLayer(WWD::Plane *hPl, bool bDefaultZoom);

        bool bDragSelection;
        int iDragSelectionOrigX, iDragSelectionOrigY;

        void ObjectOverlay();

        int iMoveRelX, iMoveRelY;

        void NotifyObjectDeletion(WWD::Object *obj, int i);

        Viewport *vPort;
        Viewport *hDefaultViewport = nullptr;
        cBankSound *hSndBank;
        cBankAni *hAniBank;
        cBankLogic *hCustomLogics;
        cBankPalettes *hPalettesBank;
        WWD::Object *hStartingPosObj;
        SHR::Container *conMain;

        float fCamX, fCamY;
        float fZoom, fDestZoom, fStartZoom;

        std::vector<PlaneData *> hPlaneData;
        DWORD dwBG;
        cColorPicker *cpmsPicker;

        SHR::Win *wintpFillColor;
        SHR::But *buttpfcShow;

        void DrawSelectFillColor();

        int iTileSelectX1, iTileSelectY1, iTileSelectX2, iTileSelectY2;
        int iTileWriteIDx, iTileWriteIDy;

        void DrawPlaneOverlay(WWD::Plane *hPl);

        void ViewportOverlay();

        float fCameraMoveTimer;

        bool draggedFilesIn = false;

        cMDI *MDI;

        bool bMaximized, bDragWindow;
        int iWindowDragX, iWindowDragY;
        Platform::Point windowDragStart;

        EditingWWvpCallback *vp;

        void SetZoom(float fZ);

        void RenderCloudTip(int x, int y, int w, int h, int ax, int ay);

        void UpdateSearchResults();
        void UpdateSearchResultsWindow();

        //EWW_TOOL_OBJSELAREA tool vars
        SHR::Win *wintoolSelArea; //tool window
        SHR::But *buttoolSelAreaOK, *buttoolSelAreaPickMinX, *buttoolSelAreaPickMinY,//accept, select min x, select min y buttons
                *buttoolSelAreaPickMaxX, *buttoolSelAreaPickMaxY, *buttoolSelAreaAll; //select max x, select max y, select by area buttons
        SHR::Lab *labtoolSelAreaValues; //label with values
        int toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY; //cached values
        int toolsaAction; //selected action
		bool toolsaCameFromObjProps;

        //PLANE MANAGER vars
        SHR::Win *winpmMain;
        SHR::ListBox *lbpmPlanes;
        SHR::ScrollArea *sapmPlanes;
        SHR::Lab *labpmPlanes, *labpmAnchor, *labpmWidth, *labpmHeight;
        WIDG::Viewport *vppm;
        SHR::Lab *labpmName, *labpmTileSize, *labpmTileSize_x, *labpmMovement, *labpmMovX, *labpmMovY,
                 *labpmOffX, *labpmOffY, *labpmOffset, *labpmPlaneSize, *labpmZCoord, *labpmFlags, *labpmTileSet;
        SHR::TextField *tfpmName, *tfpmTileSizeX, *tfpmTileSizeY, *tfpmPlaneSizeX, *tfpmPlaneSizeY, *tfpmMovX, *tfpmMovY, *tfpmOffX, *tfpmOffY, *tfpmZCoord;
        SHR::DropDown *ddpmTileSet;
        // SHR::TextBox *tbpmImagesets;
        SHR::But *butpmResUL, *butpmResU, *butpmResUR, *butpmResL, *butpmResC, *butpmResR, *butpmResDL, *butpmResD, *butpmResDR;
        SHR::CBox *cbpmFlagMainPlane, *cbpmFlagNoDraw, *cbpmFlagWrapX, *cbpmFlagWrapY, *cbpmAutoTileSize;
        SHR::But *butpmSave, *butpmDelete;
        int ipmAnchor, ipmSizeX, ipmSizeY;

        void SyncPlaneProperties();

        void DrawPlaneProperties();

        struct {
            int width = 220, height = 300;
            std::vector<int> dividers;
        } planeLayout;

        // Whether there's a choice of planes: the game can have more than one, or the map has them anyway.
        bool HasPlaneList();

        void LayoutPlaneProperties();

        void HidePlaneFields();

        bool SavePlaneProperties();

        void DeletePlaneProperties();

        void SetAnchorPlaneProperties(int anchor);

        void HandleHotkeys();

        // Keys of the brush tool. False when none of them was pressed.
        bool BrushHotkeys();

        // Remembers the chosen tile or brush for SwitchDrawingChoice. With `browsing` it's only on the way to another one.
        void FollowDrawingChoice(bool browsing = false);

        // Goes back to the tile or brush used before, and the next time to this one.
        void SwitchDrawingChoice();

        //events
        void ApplicationStartup(); //executed when intro is done
        void PrepareForDocumentSwitch();

        void StoreDocumentState();

        void DocumentSwitched();

        //first run
        win_FirstRun *FirstRun_data;

        void FirstRun_Open();

        void FirstRun_Close();

        void FirstRun_Think();
#ifdef WAPMAP_ENABLE_IMGUI
        void FirstRun_DrawImGui();
        struct NativeChrome;
        NativeChrome* nativeChrome = nullptr;
        void InitNativeChrome();
        void DestroyNativeChrome();
        bool ThinkNativeChrome();
        void DrawNativeChrome();
        void DrawOwnObjectPopup(); // the name of an object added to the toolbar
#endif

        void FirstRun_Action(bool but);

        //world options
        void SyncWorldOptionsWithParser();

        // Of the window with properties of the map, without what its game doesn't use. A negative place is of what is hidden.
        struct WorldLayout {
            std::array<int, 7> rows{};
            int compression = -1, useZ = -1, checkboxes = 0; // places in a row, and its height
            int buttons = 0, height = 0;
            std::vector<int> separators;
        };

        WorldLayout GetWorldLayout();

        bool SaveWorldOptions();

        void LockToolSpecificFunctions(bool bLock); //to specific tools
        void SetIconBarVisible(bool b);

        //object edit
        bool bEditObjDelete;
        bool bPlacingOwnObject = false; // areas set in its parameters follow it without asking
        ObjEdit::cObjEdit *hEditObj;

        // Easy edit belongs to its map: it hides when another one becomes active, see DocumentData::objectEdit.
        void SuspendObjectEdit();

        void ResumeObjectEdit();

        void DropObjectEdit();

        bool HasUnappliedObjectEdit(const DocumentData *document) const;


        Games::Game *GetGameScript(); // null when the map's game isn't supported
        std::string GetObjectLabel(WWD::Object *object); // its logic, or what the game's script calls it

        const Games::ObjectType *GetObjectType(WWD::Object *obj); // null for objects the game script doesn't describe

        Games::Context GetScriptContext(int x, int y);

        std::vector<Games::DrawCommand> GetScriptOverlay(WWD::Object *obj);

        void RenderScriptOverlay(WWD::Object *obj, const std::vector<Games::DrawCommand> &commands);

        // Small squares that can be dragged, for objects and tiles. Places are in pixels of the active plane.
        using HandlePlace = std::pair<double, double>;
        void RenderHandle(HandlePlace place);
        int FindHandle(const std::vector<HandlePlace> &places, float screenX, float screenY); // -1 when there's none there
        void SetHandleCursor(double directionX = 0, double directionY = 0); // of the line it moves along, 0, 0 when it moves freely

        // Handles that change a number of the selected object when dragged. The functions for the mouse tell whether they used it.
        struct DraggedHandle {
            WWD::Object *object = nullptr; // null when nothing is dragged
            Games::Object original; // as drawn
            Games::Handle handle; // of the original
            double offsetX = 0, offsetY = 0; // from the mouse
            bool changed = false;
        } hDraggedHandle;
        std::vector<Games::Handle> GetScriptHandles(WWD::Object *obj);
        std::vector<int> DragScriptHandle(const Games::Object &object, const Games::Handle &handle, double x, double y);
        const Games::Handle *FindScriptHandle(const std::vector<Games::Handle> &handles, float screenX, float screenY);
        void RenderScriptHandles(WWD::Object *obj, const std::string &dragged);
        bool ShowHandleCursor(float screenX, float screenY);
        bool GrabHandle(float screenX, float screenY);
        bool DragHandle(float screenX, float screenY);
        bool ReleaseHandle(bool accepted);

        enum class LinkState { Impossible, Possible, Linked };
        using LinkStateGetter = std::function<LinkState(WWD::Object *)>;

        WWD::Object *hLinkHovered = nullptr;

        // An object of the active plane at one end of a link. Original maps repeat ids, so the id alone isn't enough.
        WWD::Object *FindLinkedObject(const Games::LinkKind &kind, bool holder, int id);

        bool CanBeLinked(WWD::Object *object); // with any other

        LinkState GetLinkState(WWD::Object *source, WWD::Object *other);

        void ToggleLink(WWD::Object *source, WWD::Object *other);

        // Ids of deleted objects are given to new ones, so nothing can keep them.
        void UnlinkDeletedObjects(const std::vector<int> &ids);

        // Copies made together are linked with each other, like the objects with the given ids that they were made from.
        void RelinkCopies(const std::vector<std::pair<int, WWD::Object *>> &copies, bool sameMap = true);

        std::vector<Games::DrawCommand> GetLinkArrows(WWD::Object *obj);

        WWD::Object *GetLinkableObjectAt(int x, int y, const LinkStateGetter &getState);

        void RenderLinkableObjects(const LinkStateGetter &getState, WWD::Object *hovered);

        void HoverLinkableObject(WWD::Object *object);

        void RenderContents(WWD::Object *obj, float left, float top); // items inside the object

        bool IsEditableObject(WWD::Object *obj, ObjEdit::cObjEdit **hEdit = 0); //whether 'easy edit' is available
        void OpenObjectEdit(WWD::Object *obj);

        bool sameObjectClicked;

        // The first click of a double click may already select another of the overlapping objects,
        // so the second one goes back to the object chosen when the first one was pressed.
        // These pointers are only compared with existing objects, they may point to deleted ones.
        WWD::Object *firstClickObject = nullptr, *doubleClickObject = nullptr;
        std::chrono::steady_clock::time_point firstClickTime;
        int firstClickX = 0, firstClickY = 0;

        // object selected by clicking again, stays under the cursor until the mouse really moves
        WWD::Object *switchedObject = nullptr;
        int switchedX = 0, switchedY = 0;

        std::vector<WWD::Object *> vObjectsPicked, vObjectsHL, vObjectsBrushCB;
		WWD::Object *selectionKeyObject;

        void SwitchActiveModeMenuBar(cModeMenuBar *n);

        void CreateOwnObject(size_t index); // that the user added to the toolbar of the map

        void CreateObjectWithEasyEdit(gcn::Widget *widg);


        cInventoryController *hInvCtrl;

        std::vector<gcn::Widget *> vWidgetsToMinimalise;
        std::vector<gcn::Widget *> vMinimalisedWidgets;

        void MinimizeWindows();

        void MaximizeWindows();

        bool bObjectAlignAxis;

        bool AreObjectSpecificOptionsAvailable(WWD::Object *obj, SHR::Context **conMod = 0);

        int GetActiveMode() { return iMode; };

        //app bar
        float fAppBarTimers[LAY_APP_BUTTONS_COUNT];

        //window spacing
        SHR::TextField *tfspacingDistance;
        SHR::Win *winSpacing;
        SHR::Lab *labspacingDistance;
        SHR::But *butspacingOK;

        //welcome screen
        SHR::Container *winWelcome;
        SHR::Link* welcomeScreenOptions[WelcomeScreenOptions_Count];
        WIDG::Viewport *vpws;

        void DrawWelcomeScreen();

        void UpdateSettings();

        //wincrashretrieve
        SHR::Container *conCrashRetrieve, *conRecentFiles;
        SHR::But *butCrashRetrieve;
        WIDG::Viewport *vpCrashRetrieve;
        char *szCrashRetrieve[10];
        hgeSprite *sprCrashRetrieveIcon[10];
        char *szCrashRetrieveMore;

        void DrawCrashRetrieve();

        std::vector<std::string> vstrMapsToLoad;
		hgeSprite *sprDraggedFileIcon[10];

        //MRU
        cMruList *hMruList;

        void MruListUpdated(); //called from cMruList when list has been updates

        void RenderAreaRect(WWD::Rect r, bool bFill = false, DWORD hwCol = 0xFFFFFFFF);

        void RenderArrow(int x, int y, int x2, int y2, bool finished, bool setColors = true, bool twoSided = false);

        bool ValidateLevelName(int iLevelsCount, const char *name, bool bAllowNoNum);

        char *FixLevelName(int iLevelsCount, int iBaseLvl, const char *name);


        cServerIPC *hServerIPC;

        EditingWWMainListener *mainListener;

        WWD::Plane *plMain;

        cAppMenu *hAppMenu;
        hgeSprite *sprLastOpened[10];

		cRulers *hRulers;

        bool OpenDocuments();
        // "closing": the document won't be needed after that.
        void SaveAs(bool closing = false);
        void Export();

        int iTileDrawStartX = -1, iTileDrawStartY = -1;
        bool bBrushStroke = false; // the brush is being used now, with the left button held
        bool bBrushPreviewDue = false, bBrushPreviewShift = false;
        float fBrushPreviewSince = 0, fBrushPreviewTime = 0;

        // Selecting what brushes build: ladders, houses, edges of rocks. See tileStructures.cpp.
        std::optional<cBrushStructure> structureHovered, structurePicked;
        std::optional<cBrushStructure> structureDragged; // as it was before dragging
        std::optional<cBrushStructure> structureTarget; // where it was last asked to be
        WWD::Plane *structurePlane = nullptr;
        int iStructureSideX = 0, iStructureSideY = 0; // which side is dragged: -1 or 1, both 0 when all of it moves
        int iStructureGrabX = 0, iStructureGrabY = 0, iStructureHoverX = -1, iStructureHoverY = -1;
        bool bStructureFits = true;
        bool bStructureAgain = false; // the picked structure was clicked once more and hasn't been dragged since then
        bool bGhostsAreFinal = false; // vTileGhosting shows the map exactly as it's going to be
        std::vector<ObjectGhost> vObjectGhosting; // decorations that go together with the dragged structure

        SHR::Slider *sliZoom;

        //float fHomeBackButTimer;

        int iTileDrawMode;

        void SyncDB_ImageSets();

        int iManipulatedGuide;
        bool bShowGuideLines;

        // The list on the toolbar: layers of the map, then other rooms that are layers in the game. The active one of the
        // first ones is what the list has selected, also while it's hidden.
        struct LayerChoice {
            std::string label;
            int room = -1; // only of the other ones
            int order = 0; // from the nearest one
        };
        std::vector<LayerChoice> GetLayerChoices();
        const std::vector<Games::RoomLayer> &GetRoomLayers(); // empty when the game has no such rooms
        std::string GetPlaneLabel(int plane); // planes of some maps have no names
        void SyncLayerList();
        void OpenRoomLayer(int room);

        std::string GetRoomLayerLabel(int room);

        // What the game shows behind the open room and beyond its edges. Can be null.
        std::shared_ptr<cRoomScene> GetRoomScene();
        void AddLoopedObjects(const cRoomScene &scene, int planeID, std::vector<cRenderableItem *> &items);

        int RenderPlane(WWD::Plane *plane, int pl);

        int RenderObject(WWD::Object *hObj, int x, int y, DWORD col);

        int iTilesOnScreen, iObjectsOnScreen;

        SHR::ComboBut *cbutActiveMode;

        std::vector<cWindow *> hWindows;
        winNewMap* hwinNewMap;
        winTileBrowser *hwinTileBrowser;
        winImageSetBrowser *hwinImageSetBrowser;
        winOptions *hwinOptions;
        winHotkeys *hwinHotkeys;
        winAbout *hwinAbout;
        winPaletteBrowser *hwinPaletteBrowser;
#ifdef WAPMAP_ENABLE_IMGUI
        winFillColor* hwinFillColor;
#endif
        winGoToCoords *hwinGoToCoords;
#ifdef WAPMAP_ENABLE_IMGUI
        winMapProperties* hwinMapProperties;
        winPlaneProperties* hwinPlaneProperties;
        winTileProperties* hwinTileProperties;
        winMeasureOptions* hwinMeasureOptions;
        winObjectToolOptions *hwinDuplicate, *hwinSpacing;
        winObjectBrushOptions* hwinObjectBrush;
        winObjectAreaOptions* hwinObjectArea;
        winObjectSearch* hwinObjectSearch;
        ::winLogicBrowser* hwinLogicBrowser;
        winMapShotOptions* hwinMapShotOptions;
        winMediaBrowser *hwinAnimationBrowser, *hwinSoundBrowser;
#endif
        winLocationsBrowser *hwinLocationsBrowser;
        winHistory *hwinHistory = nullptr;
        winRooms *hwinRooms = nullptr;
        winTilePicker *hwinTilePicker;
        winBrushPicker *hwinBrushPicker;

        void TextEditMoveToNextTile(bool saving = false);

        bool UpdateMovedObjectWithRects(std::vector<WWD::Object *>& objects, bool prompt = true);

        void ObjectBrush(int x, int y);

        void OnResize() override;

		void FlipObjects(std::vector<WWD::Object *>& objects, bool horizontally, bool vertically);
		void MirrorObjects(std::vector<WWD::Object *>& objects, bool horizontally, bool vertically);
		void UpdateSelectAreaWindowButtons(SHR::But* source = NULL);
		void PutToBottomRight(SHR::Win* window);

        // In another room only when there's none in this one and it's allowed.
		void NavigateToStartLocation(bool anyRoom = false);
		void NavigateToEndLocation();
        void NavigateToPoint(int x, int y);
        void NavigateToWarpDestination(WWD::Object *warp);
        void NavigateInHistory(bool back);
        bool CanNavigateInHistory(bool back);
        void NavigateToRoom(int room);
        std::optional<Games::Destination> GetWarpDestination(WWD::Object *warp); // nothing for other objects

        // Drawn in this room but belonging to another one, at a place of the view. Only while objects are edited.
        std::optional<cRoomScene::Passage> FindPassage(float x, float y);
        std::string GetPassageLabel(const cRoomScene::Passage &passage);
        std::optional<cRoomScene::Passage> passagePicked; // when the menu was opened

        // Opens its room when it's another one.
        void NavigateTo(const Games::Destination &destination);

        // Does the rest after the room was opened. False when there's nothing to do.
        bool FinishNavigation();

        std::optional<Games::Destination> nextPlace;

        // On the way to another place of the map. The one that was left goes to the history once the view is there.
        struct Journey {
            enum Way { New, Back, Forward } way = New;
            cLocationHistory::Place from;
            std::weak_ptr<cMapVersions> map;
            bool opensRoom = false; // and it ends when that's done
            float width = 0, height = 0; // of the view, which gets its size back only after the room is opened
        };
        std::optional<Journey> journey;

        // Begins a journey, unless this is a part of another one, and ends it if no room has to be opened.
        class JourneyScope {
        public:
            explicit JourneyScope(EditingWW &state, Journey::Way way = Journey::New);
            ~JourneyScope();
            JourneyScope(const JourneyScope &) = delete;
            JourneyScope &operator=(const JourneyScope &) = delete;

        private:
            EditingWW &state;
            bool begins;
        };

        void FinishJourney();
        std::pair<float, float> GetHalfOfView(); // on the map
        cLocationHistory::Place GetPlace(); // that is in the middle of the view
        void ShowPlace(float x, float y);
        void ShowPoint(int x, int y);
        void ShowStartLocation(bool anyRoom = false);
        WWD::Object *FindInRoom(WWD::Parser &map, bool (Games::Game::*check)(const Games::Object &));
        bool NavigateToOtherRoom(bool (Games::Game::*check)(const Games::Object &), bool backwards);

        cTileClipboardEntry *arTileClipboard[TILE_CLIPBOARD_CAPACITY] = {NULL};
        int iCurTileCbE = CLIPBOARD_IS_EMPTY;
        bool bShowTileCb;

        int GetTileClipboardSize();

        void RenderTileClipboardPreview();

        void CopyTiles();
        void CutTiles();
        void PasteTiles();

        std::vector<WWD::Object *> *arvObjectClipboard[OBJ_CLIPBOARD_CAPACITY] = {NULL};
        std::pair<const void *, int> arObjectClipboardSource[OBJ_CLIPBOARD_CAPACITY]; // the map and its room
        int iCurObjCbE = CLIPBOARD_IS_EMPTY;
        bool bShowObjCb;

        int GetObjClipboardSize();

        void RenderObjClipboardPreview();

        void CopyObjects();
        void CutObjects();
        void PasteObjects();

        // Undo and redo of the active map. Between UndoBegin and UndoEnd, what is about to change has to be captured
        // before it does; what changed is found out in UndoEnd. UndoCancel puts it back. Descriptions are keys from
        // the [History] section of languages.
        cUndoManager *GetHistory();

        // Whether the map keeps the fill color of the active plane.
        bool CanSetFillColor();
        void UndoBegin(const char *description);
        void UndoSnapshotTiles(WWD::Plane *plane);
        void UndoSnapshotObjects(WWD::Plane *plane); // including the start position
        void UndoSnapshotFillColor(WWD::Plane *plane);
        void UndoSnapshotTileAttributes(int tileID);
        void UndoSnapshotProperties();
        void UndoSnapshotLocations();
        void UndoSnapshotPlanes();
        void UndoEnd();
        void UndoCancel();
        // A stroke of a brush is one step, ended when the button of the mouse is released.
        void UndoBeginStroke(const char *description);
        // For windows and tools that change objects before the user accepts it
        void UndoBeginObjectEdit(const char *description);
        void UndoFinishObjectEdit(bool accepted);
        void ClearUndoHistory();
        bool CanUseHistory();
        void PerformUndo();
        void PerformRedo();
        void GoToHistoryStep(int position);
        // Called by the history after it exchanged all planes.
        void PlanesReplaced();
        bool bUndoStrokeActive = false;
        bool bUndoJustRecorded = false; // in this frame

        void SetSaved(bool saved);

        // The asterisk of the active document follows its history.
        void SyncSavedState();

        void AfterRecording();
    };
};

#endif
