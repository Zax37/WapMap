#include "editing_ww.h"
#include "../games/editor.h"
#include "loadmap.h"
#include "../globals.h"
#include "../version.h"
#include "../../shared/commonFunc.h"
#include "../langID.h"
#include "../returncodes.h"
#include "../cObjectUserData.h"
#include "dialog.h"
#include <cmath>
#include "../cAppMenu.h"
#include "../../shared/gcnWidgets/wComboButton.h"
#include "../../shared/gcnWidgets/wScrollArea.h"
#include "../cNativeController.h"
#include "../windows/tileBrowser.h"
#include "../windows/imgsetBrowser.h"
#include "../windows/options.h"
#include "../windows/about.h"
#include "../windows/tilePicker.h"
#include "../windows/brushPicker.h"
#include "../databanks/logics.h"
#include "../databanks/tiles.h"
#include "../databanks/imageSets.h"
#include "../cBrush.h"
#include "../platform/platform.h"
#include <cstdint>
#include <filesystem>
#include <cwchar>
#include <iterator>

// cuts the beginning of the path, so that the file name and extension stay visible
static std::string ShortenPath(std::string path, int maxWidth) {
    if (GV->fntMyriad16->GetStringWidth(path.c_str()) <= maxWidth) return path;

    const std::string prefix = "(...)";
    do {
        path.erase(0, 1);
    } while (!path.empty() && GV->fntMyriad16->GetStringWidth((prefix + path).c_str()) > maxWidth);
    return prefix + path;
}

// list boxes send action events only for clicks, this one passes selection made with the keyboard as well
class SelectionActionForwarder : public gcn::SelectionListener {
private:
    gcn::ActionListener *hTarget;
public:
    explicit SelectionActionForwarder(gcn::ActionListener *target) : hTarget(target) {}

    void valueChanged(const gcn::SelectionEvent &event) override {
        hTarget->action(gcn::ActionEvent(event.getSource(), "CLICK"));
    }
};

extern HGE *hge;

State::EditingWW::EditingWW() {
    hParser = NULL;

    fade_fAlpha = 255;
    fade_fTimer = 0;
    fade_iAction = 0;
    GV->editState = this;

    //fHomeBackButTimer = 0.0;
}

State::EditingWW::EditingWW(WWD::Parser *phParser) {
    hParser = phParser;
    GV->editState = this;
}

bool State::EditingWW::Opaque() {
    return true;
}

void State::EditingWW::ExpandLogicBrowser() {
    bLogicBrowserExpanded = true;

    SHR::Lab *labs[] = {labbrlLogicName, labbrlFilePath, labbrlFileSize, labbrlFileChecksum, labbrlFileModDate};
    int width = 0;
    for (auto lab : labs) {
        if (lab->getWidth() > width) {
            width = lab->getWidth();
        }
    }
    width += 10;

    int yOffset = 16;

    winLogicBrowser->setDimension(gcn::Rectangle(0, 0, 800, 225));
    GV->editState->winLogicBrowser->setPosition((hge->System_GetState(HGE_SCREENWIDTH) - GV->editState->winLogicBrowser->getWidth()) / 2,
                                                (hge->System_GetState(HGE_SCREENHEIGHT) - GV->editState->winLogicBrowser->getHeight()) / 2);
    winLogicBrowser->add(labbrlLogicName, 305, yOffset);
    winLogicBrowser->add(labbrlFilePath, 305, yOffset + 25);
    winLogicBrowser->add(labbrlFileSize, 305, yOffset + 50);
    winLogicBrowser->add(labbrlFileChecksum, 305, yOffset + 75);
    winLogicBrowser->add(labbrlFileModDate, 305, yOffset + 100);
    winLogicBrowser->add(labbrlLogicNameV, 305 + width, yOffset);
    winLogicBrowser->add(labbrlFilePathV, 305 + width, yOffset + 25);
    winLogicBrowser->add(labbrlFileSizeV, 305 + width, yOffset + 50);
    winLogicBrowser->add(labbrlFileChecksumV, 305 + width, yOffset + 75);
    winLogicBrowser->add(labbrlFileModDateV, 305 + width, yOffset + 100);
    winLogicBrowser->add(butbrlBrowseDir, 305, yOffset + 160);
    winLogicBrowser->add(butbrlEdit, 305, yOffset + 130);
    winLogicBrowser->add(butbrlRename, 305 + 248, yOffset + 130);
    winLogicBrowser->add(butbrlDelete, 305 + 248, yOffset + 160);
}

void State::EditingWW::FoldLogicBrowser() {
    bLogicBrowserExpanded = false;

    winLogicBrowser->remove(labbrlLogicName);
    winLogicBrowser->remove(labbrlFilePath);
    winLogicBrowser->remove(labbrlFileSize);
    winLogicBrowser->remove(labbrlFileChecksum);
    winLogicBrowser->remove(labbrlFileModDate);
    winLogicBrowser->remove(labbrlLogicNameV);
    winLogicBrowser->remove(labbrlFilePathV);
    winLogicBrowser->remove(labbrlFileSizeV);
    winLogicBrowser->remove(labbrlFileChecksumV);
    winLogicBrowser->remove(labbrlFileModDateV);
    winLogicBrowser->remove(butbrlBrowseDir);
    winLogicBrowser->remove(butbrlEdit);
    winLogicBrowser->remove(butbrlRename);
    winLogicBrowser->remove(butbrlDelete);

    winLogicBrowser->setDimension(gcn::Rectangle(0, 0, 300, 225));
    GV->editState->winLogicBrowser->setPosition((hge->System_GetState(HGE_SCREENWIDTH) - GV->editState->winLogicBrowser->getWidth()) / 2,
                                                (hge->System_GetState(HGE_SCREENHEIGHT) - GV->editState->winLogicBrowser->getHeight()) / 2);
}

void State::EditingWW::Init() {
#ifdef _WIN32
    hAU = GV->bAutoUpdate ? new cAutoUpdater() : nullptr;
#else
    hAU = nullptr; // releases only have the Windows version
#endif
    bWindowFocused = true;
    iManipulatedGuide = -1;
    bShowGuideLines = true;
    bEditObjDelete = false;
    bMaximized = GV->bStartMaximized;
    bDragWindow = false;

    for (auto& timer : fAppBarTimers)
        timer = 0.0f;

    fCameraMoveTimer = 0;
    iTileSelectX1 = iTileSelectX2 = iTileSelectY1 = iTileSelectY2 = -1;
    bDragSelection = false;
    iDragSelectionOrigX = iDragSelectionOrigY = 0;
    szObjSearchBuffer = NULL;
    btpDragDropMask = false;
    hTempAttrib = nullptr;
    lastbrushx = lastbrushy = 0;

    bShowObjCb = bShowTileCb = false;

    bDrawTileProperties = false;
    bConstRedraw = false;
    bExit = false;

    iMode = EWW_MODE_TILE;
    iActiveTool = EWW_TOOL_NONE;
    fZoom = 1.0f;
    fDestZoom = 1.0f;

    iTilePreviewX = iTilePreviewY = -1;

    FirstRun_data = 0;

    GV->Console->Print("~w~Creating viewport...");

    gui = new gcn::Gui();
    gui->setGraphics(GV->gcnGraphics);
    gui->setInput(GV->gcnInput);

    conMain = new SHR::Container();
    conMain->setOpaque(0);
    conMain->setDimension(
            gcn::Rectangle(0, 0, hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT)));

    vPort = new Viewport(this, 0, LAY_VIEWPORT_Y, hge->System_GetState(HGE_SCREENWIDTH) - 17,
                         hge->System_GetState(HGE_SCREENHEIGHT) - LAY_VIEWPORT_Y - LAY_STATUS_H - 17);
    hDefaultViewport = vPort;
    conMain->add(vPort->GetWidget(), vPort->GetX(), vPort->GetY());

    mainListener = new EditingWWMainListener(this);
    vp = new EditingWWvpCallback(this);

    conMain->addKeyListener(mainListener);
    conMain->addMouseListener(mainListener);

    MDI = new cMDI();
    hAppMenu = new cAppMenu();
    conMain->add(hAppMenu, 0, 0);

    hRulers = new cRulers();

    vpMain = new WIDG::Viewport(vp, VP_VIEWPORT);
    conMain->add(vpMain, 0, 0);

    conWriteID = new SHR::Container();
    conWriteID->setDimension(gcn::Rectangle(0, 0, 48, 20));
    conWriteID->setVisible(0);
    conWriteID->setOpaque(0);
    conMain->add(conWriteID, 200, 200);

    tfWriteID = new SHR::TextField();
    tfWriteID->setDimension(gcn::Rectangle(0, 0, 48, 20));
    tfWriteID->addActionListener(mainListener);
    tfWriteID->addFocusListener(mainListener);
    conWriteID->add(tfWriteID, 0, 0);

    cbutActiveMode = new SHR::ComboBut(GV->hGfxInterface);
    cbutActiveMode->addEntry(SHR::ComboButEntry(GV->sprIcons16[Icon16_ModeTile], GETL(Lang_ModeTile)));
    cbutActiveMode->addEntry(SHR::ComboButEntry(GV->sprIcons16[Icon16_ModeObject], GETL(Lang_ModeObject)));
    cbutActiveMode->addActionListener(mainListener);
    cbutActiveMode->adjustSize();
    conMain->add(cbutActiveMode, 5, LAY_MODEBAR_Y + 5);

    int modeMenuStartX = 10 + cbutActiveMode->getDimension().width;

    hmbTile = new cmmbTile(modeMenuStartX);
    hmbTile->SetVisible(false);
    hmbObject = new cmmbObject(modeMenuStartX);
    hmbObject->SetVisible(false);
    hmbActive = NULL;

    SetIconBarVisible(false);

    sliVer = new SHR::Slider(100);
    sliVer->setOrientation(SHR::Slider::VERTICAL);
    sliVer->setScaleStart(0);
    sliVer->addActionListener(mainListener);
    sliVer->setMarkerLength(40);
    sliVer->setStepLength(64);
    conMain->add(sliVer, 0, 0);

    sliHor = new SHR::Slider(100);
    sliHor->setOrientation(SHR::Slider::HORIZONTAL);
    sliHor->setScaleStart(0);
    sliHor->addActionListener(mainListener);
    sliHor->setMarkerLength(40);
    sliHor->setStepLength(64);
    conMain->add(sliHor, 0, 0);

    butMicroTileCB = new SHR::But(GV->hGfxInterface, GV->sprIcons16[Icon16_ModeTile]);
    butMicroTileCB->setDimension(gcn::Rectangle(0, 0, 26, 24));
    butMicroTileCB->addActionListener(mainListener);
    butMicroTileCB->SetTooltip(GETL2S("ClipboardPreview", "TileClipboard"));
    conMain->add(butMicroTileCB, 0, 0);

    butMicroObjectCB = new SHR::But(GV->hGfxInterface, GV->sprIcons16[Icon16_ModeObject]);
    butMicroObjectCB->setDimension(gcn::Rectangle(0, 0, 26, 24));
    butMicroObjectCB->addActionListener(mainListener);
    butMicroObjectCB->SetTooltip(GETL2S("ClipboardPreview", "ObjectClipboard"));
    conMain->add(butMicroObjectCB, 0, 0);

    butMicroCBPrev = new SHR::But(GV->hGfxInterface, GV->sprIcons16[Icon16_Left]);
    butMicroCBPrev->setDimension(gcn::Rectangle(0, 0, 26, 24));
    butMicroCBPrev->addActionListener(mainListener);
    conMain->add(butMicroCBPrev, 0, 0);

    butMicroCBNext = new SHR::But(GV->hGfxInterface, GV->sprIcons16[Icon16_Right]);
    butMicroCBNext->setDimension(gcn::Rectangle(0, 0, 26, 24));
    butMicroCBNext->addActionListener(mainListener);
    conMain->add(butMicroCBNext, 0, 0);

    sliZoom = new SHR::Slider(-5, 5);
    sliZoom->setDimension(gcn::Rectangle(0, 0, 150, 20));
    sliZoom->setStyle(SHR::Slider::POINTER);
    sliZoom->addActionListener(mainListener);
    for (int i = -5; i <= 5; i++)
        sliZoom->addKeyValue(i);
    conMain->add(sliZoom, 0, 0);

    /*conResizeLeft = new SHR::Container();
    conResizeLeft->setDimension(gcn::Rectangle(vPort->GetX(), vPort->GetY() + 40, 40, vPort->GetHeight() - 80));
    conResizeLeft->setVisible(0);
    conResizeLeft->setOpaque(0);
    conMain->add(conResizeLeft);
    conResizeRight = new SHR::Container();
    conResizeRight->setDimension(
            gcn::Rectangle(vPort->GetX() + vPort->GetWidth() - 40, vPort->GetY() + 40, 40, vPort->GetHeight() - 80));
    conResizeRight->setVisible(0);
    conResizeRight->setOpaque(0);
    conMain->add(conResizeRight);
    conResizeUp = new SHR::Container();
    conResizeUp->setDimension(gcn::Rectangle(vPort->GetX(), vPort->GetY(), vPort->GetWidth(), 40));
    conResizeUp->setVisible(0);
    conResizeUp->setOpaque(0);
    conMain->add(conResizeUp);
    conResizeDown = new SHR::Container();
    conResizeDown->setDimension(
            gcn::Rectangle(vPort->GetX(), vPort->GetY() + vPort->GetHeight() - 40, vPort->GetWidth(), 40));
    conResizeDown->setVisible(0);
    conResizeDown->setOpaque(0);
    conMain->add(conResizeDown);

    butExtLayerUL = MakeButton(4, 4, Icon_AddUpLeft, conResizeUp);
    butExtLayerUL->setFocusable(false);
    butExtLayerUR = MakeButton(vPort->GetWidth() - 36, 4, Icon_AddUpRight, conResizeUp);
    butExtLayerUR->setFocusable(false);
    butExtLayerDL = MakeButton(4, 4, Icon_AddDownLeft, conResizeDown);
    butExtLayerDL->setFocusable(false);
    butExtLayerDR = MakeButton(vPort->GetWidth() - 36, 4, Icon_AddDownRight, conResizeDown);
    butExtLayerDR->setFocusable(false);
    butExtLayerUp = MakeButton(vPort->GetWidth() / 2, 4, Icon_AddUp, conResizeUp);
    butExtLayerUp->setFocusable(false);
    butExtLayerDown = MakeButton(vPort->GetWidth() / 2, 4, Icon_AddDown, conResizeDown);
    butExtLayerDown->setFocusable(false);
    butExtLayerLeft = MakeButton(4, vPort->GetHeight() / 2 - 40 - 16, Icon_AddLeft, conResizeLeft);
    butExtLayerLeft->setFocusable(false);
    butExtLayerRight = MakeButton(4, vPort->GetHeight() / 2 - 40 - 16, Icon_AddRight, conResizeRight);
    butExtLayerRight->setFocusable(false);*/

    hNativeController = new cNativeController();
    hwinNewMap = new winNewMap();
    hwinOptions = new winOptions();
    hwinHotkeys = new winHotkeys();
    hwinTileBrowser = new winTileBrowser();
    hwinImageSetBrowser = new winImageSetBrowser();
    hwinAbout = new winAbout();
    hwinPaletteBrowser = new winPaletteBrowser();
    hwinGoToCoords = new winGoToCoords();
    hwinLocationsBrowser = new winLocationsBrowser();
    hwinTilePicker = new winTilePicker();
    hWindows.push_back(hwinNewMap);
    hWindows.push_back(hwinOptions);
    hWindows.push_back(hwinHotkeys);
    hWindows.push_back(hwinTileBrowser);
    hWindows.push_back(hwinImageSetBrowser);
    hWindows.push_back(hwinAbout);
    hWindows.push_back(hwinPaletteBrowser);
#ifdef WAPMAP_ENABLE_IMGUI
    hwinFillColor = new winFillColor();
    hWindows.push_back(hwinFillColor);
#endif
    hWindows.push_back(hwinGoToCoords);
    hWindows.push_back(hwinLocationsBrowser);
    hWindows.push_back(hwinTilePicker);
    hwinBrushPicker = new winBrushPicker();
    hWindows.push_back(hwinBrushPicker);
    hwinHistory = new winHistory();
    hWindows.push_back(hwinHistory);
    hwinRooms = new winRooms();
    hWindows.push_back(hwinRooms);
#ifdef WAPMAP_ENABLE_IMGUI
    hwinMapProperties = new winMapProperties();
    hWindows.push_back(hwinMapProperties);
    hwinPlaneProperties = new winPlaneProperties();
    hWindows.push_back(hwinPlaneProperties);
    hwinTileProperties = new winTileProperties();
    hWindows.push_back(hwinTileProperties);
    hwinMeasureOptions = new winMeasureOptions();
    hWindows.push_back(hwinMeasureOptions);
    hwinDuplicate = new winObjectToolOptions(true);
    hwinSpacing = new winObjectToolOptions(false);
    hWindows.push_back(hwinDuplicate);
    hWindows.push_back(hwinSpacing);
    hwinObjectBrush = new winObjectBrushOptions();
    hWindows.push_back(hwinObjectBrush);
    hwinObjectArea = new winObjectAreaOptions();
    hWindows.push_back(hwinObjectArea);
    hwinObjectSearch = new winObjectSearch();
    hWindows.push_back(hwinObjectSearch);
    hwinLogicBrowser = new ::winLogicBrowser();
    hWindows.push_back(hwinLogicBrowser);
    hwinMapShotOptions = new winMapShotOptions();
    hWindows.push_back(hwinMapShotOptions);
    hwinAnimationBrowser = new winMediaBrowser(false);
    hwinSoundBrowser = new winMediaBrowser(true);
    hWindows.push_back(hwinAnimationBrowser);
    hWindows.push_back(hwinSoundBrowser);
