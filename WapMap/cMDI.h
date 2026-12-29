#ifndef H_C_MDI
#define H_C_MDI

#include "../shared/cWWD.h"
#include "../shared/gcnWidgets/wContext.h"
#include <set>

#define MDI_CONTEXT_CLOSEEXCEPTACTIVE 1
#define MDI_CONTEXT_CLOSEALL          2
#define MDI_CONTEXT_PREVIOUSLYCLOSED  3
#define MDI_CONTEXT_RELOAD            4

#define TILE_INVENTORY_SLOTS 8

#define MENU_FILENAME_MAX_WIDTH 400

namespace State {
    struct PlaneData;
};

struct DocumentData;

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
    char Name[64] = {0};
    unsigned int X;
    unsigned int Y;
    WWD::Object *Object = NULL;
};

struct DocumentData {
    cBankImageSet *hSprBank;
    cBankSound *hSndBank;
    cBankAni *hAniBank;
    cBankTile *hTilesBank;
    cBankLogic *hCustomLogicBank;
    cBankMeta* hMetaBank;
    cBankPalettes* hPalettesBank;
    cDataController *hDataCtrl;

    cTabMDI *hTab;

    WWD::Parser *hParser;
    char *szFileName;
    std::vector<State::PlaneData *> hPlaneData;
    WWD::Object *hStartingPosObj;
    float fCamX, fCamY;
    float fPrevWarpX = 0.0f;
    float fPrevWarpY = 0.0f;
    int iSelectedPlane;
    bool bSaved;
    std::vector<WWD::Object *> vObjectsPicked;
    float fZoom;
    int iTileSelectX1, iTileSelectY1, iTileSelectX2, iTileSelectY2;
    int iTilePicked[TILE_INVENTORY_SLOTS] = {-3, -3, -3, -3, -3, -3, -3, -3};
    int iTileSlot = 0;
    int iBrushPicked = -1;

    //meta
    std::vector<stGuideLine> vGuides;
    std::vector<stLocation> vFavLocations;
    int iWapMapBuild, iMapBuild;
    std::string strWapMapVersion, strMapVersion, strMapDescription;
};

class cMDI : public gcn::ActionListener {
private:
    std::set<WWD::Parser *> m_vhAutoFixedMaps;
    std::vector<DocumentData *> m_vhDoc;
    std::vector<std::string> vstrRecentlyClosed;
    int m_iActiveDoc, m_iLastActiveDoc, m_iContextMenuFocusedDoc;
    bool bBlock;
    bool bUpdateCrashList;
    SHR::Context *hContext;
    SHR::Context *hContextClosed;
    int m_iPosY, m_iAddTabButtonOffset;
    bool bReloadingMap;
    //float fAddTabTimer;

    void RebuildContext(bool bForceRebuildBase);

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
        if (m_iActiveDoc == -1) return NULL;
        return m_vhDoc[m_iActiveDoc];
    };

    int GetActiveDocIt() { return m_iActiveDoc; };

    void PrepareDocToSave(int i);

    bool IsAnyDocUnsaved();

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

    bool IsDocumentSelectionBlocked() { return bBlock; };

    void BlockDocumentSelection(bool b) { bBlock = b; };

    void UpdateCrashList();

    void action(const gcn::ActionEvent &actionEvent);

    void SetY(int y) { m_iPosY = y; };

    SHR::Context *GetClosedContext() { return hContextClosed; };

    std::string& GetMostRecentlyClosedDoc() { return vstrRecentlyClosed[0]; }

    int GetCachedClosedDocsCount() { return vstrRecentlyClosed.size(); };

    void CloseAllDocs() { hContext->EmulateClickID(MDI_CONTEXT_CLOSEALL); };

    void UnlockMapReload() { bReloadingMap = 0; };

    void ReloadActiveDoc();

    void UpdateMaxTabSize();

    void BackToLastActive() { SetActiveDocIt(m_iLastActiveDoc); }

    bool IsDocAlreadyOpen(const std::string& path);
};

#endif
