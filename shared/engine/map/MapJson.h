#pragma once
#include <engine/FormatTag.h>
#include <engine/map/Map.h>
#include <cmath>
#include <limits>
#include <string_view>
#include <utility>

namespace engine::map {
namespace detail {
// Takes known keys out of a JSON object; what stays is what this version doesn't know.
class Fields {
    Json json_;
    std::string path_;

public:
    Fields(Json json, std::string path) : json_(std::move(json)), path_(std::move(path)) {
        if (!json_.is_object()) fail("", "expected an object");
    }
    [[noreturn]] void fail(const std::string& key, const std::string& what) const {
        auto where = path_;
        if (!key.empty()) where += (where.empty() ? "" : ".") + key;
        throw Error((where.empty() ? "map" : where) + ": " + what);
    }
    std::string path(const std::string& key) const { return path_.empty() ? key : path_ + "." + key; }
    std::optional<Json> take(const char* key) {
        const auto found = json_.find(key);
        if (found == json_.end()) return {};
        Json value = std::move(*found);
        json_.erase(key);
        return value;
    }
    void read(const char* key, std::string& value) {
        if (const auto json = take(key)) {
            if (!json->is_string()) fail(key, "expected a text");
            value = json->get<std::string>();
        }
    }
    void read(const char* key, bool& value) {
        if (const auto json = take(key)) {
            if (!json->is_boolean()) fail(key, "expected true or false");
            value = json->get<bool>();
        }
    }
    int integer(const std::string& key, const Json& json) const {
        if (json.is_number_unsigned() ? json.get<std::uint64_t>() > std::uint64_t(std::numeric_limits<int>::max())
                : !json.is_number_integer() || json.get<std::int64_t>() < std::numeric_limits<int>::min())
            fail(key, "expected a whole number of 32 bits");
        return json.get<int>();
    }
    double number(const std::string& key, const Json& json) const {
        if (!json.is_number()) fail(key, "expected a number");
        return json.get<double>();
    }
    void read(const char* key, int& value) {
        if (const auto json = take(key)) value = integer(key, *json);
    }
    void read(const char* key, double& value) {
        if (const auto json = take(key)) value = number(key, *json);
    }
    // One number stands for both.
    void read(const char* key, Pair& value) {
        const auto json = take(key);
        if (!json) return;
        if (json->is_number()) value.x = value.y = number(key, *json);
        else if (json->is_array() && json->size() == 2) value = {number(key, (*json)[0]), number(key, (*json)[1])};
        else fail(key, "expected two numbers");
    }
    void read(const char* key, Size& value, int least = 1) {
        const auto json = take(key);
        if (!json) return;
        if (!json->is_array() || json->size() != 2) fail(key, "expected width and height");
        value = {integer(key, (*json)[0]), integer(key, (*json)[1])};
        if (value.width < least || value.height < least) fail(key, "expected width and height above " + std::to_string(least - 1));
    }
    void read(const char* key, Json& value) {
        if (auto json = take(key)) {
            if (!json->is_object()) fail(key, "expected an object");
            value = std::move(*json);
        }
    }
    template<class F> void each(const char* key, F&& f) {
        auto json = take(key);
        if (!json) return;
        if (!json->is_array()) fail(key, "expected a list");
        for (std::size_t i = 0; i < json->size(); ++i)
            f(std::move((*json)[i]), path(key) + "[" + std::to_string(i) + "]");
    }
    Json rest() { return std::move(json_); }
};

inline Object readObject(Json json, const std::string& path) {
    Fields fields(std::move(json), path);
    Object o;
    fields.read("id", o.id);
    fields.read("type", o.type);
    fields.read("name", o.name);
    fields.read("image", o.image);
    fields.read("animation", o.animation);
    fields.read("x", o.x);
    fields.read("y", o.y);
    fields.read("z", o.z);
    fields.read("rotation", o.rotation);
    fields.read("scale", o.scale);
    fields.read("opacity", o.opacity);
    fields.read("flipX", o.flipX);
    fields.read("flipY", o.flipY);
    fields.read("hidden", o.hidden);
    fields.read("properties", o.properties);
    o.more = fields.rest();
    return o;
}

inline Layer readLayer(Json json, const std::string& path) {
    Fields fields(std::move(json), path);
    Layer l;
    std::string kind = "tiles";
    fields.read("type", kind);
    if (kind == "tiles") l.kind = Layer::Kind::Tiles;
    else if (kind == "picture") l.kind = Layer::Kind::Picture;
    else if (kind == "objects") l.kind = Layer::Kind::Objects;
    else fields.fail("type", "unknown kind of layer \"" + kind + "\"");
    fields.read("name", l.name);
    fields.read("main", l.main);
    fields.read("hidden", l.hidden);
    fields.read("wrapX", l.wrapX);
    fields.read("wrapY", l.wrapY);
    fields.read("z", l.z);
    fields.read("parallax", l.parallax);
    fields.read("offset", l.offset);
    fields.read("scale", l.scale);
    fields.read("opacity", l.opacity);
    if (l.kind == Layer::Kind::Picture) fields.read("image", l.image);
    if (l.kind == Layer::Kind::Tiles) {
        fields.read("tileSize", l.tileSize);
        if (!l.tileSize.width) fields.fail("tileSize", "missing");
        fields.each("tileSets", [&](Json set, const std::string& where) {
            if (!set.is_string()) throw Error(where + ": expected a text");
            l.tileSets.push_back(set.get<std::string>());
        });
        if (const auto fill = fields.take("fill")) {
            if (fill->is_string()) l.fillColor = fill->get<std::string>();
            else l.fill = fields.integer("fill", *fill);
        }
        fields.each("tiles", [&](Json row, const std::string& where) {
            if (!row.is_array() || row.empty()) throw Error(where + ": expected a row of tiles");
            if (!l.size.height) l.size.width = int((std::min)(row.size(), std::size_t(MaxTiles)));
            if (row.size() != std::size_t(l.size.width)) throw Error(where + ": rows differ in length");
            if (++l.size.height > MaxTiles / l.size.width) throw Error(where + ": too many tiles");
            for (const auto& tile : row) {
                l.tiles.push_back(fields.integer("tiles", tile));
                if (l.tiles.back() < FillTile) throw Error(where + ": unknown tile");
            }
        });
        if (l.tiles.empty()) fields.fail("tiles", "missing");
    }
    fields.each("objects", [&](Json object, const std::string& where) {
        l.objects.push_back(readObject(std::move(object), where));
    });
    fields.read("properties", l.properties);
    fields.read("wwd", l.wwd);
    l.more = fields.rest();
    return l;
}

inline void readLayers(Fields& fields, Room& room) {
    fields.each("layers", [&](Json layer, const std::string& where) {
        room.layers.push_back(readLayer(std::move(layer), where));
    });
    int main = 0;
    for (const auto& layer : room.layers) main += layer.main;
    if (main > 1) fields.fail("layers", "only one layer can be the main one");
}

inline void readLook(Fields& fields, TileLook& look) {
    if (const auto picture = fields.take("picture")) look.picture = fields.integer("picture", *picture);
    if (look.picture && *look.picture < EmptyTile) fields.fail("picture", "expected the number of a picture or -1");
    fields.read("flipX", look.flipX);
    fields.read("flipY", look.flipY);
    fields.read("front", look.front);
    fields.each("frames", [&](Json frame, const std::string&) { look.frames.push_back(fields.integer("frames", frame)); });
    fields.read("frameTime", look.frameTime);
}

inline Tile readTile(Json json, const std::string& path, Size usual) {
    const bool ownSize = json.is_object() && json.contains("size");
    Fields fields(std::move(json), path);
    Tile t;
    Size size;
    fields.read("size", size, 0);
    if (ownSize) t.size = size;
    else size = usual;
    if (auto collision = fields.take("collision")) {
        if (collision->is_number()) t.collision = fields.integer("collision", *collision);
        else {
            Fields shape(std::move(*collision), fields.path("collision"));
            if (const auto rectangle = shape.take("rectangle")) {
                t.shape = Tile::Shape::Rectangle;
                if (!rectangle->is_array() || rectangle->size() != 4) shape.fail("rectangle", "expected four numbers");
                const auto side = [&](int i) { return shape.integer("rectangle", (*rectangle)[i]); };
                t.rectangle = {side(0), side(1), side(2), side(3)};
                shape.read("inside", t.inside);
                shape.read("outside", t.collision);
            } else {
                t.shape = Tile::Shape::Mask;
                int rows = 0;
                shape.each("mask", [&](Json row, const std::string& where) {
                    if (!row.is_array() || row.size() != std::size_t(size.width))
                        throw Error(where + ": expected as many numbers as the tile is wide");
                    ++rows;
                    for (const auto& value : row) {
                        const int number = shape.integer("mask", value);
                        if (number < 0 || number > 255) throw Error(where + ": expected numbers from 0 to 255");
                        t.mask.push_back(std::uint8_t(number));
                    }
                });
                if (!rows || rows != size.height) shape.fail("mask", "expected as many rows as the tile is high");
            }
            if (!shape.rest().empty()) shape.fail("", "unknown shape of collision");
        }
    }
    readLook(fields, t);
    fields.each("over", [&](Json json, const std::string& where) {
        Fields more(std::move(json), where);
        readLook(more, t.over.emplace_back());
        if (!t.over.back().picture) more.fail("picture", "missing");
        if (!more.rest().empty()) more.fail("", "expected a picture and how it is shown");
    });
    fields.read("properties", t.properties);
    t.more = fields.rest();
    return t;
}

inline Json number(double value) {
    if (std::abs(value) <= 9007199254740992.0 && value == std::floor(value)) return std::int64_t(value);
    return value;
}
inline Json pair(Pair value) { return Json::array({number(value.x), number(value.y)}); }

// Writes a key only when its value isn't the usual one.
class Writer {
public:
    Json json = Json::object();
    void put(const char* key, const std::string& value) { if (!value.empty()) json[key] = value; }
    void put(const char* key, bool value) { if (value) json[key] = true; }
    void put(const char* key, int value) { if (value) json[key] = value; }
    void put(const char* key, double value, double usual = 0) { if (value != usual) json[key] = number(value); }
    void put(const char* key, Pair value, Pair usual) { if (value != usual) json[key] = pair(value); }
    void put(const char* key, const Json& value) { if (!value.empty()) json[key] = value; }
    Json finish(const Json& more) {
        for (const auto& [key, value] : more.items()) json[key] = value;
        return std::move(json);
    }
};

inline Json writeObject(const Object& o) {
    Writer w;
    w.json["id"] = o.id;
    w.json["type"] = o.type;
    w.put("name", o.name);
    w.json["x"] = number(o.x);
    w.json["y"] = number(o.y);
    w.put("z", o.z);
    w.put("image", o.image);
    w.put("animation", o.animation);
    w.put("rotation", o.rotation);
    w.put("scale", o.scale, {1, 1});
    w.put("opacity", o.opacity, 1);
    w.put("flipX", o.flipX);
    w.put("flipY", o.flipY);
    w.put("hidden", o.hidden);
    w.put("properties", o.properties);
    return w.finish(o.more);
}

inline Json writeLayer(const Layer& l) {
    Writer w;
    constexpr const char* kinds[] = {"tiles", "picture", "objects"};
    w.json["type"] = kinds[int(l.kind)];
    w.put("name", l.name);
    w.put("main", l.main);
    w.put("hidden", l.hidden);
    w.put("wrapX", l.wrapX);
    w.put("wrapY", l.wrapY);
    w.put("z", l.z);
    w.put("parallax", l.parallax, {1, 1});
    w.put("offset", l.offset, {});
    w.put("scale", l.scale, {1, 1});
    w.put("opacity", l.opacity, 1);
    if (l.kind == Layer::Kind::Picture) w.put("image", l.image);
    w.put("properties", l.properties);
    w.put("wwd", l.wwd);
    if (l.kind == Layer::Kind::Tiles) {
        if (l.size.width <= 0 || l.size.height <= 0 || l.tiles.size() != std::size_t(l.size.width) * l.size.height)
            throw Error("layer \"" + l.name + "\": the number of tiles doesn't match its size");
        w.json["tileSize"] = {l.tileSize.width, l.tileSize.height};
        w.put("tileSets", Json(l.tileSets));
        if (l.fillColor.empty()) w.put("fill", l.fill);
        else w.put("fill", l.fillColor);
        auto rows = Json::array();
        for (int y = 0; y < l.size.height; ++y) {
            const auto row = l.tiles.begin() + std::ptrdiff_t(y) * l.size.width;
            rows.push_back(Json(std::vector<std::int32_t>(row, row + l.size.width)));
        }
        w.json["tiles"] = std::move(rows);
    }
    auto objects = Json::array();
    for (const auto& object : l.objects) objects.push_back(writeObject(object));
    w.put("objects", objects);
    return w.finish(l.more);
}

inline Json writeLayers(const Room& room) {
    auto layers = Json::array();
    for (const auto& layer : room.layers) layers.push_back(writeLayer(layer));
    return layers;
}

inline void writeLook(Writer& w, const TileLook& look) {
    if (look.picture) w.json["picture"] = *look.picture;
    w.put("flipX", look.flipX);
    w.put("flipY", look.flipY);
    w.put("front", look.front);
    w.put("frames", Json(look.frames));
    w.put("frameTime", look.frameTime);
}

inline Json writeTile(const Tile& t, Size usual) {
    Writer w;
    if (t.size) w.json["size"] = {t.size->width, t.size->height};
    if (t.shape == Tile::Shape::Whole) w.put("collision", t.collision);
    else if (t.shape == Tile::Shape::Rectangle) {
        Writer shape;
        const auto& r = t.rectangle;
        shape.json["rectangle"] = {r.left, r.top, r.right, r.bottom};
        shape.put("inside", t.inside);
        shape.put("outside", t.collision);
        w.json["collision"] = std::move(shape.json);
    } else {
        const auto size = t.size.value_or(usual);
        if (size.width <= 0 || t.mask.size() != std::size_t(size.width) * size.height)
            throw Error("the mask of a tile doesn't match its size");
        auto rows = Json::array();
        for (int y = 0; y < size.height; ++y) {
            auto row = Json::array();
            for (int x = 0; x < size.width; ++x) row.push_back(int(t.mask[std::size_t(y) * size.width + x]));
            rows.push_back(std::move(row));
        }
        w.json["collision"]["mask"] = std::move(rows);
    }
    writeLook(w, t);
    for (const auto& look : t.over) {
        Writer more;
        writeLook(more, look);
        w.json["over"].push_back(std::move(more.json));
    }
    w.put("properties", t.properties);
    return w.finish(t.more);
}

// Rows of numbers and short things stay in one line each, so that a change to one
// tile row or object is one changed line.
inline void print(std::string& out, const Json& json, int depth) {
    constexpr std::size_t LineWidth = 160;
    const auto text = json.dump();
    bool plain = json.is_primitive() || json.empty() || (depth > 0 && text.size() <= LineWidth);
    if (json.is_array() && !plain) {
        plain = true;
        for (const auto& item : json) plain = plain && item.is_number();
    }
    if (plain) { out += text; return; }
    const std::string indent(std::size_t(depth + 1) * 2, ' ');
    out += json.is_array() ? "[\n" : "{\n";
    std::size_t left = json.size();
    for (const auto& [key, value] : json.items()) {
        out += indent;
        if (json.is_object()) out += Json(key).dump() + ": ";
        print(out, value, depth + 1);
        out += --left ? ",\n" : "\n";
    }
    out += std::string(std::size_t(depth) * 2, ' ') + (json.is_array() ? "]" : "}");
}

inline Size usualTileSize(const Map& map) {
    for (const auto& room : map.rooms)
        if (const auto* layer = room.mainLayer(); layer && layer->tileSize.width) return layer->tileSize;
    return {};
}
}  // namespace detail

inline bool isMap(const Json& json) {
    const auto format = json.is_object() ? json.find("format") : json.end();
    return json.is_object() && format != json.end() && format->is_string()
        && isFormat(format->get<std::string>(), "map");
}

// Throws Error, which says where the mistake is.
inline Map fromJson(Json json) {
    if (!isMap(json)) throw Error("this is not a map");
    detail::Fields fields(std::move(json), "");
    fields.take("format");
    int version = 0;
    fields.read("version", version);
    if (version > Version) throw Error("the map was made by a newer version of the program");
    if (version != Version) throw Error("the map has an unknown version");
    Map m;
    fields.read("game", m.game);
    fields.read("name", m.name);
    fields.read("author", m.author);
    fields.read("date", m.date);
    if (auto start = fields.take("start")) {
        detail::Fields place(std::move(*start), "start");
        Pair p;
        place.read("x", p.x);
        place.read("y", p.y);
        place.read("room", m.startRoom);
        m.start = p;
        if (!place.rest().empty()) place.fail("", "expected x, y and room");
    }
    m.rooms.clear();
    auto tiles = fields.take("tiles");
    if (auto rooms = fields.take("rooms")) {
        if (!rooms->is_array() || rooms->empty()) fields.fail("rooms", "expected a list");
        for (std::size_t i = 0; i < rooms->size(); ++i) {
            detail::Fields room(std::move((*rooms)[i]), "rooms[" + std::to_string(i) + "]");
            Room r;
            room.read("name", r.name);
            room.read("position", r.position);
            room.read("properties", r.properties);
            detail::readLayers(room, r);
            r.more = room.rest();
            m.rooms.push_back(std::move(r));
        }
    } else {
        Room room;
        detail::readLayers(fields, room);
        m.rooms.push_back(std::move(room));
    }
    if (tiles) {
        if (!tiles->is_object()) fields.fail("tiles", "expected an object");
        const auto usual = detail::usualTileSize(m);
        for (auto& [key, tile] : tiles->items()) {
            if (key.empty() || key.size() > 9 || key.find_first_not_of("0123456789") != std::string::npos)
                fields.fail("tiles", "\"" + key + "\" is not a tile number");
            m.tiles[std::stoi(key)] = detail::readTile(std::move(tile), "tiles." + key, usual);
        }
    }
    fields.read("resources", m.resources);
    fields.read("properties", m.properties);
    fields.read("editor", m.editor);
    fields.read("wwd", m.wwd);
    m.more = fields.rest();
    return m;
}

inline Map parse(std::string_view text) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    Json json;
    try {
        json = Json::parse(text);
    } catch (const Json::exception& e) {
        throw Error(e.what());
    }
    return fromJson(std::move(json));
}

