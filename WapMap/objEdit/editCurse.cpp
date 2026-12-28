#include "editCurse.h"
#include "../globals.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../databanks/imageSets.h"
#include "../cObjectUserData.h"
#include <cstdio>
#include <cwchar>
#include <iterator>
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#include "../windows/assetBrowserUi.h"
#endif

extern HGE *hge;

namespace ObjEdit {
    static const char *CURSES[] = {"GAME_CURSES_FREEZE",
                                   "GAME_CURSES_TREASURE",
                                   "GAME_CURSES_HEALTH",
                                   "GAME_CURSES_LIFE",
                                   "GAME_CURSES_AMMO",
                                   "GAME_CURSES_MAGIC"};

    cEditObjCurse::cEditObjCurse(WWD::Object *obj, State::EditingWW *st) : cObjEdit(obj, st) {
        iType = ObjEdit::enCurse;
        win = new SHR::Win(&GV->gcnParts, GETL2S("EditObj_Curse", "WinCaption"));
        win->setDimension(gcn::Rectangle(0, 0, 800 - 11, 160));
        win->setClose(1);
        win->addActionListener(hAL);
        win->add(vpAdv);
        st->conMain->add(win, st->vPort->GetX(), st->vPort->GetY() + st->vPort->GetHeight() - win->getHeight());
#ifdef WAPMAP_ENABLE_IMGUI
        nativeWindow = true;
        win->setVisible(false);
#endif

        win->add(_butAddNext, 810 - 11 - 215, 108);
        win->add(_butSave, 810 - 11 - 115, 108);
        fCurseAnim = 0.0f;
        iFrame = 0;

        for (int i = 0; i < 6; i++) {
            char tmp[2 * sizeof(void*) + 3];
            std::snprintf(tmp, sizeof(tmp), "%p", static_cast<void*>(this));
            wchar_t tmp2[32];
            swprintf(tmp2, std::size(tmp2), L"Curse%d", i);
            rbCurses[i] = new SHR::RadBut(GV->hGfxInterface, GETL2SV("EditObj_Curse", tmp2), tmp,
                                          !(strcmp(obj->GetImageSet(), CURSES[i])));
            rbCurses[i]->adjustSize();
            rbCurses[i]->addActionListener(hAL);
            //rbCurses[i]->setHeight(15);
            win->add(rbCurses[i], i * 131 + (65 - rbCurses[i]->getWidth() / 2), 80);
        }

        if (!hTempObj->GetParam(WWD::Param_LocationZ)) {
            hTempObj->SetParam(WWD::Param_LocationZ, 1000);
            GetUserDataFromObj(hTempObj)->SetZ(1000);
            hState->vPort->MarkToRedraw();
        }

        for (auto & rbCurse : rbCurses)
            if (rbCurse->isSelected()) return;

        rbCurses[0]->setSelected(1);
        hTempObj->SetImageSet(CURSES[0]);
        hState->vPort->MarkToRedraw();
    }

    cEditObjCurse::~cEditObjCurse() {
        for (int i = 0; i < 6; i++)
            delete rbCurses[i];
        delete win;
        hState->vPort->MarkToRedraw();
    }

    void cEditObjCurse::Action(const gcn::ActionEvent &actionEvent) {
        if (actionEvent.getSource() == win) {
            bKill = 1;
            return;
        }
        for (int i = 0; i < 6; i++)
            if (actionEvent.getSource() == rbCurses[i]) {
                hTempObj->SetImageSet(CURSES[i]);
                hState->vPort->MarkToRedraw();
                return;
            }
    }

