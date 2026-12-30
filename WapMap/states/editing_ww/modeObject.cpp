#include "../editing_ww.h"
#include "../../../shared/commonFunc.h"
#include "../../langID.h"
#include "../../cObjectUserData.h"
#include "../objectFields.h"
#include "../objprop.h"
#include <cmath>
#include "../../cNativeController.h"
#include "../../objEdit/editScript.h"
#include "../../databanks/imageSets.h"
#include "../../databanks/logics.h"
#include "../../databanks/sounds.h"
#include "../dialog.h"
#include "../../version.h"
#include "../../games/editor.h"
#include "../../../shared/jsonMap.h"
#include "../../../incl/json.hpp"
#include <map>

void EditingWW_ObjDeletionCB(WWD::Object *obj, int i) {
    auto *st = (State::EditingWW *) (GV->StateMgr->GetState());
    st->NotifyObjectDeletion(obj, i);
}

void State::EditingWW::NotifyObjectDeletion(WWD::Object *obj, int it) {
    if (selectionKeyObject == obj) selectionKeyObject = nullptr;
    GetUserDataFromObj(obj)->ClearCellReferences();
    delete GetUserDataFromObj(obj);
    for (int i = 0; i < vObjectsBrushCB.size(); i++)
        if (vObjectsBrushCB[i] == obj) {
            vObjectsBrushCB.erase(vObjectsBrushCB.begin() + i);
            i--;
        }
    for (int i = 0; i < vObjectsHL.size(); i++)
        if (vObjectsHL[i] == obj) {
            vObjectsHL.erase(vObjectsHL.begin() + i);
            i--;
        }
    for (int i = 0; i < vObjectsPicked.size(); i++)
        if (vObjectsPicked[i] == obj) {
            vObjectsPicked.erase(vObjectsPicked.begin() + i);
            i--;
        }
    for (int i = 0; i < vObjSearchResults.size(); i++) {
        if (vObjSearchResults[i].first == it) {
            vObjSearchResults.erase(vObjSearchResults.begin() + i);
            i--;
        } else if (vObjSearchResults[i].first > it) {
            vObjSearchResults[i].first--;
        }
    }
    UpdateSearchResultsWindow();
}

