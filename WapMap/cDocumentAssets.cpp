#include "cDocumentAssets.h"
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
#include <memory>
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
    dd->hDataCtrl->CreatePackage("GAME", "GAME", cDC_STANDARD);
    char dataSourceName[64];
    switch (dd->hParser->GetGame()) {
    case WWD::Game_Claw:
    case WWD::Game_Claw2: {
        dd->hDataCtrl->CreatePackage("CLAW", "CLAW", cDC_STANDARD);
        sprintf(dataSourceName, "LEVEL%d", dd->hParser->GetBaseLevel());
        auto levelPackage = dd->hDataCtrl->CreatePackage(dataSourceName, "LEVEL", cDC_STANDARD);

        if (customFileFeed) {
            dd->hMetaBank = new cBankMeta(dd->hDataCtrl, levelPackage, dd->hSprBank, dd->hSndBank, dd->hAniBank);
            dd->hDataCtrl->RegisterAssetBank(dd->hMetaBank);
        }
        break;
    }
    case WWD::Game_GetMedieval:
        dd->hDataCtrl->CreatePackage("ENEMIES", "ENEMIES", cDC_STANDARD);
        dd->hDataCtrl->CreatePackage("PLAYERS", "PLAYERS", cDC_STANDARD);
        sprintf(dataSourceName, "DUNGEON%d", dd->hParser->GetBaseLevel());
        dd->hDataCtrl->CreatePackage(dataSourceName, "DUNGEON", cDC_STANDARD);
        break;
    case WWD::Game_Gruntz:
        dd->hDataCtrl->CreatePackage("GRUNTZ", "GRUNTZ", cDC_STANDARD);
        sprintf(dataSourceName, "AREA%d", dd->hParser->GetBaseLevel());
        dd->hDataCtrl->CreatePackage(dataSourceName, "LEVEL", cDC_STANDARD);
        break;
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
        if (active) {
            // Asset browsers and object editors may retain pointers into banks.
            if (editor->iActiveTool == EWW_TOOL_EDITOBJ) editor->SetTool(EWW_TOOL_NONE);
            editor->PrepareForDocumentSwitch();
        }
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
            editor->DocumentSwitched();
            editor->SynchronizeWithParser();
        }
        if (document->hViewport) document->hViewport->MarkToRedraw();
        GV->Console->Printf("~g~Assets loaded for %s.", document->hParser->GetName());
    }
    CancelDocumentAssetLoading(document);
}

void InitializeEmptyDocumentAssets(DocumentData* document, const std::string& directory, const std::string& filename) {
    InitializeAssets(document, "", directory, filename, false);
}