#endif

    for (auto & hWindow : hWindows) {
        SHR::Win *win = hWindow->GetWindow();
        if (win != 0) {
            conMain->add(win, hge->System_GetState(HGE_SCREENWIDTH) / 2 - win->getWidth() / 2,
                         hge->System_GetState(HGE_SCREENHEIGHT) / 2 - win->getHeight() / 2);
        }
    }

    wintpFillColor = new SHR::Win(&GV->gcnParts, GETL(Lang_FillColor));
    wintpFillColor->setDimension(gcn::Rectangle(0, 0, 194, 61));
    wintpFillColor->setMovable(1);
    wintpFillColor->setVisible(0);
    wintpFillColor->setClose(0);
    conMain->add(wintpFillColor, 350, vPort->GetY() + 291);

    vptpfcPalette = new WIDG::Viewport(vp, VP_FILLCOLOR);
    vptpfcPalette->setVisible(0);
    wintpFillColor->add(vptpfcPalette, 0, 0);

    buttpfcShow = new SHR::But(GV->hGfxInterface, GETL(Lang_SelectFill));
    buttpfcShow->setDimension(gcn::Rectangle(0, 0, 180, 33));
    buttpfcShow->addActionListener(mainListener);
    wintpFillColor->add(buttpfcShow, 5, 9);

    winSearchObj = new SHR::Win(&GV->gcnParts, GETL(Lang_SearchObject));
    winSearchObj->setDimension(gcn::Rectangle(0, 0, 450, 135));
    winSearchObj->setMovable(1);
    winSearchObj->setVisible(0);
    winSearchObj->setClose(1);
    conMain->add(winSearchObj, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 225,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 257);

    butObjSearchSelectAll = new SHR::But(GV->hGfxInterface, GETL2S("ObjectSearch", "SelectAll"));
    butObjSearchSelectAll->adjustSize();
    butObjSearchSelectAll->setHeight(33);
    butObjSearchSelectAll->addActionListener(mainListener);
    butObjSearchSelectAll->setVisible(0);
    winSearchObj->add(butObjSearchSelectAll, winSearchObj->getWidth() - butObjSearchSelectAll->getWidth() - 10, 65);

    cbObjSearchCaseSensitive = new SHR::CBox(GV->hGfxInterface, GETL2S("ObjectSearch", "CaseSensitive"));
    cbObjSearchCaseSensitive->adjustSize();
    cbObjSearchCaseSensitive->addActionListener(mainListener);
    winSearchObj->add(cbObjSearchCaseSensitive, 5, 65);

    labObjSearchResults = new SHR::Lab(GETL2S("ObjectSearch", "NoResults"));
    labObjSearchResults->adjustSize();
    labObjSearchResults->setVisible(0);
    winSearchObj->add(labObjSearchResults, 5, 85);

    labobjseaInfo = new SHR::Lab(GETL2S("ObjectSearch", "InputLabel"));
    labobjseaInfo->adjustSize();
    winSearchObj->add(labobjseaInfo, 5, 17);

    ddObjSearchTerm = new SHR::DropDown();
    ddObjSearchTerm->setListModel(new EditingWWlModel(this, LMODEL_SEARCHTERM));
    ddObjSearchTerm->setDimension(gcn::Rectangle(0, 0, winSearchObj->getWidth() - labobjseaInfo->getWidth() - 20, 20));
    ddObjSearchTerm->addActionListener(mainListener);
    ddObjSearchTerm->SetGfx(&GV->gcnParts);
    ddObjSearchTerm->adjustHeight();
    winSearchObj->add(ddObjSearchTerm, labobjseaInfo->getWidth() + 10, 14);

    butObjSearchSelect = new SHR::But(GV->hGfxInterface, GETL2S("ObjectSearch", "GoToObject"));
    butObjSearchSelect->adjustSize();

    vpobjseaRender = new WIDG::Viewport(vp, VP_OBJSEARCH);
    winSearchObj->add(vpobjseaRender, 0, 0);

    winobjseaName = new SHR::TextField("");
    winobjseaName->setDimension(gcn::Rectangle(0, 0, winSearchObj->getWidth() - 15, 20));
    winobjseaName->addActionListener(mainListener);
    winSearchObj->add(winobjseaName, 5, 40);

    sliSearchObj = new SHR::Slider(10);
    sliSearchObj->setOrientation(SHR::Slider::VERTICAL);
    sliSearchObj->setDimension(gcn::Rectangle(0, 0, 11, 423));
    sliSearchObj->setVisible(0);
    winSearchObj->add(sliSearchObj, 430, 105);

    winTileProp = new SHR::Win(&GV->gcnParts, GETL(Lang_TileProperties));
    winTileProp->setDimension(gcn::Rectangle(0, 0, 300, 350));
    winTileProp->setVisible(false);
    winTileProp->setMovable(true);
    winTileProp->setClose(true);
    conMain->add(winTileProp, 300, 300);
    buttpPrev = MakeButton(0, 9, Icon_Undo, winTileProp, true, true);
    buttpPrev->SetTooltip(GETL2("Tooltip", Lang_TT_TP_Previous));

    tftpTileID = new SHR::TextField("0");
    tftpTileID->setDimension(gcn::Rectangle(0, 0, 100, 20));
    tftpTileID->addActionListener(mainListener);
    winTileProp->add(tftpTileID, 100, 15);

    buttpNext = MakeButton(264, 9, Icon_Redo, winTileProp, 1, 1);
    buttpNext->SetTooltip(GETL2("Tooltip", Lang_TT_TP_Next));

    tftpW = new SHR::TextField("0");
    tftpW->setDimension(gcn::Rectangle(0, 0, 35, 20));
    tftpW->SetNumerical(1, 0);
    tftpW->setMaxLength(4);
    tftpW->addActionListener(mainListener);
    winTileProp->add(tftpW, 220, 48);

    tftpH = new SHR::TextField("0");
    tftpH->setDimension(gcn::Rectangle(0, 0, 35, 20));
    tftpH->addActionListener(mainListener);
    tftpH->SetNumerical(1, 0);
    tftpH->setMaxLength(4);
    winTileProp->add(tftpH, 220, 73);

    buttpZoom = MakeButton(264, 60, Icon_Zoom, winTileProp, 1, 1);
    buttpZoom->SetTooltip(GETL2("Tooltip", Lang_TT_TP_Zoom));
    buttpShow = MakeButton(264, 100, Icon_Eye, winTileProp, 1, 1);
    buttpShow->SetTooltip(GETL2("Tooltip", Lang_TT_TP_Preview));
    //buttpPipette = MakeButton(265, 115, Icon_Pipette, winTileProp, 0);
    //buttpPipette->SetTooltip(GETL2("Tooltip", Lang_TT_TP_Pipette));
    buttpApply = MakeButton(264, 140, Icon_Apply, winTileProp, 1, 1);
    buttpApply->SetTooltip(GETL2("Tooltip", Lang_TT_TP_Apply));

    rbtpSingle = new SHR::RadBut(GV->hGfxInterface, GETL(Lang_AttribSingle), "atribtype");
    rbtpSingle->adjustSize();
    rbtpSingle->addActionListener(mainListener);
    winTileProp->add(rbtpSingle, 145, 120);
    rbtpDouble = new SHR::RadBut(GV->hGfxInterface, GETL(Lang_AttribDouble), "atribtype");
    rbtpDouble->adjustSize();
    rbtpDouble->addActionListener(mainListener);
    winTileProp->add(rbtpDouble, 145, 140);
    rbtpMask = new SHR::RadBut(GV->hGfxInterface, GETL(Lang_Mask), "atribtype");
    rbtpMask->adjustSize();
    rbtpMask->addActionListener(mainListener);
    winTileProp->add(rbtpMask, 145, 160);

    for (int i = 0; i < 5; i++) {
        rbtpIn[i] = new SHR::RadBut(GV->hGfxInterface, "", "atribinside");
        rbtpIn[i]->addActionListener(mainListener);
        rbtpIn[i]->adjustSize();
        rbtpOut[i] = new SHR::RadBut(GV->hGfxInterface, "", "atriboutside");
        rbtpOut[i]->addActionListener(mainListener);
        rbtpOut[i]->adjustSize();
    }
    for (int i = 0; i < 2; i++) {
        winTileProp->add(rbtpIn[i], 107 + i * 100, 192);
    }
    for (int i = 2; i < 5; i++) {
        winTileProp->add(rbtpIn[i], 7 + (i - 2) * 100, 222);
    }

    for (int i = 0; i < 2; i++) {
        winTileProp->add(rbtpOut[i], 107 + i * 100, 252);
    }
    for (int i = 2; i < 5; i++) {
        winTileProp->add(rbtpOut[i], 7 + (i - 2) * 100, 282);
    }

    tftpX1 = new SHR::TextField("0");
    tftpX1->setDimension(gcn::Rectangle(0, 0, 35, 20));
    tftpX1->SetNumerical(1, 0);
    tftpX1->addActionListener(mainListener);
    winTileProp->add(tftpX1, 110, 310);
    tftpY1 = new SHR::TextField("0");
    tftpY1->setDimension(gcn::Rectangle(0, 0, 35, 20));
    tftpY1->SetNumerical(1, 0);
    tftpY1->addActionListener(mainListener);
    winTileProp->add(tftpY1, 160, 310);
    tftpX2 = new SHR::TextField("0");
    tftpX2->setDimension(gcn::Rectangle(0, 0, 35, 20));
    tftpX2->SetNumerical(1, 0);
    tftpX2->addActionListener(mainListener);
    winTileProp->add(tftpX2, 210, 310);
    tftpY2 = new SHR::TextField("0");
    tftpY2->setDimension(gcn::Rectangle(0, 0, 35, 20));
    tftpY2->SetNumerical(1, 0);
    tftpY2->addActionListener(mainListener);
    winTileProp->add(tftpY2, 260, 310);

    itpSelectedTile = -1;
    vpTileProp = new WIDG::Viewport(vp, VP_TILEPROP);
    winTileProp->add(vpTileProp, 0, 0);

    wintoolSelArea = new SHR::Win(&GV->gcnParts, GETL2S("ObjProp", "SelVals"));
    wintoolSelArea->setDimension(gcn::Rectangle(0, 0, 340, 165));
    wintoolSelArea->setShow(false);
    wintoolSelArea->setClose(true);
    wintoolSelArea->addActionListener(mainListener);
    conMain->add(wintoolSelArea, vPort->GetX(), vPort->GetY() + vPort->GetHeight() - 125);

    char label[200];
    sprintf(label, "~w~X1: ~y~0~w~, Y1: ~y~0~w~, X2: ~y~0~w~, Y2: ~y~0~w~");
    labtoolSelAreaValues = new SHR::Lab(label);
    labtoolSelAreaValues->adjustSize();
    wintoolSelArea->add(labtoolSelAreaValues, 7, 13);

    buttoolSelAreaPickMinX = new SHR::But(GV->hGfxInterface, GETL2S("ObjProp", "PickX1"));
    buttoolSelAreaPickMinX->setDimension(gcn::Rectangle(0, 0, 160, 33));
    buttoolSelAreaPickMinX->addActionListener(mainListener);
    wintoolSelArea->add(buttoolSelAreaPickMinX, 5, 35);
    buttoolSelAreaPickMinY = new SHR::But(GV->hGfxInterface, GETL2S("ObjProp", "PickY1"));
    buttoolSelAreaPickMinY->setDimension(gcn::Rectangle(0, 0, 160, 33));
    buttoolSelAreaPickMinY->addActionListener(mainListener);
    wintoolSelArea->add(buttoolSelAreaPickMinY, 5, 70);
    buttoolSelAreaPickMaxX = new SHR::But(GV->hGfxInterface, GETL2S("ObjProp", "PickX2"));
    buttoolSelAreaPickMaxX->setDimension(gcn::Rectangle(0, 0, 160, 33));
    buttoolSelAreaPickMaxX->addActionListener(mainListener);
    wintoolSelArea->add(buttoolSelAreaPickMaxX, 170, 35);
    buttoolSelAreaPickMaxY = new SHR::But(GV->hGfxInterface, GETL2S("ObjProp", "PickY2"));
    buttoolSelAreaPickMaxY->setDimension(gcn::Rectangle(0, 0, 160, 33));
    buttoolSelAreaPickMaxY->addActionListener(mainListener);
    wintoolSelArea->add(buttoolSelAreaPickMaxY, 170, 70);

    buttoolSelAreaAll = new SHR::But(GV->hGfxInterface, GETL2S("ObjProp", "PickByArea"));
    buttoolSelAreaAll->setDimension(gcn::Rectangle(0, 0, 160, 33));
    buttoolSelAreaAll->addActionListener(mainListener);
    wintoolSelArea->add(buttoolSelAreaAll, 5, 110);

    buttoolSelAreaOK = new SHR::But(GV->hGfxInterface, GETL2S("ObjProp", "Accept"));
    buttoolSelAreaOK->setDimension(gcn::Rectangle(0, 0, 160, 33));
    buttoolSelAreaOK->addActionListener(mainListener);
    wintoolSelArea->add(buttoolSelAreaOK, 170, 110);

    winMeasureOpt = new SHR::Win(&GV->gcnParts, GETL(Lang_MeasureOptions));
    winMeasureOpt->setDimension(gcn::Rectangle(0, 0, 300, 100));
    winMeasureOpt->setVisible(0);
    winMeasureOpt->addActionListener(mainListener);
    winMeasureOpt->setClose(1);
    conMain->add(winMeasureOpt, 0, 0);

    cbmeasAbsoluteDistance = new SHR::CBox(GV->hGfxInterface, GETL(Lang_ShowAbsoluteDistance));
    cbmeasAbsoluteDistance->adjustSize();
    winMeasureOpt->add(cbmeasAbsoluteDistance, 5, 15);

    butmeasClear = MakeButton(260, 15, Icon_X, winMeasureOpt);

    winObjectBrush = new SHR::Win(&GV->gcnParts, GETL(Lang_BrushProperties));
    winObjectBrush->setDimension(gcn::Rectangle(0, 0, 330, 165));
    winObjectBrush->setVisible(false);
    winObjectBrush->setClose(true);
    winObjectBrush->addActionListener(mainListener);
    conMain->add(winObjectBrush, 0, 0);

    char tmp[128];
    int offsetY = 18;

    cbobrUpdateRects = new SHR::CBox(GV->hGfxInterface, GETL2S("Tool_ObjectBrush", "UpdateRects"));
    cbobrUpdateRects->adjustSize();
    cbobrUpdateRects->setSelected(true);
    winObjectBrush->add(cbobrUpdateRects, 5, offsetY);

    offsetY += 25;

    labobrDispX = new SHR::Lab(GETL2S("Tool_ObjectBrush", "ScatterX"));
    labobrDispX->adjustSize();
    winObjectBrush->add(labobrDispX, 5, offsetY);

    tfobrDispX = new SHR::TextField("0");
    tfobrDispX->setDimension(gcn::Rectangle(0, 0, 50, 20));
    tfobrDispX->SetNumerical(1, 0);
    winObjectBrush->add(tfobrDispX, labobrDispX->getWidth() + 15, offsetY - 2);

    labobrDispY = new SHR::Lab(GETL2S("Tool_ObjectBrush", "ScatterY"));
    labobrDispY->adjustSize();
    winObjectBrush->add(labobrDispY, tfobrDispX->getX() + tfobrDispX->getWidth() + 13, offsetY);

    tfobrDispY = new SHR::TextField("0");
    tfobrDispY->setDimension(gcn::Rectangle(0, 0, 50, 20));
    tfobrDispY->SetNumerical(1, 0);
    winObjectBrush->add(tfobrDispY, labobrDispY->getX() + labobrDispY->getWidth() + 13, offsetY - 2);

    offsetY += 25;

    cbobrApplyScatterSeparately = new SHR::CBox(GV->hGfxInterface, GETL2S("Tool_ObjectBrush", "ScatterSeparately"));
    cbobrApplyScatterSeparately->adjustSize();
    winObjectBrush->add(cbobrApplyScatterSeparately, 5, offsetY);

    offsetY += 25;

    sprintf(tmp, "%s: 64px", GETL(Lang_BrushInterval));
    labobrDistance = new SHR::Lab(tmp);
    labobrDistance->adjustSize();
    winObjectBrush->add(labobrDistance, 5, offsetY);

    offsetY += 25;

    sliobrDistance = new SHR::Slider(SHR::Slider::HORIZONTAL);
    sliobrDistance->setScale(10.0f, 700.0f);
    sliobrDistance->setDimension(gcn::Rectangle(0, 0, 315, 16));
    sliobrDistance->setValue(64.0f);
    sliobrDistance->addActionListener(mainListener);
    sliobrDistance->setMarkerLength(45);
    winObjectBrush->add(sliobrDistance, 5, offsetY);

    winSpacing = new SHR::Win(&GV->gcnParts, GETL2S("WinSpacing", "WinCaption"));
    winSpacing->setDimension(gcn::Rectangle(0, 0, 250, 100));
    winSpacing->setVisible(0);
    winSpacing->setClose(1);
    winSpacing->addActionListener(mainListener);
    conMain->add(winSpacing, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 100,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 50);

    labspacingDistance = new SHR::Lab(GETL2S("WinSpacing", "Distance"));
    labspacingDistance->adjustSize();
    winSpacing->add(labspacingDistance, 5, 17);

    tfspacingDistance = new SHR::TextField("0");
    tfspacingDistance->setDimension(gcn::Rectangle(0, 0, 100, 20));
    tfspacingDistance->SetNumerical(1, 1);
    winSpacing->add(tfspacingDistance, 115, 15);

    butspacingOK = new SHR::But(GV->hGfxInterface, GETL(Lang_OK));
    butspacingOK->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butspacingOK->addActionListener(mainListener);
    winSpacing->add(butspacingOK, 75, 40);

    winCamera = new SHR::Win(&GV->gcnParts, GETL(Lang_Camera));
    winCamera->setDimension(gcn::Rectangle(0, 0, 200, 200));
    winCamera->setVisible(0);
    winCamera->setClose(1);
    conMain->add(winCamera, 300, 300);

    labcamCoordX = new SHR::Lab(GETL(Lang_LocationX));
    labcamCoordX->adjustSize();
    winCamera->add(labcamCoordX, 5, 75);

    tfcamSetToX = new SHR::TextField("0");
    tfcamSetToX->setDimension(gcn::Rectangle(0, 0, 75, 20));
    winCamera->add(tfcamSetToX, 115, 75);

    labcamCoordY = new SHR::Lab(GETL(Lang_LocationY));
    labcamCoordY->adjustSize();
    winCamera->add(labcamCoordY, 5, 110);

    tfcamSetToY = new SHR::TextField("0");
    tfcamSetToY->setDimension(gcn::Rectangle(0, 0, 75, 20));
    winCamera->add(tfcamSetToY, 115, 110);

    butcamSetTo = new SHR::But(GV->hGfxInterface, GETL(Lang_SetToCoords));
    butcamSetTo->setDimension(gcn::Rectangle(0, 0, 90, 33));
    butcamSetTo->addActionListener(mainListener);
    winCamera->add(butcamSetTo, 5, 145);

    butcamSetToSpawn = new SHR::But(GV->hGfxInterface, GETL(Lang_SetToSpawn));
    butcamSetToSpawn->setDimension(gcn::Rectangle(0, 0, 90, 33));
    butcamSetToSpawn->addActionListener(mainListener);
    winCamera->add(butcamSetToSpawn, 105, 145);

    winLogicBrowser = new SHR::Win(&GV->gcnParts, GETL2S("Win_LogicBrowser", "WinCaption"));
    winLogicBrowser->setDimension(gcn::Rectangle(0, 0, 300, 225));
    winLogicBrowser->setVisible(false);
    winLogicBrowser->setClose(true);
    winLogicBrowser->addActionListener(mainListener);
    conMain->add(winLogicBrowser, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 150,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 110);

    labbrlLogics = new SHR::Lab(GETL2S("Win_LogicBrowser", "SelectCustomLogic"));
    labbrlLogics->adjustSize();
    labbrlLogicName = new SHR::Lab(GETL2S("Win_LogicBrowser", "LogicName"));
    labbrlLogicName->adjustSize();
    labbrlFilePath = new SHR::Lab(GETL2S("Win_LogicBrowser", "FilePath"));
    labbrlFilePath->adjustSize();
    labbrlFileSize = new SHR::Lab(GETL2S("Win_LogicBrowser", "FileSize"));
    labbrlFileSize->adjustSize();
    labbrlFileChecksum = new SHR::Lab(GETL2S("Win_LogicBrowser", "FileChecksum"));
    labbrlFileChecksum->adjustSize();
    labbrlFileModDate = new SHR::Lab(GETL2S("Win_LogicBrowser", "ModDate"));
    labbrlFileModDate->adjustSize();

    labbrlLogicNameV = new SHR::Lab("");
    labbrlFilePathV = new SHR::Lab("");
    labbrlFileSizeV = new SHR::Lab("");
    labbrlFileChecksumV = new SHR::Lab("");
    labbrlFileModDateV = new SHR::Lab("");

    lbbrlLogicList = new SHR::ListBox(0);
    lbbrlLogicList->addActionListener(mainListener);
    lbbrlLogicList->setDimension(gcn::Rectangle(0, 0, 280, 130));

    winLogicBrowser->add(labbrlLogics, 8, 15);

    sabrlLogicList = new SHR::ScrollArea(lbbrlLogicList, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_AUTO);
    sabrlLogicList->setDimension(gcn::Rectangle(0, 0, 280, 130));
    winLogicBrowser->add(sabrlLogicList, 8, 40);

    butbrlNew = new SHR::But(GV->hGfxInterface, GETL2S("Win_LogicBrowser", "AddNew"));
	butbrlNew->setIcon(GV->sprIcons16[Icon16_Add]);
	butbrlNew->setDimension(gcn::Rectangle(0, 0, 280, 26));
	butbrlNew->addActionListener(mainListener);
	winLogicBrowser->add(butbrlNew, 8, 176);

    butbrlBrowseDir = new SHR::But(GV->hGfxInterface, GETL2S("Win_LogicBrowser", "BrowseDir"));
    butbrlBrowseDir->setIcon(GV->sprIcons16[Icon16_Open]);
    butbrlBrowseDir->setDimension(gcn::Rectangle(0, 0, 235, 26));
    butbrlBrowseDir->addActionListener(mainListener);

    butbrlEdit = new SHR::But(GV->hGfxInterface, GETL2S("Win_LogicBrowser", "Edit"));
    butbrlEdit->setIcon(GV->sprIcons16[Icon16_Pencil]);
    butbrlEdit->setDimension(gcn::Rectangle(0, 0, 235, 26));
    butbrlEdit->addActionListener(mainListener);

    butbrlRename = new SHR::But(GV->hGfxInterface, GETL2S("Win_LogicBrowser", "Rename"));
    butbrlRename->setIcon(GV->sprIcons16[Icon16_WriteID]);
    butbrlRename->setDimension(gcn::Rectangle(0, 0, 235, 26));
    butbrlRename->addActionListener(mainListener);

    butbrlDelete = new SHR::But(GV->hGfxInterface, GETL2S("Win_LogicBrowser", "Delete"));
    butbrlDelete->setIcon(GV->sprIcons16[Icon16_Trash]);
    butbrlDelete->setDimension(gcn::Rectangle(0, 0, 235, 26));
    butbrlDelete->addActionListener(mainListener);

    winDB = new SHR::Win(&GV->gcnParts, GETL(Lang_Database));
    winDB->setDimension(gcn::Rectangle(0, 0, 800, 600));
    winDB->setVisible(0);
    winDB->setClose(1);
    conMain->add(winDB, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 400,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 300);


    condbTiles = new SHR::Container();
    condbTiles->setDimension(gcn::Rectangle(0, 0, 790, 570));
    condbImages = new SHR::Container();
    condbImages->setDimension(gcn::Rectangle(0, 0, 790, 570));
    condbAnims = new SHR::Container();
    condbAnims->setDimension(gcn::Rectangle(0, 0, 790, 570));
    condbSounds = new SHR::Container();
    condbSounds->setDimension(gcn::Rectangle(0, 0, 790, 570));

    tadbTabs = new SHR::TabbedArea();
    // tadbTabs->addTab(GETL2S("WinDatabase", "Tab_Tilesets"), condbTiles);
    // tadbTabs->addTab(GETL2S("WinDatabase", "Tab_Imagesets"), condbImages);
    tadbTabs->addTab(GETL2S("WinDatabase", "Tab_Anims"), condbAnims);
    tadbTabs->addTab(GETL2S("WinDatabase", "Tab_Sounds"), condbSounds);
    tadbTabs->setDimension(gcn::Rectangle(0, 0, 790, 570));

    winDB->add(tadbTabs, 5, 10);

    //database - imagesets
    dbAssetsImg = new SHR::ListBox(new EditingWWlModel(this, LMODEL_ASSETS));
    dbAssetsImg->setDimension(gcn::Rectangle(0, 0, 600, 200));
    dbAssetsImg->addActionListener(mainListener);

    labdbisSetChecksum = new SHR::Lab(GETL2S("WinDatabase", "SetChecksum"));
    labdbisSetChecksum->adjustSize();
    condbImages->add(labdbisSetChecksum, 5, 5);

    labdbisSetFileCount = new SHR::Lab("");
    labdbisSetFileCount->adjustSize();
    condbImages->add(labdbisSetFileCount, 5, 45);

    labdbisSetFileSize = new SHR::Lab("");
    labdbisSetFileSize->adjustSize();
    condbImages->add(labdbisSetFileSize, 5, 65);

    for (int i = 0; i < 3; i++) {
        wchar_t ident[64];
        swprintf(ident, std::size(ident), L"Show_%d", i + 1);
        rbdbisShow[i] = new SHR::RadBut(GV->hGfxInterface, GETL2SV("WinDatabase", ident), "db_is_show");
        rbdbisShow[i]->adjustSize();
        condbImages->add(rbdbisShow[i], 10 + i * 100, 520);
    }
    rbdbisShow[0]->setSelected(1);

    labdbisFileChecksum = new SHR::Lab(GETL2S("WinDatabase", "FileChecksum"));
    labdbisFileChecksum->adjustSize();
    condbImages->add(labdbisFileChecksum, 490, 5);

    labdbisFileIndex = new SHR::Lab(GETL2S("WinDatabase", "FileIndex"));
    labdbisFileIndex->adjustSize();
    condbImages->add(labdbisFileIndex, 490, 45);

    labdbisFrameID = new SHR::Lab(GETL2S("WinDatabase", "FileFrame"));
    labdbisFrameID->adjustSize();
    condbImages->add(labdbisFrameID, 490, 65);

    labdbisFileID = new SHR::Lab(GETL2S("WinDatabase", "FileID"));
    labdbisFileID->adjustSize();
    condbImages->add(labdbisFileID, 490, 85);

    labdbisFileSize = new SHR::Lab(GETL2S("WinDatabase", "FileSize"));
    labdbisFileSize->adjustSize();
    condbImages->add(labdbisFileSize, 490, 105);

    labdbisFileDim = new SHR::Lab(GETL2S("WinDatabase", "FileDim"));
    labdbisFileDim->adjustSize();
    condbImages->add(labdbisFileDim, 490, 125);

    labdbisFileOffset = new SHR::Lab(GETL2S("WinDatabase", "FileOffset"));
    labdbisFileOffset->adjustSize();
    condbImages->add(labdbisFileOffset, 490, 145);

    labdbisFileUserData = new SHR::Lab(GETL2S("WinDatabase", "FileUserData"));
    labdbisFileUserData->adjustSize();
    condbImages->add(labdbisFileUserData, 490, 165);

    sadbAssetsImg = new SHR::ScrollArea(dbAssetsImg, SHR::ScrollArea::SHOW_AUTO, SHR::ScrollArea::SHOW_ALWAYS);
    sadbAssetsImg->setDimension(gcn::Rectangle(0, 0, 300, 445));
    sadbAssetsImg->setOpaque(0);
    condbImages->add(sadbAssetsImg, 0, 90);

    dbFramesImg = new SHR::ListBox(new EditingWWlModel(this, LMODEL_ASSETFRAMES));
    dbFramesImg->setDimension(gcn::Rectangle(0, 0, 280, 200));

    sadbFramesImg = new SHR::ScrollArea(dbFramesImg, SHR::ScrollArea::SHOW_AUTO, SHR::ScrollArea::SHOW_ALWAYS);
    sadbFramesImg->setDimension(gcn::Rectangle(0, 0, 182, 206));
    sadbFramesImg->setOpaque(0);
    sadbFramesImg->setVisible(0);
    condbImages->add(sadbFramesImg, 302, 0);

    cbdbisBorder = new SHR::CBox(GV->hGfxInterface, GETL2S("WinDatabase", "Border"));
    cbdbisBorder->adjustSize();
    condbImages->add(cbdbisBorder, 305, 210);

    cbdbisOffsetBorder = new SHR::CBox(GV->hGfxInterface, GETL2S("WinDatabase", "OffsetBorder"));
    cbdbisOffsetBorder->adjustSize();
    condbImages->add(cbdbisOffsetBorder, 305 + 121, 210);

    cbdbisFlipX = new SHR::CBox(GV->hGfxInterface, GETL2S("WinDatabase", "FlipX"));
    cbdbisFlipX->adjustSize();
    condbImages->add(cbdbisFlipX, 305 + 121 * 2, 210);

    cbdbisFlipY = new SHR::CBox(GV->hGfxInterface, GETL2S("WinDatabase", "FlipY"));
    cbdbisFlipY->adjustSize();
    condbImages->add(cbdbisFlipY, 305 + 121 * 3, 210);

    vpDB = new WIDG::Viewport(vp, VP_DB);
    winDB->add(vpDB, 0, 0);

    //database - animations
    dbAssetsAni = new SHR::ListBox(new EditingWWlModel(this, LMODEL_ANIMATIONS));
    dbAssetsAni->setDimension(gcn::Rectangle(0, 0, 450, 200));
    dbAssetsAni->addSelectionListener(new SelectionActionForwarder(mainListener));

    sadbAssetsAni = new SHR::ScrollArea(dbAssetsAni, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_ALWAYS);
    sadbAssetsAni->setDimension(gcn::Rectangle(0, 0, 450, 135));
    sadbAssetsAni->setOpaque(0);
    condbAnims->add(sadbAssetsAni, 0, 0);

    dbFramesAni = new SHR::ListBox(new EditingWWlModel(this, LMODEL_ANIMFRAMES));
    dbFramesAni->setDimension(gcn::Rectangle(0, 0, 332, 200));

    sadbFramesAni = new SHR::ScrollArea(dbFramesAni, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_ALWAYS);
    sadbFramesAni->setDimension(gcn::Rectangle(0, 0, 332, 135));
    sadbFramesAni->setOpaque(0);
    sadbFramesAni->setVisible(0);
    condbAnims->add(sadbFramesAni, 455, 0);

    fdbAniTimer = 0;

    cbdbBorderAni = new SHR::CBox(GV->hGfxInterface, GETL(Lang_Border));
    cbdbBorderAni->adjustSize();
    condbAnims->add(cbdbBorderAni, 5, 140);

    cbdbAniAnimate = new SHR::CBox(GV->hGfxInterface, GETL(Lang_Animate));
    cbdbAniAnimate->adjustSize();
    condbAnims->add(cbdbAniAnimate, cbdbBorderAni->getWidth() + 10, 140);

    cbdbAniLoop = new SHR::CBox(GV->hGfxInterface, GETL2("WinDatabase", Lang_Db_Loop));
    cbdbAniLoop->adjustSize();
    condbAnims->add(cbdbAniLoop, cbdbAniAnimate->getX() + cbdbAniAnimate->getWidth() + 5, 140);

    cbdbFlip = new SHR::CBox(GV->hGfxInterface, GETL(Lang_Mirror));
    cbdbFlip->adjustSize();
    condbAnims->add(cbdbFlip, cbdbAniLoop->getX() + cbdbAniLoop->getWidth() + 5, 140);

    labdbAnimSpeed = new SHR::Lab(GETL2("WinDatabase", Lang_Db_AnimSpeed));
    labdbAnimSpeed->adjustSize();
    condbAnims->add(labdbAnimSpeed, 5, 160);

    //database - sounds
    dbAssetsSnd = new SHR::ListBox(new EditingWWlModel(this, LMODEL_SOUNDS_CLEAR));
    dbAssetsSnd->setDimension(gcn::Rectangle(0, 0, 300, 540));
    dbAssetsSnd->addActionListener(mainListener);

    sadbAssetsSnd = new SHR::ScrollArea(dbAssetsSnd, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_ALWAYS);
    sadbAssetsSnd->setDimension(gcn::Rectangle(0, 0, 300, 540));
    sadbAssetsSnd->setOpaque(0);
    condbSounds->add(sadbAssetsSnd, 0, 0);

    spdbSounds = new cSoundPlayer(condbSounds, 350, 230, NULL);

    vpDB = new WIDG::Viewport(vp, VP_DB);
    condbAnims->add(vpDB, 0, 0);

    {
        int x = labdbAnimSpeed->getX() + labdbAnimSpeed->getWidth() + 5;
        dddbAnimSpeed = new SHR::DropDown();
        dddbAnimSpeed->setListModel(new EditingWWlModel(this, LMODEL_ANIMSPEED));
        dddbAnimSpeed->setDimension(gcn::Rectangle(0, 0, cbdbAniLoop->getX() + cbdbAniLoop->getWidth() - x, 20));
        dddbAnimSpeed->SetGfx(&GV->gcnParts);
        dddbAnimSpeed->adjustHeight();
        dddbAnimSpeed->setSelected(3);
        condbAnims->add(dddbAnimSpeed, x, 160);
    }

    labdbAniImageSet = new SHR::Lab(GETL2("WinDatabase", Lang_Db_AniImageset));
    labdbAniImageSet->adjustSize();
    condbAnims->add(labdbAniImageSet, cbdbFlip->getX() + cbdbFlip->getWidth() + 50, 140);
    tfdbAniImageSet = new SHR::TextField();
    tfdbAniImageSet->adjustHeight();
    tfdbAniImageSet->setWidth(350);
    condbAnims->add(tfdbAniImageSet, labdbAniImageSet->getX() + labdbAniImageSet->getWidth() + 10, 140);

    winMapShot = new SHR::Win(&GV->gcnParts, GETL(Lang_MapShot));
    winMapShot->setDimension(gcn::Rectangle(0, 0, 500, 300));
    winMapShot->setVisible(0);
    winMapShot->setClose(1);
    conMain->add(winMapShot, 200, 200);

    tfmsSaveAs = new SHR::TextField();
    tfmsSaveAs->setDimension(gcn::Rectangle(0, 0, 348, 20));
    tfmsSaveAs->setText("");
    tfmsSaveAs->addActionListener(mainListener);
    winMapShot->add(tfmsSaveAs, 100, 15);

    butmsSaveAs = new SHR::But(GV->hGfxInterface, GV->sprIcons[Icon_Open]);
    butmsSaveAs->setDimension(gcn::Rectangle(0, 0, 32, 32));
    butmsSaveAs->addActionListener(mainListener);
    winMapShot->add(butmsSaveAs, 458, 9);

    butmsSave = new SHR::But(GV->hGfxInterface, GETL(Lang_Save));
    butmsSave->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butmsSave->addActionListener(mainListener);
    winMapShot->add(butmsSave, 390, 245);

    labmsSaveAs = new SHR::Lab(GETL(Lang_SaveAs));
    labmsSaveAs->adjustSize();
    winMapShot->add(labmsSaveAs, 5, 15);

    sprintf(tmp, "%s: 25.0%%", GETL(Lang_Scale));
    labmsScale = new SHR::Lab(tmp);
    labmsScale->adjustSize();
    winMapShot->add(labmsScale, 5, 47);

    slimsScale = new SHR::Slider();
    slimsScale->setOrientation(SHR::Slider::HORIZONTAL);
    slimsScale->setScaleStart(0.0f);
    slimsScale->setScaleEnd(100.0f);
    slimsScale->setDimension(gcn::Rectangle(0, 0, 390, 11));
    slimsScale->setValue(25.0f);
    slimsScale->setStyle(SHR::Slider::BALL);
    slimsScale->addActionListener(mainListener);
    winMapShot->add(slimsScale, 100, 50);

    labmsPlane = new SHR::Lab(GETL(Lang_Plane));
    labmsPlane->adjustSize();
    winMapShot->add(labmsPlane, 5, 75);

    ddmsPlane = new SHR::DropDown();
    ddmsPlane->setListModel(new EditingWWlModel(this, LMODEL_PLANES));
    ddmsPlane->setDimension(gcn::Rectangle(0, 0, 250, 20));
    ddmsPlane->addActionListener(mainListener);
    ddmsPlane->SetGfx(&GV->gcnParts);
    ddmsPlane->adjustHeight();
    ddmsPlane->disableScroll(1);
    if (hParser != NULL)
        ddmsPlane->setSelected(GetActivePlaneID());
    winMapShot->add(ddmsPlane, 100, 72);

    cbmsDrawObjects = new SHR::CBox(GV->hGfxInterface, GETL2("Mapshot", Lang_Ms_DrawObjects));
    cbmsDrawObjects->adjustSize();
    winMapShot->add(cbmsDrawObjects, 360, 72);

    cbmsOpenFileDirectory = new SHR::CBox(GV->hGfxInterface, GETL2S("Mapshot", "OpenFileDir"));
    cbmsOpenFileDirectory->adjustSize();
    cbmsOpenFileDirectory->setSelected(1);
    winMapShot->add(cbmsOpenFileDirectory, 5, 255);

    cpmsPicker = new cColorPicker(winMapShot, 5, 120, 0xFFFFFFFF);
    cpmsPicker->SetName(GETL2("Mapshot", Lang_Ms_BackgroundColor));

    labmsCompression = new SHR::Lab(GETL2("Mapshot", Lang_Ms_CompressionLevel));
    labmsCompression->adjustSize();
    labmsCompression->setVisible(0);
    winMapShot->add(labmsCompression, 260, 120);

    labmsCompDisc = new SHR::Lab("");
    labmsCompDisc->setDimension(gcn::Rectangle(0, 0, 230, 80));
    labmsCompDisc->setVisible(0);
    winMapShot->add(labmsCompDisc, 260, 160);

    slimsCompression = new SHR::Slider(0, 100);
    slimsCompression->setDimension(gcn::Rectangle(0, 0, 230, 20));
    slimsCompression->setVisible(0);
    slimsCompression->setStyle(SHR::Slider::POINTER);
    slimsCompression->addActionListener(mainListener);
    winMapShot->add(slimsCompression, 260, 145);

    if (hParser != NULL) {
        char tmp[128];
        sprintf(tmp, GETL(Lang_MapShotDimensions), int(GetActivePlane()->GetPlaneWidthPx() / 4.0f),
                int(GetActivePlane()->GetPlaneHeightPx() / 4.0f));
        labmsDimensions = new SHR::Lab(tmp);
    } else {
        labmsDimensions = new SHR::Lab("");
    }
    labmsDimensions->adjustSize();
    winMapShot->add(labmsDimensions, 5, 97);

    winpmMain = new SHR::Win(&GV->gcnParts, GETL2S("PlaneProperties", "Caption"));
    winpmMain->setDimension(gcn::Rectangle(0, 0, 220, 300));
    winpmMain->setVisible(false);
    winpmMain->setClose(true);
    conMain->add(winpmMain, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 112,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 162);

    lbpmPlanes = new SHR::ListBox(new EditingWWlModel(this, LMODEL_PLANESPROP));
    lbpmPlanes->setDimension(gcn::Rectangle(0, 0, 200, 235));
    lbpmPlanes->addActionListener(mainListener);
    lbpmPlanes->setOpaque(false);

    sapmPlanes = new SHR::ScrollArea(lbpmPlanes, SHR::ScrollArea::SHOW_NEVER,SHR::ScrollArea::SHOW_AUTO);
    sapmPlanes->setDimension(gcn::Rectangle(0, 0, 200, 235));
    winpmMain->add(sapmPlanes, 8, 40);

    labpmPlanes = new SHR::Lab(GETL2S("PlaneProperties", "SelectPlane"));
    labpmPlanes->adjustSize();
    winpmMain->add(labpmPlanes, 8, 16);

    labpmName = new SHR::Lab(GETL(Lang_Name));
    labpmName->adjustSize();
    winpmMain->add(labpmName, 230, 16);

    labpmTileSet = new SHR::Lab(GETL2S("PlaneProperties", "Tileset"));
    labpmTileSet->adjustSize();
    winpmMain->add(labpmTileSet, 230, 46);

    int labW = std::max(labpmName->getWidth(), labpmTileSet->getWidth());

    tfpmName = new SHR::TextField();
    tfpmName->setMaxLength(63);
    tfpmName->setDimension(gcn::Rectangle(0, 0, (520 - (240 + labW)) - 45, 20));
    winpmMain->add(tfpmName, 240 + labW, 15);

    ddpmTileSet = new SHR::DropDown();
    ddpmTileSet->setDimension(gcn::Rectangle(0, 0, (520 - (240 + labW)) - 45, 20));
    ddpmTileSet->SetGfx(&GV->gcnParts);
    ddpmTileSet->adjustHeight();

    winpmMain->add(ddpmTileSet, 240 + labW, 44);

    labpmOffset = new SHR::Lab(GETL2S("PlaneProperties", "Offset"));
    labpmOffset->adjustSize();
    //winpmMain->add(labpmOffset, 220, 75);

    labpmOffX = new SHR::Lab("X:");
    labpmOffX->adjustSize();
    //winpmMain->add(labpmOffX, 325, 75);
    labpmOffY = new SHR::Lab("Y:");
    labpmOffY->adjustSize();
    //winpmMain->add(labpmOffY, 410, 75);

    tfpmOffX = new SHR::TextField("");
    tfpmOffX->SetNumerical(1);
    tfpmOffX->setDimension(gcn::Rectangle(0, 0, 60, 20));
    //winpmMain->add(tfpmOffX, 345, 73);

    tfpmOffY = new SHR::TextField("");
    tfpmOffY->SetNumerical(1);
    tfpmOffY->setDimension(gcn::Rectangle(0, 0, 60, 20));
    //winpmMain->add(tfpmOffY, 430, 73);

    /*tbpmImagesets = new SHR::TextBox();
	tbpmImagesets->setFont(GV->gcnParts.gcnfntMyriad13);
	tbpmImagesets->setMinimalSize((525-(230+labpmImagesets->getWidth())-15)+3-35, 100);
	tbpmImagesets->setDimension(gcn::Rectangle(0, 0, 20, 20));

	sapmImagesets = new SHR::ScrollArea();
	sapmImagesets->setDimension(gcn::Rectangle(0, 0, (525-(230+labpmImagesets->getWidth()))-35, 100));
	sapmImagesets->setContent(tbpmImagesets);
	sapmImagesets->setVerticalScrollPolicy(SHR::ScrollArea::SHOW_ALWAYS);
	sapmImagesets->setOpaque(0);
	winpmMain->add(sapmImagesets, 230+labpmImagesets->getWidth(), 45);*/

    labpmPlaneSize = new SHR::Lab(GETL2S("PlaneProperties", "Size"));
    labpmPlaneSize->adjustSize();
    winpmMain->add(labpmPlaneSize, 230, 110);
    labpmAnchor = new SHR::Lab(GETL2S("PlaneProperties", "Anchor"));
    labpmAnchor->adjustSize();
    winpmMain->add(labpmAnchor, 525 - 96 - 48, 110);

    labpmWidth = new SHR::Lab(GETL2S("PlaneProperties", "Width"));
    labpmWidth->adjustSize();
    winpmMain->add(labpmWidth, 230, 141);
    labpmHeight = new SHR::Lab(GETL2S("PlaneProperties", "Height"));
    labpmHeight->adjustSize();
    winpmMain->add(labpmHeight, 230, 176);

    labW = std::max(labpmWidth->getWidth(), labpmHeight->getWidth());

    tfpmPlaneSizeX = new SHR::TextField("");
    tfpmPlaneSizeX->SetNumerical(1, 0);
    tfpmPlaneSizeX->setMaxLength(5);
    tfpmPlaneSizeX->setDimension(gcn::Rectangle(0, 0, 120 - labW, 20));
    tfpmPlaneSizeX->addActionListener(mainListener);
    winpmMain->add(tfpmPlaneSizeX, 240 + labW, 140);

    tfpmPlaneSizeY = new SHR::TextField("");
    tfpmPlaneSizeY->SetNumerical(1, 0);
    tfpmPlaneSizeY->setMaxLength(5);
    tfpmPlaneSizeY->setDimension(gcn::Rectangle(0, 0, 120 - labW, 20));
    tfpmPlaneSizeY->addActionListener(mainListener);
    winpmMain->add(tfpmPlaneSizeY, 240 + labW, 175);

    ipmAnchor = 5;
    ipmSizeX = ipmSizeY = -1;

