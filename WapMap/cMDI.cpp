#include "cMDI.h"
#include "games/editor.h"
#include "../shared/commonFunc.h"
#include "../shared/fileUtils.h"
#include "../shared/jsonMap.h"
#include "../shared/mapFile.h"
#include "legacyText.h"
#include "globals.h"
#include "states/editing_ww.h"
#include "cObjectUserData.h"
#include "langID.h"
#include "cAppMenu.h"
#include "io/cWWDx.h"
#include "version.h"
#include "states/loadmap.h"
#include "cDocumentAssets.h"
#include "states/dialog.h"
#include "platform/platform.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui.h>
#include "nativeContextMenu.h"
#include "cRulers.h"
#include <imgui_internal.h>
#include "imguiTheme.h"
#endif

extern HGE *hge;

static hgeSprite* DocumentIcon(WWD::Parser* parser) {
    const char *path = parser->GetFilePath();
    return Games::GetMapIcon(parser->GetGame(), parser->GetBaseLevel(), path ? path : "");
}

int cTabMDI::MaxTabWidth = 100;

void cMDI::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() == hContext) {
        if (hContext->GetSelectedID() == MDI_CONTEXT_RELOAD) {
            if (CanBeClosed(m_iContextMenuFocusedDoc)) {
                DropObjectEdit(m_iContextMenuFocusedDoc);
                bReloadingMap = true;
                GV->StateMgr->Push(new State::LoadMap(m_vhDoc[m_iContextMenuFocusedDoc]->hParser->GetFilePath()));
                hContext->setVisible(false);
            }
            return;
        } else if (hContext->GetSelectedID() == MDI_CONTEXT_PREVIOUSLYCLOSED)
            return;
        bool leaveCurrent = hContext->GetSelectedID() == MDI_CONTEXT_CLOSEEXCEPTACTIVE;
        int closeRight = leaveCurrent ? m_vhDoc.size() - m_iContextMenuFocusedDoc - 1 : m_vhDoc.size();
        int closeLeft = leaveCurrent ? m_iContextMenuFocusedDoc : 0;

        while (closeLeft--) {
            if (!CloseDocByIt(0)) {
                hContext->setVisible(false);
                return;
            }
        }

        while (closeRight--) {
            if (!CloseDocByIt(m_vhDoc.size() - 1)) {
                hContext->setVisible(false);
                return;
            }
        }
    } else if (actionEvent.getSource() == hContextClosed) {
        GV->editState->vstrMapsToLoad.emplace_back(vstrRecentlyClosed[hContextClosed->GetSelectedID()]);
    }
    hContext->setVisible(false);
}

cMDI::cMDI() {
    m_iActiveDoc = -1;
    bBlock = 0;
    bReloadingMap = 0;
    bUpdateCrashList = 1;
    hContextClosed = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    hContextClosed->adjustSize();
    hContextClosed->addActionListener(this);
    hContextClosed->hide();
    GV->editState->conMain->add(hContextClosed, 400, 400);

    hContext = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    hContext->addActionListener(this);
    hContext->hide();
    GV->editState->conMain->add(hContext, 400, 400);
    RebuildContext(1);
    m_iPosY = LAY_MDI_Y;
    m_iAddTabButtonOffset = (LAY_MDI_H - 16) / 2;
    //fAddTabTimer = 0.f;
}

cMDI::~cMDI() {
    while (!m_vhDoc.empty())
        DeleteDocByIt(0);
    FILE *f = fopen("runtime.tmp", "r");
    if (f) {
        fclose(f);
        if (remove("runtime.tmp") != 0) {
            GV->Console->Printf("~r~Error removing runtime temporary cache!");
        }
    }
    delete hContext;
    delete hContextClosed;
    GV->Console->Printf("~g~MDI released.");
}

void cMDI::UpdateCrashList() {
    if (!bUpdateCrashList) return;

    FILE *f = fopen("runtime.tmp", "w");
    if (!f) {
        GV->Console->Printf("~r~Unable to update runtime temporary cache!");
        return;
    }
    for (auto & doc : m_vhDoc) {
        if (strlen(doc->hParser->GetFilePath()) > 0)
            fprintf(f, "%s\n", doc->hParser->GetFilePath());
    }
    fclose(f);
    GV->Console->Printf("~g~Runtime temporary cache updated.");
}

DocumentData *cMDI::AddDocument(DocumentData *dd) {
    bool justCreated = strlen(dd->hParser->GetFilePath()) == 0;
    if (justCreated) {
        const char *str = GETL2S("NewMap", "NewDoc");
        int size = strlen(str) - 3;
        dd->szFileName = new char[size];
        strncpy(dd->szFileName, str, size - 1);
        dd->szFileName[size - 1] = 0;
    }
    else {
        const auto name = GetDocName(*dd->hParser);
        dd->szFileName = new char[name.size() + 1];
        strcpy(dd->szFileName, name.c_str());
    }

    auto it = std::ranges::find(m_vhAutoFixedMaps, dd->hParser);
    if (it != m_vhAutoFixedMaps.end()) {
        m_vhAutoFixedMaps.erase(it);
        dd->bSaved = false;
    } else {
        dd->bSaved = true;
    }

    if (!dd->bKeepView) dd->fZoom = 1;

    dd->hTab = new cTabMDI();
    dd->hTab->dd = dd;
    dd->hTab->hMDI = this;
    dd->hTab->bFocused = 0;
    dd->hTab->fTimer = 0;

    dd->iTileSelectX1 = dd->iTileSelectY1 = dd->iTileSelectX2 = dd->iTileSelectY2 = -1;

    if (dd->versions) {
        ChangeVersion(m_vhDoc[m_iContextMenuFocusedDoc], dd);
    } else {
        dd->versions = std::make_shared<cMapVersions>();
        dd->hUndoMgr = new cUndoManager(dd);
        if (!dd->bSaved) dd->hUndoMgr->MarkChanged();
        dd->versions->list.push_back({dd->hParser, dd->hUndoMgr});
        dd->hUndoMgr->SetVersions(dd->versions.get());
    }

    GV->editState->hPlaneData.clear();
    for (int i = 0; i < dd->hParser->GetPlanesCount(); i++) {
        dd->hPlaneData.push_back(new State::PlaneData());
        GV->editState->hPlaneData.push_back(dd->hPlaneData.back());
        if (!dd->bKeepView && dd->hParser->GetPlane(i)->GetFlags() & WWD::Flag_p_MainPlane)
            dd->iSelectedPlane = i;
        dd->hParser->GetPlane(i)->SetObjectDeletionCallback(&EditingWW_ObjDeletionCB);
        dd->hPlaneData[i]->bDraw = 1;
        dd->hPlaneData[i]->bDrawGrid = 0;
        dd->hPlaneData[i]->bDrawBoundary = 0;
        dd->hPlaneData[i]->bDrawObjects = 1;
        dd->hPlaneData[i]->ObjectData.hQuadTree = NULL;
        dd->hPlaneData[i]->ObjectData.bEmpty = 1;
        if (dd->hParser->GetPlane(i)->GetObjectsCount() != 0 ||
            dd->hParser->GetPlane(i)->GetFlags() & WWD::Flag_p_MainPlane) {
            for (int z = 0; z < dd->hParser->GetPlane(i)->GetObjectsCount(); z++)
                dd->hParser->GetPlane(i)->GetObjectByIterator(z)->SetUserData(
                        new cObjUserData(dd->hParser->GetPlane(i)->GetObjectByIterator(z)));
            dd->hPlaneData[i]->ObjectData.hQuadTree = new cObjectQuadTree(dd->hParser->GetPlane(i), dd->hSprBank);
            dd->hPlaneData[i]->ObjectData.bEmpty = 0;
        }
        /*if (dd->hParser->GetPlane(i)->GetPlaneWidthPx() <= 2048 && dd->hParser->GetPlane(i)->GetPlaneHeightPx() <= 2048) {
            GV->Console->Printf("Creating buffer for plane '~y~%s~w~' (%dx%d).", dd->hParser->GetPlane(i)->GetName(), dd->hParser->GetPlane(i)->GetPlaneWidthPx(), dd->hParser->GetPlane(i)->GetPlaneHeightPx());
            dd->hPlaneData[i]->hRB = new State::cLayerRenderBuffer(GV->editState, GV->editState->vPort, dd->hParser->GetPlane(i));
        }
        else*/
        dd->hPlaneData[i]->hRB = NULL;
        if ((dd->hParser->GetPlane(i)->GetFlags() & WWD::Flag_p_MainPlane)) {
            dd->hStartingPosObj = Games::MakeStartMarker(dd->hParser);
            dd->hPlaneData[i]->ObjectData.hQuadTree->UpdateObject(dd->hStartingPosObj);
        }
    }

    if (bReloadingMap) {
        int pos = m_iContextMenuFocusedDoc;
        const bool showsHistory = GV->editState->hwinHistory->isOpened(); // closed when there's no other map
        const bool showsRooms = GV->editState->hwinRooms->isOpened();
        DeleteDocByIt(m_iContextMenuFocusedDoc);
        if (showsHistory) GV->editState->hwinHistory->Restore();
        if (showsRooms) GV->editState->hwinRooms->Restore();
        bReloadingMap = false;
        m_vhDoc.insert(m_vhDoc.begin() + pos, dd);
        dd->hTab->index = pos;
    } else {
        dd->hTab->index = m_vhDoc.size();
        m_vhDoc.push_back(dd);
    }
#ifdef WAPMAP_ENABLE_IMGUI
    dd->iViewportWidth = std::max(1, GV->editState->vPort->GetWidth());
    dd->iViewportHeight = std::max(1, GV->editState->vPort->GetHeight());
    dd->hViewport = new State::Viewport(GV->editState, 0, 0,
                                        dd->iViewportWidth, dd->iViewportHeight);
    dd->bTakeFocus = true; // a tool window may have it, and then the tab of the map wouldn't be shown
#endif
    GV->Console->Printf("~g~Document added.");
    UpdateCrashList();
    GV->anyMapLoaded = true;
    if (!justCreated) {
        bool bRebuild = false;
        for (int i = 0; i < vstrRecentlyClosed.size(); i++) {
            if (!strcmp(dd->hParser->GetFilePath(), vstrRecentlyClosed[i].c_str())) {
                hContextClosed->RemoveElement(i);
                vstrRecentlyClosed.erase(vstrRecentlyClosed.begin() + i);
                bRebuild = true;
            }
        }
        if (bRebuild) {
            RebuildContext(false);
            GV->editState->hAppMenu->SyncRecentlyClosedRebuild();
        }
    }
    hContext->GetElementByID(MDI_CONTEXT_CLOSEALL)->SetEnabled(true);
    hContext->GetElementByID(MDI_CONTEXT_CLOSEEXCEPTACTIVE)->SetEnabled(m_vhDoc.size() > 1);

    UpdateMaxTabSize();

    return dd;
}

