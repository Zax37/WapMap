#pragma once
#include "json.hpp"
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

// A map of any game, as docs/MAP-FORMAT.md describes it. MapJson.h reads and
// writes it, MapWWD.h turns it into a WWD and back. The headers in this folder need
// only json.hpp, the WWD records and zlib, so that an editor can use them alone.
//
// Every "more" holds the keys this version doesn't know: they are written back
// as they were read.
namespace engine::map {
using Json = nlohmann::ordered_json;

constexpr int Version = 2;
constexpr std::int32_t EmptyTile = -1, FillTile = -2;
constexpr std::int64_t MaxTiles = 16 * 1024 * 1024;

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Pair {
    double x = 0, y = 0;
    bool operator==(const Pair&) const = default;
};

struct Size {
    int width = 0, height = 0;
    bool operator==(const Size&) const = default;
};

struct Object {
    int id = 0;
    std::string type;  // What it is: the game's name of its logic.
    std::string name, image, animation;
    double x = 0, y = 0;
    int z = 0;
    double rotation = 0;  // Degrees, clockwise.
    Pair scale{1, 1};
    double opacity = 1;
    bool flipX = false, flipY = false, hidden = false;
    Json properties = Json::object();  // Only those that mean something to this object.
    Json more = Json::object();
    bool operator==(const Object&) const = default;
};

struct Layer {
    enum class Kind { Tiles, Picture, Objects };
    Kind kind = Kind::Tiles;
    std::string name;
    bool main = false;  // Where the game happens; the camera follows it.
    bool hidden = false;
    bool wrapX = false, wrapY = false;
    int z = 0;
    Pair parallax{1, 1};  // How far it moves when the main layer moves by 1.
    Pair offset;          // Where its left top corner lies, in pixels of its own.
    Pair scale{1, 1};
    double opacity = 1;

    // Tiles, by rows. A tile is its number in tileSets[tile >> 16], EmptyTile or FillTile.
    Size size, tileSize;
    std::vector<std::string> tileSets;
    std::vector<std::int32_t> tiles;
    int fill = 0;           // Palette index of FillTile, unless
    std::string fillColor;  // "#RRGGBB" says it.

    std::string image;  // Of a picture layer.
    std::vector<Object> objects;
    Json properties = Json::object();
    Json wwd = Json::object();  // As in Map.
    Json more = Json::object();

    std::int32_t tile(int column, int row) const {
        if (column < 0 || row < 0 || column >= size.width || row >= size.height) return EmptyTile;
        return tiles[std::size_t(row) * size.width + column];
    }
    bool operator==(const Layer&) const = default;
};

// One place of a game that moves between screens; most maps have just one.
struct Room {
    std::string name;
    Pair position;  // Among the other rooms, when they lie on a common plan.
    std::vector<Layer> layers;
    Json properties = Json::object();
    Json more = Json::object();

    const Layer* mainLayer() const {
        for (const auto& layer : layers)
            if (layer.main) return &layer;
        return layers.size() == 1 ? &layers.front() : nullptr;
    }
    bool operator==(const Room&) const = default;
};

// How a tile looks.
struct TileLook {
    std::optional<int> picture;  // Its number in the sets or EmptyTile, when it isn't the tile's own.
    bool flipX = false, flipY = false;
    bool front = false;          // Drawn over the layer's objects.
    std::vector<int> frames;     // Pictures shown one after another
    double frameTime = 0;        // for this many milliseconds each.
    bool operator==(const TileLook&) const = default;
};

// What a tile number means wherever it is used.
struct Tile : TileLook {
    enum class Shape { Whole, Rectangle, Mask };
    struct Rectangle {
        int left = 0, top = 0, right = 0, bottom = 0;  // The last pixels belong to it.
        bool operator==(const Rectangle&) const = default;
    };
    Shape shape = Shape::Whole;
    int collision = 0;   // Of the whole tile, or outside the rectangle. The game says what each number does.
    int inside = 0;
    Rectangle rectangle;
    std::vector<std::uint8_t> mask;  // One value for each pixel.
    std::optional<Size> size;        // When it isn't the main layer's tile size.
    std::vector<TileLook> over;      // More pictures, each over the ones before.
    Json properties = Json::object();
    Json more = Json::object();
    bool operator==(const Tile&) const = default;
};

struct Map {
    std::string game, name, author, date;
    std::optional<Pair> start;
    std::string startRoom;
    std::map<int, Tile> tiles;
    std::vector<Room> rooms{1};
    Json resources = Json::object();   // Where its pictures and sounds are, in the game's own terms.
    Json properties = Json::object();
    Json editor = Json::object();      // Guides, favourite places and such; games skip it.
    Json wwd = Json::object();         // What only a WWD holds, to write it back.
    Json more = Json::object();
    bool operator==(const Map&) const = default;
};
}  // namespace engine::map
