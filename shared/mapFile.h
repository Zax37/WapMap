#ifndef H_SHARED_MAPFILE
#define H_SHARED_MAPFILE

#include "engine/map/MapFile.h"
#include "engine/map/MapWWD.h"
#include <string>
#include <string_view>
#include <vector>

// Maps of all games in the common format of docs/MAP-FORMAT.md, and WWD files turned into it and back.
// Everything here throws engine::map::Error when the file can't be read or made.
namespace MapFile {
    using Map = engine::map::Map;
    using Loss = engine::map::Loss; // engine::map::describe() says it in words

    // The code page of the texts in WWD files, as LegacyText::mapCodePage; 0 is taken for 1252, because JSON has to
    // be in UTF-8. The other format doesn't need it.

    // The map from the contents of a file in either format. What WapMap keeps at the end of a WWD (guides, favourite
    // places, the version of the map) is in Map::editor.
    Map Read(std::string_view bytes, unsigned codePage, std::vector<Loss> *losses = nullptr);

    std::string ToJson(const Map &map);

    // Adds what a WWD can't hold to the losses, to be shown before saving.
    std::string ToWwd(const Map &map, unsigned codePage, std::vector<Loss> &losses);
}

#endif
