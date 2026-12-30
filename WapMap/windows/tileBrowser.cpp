#include "tileBrowser.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../../shared/commonFunc.h"
#include "../platform/platform.h"
#include "../states/imageImport.h"
#include "../databanks/tiles.h"
#include "../states/dialog.h"
#include <algorithm>

#define TILES_GROUP_SPACE 16
#define TILES_GROUP_LABEL_H 33
#define WIN_TILE_BROWSER_WIDTH 850

winTileBrowser::winTileBrowser() : cWindow(GETL2S("Win_TileBrowser", "WinCaption"), WIN_TILE_BROWSER_WIDTH, 600) {
    iSelectedTileSet = iSelectedTile = 0;
    iHighlightedTS = iHighlightedT = -1;

    labTileSets = new SHR::Lab(GETL2S("Win_TileBrowser", "Tilesets"));
    labTileSets->adjustSize();
    myWin.add(labTileSets, 8, 15);

    conTileSets = new SHR::Container();
    conTileSets->setDimension(gcn::Rectangle(0, 0, 100, 100));
    conTileSets->setOpaque(0);
    saTileSets = new SHR::ScrollArea(conTileSets, SHR::ScrollArea::SHOW_AUTO, SHR::ScrollArea::SHOW_ALWAYS);
    saTileSets->setDimension(gcn::Rectangle(0, 0, 215, 520));
    myWin.add(saTileSets, 5, 35);
    conTileSets->setWidth(saTileSets->getChildrenArea().width);

    conTiles = new SHR::Container();
    conTiles->setDimension(gcn::Rectangle(0, 0, 100, 100));
    conTiles->setOpaque(0);
    saTiles = new SHR::ScrollArea(conTiles, SHR::ScrollArea::SHOW_AUTO, SHR::ScrollArea::SHOW_ALWAYS);
    saTiles->setDimension(gcn::Rectangle(0, 0, WIN_TILE_BROWSER_WIDTH - 226, 600 - 211));
    saTiles->setOpaque(0);
    myWin.add(saTiles, 220, 190);
    conTiles->setWidth(saTiles->getChildrenArea().width);

    butImportTileSet = MakeButton(L"ImportTileset", Icon16_Add, 3, 560, 145 + 74, 20);
    butImportTileSet->setEnabled(false);

    int x = 230, y = 15, caplen = 0;

    labTileSetName = MakeLabel(L"TilesetName", x, y);
    if (labTileSetName->getWidth() > caplen) caplen = labTileSetName->getWidth();

    labTileSetChecksum = MakeLabel(L"TilesetChecksum", x, y + 20);
    if (labTileSetChecksum->getWidth() > caplen) caplen = labTileSetChecksum->getWidth();

    labTileCount = MakeLabel(L"TileCount", x, y + 40);
    if (labTileCount->getWidth() > caplen) caplen = labTileCount->getWidth();

    x += caplen + 10;

    labTileSetNameV = new SHR::Lab("");
    labTileSetNameV->setColor(0xFFFFFFFF);
    myWin.add(labTileSetNameV, x, y);

    labTileSetChecksumV = new SHR::Lab("");
    labTileSetChecksumV->setColor(0xFFFFFFFF);
    myWin.add(labTileSetChecksumV, x, y + 20);

    labTileCountV = new SHR::Lab("");
    labTileCountV->setColor(0xFFFFFFFF);
    myWin.add(labTileCountV, x, y + 40);

    x = WIN_TILE_BROWSER_WIDTH - 155;

    butAddTiles = MakeButton(L"AddTiles", Icon16_Add, x, y);
    butAddTiles->setEnabled(false);
    butRenameTileSet = MakeButton(L"RenameTileset", Icon16_Pencil, x, y + 20);
    butDeleteTileSet = MakeButton(L"DeleteTileset", Icon16_Trash, x, y + 40);

    x = 230 + 110;
    y = 85;
    caplen = 0;

    labTileID = MakeLabel(L"TileID", x, y);
    if (labTileID->getWidth() > caplen) caplen = labTileID->getWidth();

    labTileChecksum = MakeLabel(L"TileChecksum", x, y + 20);
    if (labTileChecksum->getWidth() > caplen) caplen = labTileChecksum->getWidth();

    labTileModDate = MakeLabel(L"TileModDate", x, y + 40);
    if (labTileModDate->getWidth() > caplen) caplen = labTileModDate->getWidth();

    labTileOrigin = MakeLabel(L"TileOrigin", x, y + 60);
    if (labTileOrigin->getWidth() > caplen) caplen = labTileOrigin->getWidth();

    labTileSize = MakeLabel(L"ImageSize", x, y + 80);
    if (labTileSize->getWidth() > caplen) caplen = labTileSize->getWidth();

    x += caplen + 10;

    labTileIDV = new SHR::Lab("");
    labTileIDV->setColor(0xFFFFFFFF);
    myWin.add(labTileIDV, x, y);

    labTileChecksumV = new SHR::Lab("");
    labTileChecksumV->setColor(0xFFFFFFFF);
    myWin.add(labTileChecksumV, x, y + 20);

    labTileModDateV = new SHR::Lab("");
    labTileModDateV->setColor(0xFFFFFFFF);
    myWin.add(labTileModDateV, x, y + 40);

    labTileOriginV = new SHR::Lab("");
    labTileOriginV->setColor(0xFFFFFFFF);
    myWin.add(labTileOriginV, x, y + 60);

    labTileSizeV = new SHR::Lab("");
    labTileSizeV->setColor(0xFFFFFFFF);
    myWin.add(labTileSizeV, x, y + 80);

    x = WIN_TILE_BROWSER_WIDTH - 155;
    y = 90;

    butChangeTileID = MakeButton(L"ChangeID", Icon16_WriteID, x, y);
    butBrowseFolder = MakeButton(L"BrowseDirectory", Icon16_Open, x, y + 20);
    butImageDetails = MakeButton(L"ImageDetails", Icon16_Flip, x, y + 40);
    butImageDetails->setEnabled(false);
    butDeleteTile = MakeButton(L"DeleteTile", Icon16_Trash, x, y + 60);

    vpTileBrowser = new WIDG::Viewport(this, 0);
    myWin.add(vpTileBrowser, 5, 5);
}

