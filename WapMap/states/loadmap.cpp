#include "loadmap.h"
#include "dialog.h"
#include "editing_ww.h"
#include "../../shared/commonFunc.h"
#include "../langID.h"
#include "../cMDI.h"
#include "../io/cWWDx.h"
#include "../version.h"
#include <cstdint>
#include <cstdio>
#include <set>
#include <sstream>
#include "../cDocumentAssets.h"
#include "../../shared/assetBundles.h"
#include "../../shared/jsonMap.h"
#include <iterator>
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#endif

structProgressInfo _ghProgressInfo;

State::LoadMap::LoadMap(std::string map, bool addPlanes, int mw, int mh, const char* name, const char* author) {
    szDir = szFilepath = NULL;
    alt_map = std::move(map);
    alt_planes = addPlanes;
    alt_width = mw;
    alt_height = mh;
    alt_name = name;
    alt_author = author;
    szFilename = new char[2];
    szFilename[0] = '-';
    szFilename[1] = '\0';
}

State::LoadMap::LoadMap(const char *pszFilename) {
    szDir = SHR::GetDir(pszFilename);
    szFilename = SHR::GetFile(pszFilename);
    szFilepath = new char[strlen(pszFilename) + 1];
    strcpy(szFilepath, pszFilename);

    GV->editState->hMruList->PushNewFile(pszFilename, true);
}

State::LoadMap::LoadMap(WWD::Parser* parser) {
    szDir = szFilepath = NULL;
    szFilename = new char[2];
    szFilename[0] = '-';
    szFilename[1] = '\0';

    mapLoading = std::async(std::launch::async, [parser]() {
        auto* dd = new DocumentData;
        dd->iWapMapBuild = -1;
        dd->iMapBuild = 1;
        dd->strMapVersion = "1.0";
        auto* metaHandler = new cIO_WWDx(dd);
        dd->hParser = parser;
        parser->SetCustomMetaSerializer(metaHandler);
        parser->SetFilePath("");
        parser->UpdateDate();

        return dd;
    });
}

State::LoadMap::LoadMap(DocumentData *document) {
    const char *path = document->hParser->GetFilePath();
    szDir = SHR::GetDir(path);
    szFilename = SHR::GetFile(path);
    szFilepath = NULL;
    std::promise<DocumentData *> ready;
    ready.set_value(document);
    mapLoading = ready.get_future();
}

State::LoadMap::~LoadMap() {
}

bool State::LoadMap::Opaque() {
    return false;
}

DocumentData* State::LoadMap::MapLoadTask() {
    WWD::Parser *hParser = nullptr;

    auto *dd = new DocumentData;
    dd->iWapMapBuild = -1;
    dd->iMapBuild = 1;
    dd->strMapVersion = "1.0";
    auto *metaHandler = new cIO_WWDx(dd);

    try {
        if (!alt_map.empty()) {
            std::istringstream is(alt_map, std::ios_base::binary);
            hParser = new WWD::Parser(metaHandler);

            hParser->LoadFromStream(&is);
        } else {
            std::ifstream is(szFilepath, std::ios_base::binary | std::ios_base::in);
            if (is.fail()) throw WWD_EXCEPTION(WWD::Error_OpenAccess);
            if (WWD::IsJsonMap(szFilepath)) {
                const std::string text{std::istreambuf_iterator<char>(is), {}};
                dd->hParser = WWD::LoadJsonMap(text, szFilepath, metaHandler);
                return dd;
            }
            // Games keep other data in *.json, next to the maps.
            if (const std::filesystem::path path(szFilepath); path.extension() == ".json" || path.extension() == ".JSON")
                throw WWD::JsonMapError(WWD::JsonMapError::OtherJson, "Not a *.map.json");
            hParser = new WWD::Parser(szFilepath, metaHandler);

            hParser->LoadFromStream(&is);
        }
    } catch (WWD::Exception &exc) {
        // Published to Think by future::get; worker code does not touch GUI.
        loadError = exc.iErrorCode;

        delete hParser;
        delete metaHandler;
        delete dd;
        return nullptr;
    } catch (const std::exception &) { // shown by Think
        delete hParser;
        delete metaHandler;
        delete dd;
        throw;
    }

    dd->hParser = hParser;
    return dd;
}

