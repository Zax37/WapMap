#ifndef H_C_MDI
#define H_C_MDI

#include "../shared/cWWD.h"
#include "../shared/gcnWidgets/wContext.h"
#include "../shared/lastTwo.h"
#include "cUndoManager.h"
#include "ownObjects.h"
#include <map>
#include <memory>
#include <set>
#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui.h>
struct ImGuiWindow;
#endif

#define MDI_CONTEXT_CLOSEEXCEPTACTIVE 1
#define MDI_CONTEXT_CLOSEALL          2
#define MDI_CONTEXT_PREVIOUSLYCLOSED  3
#define MDI_CONTEXT_RELOAD            4

#define TILE_INVENTORY_SLOTS 8

#define MENU_FILENAME_MAX_WIDTH 400

namespace State {
    struct PlaneData;
    class Viewport;
};

struct DocumentData;

namespace ObjEdit { class cObjEdit; }

class cBankLogic;

class cBankTile;

class cBankImageSet;

class cBankSound;

class cBankAni;

class cBankMeta;

class cBankPalettes;

class cDataController;

class cMDI;

class cTabMDI {
public:
    cMDI* hMDI;
    int index;
    DocumentData *dd;
    bool bFocused, bSelected, bCloseFocused;
    float fTimer, fCloseTimer;

    static int MaxTabWidth;

    cTabMDI();

    ~cTabMDI();

    void Update();

    int GetWidth();

    int Render(int x, int y, bool bdisabled, bool bselected);

    void RenderSeparator(int x, int y, bool right = false);

    static void RenderBG(int x, int y, int w, int st, bool bfirst, bool bclosed);
};

#define GUIDE_HORIZONTAL 1
#define GUIDE_VERTICAL   0
struct stGuideLine {
    int iPos;
    bool bOrient;
};

struct stLocation {
    std::string Name;
    unsigned int X;
    unsigned int Y;
    WWD::Object *Object = NULL;
};

class DocumentAssetLoading;

class cRoomScene;

struct DocumentData {
    DocumentAssetLoading* assetLoading = nullptr;
    cBankImageSet *hSprBank = nullptr;
    cBankSound *hSndBank = nullptr;
    cBankAni *hAniBank = nullptr;
    cBankTile *hTilesBank = nullptr;
    cBankLogic *hCustomLogicBank = nullptr;
    cBankMeta* hMetaBank = nullptr;
    cBankPalettes* hPalettesBank;
    cDataController *hDataCtrl = nullptr;

    cTabMDI *hTab;
    State::Viewport *hViewport = nullptr;
    int iViewportWidth = 0;
    int iViewportHeight = 0;
    // place of the map on the desktop
    bool bInMainWindow = true; // or in a window of its own, dragged out of it
    bool bShown = false; // not behind another tab or minimized
    float fViewportX = 0.0f;
    float fViewportY = 0.0f;
    int iTilesOnScreen = 0;
    int iObjectsOnScreen = 0;
    bool bImGuiOpen = true;
    bool bTakeFocus = false; // the window of the map gets the focus, which also shows its tab
    bool bImGuiDocked = false;
    unsigned int iWindowId = 0;

    WWD::Parser *hParser;
    std::shared_ptr<cRoomScene> scene; // made when it's first drawn
    char *szFileName;
    std::vector<State::PlaneData *> hPlaneData;
    WWD::Object *hStartingPosObj;
    float fCamX, fCamY;
    int iSelectedPlane;
    bool bKeepView = false; // the camera, zoom and plane were set before the map was loaded
    bool bSaved;
    std::vector<WWD::Object *> vObjectsPicked;
    float fZoom;
    int iTileSelectX1, iTileSelectY1, iTileSelectX2, iTileSelectY2;
    int iTilePicked[TILE_INVENTORY_SLOTS] = {-3, -3, -3, -3, -3, -3, -3, -3};
    int iTileSlot = 0;
    cLastTwo<std::pair<int, int>> lastTiles; // the slot and the tile in it

    // Easy edit hidden while another map is active.
    struct ObjectEdit {
        ObjEdit::cObjEdit *editor = nullptr;
        bool creating = false;
        WWD::Object *created = nullptr;
    } objectEdit;

    cUndoManager *hUndoMgr = nullptr;
    // The next document takes them over when it shows the same map, see cMDI::Reopen.
    std::shared_ptr<cMapVersions> versions;
    size_t iVersion = 0; // that becomes active together with this document
    std::string strVersionLabel; // and whether it was made by opening a room, when it's a new one
    bool bRoomOpened = false;
    bool bKeepParser = false; // the parser and its history stay in the versions when the document is deleted