SHR::But *winTileBrowser::MakeButton(const wchar_t* lstr, Gfx16Icons icon, int x, int y, int w, int h) {
    auto *but = new SHR::But(GV->hGfxInterface, GETL2SV("Win_TileBrowser", lstr));
    but->setDimension(gcn::Rectangle(0, 0, w, h));
    but->setIcon(GV->sprIcons16[icon]);
    but->addActionListener(this);
    myWin.add(but, x, y);
    return but;
}

SHR::Lab *winTileBrowser::MakeLabel(const wchar_t* lstr, int x, int y) {
    auto *lab = new SHR::Lab(GETL2SV("Win_TileBrowser", lstr));
    lab->adjustSize();
    myWin.add(lab, x, y);
    return lab;
}

void winTileBrowser::Think() {
#ifdef WAPMAP_ENABLE_IMGUI
    ThinkNative(); return;
#endif
    cBankTile *hTileset = GV->editState->hTileset;
    if (!hTileset || hTileset->GetSetsCount() == 0) {
        return;
    }

    if (hTileset->GetModFlag()) {
        Synchronize();
    }

    float mx, my;
    hge->Input_GetMousePos(&mx, &my);
    if (myWin.getParent()->getWidgetAt(mx, my) != &myWin) return;
    int dx, dy;
    myWin.getAbsolutePosition(dx, dy);
    mx -= dx;
    my -= dy;

    if (mx > 6 && mx < 210 && my > 45 && my < 45 + 530) {
        int tsid = (my + saTileSets->getVerticalScrollAmount() - 50) / 68;
        iHighlightedTS = (tsid < hTileset->GetSetsCount() ? tsid : -1);
    } else
        iHighlightedTS = -1;

    if (iHighlightedTS != -1 && hge->Input_KeyDown(HGEK_LBUTTON)) {
        iSelectedTileSet = iHighlightedTS;
        iSelectedTile = 0;
        Synchronize();
        saTiles->setVerticalScrollAmount(0);
    }

    cTileImageSet *ts = hTileset->GetSet((iSelectedTileSet));

    int tilePickX = dx + 230, tilePickW = myWin.getWidth() - 230 - 16,
        tilePickY = dy + 205, tilePickH = myWin.getHeight() - 210;
    int tilesPerRow = (tilePickW / 60);
    int borderOffset = (tilePickW - (tilesPerRow * 60)) / 2;
    int scroll = saTiles->getVerticalScrollAmount();

    mx += dx;
    my += dy;
    if (mx > tilePickX && my > tilePickY && mx < tilePickX + tilePickW && my < tilePickY + tilePickH) {
        if (bSingleGroup) {
            iHighlightedT = MouseHandleGroup(*hSingleGroup, tilePickX + borderOffset,
                    tilePickY + borderOffset - scroll, tilesPerRow);
        } else {
            iHighlightedT = -1;
            int yPos = -TILES_GROUP_SPACE;
            for (auto & vtGroup : vtGroups)
                if (!vtGroup.empty()) {
                    yPos += TILES_GROUP_SPACE;
                    int drawX = tilePickX + borderOffset,
                        drawY = tilePickY + borderOffset - scroll + yPos;
                    int hl = MouseHandleGroup(vtGroup, drawX, drawY + TILES_GROUP_LABEL_H, tilesPerRow);
                    if (hl != -1 && hl < vtGroup.size()) {
                        cTile *t = vtGroup[hl];
                        for (int j = 0; j < ts->GetTilesCount(); j++)
                            if (ts->GetTileByIterator(j) == t) {
                                iHighlightedT = j;
                                break;
                            }
                    }
                    yPos += borderOffset + TILES_GROUP_LABEL_H + ((vtGroup.size() - 1) / tilesPerRow + 1) * 80;
                }
        }
    } else {
        iHighlightedT = -1;
    }

    if (iHighlightedT != -1 && hge->Input_KeyDown(HGEK_LBUTTON)) {
        iSelectedTile = iHighlightedT;
        Synchronize();
    }
}

