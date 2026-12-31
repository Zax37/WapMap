#include "../editing_ww.h"
#include "../loadmap.h"
#include "../../../shared/commonFunc.h"
#include "../../langID.h"
#include "../../cObjectUserData.h"
#include "../dialog.h"
#include <cmath>
#include <hgevector.h>
#include "../../rendering/cRenderableItem.h"
#include "../../roomScene.h"
#include "../../databanks/imageSets.h"
#include "../../databanks/anims.h"
#include "../../databanks/tiles.h"
#include "../../cBrush.h"
#include "../../cInventoryController.h"
#include <algorithm>
#include <cwchar>
#include <iterator>

bool State::ObjSortCoordX(WWD::Object *a, WWD::Object *b) {
    if (GetUserDataFromObj(a)->GetX() == GetUserDataFromObj(b)->GetX())
        return (a->GetParam(WWD::Param_ID) < b->GetParam(WWD::Param_ID));
    return (GetUserDataFromObj(a)->GetX() < GetUserDataFromObj(b)->GetX());
}

bool State::ObjSortCoordY(WWD::Object *a, WWD::Object *b) {
    if (GetUserDataFromObj(a)->GetY() == GetUserDataFromObj(b)->GetY())
        return (a->GetParam(WWD::Param_ID) < b->GetParam(WWD::Param_ID));
    return (GetUserDataFromObj(a)->GetY() < GetUserDataFromObj(b)->GetY());
}

bool State::ObjSortCoordZ(WWD::Object *a, WWD::Object *b) {
    int z1 = a->GetZ();
    int z2 = b->GetZ();
    if (z1 == z2)
        return (a->GetParam(WWD::Param_ID) < b->GetParam(WWD::Param_ID));
    return (z1 < z2);
}

#define SWITCH_FOR_TA_COLOR(ta, alpha) switch (ta) { \
    case WWD::Attrib_Climb: \
    q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = SETA(COLOR_CLIMB, alpha); \
    break; \
    case WWD::Attrib_Death: \
    q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = SETA(COLOR_DEATH, alpha); \
    break; \
    case WWD::Attrib_Ground: \
    q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = SETA(COLOR_GROUND, alpha); \
    break; \
    case WWD::Attrib_Solid: \
    q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = SETA(COLOR_SOLID, alpha); \
    break; \
    default: \
    q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = SETA(COLOR_UNKNOWN, alpha); \
    break; \
}

void State::EditingWW::DrawTileAttributes(WWD::TileAttrib *attrib, float posX, float posY, float widthMod, float heightMod, unsigned char alpha) {
	if (!attrib) return;
    float w = attrib->getWidth() * widthMod;
    float h = attrib->getHeight() * heightMod;
    alpha *= 0.47;
    const auto useOwnColor = [&](int value) { // of the kinds of ground that the game has
        const auto *game = GetGameScript();
        if (const auto *collision = game ? game->GetInfo().GetCollision(value) : nullptr)
            for (auto &vertex : q.v) vertex.col = SETA(collision->color, alpha);
    };

    if (attrib->getType() == WWD::AttribType_Single) {
        auto a = (WWD::SingleTileAttrib*)attrib;
        if (a->getAttrib() == WWD::Attrib_Clear) return;

        SWITCH_FOR_TA_COLOR(a->getAttrib(), alpha)

        q.v[0].z = q.v[1].z = q.v[2].z = q.v[3].z = 1.0f;
        q.v[0].x = posX;
        q.v[0].y = posY;
        q.v[1].x = q.v[0].x + w;
        q.v[1].y = q.v[0].y;
        q.v[2].x = q.v[1].x;
        q.v[2].y = q.v[0].y + h;
        q.v[3].x = q.v[0].x;
        q.v[3].y = q.v[2].y;
        const auto *game = GetGameScript();
        if (const auto *collision = game ? game->GetInfo().GetCollision(a->getAttrib()) : nullptr) {
            for (auto &vertex : q.v) vertex.col = SETA(collision->color, alpha);
            for (const auto &shape : collision->GetShapes()) {
                q.v[0].x = q.v[3].x = posX + w * shape.left;
                q.v[1].x = q.v[2].x = posX + w * shape.right;
                q.v[0].y = posY + h * shape.topLeft;
                q.v[1].y = posY + h * shape.topRight;
                q.v[2].y = posY + h * shape.bottomRight;
                q.v[3].y = posY + h * shape.bottomLeft;
                hge->Gfx_RenderQuad(&q);
            }
        } else hge->Gfx_RenderQuad(&q);
    } else if (attrib->getType() == WWD::AttribType_Double) {
        auto a = (WWD::DoubleTileAttrib*)attrib;
        if (a->getInsideAttrib() == WWD::Attrib_Clear && a->getOutsideAttrib() == WWD::Attrib_Clear) return;

        auto mask = a->getMask();
        q.v[0].z = q.v[1].z = q.v[2].z = q.v[3].z = 1.0f;

        if (a->getInsideAttrib() != WWD::Attrib_Clear) {
            SWITCH_FOR_TA_COLOR(a->getInsideAttrib(), alpha)
            useOwnColor(a->getInsideAttrib());

            q.v[0].x = posX + mask.x1 * widthMod;
            q.v[0].y = posY + mask.y1 * heightMod;
            q.v[1].x = posX + (mask.x2 + 1) * widthMod;
            q.v[1].y = q.v[0].y;
            q.v[2].x = q.v[1].x;
            q.v[2].y = posY + (mask.y2 + 1) * heightMod;
            q.v[3].x = q.v[0].x;
            q.v[3].y = q.v[2].y;
            hge->Gfx_RenderQuad(&q);
        }

        if (a->getOutsideAttrib() != WWD::Attrib_Clear) {
            SWITCH_FOR_TA_COLOR(a->getOutsideAttrib(), alpha)
            useOwnColor(a->getOutsideAttrib());

            //upper
            q.v[0].x = posX;
            q.v[0].y = posY;
            q.v[1].x = q.v[0].x + w;
            q.v[1].y = q.v[0].y;
            q.v[2].x = q.v[1].x;
            q.v[2].y = posY + mask.y1 * heightMod;
            q.v[3].x = q.v[0].x;
            q.v[3].y = q.v[2].y;
            hge->Gfx_RenderQuad(&q);
            //lower
            q.v[0].x = posX;
            q.v[0].y = posY + (mask.y2 + 1) * heightMod;
            q.v[1].x = q.v[0].x + w;
            q.v[1].y = q.v[0].y;
            q.v[2].x = q.v[1].x;
            q.v[2].y = posY + h;
            q.v[3].x = q.v[0].x;
            q.v[3].y = q.v[2].y;
            hge->Gfx_RenderQuad(&q);
            //left
            q.v[0].x = posX;
            q.v[0].y = posY + mask.y1 * heightMod;
            q.v[1].x = posX + mask.x1 * widthMod;
            q.v[1].y = q.v[0].y;
            q.v[2].x = q.v[1].x;
            q.v[2].y = posY + (mask.y2 + 1) * heightMod;
            q.v[3].x = q.v[0].x;
            q.v[3].y = q.v[2].y;
            hge->Gfx_RenderQuad(&q);
            //right
            q.v[0].x = posX + (mask.x2 + 1) * widthMod;
            q.v[0].y = posY + mask.y1 * heightMod;
            q.v[1].x = posX + w;
            q.v[1].y = q.v[0].y;
            q.v[2].x = q.v[1].x;
            q.v[2].y = posY + (mask.y2 + 1) * heightMod;
            q.v[3].x = q.v[0].x;
            q.v[3].y = q.v[2].y;
            hge->Gfx_RenderQuad(&q);
        }
    } else if (attrib->getType() == WWD::AttribType_Mask) {
        auto a = (WWD::MaskTileAttrib*)attrib;
        auto data = a->getData();
        if (data == nullptr) return;

        int x1 = std::min(itpDDx1, itpDDx2),
            y1 = std::min(itpDDy1, itpDDy2),
            x2 = std::max(itpDDx1, itpDDx2),
            y2 = std::max(itpDDy1, itpDDy2);
        if (!btpDragDropMask) {
            x1 = a->getWidth();
        }

        for (int i = 0, y = 0; y < a->getHeight(); ++y) {
            for (int x = 0; x < a->getWidth(); ++x, ++i) {
                auto attrib = data[i];

                if (x >= x1 && y >= y1 && x <= x2 && y <= y2) {
                    int i = 0;
                    for (; i < 5; ++i) {
                        if (rbtpIn[i]->isSelected()) break;
                    }
                    attrib = (WWD::TILE_ATTRIB)i;
                }

                if (attrib) {
                    SWITCH_FOR_TA_COLOR(attrib, alpha);
                    useOwnColor(attrib);

                    q.v[0].z = q.v[1].z = q.v[2].z = q.v[3].z = 1.0f;
                    q.v[0].x = posX;
                    q.v[0].y = posY;
                    q.v[1].x = posX + widthMod;
                    q.v[1].y = posY;
                    q.v[2].x = posX + widthMod;
                    q.v[2].y = posY + heightMod;
                    q.v[3].x = posX;
                    q.v[3].y = posY + heightMod;
                    hge->Gfx_RenderQuad(&q);
                }
                posX += widthMod;
            }
            posX -= w;
            posY += heightMod;
        }
    }
}

void State::EditingWW::DrawTileAttributes(int tileId, float posX, float posY, float widthMod, float heightMod, unsigned char a) {
    DrawTileAttributes(hParser->GetTileAttribs(tileId), posX, posY, widthMod, heightMod, a);
}

void State::EditingWW::DrawDB() {
    int dx, dy;
    winDB->getAbsolutePosition(dx, dy);
    int tabindex = tadbTabs->getSelectedTabIndex();

//     if (tabindex == 1) {
//         //imgset list right separator
//         hge->Gfx_RenderLine(dx + 310, dy + 54, dx + 310, dy + 54 + 540, GV->colLineBright);
//         hge->Gfx_RenderLine(dx + 309, dy + 53, dx + 309, dy + 54 + 540, GV->colLineDark);
//         //imget list upper separator
//         hge->Gfx_RenderLine(dx + 9, dy + 184, dx + 308, dy + 184, GV->colLineBright);
//         hge->Gfx_RenderLine(dx + 9, dy + 183, dx + 308, dy + 183, GV->colLineDark);
//
//         if (dbAssetsImg->getSelected() != -1 && dbFramesImg->getSelected() != -1) {
//             //image list right separator
//             hge->Gfx_RenderLine(dx + 494, dy + 54, dx + 494, dy + 260, GV->colLineBright);
//             hge->Gfx_RenderLine(dx + 493, dy + 53, dx + 493, dy + 260, GV->colLineDark);
//             //image properties separators
//             for (int i = 0; i < 8; i++) {
//                 hge->Gfx_RenderLine(dx + 494, dy + 100 + i * 20, dx + winDB->getWidth() - 5, dy + 100 + i * 20,
//                                     GV->colLineBright);
//                 hge->Gfx_RenderLine(dx + 494, dy + 99 + i * 20, dx + winDB->getWidth() - 5, dy + 99 + i * 20,
//                                     GV->colLineDark);
//             }
//             //image preview flags upper separator
//             hge->Gfx_RenderLine(dx + 310, dy + 262, dx + winDB->getWidth() - 5, dy + 262, GV->colLineBright);
//             hge->Gfx_RenderLine(dx + 310, dy + 261, dx + winDB->getWidth() - 5, dy + 261, GV->colLineDark);
//             //image preview upper separator
//             hge->Gfx_RenderLine(dx + 310, dy + 292, dx + winDB->getWidth() - 5, dy + 292, GV->colLineBright);
//             hge->Gfx_RenderLine(dx + 310, dy + 291, dx + winDB->getWidth() - 5, dy + 291, GV->colLineDark);
//             //flags left separator
//             hge->Gfx_RenderLine(dx + 655, dy + 99, dx + 655, dy + 260, GV->colLineBright);
//             hge->Gfx_RenderLine(dx + 654, dy + 99, dx + 654, dy + 260, GV->colLineDark);
//             //user data vertical separator
//             hge->Gfx_RenderLine(dx + 575, dy + 239, dx + 575, dy + 260, GV->colLineBright);
//             hge->Gfx_RenderLine(dx + 574, dy + 239, dx + 574, dy + 260, GV->colLineDark);
//
//             cSprBankAssetIMG *img = SprBank->GetAssetByIterator(dbAssetsImg->getSelected())->GetIMGByIterator(
//                     dbFramesImg->getSelected());
//
//             GV->fntMyriad16->printf(dx + 650, dy + 99, HGETEXT_RIGHT, "~y~%d", 0, dbFramesImg->getSelected());
//             GV->fntMyriad16->printf(dx + 650, dy + 119, HGETEXT_RIGHT, "~y~%d", 0, img->GetID());
//             /*GV->fntMyriad16->printf(dx+650, dy+139, HGETEXT_RIGHT, "~y~%d", 0, img->GetFileID());
// 			char * fl = SHR::FormatSize(img->GetFileSize());
// 			GV->fntMyriad16->printf(dx+650, dy+159, HGETEXT_RIGHT, "~y~%s", 0, fl);
// 			delete [] fl;
// 			GV->fntMyriad16->printf(dx+650, dy+179, HGETEXT_RIGHT, "~y~%d~l~x~y~%d", 0, img->GetFileDimX(), img->GetFileDimY());
// 			GV->fntMyriad16->printf(dx+650, dy+199, HGETEXT_RIGHT, "~y~%d~l~x~y~%d", 0, img->GetFileOffsetX(), img->GetFileOffsetY());
// 			GV->fntMyriad16->printf(dx+570, dy+239, HGETEXT_RIGHT, "~y~%d", 0, img->GetFileUserData(0));
// 			GV->fntMyriad16->printf(dx+650, dy+239, HGETEXT_RIGHT, "~y~%d", 0, img->GetFileUserData(1));
// 			GV->fntMyriad16->SetColor(0xFF000000);
// 			GV->fntMyriad16->Render(dx+790, dy+80, HGETEXT_RIGHT, img->GetFileHash().c_str());*/
//
//             /*int flagn = 1;
// 			for(int i=0;i<8;i++){
// 			 char ident[32];
// 			 sprintf(ident, "Flag_%d", i+1);
// 			 GV->fntMyriad16->Render(dx+676, dy+99+i*20, HGETEXT_LEFT, GETL2S("WinDatabase", ident));
// 			 hgeSprite * spr = (img->GetFileFlags() & flagn ? GV->gcnParts.sprCBoxOn : GV->gcnParts.sprCBox);
// 			 spr->Render(dx+658, dy+102+i*20);
// 			 flagn *= 2;
// 			}*/
//
//             int vpx = dx + 320, vpy = dy + 302;
//             hge->Gfx_SetClipping(vpx, vpy, 465, 282);
//             GV->sprCheckboard->SetColor(0xFFFFFFFF);
//             for (int y = 0; y < 3; y++)
//                 for (int x = 0; x < 4; x++) {
//                     GV->sprCheckboard->Render(vpx + 120 * x, vpy + 120 * y);
//                 }
//
//             hgeSprite *spr = img->GetSprite();
//             spr->SetFlip(cbdbisFlipX->isSelected(), cbdbisFlipY->isSelected());
//             int sprx = vpx + 233 - idbisMoveX,
//                 spry = vpy + 141 - idbisMoveY;
//             spr->Render(sprx, spry);
//
//             if (cbdbisBorder->isSelected()) {
//                 float hsx, hsy;
//                 spr->GetHotSpot(&hsx, &hsy);
//                 float fsprw = spr->GetWidth() / 2, fsprh = spr->GetHeight() / 2;
//
//                 hsx -= fsprw;
//                 hsy -= fsprh;
//
//                 hge->Gfx_RenderLine(sprx - fsprw - hsx, spry - fsprh - hsy, sprx + fsprw - hsx, spry - fsprh - hsy,
//                                     0xFFFF0000);
//                 hge->Gfx_RenderLine(sprx + fsprw - hsx, spry - fsprh - hsy, sprx + fsprw - hsx, spry + fsprh - hsy,
//                                     0xFFFF0000);
//                 hge->Gfx_RenderLine(sprx + fsprw - hsx, spry + fsprh - hsy, sprx - fsprw - hsx, spry + fsprh - hsy,
//                                     0xFFFF0000);
//                 hge->Gfx_RenderLine(sprx - fsprw - hsx, spry + fsprh - hsy, sprx - fsprw - hsx, spry - fsprh - hsy,
//                                     0xFFFF0000);
//             }
//             /*if( cbdbisOffsetBorder->isSelected() && (img->GetFileOffsetX() != 0 || img->GetFileOffsetY() != 0) ){
// 			 float hsx, hsy;
// 			 spr->GetHotSpot(&hsx, &hsy);
// 			 float fsprw = spr->GetWidth()/2, fsprh = spr->GetHeight()/2;
//
// 			 hsx -= fsprw+img->GetFileOffsetX();
// 			 hsy -= fsprh+img->GetFileOffsetY();
//
// 			 hge->Gfx_RenderLine(sprx-fsprw-hsx, spry-fsprh-hsy, sprx+fsprw-hsx, spry-fsprh-hsy, 0xFFFF00FF);
// 			 hge->Gfx_RenderLine(sprx+fsprw-hsx, spry-fsprh-hsy, sprx+fsprw-hsx, spry+fsprh-hsy, 0xFFFFFF00);
// 			 hge->Gfx_RenderLine(sprx+fsprw-hsx, spry+fsprh-hsy, sprx-fsprw-hsx, spry+fsprh-hsy, 0xFFFFFF00);
// 			 hge->Gfx_RenderLine(sprx-fsprw-hsx, spry+fsprh-hsy, sprx-fsprw-hsx, spry-fsprh-hsy, 0xFFFFFF00);
// 			}*/
//             hge->Gfx_SetClipping();
//         }
//     } else if (tabindex == 1) {
//         hge->Gfx_RenderLine(dx + 461, dy + 54, dx + 461, dy + 190, GV->colLineBright);
//         hge->Gfx_RenderLine(dx + 460, dy + 53, dx + 460, dy + 190, GV->colLineDark);
//     }

    if (tabindex == 0) {
        hge->Gfx_RenderLine(dx, dy + 191, dx + winDB->getWidth(), dy + 191, GV->colLineBright);
        hge->Gfx_RenderLine(dx, dy + 190, dx + winDB->getWidth(), dy + 190, GV->colLineDark);
    }

    if (//!sadbFramesImg->isVisible() && tabindex == 1 ||
        !sadbFramesAni->isVisible() && tabindex == 0) {
        GV->fntMyriad16->printf(dx + 700, dy + 100, HGETEXT_CENTER, GETL(Lang_SelectResourceFromList), 0);
    }

    // animations that failed to load have no frames
    if (tabindex == 0 && dbAssetsAni->getSelected() != -1 &&
        dbAssetsAni->getSelected() < hAniBank->getNumberOfElements() &&
        hAniBank->GetAssetByIterator(dbAssetsAni->getSelected())->GetAni()->GetFramesCount() > 0) {
        if (dbFramesAni->getSelected() == -1 ||
            dbFramesAni->getSelected() >= dbFramesAni->getListModel()->getNumberOfElements())
            dbFramesAni->setSelected(0);
        ANI::Animation *ani = hAniBank->GetAssetByIterator(dbAssetsAni->getSelected())->GetAni();
        const char *imgset = tfdbAniImageSet->getText().c_str();

        if (cbdbAniAnimate->isSelected() && ani->GetFramesCount() > 1) {
            fdbAniTimer += hge->Timer_GetDelta() * ((dddbAnimSpeed->getSelected() + 1) * 0.25f * 1000.0f);
            // frames without duration would never let the timer go down
            while (fdbAniTimer > std::max<int>(1, ani->GetFrame(dbFramesAni->getSelected())->GetDuration())) {
                fdbAniTimer -= std::max<int>(1, ani->GetFrame(dbFramesAni->getSelected())->GetDuration());
                int nframe = dbFramesAni->getSelected() + 1;
                if (nframe >= ani->GetFramesCount()) {
                    nframe = 0;
                    if (!cbdbAniLoop->isSelected())
                        cbdbAniAnimate->setSelected(0);
                }
                dbFramesAni->setSelected(nframe);
            }
        }

        cSprBankAsset *as = SprBank->GetAssetByID(imgset);
        hgeSprite *spr = GV->sprSmiley;
        if (as != 0 && dbFramesAni->getSelected() >= 0 &&
            dbFramesAni->getSelected() < ani->GetFramesCount() &&
            as->GetIMGByID(ani->GetFrame(dbFramesAni->getSelected())->GetImageID()) != 0 &&
            as->GetIMGByID(ani->GetFrame(dbFramesAni->getSelected())->GetImageID())->GetSprite() != 0)
            spr = as->GetIMGByID(ani->GetFrame(dbFramesAni->getSelected())->GetImageID())->GetSprite();

        GV->fntMyriad16->printf(dx + 780, dy + 220, HGETEXT_RIGHT, "%d/%dms (%d)", 0,
                                int(fdbAniTimer), ani->GetFrame(dbFramesAni->getSelected())->GetDuration(),
                                ani->GetFrame(dbFramesAni->getSelected())->GetImageID());

        if (cbdbFlip->isSelected()) {
            spr->SetFlip(1, 0, 1);
        } else
            spr->SetFlip(0, 0, 0);
        spr->Render(dx + 400, dy + 375);
        if (cbdbBorderAni->isSelected()) {
            float hsx, hsy;
            spr->GetHotSpot(&hsx, &hsy);

            float sprw = spr->GetWidth() / 2, sprh = spr->GetHeight() / 2;

            hsx -= sprw;
            hsy -= sprh;

            hge->Gfx_RenderLine(dx + 400 - sprw - hsx, dy + 375 - sprh - hsy, dx + 400 + sprw - hsx,
                                dy + 375 - sprh - hsy, 0x77FF0000);
            hge->Gfx_RenderLine(dx + 400 + sprw - hsx, dy + 375 - sprh - hsy, dx + 400 + sprw - hsx,
                                dy + 375 + sprh - hsy, 0x77FF0000);
            hge->Gfx_RenderLine(dx + 400 + sprw - hsx, dy + 375 + sprh - hsy, dx + 400 - sprw - hsx,
                                dy + 375 + sprh - hsy, 0x77FF0000);
            hge->Gfx_RenderLine(dx + 400 - sprw - hsx, dy + 375 + sprh - hsy, dx + 400 - sprw - hsx,
                                dy + 375 - sprh - hsy, 0x77FF0000);

            hge->Gfx_RenderLine(dx + 400 - 1, dy + 375 - 1, dx + 400 + 1, dy + 375 - 1, 0x77FF0000);
            hge->Gfx_RenderLine(dx + 400 + 1, dy + 375 - 1, dx + 400 + 1, dy + 375 + 1, 0x77FF0000);
            hge->Gfx_RenderLine(dx + 400 + 1, dy + 375 + 1, dx + 400 - 1, dy + 375 + 1, 0x77FF0000);
            hge->Gfx_RenderLine(dx + 400 - 1, dy + 375 + 1, dx + 400 - 1, dy + 375 - 1, 0x77FF0000);
        }
    }

}

