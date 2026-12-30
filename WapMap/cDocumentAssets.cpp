#include "cDocumentAssets.h"
#include "langID.h"
#include "games/editor.h"
#include "cMDI.h"
#include "cooperativeTask.h"
#include "cParallelLoop.h"
#include "globals.h"
#include "states/editing_ww.h"
#include "databanks/tiles.h"
#include "databanks/imageSets.h"
#include "databanks/sounds.h"
#include "databanks/anims.h"
#include "databanks/logics.h"
#include "databanks/meta.h"
#include "databanks/palettes.h"
#include "../shared/commonFunc.h"
#include "states/dialog.h"
#include "version.h"
#include <memory>
#include <set>
#include <stdexcept>

namespace {
void InitializeAssets(DocumentData* dd, const std::string& gamePath,
                      const std::string& directory, const std::string& filename, bool mountFeeds,
                      cParallelLoop* loop = nullptr) {
    if (mountFeeds) GV->Console->Printf("~w~Mounting VFS...");

    dd->hDataCtrl = new cDataController(dd->hParser, gamePath,
                                        directory, filename, mountFeeds, loop);
    if (mountFeeds) GV->Console->Printf(" ~y~REZ file:       ~g~%s", !dd->hDataCtrl->GetFeed(DB_FEED_REZ)
        ? "~r~[not mounted]" : dd->hDataCtrl->GetFeed(DB_FEED_REZ)->GetAbsoluteLocation().c_str());
    if (mountFeeds) GV->Console->Printf(" ~y~Disc directory: ~g~%s", !dd->hDataCtrl->GetFeed(DB_FEED_DISC)
        ? "~r~[not mounted]" : dd->hDataCtrl->GetFeed(DB_FEED_DISC)->GetAbsoluteLocation().c_str());
    cFileFeed* customFileFeed = dd->hDataCtrl->GetFeed(DB_FEED_CUSTOM);
    if (mountFeeds) GV->Console->Printf(" ~y~Custom dir:     ~g~%s", !customFileFeed
        ? "~r~[not mounted]" : customFileFeed->GetAbsoluteLocation().c_str());
    dd->hTilesBank = new cBankTile(dd->hDataCtrl);
    dd->hSprBank = new cBankImageSet(dd->hDataCtrl);
    dd->hSndBank = new cBankSound(dd->hDataCtrl);
    dd->hAniBank = new cBankAni(dd->hDataCtrl);
    dd->hCustomLogicBank = new cBankLogic(dd->hDataCtrl);
    dd->hPalettesBank = new cBankPalettes(dd->hDataCtrl, dd->hSprBank, dd->hTilesBank);

    dd->hDataCtrl->RegisterAssetBank(dd->hPalettesBank);
    dd->hDataCtrl->RegisterAssetBank(dd->hTilesBank);
    dd->hDataCtrl->RegisterAssetBank(dd->hSprBank);
    dd->hDataCtrl->RegisterAssetBank(dd->hSndBank);
    dd->hDataCtrl->RegisterAssetBank(dd->hAniBank);
    dd->hDataCtrl->RegisterAssetBank(dd->hCustomLogicBank);

    if (mountFeeds) GV->Console->Printf("Creating packages...");
    const auto& info = Games::GetInfo(dd->hParser->GetGame());
    if (info.packages.empty()) dd->hDataCtrl->CreatePackage("GAME", "GAME", cDC_STANDARD);
    const auto* format = dd->hParser->GetFormat();
    for (const auto& description : info.packages) {
        if (description.otherLevels) {
            if (!format) continue;
            for (int level : format->GetLevels())
                dd->hDataCtrl->CreatePackage(Games::InsertNumber(description.source, level),
                                             Games::InsertNumber(description.mount, level))->SetOtherLevel();
            continue;
        }
        const auto source = Games::InsertNumber(description.source, dd->hParser->GetBaseLevel());
        auto* package = dd->hDataCtrl->CreatePackage(source.c_str(), description.mount.c_str(), cDC_STANDARD);
        if (description.describesAssets && customFileFeed && !dd->hMetaBank) {
            dd->hMetaBank = new cBankMeta(dd->hDataCtrl, package, dd->hSprBank, dd->hSndBank, dd->hAniBank);
            dd->hDataCtrl->RegisterAssetBank(dd->hMetaBank);
        }
    }
    dd->hDataCtrl->CreatePackage("", "CUSTOM", cDC_CUSTOM);

}
}

// A fiber preserves the existing bank loaders' call stacks while yielding at
// their progress checkpoints. All renderer access stays on the render thread.
class DocumentAssetLoading : public cParallelCallback {
    cParallelLoop loop;
    std::string gamePath, directory, filename, sourcePath;
    WWD::GAME game;
    int baseLevel;
    std::unique_ptr<CooperativeTask> task;

public:
    DocumentData pending{};

    explicit DocumentAssetLoading(DocumentData* document) {
        pending.hParser = document->hParser;
        game = document->hParser->GetGame();
        baseLevel = document->hParser->GetBaseLevel();
        sourcePath = document->hParser->GetFilePath();
        gamePath = GV->gamePaths[document->hParser->GetGame()];
        const char* path = document->hParser->GetFilePath();
        if (path && *path) {
            char* dir = SHR::GetDir(path);
            char* file = SHR::GetFile(path);
            directory = dir;
            filename = file;
            delete[] dir;
            delete[] file;
        }
        loop.SetCallback(this);
        loop.SetFPS(0); // Every checkpoint, including frames with zero delta.
        task = std::make_unique<CooperativeTask>([this](CooperativeTask&) {
            InitializeAssets(&pending, gamePath, directory, filename, true, &loop);
            pending.hDataCtrl->UpdateAllPackages();
            pending.hDataCtrl->SetLooper(nullptr);
            // Later reads open the archive on their own, so other programs may replace it.
            if (auto* archive = pending.hDataCtrl->GetFeed(DB_FEED_REZ)) archive->ReadingStop();
        });
    }