void winTileBrowser::Draw(int piCode) {
    cBankTile *hTileset = GV->editState->hTileset;
    int dx, dy;
    myWin.getAbsolutePosition(dx, dy);

    unsigned char alpha = myWin.getAlpha();
    DWORD col = SETA(0xFFFFFFFF, alpha);
    DWORD colDark = SETA(GV->colLineDark, alpha);
    DWORD colBright = SETA(GV->colLineBright, alpha);

    int maxTileW =  GV->editState->hTileset->GetMaxTileWidth(),
        maxTileH = GV->editState->hTileset->GetMaxTileHeight();

    //tile sets list separator
    hge->Gfx_RenderLine(dx + 227, dy + 25, dx + 227, dy + myWin.getHeight(), colDark);
    hge->Gfx_RenderLine(dx + 228, dy + 25, dx + 228, dy + myWin.getHeight(), colBright);

    //tile set properties separator
    hge->Gfx_RenderLine(dx + 226, dy + 95, dx + myWin.getWidth(), dy + 95, colDark);
    hge->Gfx_RenderLine(dx + 226, dy + 96, dx + myWin.getWidth(), dy + 96, colBright);

    //tile preview separator
    hge->Gfx_RenderLine(dx + 336, dy + 96, dx + 336, dy + 205, colDark);
    hge->Gfx_RenderLine(dx + 337, dy + 96, dx + 337, dy + 205, colBright);

    //tiles separator
    hge->Gfx_RenderLine(dx + 226, dy + 205, dx + myWin.getWidth(), dy + 205, colDark);
    hge->Gfx_RenderLine(dx + 226, dy + 206, dx + myWin.getWidth(), dy + 206, colBright);

    hge->Gfx_SetClipping(dx + 8, dy + 51, 204, 520);

    if (hTileset->GetSetsCount() == 0)
        return;

    int startSet = saTileSets->getVerticalScrollAmount() / 68;
    for (int i = startSet; i < hTileset->GetSetsCount() && i < startSet + (saTileSets->getHeight() / 68) + 2; i++) {
        int drawX = dx + 8;
        int drawY = dy + 40 + 10 + i * 68 - saTileSets->getVerticalScrollAmount();
        cTileImageSet *ts = hTileset->GetSet(i);
        cTile *ico = ts->GetTileByIterator(0);
        int tileW = ts->GetTilesWidth(),
            tileH = ts->GetTilesHeight();

        if (i == iSelectedTileSet || i == iHighlightedTS) {
            SHR::SetQuad(&q, SETA(i == iSelectedTileSet ? 0x331796ff : 0x33a1a1a1, myWin.getAlphaModifier() * 0x33),
                            drawX, drawY, drawX + 198,drawY + 68);
            hge->Gfx_RenderQuad(&q);
        }

        hge->Gfx_RenderLine(drawX + 10 - 2, drawY + 10 - 1, drawX + 10 + 50, drawY + 10 - 1, colDark);
        hge->Gfx_RenderLine(drawX + 10 - 1, drawY + 10 + 50, drawX + 10 + 50, drawY + 10 + 50, colDark);
        hge->Gfx_RenderLine(drawX + 10 - 1, drawY + 10 - 1, drawX + 10 - 1, drawY + 10 + 50, colDark);
        hge->Gfx_RenderLine(drawX + 10 + 50, drawY + 10 - 1, drawX + 10 + 50, drawY + 10 + 50, colDark);

        hge->Gfx_RenderLine(drawX + 10 - 1, drawY + 10, drawX + 10 + 49, drawY + 10, colBright);
        hge->Gfx_RenderLine(drawX + 10, drawY + 10 + 49, drawX + 10 + 49, drawY + 10 + 49, colBright);
        hge->Gfx_RenderLine(drawX + 10, drawY + 10, drawX + 10, drawY + 10 + 49, colBright);
        hge->Gfx_RenderLine(drawX + 10 + 49, drawY + 10, drawX + 10 + 49, drawY + 10 + 49, colBright);

        ico->GetImage()->SetColor(col);
        ico->GetImage()->RenderStretch(drawX + 10, drawY + 10, drawX + 10 + 48*maxTileW/tileW, drawY + 10 + 48*maxTileH/tileH);
        GV->fntMyriad16->SetColor(SETA(0xFFc1c1c1, alpha));
        GV->fntMyriad16->Render(drawX + 20 + 48, drawY + 10 + 24 - 14, HGETEXT_LEFT, ts->GetName(), 0);
        GV->fntMyriad16->SetColor(SETA(0xFFe1e1e1, alpha));
        GV->fntMyriad16->printf(drawX + 20 + 48, drawY + 10 + 24, HGETEXT_LEFT, "%d %s", 0, ts->GetTilesCount(),
                                GETL2S("Win_TileBrowser", "tiles"));
    }

    int tilePickX = dx + 230, tilePickW = myWin.getWidth() - 230 - 16,
        tilePickY = dy + 205, tilePickH = myWin.getHeight() - 210;
    cTileImageSet *tsPick = hTileset->GetSet(iSelectedTileSet);
    m_iGroupTilesW = tsPick->GetTilesWidth();
    m_iGroupTilesH = tsPick->GetTilesHeight();

    int drx = dx + 249,
        dry = dy + 118;
    hge->Gfx_SetClipping(drx, dry, 64, 64);
    GV->sprCheckboard->SetColor(col);
    GV->sprCheckboard->Render(drx, dry);
    hge->Gfx_RenderLine(drx - 2, dry - 1, drx + 64, dry - 1, colDark);
    hge->Gfx_RenderLine(drx - 1, dry + 66, drx + 65, dry + 66, colDark);
    hge->Gfx_RenderLine(drx - 2, dry - 1, drx - 2, dry + 64, colDark);
    hge->Gfx_RenderLine(drx + 66, dry - 1, drx + 66, dry + 65, colDark);

    hge->Gfx_RenderLine(drx - 1, dry, drx + 63, dry, colBright);
    hge->Gfx_RenderLine(drx, dry + 65, drx + 64, dry + 65, colBright);
    hge->Gfx_RenderLine(drx - 1, dry, drx - 1, dry + 63, colBright);
    hge->Gfx_RenderLine(drx + 65, dry, drx + 65, dry + 64, colBright);
    hge->Gfx_SetClipping();
    cTile *seltile = tsPick->GetTileByIterator(iSelectedTile);
    if (seltile) {
        seltile->GetImage()->SetColor(col);
        int pvW = 64*maxTileW/m_iGroupTilesW,
            pvH = 64*maxTileH/m_iGroupTilesH;
        seltile->GetImage()->RenderStretch(drx, dry, drx + pvW, dry + pvH);
    }

    int tilesPerRow = (tilePickW / 60);
    int borderOffset = (tilePickW - (tilesPerRow * 60)) / 2;
    int scroll = saTiles->getVerticalScrollAmount();
    if (scroll < 0) scroll = 0;

    hge->Gfx_SetClipping(tilePickX, tilePickY, tilePickW, tilePickH);
    if (bSingleGroup) {
        RenderTileGroup(*hSingleGroup, tilePickX + borderOffset, tilePickY + borderOffset - scroll);
    } else {
        int yPos = -TILES_GROUP_SPACE;
        for (int i = 0; i < 3; i++)
            if (!vtGroups[i].empty()) {
                yPos += TILES_GROUP_SPACE;
                int drawX = tilePickX + borderOffset,
                    drawY = tilePickY + borderOffset - scroll + yPos;
                const char *label;
                if (i == 0) label = GETL2S("Win_TileBrowser", "GroupREZ");
                else if (i == 1) label = GETL2S("Win_TileBrowser", "GroupClaw");
                else if (i == 2) label = GETL2S("Win_TileBrowser", "GroupCustom");
                // from the left edge of the first tile to the right edge of the last one in a row
                hge->Gfx_RenderLine(drawX + 4, drawY + 27, drawX + tilesPerRow * 60 - 6, drawY + 27,
                                    SETA(0xFFe1e1e1, alpha));
                GV->fntMyriad16->SetColor(col);
                GV->fntMyriad16->Render(drawX + 3, drawY + 5, HGETEXT_LEFT, label, 0);
                RenderTileGroup(vtGroups[i], drawX, drawY + TILES_GROUP_LABEL_H);
                yPos += borderOffset + TILES_GROUP_LABEL_H + ((vtGroups[i].size() - 1) / tilesPerRow + 1) * 80;
            }
    }
}