void State::EditingWW::ObjectOverlay() {
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    if (iMode == EWW_MODE_OBJECT && iActiveTool == EWW_TOOL_OBJSELAREA &&
        (toolsaMinX != 0 || toolsaMinY != 0 || toolsaMaxX != 0 || toolsaMaxY != 0 || toolsaAction != TOOL_OBJSA_NONE)) {
        int x1 = toolsaMinX, x2 = toolsaMaxX == 0 ? GetActivePlane()->GetPlaneWidthPx() : toolsaMaxX,
            y1 = toolsaMinY, y2 = toolsaMaxY == 0 ? GetActivePlane()->GetPlaneHeightPx() : toolsaMaxY;

        x1 = Wrd2ScrX(GetActivePlane(), x1);
        y1 = Wrd2ScrY(GetActivePlane(), y1);
        x2 = Wrd2ScrX(GetActivePlane(), x2);
        y2 = Wrd2ScrY(GetActivePlane(), y2);

        if (vPort->GetWidget()->isMouseOver()) {
            if (toolsaAction == TOOL_OBJSA_PICKMINX)
                x1 = mx;
            else if (toolsaAction == TOOL_OBJSA_PICKMINY)
                y1 = my;
            else if (toolsaAction == TOOL_OBJSA_PICKMAXX)
                x2 = mx;
            else if (toolsaAction == TOOL_OBJSA_PICKMAXY)
                y2 = my;
        }

        if (x1 > x2) std::swap(x1, x2);
        if (y1 > y2) std::swap(y1, y2);

        vPort->ClipScreen();
        RenderAreaRect(WWD::Rect(x1, y1, x2, y2), true);
    }
    if (bDragSelection && hParser != NULL && iMode == EWW_MODE_OBJECT) {
        int x1 = Wrd2ScrX(GetActivePlane(), iDragSelectionOrigX), x2 = mx,
            y1 = Wrd2ScrY(GetActivePlane(), iDragSelectionOrigY), y2 = my;

        if (x1 > x2) std::swap(x1, x2);
        if (y1 > y2) std::swap(y1, y2);

        if (x2 - x1 > 2 || y2 - y1 > 2) {
            vPort->ClipScreen();
            RenderAreaRect(WWD::Rect(x1, y1, x2, y2), iActiveTool == EWW_TOOL_OBJSELAREA);

            if (iActiveTool == EWW_TOOL_OBJSELAREA) {
                int wmX = Scr2WrdX(GetActivePlane(), mx),
                    wmY = Scr2WrdY(GetActivePlane(), my);
                int minX = iDragSelectionOrigX > wmX ? wmX : iDragSelectionOrigX,
                    minY = iDragSelectionOrigY > wmY ? wmY : iDragSelectionOrigY,
                    maxX = iDragSelectionOrigX > wmX ? iDragSelectionOrigX : wmX,
                    maxY = iDragSelectionOrigY > wmY ? iDragSelectionOrigY : wmY;
                GV->fntMyriad16->printf(q.v[2].x + 25, q.v[2].y + 1, HGETEXT_LEFT, "~l~%s: %d, %s: %d", 0,
                                        GETL(Lang_MinX), minX, GETL(Lang_MinY), minY);
                GV->fntMyriad16->printf(q.v[2].x + 24, q.v[2].y, HGETEXT_LEFT, "~w~%s: ~y~%d~w~, %s: ~y~%d", 0,
                                        GETL(Lang_MinX), minX, GETL(Lang_MinY), minY);

                GV->fntMyriad16->printf(q.v[2].x + 25, q.v[2].y + 21, HGETEXT_LEFT, "~l~%s: %d, %s: %d", 0,
                                        GETL(Lang_MaxX), maxX, GETL(Lang_MaxY), maxY);
                GV->fntMyriad16->printf(q.v[2].x + 24, q.v[2].y + 20, HGETEXT_LEFT, "~w~%s: ~y~%d~w~, %s: ~y~%d", 0,
                                        GETL(Lang_MaxX), maxX, GETL(Lang_MaxY), maxY);
            } else {
                int count = vObjectsHL.size();

                if (hge->Input_GetKeyState(HGEK_SHIFT)) {
                    for (auto obj : vObjectsPicked) {
                        if (std::find(vObjectsHL.begin(), vObjectsHL.end(), obj) == vObjectsHL.end())
                            ++count;
                        else --count;
                    }
                }

                GV->fntMyriad16->printf(x2 + 25, y2 + 1, HGETEXT_LEFT, "~l~%s: %d", 0,
                                        GETL(Lang_SelectedObjects), count);
                GV->fntMyriad16->printf(x2 + 24, y2, HGETEXT_LEFT, "~w~%s: ~y~%d", 0,
                                        GETL(Lang_SelectedObjects), count);
            }
        }
    }
    if (((iMode == EWW_MODE_OBJECT && iActiveTool == EWW_TOOL_MOVEOBJECT) ||
         (iMode == EWW_MODE_OBJECT && iActiveTool == EWW_TOOL_EDITOBJ && hEditObj->IsMovingObject()))
        && conMain->getWidgetAt(mx, my) == vPort->GetWidget()) {
        int diffX, diffY;
        if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
            diffX = GetUserDataFromObj(vObjectsPicked[0])->GetX() - vObjectsPicked[0]->GetParam(WWD::Param_LocationX);
            diffY = GetUserDataFromObj(vObjectsPicked[0])->GetY() - vObjectsPicked[0]->GetParam(WWD::Param_LocationY);
        } else if (iActiveTool == EWW_TOOL_EDITOBJ) {
            diffX = hEditObj->GetTempObj()->GetParam(WWD::Param_LocationX) - hEditObj->_iMoveInitX;
            diffY = hEditObj->GetTempObj()->GetParam(WWD::Param_LocationY) - hEditObj->_iMoveInitY;
        }
        GV->fntMyriad16->printf(mx + 26, my + 1, HGETEXT_LEFT, "~l~X: %+d", 0, diffX);
        GV->fntMyriad16->printf(mx + 26, my + 21, HGETEXT_LEFT, "~l~Y: %+d", 0, diffY);
        GV->fntMyriad16->printf(mx + 25, my, HGETEXT_LEFT, "~w~X: ~y~%+d", 0, diffX);
        GV->fntMyriad16->printf(mx + 25, my + 20, HGETEXT_LEFT, "~w~Y: ~y~%+d", 0, diffY);
    }
}
void State::EditingWW::HandleToolsaClick() {
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    if (toolsaAction == TOOL_OBJSA_PICKMINX) {
        toolsaMinX = Scr2WrdX(GetActivePlane(), mx);
        char label[200];
        sprintf(label, "~w~X1: ~y~%d~w~ Y1: ~y~%d~w~ X2: ~y~%d~w~ Y2: ~y~%d~l~",
                toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY);
        labtoolSelAreaValues->setCaption(label);
        labtoolSelAreaValues->adjustSize();
        toolsaAction = TOOL_OBJSA_NONE;
        buttoolSelAreaPickMinX->setEnabled(true);
    } else if (toolsaAction == TOOL_OBJSA_PICKMINY) {
        toolsaMinY = Scr2WrdY(GetActivePlane(), my);
        char label[200];
        sprintf(label, "~w~X1: ~y~%d~w~ Y1: ~y~%d~w~ X2: ~y~%d~w~ Y2: ~y~%d~l~",
                toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY);
        labtoolSelAreaValues->setCaption(label);
        labtoolSelAreaValues->adjustSize();
        toolsaAction = TOOL_OBJSA_NONE;
        buttoolSelAreaPickMinY->setEnabled(true);
    } else if (toolsaAction == TOOL_OBJSA_PICKMAXX) {
        toolsaMaxX = Scr2WrdX(GetActivePlane(), mx);
        char label[200];
        sprintf(label, "~w~X1: ~y~%d~w~ Y1: ~y~%d~w~ X2: ~y~%d~w~ Y2: ~y~%d~l~",
                toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY);
        labtoolSelAreaValues->setCaption(label);
        labtoolSelAreaValues->adjustSize();
        toolsaAction = TOOL_OBJSA_NONE;
        buttoolSelAreaPickMaxX->setEnabled(true);
    } else if (toolsaAction == TOOL_OBJSA_PICKMAXY) {
        toolsaMaxY = Scr2WrdY(GetActivePlane(), my);
        char label[200];
        sprintf(label, "~w~X1: ~y~%d~w~ Y1: ~y~%d~w~ X2: ~y~%d~w~ Y2: ~y~%d~l~",
                toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY);
        labtoolSelAreaValues->setCaption(label);
        labtoolSelAreaValues->adjustSize();
        toolsaAction = TOOL_OBJSA_NONE;
        buttoolSelAreaPickMaxY->setEnabled(true);
    }
}