void State::EditingWW::DrawTileProperties() {
    if (!hParser) return;
    int dx, dy;
    winTileProp->getAbsolutePosition(dx, dy);

    unsigned char a = winTileProp->getAlpha();
    DWORD colLineDark = SETA(GV->colLineDark, a);
    DWORD colLineBright = SETA(GV->colLineBright, a);

    hge->Gfx_RenderLine(dx - 2, dy + 58, dx + 302, dy + 58, colLineDark);
    hge->Gfx_RenderLine(dx - 2, dy + 59, dx + 302, dy + 59, colLineBright);

    hge->Gfx_RenderLine(dx - 2, dy + 202, dx + 302, dy + 202, colLineDark);
    hge->Gfx_RenderLine(dx - 2, dy + 203, dx + 302, dy + 203, colLineBright);

    if (rbtpDouble->isSelected()) {
        hge->Gfx_RenderLine(dx - 2, dy + 259, dx + 302, dy + 259, colLineDark);
        hge->Gfx_RenderLine(dx - 2, dy + 260, dx + 302, dy + 260, colLineBright);

        hge->Gfx_RenderLine(dx - 2, dy + 320, dx + 302, dy + 320, colLineDark);
        hge->Gfx_RenderLine(dx - 2, dy + 321, dx + 302, dy + 321, colLineBright);
    }

    hge->Gfx_RenderLine(dx + 8 + !btpZoomTile * 32, dy + 64 + !btpZoomTile * 32, dx + 75 + btpZoomTile * 32 + 32,
                        dy + 64 + !btpZoomTile * 32, colLineDark);
    hge->Gfx_RenderLine(dx + 9 + !btpZoomTile * 32, dy + 63 + !btpZoomTile * 32, dx + 9 + !btpZoomTile * 32,
                        dy + 131 + btpZoomTile * 32 + 32, colLineDark);
    hge->Gfx_RenderLine(dx + 76 + btpZoomTile * 32 + 32, dy + 63 + !btpZoomTile * 32, dx + 76 + btpZoomTile * 32 + 32,
                        dy + 131 + btpZoomTile * 32 + 32, colLineDark);
    hge->Gfx_RenderLine(dx + 8 + !btpZoomTile * 32, dy + 131 + btpZoomTile * 32 + 32, dx + 75 + btpZoomTile * 32 + 32,
                        dy + 131 + btpZoomTile * 32 + 32, colLineDark);

    hge->Gfx_RenderLine(dx + 9 + !btpZoomTile * 32, dy + 65 + !btpZoomTile * 32, dx + 74 + btpZoomTile * 32 + 32,
                        dy + 65 + !btpZoomTile * 32, colLineBright);
    hge->Gfx_RenderLine(dx + 10 + !btpZoomTile * 32, dy + 64 + !btpZoomTile * 32, dx + 10 + !btpZoomTile * 32,
                        dy + 130 + btpZoomTile * 32 + 32, colLineBright);
    hge->Gfx_RenderLine(dx + 75 + btpZoomTile * 32 + 32, dy + 64 + !btpZoomTile * 32, dx + 75 + btpZoomTile * 32 + 32,
                        dy + 130 + btpZoomTile * 32 + 32, colLineBright);
    hge->Gfx_RenderLine(dx + 9 + !btpZoomTile * 32, dy + 130 + btpZoomTile * 32 + 32, dx + 75 + btpZoomTile * 32 + 32,
                        dy + 130 + btpZoomTile * 32 + 32, colLineBright);

    GV->fntMyriad16->Render(dx + 145, dy + 66, HGETEXT_LEFT, (std::string(GETL(Lang_Width)) + ':').c_str(), 0);
    GV->fntMyriad16->Render(dx + 145, dy + 91, HGETEXT_LEFT, (std::string(GETL(Lang_Height)) + ':').c_str(), 0);

    GV->fntMyriad16->Render(dx + 145, dy + 114, HGETEXT_LEFT, (std::string(GETL(Lang_Type)) + ':').c_str(), 0);

    GV->fntMyriad16->Render(dx + 8, dy + 208, HGETEXT_LEFT, (
            std::string(GETL(rbtpMask->isSelected() ? Lang_AttribMaskType : Lang_AttribInside)) + ':').c_str(), 0);

    GV->fntMyriad16->Render(dx + 130, dy + 208, HGETEXT_LEFT, GETL(Lang_PropClear), 0);
    GV->fntMyriad16->Render(dx + 230, dy + 208, HGETEXT_LEFT, GETL(Lang_PropSolid), 0);

    GV->fntMyriad16->Render(dx + 30, dy + 238, HGETEXT_LEFT, GETL(Lang_PropGround), 0);
    GV->fntMyriad16->Render(dx + 130, dy + 238, HGETEXT_LEFT, GETL(Lang_PropClimb), 0);
    GV->fntMyriad16->Render(dx + 230, dy + 238, HGETEXT_LEFT, GETL(Lang_PropDeath), 0);

    if (rbtpDouble->isSelected()) {
        GV->fntMyriad16->Render(dx + 130, dy + 268, HGETEXT_LEFT, GETL(Lang_PropClear), 0);
        GV->fntMyriad16->Render(dx + 230, dy + 268, HGETEXT_LEFT, GETL(Lang_PropSolid), 0);

        GV->fntMyriad16->Render(dx + 30, dy + 298, HGETEXT_LEFT, GETL(Lang_PropGround), 0);
        GV->fntMyriad16->Render(dx + 130, dy + 298, HGETEXT_LEFT, GETL(Lang_PropClimb), 0);
        GV->fntMyriad16->Render(dx + 230, dy + 298, HGETEXT_LEFT, GETL(Lang_PropDeath), 0);

        GV->fntMyriad16->Render(dx + 8, dy + 268, HGETEXT_LEFT, (std::string(GETL(Lang_AttribOutside)) + ':').c_str(), 0);
        GV->fntMyriad16->Render(dx + 105, dy + 327, HGETEXT_RIGHT, GETL(Lang_Mask), 0);
        GV->fntMyriad16->Render(dx + 150, dy + 327, HGETEXT_LEFT, "x", 0);
        GV->fntMyriad16->Render(dx + 202, dy + 325, HGETEXT_LEFT, "-", 0);
        GV->fntMyriad16->Render(dx + 250, dy + 327, HGETEXT_LEFT, "x", 0);
    }

    double widthMod = 64.f / hParser->GetMainPlane()->GetTileWidth(),
           heightMod = 64.f / hParser->GetMainPlane()->GetTileHeight();

    if (btpZoomTile) {
        widthMod *= 2.0f;
        heightMod *= 2.0f;
    } else {
        dx += 32;
        dy += 32;
    }

    cTile *tile = hTileset->GetTile(hParser->GetMainPlane()->GetImageSet(0), itpSelectedTile);
    if (tile != NULL) {
        if (!rbtpSingle->isSelected()) {
            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            if (btpDragDropMask && !hge->Input_GetKeyState(HGEK_LBUTTON)) {
                if (rbtpMask->isSelected()) {
                    int i = 0;
                    for (; i < 5; ++i) {
                        if (rbtpIn[i]->isSelected()) break;
                    }
                    ((WWD::MaskTileAttrib *) hTempAttrib)->setArea(std::min(itpDDx1, itpDDx2),
                                                                   std::min(itpDDy1, itpDDy2),
                                                                   std::max(itpDDx1, itpDDx2),
                                                                   std::max(itpDDy1, itpDDy2),
                                                                   (WWD::TILE_ATTRIB)i);
                }
                btpDragDropMask = false;
            } else if (!btpDragDropMask && hge->Input_KeyDown(HGEK_LBUTTON) &&
                       mx > dx + 10 && mx < dx + 10 + 64 + btpZoomTile * 64 &&
                       my > dy + 65 && my < dy + 65 + 64 + btpZoomTile * 64) {
                btpDragDropMask = 1;
                itpDDx1 = (mx - dx - 10) / widthMod;
                itpDDy1 = (my - dy - 65) / heightMod;
                itpDDx2 = itpDDx1;
                itpDDy2 = itpDDy1;
            } else if (btpDragDropMask) {
                itpDDx2 = (mx - dx - 10) / widthMod;
                itpDDy2 = (my - dy - 65) / heightMod;

                if (itpDDx2 >= hTempAttrib->getWidth()) itpDDx2 = hTempAttrib->getWidth() - 1;
                if (itpDDy2 >= hTempAttrib->getHeight()) itpDDy2 = hTempAttrib->getHeight() - 1;
                if (itpDDx2 < 0) itpDDx2 = 0;
                if (itpDDy2 < 0) itpDDy2 = 0;

                if (rbtpDouble->isSelected()) {
                    ((WWD::DoubleTileAttrib *) hTempAttrib)->setMask(std::min(itpDDx1, itpDDx2),
                                                                     std::min(itpDDy1, itpDDy2),
                                                                     std::max(itpDDx1, itpDDx2),
                                                                     std::max(itpDDy1, itpDDy2));
                    char tmp[16];
                    sprintf(tmp, "%d", std::min(itpDDx1, itpDDx2));
                    tftpX1->setText(tmp);
                    sprintf(tmp, "%d", std::min(itpDDy1, itpDDy2));
                    tftpY1->setText(tmp);

                    sprintf(tmp, "%d", std::max(itpDDx1, itpDDx2));
                    tftpX2->setText(tmp);
                    sprintf(tmp, "%d", std::max(itpDDy1, itpDDy2));
                    tftpY2->setText(tmp);
                }
            }
        }

        tile->GetImage()->SetColor(SETA(0xffffffff, a));
        tile->GetImage()->SetFlip(0, 0);
        tile->GetImage()->SetHotSpot(0, 0);
        tile->GetImage()->RenderEx(dx + 10, dy + 65, 0, widthMod, heightMod);
        DrawTileAttributes(hTempAttrib, dx + 10, dy + 65, widthMod, heightMod, a);
    } else {

    }
}