void cMDI::RebuildContext(bool bForceRebuildBase) {
    SHR::ContextEl *prevclosed = hContext->GetElementByID(MDI_CONTEXT_PREVIOUSLYCLOSED);
    if (vstrRecentlyClosed.empty() || bForceRebuildBase) {
        if (prevclosed || bForceRebuildBase) {
            hContext->ClearElements();
            hContext->AddElement(MDI_CONTEXT_CLOSEEXCEPTACTIVE, GETL2S("MDI", "Context_CloseAllExceptActive"),
                                 GV->sprIcons16[Icon16_XTransparent]);
            hContext->AddElement(MDI_CONTEXT_CLOSEALL, GETL2S("MDI", "Context_CloseAll"), GV->sprIcons16[Icon16_X]);
            hContext->AddElement(MDI_CONTEXT_RELOAD, GETL2S("MDI", "Context_Reload"),
                                 GV->sprIcons16[Icon16_AutoUpdate]);
            hContext->GetElementByID(MDI_CONTEXT_CLOSEEXCEPTACTIVE)->SetEnabled(m_vhDoc.size() > 1);
            hContext->GetElementByID(MDI_CONTEXT_CLOSEALL)->SetEnabled(!m_vhDoc.empty());
            hContext->adjustSize();
        }
    }
    if (vstrRecentlyClosed.empty()) return;
    if (!prevclosed) {
        hContext->AddElement(MDI_CONTEXT_PREVIOUSLYCLOSED, GETL2S("MDI", "Context_PreviouslyClosed"));
        hContext->adjustSize();
        prevclosed = hContext->GetElementByID(MDI_CONTEXT_PREVIOUSLYCLOSED);
    }

    hContextClosed->ClearElements();
    for (int i = 0; i < vstrRecentlyClosed.size(); i++) {
        char *file = SHR::GetFile(vstrRecentlyClosed[i].c_str());
        hgeSprite *sprIcon = Games::GetFileIcon(vstrRecentlyClosed[i].c_str());
        hContextClosed->AddElement(i, cMDI::ShortenFileName(file, MENU_FILENAME_MAX_WIDTH).c_str(), sprIcon);
        delete[] file;
    }
    hContextClosed->adjustSize();

    prevclosed->SetEnabled(1);
    if (prevclosed->GetCascade() == NULL)
        hContext->GetElementByID(MDI_CONTEXT_PREVIOUSLYCLOSED)->SetCascade(hContextClosed);
}

void cMDI::DeleteDocByIt(int i) {
    if (i < 0 || i >= m_vhDoc.size()) return;
    DropObjectEdit(i);

    if (strlen(m_vhDoc[i]->hParser->GetFilePath()) > 0) {
        bool alreadyThere = false;
        for (auto& closed : vstrRecentlyClosed) {
            if (closed == m_vhDoc[i]->hParser->GetFilePath()) {
                alreadyThere = true;
                break;
            }
        }
        if (!alreadyThere) {
            if (vstrRecentlyClosed.size() >= 10) {
                vstrRecentlyClosed.pop_back();
            }
            vstrRecentlyClosed.insert(vstrRecentlyClosed.begin(), m_vhDoc[i]->hParser->GetFilePath());
        }
    }

    DocumentData *dd = m_vhDoc[i];
    if (m_pRequestedActiveDoc == dd) m_pRequestedActiveDoc = nullptr;
    if (m_pRequestedCloseDoc == dd) m_pRequestedCloseDoc = nullptr;
#ifdef WAPMAP_ENABLE_IMGUI
    if (m_pDialogDoc == dd) m_pDialogDoc = nullptr;
#endif
    if (m_pMapHoveredDoc == dd) m_pMapHoveredDoc = nullptr;
    if (m_pMapCapturedDoc == dd) m_pMapCapturedDoc = nullptr;

    [[maybe_unused]] const bool wasActive = m_iActiveDoc == i;
    m_vhDoc.erase(m_vhDoc.begin() + i);
    if (m_vhDoc.empty()) SetActiveDocIt(-1);
    else if (m_iActiveDoc > i) m_iActiveDoc--;
    else if (m_iActiveDoc == i && m_iActiveDoc >= m_vhDoc.size()) SetActiveDocIt(m_iActiveDoc - 1);
    else if (m_iActiveDoc == i) SetActiveDocIt(m_iActiveDoc);
#ifdef WAPMAP_ENABLE_IMGUI
    if (wasActive && GetActiveDoc()) GetActiveDoc()->bTakeFocus = true;
#endif

    for (; i < m_vhDoc.size(); ++i) {
        --m_vhDoc[i]->hTab->index;
    }

    // the list may still point to the locations of the closed map
    GV->editState->hwinLocationsBrowser->RefreshLists();

    for (auto *window : GV->editState->hWindows) window->OnDocumentClosed(dd->hParser);

    CancelDocumentAssetLoading(dd);
    cIO_WWDx *meta = (cIO_WWDx *) dd->hParser->GetCustomMetaSerializer();
    delete meta;
    delete dd->hTab;
    delete dd->hViewport;
    DeleteDocumentAssets(dd);
    if (!dd->bKeepParser) delete dd->hUndoMgr;

    for (int pl = 0; pl < dd->hParser->GetPlanesCount(); pl++) {
        if (!dd->hPlaneData[pl]->ObjectData.bEmpty) {
            for (int z = 0; z < dd->hParser->GetPlane(pl)->GetObjectsCount(); z++) {
                auto *object = dd->hParser->GetPlane(pl)->GetObjectByIterator(z);
                delete GetUserDataFromObj(object);
                object->SetUserData(nullptr);
            }
            delete dd->hPlaneData[pl]->ObjectData.hQuadTree;
        }
        delete dd->hPlaneData[pl];
    }
    dd->hPlaneData.clear();
    if (dd->bKeepParser) dd->hParser->SetCustomMetaSerializer(nullptr);
    else delete dd->hParser;
    delete[] dd->szFileName;
    delete dd;

    UpdateCrashList();
    if (m_vhDoc.empty()) {
        hContext->GetElementByID(MDI_CONTEXT_CLOSEALL)->SetEnabled(false);
    }
    hContext->GetElementByID(MDI_CONTEXT_CLOSEEXCEPTACTIVE)->SetEnabled(m_vhDoc.size() > 1);
    GV->editState->hAppMenu->SyncDocumentClosed();
    RebuildContext(false);

    UpdateMaxTabSize();
}

void cMDI::Think(bool bConsumed) {
#ifdef WAPMAP_ENABLE_IMGUI
    ProcessImGuiActions();
    return;
#endif
    if (bBlock) return;
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    bool mout = false, mAtAdd = false;
    int iFocus = -2;

    if (my > m_iPosY && my < m_iPosY + 25 && !bConsumed) {
        int xoff = 0;
        for (int i = 0;/*-1;*/ i < int(m_vhDoc.size()); i++) {
            cTabMDI *tab = /*(i == -1 ? hDefTab : */m_vhDoc[i]->hTab;
            int w = tab->GetWidth();
            if (mx > xoff && mx <= xoff + w) {
                tab->bFocused = true;
                iFocus = i;
                if (hge->Input_KeyDown(HGEK_LBUTTON) && i != -1) {
                    if (tab->bCloseFocused) {
                        CloseDocByIt(i);
                        if (iFocus == i)
                            iFocus = -2;
                        --i;
                        continue;
                    }
                }
            } else
                tab->bFocused = false;
            xoff += w;
        }
        if (mx > xoff && mx <= xoff + 16) {
            mAtAdd = true;
        }
    } else
        mout = true;

    if (hContext->isVisible() && !(mx > hContext->getX() - 2 && mx < hContext->getX() + hContext->getWidth() + 2 &&
                                   my > hContext->getY() - 2 && my < hContext->getY() + hContext->getHeight() + 2) &&
        !(hContextClosed->isVisible() &&
          mx > hContextClosed->getX() && mx < hContextClosed->getX() + hContextClosed->getWidth() &&
          my > hContextClosed->getY() && my < hContextClosed->getY() + hContextClosed->getHeight()))
        hContext->setVisible(0);

    if (!mout && hge->Input_KeyUp(HGEK_RBUTTON)) {
        m_iContextMenuFocusedDoc = iFocus;
        hContext->GetElementByID(MDI_CONTEXT_CLOSEEXCEPTACTIVE)->SetEnabled(iFocus >= 0 && m_vhDoc.size() > 1);
        hContext->GetElementByID(MDI_CONTEXT_RELOAD)->SetEnabled(iFocus >= 0 && strlen(m_vhDoc[iFocus]->hParser->GetFilePath()) > 0);
        if (mx + hContext->getWidth() >= hge->System_GetState(HGE_SCREENWIDTH)) {
            hContext->setPosition(mx - hContext->getWidth(), my);
        } else {
            hContext->setPosition(mx, my);
        }
        GV->editState->conMain->moveToTop(hContext);
        hContext->setVisible(true);
    }

    for (auto doc : m_vhDoc) {
        if (mout)
            doc->hTab->bFocused = false;
        doc->hTab->Update();
    }

    if (iFocus != -2) {
        if (hge->Input_KeyDown(HGEK_LBUTTON) && iFocus != m_iActiveDoc) {
            GV->editState->PrepareForDocumentSwitch();
            SetActiveDocIt(iFocus);
        }
    }

    /*if (mAtAdd) {
        if (fAddTabTimer < 0.2) {
            fAddTabTimer += hge->Timer_GetDelta();
            if (fAddTabTimer > 0.2) {
                fAddTabTimer = 0.2;
            }
        }

        if (hge->Input_KeyDown(HGEK_LBUTTON)) {
            GV->editState->PrepareForDocumentSwitch();
            SetActiveDocIt(-1);
        }
    } else {
        if (fAddTabTimer > 0.0) {
            fAddTabTimer -= hge->Timer_GetDelta();
            if (fAddTabTimer < 0.0) {
                fAddTabTimer = 0.0;
            }
        }
    }*/
}

bool cMDI::IsAnyDocUnsaved() {
    for (auto & doc : m_vhDoc) {
        if (!doc->bSaved || HasUnappliedChanges(doc))
            return true;
    }
    return false;
}

bool cMDI::HasUnappliedChanges(DocumentData *document) {
    return GV->editState->HasUnappliedObjectEdit(document) || std::ranges::any_of(GV->editState->hWindows, [document](cWindow *window) {
        return window->HasUnappliedChanges(document->hParser);
    });
}

// Without the objects that weren't saved in it.
void cMDI::DropObjectEdit(int i) {
    auto *editor = GV->editState;
    const int active = GetActiveDocIt();
    if (i == active) {
        editor->DropObjectEdit();
    } else if (m_vhDoc[i]->objectEdit.editor) { // it works on the active document
        editor->PrepareForDocumentSwitch();
        SetActiveDocIt(i);
        editor->DropObjectEdit();
        editor->PrepareForDocumentSwitch();
        SetActiveDocIt(active);
    }
}

