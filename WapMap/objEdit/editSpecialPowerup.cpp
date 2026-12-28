#include "editSpecialPowerup.h"
#include "../globals.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../cObjectUserData.h"
#include "../databanks/imageSets.h"
#include <cwchar>
#include <iterator>

extern HGE *hge;

namespace ObjEdit {
    static const int iSpecialPowerupID[] = {55, 54, 53, 22, 56, 57, 58, 23};
    static const int nOfItems = sizeof(iSpecialPowerupID)/sizeof(iSpecialPowerupID[0]);

    cEditObjSpecialPowerup::cEditObjSpecialPowerup(WWD::Object *obj, State::EditingWW *st) : cObjEdit(obj, st) {
        iType = ObjEdit::enSpecialPowerup;
        win = new SHR::Win(&GV->gcnParts, GETL2S("EditObj_SpecialPowerup", "WinCaption"));
        win->setDimension(gcn::Rectangle(0, 0, 287, 235 + 15));
        win->setClose(1);
        win->addActionListener(hAL);
        win->add(vpAdv);
        st->conMain->add(win, st->vPort->GetX(), st->vPort->GetY() + st->vPort->GetHeight() - win->getHeight());

        win->add(_butAddNext, win->getWidth() - 110, 5 + 120 + 29);

        win->add(_butSave, win->getWidth() - 110, 5 + 120 + 29 + 33);

        char tmp[32];
        sprintf(tmp, "%p", this);

        for (int i = 0; i < nOfItems; i++) {
            int columns = 4;
            int x = i % columns, y = i / columns;
            rbType[i] = new SHR::RadBut(GV->hGfxInterface, "", tmp,
                                        !strcmp(hTempObj->GetImageSet(),
                                                hState->hInvCtrl->GetItemByID(iSpecialPowerupID[i]).first.c_str()));
            rbType[i]->adjustSize();
            rbType[i]->addActionListener(hAL);
            win->add(rbType[i], 5 + x * 71, 5 + y * 60 + 30 - rbType[i]->getHeight() / 2);
        }

        int bWhich = -1;
        for (int i = 0; i < nOfItems; i++) {
            if (rbType[i]->isSelected()) {
                bWhich = i;
                break;
            }
        }
        if (bWhich == -1) {
            rbType[0]->setSelected(1);
            hTempObj->SetLogic("SpecialPowerup");
            hTempObj->SetImageSet(hState->hInvCtrl->GetItemByID(iSpecialPowerupID[0]).first.c_str());
            bWhich = 0;
        }

        labTime = new SHR::Lab(GETL2S("EditObj_SpecialPowerup", "Time"));
        labTime->adjustSize();
        win->add(labTime, 5, 5 + 120 + 29 + 5);

        sprintf(tmp, "%d", hTempObj->GetParam(WWD::Param_Smarts));
        tfTime = new SHR::TextField(tmp);
        tfTime->setDimension(gcn::Rectangle(0, 0, 90, 20));
        tfTime->SetNumerical(1, 0);
        win->add(tfTime, 10 + labTime->getWidth(), 5 + 120 + 29 + 5);
        tfTime->setEnabled(bWhich != 0); // disable time only for the "extra life" pickup

        cbDontDisappear = new SHR::CBox(GV->hGfxInterface, GETL2S("EditObj_SpecialPowerup", "DontDisappear"));
        cbDontDisappear->adjustSize();
        cbDontDisappear->setEnabled(strstr(hTempObj->GetImageSet(), "SWORD"));
        if (cbDontDisappear->isEnabled())
            cbDontDisappear->setSelected(hTempObj->GetParam(WWD::Param_Damage) == 1);
        win->add(cbDontDisappear, 5, 5 + 120 + 29 + 33 + 5);

        if (!hTempObj->GetParam(WWD::Param_LocationZ)) {
            hTempObj->SetParam(WWD::Param_LocationZ, 1000);
            GetUserDataFromObj(hTempObj)->SetZ(1000);
            hState->vPort->MarkToRedraw();
        }
#ifdef WAPMAP_ENABLE_IMGUI
        nativeWindow = true;
        win->setVisible(false);
#endif
    }

    cEditObjSpecialPowerup::~cEditObjSpecialPowerup() {
        for (int i = 0; i < nOfItems; i++)
            delete rbType[i];
        delete labTime;
        delete tfTime;
        delete cbDontDisappear;
        delete win;
        hState->vPort->MarkToRedraw();
    }

    void cEditObjSpecialPowerup::Save() {
        hTempObj->SetParam(WWD::Param_Smarts, tfTime->isLocallyEnabled() ? atoi(tfTime->getText().c_str()) : 0);
        hTempObj->SetParam(WWD::Param_Damage, cbDontDisappear->isLocallyEnabled() ? cbDontDisappear->isSelected() : 0);
    }