int State::EditingWW::RenderPlane(WWD::Plane *plane, int pl) {
    int rcount = 0;

    {
        auto plMain = hParser->GetMainPlane();

        const auto scene = GetRoomScene();
        const bool loopX = scene && scene->LoopsX(), loopY = scene && scene->LoopsY();
        const int psx = loopX ? 0 : std::max(Wrd2ScrXrb(plMain, 0), 0);
        const int psy = loopY ? 0 : std::max(Wrd2ScrYrb(plMain, 0), 0);
        const int pex = loopX ? vPort->GetWidth() : std::min(Wrd2ScrXrb(plMain, plMain->GetPlaneWidthPx()), vPort->GetWidth());
        const int pey = loopY ? vPort->GetHeight() : std::min(Wrd2ScrYrb(plMain, plMain->GetPlaneHeightPx()), vPort->GetHeight());

        hge->Gfx_SetClipping(psx - 1, psy - 1, pex - psx + 2, pey - psy + 2);
    }

    float cammx = fCamX * fZoom,
          cammy = fCamY * fZoom;

    if (!plane->GetFlag(WWD::Flag_p_MainPlane)) {
        int iMoveX = plane->GetMoveModX();
        if (iMoveX != 100) {
            cammx *= (iMoveX / 100.0f);
            cammx -= vPort->GetWidth() / 2.f * (1.0f - (iMoveX / 100.0f));
        }

        int iMoveY = plane->GetMoveModY();
        if (iMoveY != 100) {
            cammy *= (iMoveY / 100.0f);
            cammy -= vPort->GetHeight() / 2.f * (1.0f - (iMoveY / 100.0f));
        }
    }

    int sx = floor(cammx / (plane->GetTileWidth() * fZoom)),
        sy = floor(cammy / (plane->GetTileHeight() * fZoom)),
        ex = sx + vPort->GetWidth() / (plane->GetTileWidth() * fZoom) + 2,
        ey = sy + vPort->GetHeight() / (plane->GetTileHeight() * fZoom) + 2;
    /* s - start, e - end */

    if (!plane->GetFlag(WWD::Flag_p_XWrapping)) {
        if (sx < 0) sx = 0;
        if (ex > plane->GetPlaneWidth()) ex = plane->GetPlaneWidth();
    }

    if (!plane->GetFlag(WWD::Flag_p_YWrapping)) {
        if (sy < 0) sy = 0;
        if (ey > plane->GetPlaneHeight()) ey = plane->GetPlaneHeight();
    }

    DWORD col = 0xFFFFFFFF;
    if (GV->bAlphaHigherPlanes && (hParser->GetFlag(WWD::Flag_w_UseZCoords)
        ? plane->GetZCoord() > GetActivePlane()->GetZCoord()
        : pl > GetActivePlaneID())) {
        col = 0x77FFFFFF;
    }

    float endplanex = ex * plane->GetTileWidth() * fZoom - cammx,
          endplaney = ey * plane->GetTileHeight() * fZoom - cammy;

    bool bUsingBuffer = (hPlaneData[pl]->hRB != NULL);
    /*if (bUsingBuffer) {
        rcount += hPlaneData[pl]->hRB->GetEntityCount(sx, sy, ex - 1, ey - 1);
        int startx = (sx - (sx % plane->GetPlaneWidth())) * plane->GetTileWidth() * fZoom - cammx,
            starty = (sy - (sy % plane->GetPlaneHeight())) * plane->GetTileHeight() * fZoom - cammy;
        for (int y = starty;
             (plane->GetFlag(WWD::Flag_p_YWrapping) && y < vPort->GetHeight() ||
              !plane->GetFlag(WWD::Flag_p_YWrapping) && y == starty);
             y += (plane->GetPlaneHeightPx() * fZoom)) {
            for (int x = startx;
                 (plane->GetFlag(WWD::Flag_p_XWrapping) && x < vPort->GetWidth() ||
                  !plane->GetFlag(WWD::Flag_p_XWrapping) && x == startx);
                 x += (plane->GetPlaneWidthPx() * fZoom)) {
                hPlaneData[pl]->hRB->Render(x, y, fZoom);
            }
        }
    }*/

    bool ghosting = false;
    for (auto & i : vTileGhosting)
        if (i.pl == plane) {
            ghosting = true;
            break;
        }

    std::sort(std::begin(vTileGhosting), std::end(vTileGhosting), [](TileGhost& a, TileGhost& b) {
        if (a.y == b.y) return a.x < b.x;
        return a.y < b.y;
    });
    auto tgIterator = vTileGhosting.begin();

    float th = plane->GetTileHeight() * fZoom,
          tw = plane->GetTileWidth() * fZoom,
          posY = floor(sy * th - cammy);

    bool pickerHighlight = false;
    if (!bUsingBuffer || ghosting) {
        const DWORD ownColor = col;
        const bool dimCopies = plane->GetFlag(WWD::Flag_p_MainPlane) && GetRoomScene();
        for (int y = sy; y < ey; y++, posY += th) {
            float posX = floor(sx * tw - cammx);
            for (int x = sx; x < ex; x++, posX += tw) {
                WWD::Tile* tile = plane->GetTile(x, y);
                if (dimCopies)
                    col = x < 0 || y < 0 || x >= plane->GetPlaneWidth() || y >= plane->GetPlaneHeight() ? LOOPED_COPY_COLOR : ownColor;
                if (ghosting) {
                    bool ghosted = false;
                    int cx = plane->GetFlag(WWD::Flag_p_XWrapping) ? plane->ClampX(x) : x,
                        cy = plane->GetFlag(WWD::Flag_p_YWrapping) ? plane->ClampY(y) : y;
                    while (tgIterator != vTileGhosting.end() && (cy > tgIterator->y || (cy == tgIterator->y && cx > tgIterator->x)))
                        ++tgIterator;

                    if (tgIterator != vTileGhosting.end()) {
                        if (tgIterator->id == EWW_TILE_HIGHLIGHT) {
                            if (plane == tgIterator->pl && x == tgIterator->x && y == tgIterator->y) {
                                pickerHighlight = true;
                                if (tile->IsInvisible()) {
                                    tgIterator->id = EWW_TILE_ERASE;
                                }
                                else if (tile->IsFilled()) {
                                    tgIterator->id = EWW_TILE_FILL;
                                }
                                else {
                                    tgIterator->id = tile->GetID();
                                }
                            }
                        } else if (cy == tgIterator->y && cx == tgIterator->x && plane == tgIterator->pl) {
                            if (tgIterator->id == EWW_TILE_ERASE && bGhostsAreFinal) {
                                ghosted = true;
                            } else if (tgIterator->id >= 0 && (tgIterator->id != tile->GetID() || tile->IsInvisible() || tile->IsFilled())) {
                                auto *ctile = hTileset->GetSet(plane->GetImageSet(0))->GetTile(tgIterator->id);
                                hgeSprite *spr = ctile ? ctile->GetImage() : GV->sprUnknownTile;
                                spr->SetColor(bGhostsAreFinal ? col : SETA(col, 160));
                                spr->SetHotSpot(0, 0);
                                spr->RenderEx(posX, posY, 0, fZoom + 0.0001);
                                if (bDrawTileProperties && pl == GetActivePlaneID()) {
                                    DrawTileAttributes(tgIterator->id, posX, posY, fZoom, fZoom);
                                }
                                ghosted = true;
                            } else if (tgIterator->id == EWW_TILE_ERASE && !tile->IsInvisible()) {
                                hge->Gfx_RenderLine(posX, posY, posX + tw, posY, TILE_ERASER_PREVIEW_COLOR_DARK);
                                hge->Gfx_RenderLine(posX, posY + th, posX + tw, posY + th, TILE_ERASER_PREVIEW_COLOR_DARK);
                                hge->Gfx_RenderLine(posX, posY - 1, posX - 1, posY + th, TILE_ERASER_PREVIEW_COLOR_DARK);
                                hge->Gfx_RenderLine(posX + tw, posY - 1, posX + tw, posY + th, TILE_ERASER_PREVIEW_COLOR_DARK);

                                hge->Gfx_RenderLine(posX, posY + 1, posX + tw - 1, posY + 1, TILE_ERASER_PREVIEW_COLOR_BRIGHT);
                                hge->Gfx_RenderLine(posX + 1, posY + th - 1, posX + tw - 1, posY + th - 1, TILE_ERASER_PREVIEW_COLOR_BRIGHT);
                                hge->Gfx_RenderLine(posX + 1, posY + 1, posX + 1, posY + th - 1, TILE_ERASER_PREVIEW_COLOR_BRIGHT);
                                hge->Gfx_RenderLine(posX + tw - 1, posY + 1, posX + tw - 1, posY + th - 1, TILE_ERASER_PREVIEW_COLOR_BRIGHT);
                                ghosted = true;
                            } else if (tgIterator->id == EWW_TILE_FILL && !tile->IsFilled()) {
                                SHR::SetQuad(&q, SETA(hDataCtrl->GetPalette()->GetColor(plane->GetFillColor()), 160),
                                             posX, posY, ceil(posX + tw), ceil(posY + th));
                                hge->Gfx_RenderQuad(&q);
                                ghosted = true;
                            }
                        }
                    }
                    
                    if (plane->GetFlags() & WWD::Flag_p_XWrapping && cx == plane->GetPlaneWidth() - 1) {
                        tgIterator = vTileGhosting.begin();
                    }

                    if (ghosted) continue;
                }

                //if (!bUsingBuffer)
                if (tile->IsFilled()) {
                    SHR::SetQuad(&q, SETA(hDataCtrl->GetPalette()->GetColor(plane->GetFillColor()), GETA(col)),
                                    posX, posY, ceil(posX + tw), ceil(posY + th));
                    hge->Gfx_RenderQuad(&q);
                    rcount++;
                } else if (!tile->IsInvisible()) {
                    hgeSprite *spr;
                    //uint16_t imgSetIndex = tile->GetID() >> 16;
                    uint16_t id = tile->GetID();
                    cTile *tileImg = hTileset->GetTile(plane->GetImageSet(0), id);
                    if (!tileImg) {
                        GV->sprUnknownTile->RenderEx(posX, posY, 0, fZoom);
                        char tmp[32];
                        sprintf(tmp, "ID#%d", plane->GetTile(x, y)->GetID());
                        // Only as much as fits in the tile.
                        const char *text = tmp;
                        if (GV->fntMyriad16->GetStringWidth(text) > tw) text += 3;
                        if (GV->fntMyriad16->GetStringWidth(text) > tw || GV->fntMyriad16->GetHeight() > th) text = "";
                        GV->fntMyriad16->SetColor(0x99FFFFFF);
                        GV->fntMyriad16->Render(posX + plane->GetTileWidth() / 2 * fZoom,
                                                posY + plane->GetTileHeight() * 0.75 * fZoom - 10,
                                                HGETEXT_CENTER,
                                                text, 0);
                    } else {
                        spr = tileImg->GetImage();
                        spr->SetColor(col);
                        spr->SetFlip(0, 0);
                        spr->SetHotSpot(0, 0);
                        spr->RenderEx(posX, posY, 0, fZoom + 0.0001);
                    }

                    if (bDrawTileProperties && pl == GetActivePlaneID()) {
                        DrawTileAttributes(tile->GetID(), posX, posY, fZoom + 0.0001, fZoom);
                    }
                    rcount++;
                }

                //if (bUsingBuffer) continue;

                if (hPlaneData[pl]->bDrawBoundary && x == 0) {
                    hge->Gfx_RenderLine(posX, std::max(0.f, -cammy), posX, endplaney, ARGB(GETA(col), 255, 0, 255));
                }

                if (hPlaneData[pl]->bDrawBoundary && (plane->GetFlag(WWD::Flag_p_XWrapping)
                    ? x % plane->GetPlaneWidth() == plane->GetPlaneWidth() - 1
                    : x == plane->GetPlaneWidth() - 1)) {
                    hge->Gfx_RenderLine(floor(posX + tw), std::max(0.f, -cammy),
                                        floor(posX + tw), endplaney,
                                        ARGB(GETA(col), 255, 0, 255));
                } else if (hPlaneData[pl]->bDrawGrid) {
                    hge->Gfx_RenderLine(floor(posX + tw), std::max(0.f, -cammy),
                                        floor(posX + tw), endplaney,
                                        ARGB(GETA(col), 255, 255, 255));
                }
            }
            //if (bUsingBuffer) continue;

            if (hPlaneData[pl]->bDrawBoundary && y == 0) {
                hge->Gfx_RenderLine(std::max(0.f, -cammx), posY, endplanex, posY, ARGB(GETA(col), 255, 0, 255));
            }

            if (hPlaneData[pl]->bDrawBoundary && (plane->GetFlag(WWD::Flag_p_YWrapping)
                ? y % plane->GetPlaneHeight() == plane->GetPlaneHeight() - 1
                : y == plane->GetPlaneHeight() - 1)) {
                hge->Gfx_RenderLine(std::max(0.f, -cammx), floor(posY + th), endplanex,
                                    floor(posY + th), ARGB(GETA(col), 255, 0, 255));
            } else if (hPlaneData[pl]->bDrawGrid)
                hge->Gfx_RenderLine(std::max(0.f, -cammx), floor(posY + th), endplanex,
                                    floor(posY + th), ARGB(GETA(col), 255, 255, 255));

            if (ghosting && plane->GetFlags() & WWD::Flag_p_YWrapping && y % plane->GetPlaneHeight() == plane->GetPlaneHeight() - 1) {
                tgIterator = vTileGhosting.begin();
            }
        }
    }

    if (pickerHighlight) {
        for (auto & highlight : vTileGhosting) {
            float posX = highlight.x * tw - cammx, posY = highlight.y * th - cammy;

            hge->Gfx_RenderLine(posX, posY, posX + tw, posY, GV->colLineDark);
            hge->Gfx_RenderLine(posX, posY + th, posX + tw, posY + th, GV->colLineDark);
            hge->Gfx_RenderLine(posX, posY - 1, posX - 1, posY + th, GV->colLineDark);
            hge->Gfx_RenderLine(posX + tw, posY - 1, posX + tw, posY + th, GV->colLineDark);

            int color = (highlight.x == iTileWriteIDx && highlight.y == iTileWriteIDy) ? TILE_PICK_COLOR_SOLID : TILE_HIGHLIGHT_COLOR_SOLID;
            hge->Gfx_RenderLine(posX, posY + 1, posX + tw - 1, posY + 1, color);
            hge->Gfx_RenderLine(posX + 1, posY + th - 1, posX + tw - 1, posY + th - 1, color);
            hge->Gfx_RenderLine(posX + 1, posY + 1, posX + 1, posY + th - 1, color);
            hge->Gfx_RenderLine(posX + tw - 1, posY + 1, posX + tw - 1, posY + th - 1, color);

            char text[32];
            if (highlight.id == EWW_TILE_ERASE)
                sprintf(text, "ID: -");
            else if (highlight.id == EWW_TILE_FILL)
                sprintf(text, "ID: FILL");
            else
                sprintf(text, "ID: %d", highlight.id);
            GV->fntMyriad16->SetColor(0xFF000000);
            GV->fntMyriad16->Render(posX + tw / 2 + 1, posY + th / 2 + 1 - 8, HGETEXT_CENTER, text, 0);
            GV->fntMyriad16->SetColor(0xFFFFFFFF);
            GV->fntMyriad16->Render(posX + tw / 2, posY + th / 2 - 8, HGETEXT_CENTER, text, 0);
        }
    }

    hge->Gfx_SetClipping();

    DrawPlaneOverlay(plane);
    return rcount;
}

void State::EditingWW::RenderToViewportBuffer(bool exportImage) {
    if (hParser == NULL) {
        q.v[0].z = q.v[1].z = q.v[2].z = q.v[3].z = 1.0f;
        SHR::SetQuad(&q, 0xFF0b0b0b, 0, 0, hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT));
        hge->Gfx_RenderQuad(&q);
        return;
    }

    if (exportImage) {
        hge->Gfx_Clear(dwBG);
    } else {
        GV->sprCheckboard->SetColor(0xFFFFFFFF);
        for (int y = 0; y <= vPort->GetHeight() / 120; y++)
            for (int x = 0; x <= vPort->GetWidth() / 120; x++)
                GV->sprCheckboard->Render(x * 120, y * 120);
    }

    const auto scene = GetRoomScene();
    if (scene && !exportImage) scene->DrawBehind(*this);

    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    std::vector<cRenderableItem *> vRenderOrders;
    for (int i = 0; i < hParser->GetPlanesCount(); i++) {
        if (!hPlaneData[i]->bDraw) continue;
        vRenderOrders.push_back(new cPlaneRenderWrapper(hParser->GetPlane(i), i));

        if (hPlaneData[i]->bDrawObjects && hPlaneData[i]->ObjectData.hQuadTree != NULL) {
            std::vector<WWD::Object *> list = hPlaneData[i]->ObjectData.hQuadTree->GetObjectsByArea(
                    Scr2WrdX(hParser->GetPlane(i), vPort->GetX()),
                    Scr2WrdY(hParser->GetPlane(i), vPort->GetY()),
                    vPort->GetWidth() / fZoom,
                    vPort->GetHeight() / fZoom);
            const bool hasGhosts = structureDragged && !vObjectGhosting.empty() && hParser->GetPlane(i) == structurePlane;
            const auto isGhosted = [&](const WWD::Object *item) {
                return std::any_of(vObjectGhosting.begin(), vObjectGhosting.end(), [&](const auto &ghost) { return ghost.object == item; });
            };
            for (auto & item : list) {
                if (iActiveTool == EWW_TOOL_EDITOBJ && item == hEditObj->GetOrigObj()) continue;
                if (hasGhosts && isGhosted(item)) continue;
                vRenderOrders.push_back(new cObjectRenderWrapper(item));
            }
            if (hasGhosts)
                for (const auto &ghost : vObjectGhosting)
                    if (!ghost.isRemoved)
                        vRenderOrders.push_back(new cObjectRenderWrapper(ghost.object, ghost.x - ghost.object->GetX(),
                                                                         ghost.y - ghost.object->GetY(), true));
            if (scene && !exportImage && hParser->GetPlane(i)->GetFlag(WWD::Flag_p_MainPlane)) AddLoopedObjects(*scene, i, vRenderOrders);
        }
    }

    sort(vRenderOrders.begin(), vRenderOrders.end(), RenderableItemSortZ);

    iTilesOnScreen = 0;
    iObjectsOnScreen = 0;
    for (auto* renderItem : vRenderOrders) {
        int c = renderItem->Render();
        if (renderItem->GetType() == cRenderableItem::PlaneWrapper)
            iTilesOnScreen += c;
        else if (renderItem->GetType() == cRenderableItem::ObjectWrapper)
            iObjectsOnScreen += c;
        delete renderItem;
    }
    if (scene && !exportImage) scene->DrawFront(*this);
#ifdef DEBUG_DRAW
    hge->Gfx_RenderLine(0, 0, vPort->GetWidth(), 0, 0xFFFF00FF);
	hge->Gfx_RenderLine(0, 0, 0, vPort->GetHeight(), 0xFFFF00FF);
	hge->Gfx_RenderLine(vPort->GetWidth(), vPort->GetHeight(), vPort->GetWidth(), 0, 0xFFFF00FF);
	hge->Gfx_RenderLine(vPort->GetWidth(), vPort->GetHeight(), 0, vPort->GetHeight(), 0xFFFF00FF);
#endif
}

// Where the room loops, its objects are seen again behind its edges.
void State::EditingWW::AddLoopedObjects(const cRoomScene &scene, int planeID, std::vector<cRenderableItem *> &items) {
    auto *plane = hParser->GetPlane(planeID);
    const int width = plane->GetPlaneWidthPx(), height = plane->GetPlaneHeightPx();
    if (width <= 0 || height <= 0) return;
    const auto range = [](bool loops, float start, float length, int every) {
        return loops ? std::pair(static_cast<int>(std::floor(start / every)), static_cast<int>(std::floor((start + length) / every)))
                     : std::pair(0, 0);
    };
    const float viewWidth = vPort->GetWidth() / fZoom, viewHeight = vPort->GetHeight() / fZoom;
    const auto [firstX, lastX] = range(scene.LoopsX(), fCamX, viewWidth, width);
    const auto [firstY, lastY] = range(scene.LoopsY(), fCamY, viewHeight, height);
    for (int y = firstY; y <= lastY; ++y)
        for (int x = firstX; x <= lastX; ++x) {
            if (!x && !y) continue;
            for (auto *object : hPlaneData[planeID]->ObjectData.hQuadTree->GetObjectsByArea(
                     fCamX - x * width, fCamY - y * height, viewWidth, viewHeight))
                items.push_back(new cObjectRenderWrapper(object, x * width, y * height));
        }
}

std::shared_ptr<cRoomScene> State::EditingWW::GetRoomScene() {
    auto *document = MDI ? MDI->GetActiveDoc() : nullptr;
    if (!hParser || !document || document->hParser != hParser) return nullptr;
    if (!document->scene) document->scene = cRoomScene::Load(*hParser, GetGameScript());
    if (document->versions) document->scene->SetVisibility(document->versions->sceneVisibility);
    return document->scene;
}

void State::EditingWW::DrawWorldP() {
    int dx, dy;
    byte alpha = winWorld->getAlpha();
    winWorld->getAbsolutePosition(dx, dy);
    if (!hParser) return;
    for (const int separator : GetWorldLayout().separators) {
        const int y = dy + separator + 17;
        hge->Gfx_RenderLine(dx, y, dx + winWorld->getWidth(), y, SETA(GV->colLineBright, alpha));
        hge->Gfx_RenderLine(dx, y - 1, dx + winWorld->getWidth(), y - 1, SETA(GV->colLineDark, alpha));
    }

    /*hge->Gfx_RenderLine(dx + 400, dy + 20, dx + 400, dy + winWorld->getHeight(), SETA(GV->colLineDark, alpha));
    hge->Gfx_RenderLine(dx + 401, dy + 20, dx + 401, dy + winWorld->getHeight(), SETA(GV->colLineBright, alpha));*/
}