bool State::EditingWW::ObjectThink(bool pbConsumed) {
    // Finish a brush gesture even when release happens over another widget.
    if (iActiveTool == EWW_TOOL_BRUSHOBJECT && bUndoStrokeActive && !hge->Input_GetKeyState(HGEK_LBUTTON)) {
        UndoEnd();
        bObjBrushDrawing = false;
    }
    if (iActiveTool == EWW_TOOL_EDITOBJ && hEditObj->Kill()) {
        bool bAddNext = hEditObj->IsAddingNext();
        int objectMoveRelX, objectMoveRelY;
        void *specialPtr = NULL;
        if (bAddNext) {
            objectMoveRelX = vObjectsPicked[0]->GetParam(WWD::Param_LocationX);
            objectMoveRelY = vObjectsPicked[0]->GetParam(WWD::Param_LocationY);
            specialPtr = hEditObj->GenerateNextObjectData();
        }
        std::vector<WWD::Object *> vOthers;
        if (hEditObj->ObjectSaved() && !bAddNext) vOthers = hEditObj->GetOtherObjects();

        int winX, winY;
        hEditObj->GetWindowPosition(winX, winY);
#ifdef WAPMAP_ENABLE_IMGUI
        const auto winSize = hEditObj->GetNativeSize();
#endif

        SetTool(EWW_TOOL_NONE);
        vObjectsPicked.insert(vObjectsPicked.end(), vOthers.begin(), vOthers.end());
        if (bAddNext) {
            UndoBeginObjectEdit("CreateObject");
            auto *newObj = new WWD::Object(vObjectsPicked[0]);
            GV->tempObjBeingCreated = newObj;
            newObj->SetParam(WWD::Param_LocationX, Scr2WrdX(GetActivePlane(), vPort->GetX() + vPort->GetWidth() / 2));
            newObj->SetParam(WWD::Param_LocationY, Scr2WrdY(GetActivePlane(), vPort->GetY() + vPort->GetHeight() / 2));
            GetActivePlane()->AddObjectAndCalcID(newObj);
            newObj->SetUserData(new cObjUserData(newObj));
            hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(newObj);
            vObjectsPicked.clear();
            vObjectsPicked.push_back(newObj);
            objContext->EmulateClickID(OBJMENU_EDIT);
            hEditObj->_iMoveInitX = objectMoveRelX;
            hEditObj->_iMoveInitY = objectMoveRelY;
            hEditObj->ApplyDataFromPrevObject(specialPtr);
            bEditObjDelete = true;
            hEditObj->SetWindowPosition(winX, winY);
#ifdef WAPMAP_ENABLE_IMGUI
            hEditObj->SetNativeSize(winSize);
#endif
        } else if (bEditObjDelete) {
            std::vector<WWD::Object*> tmp = vObjectsPicked;
            for (auto& object : tmp) {
                GetActivePlane()->DeleteObject(object);
            }
            UndoFinishObjectEdit(false);
            bEditObjDelete = false;
            GV->tempObjBeingCreated = 0;
        }
        vPort->MarkToRedraw();
    }

    if (iActiveTool == EWW_TOOL_EDITOBJ)
        hEditObj->Think(pbConsumed);

    if (pbConsumed) {
        return true;
    }

    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    if (iActiveTool == EWW_TOOL_ALIGNOBJ) {
        if (vPort->GetWidget()->isMouseOver() && !pbConsumed && hge->Input_KeyDown(HGEK_LBUTTON)) {
            int x = Scr2WrdX(GetActivePlane(), mx), y = Scr2WrdY(GetActivePlane(), my);
            std::vector<WWD::Object *> picked = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetObjectsByArea(
                    x, y, 1, 1);
            if (!picked.empty()) {
                WWD::Object *alignToObj = NULL;
                for (auto & object : vObjectsPicked)
                    if (object == picked[0]) {
                        alignToObj = picked[0];
                        break;
                    }
                if (alignToObj != 0) {
                    UndoBegin("AlignObjects");
                    UndoSnapshotObjects(GetActivePlane());
                    for (auto & object : vObjectsPicked) {
                        if (bObjectAlignAxis)
                            object->SetParam(WWD::Param_LocationY,
                                             alignToObj->GetParam(WWD::Param_LocationY));
                        else
                            object->SetParam(WWD::Param_LocationX,
                                             alignToObj->GetParam(WWD::Param_LocationX));
                        GetUserDataFromObj(object)->SyncToObj();
                    }
                    UndoEnd();
                    MarkUnsaved();
                    SetTool(EWW_TOOL_NONE);
                    vPort->MarkToRedraw();
                }
            }
        }
    } else if (iActiveTool == EWW_TOOL_OBJSELAREA) {
        if (toolsaAction == TOOL_OBJSA_PICKALL) {
            if (bDragSelection) {
                if (!hge->Input_GetKeyState(HGEK_LBUTTON)) {
                    int wmx = Scr2WrdX(GetActivePlane(), mx), wmy = Scr2WrdY(GetActivePlane(), my);
                    toolsaMinX = iDragSelectionOrigX > wmx ? wmx : iDragSelectionOrigX;
                    toolsaMinY = iDragSelectionOrigY > wmy ? wmy : iDragSelectionOrigY;
                    toolsaMaxX = iDragSelectionOrigX < wmx ? wmx : iDragSelectionOrigX;
                    toolsaMaxY = iDragSelectionOrigY < wmy ? wmy : iDragSelectionOrigY;
                    bDragSelection = false;
                    char label[200];
                    sprintf(label, "~w~X1: ~y~%d~w~ Y1: ~y~%d~w~ X2: ~y~%d~w~ Y2: ~y~%d~l~",
                            toolsaMinX, toolsaMinY, toolsaMaxX, toolsaMaxY);
                    labtoolSelAreaValues->setCaption(label);
                    labtoolSelAreaValues->adjustSize();
                    toolsaAction = TOOL_OBJSA_NONE;
                    buttoolSelAreaAll->setEnabled(true);
                }
            } else if (vPort->GetWidget()->isMouseOver() && !pbConsumed && hge->Input_GetKeyState(HGEK_LBUTTON)) {
                bDragSelection = true;
                iDragSelectionOrigX = Scr2WrdX(GetActivePlane(), mx);
                iDragSelectionOrigY = Scr2WrdY(GetActivePlane(), my);
            }
        } else if (vPort->GetWidget()->isMouseOver() && !pbConsumed && hge->Input_KeyDown(HGEK_LBUTTON)) {
            HandleToolsaClick();
        }
    } else if (iActiveTool == EWW_TOOL_BRUSHOBJECT) {
        if (vObjectsBrushCB.empty()) {
            SetTool(EWW_TOOL_NONE);
        } else {
            if (bObjBrushDrawing) {
                if (!hge->Input_GetKeyState(HGEK_LBUTTON)) {
                    bObjBrushDrawing = false;
                    if (bUndoStrokeActive) UndoEnd();
                } else {
                    float distance = DISTANCE(iobjbrLastDrawnX,
                                              iobjbrLastDrawnY,
                                              Scr2WrdX(GetActivePlane(), mx),
                                              Scr2WrdY(GetActivePlane(), my));
                    // float percDist = distance / sliobrDistance->getValue();
                    // if (percDist > 1) percDist = 1;
                    // CURSOR COLORING DEPENDING ON DISTANCE
                    // dwCursorColor = SETR(SETB(0xFF00FF00, int((1 - percDist) * 255)), int((1 - percDist) * 255));
                    if (distance > sliobrDistance->getValue()) {
                        iobjbrLastDrawnX = Scr2WrdX(GetActivePlane(), mx);
                        iobjbrLastDrawnY = Scr2WrdY(GetActivePlane(), my);

                        ObjectBrush(iobjbrLastDrawnX, iobjbrLastDrawnY);
                    }
                }
            }
            if (hge->Input_KeyDown(HGEK_LBUTTON)) {
                iobjbrLastDrawnX = Scr2WrdX(GetActivePlane(), mx);
                iobjbrLastDrawnY = Scr2WrdY(GetActivePlane(), my);
                ObjectBrush(iobjbrLastDrawnX, iobjbrLastDrawnY);
                bObjBrushDrawing = true;
            }
        }
    }
    return false;
}

