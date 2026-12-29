#ifndef H_C_MAPGRAPHICS
#define H_C_MAPGRAPHICS

#include "cFileSystem.h"
#include "games/game.h"
#include "../shared/cWWD.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

// Graphics of games that keep them in sheets next to the map instead of an archive. The game's script says what is where;
// the asset banks get it as an archive with a file for every image and tile.
class cMapGraphics : public cFileFeed {
public:
    // Null when the script or the files of the game failed; the console tells why.
    static std::unique_ptr<cMapGraphics> Load(WWD::Parser &map, const std::string &mapDirectory);

    // That the map can have, empty when the script doesn't know.
    const std::vector<std::string> &GetLogics() const { return logics; }

    bool FileExists(const char *path) override { return files.count(path) != 0; }

    int GetFileSize(const char *path) override;

    unsigned char *GetFileContent(const char *path, unsigned int &oiDataLength, unsigned int iReadStart = 0,
                                  unsigned int iReadLen = 0) override;

    bool DirectoryExists(const char *path) override;

    std::vector<std::string> GetDirectoryContents(const char *path, bool bRecursive) override;

private:
    std::map<std::string, std::vector<unsigned char>, std::less<>> files;
    std::vector<std::string> logics;
};

#endif
