#ifndef META_H
#define META_H

#include "anims.h"
#include "imageSets.h"
#include "sounds.h"
#include "../cDataController.h"
#include <optional>

class cMetaAsset : public cAsset {
    cAssetBank<cAsset>* hBank = 0;
    cAsset* hAsset;
    std::optional<cFile> replaced; // the game's file, when the asset is one of the game

    friend class cBankMeta;
public:
    // The asset belongs to its bank.
    cMetaAsset(cAssetBank<cAsset>* hBank, cAsset* hAsset) : hBank(hBank), hAsset(hAsset) {}

    void Load() override { hAsset->Load(); _bLoaded = true; }
    void Unload() override { hAsset->Unload(); }
};

class cBankMeta : public cAssetBank<cMetaAsset> {
    cAssetPackage* hPackage;
    std::vector<cAssetBank<cAsset>*> hBanks;

    void Load(cMetaAsset &meta);
public:
    explicit cBankMeta(cDataController *hDC, cAssetPackage* levelPackage, cBankImageSet *hImageBank, cBankSound *hSoundBank, cBankAni *hAniBank);

    cMetaAsset *AllocateAssetForMountPoint(cDC_MountEntry mountEntry) override;
    std::string GetMountPointForFile(std::string strFilePath, std::string strPrefix) override;

    void BatchProcessEnd() override;

    const std::string& GetFolderName() override;

    void DeleteAsset(cMetaAsset *hAsset) override;
};

#endif //META_H
