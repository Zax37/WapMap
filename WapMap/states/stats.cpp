#include "stats.h"
#include "../games/editor.h"
#include "../windows/mapStatistics.h"
#include "../globals.h"
#include "editing_ww.h"
#include "../../shared/commonFunc.h"
#include "../langID.h"
#include "../shared/cWWD.h"
#include <cwchar>
#include <iterator>

extern HGE *hge;

void State::cMapStatsAL::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() == m_hOwn->winStat) {
        m_hOwn->bKill = 1;
        return;
    }
}

State::MapStats::MapStats(WWD::Parser *hp) {
    hMap = hp;
    bKill = 0;
}

void State::MapStats::Init() {
#ifdef WAPMAP_ENABLE_IMGUI
    InitNative();
    return;
#endif
    gui = new gcn::Gui();
    gui->setGraphics(GV->gcnGraphics);
    gui->setInput(GV->gcnInput);
    conMain = new SHR::Container();
    conMain->setDimension(
            gcn::Rectangle(0, 0, hge->System_GetState(HGE_SCREENWIDTH), hge->System_GetState(HGE_SCREENHEIGHT)));
    conMain->setOpaque(0);
    gui->setTop(conMain);

    hAL = new cMapStatsAL(this);

    winStat = new SHR::Win(&GV->gcnParts, GETL2S("Stats", "WindowCaption"));
    winStat->setDimension(gcn::Rectangle(0, 0, 640, 480));
    winStat->setClose(1);
    winStat->setMovable(0);
    winStat->addActionListener(hAL);
    conMain->add(winStat, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 320,
                 hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 240);

    tabbedArea = new SHR::TabbedArea();
    tabbedArea->setDimension(gcn::Rectangle(0, 0, 625, 470));

    conGen = new SHR::Container();
    conGen->setDimension(gcn::Rectangle(0, 0, 620, 460));
    conObjects = new SHR::Container();
    conObjects->setDimension(gcn::Rectangle(0, 0, 620, 460));
    statsPl = new PlaneStat[hMap->GetPlanesCount()];
    iObjCount = 0;
    const auto &treasureTypes = Games::GetInfo(hMap->GetGame()).treasures;
    std::vector<std::string> treasureNames;
    for (const auto &treasure : treasureTypes) treasureNames.push_back(treasure.imageSet);
    std::vector<int> treasures(treasureTypes.size());
    for (int i = 0; i < hMap->GetPlanesCount(); i++) {
        statsPl[i].conPl = new SHR::Container();
        statsPl[i].conPl->setDimension(gcn::Rectangle(0, 0, 620, 460));
        statsPl[i].tileTypes = new SHR::cPieChart();
        int atrcount[6];
        for (int a = 0; a < 5; a++) atrcount[a] = 0;
        for (int y = 0; y < hMap->GetPlane(i)->GetPlaneHeight(); y++)
            for (int x = 0; x < hMap->GetPlane(i)->GetPlaneWidth(); x++) {
                WWD::Tile* tile = hMap->GetPlane(i)->GetTile(x, y);
                if (!tile->IsFilled() || !tile->IsInvisible())
                    atrcount[0]++;
                else {
                    WWD::TileAttrib *atr = hMap->GetTileAttribs(tile->GetID());
                    if (atr == NULL) {
                        atrcount[0]++;
                        continue;
                    }

                    std::vector<WWD::TILE_ATTRIB> attribs = atr->getAttribSummary();
                    for (auto attrib : attribs) {
                        atrcount[attrib > WWD::Attrib_Unknown ? WWD::Attrib_Unknown : attrib]++;
                    }
                }
            }
        if (atrcount[0] > 0)
            statsPl[i].tileTypes->AddPart("empty", atrcount[0], 0xFFFFFFFF);
        if (atrcount[1] > 0)
            statsPl[i].tileTypes->AddPart("solid", atrcount[1], COLOR_SOLID);
        if (atrcount[2] > 0)
            statsPl[i].tileTypes->AddPart("ground", atrcount[2], COLOR_GROUND);
        if (atrcount[3] > 0)
            statsPl[i].tileTypes->AddPart("climb", atrcount[3], COLOR_CLIMB);
        if (atrcount[4] > 0)
            statsPl[i].tileTypes->AddPart("death", atrcount[4], COLOR_DEATH);
        if (atrcount[5] > 0)
            statsPl[i].tileTypes->AddPart("invalid", atrcount[5], 0);
        statsPl[i].tileTypes->SetBgCol(0xFF4d4d4d);
        statsPl[i].tileTypes->Render(200);
        iObjCount += hMap->GetPlane(i)->GetObjectsCount();
        for (int o = 0; o < hMap->GetPlane(i)->GetObjectsCount(); o++) {
            WWD::Object *obj = hMap->GetPlane(i)->GetObjectByIterator(o);
            if (const auto treasure = MapStatistics::Find(obj->GetImageSet(), treasureNames)) ++treasures[*treasure];
        }
    }
    iTreasureCount = 0;
    iPerfectNeed = 0;
    pieTreasures = new SHR::cPieChart();
    for (size_t i = 0; i < treasures.size(); i++) {
        iTreasureCount += treasures[i];
        iPerfectNeed += treasures[i] * treasureTypes[i].value;
        pieTreasures->AddPart(Games::GetText(treasureTypes[i].label).c_str(), treasures[i]);
    }
    pieTreasures->SetBgCol(0xFF4d4d4d);
    pieTreasures->Render(200);

    char tmp[256];
    sprintf(tmp, "%s (~y~%d~l~):", GETL2S("Stats", "Lab_Treasures"), iTreasureCount);
    labTreasures = new SHR::Lab(tmp);
    labTreasures->adjustSize();
    conObjects->add(labTreasures, 210, 5);

    sprintf(tmp, "%s: ~y~%s~l~", "name", hMap->GetName());
    labMapName = new SHR::Lab(tmp);
    labMapName->adjustSize();
    conGen->add(labMapName, 5, 15);
    sprintf(tmp, "%s: ~y~%s~l~", "auth", hMap->GetAuthor());
    labMapAuthor = new SHR::Lab(tmp);
    labMapAuthor->adjustSize();
    conGen->add(labMapAuthor, 5, 35);
    sprintf(tmp, "%s: ~y~%s~l~", "mod. date", hMap->GetDate());
    labMapDate = new SHR::Lab(tmp);
    labMapDate->adjustSize();
    conGen->add(labMapDate, 5, 55);
    sprintf(tmp, "%s: ~y~%d~l~", "lay. count", hMap->GetPlanesCount());
    labMapLayersCount = new SHR::Lab(tmp);
    labMapLayersCount->adjustSize();
    conGen->add(labMapLayersCount, 5, 85);
    sprintf(tmp, "%s: ~y~%d~l~", "obj. count", iObjCount);
    labMapObjectCount = new SHR::Lab(tmp);
    labMapObjectCount->adjustSize();
    conGen->add(labMapObjectCount, 5, 105);
    sprintf(tmp, "%s: ~y~%d~l~", "perf. score", iPerfectNeed);
    labMapPerfectScore = new SHR::Lab(tmp);
    labMapPerfectScore->adjustSize();
    conGen->add(labMapPerfectScore, 5, 125);


    tabbedArea->addTab(GETL2S("Stats", "Tab_General"), conGen);
    tabbedArea->addTab(GETL2S("Stats", "Tab_Objects"), conObjects);
    for (int i = 0; i < hMap->GetPlanesCount(); i++)
        tabbedArea->addTab(hMap->GetPlane(i)->GetName(), statsPl[i].conPl);
    winStat->add(tabbedArea, 5, 15);
}