    ~DocumentAssetLoading() {
        task.reset(); // Cancel and unwind before destroying the banks.
        DeleteDocumentAssets(&pending);
    }

    void ParallelTrigger() override { task->Checkpoint(); }
    bool Resume() { return task->Resume(); }
    bool IsCurrent(DocumentData* document) const {
        return game == document->hParser->GetGame() &&
               baseLevel == document->hParser->GetBaseLevel() &&
               sourcePath == document->hParser->GetFilePath() &&
               gamePath == GV->gamePaths[game];
    }
    bool Succeeded() const {
        try {
            task->RethrowError();
            return true;
        } catch (const std::exception& error) {
            GV->Console->Printf("~r~Asset loading failed: %s", error.what());
        } catch (...) {
            GV->Console->Print("~r~Asset loading failed.");
        }
        return false;
    }
};

void DeleteDocumentAssets(DocumentData* dd) {
    // Meta assets own entries in the image/sound/animation banks.
    delete dd->hMetaBank;
    delete dd->hPalettesBank;
    delete dd->hTilesBank;
    delete dd->hSprBank;
    delete dd->hSndBank;
    delete dd->hAniBank;
    delete dd->hCustomLogicBank;
    delete dd->hDataCtrl;
}

void CancelDocumentAssetLoading(DocumentData* document) {
    delete document->assetLoading;
    document->assetLoading = nullptr;
}

void StartDocumentAssetLoading(DocumentData* document) {
    CancelDocumentAssetLoading(document);
    try {
        document->assetLoading = new DocumentAssetLoading(document);
    } catch (const std::exception& error) {
        GV->Console->Printf("~r~Unable to start asset loading: %s", error.what());
    }
}

void AdvanceDocumentAssetLoading(DocumentData* document) {
    auto* job = document->assetLoading;
    if (!job) return;
    if (!job->IsCurrent(document)) {
        StartDocumentAssetLoading(document);
        return;
    }
    if (!job->Resume()) return;
    if (!GV->editState->_isOnTop()) return;
    if (job->Succeeded()) {
        auto* editor = GV->editState;
        const bool active = editor->MDI->GetActiveDoc() == document;
        // Asset browsers and object editors may retain pointers into banks.
        if (active) editor->PrepareForDocumentSwitch();
        if (document->objectEdit.editor) document->objectEdit.editor->AssetsReplaced();
        auto& pending = job->pending;
        std::swap(document->hDataCtrl, pending.hDataCtrl);
        std::swap(document->hTilesBank, pending.hTilesBank);
        std::swap(document->hSprBank, pending.hSprBank);
        std::swap(document->hSndBank, pending.hSndBank);
        std::swap(document->hAniBank, pending.hAniBank);
        std::swap(document->hCustomLogicBank, pending.hCustomLogicBank);
        std::swap(document->hMetaBank, pending.hMetaBank);
        std::swap(document->hPalettesBank, pending.hPalettesBank);
        for (int i = 0; i < document->hParser->GetPlanesCount(); ++i) {
            auto* tree = document->hPlaneData[i]->ObjectData.hQuadTree;
            if (!tree) continue;
            tree->SetBank(document->hSprBank);
            auto* plane = document->hParser->GetPlane(i);
            for (int j = 0; j < plane->GetObjectsCount(); ++j)
                tree->UpdateObject(plane->GetObjectByIterator(j));
            if (plane->GetFlags() & WWD::Flag_p_MainPlane)
                tree->UpdateObject(document->hStartingPosObj);
        }
        if (active) {
            document->bKeepView = true; // the map could be moved while its files were loading
            editor->DocumentSwitched();
            editor->SynchronizeWithParser();
        }
        if (document->hViewport) document->hViewport->MarkToRedraw();
        GV->Console->Printf("~g~Assets loaded for %s.", document->hParser->GetName());
        const auto& info = Games::GetInfo(document->hParser->GetGame());
        static std::set<std::string> warned;
        if (info.describesAssets && !document->hDataCtrl->GetFeed(DB_FEED_REZ) && warned.insert(info.id).second) {
            CancelDocumentAssetLoading(document);
            std::string message = GETL2S("GameScripts", "NoFilesByMap");
            if (const auto place = message.find("%s"); place != std::string::npos) message.replace(place, 2, info.name);
            State::MessageBox(PRODUCT_NAME, message.c_str(), ST_DIALOG_ICON_WARNING);
            return;
        }
        static std::set<std::string> warnedFolders;
        if (document->hDataCtrl->HasUnusedOwnFiles()) {
            const auto folder = document->hDataCtrl->GetFeed(DB_FEED_CUSTOM)->GetAbsoluteLocation();
            if (warnedFolders.insert(folder).second) {
                CancelDocumentAssetLoading(document);
                std::string message = GETL2S("GameScripts", "UnusedOwnFiles");
                if (const auto place = message.find("%s"); place != std::string::npos) message.replace(place, 2, folder);
                State::MessageBox(PRODUCT_NAME, message.c_str(), ST_DIALOG_ICON_WARNING);
                return;
            }
        }
    }
    CancelDocumentAssetLoading(document);
}

void InitializeEmptyDocumentAssets(DocumentData* document, const std::string& directory, const std::string& filename) {
    InitializeAssets(document, "", directory, filename, false);
}
