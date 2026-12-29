#ifndef H_C_BUNDLEFEED
#define H_C_BUNDLEFEED

#include "cVirtualFeed.h"
#include "../shared/assetBundles.h"
#include <memory>

// Converted files of a game in place of its archive.
class cBundleFeed : public cVirtualFeed {
public:
    cBundleFeed(const std::string &directory, std::unique_ptr<AssetBundles> source) : bundles(std::move(source)) {
        myType = Feed_Unknown;
        strAbsoluteLocation = directory;
        for (auto &file : bundles->GetFiles()) files[std::move(file)];
    }

    bool IsEmpty() const { return files.empty(); }

    void ReadingStop() override { bundles->Release(); }

protected:
    std::vector<unsigned char> Make(const std::string &path) override { return bundles->Read(path); }

private:
    std::unique_ptr<AssetBundles> bundles;
};

#endif