void State::EditingWW::OpenObjectWindow(WWD::Object *obj, bool bMove) {
    if (obj != hStartingPosObj) {
        UndoBeginObjectEdit("ObjectProperties");
#ifdef WAPMAP_ENABLE_IMGUI
        if (WWD::GetMapObject(*hParser, *obj)) { // a WWD has a fixed set of fields, the common format doesn't
            GV->StateMgr->Push(new ObjectFields(this, obj, bMove));
            return;
        }
#endif
        GV->StateMgr->Push(new ObjProp(this, obj, bMove));
    }
}

WWD::Object *State::EditingWW::GetObjUnderWorldPos(int mx, int my) {
    return hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetObjectByWorldPosition(mx, my);
}

void State::EditingWW::ShowAndUpdateDuplicateMenu() {
#ifdef WAPMAP_ENABLE_IMGUI
    hwinDuplicate->Open();
#else
    winDuplicate->setVisible(1);
    tfdTimes->requestFocus();
#endif
}

Games::Game *State::EditingWW::GetGameScript() {
    return hParser ? GV->games.FindByWwdGame(hParser->GetGame()) : nullptr;
}

const Games::ObjectType *State::EditingWW::GetObjectType(WWD::Object *obj) {
    return Games::GetType(GetGameScript(), *obj);
}