void winTileBrowser::OnDocumentChange() {
#ifdef WAPMAP_ENABLE_IMGUI
    iSelectedTileSet = iSelectedTile = 0;
    auto* bank = GV->editState->hTileset;
    for (int i = 0; bank && i < bank->GetSetsCount(); ++i) {
        auto* set = bank->GetSet(i);
        if (selectedSet != set->GetName()) continue;
        iSelectedTileSet = i;
        for (int j = 0; j < set->GetTilesCount(); ++j)
            if (set->GetTileByIterator(j)->GetID() == selectedTileID) { iSelectedTile = j; break; }
        break;
    }
    native.Follow(GV->editState->hParser);
#else
    iSelectedTileSet = iSelectedTile = 0;
#endif
    iHighlightedTS = iHighlightedT = -1;
    Synchronize();
}

void winTileBrowser::Synchronize() {
    if (!GV->editState->hParser) return;
    cBankTile *hTileset = GV->editState->hTileset;
    cDataController *hDataCtrl = GV->editState->hDataCtrl;

    if (!hTileset || hTileset->GetSetsCount() == 0)
        return;

    if (iSelectedTileSet < 0 || iSelectedTileSet >= hTileset->GetSetsCount())
        iSelectedTileSet = 0;

    cTileImageSet *ts = hTileset->GetSet(iSelectedTileSet);
    if (iSelectedTile < 0 || iSelectedTile >= ts->GetTilesCount())
        iSelectedTile = 0;

    labTileSetNameV->setCaption(ts->GetName());
    labTileSetNameV->adjustSize();

    char tmp[64];
    sprintf(tmp, "%d", ts->GetTilesCount());
    labTileCountV->setCaption(tmp);
    labTileCountV->adjustSize();

    labTileSetChecksumV->setCaption(ts->GetHash());
    labTileSetChecksumV->adjustSize();

    bool bCustomTS = 1;
    for (int i = 0; i < ts->GetTilesCount(); i++)
        if (ts->GetTileByIterator(i)->GetFile().hFeed != hDataCtrl->GetFeed(DB_FEED_CUSTOM)) {
            bCustomTS = 0;
            break;
        }

    butRenameTileSet->setVisible(bCustomTS);
    butDeleteTileSet->setVisible(bCustomTS);

    cTile *pickedtile = ts->GetTileByIterator(iSelectedTile);
    if (!pickedtile) {
        for (auto& group : vtGroups) group.clear();
        bSingleGroup = false; hSingleGroup = nullptr;
        return;
    }

#ifdef WAPMAP_ENABLE_IMGUI
    selectedSet = ts->GetName();
    selectedTileID = pickedtile->GetID();
#endif

    sprintf(tmp, "%d", pickedtile->GetID());
    labTileIDV->setCaption(tmp);
    labTileIDV->adjustSize();

    labTileChecksumV->setCaption(pickedtile->GetHash());
    labTileChecksumV->adjustSize();

    const char *orig = "NULL";
    cFileFeed *feed = pickedtile->GetFile().hFeed;
    if (feed == hDataCtrl->GetFeed(DB_FEED_REZ))
        orig = GETL2S("Win_TileBrowser", "OriginREZ");
    else if (feed == hDataCtrl->GetFeed(DB_FEED_DISC))
        orig = GETL2S("Win_TileBrowser", "OriginClaw");
    else if (hDataCtrl->IsOwnFile(pickedtile->GetFile()))
        orig = GETL2S("Win_TileBrowser", "OriginCustom");
    labTileOriginV->setCaption(orig);
    labTileOriginV->adjustSize();


    if (feed == hDataCtrl->GetFeed(DB_FEED_CUSTOM)) {
        butChangeTileID->setVisible(1);
        butDeleteTile->setVisible(1);
        butBrowseFolder->setVisible(1);
        butImageDetails->setY(130);
    } else {
        butChangeTileID->setVisible(0);
        butDeleteTile->setVisible(0);
        butBrowseFolder->setVisible(0);
        butImageDetails->setY(90);
    }

    char *buf = SHR::FormatTimeFromUnix(
            pickedtile->GetFile().hFeed->GetFileModTime(pickedtile->GetFile().strPath.c_str()));
    labTileModDateV->setCaption(buf);
    labTileModDateV->adjustSize();
    delete[] buf;

    sprintf(tmp, "%dx%d", pickedtile->GetImageInfo().iWidth, pickedtile->GetImageInfo().iHeight);
    labTileSizeV->setCaption(tmp);
    labTileSizeV->adjustSize();

    for (auto & vtGroup : vtGroups)
        vtGroup.clear();

    for (int i = 0; i < ts->GetTilesCount(); i++) {
        cTile *t = ts->GetTileByIterator(i);
        if (t->GetFile().hFeed == hDataCtrl->GetFeed(DB_FEED_REZ))
            vtGroups[0].push_back(t);
        else if (t->GetFile().hFeed == hDataCtrl->GetFeed(DB_FEED_DISC))
            vtGroups[1].push_back(t);
        else if (t->GetFile().hFeed == hDataCtrl->GetFeed(DB_FEED_CUSTOM))
            vtGroups[2].push_back(t);
    }

    bSingleGroup = false;
    hSingleGroup = 0;
    if (!vtGroups[0].empty() && vtGroups[1].empty() && vtGroups[2].empty()) {
        bSingleGroup = true;
        hSingleGroup = &vtGroups[0];
    } else if (vtGroups[0].empty() && !vtGroups[1].empty() && vtGroups[2].empty()) {
        bSingleGroup = true;
        hSingleGroup = &vtGroups[1];
    } else if (vtGroups[0].empty() && vtGroups[1].empty() && !vtGroups[2].empty()) {
        bSingleGroup = true;
        hSingleGroup = &vtGroups[2];
    }

    conTileSets->setHeight((hTileset->GetSetsCount() * 68 + 10));

    int tilePickW = myWin.getWidth() - 230 - 16;
    int tilesPerRow = (tilePickW / 60);
    int borderOffset = (tilePickW - (tilesPerRow * 60)) / 2;

    if (bSingleGroup) {
        conTiles->setHeight(borderOffset * 2 + ((hSingleGroup->size() - 1) / tilesPerRow + 1) * 80);
    } else {
        int len = borderOffset - TILES_GROUP_SPACE;
        for (auto & vtGroup : vtGroups)
            if (!vtGroup.empty()) {
                len += borderOffset + TILES_GROUP_LABEL_H + ((vtGroup.size() - 1) / tilesPerRow + 1) * 80 + TILES_GROUP_SPACE;
            }
        conTiles->setHeight(len);
    }
}