    void cEditObjSpecialPowerup::Action(const gcn::ActionEvent &actionEvent) {
        if (actionEvent.getSource() == win) {
            bKill = 1;
            return;
        }
        for (int i = 0; i < nOfItems; i++) {
            if (actionEvent.getSource() == rbType[i]) {
                if (i == 3 || i == 7)
                    hTempObj->SetLogic("HealthPowerup");
                else
                    hTempObj->SetLogic("SpecialPowerup");
                tfTime->setEnabled(i != 0);
                cbDontDisappear->setEnabled(i == 4 || i == 5 || i == 6);
                hTempObj->SetImageSet(hState->hInvCtrl->GetItemByID(iSpecialPowerupID[i]).first.c_str());
                hState->vPort->MarkToRedraw();
            }
        }
    }

    void cEditObjSpecialPowerup::Draw() {
        int dx, dy;
        win->getAbsolutePosition(dx, dy);

        for (int i = 1; i < 4; i++)
            hge->Gfx_RenderLine(dx + 5 + i * 71 - 1, dy + 28, dx + 5 + i * 71 - 1, dy + 29 + 267 - 150,
                                GV->colLineBright);
        for (int i = 1; i < 3; i++) {
            hge->Gfx_RenderLine(dx + 4, dy + 29 + i * 60 - 2, dx + win->getWidth(), dy + 29 + i * 60 - 2,
                                GV->colLineDark);
            hge->Gfx_RenderLine(dx + 4, dy + 29 + i * 60 - 1, dx + win->getWidth(), dy + 29 + i * 60 - 2,
                                GV->colLineBright);
        }
        for (int i = 1; i < 4; i++)
            hge->Gfx_RenderLine(dx + 5 + i * 71 - 2, dy + 28, dx + 5 + i * 71 - 2, dy + 29 + 267 - 150,
                                GV->colLineDark);

        int picked = -1;
        for (int i = 0; i < nOfItems; i++) {
            if (rbType[i]->isSelected()) {
                picked = i;
                break;
            }
        }

        float mx, my;
        hge->Input_GetMousePos(&mx, &my);

        for (int i = 0; i < nOfItems; i++) {
            int x = i % 4, y = i / 4;
            cSprBankAsset *asset = hState->SprBank->GetAssetByID(
                    hState->hInvCtrl->GetItemByID(iSpecialPowerupID[i]).first.c_str());
            hgeSprite* spr = GV->sprSmiley;
            if (asset) {
                int iframe = hState->hInvCtrl->GetAnimFrame() % asset->GetSpritesCount();
                spr = asset->GetIMGByIterator(iframe)->GetSprite();
            }
            spr->SetColor(0xFFFFFFFF);
            spr->SetFlip(0, 0);
            int grdim = spr->GetWidth();
            if (spr->GetHeight() > grdim) grdim = spr->GetHeight();
            float fScale = 1.0f;
            if (grdim > 48) fScale = 48.0f / float(grdim);
            spr->RenderEx(dx + 12 + x * 71 + 35, dy + 28 + y * 60 + 30 - 4, 0, fScale);
            if (hState->conMain->getWidgetAt(mx, my) == win)
                if (mx > dx + 12 + x * 71 + 35 - 24 && mx < dx + 12 + x * 71 + 35 + 24 &&
                    my > dy + 28 + y * 60 + 30 - 4 - 24 && my < dy + 28 + y * 60 + 30 - 4 + 24) {
                    picked = i;
                    if (hge->Input_KeyDown(HGEK_LBUTTON)) {
                        rbType[i]->setSelected(1);
                        Action(gcn::ActionEvent(rbType[i], ""));
                    }
                }
        }

        wchar_t tmp[64];
        swprintf(tmp, std::size(tmp), L"E_%d", hState->hInvCtrl->GetItemByID(iSpecialPowerupID[picked]).second);
        GV->fntMyriad16->SetColor(0xFFe1e1e1);
        GV->fntMyriad16->printf(dx + 7, dy + 28 + 267 - 125 - 19, HGETEXT_LEFT, "%s: ~y~%s", 0,
                                GETL2S("EditObj_Inventory", "Effect"), GETL2SV("EditObj_Inventory", tmp));
    }
#ifdef WAPMAP_ENABLE_IMGUI
    void cEditObjSpecialPowerup::DrawImGui() {
        if (!BeginNativeWindow()) return;
        DrawNativeControls();
        DrawNativeInventory(iSpecialPowerupID, rbType, nOfItems, 123);
        EndNativeWindow();
    }
#endif
}