Games::Context State::EditingWW::GetScriptContext(int x, int y) {
    Games::Context context;
    context.level = hParser->GetBaseLevel();
    auto *mainPlane = hParser->GetMainPlane();
    context.room.map = hParser->GetName();
    context.room.number = hParser->GetFormat() ? hParser->GetFormat()->GetRoom() : 0;
    context.room.width = mainPlane->GetPlaneWidth();
    context.room.height = mainPlane->GetPlaneHeight();
    context.x = x;
    context.y = y;
    context.planeWidth = GetActivePlane()->GetPlaneWidthPx();
    context.planeHeight = GetActivePlane()->GetPlaneHeightPx();
    if (hSndBank->getNumberOfElements() > 0) context.firstSound = hSndBank->getElementAt(0);
    context.hasImageSet = [this](const std::string &name) { return SprBank->GetAssetByID(name.c_str()) != nullptr; };
    context.hasSound = [this](const std::string &name) { return hSndBank->GetAssetByID(name.c_str()) != nullptr; };
    context.imageSets = [this] { return SprBank->GetNames(); };
    context.images = [this](const std::string &name) {
        std::vector<int> result;
        if (auto *set = SprBank->GetAssetByID(name.c_str()))
            for (int i = 0; i < set->GetSpritesCount(); ++i) result.push_back(set->GetIMGByIterator(i)->GetID());
        return result;
    };
    context.imageWidth = [this](const std::string &name, int id) {
        auto *sprite = SprBank->GetSprite(name.c_str(), id);
        return sprite ? static_cast<int>(sprite->GetWidth()) : 0;
    };
    context.sameLook = [this](const std::string &first, const std::string &second) { return SprBank->HaveSameLook(first, second); };
    context.text = Games::GetText;
    context.logics = [this] { return hDataCtrl->GetLogics(); };
    context.object = [this](int id) -> std::optional<Games::Object> {
        auto *plane = hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); object->GetParam(WWD::Param_ID) == id)
                return Games::ToScriptAsDrawn(*object);
        return {};
    };
    context.find = [this](const std::function<bool(const std::string &, const std::string &)> &accepts) {
        std::vector<Games::Object> result;
        auto *plane = hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); object != hStartingPosObj && accepts(object->GetLogic(), object->GetImageSet()))
                result.push_back(Games::ToScriptAsDrawn(*object));
        return result;
    };
    context.tile = [this](int x, int y) -> std::optional<Games::Tile> {
        auto *plane = hParser->GetMainPlane();
        if (x < 0 || y < 0 || !plane->GetTileWidth() || !plane->GetTileHeight()) return {};
        auto *tile = plane->GetTile(x / plane->GetTileWidth(), y / plane->GetTileHeight());
        if (!tile || tile->IsInvisible() || tile->IsFilled()) return {};
        auto *attributes = hParser->GetTileAttribs(tile->GetID());
        const auto summary = attributes ? attributes->getAttribSummary() : std::vector<WWD::TILE_ATTRIB>();
        return Games::Tile{tile->GetID(), summary.empty() ? 0 : static_cast<int>(summary.front())};
    };
    context.objects = [this](const std::string &logic) {
        std::vector<Games::Object> result;
        auto *plane = hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); logic == object->GetLogic())
                result.push_back(Games::ToScriptAsDrawn(*object));
        return result;
    };
    return context;
}

std::string State::EditingWW::GetObjectLabel(WWD::Object *object) {
    auto *game = GetGameScript();
    return game ? Games::GetText(game->GetObjectLabel(Games::ToScript(*object))) : object->GetLogic();
}

bool State::EditingWW::IsEditableObject(WWD::Object *obj, ObjEdit::cObjEdit **hEdit) {
    auto *game = GetGameScript();
    if (!game || !game->HasEditor(Games::ToScript(*obj))) return false;
    if (hEdit) *hEdit = new ObjEdit::cEditObjScript(obj, this, *game);
    return true;
}

void State::EditingWW::OpenObjectEdit(WWD::Object *obj) {
    if (IsEditableObject(obj, &hEditObj)) {
        GV->Console->Printf("~w~Opening EasyEdit tool for object #~y~%d ~w~(~y~%s~w~).", obj->GetParam(WWD::Param_ID),
                            obj->GetLogic());
        SetTool(EWW_TOOL_EDITOBJ);
    } else {
        GV->Console->Printf("~r~Tried to open EasyEdit tool for object #~y~%d ~w~(~y~%s~w~), which is not editable.",
                            obj->GetParam(WWD::Param_ID), obj->GetLogic());
    }
}