void winTileBrowser::Open() {
#ifdef WAPMAP_ENABLE_IMGUI
    if (!GV->editState->hParser) return;
    native.document = GV->editState->hParser;
    native.open = native.position = native.resetGrid = true;
    native.action = nullptr;
    butImportTileSet->setEnabled(true);
    butAddTiles->setEnabled(true);
    myWin.setVisible(false);
#else
    cWindow::Open();
#endif
    Synchronize();
}
void winTileBrowser::Close() {
#ifdef WAPMAP_ENABLE_IMGUI
    native.Close();
#endif
    cWindow::Close();
}

void winTileBrowser::action(const ActionEvent &actionEvent) {
    if (actionEvent.getSource() == butBrowseFolder) {
        if (iSelectedTileSet != -1 && iSelectedTile != -1) {
            cFile f = GV->editState->hTileset->GetSet(iSelectedTileSet)->GetTileByIterator(iSelectedTile)->GetFile();
            std::string filepath = f.hFeed->GetAbsoluteLocation() + "/" + f.strPath;
            Platform::RevealFile(filepath);
        }
    } else if (actionEvent.getSource() == butAddTiles) {
        GV->StateMgr->Push(
                new State::ImageImport(State::ImageImportTile, GV->editState->hTileset->GetSet(iSelectedTileSet)));
    } else if (actionEvent.getSource() == butImportTileSet) {
        GV->StateMgr->Push(new State::ImageImport(State::ImageImportTile, 0));
    } else if (actionEvent.getSource() == butDeleteTile) {
        if (iSelectedTileSet != -1 && iSelectedTile != -1) {
            cTileImageSet* ts = GV->editState->hTileset->GetSet(iSelectedTileSet);
            cTile* t = ts->GetTileByIterator(iSelectedTile);
            int spritesCount = ts->GetTilesCount() - 1;
            if (iSelectedTile == spritesCount)
                iSelectedTile--;

            std::string strPath = t->GetFile().hFeed->GetAbsoluteLocation() + "/" + t->GetFile().strPath;
            if (std::filesystem::remove(strPath.c_str())) {
                if (!spritesCount) {
                    strPath = strPath.substr(0, strPath.rfind('/'));
                    std::filesystem::remove(strPath.c_str());
                }
            } else {
                GV->Console->Printf("~r~Failed to remove: ~w~%s", strPath.c_str());
            }
        }
    } else if (actionEvent.getSource() == butDeleteTileSet) {
        if (iSelectedTileSet == -1)
            return;
        cTileImageSet* ts = GV->editState->hTileset->GetSet(iSelectedTileSet);
        int setsCount = GV->editState->hTileset->GetSetsCount() - 1;
        if (iSelectedTileSet == setsCount) {
            --iSelectedTileSet;
        }

        std::string strPath =
            GV->editState->hDataCtrl->GetFeed(DB_FEED_CUSTOM)->GetAbsoluteLocation() + "/TILES/" + ts->GetName();
        if (!std::filesystem::remove_all(strPath)) {
            GV->Console->Printf("~r~Failed to remove: ~w~%s", strPath.c_str());
        }
    } else if (actionEvent.getSource() == butRenameTileSet) {
        RenameTileSet(GV->editState->hTileset->GetSet(iSelectedTileSet));
    } else if (actionEvent.getSource() == butChangeTileID) {
        ChangeTileID(GV->editState->hTileset->GetSet(iSelectedTileSet));
    } else if (actionEvent.getSource() == butImageDetails) {

    }
}

void winTileBrowser::RenameTileSet(cTileImageSet* ts) {
    if (GV->editState->MDI->GetActiveDoc()->bSaved == 0) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"RenameErrorUnsaved"), ST_DIALOG_ICON_ERROR);
        return;
    }
    std::string initName = ts->GetName();
    int ret = State::InputDialog(GETL(Lang_WM), GETL2SV("Win_TileBrowser", L"RenameTileset"), ST_DIALOG_BUT_OKCANCEL,
            initName.c_str());
    if (ret != RETURN_OK || initName == GV->szLastInputDialogText)
        return;

    std::string newName = GV->szLastInputDialogText;
    if (newName.empty()) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"RenameErrorEmpty"), ST_DIALOG_ICON_ERROR);
        return;
    }
    // tile sets are always registered with uppercase names
    std::transform(newName.begin(), newName.end(), newName.begin(), ::toupper);
    if (newName == initName)
        return;
    cBankTile *hTileset = GV->editState->hTileset;
    for (int i = 0; i < hTileset->GetSetsCount(); i++) {
        const char *name = hTileset->GetSet(i)->GetName();
        if (!strcmp(newName.c_str(), name)) {
            State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"RenameErrorExists"), ST_DIALOG_ICON_ERROR);
            return;
        }
    }
    std::string root = GV->editState->hDataCtrl->GetFeed(DB_FEED_CUSTOM)->GetAbsoluteLocation() + "/TILES/";
    std::filesystem::path newPath = root + newName;
    if (std::filesystem::exists(newPath)) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"RenameErrorExists"), ST_DIALOG_ICON_ERROR);
        return;
    }
    std::error_code ec;
    std::filesystem::rename(root + ts->GetName(), newPath, ec);
    if (ec) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"RenameErrorFilesystem"), ST_DIALOG_ICON_ERROR);
        return;
    }
    
    ts->SetName(newName.c_str());
    auto *hParser = GV->editState->hParser;
    for (int i = 0; i < hParser->GetPlanesCount(); i++) {
        auto *plane = hParser->GetPlane(i);
        if (!strcmp(plane->GetImageSet(0), initName.c_str())) {
            plane->ClearImageSets();
            plane->AddImageSet(newName.c_str());
        }
    }
    GV->editState->ClearUndoHistory(); // its steps would bring back names of files that are not there anymore
    Synchronize();
    GV->editState->MarkUnsaved();
    GV->editState->MDI->SaveCurrent();
    GV->Console->Printf("Changed the name of tile set %s to %s.", initName.c_str(), newName.c_str());
    // mount points and tile file paths still refer to the old directory
    if (GV->editState->MDI->GetActiveDoc()->bSaved)
        GV->editState->MDI->ReloadActiveDoc();
}