void State::LoadMap::Init() {
    gui = new gcn::Gui();
    gui->setGraphics(GV->gcnGraphics);
    gui->setInput(GV->gcnInput);

    std::string winName(GETL(Lang_Opening));
    winName += ' ';
    winName += strlen(szFilename) > 50 ? std::string_view(szFilename, 50) : szFilename;
    winName += "...";
    winLoad = new SHR::Win(&GV->gcnParts, winName);
    winLoad->setDimension(gcn::Rectangle(hge->System_GetState(HGE_SCREENWIDTH) / 2 - 200,
                                         hge->System_GetState(HGE_SCREENHEIGHT) / 2 - 100, 400, 200));
    winLoad->setMovable(false);
    winLoad->setVisible(false);
    winLoad->setVisible(true);
    gui->setTop(winLoad);

    labWhole = new SHR::Lab(GETL(Lang_Progress));
    labWhole->adjustSize();
    winLoad->add(labWhole, 5, 15);

    barWhole = new SHR::ProgressBar(&GV->gcnParts);
    barWhole->setDimension(gcn::Rectangle(0, 0, 380, 31));
    barWhole->setEnd(8);
    winLoad->add(barWhole, 5, 40);

    labAction = new SHR::Lab(GETL(Lang_ActualOperation));
    labAction->adjustSize();
    winLoad->add(labAction, 5, 80);

    barAction = new SHR::ProgressBar(&GV->gcnParts);
    barAction->setDimension(gcn::Rectangle(0, 0, 380, 31));
    barAction->setEnd(100);
    winLoad->add(barAction, 5, 105);

    labDesc = new SHR::Lab("");
    labDesc->adjustSize();
    winLoad->add(labDesc, 5, 140);

    labDesc->setCaption(std::string(GETL(Lang_LoadingMapFile)) + ": ~y~" + szFilename + "~l~");
    labDesc->adjustSize();

    if (!mapLoading.valid()) {
        mapLoading = std::async(std::launch::async, &LoadMap::MapLoadTask, this);
    }
}

void State::LoadMap::Destroy() {
    if (mapLoading.valid()) mapLoading.wait();
    delete winLoad;
    delete barWhole;
    delete barAction;
    delete labWhole;
    delete labAction;
    delete labDesc;
    delete[] szFilepath;
    delete[] szDir;
    delete[] szFilename;
    delete gui;
}

// Without the game's script or files the map opens with no graphics. Tells why, once for each game.
static void WarnAboutMissingGame(WWD::GAME game, const char *file) {
    static std::set<WWD::GAME> warned;
    const auto *script = GV->games.FindByWwdGame(game);
    std::string message;
    if (!script) {
        message = GETL2S("GameScripts", "UnknownGame");
    } else {
        const auto &info = script->GetInfo();
        if (info.describesAssets) return; // the files are next to the map, see AdvanceDocumentAssetLoading
        const auto &path = GV->gamePaths[game];
        if (!path.empty() && (info.archive.empty() || SHR::PathExists(path + "/" + info.archive) ||
                              SHR::PathExists(path + "/Assets"))) return;
        if (!AssetBundles::Find(path, file ? std::string(file).substr(0, std::string(file).find_last_of("/\\") + 1) : "").empty()) return;
        message = GETL2S("GameScripts", "NoFiles");
        if (const auto place = message.find("%s"); place != std::string::npos) message.replace(place, 2, info.name);
    }
    if (warned.insert(game).second) State::MessageBox(PRODUCT_NAME, message.c_str(), ST_DIALOG_ICON_WARNING);
}

void State::LoadMap::ShowError(const std::exception &error) {
    std::string message = std::string(GETL(Lang_ErrorOpeningFile)) + ".\n";
    if (const auto *map = dynamic_cast<const WWD::JsonMapError *>(&error)) {
        const auto reason = map->reason;
        message += reason == WWD::JsonMapError::NotMap ? GETL2S("MapErrors", "NotMap")
            : reason == WWD::JsonMapError::OtherJson ? GETL2S("MapErrors", "OtherJson")
            : reason == WWD::JsonMapError::NewerVersion ? GETL2S("MapErrors", "NewerVersion")
            : reason == WWD::JsonMapError::TooBig ? GETL2S("MapErrors", "TooBig") : GETL2S("MapErrors", "Damaged");
        if (reason == WWD::JsonMapError::Damaged) message += std::string("\n") + GETL2S("MapErrors", "Details") + ": " + error.what();
    } else message += std::string(GETL(Lang_ErrorInfo)) + ":\n" + error.what();
    State::MessageBox(PRODUCT_NAME, message.c_str(), ST_DIALOG_ICON_ERROR);
}

