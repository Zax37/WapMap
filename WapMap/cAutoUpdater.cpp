#include "cAutoUpdater.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <utility>
#include "globals.h"
#include "langID.h"
#include "../shared/commonFunc.h"
#include "states/editing_ww.h"
#include "resources.h"
#include "version.h"
#include "../shared/zipFile.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "imguiTheme.h"
#endif

#define RELEASES_API "https://api.github.com/repos/Zax37/WapMap/releases/latest"

extern HGE *hge;

cAutoUpdater *_AU_GLOBAL_PTR;

bool isDisplayingFirstRunMessage() {
    return GV->bFirstRun && GV->editState->FirstRun_data;
}

void from_json(const nlohmann::json &j, GitAPIReleaseAsset &releaseAsset) {
    j.at("browser_download_url").get_to(releaseAsset.browser_download_url);
    j.at("size").get_to(releaseAsset.size);
}

void cAUAL::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() == m_hOwn->butYes) {
#ifdef _WIN32
        if (!m_hOwn->updatePackage.empty()) {
            std::vector<ZipEntry> entries;
            if (!ReadZip(m_hOwn->updatePackage, entries)) {
                GV->Console->Print("~r~The downloaded update is damaged!");
                m_hOwn->bKill = true;
                return;
            }

            std::string prefix = ".wm_update";

            CreateDirectory(prefix.c_str(), NULL);
            SetFileAttributes(prefix.c_str(), FILE_ATTRIBUTE_HIDDEN);

            for (const auto &entry : entries) {
                const std::filesystem::path path(prefix + "/" + entry.name);
                std::error_code error;
                if (entry.name.back() == '/') {
                    std::filesystem::create_directories(path, error);
                    continue;
                }
                std::filesystem::create_directories(path.parent_path(), error);
                std::ofstream file(path, std::ios::binary);
                file.write(entry.data.data(), static_cast<std::streamsize>(entry.data.size()));
                file.close();
                if (!file) {
                    GV->Console->Printf("~r~Couldn't write ~y~%s~r~! (no write access?)", entry.name.c_str());
                    m_hOwn->bKill = true;
                    return;
                }
            }

            prefix += ".exe";

            HRSRC hResource = FindResource(nullptr, MAKEINTRESOURCEA(WM_UPDATER), "TEXT");
            HGLOBAL hMemory = LoadResource(nullptr, hResource);
            size_t dwSize = SizeofResource(nullptr, hResource);
            void *lpLock = LockResource(hMemory);
            HANDLE hFile = CreateFile(prefix.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                      NULL);
            DWORD dwByteWritten;
            WriteFile(hFile, lpLock, dwSize, &dwByteWritten, NULL);
            CloseHandle(hFile);
            FreeResource(hMemory);

            if (dwByteWritten == dwSize) {
                ShellExecuteA(
                        NULL,
                        "open",
                        prefix.c_str(),
                        "",
                        "",
                        SW_SHOWNORMAL
                );
                exit(666);
            } else {
                GV->Console->Print("~r~Couldn't create updater executable! (no write access?)");
            }
        } else m_hOwn->TransformToDownload();
#endif
    } else if (actionEvent.getSource() == m_hOwn->butNo) {
        m_hOwn->bKill = 1;
    }
}

cAUAL::cAUAL(cAutoUpdater *owner) {
    m_hOwn = owner;
}

cAutoUpdater::cAutoUpdater() {
    iState = AU_NONE;
    _AU_GLOBAL_PTR = this;
    winActualize = NULL;
    hAL = NULL;
    //hVP = NULL;
    vpActualize = NULL;
    labActualize = NULL;
    butYes = butNo = NULL;

    GV->Console->Printf("Checking for updates on ~y~%s~w~...", RELEASES_API);
    download = std::make_unique<Platform::Download>(RELEASES_API);
    iState = AU_SEARCHING_FOR_UPDATES;
}

