#include "meta.h"
#include "../globals.h"
#include "../cParallelLoop.h"

static const std::string prefix = "LEVEL";

cBankMeta::cBankMeta(cDataController *hDC, cAssetPackage* levelPackage, cBankImageSet *hImageBank, cBankSound *hSoundBank, cBankAni *hAniBank): cAssetBank<cMetaAsset>(hDC) {
    hPackage = levelPackage;
    hBanks.push_back((cAssetBank<cAsset>*)hAniBank);
    hBanks.push_back((cAssetBank<cAsset>*)hSoundBank);
    hBanks.push_back((cAssetBank<cAsset>*)hImageBank);
}

cMetaAsset * cBankMeta::AllocateAssetForMountPoint(cDC_MountEntry mountEntry) {
    cAssetBank<cAsset>* hBank = hBanks[mountEntry.strMountPoint.c_str()[7] - '0'];
    cDC_MountEntry metaMountEntry;
    metaMountEntry.strMountPoint = mountEntry.strMountPoint.c_str() + 8;
    metaMountEntry.vFiles = mountEntry.vFiles;
    // A file of the map can have the name of one of the game, and is used in its place.
    const cDC_MountEntry *existing = hDC->GetMountEntry(metaMountEntry.strMountPoint);
    cAsset *asset = existing ? existing->hAsset : nullptr;
    std::optional<cFile> replaced;
    if (asset) {
        replaced = asset->GetFile();
        // The map's asset bundles come first.
        if (hDC->GetFeedPriority(replaced->hFeed) <= hDC->GetFeedPriority(mountEntry.vFiles[0].hFeed))
            asset->SetFile(mountEntry.vFiles[0]);
    } else {
        asset = hBank->AllocateAssetForMountPoint(metaMountEntry);
    }
    auto metaAsset = new cMetaAsset(hBank, asset);
    metaAsset->replaced = replaced;
    metaAsset->_hBank = (cAssetBank<cAsset>*)this;
    metaAsset->SetFile(mountEntry.vFiles[0]);
    m_vAssets.push_back(metaAsset);
    return metaAsset;
}

void cBankMeta::Load(cMetaAsset &meta) {
    // The game simulator may still be using the previous animation, and its bank doesn't delete it either.
    if (meta.hBank != hBanks[0]) meta.hAsset->Unload();
    meta.Load();
    meta.SetForceReload(false);
}

std::string cBankMeta::GetMountPointForFile(std::string strFilePath, std::string strPrefix) {
    for (int i = 0; i < hBanks.size(); i++) {
        std::string mountPoint = hBanks[i]->GetMountPointForFile(strFilePath, strPrefix);
        if (!mountPoint.empty()) {
            mountPoint.replace(mountPoint.find(strPrefix), strPrefix.length(), prefix);
            return "/" + prefix + "/" + std::to_string(i) + mountPoint.c_str();
        }
    }

    return "";
}

void cBankMeta::BatchProcessEnd() {
    for (auto & m_vAsset : m_vAssets) {
        if (hDC->GetLooper()) hDC->GetLooper()->Tick();
        if (m_vAsset->IsLoaded() && !m_vAsset->NeedReload()) continue;
        m_vAsset->hAsset->SetPackage(hPackage);
        Load(*m_vAsset);
    }
}

const std::string & cBankMeta::GetFolderName() {
    return prefix;
}

void cBankMeta::DeleteAsset(cMetaAsset *hAsset) {
    for (size_t i = 0; i < m_vAssets.size(); i++) {
        if (m_vAssets[i] == hAsset) {
            m_vAssets.erase(m_vAssets.begin() + i);
            break;
        }
    }
    if (hAsset->replaced) {
        hAsset->hAsset->SetFile(*hAsset->replaced);
        Load(*hAsset);
    } else {
        hAsset->hBank->DeleteAsset(hAsset->hAsset);
    }
    delete hAsset;
}