bool State::LoadMap::Think() {
    if (finishing || !wasRendered) return false;
    GV->Console->Think();
#ifndef WAPMAP_ENABLE_IMGUI
    try {
        gui->logic();
    } catch (gcn::Exception &exc) {
        GV->Console->Printf("~r~Guichan exception: ~w~%s (%s:%d)", exc.getMessage().c_str(), exc.getFilename().c_str(),
                            exc.getLine());
    }
#endif

    if (mapLoading.wait_for(std::chrono::milliseconds(1)) == std::future_status::ready) {
        finishing = true;
        DocumentData* dd = nullptr;
        try { dd = mapLoading.get(); }
        catch (const std::exception& error) {
            ShowError(error);
        }
        if (loadError >= 0) {
            char message[512];
            std::snprintf(message, sizeof(message), "%s.\n%s:\n%s: %d", GETL(Lang_ErrorOpeningFile),
                GETL(Lang_ErrorInfo), GETL(Lang_Number), loadError);
            GV->Console->Printf("~r~WWD exception [~y~%d~r~]", loadError);
            State::MessageBox(PRODUCT_NAME, message, ST_DIALOG_ICON_ERROR);
        }

        if (dd) {
            if (!alt_map.empty()) {
                dd->hParser->SetName(alt_name.c_str());
                dd->hParser->SetAuthor(alt_author.c_str());
                auto mainPlane = dd->hParser->GetMainPlane();
                if (!alt_planes) {
                    for (int i = 0; i < dd->hParser->GetPlanesCount(); i++) {
                        if (dd->hParser->GetPlane(i) != mainPlane) {
                            dd->hParser->DeletePlane(i);
                            --i;
                        }
                    }
                }
                dd->hParser->SetStartX(alt_width * mainPlane->GetTileWidth() / 2);
                dd->hParser->SetStartY(alt_height * mainPlane->GetTileHeight() / 2);
                mainPlane->Resize(alt_width, alt_height, 0, 0, true);
                dd->hParser->SetFilePath("");
                dd->hParser->UpdateDate();
            }

            if (dd->iWapMapBuild != -1) {
                GV->Console->Printf("~w~Found extended meta tags (generated by WM v~y~%s ~w~b~y~%d~w~).",
                                    dd->strWapMapVersion.c_str(), dd->iWapMapBuild);
            }

            GV->Console->Printf("~g~WWD loaded.~w~");


            InitializeEmptyDocumentAssets(dd, szDir ? szDir : "", szFilename);
            StartDocumentAssetLoading(dd);

            GV->Console->Printf("~g~Map loaded ~w~(~y~%s~w~ by ~y~%s~w~, base level %d).", dd->hParser->GetName(),
                dd->hParser->GetAuthor(), dd->hParser->GetBaseLevel());
            WarnAboutMissingGame(dd->hParser->GetGame(), dd->hParser->GetFilePath());
        }

        _popMe({ ReturnCodeType::LoadMap, reinterpret_cast<std::intptr_t>(dd) });
    }

    return false;
}

bool State::LoadMap::Render() {
#ifdef WAPMAP_ENABLE_IMGUI
    const auto* viewport = ImGui::GetMainViewport();
    const auto title = std::string(winLoad->getCaption()) + "###WapMapLoadMap";
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({420, 205}, ImGuiCond_Always);
    if (WapMapImGui::BeginFixedWindow(title.c_str(), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse, false)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, nullptr, winLoad->getCaption().c_str());
        ImGui::SetCursorPos({12, 34});
        WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, ImGui::GetCursorScreenPos(), GETL(Lang_Progress));
        ImGui::SetCursorPos({12, 59});
        ImGui::ProgressBar(-1.f - static_cast<float>(ImGui::GetTime()), {396, 28}, "");
        ImGui::SetCursorPos({12, 101});
        WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, ImGui::GetCursorScreenPos(), GETL(Lang_ActualOperation));
        ImGui::SetCursorPos({12, 126});
        if (ImGui::BeginChild("description", {396, 62}, ImGuiChildFlags_None))
            WapMapImGui::WrappedBitmapMarkupText(*hge, *GV->fntMyriad16, labDesc->getCaption().c_str(), 380);
        ImGui::EndChild();
    }
    ImGui::End();
    wasRendered = true;
    return false;
#else
    try {
        gui->draw();
        wasRendered = true;
    } catch (gcn::Exception &exc) {
        GV->Console->Printf("~r~Guichan exception: ~w~%s (%s:%d)", exc.getMessage().c_str(), exc.getFilename().c_str(),
                            exc.getLine());
    }
    GV->Console->Render();
    return false;
#endif
}

/*void State::LoadMap::ParallelTrigger() {
    labWhole->setCaption(_ghProgressInfo.strGlobalCaption);
    labWhole->adjustSize();
    labDesc->setCaption(_ghProgressInfo.strDetailedCaption);
    labDesc->adjustSize();
    barWhole->setProgress(_ghProgressInfo.iGlobalProgress);
    barWhole->setEnd(_ghProgressInfo.iGlobalEnd);
    barAction->setProgress(_ghProgressInfo.iDetailedProgress);
    barAction->setEnd(_ghProgressInfo.iDetailedEnd);
    Think();
    GV->StateMgr->ManualRenderStart();
    Render();
    GV->StateMgr->ManualRenderStop();
}*/
