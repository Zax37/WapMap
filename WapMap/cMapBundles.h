#ifndef H_C_MAPBUNDLES
#define H_C_MAPBUNDLES

#include "cFileSystem.h"
#include "games/game.h"
#include "../shared/assetBundle.h"
#include <map>
#include <string>
#include <utility>
#include <vector>

// The map's own files from asset bundles, for the asset banks. A path is the file and the name in it, such as
// "CUSTOM.png/LAMP_001".
class cMapBundles : public cFileFeed {
public:
    cMapBundles(const std::string &folder, int baseLevel, const Games::Info &game);

    const std::vector<std::string> &GetProblems() const { return problems; }

    // Of the files for a bank with this folder: mount points and paths.
    const std::vector<std::pair<std::string, std::string>> &GetMountPoints(const std::string &bankFolder) const;

    bool GetPicture(const char *path, cFeedPicture &picture) const override;

    bool FileExists(const char *path) override { return pictures.contains(path) || files.contains(path); }

    int GetFileSize(const char *path) override;

    time_t GetFileModTime(const char *path) override;

    // Pixels in case of a picture.
    unsigned char *GetFileContent(const char *path, unsigned int &oiDataLength, unsigned int iReadStart = 0,
                                  unsigned int iReadLen = 0) override;

private:
    std::map<std::string, AssetBundle::Picture, std::less<>> pictures;
    std::map<std::string, std::string, std::less<>> files;
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> mountPoints;
    std::vector<std::string> problems;
};

#endif