#define OFFSET 19

    int offX = 525 - 96 - 48, offY = 140;

    butpmResUL = MakeButton(offX, offY, Icon16_UpLeft, winpmMain, 1, 1);
    butpmResU = MakeButton(offX + OFFSET, offY, Icon16_Up, winpmMain, 1, 1);
    butpmResUR = MakeButton(offX + 2 * OFFSET, offY, Icon16_UpRight, winpmMain, 1, 1);

    butpmResL = MakeButton(offX, offY + OFFSET, Icon16_Left, winpmMain, 1, 1);
    butpmResC = MakeButton(offX + OFFSET, offY + OFFSET, Icon16_Anchor, winpmMain, 1, 1);
    butpmResR = MakeButton(offX + 2 * OFFSET, offY + OFFSET, Icon16_Right, winpmMain, 1, 1);

    butpmResDL = MakeButton(offX, offY + 2 * OFFSET, Icon16_DownLeft, winpmMain, 1, 1);
    butpmResD = MakeButton(offX + OFFSET, offY + 2 * OFFSET, Icon16_Down, winpmMain, 1, 1);
    butpmResDR = MakeButton(offX + 2 * OFFSET, offY + 2 * OFFSET, Icon16_DownRight, winpmMain, 1, 1);

    labpmTileSize = new SHR::Lab(GETL2S("PlaneProperties", "TileDim"));
    labpmTileSize->adjustSize();
    winpmMain->add(labpmTileSize, 500, 17);

    labpmTileSize_x = new SHR::Lab("x");
    labpmTileSize_x->adjustSize();
    winpmMain->add(labpmTileSize_x, 676, 17);

    tfpmTileSizeX = new SHR::TextField("");
    tfpmTileSizeX->SetNumerical(1, 0);
    tfpmTileSizeX->setMaxLength(4);
    tfpmTileSizeX->setDimension(gcn::Rectangle(0, 0, 35, 20));
    winpmMain->add(tfpmTileSizeX, 636, 15);

    tfpmTileSizeY = new SHR::TextField("");
    tfpmTileSizeY->SetNumerical(1, 0);
    tfpmTileSizeY->setMaxLength(4);
    tfpmTileSizeY->setDimension(gcn::Rectangle(0, 0, 35, 20));
    winpmMain->add(tfpmTileSizeY, 689, 15);

    labpmMovement = new SHR::Lab(GETL2S("PlaneProperties", "Movement"));
    labpmMovement->adjustSize();
    winpmMain->add(labpmMovement, 500, 47);

    labpmMovX = new SHR::Lab("X:");
    labpmMovX->adjustSize();
    winpmMain->add(labpmMovX, 621, 47);
    labpmMovY = new SHR::Lab("Y:");
    labpmMovY->adjustSize();
    winpmMain->add(labpmMovY, 674, 47);

    tfpmMovX = new SHR::TextField("");
    tfpmMovX->SetNumerical(1);
    tfpmMovX->setDimension(gcn::Rectangle(0, 0, 35, 20));
    winpmMain->add(tfpmMovX, 636, 45);

    tfpmMovY = new SHR::TextField("");
    tfpmMovY->SetNumerical(1);
    tfpmMovY->setDimension(gcn::Rectangle(0, 0, 35, 20));
    winpmMain->add(tfpmMovY, 689, 45);

    labpmZCoord = new SHR::Lab(GETL2S("PlaneProperties", "ZCoord"));
    labpmZCoord->adjustSize();
    winpmMain->add(labpmZCoord, 500, 77);

    tfpmZCoord = new SHR::TextField();
    tfpmZCoord->SetNumerical(1);
    tfpmZCoord->setDimension(gcn::Rectangle(0, 0, 89, 20));
    winpmMain->add(tfpmZCoord, 636, 75);

    labpmFlags = new SHR::Lab(GETL2S("PlaneProperties", "Flags"));
    labpmFlags->adjustSize();
    winpmMain->add(labpmFlags, 500, 110);

    cbpmFlagMainPlane = new SHR::CBox(GV->hGfxInterface, GETL2S("PlaneProperties", "FlagMainPlane"));
    cbpmFlagMainPlane->adjustSize();
    winpmMain->add(cbpmFlagMainPlane, 500, 135);

    cbpmFlagNoDraw = new SHR::CBox(GV->hGfxInterface, GETL2S("PlaneProperties", "FlagNoDraw"));
    cbpmFlagNoDraw->adjustSize();
    winpmMain->add(cbpmFlagNoDraw, 500, 155);

    cbpmFlagWrapX = new SHR::CBox(GV->hGfxInterface, GETL2S("PlaneProperties", "FlagWrapX"));
    cbpmFlagWrapX->adjustSize();
    winpmMain->add(cbpmFlagWrapX, 500, 175);

    cbpmFlagWrapY = new SHR::CBox(GV->hGfxInterface, GETL2S("PlaneProperties", "FlagWrapY"));
    cbpmFlagWrapY->adjustSize();
    winpmMain->add(cbpmFlagWrapY, 500, 195);

    cbpmAutoTileSize = new SHR::CBox(GV->hGfxInterface, GETL2S("PlaneProperties", "FlagAutoTileSize"));
    cbpmAutoTileSize->adjustSize();
    winpmMain->add(cbpmAutoTileSize, 500, 215);

    butpmSave = new SHR::But(GV->hGfxInterface, GETL(Lang_Save));
    butpmSave->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butpmSave->addActionListener(mainListener);
    winpmMain->add(butpmSave, 500, 245);

    butpmDelete = new SHR::But(GV->hGfxInterface, GETL(Lang_Delete));
    butpmDelete->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butpmDelete->addActionListener(mainListener);
    winpmMain->add(butpmDelete, 610, 245);

    vppm = new WIDG::Viewport(vp, VP_PLANEPROPERTIES);
    winpmMain->add(vppm, 0, 0);

    winWorld = new SHR::Win(&GV->gcnParts, GETL(Lang_MapProperties));
    winWorld->setDimension(gcn::Rectangle(0, 0, 460, 290));
    winWorld->setVisible(false);
    winWorld->setClose(true);
    conMain->add(winWorld, hge->System_GetState(HGE_SCREENWIDTH) / 2 - winWorld->getWidth() / 2,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - winWorld->getHeight() / 2);

    labwpName = new SHR::Lab(GETL(Lang_Name));
    labwpName->adjustSize();
    winWorld->add(labwpName, 5, 15);

    labwpAuthor = new SHR::Lab(GETL(Lang_Author));
    labwpAuthor->adjustSize();
    winWorld->add(labwpAuthor, 5, 40); 

    labwpDate = new SHR::Lab(GETL(Lang_Date));
    labwpDate->adjustSize();
    winWorld->add(labwpDate, 5, 65);

    labwpREZ = new SHR::Lab(GETL(Lang_PathREZ));
    labwpREZ->adjustSize();
    winWorld->add(labwpREZ, 5, 100);

    labwpTiles = new SHR::Lab(GETL(Lang_PathTiles));
    labwpTiles->adjustSize();
    winWorld->add(labwpTiles, 5, 125);

    labwpPalette = new SHR::Lab(GETL(Lang_PathPAL));
    labwpPalette->adjustSize();
    winWorld->add(labwpPalette, 5, 150);

    labwpExe = new SHR::Lab(GETL(Lang_Exe));
    labwpExe->adjustSize();
    winWorld->add(labwpExe, 5, 175);

    tfwpName = new SHR::TextField("");
    tfwpName->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpName->setMaxLength(58);
    winWorld->add(tfwpName, 120, 15);

    tfwpAuthor = new SHR::TextField("");
    tfwpAuthor->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpAuthor->setMaxLength(63);
    winWorld->add(tfwpAuthor, 120, 40);

    tfwpDate = new SHR::TextField("");
    tfwpDate->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpDate->setEnabled(0);
    winWorld->add(tfwpDate, 120, 65);

    tfwpREZ = new SHR::TextField("");
    tfwpREZ->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpREZ->setMaxLength(255);
    winWorld->add(tfwpREZ, 120, 100);

    tfwpTiles = new SHR::TextField("");
    tfwpTiles->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpTiles->setMaxLength(127);
    winWorld->add(tfwpTiles, 120, 125);

    tfwpPalette = new SHR::TextField("");
    tfwpPalette->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpPalette->setMaxLength(127);
    winWorld->add(tfwpPalette, 120, 150);

    tfwpExe = new SHR::TextField("");
    tfwpExe->setDimension(gcn::Rectangle(0, 0, 330, 20));
    tfwpExe->setMaxLength(127);
    winWorld->add(tfwpExe, 120, 175);

    cbwpCompress = new SHR::CBox(GV->hGfxInterface, GETL(Lang_Compress));
    cbwpCompress->adjustSize();
    cbwpCompress->addActionListener(mainListener);
    winWorld->add(cbwpCompress, 5, 210);

    cbwpZCoord = new SHR::CBox(GV->hGfxInterface, GETL(Lang_ZCoord));
    cbwpZCoord->adjustSize();
    cbwpZCoord->addActionListener(mainListener);
    winWorld->add(cbwpZCoord, 250, 210);

    /*labwpMapBuild = new SHR::Lab(GETL2S("Win_MapProperties", "MapBuild"));
    labwpMapBuild->adjustSize();
    winWorld->add(labwpMapBuild, 400, 10);

    tfwpMapBuild = new SHR::TextField("");
    tfwpMapBuild->setDimension(gcn::Rectangle(0, 0, 240, 20));
    tfwpMapBuild->setEnabled(0);
    winWorld->add(tfwpMapBuild, 400 + 150, 10);

    labwpMapVersion = new SHR::Lab(GETL2S("Win_MapProperties", "MapVersion"));
    labwpMapVersion->adjustSize();
    winWorld->add(labwpMapVersion, 400, 35);

    tfwpMapVersion = new SHR::TextField("");
    tfwpMapVersion->setDimension(gcn::Rectangle(0, 0, 240, 20));
    winWorld->add(tfwpMapVersion, 400 + 150, 35);

    labwpWapVersion = new SHR::Lab(GETL2S("Win_MapProperties", "Editor"));
    labwpWapVersion->adjustSize();
    winWorld->add(labwpWapVersion, 400, 60);

    tfwpWapVersion = new SHR::TextField("");
    tfwpWapVersion->setDimension(gcn::Rectangle(0, 0, 240, 20));
    tfwpWapVersion->setEnabled(0);
    winWorld->add(tfwpWapVersion, 400 + 150, 60);

    labwpMapDescription = new SHR::Lab(GETL2S("Win_MapProperties", "Description"));
    labwpMapDescription->adjustSize();
    winWorld->add(labwpMapDescription, 400, 95);

    tbwpMapDescription = new SHR::TextBox("");
    tbwpMapDescription->setFont(GV->gcnParts.gcnfntMyriad13);
    tbwpMapDescription->setDimension(gcn::Rectangle(0, 0, 240, 5));
    tbwpMapDescription->setMinimalSize(240, 95);

    sawpMapDescription = new SHR::ScrollArea();
    sawpMapDescription->setContent(tbwpMapDescription);
    sawpMapDescription->setBackgroundColor(0x3c3c3c);
    sawpMapDescription->setDimension(gcn::Rectangle(0, 0, 240, 100));
    winWorld->add(sawpMapDescription, 400 + 150, 95);*/

    butwpSave = new SHR::But(GV->hGfxInterface, GETL(Lang_OK));
    butwpSave->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butwpSave->addActionListener(mainListener);

    butwpCancel = new SHR::But(GV->hGfxInterface, GETL(Lang_Cancel));
    butwpCancel->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butwpCancel->addActionListener(mainListener);

    winWorld->add(butwpSave, 240, 235);
    winWorld->add(butwpCancel, 350, 235);

    vpWorld = new WIDG::Viewport(vp, VP_WORLD);
    winWorld->add(vpWorld, 0, 0);

    winDuplicate = new SHR::Win(&GV->gcnParts, GETL(Lang_Duplicating));
    winDuplicate->setDimension(gcn::Rectangle(0, 0, 210, 170));
    winDuplicate->setVisible(0);
    winDuplicate->setClose(1);
    winDuplicate->addActionListener(mainListener);
    conMain->add(winDuplicate, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 105,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 100);

    offsetY = 16;

    labdTimes = new SHR::Lab(std::string(GETL(Lang_CopyXTimes)) + ':');
    labdTimes->adjustSize();
    winDuplicate->add(labdTimes, 5, offsetY + 1);

    tfdTimes = new SHR::TextField("1");
    tfdTimes->setDimension(gcn::Rectangle(0, 0, 75, 20));
    tfdTimes->SetNumerical(1, 0);
    tfdTimes->addActionListener(mainListener);
    winDuplicate->add(tfdTimes, 125, offsetY);

    offsetY += 25;

    labdOffsetX = new SHR::Lab(std::string(GETL(Lang_OffsetX)) + ':');
    labdOffsetX->adjustSize();
    labdOffsetX->addActionListener(mainListener);
    winDuplicate->add(labdOffsetX, 5, offsetY + 1);

    tfdOffsetX = new SHR::TextField("0");
    tfdOffsetX->setDimension(gcn::Rectangle(0, 0, 75, 20));
    tfdOffsetX->SetNumerical(1, 1);
    tfdOffsetX->addActionListener(mainListener);
    winDuplicate->add(tfdOffsetX, 125, offsetY);

    offsetY += 25;

    labdOffsetY = new SHR::Lab(std::string(GETL(Lang_OffsetY)) + ':');
    labdOffsetY->adjustSize();
    winDuplicate->add(labdOffsetY, 5, offsetY + 1);

    tfdOffsetY = new SHR::TextField("0");
    tfdOffsetY->setDimension(gcn::Rectangle(0, 0, 75, 20));
    tfdOffsetY->SetNumerical(1, 1);
    winDuplicate->add(tfdOffsetY, 125, offsetY);

    offsetY += 25;

    labdChangeZ = new SHR::Lab(std::string(GETL(Lang_OffsetZ)) + ':');
    labdChangeZ->adjustSize();
    winDuplicate->add(labdChangeZ, 5, offsetY + 1);

    tfdChangeZ = new SHR::TextField("0");
    tfdChangeZ->setDimension(gcn::Rectangle(0, 0, 75, 20));
    tfdChangeZ->SetNumerical(1, 1);
    winDuplicate->add(tfdChangeZ, 125, offsetY);

    offsetY += 30;

    butdOK = new SHR::But(GV->hGfxInterface, GETL(Lang_OK));
    butdOK->setDimension(gcn::Rectangle(0, 0, 75, 25));
    butdOK->addActionListener(mainListener);
    winDuplicate->add(butdOK, 68, offsetY);

    gui->setTop(conMain);

    dwBG = GV->colBaseDark;
    fCamX = fCamY = 0;
    cScrollOrientation = 2;
    bDragDropScroll = false;

    GV->Console->AddModifiableFloat("camx", &fCamX);
    GV->Console->AddModifiableFloat("camy", &fCamY);
    GV->Console->AddModifiableFloat("zoom", &fZoom);
    GV->Console->AddModifiableFloat("dzoom", &fDestZoom);
    GV->Console->AddModifiableBool("smoothz", &GV->bSmoothZoom);
    GV->Console->AddModifiableBool("redraw", &bConstRedraw);
    GV->Console->AddModifiableBool("drawprop", &bDrawTileProperties);

    conRecentFiles = new SHR::Container();
    conRecentFiles->setOpaque(false);
    labLoadLastOpened = new SHR::Lab(GETL2S("HomeScreen", "RecentDocs"));
    labLoadLastOpened->adjustSize();
    conRecentFiles->setDimension(gcn::Rectangle(0, 0, 200, 20));
    conRecentFiles->add(labLoadLastOpened, 0, 0);

    butCrashRetrieve = NULL;
    conCrashRetrieve = NULL;

    if (GV->szCmdLine[0] != '"') {
        FILE *f = fopen("runtime.tmp", "r");
        if (f) {
            GV->Console->Printf("~w~Crash registered while used last time. Recovering tabs.");
            fclose(f);
            std::ifstream ifs("runtime.tmp");
            std::string temp;
            int linesCount = 0;
            for (auto & line : szCrashRetrieve) {
                line = NULL;
            }
            while (getline(ifs, temp)) {
                if (temp.length()) {
                    if (linesCount < 10) {
                        sprCrashRetrieveIcon[linesCount] = Games::GetFileIcon(temp.c_str());
                        temp = ShortenPath(temp, 460 - 22); // container width without the icon
                        szCrashRetrieve[linesCount] = new char[strlen(temp.c_str()) + 1];
                        strcpy(szCrashRetrieve[linesCount], temp.c_str());
                    }
                    linesCount++;
                }
            }
            if (linesCount > 0) {
                conCrashRetrieve = new SHR::Container();
                conCrashRetrieve->setOpaque(false);
                conCrashRetrieve->setDimension(gcn::Rectangle(0, 0, 460, 25 + (linesCount > 10 ? 11 : linesCount) * 25 + 40));
                vpCrashRetrieve = new WIDG::Viewport(vp, VP_CRASHRETRIEVE);
                conCrashRetrieve->add(vpCrashRetrieve, 0, 0);
                butCrashRetrieve = new SHR::But(GV->hGfxInterface, GETL2S("WinCrashRetrieve", "Retrieve"));
                butCrashRetrieve->setDimension(gcn::Rectangle(0, 0, 100, 33));
                butCrashRetrieve->addActionListener(mainListener);
                conCrashRetrieve->add(butCrashRetrieve, 460 / 2 - 50, conCrashRetrieve->getHeight() - 20);
                if (linesCount > 10) {
                    char tmp[512];
                    sprintf(tmp, GETL2S("WinCrashRetrieve", "MoreTabs"), linesCount - 10);
                    szCrashRetrieveMore = new char[strlen(tmp) + 1];
                    strcpy(szCrashRetrieveMore, tmp);
                } else {
                    szCrashRetrieveMore = NULL;
                }
            }
        }
    }

    winWelcome = new SHR::Container();
    winWelcome->setOpaque(false);
    conMain->add(winWelcome, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 300, 0);

    vpws = new WIDG::Viewport(vp, VP_WELCOMESCREEN);
    winWelcome->add(vpws, 0, 0);

    static hgeSprite* icons[] = {
            GV->sprIcons16[Icon16_New],
            GV->sprIcons16[Icon16_Open],
            GV->sprIcons16[Icon16_Readme],
    };

    static const char* options[] = {
            GETL2S("HomeScreen", "New"),
            GETL2S("HomeScreen", "Open"),
            GETL2S("HomeScreen", "Changelog"),
    };

    for (int i = 0; i < WelcomeScreenOptions_Count; ++i) {
        welcomeScreenOptions[i] = new SHR::Link(options[i], icons[i]);
        welcomeScreenOptions[i]->adjustSize();
        welcomeScreenOptions[i]->addActionListener(mainListener);
        winWelcome->add(welcomeScreenOptions[i], 0, 95 + i * 25);
    }

    winWelcome->setVisible(GV->szCmdLine.empty());

    for (auto & link : lnkLastOpened) {
        link = NULL;
    }
    hMruList = new cMruList();
    MruListUpdated();
    hAppMenu->SyncMRU();

    if ((hMruList->IsValid() && hMruList->GetFilesCount() > 0) || conCrashRetrieve) {
        SHR::Container *conToAdd = (conCrashRetrieve ? conCrashRetrieve : conRecentFiles);

        winWelcome->add(conToAdd, 0, winWelcome->getHeight() + 50);
        winWelcome->setY(vPort->GetY() + vPort->GetHeight() / 2 - winWelcome->getHeight() / 2);
    }

    if (hMruList->IsValid() && hMruList->GetFilesCount() > 0) {
        char *n = SHR::GetFile(hMruList->GetRecentlyUsedFile(0));
        bool bDots = false;
        while (GV->fntMyriad16->GetStringWidth(n) > 140) {
            if (strlen(n) < 5) break;
            if (!bDots) {
                n[strlen(n) - 4] = '.';
                n[strlen(n) - 3] = '.';
                n[strlen(n) - 2] = '.';
                n[strlen(n) - 1] = '\0';
            } else {
                n[strlen(n) - 4] = '.';
                n[strlen(n) - 1] = '\0';
            }
            bDots = true;
        }
    }

    winWelcome->setY(vPort->GetY() + vPort->GetHeight() / 2 - winWelcome->getHeight() / 2);

    btpZoomTile = false;

    GV->Console->Printf("~w~Initing interface...");

    if (hParser != NULL) {
        SynchronizeWithParser();
    } else {
        iMode = EWW_MODE_NONE;
        InitEmpty();
    }

    GV->Console->Printf("~w~Creating context menu models...");

    conmodEditableObject = new SHR::ContextModel();
    conmodEditableObject->AddElement(OBJMENU_MOVE, GETL(Lang_Move), GV->sprIcons16[Icon16_Move]);
    conmodEditableObject->AddElement(OBJMENU_EDIT, GETL2S("Various", "ContextEdit"), GV->sprIcons16[Icon16_Edit]);
    conmodEditableObject->AddElement(OBJMENU_CUT, GETL(Lang_Cut), GV->sprIcons16[Icon16_Cut]);
    conmodEditableObject->AddElement(OBJMENU_COPY, GETL(Lang_Copy), GV->sprIcons16[Icon16_Copy]);
    conmodEditableObject->AddElement(OBJMENU_DELETE, GETL(Lang_Delete), GV->sprIcons16[Icon16_X]);
    //conmodObject->AddElement(OBJMENU_COPYTOCB, GETL(Lang_CopyToClipboard), GV->sprIcons16[Icon16_Export]);
    conmodEditableObject->AddElement(OBJMENU_DUPLICATE, GETL(Lang_Duplicate), GV->sprIcons16[Icon16_Star]);
    conmodEditableObject->AddElement(OBJMENU_USEASBRUSH, GETL(Lang_UseAsBrush), GV->sprIcons16[Icon16_Brush]);
    conmodEditableObject->AddElement(OBJMENU_ADDTOTOOLBAR, GETL2S("Various", "ContextAddToToolbar"),
                                     GV->sprIcons16[Icon16_Add]);
    conmodEditableObject->AddElement(OBJMENU_PROPERTIES, GETL(Lang_Properties), GV->sprIcons16[Icon16_Properties]);
    conmodEditableObject->AddElement(OBJMENU_FLAGS, GETL2S("Various", "ContextFlags"), GV->sprIcons16[Icon16_Flags]);
    conmodEditableObject->AddElement(OBJMENU_ZCOORD, GETL2S("Various", "ContextZCoord"), GV->sprIcons16[Icon16_ZCoord]);

    conmodObject = new SHR::ContextModel();
    conmodObject->AddElement(OBJMENU_MOVE, GETL(Lang_Move), GV->sprIcons16[Icon16_Move]);
    conmodObject->AddElement(OBJMENU_CUT, GETL(Lang_Cut), GV->sprIcons16[Icon16_Cut]);
    conmodObject->AddElement(OBJMENU_COPY, GETL(Lang_Copy), GV->sprIcons16[Icon16_Copy]);
    conmodObject->AddElement(OBJMENU_DELETE, GETL(Lang_Delete), GV->sprIcons16[Icon16_X]);
    //conmodObject->AddElement(OBJMENU_COPYTOCB, GETL(Lang_CopyToClipboard), GV->sprIcons16[Icon16_Export]);
    conmodObject->AddElement(OBJMENU_DUPLICATE, GETL(Lang_Duplicate), GV->sprIcons16[Icon16_Star]);
    conmodObject->AddElement(OBJMENU_USEASBRUSH, GETL(Lang_UseAsBrush), GV->sprIcons16[Icon16_Brush]);
    conmodObject->AddElement(OBJMENU_ADDTOTOOLBAR, GETL2S("Various", "ContextAddToToolbar"),
                             GV->sprIcons16[Icon16_Add]);
    conmodObject->AddElement(OBJMENU_PROPERTIES, GETL(Lang_Properties), GV->sprIcons16[Icon16_Properties]);
    conmodObject->AddElement(conmodEditableObject->GetElementByID(OBJMENU_FLAGS));
    conmodObject->AddElement(conmodEditableObject->GetElementByID(OBJMENU_ZCOORD));

    objmAlignContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objmAlignContext->AddElement(OBJMENU_ALIGN_HOR, GETL2S("Various", "ContextAlign_Hor"),
                                 GV->sprIcons16[Icon16_FlipX]);
    objmAlignContext->AddElement(OBJMENU_ALIGN_VERT, GETL2S("Various", "ContextAlign_Vert"),
                                 GV->sprIcons16[Icon16_FlipY]);
    objmAlignContext->adjustSize();
    objmAlignContext->hide();
    objmAlignContext->addActionListener(mainListener);
    conMain->add(objmAlignContext);

    objmFlipContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objmFlipContext->AddElement(OBJMENU_FLIP_X, GETL2S("Various", "ContextFlipX"),
                                 GV->sprIcons16[Icon16_Mirror]);
    objmFlipContext->AddElement(OBJMENU_FLIP_Y, GETL2S("Various", "ContextFlipY"),
                                 GV->sprIcons16[Icon16_Invert]);
    objmFlipContext->adjustSize();
    objmFlipContext->hide();
    objmFlipContext->addActionListener(mainListener);
    conMain->add(objmFlipContext);

    objmSpaceContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objmSpaceContext->AddElement(OBJMENU_SPACE_HOR, GETL2S("Various", "ContextSpaceHor"), GV->sprIcons16[Icon16_FlipX]);
    objmSpaceContext->AddElement(OBJMENU_SPACE_VERT, GETL2S("Various", "ContextSpaceVer"),
                                 GV->sprIcons16[Icon16_FlipY]);
    objmSpaceContext->adjustSize();
    objmSpaceContext->hide();
    objmSpaceContext->addActionListener(mainListener);
    conMain->add(objmSpaceContext);

    conmodObjectMultiple = new SHR::ContextModel();
    conmodObjectMultiple->AddElement(OBJMENU_MOVE, GETL(Lang_Move), GV->sprIcons16[Icon16_Move]);
    conmodObjectMultiple->AddElement(OBJMENU_CUT, GETL(Lang_Cut), GV->sprIcons16[Icon16_Cut]);
    conmodObjectMultiple->AddElement(OBJMENU_COPY, GETL(Lang_Copy), GV->sprIcons16[Icon16_Copy]);
    conmodObjectMultiple->AddElement(OBJMENU_DELETE, GETL(Lang_Delete), GV->sprIcons16[Icon16_X]);
    //conmodObjectMultiple->AddElement(OBJMENU_COPYTOCB, GETL(Lang_CopyToClipboard), GV->sprIcons16[Icon16_Export]);
    conmodObjectMultiple->AddElement(OBJMENU_DUPLICATE, GETL(Lang_Duplicate), GV->sprIcons16[Icon16_Star]);
    conmodObjectMultiple->AddElement(OBJMENU_USEASBRUSH, GETL(Lang_UseAsBrush), GV->sprIcons16[Icon16_Brush]);
    conmodObjectMultiple->AddElement(conmodEditableObject->GetElementByID(OBJMENU_FLAGS));
    conmodObjectMultiple->AddElement(conmodEditableObject->GetElementByID(OBJMENU_ZCOORD));
    conmodObjectMultiple->AddElement(OBJMENU_ALIGN, GETL2S("Various", "ContextAlign"), GV->sprIcons16[Icon16_Align]);
    conmodObjectMultiple->GetElementByID(OBJMENU_ALIGN)->SetCascade(objmAlignContext);
    conmodObjectMultiple->AddElement(OBJMENU_FLIP, GETL2S("Various", "ContextFlip"), GV->sprIcons16[Icon16_Flip]);
    conmodObjectMultiple->GetElementByID(OBJMENU_FLIP)->SetCascade(objmFlipContext);
    conmodObjectMultiple->AddElement(OBJMENU_SPACE, GETL2S("Various", "ContextSpace"), GV->sprIcons16[Icon16_FlipX]);
    conmodObjectMultiple->GetElementByID(OBJMENU_SPACE)->SetCascade(objmSpaceContext);

    conmodSpawnPoint = new SHR::ContextModel();
    conmodSpawnPoint->AddElement(OBJMENU_MOVE, GETL(Lang_Move), GV->sprIcons16[Icon16_Move]);
    conmodSpawnPoint->AddElement(OBJMENU_TESTFROMHERE, GETL2S("Various", "ContextTestFromHere"),
                            GV->sprIcons16[Icon16_Play]);

    //conmodUseAsBrush = new SHR::ContextModel();
    //conmodUseAsBrush->AddElement(OBJMENU_USEASBRUSH, GETL(Lang_UseAsBrush), GV->sprIcons16[Icon16_Brush]);
    
    conmodAtEmptyPaste = new SHR::ContextModel();
    conmodAtEmptyPaste->AddElement(OBJMENU_PASTE, GETL(Lang_Paste), GV->sprIcons16[Icon16_Paste]);
    conmodAtEmptyPaste->AddElement(OBJMENU_NEWOBJ, GETL(Lang_NewObjectCtx), GV->sprIcons16[Icon16_Star]);
    conmodAtEmptyPaste->AddElement(OBJMENU_SETSPAWNP, GETL(Lang_SetSpawnPoint), GV->sprIcons16[Icon16_Move]);
    conmodAtEmptyPaste->AddElement(OBJMENU_TESTFROMHERE, GETL2S("Various", "ContextTestFromHere"),
                                   GV->sprIcons16[Icon16_Play]);
    conmodAtEmptyPaste->AddElement(OBJMENU_ADDFAVLOC, GETL(Lang_AddFavLocation), GV->sprIcons16[Icon16_Add]);

    conmodAtEmpty = new SHR::ContextModel();
    conmodAtEmpty->AddElement(OBJMENU_NEWOBJ, GETL(Lang_NewObjectCtx), GV->sprIcons16[Icon16_Star]);
    conmodAtEmpty->AddElement(OBJMENU_SETSPAWNP, GETL(Lang_SetSpawnPoint), GV->sprIcons16[Icon16_Move]);
    conmodAtEmpty->AddElement(OBJMENU_TESTFROMHERE, GETL2S("Various", "ContextTestFromHere"),
                              GV->sprIcons16[Icon16_Play]);
    conmodAtEmpty->AddElement(OBJMENU_ADDFAVLOC, GETL(Lang_AddFavLocation), GV->sprIcons16[Icon16_Add]);

    conmodAtEmptyPaste->GetElementByID(OBJMENU_NEWOBJ)->SetCascade(hmbObject->GetContext());
    conmodAtEmpty->GetElementByID(OBJMENU_NEWOBJ)->SetCascade(hmbObject->GetContext());

    conMain->add(hmbObject->GetContext(), 400, 400);

    objZCoordContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objZCoordContext->AddElement(OBJMENU_ZC_INC3, GETL2S("Various", "ContextZ_Increase3"),
                                 GV->sprIcons16[Icon16_AddTriple]);
    objZCoordContext->AddElement(OBJMENU_ZC_INC2, GETL2S("Various", "ContextZ_Increase2"),
                                 GV->sprIcons16[Icon16_AddDouble]);
    objZCoordContext->AddElement(OBJMENU_ZC_INC, GETL2S("Various", "ContextZ_Increase"), GV->sprIcons16[Icon16_Add]);
    objZCoordContext->AddElement(OBJMENU_ZC_DEC, GETL2S("Various", "ContextZ_Decrease"), GV->sprIcons16[Icon16_Sub]);
    objZCoordContext->AddElement(OBJMENU_ZC_DEC2, GETL2S("Various", "ContextZ_Decrease2"),
                                 GV->sprIcons16[Icon16_SubDouble]);
    objZCoordContext->AddElement(OBJMENU_ZC_DEC3, GETL2S("Various", "ContextZ_Decrease3"),
                                 GV->sprIcons16[Icon16_SubTriple]);
    objZCoordContext->AddElement(OBJMENU_ZC_BACK, GETL2S("Various", "ContextZ_Back"), GV->sprIcons16[Icon16_PlaneBack]);
    objZCoordContext->AddElement(OBJMENU_ZC_ACTION, GETL2S("Various", "ContextZ_Action"),
                                 GV->sprIcons16[Icon16_PlaneAction]);
    objZCoordContext->AddElement(OBJMENU_ZC_FRONT, GETL2S("Various", "ContextZ_Front"),
                                 GV->sprIcons16[Icon16_PlaneFront]);
    conmodObject->GetElementByID(OBJMENU_ZCOORD)->SetCascade(objZCoordContext);
    objZCoordContext->adjustSize();
    objZCoordContext->hide();
    objZCoordContext->addActionListener(mainListener);
    conMain->add(objZCoordContext, 400, 400);

    objFlagContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objFlagContext->AddElement(OBJMENU_FLAGS_DRAW, GETL(Lang_DrawingFlags), 0);
    //objFlagContext->AddElement(OBJMENU_FLAGS_ADDITIONAL, GETL(Lang_AddFlags), 0);
    objFlagContext->AddElement(OBJMENU_FLAGS_DYNAMIC, GETL(Lang_DynamicFlags), 0);
    objFlagContext->adjustSize();
    objFlagContext->hide();
    conMain->add(objFlagContext, 400, 400);
    conmodObject->GetElementByID(OBJMENU_FLAGS)->SetCascade(objFlagContext);

    objFlagDrawContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objFlagDrawContext->AddElement(OBJMENU_FLAGS_DRAW_NODRAW, GETL(Lang_NoDraw), 0);
    objFlagDrawContext->AddElement(OBJMENU_FLAGS_DRAW_FLIPX, GETL(Lang_Mirror), 0);
    objFlagDrawContext->AddElement(OBJMENU_FLAGS_DRAW_FLIPY, GETL(Lang_Invert), 0);
    objFlagDrawContext->AddElement(OBJMENU_FLAGS_DRAW_FLASH, GETL(Lang_Flash), 0);
    objFlagDrawContext->ReserveIconSpace(0, 1);
    objFlagDrawContext->adjustSize();
    objFlagDrawContext->addActionListener(mainListener);
    objFlagDrawContext->hide();
    conMain->add(objFlagDrawContext, 400, 400);
    objFlagContext->GetElementByID(OBJMENU_FLAGS_DRAW)->SetCascade(objFlagDrawContext);

    /*objFlagAddContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objFlagAddContext->AddElement(OBJMENU_FLAGS_ADDITIONAL_DIFFICULT, GETL(Lang_ObjFlag_Difficult), 0);
    objFlagAddContext->AddElement(OBJMENU_FLAGS_ADDITIONAL_EXTRAMEMORY, GETL(Lang_ObjFlag_ExtraMemory), 0);
    objFlagAddContext->AddElement(OBJMENU_FLAGS_ADDITIONAL_EYECANDY, GETL(Lang_ObjFlag_EyeCandy), 0);
    objFlagAddContext->AddElement(OBJMENU_FLAGS_ADDITIONAL_FASTCPU, GETL(Lang_ObjFlag_FastCPU), 0);
    objFlagAddContext->AddElement(OBJMENU_FLAGS_ADDITIONAL_HIGHDETAIL, GETL(Lang_ObjFlag_HighDetail), 0);
    objFlagAddContext->AddElement(OBJMENU_FLAGS_ADDITIONAL_MULTIPLAYER, GETL(Lang_ObjFlag_Multiplayer), 0);
    objFlagAddContext->ReserveIconSpace(0, 1);
    objFlagAddContext->adjustSize();
    objFlagAddContext->addActionListener(mainListener);
    objFlagAddContext->hide();
    conMain->add(objFlagAddContext, 400, 400);
    objFlagContext->GetElementByID(OBJMENU_FLAGS_ADDITIONAL)->SetCascade(objFlagAddContext);*/

    objFlagDynamicContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objFlagDynamicContext->AddElement(OBJMENU_FLAGS_DYNAMIC_ALWAYSACTIVE, GETL(Lang_ObjFlag_AlwaysActive), 0);
    objFlagDynamicContext->AddElement(OBJMENU_FLAGS_DYNAMIC_AUTOHITDAMAGE, GETL(Lang_ObjFlag_AutoHitDmg), 0);
    objFlagDynamicContext->AddElement(OBJMENU_FLAGS_DYNAMIC_NOHIT, GETL(Lang_ObjFlag_NoHit), 0);
    objFlagDynamicContext->AddElement(OBJMENU_FLAGS_DYNAMIC_SAFE, GETL(Lang_ObjFlag_Safe), 0);
    objFlagDynamicContext->ReserveIconSpace(0, 1);
    objFlagDynamicContext->adjustSize();
    objFlagDynamicContext->addActionListener(mainListener);
    objFlagDynamicContext->hide();
    conMain->add(objFlagDynamicContext, 400, 400);
    objFlagContext->GetElementByID(OBJMENU_FLAGS_DYNAMIC)->SetCascade(objFlagDynamicContext);

    objContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    objContext->SetModel(conmodObject);
    objContext->adjustSize();
    objContext->addActionListener(mainListener);
    objContext->hide();
    conMain->add(objContext, 400, 400);

    advcon_Warp = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    advcon_Warp->AddElement(OBJMENU_ADV_WARP_GOTO, GETL2S("EditObj_Warp", "Context_GoTo"), GV->sprIcons16[Icon16_Warp]);
    advcon_Warp->adjustSize();
    advcon_Warp->hide();
    advcon_Warp->addActionListener(mainListener);
    conMain->add(advcon_Warp, 400, 400);

    advcon_Container = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    advcon_Container->AddElement(OBJMENU_ADV_CONTAINER_RAND, GETL2S("EditObj_Container", "Context_Randomize"),
                                 GV->sprIcons16[Icon16_Treasure]);
    advcon_Container->adjustSize();
    advcon_Container->hide();
    advcon_Container->addActionListener(mainListener);
    conMain->add(advcon_Container, 400, 400);

    conmodTilesSelected = new SHR::ContextModel();
    conmodTilesSelected->AddElement(TILMENU_CUT, GETL(Lang_Cut), GV->sprIcons16[Icon16_Cut]);
    conmodTilesSelected->AddElement(TILMENU_COPY, GETL(Lang_Copy), GV->sprIcons16[Icon16_Copy]);
    conmodTilesSelected->AddElement(TILMENU_DELETE, GETL(Lang_Delete), GV->sprIcons16[Icon16_X]);

    conmodTilesPaste = new SHR::ContextModel();
    conmodTilesPaste->AddElement(TILMENU_PASTE, GETL(Lang_Paste), GV->sprIcons16[Icon16_Paste]);

    tilContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    tilContext->SetModel(conmodTilesSelected);
    tilContext->adjustSize();
    tilContext->addActionListener(mainListener);
    tilContext->hide();
    conMain->add(tilContext, 400, 400);

    if (GV->bFirstRun)
        FirstRun_Open();

    if (!GV->szCmdLine.compare(0, 14, "-updateCleanup")) {
        GV->Console->Printf("Cleaning up after update.");
        unlink("updatetmp/Updater.exe");
        std::error_code ec; // only removes it when empty
        std::filesystem::remove("updatetmp", ec);
    }

    GV->Console->Print("~w~Creating inventory controller...");
    hInvCtrl = new cInventoryController();

    vWidgetsToMinimalise.push_back(winCamera);
    vWidgetsToMinimalise.push_back(winWorld);
    vWidgetsToMinimalise.push_back(winMapShot);
    vWidgetsToMinimalise.push_back(winSearchObj);
    vWidgetsToMinimalise.push_back(winpmMain);
    vWidgetsToMinimalise.push_back(winDB);
    vWidgetsToMinimalise.push_back(winTileProp);

    GV->Console->Print("~w~Creating IPC server...");
    hServerIPC = new cServerIPC();

    bMaximized = !bMaximized;
    ToggleFullscreen();
    //FixInterfacePositions();

    GV->Console->Print("~g~Everything OK.");
}

