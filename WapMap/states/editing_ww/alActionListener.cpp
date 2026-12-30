#include "../editing_ww.h"
#include "../../games/editor.h"
#include "../../windows/mapShotValidation.h"
#include "../../windows/mapShotImageWriter.h"
#include "../../windows/chromeGeometry.h"
#include "../../globals.h"
#include "../../../shared/commonFunc.h"
#include "../loadmap.h"
#include "../../langID.h"
#include "../dialog.h"
#include "../../cObjectUserData.h"
#include "../../returncodes.h"
#include "../../cAppMenu.h"
#include "../../../shared/gcnWidgets/wComboButton.h"
#include "../../cNativeController.h"
#include <cmath>
#include <filesystem>
#include "../../databanks/logics.h"
#include "../../databanks/tiles.h"
#include "../../databanks/sounds.h"
#include "../../databanks/anims.h"
#include "../../databanks/imageSets.h"
#include "../../windows/window.h"
#include "../../version.h"
#include "../../platform/platform.h"
#include <cstdint>
#include <utility>

extern HGE *hge;

namespace State {
    void EditingWWMainListener::action(const gcn::ActionEvent &actionEvent) {
        if (actionEvent.getSource() == m_hOwn->winLogicBrowser) {
            //m_hOwn->SyncLogicBrowser();
        } else if (actionEvent.getSource() == m_hOwn->butbrlRename) {
            cCustomLogic *logic = m_hOwn->hCustomLogics->GetAssetByIterator(m_hOwn->lbbrlLogicList->getSelected());
            int ret = State::InputDialog(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "DialogInputName"), ST_DIALOG_BUT_OKCANCEL, logic->GetName().c_str());
            if (ret == RETURN_OK) {
                if (GV->szLastInputDialogText.empty()) {
                    State::MessageBox(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "DialogInputNameErrorEmpty"), ST_DIALOG_ICON_ERROR);
                } else if (logic->GetName() != GV->szLastInputDialogText) {
                    const std::string strOldName(logic->GetName());
                    if (m_hOwn->hCustomLogics->RenameLogic(logic, GV->szLastInputDialogText)) {
                        m_hOwn->SyncLogicBrowser();
                        bool bObjFnd = false;
                        for (int i = 0; i < m_hOwn->plMain->GetObjectsCount(); i++)
                            if (!strcmp(m_hOwn->plMain->GetObjectByIterator(i)->GetLogic(), "CustomLogic") &&
                                !strcmp(m_hOwn->plMain->GetObjectByIterator(i)->GetName(), strOldName.c_str())) {
                                bObjFnd = true;
                                break;
                            }
                        if (bObjFnd && State::MessageBox(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "RenamePrompt"),
                                                         ST_DIALOG_ICON_QUESTION, ST_DIALOG_BUT_YESNO) == RETURN_YES) {
                            for (int i = 0; i < m_hOwn->plMain->GetObjectsCount(); i++)
                                if (!strcmp(m_hOwn->plMain->GetObjectByIterator(i)->GetLogic(), "CustomLogic") &&
                                    !strcmp(m_hOwn->plMain->GetObjectByIterator(i)->GetName(), strOldName.c_str())) {
                                    m_hOwn->plMain->GetObjectByIterator(i)->SetName(GV->szLastInputDialogText.c_str());
                                }
                            m_hOwn->MarkUnsaved();
                            // the file of the logic has its new name already, so there is no way back to the old one
                            m_hOwn->ClearUndoHistory();
                        }
                    } else {
                        State::MessageBox(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "DialogInputNameErrorExists"), ST_DIALOG_ICON_ERROR);
                    }
                }
            }
        } else if (actionEvent.getSource() == m_hOwn->butbrlBrowseDir) {
            cCustomLogic *logic = m_hOwn->hCustomLogics->GetAssetByIterator(m_hOwn->lbbrlLogicList->getSelected());
            std::filesystem::path path = logic->GetPath();
            path.remove_filename();
            Platform::OpenPath(path);
        } else if (actionEvent.getSource() == m_hOwn->butbrlNew) {
            if (strlen(GV->editState->hParser->GetFilePath()) == 0) {
                State::MessageBox(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "NewLogicDocumentSave"),
                                  ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_OK);
            } else {
                int ret = State::InputDialog(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "DialogInputName"), ST_DIALOG_BUT_OKCANCEL);
                if (ret == RETURN_OK) {
                    if (GV->szLastInputDialogText.empty()) {
                        State::MessageBox(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "DialogInputNameErrorEmpty"), ST_DIALOG_ICON_ERROR);
                    } else {
                        if (GV->szLastInputDialogText == "main" || m_hOwn->hCustomLogics->GetLogicByName(GV->szLastInputDialogText.c_str())) {
                            State::MessageBox(PRODUCT_NAME, GETL2S("Win_LogicBrowser", "DialogInputNameErrorExists"), ST_DIALOG_ICON_ERROR);
                        } else {
                            GV->editState->hCustomLogics->SelectWhenAddingNextLogic();
                            GV->editState->hDataCtrl->OpenCodeEditor(GV->szLastInputDialogText, true);
                        }
                    }
                }
            }
        } else if (actionEvent.getSource() == m_hOwn->butbrlEdit) {
            cCustomLogic *logic = m_hOwn->hCustomLogics->GetAssetByIterator(m_hOwn->lbbrlLogicList->getSelected());
            m_hOwn->hDataCtrl->OpenCodeEditor(logic);
        } else if (actionEvent.getSource() == m_hOwn->butbrlDelete) {
            cCustomLogic *logic = m_hOwn->hCustomLogics->GetAssetByIterator(m_hOwn->lbbrlLogicList->getSelected());
            std::string path = logic->GetPath();
            if (GV->fntMyriad16->GetStringWidth(path.c_str()) > 345) {
                do {
                    path.erase(0, 4);
                } while (GV->fntMyriad16->GetStringWidth(path.c_str()) > 340);
                path.insert(0, "(...)");
            }
            char tmp[512];
            snprintf(tmp, sizeof(tmp), GETL2S("Win_LogicBrowser", "DeleteWarning"), path.c_str());
            if (State::MessageBox(PRODUCT_NAME, tmp, ST_DIALOG_ICON_WARNING, ST_DIALOG_BUT_YESNO) == RETURN_YES) {
                logic->DeleteFile();
            }
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->butIconSelect) {
            m_hOwn->SetTool(EWW_TOOL_NONE);
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->butIconWriteID) {
            m_hOwn->SetTool(EWW_TOOL_WRITEID);
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->butZoom) {
            m_hOwn->SetTool(EWW_TOOL_ZOOM);
        } else if (actionEvent.getSource() == m_hOwn->tfWriteID) {
            if (m_hOwn->tfWriteID->getActionEventId() == "ENTER") {
                m_hOwn->TextEditMoveToNextTile(true);
            }
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->butIconPencil) {
            m_hOwn->SetTool(EWW_TOOL_PENCIL);
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->butIconBrush) {
            m_hOwn->SetTool(EWW_TOOL_BRUSH);
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->butIconFill) {
            m_hOwn->SetTool(EWW_TOOL_FILL);
        
        } else if (actionEvent.getSource() == m_hOwn->sliZoom) {
            const float sliz = ChromeGeometry::Zoom(static_cast<float>(m_hOwn->sliZoom->getValue()));
            if (GV->bSmoothZoom) {
                m_hOwn->fDestZoom = sliz;
            } else {
                m_hOwn->fZoom = sliz;
            }
        } else if (actionEvent.getSource() == m_hOwn->cbutActiveMode) {
            if (m_hOwn->cbutActiveMode->getSelectedEntryID() == 1) {
                if (!(m_hOwn->GetActivePlane()->GetFlags() & WWD::Flag_p_MainPlane)) {
                    int pid = -1;
                    for (int i = 0; i < m_hOwn->hParser->GetPlanesCount(); i++)
                        if (m_hOwn->hParser->GetPlane(i) == m_hOwn->plMain) {
                            pid = i;
                            break;
                        }
                    if (pid == -1) return;
                    m_hOwn->hmbTile->ddActivePlane->setSelected(pid);
                }
                m_hOwn->SetTool(EWW_TOOL_NONE);
                m_hOwn->SetMode(EWW_MODE_OBJECT);
            } else {
                m_hOwn->SetTool(EWW_TOOL_NONE);
                m_hOwn->SetMode(EWW_MODE_TILE);
            }
        } else if (actionEvent.getSource() == m_hOwn->winMeasureOpt) {
            m_hOwn->SetTool(EWW_TOOL_NONE);
        } else if (actionEvent.getSource() == m_hOwn->winObjectBrush) {
            m_hOwn->iActiveTool = EWW_TOOL_NONE;
        } else if (actionEvent.getSource() == m_hOwn->welcomeScreenOptions[NewDocument]) {
            GV->editState->hwinNewMap->Open();
        } else if (actionEvent.getSource() == m_hOwn->welcomeScreenOptions[OpenExisting]) {
            GV->editState->OpenDocuments();
        } else if (actionEvent.getSource() == m_hOwn->welcomeScreenOptions[WhatsNew]) {
            Platform::OpenPath("Changelog.html");
        } else if (actionEvent.getSource() == m_hOwn->lbpmPlanes) {
            m_hOwn->SyncPlaneProperties();
        } else if (m_hOwn->FirstRun_data && actionEvent.getSource() == m_hOwn->FirstRun_data->win) {
            m_hOwn->FirstRun_data->bKill = true;
        } else if (m_hOwn->FirstRun_data && actionEvent.getSource() == m_hOwn->FirstRun_data->setClawDir) {
            m_hOwn->FirstRun_Action(false);
        } else if (m_hOwn->FirstRun_data && actionEvent.getSource() == m_hOwn->FirstRun_data->website) {
            m_hOwn->FirstRun_Action(true);
        } else if (actionEvent.getSource() == m_hOwn->butpmSave) {
            m_hOwn->SavePlaneProperties();
        } else if (actionEvent.getSource() == m_hOwn->butpmDelete) {
            m_hOwn->DeletePlaneProperties();
        } else if (actionEvent.getSource() == m_hOwn->butpmResUL) {
            m_hOwn->SetAnchorPlaneProperties(1);
        } else if (actionEvent.getSource() == m_hOwn->butpmResU) {
            m_hOwn->SetAnchorPlaneProperties(2);
        } else if (actionEvent.getSource() == m_hOwn->butpmResUR) {
            m_hOwn->SetAnchorPlaneProperties(3);
        } else if (actionEvent.getSource() == m_hOwn->butpmResL) {
            m_hOwn->SetAnchorPlaneProperties(4);
        } else if (actionEvent.getSource() == m_hOwn->butpmResC) {
            m_hOwn->SetAnchorPlaneProperties(5);
        } else if (actionEvent.getSource() == m_hOwn->butpmResR) {
            m_hOwn->SetAnchorPlaneProperties(6);
        } else if (actionEvent.getSource() == m_hOwn->butpmResDL) {
            m_hOwn->SetAnchorPlaneProperties(7);
        } else if (actionEvent.getSource() == m_hOwn->butpmResD) {
            m_hOwn->SetAnchorPlaneProperties(8);
        } else if (actionEvent.getSource() == m_hOwn->butpmResDR) {
            m_hOwn->SetAnchorPlaneProperties(9);
        } else if (actionEvent.getSource() == m_hOwn->tfpmPlaneSizeX ||
                   actionEvent.getSource() == m_hOwn->tfpmPlaneSizeY) {
            m_hOwn->SetAnchorPlaneProperties(m_hOwn->ipmAnchor);
        } else if (m_hOwn->butCrashRetrieve != NULL && actionEvent.getSource() == m_hOwn->butCrashRetrieve) {
            m_hOwn->winWelcome->remove(m_hOwn->conCrashRetrieve);
            delete m_hOwn->conCrashRetrieve;
            m_hOwn->conCrashRetrieve = NULL;
            m_hOwn->winWelcome->add(m_hOwn->conRecentFiles, 0, m_hOwn->winWelcome->getHeight() + 50);
            m_hOwn->winWelcome->setY(
                    m_hOwn->vPort->GetY() + m_hOwn->vPort->GetHeight() / 2 - m_hOwn->winWelcome->getHeight() / 2);
            std::ifstream ifs("runtime.tmp");
            std::string temp;
            while (getline(ifs, temp))
                if (temp.length() > 0)
                    m_hOwn->vstrMapsToLoad.push_back(temp);
            remove("runtime.tmp");
        } else if (actionEvent.getSource() == m_hOwn->butmsSaveAs) {
            const char *mapPath = m_hOwn->hParser->GetFilePath();
            const std::filesystem::path directory = strlen(mapPath) > 0
                                                    ? std::filesystem::path(mapPath).parent_path()
                                                    : Platform::ApplicationDirectory();
            const auto name = std::filesystem::path(m_hOwn->tfmsSaveAs->getText()).stem();
            const auto file = Platform::SaveFile({{"PNG (*.png)", "png"}, {"JPEG (*.jpg)", "jpg"},
                                                  {"GIF (*.gif)", "gif"}, {GETL2S("FileDialogs", "AllFiles"), "*"}},
                                                 directory / name);
            if (file)
                m_hOwn->tfmsSaveAs->setText(Platform::NarrowPath(*file), 1);
        } else if (actionEvent.getSource() == m_hOwn->hmbTile->ddActivePlane && m_hOwn->hParser != NULL) {
            auto *list = m_hOwn->hmbTile->ddActivePlane;
            if (const int chosen = list->getSelected(); chosen >= m_hOwn->hParser->GetPlanesCount()) {
                const auto choices = m_hOwn->GetLayerChoices();
                list->setSelected(m_hOwn->MDI->GetActiveDoc()->iSelectedPlane, false);
                if (chosen < static_cast<int>(choices.size())) m_hOwn->OpenRoomLayer(choices[chosen].room);
            } else m_hOwn->SwitchPlane();
        } else if (actionEvent.getSource() == m_hOwn->buttpfcShow) {
            if (m_hOwn->wintpFillColor->getHeight() == 61) {
                m_hOwn->wintpFillColor->setWidth(202);
                m_hOwn->wintpFillColor->setHeight(291);
                m_hOwn->buttpfcShow->setPosition(10, 239);
                m_hOwn->wintpFillColor->setY(m_hOwn->wintpFillColor->getY() - 230);
                m_hOwn->vptpfcPalette->setVisible(1);
                m_hOwn->buttpfcShow->setCaption(GETL(Lang_HideFill));
            } else {
                m_hOwn->wintpFillColor->setWidth(194);
                m_hOwn->wintpFillColor->setHeight(61);
                m_hOwn->wintpFillColor->setY(m_hOwn->wintpFillColor->getY() + 230);
                m_hOwn->buttpfcShow->setPosition(5, 9);
                m_hOwn->vptpfcPalette->setVisible(0);
                m_hOwn->buttpfcShow->setCaption(GETL(Lang_SelectFill));
            }
        } else if (actionEvent.getSource() == m_hOwn->winDuplicate) {
            m_hOwn->iActiveTool = EWW_TOOL_NONE;
        } else if (actionEvent.getSource() == m_hOwn->winSpacing) {
            m_hOwn->iActiveTool = EWW_TOOL_NONE;
        }

        for (int i = 0; i < 10; i++)
            if (actionEvent.getSource() == m_hOwn->lnkLastOpened[i]) {
                m_hOwn->vstrMapsToLoad.push_back(m_hOwn->hMruList->GetRecentlyUsedFile(i));
            }

        if (m_hOwn->hParser != NULL) {
            /*for(int i=0;i<m_hOwn->vObjectWins.size();i++){
             if( actionEvent.getSource() == m_hOwn->vObjectWins[i]->GetWindow() ){
              delete m_hOwn->vObjectWins[i];
              m_hOwn->vObjectWins.erase(m_hOwn->vObjectWins.begin()+i);
              i--;
             }
            }*/
            if (actionEvent.getSource() == m_hOwn->dbAssetsImg || actionEvent.getSource() == m_hOwn->dbFramesImg) {
                m_hOwn->SyncDB_ImageSets();
            } else if (actionEvent.getSource() == m_hOwn->dbAssetsSnd) {
                if (m_hOwn->dbAssetsSnd->getSelected() == -1) {
                    m_hOwn->spdbSounds->SetAsset(NULL);
                    return;
                }
                m_hOwn->spdbSounds->SetAsset(m_hOwn->hSndBank->GetAssetByIterator(m_hOwn->dbAssetsSnd->getSelected()));
                m_hOwn->spdbSounds->Play();
            } else if (actionEvent.getSource() == m_hOwn->dbAssetsAni) {
                if (m_hOwn->dbAssetsAni->getSelected() != -1) {
                    m_hOwn->sadbFramesAni->setVisible(1);
                    ANI::Animation *ani = m_hOwn->hAniBank->GetAssetByIterator(
                            m_hOwn->dbAssetsAni->getSelected())->GetAni();
                    const auto &info = Games::GetInfo(m_hOwn->hParser->GetGame());
                    const std::string folder = info.folders.images + "_";
                    char imgset[256];
                    memset(&imgset, 0, 256);
                    if (ani->GetImageset() != NULL)
                        strcpy(imgset, ani->GetImageset());
                    if (strlen(imgset) == 0) {
                        const char *id = m_hOwn->hAniBank->GetAssetByIterator(
                                m_hOwn->dbAssetsAni->getSelected())->GetName().c_str();
                        char *idreplace = SHR::Replace(id, folder.c_str(), "");
                        strcpy(imgset, idreplace);
                    } else {
                        char *idreplace = SHR::Replace(imgset, folder.c_str(), "");
                        if (!strncmp(idreplace, "LEVEL", 5)) {
                            int levelid = 0;
                            sscanf(idreplace, "LEVEL%d%*s", &levelid);
                            char what[25];
                            sprintf(what, "LEVEL%d", levelid);
                            char *replace2 = SHR::Replace(idreplace, what, "LEVEL");
                            strcpy(imgset, replace2);
                            delete[] replace2;
                        } else
                            strcpy(imgset, idreplace);
                        delete[] idreplace;
                    }
                    // try without the last part, then (in some games) with a direction before it
                    auto imageSetExists = [&](const std::string &name) {
                        return m_hOwn->SprBank->GetAssetByID(name.c_str()) != NULL;
                    };
                    std::string found = imgset;
                    const size_t lastPart = found.rfind('_');
                    if (!imageSetExists(found) && lastPart != std::string::npos) {
                        const std::string prefix = found.substr(0, lastPart);
                        if (imageSetExists(prefix)) {
                            found = prefix;
                        } else if (!info.defaultDirection.empty()) {
                            std::string directional = prefix + "_" + info.defaultDirection + found.substr(lastPart);
                            if (!imageSetExists(directional))
                                directional.pop_back();
                            if (imageSetExists(directional))
                                found = directional;
                        }
                    }
                    m_hOwn->tfdbAniImageSet->setText(found);
                }
            } else if (actionEvent.getSource() == m_hOwn->slimsScale) {
                char text[128];
                sprintf(text, "%s: %.1f%%", GETL(Lang_Scale), m_hOwn->slimsScale->getValue());
                m_hOwn->labmsScale->setCaption(text);
                m_hOwn->labmsScale->adjustSize();

                sprintf(text, GETL(Lang_MapShotDimensions),
                        int(m_hOwn->hParser->GetPlane(m_hOwn->ddmsPlane->getSelected())->GetPlaneWidthPx() *
                            (m_hOwn->slimsScale->getValue() / 100)),
                        int(m_hOwn->hParser->GetPlane(m_hOwn->ddmsPlane->getSelected())->GetPlaneHeightPx() *
                            (m_hOwn->slimsScale->getValue() / 100)));
                m_hOwn->labmsDimensions->setCaption(text);
                m_hOwn->labmsDimensions->adjustSize();
            } else if (actionEvent.getSource() == m_hOwn->ddmsPlane) {
                m_hOwn->cbmsDrawObjects->setVisible(
                        m_hOwn->hParser->GetPlane(m_hOwn->ddmsPlane->getSelected())->GetObjectsCount() > 0);

                char text[128];
                sprintf(text, GETL(Lang_MapShotDimensions),
                        int(m_hOwn->hParser->GetPlane(m_hOwn->ddmsPlane->getSelected())->GetPlaneWidthPx() *
                            (m_hOwn->slimsScale->getValue() / 100)),
                        int(m_hOwn->hParser->GetPlane(m_hOwn->ddmsPlane->getSelected())->GetPlaneHeightPx() *
                            (m_hOwn->slimsScale->getValue() / 100)));
                m_hOwn->labmsDimensions->setCaption(text);
                m_hOwn->labmsDimensions->adjustSize();
#ifdef WITH_MAPSHOT
            } else if (actionEvent.getSource() == m_hOwn->butmsSave) {
                int complevel;
                if (m_hOwn->slimsCompression->getScaleEnd() == 9) {
                    complevel = m_hOwn->slimsCompression->getValue();
                } else {
                    complevel = MapShotImageWriter::JpegQuality(static_cast<int>(m_hOwn->slimsCompression->getValue()));
                }
                bool dobjects = (m_hOwn->cbmsDrawObjects->isSelected() &&
                                 m_hOwn->hParser->GetPlane(m_hOwn->ddmsPlane->getSelected())->GetObjectsCount() != 0);
                GV->StateMgr->Push(new State::MapShot(m_hOwn, m_hOwn->ddmsPlane->getSelected(),
                                                      m_hOwn->slimsScale->getValue(),
                                                      m_hOwn->tfmsSaveAs->getText().c_str(),
                                                      complevel, m_hOwn->cpmsPicker->GetColor(),
                                                      dobjects));
#endif
            } else if (actionEvent.getSource() == m_hOwn->slimsCompression) {
                if (m_hOwn->slimsCompression->getScaleEnd() == 9) { //png
                    int val = m_hOwn->slimsCompression->getValue();
                    char tmp[128];
                    if (val == -1)
                        sprintf(tmp, "%s: %s", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionDefault));
                    else if (val == 0)
                        sprintf(tmp, "%s: %s", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_NoCompression));
                    else if (val > 0 && val <= 3)
                        sprintf(tmp, "%s: %s (%d)", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionLow), val);
                    else if (val > 3 && val <= 6)
                        sprintf(tmp, "%s: %s (%d)", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionMedium), val);
                    else if (val > 6 && val <= 9)
                        sprintf(tmp, "%s: %s (%d)", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionHigh), val);
                    m_hOwn->labmsCompression->setCaption(tmp);
                    m_hOwn->labmsCompression->adjustSize();
                } else if (m_hOwn->slimsCompression->getScaleEnd() == 100) { //jpg
                    int val = m_hOwn->slimsCompression->getValue();
                    char tmp[128];
                    if (val == 0)
                        sprintf(tmp, "%s: %s", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionDefault));
                    else if (val <= 7)
                        sprintf(tmp, "%s: %s", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_NoCompression));
                    else if (val > 7 && val <= 38)
                        sprintf(tmp, "%s: %s (%d%%)", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionLow), val);
                    else if (val > 38 && val <= 69)
                        sprintf(tmp, "%s: %s (%d%%)", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionMedium), val);
                    else if (val > 69 && val <= 100)
                        sprintf(tmp, "%s: %s (%d%%)", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                                GETL2("Mapshot", Lang_Ms_CompressionHigh), val);
                    m_hOwn->labmsCompression->setCaption(tmp);
                    m_hOwn->labmsCompression->adjustSize();
                } //else wtf
            } else if (actionEvent.getSource() == m_hOwn->tfmsSaveAs) {
                m_hOwn->butmsSave->setEnabled(false);
                char *ext = SHR::GetExtension(m_hOwn->tfmsSaveAs->getText().c_str());
                if (ext == NULL) {
                    m_hOwn->labmsCompDisc->setVisible(0);
                    m_hOwn->labmsCompression->setVisible(0);
                    m_hOwn->slimsCompression->setVisible(0);
                    m_hOwn->butmsSave->setEnabled(0);
                    return;
                }
                char *extl = SHR::ToLower(ext);

                if (!strcmp(extl, "gif")) {
                    m_hOwn->labmsCompDisc->setVisible(0);
                    m_hOwn->labmsCompression->setVisible(0);
                    m_hOwn->slimsCompression->setVisible(0);
                    m_hOwn->butmsSave->setEnabled(0);
                    delete[] ext;
                    delete[] extl;
                    return;
                } else if (!strcmp(extl, "jpg") || !strcmp(extl, "jpeg")) {
                    m_hOwn->labmsCompDisc->setCaption(GETL2("Mapshot", Lang_Ms_DisclaimerJPG));
                    m_hOwn->slimsCompression->setScale(0, 100);
                    m_hOwn->slimsCompression->clearKeyValues();
                    m_hOwn->slimsCompression->addKeyValue(0);
                    m_hOwn->slimsCompression->addKeyValue(7);
                    m_hOwn->slimsCompression->addKeyValue(38);
                    m_hOwn->slimsCompression->addKeyValue(69);
                    m_hOwn->slimsCompression->addKeyValue(100);
                    m_hOwn->slimsCompression->setForceKeyValue(0);
                } else if (!strcmp(extl, "png")) {
                    m_hOwn->labmsCompDisc->setCaption(GETL2("Mapshot", Lang_Ms_DisclaimerPNG));
                    m_hOwn->slimsCompression->setScale(-1, 9);
                    m_hOwn->slimsCompression->clearKeyValues();
                    m_hOwn->slimsCompression->addKeyValue(-1);
                    for (int i = 1; i < 10; i++)
                        m_hOwn->slimsCompression->addKeyValue(i);
                    m_hOwn->slimsCompression->setForceKeyValue(1);
                } else
                    return;

                if (strcmp(extl, "gif") != 0) {
                    m_hOwn->labmsCompDisc->setVisible(1);
                    m_hOwn->labmsCompression->setVisible(1);
                    m_hOwn->slimsCompression->setVisible(1);
                    m_hOwn->slimsCompression->setValue(-1);
                    char tmp[128];
                    sprintf(tmp, "%s: %s", GETL2("Mapshot", Lang_Ms_CompressionLevel),
                            GETL2("Mapshot", Lang_Ms_CompressionDefault));
                    m_hOwn->labmsCompression->setCaption(tmp);
                    m_hOwn->labmsCompression->adjustSize();
                }

                delete[] ext;
                delete[] extl;

                // Validate without touching the destination: the old fopen +
                // unlink probe could delete an existing image on path edits.
                m_hOwn->butmsSave->setEnabled(MapShotValidation::CanSave(m_hOwn->tfmsSaveAs->getText()));
            } else if (actionEvent.getSource() == m_hOwn->butwpSave) {
                m_hOwn->SaveWorldOptions();
            } else if (actionEvent.getSource() == m_hOwn->butwpCancel) {
                m_hOwn->winWorld->setVisible(false);
                m_hOwn->SyncWorldOptionsWithParser();
            } else if (actionEvent.getSource() == m_hOwn->butdOK
                       || (actionEvent.getSource()->getActionEventId() == "ENTER"
                           && (actionEvent.getSource() == m_hOwn->tfdTimes
                               || actionEvent.getSource() == m_hOwn->tfdOffsetX
                               || actionEvent.getSource() == m_hOwn->tfdOffsetY))) {
                std::vector<WWD::Object *> duplicates;

                int count = atoi(m_hOwn->tfdTimes->getText().c_str());
                int offX = atoi(m_hOwn->tfdOffsetX->getText().c_str());
                int offY = atoi(m_hOwn->tfdOffsetY->getText().c_str());
                int offZ = atoi(m_hOwn->tfdChangeZ->getText().c_str());
                if (count < 0) count = 0;
                m_hOwn->UndoBegin("DuplicateObjects");
                m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                for (int i = 0; i < count; i++) {
                    std::vector<std::pair<int, WWD::Object *>> copies;
                    for (auto &picked : m_hOwn->vObjectsPicked) {
                        auto *obj = new WWD::Object(picked);
                        obj->SetUserData(new cObjUserData(obj));
                        GetUserDataFromObj(obj)->SetPos(obj->GetParam(WWD::Param_LocationX) + offX * (i + 1),
                                                        obj->GetParam(WWD::Param_LocationY) + offY * (i + 1));
                        obj->SetParam(WWD::Param_LocationZ, obj->GetParam(WWD::Param_LocationZ) + offZ * (i + 1));
                        m_hOwn->GetActivePlane()->AddObjectAndCalcID(obj);
                        duplicates.push_back(obj);
                        copies.emplace_back(picked->GetParam(WWD::Param_ID), obj);
                        //m_hOwn->hPlaneData[m_hOwn->GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(obj);
                    }
                    m_hOwn->RelinkCopies(copies);
                }
                if (count != 0) {
                    if (m_hOwn->UpdateMovedObjectWithRects(duplicates)) {
                        m_hOwn->vPort->MarkToRedraw();
                        m_hOwn->MarkUnsaved();
                    } else {
                        for (auto obj : duplicates) {
                            m_hOwn->GetActivePlane()->DeleteObject(obj);
                        }
                    }
                }
                m_hOwn->UndoEnd();

                m_hOwn->SetTool(EWW_TOOL_NONE);
            } else if (actionEvent.getSource() == m_hOwn->butcamSetToSpawn) {
                m_hOwn->NavigateToStartLocation();
            } else if (actionEvent.getSource() == m_hOwn->butcamSetTo) {
                m_hOwn->NavigateToPoint(atoi(m_hOwn->tfcamSetToX->getText().c_str()), atoi(m_hOwn->tfcamSetToY->getText().c_str()));
            } else if (actionEvent.getSource() == m_hOwn->tilContext) {
                if (m_hOwn->GoToRoomFromContext(m_hOwn->tilContext->GetSelectedID())) {
                } else if (m_hOwn->tilContext->GetSelectedID() == TILMENU_COPY) {
                    m_hOwn->CopyTiles();
                } else if (m_hOwn->tilContext->GetSelectedID() == TILMENU_CUT) {
                    m_hOwn->CutTiles();
                } else if (m_hOwn->tilContext->GetSelectedID() == TILMENU_PASTE) {
                    m_hOwn->PasteTiles();
                } else if (m_hOwn->tilContext->GetSelectedID() == TILMENU_DELETE) {
                    bool bChanges = false;
                    m_hOwn->UndoBegin("DeleteTiles");
                    m_hOwn->UndoSnapshotTiles(m_hOwn->GetActivePlane());
                    for (int x = m_hOwn->iTileSelectX1; x <= m_hOwn->iTileSelectX2; x++)
                        for (int y = m_hOwn->iTileSelectY1; y <= m_hOwn->iTileSelectY2; y++) {
                            WWD::Tile *tile = m_hOwn->GetActivePlane()->GetTile(x, y);
                            if (tile && !tile->IsInvisible()) {
                                bChanges = 1;
                                tile->SetInvisible();
                            }
                        }
                    if (bChanges) {
                        m_hOwn->hPlaneData[m_hOwn->GetActivePlaneID()]->bUpdateBuffer = true;
                        m_hOwn->vPort->MarkToRedraw();
                        m_hOwn->MarkUnsaved();
                    }
                    m_hOwn->UndoEnd();
                }
                m_hOwn->tilContext->setVisible(false);
            } else if (actionEvent.getSource() == m_hOwn->objContext) {
                if (m_hOwn->objContext->GetSelectedID() == static_cast<int>(OBJMENU::PASSAGE_GOTO)) {
                    if (const auto passage = std::exchange(m_hOwn->passagePicked, {})) m_hOwn->NavigateTo(passage->destination);
                    m_hOwn->objContext->setVisible(false);
                } else if (m_hOwn->GoToRoomFromContext(m_hOwn->objContext->GetSelectedID())) {
                    m_hOwn->objContext->setVisible(false);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_PROPERTIES) {
                    m_hOwn->OpenObjectWindow(m_hOwn->vObjectsPicked[0]);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_EDITLOGIC) {
                    GV->editState->hDataCtrl->OpenCodeEditor(m_hOwn->vObjectsPicked[0]->GetName());
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_SETSPAWNP) {
                    int orix, oriy;
                    m_hOwn->objContext->getAbsolutePosition(orix, oriy);
                    int x = m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), orix),
                            y = m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), oriy);
                    if (x != m_hOwn->hParser->GetStartX() || y != m_hOwn->hParser->GetStartY()) {
                        m_hOwn->UndoBegin("MoveStartPosition");
                        m_hOwn->UndoSnapshotObjects(m_hOwn->hParser->GetMainPlane());
                        m_hOwn->hStartingPosObj->SetParam(WWD::Param_LocationX, x);
                        m_hOwn->hStartingPosObj->SetParam(WWD::Param_LocationY, y);
                        GetUserDataFromObj(m_hOwn->hStartingPosObj)->SyncToObj();
                        m_hOwn->hParser->SetStartX(x);
                        m_hOwn->hParser->SetStartY(y);
                        m_hOwn->UndoEnd();
                        m_hOwn->vPort->MarkToRedraw();
                        m_hOwn->MarkUnsaved();
                    }
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_ADDFAVLOC) {
                    int orix, oriy;
                    m_hOwn->objContext->getAbsolutePosition(orix, oriy);
                    int x = m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), orix);
                    int y = m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), oriy);
                    m_hOwn->hwinLocationsBrowser->AddFavLocation(x, y);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_TESTFROMHERE) {
                    if (strlen(m_hOwn->MDI->GetActiveDoc()->hParser->GetFilePath()) > 0) {
                        int worldX = m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), m_hOwn->contextX),
                            worldY = m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), m_hOwn->contextY);
                        m_hOwn->hNativeController->RunGame(m_hOwn->MDI->GetActiveDoc()->hParser->GetFilePath(), worldX,
                                                           worldY);
                    }
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_DUPLICATE) {
                    for (int i = 0; i < m_hOwn->vObjectsPicked.size(); i++)
                        if (m_hOwn->vObjectsPicked[i] == m_hOwn->hStartingPosObj)
                            m_hOwn->vObjectsPicked.erase(m_hOwn->vObjectsPicked.begin() + i);
                    m_hOwn->SetTool(EWW_TOOL_DUPLICATE);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_MOVE) {
                    m_hOwn->UndoBegin("MoveObjects");
                    m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                    m_hOwn->SetTool(EWW_TOOL_MOVEOBJECT);
                    float mx, my;
                    hge->Input_GetMousePos(&mx, &my);
                    if (m_hOwn->vObjectsPicked.size() == 1) {
                        m_hOwn->MoveMouseToWorld(m_hOwn->GetActivePlane(),
                                                 m_hOwn->vObjectsPicked[0]->GetParam(WWD::Param_LocationX),
                                                 m_hOwn->vObjectsPicked[0]->GetParam(WWD::Param_LocationY));
                        m_hOwn->iMoveRelX = m_hOwn->vObjectsPicked[0]->GetParam(WWD::Param_LocationX);
                        m_hOwn->iMoveRelY = m_hOwn->vObjectsPicked[0]->GetParam(WWD::Param_LocationY);
                    } else {
                        for (int i = 0; i < m_hOwn->vObjectsPicked.size(); i++) {
                            //if( m_hOwn->vObjectsPicked[i] == m_hOwn->hStartingPosObj )
                            // m_hOwn->vObjectsPicked.erase(m_hOwn->vObjectsPicked.begin()+i);
                            m_hOwn->iMoveRelX = m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), mx);
                            m_hOwn->iMoveRelY = m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), my);
                        }
                    }
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_DELETE) {
                    for (int i = 0; i < m_hOwn->vObjectsPicked.size(); i++)
                        if (m_hOwn->vObjectsPicked[i] == m_hOwn->hStartingPosObj)
                            m_hOwn->vObjectsPicked.erase(m_hOwn->vObjectsPicked.begin() + i);
                    m_hOwn->UndoBegin("DeleteObjects");
                    m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                    std::vector<WWD::Object *> tmp = m_hOwn->vObjectsPicked;
                    std::vector<int> deleted;
                    for (auto &i : tmp) {
                        deleted.push_back(i->GetParam(WWD::Param_ID));
                        m_hOwn->GetActivePlane()->DeleteObject(i);
                    }
                    m_hOwn->UnlinkDeletedObjects(deleted);
                    m_hOwn->vPort->MarkToRedraw();
                    m_hOwn->MarkUnsaved();
                    m_hOwn->UndoEnd();
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_COPY) {
                    m_hOwn->CopyObjects();
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_CUT) {
                    m_hOwn->CutObjects();
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_PASTE) {
                    m_hOwn->PasteObjects();
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_USEASBRUSH) {
                    for (int i = 0; i < m_hOwn->vObjectsPicked.size(); i++)
                        if (m_hOwn->vObjectsPicked[i] == m_hOwn->hStartingPosObj)
                            m_hOwn->vObjectsPicked.erase(m_hOwn->vObjectsPicked.begin() + i);
                    m_hOwn->vObjectsBrushCB = m_hOwn->vObjectsPicked;
                    m_hOwn->SetTool(EWW_TOOL_BRUSHOBJECT);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_ADDTOTOOLBAR) {
                    m_hOwn->hmbObject->AddOwnObject(m_hOwn->vObjectsPicked[0]);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_NEWOBJ) {
                    if (m_hOwn->objContext->GetElementByID(OBJMENU_NEWOBJ)->GetCascade()) return;
                    m_hOwn->hmbObject->butIconNewObjEmpty->simulatePress();
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_EDIT) {
                    m_hOwn->OpenObjectEdit(m_hOwn->vObjectsPicked[0]);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_LINK) {
                    m_hOwn->SetTool(EWW_TOOL_LINKOBJ);
                } else if (m_hOwn->objContext->GetSelectedID() == OBJMENU_FLAGS ||
                        m_hOwn->objContext->GetSelectedID() == OBJMENU_ALIGN ||
                        m_hOwn->objContext->GetSelectedID() == OBJMENU_SPECIFICPROP ||
                        m_hOwn->objContext->GetSelectedID() == OBJMENU_ZCOORD ||
                        m_hOwn->objContext->GetSelectedID() == OBJMENU_SPACE) {
                    return;
                }
                m_hOwn->objContext->setVisible(false);
            } else if (actionEvent.getSource() == m_hOwn->objFlagDrawContext ||
                       actionEvent.getSource() == m_hOwn->objFlagDynamicContext ||
                       actionEvent.getSource() == m_hOwn->objFlagAddContext) {
                SHR::Context *hCallingContext = (SHR::Context *) actionEvent.getSource();
                int menupos = hCallingContext->GetSelectedID();
                int flagpos = 0;
                bool valuetoset = 1;
                if (hCallingContext->GetElementByID(menupos)->GetIcon(0) == GV->sprIcons16[Icon16_Applied])
                    valuetoset = 0;
                if (hCallingContext == m_hOwn->objFlagDrawContext) {
                    flagpos = menupos - OBJMENU_FLAGS_DRAW - 1;
                } else if (hCallingContext == m_hOwn->objFlagDynamicContext) {
                    flagpos = menupos - OBJMENU_FLAGS_DYNAMIC - 1;
                } /*else if (hCallingContext == m_hOwn->objFlagAddContext) {
					flagpos = menupos - OBJMENU_FLAGS_ADDITIONAL - 1;
				}*/
                int flagbinaryval = pow(2, flagpos);

                m_hOwn->UndoBegin("ChangeFlags");
                m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                for (auto & obj : m_hOwn->vObjectsPicked) {
                    if (obj == m_hOwn->hStartingPosObj)
                        continue;
                    int aqflag = 0;
                    if (hCallingContext == m_hOwn->objFlagDrawContext) {
                        aqflag = int(obj->GetDrawFlags());
                    } else if (hCallingContext == m_hOwn->objFlagDynamicContext) {
                        aqflag = int(obj->GetDynamicFlags());
                    } else if (hCallingContext == m_hOwn->objFlagAddContext) {
                        aqflag = int(obj->GetAddFlags());
                    }
                    if (valuetoset && (aqflag & flagbinaryval) > 0)
                        continue;
                    if (valuetoset)
                        aqflag += flagbinaryval;
                    else
                        aqflag -= flagbinaryval;
                    if (hCallingContext == m_hOwn->objFlagDrawContext) {
                        obj->SetDrawFlags((WWD::OBJ_DRAW_FLAGS) aqflag);
                    } else if (hCallingContext == m_hOwn->objFlagDynamicContext) {
                        obj->SetDynamicFlags((WWD::OBJ_DYNAMIC_FLAGS) aqflag);
                    } else if (hCallingContext == m_hOwn->objFlagAddContext) {
                        obj->SetAddFlags((WWD::OBJ_ADD_FLAGS) aqflag);
                    }
                    if (hCallingContext == m_hOwn->objFlagDrawContext)
                        GetUserDataFromObj(obj)->SyncToObj();
                }

                hCallingContext->GetElementByID(menupos)->SetIcon(valuetoset ? GV->sprIcons16[Icon16_Applied] : 0);
                m_hOwn->MarkUnsaved();
                m_hOwn->UndoEnd();
                if (hCallingContext == m_hOwn->objFlagDrawContext) {
                    m_hOwn->vPort->MarkToRedraw();
                }
            } else if (actionEvent.getSource() == m_hOwn->objmAlignContext) {
                m_hOwn->bObjectAlignAxis = m_hOwn->objmAlignContext->GetSelectedID() == OBJMENU_ALIGN_VERT;
                m_hOwn->SetTool(EWW_TOOL_ALIGNOBJ);
                m_hOwn->objContext->setVisible(false);
            } else if (actionEvent.getSource() == m_hOwn->objmFlipContext) {
                bool axis = m_hOwn->objmFlipContext->GetSelectedID() == OBJMENU_FLIP_X;
                m_hOwn->FlipObjects(m_hOwn->vObjectsPicked, axis, !axis);
                m_hOwn->objContext->setVisible(false);
            } else if (actionEvent.getSource() == m_hOwn->objmSpaceContext) {
                m_hOwn->bObjectAlignAxis = m_hOwn->objmSpaceContext->GetSelectedID() == OBJMENU_SPACE_VERT;
                m_hOwn->SetTool(EWW_TOOL_SPACEOBJ);
                m_hOwn->objContext->setVisible(false);
            } else if (actionEvent.getSource() == m_hOwn->advcon_Warp) {
                if (m_hOwn->advcon_Warp->GetSelectedID() == OBJMENU_ADV_WARP_GOTO) {
                    m_hOwn->NavigateToWarpDestination(m_hOwn->vObjectsPicked[0]);
                    m_hOwn->objContext->setVisible(false);
                }
            } else if (actionEvent.getSource() == m_hOwn->advcon_Container) {
                if (m_hOwn->advcon_Container->GetSelectedID() == OBJMENU_ADV_CONTAINER_RAND) {
                    // The same as opening the object's window, pressing the button and saving.
                    auto *object = m_hOwn->vObjectsPicked[0];
                    auto *game = m_hOwn->GetGameScript();
                    const auto source = Games::ToScript(*object);
                    const auto form = game ? game->OpenEditor(source, m_hOwn->GetScriptContext(source.params[Games::ParamX],
                                                                                               source.params[Games::ParamY])) : nullptr;
                    if (form && form->Set("randomize", {}) && form->Save()) {
                        m_hOwn->UndoBegin("RandomizeContainer");
                        m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                        Games::FromScript(form->GetObject(), *object);
                        m_hOwn->UndoEnd();
                        m_hOwn->MarkUnsaved();
                    }
                    m_hOwn->objContext->setVisible(false);
                    m_hOwn->vPort->MarkToRedraw();
                }
            } else if (actionEvent.getSource() == m_hOwn->objZCoordContext) {
                bool change = false, close = false;
                int selectedId = m_hOwn->objZCoordContext->GetSelectedID();
                m_hOwn->UndoBegin("ChangeZCoord");
                m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                for (auto &pickedObject : m_hOwn->vObjectsPicked) {
                    if (pickedObject == m_hOwn->hStartingPosObj)
                        continue;
                    int z = pickedObject->GetParam(WWD::Param_LocationZ), newZ;
                    if (selectedId == OBJMENU_ZC_INC) newZ = z + 10;
                    else if (selectedId == OBJMENU_ZC_INC2) newZ = z + 100;
                    else if (selectedId == OBJMENU_ZC_INC3) newZ = z + 1000;
                    else if (selectedId == OBJMENU_ZC_DEC) newZ = z - 10;
                    else if (selectedId == OBJMENU_ZC_DEC2) newZ = z - 100;
                    else if (selectedId == OBJMENU_ZC_DEC3) newZ = z - 1000;
                    else if (selectedId == OBJMENU_ZC_BACK) {
                        newZ = 1000;
                        close = true;
                    } else if (selectedId == OBJMENU_ZC_ACTION) {
                        newZ = 4000;
                        close = true;
                    } else if (selectedId == OBJMENU_ZC_FRONT) {
                        newZ = 5000;
                        close = true;
                    }
                    if (newZ != z) change = true;
                    pickedObject->SetParam(WWD::Param_LocationZ, newZ);
                    GetUserDataFromObj(pickedObject)->SetZ(newZ);
                }
                if (change) {
                    m_hOwn->vPort->MarkToRedraw();
                    m_hOwn->MarkUnsaved();
                }
                m_hOwn->UndoEnd();
                if (close)
                    m_hOwn->objContext->setVisible(false);
            } else if (actionEvent.getSource() == m_hOwn->butspacingOK) {
                int diff = atoi(m_hOwn->tfspacingDistance->getText().c_str());
                std::vector<WWD::Object *> objs = m_hOwn->vObjectsPicked;
                if (m_hOwn->bObjectAlignAxis)
                    sort(objs.begin(), objs.end(), State::ObjSortCoordY);
                else
                    sort(objs.begin(), objs.end(), State::ObjSortCoordX);
                m_hOwn->UndoBegin("SpaceObjects");
                m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                bool bchange = 0;
                for (int i = 1; i < objs.size(); i++) {
                    const auto axis = m_hOwn->bObjectAlignAxis ? WWD::Param_LocationY : WWD::Param_LocationX;
                    if (objs[i - 1]->GetParam(axis) + diff != objs[i]->GetParam(axis))
                        bchange = 1;
                    if (m_hOwn->bObjectAlignAxis)
                        objs[i]->SetParam(WWD::Param_LocationY, objs[i - 1]->GetParam(WWD::Param_LocationY) + diff);
                    else objs[i]->SetParam(WWD::Param_LocationX, objs[i - 1]->GetParam(WWD::Param_LocationX) + diff);
                    if (bchange)
                        GetUserDataFromObj(objs[i])->SyncToObj();
                }
                if (bchange) {
                    m_hOwn->vPort->MarkToRedraw();
                    m_hOwn->MarkUnsaved();
                }
                m_hOwn->UndoEnd();
                m_hOwn->SetTool(EWW_TOOL_NONE);
            } else if (actionEvent.getSource() == m_hOwn->winSpacing) {
                m_hOwn->SetTool(EWW_TOOL_NONE);
            } else if (actionEvent.getSource() == m_hOwn->sliHor) {
                m_hOwn->fCamX = m_hOwn->sliHor->getValue();
            } else if (actionEvent.getSource() == m_hOwn->sliVer) {
                m_hOwn->fCamY = m_hOwn->sliVer->getValue();
            } else if (actionEvent.getSource() == m_hOwn->sliobrDistance) {
                char tmp[128];
                sprintf(tmp, "%s: %.0fpx", GETL(Lang_BrushInterval), m_hOwn->sliobrDistance->getValue());
                m_hOwn->labobrDistance->setCaption(tmp);
                m_hOwn->labobrDistance->adjustSize();
            } else if (actionEvent.getSource() == m_hOwn->butmeasClear) {
                m_hOwn->m_vMeasurePoints.clear();
            } else if (actionEvent.getSource() == m_hOwn->tftpTileID) {
                m_hOwn->itpSelectedTile = atoi(m_hOwn->tftpTileID->getText().c_str());
                m_hOwn->SyncAttribMenuWithTile();
            } else if (actionEvent.getSource() == m_hOwn->buttpNext) {
                cTileImageSet *is = m_hOwn->hTileset->GetSet("ACTION");
                if (!is) return;
                int actualiterator = 0;
                for (int i = 0; i < is->GetTilesCount(); i++) {
                    if (is->GetTileByIterator(i)->GetID() == m_hOwn->itpSelectedTile) {
                        actualiterator = i + 1;
                        if (actualiterator >= is->GetTilesCount())
                            actualiterator = 0;
                        break;
                    }
                }
                cTile *tile = is->GetTileByIterator(actualiterator);
                if (!tile) return;
                m_hOwn->itpSelectedTile = tile->GetID();
                char tmp[24];
                sprintf(tmp, "%d", tile->GetID());
                m_hOwn->tftpTileID->setText(tmp);
                m_hOwn->SyncAttribMenuWithTile();
            } else if (actionEvent.getSource() == m_hOwn->buttpPrev) {
                cTileImageSet *is = m_hOwn->hTileset->GetSet("ACTION");
                if (!is) return;
                int actualiterator = 0;
                for (int i = 0; i < is->GetTilesCount(); i++) {
                    if (is->GetTileByIterator(i)->GetID() == m_hOwn->itpSelectedTile) {
                        actualiterator = i - 1;
                        if (actualiterator < 0)
                            actualiterator = is->GetTilesCount() - 1;
                        break;
                    }
                }
                cTile *tile = is->GetTileByIterator(actualiterator);
                if (!tile) return;
                m_hOwn->itpSelectedTile = tile->GetID();
                char tmp[24];
                sprintf(tmp, "%d", tile->GetID());
                m_hOwn->tftpTileID->setText(tmp);
                m_hOwn->SyncAttribMenuWithTile();
            } else if (actionEvent.getSource() == m_hOwn->buttpZoom) {
                m_hOwn->btpZoomTile = !m_hOwn->btpZoomTile;
            } else if (actionEvent.getSource() == m_hOwn->rbtpSingle) {
                int i = 0;
                for (; i < 5; ++i) {
                    if (m_hOwn->rbtpIn[i]->isSelected()) break;
                }
                delete m_hOwn->hTempAttrib;
                m_hOwn->hTempAttrib = new WWD::SingleTileAttrib(
                        atoi(m_hOwn->tftpW->getText().c_str()),
                        atoi(m_hOwn->tftpH->getText().c_str()),
                        (WWD::TILE_ATTRIB)i);
                m_hOwn->tftpX1->setVisible(0);
                m_hOwn->tftpY1->setVisible(0);
                m_hOwn->tftpX2->setVisible(0);
                m_hOwn->tftpY2->setVisible(0);
                for (int i = 0; i < 5; i++)
                    m_hOwn->rbtpOut[i]->setVisible(0);
                m_hOwn->winTileProp->setHeight(260);
            } else if (actionEvent.getSource() == m_hOwn->rbtpDouble) {
                int i = 0;
                for (; i < 5; ++i) {
                    if (m_hOwn->rbtpIn[i]->isSelected()) break;
                }
                delete m_hOwn->hTempAttrib;
                int w = atoi(m_hOwn->tftpW->getText().c_str()),
                    h = atoi(m_hOwn->tftpH->getText().c_str());
                m_hOwn->hTempAttrib = new WWD::DoubleTileAttrib(w, h, (WWD::TILE_ATTRIB)i,
                        WWD::Attrib_Clear, WWD::Rect(0, 0, w - 1, h - 1));
                m_hOwn->tftpX1->setVisible(true);
                m_hOwn->tftpX1->setText("0");
                m_hOwn->tftpY1->setVisible(true);
                m_hOwn->tftpY1->setText("0");
                m_hOwn->tftpX2->setVisible(true);
                m_hOwn->tftpX2->setText(std::to_string(w - 1));
                m_hOwn->tftpY2->setVisible(true);
                m_hOwn->tftpY2->setText(std::to_string(h - 1));
                for (auto & hRadBut : m_hOwn->rbtpOut)
                    hRadBut->setVisible(1);
                m_hOwn->rbtpOut[0]->setSelected(true);
                m_hOwn->winTileProp->setHeight(350);
            } else if (actionEvent.getSource() == m_hOwn->rbtpMask) {
                delete m_hOwn->hTempAttrib;
                m_hOwn->hTempAttrib = new WWD::MaskTileAttrib(
                        atoi(m_hOwn->tftpW->getText().c_str()),
                        atoi(m_hOwn->tftpH->getText().c_str()));
                m_hOwn->tftpX1->setVisible(false);
                m_hOwn->tftpY1->setVisible(false);
                m_hOwn->tftpX2->setVisible(false);
                m_hOwn->tftpY2->setVisible(false);
                for (auto & hRadBut : m_hOwn->rbtpOut)
                    hRadBut->setVisible(0);
                m_hOwn->winTileProp->setHeight(260);
            } else if (actionEvent.getSource() == m_hOwn->buttpApply) {
                if (m_hOwn->itpSelectedTile == -1) return;
                m_hOwn->UndoBegin("TileProperties");
                m_hOwn->UndoSnapshotTileAttributes(m_hOwn->itpSelectedTile);
                m_hOwn->hParser->SetTileAttribs(m_hOwn->itpSelectedTile, m_hOwn->hTempAttrib);
                m_hOwn->UndoEnd();
                if (m_hOwn->bDrawTileProperties) {
                    m_hOwn->vPort->MarkToRedraw();
                }
            } else if (actionEvent.getSource() == m_hOwn->tftpW) {
                m_hOwn->hTempAttrib->setWidth(atoi(m_hOwn->tftpW->getText().c_str()));
            } else if (actionEvent.getSource() == m_hOwn->lbbrlLogicList) {
                m_hOwn->SyncLogicBrowser();
            } else if (actionEvent.getSource() == m_hOwn->tftpH) {
                m_hOwn->hTempAttrib->setHeight(atoi(m_hOwn->tftpH->getText().c_str()));
            } else if (actionEvent.getSource() == m_hOwn->tftpX1 ||
                       actionEvent.getSource() == m_hOwn->tftpY1 ||
                       actionEvent.getSource() == m_hOwn->tftpX2 ||
                       actionEvent.getSource() == m_hOwn->tftpY2) {
                int x1 = atoi(m_hOwn->tftpX1->getText().c_str()),
                    y1 = atoi(m_hOwn->tftpY1->getText().c_str()),
                    x2 = atoi(m_hOwn->tftpX2->getText().c_str()),
                    y2 = atoi(m_hOwn->tftpY2->getText().c_str()),
                    w = atoi(m_hOwn->tftpW->getText().c_str()),
                    h = atoi(m_hOwn->tftpH->getText().c_str());
                if (w <= x1) {
                    x1 = w - 1;
                    m_hOwn->tftpX1->setText(std::to_string(x1));
                }
                if (h <= y1) {
                    y1 = h - 1;
                    m_hOwn->tftpY1->setText(std::to_string(y1));
                }
                if (w <= x2) {
                    x2 = w - 1;
                    m_hOwn->tftpX2->setText(std::to_string(x2));
                }
                if (h <= y2) {
                    y2 = h - 1;
                    m_hOwn->tftpY2->setText(std::to_string(y2));
                }
                ((WWD::DoubleTileAttrib *) m_hOwn->hTempAttrib)->setMask(x1, y1, x2, y2);
    
            } else if (actionEvent.getSource() == m_hOwn->buttpShow) {
                m_hOwn->hAppMenu->GetContext(AppMenu_View)->EmulateClickID(APPMEN_VIEW_TILEPROP);
            } else if (actionEvent.getSource() == m_hOwn->hmbObject->butIconSearchObject) {
#ifdef WAPMAP_ENABLE_IMGUI
                if (m_hOwn->hwinObjectSearch->isOpened()) m_hOwn->hwinObjectSearch->Close();
                else m_hOwn->hwinObjectSearch->Open();
#else
                m_hOwn->winSearchObj->setVisible(!m_hOwn->winSearchObj->isVisible());
#endif
            } else if (actionEvent.getSource() == m_hOwn->hmbObject->butIconNewObjEmpty) {
                WWD::Object *obj = new WWD::Object();
                bool bFromContext = false;
                if (m_hOwn->hmbObject->IsAddingFromMenu()) {
                    obj->SetParam(WWD::Param_LocationX,
                                  m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), m_hOwn->contextX));
                    obj->SetParam(WWD::Param_LocationY,
                                  m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), m_hOwn->contextY));
                    bFromContext = true;
                } else {
                    obj->SetParam(WWD::Param_LocationX, m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(),
                                                                         m_hOwn->vPort->GetX() +
                                                                         m_hOwn->vPort->GetWidth() / 2));
                    obj->SetParam(WWD::Param_LocationY, m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(),
                                                                         m_hOwn->vPort->GetY() +
                                                                         m_hOwn->vPort->GetHeight() / 2));
                }
                m_hOwn->UndoBeginObjectEdit("CreateObject");
                GV->tempObjBeingCreated = obj;
                m_hOwn->GetActivePlane()->AddObjectAndCalcID(obj);
                obj->SetUserData(new cObjUserData(obj));
                m_hOwn->hPlaneData[m_hOwn->GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(obj);
                m_hOwn->OpenObjectWindow(obj, !bFromContext);
                m_hOwn->vObjectsPicked.clear();
                m_hOwn->vObjectsPicked.push_back(obj);
                m_hOwn->bEditObjDelete = 1;
            } else if (const int own = m_hOwn->hmbObject->GetOwnObject(actionEvent.getSource()); own >= 0) {
                m_hOwn->CreateOwnObject(own);
            } else if (std::find(m_hOwn->hmbObject->vButtons.begin(), m_hOwn->hmbObject->vButtons.end(),
                                 actionEvent.getSource()) != m_hOwn->hmbObject->vButtons.end()) {
                m_hOwn->CreateObjectWithEasyEdit(actionEvent.getSource());
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerUp) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(0, -1);
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerDown) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(0, 1);
                m_hOwn->fCamY += m_hOwn->GetActivePlane()->GetTileHeight() / m_hOwn->fZoom;
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerLeft) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(-1, 0);
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerRight) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(1, 0);
                m_hOwn->fCamX += m_hOwn->GetActivePlane()->GetTileWidth() / m_hOwn->fZoom;
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerUL) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(-1, -1);
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerUR) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(1, -1);
                m_hOwn->fCamX += m_hOwn->GetActivePlane()->GetTileWidth() / m_hOwn->fZoom;
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerDL) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(-1, 1);
                m_hOwn->fCamY += m_hOwn->GetActivePlane()->GetTileHeight() / m_hOwn->fZoom;
            } else if (actionEvent.getSource() == m_hOwn->butExtLayerDR) {
                m_hOwn->GetActivePlane()->ResizeAddTiles(1, 1);
                m_hOwn->fCamX += m_hOwn->GetActivePlane()->GetTileWidth() / m_hOwn->fZoom;
                m_hOwn->fCamY += m_hOwn->GetActivePlane()->GetTileHeight() / m_hOwn->fZoom;
            } else if (actionEvent.getSource() == m_hOwn->butMicroTileCB) {
                m_hOwn->bShowObjCb = false;
                m_hOwn->bShowTileCb = !m_hOwn->bShowTileCb;
                m_hOwn->butMicroTileCB->setHighlight(m_hOwn->bShowTileCb);
                m_hOwn->butMicroObjectCB->setHighlight(false);
            } else if (actionEvent.getSource() == m_hOwn->butMicroCBPrev) {
                if (m_hOwn->bShowTileCb && m_hOwn->iCurTileCbE > 0)
                    m_hOwn->iCurTileCbE -= 1;
                else if (m_hOwn->bShowObjCb && m_hOwn->iCurObjCbE > 0)
                    m_hOwn->iCurObjCbE -= 1;
            } else if (actionEvent.getSource() == m_hOwn->butMicroCBNext) {
                if (m_hOwn->bShowTileCb && m_hOwn->iCurTileCbE < m_hOwn->GetTileClipboardSize() - 1)
                    m_hOwn->iCurTileCbE += 1;
                else if (m_hOwn->bShowObjCb && m_hOwn->iCurObjCbE < m_hOwn->GetObjClipboardSize() - 1)
                    m_hOwn->iCurObjCbE += 1;
            } else if (actionEvent.getSource() == m_hOwn->butMicroObjectCB) {
                m_hOwn->bShowTileCb = false;
                m_hOwn->bShowObjCb = !m_hOwn->bShowObjCb;
                m_hOwn->butMicroObjectCB->setHighlight(m_hOwn->bShowObjCb);
                m_hOwn->butMicroTileCB->setHighlight(false);
            } else if (actionEvent.getSource() == m_hOwn->cbObjSearchCaseSensitive) {
                m_hOwn->UpdateSearchResults();
            } else if (actionEvent.getSource() == m_hOwn->ddObjSearchTerm) {
                m_hOwn->UpdateSearchResults();
            } else if (actionEvent.getSource() == m_hOwn->butObjSearchSelectAll) {
                m_hOwn->vObjectsPicked.clear();
                for (int i = 0; i < m_hOwn->vObjSearchResults.size(); i++) {
                    WWD::Object *obj = m_hOwn->GetActivePlane()->GetObjectByObjectID(
                            m_hOwn->vObjSearchResults[i].second);
                    if (obj != NULL)
                        m_hOwn->vObjectsPicked.push_back(obj);
                }
            } else if (actionEvent.getSource() == m_hOwn->buttoolSelAreaAll) {
                m_hOwn->toolsaAction = TOOL_OBJSA_PICKALL;
                m_hOwn->UpdateSelectAreaWindowButtons(m_hOwn->buttoolSelAreaAll);
            } else if (actionEvent.getSource() == m_hOwn->buttoolSelAreaPickMinX) {
                m_hOwn->toolsaAction = TOOL_OBJSA_PICKMINX;
                m_hOwn->UpdateSelectAreaWindowButtons(m_hOwn->buttoolSelAreaPickMinX);
            } else if (actionEvent.getSource() == m_hOwn->buttoolSelAreaPickMinY) {
                m_hOwn->toolsaAction = TOOL_OBJSA_PICKMINY;
                m_hOwn->UpdateSelectAreaWindowButtons(m_hOwn->buttoolSelAreaPickMinY);
            } else if (actionEvent.getSource() == m_hOwn->buttoolSelAreaPickMaxX) {
                m_hOwn->toolsaAction = TOOL_OBJSA_PICKMAXX;
                m_hOwn->UpdateSelectAreaWindowButtons(m_hOwn->buttoolSelAreaPickMaxX);
            } else if (actionEvent.getSource() == m_hOwn->buttoolSelAreaPickMaxY) {
                m_hOwn->toolsaAction = TOOL_OBJSA_PICKMAXY;
                m_hOwn->UpdateSelectAreaWindowButtons(m_hOwn->buttoolSelAreaPickMaxY);
            } else if (actionEvent.getSource() == m_hOwn->buttoolSelAreaOK) {
                int *ret = new int[4];
                ret[0] = m_hOwn->toolsaMinX;
                ret[1] = m_hOwn->toolsaMinY;
                ret[2] = m_hOwn->toolsaMaxX;
                ret[3] = m_hOwn->toolsaMaxY;

                m_hOwn->_flipMe({ ReturnCodeType::ObjPropSelectedValues, reinterpret_cast<std::intptr_t>(ret) });
                m_hOwn->SetTool(EWW_TOOL_NONE);
            } else if (actionEvent.getSource() == m_hOwn->wintoolSelArea) {
                m_hOwn->_flipMe({ ReturnCodeType::ObjPropSelectedValues, 0 });
                m_hOwn->SetTool(EWW_TOOL_NONE);
            }

            for (int i = 0; i < 5; i++) {
                if (actionEvent.getSource() == m_hOwn->rbtpIn[i]) {
                    if (m_hOwn->hTempAttrib) {
                        switch (m_hOwn->hTempAttrib->getType()) {
                            case WWD::AttribType_Single:
                                ((WWD::SingleTileAttrib *) m_hOwn->hTempAttrib)->setAttrib((WWD::TILE_ATTRIB) i);
                                break;
                            case WWD::AttribType_Double:
                                ((WWD::DoubleTileAttrib *) m_hOwn->hTempAttrib)->setInsideAttrib((WWD::TILE_ATTRIB) i);
                                break;
                        }
                    } else {
                        m_hOwn->hTempAttrib = new WWD::SingleTileAttrib(
                            atoi(m_hOwn->tftpW->getText().c_str()),
                            atoi(m_hOwn->tftpH->getText().c_str()),
                            (WWD::TILE_ATTRIB) i
                        );
                    }
                } else if (actionEvent.getSource() == m_hOwn->rbtpOut[i]) {
                    if (m_hOwn->hTempAttrib)
                        ((WWD::DoubleTileAttrib *) m_hOwn->hTempAttrib)->setOutsideAttrib((WWD::TILE_ATTRIB) i);
                    else
                        m_hOwn->hTempAttrib = new WWD::DoubleTileAttrib(
                            atoi(m_hOwn->tftpW->getText().c_str()),
                            atoi(m_hOwn->tftpH->getText().c_str()),
                            WWD::TILE_ATTRIB::Attrib_Clear,
                            (WWD::TILE_ATTRIB) i
                        );
                }
            }
        }
    }

    EditingWWMainListener::EditingWWMainListener(EditingWW *owner) {
        m_hOwn = owner;
        lastPressedWasAlt = false;
        mTitleBarClickPending = false;
        mTitleBarClickTime = {};
    }

    void EditingWWMainListener::focusLost(const FocusEvent& event) {
        if (hge->Input_GetKeyState(HGEK_TAB)) {
            m_hOwn->TextEditMoveToNextTile();
            event.stopEvent();
        } else {
            m_hOwn->conWriteID->setShow(false);
            m_hOwn->iTileWriteIDx = m_hOwn->iTileWriteIDy = -1;
        }
        m_hOwn->vPort->MarkToRedraw();
    }

    void EditingWWMainListener::keyPressed(KeyEvent &keyEvent) {
        lastPressedWasAlt = false;
        if (keyEvent.isConsumed())
            return;

        switch (keyEvent.getKey().getValue()) {
        case Key::ENTER: {
            if (m_hOwn->iActiveTool == EWW_TOOL_OBJSELAREA) {
                if (m_hOwn->toolsaAction == TOOL_OBJSA_NONE) {
                    m_hOwn->buttoolSelAreaOK->simulatePress();
                } else if (m_hOwn->toolsaAction != TOOL_OBJSA_PICKALL) {
                    GV->editState->HandleToolsaClick();
                }
            }
            break;
        }
        case Key::ESCAPE: {
            if (m_hOwn->winWorld->isVisible()) {
                m_hOwn->winWorld->setVisible(false);
            }
            if (m_hOwn->winpmMain->isVisible()) {
                m_hOwn->winpmMain->setVisible(false);
            }
            if (m_hOwn->winTileProp->isVisible()) {
                m_hOwn->winTileProp->setVisible(false);
            }
            if (m_hOwn->winLogicBrowser->isVisible()) {
                m_hOwn->winLogicBrowser->setVisible(false);
            }
            if (m_hOwn->winSearchObj->isVisible()) {
                m_hOwn->winSearchObj->setVisible(false);
            }
            if (m_hOwn->objContext->isVisible()) {
                m_hOwn->objContext->setVisible(false);
            }
            if (m_hOwn->tilContext->isVisible()) {
                m_hOwn->objContext->setVisible(false);
            }

            if (m_hOwn->ReleaseHandle(false)) return;

            switch (m_hOwn->iActiveTool) {
                case EWW_TOOL_DUPLICATE:
                case EWW_TOOL_BRUSHOBJECT:
                case EWW_TOOL_ALIGNOBJ:
                case EWW_TOOL_LINKOBJ:
                case EWW_TOOL_SPACEOBJ:
                case EWW_TOOL_ZOOM:
                    m_hOwn->SetTool(EWW_TOOL_NONE);
                    break;
                case EWW_TOOL_EDITOBJ:
                    m_hOwn->hEditObj->HandleEscape();
                    break;
                case EWW_TOOL_MOVEOBJECT:
                    if (m_hOwn->bEditObjDelete) {
                        std::vector<WWD::Object *> tmp = m_hOwn->vObjectsPicked;
                        for (auto &object : tmp) {
                            m_hOwn->GetActivePlane()->DeleteObject(object);
                        }
                        m_hOwn->UndoFinishObjectEdit(false);
                    } else {
                        for (auto &object : m_hOwn->vObjectsPicked) {
                            GetUserDataFromObj(object)->SyncToObj();
                        }
                        m_hOwn->UndoCancel();
                    }
                    m_hOwn->SetTool(EWW_TOOL_NONE);
                    m_hOwn->vPort->MarkToRedraw();
                    m_hOwn->bEditObjDelete = false;
                    GV->tempObjBeingCreated = nullptr;
                    m_hOwn->vObjectsHL.clear();
                    break;
                case EWW_TOOL_OBJSELAREA:
                    if (m_hOwn->toolsaAction != TOOL_OBJSA_NONE) {
                        if (m_hOwn->toolsaAction == TOOL_OBJSA_PICKALL) {
                            m_hOwn->bDragSelection = false;
                        }
                        m_hOwn->toolsaAction = TOOL_OBJSA_NONE;
                        m_hOwn->UpdateSelectAreaWindowButtons();
                    } else {
                        m_hOwn->SetTool(EWW_TOOL_NONE);
                        if (m_hOwn->toolsaCameFromObjProps) {
                            m_hOwn->_flipMe({ ReturnCodeType::ObjPropSelectedValues, 0 });
                        }
                    }
                    break;
            }

            for (cWindow *win : m_hOwn->hWindows) {
                win->Close();
            }

            if (m_hOwn->MDI->GetActiveDocIt() == -1 && m_hOwn->MDI->GetDocsCount()) {
                m_hOwn->MDI->BackToLastActive();
            }
            break;
        }
        case Key::F11:
            m_hOwn->ToggleFullscreen();
            break;
        case Key::SPACE: {
            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            if (!m_hOwn->bDragSelection && !m_hOwn->bDragDropScroll && !m_hOwn->tilContext->isVisible()
                && !m_hOwn->objContext->isVisible() && m_hOwn->conMain->getWidgetAt(mx, my) == m_hOwn->vPort->GetWidget()) {
                GV->SetCursor(HAND);
                m_hOwn->vObjectsHL.clear();
            }
            break;
        } default: {
            if (keyEvent.isControlPressed()) {
                switch (keyEvent.getKey().getValue()) {
                case 'd':
                    if (m_hOwn->iMode == EWW_MODE_OBJECT && !m_hOwn->vObjectsPicked.empty() && m_hOwn->iActiveTool == EWW_TOOL_NONE) {
                        std::vector<WWD::Object*> duplicates;
                        std::vector<std::pair<int, WWD::Object *>> copies;
                        m_hOwn->UndoBeginObjectEdit("DuplicateObjects");
                        for (auto* source : m_hOwn->vObjectsPicked) {
                            if (source == m_hOwn->hStartingPosObj) continue;
                            auto* object = new WWD::Object(source);
                            object->SetUserData(new cObjUserData(object));
                            m_hOwn->GetActivePlane()->AddObjectAndCalcID(object);
                            m_hOwn->hPlaneData[m_hOwn->GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(object);
                            duplicates.push_back(object);
                            copies.emplace_back(source->GetParam(WWD::Param_ID), object);
                        }
                        m_hOwn->RelinkCopies(copies);
                        if (duplicates.empty()) {
                            m_hOwn->UndoFinishObjectEdit(false);
                            return;
                        }
                        m_hOwn->vObjectsPicked = duplicates;

                        m_hOwn->SetTool(EWW_TOOL_MOVEOBJECT);
                        m_hOwn->bEditObjDelete = true;
                        m_hOwn->iMoveRelX = m_hOwn->vObjectsPicked[0]->GetParam(WWD::Param_LocationX);
                        m_hOwn->iMoveRelY = m_hOwn->vObjectsPicked[0]->GetParam(WWD::Param_LocationY);

                        float mx, my;
                        hge->Input_GetMousePos(&mx, &my);
                        int wmx = m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), mx),
                            wmy = m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), my);

                        for (auto &object : m_hOwn->vObjectsPicked) {
                            GetUserDataFromObj(object)->SetPos(object->GetX() + wmx - m_hOwn->iMoveRelX,
                                                                object->GetY() + wmy - m_hOwn->iMoveRelY);
                        }
                        m_hOwn->vPort->MarkToRedraw();
                    }
                    break;
                case 'n':
                    m_hOwn->hwinNewMap->Open();
                    break;
                case 'o':
                    m_hOwn->OpenDocuments();
                    break;
                case 's':
                    if (!m_hOwn->MDI->GetActiveDoc()) return;
                    if (keyEvent.isShiftPressed()) {
                        m_hOwn->SaveAs();
                    } else {
                        m_hOwn->MDI->SaveCurrent();
                    }
                    break;
                case 'w':
                    if (m_hOwn->MDI->GetActiveDoc()) {
                        m_hOwn->MDI->CloseDocByIt(m_hOwn->MDI->GetActiveDocIt());
                    }
                    break;
                case 't':
                    if (keyEvent.isShiftPressed()) {
                        if (m_hOwn->MDI->GetCachedClosedDocsCount() > 0) {
                            GV->editState->vstrMapsToLoad.emplace_back(m_hOwn->MDI->GetMostRecentlyClosedDoc());
                        }
                    }
                    break;
                case 'r':
                    m_hOwn->hRulers->SetVisible(!m_hOwn->hRulers->IsVisible());
                    break;
                case 'v':
                    if (m_hOwn->iMode == EWW_MODE_OBJECT && m_hOwn->iActiveTool == EWW_TOOL_NONE && m_hOwn->iCurObjCbE != CLIPBOARD_IS_EMPTY) {
                        float mx, my;
                        hge->Input_GetMousePos(&mx, &my);
                        if (m_hOwn->conMain->getWidgetAt(mx, my) == m_hOwn->vPort->GetWidget()) {
                            m_hOwn->contextX = mx;
                            m_hOwn->contextY = my;
                            m_hOwn->objContext->EmulateClickID(OBJMENU_PASTE);
                        }
                    }
                    break;
                }
            } else if (keyEvent.isAltPressed()) {
                switch (keyEvent.getKey().getValue()) {
                case 'd':
                    if (m_hOwn->iMode == EWW_MODE_OBJECT && !m_hOwn->vObjectsPicked.empty()) {
                        m_hOwn->SetTool(EWW_TOOL_DUPLICATE);
                    }
                    break;
                case 'g':
                    m_hOwn->hwinGoToCoords->Open();
                    break;
                case Key::LEFT_ALT:
                case Key::RIGHT_ALT:
                    if (m_hOwn->iActiveTool == EWW_TOOL_ZOOM) {
                        GV->SetCursor(ZOOM_OUT);
                    }
                    lastPressedWasAlt = true;
                    break;
                }
            }
            break;
        }
        }
    }

    void EditingWWMainListener::keyReleased(KeyEvent &keyEvent) {
        if (keyEvent.isConsumed()) return;
        if (keyEvent.getKey() == Key::SPACE && !m_hOwn->bDragDropScroll) {
            if (m_hOwn->iActiveTool == EWW_TOOL_ZOOM) {
                GV->SetCursor(keyEvent.isAltPressed() ? ZOOM_OUT : ZOOM_IN);
            } else {
                GV->SetCursor(DEFAULT);
            }
        } else if (keyEvent.getKey() == Key::LEFT_ALT) {
            if (m_hOwn->iActiveTool == EWW_TOOL_ZOOM) {
                GV->SetCursor(ZOOM_IN);
            }

            if (lastPressedWasAlt) {
                float mx, my;
                hge->Input_GetMousePos(&mx, &my);
                if (m_hOwn->hAppMenu->isFocused()) {
                    m_hOwn->vPort->GetWidget()->requestFocus();
                } else {
                    m_hOwn->hAppMenu->requestFocus();
                    m_hOwn->hAppMenu->keyPressed(keyEvent);
                }
            }
        } else if (keyEvent.getKey() == 'z'
                && !keyEvent.isControlPressed()
                && !keyEvent.isAltPressed()
                && !keyEvent.isShiftPressed()
                && !keyEvent.isMetaPressed()
                && !m_hOwn->bZPressedWithCtrl
                && m_hOwn->iActiveTool < EWW_TOOL_ZOOM) {
            m_hOwn->SetTool(EWW_TOOL_ZOOM);
        } else if (m_hOwn->iMode == EWW_MODE_OBJECT && !m_hOwn->vObjectsPicked.empty()) {
            switch (keyEvent.getKey().getValue()) {
                case 'g':
                    if (m_hOwn->iActiveTool == EWW_TOOL_NONE) {
                        m_hOwn->UndoBegin("MoveObjects");
                        m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                        m_hOwn->SetTool(EWW_TOOL_MOVEOBJECT);
                        m_hOwn->iMoveRelX = m_hOwn->vObjectsPicked[0]->GetX();
                        m_hOwn->iMoveRelY = m_hOwn->vObjectsPicked[0]->GetY();

                        float mx, my;
                        hge->Input_GetMousePos(&mx, &my);
                        int wmx = m_hOwn->Scr2WrdX(m_hOwn->GetActivePlane(), mx),
                            wmy = m_hOwn->Scr2WrdY(m_hOwn->GetActivePlane(), my);

                        for (auto &object : m_hOwn->vObjectsPicked) {
                            GetUserDataFromObj(object)->SetPos(object->GetX() + wmx - m_hOwn->iMoveRelX,
                                                               object->GetY() + wmy - m_hOwn->iMoveRelY);
                        }
                        m_hOwn->vPort->MarkToRedraw();
                    }
                break;
                case 'm':
                    if (m_hOwn->iActiveTool == EWW_TOOL_NONE) {
                        m_hOwn->MirrorObjects(m_hOwn->vObjectsPicked, true, false);
                    }
                    break;
                case 'i':
                    if (m_hOwn->iActiveTool == EWW_TOOL_NONE) {
                        m_hOwn->MirrorObjects(m_hOwn->vObjectsPicked, false, true);
                    }
                    break;
                case 'd':
                    if (m_hOwn->iActiveTool == EWW_TOOL_NONE) {
                        bool bOneNoDraw = 0;
                        m_hOwn->UndoBegin("ChangeFlags");
                        m_hOwn->UndoSnapshotObjects(m_hOwn->GetActivePlane());
                        for (auto object : m_hOwn->vObjectsPicked) {
                            int flags = object->GetDrawFlags();
                            if ((flags & WWD::Flag_dr_NoDraw) != 0) {
                                bOneNoDraw = 1;
                                break;
                            }
                        }
                        for (auto object : m_hOwn->vObjectsPicked) {
                            int flags = object->GetDrawFlags();
                            flags = bOneNoDraw ? flags & ~WWD::Flag_dr_NoDraw : flags | WWD::Flag_dr_NoDraw;
                            object->SetDrawFlags((WWD::OBJ_DRAW_FLAGS)flags);
                        }
                        m_hOwn->UndoEnd();
                        m_hOwn->vPort->MarkToRedraw();
                        m_hOwn->MarkUnsaved();
                    }
                    break;
                default:
                    break;
            }
        }
    }

    void EditingWWMainListener::mousePressed(MouseEvent &mouseEvent) {
        lastPressedWasAlt = false;
#ifdef WAPMAP_ENABLE_IMGUI
        if (m_hOwn->MDI && m_hOwn->MDI->IsMapInputRouted()) return;
#endif
        if (mouseEvent.getY() > 0 && mouseEvent.getY() < LAY_APPMENU_H) {
            if (m_hOwn->hAppMenu->IsMenuBarPoint(mouseEvent.getX(), mouseEvent.getY())) {
                mTitleBarClickPending = false;
                return;
            }
            int rx = mouseEvent.getX() - (hge->System_GetState(HGE_SCREENWIDTH) - LAY_APP_BUTTONS_COUNT * LAY_APP_BUTTON_W - m_hOwn->bMaximized * 2);
            if (rx < 0) {
                const auto now = std::chrono::steady_clock::now();
                if (mTitleBarClickPending &&
                    now - mTitleBarClickTime <= std::chrono::milliseconds(Platform::DoubleClickTime())) {
                    mTitleBarClickPending = false;
                    m_hOwn->bDragWindow = false;
                    m_hOwn->ToggleFullscreen();
                } else {
                    mTitleBarClickPending = true;
                    mTitleBarClickTime = now;
                    m_hOwn->bDragWindow = true;
                    GV->SetCursor(DRAG);
                    const Platform::Point mouse = Platform::CursorPosition();
                    m_hOwn->iWindowDragX = mouse.x;
                    m_hOwn->iWindowDragY = mouse.y;
                    m_hOwn->windowDragStart = Platform::WindowPosition();
                }
            } else {
                mTitleBarClickPending = false;
                int i = rx / LAY_APP_BUTTON_W;
                switch (i) {
                    case 0:
                        Platform::MinimizeWindow();
                        break;
                    case 1:
                        m_hOwn->ToggleFullscreen();
                        break;
                    case 2:
                        if (m_hOwn->PromptExit()) {
                            m_hOwn->bExit = true;
                        }
                        break;
                    default:
                        break;
                }
            }
        } else {
            mTitleBarClickPending = false;
        }
    }