void cMDI::PrepareDocToSave(int i) {
    m_vhDoc[i]->iWapMapBuild = WA_VER;
    m_vhDoc[i]->strWapMapVersion = WA_VERPURE;
    m_vhDoc[i]->iMapBuild++;
    m_vhDoc[i]->hParser->UpdateDate();
    if (i == GetActiveDocIt())
        GV->editState->SyncWorldOptionsWithParser();
}

bool cMDI::CanBeClosed(int i) {
#ifdef WAPMAP_ENABLE_IMGUI
    // The questions are shown over the map they are about.
    struct Question {
        const DocumentData *&doc, *previous;
        ~Question() { doc = previous; }
    } question{m_pQuestionDoc, m_pQuestionDoc};
    m_pQuestionDoc = m_vhDoc[i];
#endif
    if (HasUnappliedChanges(m_vhDoc[i])) {
        std::string text = GETL2S("Various", "UnappliedPrompt");
        if (const auto place = text.find("%s"); place != std::string::npos) text.replace(place, 2, m_vhDoc[i]->szFileName);
        if (State::MessageBox(PRODUCT_NAME, text.c_str(), ST_DIALOG_ICON_WARNING, ST_DIALOG_BUT_YESNO) != RETURN_YES)
            return false;
    }
    if (!m_vhDoc[i]->bSaved) {
        char text[1024];
        snprintf(text, sizeof(text), GETL2S("Various", "FileUnsavedPrompt"), m_vhDoc[i]->szFileName);
        switch (State::MessageBox(PRODUCT_NAME, text, ST_DIALOG_ICON_WARNING, ST_DIALOG_BUT_YESNOCANCEL)) {
            case RETURN_YES:
                DropObjectEdit(i);
                if (strlen(m_vhDoc[i]->hParser->GetFilePath()) == 0) {
                    // SaveAs works on the active document
                    const int prevActive = GetActiveDocIt();
                    if (i != prevActive) {
                        GV->editState->PrepareForDocumentSwitch();
                        SetActiveDocIt(i);
                    }
                    GV->editState->SaveAs(true);
                    if (i != prevActive) {
                        GV->editState->PrepareForDocumentSwitch();
                        SetActiveDocIt(prevActive);
                    }
                    if (!m_vhDoc[i]->bSaved)
                        return false; // cancelled or failed
                } else {
                    try {
                        PrepareDocToSave(i);
                        m_vhDoc[i]->hParser->CompileToFile(m_vhDoc[i]->hParser->GetFilePath(), true, GV->iKeepBackups);
                    }
                    catch (WWD::Exception &exc) {
                        ReportSaveError(exc, m_vhDoc[i]->hParser->GetFilePath());
                        return false;
                    }
                }
                break;
            case RETURN_CANCEL:
                return false;
        }
    }
    return true;
}

bool cMDI::CloseDocByIt(int i) {
    if (!CanBeClosed(i)) return false;

    DeleteDocByIt(i);
    if (m_vhDoc.empty()) {
        GV->anyMapLoaded = false;
    }
    return true;
}

void cMDI::Render() {
#ifdef WAPMAP_ENABLE_IMGUI
    return;
#endif
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    hge->Gfx_RenderLine(0, m_iPosY, hge->System_GetState(HGE_SCREENWIDTH), m_iPosY, GV->colOutline);
    hge->Gfx_SetClipping();
    int xOffset = 0;
    for (int i = 0; i < m_vhDoc.size(); i++)
        xOffset += m_vhDoc[i]->hTab->Render(xOffset, m_iPosY, bBlock, m_iActiveDoc == i);
    m_vhDoc.back()->hTab->RenderSeparator(xOffset, m_iPosY, true);

    xOffset += m_iAddTabButtonOffset;

    /*if (fAddTabTimer < 0.2) {
        GV->sprTabAddButton->Render(xOffset, m_iPosY + m_iAddTabButtonOffset);
    }
    if (fAddTabTimer > 0.0) {
        GV->sprTabAddButtonFocused->SetColor(SETA(0xFFFFFF, fAddTabTimer * 5.f * 255.f));
        GV->sprTabAddButtonFocused->Render(xOffset, m_iPosY + m_iAddTabButtonOffset);
    }*/
}

#ifdef WAPMAP_ENABLE_IMGUI
void cMDI::DrawDocumentNavigation(DocumentData* doc, ImVec2 origin, ImVec2 imageMin, ImVec2 size, bool interactive) {
    auto* editor=GV->editState;
    auto* plane=doc->hParser->GetMainPlane();
    const float zoom=std::max(0.001f,doc->fZoom);
    const float bar=ImGui::GetStyle().ScrollbarSize;
    const ImVec2 end{imageMin.x+size.x,imageMin.y+size.y};
    auto* draw=ImGui::GetWindowDrawList();
    const auto background=IM_COL32(45,45,45,255),line=IM_COL32(145,145,145,255);
    ImGui::BeginDisabled(!interactive || (bBlock && doc!=GetActiveDoc()));
    float camera[2]{doc->fCamX,doc->fCamY};
    bool changed=false;
    for(int axis=0;axis<2;++axis) {
        const float visible=(axis?size.y:size.x)/zoom;
        const float extent=static_cast<float>(axis?plane->GetPlaneHeightPx():plane->GetPlaneWidthPx());
        const ImS64 contents=static_cast<ImS64>(std::ceil(std::max(visible,extent+2.f*WORKSPACE_MARGINS_SIZE)));
        const ImS64 page=std::max<ImS64>(1,static_cast<ImS64>(visible));
        ImS64 scroll=static_cast<ImS64>(std::round(camera[axis]+WORKSPACE_MARGINS_SIZE));
        const ImRect bounds=axis?ImRect(end.x,imageMin.y,end.x+bar,end.y):
                                     ImRect(imageMin.x,end.y,end.x,end.y+bar);
        if(ImGui::ScrollbarEx(bounds,ImGui::GetID(axis?"##map-scroll-y":"##map-scroll-x"),
                              axis?ImGuiAxis_Y:ImGuiAxis_X,&scroll,page,contents)) {
            camera[axis]=static_cast<float>(scroll)-WORKSPACE_MARGINS_SIZE;
            changed=true;
        }
    }
    draw->AddRectFilled(end,{end.x+bar,end.y+bar},ImGui::GetColorU32(ImGuiCol_ScrollbarBg));
    if(changed) {
        m_pNavigationDoc=doc;
        m_fNavigationX=camera[0]; m_fNavigationY=camera[1];
    }
    if(editor->hRulers->IsVisible()) {
        draw->AddRectFilled(origin,{end.x,imageMin.y},background);
        draw->AddRectFilled(origin,{imageMin.x,end.y},background);
        for(int axis=0;axis<2;++axis) {
            const bool vertical=axis==1;
            const ImVec2 start=vertical?ImVec2(origin.x,imageMin.y):ImVec2(imageMin.x,origin.y);
            const ImVec2 rulerSize=vertical?ImVec2(imageMin.x-origin.x,size.y):ImVec2(size.x,imageMin.y-origin.y);
            ImGui::SetCursorScreenPos(start);
            ImGui::InvisibleButton(vertical?"##ruler-y":"##ruler-x",rulerSize);
            if(interactive && !bBlock && editor->bShowGuideLines && editor->iActiveTool==EWW_TOOL_NONE && ImGui::IsItemActivated()) {
                m_pGuideDragDoc=doc;
                m_bGuideHorizontal=!vertical;
                m_pRequestedActiveDoc=doc;
            }
            const float tile=static_cast<float>(vertical?plane->GetTileHeight():plane->GetTileWidth());
            const bool tiles=editor->GetActiveMode()==EWW_MODE_TILE;
            float step=tiles?std::max(1.f,tile):10.f;
            while(step*zoom<60.f) step*=2.f;
            const float cam=vertical?doc->fCamY:doc->fCamX;
            const float length=vertical?size.y:size.x;
            draw->PushClipRect(start,{start.x+rulerSize.x,start.y+rulerSize.y},true);
            const int first=static_cast<int>(std::floor(cam/step));
            for(int tick=first;tick<=first+static_cast<int>(length/(step*zoom))+2;++tick) {
                const float world=tick*step;
                const float offset=(world-cam)*zoom;
                const ImVec2 mark=vertical?ImVec2(imageMin.x,start.y+offset):ImVec2(start.x+offset,imageMin.y);
                draw->AddLine(vertical?ImVec2(mark.x-6,mark.y):ImVec2(mark.x,mark.y-6),mark,line);
                char text[32];
                const float value=tiles?world/std::max(1.f,tile):world;
                if(vertical && std::abs(value)>=1000.f) std::snprintf(text,sizeof(text),"%.1fk",value/1000.f);
                else std::snprintf(text,sizeof(text),"%.0f",value);
                if(vertical) draw->AddText({origin.x+2,mark.y+2},line,text);
                else draw->AddText({mark.x+3,origin.y+2},line,text);
            }
            draw->PopClipRect();
        }
        draw->AddLine({imageMin.x,origin.y},{imageMin.x,end.y},IM_COL32(80,80,80,255));
        draw->AddLine({origin.x,imageMin.y},{end.x,imageMin.y},IM_COL32(80,80,80,255));
    }
    ImGui::EndDisabled();
    if(m_pGuideDragDoc==doc) {
        const auto mouse=ImGui::GetMousePos();
        const bool inside=mouse.x>=imageMin.x && mouse.x<end.x && mouse.y>=imageMin.y && mouse.y<end.y;
        if(!interactive) m_pGuideDragDoc=nullptr;
        else if(ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            if(inside) {
                m_pGuideActionDoc=doc;
                m_guideAction.bOrient=m_bGuideHorizontal;
                m_guideAction.iPos=static_cast<int>(std::round(m_bGuideHorizontal?
                    doc->fCamY+(mouse.y-imageMin.y)/zoom:doc->fCamX+(mouse.x-imageMin.x)/zoom));
                if(m_guideAction.iPos<0) m_pGuideActionDoc=nullptr;
            }
            m_pGuideDragDoc=nullptr;
        } else if(ImGui::IsMouseDown(ImGuiMouseButton_Left) && inside) {
            draw->AddLine(m_bGuideHorizontal?ImVec2(imageMin.x,mouse.y):ImVec2(mouse.x,imageMin.y),
                          m_bGuideHorizontal?ImVec2(end.x,mouse.y):ImVec2(mouse.x,end.y),IM_COL32(40,190,255,255));
        } else if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)) m_pGuideDragDoc=nullptr;
    }
}