void State::EditingWW::DrawViewport() {
    int iCamX = fCamX, iCamY = fCamY;
    hge->Gfx_SetClipping();
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    vPort->Render();

    if (hParser != NULL) {
        int cammx = int(iCamX * (GetActivePlane()->GetMoveModX() / 100.0f) * fZoom);
        int cammy = int(iCamY * (GetActivePlane()->GetMoveModY() / 100.0f) * fZoom);
        vPort->ClipScreen();

        if (MDI->GetActiveDoc()->vGuides.size() > 0 && bShowGuideLines) {
            WWD::Plane *mainPl;
            for (int i = 0; i < hParser->GetPlanesCount(); i++)
                if (hParser->GetPlane(i)->GetFlag(WWD::Flag_p_MainPlane)) {
                    mainPl = hParser->GetPlane(i);
                    break;
                }

            for (size_t i = 0; i < MDI->GetActiveDoc()->vGuides.size(); i++) {
                stGuideLine gl = MDI->GetActiveDoc()->vGuides[i];
                if (gl.iPos < 0) continue;
                if (gl.bOrient == GUIDE_HORIZONTAL) {
                    int val = Wrd2ScrY(mainPl, gl.iPos);
                    hge->Gfx_RenderLine(vPort->GetX(), val, vPort->GetX() + vPort->GetWidth(), val, 0xFF30DBD9);
                } else {
                    int val = Wrd2ScrX(mainPl, gl.iPos);
                    hge->Gfx_RenderLine(val, vPort->GetY(), val, vPort->GetY() + vPort->GetHeight(), 0xFF30DBD9);
                }
                if (i == iManipulatedGuide && gl.iPos >= 0) {
                    GV->fntMyriad16->SetColor(0xFF000000);
                    GV->fntMyriad16->printf(mx + 14, my + 16, HGETEXT_LEFT,
                                            (gl.bOrient == GUIDE_HORIZONTAL ? "Y: %d" : "X: %d"), 0, gl.iPos);
                    GV->fntMyriad16->SetColor(0xFFFFFFFF);
                    GV->fntMyriad16->printf(mx + 15, my + 15, HGETEXT_LEFT,
                                            (gl.bOrient == GUIDE_HORIZONTAL ? "Y: %d" : "X: %d"), 0, gl.iPos);
                }
            }
        }

        DrawRooms();
        DrawStructures();

        if (vObjectsHL.empty() && !bDragSelection && conMain->getWidgetAt(mx, my) == vPort->GetWidget()) {
            if (const auto passage = FindPassage(mx, my)) {
                hge->Gfx_RenderLine(passage->x1, passage->y1, passage->x2, passage->y1, GV->colActive);
                hge->Gfx_RenderLine(passage->x2, passage->y1, passage->x2, passage->y2, GV->colActive);
                hge->Gfx_RenderLine(passage->x2, passage->y2, passage->x1, passage->y2, GV->colActive);
                hge->Gfx_RenderLine(passage->x1, passage->y2, passage->x1, passage->y1, GV->colActive);
                const auto label = GetPassageLabel(*passage);
                GV->fntMyriad16->SetColor(0xFF000000);
                GV->fntMyriad16->Render(mx + 16, my + 16, HGETEXT_LEFT, label.c_str(), 0);
                GV->fntMyriad16->SetColor(0xFFFFFFFF);
                GV->fntMyriad16->Render(mx + 15, my + 15, HGETEXT_LEFT, label.c_str(), 0);
            }
        }

        //if (!bDragSelection) {
            for (auto obj : vObjectsHL) {
                WWD::Rect box = SprBank->GetObjectRenderRect(obj);
                box.x2 += box.x1;
                box.y2 += box.y1;
                box.x1 = Wrd2ScrX(GetActivePlane(), box.x1);
                box.y1 = Wrd2ScrY(GetActivePlane(), box.y1);
                box.x2 = Wrd2ScrX(GetActivePlane(), box.x2);
                box.y2 = Wrd2ScrY(GetActivePlane(), box.y2);
                hge->Gfx_RenderLine(box.x1 - 1, box.y1, box.x2, box.y1, GV->colActive);
                hge->Gfx_RenderLine(box.x2, box.y1, box.x2, box.y2, GV->colActive);
                hge->Gfx_RenderLine(box.x2, box.y2, box.x1, box.y2, GV->colActive);
                hge->Gfx_RenderLine(box.x1, box.y2, box.x1, box.y1, GV->colActive);

                int x = Wrd2ScrX(GetActivePlane(), obj->GetX()), y = Wrd2ScrY(GetActivePlane(), obj->GetY());
                hge->Gfx_RenderLine(x - 3, y - 3, x + 3, y + 3, GV->colActive);
                hge->Gfx_RenderLine(x - 3, y + 3, x + 3, y - 3, GV->colActive);
            }
        //}

        if (iMode == EWW_MODE_OBJECT && iActiveTool == EWW_TOOL_NONE && hge->Input_GetKeyState(HGEK_ALT) &&
                iCurObjCbE != CLIPBOARD_IS_EMPTY) {
            auto *curCb = arvObjectClipboard[iCurObjCbE];
            std::vector<WWD::Object *> vRend = *curCb;

            sort(vRend.begin(), vRend.end(), ObjSortCoordZ);
            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            int diffx = Scr2WrdX(GetActivePlane(), mx), diffy = Scr2WrdY(GetActivePlane(), my);
            diffx -= (*curCb)[0]->GetParam(WWD::Param_LocationX);
            diffy -= (*curCb)[0]->GetParam(WWD::Param_LocationY);
            for (int i = 0; i < vRend.size(); i++) {
                hgeSprite *spr = SprBank->GetObjectSprite(vRend[i]);
                spr->SetColor(0x77FFFFFF);
                spr->SetFlip(vRend[i]->GetFlipX(), vRend[i]->GetFlipY(), 1);
                int rx = Wrd2ScrX(GetActivePlane(), vRend[i]->GetX() + diffx),
                    ry = Wrd2ScrY(GetActivePlane(), vRend[i]->GetY() + diffy);
                spr->RenderEx(rx, ry, 0, fZoom);
            }
        }

        if (winDuplicate->isVisible() && atoi(tfdTimes->getText().c_str()) > 0) {
            int count = atoi(tfdTimes->getText().c_str());
            int offx = atoi(tfdOffsetX->getText().c_str());
            int offy = atoi(tfdOffsetY->getText().c_str());
            for (int i = 0; i < count; i++) {
                for (auto & obj : vObjectsPicked) {
                    if (obj != hStartingPosObj) {
                        RenderObject(obj,
                                     Wrd2ScrX(GetActivePlane(), obj->GetX() + offx * (i + 1)),
                                     Wrd2ScrY(GetActivePlane(), obj->GetY() + offy * (i + 1)),
                                     0x77FFFFFF);
                    }
                }
            }
        }

        float mx, my;
        hge->Input_GetMousePos(&mx, &my);

        for (int i = 0; i < vObjectsPicked.size(); i++) {
            /*if (fnd) {
                if (iActiveTool == EWW_TOOL_EDITOBJ)
                    hEditObj->RenderObjectOverlay();
                continue;
            }*/
            WWD::Object *obj = vObjectsPicked[i];

            hgeSprite *spr = SprBank->GetObjectSprite(obj);
            if (!spr) spr = GV->sprSmiley;
            float hsx, hsy;
            spr->GetHotSpot(&hsx, &hsy);
            float sprW = spr->GetWidth() / 2, sprH = spr->GetHeight() / 2;

            hsx -= sprW;
            hsy -= sprH;

            float posX = (obj->GetX() - hsx) * fZoom,
                  posY = (obj->GetY() - hsy) * fZoom;

            sprW *= fZoom;
            sprH *= fZoom;

            if (vObjectsPicked.size() == 1) {
                const bool editing = iActiveTool == EWW_TOOL_EDITOBJ;
                const auto *type = GetObjectType(obj);
                bool bDrawObjProperties = !type || !type->Is("noDescription");
                if (!editing || !hEditObj->HasOverlay()) RenderScriptOverlay(obj, GetScriptOverlay(obj));
                if (!editing) RenderScriptOverlay(obj, GetLinkArrows(obj));
                if (editing && (hEditObj->IsMovingObject() || hEditObj->HasOverlay()) || iActiveTool == EWW_TOOL_MOVEOBJECT)
                    bDrawObjProperties = false;

                if (obj == hStartingPosObj) {
                    GV->fntMyriad16->SetColor(0xFF000000);
                    GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy - sprH,
                                            HGETEXT_LEFT, "%s", 0, GETL(Lang_StartingPlace));
                    GV->fntMyriad16->SetColor(0xFFFFFFFF);
                    GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy - sprH, HGETEXT_LEFT,
                                            "%s", 0, GETL(Lang_StartingPlace));

                    GV->fntMyriad16->SetColor(0xFF000000);
                    GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy - sprH + 15,
                                            HGETEXT_LEFT, "X: %d Y: %d", 0, obj->GetParam(WWD::Param_LocationX),
                                            obj->GetParam(WWD::Param_LocationY));
                    GV->fntMyriad16->SetColor(0xFFFFFFFF);
                    GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy - sprH + 15,
                                            HGETEXT_LEFT, "X: ~y~%d ~w~Y: ~y~%d", 0,
                                            obj->GetParam(WWD::Param_LocationX), obj->GetParam(WWD::Param_LocationY));
                } else if (bDrawObjProperties) {
                    int ioff = 15;
                    int iid = obj->GetParam(WWD::Param_ID);
                    if (iActiveTool == EWW_TOOL_EDITOBJ) {
                        iid = hEditObj->GetOrigObj()->GetParam(WWD::Param_ID);
                    }
                    GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy - sprH,
                                            HGETEXT_LEFT, "~l~%s: %d", 0, GETL(Lang_ID), iid);
                    GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy - sprH, HGETEXT_LEFT,
                                            "~w~%s: ~y~%d", 0, GETL(Lang_ID), iid);
                    if (obj->GetName()[0] != '\0' && strcmp(obj->GetLogic(), "CustomLogic") != 0) {
                        GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy + ioff - sprH,
                                                HGETEXT_LEFT, "~l~%s %s", 0, GETL(Lang_Name), obj->GetName());
                        GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                HGETEXT_LEFT, "~w~%s ~y~%s", 0, GETL(Lang_Name), obj->GetName());
                        ioff += 15;
                    }

                    if (obj->GetLogic()[0] != '\0') {
                        bool customlogic = !strcmp(obj->GetLogic(), "CustomLogic");
                        const std::string objectLabel = customlogic ? obj->GetName() : GetObjectLabel(obj);
                        const char *logicval = objectLabel.c_str();
                        if (customlogic) {
                            GV->sprIcons16[Icon16_CrazyHook]->SetColor(0xFFFFFFFF);
                            GV->sprIcons16[Icon16_CrazyHook]->Render(
                                    posX - cammx + sprW + 7 + GV->fntMyriad16->GetStringWidth(GETL(Lang_Logic)),
                                    posY + vPort->GetY() - cammy + ioff - sprH);
                        }
                        GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy + ioff - sprH,
                                                HGETEXT_LEFT, (customlogic ? "~l~%s:    %s" : "~l~%s: %s"), 0,
                                                GETL(Lang_Logic), logicval);
                        GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                HGETEXT_LEFT, (customlogic ? "~w~%s:    ~y~%s" : "~w~%s: ~y~%s"), 0,
                                                GETL(Lang_Logic), logicval);
                        ioff += 15;
                    }

                    if (obj->GetImageSet()[0] != '\0') {
                        GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy + ioff - sprH,
                                                HGETEXT_LEFT, "~l~%s: %s", 0, GETL(Lang_Graphic), obj->GetImageSet());
                        GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                HGETEXT_LEFT, "~w~%s: ~y~%s", 0, GETL(Lang_Graphic),
                                                obj->GetImageSet());
                        ioff += 15;
                    }

                    if (obj->GetAnim()[0] != '\0') {
                        GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy + ioff - sprH,
                                                HGETEXT_LEFT, "~l~%s: %s", 0, GETL(Lang_Anim), obj->GetAnim());
                        GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                HGETEXT_LEFT, "~w~%s: ~y~%s", 0, GETL(Lang_Anim), obj->GetAnim());
                        ioff += 15;
                    }

                    GV->fntMyriad16->printf(posX - cammx + sprW + 5, posY + vPort->GetY() + 1 - cammy + ioff - sprH,
                                            HGETEXT_LEFT, "~l~%s: %dx%d, Z: %d", 0,
                                            GETL(Lang_Location), obj->GetParam(WWD::Param_LocationX),
                                            obj->GetParam(WWD::Param_LocationY),
                                            obj->GetParam(WWD::Param_LocationZ));
                    GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                            HGETEXT_LEFT, "~w~%s: ~y~%d~w~x~y~%d~w~, Z: ~y~%d", 0,
                                            GETL(Lang_Location), obj->GetParam(WWD::Param_LocationX),
                                            obj->GetParam(WWD::Param_LocationY),
                                            obj->GetParam(WWD::Param_LocationZ));
                    ioff += 15;
                    if (obj->GetParam(WWD::Param_MinX) != 0 || obj->GetParam(WWD::Param_MaxX) != 0) {
                        if (obj->GetParam(WWD::Param_MinX) != 0 && obj->GetParam(WWD::Param_MaxX) != 0) {
                            GV->fntMyriad16->printf(posX - cammx + sprW + 5,
                                                    posY + vPort->GetY() + 1 - cammy + ioff - sprH, HGETEXT_LEFT,
                                                    "~l~%s: %d. %s: %d.", 0,
                                                    GETL(Lang_MinX), obj->GetParam(WWD::Param_MinX), GETL(Lang_MaxX),
                                                    obj->GetParam(WWD::Param_MaxX));
                            GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                    HGETEXT_LEFT, "~w~%s: ~y~%d~w~. %s: ~y~%d~w~.", 0,
                                                    GETL(Lang_MinX), obj->GetParam(WWD::Param_MinX), GETL(Lang_MaxX),
                                                    obj->GetParam(WWD::Param_MaxX));
                        } else if (obj->GetParam(WWD::Param_MinX) != 0 && obj->GetParam(WWD::Param_MaxX) == 0) {
                            GV->fntMyriad16->printf(posX - cammx + sprW + 5,
                                                    posY + vPort->GetY() + 1 - cammy + ioff - sprH, HGETEXT_LEFT,
                                                    "~l~%s: %d", 0,
                                                    GETL(Lang_MinX), obj->GetParam(WWD::Param_MinX));
                            GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                    HGETEXT_LEFT, "~w~%s: ~y~%d", 0,
                                                    GETL(Lang_MinX), obj->GetParam(WWD::Param_MinX));
                        } else if (obj->GetParam(WWD::Param_MinX) == 0 && obj->GetParam(WWD::Param_MaxX) != 0) {
                            GV->fntMyriad16->printf(posX - cammx + sprW + 5,
                                                    posY + vPort->GetY() + 1 - cammy + ioff - sprH, HGETEXT_LEFT,
                                                    "~l~%s: %d", 0,
                                                    GETL(Lang_MaxX), obj->GetParam(WWD::Param_MaxX));
                            GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                    HGETEXT_LEFT, "~w~%s: ~y~%d", 0,
                                                    GETL(Lang_MaxX), obj->GetParam(WWD::Param_MaxX));
                        }
                        ioff += 15;
                    }
                    if (obj->GetParam(WWD::Param_MinY) != 0 || obj->GetParam(WWD::Param_MaxY) != 0) {
                        if (obj->GetParam(WWD::Param_MinY) != 0 && obj->GetParam(WWD::Param_MaxY) != 0) {
                            GV->fntMyriad16->printf(posX - cammx + sprW + 5,
                                                    posY + vPort->GetY() + 1 - cammy + ioff - sprH, HGETEXT_LEFT,
                                                    "~l~%s: %d. %s: %d.", 0,
                                                    GETL(Lang_MinY), obj->GetParam(WWD::Param_MinY), GETL(Lang_MaxY),
                                                    obj->GetParam(WWD::Param_MaxY));
                            GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                    HGETEXT_LEFT, "~w~%s: ~y~%d~w~. %s: ~y~%d~w~.", 0,
                                                    GETL(Lang_MinY), obj->GetParam(WWD::Param_MinY), GETL(Lang_MaxY),
                                                    obj->GetParam(WWD::Param_MaxY));
                        } else if (obj->GetParam(WWD::Param_MinY) != 0 && obj->GetParam(WWD::Param_MaxY) == 0) {
                            GV->fntMyriad16->printf(posX - cammx + sprW + 5,
                                                    posY + vPort->GetY() + 1 - cammy + ioff - sprH, HGETEXT_LEFT,
                                                    "~l~%s: %d", 0,
                                                    GETL(Lang_MinY), obj->GetParam(WWD::Param_MinY));
                            GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                    HGETEXT_LEFT, "~w~%s: ~y~%d", 0,
                                                    GETL(Lang_MinY), obj->GetParam(WWD::Param_MinY));
                        } else if (obj->GetParam(WWD::Param_MinY) == 0 && obj->GetParam(WWD::Param_MaxY) != 0) {
                            GV->fntMyriad16->printf(posX - cammx + sprW + 5,
                                                    posY + vPort->GetY() + 1 - cammy + ioff - sprH, HGETEXT_LEFT,
                                                    "~l~%s: %d", 0,
                                                    GETL(Lang_MaxY), obj->GetParam(WWD::Param_MaxY));
                            GV->fntMyriad16->printf(posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH,
                                                    HGETEXT_LEFT, "~w~%s: ~y~%d", 0,
                                                    GETL(Lang_MaxY), obj->GetParam(WWD::Param_MaxY));
                        }
                        ioff += 15;
                    }

                    if (type && type->Is("treasure"))
                        RenderContents(obj, posX - cammx + sprW + 4, posY + vPort->GetY() - cammy + ioff - sprH);
                }
                GV->fntMyriad16->SetColor(0xFF000000);
            }

            WWD::Rect box = SprBank->GetObjectRenderRect(obj);
            box.x2 += box.x1;
            box.y2 += box.y1;
            box.x1 = Wrd2ScrX(GetActivePlane(), box.x1);
            box.y1 = Wrd2ScrY(GetActivePlane(), box.y1);
            box.x2 = Wrd2ScrX(GetActivePlane(), box.x2);
            box.y2 = Wrd2ScrY(GetActivePlane(), box.y2);
            DWORD col = (iActiveTool == EWW_TOOL_EDITOBJ ? hEditObj->GetHighlightColor() : GV->colActive);
            hge->Gfx_RenderLine(box.x1 - 1, box.y1, box.x2, box.y1, col);
            hge->Gfx_RenderLine(box.x2, box.y1, box.x2, box.y2, col);
            hge->Gfx_RenderLine(box.x2, box.y2, box.x1, box.y2, col);
            hge->Gfx_RenderLine(box.x1, box.y2, box.x1, box.y1, col);

            if (iActiveTool == EWW_TOOL_EDITOBJ) {
                hEditObj->RenderObjectOverlay();
            } else if (iActiveTool == EWW_TOOL_LINKOBJ) {
                RenderLinkableObjects([&](auto *other) { return GetLinkState(obj, other); }, hLinkHovered);
            } else {
                int x = Wrd2ScrX(GetActivePlane(), obj->GetX()), y = Wrd2ScrY(GetActivePlane(), obj->GetY());
                SHR::SetQuad(&q, GV->colActive, x - 2, y - 3, x + 2, y + 3);
                hge->Gfx_RenderQuad(&q);
                SHR::SetQuad(&q, GV->colActive, x - 3, y - 2, x + 3, y + 2);
                hge->Gfx_RenderQuad(&q);
                if (iActiveTool == EWW_TOOL_NONE && vObjectsPicked.size() == 1) RenderScriptHandles(obj, hDraggedHandle.handle.id);
            }
        }
        hge->Gfx_SetClipping();

        ObjectOverlay();

        vPort->ClipScreen();


#ifdef DEBUG_DRAW
                                                                                                                                if (!hPlaneData[GetActivePlaneID()]->ObjectData.bEmpty) {
			int cellw = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetContainerCellWidth(),
				cellh = hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetContainerCellHeight();
			int ioffsetx = Wrd2ScrX(GetActivePlane(), vPort->GetX()) / float(cellw),
				ioffsety = Wrd2ScrY(GetActivePlane(), vPort->GetY()) / float(cellh);
			int startx = ioffsetx * cellw,
				starty = ioffsety * cellh;
			startx = Wrd2ScrX(GetActivePlane(), startx);
			starty = Wrd2ScrY(GetActivePlane(), starty);

			for (int x = startx; x < vPort->GetX() + vPort->GetWidth(); x += cellw * fZoom) {
				if (x < 0) continue;
				hge->Gfx_RenderLine(x, vPort->GetY(), x, vPort->GetY() + vPort->GetHeight(), 0xFF00FF00);
			}
			for (int y = starty; y < vPort->GetY() + vPort->GetHeight(); y += cellh * fZoom) {
				if (y < 0) continue;
				hge->Gfx_RenderLine(vPort->GetX(), y, vPort->GetX() + vPort->GetWidth(), y, 0xFF00FF00);
			}
			GV->fntMyriad16->SetColor(0xFFFFFFFF);
			float gmx, gmy;
			hge->Input_GetMousePos(&gmx, &gmy);
			gmx = Scr2WrdX(GetActivePlane(), gmx);
			gmy = Scr2WrdY(GetActivePlane(), gmy);
			GV->fntMyriad16->printf(vPort->GetX(), vPort->GetY() + 20, HGETEXT_LEFT, "mouse cell 0x~y~%p ~w~(~y~%d~w~x~y~%d~w~)", 0,
				hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetCellByCoords(gmx, gmy),
				int(gmx / cellw), int(gmy / cellh));
		}
