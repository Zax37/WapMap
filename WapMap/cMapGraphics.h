#ifndef H_C_MAPGRAPHICS
#define H_C_MAPGRAPHICS

#include "cVirtualFeed.h"
#include "games/game.h"
#include "../shared/cWWD.h"
#include <memory>
#include <string>
#include <vector>

// Graphics of games that keep them in sheets next to the map instead of an archive. The game's script says what is where;
// the asset banks get it as an archive with a file for every image and tile.
class cMapGraphics : public cVirtualFeed {
public:
    // Null when the script or the files of the game failed; the console tells why.
    static std::unique_ptr<cMapGraphics> Load(WWD::Parser &map, const std::string &mapDirectory);

    // That the map can have, empty when the script doesn't know.
    const std::vector<std::string> &GetLogics() const { return logics; }

private:
    std::vector<std::string> logics;
};

#endif
