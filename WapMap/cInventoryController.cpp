#include "cInventoryController.h"

#include "states/editing_ww.h"
#include "globals.h"
#include "../shared/gcnWidgets/wInventory.h"
#include "databanks/imageSets.h"

cInventoryController::cInventoryController() {
    SetClipboardEmpty();

    fAnimTimer = 0;
    iAnimFrame = 0;
}

cInventoryController::~cInventoryController() {

}

cInventoryItem cInventoryController::GetItemByID(int id) {
    for (const auto &item : vItems)
        if (item.id == id) return {item.imageSet, item.id};
    return cInventoryItem("", -1);
}

void cInventoryController::SetItemInClipboard(cInventoryItem it, int offx, int offy) {
    hClipboard = it;
    iDragOffX = offx;
    iDragOffY = offy;
}

cInventoryItem cInventoryController::GetItemInClipboard() {
    return hClipboard;
}

void cInventoryController::SetClipboardEmpty() {
    hClipboard = cInventoryItem("", -1);
}

bool cInventoryController::IsClipboardEmpty() {
    if (GetInventoryItemID(hClipboard) == -1)
        return true;
    return false;
}

void cInventoryController::MapSwitch() {
    auto *game = GV->editState->GetGameScript();
    vItems = game ? game->GetItems(GV->editState->hParser->GetBaseLevel()) : std::vector<Games::Item>();
}

void cInventoryController::DrawDraggedObject() {
    fAnimTimer += hge->Timer_GetDelta();
    while (fAnimTimer > 0.125f) {
        fAnimTimer -= 0.125f;
        iAnimFrame++;
        if (iAnimFrame > 23)
            iAnimFrame = 0;
    }
    if (IsClipboardEmpty()) return;
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    if (!hge->Input_GetKeyState(HGEK_LBUTTON)) {
        gcn::Widget *widg = GV->editState->conMain;
        gcn::Widget *wit = widg;
        while (wit != NULL) {
            widg = wit;
            wit = wit->getWidgetAt(mx, my);
            int x, y;
            if (wit != 0) {
                wit->getAbsolutePosition(x, y);
                mx -= x;
                my -= y;
            }
        }
        if (!strcmp(widg->getId().c_str(), "INVTAB") && widg->isEnabled()) {
            SHR::InvTab *tab = (SHR::InvTab *) widg;
            tab->ObjectDropped();
        }
        SetClipboardEmpty();
        return;
    }
    auto asset = GV->editState->SprBank->GetAssetByID(hClipboard.first.c_str());
    hgeSprite* spr = GV->sprSmiley;
    if (asset) {
        auto img = asset->GetIMGByIterator(0);
        if (img) spr = img->GetSprite();
    }
    spr->SetColor(0xFFFFFFFF);
    spr->Render(mx - iDragOffX, my - iDragOffY);
}