void State::EditingWW::CreateObjectWithEasyEdit(gcn::Widget *widg) {
    const auto *button = hmbObject->GetGameButton(widg);
    auto *game = button ? GV->games.Find(button->game) : nullptr;
    if (!game) return;

    int x = vPort->GetX() + vPort->GetWidth() / 2, y = vPort->GetY() + vPort->GetHeight() / 2;
    if (hmbObject->IsAddingFromMenu()) {
        x = contextX;
        y = contextY;
    }
    const auto created = game->CreateObject(button->item, GetScriptContext(Scr2WrdX(GetActivePlane(), x),
                                                                          Scr2WrdY(GetActivePlane(), y)));
    if (!created) return; // the reason is in the console

    auto *obj = new WWD::Object();
    Games::FromScript(created->object, *obj);
    GV->tempObjBeingCreated = obj;
    UndoBeginObjectEdit("CreateObject");
    GetActivePlane()->AddObjectAndCalcID(obj);
    obj->SetUserData(new cObjUserData(obj));
    hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(obj);
    vObjectsPicked.clear();
    vObjectsPicked.push_back(obj);
    if (created->openEditor) {
        objContext->EmulateClickID(OBJMENU_EDIT);
    } else {
        SetTool(EWW_TOOL_MOVEOBJECT);
        iMoveRelX = obj->GetParam(WWD::Param_LocationX);
        iMoveRelY = obj->GetParam(WWD::Param_LocationY);
        MoveMouseToWorld(GetActivePlane(), iMoveRelX, iMoveRelY);
    }
    bEditObjDelete = true;
    vPort->MarkToRedraw();
}

void State::EditingWW::CreateOwnObject(size_t index) {
    const auto &objects = MDI->GetActiveDoc()->vOwnObjects;
    if (index >= objects.size() || iActiveTool != EWW_TOOL_NONE) return;
    const auto &own = objects[index];

    int x = vPort->GetX() + vPort->GetWidth() / 2, y = vPort->GetY() + vPort->GetHeight() / 2;
    if (hmbObject->IsAddingFromMenu()) {
        x = contextX;
        y = contextY;
    }
    auto *obj = new WWD::Object();
    Games::FromScript(own.object, *obj);
    GV->tempObjBeingCreated = obj;
    UndoBeginObjectEdit("CreateObject");
    GetActivePlane()->AddObjectAndCalcID(obj);
    if (auto properties = nlohmann::json::parse(own.properties, nullptr, false); properties.is_object())
        if (auto object = WWD::GetMapObject(*hParser, *obj)) {
            object->properties = std::move(properties);
            WWD::SetMapObject(*hParser, *obj, *object);
        }
    obj->SetUserData(new cObjUserData(obj));
    GetUserDataFromObj(obj)->SetPos(Scr2WrdX(GetActivePlane(), x), Scr2WrdY(GetActivePlane(), y));
    vObjectsPicked = {obj};
    UpdateMovedObjectWithRects(vObjectsPicked, false);
    SetTool(EWW_TOOL_MOVEOBJECT);
    bPlacingOwnObject = true;
    iMoveRelX = obj->GetParam(WWD::Param_LocationX);
    iMoveRelY = obj->GetParam(WWD::Param_LocationY);
    MoveMouseToWorld(GetActivePlane(), iMoveRelX, iMoveRelY);
    bEditObjDelete = true;
    vPort->MarkToRedraw();
}

bool State::EditingWW::AreObjectSpecificOptionsAvailable(WWD::Object *obj, SHR::Context **conMod) {
    const auto *type = GetObjectType(obj);
    SHR::Context *context = !type ? nullptr
                            : type->Is("warp") && GetWarpDestination(obj) ? advcon_Warp
                            : type->Is("container") ? advcon_Container : nullptr;
    if (context && conMod) *conMod = context;
    return context != nullptr;
}

void State::EditingWW::UpdateSearchResults() {
    vObjSearchResults.clear();
    if (szObjSearchBuffer == NULL || strlen(szObjSearchBuffer) == 0) {
        winSearchObj->setHeight(155);
        labObjSearchResults->setVisible(false);
        butObjSearchSelectAll->setVisible(false);
        sliSearchObj->setVisible(false);
        return;
    }
    int selectedTerm = ddObjSearchTerm->getSelected();
    if (selectedTerm == 4) { // if searching by ID
        cbObjSearchCaseSensitive->setEnabled(false);
        if (szObjSearchBuffer[0] >= 0x30 && szObjSearchBuffer[0] <= 0x39) {
            int comp = std::stoi(szObjSearchBuffer);
            /* looping cause there is nothing that prevents more than one object to have the same ID. */
            for (int i = 0; i < GetActivePlane()->GetObjectsCount(); i++) {
                int id = GetActivePlane()->GetObjectByIterator(i)->GetParam(WWD::Param_ID);
                
                if (comp == id) vObjSearchResults.emplace_back(i, id);
            }
        }
    }
    else {
        cbObjSearchCaseSensitive->setEnabled(true);
        char *comp2 = szObjSearchBuffer;
        if (!cbObjSearchCaseSensitive->isSelected()) comp2 = SHR::ToLower(szObjSearchBuffer);
        for (int i = 0; i < GetActivePlane()->GetObjectsCount(); i++) {
            const char *comp = NULL;
            if (selectedTerm == 1) comp = GetActivePlane()->GetObjectByIterator(i)->GetLogic();
            else if (selectedTerm == 2) comp = GetActivePlane()->GetObjectByIterator(i)->GetImageSet();
            else if (selectedTerm == 3) comp = GetActivePlane()->GetObjectByIterator(i)->GetAnim();
            else comp = GetActivePlane()->GetObjectByIterator(i)->GetName();

            if (!cbObjSearchCaseSensitive->isSelected())
                comp = (const char *) SHR::ToLower(comp);

            if (strstr(comp, comp2) != NULL) {
                vObjSearchResults.emplace_back(i, GetActivePlane()->GetObjectByIterator(i)->GetParam(WWD::Param_ID));

                if (!cbObjSearchCaseSensitive->isSelected())
                    delete[](char *) comp;
            }
        }
        if (!cbObjSearchCaseSensitive->isSelected()) delete[] comp2;
    }
    sliSearchObj->setValue(0);
    UpdateSearchResultsWindow();
}