void State::EditingWW::InitEmpty() {
    tfwpName->setText("");
    tfwpAuthor->setText("");
    tfwpDate->setText("");
    tfwpREZ->setText("");
    tfwpTiles->setText("");
    tfwpPalette->setText("");
    tfwpExe->setText("");

    sliVer->setVisible(0);
    sliHor->setVisible(0);
    sliZoom->setVisible(0);
    butMicroTileCB->setVisible(0);
    butMicroCBPrev->setVisible(0);
    butMicroCBNext->setVisible(0);
    butMicroObjectCB->setVisible(0);

    cbutActiveMode->setVisible(0);
#ifdef WM_ADD_LUA_EXECUTER
    butIconLua->setEnabled(0);
#endif

    hmbActive = NULL;
    ExitMode(iMode);
    iMode = EWW_MODE_NONE;

    hge->System_SetState(HGE_TITLE, WA_TITLEBAR);
}

void State::EditingWW::SynchronizeWithParser() {
    const bool keepView = MDI->GetActiveDoc() && MDI->GetActiveDoc()->bKeepView;
    // Selecting a plane also stores it in the document.
    if (!keepView) {
        for (int i = 0; i < hParser->GetPlanesCount(); i++) {
            if ((hParser->GetPlane(i)->GetFlags() & WWD::Flag_p_MainPlane)) {
                hmbTile->ddActivePlane->setSelected(i);
            }
        }
    }

    cbutActiveMode->setVisible(1);
#ifdef WM_ADD_LUA_EXECUTER
    butIconLua->setEnabled(1);
#endif

    if (hmbActive == NULL)
        SetMode(cbutActiveMode->getSelectedEntryID() ? EWW_MODE_OBJECT : EWW_MODE_TILE);
    hmbActive->SetEnabled(iActiveTool != EWW_TOOL_EDITOBJ);

    if (!FinishNavigation()) {
        if (const auto *document = MDI->GetActiveDoc(); document && document->bKeepView) {
            hmbTile->ddActivePlane->setSelected(document->iSelectedPlane);
            fCamX = document->fCamX;
            fCamY = document->fCamY;
        } else ShowStartLocation();
    }
    FinishJourney();
}