#endif

        float len = 0.0f;
        for (int i = 1; i < m_vMeasurePoints.size(); i++) {
            int x1 = Wrd2ScrX(GetActivePlane(), m_vMeasurePoints[i - 1].first), y1 = Wrd2ScrY(GetActivePlane(),
                                                                                              m_vMeasurePoints[i -
                                                                                                               1].second),
                    x2 = Wrd2ScrX(GetActivePlane(), m_vMeasurePoints[i].first), y2 = Wrd2ScrY(GetActivePlane(),
                                                                                              m_vMeasurePoints[i].second);
            hge->Gfx_RenderLine(x1, y1, x2, y2, 0xFFFFFFFF);
            if (cbmeasAbsoluteDistance->isSelected())
                len += DISTANCE(m_vMeasurePoints[i - 1].first, m_vMeasurePoints[i - 1].second,
                                m_vMeasurePoints[i].first, m_vMeasurePoints[i].second);
            else
                len = DISTANCE(m_vMeasurePoints[i - 1].first, m_vMeasurePoints[i - 1].second, m_vMeasurePoints[i].first,
                               m_vMeasurePoints[i].second);
            if (m_vMeasurePoints[i - 1].first < m_vMeasurePoints[i].first &&
                m_vMeasurePoints[i - 1].second < m_vMeasurePoints[i].second ||
                m_vMeasurePoints[i].first < m_vMeasurePoints[i - 1].first &&
                m_vMeasurePoints[i].second < m_vMeasurePoints[i - 1].second)
                GV->fntMyriad16->printf(x1 + (x2 - x1) / 2, y1 + (y2 - y1) / 2 - 20, HGETEXT_LEFT, "~y~%.0f~w~px", 0,
                                        len);
            else
                GV->fntMyriad16->printf(x1 + (x2 - x1) / 2, y1 + (y2 - y1) / 2, HGETEXT_LEFT, "~y~%.0f~w~px", 0, len);
        }

        if (iActiveTool == EWW_TOOL_MEASURE && m_vMeasurePoints.size() != 0 &&
            conMain->getWidgetAt(mx, my) == vPort->GetWidget()) {
            int x1 = Wrd2ScrX(GetActivePlane(), m_vMeasurePoints[m_vMeasurePoints.size() - 1].first),
                    y1 = Wrd2ScrY(GetActivePlane(), m_vMeasurePoints[m_vMeasurePoints.size() - 1].second);
            int scrx = mx, scry = my;
            if (hge->Input_GetKeyState(HGEK_SHIFT)) {
                int lenx = mx - x1, leny = my - y1;
                float ratio = float(lenx) / float(leny);
                if (ratio >= -0.50f && ratio <= 0.50) { //straight up
                    scrx = x1;
                } else if (ratio > 1.5f || ratio < -1.5f) {
                    scry = y1;
                } else if (ratio >= 0.50f && ratio <= 1.50f) {
                    if (lenx < 0 && leny < 0) {
                        int dist = std::min(abs(lenx), abs(leny));
                        scrx = x1 - dist;
                        scry = y1 - dist;
                    } else {
                        int dist = std::min(abs(lenx), abs(leny));
                        scrx = x1 + dist;
                        scry = y1 + dist;
                    }
                } else if (ratio <= -0.5 && ratio >= -1.5) {
                    if (lenx < 0) {
                        int dist = std::min(lenx, leny);
                        scrx = x1 + dist;
                        scry = y1 - dist;
                    } else {
                        int dist = std::min(lenx, leny);
                        scrx = x1 - dist;
                        scry = y1 + dist;
                    }
                }
            }
            hge->Gfx_RenderLine(x1, y1, scrx, scry, 0xFFFFFFFF);
            if (cbmeasAbsoluteDistance->isSelected())
                len += DISTANCE(m_vMeasurePoints[m_vMeasurePoints.size() - 1].first,
                                m_vMeasurePoints[m_vMeasurePoints.size() - 1].second, Scr2WrdX(GetActivePlane(), scrx),
                                Scr2WrdY(GetActivePlane(), scry));
            else
                len = DISTANCE(m_vMeasurePoints[m_vMeasurePoints.size() - 1].first,
                               m_vMeasurePoints[m_vMeasurePoints.size() - 1].second, Scr2WrdX(GetActivePlane(), scrx),
                               Scr2WrdY(GetActivePlane(), scry));
            if (x1 < scrx && y1 < scry || scrx < x1 && scry < y1)
                GV->fntMyriad16->printf(x1 + (scrx - x1) / 2, y1 + (scry - y1) / 2 - 20, HGETEXT_LEFT, "~y~%.0f~w~px",
                                        0, len);
            else
                GV->fntMyriad16->printf(x1 + (scrx - x1) / 2, y1 + (scry - y1) / 2, HGETEXT_LEFT, "~y~%.0f~w~px", 0,
                                        len);
        }

        /*if (iMode == EWW_MODE_TILE) {
            if (fCamX < 0) {
                hge->Gfx_SetClipping(vPort->GetX(), vPort->GetY(), -fCamX, vPort->GetHeight());
                for (int y = 0; y <= vPort->GetHeight() / 120; y++) {
                    GV->sprCheckboard->Render(vPort->GetX(), vPort->GetY() + y * 120);
                }
            }
            int maxX = std::max(GetActivePlane()->GetPlaneWidthPx() - vPort->GetWidth() / fZoom, -40.0f);
            if (fCamX > maxX && !(GetActivePlane()->GetFlags() & WWD::Flag_p_XWrapping)) {
                hge->Gfx_SetClipping(vPort->GetX() + vPort->GetWidth() - (fCamX - maxX), vPort->GetY(), fCamX - maxX,
                                     vPort->GetHeight());
                for (int y = 0; y <= vPort->GetHeight() / 120; y++) {
                    GV->sprCheckboard->Render(vPort->GetX() + vPort->GetWidth() - (vPort->GetWidth() % 120),
                                              vPort->GetY() + y * 120);
                }
            }
            if (fCamY < 0) {
                hge->Gfx_SetClipping(vPort->GetX(), vPort->GetY(), vPort->GetWidth(), -fCamY);
                for (int x = 0; x <= vPort->GetWidth() / 120; x++) {
                    GV->sprCheckboard->Render(vPort->GetX() + x * 120, vPort->GetY());
                }
            }
            int maxY = std::max(GetActivePlane()->GetPlaneHeightPx() - vPort->GetHeight() / fZoom, -40.0f);
            if (fCamY > maxY && !(GetActivePlane()->GetFlags() & WWD::Flag_p_YWrapping)) {
                hge->Gfx_SetClipping(vPort->GetX(), vPort->GetY() + vPort->GetHeight() - (fCamY - maxY),
                                     vPort->GetWidth(), fCamY - maxY);
                for (int x = 0; x <= vPort->GetWidth() / 120; x++) {
                    GV->sprCheckboard->Render(vPort->GetX() + x * 120,
                                              vPort->GetY() + vPort->GetHeight() - (vPort->GetHeight() % 120));
                }
            }
        }*/
        hge->Gfx_SetClipping();

        const auto *game = GetGameScript();
        if (bDrawTileProperties && game && !game->GetInfo().collisions.empty()) {
            // One line for each color, with what its first kind says about all of them.
            std::vector<const Games::Collision *> kinds;
            for (const auto &kind : game->GetInfo().collisions)
                if ((kind.left || kind.right || !kind.parts.empty()) && std::none_of(kinds.begin(), kinds.end(), [&](auto *k) { return k->color == kind.color; }))
                    kinds.push_back(&kind);
            const float left = vPort->GetX() + 10;
            float top = vPort->GetY() + vPort->GetHeight() - 20 * (kinds.size() + 1);
            const auto text = [&](float x, const char *caption) {
                GV->fntMyriad16->SetColor(0xFF000000);
                GV->fntMyriad16->Render(x + 1, top + 1, HGETEXT_LEFT, caption, 0);
                GV->fntMyriad16->SetColor(0xFFFFFFFF);
                GV->fntMyriad16->Render(x, top, HGETEXT_LEFT, caption, 0);
            };
            text(left, GETL(Lang_Legend));
            for (const auto *kind : kinds) {
                top += 20;
                text(left + 50, Games::GetText(kind->group.empty() ? kind->label : kind->group).c_str());
                SHR::SetQuad(&q, SETA(kind->color, 0x77), left, top, left + 40, top + 15);
                hge->Gfx_RenderQuad(&q);
            }
        } else if (bDrawTileProperties) {
            GV->fntMyriad16->SetColor(0xFF000000);
            GV->fntMyriad16->printf(vPort->GetX() + 11, vPort->GetY() + vPort->GetHeight() - 99, HGETEXT_LEFT,
                                    GETL(Lang_Legend), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 61, vPort->GetY() + vPort->GetHeight() - 79, HGETEXT_LEFT,
                                    GETL(Lang_PropSolid), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 61, vPort->GetY() + vPort->GetHeight() - 59, HGETEXT_LEFT,
                                    GETL(Lang_PropGround), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 61, vPort->GetY() + vPort->GetHeight() - 39, HGETEXT_LEFT,
                                    GETL(Lang_PropClimb), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 61, vPort->GetY() + vPort->GetHeight() - 19, HGETEXT_LEFT,
                                    GETL(Lang_PropDeath), 0);

            GV->fntMyriad16->SetColor(0xFFFFFFFF);
            GV->fntMyriad16->printf(vPort->GetX() + 10, vPort->GetY() + vPort->GetHeight() - 100, HGETEXT_LEFT,
                                    GETL(Lang_Legend), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 60, vPort->GetY() + vPort->GetHeight() - 80, HGETEXT_LEFT,
                                    GETL(Lang_PropSolid), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 60, vPort->GetY() + vPort->GetHeight() - 60, HGETEXT_LEFT,
                                    GETL(Lang_PropGround), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 60, vPort->GetY() + vPort->GetHeight() - 40, HGETEXT_LEFT,
                                    GETL(Lang_PropClimb), 0);
            GV->fntMyriad16->printf(vPort->GetX() + 60, vPort->GetY() + vPort->GetHeight() - 20, HGETEXT_LEFT,
                                    GETL(Lang_PropDeath), 0);

            SHR::SetQuad(&q, COLOR_SOLID, vPort->GetX() + 10, vPort->GetY() + vPort->GetHeight() - 80,
                         vPort->GetX() + 50, vPort->GetY() + vPort->GetHeight() - 65);
            hge->Gfx_RenderQuad(&q);
            SHR::SetQuad(&q, COLOR_GROUND, vPort->GetX() + 10, vPort->GetY() + vPort->GetHeight() - 60,
                         vPort->GetX() + 50, vPort->GetY() + vPort->GetHeight() - 45);
            hge->Gfx_RenderQuad(&q);
            SHR::SetQuad(&q, COLOR_CLIMB, vPort->GetX() + 10, vPort->GetY() + vPort->GetHeight() - 40,
                         vPort->GetX() + 50, vPort->GetY() + vPort->GetHeight() - 25);
            hge->Gfx_RenderQuad(&q);
            SHR::SetQuad(&q, COLOR_DEATH, vPort->GetX() + 10, vPort->GetY() + vPort->GetHeight() - 20,
                         vPort->GetX() + 50, vPort->GetY() + vPort->GetHeight() - 5);
            hge->Gfx_RenderQuad(&q);
        }
    }

    hge->Gfx_SetClipping();

    ViewportOverlay();

    if (iActiveTool == EWW_TOOL_LINKOBJ) {
        for (const auto &[shift, color] : {std::pair{0, "~l~"}, {1, "~w~"}}) {
            const int x = vPort->GetX() + 14 + shift, y = vPort->GetY() + vPort->GetHeight() - 46 + shift;
            GV->fntMyriad16->printf(x, y, HGETEXT_LEFT, "%s%s", 0, color, GETL2S("Various", "LinkObj_Info1"));
            GV->fntMyriad16->printf(x, y + 15, HGETEXT_LEFT, "%s%s", 0, color, GETL2S("Various", "LinkObj_Info2"));
        }
    } else if (iActiveTool == EWW_TOOL_ALIGNOBJ) {
        GV->fntMyriad16->printf(vPort->GetX() + 14, vPort->GetY() + vPort->GetHeight() - 31, HGETEXT_LEFT,
                                "~l~%s", 0, GETL2S("Various", "AlignObj_Info"));
        GV->fntMyriad16->printf(vPort->GetX() + 15, vPort->GetY() + vPort->GetHeight() - 30, HGETEXT_LEFT,
                                "~w~%s", 0, GETL2S("Various", "AlignObj_Info"));
    } else if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
        int yoffset = vPort->GetY() + vPort->GetHeight();

        GV->fntMyriad16->printf(vPort->GetX() + 14, yoffset - 61, HGETEXT_LEFT,
                                "~l~Shift - %s.", 0, GETL2S("Various", "MoveObj_Info1"));
        GV->fntMyriad16->printf(vPort->GetX() + 15, yoffset - 60, HGETEXT_LEFT,
                                "~y~Shift ~w~- %s.", 0, GETL2S("Various", "MoveObj_Info1"));

        GV->fntMyriad16->printf(vPort->GetX() + 14, yoffset - 46, HGETEXT_LEFT,
                                "~l~Ctrl - %s.", 0, GETL2S("Various", "MoveObj_Info2"));
        GV->fntMyriad16->printf(vPort->GetX() + 15, yoffset - 45, HGETEXT_LEFT,
                                "~y~Ctrl ~w~- %s.", 0, GETL2S("Various", "MoveObj_Info2"));

        GV->fntMyriad16->printf(vPort->GetX() + 14, yoffset - 31, HGETEXT_LEFT, "~l~Esc - %s.", 0,
                                GETL2S("Various", "MoveObj_Info3"));
        GV->fntMyriad16->printf(vPort->GetX() + 15, yoffset - 30, HGETEXT_LEFT, "~y~Esc ~w~- %s.", 0,
                                GETL2S("Various", "MoveObj_Info3"));

    }
}

void State::EditingWW::RenderArrow(int x, int y, int x2, int y2, bool finished, bool setColors, bool twoSided) {
    float len = sqrt(pow(x2 - x, 2) + pow(y2 - y, 2));

    if (setColors) {
        GV->sprArrowVerticalM->SetColor(0x77FFFFFF);
        GV->sprArrowVerticalU->SetColor(0x77FFFFFF);
        if (twoSided) GV->sprArrowVerticalD->SetColor(0x77FFFFFF);
        if (!finished) {
            GV->sprArrowVerticalU->SetColor(0x00FFFFFF, 0);
            GV->sprArrowVerticalU->SetColor(0x00FFFFFF, 1);
            GV->sprArrowVerticalU->SetColor(0x15FFFFFF, 2);
            GV->sprArrowVerticalU->SetColor(0x15FFFFFF, 3);
            GV->sprArrowVerticalM->SetColor(0xFFFFFFFF);
            GV->sprArrowVerticalM->SetColor(0x15FFFFFF, 0);
            GV->sprArrowVerticalM->SetColor(0x15FFFFFF, 1);
        }
    }
    hgeVector vec(x2 - x, y2 - y);
    vec.Normalize();
    float rot = atan2f(vec.x, vec.y);
    if ((twoSided && len < 80.0f * fZoom) || len < 40.0f * fZoom) {
        if (twoSided) {
            GV->sprArrowVerticalD->RenderEx(x + (x2 - x) / 2, y + (y2 - y) / 2, rot * -1 - M_PI, fZoom);
            GV->sprArrowVerticalU->RenderEx(x + (x2 - x) / 2, y + (y2 - y) / 2, rot * -1 - M_PI, fZoom);
        } else {
            if (x2 > x) x -= 20 * fZoom; else x += 20 * fZoom;
            if (y2 > y) y -= 20 * fZoom; else y += 20 * fZoom;
            GV->sprArrowVerticalU->RenderEx(x + (x2 - x) / 2, y + (y2 - y) / 2, rot * -1 - M_PI, fZoom);
        }
        return;
    }
    len -= 38.0f * fZoom;

    if (twoSided) {
        len -= 38.0f * fZoom;
    }

    vec.x = 0;
    vec.y = len;
    vec.Rotate(rot);
    rot *= -1;
    rot -= M_PI;

    if (twoSided) {
        hgeVector vec2(0, 38.0f * fZoom);
        vec2.Rotate(rot);
        x -= vec2.x;
        y -= vec2.y;
        GV->sprArrowVerticalD->RenderEx(x, y, rot, fZoom);
    }
    GV->sprArrowVerticalM->RenderEx(x, y, rot, fZoom, len / 128.0f);
    GV->sprArrowVerticalU->RenderEx(x - vec.x, y + vec.y, rot, fZoom);
}

bool State::EditingWW::Render() {
    hmbObject->UpdateIcons();
    SHR::SetQuad(&q, 0xFF2f2f2f, 0, 0, hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT));
    hge->Gfx_RenderQuad(&q);

    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    if (hParser != NULL) {
#ifdef WAPMAP_ENABLE_IMGUI
        SHR::SetQuad(&q, 0xFF0b0b0b, 0, LAY_MDI_Y,
                     hge->System_GetState(HGE_SCREENWIDTH),
                     hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H);
        hge->Gfx_RenderQuad(&q);
#else
        SHR::SetQuad(&q, 0xFF0b0b0b,
                     0, vPort->GetY() + vPort->GetHeight(), hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H);
        hge->Gfx_RenderQuad(&q);
        SHR::SetQuad(&q, 0xFF0b0b0b,
                     vPort->GetWidth(), vPort->GetY(), hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H);
        hge->Gfx_RenderQuad(&q);
#endif

        MDI->Render();

#ifndef WAPMAP_ENABLE_IMGUI
        //mode bar underlay
        hge->Gfx_RenderLine(1, LAY_APPMENU_Y + LAY_APPMENU_H, hge->System_GetState(HGE_SCREENWIDTH) - 1,
                            LAY_APPMENU_Y + LAY_APPMENU_H, GV->colOutline);
#endif

#ifndef WAPMAP_ENABLE_IMGUI
        if (hmbActive != 0)
            for (int x : hmbActive->vSeparators) {
                hge->Gfx_RenderLine(x, LAY_MODEBAR_Y + 2,
                                    x, LAY_MODEBAR_Y + LAY_MODEBAR_H - 3,
                                    GV->colBaseDark);
            }

        int wx = -1, wy = -1, tx = -1, ty = -1;
        if (conMain->getWidgetAt(mx, my) == vPort->GetWidget()) {
            wx = Scr2WrdX(GetActivePlane(), mx);
            wy = Scr2WrdY(GetActivePlane(), my);
            tx = (wx / GetActivePlane()->GetTileWidth()) % GetActivePlane()->GetPlaneWidth();
            ty = (wy / GetActivePlane()->GetTileHeight()) % GetActivePlane()->GetPlaneHeight();
        }
        int x = butMicroObjectCB->getX() + butMicroObjectCB->getWidth() + 10,
            y = hge->System_GetState(HGE_SCREENHEIGHT) - (LAY_STATUS_H - GV->fntMyriad16->GetHeight() / 2) - 1;
        std::string text = GETL2S("Various", "TilesOnScreen");
#define RENDER_STATUS_VALUE(valName) text += " ~w~"; text += valName; \
        GV->fntMyriad16->SetColor(0xAAe1e1e1); \
        GV->fntMyriad16->Render(x, y, HGETEXT_LEFT, text.c_str(), 0); \
        x += GV->fntMyriad16->GetStringWidth(text.c_str()) + 20; \
        hge->Gfx_RenderLine(x - 10, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H + 2, x - 10, \
                            hge->System_GetState(HGE_SCREENHEIGHT) - 3, GV->colLineBright);
        RENDER_STATUS_VALUE(std::to_string(iTilesOnScreen));
        text = GETL2S("Various", "ObjectsOnScreen");
        RENDER_STATUS_VALUE(std::to_string(iObjectsOnScreen));
        text = GETL2S("Various", "WorldMousePosition");
        RENDER_STATUS_VALUE(std::to_string(wx) + 'x' + std::to_string(wy));
        text = GETL2S("Various", "TileMousePosition");
        RENDER_STATUS_VALUE(std::to_string(tx) + 'x' + std::to_string(ty));
        text = "FPS:";
        RENDER_STATUS_VALUE(std::to_string(hge->Timer_GetFPS()));
        GV->fntMyriad16->Render(hge->System_GetState(HGE_SCREENWIDTH) - 200,
                                y, HGETEXT_RIGHT, GETL2S("Various", "Zoom"),
                                0);
        GV->fntMyriad16->printf(hge->System_GetState(HGE_SCREENWIDTH) - 170,
                                y, HGETEXT_RIGHT, "%.1fx", 0, fZoom);
#endif
    }