void winTileBrowser::ChangeTileID(cTileImageSet* ts) {
     if (GV->editState->MDI->GetActiveDoc()->bSaved == 0) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorUnsaved"), ST_DIALOG_ICON_ERROR);
        return;
    }
    auto *tile = ts->GetTileByIterator(iSelectedTile);
    int iInitID = tile->GetID();
    cFile file = tile->GetFile();
    char szInitID[16];
    sprintf(szInitID, "%d", tile->GetID());
    int ret = State::InputNumericalDialog(GETL(Lang_WM), GETL2SV("Win_TileBrowser", L"ChangeID"), ST_DIALOG_BUT_OKCANCEL, szInitID, 5);

    if (ret != RETURN_OK || !strcmp(szInitID, GV->szLastInputDialogText.c_str()))
        return;

    std::string newID = GV->szLastInputDialogText;

    if (newID.empty()) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorEmpty"), ST_DIALOG_ICON_ERROR);
        return;
    }

    int iNewID = std::stoi(newID);
    if (iNewID == iInitID)
        return;

    if (iNewID >= (1 << 15) - 1 || iNewID < 0) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorInvalid"), ST_DIALOG_ICON_ERROR);
        return;
    }

    int maxTileID = 0;
    for (int i = 0; i < ts->GetTilesCount(); i++) {
        int id = ts->GetTileByIterator(i)->GetID();
        if (id == iNewID) {
            State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorExists"), ST_DIALOG_ICON_ERROR);
            return;
        }
        if (id > maxTileID)
            maxTileID = id;
    }

    if (iInitID == maxTileID && iNewID >= maxTileID)
        return;

    maxTileID++;
    if (iNewID > maxTileID) {
        iNewID = maxTileID;
        newID = std::to_string(maxTileID);
        const char *message = GETL2SV("Win_TileBrowser", L"ChangeIDInfoLastTile");
        char *info = new char[strlen(message) + newID.length() + 1];
        sprintf(info, message, iNewID);
        State::MessageBox(GETL(Lang_WM), info, ST_DIALOG_ICON_INFO);
        delete [] info;
    }

    // only the number in the file name changes, keep its length if it's padded with zeros
    std::filesystem::path curPath = file.hFeed->GetAbsoluteLocation() + "/" + file.strPath;
    std::string fileName = curPath.filename().string();
    size_t numPos = fileName.find_first_of("0123456789");
    if (numPos == std::string::npos) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorFilesystem"), ST_DIALOG_ICON_ERROR);
        return;
    }
    size_t numLen = std::min(fileName.find_first_not_of("0123456789", numPos), fileName.length()) - numPos;
    newID = std::to_string(iNewID);
    if (fileName[numPos] == '0' && newID.length() < numLen)
        newID.insert(0, numLen - newID.length(), '0');
    fileName.replace(numPos, numLen, newID);
    std::filesystem::path newPath = curPath.parent_path() / fileName;

    if (std::filesystem::exists(newPath)) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorExists"), ST_DIALOG_ICON_ERROR);
        return;
    }

    std::error_code ec;
    std::filesystem::rename(curPath, newPath, ec);
    if (ec) {
        State::MessageBox(GETL(Lang_Error), GETL2SV("Win_TileBrowser", L"ChangeIDErrorFilesystem"), ST_DIALOG_ICON_ERROR);
        return;
    }
    
    auto *hParser = GV->editState->hParser;
    for (int i = 0; i < hParser->GetPlanesCount(); i++) {
        auto *plane = hParser->GetPlane(i);
        if (strcmp(plane->GetImageSet(0), ts->GetName()))
            continue;
        for (int px = 0; px < plane->GetPlaneWidth(); px++) {
            for (int py = 0; py < plane->GetPlaneHeight(); py++) {
                if (plane->GetTile(px, py)->GetID() == iInitID)
                    plane->GetTile(px, py)->SetID(iNewID);
            }
        }
    }
    GV->editState->ClearUndoHistory(); // its steps would bring back names of files that are not there anymore
    Synchronize();
    GV->editState->MarkUnsaved();
    GV->editState->MDI->SaveCurrent();
    GV->Console->Printf("Changed ID of tile %d to %d in tile set %s.", iInitID, iNewID, ts->GetName());
}