void State::EditingWW::SwitchActiveModeMenuBar(cModeMenuBar *n) {
    if (hmbActive != 0)
        hmbActive->SetVisible(0);
    hmbActive = n;
    if (hmbActive != 0)
        hmbActive->SetVisible(1);
}

void State::EditingWW::Destroy() {
#ifdef WAPMAP_ENABLE_IMGUI
    DestroyNativeChrome();
#endif
    delete MDI;
    delete hServerIPC;
    if (hParser != NULL) FreeResources();
    GV->Console->DeleteModifiableVar("camx");
    GV->Console->DeleteModifiableVar("camy");
    GV->Console->DeleteModifiableVar("zoom");
    delete mainListener;
    delete vp;
    delete vpMain;
    delete sliVer;
    delete sliHor;
    delete conMain;
    delete gui;
    delete hDefaultViewport;
}

bool State::EditingWW::Think() {
    bUndoJustRecorded = false;
    GV->Console->Think();
    switch (fade_iAction) {
        case 0:
            ApplicationStartup();
            if (GV->editState->vstrMapsToLoad.size()) {
                fade_iAction = 4;
            } else {
                fade_iAction++;
            }
            return false;
        case 1:
            fade_fAlpha -= hge->Timer_GetDelta() * 512;
            if (fade_fAlpha < 0) {
                fade_iAction++;
                fade_fAlpha = 0;
            }
            return false;
        case 2:
            fade_fTimer += hge->Timer_GetDelta();
            if (fade_fTimer >= 0.3) {
                fade_iAction++;
                fade_fAlpha = 0;
            }
            return false;
        case 3:
            fade_fAlpha += hge->Timer_GetDelta() * 640;
            if (fade_fAlpha > 255) {
                fade_iAction++;
            }
            return false;
        case 4:
            GV->sprLogoBig->SetColor(0xFFFFFFFF);
            GV->bWinter = false;
            GV->sprSnowflake->SetColor(0xFFFFFFFF);
            fade_iAction++;
            return false;
    }

    if (hServerIPC->Think())
        return false;

    if (bExit) return true;

    if (const auto game = hNativeController->GetChangedGame(); game != WWD::Game_Unknown) {
        hwinOptions->SyncWithExe(game);
    }

    if (!GV->gameScriptErrors.empty()) {
        std::string message = GETL2S("GameScripts", "LoadError");
        for (const auto &error : GV->gameScriptErrors) message += "\n" + error;
        GV->gameScriptErrors.clear();
        State::MessageBox(PRODUCT_NAME, message.c_str(), ST_DIALOG_ICON_ERROR);
        return false;
    }

    if (!vstrMapsToLoad.empty()) {
        const std::string path = vstrMapsToLoad[0];
        vstrMapsToLoad.erase(vstrMapsToLoad.begin());
        if (!MDI->IsDocAlreadyOpen(path)) {
            GV->StateMgr->Push(new State::LoadMap(path.c_str()));
        }
        return false;
    }

    /*if (NewMap_data != 0)
        if (NewMap_data->bKill)
            NewMap_Close();*/

#ifdef WAPMAP_ENABLE_IMGUI
    if (FirstRun_data && !FirstRun_data->bKill && FirstRun_data->nativeAction) {
        const int action = FirstRun_data->nativeAction;
        FirstRun_data->nativeAction = 0;
        FirstRun_Action(action == 2);
    }
    if (hAppMenu->ThinkNative()) return false;
    if (ThinkNativeChrome()) return false;
#endif
    if (FirstRun_data != 0)
        if (FirstRun_data->bKill)
            FirstRun_Close();

    /*if (hParser == NULL || iMode != EWW_MODE_TILE) {
        conResizeDown->setVisible(false);
        conResizeUp->setVisible(false);
        conResizeLeft->setVisible(false);
        conResizeRight->setVisible(false);
    } else {
        if (fCamX < 0 && !GetActivePlane()->GetFlag(WWD::Flag_p_XWrapping)) {
            conResizeLeft->setDimension(
                    gcn::Rectangle(vPort->GetX(), vPort->GetY() + 40, -fCamX, vPort->GetHeight() - 80));
            conResizeLeft->setVisible(true);
            butExtLayerDL->setVisible(true);
            butExtLayerUL->setVisible(true);
            int offset = 40 - abs(fCamX);
            butExtLayerLeft->setX(4 - offset);
            butExtLayerDL->setX(4 - offset);
            butExtLayerUL->setX(4 - offset);
        } else {
            conResizeLeft->setVisible(false);
            butExtLayerDL->setVisible(false);
            butExtLayerUL->setVisible(false);
        }

        if (fCamY < 0 && !(GetActivePlane()->GetFlags() & WWD::Flag_p_YWrapping)) {
            conResizeUp->setDimension(gcn::Rectangle(vPort->GetX(), vPort->GetY(), vPort->GetWidth(), -fCamY));
            conResizeUp->setVisible(true);
            int offset = 40 - abs(fCamY);
            butExtLayerUp->setY(4 - offset);
            butExtLayerUL->setY(4 - offset);
            butExtLayerUR->setY(4 - offset);
        } else
            conResizeUp->setVisible(false);

        int maxx = std::max(GetActivePlane()->GetPlaneWidthPx() - vPort->GetWidth() / fZoom, -40.0f);
        if (fCamX > maxx && !(GetActivePlane()->GetFlags() & WWD::Flag_p_XWrapping)) {
            conResizeRight->setDimension(
                    gcn::Rectangle(vPort->GetX() + vPort->GetWidth() - (fCamX - maxx), vPort->GetY() + 40, fCamX - maxx,
                                   vPort->GetHeight() - 80));
            conResizeRight->setVisible(true);
            butExtLayerDR->setVisible(true);
            butExtLayerUR->setVisible(true);
            butExtLayerDR->setX(vPort->GetWidth() - 36 + (40 - (fCamX - maxx)));
            butExtLayerUR->setX(vPort->GetWidth() - 36 + (40 - (fCamX - maxx)));
        } else {
            conResizeRight->setVisible(false);
            butExtLayerDR->setVisible(false);
            butExtLayerUR->setVisible(false);
        }

        int maxy = std::max(GetActivePlane()->GetPlaneHeightPx() - vPort->GetHeight() / fZoom, -40.0f);
        if (fCamY > maxy && !(GetActivePlane()->GetFlags() & WWD::Flag_p_YWrapping)) {
            conResizeDown->setDimension(
                    gcn::Rectangle(vPort->GetX(), vPort->GetY() + vPort->GetHeight() - (fCamY - maxy),
                                   vPort->GetWidth(), fCamY - maxy));
            conResizeDown->setVisible(true);
        } else {
            conResizeDown->setVisible(false);
        }
    }*/

    try {
        gui->logic();
    }
    catch (gcn::Exception &exc) {
        GV->Console->Printf("~r~Guichan exception: ~w~%s (%s:%d)", exc.getMessage().c_str(), exc.getFilename().c_str(),
                            exc.getLine());
    }
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    if (bDragWindow) {
        const Platform::Point mouse = Platform::CursorPosition();

        if (!hge->Input_GetKeyState(HGEK_LBUTTON)) {
            bDragWindow = false;
            if (!bMaximized && mouse.y <= 1) {
                ToggleFullscreen();
            }
        } else {
            int dmx, dmy;
            dmx = mouse.x - iWindowDragX;
            dmy = mouse.y - iWindowDragY;
            GV->SetCursor(DRAG);

            if (bMaximized) {
                if (dmx || dmy) {
                    float oldW = hge->System_GetState(HGE_SCREENWIDTH);
                    ToggleFullscreen();
                    iWindowDragX *= GV->iScreenW / oldW;
                    windowDragStart.x *= GV->iScreenW / oldW;
                }
            } else {
                Platform::MoveWindow({windowDragStart.x + dmx, windowDragStart.y + dmy});
            }
        }
    }

    hRulers->Think();
    MDI->Think(conMain->getWidgetAt(mx, my) != NULL);

    /*if( iMode != EWW_MODE_SIMULATION && hge->Input_GetKeyState(HGEK_CTRL) && hge->Input_KeyDown(HGEK_I) )
	 hAppMenu->SetFolded(!hAppMenu->IsFolded());*/

    if (hParser == NULL) {
        // These windows work on the welcome screen too. Their queued native
        // actions must run before NewFrame even without a loaded document.
        hwinOptions->Think();
        hwinNewMap->Think();
        return false;
    }

    bool bMouseConsumed = false;
    if (conMain->getWidgetAt(mx, my) != NULL && conMain->getWidgetAt(mx, my) != vPort->GetWidget()) {
        bMouseConsumed = true;
    }

    if (!GV->editState->MDI->GetActiveDoc()->vGuides.empty() && bShowGuideLines) {
        WWD::Plane *mainPl;
        for (int i = 0; i < hParser->GetPlanesCount(); i++)
            if (hParser->GetPlane(i)->GetFlag(WWD::Flag_p_MainPlane)) {
                mainPl = hParser->GetPlane(i);
                break;
            }

        if (conMain->getWidgetAt(mx, my) == vPort->GetWidget()) {
            for (size_t i = 0; i < GV->editState->MDI->GetActiveDoc()->vGuides.size(); i++) {
                stGuideLine gl = GV->editState->MDI->GetActiveDoc()->vGuides[i];
                if (gl.iPos < 0) continue;
                int scrPos = (gl.bOrient == GUIDE_HORIZONTAL ? Wrd2ScrY(mainPl, gl.iPos)
                                                             : Wrd2ScrX(mainPl, gl.iPos));
                if ((gl.bOrient == GUIDE_HORIZONTAL &&
                    (scrPos < vPort->GetY() || scrPos > vPort->GetY() + vPort->GetHeight())) ||
                    (gl.bOrient == GUIDE_VERTICAL &&
                    (scrPos < vPort->GetX() || scrPos > vPort->GetX() + vPort->GetWidth())))
                    continue;
                if (((gl.bOrient == GUIDE_HORIZONTAL && (my > scrPos - 5 && my < scrPos + 5)) ||
                     (gl.bOrient == GUIDE_VERTICAL && (mx > scrPos - 5 && mx < scrPos + 5))) &&
                    iActiveTool != EWW_TOOL_MOVEOBJECT && iActiveTool != EWW_TOOL_EDITOBJ) {
                    bMouseConsumed = true;
                    if (hge->Input_KeyDown(HGEK_LBUTTON)) {
                        iManipulatedGuide = i;
                        break;
                    }
                }
            }
        }

        if (iManipulatedGuide != -1) {
            stGuideLine gl = GV->editState->MDI->GetActiveDoc()->vGuides[GV->editState->iManipulatedGuide];
            if (conMain->getWidgetAt(mx, my) == vPort->GetWidget()) {
                if (hge->Input_GetKeyState(HGEK_LBUTTON)) {
                    gl.iPos = (gl.bOrient == GUIDE_HORIZONTAL ? Scr2WrdY(mainPl, my)
                                                              : Scr2WrdX(mainPl, mx));
                    GV->editState->MDI->GetActiveDoc()->vGuides[GV->editState->iManipulatedGuide] = gl;
                } else {
                    iManipulatedGuide = -1;
                }
            } else if (gl.iPos == -100 || gl.iPos >= 0) {
                if (hge->Input_GetKeyState(HGEK_LBUTTON)) {
                    gl.iPos = -100;
                    GV->editState->MDI->GetActiveDoc()->vGuides[GV->editState->iManipulatedGuide] = gl;
                } else {
                    GV->editState->MDI->GetActiveDoc()->vGuides.erase(
                            GV->editState->MDI->GetActiveDoc()->vGuides.begin() + iManipulatedGuide);
                    iManipulatedGuide = -1;
                }
            }
            bMouseConsumed = true;
        }
    }

    for (auto & hWindow : hWindows) {
        hWindow->Think();
    }

    if (iMode == EWW_MODE_OBJECT) {
        bMouseConsumed = ObjectThink(bMouseConsumed);
    } else if (iMode == EWW_MODE_TILE) {
        bMouseConsumed = TileThink(bMouseConsumed);
        if (iActiveTool == EWW_TOOL_BRUSH ? !hwinBrushPicker->isOpened() : !hwinTilePicker->isOpened() &&
                (iActiveTool == EWW_TOOL_PENCIL || iActiveTool == EWW_TOOL_FILL || iActiveTool == EWW_TOOL_PIPETTE)) {
            SetTool(EWW_TOOL_NONE);
        }
    }

    if (iActiveTool == EWW_TOOL_MEASURE && !bMouseConsumed) {
        if (hge->Input_KeyDown(HGEK_LBUTTON)) {
            int scrX = mx, scrY = my;
            if (hge->Input_GetKeyState(HGEK_SHIFT) && !m_vMeasurePoints.empty()) {
                int x1 = Wrd2ScrX(GetActivePlane(), m_vMeasurePoints[m_vMeasurePoints.size() - 1].first),
                    y1 = Wrd2ScrY(GetActivePlane(), m_vMeasurePoints[m_vMeasurePoints.size() - 1].second);
                int lenx = mx - x1, leny = my - y1;
                float ratio = float(lenx) / float(leny);
                if (ratio >= -0.50f && ratio <= 0.50) { //straight up
                    scrX = x1;
                } else if (ratio > 1.5f || ratio < -1.5f) {
                    scrY = y1;
                } else if (ratio >= 0.50f && ratio <= 1.50f) {
                    if (lenx < 0 && leny < 0) {
                        int dist = std::min(abs(lenx), abs(leny));
                        scrX = x1 - dist;
                        scrY = y1 - dist;
                    } else {
                        int dist = std::min(abs(lenx), abs(leny));
                        scrX = x1 + dist;
                        scrY = y1 + dist;
                    }
                } else if (ratio <= -0.5 && ratio >= -1.5) {
                    if (lenx < 0) {
                        int dist = std::min(lenx, leny);
                        scrX = x1 + dist;
                        scrY = y1 - dist;
                    } else {
                        int dist = std::min(lenx, leny);
                        scrX = x1 - dist;
                        scrY = y1 + dist;
                    }
                }
            }
            m_vMeasurePoints.emplace_back(Scr2WrdX(GetActivePlane(), scrX), Scr2WrdY(GetActivePlane(), scrY));
        }
    }

    bool scrollCaught = false;
    bool hotKeyUsed = hge->Input_GetKeyState(HGEK_SHIFT)
            || hge->Input_GetKeyState(HGEK_CTRL) || hge->Input_GetKeyState(HGEK_ALT);
    if (mx > vPort->GetX() && mx < vPort->GetX() + vPort->GetWidth() && my > vPort->GetY() &&
        my < vPort->GetY() + vPort->GetHeight() && !bMouseConsumed) {
        if ((cScrollOrientation == 0 && !hotKeyUsed) || hge->Input_GetKeyState(HGEK_SHIFT)) {
            fCamY -= hge->Input_GetMouseWheel() * 32;
            scrollCaught = true;
        } else if ((cScrollOrientation == 1 && !hotKeyUsed) || hge->Input_GetKeyState(HGEK_CTRL)) {
            fCamX -= hge->Input_GetMouseWheel() * 32;
            scrollCaught = true;
        }
    }

    if (((cScrollOrientation == 2 && !hotKeyUsed) || hge->Input_GetKeyState(HGEK_ALT)) && !scrollCaught) {
        float fOldZoom = fZoom;
        if (conMain->getWidgetAt(mx, my) == vPort->GetWidget() && !bMouseConsumed)
            (GV->bSmoothZoom ? fDestZoom : fZoom) += hge->Input_GetMouseWheel() * 0.10;

        if (fDestZoom < 0.1) fDestZoom = 0.1;
        if (fDestZoom > 2) fDestZoom = 2;

        if (GV->bSmoothZoom && fZoom != fDestZoom) {
            // The slowest step was 0.005 a frame, which depended on the frame rate. This is the pace of 0.6.0, which
            // didn't wait for the display.
            const float fMinSpeed = 3.0f;
            float fChange = fDestZoom - fZoom;
            if (fChange > 0) fZoom += std::max(fChange * 2, fMinSpeed) * hge->Timer_GetDelta();
            else fZoom += std::min(fChange * 2, -fMinSpeed) * hge->Timer_GetDelta();
            if ((fChange > 0 && fZoom > fDestZoom) || (fChange < 0 && fZoom < fDestZoom))
                fZoom = fDestZoom;
        }

        if (fZoom < 0.1) fZoom = 0.1;
        if (fZoom > 2) fZoom = 2;
        //if( hge->Input_GetMouseWheel() > 0 ){
        //fCamX += ((hge->System_GetState(HGE_SCREENWIDTH)/2)*0.2);
        //fCamY += ((hge->System_GetState(HGE_SCREENHEIGHT)/2)*0.2);
        fCamX += (vPort->GetWidth() / 2 / fOldZoom) / (GetActivePlane()->GetMoveModX() / 100.0f);
        fCamY += (vPort->GetHeight() / 2 / fOldZoom) / (GetActivePlane()->GetMoveModY() / 100.0f);
        fCamX -= (vPort->GetWidth() / 2 / fZoom) / (GetActivePlane()->GetMoveModX() / 100.0f);
        fCamY -= (vPort->GetHeight() / 2 / fZoom) / (GetActivePlane()->GetMoveModY() / 100.0f);
        //}
        if (fOldZoom != fZoom) {
            if (objContext->isVisible()) objContext->setVisible(false);
            if (tilContext->isVisible()) tilContext->setVisible(false);
            UpdateScrollBars();
            float fZ = 0;
            if (fZoom > 1) {
                fZ += (fZoom - 1.0) * 5.0f;
            } else if (fZoom < 1.0f) {
                fZ -= ((1.0f - fZoom) / 0.9f) * 5.0f;
            }
            sliZoom->setValue(fZ);
        }
    }

    //SHORTCUTS
    HandleHotkeys();

    if (!bMouseConsumed && (vObjectsPicked.empty() ||
                            (!hge->Input_GetKeyState(HGEK_CTRL) && !hge->Input_GetKeyState(HGEK_SHIFT) &&
                            !hge->Input_GetKeyState(HGEK_ALT)))) {
        if (fCameraMoveTimer == 0 || fCameraMoveTimer > 0.1) {
            if (fCameraMoveTimer > 0.1) fCameraMoveTimer -= 0.1;
            if (vPort->GetWidget()->isFocused() && bWindowFocused) {
                if (hge->Input_GetKeyState(HGEK_UP)) {
                    fCamY -= GetActivePlane()->GetTileHeight();
                } else if (hge->Input_GetKeyState(HGEK_DOWN)) {
                    fCamY += GetActivePlane()->GetTileHeight();
                }
                if (hge->Input_GetKeyState(HGEK_LEFT)) {
                    fCamX -= GetActivePlane()->GetTileWidth();
                } else if (hge->Input_GetKeyState(HGEK_RIGHT)) {
                    fCamX += GetActivePlane()->GetTileWidth();
                }
            }
        }
        if (hge->Input_GetKeyState(HGEK_UP) || hge->Input_GetKeyState(HGEK_DOWN) || hge->Input_GetKeyState(HGEK_LEFT) ||
            hge->Input_GetKeyState(HGEK_RIGHT))
            fCameraMoveTimer += hge->Timer_GetDelta();
        else
            fCameraMoveTimer = 0;
    }

    KeepCameraOnMap();

    sliHor->setValue(fCamX);
    sliVer->setValue(fCamY);

    if (bConstRedraw)
        vPort->MarkToRedraw();

    bool tCB = bShowTileCb && iCurTileCbE != CLIPBOARD_IS_EMPTY;
    bool oCB = bShowObjCb && iCurObjCbE != CLIPBOARD_IS_EMPTY;
    butMicroCBPrev->setVisible(tCB || oCB);
    butMicroCBNext->setVisible(tCB || oCB);
    butMicroCBPrev->setEnabled((tCB && iCurTileCbE > 0) || (oCB && iCurObjCbE > 0));
    butMicroCBNext->setEnabled((tCB && iCurTileCbE < GetTileClipboardSize() - 1) || (oCB && iCurObjCbE < GetObjClipboardSize() - 1));

    return false;
}

void State::EditingWW::GainFocus(const ReturnCode& code, bool bFlipped) {
    switch (code.type) {
        case ReturnCodeType::LoadMap:
            if (code.value != 0) {
                DocumentData *dd = (DocumentData *) code.value;
                // must run while hParser & co. still point to the previous document
                if (MDI->GetActiveDoc() != NULL) {
                    PrepareForDocumentSwitch();
                }
                hParser = dd->hParser;
                SprBank = dd->hSprBank;
                hTileset = dd->hTilesBank;
                hSndBank = dd->hSndBank;
                hAniBank = dd->hAniBank;
                hDataCtrl = dd->hDataCtrl;
                hCustomLogics = dd->hCustomLogicBank;
                hPalettesBank = dd->hPalettesBank;
                //delete md;
                hAppMenu->SyncDocumentOpened();
                MDI->SetActiveDoc(MDI->AddDocument(dd));
                SynchronizeWithParser();
                vPort->MarkToRedraw();
                vPort->GetWidget()->requestFocus(); // for shortcuts

                if (strlen(hParser->GetFilePath()) > 0) {
                    char *n = SHR::GetFile(hParser->GetFilePath());
                    bool bdots = 0;
                    while (GV->fntMyriad16->GetStringWidth(n) > 140) {
                        if (strlen(n) < 5) break;
                        if (!bdots) {
                            n[strlen(n) - 4] = '.';
                            n[strlen(n) - 3] = '.';
                            n[strlen(n) - 2] = '.';
                            n[strlen(n) - 1] = '\0';
                        } else {
                            n[strlen(n) - 4] = '.';
                            n[strlen(n) - 1] = '\0';
                        }
                        bdots = 1;
                    }
                    //winWelcome->setY(vPort->GetY() + vPort->GetHeight() / 2 - winWelcome->getHeight() / 2);
                }
            } else {
                MDI->UnlockMapReload();
            }
        break;
        case ReturnCodeType::DialogState:

        break;
        case ReturnCodeType::MapShot:
            if (code.value == 1) {
#ifdef WAPMAP_ENABLE_IMGUI
                hwinMapShotOptions->Close();
#endif
                winMapShot->setVisible(false);
                if (cbmsOpenFileDirectory->isSelected()) {
                    Platform::RevealFile(tfmsSaveAs->getText());
                }
            }
        break;
        case ReturnCodeType::ObjectProp:
            if (bFlipped) {
                int *ptr = reinterpret_cast<int *>(code.value);
                toolsaMinX = ptr[0];
                toolsaMinY = ptr[1];
                toolsaMaxX = ptr[2];
                toolsaMaxY = ptr[3];
                delete[] ptr;
                SetTool(EWW_TOOL_OBJSELAREA);
                toolsaCameFromObjProps = true;
            } else if (code.value == 1) {
                objContext->EmulateClickID(OBJMENU_MOVE);
                bEditObjDelete = GV->tempObjBeingCreated != nullptr;
            } else if (code.value == 2 && !vObjectsPicked.empty()) {
                GetActivePlane()->DeleteObject(vObjectsPicked[0]);
                UndoFinishObjectEdit(false);
                GV->tempObjBeingCreated = nullptr;
            } else if (!bFlipped) {
                UndoFinishObjectEdit(code.value == 0);
                GV->tempObjBeingCreated = nullptr;
            }
        break;
    }
}