#ifdef SHOWMEMUSAGE
    GV->UpdateMemUsage();
	EnterCriticalSection(&GV->csMemUsage);
	//GV->fntMyriad16->printf(840, 25, HGETEXT_LEFT, "~l~Mem: ~y~%s~l~MB", 0, GV->szMemUsage);
	LeaveCriticalSection(&GV->csMemUsage);
#endif

    //lower bar
    hge->Gfx_RenderLine(0, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H, hge->System_GetState(HGE_SCREENWIDTH),
                        hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H, GV->colOutline);

    try {
        gui->draw();
    }
    catch (gcn::Exception &exc) {
        GV->Console->Printf("~r~Guichan exception: ~w~%s (%s:%d)", exc.getMessage().c_str(), exc.getFilename().c_str(),
                            exc.getLine());
    }

    Platform::SetWindowRounded(0, !bMaximized);
    if (!bMaximized) {
        const float width = static_cast<float>(hge->System_GetState(HGE_SCREENWIDTH));
        const float height = static_cast<float>(hge->System_GetState(HGE_SCREENHEIGHT));
        hge->Gfx_RenderLine(1, 1, width - 1, 1, GV->colOutline);
        hge->Gfx_RenderLine(1, 1, 1, height - 1, GV->colOutline);
        hge->Gfx_RenderLine(1, height, width - 1, height, GV->colOutline);
        hge->Gfx_RenderLine(width, 1, width, height - 1, GV->colOutline);
    }

    hge->Gfx_SetTransform(0, 0, 0, 0, 0, 1, 1);
    hge->Gfx_SetClipping();
    GV->sprLogoCaption->SetColor(0xFFFFFFFF);
    GV->sprLogoCaption->Render(8, 5);

    int appBarX = hge->System_GetState(HGE_SCREENWIDTH)
                  - LAY_APP_BUTTONS_COUNT * LAY_APP_BUTTON_W - bMaximized * 2;
    for (int i = 0; i < LAY_APP_BUTTONS_COUNT; i++) {
        if (mx > appBarX && mx < appBarX + LAY_APP_BUTTON_W
            && my > 0 && my < LAY_APPMENU_H) {
            if (fAppBarTimers[i] < 0.2f) {
                fAppBarTimers[i] += hge->Timer_GetDelta();
                if (fAppBarTimers[i] > 0.2f) fAppBarTimers[i] = 0.2f;
            }
        } else if (fAppBarTimers[i] > 0.0f) {
            fAppBarTimers[i] -= hge->Timer_GetDelta();
            if (fAppBarTimers[i] < 0.0f) fAppBarTimers[i] = 0.0f;
        }

        SHR::SetQuad(&q, SETA(0xFFFFFF, fAppBarTimers[i] * 5.0f * 20.f),
                     appBarX, 0, appBarX + LAY_APP_BUTTON_W, LAY_APPMENU_H);
        hge->Gfx_RenderQuad(&q);

        const int iconIndex = (bMaximized && i == 1) ? 3 : i;
        GV->hGfxInterface->sprAppBar[iconIndex]->SetColor(0xFFFFFFFF);
        GV->hGfxInterface->sprAppBar[iconIndex]->Render(appBarX + 10, 5);
        appBarX += LAY_APP_BUTTON_W;
    }

    if (hParser == NULL) {
        /*if (MDI->GetDocsCount()) {
            int x = vPort->GetX() + 8, y = vPort->GetY() + 8;

            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            if (mx > x && my > y && mx < x + 32 && my < y + 32) {
                if (hge->Input_GetKeyState(HGEK_LBUTTON)) {
                    MDI->BackToLastActive();
                }

                fHomeBackButTimer += hge->Timer_GetDelta();
                if (fHomeBackButTimer > 0.2) {
                    fHomeBackButTimer = 0.2;
                }
            } else if (fHomeBackButTimer > 0.0) {
                fHomeBackButTimer -= hge->Timer_GetDelta();
                if (fHomeBackButTimer < 0.0) {
                    fHomeBackButTimer = 0.0;
                }
            }

            GV->sprHomepageBackButton->SetColor(SETA(0xFFFFFF, 0x77 + 0x77 * fHomeBackButTimer * 5.f));
            GV->sprHomepageBackButton->Render(x, y);
        }*/
    } else {
        if (_isOnTop()) {
            if (bShowTileCb)
                RenderTileClipboardPreview();
            else if (bShowObjCb)
                RenderObjClipboardPreview();

            hInvCtrl->DrawDraggedObject();
        } else {
#ifndef WAPMAP_ENABLE_IMGUI
            q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = 0x77000000;

            q.v[0].x = q.v[3].x = 0;
            q.v[0].y = q.v[1].y = 0;
            q.v[1].x = q.v[2].x = hge->System_GetState(HGE_SCREENWIDTH);
            q.v[2].y = q.v[3].y = hge->System_GetState(HGE_SCREENHEIGHT);

            hge->Gfx_RenderQuad(&q);
#endif
        }
    }

    if (_isOnTop() && fade_iAction < 3) {
        q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = 0xFF000000;
        q.v[0].x = q.v[3].x = 0;
        q.v[0].y = q.v[1].y = LAY_MODEBAR_Y;
        q.v[1].x = q.v[2].x = hge->System_GetState(HGE_SCREENWIDTH);
        q.v[2].y = q.v[3].y = hge->System_GetState(HGE_SCREENHEIGHT);
        hge->Gfx_RenderQuad(&q);

        GV->RenderLogoWithVersion(hge->System_GetState(HGE_SCREENWIDTH) / 2, hge->System_GetState(HGE_SCREENHEIGHT) / 2);

        if (fade_iAction == 1) {
            q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = ARGB(int(fade_fAlpha), 0, 0, 0);

            hge->Gfx_RenderQuad(&q);
        }
    } else if (_isOnTop() && fade_iAction == 3) {
        q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = ARGB(255 - int(fade_fAlpha), 0, 0, 0);
        q.v[0].x = q.v[3].x = 0;
        q.v[0].y = q.v[1].y = LAY_MODEBAR_Y;
        q.v[1].x = q.v[2].x = hge->System_GetState(HGE_SCREENWIDTH);
        q.v[2].y = q.v[3].y = hge->System_GetState(HGE_SCREENHEIGHT);
        hge->Gfx_RenderQuad(&q);

        GV->RenderLogoWithVersion(hge->System_GetState(HGE_SCREENWIDTH) / 2, hge->System_GetState(HGE_SCREENHEIGHT) / 2, 255 - int(fade_fAlpha));
    }

    if (draggedFilesIn) {
        SHR::SetQuad(&q, 0xEE000000,
                     0, LAY_VIEWPORT_Y, hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT));
        hge->Gfx_RenderQuad(&q);

        auto& files = hge->System_GetDraggedFiles();

        int x = hge->System_GetState(HGE_SCREENWIDTH) / 2, y = hge->System_GetState(HGE_SCREENHEIGHT) / 2 + 18;

        if (!files.empty()) {
            y -= static_cast<int>(std::min<std::size_t>(files.size(), 10)) * 9;
            GV->fntMyriad16->Render(x, y, HGETEXT_CENTER, GETL(Lang_FilesDragged_MapsToOpen), 0);

            int maxW = 0;
            for (const auto& filepath : files) {
                int w = GV->fntMyriad16->GetStringWidth(filepath.c_str(), false);
                if (w > maxW) {
                    maxW = w;
                }
            }

            if (maxW > 500) {
                maxW = 500;
            }

            x -= maxW / 2 + 10;
            y += 18 * 2;

            int i = 0;
            for (const auto& filepath : files) {
                sprDraggedFileIcon[i++]->Render(x, y);

                if (maxW == 500 && GV->fntMyriad16->GetStringWidth(filepath.c_str()) > 500) {
                    std::string temp(filepath);
                    do {
                        temp.erase(0, 5);
                    } while (GV->fntMyriad16->GetStringWidth(temp.c_str()) > 490);
                    temp.insert(0, "(...)");
                    GV->fntMyriad16->Render(x + 20, y, HGETEXT_LEFT, temp.c_str(), 0);
                } else {
                    GV->fntMyriad16->Render(x + 20, y, HGETEXT_LEFT, filepath.c_str(), 0);
                }

                y += 18;

                if (i == 10) {
                    GV->fntMyriad16->printf(x + maxW / 2, y, HGETEXT_CENTER,
                                            GETL(Lang_FilesDragged_AndMore), 0, files.size() - i);
                    break;
                }
            }
        } else {
            GV->fntMyriad16->Render(x, y, HGETEXT_CENTER, GETL(Lang_FilesDragged_Unsupported), 0);
        }
    }

    if (GV->bWinter) {
        if (fade_iAction == 2) {
            GV->sprSnowflake->SetColor(ARGB(255 - int(fade_fAlpha), 255, 255, 255));
        }

        float dt = hge->Timer_GetTime() * 37.f;
#define SNOWFLAKES_COUNT 12
        int w = hge->System_GetState(HGE_SCREENWIDTH) / SNOWFLAKES_COUNT,
            h = hge->System_GetState(HGE_SCREENHEIGHT) + 32;
        for (int i = 0; i < SNOWFLAKES_COUNT; ++i) {
            dt += i * 240;
            float x = (0.5f + i + 0.4f * sin(dt * 0.01f)) * w,
                  y = -16.f + int((dt * (i % 2 ? 2.5f : 4.f) + abs(sin(dt * 0.3f))) + i * (h * 0.66f)) % h;
            GV->sprSnowflake->RenderEx(x, y, sin(dt * 0.0001f) * 90, (i % 2 ? 0.5f : 0.3f));
        }
    }

#ifdef CONF_WATERMARK
    GV->fntMyriad80->SetColor(ARGB(64, 255, 255, 255));
	GV->fntMyriad80->Render(vPort->GetX() + vPort->GetWidth() - 5, vPort->GetY() + vPort->GetHeight() - 80, HGETEXT_RIGHT, CONF_WATERMARK);
#endif
    return false;
}

void State::EditingWW::DrawObjSearch() {
    if (strlen(winobjseaName->getText().c_str()) != 0) {
        //if( !(!strcmp(szObjSearchBuffer, winobjseaName->getText().c_str())) ){
        //}
        if (szObjSearchBuffer == NULL || !(!strcmp(szObjSearchBuffer, winobjseaName->getText().c_str()))) {
            if (szObjSearchBuffer != NULL)
                delete[] szObjSearchBuffer;
            szObjSearchBuffer = new char[strlen(winobjseaName->getText().c_str()) + 1];
            strcpy(szObjSearchBuffer, winobjseaName->getText().c_str());
            UpdateSearchResults();
        }
    } else {
        if (szObjSearchBuffer != NULL) {
            delete[] szObjSearchBuffer;
            szObjSearchBuffer = NULL;
            UpdateSearchResults();
        }
        return;
    }
    int fx, fy, fw, fh;
    winSearchObj->getAbsolutePosition(fx, fy);
    fx += 8;
    fy += 123;
    fw = winSearchObj->getWidth() - 26;
    fh = sliSearchObj->getHeight() - 3;
    hge->Gfx_SetClipping(fx, fy, fw, fh);
    double fSliVal = sliSearchObj->getValue();
    int startindex = (sliSearchObj->isVisible() ? fSliVal : 0) / 140;

    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    bool bHasMouse = conMain->getWidgetAt(mx, my) == winSearchObj;

    if (bHasMouse && sliSearchObj->isVisible() && mx > fx && my > fy && mx < fx + fw && my < fy + fh) {
        sliSearchObj->setValue(sliSearchObj->getValue() - hge->Input_GetMouseWheel() * 140);
    }

    fy += 5;

    GV->sprCheckboard->SetColor(0xFFFFFFFF);
    for (int i = startindex; i < startindex + 4; i++) {
        if (i < 0) continue;
        if (i >= vObjSearchResults.size()) break;
        WWD::Object *obj = 0;
        if (vObjSearchResults[i].first < GetActivePlane()->GetObjectsCount()) {
            obj = GetActivePlane()->GetObjectByIterator(vObjSearchResults[i].first);
            if (obj->GetParam(WWD::Param_ID) != vObjSearchResults[i].second) obj = 0;
        }
        if (!obj) {
            continue;
        }
        hgeSprite *spr = SprBank->GetObjectSprite(obj);
        spr->SetColor(0xFFFFFFFF);
		spr->SetFlip(GetUserDataFromObj(obj)->GetFlipX(), GetUserDataFromObj(obj)->GetFlipY(), true);
        float fScale = 1;
        if (spr->GetWidth() > 130 || spr->GetHeight() > 130)
            fScale = 130 / (spr->GetWidth() > spr->GetHeight() ? spr->GetWidth() : spr->GetHeight());
        GV->sprCheckboard->RenderStretch(fx, fy + i * 140 - fSliVal, fx + 130, fy + 130 + i * 140 - fSliVal);
        spr->RenderEx(fx + 65, fy + i * 140 - fSliVal + 65, 0, fScale);
        GV->fntMyriad16->printf(fx + 135, fy + i * 140 - fSliVal, HGETEXT_LEFT, "~w~%s: ~y~%d ~w~(#~y~%i~w~)", 0,
                                GETL2S("ObjectSearch", "ID"), obj->GetParam(WWD::Param_ID), i + 1);
        int yoffset = 20;
        if (strlen(obj->GetName()) > 0) {
            GV->fntMyriad16->printf(fx + 135, fy + i * 140 - fSliVal + yoffset, HGETEXT_LEFT, "%s: ~y~%s~w~", 0,
                                    GETL2S("ObjectSearch", "Name"), obj->GetName());
            yoffset += 20;
        }
        if (strlen(obj->GetLogic()) > 0) {
            GV->fntMyriad16->printf(fx + 135, fy + i * 140 - fSliVal + yoffset, HGETEXT_LEFT, "%s: ~y~%s~w~", 0,
                                    GETL2S("ObjectSearch", "Logic"), GetObjectLabel(obj).c_str());
            yoffset += 20;
        }
        if (strlen(obj->GetImageSet()) > 0) {
            GV->fntMyriad16->printf(fx + 135, fy + i * 140 - fSliVal + yoffset, HGETEXT_LEFT, "%s: ~y~%s~w~", 0,
                                    GETL2S("ObjectSearch", "ImageSet"), obj->GetImageSet());
            yoffset += 20;
        }
        if (strlen(obj->GetAnim()) > 0) {
            GV->fntMyriad16->printf(fx + 135, fy + i * 140 - fSliVal + yoffset, HGETEXT_LEFT, "%s: ~y~%s~w~", 0,
                                    GETL2S("ObjectSearch", "Anim"), obj->GetAnim());
            yoffset += 20;
        }
        GV->fntMyriad16->printf(fx + 135, fy + i * 140 - fSliVal + yoffset, HGETEXT_LEFT, "%s: ~y~%d~w~x~y~%d~w~", 0,
                                GETL2S("ObjectSearch", "Pos"), obj->GetParam(WWD::Param_LocationX),
                                obj->GetParam(WWD::Param_LocationY));
        yoffset += 20;

        int butx = fx + 135, buty = fy + i * 140 - fSliVal + 97, butw = butObjSearchSelect->getWidth(), buth = 33;
        if (bHasMouse && mx > butx && mx < butx + butw && my > buty && my < buty + 33 && my < fy + fh - 4) {
            if (hge->Input_GetKeyState(HGEK_LBUTTON)) {
                butObjSearchSelect->drawButton(GV->hGfxInterface, 3, butx, buty, butw, buth, 0xFFFFFFFF);
            } else {
                butObjSearchSelect->drawButton(GV->hGfxInterface, 3, butx, buty, butw, buth, 0x77FFFFFF);
            }
            if (hge->Input_KeyUp(HGEK_LBUTTON)) {
                WWD::Object *obj = GetActivePlane()->GetObjectByIterator(vObjSearchResults[i].first);
                vObjectsPicked.clear();
                vObjectsPicked.push_back(obj);
                NavigateToPoint(obj->GetX(), obj->GetY());
                vPort->MarkToRedraw();
            }
        } else {
            butObjSearchSelect->drawButton(GV->hGfxInterface, 2, butx, buty, butw, buth, 0xFFFFFFFF);
        }
        GV->fntMyriad16->Render(butx + butw / 2, buty + 8, HGETEXT_CENTER, GETL2S("ObjectSearch", "GoToObject"), 0);

        hge->Gfx_RenderLine(fx, fy + i * 140 - fSliVal + 135, fx + fw, fy + i * 140 - fSliVal + 135, GV->colLineDark);
        hge->Gfx_RenderLine(fx, fy + i * 140 - fSliVal + 136, fx + fw, fy + i * 140 - fSliVal + 136,
                            GV->colLineBright);

    }

    fy -= 5;

    hge->Gfx_SetClipping();
    if (sliSearchObj->isVisible()) {
        hge->Gfx_RenderLine(fx, fy, fx + fw, fy, 0xFF000000);
        hge->Gfx_RenderLine(fx, fy + fh, fx + fw, fy + fh, 0xFF000000);
        hge->Gfx_RenderLine(fx, fy, fx, fy + fh, 0xFF000000);
    }
}