    //meta
    std::vector<stGuideLine> vGuides;
    std::vector<stLocation> vFavLocations;
    std::vector<cOwnObject> vOwnObjects;
    int iWapMapBuild, iMapBuild;
    std::string strWapMapVersion, strMapVersion, strMapDescription;
};

class cMDI : public gcn::ActionListener {
private:
    std::set<WWD::Parser *> m_vhAutoFixedMaps;
    std::vector<DocumentData *> m_vhDoc;
    std::vector<std::string> vstrRecentlyClosed;
    int m_iActiveDoc, m_iLastActiveDoc, m_iContextMenuFocusedDoc;
    int m_iRenderingDoc = -1;
    DocumentData *m_pRequestedActiveDoc = nullptr;
    DocumentData *m_pRequestedCloseDoc = nullptr;
    DocumentData *m_pContextDoc = nullptr;
    DocumentData *m_pContextActionDoc = nullptr;
    SHR::Context *m_pContextAction = nullptr;
    int m_iContextActionId = -1;
    DocumentData *m_pNavigationDoc = nullptr;
    float m_fNavigationX = 0, m_fNavigationY = 0;
    DocumentData *m_pGuideDragDoc = nullptr;
    bool m_bGuideHorizontal = false;
    DocumentData *m_pGuideActionDoc = nullptr;
    stGuideLine m_guideAction{};
    DocumentData *m_pMapHoveredDoc = nullptr;
    DocumentData *m_pMapCapturedDoc = nullptr;
    float m_fMapInputOriginX = 0.0f;
    float m_fMapInputOriginY = 0.0f;
    float m_fMapCaptureOriginX = 0.0f;
    float m_fMapCaptureOriginY = 0.0f;
    unsigned int m_iMapInputViewportId = 0;
    unsigned int m_iMapCaptureViewportId = 0;
    unsigned int m_iPendingMapMouseDown = 0;
    int m_iPendingMapWheel = 0;
    float m_fMapWheelRemainder = 0.0f;
    bool m_bMapInputRouted = false;
    float m_fRoutedMouseX = 0.0f;
    float m_fRoutedMouseY = 0.0f;
#ifdef WAPMAP_ENABLE_IMGUI
    // A window outside of the main one, with a map or a few docked together.
    struct FloatingWindow {
        bool maximized = false;
        ImVec2 position;
        ImVec2 size;
        int frame = 0;
    };
    std::map<ImGuiID, FloatingWindow> m_vFloating;
    int m_iMainWindowOnTop = 0; // for how many frames
    bool NeedsMainWindowOnTop(bool interactive) const;
    const DocumentData *m_pQuestionDoc = nullptr; // the one that is asked about
    const DocumentData *m_pDialogDoc = nullptr;   // the one used before the dialog; none means the main window
    const ImGuiViewport *m_pRaisedForDialog = nullptr;
    ImGuiViewport *GetMapViewport(const DocumentData *doc) const;
    void UpdateDialogPlace(bool interactive);
    void DrawFloatingFrame(ImGuiWindow *window, bool active, bool interactive, bool &open);
#endif
    int m_iMainViewportDockedDocCount = 0;
    bool bBlock;
    bool bUpdateCrashList;
    SHR::Context *hContext;
    SHR::Context *hContextClosed;
    int m_iPosY, m_iAddTabButtonOffset;
    bool bReloadingMap;

    using Opener = std::function<WWD::Parser *(WWD::CustomMetaSerializer *serializer)>;

    // Replaces the active document by what the function makes of its map. Unsaved changes stay unsaved. The history
    // starts again, unless "version" is given: a new one, or one from the list of versions.
    bool Reopen(const Opener &open, bool keepView, const cMapVersions::Version *version = nullptr);

    // Puts away the parser of the document that is about to be replaced by the next one.
    void ChangeVersion(DocumentData *previous, DocumentData *next);
    //float fAddTabTimer;

    void RebuildContext(bool bForceRebuildBase);
#ifdef WAPMAP_ENABLE_IMGUI
    void DrawDocumentNavigation(DocumentData* doc, ImVec2 origin, ImVec2 imageMin, ImVec2 imageSize, bool interactive);
#endif

    friend class cTabMDI;
public:
    cMDI();

    ~cMDI();

    void MarkAsAutoFixed(WWD::Parser * hParser) { m_vhAutoFixedMaps.insert(hParser); }

    DocumentData *AddDocument(DocumentData *dd);

    void SetActiveDoc(DocumentData *doc);