WWD::Plane *State::EditingWW::GetActivePlane() {
    return hParser->GetPlane(hmbTile->ddActivePlane->getSelected());
}

int State::EditingWW::GetActivePlaneID() {
    return hmbTile->ddActivePlane->getSelected();
}

void State::EditingWW::SetIconBarVisible(bool b) {
    //ddActivePlane->setVisible(b);
    cbutActiveMode->setVisible(b);
    //if( hmbActive != 0 )
    // hmbActive->setVisible(b);
}

void State::EditingWW::LockToolSpecificFunctions(bool bLock) {
    cbutActiveMode->setEnabled(!bLock);
#ifdef WM_ADD_LUA_EXECUTER
    butIconLua->setEnabled(bLock);
#endif

    if (hmbActive != 0)
        hmbActive->SetEnabled(!bLock);

    hAppMenu->SetToolSpecificEnabled(!bLock);
}

void State::EditingWW::SetTool(int iNewTool) {
    // A shape abandoned halfway must not continue with the next tool.
    iTileDrawStartX = iTileDrawStartY = -1;
    CloseTool(iNewTool);
    OpenTool(iNewTool);
    iActiveTool = iNewTool;
}

void State::EditingWW::OpenTool(int iNewTool) {
    if (iNewTool == EWW_TOOL_PENCIL || iNewTool == EWW_TOOL_FILL || iNewTool == EWW_TOOL_PIPETTE) {
        if (iNewTool == EWW_TOOL_FILL) {
            hmbTile->butIconFill->setHighlight(true);
        } else {
            hmbTile->butIconPencil->setHighlight(true);
        }
        if (iActiveTool != EWW_TOOL_FILL) {
            iTileDrawMode = EWW_DRAW_POINT;
        }
        iActiveTool = iNewTool;
        hwinTilePicker->Rebuild(1);
        if (!hwinTilePicker->isOpened())
            hwinTilePicker->Open();
    } else if (iNewTool == EWW_TOOL_WRITEID) {
        hmbTile->butIconWriteID->setHighlight(true);
        iTileWriteIDx = iTileWriteIDy = -1;
    } else if (iNewTool == EWW_TOOL_SPACEOBJ) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinSpacing->Open();
#else
        winSpacing->setVisible(true);
        winSpacing->requestMoveToTop();
#endif
    } else if (iNewTool == EWW_TOOL_BRUSH) {
        hmbTile->butIconBrush->setHighlight(true);
        iActiveTool = iNewTool;
        iTileDrawMode = EWW_DRAW_POINT;
        if (!hwinBrushPicker->isOpened())
            hwinBrushPicker->Open();
        iLastBrushPlacedX = iLastBrushPlacedY = -1;
    } else if (iNewTool == EWW_TOOL_BRUSHOBJECT) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinObjectBrush->Open();
#else
        winObjectBrush->setPosition(vPort->GetX(), vPort->GetY() + vPort->GetHeight() - winObjectBrush->getHeight());
        winObjectBrush->setVisible(true);
#endif
        cbobrApplyScatterSeparately->setEnabled(vObjectsBrushCB.size() > 1);
    } else if (iNewTool == EWW_TOOL_MEASURE) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinMeasureOptions->Open();
#else
        PutToBottomRight(winMeasureOpt);
        winMeasureOpt->setVisible(true);
#endif
    } else if (iNewTool == EWW_TOOL_OBJSELAREA) {
        bDragSelection = false;
#ifdef WAPMAP_ENABLE_IMGUI
        hwinObjectArea->Open();
#else
        PutToBottomRight(wintoolSelArea);
        wintoolSelArea->setShow(true);
        wintoolSelArea->unDrag();
#endif
        char label[200];
        sprintf(label, "~w~X1: ~y~%d~w~, Y1: ~y~%d~w~, X2: ~y~%d~w~, Y2: ~y~%d~w~",
                toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY);
        labtoolSelAreaValues->setCaption(label);
        labtoolSelAreaValues->adjustSize();
        toolsaAction = TOOL_OBJSA_NONE;
        toolsaCameFromObjProps = false;
        LockToolSpecificFunctions(true);
        MDI->BlockDocumentSelection(true);
    } else if (iNewTool == EWW_TOOL_EDITOBJ) {
        MinimizeWindows();
        LockToolSpecificFunctions(true);
        hAppMenu->SetEditingObject(true);
        bEditObjDelete = false;
    } else if (iNewTool == EWW_TOOL_ALIGNOBJ) {

    } else if (iNewTool == EWW_TOOL_LINKOBJ) {
        vObjectsHL.clear();
        GV->SetCursor(DEFAULT);
        vPort->MarkToRedraw();
    } else if (iNewTool == EWW_TOOL_MOVEOBJECT) {
        bEditObjDelete = false;
        bPlacingOwnObject = false;
    } else if (iNewTool == EWW_TOOL_DUPLICATE) {
        ShowAndUpdateDuplicateMenu();
    } else if (iNewTool == EWW_TOOL_NONE) {
        hmbTile->butIconSelect->setHighlight(true);
        GV->SetCursor(DEFAULT);
    } else if (iNewTool == EWW_TOOL_ZOOM) {
        hmbTile->butZoom->setHighlight(true);
        GV->SetCursor(ZOOM_IN);
    }
    GV->editState->vPort->GetWidget()->requestFocus();
}

void State::EditingWW::CloseTool(int iNewTool) {
    if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
        auto objects = vObjectsPicked;
        for (auto* object : objects) {
            if (bEditObjDelete) GetActivePlane()->DeleteObject(object);
            else GetUserDataFromObj(object)->SyncToObj();
        }
        UndoFinishObjectEdit(false);
        UndoCancel();
        bEditObjDelete = false;
        GV->tempObjBeingCreated = nullptr;
    }
    if (bUndoStrokeActive) UndoEnd();
    if (iMode == EWW_MODE_TILE) {
        iTileDrawStartX = iTileDrawStartY = -1;
        iLastBrushPlacedX = iLastBrushPlacedY = -1;
    }
    if (iActiveTool == EWW_TOOL_PENCIL || iActiveTool == EWW_TOOL_FILL || iActiveTool == EWW_TOOL_PIPETTE) {
        hmbTile->butIconPencil->setHighlight(false);
        hmbTile->butIconFill->setHighlight(false);
        if (iNewTool != EWW_TOOL_PENCIL && iNewTool != EWW_TOOL_FILL && iNewTool != EWW_TOOL_PIPETTE)
            hwinTilePicker->Close();
        wintpFillColor->setVisible(0);
        vTileGhosting.clear();
        vPort->MarkToRedraw();
    } else if (iActiveTool == EWW_TOOL_WRITEID) {
        hmbTile->butIconWriteID->setHighlight(false);
        vTileGhosting.clear();
        vPort->MarkToRedraw();
    } else if (iActiveTool == EWW_TOOL_SPACEOBJ) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinSpacing->Close();
#endif
        winSpacing->setVisible(false);
    } else if (iActiveTool == EWW_TOOL_BRUSH) {
        hmbTile->butIconBrush->setHighlight(false);
        vTileGhosting.clear();
        ForgetStructures();
        if (iNewTool != EWW_TOOL_BRUSH)
            hwinBrushPicker->Close();
    } else if (iActiveTool == EWW_TOOL_DUPLICATE) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinDuplicate->Close();
#endif
        winDuplicate->setVisible(false);
    } else if (iActiveTool == EWW_TOOL_BRUSHOBJECT) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinObjectBrush->Close();
#endif
        winObjectBrush->setVisible(false);
    } else if (iActiveTool == EWW_TOOL_MEASURE) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinMeasureOptions->Close();
#endif
        winMeasureOpt->setVisible(false);
    } else if (iActiveTool == EWW_TOOL_OBJSELAREA) {
#ifdef WAPMAP_ENABLE_IMGUI
        hwinObjectArea->Close();
#endif
        wintoolSelArea->setShow(false);
        LockToolSpecificFunctions(false);
        MDI->BlockDocumentSelection(false);
    } else if (iActiveTool == EWW_TOOL_EDITOBJ) {
        LockToolSpecificFunctions(false);
        hAppMenu->SetEditingObject(false);
        delete hEditObj;
        hEditObj = NULL;
        MaximizeWindows();
    } else if (iActiveTool == EWW_TOOL_ALIGNOBJ) {
    } else if (iActiveTool == EWW_TOOL_LINKOBJ) {
        hLinkHovered = nullptr;
        vPort->MarkToRedraw();
    } else if (iActiveTool == EWW_TOOL_NONE) {
        hmbTile->butIconSelect->setHighlight(false);
        iTileSelectX1 = iTileSelectY1 = iTileSelectX2 = iTileSelectY2 = -1;
        iDragSelectionOrigX = iDragSelectionOrigY = -1;
        bDragSelection = false;
        vPort->MarkToRedraw();
    } else if (iActiveTool == EWW_TOOL_ZOOM) {
        hmbTile->butZoom->setHighlight(false);
        GV->SetCursor(DEFAULT);
    }
}

void State::EditingWW::MinimizeWindows() {
    for (auto & i : vWidgetsToMinimalise) {
        if (i->isVisible()) {
            i->setVisible(false);
            vMinimalisedWidgets.push_back(i);
        }
    }
    /*if (NewMap_data != 0)
        NewMap_data->bKill = true;*/
}

void State::EditingWW::MaximizeWindows() {
    for (auto & vMinimalisedWidget : vMinimalisedWidgets)
        vMinimalisedWidget->setVisible(true);
    vMinimalisedWidgets.clear();
}

void State::EditingWW::FreeResources() {
    for (int i = 0; i < OBJ_CLIPBOARD_CAPACITY; i++) {
        if (arvObjectClipboard[i] == NULL)
            continue;
        for (auto object : *(arvObjectClipboard[i])) {
            delete object;
        }
        delete arvObjectClipboard[i];
        arvObjectClipboard[i] = NULL;
    }
    vObjectsBrushCB.clear();
    vObjectsHL.clear();
    vObjectsPicked.clear();
}

void State::EditingWW::MarkUnsaved(WWD::Parser* context) {
    auto* activeTab = MDI->GetActiveDoc();
    if (activeTab && (!context || activeTab->hParser == context)) {
        if (auto *history = GetHistory(); history && !history->IsRecording()) {
            // Usually it's about the operation that has just been recorded.
            if (!bUndoJustRecorded) history->MarkChanged();
            SyncSavedState();
        } else {
            SetSaved(false);
        }
    } else if (context) {
        MDI->MarkAsAutoFixed(context);
    }
}

void State::EditingWW::SetSaved(bool saved) {
    auto *document = MDI->GetActiveDoc();
    if (document->bSaved == saved) return;
    document->bSaved = saved;
    char *filename = SHR::GetFile(document->hParser->GetFilePath());
    cMDI::UpdateWindowTitle(filename, saved);
    delete[] filename;
}

void State::EditingWW::SyncSavedState() {
    if (const auto *history = GetHistory()) SetSaved(history->IsSaved());
}

void State::EditingWW::KeepCameraOnMap() {
    auto* mainPlane = hParser->GetMainPlane();
    const float maxX = mainPlane->GetPlaneWidthPx() - vPort->GetWidth() / fZoom + WORKSPACE_MARGINS_SIZE,
                maxY = mainPlane->GetPlaneHeightPx() - vPort->GetHeight() / fZoom + WORKSPACE_MARGINS_SIZE;
    fCamX = std::min(std::max(fCamX, float(-WORKSPACE_MARGINS_SIZE)), maxX);
    fCamY = std::min(std::max(fCamY, float(-WORKSPACE_MARGINS_SIZE)), maxY);
}

void State::EditingWW::UpdateScrollBars() {
#ifdef WAPMAP_ENABLE_IMGUI
    // Each native document owns its scrollbars; these widgets live on the
    // main window and must never reappear over the welcome screen.
    sliHor->setVisible(false);
    sliVer->setVisible(false);
    return;
#endif
    if (hParser == NULL) {
        sliHor->setScale(0, 0);
        sliVer->setScale(0, 0);
        return;
    }

    double seh = hParser->GetMainPlane()->GetPlaneWidthPx() - vPort->GetWidth() / fZoom + WORKSPACE_MARGINS_SIZE,
           sev = hParser->GetMainPlane()->GetPlaneHeightPx() - vPort->GetHeight() / fZoom + WORKSPACE_MARGINS_SIZE;

    if (seh + WORKSPACE_MARGINS_SIZE > 0) {
        sliHor->setVisible(true);
        sliHor->setScaleStart(-WORKSPACE_MARGINS_SIZE);
        sliHor->setScaleEnd(seh);
        sliHor->adjustMarkerLength();
    } else {
        sliHor->setVisible(false);
    }

    if (sev + WORKSPACE_MARGINS_SIZE > 0) {
        sliVer->setVisible(true);
        sliVer->setScaleStart(-WORKSPACE_MARGINS_SIZE);
        sliVer->setScaleEnd(sev);
        sliVer->adjustMarkerLength();
    } else {
        sliVer->setVisible(false);
    }
}

void State::EditingWW::SwitchPlane() {
    if (bUndoStrokeActive) UndoEnd();
    iTileDrawStartX = iTileDrawStartY = -1;
    iLastBrushPlacedX = iLastBrushPlacedY = -1;
    vTileGhosting.clear();
    conWriteID->setShow(false);
    iTileWriteIDx = iTileWriteIDy = -1;
    UpdateScrollBars();
    if (iMode == EWW_MODE_OBJECT && !(GetActivePlane()->GetFlags() & WWD::Flag_p_MainPlane)) {
        SetTool(EWW_TOOL_NONE);
        SetMode(EWW_MODE_TILE);
    }
    if (hwinTilePicker->isOpened())
        hwinTilePicker->RefreshSlider();
    if (iActiveTool == EWW_TOOL_BRUSH)
        vTileGhosting.clear();
    hAppMenu->SyncPlaneSwitched();
    MDI->GetActiveDoc()->iSelectedPlane = GetActivePlaneID();
}

bool State::EditingWW::OpenDocuments() {
    const auto files = Platform::OpenFiles({{GETL2S("FileDialogs", "Maps"), "wwd;map.json"}, {GETL2S("FileDialogs", "AllFiles"), "*"}},
                                           GV->szLastOpenPath, true);
    if (files.empty()) return false;

    GV->SetLastOpenPath(Platform::NarrowPath(files.front().parent_path()).c_str());
    for (const auto &file : files)
        vstrMapsToLoad.push_back(Platform::NarrowPath(file));
    return true;
}

void State::EditingWW::SaveAs(bool closing) {
    if (iActiveTool == EWW_TOOL_EDITOBJ) return; // its unsaved objects are on the map
    // A map stays in the format it was opened in, unless the game reads both and the other extension is chosen.
    const bool wasJson = hParser->GetFormat() != nullptr, canChange = MDI->CanChangeFormat();
    std::vector<Platform::FileFilter> filters{{GETL2S("FileDialogs", "Map"), "wwd"}, {GETL2S("FileDialogs", "JsonMap"), "map.json"}};
    if (wasJson) std::swap(filters[0], filters[1]);
    if (!canChange) filters.pop_back();
    filters.push_back({GETL2S("FileDialogs", "AllFiles"), "*"});
    auto file = Platform::SaveFile(filters, GV->szLastSavePath);
    bool json = wasJson;
    if (file && canChange) {
        std::string extension = Platform::NarrowPath(file->extension());
        std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
        if (extension == (wasJson ? ".wwd" : ".json")) json = !wasJson;
    }
    if (file && json != WWD::IsJsonMap(Platform::NarrowPath(*file))) {
        if (json) {
            if (file->extension() == ".json") file->replace_extension();
            if (file->extension() == ".map") file->replace_extension();
            *file += ".map.json";
        } else {
            *file += ".wwd";
        }
        if (std::error_code error; std::filesystem::exists(*file, error)) { // the dialog asked about another name
            char text[1024];
            snprintf(text, sizeof(text), GETL2S("Various", "UnableToSave"), Platform::NarrowPath(*file).c_str());
            State::MessageBox(PRODUCT_NAME, text, ST_DIALOG_ICON_ERROR);
            return;
        }
    }
    if (file) {
        const std::string strFile = Platform::NarrowPath(*file);
        const char *szFileopen = strFile.c_str();
        if (json != wasJson) {
            if (MDI->SaveInOtherFormat(strFile, closing)) GV->SetLastSavePath(Platform::NarrowPath(file->parent_path()).c_str());
            return;
        }
        const std::string strPrevPath = hParser->GetFilePath();
        hParser->SetFilePath((const char *) szFileopen);
        bool ok = false;
        try {
            MDI->PrepareDocToSave(MDI->GetActiveDocIt());
            hParser->CompileToFile(szFileopen, true, GV->iKeepBackups);
            hDataCtrl->RelocateDocument(szFileopen);
            ok = true;
        }
        catch (WWD::Exception &exc) {
            hParser->SetFilePath(strPrevPath.c_str());
            MDI->ReportSaveError(exc, szFileopen);
        }
        if (ok) {
            const auto name = cMDI::GetDocName(*hParser);
            delete[] MDI->GetActiveDoc()->szFileName;
            MDI->GetActiveDoc()->szFileName = new char[name.size() + 1];
            strcpy(MDI->GetActiveDoc()->szFileName, name.c_str());
            MDI->GetActiveDoc()->bSaved = true;
            MDI->GetActiveDoc()->hUndoMgr->MarkSaved();
            MDI->UpdateCrashList();
        }
        GV->SetLastSavePath(Platform::NarrowPath(file->parent_path()).c_str());
    }
}

void State::EditingWW::Export() {
    const auto file = Platform::SaveFile({{GETL2S("FileDialogs", "AllFiles"), "*"}}, GV->szLastSavePath);
    if (file) {
        std::ofstream ofs(*file, std::ofstream::out);
        WMD::ExportTileProperties(hParser, ofs);
        ofs.close();

        GV->SetLastSavePath(Platform::NarrowPath(file->parent_path()).c_str());
    }
}

void State::EditingWW::SetMode(int piMode) {
    if (iMode == piMode) return;
    if (iMode == EWW_MODE_OBJECT && iActiveTool != EWW_TOOL_NONE) SetTool(EWW_TOOL_NONE);
    if (bUndoStrokeActive) UndoEnd();
    ExitMode(iMode);
    EnterMode(piMode);
    iMode = piMode;
    hAppMenu->SyncModeSwitched();
}

void State::EditingWW::EnterMode(int piMode) {
    if (piMode == EWW_MODE_TILE) {
        SwitchActiveModeMenuBar(hmbTile);
        cbutActiveMode->setSelectedEntryID(0);
        UpdateScrollBars();
    } else if (piMode == EWW_MODE_OBJECT) {
        bDragSelection = false;
        SwitchActiveModeMenuBar(hmbObject);
        cbutActiveMode->setSelectedEntryID(1);
        UpdateScrollBars();
    }
}

void State::EditingWW::ExitMode(int piMode) {
    if (piMode == EWW_MODE_TILE) {
        SwitchActiveModeMenuBar(NULL);
        if (iTileSelectX1 != -1)
            vPort->MarkToRedraw();
        iTileSelectX1 = iTileSelectX2 = iTileSelectY1 = iTileSelectY2 = -1;
        tilContext->setVisible(false);
    } else if (piMode == EWW_MODE_OBJECT) {
        objContext->setVisible(false);
        winSearchObj->setVisible(false);
        SwitchActiveModeMenuBar(NULL);
        vObjectsPicked.clear();
        vObjectsHL.clear();
    }
}

SHR::But *State::EditingWW::MakeButton(int x, int y, Gfx16Icons icon, SHR::Container *dest, bool enable, bool visible,
                                       gcn::ActionListener *actionListener) {
    SHR::But *but = new SHR::But(GV->hGfxInterface, GV->sprIcons16[icon]);
    but->setDimension(gcn::Rectangle(0, 0, 18, 18));
    but->addActionListener(actionListener ? actionListener : mainListener);
    but->setEnabled(enable);
    but->setVisible(visible);
    dest->add(but, x, y);
    return but;
}

SHR::But *State::EditingWW::MakeButton(int x, int y, Gfx32Icons icon, SHR::Container *dest, bool enable, bool visible,
                                       gcn::ActionListener *actionListener) {
    SHR::But *but = new SHR::But(GV->hGfxInterface, GV->sprIcons[icon]);
    but->setDimension(gcn::Rectangle(0, 0, 32, 32));
    but->addActionListener(actionListener ? actionListener : mainListener);
    but->setEnabled(enable);
    but->setVisible(visible);
    dest->add(but, x, y);
    return but;
}

void State::EditingWW::ToggleFullscreen() {
    bMaximized = !bMaximized;

    const Platform::Rectangle area = Platform::WorkArea();
    if (bMaximized) {
        hge->System_SetState(HGE_BORDER_WIDTH, 0);
        Platform::SetWindowBounds(area);
    } else {
        hge->System_SetState(HGE_BORDER_WIDTH, 5);
        Platform::SetWindowBounds({area.x + (area.width - GV->iScreenW) / 2, area.y + (area.height - GV->iScreenH) / 2,
                                   GV->iScreenW, GV->iScreenH});
    }
    FixInterfacePositions();
}

void State::EditingWW::FixInterfacePositions() {
    conMain->setDimension(gcn::Rectangle(0, 0, hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT)));
    hAppMenu->setDimension(gcn::Rectangle(0, 0, hAppMenu->GetMenuWidth(),
                                          LAY_APPMENU_Y + LAY_APPMENU_H));
    MDI->SetY(LAY_MDI_Y);
    MDI->UpdateMaxTabSize();
    if (hParser) {
        int rulersOffset = hRulers->IsVisible() * 18;
#ifndef WAPMAP_ENABLE_IMGUI
        vPort->SetPos(1 + rulersOffset, LAY_VIEWPORT_Y + rulersOffset);
        vPort->Resize(hge->System_GetState(HGE_SCREENWIDTH) - 17 - rulersOffset + !bMaximized,
                      hge->System_GetState(HGE_SCREENHEIGHT) - vPort->GetY() - LAY_STATUS_H - 17);
#else
        vPort->SetPos(0, 0);
#endif
        sliHor->setDimension(gcn::Rectangle(vPort->GetX() - rulersOffset - 1, vPort->GetY() + vPort->GetHeight(),
                vPort->GetWidth() + rulersOffset + 3, 18
        ));
        sliVer->setDimension(gcn::Rectangle(vPort->GetX() + vPort->GetWidth() - !bMaximized, vPort->GetY() - rulersOffset,
                18, vPort->GetHeight() + rulersOffset - 2
        ));
        sliZoom->setPosition(hge->System_GetState(HGE_SCREENWIDTH) - 160, hge->System_GetState(HGE_SCREENHEIGHT) - 25);
    } else {
        vPort->SetPos(1, LAY_MODEBAR_Y);
        vPort->Resize(hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H - LAY_MODEBAR_Y - 9);
        winWelcome->setPosition(vPort->GetX() + (vPort->GetWidth() - winWelcome->getWidth()) / 2,
                                vPort->GetY() + (vPort->GetHeight() - winWelcome->getHeight()) / 2);
    }
    UpdateScrollBars();
    butMicroTileCB->setPosition(4, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H + 3);
    butMicroObjectCB->setPosition(32, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H + 3);
    butMicroCBPrev->setPosition(12, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H - 60);
    butMicroCBNext->setPosition(72, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H - 60);
    GV->Console->FixPos();
}

bool State::EditingWW::PromptExit() {
    bool canExit = true;
    GV->bPromptingExit = true;
    if (MDI->IsAnyDocUnsaved()) {
        while (canExit && MDI->GetDocsCount() > 0)
            canExit = MDI->CloseDocByIt(0);
    }
    GV->bPromptingExit = false;
    return canExit;
}

int State::EditingWW::Scr2WrdX(WWD::Plane *pl, int px) {
    float x = int(fCamX * (pl->GetMoveModX() / 100.0f) * fZoom) + px - vPort->GetX();
    if (!pl->GetFlag(WWD::Flag_p_MainPlane)) {
        x -= vPort->GetWidth() / 2.f * (1.0f - (pl->GetMoveModX() / 100.0f));
    }
    return x / fZoom;
}

int State::EditingWW::Scr2WrdY(WWD::Plane *pl, int py) {
    float y = int(fCamY * (pl->GetMoveModY() / 100.0f) * fZoom) + py - vPort->GetY();
    if (!pl->GetFlag(WWD::Flag_p_MainPlane)) {
        y -= vPort->GetHeight() / 2.f * (1.0f - (pl->GetMoveModY() / 100.0f));
    }
    return y / fZoom;
}

int State::EditingWW::Wrd2ScrX(WWD::Plane *pl, int x) {
    x = x * fZoom;
    x += vPort->GetX();
    x -= int(fCamX * (pl->GetMoveModX() / 100.0f) * fZoom);
    if (!pl->GetFlag(WWD::Flag_p_MainPlane)) {
        x += vPort->GetWidth() / 2.f * (1.0f - (pl->GetMoveModX() / 100.0f));
    }
    return x;
}