inline Json toJson(const Map& m) {
    detail::Writer w;
    w.json["format"] = "map";
    w.json["version"] = Version;
    w.put("game", m.game);
    w.put("name", m.name);
    w.put("author", m.author);
    w.put("date", m.date);
    if (m.start) {
        w.json["start"] = {{"x", detail::number(m.start->x)}, {"y", detail::number(m.start->y)}};
        if (!m.startRoom.empty()) w.json["start"]["room"] = m.startRoom;
    }
    w.put("resources", m.resources);
    w.put("properties", m.properties);
    auto tiles = Json::object();
    const auto usual = detail::usualTileSize(m);
    for (const auto& [number, tile] : m.tiles) tiles[std::to_string(number)] = detail::writeTile(tile, usual);
    w.put("tiles", tiles);
    const bool single = m.rooms.size() == 1 && m.rooms[0].name.empty() && m.rooms[0].position == Pair{}
        && m.rooms[0].properties.empty() && m.rooms[0].more.empty();
    if (single) w.json["layers"] = detail::writeLayers(m.rooms[0]);
    else {
        auto rooms = Json::array();
        for (const auto& room : m.rooms) {
            detail::Writer r;
            r.put("name", room.name);
            r.put("position", room.position, {});
            r.put("properties", room.properties);
            r.json["layers"] = detail::writeLayers(room);
            rooms.push_back(r.finish(room.more));
        }
        w.json["rooms"] = std::move(rooms);
    }
    w.put("editor", m.editor);
    w.put("wwd", m.wwd);
    return w.finish(m.more);
}

inline std::string write(const Map& map) {
    std::string out;
    detail::print(out, toJson(map), 0);
    return out + "\n";
}
}  // namespace engine::map