// Dialogs and menus of the main window can't stay under the windows of maps.
// Only a map outside of the main window has one of its own.
ImGuiViewport* cMDI::GetMapViewport(const DocumentData* doc) const {
    if (std::find(m_vhDoc.begin(), m_vhDoc.end(), doc) == m_vhDoc.end()) return nullptr;
    const auto* window = ImGui::FindWindowByID(doc->iWindowId);
    if (!window || !window->Viewport || window->Viewport == ImGui::GetMainViewport() ||
        !window->Viewport->PlatformWindowCreated || window->Viewport->Flags & ImGuiViewportFlags_IsMinimized)
        return nullptr;
    return window->Viewport;
}

ImGuiViewport* cMDI::GetDialogViewport() const {
    return GetMapViewport(m_pQuestionDoc ? m_pQuestionDoc : m_pDialogDoc);
}

void cMDI::PlaceDialog(const float width, const float height) const {
    const auto* viewport = GetDialogViewport();
    if (!viewport) viewport = ImGui::GetMainViewport();
    // Over a map smaller than the dialog it gets its own window.
    if (viewport == ImGui::GetMainViewport() || (width <= viewport->WorkSize.x && height <= viewport->WorkSize.y)) {
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
        return;
    }
    const auto center = viewport->GetCenter();
    ImGui::SetNextWindowPos(WapMapImGui::ClampWindowPositionToMonitorWorkArea(
        {std::floor(center.x - width / 2), std::floor(center.y - height / 2)}, {width, height}), ImGuiCond_Always);
}

void cMDI::UpdateDialogPlace(const bool interactive) {
    if (interactive) {
        m_pRaisedForDialog = nullptr;
        // Dialogs are shown over the window that is used at the moment. For tools it's the one of the active map.
        for (const auto* viewport : ImGui::GetCurrentContext()->Viewports) {
            if ((viewport->Flags & ImGuiViewportFlags_IsFocused) == 0) continue;
            if (viewport == ImGui::GetMainViewport()) m_pDialogDoc = nullptr;
            else if (!viewport->Window || (viewport->Window->Flags & ImGuiWindowFlags_Popup) == 0) {
                m_pDialogDoc = GetActiveDoc();
                if (GetMapViewport(m_pDialogDoc) == viewport) break;
                for (const auto* doc : m_vhDoc)
                    if (GetMapViewport(doc) == viewport) m_pDialogDoc = doc;
            }
            break;
        }
    }
    const auto* viewport = GetDialogViewport();
    const auto id = viewport ? static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(viewport->PlatformHandle)) : 0;
    Platform::SetDialogParent(id);
    if (interactive || !viewport || m_pRaisedForDialog == viewport) return;
    m_pRaisedForDialog = viewport;
    Platform::RaiseWindow(id, true);
}

bool cMDI::NeedsMainWindowOnTop(const bool interactive) const {
    if (m_vFloating.empty()) return false;
    if (!interactive) return !GetDialogViewport();
    for (const auto& popup : ImGui::GetCurrentContext()->OpenPopupStack) {
        if (!popup.Window || popup.Window->Viewport != ImGui::GetMainViewport()) continue;
        if (popup.Window->Flags & ImGuiWindowFlags_Modal) return true;
        for (const auto& entry : m_vFloating) {
            const auto* window = ImGui::FindWindowByID(entry.first);
            if (window && window->Rect().Overlaps(popup.Window->Rect())) return true;
        }
    }
    return false;
}

// Title bar buttons and maximizing, which ImGui does not have. The system resizes these windows.
void cMDI::DrawFloatingFrame(ImGuiWindow *window, const bool active, const bool interactive, bool &open) {
    auto& g = *ImGui::GetCurrentContext();
    auto* root = window->RootWindowDockTree;
    auto* viewport = root->Viewport;
    if (viewport == ImGui::GetMainViewport() || !viewport->PlatformWindowCreated) return;
    const auto windowId = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(viewport->PlatformHandle));
    auto& state = m_vFloating[root->ID];
    const bool docked = window->DockIsActive;
    const float titleHeight = docked ? ImGui::GetFrameHeight() : window->TitleBarHeight;

    const auto toggle = [&] {
        if (!state.maximized) {
            const auto* monitor = ImGui::GetViewportPlatformMonitor(viewport);
            state.position = root->Pos;
            state.size = root->Size;
            // Maximized in the previous session, so there is no other size to come back to.
            if (state.size.x >= monitor->WorkSize.x && state.size.y >= monitor->WorkSize.y) {
                state.size = {std::floor(monitor->WorkSize.x * 0.75f), std::floor(monitor->WorkSize.y * 0.75f)};
                state.position = {std::floor(monitor->WorkPos.x + (monitor->WorkSize.x - state.size.x) / 2),
                                  std::floor(monitor->WorkPos.y + (monitor->WorkSize.y - state.size.y) / 2)};
            }
        } else {
            ImGui::SetWindowPos(root, state.position, ImGuiCond_Always);
            ImGui::SetWindowSize(root, state.size, ImGuiCond_Always);
        }
        state.maximized = !state.maximized;
        // The window must not follow the mouse from its previous place.
        if (g.MovingWindow) {
            ImGui::StopMouseMovingWindow();
            ImGui::ClearActiveID();
        }
    };

    if (Platform::TakeMaximizeRequest(windowId) && interactive) toggle();

    // A double click on a title bar, or next to the tabs.
    float titleLeft = root->Pos.x;
    const auto* tabs = docked && window->DockNode ? window->DockNode->TabBar : nullptr;
    if (tabs) titleLeft = tabs->BarRect.Min.x + tabs->WidthAllTabs;
    const ImRect title{{titleLeft, window->Pos.y}, {window->Pos.x + window->Size.x, window->Pos.y + titleHeight}};
    const bool overWindow = g.HoveredWindow && g.HoveredWindow->RootWindowDockTree == root;

    const bool first = state.frame != g.FrameCount;
    state.frame = g.FrameCount;
    if (first) {
        ImGui::Begin(root->Name);
        ImGui::PushID("#FRAME");
        const float buttonWidth = 28.f;
        const int buttons = docked ? 2 : 3;
        const float right = root->Pos.x + root->Size.x - 1;
        const float top = root->Pos.y + 1;
        const float bottom = root->Pos.y + titleHeight - 1;
        ImGui::PushClipRect({right - buttons * buttonWidth, top}, {right, bottom}, false);
        for (int i = 0; i < buttons; ++i) {
            const float left = right - (buttons - i) * buttonWidth;
            const ImRect bounds{{left, top}, {left + buttonWidth, bottom}};
            const ImGuiID id = ImGui::GetID(i);
            bool hovered = false, held = false, pressed = false;
            ImGui::KeepAliveID(id);
            if (interactive) pressed = ImGui::ButtonBehavior(bounds, id, &hovered, &held);
            auto* draw = ImGui::GetWindowDrawList();
            const int shade = held ? 0x68 : hovered ? 0x58 : docked ? 0x2f : active ? 0x4d : 0x2f;
            draw->AddRectFilled(bounds.Min, bounds.Max, IM_COL32(shade, shade, shade, 255));
            WapMapImGui::Icon(draw, *hge, GV->hGfxInterface->sprAppBar[state.maximized && i == 1 ? 3 : i], bounds.Min,
                              bounds.GetSize());
            if (!pressed) continue;
            if (i == 0) Platform::MinimizeWindow(windowId);
            else if (i == 1) toggle();
            else open = false;
        }
        ImGui::PopClipRect();
        ImGui::PopID();
        ImGui::End();
    }

    const bool overButtons = g.IO.MousePos.x >= root->Pos.x + root->Size.x - 1 - (docked ? 2 : 3) * 28.f &&
                             g.IO.MousePos.y < root->Pos.y + titleHeight;
    if (interactive && overWindow && !overButtons && title.Contains(g.IO.MousePos) &&
        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        toggle();
        ImGui::SetHoveredID(root->ID); // or the click would start moving the window
    }

    if (first && state.maximized) {
        if (g.MovingWindow && g.MovingWindow->RootWindowDockTree == root && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            // Dragged off its place: back to the previous size, with the title bar still under the mouse.
            g.ActiveIdClickOffset.x *= state.size.x / std::max(1.f, root->Size.x);
            state.position = {g.IO.MousePos.x - g.ActiveIdClickOffset.x, g.IO.MousePos.y - g.ActiveIdClickOffset.y};
            state.maximized = false;
            ImGui::SetWindowPos(root, state.position, ImGuiCond_Always);
            ImGui::SetWindowSize(root, state.size, ImGuiCond_Always);
        } else if (!(viewport->Flags & ImGuiViewportFlags_IsMinimized)) {
            const auto* monitor = ImGui::GetViewportPlatformMonitor(viewport);
            ImGui::SetWindowPos(root, monitor->WorkPos, ImGuiCond_Always);
            ImGui::SetWindowSize(root, monitor->WorkSize, ImGuiCond_Always);
        }
    }
    // The system's window may have been taken over from another map.
    Platform::SetWindowResizable(windowId, !state.maximized);
}