int State::EditingWW::Wrd2ScrY(WWD::Plane *pl, int y) {
    y = y * fZoom;
    y += vPort->GetY();
    y -= int(fCamY * (pl->GetMoveModY() / 100.0f) * fZoom);
    if (!pl->GetFlag(WWD::Flag_p_MainPlane)) {
        y += vPort->GetHeight() / 2.f * (1.0f - (pl->GetMoveModY() / 100.0f));
    }
    return y;
}

int State::EditingWW::Wrd2ScrXrb(WWD::Plane *pl, int x) {
    x = x * fZoom;
    x -= int(fCamX * (pl->GetMoveModX() / 100.0f) * fZoom);
    if (!pl->GetFlag(WWD::Flag_p_MainPlane)) {
        x += vPort->GetWidth() / 2.f * (1.0f - (pl->GetMoveModX() / 100.0f));
    }
    return x;
}

void State::EditingWW::MoveMouseToWorld(WWD::Plane *pl, int x, int y) {
    const int screenX = Wrd2ScrX(pl, x), screenY = Wrd2ScrY(pl, y);
#ifdef WAPMAP_ENABLE_IMGUI
    MDI->MoveMouseToMap(screenX, screenY);
#else
    hge->Input_SetMousePos(screenX, screenY);
#endif
}

int State::EditingWW::Wrd2ScrYrb(WWD::Plane *pl, int y) {
    y = y * fZoom;
    y -= int(fCamY * (pl->GetMoveModY() / 100.0f) * fZoom);
    if (!pl->GetFlag(WWD::Flag_p_MainPlane)) {
        y += vPort->GetHeight() / 2.f * (1.0f - (pl->GetMoveModY() / 100.0f));
    }
    return y;
}


void State::EditingWW::SyncAttribMenuWithTile() {
    if (itpSelectedTile == -1) return;
    int dx, dy;
    winTileProp->getAbsolutePosition(dx, dy);
    delete hTempAttrib;
    WWD::TileAttrib *attrib = hParser->GetTileAttribs(itpSelectedTile);
    if (!attrib) {
        hTempAttrib = nullptr;
        return;
    }

    char tmp[64];
    sprintf(tmp, "%d", attrib->getWidth());
    tftpW->setText(tmp);
    sprintf(tmp, "%d", attrib->getHeight());
    tftpH->setText(tmp);

    int inside = 0;

    switch (attrib->getType()) {
        case WWD::AttribType_Single: {
            inside = ((WWD::SingleTileAttrib *) attrib)->getAttrib();
            hTempAttrib = new WWD::SingleTileAttrib((WWD::SingleTileAttrib *) attrib);
            rbtpSingle->setSelected(true);
            tftpX1->setVisible(false);
            tftpY1->setVisible(false);
            tftpX2->setVisible(false);
            tftpY2->setVisible(false);
            for (auto &pRadBut : rbtpOut)
                pRadBut->setVisible(false);
            winTileProp->setDimension(gcn::Rectangle(dx, dy, 300, 260));
            break;
        }
        case WWD::AttribType_Double: {
            inside = ((WWD::DoubleTileAttrib *) attrib)->getInsideAttrib();
            int outside = ((WWD::DoubleTileAttrib *) attrib)->getOutsideAttrib();
            hTempAttrib = new WWD::DoubleTileAttrib((WWD::DoubleTileAttrib *) attrib);
            rbtpDouble->setSelected(true);
            tftpX1->setVisible(true);
            tftpY1->setVisible(true);
            tftpX2->setVisible(true);
            tftpY2->setVisible(true);
            for (int i = 0; i < 5; i++) {
                rbtpOut[i]->setVisible(true);
            }
            rbtpOut[outside >= WWD::Attrib_Unknown ? 0 : outside]->setSelected(true);
            auto mask = ((WWD::DoubleTileAttrib *) attrib)->getMask();
            sprintf(tmp, "%d", std::abs(mask.x1));
            tftpX1->setText(tmp);
            sprintf(tmp, "%d", std::abs(mask.y1));
            tftpY1->setText(tmp);
            sprintf(tmp, "%d", std::abs(mask.x2));
            tftpX2->setText(tmp);
            sprintf(tmp, "%d", std::abs(mask.y2));
            tftpY2->setText(tmp);
            winTileProp->setDimension(gcn::Rectangle(dx, dy, 300, 350));
            break;
        }
        case WWD::AttribType_Mask: {
            hTempAttrib = new WWD::MaskTileAttrib((WWD::MaskTileAttrib *) attrib);
            rbtpMask->setSelected(true);
            tftpX1->setVisible(false);
            tftpY1->setVisible(false);
            tftpX2->setVisible(false);
            tftpY2->setVisible(false);
            for (auto &pRadBut : rbtpOut)
                pRadBut->setVisible(false);
            winTileProp->setDimension(gcn::Rectangle(dx, dy, 300, 260));
            break;
        }
    }

    // Games with their own kinds of ground have more of them than there are buttons.
    if (inside >= WWD::Attrib_Unknown) for (auto *button : rbtpIn) button->setSelected(false);
    else rbtpIn[inside]->setSelected(true);
}

std::vector<WWD::Object *> State::EditingWW::GetObjectsInArea(WWD::Plane *plane, int x, int y, int w, int h) {
    std::vector<WWD::Object *> vec;
    for (int obit = 0; obit < plane->GetObjectsCount(); obit++) {
        WWD::Object *obj = plane->GetObjectByIterator(obit);
        float posx = obj->GetParam(WWD::Param_LocationX), posy = obj->GetParam(WWD::Param_LocationY);
        hgeSprite *spr = SprBank->GetObjectSprite(obj);
        float x1, y1, x2, y2;

        float hsx, hsy;
        spr->GetHotSpot(&hsx, &hsy);
        float sprw = spr->GetWidth() / 2, sprh = spr->GetHeight() / 2;
        hsx -= sprw;
        hsy -= sprh;
        x1 = posx - sprw - hsx;
        y1 = posy - sprw - hsx;
        x2 = posx + sprw - hsy;
        y2 = posy + sprw - hsy;

        if ((x1 > x && x1 < x + w) || (y1 > y && y1 < y + h) ||
            (x2 > x && x2 < x + w) || (y2 > y && y2 < y + h)) {
            vec.push_back(obj);
        }
    }
    return vec;
}

void State::EditingWW::GfxRestore() {
    vPort->GfxLost();
    if (hParser != NULL)
        for (int i = 0; i < hParser->GetPlanesCount(); i++) {
            if (hPlaneData[i]->hRB != NULL)
                hPlaneData[i]->hRB->GfxLost();
        }
    vPort->MarkToRedraw();
}

// The objects being edited stay on the map, and its history waits for the end of the edit.
void State::EditingWW::SuspendObjectEdit() {
    hEditObj->Suspend();
    MDI->GetActiveDoc()->objectEdit = {hEditObj, bEditObjDelete, GV->tempObjBeingCreated};
    hEditObj = nullptr;
    bEditObjDelete = false;
    GV->tempObjBeingCreated = nullptr;
    SetTool(EWW_TOOL_NONE);
}

void State::EditingWW::ResumeObjectEdit() {
    const auto edit = std::exchange(MDI->GetActiveDoc()->objectEdit, {});
    if (!edit.editor) return;
    SetTool(EWW_TOOL_NONE);
    SetMode(EWW_MODE_OBJECT);
    hEditObj = edit.editor;
    SetTool(EWW_TOOL_EDITOBJ);
    bEditObjDelete = edit.creating;
    GV->tempObjBeingCreated = edit.created;
    hEditObj->Resume();
}

void State::EditingWW::DropObjectEdit() {
    if (iActiveTool != EWW_TOOL_EDITOBJ) return;
    SetTool(EWW_TOOL_NONE);
    bEditObjDelete = false;
}

bool State::EditingWW::HasUnappliedObjectEdit(const DocumentData *document) const {
    if (document != MDI->GetActiveDoc())
        return document->objectEdit.editor && document->objectEdit.editor->HasUnappliedChanges(document->objectEdit.creating);
    return iActiveTool == EWW_TOOL_EDITOBJ && hEditObj->HasUnappliedChanges(bEditObjDelete);
}

void State::EditingWW::PrepareForDocumentSwitch() {
    if (hParser == NULL) return;
    const bool editing = iActiveTool == EWW_TOOL_EDITOBJ;
    if (editing) SuspendObjectEdit();
    // a tool that works on objects can't go on in another map
    if (iMode == EWW_MODE_OBJECT && iActiveTool != EWW_TOOL_NONE) SetTool(EWW_TOOL_NONE);
    toolsaCameFromObjProps = false;
    if (!editing) UndoFinishObjectEdit(false);
    if (bUndoStrokeActive) UndoEnd();
    bDragSelection = bDragDropScroll = false;
    StoreDocumentState();
    SwitchPlane();
}

void State::EditingWW::StoreDocumentState() {
    if (hParser == NULL) return;
    MDI->GetActiveDoc()->fCamX = fCamX;
    MDI->GetActiveDoc()->fCamY = fCamY;
    MDI->GetActiveDoc()->iSelectedPlane = hmbTile->ddActivePlane->getSelected();
    MDI->GetActiveDoc()->vObjectsPicked = vObjectsPicked;
    MDI->GetActiveDoc()->fZoom = fZoom;
    MDI->GetActiveDoc()->hPlaneData = hPlaneData;
    MDI->GetActiveDoc()->hStartingPosObj = hStartingPosObj;
    MDI->GetActiveDoc()->iTileSelectX1 = iTileSelectX1;
    MDI->GetActiveDoc()->iTileSelectY1 = iTileSelectY1;
    MDI->GetActiveDoc()->iTileSelectX2 = iTileSelectX2;
    MDI->GetActiveDoc()->iTileSelectY2 = iTileSelectY2;
}

void State::EditingWW::SyncLogicBrowser() {
    bool validSelect = (lbbrlLogicList->getSelected() >= 0 &&
                        lbbrlLogicList->getSelected() < hCustomLogics->getNumberOfElements());
    if (validSelect) {
        if (!bLogicBrowserExpanded) ExpandLogicBrowser();

        cCustomLogic *logic = hCustomLogics->GetAssetByIterator(lbbrlLogicList->getSelected());
        cFile f = logic->GetFile();
        labbrlLogicNameV->setCaption(logic->GetName());
        std::string path = logic->GetPath();
        if (path.length() > 50) {
            path[47] = '.';
            path[48] = '.';
            path[49] = '.';
            path[50] = '\0';
            path.resize(50);
        }
#ifdef _WIN32
        for (auto &it : path) {
            if (it == '/') it = '\\';
        }
#endif
        labbrlFilePathV->setCaption(path);
        char *szFileSize = SHR::FormatSize(f.hFeed->GetFileSize(f.strPath.c_str()));
        labbrlFileSizeV->setCaption(szFileSize);
        delete[] szFileSize;
        labbrlFileChecksumV->setCaption(logic->GetHash());
        szFileSize = SHR::FormatTimeFromUnix(f.hFeed->GetFileModTime(f.strPath.c_str()));
        labbrlFileModDateV->setCaption(szFileSize);
        delete[] szFileSize;
    } else if (bLogicBrowserExpanded) {
        FoldLogicBrowser();
    }

    labbrlLogicNameV->adjustSize();
    labbrlFileSizeV->adjustSize();
    labbrlFileChecksumV->adjustSize();
    labbrlFileModDateV->adjustSize();
    labbrlFilePathV->adjustSize();
}

void State::EditingWW::DocumentSwitched() {
#ifdef WAPMAP_ENABLE_IMGUI
    Viewport *nextViewport = MDI->GetActiveDoc()
        ? MDI->GetActiveDoc()->hViewport
        : hDefaultViewport;
    if (vPort && vPort != nextViewport) vPort->SetCompositeEnabled(false);
    if (nextViewport && MDI->GetActiveDoc()) nextViewport->SetCompositeEnabled(true);
    if (nextViewport && vPort != nextViewport) {
        if (vPort && conMain) conMain->remove(vPort->GetWidget());
        vPort = nextViewport;
        vPort->SetPos(0, 0);
        conMain->add(vPort->GetWidget(), 0, 0);
        conMain->moveToTop(vPort->GetWidget());
    }
#else
    if (vPort != hDefaultViewport) {
        if (vPort && conMain) conMain->remove(vPort->GetWidget());
        vPort = hDefaultViewport;
        vPort->SetPos(0, LAY_VIEWPORT_Y);
        conMain->add(vPort->GetWidget(), vPort->GetX(), vPort->GetY());
        conMain->moveToTop(vPort->GetWidget());
    }
#endif
    vObjectsHL.clear();

    // selections in the assets window are indices (and a sound pointer) into the banks of the previous document
    dbAssetsImg->setSelected(-1, false);
    dbFramesImg->setSelected(-1, false);
    sadbFramesImg->setVisible(false);
    dbAssetsAni->setSelected(-1, false);
    dbFramesAni->setSelected(-1, false);
    sadbFramesAni->setVisible(false);
    tfdbAniImageSet->setText("");
    fdbAniTimer = 0;
    dbAssetsSnd->setSelected(-1, false);
    spdbSounds->SetAsset(NULL);

    sliVer->setVisible(MDI->GetActiveDoc() != NULL);
    sliHor->setVisible(MDI->GetActiveDoc() != NULL);
#ifdef WAPMAP_ENABLE_IMGUI
    sliVer->setVisible(false);
    sliHor->setVisible(false);
#endif
    winWelcome->setVisible(MDI->GetActiveDoc() == NULL);
    sliZoom->setVisible(MDI->GetActiveDoc() != NULL);
    butMicroTileCB->setVisible(MDI->GetActiveDoc() != NULL);
    butMicroObjectCB->setVisible(MDI->GetActiveDoc() != NULL);
    butMicroCBPrev->setVisible(MDI->GetActiveDoc() != NULL && (bShowTileCb || bShowObjCb));
    butMicroCBNext->setVisible(MDI->GetActiveDoc() != NULL && (bShowTileCb || bShowObjCb));
    if (MDI->GetActiveDoc() == NULL) {
        winLogicBrowser->setVisible(false);
        if (conCrashRetrieve != NULL) {
            winWelcome->remove(conCrashRetrieve);
            delete conCrashRetrieve;
            conCrashRetrieve = NULL;
            winWelcome->add(conRecentFiles, 0, winWelcome->getHeight() + 50);
            winWelcome->setY(vPort->GetY() + vPort->GetHeight() / 2 - winWelcome->getHeight() / 2);
        }
        SetTool(EWW_TOOL_NONE);
        SwitchActiveModeMenuBar(NULL);
        hParser = NULL;
        ddpmTileSet->setListModel(0);
        lbbrlLogicList->setListModel(0);
        InitEmpty();
        vPort->MarkToRedraw();
        hAppMenu->SyncDocumentSwitched();
        hNativeController->SyncDocumentSwitched();
        hDataCtrl = NULL;
        hPalettesBank = NULL;
        hwinPaletteBrowser->OnDocumentChange(); // the list still points to the bank of the closed map

        for (cWindow* win : hWindows) {
            win->Close();
        }

        winTileProp->setVisible(false);
        FixInterfacePositions();
        iTileSelectX1 = iTileSelectY1 = iTileSelectX2 = iTileSelectY2 = -1;
        return;
    }

    iTileSelectX1 = MDI->GetActiveDoc()->iTileSelectX1;
    iTileSelectY1 = MDI->GetActiveDoc()->iTileSelectY1;
    iTileSelectX2 = MDI->GetActiveDoc()->iTileSelectX2;
    iTileSelectY2 = MDI->GetActiveDoc()->iTileSelectY2;

    cbutActiveMode->setVisible(true);

    hParser = MDI->GetActiveDoc()->hParser;
    SprBank = MDI->GetActiveDoc()->hSprBank;
    hTileset = MDI->GetActiveDoc()->hTilesBank;
    hSndBank = MDI->GetActiveDoc()->hSndBank;
    hAniBank = MDI->GetActiveDoc()->hAniBank;
    hCustomLogics = MDI->GetActiveDoc()->hCustomLogicBank;
    hPalettesBank = MDI->GetActiveDoc()->hPalettesBank;
    hDataCtrl = MDI->GetActiveDoc()->hDataCtrl;
    hPlaneData = MDI->GetActiveDoc()->hPlaneData;
    fZoom = MDI->GetActiveDoc()->fZoom;
    fDestZoom = MDI->GetActiveDoc()->fZoom;

    lbbrlLogicList->setListModel(hCustomLogics);
    if (winLogicBrowser->isVisible()) {
        SyncLogicBrowser();
    }

    float fZ = 0;
    if (fZoom > 1) {
        fZ += (fZoom - 1.0) * 5.0f;
    } else if (fZoom < 1.0f) {
        fZ -= ((1.0f - fZoom) / 0.9f) * 5.0f;
    }
    sliZoom->setValue(fZ);

    for (int i = 0; i < hParser->GetPlanesCount(); i++)
        if (hParser->GetPlane(i)->GetFlags() & WWD::Flag_p_MainPlane) {
            plMain = hParser->GetPlane(i);
            break;
        }

    hStartingPosObj = MDI->GetActiveDoc()->hStartingPosObj;

    hmbTile->ddActivePlane->setSelected(MDI->GetActiveDoc()->iSelectedPlane);

    vObjectsPicked = MDI->GetActiveDoc()->vObjectsPicked;
    if (MDI->GetActiveDoc()->fCamX != -1 && MDI->GetActiveDoc()->fCamY != -1) {
        fCamX = MDI->GetActiveDoc()->fCamX;
        fCamY = MDI->GetActiveDoc()->fCamY;
    } else {
        ShowStartLocation();
    }
    vPort->MarkToRedraw();

    hmbTile->DocumentSwitched();
    hmbObject->DocumentSwitched();

    SyncWorldOptionsWithParser();
    lbpmPlanes->setSelected(-1);
    SyncPlaneProperties();

    // the previous map could have more planes
    if (ddmsPlane->getSelected() < 0 || ddmsPlane->getSelected() >= hParser->GetPlanesCount())
        ddmsPlane->setSelected(MDI->GetActiveDoc()->iSelectedPlane, false);

    char tmp[128];
    sprintf(tmp, GETL(Lang_MapShotDimensions),
            int(hParser->GetPlane(ddmsPlane->getSelected())->GetPlaneWidthPx() * (slimsScale->getValue() / 100)),
            int(hParser->GetPlane(ddmsPlane->getSelected())->GetPlaneHeightPx() * (slimsScale->getValue() / 100)));
    labmsDimensions->setCaption(tmp);
    labmsDimensions->adjustSize();

    char *filename = 0;
    if (strlen(hParser->GetFilePath()) > 0)
        filename = SHR::GetFile(hParser->GetFilePath());
    else {
        const char *str = GETL2S("NewMap", "NewDoc");
        filename = new char[strlen(str) + 1];
        strcpy(filename, str);
    }
    cMDI::UpdateWindowTitle(filename, MDI->GetActiveDoc()->bSaved);

    itpSelectedTile = -1;
    auto tileSet = hTileset->GetSet(hParser->GetMainPlane()->GetImageSet(0));
    if (tileSet && tileSet->GetTilesCount() > 0)
        itpSelectedTile = tileSet->GetTileByIterator(0)->GetID();
    sprintf(tmp, "%d", itpSelectedTile);
    tftpTileID->setText(tmp);
    SyncAttribMenuWithTile();

    UpdateSearchResults();

    char *path, *filewithoutex;
    if (strlen(hParser->GetFilePath()) > 0) {
        path = SHR::GetDir(hParser->GetFilePath());
    } else {
        path = SHR::GetDir(Platform::NarrowPath(Platform::ApplicationDirectory()).c_str());
    }
    filewithoutex = SHR::GetFileWithoutExt(filename);
    const std::string pathtemp = Platform::NarrowPath(std::filesystem::path(path) / (std::string(filewithoutex) + ".jpg"));
    delete[] path;
    delete[] filename;
    delete[] filewithoutex;
    tfmsSaveAs->setText(pathtemp, true);

    hInvCtrl->MapSwitch();
    // object mode is only valid on the main plane
    if (iMode == EWW_MODE_OBJECT && !(GetActivePlane()->GetFlags() & WWD::Flag_p_MainPlane)) {
        SetTool(EWW_TOOL_NONE);
        SetMode(EWW_MODE_TILE);
    }
    hAppMenu->SyncDocumentSwitched();
    hNativeController->SyncDocumentSwitched(hParser);

    for (cWindow* win : hWindows) {
        win->OnDocumentChange();
    }

    if (hmbActive == 0) {
        cbutActiveMode->simulateAction();
        //SwitchActiveModeMenuBar(cbutActiveMode->getSelectedEntryID() ? (cModeMenuBar*)hmbObject : (cModeMenuBar*)hmbTile);
    }
    ResumeObjectEdit();
    FixInterfacePositions();
}

void State::EditingWW::SetZoom(float fZ) {
    if (GV->bSmoothZoom) {
        fDestZoom = fZ;
    } else {
        fDestZoom = fZoom = fZ;
    }
}

void State::EditingWW::FileDraggedIn() {
    draggedFilesIn = true;

    int i = 0;
    auto& files = hge->System_GetDraggedFiles();
    for (auto it = files.begin(); it != files.end();) {
        const char* dot = strrchr(it->c_str(), '.');
        if (!dot) {
            it = files.erase(it);
            continue;
        }
        char* ext = SHR::ToLower(dot + 1);
        if (std::none_of(GV->games.GetGames().begin(), GV->games.GetGames().end(),
                         [&](const auto &game) { return game->GetInfo().extension == ext; })) {
            it = files.erase(it);
        } else {
            if (i < 10) sprDraggedFileIcon[i] = Games::GetFileIcon(it->c_str());

            ++it;
            ++i;
        }
        delete[] ext;
    }
}

void State::EditingWW::FileDraggedOut() {
    draggedFilesIn = false;
}

void State::EditingWW::FileDropped() {
    for (auto filepath : hge->System_GetDraggedFiles()) {
        vstrMapsToLoad.push_back(filepath.c_str());
    }
    draggedFilesIn = false;
}

void State::EditingWW::ApplicationStartup() {
    if (GV->szCmdLine[0] != '\0') {
        if (GV->szCmdLine[0] == '"') {
            int str_length = GV->szCmdLine.length() - 1;
            char *tmp = new char[str_length];
            for (int i = 1; i < str_length; i++)
                tmp[i - 1] = GV->szCmdLine[i];
            tmp[str_length - 1] = '\0';
            GV->editState->vstrMapsToLoad.emplace_back(tmp);
        } else if (GV->szCmdLine[0] == '-') {
            if (!GV->szCmdLine.compare("-clearBrush")) {
                GV->Console->Print("Cleaning brushes dir...");
                for (const auto &file : SHR::ListDirectory("brush")) {
                    const std::string path = "brush/" + file.strName;
                    std::string extension = std::filesystem::path(path).extension().string();
                    std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
                    if (extension == ".lua" && remove(path.c_str()) == 0)
                        GV->Console->Printf("- Deleted ~y~%s~w~", file.strName.c_str());
                }
            }
        } else {
            GV->editState->vstrMapsToLoad.emplace_back(GV->szCmdLine);
        }
    }
}

State::EditingWW::WorldLayout State::EditingWW::GetWorldLayout() {
    WorldLayout layout;
    const auto has = [&](const char *field) { return Games::HasMapField(*hParser, field); };
    int y = 15;
    const auto startGroup = [&] {
        if (y == 15) return;
        layout.separators.push_back(y + 3);
        y += 10;
    };
    const auto addRows = [&](int first, std::initializer_list<const char *> fields) {
        bool started = false;
        for (const char *field : fields) {
            int &row = layout.rows[first++] = -1;
            if (!has(field)) continue;
            if (!std::exchange(started, true)) startGroup();
            row = y;
            y += 25;
        }
    };
    addRows(0, {"name", "author", "date"});
    addRows(3, {"rezPath", "tilesPath", "palettePath", "exePath"});
    startGroup();
    layout.checkboxes = y;
    if (has("compression")) layout.compression = 5;
    if (has("useZ")) layout.useZ = layout.compression < 0 ? 5 : 250;
    if (layout.compression >= 0 || layout.useZ >= 0) y += 25;
    layout.buttons = y;
    layout.height = y + 55;
    return layout;
}