// Returns true when there's nothing more to do.
bool cAutoUpdater::Think() {
#ifdef WAPMAP_ENABLE_IMGUI
    if (auto *button = std::exchange(pressed, nullptr)) button->simulateAction("");
#endif
    switch (iState) {
        case AU_SEARCHING_FOR_UPDATES: {
            if (!download->IsFinished()) return false;
            const auto finished = std::move(download);
            if (!finished->IsSuccessful()) {
                GV->Console->Printf("~r~Failed to check for updates: %s!", finished->GetError().c_str());
                return true;
            }
            return HandleReleaseInfo(finished->GetData());
        }
        case AU_ASKING_TO_UPDATE:
            return bKill;
        case AU_DOWNLOADING_UPDATE: {
            if (bKill) return true;
            const double size = std::max<uint32_t>(releaseAsset.size, 1);
            pbProgress->setProgress(static_cast<int>(std::min(10.0, 10.0 * download->GetReceivedBytes() / size)));
            if (!download->IsFinished()) return false;
            const auto finished = std::move(download);
            if (!finished->IsSuccessful() || finished->GetData().size() != releaseAsset.size) {
                GV->Console->Printf("~r~Couldn't download the update: %s!",
                                    finished->IsSuccessful() ? "wrong size" : finished->GetError().c_str());
                return true;
            }
            updatePackage = std::move(finished->GetData());
            TransformToExit();
            return false;
        }
        default:
            return true;
    }
}

bool cAutoUpdater::HandleReleaseInfo(const std::string &response) {
    try {
        auto parsed = nlohmann::json::parse(response);
        auto tag_name = parsed["tag_name"].get<std::string>();
        int majorVersion, minorVersion, patchVersion;

        if (sscanf(tag_name.c_str(), "v%d.%d.%d", &majorVersion, &minorVersion, &patchVersion) != 3) {
            GV->Console->Print("~r~Received unexpected response from Git API when checking for updates!");
            GV->Console->Print(response.c_str());
            return true;
        }

        if (majorVersion > MAJOR_VERSION ||
            (majorVersion == MAJOR_VERSION && (minorVersion > MINOR_VERSION ||
                                               (minorVersion == MINOR_VERSION && patchVersion > PATCH_VERSION)
            ))
                ) {
            GV->Console->Printf("New version available to download: %s", tag_name.c_str());

            auto assets = parsed["assets"].get<std::vector<GitAPIReleaseAsset>>();
            for (auto asset : assets) {
                if (!asset.browser_download_url.empty()) {
                    releaseAsset = asset;
                    PopupQuestion();
                    return false;
                }
            }

            GV->Console->Printf("~r~Just kidding. Nothing to download there.");
            return true;
        }
        GV->Console->Printf("All up to date!");
        return true;
    } catch (...) {
        GV->Console->Print("~r~Failed to check for updates!");
        return true;
    }
}

cAutoUpdater::~cAutoUpdater() {
    _AU_GLOBAL_PTR = nullptr; // the first run window asks it for an update
    if (winActualize != NULL) {
        delete butYes, butNo;
        delete labActualize;
        delete winActualize;
        delete hAL;
        delete vpActualize;
        //delete hVP;
    }
}

void cAutoUpdater::PopupQuestion() {
    iState = AU_ASKING_TO_UPDATE;
    if (isDisplayingFirstRunMessage()) return;

    hAL = new cAUAL(this);
    if (winActualize == NULL)
        winActualize = new SHR::Win(&GV->gcnParts, GETL(Lang_ActualizeCaption));
    else
        winActualize->setCaption(GETL(Lang_ActualizeCaption));
    winActualize->setDimension(
            gcn::Rectangle(0, 0, 400, 120 + GV->fntMyriad16->GetStringBlockHeight(390, GETL(Lang_ActualizeQuestion))));
    if (labActualize == NULL)
        labActualize = new SHR::Lab(GETL(Lang_ActualizeQuestion));
    else
        labActualize->setCaption(GETL(Lang_ActualizeQuestion));
    labActualize->setAlignment(Graphics::CENTER);
    labActualize->adjustSize();
    labActualize->setHeight(winActualize->getHeight() - 60);
    winActualize->add(labActualize, (winActualize->getWidth() - labActualize->getWidth()) / 2, 15);
    GV->editState->conMain->add(winActualize, hge->System_GetState(HGE_SCREENWIDTH) / 2 - 200,
              hge->System_GetState(HGE_SCREENHEIGHT) / 2 - winActualize->getHeight() / 2);

    butYes = new SHR::But(GV->hGfxInterface, GETL(Lang_Yes));
    butYes->setDimension(gcn::Rectangle(0, 0, 100, 32));
    butYes->addActionListener(hAL);
    winActualize->add(butYes, 75, winActualize->getHeight() - 55);

    butNo = new SHR::But(GV->hGfxInterface, GETL(Lang_No));
    butNo->setDimension(gcn::Rectangle(0, 0, 100, 32));
    butNo->addActionListener(hAL);
    winActualize->add(butNo, 225, winActualize->getHeight() - 55);
#ifdef WAPMAP_ENABLE_IMGUI
    winActualize->setVisible(false); // an open map would cover it
#endif
}