void State::MapStats::Destroy() {
#ifdef WAPMAP_ENABLE_IMGUI
    DestroyNative();
#endif
}

bool State::MapStats::Think() {
#ifdef WAPMAP_ENABLE_IMGUI
    if (bKill) _popMe({});
    return false;
#endif
    GV->Console->Think();
    try {
        gui->logic();
    }
    catch (gcn::Exception &exc) {
        GV->Console->Printf("~r~Guichan exception: ~w~%s (%s:%d)", exc.getMessage().c_str(), exc.getFilename().c_str(),
                            exc.getLine());
    }
    if (bKill)
        _popMe({});
    return 0;
}

bool State::MapStats::Render() {
#ifdef WAPMAP_ENABLE_IMGUI
    return RenderNative();
#endif
    try {
        gui->draw();
    }
    catch (gcn::Exception &exc) {
        GV->Console->Printf("~r~Guichan exception: ~w~%s (%s:%d)", exc.getMessage().c_str(), exc.getFilename().c_str(),
                            exc.getLine());
    }
    if (tabbedArea->getSelectedTabIndex() == 1) {
        int rx = hge->System_GetState(HGE_SCREENWIDTH) / 2 - 320, ry = hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 240;
        pieTreasures->GetSprite()->Render(rx + 15, ry + 65);
        for (int i = 0; i < 10; i++) {
            SHR::cPieChartEl el = pieTreasures->GetPart(i);
            int dx = rx + 220, dy = ry + 85;
            if (i > 3) {
                dx += 130 * (i > 6 ? 2 : 1);
                dy += 20 * ((i - 4) % 3);
            } else
                dy += 20 * i;

            SHR::SetQuad(&q, el.iColor, dx, dy + 5, dx + 10, dy + 15);
            hge->Gfx_RenderQuad(&q);
            GV->fntMyriad16->printf(dx + 15, dy, HGETEXT_LEFT, "%s ~l~(~y~%d~l~)", 0, el.szDesc, el.iPart);
        }
    } else if (tabbedArea->getSelectedTabIndex() > 1) {
        int plid = tabbedArea->getSelectedTabIndex() - 2;
        statsPl[plid].tileTypes->GetSprite()->Render(500, 500);
    }
    GV->Console->Render();
    return true;
}