void State::EditingWW::SyncWorldOptionsWithParser() {
    const auto layout = GetWorldLayout();
    const std::pair<gcn::Widget *, gcn::Widget *> rows[] = {{labwpName, tfwpName}, {labwpAuthor, tfwpAuthor}, {labwpDate, tfwpDate},
        {labwpREZ, tfwpREZ}, {labwpTiles, tfwpTiles}, {labwpPalette, tfwpPalette}, {labwpExe, tfwpExe}};
    for (size_t i = 0; i < layout.rows.size(); ++i)
        for (auto *widget : {rows[i].first, rows[i].second}) {
            widget->setVisible(layout.rows[i] >= 0);
            widget->setY(layout.rows[i]);
        }
    for (const auto &[box, x] : {std::pair(cbwpCompress, layout.compression), std::pair(cbwpZCoord, layout.useZ)}) {
        box->setVisible(x >= 0);
        box->setPosition(x, layout.checkboxes);
    }
    butwpSave->setY(layout.buttons);
    butwpCancel->setY(layout.buttons);
    winWorld->setHeight(layout.height);

    tfwpName->setText(hParser->GetName());
    tfwpAuthor->setText(hParser->GetAuthor());
    tfwpDate->setText(hParser->GetDate());
    tfwpREZ->setText(hParser->GetRezPath());
    tfwpTiles->setText(hParser->GetTilesPath());
    tfwpPalette->setText(hParser->GetPalettePath());
    tfwpExe->setText(hParser->GetExePath());

    /*char tmp[256];
    sprintf(tmp, "%d", MDI->GetActiveDoc()->iMapBuild);
    tfwpMapBuild->setText(tmp);

    if (MDI->GetActiveDoc()->iWapMapBuild <= 0) {
        sprintf(tmp, "%s", "WapWorld");
    } else {
        sprintf(tmp, "WapMap v%s (b%d)", MDI->GetActiveDoc()->strWapMapVersion.c_str(),
                MDI->GetActiveDoc()->iWapMapBuild);
    }
    tfwpWapVersion->setText(tmp);

    tfwpMapVersion->setText(MDI->GetActiveDoc()->strMapVersion);
    tbwpMapDescription->setText(MDI->GetActiveDoc()->strMapDescription);*/

    cbwpCompress->setSelected(hParser->GetFlag(WWD::Flag_w_Compress));
    cbwpZCoord->setSelected(hParser->GetFlag(WWD::Flag_w_UseZCoords));
}

bool State::EditingWW::SaveWorldOptions() {
    if (!hParser) return false;
    // What isn't in the window stays as it is. An empty text is only a mistake when there was some before: many games leave
    // out some of them.
    const auto has = [&](const char *field) { return Games::HasMapField(*hParser, field); };
    const auto isCleared = [&](const char *field, SHR::TextField *text, const char *before) {
        return has(field) && text->getText().empty() && *before;
    };
    if (isCleared("name", tfwpName, hParser->GetName())) {
        GV->StateMgr->Push(
                new State::Dialog(PRODUCT_NAME, GETL2S("MapProperties", "NoName"), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK));
        return false;
    }
    if (isCleared("author", tfwpAuthor, hParser->GetAuthor())) {
        GV->StateMgr->Push(
                new State::Dialog(PRODUCT_NAME, GETL2S("MapProperties", "NoAuthor"), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK));
        return false;
    }
    if (isCleared("rezPath", tfwpREZ, hParser->GetRezPath())) {
        GV->StateMgr->Push(
                new State::Dialog(PRODUCT_NAME, GETL2S("MapProperties", "NoRez"), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK));
        return false;
    }
    if (isCleared("tilesPath", tfwpTiles, hParser->GetTilesPath())) {
        GV->StateMgr->Push(
                new State::Dialog(PRODUCT_NAME, GETL2S("MapProperties", "NoTiles"), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK));
        return false;
    }
    if (isCleared("palettePath", tfwpPalette, hParser->GetPalettePath())) {
        GV->StateMgr->Push(
                new State::Dialog(PRODUCT_NAME, GETL2S("MapProperties", "NoPalette"), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK));
        return false;
    }
    if (isCleared("exePath", tfwpExe, hParser->GetExePath())) {
        GV->StateMgr->Push(
                new State::Dialog(PRODUCT_NAME, GETL2S("MapProperties", "NoExe"), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK));
        return false;
    }
    winWorld->setVisible(false);
    UndoBegin("MapProperties");
    UndoSnapshotProperties();
    bool bchange = false;
    if (has("name") && strcmp(hParser->GetName(), tfwpName->getText().c_str()) != 0) {
        bchange = true;
        char *fixname = FixLevelName(Games::GetInfo(hParser->GetGame()).levelsCount, hParser->GetBaseLevel(), tfwpName->getText().c_str());
        hParser->SetName(fixname);
        tfwpName->setText(fixname);
        delete[] fixname;
    }
    if (has("author") && strcmp(hParser->GetAuthor(), tfwpAuthor->getText().c_str()) != 0) {
        bchange = 1;
        hParser->SetAuthor(tfwpAuthor->getText().c_str());
    }
    if (has("rezPath") && strcmp(hParser->GetRezPath(), tfwpREZ->getText().c_str()) != 0) {
        bchange = 1;
        hParser->SetRezPath(tfwpREZ->getText().c_str());
    }
    if (has("tilesPath") && strcmp(hParser->GetTilesPath(), tfwpTiles->getText().c_str()) != 0) {
        bchange = 1;
        hParser->SetTilesPath(tfwpTiles->getText().c_str());
    }
    if (has("palettePath") && strcmp(hParser->GetPalettePath(), tfwpPalette->getText().c_str()) != 0) {
        bchange = 1;
        hParser->SetPalettePath(tfwpPalette->getText().c_str());
    }
    if (has("exePath") && strcmp(hParser->GetExePath(), tfwpExe->getText().c_str()) != 0) {
        bchange = 1;
        hParser->SetExePath(tfwpExe->getText().c_str());
    }
    if (has("compression") && hParser->GetFlag(WWD::Flag_w_Compress) != cbwpCompress->isSelected()) {
        bchange = 1;
        hParser->SetFlag(WWD::Flag_w_Compress, cbwpCompress->isSelected());
    }
    if (has("useZ") && hParser->GetFlag(WWD::Flag_w_UseZCoords) != cbwpZCoord->isSelected()) {
        bchange = 1;
        hParser->SetFlag(WWD::Flag_w_UseZCoords, cbwpZCoord->isSelected());
    }

    /*if (MDI->GetActiveDoc()->strMapDescription.compare(tbwpMapDescription->getText()) != 0) {
        bchange = 1;
        MDI->GetActiveDoc()->strMapDescription = tbwpMapDescription->getText();
    }
    if (MDI->GetActiveDoc()->strMapVersion.compare(tfwpMapVersion->getText()) != 0) {
        bchange = 1;
        MDI->GetActiveDoc()->strMapVersion = tfwpMapVersion->getText();
    }
    if (MDI->GetActiveDoc()->iMapBuild != atoi(tfwpMapBuild->getText().c_str())) {
        bchange = 1;
        MDI->GetActiveDoc()->iMapBuild = atoi(tfwpMapBuild->getText().c_str());
    }*/
    UndoEnd();
    if (bchange)
        MarkUnsaved();
    return true;
}

void State::EditingWW::UpdateSettings() {
    //cboptShowWelcomeScreen->setSelected(GV->bShowWelcomeScreen);
}

void State::EditingWW::MruListUpdated() {
    GV->Console->Printf("Reloading recent files...");
    for (int i = 0; i < 10; i++) {
        if (lnkLastOpened[i] != 0) {
            delete lnkLastOpened[i];
            lnkLastOpened[i] = 0;
        }
    }

    labLoadLastOpened->setVisible(hMruList->IsValid());

    if (hMruList->IsValid()) {
        for (int i = 0; i < hMruList->GetFilesCount(); i++) {
            const std::string tmp = ShortenPath(hMruList->GetRecentlyUsedFile(i), 400);

            bool known;
            hgeSprite *ico = Games::GetFileIcon(hMruList->GetRecentlyUsedFile(i), &known);
            sprLastOpened[i] = ico;

            lnkLastOpened[i] = new SHR::Link(tmp, ico);
            lnkLastOpened[i]->adjustSize();
            lnkLastOpened[i]->setEnabled(known);
            lnkLastOpened[i]->addActionListener(mainListener);
            conRecentFiles->add(lnkLastOpened[i], 0, 25 + i * 25);
        }

        // the list could have grown since it was added to the welcome screen, which would clip it
        if (conRecentFiles->getParent() == winWelcome) {
            winWelcome->setSize(std::max(winWelcome->getWidth(), conRecentFiles->getX() + conRecentFiles->getWidth()),
                                std::max(winWelcome->getHeight(), conRecentFiles->getY() + conRecentFiles->getHeight()));
        }
    }
    GV->Console->Printf("Reloading main context...");
    hAppMenu->SyncMRU();
    GV->Console->Printf("Done.");
}

bool State::EditingWW::ValidateLevelName(int iLevelsCount, const char *name, bool bAllowNoNum) {
    bool bFoundNum = false;
    for (int i = 0; i < strlen(name); i++) {
        if (name[i] >= 0x30 && name[i] <= 0x39) {
            if (bFoundNum) return 0;
            bFoundNum = 1;
            int v = name[i] - 0x30;
            if (i + 1 < strlen(name) && name[i + 1] >= 0x30 && name[i + 1] <= 0x39) {
                v *= 10;
                v += name[i + 1] - 0x30;
                i++;
            }
            if (iLevelsCount > 0 && v > iLevelsCount) return 0;
        }
    }
    return bAllowNoNum ? 1 : bFoundNum;
}

char *State::EditingWW::FixLevelName(int iLevelsCount, int iBaseLvl, const char *name) {
    if (ValidateLevelName(iLevelsCount, name, false)) {
        char *r = new char[strlen(name) + 1];
        strcpy(r, name);
        return r;
    }
    char *t = new char[strlen(name) + 1 + 6];
    int offset = 0;
    for (int i = 0; i <= strlen(name); i++) {
        if (name[i] >= 0x30 && name[i] <= 0x39) {
            offset++;
            continue;
        }
        t[i - offset] = name[i];
    }
    char *r = new char[strlen(t) + 6];
    sprintf(r, "%s (%d)", t, iBaseLvl);
    delete[] t;
    return r;
}

void State::EditingWW::AppFocus(bool bGain) {
    bWindowFocused = bGain;
    if (!bGain && iActiveTool == EWW_TOOL_BRUSHOBJECT && bUndoStrokeActive) {
        UndoEnd();
        bObjBrushDrawing = false;
    }
    if (!bGain && iMode == EWW_MODE_TILE) {
        if (bUndoStrokeActive) UndoEnd();
        iTileDrawStartX = iTileDrawStartY = -1;
        iLastBrushPlacedX = iLastBrushPlacedY = -1;
        vTileGhosting.clear();
    }
}

void State::EditingWW::TextEditMoveToNextTile(bool saving) {
    WWD::Tile* tile = GetActivePlane()->GetTile(iTileWriteIDx, iTileWriteIDy);
    if (!tile) return;
    if (saving) {
        UndoBegin("EditTileID");
        UndoSnapshotTiles(GetActivePlane());
        const char* text = tfWriteID->getText().c_str();
        if (text[0] == 'f' || text[0] == 'F') {
            if (!tile->IsFilled()) {
                tile->SetFilled();
                MarkUnsaved();
            }
        } else {
            int tid = atoi(text);
            if (tid == 0) {
                if (!tile->IsInvisible()) {
                    tile->SetInvisible();
                    MarkUnsaved();
                }
            } else if (tile->GetID() != tid || tile->IsInvisible() || tile->IsFilled()) {
                tile->SetID(tid);
                MarkUnsaved();
            }
        }
        hPlaneData[GetActivePlaneID()]->bUpdateBuffer = true;
        UndoEnd();
    }
    if (++iTileWriteIDx == GetActivePlane()->GetPlaneWidth()) {
        fCamX = 0;
        iTileWriteIDx = 0;
        if (++iTileWriteIDy == GetActivePlane()->GetPlaneHeight()) {
            iTileWriteIDy = 0;
            tile = GetActivePlane()->GetTile(0);
            fCamY = 0;
        } else {
            fCamY += GetActivePlane()->GetTileHeight() / fZoom;
        }
    } else {
        fCamX += GetActivePlane()->GetTileWidth() / fZoom;
    }

    tile = GetActivePlane()->GetTile(iTileWriteIDx, iTileWriteIDy);

    if (tile->IsFilled()) {
        tfWriteID->setText("FILL");
    } else if (tile->IsInvisible()) {
        tfWriteID->setText("0");
    } else {
        tfWriteID->setText(std::to_string(tile->GetID()));
    }

    tfWriteID->setSelectionPosition(0);
    tfWriteID->setCaretPosition(tfWriteID->getText().length());
    tfWriteID->requestFocus();
    vPort->MarkToRedraw();
}

void State::EditingWW::showObjectModeContextMenu(MouseEvent& mouseEvent) {
    contextX = mouseEvent.getX() + vPort->GetX();
    contextY = mouseEvent.getY() + vPort->GetY();

    if (vObjectsPicked.empty() && vObjectsHL.empty()) {
        vObjectsHL.clear();
        vPort->MarkToRedraw();

        bool canTestFromPos = hNativeController->CanStartAnywhere() &&
                              strlen(hParser->GetFilePath()) > 0;
        if (iCurObjCbE == CLIPBOARD_IS_EMPTY) {
            conmodAtEmpty->GetElementByID(OBJMENU_TESTFROMHERE)->SetEnabled(canTestFromPos);
            objContext->SetModel(conmodAtEmpty);
        } else {
            char ncap[256];
            if (arvObjectClipboard[iCurObjCbE]->size() == 1)
                sprintf(ncap, "%s: ~y~%s~l~", GETL(Lang_Paste), arvObjectClipboard[iCurObjCbE]->front()->GetLogic());
            else
                sprintf(ncap, "%s: ~y~%s~l~", GETL(Lang_Paste), GETL(Lang_ManyObjects));
            conmodAtEmptyPaste->GetElementByID(OBJMENU_PASTE)->SetCaption(ncap);
            conmodAtEmptyPaste->GetElementByID(OBJMENU_TESTFROMHERE)->SetEnabled(canTestFromPos);

            objContext->SetModel(conmodAtEmptyPaste);
        }
        // There an object tells where the player starts.
        if (!Games::GetInfo(hParser->GetGame()).startLogic.empty()) objContext->HideElementOfModel(OBJMENU_SETSPAWNP);
        if ((passagePicked = FindPassage(contextX, contextY)))
            objContext->AddElement(static_cast<int>(OBJMENU::PASSAGE_GOTO), GetPassageLabel(*passagePicked).c_str(), Games::GetEditorIcon("back"));
        AddRoomsToContext(objContext, Scr2WrdX(hParser->GetMainPlane(), contextX), Scr2WrdY(hParser->GetMainPlane(), contextY));
    } else {
        int x = Scr2WrdX(GetActivePlane(), contextX),
                y = Scr2WrdY(GetActivePlane(), contextY);

        bool any = false;

        for (auto obj : vObjectsPicked) {
            WWD::Rect box = SprBank->GetObjectRenderRect(obj);
            if (x > box.x1 &&
                x < box.x1 + box.x2 &&
                y > box.y1 &&
                y < box.y1 + box.y2) {
                any = true;
                break;
            }
        }

        if (!any) {
            vObjectsPicked = vObjectsHL;
            if (vObjectsPicked.empty()) {
                mousePressed(mouseEvent);
                return;
            }
        }

        vObjectsHL.clear();
        vPort->MarkToRedraw();

        if (vObjectsPicked.size() == 1) {
            if (vObjectsPicked[0] == hStartingPosObj) {
                bool canTestFromPos = hNativeController->CanStartAnywhere() &&
                                      strlen(hParser->GetFilePath()) > 0;
                conmodSpawnPoint->GetElementByID(OBJMENU_TESTFROMHERE)->SetEnabled(canTestFromPos);
                objContext->SetModel(conmodSpawnPoint);
            } else {
                auto *con = (SHR::Context *) 1;
                bool spec = AreObjectSpecificOptionsAvailable(vObjectsPicked[0], &con);
                if (IsEditableObject(vObjectsPicked[0]))
                    objContext->SetModel(conmodEditableObject);
                else
                    objContext->SetModel(conmodObject);
                if (!strcmp(vObjectsPicked[0]->GetLogic(), "CustomLogic") &&
                    hCustomLogics->GetLogicByName(vObjectsPicked[0]->GetName()) != 0) {
                    objContext->AddElement(OBJMENU_EDITLOGIC, GETL2S("Various", "ContextEditLogic"),
                                           GV->sprIcons16[Icon16_Code],
                                           objContext->GetElementByID(OBJMENU_PROPERTIES));
                }
                if (CanBeLinked(vObjectsPicked[0]))
                    objContext->AddElement(OBJMENU_LINK, GETL2S("Various", "ContextLink"), Games::GetEditorIcon("link"),
                                           objContext->GetElementByID(OBJMENU_PROPERTIES));
                if (spec) {
                    objContext->AddElement(OBJMENU_SPECIFICPROP, GETL2S("Various", "ContextAdv"),
                                           GV->sprIcons16[Icon16_PropertyTree],
                                           objContext->GetElementByID(OBJMENU_PROPERTIES));
                    objContext->GetElementByID(OBJMENU_SPECIFICPROP)->SetCascade(con);
                }
            }
        } else {
            objContext->SetModel(conmodObjectMultiple);
        }

        for (int flag = 0; flag < 8; flag++) {
            SHR::Context *hmyContext = objFlagDrawContext;
            int flagtype = 0, flagpos = flag, menupos = OBJMENU_FLAGS_DRAW + flag + 1;
            if (flag > 3 && flag < 8) {
                flagtype = 1;
                flagpos -= 4;
                menupos = OBJMENU_FLAGS_DYNAMIC + flagpos + 1;
                hmyContext = objFlagDynamicContext;
            } //else if (flag > 7) {
            //flagtype = 2;
            //flagpos -= 8;
            //menupos = OBJMENU_FLAGS_ADDITIONAL + flagpos + 1;
            //hmyContext = objFlagAddContext;
            //}
            int binaryValue = pow(2, flagpos);
            bool valueSet = false;
            unsigned char fValue = 0;

            for (auto &picked : vObjectsPicked) {
                if (picked == hStartingPosObj) continue;
                int flags;
                if (flagtype == 0) flags = int(picked->GetDrawFlags());
                else if (flagtype == 1) flags = int(picked->GetDynamicFlags());
                else if (flagtype == 2) flags = int(picked->GetAddFlags());
                bool flagsNewValue = (flags & binaryValue);
                if (!valueSet) {
                    fValue = flagsNewValue;
                    valueSet = true;
                } else {
                    if (flagsNewValue != fValue)
                        fValue = 2;
                }
            }

            hgeSprite *ico = 0;
            if (fValue == 1) ico = GV->sprIcons16[Icon16_Applied];
            else if (fValue == 2) ico = GV->sprIcons16[Icon16_AppliedPartially];

            hmyContext->GetElementByID(menupos)->SetIcon(ico, 0);
        }
    }

    objContext->adjustSize();
    objContext->setPosition(contextX, contextY);
    if (contextX + objContext->getWidth() > hge->System_GetState(HGE_SCREENWIDTH))
        objContext->setX(contextX - objContext->getWidth());
    if (contextY + objContext->getHeight() > hge->System_GetState(HGE_SCREENHEIGHT))
        objContext->setY(contextY - objContext->getHeight());
    objContext->setVisible(true);
    objContext->requestFocus();
}

void State::EditingWW::UpdateSelectAreaWindowButtons(SHR::But *source) {
    buttoolSelAreaAll->setEnabled(source != buttoolSelAreaAll);
    buttoolSelAreaPickMinX->setEnabled(source != buttoolSelAreaPickMinX);
    buttoolSelAreaPickMinY->setEnabled(source != buttoolSelAreaPickMinY);
    buttoolSelAreaPickMaxX->setEnabled(source != buttoolSelAreaPickMaxX);
    buttoolSelAreaPickMaxY->setEnabled(source != buttoolSelAreaPickMaxY);
    vPort->GetWidget()->requestFocus();
}

void State::EditingWW::PutToBottomRight(SHR::Win *window) {
    window->setPosition(
        vPort->GetX() + vPort->GetWidth() - window->getWidth() - 10,
        vPort->GetY() + vPort->GetHeight() - window->getHeight() - 10
    );
}

bool State::EditingWW::CanSetFillColor() {
    auto *plane = hParser ? GetActivePlane() : nullptr;
    return plane && (!hParser->GetFormat() || hParser->GetFormat()->KeepsFillColor(*plane));
}

cUndoManager *State::EditingWW::GetHistory() {
    auto *document = MDI ? MDI->GetActiveDoc() : nullptr;
    return document ? document->hUndoMgr : nullptr;
}

void State::EditingWW::UndoBegin(const char *description) {
    if (auto *history = GetHistory()) history->Begin(description);
    hAppMenu->SyncUndoState();
}

void State::EditingWW::UndoBeginStroke(const char *description) {
    if (bUndoStrokeActive) return;
    UndoBegin(description);
    bUndoStrokeActive = true;
}

void State::EditingWW::UndoSnapshotTiles(WWD::Plane *plane) {
    if (auto *history = GetHistory()) history->CaptureTiles(plane);
}

void State::EditingWW::UndoSnapshotObjects(WWD::Plane *plane) {
    auto *history = GetHistory();
    if (!history) return;
    history->CaptureObjects(plane);
    history->CaptureProperties();
}

void State::EditingWW::UndoSnapshotFillColor(WWD::Plane *plane) {
    if (auto *history = GetHistory()) history->CaptureFillColor(plane);
}

void State::EditingWW::UndoSnapshotTileAttributes(int tileID) {
    if (auto *history = GetHistory()) history->CaptureTileAttribs(tileID);
}

void State::EditingWW::UndoSnapshotProperties() {
    if (auto *history = GetHistory()) history->CaptureProperties();
}

void State::EditingWW::UndoSnapshotLocations() {
    if (auto *history = GetHistory()) history->CaptureExtra();
}

void State::EditingWW::UndoSnapshotPlanes() {
    auto *history = GetHistory();
    if (!history) return;
    history->CapturePlanes();
    history->CaptureProperties();
}

void State::EditingWW::UndoEnd() {
    bUndoStrokeActive = false;
    if (auto *history = GetHistory()) history->End();
    AfterRecording();
    hAppMenu->SyncUndoState();
}

void State::EditingWW::AfterRecording() {
    const auto *history = GetHistory();
    if (!history || history->IsRecording()) return;
    bUndoJustRecorded = true;
    SyncSavedState();
}

void State::EditingWW::UndoCancel() {
    bUndoStrokeActive = false;
    if (auto *history = GetHistory()) history->Cancel();
    AfterRecording();
    hAppMenu->SyncUndoState();
}

void State::EditingWW::UndoBeginObjectEdit(const char *description) {
    auto *history = GetHistory();
    if (!history || history->IsInSession()) return;
    bUndoStrokeActive = false;
    history->BeginSession(description);
    UndoSnapshotObjects(GetActivePlane());
    hAppMenu->SyncUndoState();
}

void State::EditingWW::UndoFinishObjectEdit(bool accepted) {
    if (auto *history = GetHistory()) history->FinishSession(accepted);
    AfterRecording();
    hAppMenu->SyncUndoState();
}

void State::EditingWW::ClearUndoHistory() {
    bUndoStrokeActive = false;
    if (auto *history = GetHistory()) history->Clear();
    hAppMenu->SyncUndoState();
}

// Tools that hold objects in the middle of an operation have to be finished first.
bool State::EditingWW::CanUseHistory() {
    const auto *history = GetHistory();
    const bool toolAllows = iMode != EWW_MODE_OBJECT || iActiveTool == EWW_TOOL_NONE ||
                            iActiveTool == EWW_TOOL_BRUSHOBJECT || iActiveTool == EWW_TOOL_ZOOM;
    return history && toolAllows && !history->IsRecording();
}

void State::EditingWW::PerformUndo() {
    if (iActiveTool == EWW_TOOL_LINKOBJ) SetTool(EWW_TOOL_NONE);
    if (auto *history = GetHistory(); history && history->CanUndo()) GoToHistoryStep(int(history->GetPosition()) - 1);
}

void State::EditingWW::PerformRedo() {
    if (iActiveTool == EWW_TOOL_LINKOBJ) SetTool(EWW_TOOL_NONE);
    if (auto *history = GetHistory(); history && history->CanRedo()) GoToHistoryStep(int(history->GetPosition()) + 1);
}

void State::EditingWW::GoToHistoryStep(int position) {
    auto *history = GetHistory();
    if (!CanUseHistory() || position < 0 || position > int(history->GetStepsCount()) ||
        position == int(history->GetPosition()))
        return;
    vTileGhosting.clear();
    ForgetStructures();
    iTileDrawStartX = iTileDrawStartY = -1;
    iLastBrushPlacedX = iLastBrushPlacedY = lastbrushx = lastbrushy = -1;
    const auto [version, own] = history->Locate(position);
    if (version != MDI->GetActiveDoc()->versions->active) {
        MDI->GoToVersion(version, own);
        hAppMenu->SyncUndoState();
        return;
    }
    history->MoveTo(own);
    if (winTileProp->isVisible() && !hParser->GetTileAttribs(itpSelectedTile)) winTileProp->setVisible(false);
    SyncSavedState();
    vPort->MarkToRedraw();
    hAppMenu->SyncUndoState();
}

void State::EditingWW::PlanesReplaced() {
    auto *document = MDI->GetActiveDoc();
    hPlaneData = document->hPlaneData;
    plMain = hParser->GetMainPlane();
    hmbTile->ddActivePlane->setSelected(document->iSelectedPlane, false);
    if (ddmsPlane->getSelected() >= hParser->GetPlanesCount()) ddmsPlane->setSelected(document->iSelectedPlane, false);
    if (lbpmPlanes->getSelected() >= hParser->GetPlanesCount()) lbpmPlanes->setSelected(-1, false);
    iTileSelectX1 = iTileSelectY1 = iTileSelectX2 = iTileSelectY2 = -1;
    hAppMenu->SyncPlanes();
    SwitchPlane();
    SyncPlaneProperties();
    UpdateSearchResults();
    vPort->MarkToRedraw();
}
