#ifndef H_JSONMAP
#define H_JSONMAP

#include "cWWD.h"
#include "levelSets.h"
#include <map>
#include <stdexcept>

// Maps in the common format of the games on RebornEngine, "*.map.json" (docs/MAP-FORMAT.md of the engine).
//
// The parser gets one room of the map. Everything it has no place for stays in the file as it was, and what wasn't
// changed is written exactly like it was read.
namespace WWD {
    // A property of objects that the game has under its own name, and the fields of an object that show it.
    struct ObjectProperty {
        std::string name;
        std::vector<std::string> fields; // named like in game scripts; more than one for a list
        bool list = false;
        bool reference = false; // the id of another object, left out when there is no such object
        // Another property and its bit that is set together with the reference.
        std::string flagProperty;
        int flag = 0;
    };

    // What the map of a game needs besides the format itself.
    void SetObjectProperties(std::function<std::vector<ObjectProperty>(GAME game)> getter);

    // Which levels of the game a map can use. Can be called from any thread.
    void SetLevelRules(std::function<LevelSets::Rules(GAME game)> getter);

    // Why a map can't be opened; what() has the details in English.
    class JsonMapError : public std::runtime_error {
    public:
        enum Reason { Damaged, NotMap, NewerVersion, TooBig, OtherJson };

        const Reason reason;

        JsonMapError(Reason reason, const std::string &what) : std::runtime_error(what), reason(reason) {}
    };

    // Throws JsonMapError. "path" can be empty.
    Parser *LoadJsonMap(const std::string &text, const char *path, CustomMetaSerializer *serializer = nullptr,
                        int room = 0);

    // How the tiles of a map are numbered: the parser has short ids, the file a number in one of many sets.
    struct TileNumbers {
        std::vector<std::string> sets;
        int first = 32768, stride = 32768; // how many ids the first set and each further one have

        int SizeOf(int set) const { return set ? stride : first; }

        int ToId(int number) const {
            const int set = number >> 16;
            return (set ? first + (set - 1) * stride : 0) + (number & 0xFFFF);
        }

        int ToNumber(int id) const {
            return id < first ? id : ((id - first) / stride + 1) << 16 | (id - first) % stride;
        }
    };

    // A tile that isn't simply the picture with its number.
    struct TilePicture {
        int id, picture; // the picture is an id too, -1 for none
        bool flipX, flipY;
    };

    struct JsonMapInfo {
        TileNumbers numbers;
        std::vector<TilePicture> pictures;
        std::string resources; // JSON
        // The sets that the parser has under one name, when a layer has more than one. Their tiles are numbered one after
        // another, see TileNumbers.
        std::map<std::string, std::vector<std::string>> joinedSets;
    };

    // Null for a WWD.
    const JsonMapInfo *GetJsonMapInfo(Parser &parser);
}

#endif
