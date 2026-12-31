#include "../editing_ww.h"
#include "../../langID.h"
#include "../../cObjectUserData.h"
#include "../../../shared/gcnWidgets/wComboButton.h"
#include "../../../shared/gcnWidgets/wTextBox.h"
#include "../../../shared/gcnWidgets/wTextField.h"
#include "guichan/focushandler.hpp"
#include "../../databanks/tiles.h"
#include "../../windows/tilePicker.h"
#include "../../windows/brushPicker.h"

extern HGE *hge;

void State::EditingWW::HandleHotkeys() {
    if (!GV->StateMgr->IsAppFocused()) return;
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    bool bFocus = vPort->GetWidget()->isFocused();
    bool bCtrl = hge->Input_GetKeyState(HGEK_CTRL),
        bShift = hge->Input_GetKeyState(HGEK_SHIFT),
        bAlt = hge->Input_GetKeyState(HGEK_ALT);
    if (hge->Input_KeyDown(HGEK_Z)) bZPressedWithCtrl = bCtrl;
    // Undoing works also after a click on a toolbar or in a window, just not while a text is edited.
    auto *focused = conMain->_getFocusHandler()->getFocused();
    const bool bTyping = dynamic_cast<SHR::TextField *>(focused) || dynamic_cast<SHR::TextBox *>(focused);
    if (!bTyping && bCtrl && !bAlt &&
        (hge->Input_KeyDown(HGEK_Z) || hge->Input_KeyDown(HGEK_Y))) {
        if (bShift || hge->Input_KeyDown(HGEK_Y)) PerformRedo();
        else PerformUndo();
    } else if (bCtrl && !bAlt && hge->Input_KeyDown(HGEK_S)) {
        if (!MDI->GetActiveDoc()) return;
        if (bShift) SaveAs();
        else MDI->SaveCurrent();
    } else if (bCtrl && !bAlt && hge->Input_KeyDown(HGEK_N)) {
        hwinNewMap->Open();
    } else if (bCtrl && !bAlt && hge->Input_KeyDown(HGEK_O)) {
        OpenDocuments();
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_A)) {
        if (iMode == EWW_MODE_TILE) {
            iTileSelectX1 = iTileSelectY1 = 0;
            iTileSelectX2 = GetActivePlane()->GetPlaneWidth() - 1;
            iTileSelectY2 = GetActivePlane()->GetPlaneHeight() - 1;
            vPort->MarkToRedraw();
        } else if (iMode == EWW_MODE_OBJECT) {
            vObjectsPicked = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetObjectsByArea(0, 0,
                                                                                                    GetActivePlane()->GetPlaneWidthPx(),
                                                                                                    GetActivePlane()->GetPlaneHeightPx());
        }
    } else if (iMode == EWW_MODE_OBJECT && vObjectsPicked.size() > 0 && iActiveTool == EWW_TOOL_NONE &&
               (hge->Input_KeyDown(HGEK_PGUP) || hge->Input_KeyDown(HGEK_PGDN))) {
        int id = (hge->Input_KeyDown(HGEK_PGUP) ? OBJMENU_ZC_INC : OBJMENU_ZC_DEC);
        if (bShift)
            id += 2;
        else if (bCtrl)
            id += 1;
        objZCoordContext->EmulateClickID(id);
    } else if (iMode == EWW_MODE_OBJECT && bCtrl && hge->Input_KeyDown(HGEK_F) &&
               hmbObject->butIconSearchObject->isLocallyEnabled()) {
        hmbObject->butIconSearchObject->simulatePress();
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_X) &&
               vObjectsPicked.size() != 0 && iMode == EWW_MODE_OBJECT) {
        objContext->EmulateClickID(OBJMENU_CUT);
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_C) &&
               vObjectsPicked.size() != 0 && iMode == EWW_MODE_OBJECT) {
        objContext->EmulateClickID(OBJMENU_COPY);
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_C) && iMode == EWW_MODE_TILE &&
               iTileSelectX1 != -1 && iTileSelectX2 != -1 && iTileSelectY1 != -1 && iTileSelectY2 != -1) {
        tilContext->EmulateClickID(TILMENU_COPY);
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_X) && iMode == EWW_MODE_TILE &&
               iTileSelectX1 != -1 && iTileSelectX2 != -1 && iTileSelectY1 != -1 && iTileSelectY2 != -1) {
        tilContext->EmulateClickID(TILMENU_CUT);
    } else if (bFocus && iMode == EWW_MODE_TILE && iCurTileCbE != CLIPBOARD_IS_EMPTY &&
               ((bCtrl && hge->Input_KeyDown(HGEK_V)) ||
                (bFocus && bAlt && hge->Input_KeyDown(HGEK_LBUTTON)))) {
        float mx, my;
        hge->Input_GetMousePos(&mx, &my);
        contextX = mx;
        contextY = my;
        tilContext->EmulateClickID(TILMENU_PASTE);
    } else if (bFocus && iMode == EWW_MODE_TILE && hge->Input_KeyDown(HGEK_DELETE) &&
               iTileSelectX1 != -1 && iTileSelectX2 != -1 && iTileSelectY1 != -1 && iTileSelectY2 != -1) {
        tilContext->EmulateClickID(TILMENU_DELETE);
    } else if (bFocus && iActiveTool == EWW_TOOL_NONE && hge->Input_KeyDown(HGEK_DELETE) && vObjectsPicked.size() != 0) {
        objContext->EmulateClickID(OBJMENU_DELETE);
    } else if (bFocus && iMode == EWW_MODE_OBJECT && !bCtrl && !bAlt && hge->Input_KeyDown(HGEK_L) && vObjectsPicked.size() == 1 &&
               (iActiveTool == EWW_TOOL_LINKOBJ || (iActiveTool == EWW_TOOL_NONE && CanBeLinked(vObjectsPicked[0])))) {
        SetTool(iActiveTool == EWW_TOOL_NONE ? EWW_TOOL_LINKOBJ : EWW_TOOL_NONE);
    } else if (bCtrl && bAlt && hge->Input_KeyDown(HGEK_P)) {

    } else if (bFocus && iMode == EWW_MODE_TILE && iActiveTool == EWW_TOOL_BRUSH && hge->Input_KeyDown(HGEK_DELETE) && structurePicked) {
        DeletePickedStructure();
    } else if (iMode == EWW_MODE_TILE && !bTyping &&
               (iActiveTool == EWW_TOOL_BRUSH || iActiveTool == EWW_TOOL_PENCIL || iActiveTool == EWW_TOOL_FILL || iActiveTool == EWW_TOOL_PIPETTE)) {
        auto *dd = MDI->GetActiveDoc();
        if (hge->Input_KeyDown(HGEK_E)) {
            SetTool(EWW_TOOL_PENCIL);
            dd->iTilePicked[dd->iTileSlot] = EWW_TILE_ERASE;
            vPort->MarkToRedraw();
        }
        else if (hge->Input_KeyDown(HGEK_L)) {
            if (iActiveTool != EWW_TOOL_PENCIL)
                SetTool(EWW_TOOL_PENCIL);
            iTileDrawMode = EWW_DRAW_LINE;
            hwinTilePicker->Rebuild();
            vPort->MarkToRedraw();
        }
        else if (hge->Input_KeyDown(HGEK_R)) {
            if (iActiveTool != EWW_TOOL_PENCIL)
                SetTool(EWW_TOOL_PENCIL);
            iTileDrawMode = EWW_DRAW_RECT;
            hwinTilePicker->Rebuild();
            vPort->MarkToRedraw();
        }
        else if (hge->Input_KeyDown(HGEK_C)) {
            if (iActiveTool != EWW_TOOL_PENCIL)
                SetTool(EWW_TOOL_PENCIL);
            iTileDrawMode = EWW_DRAW_ELLIPSE;
            hwinTilePicker->Rebuild();
            vPort->MarkToRedraw();
        }
        else if (!bCtrl && hge->Input_KeyDown(HGEK_S)) {
            if (iActiveTool != EWW_TOOL_PENCIL)
                SetTool(EWW_TOOL_PENCIL);
            iTileDrawMode = EWW_DRAW_SPRAY;
            hwinTilePicker->Rebuild();
            vPort->MarkToRedraw();
        }
        else if (hge->Input_KeyDown(HGEK_P)) {
            int tool = iActiveTool != EWW_TOOL_PIPETTE ? EWW_TOOL_PIPETTE : EWW_TOOL_PENCIL;
            SetTool(tool);
            vPort->MarkToRedraw();
        }
        else if (hge->Input_KeyDown(HGEK_F)) {
            SetTool(EWW_TOOL_FILL);
            vPort->MarkToRedraw();
        }
        else if (hge->Input_KeyDown(HGEK_B)) {
            SetTool(EWW_TOOL_BRUSH);
            vPort->MarkToRedraw();
        }
        
        bool bNewTileSlot = 0;
        if (hge->Input_KeyDown(HGEK_1)) {
            dd->iTileSlot = 0;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_2)) {
            dd->iTileSlot = 1;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_3)) {
            dd->iTileSlot = 2;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_4)) {
            dd->iTileSlot = 3;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_5)) {
            dd->iTileSlot = 4;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_6)) {
            dd->iTileSlot = 5;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_7)) {
            dd->iTileSlot = 6;
            bNewTileSlot = 1;
        } else if (hge->Input_KeyDown(HGEK_8)) {
            dd->iTileSlot = 7;
            bNewTileSlot = 1;
        }
        if (bNewTileSlot) {
            if (iActiveTool != EWW_TOOL_BRUSH) {
                vTileGhosting.clear();
                vPort->MarkToRedraw();
            } else {
                SetTool(EWW_TOOL_PENCIL);
            }
        }

        auto *brushSet = iActiveTool == EWW_TOOL_BRUSH ? hTileset->GetSet(GetActivePlane()->GetImageSet(0)) : NULL;
        int iOldP = brushSet ? brushSet->GetPickedBrushIndex() : dd->iTilePicked[dd->iTileSlot];
        if (hge->Input_KeyDown(HGEK_ADD)) {
            auto *set = hTileset->GetSet(GetActivePlane()->GetImageSet(0));
            if (!set) return;
            if ((iActiveTool == EWW_TOOL_PENCIL || iActiveTool == EWW_TOOL_FILL)) {
                if (iOldP + 1 >= set->GetTilesCount())
                    dd->iTilePicked[dd->iTileSlot] = set->GetTilesCount() - 1;
                else if (iOldP < EWW_TILE_ERASE || iOldP == EWW_TILE_NONE)
                    dd->iTilePicked[dd->iTileSlot] = EWW_TILE_ERASE;
                else if (iOldP == EWW_TILE_ERASE)
                    dd->iTilePicked[dd->iTileSlot] = EWW_TILE_FILL;
                else if (iOldP == EWW_TILE_FILL)
                    dd->iTilePicked[dd->iTileSlot] = 0;
                else
                    dd->iTilePicked[dd->iTileSlot]++;
                vPort->MarkToRedraw();
            } else if (iActiveTool == EWW_TOOL_BRUSH && iOldP + 1 < set->GetBrushesCount()) {
                hwinBrushPicker->Pick(set, iOldP + 1);
            }
        } else if (hge->Input_KeyDown(HGEK_SUBTRACT)) {
            auto *set = hTileset->GetSet(GetActivePlane()->GetImageSet(0));
            if (!set) return;
            if (iActiveTool == EWW_TOOL_PENCIL || iActiveTool == EWW_TOOL_FILL) {
                if (iOldP >= set->GetTilesCount())
                    dd->iTilePicked[dd->iTileSlot] = set->GetTilesCount() - 1;
                else if (iOldP > 0)
                    dd->iTilePicked[dd->iTileSlot]--;
                else if (iOldP == 0)
                    dd->iTilePicked[dd->iTileSlot] = EWW_TILE_FILL;
                else
                    dd->iTilePicked[dd->iTileSlot] = EWW_TILE_ERASE;
                vPort->MarkToRedraw();
            } else if (iActiveTool == EWW_TOOL_BRUSH && iOldP > 0) {
                hwinBrushPicker->Pick(set, iOldP - 1);
            }
        }
    } else if (iMode == EWW_MODE_OBJECT && !vObjectsPicked.empty() &&
               vPort->GetWidget()->isFocused() && iActiveTool == EWW_TOOL_NONE &&
               (bCtrl || bShift || bAlt) &&
               (hge->Input_KeyDown(HGEK_LEFT) || hge->Input_KeyDown(HGEK_RIGHT) || hge->Input_KeyDown(HGEK_UP) ||
                hge->Input_KeyDown(HGEK_DOWN))) {
        int moveResX = 0, moveResY = 0;
        int moveRes = bCtrl ? 1 : bShift? 10 : bAlt ? 64 : 0;

        if (hge->Input_KeyDown(HGEK_LEFT)) moveResX = -moveRes;
        else if (hge->Input_KeyDown(HGEK_RIGHT)) moveResX = moveRes;
        else if (hge->Input_KeyDown(HGEK_UP)) moveResY = -moveRes;
        else if (hge->Input_KeyDown(HGEK_DOWN)) moveResY = moveRes;

        UndoBegin("MoveObjects");
        UndoSnapshotObjects(GetActivePlane());

        for (auto & object : vObjectsPicked) {
            int posX = object->GetParam(WWD::Param_LocationX),
                posY = object->GetParam(WWD::Param_LocationY);
            posX += moveResX;
            posY += moveResY;
            if (posX < 0 || posY < 0 || posX >= GetActivePlane()->GetPlaneWidthPx() ||
                posY >= GetActivePlane()->GetPlaneHeightPx())
                continue;
            object->SetParam(WWD::Param_LocationX, posX);
            object->SetParam(WWD::Param_LocationY, posY);
            GetUserDataFromObj(object)->SyncToObj();
            if (object == hStartingPosObj) {
                hParser->SetStartX(posX);
                hParser->SetStartY(posY);
            }
        }
        vPort->MarkToRedraw();
        UndoEnd();
        MarkUnsaved();
    } else if (bFocus && hge->Input_KeyDown(HGEK_HOME)) {
        NavigateToStartLocation(true);
    } else if (bFocus && hParser && hge->Input_KeyDown(HGEK_END)) {
        NavigateToEndLocation();
    } else if (bFocus && hParser && hge->Input_KeyDown(HGEK_BACKSPACE)) {
        NavigateInHistory(!bShift);
    } else if (bCtrl && hge->Input_KeyDown(HGEK_M)) {
        cbutActiveMode->setSelectedEntryID(!cbutActiveMode->getSelectedEntryID(), 1);
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_G)) {
        hPlaneData[GetActivePlaneID()]->bDrawGrid = !hPlaneData[GetActivePlaneID()]->bDrawGrid;
        vPort->MarkToRedraw();
    } else if (bFocus && bCtrl && hge->Input_KeyDown(HGEK_B)) {
        hPlaneData[GetActivePlaneID()]->bDrawBoundary = !hPlaneData[GetActivePlaneID()]->bDrawBoundary;
        vPort->MarkToRedraw();
    } else if (bFocus && iMode == EWW_MODE_OBJECT && vObjectsPicked.size() == 1) {
        if (hge->Input_KeyDown(HGEK_C)) {
            auto* ud = GetUserDataFromObj(vObjectsPicked[0]);
            NavigateToPoint(ud->GetX(), ud->GetY());
        } else if (hge->Input_KeyDown(HGEK_P)) {
            OpenObjectWindow(vObjectsPicked[0]);
        } else if (hge->Input_KeyDown(HGEK_E)) {
            if (IsEditableObject(vObjectsPicked[0], NULL)) {
                OpenObjectEdit(vObjectsPicked[0]);
            }
        }
    } else if (hge->Input_KeyDown(HGEK_ESCAPE)) {
        if (iActiveTool == EWW_TOOL_MEASURE || iActiveTool == EWW_TOOL_BRUSHOBJECT) {
            SetTool(EWW_TOOL_NONE);
        }
    }
}