#define CURRENT_SELECTION_IS_HOVERED (std::find(vObjectsPicked.begin(), vObjectsPicked.end(), vObjectsHL[0]) != vObjectsPicked.end())

    static bool IsSameClickPlace(int x1, int y1, int x2, int y2) {
        return abs(x1 - x2) < 4 && abs(y1 - y2) < 4;
    }

    void State::EditingWW::mouseMoved(MouseEvent &mouseEvent) {
        mainListener->stopAltMenu();
        if (hParser == NULL || objContext->isVisible()) return;

        if (bDragDropScroll) {
            GV->SetCursor(GRAB);
            fCamX -= ((mouseEvent.getX() - dragDropX) / fZoom);
            fCamY -= ((mouseEvent.getY() - dragDropY) / fZoom);
            dragDropX = mouseEvent.getX();
            dragDropY = mouseEvent.getY();
        } else if (IsOverHandle(mouseEvent.getX() + vPort->GetX(), mouseEvent.getY() + vPort->GetY()) &&
                   !hge->Input_GetKeyState(HGEK_SPACE)) {
            SetHandleCursor();
        } else if (hge->Input_GetKeyState(HGEK_SPACE)) {
            if (!tilContext->isVisible()) {
                GV->SetCursor(HAND);
            }
        } else if (iActiveTool == EWW_TOOL_ZOOM) {
            GV->SetCursor(mouseEvent.isAltPressed() ? ZOOM_OUT : ZOOM_IN);
        } else if (iMode == EWW_MODE_OBJECT) {
            if (iActiveTool == EWW_TOOL_NONE && mouseEvent.getButton() == MouseEvent::EMPTY) {
                int x = Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX()),
                    y = Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY());
                vObjectsHL = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetObjectsByArea(x, y, 1, 1);

                if (vObjectsPicked.size() == 1) {
                    int dx = abs(Wrd2ScrX(GetActivePlane(), vObjectsPicked[0]->GetX()) - mouseEvent.getX() - vPort->GetX()),
                        dy = abs(Wrd2ScrY(GetActivePlane(), vObjectsPicked[0]->GetY()) - mouseEvent.getY() - vPort->GetY());
                    if (dx < 4 && dy < 4) {
                        GV->SetCursor(DRAG);
                        vObjectsHL = vObjectsPicked;
                        vPort->MarkToRedraw();
                    } else if (vObjectsPicked[0] == switchedObject
                               && IsSameClickPlace(switchedX, switchedY, mouseEvent.getX(), mouseEvent.getY())
                               && std::find(vObjectsHL.begin(), vObjectsHL.end(), switchedObject) != vObjectsHL.end()) {
                        vObjectsHL = vObjectsPicked;
                    }
                }

                // select object on top
                while (vObjectsHL.size() > 1) {
                    if (vObjectsHL.back()->GetZ() > vObjectsHL.front()->GetZ()) {
                        vObjectsHL[0] = vObjectsHL.back();
                    }
                    vObjectsHL.pop_back();
                }
            } else if (iActiveTool == EWW_TOOL_LINKOBJ && !vObjectsPicked.empty()) {
                HoverLinkableObject(GetLinkableObjectAt(Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX()),
                                                        Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY()),
                                                        [this](auto *object) { return GetLinkState(vObjectsPicked[0], object); }));
            } else if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
                GV->SetCursor(DRAG);
                //Move vector.
                int wmx = Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX()),
                    wmy = Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY());
                int diffX = wmx - iMoveRelX, diffY = wmy - iMoveRelY;
                //For every selected object
                for (auto & object : vObjectsPicked) {
                    //Get base (initial) object coords
                    int baseX = object->GetParam(WWD::Param_LocationX), baseY = object->GetParam(WWD::Param_LocationY);
                    //Align on X and Y axis when SHIFT is hold down.
                    if (hge->Input_GetKeyState(HGEK_SHIFT)) {
                        float ratio;
                        if (diffY != 0)
                            ratio = float(diffX) / float(diffY);
                        else
                            ratio = 2;
                        if (ratio >= -0.50f && ratio <= 0.50)
                            GetUserDataFromObj(object)->SetPos(baseX, baseY + diffY);
                        else if (ratio > 1.5f || ratio < -1.5f)
                            GetUserDataFromObj(object)->SetPos(baseX + diffX, baseY);
                        else {
                            int diff = std::min(abs(diffX), abs(diffY));
                            if (diffY < 0) {
                                if (ratio < -0.5f && ratio > -1.5f) //upright
                                    GetUserDataFromObj(object)->SetPos(baseX + diff, baseY - diff);
                                else if (ratio > 0.5f && ratio < 1.5f) //upleft
                                    GetUserDataFromObj(object)->SetPos(baseX - diff, baseY - diff);
                            } else {
                                if (ratio < -0.5f && ratio > -1.5f) //downleft
                                    GetUserDataFromObj(object)->SetPos(baseX - diff, baseY + diff);
                                else if (ratio > 0.5f && ratio < 1.5f) //downright
                                    GetUserDataFromObj(object)->SetPos(baseX + diff, baseY + diff);
                            }
                        }
                        //Align to grid/tile center when CONTROL is hold down.
                    } else if (hge->Input_GetKeyState(HGEK_CTRL)) {
                        int diffModuloX = (baseX + diffX) % 64;
                        int diffModuloY = (baseY + diffY) % 64;
                        int modX = 0, modY = 0;

                        if (diffModuloX > 16 && diffModuloX < 48) modX += 32;
                        else if (diffModuloX >= 48) modX += 64;

                        if (diffModuloY > 16 && diffModuloY < 48) modY += 32;
                        else if (diffModuloY >= 48) modY += 64;

                        diffX -= diffModuloX - modX;
                        diffY -= diffModuloY - modY;
                        //Apply
                        GetUserDataFromObj(object)->SetPos(baseX + diffX, baseY + diffY);
                        //No align.
                    } else {
                        //Stick to guides
                        if (!MDI->GetActiveDoc()->vGuides.empty() && vObjectsPicked.size() == 1) {
                            bool alignX = false, alignY = false;
                            for (auto gl : GV->editState->MDI->GetActiveDoc()->vGuides) {
                                if (gl.iPos < 0) continue;
                                if ((gl.bOrient == GUIDE_HORIZONTAL && !alignY && abs(wmy - gl.iPos) < 10) ||
                                    (gl.bOrient == GUIDE_VERTICAL && !alignX && abs(wmx - gl.iPos) < 10)) {
                                    if (gl.bOrient == GUIDE_HORIZONTAL) {
                                        diffY = wmy - iMoveRelY + gl.iPos - wmy;
                                        alignY = true;
                                    } else {
                                        diffX = wmx - iMoveRelX + gl.iPos - wmx;
                                        alignX = true;
                                    }
                                }
                            }
                        }
                        GetUserDataFromObj(object)->SetPos(baseX + diffX, baseY + diffY);
                    }
                }
                vPort->MarkToRedraw();
            }
        }
    }

    void State::EditingWW::mouseDragged(DragEvent &dragEvent) {
        if (hParser == NULL || objContext->isVisible()) return;

        if (bDragDropScroll) {
            GV->SetCursor(GRAB);
            fCamX -= ((dragEvent.getX() - dragDropX) / fZoom);
            fCamY -= ((dragEvent.getY() - dragDropY) / fZoom);
            dragDropX = dragEvent.getX();
            dragDropY = dragEvent.getY();
        } else if (DragHandle(dragEvent.getX() + vPort->GetX(), dragEvent.getY() + vPort->GetY())) {
            SetHandleCursor();
        } else if (iActiveTool == EWW_TOOL_ZOOM) {
            GV->SetCursor(ZOOM_IN);
            fDestZoom = fStartZoom + (dragEvent.getX() - dragDropX) * 2.5f / hge->System_GetState(HGE_SCREENWIDTH);
            if (!GV->bSmoothZoom) {
                fZoom = fDestZoom;
            }
        } else if (iMode == EWW_MODE_TILE) {
            if (dragEvent.getButton() == MouseEvent::LEFT && bDragSelection) {
                int secX = Scr2WrdX(GetActivePlane(), dragEvent.getX() + vPort->GetX());
                int secY = Scr2WrdY(GetActivePlane(), dragEvent.getY() + vPort->GetY());
                if (secX != iDragSelectionOrigX && secY != iDragSelectionOrigY) {
                    iTileSelectX1 = std::min(iDragSelectionOrigX, secX) / GetActivePlane()->GetTileWidth();
                    iTileSelectY1 = std::min(iDragSelectionOrigY, secY) / GetActivePlane()->GetTileHeight();
                    iTileSelectX2 = std::max(iDragSelectionOrigX, secX) / GetActivePlane()->GetTileWidth();
                    iTileSelectY2 = std::max(iDragSelectionOrigY, secY) / GetActivePlane()->GetTileHeight();

                    if (!GetActivePlane()->GetFlag(WWD::Flag_p_XWrapping)) {
                        if (iTileSelectX1 < 0) iTileSelectX1 = 0;
                        if (iTileSelectX2 > GetActivePlane()->GetPlaneWidth() - 1)
                            iTileSelectX2 = GetActivePlane()->GetPlaneWidth() - 1;
                    }
                    if (!GetActivePlane()->GetFlag(WWD::Flag_p_YWrapping)) {
                        if (iTileSelectY1 < 0) iTileSelectY1 = 0;
                        if (iTileSelectY2 > GetActivePlane()->GetPlaneHeight() - 1)
                            iTileSelectY2 = GetActivePlane()->GetPlaneHeight() - 1;
                    }

                    vPort->MarkToRedraw();
                }
            }
        } else if (iMode == EWW_MODE_OBJECT) {
            if (iActiveTool == EWW_TOOL_NONE && dragEvent.getButton() == MouseEvent::LEFT
                && dragEvent.getDragTime() > 20 && dragEvent.getDragDistance() > 3) {
                if (bDragSelection) {
                    int x = Scr2WrdX(GetActivePlane(), dragEvent.getX() + vPort->GetX()),
                        y = Scr2WrdY(GetActivePlane(), dragEvent.getY() + vPort->GetY()),
                        w, h;

                    if (x > iDragSelectionOrigX) {
                        w = x - iDragSelectionOrigX;
                        x = iDragSelectionOrigX;
                    } else {
                        w = iDragSelectionOrigX - x;
                    }

                    if (y > iDragSelectionOrigY) {
                        h = y - iDragSelectionOrigY;
                        y = iDragSelectionOrigY;
                    } else {
                        h = iDragSelectionOrigY - y;
                    }

                    vObjectsHL = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetObjectsByArea(x, y, w, h);
                } else if (!vObjectsHL.empty() && CURRENT_SELECTION_IS_HOVERED) {
                    firstClickObject = doubleClickObject = nullptr;
                    SetTool(EWW_TOOL_MOVEOBJECT);
                    iMoveRelX = vObjectsHL[0]->GetX();
                    iMoveRelY = vObjectsHL[0]->GetY();
                    UndoBegin("MoveObjects");
                    UndoSnapshotObjects(GetActivePlane());
                }
            } else if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
                mouseMoved(dragEvent);
            }
        }
    }

    void State::EditingWW::mousePressed(MouseEvent &mouseEvent) {
        auto *previousClickObject = std::exchange(firstClickObject, nullptr);
        doubleClickObject = nullptr;
        if (hParser == NULL) return;

        bool shouldStartDrag =
                (hge->Input_GetKeyState(HGEK_SPACE) && mouseEvent.getButton() == MouseEvent::LEFT)
                || mouseEvent.getButton() == MouseEvent::MIDDLE;

        if (bDragDropScroll || bDragSelection) {
            return;
        } else if (shouldStartDrag) {
            bDragDropScroll = true;
            bDragDropScrollWithMiddle = mouseEvent.getButton() == MouseEvent::MIDDLE;
            dragDropX = mouseEvent.getX();
            dragDropY = mouseEvent.getY();
            GV->SetCursor(GRAB);
        } else if (iActiveTool == EWW_TOOL_ZOOM) {
            fStartZoom = fZoom;
            dragDropX = mouseEvent.getX();
            dragDropY = mouseEvent.getY();
            GV->SetCursor(mouseEvent.isAltPressed() ? ZOOM_OUT : ZOOM_IN);
        } else if (mouseEvent.getButton() == MouseEvent::LEFT && !mouseEvent.isAltPressed() && !mouseEvent.isShiftPressed() &&
                   GrabHandle(mouseEvent.getX() + vPort->GetX(), mouseEvent.getY() + vPort->GetY())) {
            return;
        } else if (iMode == EWW_MODE_OBJECT) {
            if (iActiveTool == EWW_TOOL_LINKOBJ && !vObjectsPicked.empty()) {
                if (mouseEvent.getButton() == MouseEvent::RIGHT) {
                    SetTool(EWW_TOOL_NONE);
                } else if (mouseEvent.getButton() == MouseEvent::LEFT) {
                    auto *source = vObjectsPicked[0];
                    if (auto *other = GetLinkableObjectAt(Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX()),
                                                          Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY()),
                                                          [&](auto *object) { return GetLinkState(source, object); }))
                        ToggleLink(source, other);
                }
            } else if (iActiveTool == EWW_TOOL_NONE) {
                if (mouseEvent.getButton() == MouseEvent::LEFT) {
                    if (mouseEvent.isAltPressed()) {
                        if (iCurObjCbE != CLIPBOARD_IS_EMPTY) {
                            contextX = mouseEvent.getX() + vPort->GetX();
                            contextY = mouseEvent.getY() + vPort->GetY();
                            objContext->EmulateClickID(OBJMENU_PASTE);
                        }
                    } else if (vObjectsHL.empty()) {
                        bDragSelection = true;
                        iDragSelectionOrigX = Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX());
                        iDragSelectionOrigY = Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY());
                    } else {
                        sameObjectClicked = CURRENT_SELECTION_IS_HOVERED;
                        if (!sameObjectClicked) {
                            if (mouseEvent.isShiftPressed()) {
                                vObjectsPicked.push_back(vObjectsHL[0]);
                            } else {
                                vObjectsPicked = vObjectsHL;
                            }
                            selectionKeyObject = vObjectsHL[0];
                        } else if (mouseEvent.isShiftPressed()) {
                            vObjectsPicked.erase(std::remove(vObjectsPicked.begin(), vObjectsPicked.end(),
                                                            vObjectsHL[0]), vObjectsPicked.end());
                            if (selectionKeyObject == vObjectsHL[0]) {
                                if (vObjectsPicked.empty()) {
                                    selectionKeyObject = NULL;
                                } else {
                                    selectionKeyObject = vObjectsPicked.back();
                                }
                            }
                        }

                        if (!mouseEvent.isShiftPressed() && vObjectsPicked.size() == 1) {
                            const auto now = std::chrono::steady_clock::now();
                            if (previousClickObject
                                && now - firstClickTime <= std::chrono::milliseconds(Platform::DoubleClickTime())
                                && IsSameClickPlace(firstClickX, firstClickY, mouseEvent.getX(), mouseEvent.getY())) {
                                doubleClickObject = previousClickObject;
                            } else {
                                firstClickObject = vObjectsPicked[0];
                                firstClickTime = now;
                                firstClickX = mouseEvent.getX();
                                firstClickY = mouseEvent.getY();
                            }
                        }
                    }
                } else if (mouseEvent.getButton() == MouseEvent::RIGHT) {
                    showObjectModeContextMenu(mouseEvent);
                }
            }
        } else if (iMode == EWW_MODE_TILE && iActiveTool == EWW_TOOL_NONE) {
            if (mouseEvent.getButton() == MouseEvent::LEFT && !mouseEvent.isAltPressed()) {
                bDragSelection = true;
                iDragSelectionOrigX = Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX());
                iDragSelectionOrigY = Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY());
                iTileSelectX1 = iTileSelectY1 = iTileSelectX2 = iTileSelectY2 = -1;
                vPort->MarkToRedraw();
            } else if (mouseEvent.getButton() == MouseEvent::RIGHT) {
                int tx, ty, mx = mouseEvent.getX() + vPort->GetX(), my = mouseEvent.getY() + vPort->GetY();
                tx = int(Scr2WrdX(GetActivePlane(), mx) / GetActivePlane()->GetTileWidth());
                ty = int(Scr2WrdY(GetActivePlane(), my) / GetActivePlane()->GetTileHeight());
                if (iTileSelectX1 != -1 && tx >= iTileSelectX1 && tx <= iTileSelectX2 && ty >= iTileSelectY1 && ty <= iTileSelectY2) {
                    tilContext->SetModel(conmodTilesSelected);
                } else if (iCurTileCbE != CLIPBOARD_IS_EMPTY) {
                    tilContext->SetModel(conmodTilesPaste);
                } else {
                    static SHR::ContextModel empty;
                    tilContext->SetModel(&empty);
                }
                AddRoomsToContext(tilContext, Scr2WrdX(hParser->GetMainPlane(), mx), Scr2WrdY(hParser->GetMainPlane(), my));
                if (!tilContext->GetElementsCount()) return;
                contextX = mx;
                contextY = my;
                tilContext->setPosition(mx, my);
                tilContext->adjustSize();
                if (mx + tilContext->getWidth() > hge->System_GetState(HGE_SCREENWIDTH))
                    tilContext->setX(mx - tilContext->getWidth());
                if (my + tilContext->getHeight() > hge->System_GetState(HGE_SCREENHEIGHT))
                    tilContext->setY(my - tilContext->getHeight());
                tilContext->setVisible(true);
                tilContext->requestFocus();
            }
        }
    }

    void State::EditingWW::mouseReleased(MouseEvent &mouseEvent) {
        if (hParser == NULL) return;
        if (mouseEvent.getButton() == MouseEvent::LEFT && ReleaseHandle(true)) return;

        if (bDragDropScroll) {
            if (mouseEvent.getButton() == (bDragDropScrollWithMiddle ? MouseEvent::MIDDLE : MouseEvent::LEFT)) {
                bDragDropScroll = false;
                if (hge->Input_GetKeyState(HGEK_SPACE)) GV->SetCursor(HAND);
                else if (iActiveTool == EWW_TOOL_ZOOM) GV->SetCursor(mouseEvent.isAltPressed() ? ZOOM_OUT : ZOOM_IN);
                else GV->SetCursor(DEFAULT);
            }
        } else if (iActiveTool == EWW_TOOL_ZOOM) {
            GV->SetCursor(mouseEvent.isAltPressed() ? ZOOM_OUT : ZOOM_IN);
            if (dragDropX == mouseEvent.getX() && dragDropY == mouseEvent.getY()) {
                fDestZoom = mouseEvent.isAltPressed() ? fZoom - 0.2f : fZoom + 0.2f;
                if (!GV->bSmoothZoom) {
                    fZoom = fDestZoom;
                }
            }
        } else if (iMode == EWW_MODE_OBJECT && iActiveTool != EWW_TOOL_OBJSELAREA) {
            if (mouseEvent.getButton() == MouseEvent::LEFT) {
                if (bDragDropScroll) {
                    bDragDropScroll = false;
                }

                if (bDragSelection) {
                    bDragSelection = false;

                    if (mouseEvent.isShiftPressed()) {
                        for (auto object : vObjectsHL) {
                            auto it = std::find(vObjectsPicked.begin(), vObjectsPicked.end(), object);
                            if (it == vObjectsPicked.end()) {
                                vObjectsPicked.push_back(object);
                            } else {
                                vObjectsPicked.erase(it);
                            }
                        }
                    } else {
                        vObjectsPicked = vObjectsHL;
                    }
                    vObjectsHL.clear();
                } else {
                    if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
                        const bool creating = bEditObjDelete;
                        const bool accepted = !vObjectsPicked.empty() && UpdateMovedObjectWithRects(vObjectsPicked, !bPlacingOwnObject);
                        if (accepted) {
                            MarkUnsaved();
                            UndoFinishObjectEdit(true);
                            UndoEnd();
                        } else {
                            if (creating) {
                                auto discarded = vObjectsPicked;
                                for (auto* object : discarded) GetActivePlane()->DeleteObject(object);
                            }
                            UndoFinishObjectEdit(false);
                            UndoCancel();
                        }
                        bEditObjDelete = false;
                        SetTool(EWW_TOOL_NONE);
                        vPort->MarkToRedraw();
                        GV->tempObjBeingCreated = 0;
                    } else if (iActiveTool == EWW_TOOL_NONE) {
                        auto *doubleClicked = std::exchange(doubleClickObject, nullptr);
                        if (vObjectsPicked.size() == 1 && (sameObjectClicked || doubleClicked)) {
                            int mwx = Scr2WrdX(GetActivePlane(), mouseEvent.getX() + vPort->GetX()),
                                mwy = Scr2WrdY(GetActivePlane(), mouseEvent.getY() + vPort->GetY());
                            auto mouseObj = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->
                                            GetObjectsByArea(mwx, mwy, 1, 1);
                            if (doubleClicked) {
                                if (std::find(mouseObj.begin(), mouseObj.end(), doubleClicked) == mouseObj.end()) return;
                                vObjectsPicked = {doubleClicked};
                                vObjectsHL = vObjectsPicked;
                                selectionKeyObject = doubleClicked;
                                vPort->MarkToRedraw();
                                if (IsEditableObject(doubleClicked, NULL))
                                    OpenObjectEdit(doubleClicked);
                                else
                                    OpenObjectWindow(doubleClicked);
                                return;
                            }
                            auto it = std::find(mouseObj.begin(), mouseObj.end(), vObjectsPicked[0]);
                            if (it != mouseObj.end()) {
                                // after the last one goes back to the first
                                if (++it == mouseObj.end()) it = mouseObj.begin();
                                vObjectsPicked = {*it};
                                vObjectsHL = vObjectsPicked;
                                switchedObject = *it;
                                switchedX = mouseEvent.getX();
                                switchedY = mouseEvent.getY();
                                vPort->MarkToRedraw();
                            }
                        }
                    }
                }
            }
        } else if (iMode == EWW_MODE_TILE) {
            if (bDragSelection) {
                bDragSelection = false;
                vPort->MarkToRedraw();
            }
        }
    }

    void State::EditingWW::mouseExited(MouseEvent &mouseEvent) {
        if (!vTileGhosting.empty()) {
            vTileGhosting.clear();
            vPort->MarkToRedraw();
        }

        if (!vObjectsHL.empty()) {
            vObjectsHL.clear();
            vPort->MarkToRedraw();
        }
    }
}