    void cEditObjCurse::Draw() {
        int dx, dy;
        win->getAbsolutePosition(dx, dy);
        fCurseAnim += hge->Timer_GetDelta();
        while (fCurseAnim > 0.1f) {
            fCurseAnim -= 0.1f;
            iFrame++;
            if (iFrame > 3)
                iFrame = 0;
        }
        hge->Gfx_RenderLine(dx, dy + 120, dx + win->getWidth(), dy + 120, 0xFF5c5c5c);
        float mx, my;
        hge->Input_GetMousePos(&mx, &my);

        for (int i = 0; i < 6; i++) { //131
            auto asset = hState->SprBank->GetAssetByID(CURSES[i]);
            hgeSprite* spr = GV->sprSmiley;
            if (asset) {
                auto img = asset->GetIMGByIterator((iFrame + i) % 4);
                if (img) spr = img->GetSprite();
            }
            spr->SetColor(0xFFFFFFFF);
            spr->Render(dx + i * 131 + 65, dy + 60);
            if (mx > dx + i * 131 + 65 - 30 && mx < dx + i * 131 + 65 + 30 && my > dy + 60 - 30 && my < dy + 60 + 30) {
                if (hge->Input_KeyDown(HGEK_LBUTTON)) {
                    rbCurses[i]->setSelected(1);
                    Action(gcn::ActionEvent(rbCurses[i], ""));
                }
            }
            hge->Gfx_RenderLine(dx + i * 131, dy + 24, dx + i * 131, dy + 120,0xFF1f1f1f);
            hge->Gfx_RenderLine(dx + i * 131 + 1, dy + 24, dx + i * 131 + 1, dy + 120, 0xFF5c5c5c);
        }
        hge->Gfx_RenderLine(dx, dy + 121, dx + win->getWidth(), dy + 121, 0xFF1f1f1f);
        GV->fntMyriad16->SetColor(0xFFe1e1e1);
        wchar_t tmp[64];
        for (int i = 0; i < 6; i++)
            if (rbCurses[i]->isSelected()) {
                swprintf(tmp, std::size(tmp), L"CurseDesc%d", i);
                break;
            }
        GV->fntMyriad16->printf(dx + 15, dy + 132, HGETEXT_LEFT, "%s: ~y~%s~l~", 0,
                                GETL2S("EditObj_Curse", "CurseEffect"), GETL2SV("EditObj_Curse", tmp), 0);
    }
#ifdef WAPMAP_ENABLE_IMGUI
    void cEditObjCurse::DrawImGui() {
        if (!BeginNativeWindow()) return;
        fCurseAnim += hge->Timer_GetDelta();
        if (fCurseAnim >= 0.1f) {
            const int steps = static_cast<int>(fCurseAnim / 0.1f);
            iFrame = (iFrame + steps) % 4;
            fCurseAnim -= steps * 0.1f;
        }
        int picked = 0;
        for (int i = 0; i < 6; ++i) if (rbCurses[i]->isSelected()) picked = i;
        const float top = ImGui::GetFrameHeight();
        int preview = picked;
        for (int i = 0; i < 6; ++i) {
            ImGui::PushID(i);
            const float x = i * 131.f;
            ImGui::SetCursorPos({x + 35, top + 5});
            const auto p = ImGui::GetCursorScreenPos();
            bool hit = ImGui::InvisibleButton("preview", {60, 64}, ImGuiButtonFlags_EnableNav);
            const bool hover = ImGui::IsItemHovered() || WapMapImGui::IsKeyboardFocused();
            if (hover) preview = i;
            auto* asset = hState->SprBank->GetAssetByID(CURSES[i]);
            auto* sprite = GV->sprSmiley;
            if (asset && asset->GetSpritesCount() > 0) {
                auto* image = asset->GetIMGByIterator((iFrame + i) % asset->GetSpritesCount());
                if (image && image->GetSprite()) sprite = image->GetSprite();
            }
            AssetBrowserUi::Preview(*hge, sprite, {p.x, p.y}, 60, false, false, picked == i, hover);
            ImGui::SetCursorPos({x + (131 - rbCurses[i]->getWidth()) / 2.f, top + 80});
            int choice = picked;
            hit |= WapMapImGui::BitmapRadio(*hge, *GV->fntMyriad16, *GV->hGfxInterface,
                rbCurses[i]->getCaption().c_str(), choice, i);
            if (hit && !nativeAction) {
                rbCurses[i]->setSelected(true);
                nativeAction = rbCurses[i];
            }
            ImGui::PopID();
        }
        wchar_t key[32]; swprintf(key, std::size(key), L"CurseDesc%d", preview);
        const std::string effect = std::string(GETL2S("EditObj_Curse", "CurseEffect")) + ": " + GETL2SV("EditObj_Curse", key);
        const auto origin = ImGui::GetWindowPos();
        WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16,
            {origin.x + 15, origin.y + top + 108}, effect.c_str());
        EndNativeWindow();
    }
#endif
}
