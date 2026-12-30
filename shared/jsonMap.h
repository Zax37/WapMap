#ifndef H_JSONMAP
#define H_JSONMAP

#include "cWWD.h"
#include "levelSets.h"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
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
        std::vector<std::string> types; // logics that have it, all when empty
        bool optional = false; // new objects don't say it when it's 0
        std::vector<int> numbers; // for a list of pairs of a number and a value: the number whose value each field has
        bool text = false; // shown as the name of the object
        // Bits that the editor shows in other ways: turned over, and the layer, whose lowest bit "layer" is.
        int mirror = 0, invert = 0, layer = 0, layers = 0;
        std::string axis; // "x" or "y" when it's a place in the room, "direction" when the direction of the object tells which
        std::optional<std::pair<int, int>> special; // a number that isn't a place, in the file and in the editor

        bool IsFor(const std::string &logic) const {
            return types.empty() || std::find(types.begin(), types.end(), logic) != types.end();
        }

        // Bits that aren't in the field.
        int GetShownBits() const { return mirror | invert | layer * (layers ? layers - 1 : 0); }
    };

    // What the map of a game needs besides the format itself.
    void SetObjectProperties(std::function<std::vector<ObjectProperty>(GAME game)> getter);

    // What the editor puts before the names of image sets in maps of the game, because its names have the package in them.
    void SetImagePrefix(std::function<std::string(GAME game)> getter);

    // Names of the properties of a room that tell which rooms are next to it. Empty when rooms don't make up one map.
    struct RoomLinks {
        std::string left, right, up, down;

        bool IsEmpty() const { return left.empty() && right.empty() && up.empty() && down.empty(); }
    };

    void SetRoomLinks(std::function<RoomLinks(GAME game)> getter);

    // Which levels of the game a map can use. Can be called from any thread.
    void SetLevelRules(std::function<LevelSets::Rules(GAME game)> getter);

    // Why a map can't be opened; what() has the details in English.
    class JsonMapError : public std::runtime_error {
    public:
        enum Reason { Damaged, NotMap, NewerVersion, TooBig, OtherJson };

        const Reason reason;

        JsonMapError(Reason reason, const std::string &what) : std::runtime_error(what), reason(reason) {}
    };

    // Throws JsonMapError. "path" can be empty. Without a room it opens all of them when they make up one map, and the first
    // one otherwise.
    Parser *LoadJsonMap(const std::string &text, const char *path, CustomMetaSerializer *serializer = nullptr,
                        int room = -1);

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
        struct Look {
            int picture; // an id too, -1 for none
            bool flipX, flipY;
        };

        int id;
        std::vector<Look> looks; // drawn one over another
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

    // An object as the file has it, with everything its game knows about it and nothing else. Its place is the one in the
    // editor when all rooms are open, and bits that the editor shows in other ways are in flipX, flipY and z instead of their
    // property. Nothing for a WWD.
    std::optional<engine::map::Object> GetMapObject(Parser &parser, Object &object);

    // The other way round. False when it's the same as before.
    bool SetMapObject(Parser &parser, Object &object, const engine::map::Object &changed);

    struct KnownProperty {
        std::string name;
        engine::map::Json empty; // a value to start from, of the same kind as others have
        bool reference = false; // the id of another object, or a list of them
    };

    // Properties that objects of the type have in the file or can have according to the game's script, and the usual ones of
    // the editor when the game has no names of its own.
    std::vector<KnownProperty> GetKnownProperties(Parser &parser, const std::string &type);

    // Keys besides "properties" that objects of the map have, or that show a part of a property of this type.
    std::set<std::string> GetUsedObjectKeys(Parser &parser, const std::string &type);
}

#endif