void cMDI::DrawImGuiViews(const unsigned int dockspaceId) {
    const bool interactive=GV->editState->_isOnTop();
    DocumentData* requestedContextDoc=nullptr;
    m_pMapHoveredDoc = nullptr;
    m_iMainViewportDockedDocCount = 0;
    const auto& io = ImGui::GetIO();
    const ImGuiID mainViewportId = ImGui::GetMainViewport()->ID;
    const auto windowId = [](const ImGuiViewport* viewport) {
        return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(viewport->PlatformHandle));
    };
    if (NeedsMainWindowOnTop(interactive)) {
        // The maps stop belonging to the main window at the end of the first frame.
        if (++m_iMainWindowOnTop == 2) Platform::RaiseWindow(windowId(ImGui::GetMainViewport()), true);
    } else if (m_iMainWindowOnTop > 0) {
        m_iMainWindowOnTop = 0;
        for (const auto& entry : m_vFloating)
            if (const auto* window = ImGui::FindWindowByID(entry.first); window && window->Viewport->PlatformWindowCreated)
                Platform::RaiseWindow(windowId(window->Viewport), false);
    }
    UpdateDialogPlace(interactive);
    bool mapWindowFocused = false;
    for (auto* doc : m_vhDoc) {
        const char* filePath = doc->hParser->GetFilePath();
        std::string stableId;
        if (filePath && *filePath) stableId = filePath;
        else stableId = "untitled-" + std::to_string(reinterpret_cast<std::uintptr_t>(doc));
        auto title = std::string(doc->szFileName);
        if (!doc->bSaved) title.push_back('*');
        if (doc->bImGuiDocked) {
            // Tabs have no room for an icon of their own.
            const float space = std::max(1.f, ImGui::CalcTextSize(" ").x);
            title.insert(0, static_cast<size_t>(std::ceil(21.f / space)), ' ');
        }
        title += "###MapView-" + stableId;

        ImGui::PushID(stableId.c_str());
        ImGuiWindowClass documentWindowClass;
        // Always a window of its own, above the main one, which has the tools for the maps.
        documentWindowClass.ViewportFlagsOverrideSet = ImGuiViewportFlags_CanHostOtherWindows | ImGuiViewportFlags_NoAutoMerge;
        documentWindowClass.ParentViewportId = m_iMainWindowOnTop ? 0 : mainViewportId;
        documentWindowClass.ViewportFlagsOverrideClear = ImGuiViewportFlags_NoTaskBarIcon;
        // Every tab has its own close button.
        documentWindowClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton;
        // ImGui removes a tab at once when it's closed, but the map may still stay open after a question.
        const bool asksBeforeClosing = !doc->bSaved || HasUnappliedChanges(doc);
        if (asksBeforeClosing)
            documentWindowClass.TabItemFlagsOverrideSet = ImGuiTabItemFlags_NoAssumedClosure;
        ImGui::SetNextWindowClass(&documentWindowClass);
        ImGui::SetNextWindowDockID(dockspaceId, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints({320.f, 200.f}, {FLT_MAX, FLT_MAX});
        bool open = doc->bImGuiOpen;
        ImGui::PushStyleColor(ImGuiCol_ResizeGrip, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ResizeGripHovered, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ResizeGripActive, IM_COL32(0, 0, 0, 0));
        // Without inputs also a dialog in the window of the map wouldn't get them.
        const bool hasDialog = !interactive && GetDialogViewport() && GetDialogViewport() == GetMapViewport(doc);
        const auto flags=ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | (interactive?0:
            (hasDialog ? 0 : ImGuiWindowFlags_NoInputs) | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        const bool active = doc == GetActiveDoc();
        // The toolbars work on the active map, so its title bar stands out also without the focus.
        const auto titleColor = WapMapImGui::Grey(active ? 0x4d : 0x2f);
        ImGui::PushStyleColor(ImGuiCol_TitleBg, titleColor);
        ImGui::PushStyleColor(ImGuiCol_TitleBgActive, titleColor);
        ImGui::PushStyleColor(ImGuiCol_Text, WapMapImGui::Grey(active ? 0xe1 : 0x90));
        if (interactive && doc->bTakeFocus) {
            // Tool windows that appear again after a dialog take the focus too, so it's checked in the next frame.
            const auto* focused = GImGui->NavWindow ? GImGui->NavWindow->RootWindow : nullptr;
            if (!active || (focused && focused == ImGui::FindWindowByName(title.c_str()))) doc->bTakeFocus = false;
            else ImGui::SetNextWindowFocus();
        }
        const bool visible = ImGui::Begin(title.c_str(), doc->bImGuiDocked ? &open : nullptr, flags);
        if (!interactive) open = true;
        // GetCurrentWindow() would make ImGui stop reporting the title bar and the tab as hovered.
        auto* window = ImGui::GetCurrentWindowRead();
        doc->iWindowId = window->ID;
        if (!open && asksBeforeClosing && window->DockNode) {
            window->DockNode->WantCloseTabId = 0;
            // The question doesn't change which map is active, so its tab stays selected too.
            if (auto* tabs = window->DockNode->TabBar; tabs && tabs->NextSelectedTabId == window->TabId) tabs->NextSelectedTabId = 0;
        }
        if (interactive && !window->DockIsActive && window->Viewport->PlatformRequestClose) open = false;
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();
        // Begin exposes the title bar or dock tab even for inactive tabs.
        if(interactive && !bBlock && ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
            requestedContextDoc=doc;
        if (doc->bImGuiDocked && ImGui::IsWindowDocked()) {
            const auto* node = ImGui::GetWindowDockNode();
            const auto tab = ImGui::GetCurrentWindow()->DC.DockTabItemRect;
            if (node && node->HostWindow && node->TabBar && tab.GetWidth() > 0) {
                auto* draw = node->HostWindow->DrawList;
                draw->PushClipRect(ImMax(tab.Min, node->TabBar->BarRect.Min), ImMin(tab.Max, node->TabBar->BarRect.Max));
                WapMapImGui::Sprite(draw, *hge, DocumentIcon(doc->hParser),
                    {std::floor(tab.Min.x + ImGui::GetStyle().FramePadding.x), std::floor((tab.Min.y + tab.Max.y) / 2 - 8)});
                draw->PopClipRect();
            }
        }
        doc->bImGuiDocked = ImGui::IsWindowDocked();
        doc->bImGuiOpen = open;
        doc->bShown = visible && !(ImGui::GetWindowViewport()->Flags & ImGuiViewportFlags_IsMinimized);
        if (ImGui::IsWindowDocked() &&
            ImGui::GetWindowViewport()->ID == mainViewportId)
            ++m_iMainViewportDockedDocCount;
        if (visible) {
            if (interactive && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
                mapWindowFocused = true;
                m_pRequestedActiveDoc = doc;
            }
            const ImVec2 available = ImGui::GetContentRegionAvail();
            const ImVec2 origin=ImGui::GetCursorScreenPos();
            const float ruler=GV->editState->hRulers->IsVisible()?24.f:0.f;
            const float scrollbar=ImGui::GetStyle().ScrollbarSize;
            const ImVec2 imageSize{std::max(1.f,available.x-ruler-scrollbar),std::max(1.f,available.y-ruler-scrollbar)};
            doc->iViewportWidth = static_cast<int>(imageSize.x);
            doc->iViewportHeight = static_cast<int>(imageSize.y);
            doc->bInMainWindow = ImGui::GetWindowViewport() == ImGui::GetMainViewport();
            doc->fViewportX = origin.x+ruler;
            doc->fViewportY = origin.y+ruler;
            ImGui::SetCursorScreenPos({origin.x+ruler,origin.y+ruler});
            const bool composite = active;
            const unsigned int texture = doc->hViewport
                ? doc->hViewport->GetTextureHandle(composite)
                : 0;
            if (texture) {
                ImGui::Image(static_cast<ImTextureID>(texture),
                             imageSize,
                             {0.0f, 0.0f}, {1.0f, 1.0f});
                const ImVec2 imageMin = ImGui::GetItemRectMin();
                // An open menu blocks the map, but the right button only moves the menu to another place.
                const bool hovered = ImGui::IsItemHovered() || (ImGui::IsMouseClicked(ImGuiMouseButton_Right) &&
                    ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup));
                if (interactive && hovered) {
                    m_pMapHoveredDoc = doc;
                    m_fMapInputOriginX = imageMin.x;
                    m_fMapInputOriginY = imageMin.y;
                    m_iMapInputViewportId = ImGui::GetWindowViewport()->ID;
                    if (io.MouseWheel != 0.0f) {
                        // Some mice and touchpads send parts of a step.
                        m_fMapWheelRemainder += io.MouseWheel;
                        const int steps = static_cast<int>(m_fMapWheelRemainder);
                        m_fMapWheelRemainder -= static_cast<float>(steps);
                        m_iPendingMapWheel += steps;
                    }
                    const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
                                         ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
                                         ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
                    // Any button and the wheel work at once also on another map. It's activated before it gets them,
                    // and ImGui itself gives the focus only for the left button. Drawing starts with the next click,
                    // because every map has its own tile and brush.
                    if ((clicked && !ImGui::IsWindowFocused()) || (m_iPendingMapWheel != 0 && !active)) {
                        ImGui::SetWindowFocus();
                        mapWindowFocused = true;
                        m_pRequestedActiveDoc = doc;
                    }
                    const auto& editor = *GV->editState;
                    const bool drawing = editor.iMode == EWW_MODE_TILE && editor.iActiveTool != EWW_TOOL_NONE &&
                                         editor.iActiveTool != EWW_TOOL_ZOOM && !ImGui::IsKeyDown(ImGuiKey_Space) &&
                                         !ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
                    if (clicked && (active || !drawing)) {
                        m_pMapCapturedDoc = doc;
                        m_fMapCaptureOriginX = imageMin.x;
                        m_fMapCaptureOriginY = imageMin.y;
                        m_iMapCaptureViewportId = ImGui::GetWindowViewport()->ID;
                        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                            m_iPendingMapMouseDown |= 1u << ImGuiMouseButton_Left;
                        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                            m_iPendingMapMouseDown |= 1u << ImGuiMouseButton_Right;
                        if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
                            m_iPendingMapMouseDown |= 1u << ImGuiMouseButton_Middle;
                    }
                }
            } else {
                ImGui::TextUnformatted("Map viewport texture is unavailable.");
            }
            DrawDocumentNavigation(doc,origin,{origin.x+ruler,origin.y+ruler},imageSize,interactive);
            if (doc->assetLoading) {
                WapMapImGui::Spinner({origin.x + ruler + imageSize.x / 2, origin.y + ruler + imageSize.y / 2});
            }
        }
        ImGui::End();
        ImGui::PopStyleColor(3);
        if (window->Active && !window->Hidden) DrawFloatingFrame(window, active, interactive, open);
        ImGui::PopID();
        if (interactive && !open) m_pRequestedCloseDoc = doc;
    }
    std::erase_if(m_vFloating, [frame = ImGui::GetFrameCount()](const auto& entry) { return entry.second.frame + 1 < frame; });
    // Panels and dialogs drawn in the main window would be covered by these maps.
    ImGui::GetIO().ConfigViewportsNoAutoMerge = !m_vFloating.empty();
    if(requestedContextDoc) {
        m_pContextDoc=requestedContextDoc;
        ImGui::OpenPopup("###DocumentContext");
        // Without a position it would be drawn in the main window, also above a detached map.
        ImGui::SetNextWindowPos(ImGui::GetMousePos(), ImGuiCond_Appearing);
    }
    const WapMapImGui::MenuStyle menuStyle;
    if(WapMapImGui::BeginMenuPopup("###DocumentContext")) {
        if(std::find(m_vhDoc.begin(),m_vhDoc.end(),m_pContextDoc)==m_vhDoc.end() || !interactive || bBlock) {
            ImGui::CloseCurrentPopup();
        } else {
            hContext->GetElementByID(MDI_CONTEXT_CLOSEEXCEPTACTIVE)->SetEnabled(m_vhDoc.size()>1 && !bBlock);
            hContext->GetElementByID(MDI_CONTEXT_CLOSEALL)->SetEnabled(!bBlock);
            hContext->GetElementByID(MDI_CONTEXT_RELOAD)->SetEnabled(!bBlock && strlen(m_pContextDoc->hParser->GetFilePath())>0);
            ImGui::BeginDisabled(bBlock || m_pContextAction!=nullptr);
            WapMapImGui::ContextMenu(hContext,*hge,[&](SHR::Context* context,int id) {
                m_pContextAction=context;
                m_iContextActionId=id;
                m_pContextActionDoc=m_pContextDoc;
            });
            ImGui::EndDisabled();
        }
        ImGui::EndPopup();
    }
    hge->Input_SetKeyboardCaptureOverride(mapWindowFocused);
    if (!mapWindowFocused) m_pRequestedActiveDoc = nullptr;
}

void cMDI::MoveMouseToMap(float x, float y) {
    const auto* doc = GetActiveDoc();
    if (!doc || !doc->hViewport) return;
    x = doc->fViewportX + x * doc->iViewportWidth / std::max(1, doc->hViewport->GetWidth());
    y = doc->fViewportY + y * doc->iViewportHeight / std::max(1, doc->hViewport->GetHeight());
    if (doc->bInMainWindow) {
        const auto* mainViewport = ImGui::GetMainViewport();
        hge->Input_SetMousePos(x - mainViewport->Pos.x, y - mainViewport->Pos.y);
    } else {
        hge->Input_SetPhysicalMouseScreenPos(x, y);
    }
}

void cMDI::RouteImGuiInput() {
    // ImGui sets a cursor only when it changes, so the one of a map is put away here.
    struct CursorReset {
        const cMDI* mdi;
        bool wasRouted;
        ~CursorReset() { if (wasRouted && !mdi->m_bMapInputRouted) GV->SetCursor(DEFAULT); }
    } cursorReset{this, m_bMapInputRouted};
    m_bMapInputRouted = false;
    // The map input widget is placed at (0,0) in legacy coordinates. Leaving
    // it visible over the main window intercepts welcome-screen links.
    struct MapInputVisibility {
        cMDI* mdi;
        bool visible=false;
        ~MapInputVisibility() {
            if(auto* viewport=GV->editState->vPort)
                viewport->GetWidget()->setVisible(visible);
        }
    } inputVisibility{this};
    DocumentData* doc = m_pMapCapturedDoc ? m_pMapCapturedDoc : m_pMapHoveredDoc;
    if (!doc) return;
    if (std::find(m_vhDoc.begin(), m_vhDoc.end(), doc) == m_vhDoc.end()) {
        m_pMapCapturedDoc = nullptr;
        m_pMapHoveredDoc = nullptr;
        return;
    }
    if (!doc->hViewport) return;

    const auto& io = ImGui::GetIO();
    bool left = io.MouseDown[ImGuiMouseButton_Left];
    bool right = io.MouseDown[ImGuiMouseButton_Right];
    bool middle = io.MouseDown[ImGuiMouseButton_Middle];
    // The coordinates below only make sense for the widget of the active map.
    // Without it a click would reach the title bar or menus of the main window.
    if (doc != GetActiveDoc()) {
        m_iPendingMapWheel = 0;
        if (!left && !right && !middle) {
            m_pMapCapturedDoc = nullptr;
            m_iPendingMapMouseDown = 0;
        }
        return;
    }
    const float originX = m_pMapCapturedDoc ? m_fMapCaptureOriginX : m_fMapInputOriginX;
    const float originY = m_pMapCapturedDoc ? m_fMapCaptureOriginY : m_fMapInputOriginY;
    float mouseX = io.MousePos.x;
    float mouseY = io.MousePos.y;
    const auto* mainViewport = ImGui::GetMainViewport();
    hge->Input_GetPhysicalMouseButtons(&left, &right, &middle);
    left = left || (m_iPendingMapMouseDown & (1u << ImGuiMouseButton_Left));
    right = right || (m_iPendingMapMouseDown & (1u << ImGuiMouseButton_Right));
    middle = middle || (m_iPendingMapMouseDown & (1u << ImGuiMouseButton_Middle));
    // A button pressed elsewhere, like on the title bar of a moved window, is not for the map.
    if (!m_pMapCapturedDoc && (left || right || middle)) return;
    if (m_pMapCapturedDoc
            ? m_iMapCaptureViewportId == mainViewport->ID
            : m_iMapInputViewportId == mainViewport->ID) {
        hge->Input_GetPhysicalMousePos(&mouseX, &mouseY);
        mouseX += mainViewport->Pos.x - originX;
        mouseY += mainViewport->Pos.y - originY;
    } else {
        hge->Input_GetPhysicalMouseScreenPos(&mouseX, &mouseY);
        mouseX -= originX;
        mouseY -= originY;
    }
    if (!m_pMapCapturedDoc &&
        (mouseX < 0.0f || mouseY < 0.0f ||
         mouseX >= static_cast<float>(doc->iViewportWidth) ||
         mouseY >= static_cast<float>(doc->iViewportHeight))) {
        m_pMapHoveredDoc = nullptr;
        m_iPendingMapWheel = 0;
        return;
    }
    const float scaleX = static_cast<float>(doc->hViewport->GetWidth()) /
                         std::max(1, doc->iViewportWidth);
    const float scaleY = static_cast<float>(doc->hViewport->GetHeight()) /
                         std::max(1, doc->iViewportHeight);
    inputVisibility.visible=doc==GetActiveDoc();
    m_bMapInputRouted = true;
    // The map sets its cursor again with every movement, like in the main window.
    if (mouseX != m_fRoutedMouseX || mouseY != m_fRoutedMouseY) GV->SetCursor(DEFAULT);
    m_fRoutedMouseX = mouseX;
    m_fRoutedMouseY = mouseY;
    hge->Input_SetMouseStateOverride(mouseX * scaleX, mouseY * scaleY,
                                     left, right, middle, m_iPendingMapWheel);
    m_iPendingMapMouseDown = 0;
    m_iPendingMapWheel = 0;

    if (m_pMapCapturedDoc && !left && !right && !middle) m_pMapCapturedDoc = nullptr;
}

void cMDI::ProcessImGuiActions() {
    if(m_pNavigationDoc && !bBlock) m_pRequestedActiveDoc=m_pNavigationDoc;
    if(m_pContextAction) {
        auto* context=m_pContextAction;
        auto* doc=m_pContextActionDoc;
        const int id=m_iContextActionId;
        m_pContextAction=nullptr;
        m_pContextActionDoc=nullptr;
        const auto it=std::find(m_vhDoc.begin(),m_vhDoc.end(),doc);
        if(!bBlock && it!=m_vhDoc.end() && (context==hContext || context==hContextClosed)) {
            auto* entry=context->GetElementByID(id);
            if(entry && entry->IsEnabled()) {
                const int index=static_cast<int>(it-m_vhDoc.begin());
                if(index!=m_iActiveDoc) {
                    GV->editState->PrepareForDocumentSwitch();
                    SetActiveDocIt(index);
                }
                m_iContextMenuFocusedDoc=index;
                m_pRequestedActiveDoc=nullptr;
                context->EmulateClickID(id);
                hContext->hide();
                hContextClosed->hide();
                return;
            }
        }
    }
    if (m_pRequestedActiveDoc) {
        const auto it = std::find(m_vhDoc.begin(), m_vhDoc.end(), m_pRequestedActiveDoc);
        if (!bBlock && it != m_vhDoc.end()) {
            const int requestedIndex = static_cast<int>(it - m_vhDoc.begin());
            if (requestedIndex != m_iActiveDoc) {
                GV->editState->PrepareForDocumentSwitch();
                SetActiveDocIt(requestedIndex);
            }
            if (m_pRequestedActiveDoc->hViewport &&
                (m_pMapHoveredDoc==m_pRequestedActiveDoc || m_pMapCapturedDoc==m_pRequestedActiveDoc)) {
                m_pRequestedActiveDoc->hViewport->GetWidget()->setVisible(true);
                m_pRequestedActiveDoc->hViewport->GetWidget()->requestFocus();
            }
        }
        m_pRequestedActiveDoc = nullptr;
    }

    if(m_pNavigationDoc) {
        auto* doc=m_pNavigationDoc;
        m_pNavigationDoc=nullptr;
        if(doc==GetActiveDoc()) {
            doc->fCamX=GV->editState->fCamX=m_fNavigationX;
            doc->fCamY=GV->editState->fCamY=m_fNavigationY;
            doc->hViewport->MarkToRedraw();
        }
    }
    if(m_pGuideActionDoc) {
        if(std::find(m_vhDoc.begin(),m_vhDoc.end(),m_pGuideActionDoc)!=m_vhDoc.end())
            m_pGuideActionDoc->vGuides.push_back(m_guideAction);
        m_pGuideActionDoc=nullptr;
    }
    if (m_pRequestedCloseDoc) {
        DocumentData* closingDoc = m_pRequestedCloseDoc;
        const auto it = std::find(m_vhDoc.begin(), m_vhDoc.end(), closingDoc);
        m_pRequestedCloseDoc = nullptr;
        if (it != m_vhDoc.end()) {
            const int closingIndex = static_cast<int>(it - m_vhDoc.begin());
            // Its window is drawn also behind the questions, and a closed one would ask for closing again.
            closingDoc->bImGuiOpen = true;
            CloseDocByIt(closingIndex);
        }
    }
}
#endif

void cMDI::SetActiveDoc(DocumentData *doc) {
    for (int i = 0; i < m_vhDoc.size(); i++) {
        if (m_vhDoc[i] == doc) {
            m_iActiveDoc = i;
            GV->editState->DocumentSwitched();
            return;
        }
    }
}

void cMDI::SetActiveDocIt(int it) {
    m_iLastActiveDoc = m_iActiveDoc;
    m_iActiveDoc = it;
    GV->editState->DocumentSwitched();
}

void cMDI::ReportSaveError(const WWD::Exception &exc, const char *pszPath) {
#ifdef BUILD_DEBUG
    GV->Console->Printf("~r~WWD exception: ~y~%d ~w~(~y~%s~w~:~y~%d~w~)", exc.iErrorCode, exc.szFile, exc.iLine);
#else
    GV->Console->Printf("~r~WWD exception ~y~%d", exc.iErrorCode);
#endif
    char text[1024];
    snprintf(text, sizeof(text), GETL2S("Various", "UnableToSave"), pszPath);
    State::MessageBox(PRODUCT_NAME, text, ST_DIALOG_ICON_ERROR);
}

void cMDI::UpdateWindowTitle(const char *pszFileName, bool bSaved) {
    const std::string suffix = std::string(bSaved ? "" : "*") + " - " + WA_TITLEBAR;
    std::string name(pszFileName);
    // HGE keeps the title in a 256 bytes long buffer
    const size_t maxLength = 255 - suffix.length();
    if (name.length() > maxLength)
        name = name.substr(0, maxLength - 3) + "...";
    hge->System_SetState(HGE_TITLE, (name + suffix).c_str());
}

void cMDI::SaveCurrent() {
    if (GV->editState->iActiveTool == EWW_TOOL_EDITOBJ) return; // its unsaved objects are on the map
    if (strlen(GV->editState->hParser->GetFilePath()) == 0) {
        GV->editState->SaveAs();
        return;
    }
    if (!GetActiveDoc()->bSaved) {
        try {
            PrepareDocToSave(GetActiveDocIt());
            GV->editState->hParser->CompileToFile(GV->editState->hParser->GetFilePath(), true, GV->iKeepBackups);
            GetActiveDoc()->bSaved = true;
            GetActiveDoc()->hUndoMgr->MarkSaved();

            char *filename = SHR::GetFile(GV->editState->hParser->GetFilePath());
            UpdateWindowTitle(filename, true);
            delete[] filename;
        }
        catch (WWD::Exception &exc) {
            ReportSaveError(exc, GV->editState->hParser->GetFilePath());
        }
    }
}

void cMDI::ReloadActiveDoc() {
    DropObjectEdit(m_iActiveDoc);
    m_iContextMenuFocusedDoc = m_iActiveDoc;
    bReloadingMap = true;
    GV->StateMgr->Push(new State::LoadMap(GetActiveDoc()->hParser->GetFilePath()));
}

bool cMDI::OpenRoom(int room) {
    auto *document = GetActiveDoc();
    auto *format = document ? document->hParser->GetFormat() : nullptr;
    if (!format || room == format->GetRoom() || room < 0 || room >= static_cast<int>(format->GetRooms().size())) return false;
    GV->editState->SetTool(EWW_TOOL_NONE); // what is being edited goes back to the map
    // Going there and back without changing anything on the way isn't worth new steps.
    const auto &versions = *document->versions;
    const size_t active = versions.active, position = document->hUndoMgr->WWD::History::GetPosition();
    const auto shows = [&](size_t version) { return versions.list[version].parser->GetFormat()->GetRoom() == room; };
    if (!position && active && versions.list[active].isRoom && shows(active - 1)) {
        return GoToVersion(active - 1, versions.list[active - 1].history->WWD::History::GetStepsCount());
    }
    if (position == document->hUndoMgr->WWD::History::GetStepsCount() && active + 1 < versions.list.size() &&
        versions.list[active + 1].isRoom && shows(active + 1)) {
        return GoToVersion(active + 1, 0);
    }
    cMapVersions::Version version;
    auto *game = GV->editState->GetGameScript();
    const auto info = format->GetRooms()[room];
    version.label = std::string(GETL2S("History", "OpenRoom")) + ": " +
        (game ? Games::GetText(game->GetRoomLabel(Games::ToScript(info, room, *document->hParser))) : info.name);
    version.isRoom = true;
    return Reopen([&](auto *serializer) { return format->OpenRoom(*document->hParser, room, serializer); }, false, &version);
}

void cMDI::SetLevelAvailable(int level, bool available) {
    auto *document = GetActiveDoc();
    auto *format = document ? document->hParser->GetFormat() : nullptr;
    if (!format || level == document->hParser->GetBaseLevel()) return;
    auto levels = format->GetLevels();
    if (levels.contains(level) == available) return;
    GV->editState->SetTool(EWW_TOOL_NONE);
    if (!available && format->GetUsedLevels(*document->hParser).contains(level)) {
        State::MessageBox(PRODUCT_NAME, GETL2S("Various", "LevelInUse"), ST_DIALOG_ICON_INFO);
        return;
    }
    if (available) levels.insert(level);
    else levels.erase(level);
    cMapVersions::Version version;
    version.label = std::string(available ? GETL2S("History", "AddLevel") : GETL2S("History", "RemoveLevel")) + ": " +
        std::to_string(level) + ". " + Games::GetText(Games::GetInfo(document->hParser->GetGame()).GetLevelName(level));
    Reopen([&](auto *serializer) { return format->OpenWithLevels(*document->hParser, levels, serializer); }, true, &version);
}

bool cMDI::GoToVersion(size_t version, size_t position) {
    auto *document = GetActiveDoc();
    auto &versions = *document->versions;
    if (version == versions.active || version >= versions.list.size()) return false;
    const bool back = version < versions.active;
    bool possible = true;
    for (size_t i = versions.active; possible && i != version; back ? --i : ++i) {
        auto &history = *versions.list[i].history;
        possible = history.MoveTo(back ? 0 : history.WWD::History::GetStepsCount());
    }
    possible = possible && versions.list[version].history->MoveTo(position);
    if (!possible) {
        versions.KeepOnlyActive();
        document->hUndoMgr->MarkChanged();
        GV->editState->SyncSavedState();
        return false;
    }
    auto &target = versions.list[version];
    auto *format = target.parser->GetFormat();
    const bool sameRoom = format->GetRoom() == document->hParser->GetFormat()->GetRoom();
    return Reopen([&](auto *serializer) {
        format->Resume(*target.parser, *document->hParser, serializer);
        return target.parser;
    }, sameRoom, &target);
}

void cMDI::ChangeVersion(DocumentData *previous, DocumentData *next) {
#ifdef WAPMAP_ENABLE_IMGUI
    next->bTakeFocus = true;
#endif
    auto &versions = *next->versions;
    previous->hUndoMgr->Detach();
    previous->bKeepParser = true;
    if (next->iVersion < versions.list.size()) {
        versions.active = next->iVersion;
        next->hUndoMgr = versions.list[versions.active].history;
        next->hUndoMgr->Attach(next);
        next->bSaved = next->hUndoMgr->IsSaved();
        return;
    }
    versions.DropLater();
    previous->hUndoMgr->DropUndone();
    // A room that was only looked at leaves no step.
    if (versions.active && versions.list[versions.active].isRoom && next->bRoomOpened &&
        !previous->hUndoMgr->WWD::History::GetStepsCount()) {
        previous->bKeepParser = false;
        versions.list.pop_back();
    }
    next->hUndoMgr = new cUndoManager(next);
    if (!next->bSaved) next->hUndoMgr->MarkChanged(); // the former versions keep their saved states
    next->hUndoMgr->SetVersions(&versions);
    versions.list.push_back({next->hParser, next->hUndoMgr, next->strVersionLabel, next->bRoomOpened});
    versions.active = versions.list.size() - 1;
    while (versions.list.size() > cMapVersions::MaxVersions) versions.DropFirst();
}

bool cMDI::CanChangeFormat() {
    auto *document = GetActiveDoc();
    return document && Games::GetInfo(document->hParser->GetGame()).GetPackageOfOtherLevels();
}

// The game finds its files by the paths in a WWD. A map made in the common format doesn't have to have them.
static void FillResources(MapFile::Map &map, const Games::Info &info, int level) {
    if (map.resources.contains("tiles") || level <= 0 || info.newMap.file.empty()) return;
    std::ifstream file(info.directory / Games::InsertNumber(info.newMap.file, level), std::ios::binary);
    const std::string original(std::istreambuf_iterator<char>(file), {});
    if (!original.empty()) map.resources = MapFile::Read(original, 0).resources;
}

// The games know only the low half of a tile's number in a WWD, so they would show tiles of the base level instead.
// Returns how many places become empty.
static int DropFurtherTiles(MapFile::Map &map) {
    constexpr int setSize = 65536;
    int dropped = 0;
    for (auto &room : map.rooms)
        for (auto &layer : room.layers) {
            for (int &tile : layer.tiles)
                if (tile >= setSize) tile = -1, ++dropped;
            if (layer.tileSets.size() > 1) layer.tileSets.resize(1);
        }
    map.tiles.erase(map.tiles.lower_bound(setSize), map.tiles.end());
    return dropped;
}

// False when the user would rather not lose what a WWD has no place for.
static bool AcceptLosses(const std::vector<MapFile::Loss> &losses, int droppedTiles, bool otherLevels) {
    if (losses.empty() && !otherLevels) return true;
    std::string message;
    const auto add = [&](const char *format, int count) {
        char text[1024];
        snprintf(text, sizeof(text), format, count);
        message += std::string(text) + "\n\n";
    };
    if (otherLevels) message = std::string(GETL2S("Various", "WwdOtherLevels")) + "\n\n";
    if (droppedTiles) add(GETL2S("Various", "WwdLosesTiles"), droppedTiles);
    if (!losses.empty()) {
        for (const auto &loss : losses) GV->Console->Printf("~y~%s~w~", engine::map::describe(loss).c_str());
        add(GETL2S("Various", "WwdLosesOther"), static_cast<int>(losses.size()));
    }
    message += GETL2S("Various", "WwdSaveAnyway");
    return State::MessageBox(PRODUCT_NAME, message.c_str(), ST_DIALOG_ICON_WARNING, ST_DIALOG_BUT_YESNO) == RETURN_YES;
}

bool cMDI::SaveInOtherFormat(const std::string &path, bool closing) {
    auto *document = GetActiveDoc();
    auto &parser = *document->hParser;
    const auto &info = Games::GetInfo(parser.GetGame());
    const bool toWwd = parser.GetFormat() != nullptr;
    GV->editState->SetTool(EWW_TOOL_NONE);
    std::string content;
    try {
        PrepareDocToSave(GetActiveDocIt());
        std::stringstream current(std::ios::binary | std::ios::in | std::ios::out);
        parser.CompileToStream(&current);
        std::vector<MapFile::Loss> losses;
        auto map = MapFile::Read(current.str(), LegacyText::mapCodePage, &losses);
        if (toWwd) {
            FillResources(map, info, parser.GetBaseLevel());
            map.properties.erase("baseLevel"); // the paths tell it
            const int dropped = DropFurtherTiles(map);
            content = MapFile::ToWwd(map, LegacyText::mapCodePage, losses);
            if (!AcceptLosses(losses, dropped, !parser.GetFormat()->GetUsedLevels(parser).empty())) return false;
        } else {
            for (const auto &loss : losses) GV->Console->Printf("~y~%s~w~", engine::map::describe(loss).c_str());
            map.game = info.id;
            LevelSets::DropUnnamedSets(map);
            if (parser.GetBaseLevel() > 0) map.properties["baseLevel"] = parser.GetBaseLevel();
            content = MapFile::ToJson(map);
        }
    } catch (const WWD::Exception &exc) {
        ReportSaveError(exc, path.c_str());
        return false;
    } catch (const std::exception &error) {
        State::MessageBox(PRODUCT_NAME, error.what(), ST_DIALOG_ICON_ERROR);
        return false;
    }
    if (!SHR::WriteFileAtomically(path, content, GV->iKeepBackups)) {
        ReportSaveError(WWD_EXCEPTION(WWD::Error_SaveAccess), path.c_str());
        return false;
    }
    const auto filesOf = [](const std::string &map) { return map.substr(0, map.size() - WWD::GetExtensionLength(map)); };
    if (const std::string previous = parser.GetFilePath(); !previous.empty()) {
        const auto from = filesOf(previous), to = filesOf(path);
        if (from != to && SHR::PathExists(from) && SHR::MakeDirectory(to)) SHR::CopyDirR(from.c_str(), to.c_str());
    }
    const bool wasSaved = document->bSaved;
    document->bSaved = true; // under the new name, the old file stays as it was
    if (closing) return true;
    GV->editState->hMruList->PushNewFile(path.c_str(), true);
    const auto open = [&](WWD::CustomMetaSerializer *serializer) -> WWD::Parser * {
        if (!toWwd) return WWD::LoadJsonMap(content, path.c_str(), serializer);
        auto result = std::make_unique<WWD::Parser>(path.c_str(), serializer);
        std::istringstream stream(content, std::ios::binary);
        try {
            result->LoadFromStream(&stream);
        } catch (const WWD::Exception &exc) {
            throw std::runtime_error(std::string(GETL(Lang_ErrorOpeningFile)) + " (" + std::to_string(exc.iErrorCode) + ')');
        }
        return result.release();
    };
    if (!Reopen(open, true)) document->bSaved = wasSaved;
    return true;
}

bool cMDI::Reopen(const Opener &open, bool keepView, const cMapVersions::Version *version) {
    auto *document = GetActiveDoc();
    GV->editState->SetTool(EWW_TOOL_NONE); // what is being edited goes back to the map
    auto next = std::make_unique<DocumentData>();
    next->iWapMapBuild = document->iWapMapBuild;
    next->iMapBuild = document->iMapBuild;
    next->strMapVersion = document->strMapVersion;
    auto serializer = std::make_unique<cIO_WWDx>(next.get());
    try {
        next->hParser = open(serializer.get());
    } catch (const std::exception &error) {
        State::LoadMap::ShowError(error);
        return false;
    }
    GV->editState->StoreDocumentState();
    if (version) {
        auto &versions = *document->versions;
        next->versions = document->versions;
        next->iVersion = versions.list.size();
        for (size_t i = 0; i < versions.list.size(); ++i)
            if (versions.list[i].parser == next->hParser) next->iVersion = i;
        next->strVersionLabel = version->label;
        next->bRoomOpened = version->isRoom;
        auto &left = versions.list[versions.active];
        left.cameraX = document->fCamX;
        left.cameraY = document->fCamY;
        left.zoom = document->fZoom;
        left.plane = document->iSelectedPlane;
        if (!keepView && next->iVersion < versions.list.size()) {
            next->bKeepView = true;
            next->fCamX = version->cameraX;
            next->fCamY = version->cameraY;
            next->fZoom = version->zoom;
            next->iSelectedPlane = version->plane;
        }
    }
    if (keepView) {
        next->bKeepView = true;
        next->fCamX = document->fCamX;
        next->fCamY = document->fCamY;
        next->fZoom = document->fZoom;
        next->iSelectedPlane = document->iSelectedPlane;
    }
    if (next->bKeepView)
        next->iSelectedPlane = std::clamp(next->iSelectedPlane, 0, next->hParser->GetPlanesCount() - 1);
    serializer.release();
    if (!document->bSaved) m_vhAutoFixedMaps.insert(next->hParser);
    m_iContextMenuFocusedDoc = m_iActiveDoc;
    bReloadingMap = true;
    GV->StateMgr->Push(new State::LoadMap(next.release()));
    return true;
}

WWD::Parser *cMDI::GetActiveParser() {
    return GV->editState->hParser;
}

std::string cMDI::GetWindowCaption(const char *caption, int windowWidth) {
    auto *mdi = GV->editState->MDI;
    const auto *document = mdi ? mdi->GetActiveDoc() : nullptr;
    // A window hides and returns with its map, so the name says something only next to another map.
    if (!document || std::ranges::count_if(mdi->m_vhDoc, &DocumentData::bShown) < 2) return caption;
    const std::string start = std::string(caption) + ": ";
    const int closeButton = 24; // the text is centred, so the space is taken on both sides
    return start + ShortenFileName(document->szFileName,
                                   windowWidth - 2 * closeButton - int(GV->fntMyriad16->GetStringWidth(start.c_str())));
}

std::string cMDI::GetDocName(WWD::Parser &parser) {
    char *file = SHR::GetFile(parser.GetFilePath());
    std::string name(file);
    delete[] file;
    name.resize(name.size() - WWD::GetExtensionLength(name));
    if (auto *format = parser.GetFormat())
        if (const auto rooms = format->GetRooms(); rooms.size() > 1 && !rooms[format->GetRoom()].name.empty())
            name += " [" + rooms[format->GetRoom()].name + ']';
    return name;
}

void cMDI::UpdateMaxTabSize() {
    cTabMDI::MaxTabWidth = m_vhDoc.empty() ? hge->System_GetState(HGE_SCREENWIDTH) : (hge->System_GetState(HGE_SCREENWIDTH) - 16 - m_iAddTabButtonOffset * 2) / m_vhDoc.size();
}

bool cMDI::IsDocAlreadyOpen(const std::string& path) {
    for (auto dd : m_vhDoc) {
        if (path == dd->hParser->GetFilePath()) {
            GV->editState->PrepareForDocumentSwitch();
            SetActiveDoc(dd);
            return true;
        }
    }
    return false;
}

cTabMDI::cTabMDI() {
    dd = 0;
    bFocused = false;
    fTimer = 0;
    fCloseTimer = 0;
}

cTabMDI::~cTabMDI() {

}

void cTabMDI::Update() {
    /*if (bSelected && fTimer < 0.5f) {
        fTimer += hge->Timer_GetDelta();
        if (fTimer > 0.5f) fTimer = 0.5f;
        return;
    } else if (!bSelected && fTimer > 0.25f) {
        fTimer -= hge->Timer_GetDelta();
        if (fTimer < 0.25f) fTimer = 0.25f;
    }*/

    if (!bSelected && bFocused && fTimer < 0.2f) {
        fTimer += hge->Timer_GetDelta();
        if (fTimer > 0.2f) fTimer = 0.2f;
    } else if ((bSelected || !bFocused) && fTimer > 0) {
        fTimer -= hge->Timer_GetDelta();
        if (fTimer < 0) fTimer = 0;
    }
}

int cTabMDI::GetWidth() {
    /*if (dd == 0)
        return 36 ;*/

    std::string desc(dd->szFileName);
    if (!dd->bSaved) desc.push_back('*');
    return std::min(int(GV->fntMyriad16->GetStringWidth(desc.c_str()) + 55), MaxTabWidth);
}

std::string cMDI::ShortenFileName(const std::string &name, int maxWidth, bool bSaved) {
    const std::string mark = bSaved ? "" : "*";
    if (GV->fntMyriad16->GetStringWidth((name + mark).c_str()) <= maxWidth) return name + mark;

    const std::string suffix = "..." + mark;
    size_t fits = 0, tooLong = name.length();
    while (fits + 1 < tooLong) {
        const size_t mid = (fits + tooLong) / 2;
        if (GV->fntMyriad16->GetStringWidth((name.substr(0, mid) + suffix).c_str()) <= maxWidth)
            fits = mid;
        else
            tooLong = mid;
    }
    // don't split a multibyte UTF-8 character
    while (fits > 0 && (name[fits] & 0xC0) == 0x80) --fits;
    return name.substr(0, fits) + suffix;
}

int cTabMDI::Render(int x, int y, bool bdisabled, bool bselected) {
    bSelected = bselected;
    int tabWidth = GetWidth();
    // 31 pixels for the icon on the left, 22 for the close button on the right
    const std::string desc = cMDI::ShortenFileName(dd->szFileName, tabWidth - 31 - 22, dd->bSaved);

    if (bselected || fTimer > 0) {
        SHR::SetQuad(&q, 0xFFFFFFFF, x, y, x + GetWidth(), y + LAY_MDI_H);
        q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = bselected ? 0xFF0F0F0F : SETA(0xFFFFFF, fTimer * 0x70);
        hge->Gfx_RenderQuad(&q);
    }

    if (!bselected) {
        RenderSeparator(x, y);
    }

    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    bCloseFocused = (!bdisabled && mx > x + tabWidth - 16 && my > y + 5 && mx < x + tabWidth - 5 && my < y + LAY_MDI_H - 5 &&
                         GV->editState->conMain->getWidgetAt(mx, my) == NULL);

    if (bCloseFocused && fCloseTimer < 0.2f) {
        fCloseTimer += hge->Timer_GetDelta();
        if (fCloseTimer > 0.2f) fCloseTimer = 0.2f;
    } else if (!bCloseFocused && fCloseTimer > 0.0f) {
        fCloseTimer -= hge->Timer_GetDelta();
        if (fCloseTimer < 0.0f) fCloseTimer = 0.0f;
    }

    hge->Gfx_SetClipping(x, y, tabWidth - 18, LAY_MDI_H);
    hgeSprite* icon = DocumentIcon(dd->hParser);
    icon->SetColor(0xFFFFFFFF);
    icon->Render(x + 9, y + 4);

    GV->fntMyriad16->SetColor(SETA(0xe1e1e1, bdisabled ? 0x77 : 0xFF));
    GV->fntMyriad16->Render(x + 31, y + 5, HGETEXT_LEFT, desc.c_str(), 0);
    hge->Gfx_SetClipping();

    GV->sprTabCloseButton->SetColor(SETA(0xFFFFFF, bdisabled ? 0x77 : 0xFF));
    GV->sprTabCloseButton->Render(x + tabWidth - 16, y + 7);

    if (fCloseTimer > 0.f) {
        GV->sprTabCloseButtonFocused->SetColor(SETA(0xFFFFFF, fCloseTimer * 5.f * 128.f));
        GV->sprTabCloseButtonFocused->Render(x + tabWidth - 18, y + 6);
    }

    return tabWidth;
}

void cTabMDI::RenderSeparator(int x, int y, bool right) {
    if (index && (right ? !bSelected : !hMDI->m_vhDoc[index - 1]->hTab->bSelected)) {
        int alpha = 255 - (right ? fTimer : std::max(fTimer, hMDI->m_vhDoc[index - 1]->hTab->fTimer)) * 4 * 255;
        hge->Gfx_RenderLine(x, y + 2, x, y + LAY_MDI_H - 2, SETA(GV->colLineBright, alpha));
    }
}

void cTabMDI::RenderBG(int x, int y, int w, int st, bool bfirst, bool bclosed) {
    int xoff = 0;
    if (bfirst) {
        GV->hGfxInterface->sprBreadcrumb[st][0]->Render(x, y);
        xoff = 5;
    } else {
        GV->hGfxInterface->sprBreadcrumb[st][3]->Render(x, y);
        xoff = 14;
    }
    GV->hGfxInterface->sprBreadcrumb[st][1]->RenderStretch(x/* + xoff*/, y, x + w - 1 /*- (bclosed || bfirst) * 4 - 4*/, y + 26);
    if (bclosed)
        GV->hGfxInterface->sprBreadcrumb[st][4]->Render(x + w - 8, y);
    else
        GV->hGfxInterface->sprBreadcrumb[st][2]->Render(x + w - (bfirst * 4) - 4, y);
}