void winTileBrowser::RenderTileGroup(std::vector<cTile *> tiles, int x, int y) {
    cTile *selTile = (iSelectedTile == -1 ? 0 : GV->editState->hTileset->GetSet(iSelectedTileSet)->GetTileByIterator(
            iSelectedTile)),
            *hlTile = (iHighlightedT == -1 ? 0 : GV->editState->hTileset->GetSet(iSelectedTileSet)->GetTileByIterator(
            iHighlightedT));

    int tilePickX, tilePickY, tilePickW, tilePickH;
    hge->Gfx_GetClipping(&tilePickX, &tilePickY, &tilePickW, &tilePickH);
    int tilesPerRow = tilePickW / 60;
    for (size_t i = 0; i < tiles.size(); i++) {
        int gridX = (i % tilesPerRow),
            gridY = (i / tilesPerRow);
        int drawX = x + gridX * 60,
            drawY = y + gridY * 80;

        cTile *tile = tiles[i];

        unsigned char alpha = myWin.getAlpha();
        DWORD col = SETA(0xFFFFFFFF, alpha);
        DWORD colDark = SETA(GV->colLineDark, alpha);
        DWORD colBright = SETA(GV->colLineBright, alpha);
        DWORD colBorder = colBright;
        if (tile == selTile) colBorder = SETA(GV->colActive, alpha);
        else if (tile == hlTile) colBorder = SETA(TILE_HIGHLIGHT_COLOR, 0x77 * myWin.getAlphaModifier());
        hge->Gfx_RenderLine(drawX + 5 - 2, drawY + 5 - 1, drawX + 5 + 50, drawY + 5 - 1, colDark);
        hge->Gfx_RenderLine(drawX + 5 - 1, drawY + 5 + 50, drawX + 5 + 50, drawY + 5 + 50, colDark);
        hge->Gfx_RenderLine(drawX + 5 - 1, drawY + 5 - 1, drawX + 5 - 1, drawY + 5 + 50, colDark);
        hge->Gfx_RenderLine(drawX + 5 + 50, drawY + 5 - 1, drawX + 5 + 50, drawY + 5 + 50, colDark);


        hge->Gfx_RenderLine(drawX + 5 - 1, drawY + 5, drawX + 5 + 49, drawY + 5, colBorder);
        hge->Gfx_RenderLine(drawX + 5, drawY + 5 + 49, drawX + 5 + 49, drawY + 5 + 49, colBorder);
        hge->Gfx_RenderLine(drawX + 5, drawY + 5, drawX + 5, drawY + 5 + 49, colBorder);
        hge->Gfx_RenderLine(drawX + 5 + 49, drawY + 5, drawX + 5 + 49, drawY + 5 + 49, colBorder);

        tile->GetImage()->SetColor(col);

        int clipY = std::max(drawY + 5, tilePickY), clipH = std::min(drawY + 5 + 48, tilePickY + tilePickH) - clipY;
        if (clipH > 0) {
            hge->Gfx_SetClipping(drawX + 5, clipY, 48, clipH);
            GV->sprCheckboard->SetColor(col);
            GV->sprCheckboard->Render(drawX + 5, drawY + 5);
            hge->Gfx_SetClipping(tilePickX, tilePickY, tilePickW, tilePickH);
        }
        int pvW = 48*(GV->editState->hTileset->GetMaxTileWidth())/m_iGroupTilesW,
            pvH = 48*(GV->editState->hTileset->GetMaxTileHeight())/m_iGroupTilesH;
        tile->GetImage()->RenderStretch(drawX + 5, drawY + 5, drawX + 5 + pvW, drawY + 5 + pvH);

        GV->fntMyriad16->SetColor(SETA(colBorder != colBright ? 0xFFFFFFFF : 0xFFe1e1e1, alpha));
        GV->fntMyriad16->printf(drawX + 5 + 25, drawY + 50 + 8, HGETEXT_CENTER, "%d", 0, tile->GetID());
    }
}

int winTileBrowser::MouseHandleGroup(std::vector<cTile *> tiles, int x, int y, int tilesPerRow) {
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    saTiles->setVerticalScrollAmount(saTiles->getVerticalScrollAmount() + 150 * (-hge->Input_GetMouseWheel()));

    if (mx > x && mx < x + tilesPerRow * 60 - 5 && my > y + 5) {
        int dx = (mx - x) / 60,
                dy = (my - y) / 80;
        int imousetile = (dy * tilesPerRow) + dx;
        if (imousetile < GV->editState->hTileset->GetSet(iSelectedTileSet)->GetTilesCount() && mx > (x + dx * 60 + 5) &&
            mx < (x + dx * 60 + 55) && my > (y + dy * 80 + 5))
            return imousetile;
    }
    return -1;
}