#ifdef WAPMAP_ENABLE_IMGUI
void cAutoUpdater::DrawImGui() {
    if (!winActualize || bKill || !GV->editState->_isOnTop()) return;
    const std::string text = labActualize->getCaption();
    const float textHeight = GV->fntMyriad16->GetStringBlockHeight(370, text.c_str());
    const bool downloading = iState == AU_DOWNLOADING_UPDATE;
    const float height = textHeight + (downloading ? 130.f : 100.f);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({400, height}, ImGuiCond_Always);
    const std::string title = std::string(winActualize->getCaption()) + "###WapMapUpdate";
    if (WapMapImGui::BeginFixedWindow(title.c_str(), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse, false)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, nullptr, winActualize->getCaption().c_str());
        ImGui::SetCursorPos({15, 35});
        WapMapImGui::WrappedBitmapText(*hge, *GV->fntMyriad16, text.c_str(), 370);
        if (downloading) {
            ImGui::SetCursorPos({15, textHeight + 45});
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImGui::GetStyleColorVec4(ImGuiCol_CheckMark));
            ImGui::ProgressBar(std::min(1.f, static_cast<float>(download->GetReceivedBytes()) /
                                             static_cast<float>(std::max<uint32_t>(releaseAsset.size, 1))), {370, 24}, "");
            ImGui::PopStyleColor();
        }
        std::vector<SHR::But *> buttons;
        for (auto *button : {butYes, butNo}) if (button->isLocallyVisible()) buttons.push_back(button);
        float x = 200.f - (static_cast<float>(buttons.size()) * 110.f - 10.f) / 2;
        for (auto *button : buttons) {
            ImGui::SetCursorPos({x, height - 45});
            if (WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, button->getCaption().c_str(), {100, 33}))
                pressed = button;
            x += 110.f;
        }
    }
    ImGui::End();
}
#endif

void cAutoUpdater::TransformToExit() {
    pbProgress->setVisible(0);
    butNo->setVisible(0);

    butYes->setCaption(GETL(Lang_OK));
    butYes->setX(150);
    butYes->setVisible(1);

    labActualize->setCaption(GETL(Lang_PatchRestart));
    labActualize->adjustSize();
    winActualize->setWidth(std::max(winActualize->getWidth(), labActualize->getWidth() + 30));
    winActualize->setX((hge->System_GetState(HGE_SCREENWIDTH) - winActualize->getWidth()) / 2);
    labActualize->setX((winActualize->getWidth() - labActualize->getWidth()) / 2);
    butYes->setX((winActualize->getWidth() - butYes->getWidth()) / 2);

    iState = AU_ASKING_TO_UPDATE;
}

void cAutoUpdater::TransformToDownload() {
    butYes->setVisible(0);
    labActualize->setCaption(GETL(Lang_DownloadingUpdate));
    labActualize->adjustSize();
    labActualize->setX((winActualize->getWidth() - labActualize->getWidth()) / 2);
    butNo->setX(150);
    butNo->setCaption(GETL(Lang_Cancel));
    pbProgress = new SHR::ProgressBar(&GV->gcnParts);
    pbProgress->setDimension(gcn::Rectangle(0, 0, 380, 31));
    pbProgress->setProgress(0);
    pbProgress->setEnd(10);
    winActualize->add(pbProgress, 10, 40);

    /*hVP = new cAUVP(this);

    vpActualize = new WIDG::Viewport(hVP, 0);
    winActualize->add(vpActualize, 5, 5);*/

    download = std::make_unique<Platform::Download>(releaseAsset.browser_download_url);
    iState = AU_DOWNLOADING_UPDATE;
}
