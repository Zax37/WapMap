#ifndef H_LEVELSETS
#define H_LEVELSETS

#include "engine/map/Map.h"
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>

// Maps that use files of any level of their game. A name says which one it is from: "LEVEL_X" is in the base level of the
// map, "LEVEL5_X" in level 5. Tiles of other levels are further sets of a layer: "ACTION" is followed by "LEVEL5_ACTION".
namespace LevelSets {
    struct Rules {
        int count = 0;      // levels of the game
        std::string prefix; // "LEVEL%d_"; empty when maps can only use their base level
        // The original map of a level, the bytes of a file in any format. Tells what its tiles mean; can be empty.
        std::function<std::string(int level)> readMap;
    };

    using Tiles = std::map<int, engine::map::Tile>;

    // 0 when the name doesn't begin with the prefix of a level.
    int LevelOf(std::string_view name, const Rules &rules);

    // The base level: from the properties of the map or the number in its name.
    int BaseLevel(const engine::map::Map &map, const Rules &rules);

    // Whether all sets after the first one are the same set of other levels.
    bool IsRegular(const engine::map::Layer &layer, const Rules &rules);

    // Some editors of WWDs left further sets without a name. Removes those that no tile is from.
    void DropUnnamedSets(engine::map::Map &map);

    // Gives the layers the sets of these levels, in addition to those they have. Numbers of tiles are the same in all
    // regular layers afterwards. Returns what was added to the meanings of tiles.
    Tiles Expand(engine::map::Map &map, std::set<int> levels, const Rules &rules);

    // Leaves only the sets that some tile comes from, and the meanings of tiles that are used or were changed.
    void Compact(engine::map::Map &map, const Tiles &added, const Rules &rules);

    // Levels that images, animations, sounds and sets of tiles are from, without those named only in Expand.
    std::set<int> Used(const engine::map::Map &map, const Rules &rules);
}

#endif