#ifdef WAPMAP_ENABLE_IMGUI
void winTileBrowser::ThinkNative() {
    if (!native.open || native.busy) return;
    auto& e = *GV->editState;
    if (native.document != e.hParser || !native.document) { Close(); return; }
    if (!e._isOnTop()) return;
    auto* bank = e.hTileset;
    if (!bank) { Close(); return; }
    if (native.action) {
        auto* widget = native.action; native.action = nullptr;
        int setIndex = -1, assetIndex = -1;
        for (int i = 0; i < bank->GetSetsCount(); ++i) if (bank->GetSet(i) == native.set) { setIndex = i; break; }
        if (setIndex >= 0) {
            auto* set = bank->GetSet(setIndex);
            for (int i = 0; i < set->GetTilesCount(); ++i) if (set->GetTileByIterator(i) == native.asset) { assetIndex = i; break; }
        }
        if (widget == butImportTileSet || (setIndex >= 0 && (assetIndex >= 0 || widget == butAddTiles || widget == butDeleteTileSet))) {
            iSelectedTileSet = setIndex; iSelectedTile = assetIndex;
            native.busy = true;
            action(gcn::ActionEvent(widget, ""));
            native.busy = false;
            Synchronize();
        }
    }
    if (bank->GetModFlag()) Synchronize();
}
void winTileBrowser::DrawImGui() {
    if (!native.open || native.busy) return;
    auto& e = *GV->editState;
    if (native.document != e.hParser || !native.document) { Close(); return; }
    if (!e._isOnTop()) return;
    auto* bank = e.hTileset; if (!bank) { Close(); return; }
    if (native.position) {
        auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_FirstUseEver, {0.5f, 0.5f});
        ImGui::SetNextWindowFocus(); native.position = false;
    }
    ImGui::SetNextWindowSize({static_cast<float>(WIN_TILE_BROWSER_WIDTH), 600}, ImGuiCond_Always);
    const auto caption = cMDI::GetWindowCaption(GETL2S("Win_TileBrowser", "WinCaption"), WIN_TILE_BROWSER_WIDTH);
    const auto title = caption + "###winTileBrowser";
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, caption.c_str());
        auto* draw = ImGui::GetWindowDrawList(); const auto origin = ImGui::GetWindowPos(); const auto area = myWin.getChildrenArea();
        AssetBrowserUi::Label(*hge, *GV->fntMyriad16, origin, area, labTileSets);
        AssetBrowserUi::Position(area, 5, 35);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, WapMapImGui::Grey(0x13));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0}); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        int pickedSet = -1;
        if (ImGui::BeginChild("sets", {215.f, 520}, ImGuiChildFlags_None, ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
            ImGuiListClipper clipper; clipper.Begin(bank->GetSetsCount(), 68.f);
            while (clipper.Step()) for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                auto* set = bank->GetSet(i); ImGui::PushID(set); const auto p = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton("##set", {ImGui::GetContentRegionAvail().x, 68.f}, ImGuiButtonFlags_EnableNav)) pickedSet = i;
                auto* childDraw = ImGui::GetWindowDrawList();
                if (iSelectedTileSet == i || ImGui::IsItemHovered() || ImGui::IsItemFocused())
                    childDraw->AddRectFilled(p, {p.x + ImGui::GetContentRegionAvail().x, p.y + 68.f}, iSelectedTileSet == i ? IM_COL32(23, 150, 255, 51) : IM_COL32(161, 161, 161, 51));
                auto* first = set->GetTilesCount() ? set->GetTileByIterator(0) : nullptr;
                AssetBrowserUi::Preview(*hge, first && first->GetImage() ? first->GetImage() : GV->sprSmiley, {p.x + 10, p.y + 10}, 48.f, true, false, false, false,
                    first && first->GetImage() ? AssetBrowserUi::TileScale(set->GetTilesWidth(), set->GetTilesHeight()) : ImVec2{1, 1});
                WapMapImGui::BitmapText(childDraw, *hge, *GV->fntMyriad16, {p.x + 48.f + 20, p.y + 68.f / 2 - 14}, set->GetName());
                const auto count = std::to_string(set->GetTilesCount()) + " " + GETL2S("Win_TileBrowser", "tiles");
                WapMapImGui::BitmapText(childDraw, *hge, *GV->fntMyriad16, {p.x + 48.f + 20, p.y + 68.f / 2}, count.c_str());
                ImGui::PopID();
            }
        }
        ImGui::EndChild(); ImGui::PopStyleColor();
        if (pickedSet >= 0) { iSelectedTileSet = pickedSet; iSelectedTile = 0; Synchronize(); native.resetGrid = true; }
        auto* set = iSelectedTileSet >= 0 && iSelectedTileSet < bank->GetSetsCount() ? bank->GetSet(iSelectedTileSet) : nullptr;
        auto* selected = set && iSelectedTile >= 0 && iSelectedTile < set->GetTilesCount() ? set->GetTileByIterator(iSelectedTile) : nullptr;
        if (set) for (auto* label : {labTileSetName, labTileSetChecksum, labTileCount, labTileSetNameV, labTileSetChecksumV, labTileCountV}) AssetBrowserUi::Label(*hge, *GV->fntMyriad16, origin, area, label);
        if (selected) for (auto* label : {labTileID, labTileModDate, labTileChecksum, labTileOrigin, labTileIDV, labTileModDateV, labTileChecksumV, labTileOriginV, labTileSize, labTileSizeV}) AssetBrowserUi::Label(*hge, *GV->fntMyriad16, origin, area, label);
        if (selected) AssetBrowserUi::Preview(*hge, selected->GetImage(), {origin.x + 249.f, origin.y + 118.f}, 64.f, true, true, false, false, AssetBrowserUi::TileScale(set->GetTilesWidth(), set->GetTilesHeight()));
        for (auto* button : {butImportTileSet, butAddTiles, butRenameTileSet, butDeleteTileSet, butBrowseFolder, butDeleteTile, butChangeTileID, butImageDetails}) if (AssetBrowserUi::Button(*hge, *GV->fntMyriad16, *GV->hGfxInterface, area, button,
            button == butImportTileSet || (button == butAddTiles || button == butDeleteTileSet || button == butRenameTileSet ? set != nullptr : selected != nullptr))) {
            native.action = button; native.set = set; native.asset = selected;
        }
        AssetBrowserUi::Position(area, 228.f, 191.f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, WapMapImGui::Grey(0x2f));
        cTile* picked = nullptr;
        if (ImGui::BeginChild("assets", {WIN_TILE_BROWSER_WIDTH - 230.f, 388.f}, ImGuiChildFlags_None, ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
            if (native.resetGrid) { ImGui::SetScrollY(0); native.resetGrid = false; }
            if (selected) {
                const char* captions[] = {GETL2S("Win_TileBrowser", "GroupREZ"), GETL2S("Win_TileBrowser", "GroupClaw"), GETL2S("Win_TileBrowser", "GroupCustom")};
                for (int group = 0; group < 3; ++group) if (!vtGroups[group].empty()) {
                    if (!bSingleGroup) {
                        const auto p = ImGui::GetCursorScreenPos();
                        WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, p, captions[group]);
                        ImGui::Dummy({0, 24});
                    }
                    if (auto* hit = AssetBrowserUi::Grid(*hge, *GV->fntMyriad16, vtGroups[group], selected, false, AssetBrowserUi::TileScale(set->GetTilesWidth(), set->GetTilesHeight()))) picked = hit;
                    if (!bSingleGroup) ImGui::Dummy({0, 20});
                }
            }
        }
        ImGui::EndChild(); ImGui::PopStyleColor(); ImGui::PopStyleVar(2);
        if (picked && set) for (int i = 0; i < set->GetTilesCount(); ++i) if (set->GetTileByIterator(i) == picked) { iSelectedTile = i; Synchronize(); break; }
        draw->AddLine({origin.x + 228.f, origin.y + 25}, {origin.x + 228.f, origin.y + 600}, IM_COL32(86, 86, 86, 255));
        draw->AddLine({origin.x + 337.f, origin.y + 96}, {origin.x + 337.f, origin.y + 205}, IM_COL32(86, 86, 86, 255));
        for (float y : {96.f, 205.f}) draw->AddLine({origin.x + 228.f, origin.y + y}, {origin.x + WIN_TILE_BROWSER_WIDTH, origin.y + y}, IM_COL32(86, 86, 86, 255));
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) visible = false;
    }
    ImGui::End(); if (!visible) Close();
}
#endif