int State::EditingWW::RenderObject(WWD::Object *hObj, int x, int y, DWORD col) {
    bool isInvisibleInGame = hObj->GetDrawFlags() & WWD::OBJ_DRAW_FLAGS::Flag_dr_NoDraw;
    std::optional<Games::Sprite> script;
    hgeSprite *spr = SprBank->GetObjectSprite(hObj, &script);
    if (!spr) spr = GV->sprSmiley;
    if (script && script->alpha < 255) col = SETA(col, GETA(col) * script->alpha / 255);
    spr->SetColor(isInvisibleInGame? col & 0xA0FFFFFF : col);
    spr->SetFlip(hObj->GetFlipX(), hObj->GetFlipY(), true);

    const auto renderParts = [&, x, y](const std::vector<Games::Sprite::Part> &parts, bool flip) {
        for (const auto &part : parts) {
            auto *sprite = SprBank->GetSprite(part.imageSet.c_str(), part.frame, part.colors);
            if (!sprite) continue;
            sprite->SetColor(col);
            sprite->SetFlip(flip, false, true);
            sprite->RenderEx(x + part.x * fZoom, y + part.y * fZoom, 0, fZoom);
        }
    };
    if (script) renderParts(script->behind, hObj->GetFlipX());

    float hx, hy;
    spr->GetHotSpot(&hx, &hy);
    if (hObj->GetFlipX()) x += (hx - spr->GetWidth() / 2) * fZoom * 2;
    if (hObj->GetFlipY()) y += (hy - spr->GetHeight() / 2) * fZoom * 2;

    if (!script) {
        spr->RenderEx(x, y, 0, fZoom);
        return 1;
    }
    for (int i = 0; i < script->copies; ++i)
        spr->RenderEx(x + (script->x + i * script->stepX) * fZoom, y + (script->y + i * script->stepY) * fZoom, 0, fZoom);
    renderParts(script->front, false);
    return script->copies;
}

void State::EditingWW::PreRender() {
#ifdef WAPMAP_ENABLE_IMGUI
    if (MDI && MDI->GetDocsCount() > 0) {
        // Runs every frame, so only the state may be stored: a document or plane
        // switch would also reset the picked brush.
        DocumentData* const activeDoc = MDI->GetActiveDoc();
        // The map may have been opened or its window resized since the last Think().
        if (activeDoc->hViewport) activeDoc->hViewport->Resize(activeDoc->iViewportWidth, activeDoc->iViewportHeight);
        KeepCameraOnMap();
        StoreDocumentState();
        UpdateScrollBars();
        const int savedActiveTool = iActiveTool;
        auto *const savedEditObj = hEditObj;
        const auto bindDocument = [this](DocumentData* doc) {
            hParser = doc->hParser;
            SprBank = doc->hSprBank;
            hTileset = doc->hTilesBank;
            hSndBank = doc->hSndBank;
            hAniBank = doc->hAniBank;
            hCustomLogics = doc->hCustomLogicBank;
            hPalettesBank = doc->hPalettesBank;
            hDataCtrl = doc->hDataCtrl;
            hPlaneData = doc->hPlaneData;
            hStartingPosObj = doc->hStartingPosObj;
            vObjectsPicked = doc->vObjectsPicked;
            iTileSelectX1 = doc->iTileSelectX1;
            iTileSelectY1 = doc->iTileSelectY1;
            iTileSelectX2 = doc->iTileSelectX2;
            iTileSelectY2 = doc->iTileSelectY2;
            fCamX = doc->fCamX;
            fCamY = doc->fCamY;
            fZoom = doc->fZoom;
            vPort = doc->hViewport;
            const int planeCount = hParser->GetPlanesCount();
            const int selectedPlane = std::clamp(doc->iSelectedPlane, 0, std::max(0, planeCount - 1));
            doc->iSelectedPlane = selectedPlane;
            hmbTile->ddActivePlane->setSelected(selectedPlane, false);
            plMain = hParser->GetMainPlane();
        };

        int activeTiles = activeDoc ? activeDoc->iTilesOnScreen : 0;
        int activeObjects = activeDoc ? activeDoc->iObjectsOnScreen : 0;
        for (int index = 0; index < MDI->GetDocsCount(); ++index) {
            DocumentData* const doc = MDI->GetDocByIt(index);
            if (!doc || !doc->hViewport) continue;
            doc->hViewport->Resize(doc->iViewportWidth, doc->iViewportHeight);
            bindDocument(doc);
            MDI->BeginRenderingDoc(index);
            struct RenderingDocGuard {
                cMDI* mdi;
                ~RenderingDocGuard() { mdi->EndRenderingDoc(); }
            } renderingDocGuard{MDI};

            iActiveTool = doc == activeDoc ? savedActiveTool : doc->objectEdit.editor ? EWW_TOOL_EDITOBJ : EWW_TOOL_NONE;
            hEditObj = doc == activeDoc ? savedEditObj : doc->objectEdit.editor;
            for (auto* plane : hPlaneData) {
                if (plane->hRB) plane->hRB->Update();
            }
            const bool redraw = doc->hViewport->NeedsRedraw();
            doc->hViewport->Update();
            if (redraw) {
                doc->iTilesOnScreen = iTilesOnScreen;
                doc->iObjectsOnScreen = iObjectsOnScreen;
            }
            if (doc == activeDoc) {
                doc->hViewport->UpdateComposite();
                activeTiles = doc->iTilesOnScreen;
                activeObjects = doc->iObjectsOnScreen;
            }
        }

        iActiveTool = savedActiveTool;
        hEditObj = savedEditObj;
        if (activeDoc) bindDocument(activeDoc);
        iTilesOnScreen = activeTiles;
        iObjectsOnScreen = activeObjects;
        return;
    }
#endif
    if (hParser != NULL)
        for (int i = 0; i < hParser->GetPlanesCount(); i++) {
            if (hPlaneData[i]->hRB != NULL)
                hPlaneData[i]->hRB->Update();
        }
    vPort->Update();
}

int State::EditingWW::RenderLayer(WWD::Plane *hPl, bool bDefaultZoom) {
    int pl = 0;
    for (int i = 0; i < hParser->GetPlanesCount(); i++)
        if (hParser->GetPlane(i) == hPl) {
            pl = i;
            break;
        }
    int rcount = 0;
    float fDrawZoom = (bDefaultZoom ? 1.0f : fZoom);
    int endplanex = hPl->GetPlaneWidth() * hPl->GetTileWidth() * fDrawZoom - 1,
        endplaney = hPl->GetPlaneHeight() * hPl->GetTileHeight() * fDrawZoom - 1;
    for (int y = 0; y < hPl->GetPlaneHeight(); y++) {
        float posy = y * hPl->GetTileHeight();
        for (int x = 0; x < hPl->GetPlaneWidth(); x++) {
            float posx = x * hPl->GetTileWidth();
            WWD::Tile* tile = hPl->GetTile(x, y);
            if (tile->IsFilled()) {
                q.v[0].col = q.v[1].col = q.v[2].col = q.v[3].col = hDataCtrl->GetPalette()->GetColor(
                        hPl->GetFillColor());
                q.v[0].z = q.v[1].z = q.v[2].z = q.v[3].z = 1.0f;
                q.v[0].x = posx;
                q.v[0].y = posy;
                q.v[1].x = q.v[0].x + hPl->GetTileWidth() * fDrawZoom;
                q.v[1].y = q.v[0].y;
                q.v[2].x = q.v[1].x;
                q.v[2].y = q.v[0].y + hPl->GetTileHeight() * fDrawZoom;
                q.v[3].x = q.v[0].x;
                q.v[3].y = q.v[2].y;
                hge->Gfx_RenderQuad(&q);
                rcount++;
            } else if (!tile->IsInvisible()) {
                hgeSprite *spr;
                //uint16_t imgSetIndex = tile->GetID() >> 16;
                uint16_t id = tile->GetID();
                cTile *p = hTileset->GetTile(hPl->GetImageSet(0), id);
                spr = p ? p->GetImage() : GV->sprBlank;
                spr->SetColor(0xFFFFFFFF);
                spr->SetFlip(0, 0);
                spr->SetHotSpot(0, 0);
                spr->RenderEx(posx, posy, 0, fDrawZoom);
                rcount++;
            }

            if (hPlaneData[pl]->bDrawBoundary &&
                ((x % hPl->GetPlaneWidth()) == hPl->GetPlaneWidth() - 1 &&
                 (hPl->GetFlags() & WWD::Flag_p_YWrapping) != 0 ||
                 (x % hPl->GetPlaneWidth()) == hPl->GetPlaneWidth() - 1 &&
                 (hPl->GetFlags() & WWD::Flag_p_YWrapping) == 0))
                hge->Gfx_RenderLine(int(posx + hPl->GetTileWidth() * fDrawZoom), 0,
                                    int(posx + hPl->GetTileWidth() * fDrawZoom), endplaney, ARGB(255, 255, 0, 255));
            else if (hPlaneData[pl]->bDrawGrid)
                hge->Gfx_RenderLine(int(posx + hPl->GetTileWidth() * fDrawZoom), 0,
                                    int(posx + hPl->GetTileWidth() * fDrawZoom), endplaney, ARGB(255, 255, 255, 255));
        }
        if (hPlaneData[pl]->bDrawBoundary &&
            ((y % hPl->GetPlaneHeight()) == hPl->GetPlaneHeight() - 1 &&
             (hPl->GetFlags() & WWD::Flag_p_YWrapping) != 0 ||
             (y % hPl->GetPlaneHeight()) == hPl->GetPlaneHeight() - 1 &&
             (hPl->GetFlags() & WWD::Flag_p_YWrapping) == 0))
            hge->Gfx_RenderLine(0, int(posy + hPl->GetTileHeight() * fDrawZoom), endplanex,
                                int(posy + hPl->GetTileHeight() * fDrawZoom), ARGB(255, 255, 0, 255));
        else if (hPlaneData[pl]->bDrawGrid)
            hge->Gfx_RenderLine(0, int(posy + hPl->GetTileHeight() * fDrawZoom), endplanex,
                                int(posy + hPl->GetTileHeight() * fDrawZoom), ARGB(255, 255, 255, 255));
    }
    return rcount;
}

void State::EditingWW::DrawSelectFillColor() {
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    int selx = -1, sely = -1;
    int baseX, baseY;
    wintpFillColor->getAbsolutePosition(baseX, baseY);
    if (mx > baseX + 6 && mx < baseX + 196 && my > baseY + 29 &&
        my < baseY + 219 /*&& ( int(my-baseY+10)%12 > 2 || int(my-baseY+10)%12 == 0 )*/) {
        selx = (mx - (baseX + 6)) / 12;
        sely = (my - (baseY + 29)) / 12;
        if (hge->Input_KeyDown(HGEK_LBUTTON) && sely * 16 + selx != GetActivePlane()->GetFillColor()) {
            UndoBegin("TileFillColor");
            UndoSnapshotFillColor(GetActivePlane());
            GetActivePlane()->SetFillColor(sely * 16 + selx);
            hPlaneData[GetActivePlaneID()]->bUpdateBuffer = true;
            UndoEnd();
            vPort->MarkToRedraw();
            MarkUnsaved();
        }
    }
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            SHR::SetQuad(&q, hDataCtrl->GetPalette()->GetColor(y * 16 + x), baseX + 6 + x * 12, baseY + 29 + y * 12,
                         baseX + 6 + x * 12 + 10, baseY + 29 + y * 12 + 10);
            hge->Gfx_RenderQuad(&q);
            if (x == selx && y == sely) {
                hge->Gfx_RenderLine(baseX + 5 + x * 12, baseY + 29 + y * 12, baseX + 6 + x * 12 + 10,
                                    baseY + 29 + y * 12, TILE_HIGHLIGHT_COLOR_SOLID);
                hge->Gfx_RenderLine(baseX + 6 + x * 12, baseY + 29 + y * 12, baseX + 6 + x * 12,
                                    baseY + 29 + y * 12 + 10, TILE_HIGHLIGHT_COLOR_SOLID);
                hge->Gfx_RenderLine(baseX + 6 + x * 12 + 11, baseY + 28 + y * 12, baseX + 6 + x * 12 + 11,
                                    baseY + 30 + y * 12 + 10, TILE_HIGHLIGHT_COLOR_SOLID);
                hge->Gfx_RenderLine(baseX + 5 + x * 12, baseY + 30 + y * 12 + 10, baseX + 6 + x * 12 + 10,
                                    baseY + 29 + y * 12 + 10, TILE_HIGHLIGHT_COLOR_SOLID);
            } else if (y * 16 + x == GetActivePlane()->GetFillColor()) {
                hge->Gfx_RenderLine(baseX + 5 + x * 12, baseY + 29 + y * 12, baseX + 6 + x * 12 + 10,
                                    baseY + 29 + y * 12, TILE_PICK_COLOR_SOLID);
                hge->Gfx_RenderLine(baseX + 6 + x * 12, baseY + 29 + y * 12, baseX + 6 + x * 12,
                                    baseY + 29 + y * 12 + 10, TILE_PICK_COLOR_SOLID);
                hge->Gfx_RenderLine(baseX + 6 + x * 12 + 11, baseY + 28 + y * 12, baseX + 6 + x * 12 + 11,
                                    baseY + 30 + y * 12 + 10, TILE_PICK_COLOR_SOLID);
                hge->Gfx_RenderLine(baseX + 5 + x * 12, baseY + 30 + y * 12 + 10, baseX + 6 + x * 12 + 10,
                                    baseY + 29 + y * 12 + 10, TILE_PICK_COLOR_SOLID);
            }
        }
    int previewcol;
    if (selx == -1 && sely == -1) {
        GV->fntMyriad16->printf(baseX + 5, baseY + 229, HGETEXT_LEFT, "~l~%s: #~y~%d", 0, GETL(Lang_ActualFillColor),
                                GetActivePlane()->GetFillColor());
        previewcol = GetActivePlane()->GetFillColor();
    } else {
        GV->fntMyriad16->printf(baseX + 5, baseY + 229, HGETEXT_LEFT, "~l~%s: #~y~%d", 0, GETL(Lang_SelectedFillColor),
                                sely * 16 + selx);
        previewcol = sely * 16 + selx;
    }
    SHR::SetQuad(&q, hDataCtrl->GetPalette()->GetColor(previewcol), baseX + 161, baseY + 229, baseX + 196, baseY + 249);
    hge->Gfx_RenderQuad(&q);
}

void State::EditingWW::DrawPlaneOverlay(WWD::Plane *hPl) {
    if (hPl == GetActivePlane() && iMode == EWW_MODE_TILE &&
        (bDragSelection || (iTileSelectX1 != -1 && iTileSelectY1 != -1))) {
        int x1, y1, x2, y2;
        if (bDragSelection) {
            float mx, my;
            hge->Input_GetMousePos(&mx, &my);
            mx = Scr2WrdX(hPl, mx);
            my = Scr2WrdY(hPl, my);
            if (iDragSelectionOrigX == mx && iDragSelectionOrigY == my) return;
            x1 = int(iDragSelectionOrigX / GetActivePlane()->GetTileWidth()) * GetActivePlane()->GetTileWidth();
            y1 = int(iDragSelectionOrigY / GetActivePlane()->GetTileHeight()) * GetActivePlane()->GetTileHeight();
            x2 = int(mx / GetActivePlane()->GetTileWidth()) * GetActivePlane()->GetTileWidth();
            y2 = int(my / GetActivePlane()->GetTileHeight()) * GetActivePlane()->GetTileHeight();
            if (x1 > x2) x1 += GetActivePlane()->GetTileWidth(); else x2 += GetActivePlane()->GetTileWidth();
            if (y1 > y2) y1 += GetActivePlane()->GetTileHeight(); else y2 += GetActivePlane()->GetTileHeight();
            x1 = Wrd2ScrXrb(hPl, x1);
            y1 = Wrd2ScrYrb(hPl, y1);
            x2 = Wrd2ScrXrb(hPl, x2);
            y2 = Wrd2ScrYrb(hPl, y2);
        } else {
            x1 = Wrd2ScrXrb(hPl, iTileSelectX1 * GetActivePlane()->GetTileWidth());
            y1 = Wrd2ScrYrb(hPl, iTileSelectY1 * GetActivePlane()->GetTileHeight());
            x2 = Wrd2ScrXrb(hPl, (iTileSelectX2 + 1) * GetActivePlane()->GetTileWidth());
            y2 = Wrd2ScrYrb(hPl, (iTileSelectY2 + 1) * GetActivePlane()->GetTileHeight());
        }

        RenderAreaRect(WWD::Rect(x1, y1, x2, y2), true);
    }
}

void State::EditingWW::ViewportOverlay() {
    hRulers->Render();

    hge->Gfx_SetClipping(vPort->GetX(), vPort->GetY(), vPort->GetWidth() - (hParser == NULL) * 2, vPort->GetHeight());
    GV->Console->Render();
    hge->Gfx_SetClipping();

    hge->Gfx_RenderLine(vPort->GetX() + 1, vPort->GetY(), vPort->GetX() + 1, vPort->GetY() + vPort->GetHeight(), SETA(0, 0xFF));
    hge->Gfx_RenderLine(vPort->GetX() + 2, vPort->GetY(), vPort->GetX() + 2, vPort->GetY() + vPort->GetHeight(), SETA(0, 0x77));

    hge->Gfx_RenderLine(vPort->GetX() + vPort->GetWidth(), vPort->GetY(), vPort->GetX() + vPort->GetWidth(), vPort->GetY() + vPort->GetHeight(), SETA(0, 0x77));

    hge->Gfx_RenderLine(vPort->GetX(), vPort->GetY() + 1, vPort->GetX() + vPort->GetWidth(), vPort->GetY() + 1, SETA(0, 0xFF));
    hge->Gfx_RenderLine(vPort->GetX(), vPort->GetY() + 2, vPort->GetX() + vPort->GetWidth(), vPort->GetY() + 2, SETA(0, 0x77));

    hge->Gfx_RenderLine(vPort->GetX(), vPort->GetY() + vPort->GetHeight(), vPort->GetX() + vPort->GetWidth(), vPort->GetY() + vPort->GetHeight(), SETA(0, 0x77));
}

void State::EditingWW::RenderCloudTip(int x, int y, int w, int h, int ax, int ay) {
    SHR::SetQuad(&q, GV->colBase & 0xAFFFFFFF, x, y, x + w, y + h);
    hge->Gfx_RenderQuad(&q);
    hgeTriple tr;
    tr.tex = 0;
    tr.blend = BLEND_DEFAULT;
    tr.v[0].col = tr.v[1].col = tr.v[2].col = GV->colBase & 0x7FFFFFFF;
    tr.v[0].z = tr.v[1].z = tr.v[2].z = 1.0f;
    tr.v[0].x = x + 25;
    tr.v[0].y = y + h;
    tr.v[1].x = x + 45;
    tr.v[1].y = y + h;
    tr.v[2].x = ax;
    tr.v[2].y = ay;
    hge->Gfx_RenderTriple(&tr);
    hge->Gfx_RenderLine(x + 25, y + h, ax, ay, 0xFF000000);
    hge->Gfx_RenderLine(x + 45, y + h, ax, ay, 0xFF000000);
    hge->Gfx_RenderLine(x, y + h, x + 25, y + h, 0xFF000000);
    hge->Gfx_RenderLine(x + 45, y + h, x + w, y + h, 0xFF000000);
    hge->Gfx_RenderLine(x, y, x + w, y, 0xFF000000);
    hge->Gfx_RenderLine(x, y, x, y + h, 0xFF000000);
    hge->Gfx_RenderLine(x + w, y, x + w, y + h, 0xFF000000);
}