void State::EditingWW::UpdateSearchResultsWindow() {
    int normalHeight = int(130 + vObjSearchResults.size() * 140);
    sliSearchObj->setVisible(normalHeight > 550);
    sliSearchObj->setScaleEnd(vObjSearchResults.size() * 140 - sliSearchObj->getHeight() + 3);
    sliSearchObj->adjustMarkerLength();
    if (sliSearchObj->getValue() > sliSearchObj->getScaleEnd()) {
        sliSearchObj->setValue(sliSearchObj->getScaleEnd());
    }
    int winHeight = std::min(normalHeight, 550);
    winHeight = std::max(winHeight, 155);
    winSearchObj->setHeight(winHeight);
    if (vObjSearchResults.empty()) {
        labObjSearchResults->setCaption(GETL2S("ObjectSearch", "NoResults"));
    } else {
        char tmp[128];
        sprintf(tmp, "%s: ~y~%zu~l~", GETL2S("ObjectSearch", "FoundResults"), vObjSearchResults.size());
        labObjSearchResults->setCaption(tmp);
    }
    butObjSearchSelectAll->setVisible(!vObjSearchResults.empty());
    labObjSearchResults->adjustSize();
    labObjSearchResults->setVisible(true);
}

bool State::EditingWW::UpdateMovedObjectWithRects(std::vector<WWD::Object *>& vector, bool prompt) {
    auto *game = GetGameScript();
    const auto isSet = [](const WWD::Rect &r) { return r.x1 != 0 || r.y1 != 0 || r.x2 != 0 || r.y2 != 0; };
    const auto getArea = [](WWD::Object *object, bool attackRect) {
        return attackRect ? object->GetAttackRect()
                          : WWD::Rect(object->GetParam(WWD::Param_MinX), object->GetParam(WWD::Param_MinY),
                                      object->GetParam(WWD::Param_MaxX), object->GetParam(WWD::Param_MaxY));
    };
    std::vector<Games::MovedArea> areas(vector.size());
    if (game)
        for (size_t i = 0; i < vector.size(); ++i) areas[i] = game->GetMovedArea(Games::ToScript(*vector[i]));

    bool reCalculate = !prompt;
    if (prompt) {
        for (size_t i = 0; i < vector.size(); ++i) {
            if (areas[i].mode == Games::MovedArea::Ask && isSet(getArea(vector[i], areas[i].attackRect))) {
                switch (State::MessageBox(PRODUCT_NAME, GETL2S("Various", "MsgRecalcMinMaxXY"),
                                      ST_DIALOG_ICON_QUESTION, ST_DIALOG_BUT_YESNOCANCEL)) {
                    case RETURN_YES:
                        reCalculate = true;
                    break;
                    case RETURN_CANCEL:
                        for (auto obj : vector) {
                            GetUserDataFromObj(obj)->SyncToObj();
                        }
                        return false;
                }
                break;
            }
        }
    }
    for (size_t i = 0; i < vector.size(); ++i) {
        auto *obj = vector[i];
        if (reCalculate || areas[i].mode == Games::MovedArea::Always) {
            const int diffX = obj->GetX() - obj->GetParam(WWD::Param_LocationX),
                diffY = obj->GetY() - obj->GetParam(WWD::Param_LocationY);
            auto area = getArea(obj, areas[i].attackRect);
            // 0 means that there is no limit on that side
            if (area.x1 != 0) area.x1 += diffX;
            if (area.y1 != 0) area.y1 += diffY;
            if (area.x2 != 0) area.x2 += diffX;
            if (area.y2 != 0) area.y2 += diffY;
            if (areas[i].attackRect) {
                obj->SetAttackRect(area);
            } else {
                obj->SetParam(WWD::Param_MinX, area.x1);
                obj->SetParam(WWD::Param_MinY, area.y1);
                obj->SetParam(WWD::Param_MaxX, area.x2);
                obj->SetParam(WWD::Param_MaxY, area.y2);
            }
        }
        obj->SetParam(WWD::Param_LocationX, obj->GetX());
        obj->SetParam(WWD::Param_LocationY, obj->GetY());
        int flags = obj->GetDrawFlags() & (WWD::Flag_dr_NoDraw | WWD::Flag_dr_Flash);
        if (obj->GetFlipX()) flags |= WWD::Flag_dr_Mirror;
        if (obj->GetFlipY()) flags |= WWD::Flag_dr_Invert;
        obj->SetDrawFlags((WWD::OBJ_DRAW_FLAGS)flags);
        hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(obj);
        if (obj == hStartingPosObj) {
            hParser->SetStartX(obj->GetX());
            hParser->SetStartY(obj->GetY());
        }
    }
    return true;
}