    void SetActiveDocIt(int it);

    DocumentData *GetDocByIt(int i) {
        if (i >= 0 && i < m_vhDoc.size()) return m_vhDoc[i];
        return NULL;
    };

    DocumentData *GetActiveDoc() {
        const int index = m_iRenderingDoc == -1 ? m_iActiveDoc : m_iRenderingDoc;
        if (index == -1) return NULL;
        return m_vhDoc[index];
    };

    int GetActiveDocIt() { return m_iActiveDoc; };

    void PrepareDocToSave(int i);

    bool IsAnyDocUnsaved();

    // Something typed into a properties window hasn't been written to the map yet.
    static bool HasUnappliedChanges(DocumentData *document);

    void DropObjectEdit(int i);

    void SaveCurrent();

    void ReportSaveError(const WWD::Exception &exc, const char *pszPath);

    static void UpdateWindowTitle(const char *pszFileName, bool bSaved);

    // longest beginning of the name that fits in maxWidth pixels together with "..." and the unsaved mark
    static std::string ShortenFileName(const std::string &name, int maxWidth, bool bSaved = true);

    bool CanBeClosed(int i);

    bool CloseDocByIt(int i);

    void DeleteDocByIt(int i);

    int GetDocsCount() { return m_vhDoc.size(); };

    void Think(bool bConsumed);

    void Render();

#ifdef WAPMAP_ENABLE_IMGUI
    void DrawImGuiViews(unsigned int dockspaceId);
    // The window of the map to show a dialog over, or null when it belongs to the main one.
    ImGuiViewport *GetDialogViewport() const;
    // Puts the next ImGui window in the middle of it.
    void PlaceDialog(float width, float height) const;
    void ProcessImGuiActions();
    void RouteImGuiInput();
    // The mouse position is given in the coordinates of a map, not of the main window.
    bool IsMapInputRouted() const { return m_bMapInputRouted; }

    // Moves the mouse to a point of the active map's view, whose left top corner is (0, 0).
    void MoveMouseToMap(float x, float y);
    bool HasDockedMainViewportDoc() const { return m_iMainViewportDockedDocCount > 0; }
    void RequestImGuiActiveDoc(DocumentData *doc) { m_pRequestedActiveDoc = doc; }
    void RequestImGuiCloseDoc(DocumentData *doc) { m_pRequestedCloseDoc = doc; }
    void BeginRenderingDoc(int index) { m_iRenderingDoc = index; }
    void EndRenderingDoc() { m_iRenderingDoc = -1; }
#endif

    bool IsDocumentSelectionBlocked() { return bBlock; };

    void BlockDocumentSelection(bool b) { bBlock = b; };

    void UpdateCrashList();

    void action(const gcn::ActionEvent &actionEvent);

    void SetY(int y) { m_iPosY = y; };

    SHR::Context *GetClosedContext() { return hContextClosed; };

    std::string& GetMostRecentlyClosedDoc() { return vstrRecentlyClosed[0]; }

    int GetCachedClosedDocsCount() { return vstrRecentlyClosed.size(); };

    void CloseAllDocs() { hContext->EmulateClickID(MDI_CONTEXT_CLOSEALL); };

    // Shows another room of the active document. Changes made in the current one stay.
    // False when it isn't going to be opened.
    bool OpenRoom(int room);

    // Goes to a state of the active document from before another room was opened or its levels changed, or after that.
    // "position" is one in the history of that version.
    bool GoToVersion(size_t version, size_t position);

    // Lets the active document use files of a level of the game other than its base one, or takes them away. Whatever
    // the map uses stays available.
    void SetLevelAvailable(int level, bool available);

    // Whether the game of the active document reads both WWDs and maps in the common format.
    bool CanChangeFormat();

    // Writes the active document in the other format and goes on with the new file, unless the document is about to be
    // closed. Asks first when a WWD can't hold something. False when it wasn't saved.
    bool SaveInOtherFormat(const std::string &path, bool closing);

    // For the tab: the file without its extension and, when there are many, the room.
    static std::string GetDocName(WWD::Parser &parser);

    static WWD::Parser *GetActiveParser();

    // Caption of a tool window that shows the active map; names the map when others are seen next to it.
    static std::string GetWindowCaption(const char *caption, int windowWidth);

    void UnlockMapReload() { bReloadingMap = 0; };

    void ReloadActiveDoc();

    void UpdateMaxTabSize();

    void BackToLastActive() { SetActiveDocIt(m_iLastActiveDoc); }

    bool IsDocAlreadyOpen(const std::string& path);
};

#endif