void State::EditingWW::RenderTileClipboardPreview() {
    if (MDI->GetActiveDoc() == NULL)
        return;
    if (iCurTileCbE == CLIPBOARD_IS_EMPTY) {
        int len = GV->fntMyriad16->GetStringWidth(GETL2S("ClipboardPreview", "TileClipboardEmpty"));
        RenderCloudTip(10, hge->System_GetState(HGE_SCREENHEIGHT) - 70, len + 20, 20, butMicroTileCB->getX() + 12,
                       butMicroTileCB->getY() - 3);
        GV->fntMyriad16->Render(20, hge->System_GetState(HGE_SCREENHEIGHT) - 70, HGETEXT_LEFT,
                                GETL2S("ClipboardPreview", "TileClipboardEmpty"), 0);
        return;
    }

    cTileClipboardEntry *cbEntry = arTileClipboard[iCurTileCbE];

    auto *ts = hTileset->GetSet(cbEntry->imageset);
    int tileW = ts ? ts->GetTilesWidth() : 64,
        tileH = ts ? ts->GetTilesHeight() : 64;
    int sprTileW = hTileset->GetMaxTileWidth(),
        sprTileH = hTileset->GetMaxTileHeight();
    if (tileW * cbEntry->width > 400 || tileW * cbEntry->height > 400) {
        int bigger = cbEntry->width > cbEntry->height ? cbEntry->width : cbEntry->height;
        int d = 400 / bigger;
        sprTileW = d * sprTileW / tileW;
        sprTileH = d * sprTileH / tileH;
        tileW = d;
        tileH = d;
    }
    int px = 24,
        py = hge->System_GetState(HGE_SCREENHEIGHT) - (tileH * cbEntry->height) - 100;
    RenderCloudTip(px - 14, py - 10, tileW * cbEntry->width + 28, tileH * cbEntry->height + 55, butMicroTileCB->getX() + 12,
                   butMicroTileCB->getY() - 3);
    for (int i = 0, y = 0; y < cbEntry->height; y++) {
        for (int x = 0; x < cbEntry->width; x++, i++) {
            WWD::Tile* tile = &cbEntry->tiles[i];
            if (tile->IsInvisible() || tile->IsFilled())
                continue;
            uint16_t id = tile->GetID();
            int dx = px + tileW * x,
                dy = py + tileH * y;
            if (!ts) {
                GV->sprUnknownTile->RenderStretch(dx, dy, dx + tileW, dy + tileH);
                continue;
            }
            cTile *tileImg = ts->GetTile(id);
            if (!tileImg) {
                GV->sprUnknownTile->RenderStretch(dx, dy, dx + tileW, dy + tileH);
            } else {
                hgeSprite *spr = tileImg->GetImage();
                spr->SetColor(0xFFFFFFFF);
                spr->SetFlip(0, 0);
                spr->SetHotSpot(0, 0);
                spr->RenderStretch(dx, dy, dx + sprTileW, dy + sprTileH);
            }
        }
    }

    GV->fntMyriad16->printf(54, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H - 56, HGETEXT_CENTER,
            "%d/%d", 0, iCurTileCbE + 1, GetTileClipboardSize());
}

void State::EditingWW::RenderObjClipboardPreview() {
    if (MDI->GetActiveDoc() == NULL) return;
    if (iCurObjCbE == CLIPBOARD_IS_EMPTY) {
        int len = GV->fntMyriad16->GetStringWidth(GETL2S("ClipboardPreview", "ObjectClipboardEmpty"));
        RenderCloudTip(10, hge->System_GetState(HGE_SCREENHEIGHT) - 70, len + 20, 20, butMicroObjectCB->getX() + 12,
                       butMicroObjectCB->getY() - 3);
        GV->fntMyriad16->Render(20, hge->System_GetState(HGE_SCREENHEIGHT) - 70, HGETEXT_LEFT,
                                GETL2S("ClipboardPreview", "ObjectClipboardEmpty"), 0);
        return;
    }
    auto *cbEntry = arvObjectClipboard[iCurObjCbE];
    if (cbEntry == NULL)
        return;

    GV->fntMyriad16->printf(54, hge->System_GetState(HGE_SCREENHEIGHT) - LAY_STATUS_H - 56, HGETEXT_CENTER,
            "%d/%d", 0, iCurObjCbE + 1, GetObjClipboardSize());

    if (cbEntry->size() == 1) {
        hgeSprite *spr = SprBank->GetObjectSprite((*cbEntry)[0]);
        spr->SetColor(0xFFFFFFFF);
        spr->SetFlip((*cbEntry)[0]->GetFlipX(), (*cbEntry)[0]->GetFlipY(), true);
        int sizeX = spr->GetWidth() + 20;
        bool xResize = sizeX < 92;
        if (xResize)
            sizeX = 92;
        int sizeY = spr->GetHeight();
        int cx = 20, cy = hge->System_GetState(HGE_SCREENHEIGHT) - sizeY - 100;
        RenderCloudTip(10, cy - 10, sizeX, sizeY + 55, butMicroObjectCB->getX() + 12, butMicroObjectCB->getY() - 3);
        float hX = 0, hY = 0;
        SprBank->GetObjectSprite((*cbEntry)[0])->GetHotSpot(&hX, &hY);
        spr->Render(xResize ? 56 : cx + hX, cy + hY);
        return;
    }
    int sizeX = 0, sizeY = 0;
    WWD::Object *horBase = NULL, *verBase = NULL;
    {
        int minX = -1, minY = -1, maxX = -1, maxY = -1;
        for (auto & object : *cbEntry) {
            hgeSprite *spr = SprBank->GetObjectSprite(object);
            int minValX = object->GetParam(WWD::Param_LocationX) - spr->GetWidth() / 2,
                minValY = object->GetParam(WWD::Param_LocationY) - spr->GetHeight() / 2;
            if (minValX < minX || minX == -1) horBase = object;
            if (minValY < minY || minY == -1) verBase = object;
            minX = minX == -1 ? minValX : std::min(minX, minValX);
            minY = minY == -1 ? minValY : std::min(minY, minValY);
            maxX = maxX == -1 ? object->GetParam(WWD::Param_LocationX) + spr->GetWidth() / 2 : std::max(
                    maxX, int(object->GetParam(WWD::Param_LocationX) + spr->GetWidth() / 2));
            maxY = maxY == -1 ? object->GetParam(WWD::Param_LocationY) + spr->GetHeight() / 2: std::max(
                    maxY, int(object->GetParam(WWD::Param_LocationY) + spr->GetHeight() / 2));
        }
        sizeX = maxX - minX;
        sizeY = maxY - minY;
    }
    float fScale = 1.0f;
    if (sizeX > 400 || sizeY > 400) {
        fScale = 400.0f / float(sizeX > sizeY ? sizeX : sizeY);
        fScale = 400.0f / float(sizeX > sizeY ? sizeX : sizeY);
    }
    sizeX *= fScale;
    if (sizeX < 92) sizeX = 72;
    sizeY *= fScale;
    int cx = 20, cy = hge->System_GetState(HGE_SCREENHEIGHT) - sizeY - 100;
    RenderCloudTip(10, cy - 10, sizeX + 20, sizeY + 55, butMicroObjectCB->getX() + 12, butMicroObjectCB->getY() - 3);
    int baseX = horBase->GetParam(WWD::Param_LocationX) - SprBank->GetObjectSprite(horBase)->GetWidth() / 2,
        baseY = verBase->GetParam(WWD::Param_LocationY) - SprBank->GetObjectSprite(verBase)->GetHeight() / 2;
    for (auto & object : *cbEntry) {
        hgeSprite *spr = SprBank->GetObjectSprite(object);
        int offX = object->GetParam(WWD::Param_LocationX) - baseX,
            offY = object->GetParam(WWD::Param_LocationY) - baseY;
        spr->SetColor(0xFFFFFFFF);
        spr->SetFlip(object->GetFlipX(), object->GetFlipY(), true);
        spr->RenderEx(cx + offX * fScale, cy + offY * fScale, 0, fScale);
    }
}

void State::EditingWW::DrawWelcomeScreen() {
    int dx, dy;
    winWelcome->getAbsolutePosition(dx, dy);
    hge->Gfx_SetClipping();



    static const char *welcome = GETL2S("HomeScreen", "Welcome"),
                      *whatAreWeDoing = GETL2S("HomeScreen", "WhatAreWeDoing");

    GV->fntMyriad20->Render(dx, dy, HGETEXT_LEFT, welcome, true);
    dy += 30;
    GV->fntMyriad16->SetColor(0xFFE1E1E1);
    GV->fntMyriad16->Render(dx, dy, HGETEXT_LEFT, whatAreWeDoing, true);
    dy += 40;
    hge->Gfx_RenderLine(dx, dy, dx + winWelcome->getWidth() - 1, dy, GV->colLineBright);
    dy += 120;
    hge->Gfx_RenderLine(dx, dy, dx + winWelcome->getWidth() - 1, dy, GV->colLineBright);
}

void State::EditingWW::RenderAreaRect(WWD::Rect r, bool bFill, DWORD hwCol) {
    GV->sprDottedLineCorner->SetColor(hwCol);
    GV->sprDottedLineHorizontal->SetColor(hwCol);
    GV->sprDottedLineVertical->SetColor(hwCol);

    int ox, oy, ow, oh;
    hge->Gfx_GetClipping(&ox, &oy, &ow, &oh);

    if (r.x1 > r.x2) std::swap(r.x1, r.x2);
    if (r.y1 > r.y2) std::swap(r.y1, r.y2);

    int cx = std::max(ox, r.x1),
        cy = std::max(oy, r.y1),
        cx2 = r.x2 ? std::min(ox + ow, r.x2) : ox + ow,
        cy2 = r.y2 ? std::min(oy + oh, r.y2) : oy + oh;

    if (cx2 - cx < 4) {
        cx2 = cx + 4;
    }
    if (cy2 - cy < 4) {
        cy2 = cy + 4;
    }

    bool tl = true, tr = true, bl = true, br = true;

    int increment = 16;

    if (!r.x1) {
        r.x1 -= int(fCamX * fZoom) % increment;
        tl = bl = false;
    }

    if (!r.y1) {
        r.y1 -= int(fCamY * fZoom) % increment;
        tl = tr = false;
    }

    if (!r.x2) {
        r.x2 = cx2 + increment;
        tr = br = false;
    }

    if (!r.y2) {
        r.y2 = cy2 + increment;
        bl = br = false;
    }

    if (bFill) {
        SHR::SetQuad(&q, SETA(hwCol, 0x20), r.x1, r.y1, r.x2, r.y2);
        hge->Gfx_RenderQuad(&q);
    }

    int x = r.x1, y = r.y1, ex = r.x2 - (tr || br) * increment, ey = r.y2 - (bl || br) * increment;

    hge->Gfx_SetClipping(cx, cy, cx2 - cx, cy2 - cy);

    if (tl) {
        GV->sprDottedLineCorner->SetFlip(false, false);
        GV->sprDottedLineCorner->Render(x, y);
        x += 14;
        y += 14;
    }

    if (tr) {
        hge->Gfx_SetClipping(x - 6, cy, std::min(ex - cx + 16, cx2 - cx), cy2 - cy);
        GV->sprDottedLineCorner->SetFlip(true, false);
        GV->sprDottedLineCorner->Render(ex + 4, r.y1);
    }

    if (bl) {
        hge->Gfx_SetClipping(cx, y - 6, cx2 - cx, std::max(ey - cy + 16, cy2 - cy));
        GV->sprDottedLineCorner->SetFlip(false, true);
        GV->sprDottedLineCorner->Render(r.x1, ey + 4);
    }

    if (br) {
        hge->Gfx_SetClipping(x - 6, y - 6, std::min(ex - cx + 16, cx2 - cx), std::max(ey - cy + 16, cy2 - cy));
        GV->sprDottedLineCorner->SetFlip(true, true);
        GV->sprDottedLineCorner->Render(ex + 4, ey + 4);
    }

    hge->Gfx_SetClipping(cx, cy, cx2 - cx, std::min(ey - cy + 6, cy2 - cy));
    ey += 4;

    for (; y < ey; y += increment) {
        GV->sprDottedLineVertical->Render(r.x1, y);
        GV->sprDottedLineVertical->Render(r.x2 - 4, y);
    }

    hge->Gfx_SetClipping(cx, cy, std::min(ex - cx + 6, cx2 - cx), cy2 - cy);
    ex += 4;

    for (; x < ex; x += increment) {
        GV->sprDottedLineHorizontal->Render(x, r.y1);
        GV->sprDottedLineHorizontal->Render(x, r.y2 - 4);
    }

    hge->Gfx_SetClipping(ox, oy, ow, oh);
}

void State::EditingWW::DrawCrashRetrieve() {
    int dx, dy;
    conCrashRetrieve->getAbsolutePosition(dx, dy);
    GV->fntMyriad16->SetColor(0xFFe1e1e1);
    GV->fntMyriad16->Render(dx, dy, HGETEXT_LEFT, GETL2S("WinCrashRetrieve", "Label"), 0);
    int c = 0;
    for (int i = 0; i < 10; i++) {
        if (szCrashRetrieve[i] == NULL) break;
        sprCrashRetrieveIcon[i]->SetColor(0xFFffffff);
        sprCrashRetrieveIcon[i]->Render(dx, dy + 30 + 25 * i);
        GV->fntMyriad16->Render(dx + 22, dy + 30 + 25 * i, HGETEXT_LEFT, szCrashRetrieve[i], 0);
        c++;
    }
    if (szCrashRetrieveMore != NULL)
        GV->fntMyriad16->Render(dx, dy + 30 + 25 * c, HGETEXT_LEFT, szCrashRetrieveMore, 0);
}

void State::EditingWW::DrawRooms() {
    const auto *format = hParser->GetFormat();
    if (!format) return;
    const auto areas = format->GetRoomAreas();
    if (areas.empty()) return;
    const auto exits = format->GetRoomExits();
    auto *plane = hParser->GetMainPlane();
    auto *font = GV->fntMyriad16;
    const auto write = [&](int x, int y, const std::string &text, DWORD color) {
        font->SetColor(0xFF000000);
        font->Render(x + 1, y + 1, HGETEXT_LEFT, text.c_str(), 0);
        font->SetColor(color);
        font->Render(x, y, HGETEXT_LEFT, text.c_str(), 0);
    };
    // Ways are drawn after everything else, and their texts at the very end.
    struct Note { int x, y; std::string text; DWORD color; };
    std::vector<Note> notes;
    for (int i = 0; i < static_cast<int>(areas.size()); ++i) {
        const auto &room = areas[i];
        const int x1 = Wrd2ScrX(plane, room.x1), y1 = Wrd2ScrY(plane, room.y1);
        const int x2 = Wrd2ScrX(plane, room.x2), y2 = Wrd2ScrY(plane, room.y2);
        if (x2 < vPort->GetX() || y2 < vPort->GetY() || x1 > vPort->GetX() + vPort->GetWidth() || y1 > vPort->GetY() + vPort->GetHeight()) continue;
        constexpr DWORD color = 0x99FFFFFF;
        hge->Gfx_RenderLine(x1, y1, x2, y1, color);
        hge->Gfx_RenderLine(x2, y1, x2, y2, color);
        hge->Gfx_RenderLine(x2, y2, x1, y2, color);
        hge->Gfx_RenderLine(x1, y2, x1, y1, color);
        if (x2 - x1 < 48) continue; // no place for the name
        write(x1 + 4, y1 + 3, room.name, 0xFFFFFFFF);

        // Where one comes from isn't seen when that room isn't next to this one.
        std::string note;
        if (!room.reachable) note = GETL2S("Win_Rooms", "NoWayIn");
        else {
            for (const auto &exit : exits)
                if (exit.to == i && areas[exit.from].reachable) note += (note.empty() ? "" : ", ") + areas[exit.from].name;
            if (!note.empty()) note = std::string(GETL2S("Win_Rooms", "From")) + " " + note;
        }
        if (note.empty() || font->GetStringWidth(note.c_str()) > x2 - x1) continue;
        notes.push_back({x1 + 4, y1 - static_cast<int>(font->GetHeight()) - 4, note, 0xFFFFE080});
    }

    for (const auto &exit : exits) {
        const float x1 = Wrd2ScrX(plane, exit.x), y1 = Wrd2ScrY(plane, exit.y);
        const float x2 = Wrd2ScrX(plane, exit.toX), y2 = Wrd2ScrY(plane, exit.toY);
        const float length = std::hypot(x2 - x1, y2 - y1);
        if (length < 1) continue;
        const DWORD color = areas[exit.from].reachable ? 0xFFFFE080 : 0x66FFE080;
        const float dx = (x2 - x1) / length, dy = (y2 - y1) / length, head = std::min(10.f, length / 3);
        for (int i = 0; i < 2; ++i) { // two lines, to be seen on tiles
            const float ox = std::abs(dy) > std::abs(dx) ? i : 0, oy = std::abs(dy) > std::abs(dx) ? 0 : i;
            hge->Gfx_RenderLine(x1 + ox, y1 + oy, x2 + ox, y2 + oy, color);
            for (const float side : {-0.5f, 0.5f})
                hge->Gfx_RenderLine(x2 + ox, y2 + oy, x2 + ox - (dx + side * dy) * head, y2 + oy - (dy - side * dx) * head, color);
        }
        if (Wrd2ScrX(plane, areas[exit.from].x2) - Wrd2ScrX(plane, areas[exit.from].x1) < 96) continue;
        const auto text = std::string(GETL2S("Win_Rooms", "To")) + " " + areas[exit.to].name;
        // On the side of the edge that the arrow doesn't start on, so that it isn't covered.
        const bool across = exit.x == areas[exit.from].x1 || exit.x == areas[exit.from].x2;
        const int width = static_cast<int>(font->GetStringWidth(text.c_str())), height = static_cast<int>(font->GetHeight());
        if (across) notes.push_back({static_cast<int>(exit.x == areas[exit.from].x1 ? x1 + 5 : x1 - width - 5), static_cast<int>(y1 - height / 2), text, color});
        else notes.push_back({static_cast<int>(x1 - width / 2), static_cast<int>(exit.y == areas[exit.from].y1 ? y1 + 3 : y1 - height - 3), text, color});
    }
    for (const auto &[x, y, text, color] : notes) {
        hgeQuad quad{};
        quad.blend = BLEND_DEFAULT;
        SHR::SetQuad(&quad, 0xBB000000, x - 3, y - 1, x + font->GetStringWidth(text.c_str()) + 3, y + font->GetHeight() + 1);
        hge->Gfx_RenderQuad(&quad);
        write(x, y, text, color | 0xFF000000);
    }
}