void State::EditingWW::ObjectBrush(int x, int y) {
    UndoBeginStroke("ObjectBrush");
    UndoSnapshotObjects(GetActivePlane());
    std::vector<WWD::Object*> createdObjects;
    int scatterX = atoi(tfobrDispX->getText().c_str()),
        scatterY = atoi(tfobrDispY->getText().c_str());
    int scatVX, scatVY;
    for (int i = 0; i < vObjectsBrushCB.size(); i++) {
        if (i == 0 || cbobrApplyScatterSeparately->isSelected()) {
            scatVX = hge->Random_Int(-scatterX, scatterX);
            scatVY = hge->Random_Int(-scatterY, scatterY);
        }
        auto *obj = new WWD::Object(vObjectsBrushCB[i]);
        obj->SetUserData(new cObjUserData(obj));
        int diffX = vObjectsBrushCB[i]->GetParam(WWD::Param_LocationX)
                  - vObjectsBrushCB[0]->GetParam(WWD::Param_LocationX),
            diffY = vObjectsBrushCB[i]->GetParam(WWD::Param_LocationY)
                  - vObjectsBrushCB[0]->GetParam(WWD::Param_LocationY);
        GetUserDataFromObj(obj)->SetPos(x + diffX + scatVX,
                                        y + diffY + scatVY);
        GetActivePlane()->AddObjectAndCalcID(obj);
        createdObjects.push_back(obj);
    }

    if (cbobrUpdateRects->isSelected()) {
        UpdateMovedObjectWithRects(createdObjects, false);
    } else {
        for (auto & obj : createdObjects) {
            obj->SetParam(WWD::Param_LocationX, obj->GetX());
            obj->SetParam(WWD::Param_LocationY, obj->GetY());
            hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(obj);
        }
    }

    MarkUnsaved();
    vPort->MarkToRedraw();
}

void State::EditingWW::OnResize() {
    if (!bMaximized) {
        GV->iScreenW = hge->System_GetState(HGE_SCREENWIDTH);
        GV->iScreenH = hge->System_GetState(HGE_SCREENHEIGHT);
    }
    FixInterfacePositions();
}

void State::EditingWW::FlipObjects(std::vector<WWD::Object *>& objects, bool horizontally, bool vertically) {
    if (objects.size() < 2 || (!horizontally && !vertically)) return;
    UndoBegin("FlipObjects");
    UndoSnapshotObjects(GetActivePlane());
    int minX = objects[0]->GetX(), minY = objects[0]->GetY(), maxX = minX, maxY = minY;

    for (int i = 1; i < objects.size(); ++i) {
        if (objects[i]->GetX() > maxX) maxX = objects[i]->GetX();
        else if (objects[i]->GetX() < minX) minX = objects[i]->GetX();

        if (objects[i]->GetY() > maxY) maxY = objects[i]->GetY();
        else if (objects[i]->GetY() < minY) minY = objects[i]->GetY();
    }

    int x = minX + maxX, y = minY + maxY;

    for (WWD::Object *object : objects) {
        if (horizontally) GetUserDataFromObj(object)->SetX(x - object->GetX());
        if (vertically) GetUserDataFromObj(object)->SetY(y - object->GetY());
    }

    if (UpdateMovedObjectWithRects(objects, true)) {
        MarkUnsaved();
        vPort->MarkToRedraw();
    }
    UndoEnd();
}

void State::EditingWW::MirrorObjects(std::vector<WWD::Object *>& objects, bool horizontally, bool vertically)
{
    if (!horizontally && !vertically) return;
    UndoBegin("MirrorObjects");
    UndoSnapshotObjects(GetActivePlane());

    for (auto & object : objects) {
        bool flipX = horizontally == !(object->GetFlipX()),
             flipY = vertically == !(object->GetFlipY());
        object->SetFlip(flipX, flipY);
        int flags = object->GetDrawFlags() & (WWD::Flag_dr_NoDraw | WWD::Flag_dr_Flash);
        if (object->GetFlipX()) flags |= WWD::Flag_dr_Mirror;
        if (object->GetFlipY()) flags |= WWD::Flag_dr_Invert;
        object->SetDrawFlags((WWD::OBJ_DRAW_FLAGS)flags);
    }

    vPort->MarkToRedraw();
    MarkUnsaved();
    UndoEnd();
}
