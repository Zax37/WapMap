#include "jsonMap.h"
#include "levelSets.h"
#include "mapFile.h"
#include <algorithm>
#include <cmath>
#include <climits>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>

using engine::map::EmptyTile;
using engine::map::FillTile;
using engine::map::Json;
using engine::map::Layer;
using engine::map::Map;
using engine::map::Pair;
using engine::map::Room;
using engine::map::Size;

struct WWD::JsonSource {
    engine::map::Object object;
    Layer layer; // without its tiles and objects
    int index = 0; // of the layer in its room, or of the object in its layer
    int id = 0; // that the object has in the editor
    int room = -1; // of an object, when all rooms are open
};

namespace {
    std::function<std::vector<WWD::ObjectProperty>(WWD::GAME)> objectProperties;
    std::function<std::string(WWD::GAME)> imagePrefixes;
    std::function<LevelSets::Rules(WWD::GAME)> levelRules;
    std::function<WWD::RoomLinks(WWD::GAME)> roomLinks;

    [[noreturn]] void Fail(const std::string &what) { throw engine::map::Error("Map: " + what); }

    // For maps that are fine, but not for this editor.
    [[noreturn]] void FailTooBig(const std::string &what) { throw WWD::JsonMapError(WWD::JsonMapError::TooBig, "Map: " + what); }

    // Reads the text again, because the code of the format only says it in words.
    WWD::JsonMapError::Reason GetReason(std::string_view text) {
        if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
        const auto json = Json::parse(text, nullptr, false);
        if (json.is_discarded()) return WWD::JsonMapError::Damaged;
        if (!engine::map::isMap(json)) return WWD::JsonMapError::NotMap;
        const auto version = json.find("version");
        return version != json.end() && version->is_number_integer() && version->get<std::int64_t>() > engine::map::Version
            ? WWD::JsonMapError::NewerVersion : WWD::JsonMapError::Damaged;
    }

    const Json *Find(const Json &json, const char *key) {
        if (!json.is_object()) return nullptr;
        const auto found = json.find(key);
        return found == json.end() ? nullptr : &*found;
    }

    int ToInt(double value) {
        if (!(value > INT_MIN)) return INT_MIN;
        return value >= INT_MAX ? INT_MAX : static_cast<int>(value);
    }

    int Number(const Json *json, int usual = 0) { return json && json->is_number() ? ToInt(json->get<double>()) : usual; }

    // Sets a key, or removes it when it only says the usual thing.
    template <class T>
    void Put(Json &json, const char *key, const T &value, const T &usual) {
        if (value == usual) json.erase(key);
        else json[key] = value;
    }

    // --- Fields of an object, under the names from game scripts

    constexpr const char *ParamNames[OBJ_PARAMS_CNT] = {
        "id", "x", "y", "z", "i", "score", "points", "powerup", "damage", "smarts", "health", "minX", "minY", "maxX",
        "maxY", "speedX", "speedY", "tweakX", "tweakY", "counter", "speed", "width", "height", "direction", "faceDir",
        "timeDelay", "frameDelay", "moveResX", "moveResY"
    };
    constexpr const char *FlagNames[] = {
        "addFlags", "dynamicFlags", "drawFlags", "userFlags", "typeFlags", "hitTypeFlags"
    };
    constexpr const char *RectNames[] = {"moveRect", "hitRect", "attackRect", "clipRect", "userRect1", "userRect2"};
    constexpr int OwnDrawFlags = WWD::Flag_dr_NoDraw | WWD::Flag_dr_Mirror | WWD::Flag_dr_Invert; // keys of their own

    // Those that aren't keys of the object itself.
    const std::vector<std::string> &NumberFields() {
        static const auto names = [] {
            std::vector<std::string> result(ParamNames + 4, ParamNames + OBJ_PARAMS_CNT);
            for (int i = 1; i <= 8; ++i) result.push_back("user" + std::to_string(i));
            result.insert(result.end(), std::begin(FlagNames), std::end(FlagNames));
            return result;
        }();
        return names;
    }

    int GetField(WWD::Object &o, const std::string &name) {
        for (int i = 0; i < OBJ_PARAMS_CNT; ++i)
            if (name == ParamNames[i]) return o.GetParam(static_cast<WWD::OBJ_PARAMS>(i));
        if (name.size() == 5 && name.starts_with("user")) return o.GetUserValue(name[4] - '1');
        if (name == "addFlags") return o.GetAddFlags();
        if (name == "dynamicFlags") return o.GetDynamicFlags();
        if (name == "drawFlags") return o.GetDrawFlags() & ~OwnDrawFlags;
        if (name == "userFlags") return o.GetUserFlags();
        if (name == "typeFlags") return o.GetTypeFlags();
        if (name == "hitTypeFlags") return o.GetHitTypeFlags();
        return 0;
    }

    void SetField(WWD::Object &o, const std::string &name, int value) {
        for (int i = 0; i < OBJ_PARAMS_CNT; ++i)
            if (name == ParamNames[i]) return o.SetParam(static_cast<WWD::OBJ_PARAMS>(i), value);
        if (name.size() == 5 && name.starts_with("user")) return o.SetUserValue(name[4] - '1', value);
        if (name == "addFlags") o.SetAddFlags(static_cast<WWD::OBJ_ADD_FLAGS>(value));
        if (name == "dynamicFlags") o.SetDynamicFlags(static_cast<WWD::OBJ_DYNAMIC_FLAGS>(value));
        if (name == "drawFlags")
            o.SetDrawFlags(static_cast<WWD::OBJ_DRAW_FLAGS>((o.GetDrawFlags() & OwnDrawFlags) | (value & ~OwnDrawFlags)));
        if (name == "userFlags") o.SetUserFlags(static_cast<WWD::OBJ_USER_FLAGS>(value));
        if (name == "typeFlags") o.SetTypeFlags(static_cast<WWD::OBJ_TYPE_FLAGS>(value));
        if (name == "hitTypeFlags") o.SetHitTypeFlags(static_cast<WWD::OBJ_TYPE_FLAGS>(value));
    }

    WWD::Rect GetRect(WWD::Object &o, int i) {
        switch (i) {
            case 0: return o.GetMoveRect();
            case 1: return o.GetHitRect();
            case 2: return o.GetAttackRect();
            case 3: return o.GetClipRect();
            default: return o.GetUserRect(i - 4);
        }
    }

    void SetRect(WWD::Object &o, int i, WWD::Rect rect) {
        switch (i) {
            case 0: return o.SetMoveRect(rect);
            case 1: return o.SetHitRect(rect);
            case 2: return o.SetAttackRect(rect);
            case 3: return o.SetClipRect(rect);
            default: return o.SetUserRect(i - 4, rect);
        }
    }

    // --- Tiles

    using Attribute = std::unique_ptr<WWD::TileAttrib>;

    WWD::TILE_ATTRIB ToAttribute(int value) { return static_cast<WWD::TILE_ATTRIB>(std::clamp(value, 0, 255)); }

    Attribute ReadAttribute(const engine::map::Tile *tile, Size size) {
        using Shape = engine::map::Tile::Shape;
        if (tile && tile->size) size = *tile->size;
        if (tile && tile->shape == Shape::Rectangle) {
            const auto &r = tile->rectangle;
            return std::make_unique<WWD::DoubleTileAttrib>(size.width, size.height, ToAttribute(tile->inside),
                                                           ToAttribute(tile->collision),
                                                           WWD::Rect(r.left, r.top, r.right, r.bottom));
        }
        if (tile && tile->shape == Shape::Mask) {
            auto mask = std::make_unique<WWD::MaskTileAttrib>(size.width, size.height);
            for (int y = 0; y < size.height; ++y)
                for (int x = 0; x < size.width; ++x) mask->setArea(x, y, x, y, ToAttribute(tile->mask[y * size.width + x]));
            return mask;
        }
        return std::make_unique<WWD::SingleTileAttrib>(size.width, size.height, ToAttribute(tile ? tile->collision : 0));
    }

    // Different kinds of attributes can mean the same: a WWD fills missing ones with empty rectangles.
    bool IsClear(WWD::TileAttrib &attribute) {
        if (attribute.getType() == WWD::AttribType_Single)
            return static_cast<WWD::SingleTileAttrib &>(attribute).getAttrib() == WWD::Attrib_Clear;
        if (attribute.getType() != WWD::AttribType_Double) return false;
        auto &both = static_cast<WWD::DoubleTileAttrib &>(attribute);
        return both.getInsideAttrib() == WWD::Attrib_Clear && both.getOutsideAttrib() == WWD::Attrib_Clear;
    }

    bool Same(WWD::TileAttrib &a, WWD::TileAttrib &b) {
        if (IsClear(a) && IsClear(b)) return true;
        return a.getType() == b.getType() && !(a != b);
    }

    void WriteAttribute(engine::map::Tile &tile, WWD::TileAttrib &attribute, Size usual) {
        using Shape = engine::map::Tile::Shape;
        const Size size{attribute.getWidth(), attribute.getHeight()};
        tile.shape = Shape::Whole;
        tile.collision = tile.inside = 0;
        tile.rectangle = {};
        tile.mask.clear();
        tile.size.reset();
        if (IsClear(attribute)) return;
        if (size != usual) tile.size = size;
        if (attribute.getType() == WWD::AttribType_Single) {
            tile.collision = static_cast<WWD::SingleTileAttrib &>(attribute).getAttrib();
        } else if (attribute.getType() == WWD::AttribType_Double) {
            auto &both = static_cast<WWD::DoubleTileAttrib &>(attribute);
            const auto mask = both.getMask();
            tile.shape = Shape::Rectangle;
            tile.rectangle = {mask.x1, mask.y1, mask.x2, mask.y2};
            tile.inside = both.getInsideAttrib();
            tile.collision = both.getOutsideAttrib();
        } else {
            const auto *data = static_cast<WWD::MaskTileAttrib &>(attribute).getData();
            tile.shape = Shape::Mask;
            for (int i = 0; i < size.width * size.height; ++i) tile.mask.push_back(static_cast<std::uint8_t>(data[i]));
        }
    }
}

namespace WWD {
    class JsonMap : public MapFormat {
        struct Start {
            std::optional<Pair> place;
            std::string room;
        };

    public:
        JsonMapInfo info;

        JsonMap(Map source, int room, const std::set<int> &extraLevels = {})
            : map(std::move(source)) {
            FindGameAndLevel();
            JoinRooms();
            const int rooms = static_cast<int>(map.rooms.size());
            this->room = room < 0 ? (joined ? rooms : 0) : std::min(room, joined ? rooms : rooms - 1);
            levels = LevelSets::Used(map, rules);
            if (!rules.prefix.empty())
                for (int level : extraLevels)
                    if (level > 0 && level <= rules.count && level != baseLevel) levels.insert(level);
            addedTiles = LevelSets::Expand(map, levels, rules);
            tileSize = engine::map::detail::usualTileSize(map);
            if (!tileSize.width) tileSize = {64, 64};
            if (tileSize.width > 1024 || tileSize.height > 1024) FailTooBig("the tiles are too big");
            NumberTiles();
            opened = {map.tiles, map.resources, map.editor, {}, {map.start, map.startRoom}};
            const auto &layers = CurrentRoom().layers;
            for (size_t i = 0; i < layers.size(); ++i)
                if (layers[i].kind == Layer::Kind::Picture) opened.pictures.emplace_back(static_cast<int>(i), layers[i]);
        }

        std::vector<MapFormat::Room> GetRooms() const override {
            std::vector<MapFormat::Room> result;
            if (map.rooms.size() < 2) return result;
            for (const auto &each : map.rooms) {
                MapFormat::Room info{each.name};
                if (const auto *main = each.mainLayer()) {
                    const auto size = main->kind == Layer::Kind::Tiles ? main->size : EmptySize(*main);
                    info.width = size.width, info.height = size.height;
                }
                std::set<std::string> logics;
                for (const auto &layer : each.layers)
                    for (const auto &object : layer.objects) logics.insert(object.type);
                info.logics.assign(logics.begin(), logics.end());
                result.push_back(std::move(info));
            }
            if (joined) {
                MapFormat::Room all{"", joined->columns * joined->size.width, joined->rows * joined->size.height};
                std::set<std::string> logics;
                for (const auto &each : result) logics.insert(each.logics.begin(), each.logics.end());
                all.logics.assign(logics.begin(), logics.end());
                result.push_back(std::move(all));
            }
            return result;
        }

        int GetRoom() const override { return room; }

        std::vector<RoomArea> GetRoomAreas() const override {
            std::vector<RoomArea> result;
            if (ShowsAll())
                for (int i = 0; i < static_cast<int>(map.rooms.size()); ++i) {
                    const auto [x, y] = PlaceOf(i);
                    result.push_back({map.rooms[i].name, x, y, x + RoomWidth(), y + RoomHeight(), bool(joined->reachable[i])});
                }
            return result;
        }

        std::vector<RoomExit> GetRoomExits() const override {
            std::vector<RoomExit> result;
            if (!ShowsAll()) return result;
            const int width = RoomWidth(), height = RoomHeight();
            for (const auto &[from, to, sideX, sideY] : joined->exits) {
                const auto [x, y] = PlaceOf(from);
                const auto [toX, toY] = PlaceOf(to);
                result.push_back({from, to, x + width * (1 + sideX) / 2, y + height * (1 + sideY) / 2,
                                  toX + width * (1 - sideX) / 2, toY + height * (1 - sideY) / 2});
            }
            return result;
        }

        void Tidy(Parser &parser) override {
            if (!ShowsAll() || !parser.mainPlane) return;
            auto &plane = *parser.mainPlane;
            for (int y = 0; y < plane.m_Header.m_iH; ++y)
                for (int x = 0; x < plane.m_Header.m_iW; ++x)
                    if (RoomInCell(x / joined->size.width, y / joined->size.height) < 0) plane.m_hTiles[y * plane.m_Header.m_iW + x].SetInvisible();
        }

        Parser *OpenRoom(Parser &parser, int next, CustomMetaSerializer *serializer) override {
            Store(parser);
            return Open(Compacted(), next, parser.GetFilePath(), serializer, windowsLines, levels, fileStart);
        }

        Parser *PeekRoom(int other) const override { return Open(map, other, "", nullptr, windowsLines, levels); }

        std::string Write(Parser &parser) override {
            Store(parser);
            auto text = MapFile::ToJson(Compacted());
            if (!windowsLines) return text;
            std::string result;
            for (const char c : text) {
                if (c == '\n') result += '\r';
                result += c;
            }
            return result;
        }

        bool KeepsFillColor(const Plane &plane) const override {
            if (ShowsAll()) return false; // every room has its own
            if (!plane.m_hSource || plane.m_hSource->layer.kind == Layer::Kind::Tiles) return true;
            // It becomes a layer of tiles with the first one, see WriteLayer.
            const int count = plane.m_Header.m_iW * plane.m_Header.m_iH;
            return std::any_of(plane.m_hTiles, plane.m_hTiles + count, [](Tile &tile) { return !tile.IsInvisible(); });
        }

        const std::set<int> &GetLevels() const override { return levels; }

        std::set<int> GetUsedLevels(Parser &parser) override {
            Store(parser);
            return LevelSets::Used(Compacted(), rules);
        }

        Parser *OpenWithLevels(Parser &parser, const std::set<int> &extraLevels, CustomMetaSerializer *serializer) override {
            Store(parser);
            return Open(Compacted(), room, parser.GetFilePath(), serializer, windowsLines, extraLevels, fileStart);
        }

        void Resume(Parser &parser, Parser &left, CustomMetaSerializer *serializer) override {
            if (auto *from = dynamic_cast<JsonMap *>(left.GetFormat()); from && from != this) {
                from->Store(left);
                TakeGuides(from->map.editor);
                parser.m_strDate = left.m_strDate;
                parser.SetFilePath(left.GetFilePath());
            }
            parser.hMetaSerializer = serializer;
            ReadEditorData(serializer);
        }

        engine::map::Object GetObject(Parser &parser, Object &object) {
            auto [result, room] = Describe(parser, object);
            if (ShowsAll()) MoveProperties(result, PlaceOf(room), 1);
            for (const auto &property : properties) {
                auto *value = property.GetShownBits() && property.IsFor(result.type) ? FindOwn(result, property.name) : nullptr;
                if (!value || !value->is_number()) continue;
                const int number = Number(value);
                if (property.mirror) result.flipX = number & property.mirror;
                if (property.invert) result.flipY = number & property.invert;
                if (property.layer) result.z = (number & property.layer * (property.layers - 1)) / property.layer;
                *value = number & ~property.GetShownBits();
            }
            return result;
        }

        bool SetObject(Parser &parser, Object &object, engine::map::Object changed) {
            if (changed == GetObject(parser, object)) return false;
            const auto before = object.m_hSource;
            const bool own = IsOwnSource(object);
            for (const auto &property : properties) {
                const int shown = property.GetShownBits();
                if (!shown || !property.IsFor(changed.type)) continue;
                auto *value = FindOwn(changed, property.name);
                if (value && !value->is_number()) continue;
                int number = Number(value) & ~shown;
                if (changed.flipX) number |= property.mirror;
                if (changed.flipY) number |= property.invert;
                if (property.layer) number |= std::clamp(changed.z, 0, property.layers - 1) * property.layer;
                if (value || number) changed.properties[property.name] = number;
                // The keys themselves stay as they were, because the game doesn't use them.
                const auto &old = before ? before->object : engine::map::Object{};
                if (property.mirror) changed.flipX = old.flipX;
                if (property.invert) changed.flipY = old.flipY;
                if (property.layer) changed.z = old.z;
            }

            const int id = object.GetParam(Param_ID);
            int number = -1;
            if (ShowsAll()) {
                Object moved(&object);
                moved.SetParam(Param_LocationX, ToInt(changed.x));
                moved.SetParam(Param_LocationY, ToInt(changed.y));
                number = own ? before->room : RoomOf(moved);
                MoveProperties(changed, PlaceOf(number), -1);
            }
            Object fresh;
            ReadObject(changed, fresh);
            if (ShowsAll()) {
                Move(fresh, PlaceOf(number), 1);
                fresh.SetParam(Param_ID, id);
                changed.id = own ? before->object.id : id;
                if (own) changed.x = before->object.x, changed.y = before->object.y; // tell which room it's from, see RoomOf
            }
            CopyFields(fresh, object);
            JsonSource source{std::move(changed), {}, own ? before->index : INT_MAX, object.GetParam(Param_ID), number};
            object.m_hSource = std::make_shared<const JsonSource>(std::move(source));
            return true;
        }

        std::vector<KnownProperty> GetKnown(const std::string &type) const {
            std::vector<KnownProperty> result;
            const auto add = [&](const std::string &name, const Json &example) {
                if (std::none_of(result.begin(), result.end(), [&](const auto &other) { return other.name == name; }))
                    result.push_back({name, Emptied(example)});
            };
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers)
                    for (const auto &object : layer.objects)
                        if (object.type == type && object.properties.is_object())
                            for (const auto &[name, value] : object.properties.items()) add(name, value);
            for (const auto &property : properties) {
                if (!property.IsFor(type)) continue;
                if (property.text) add(property.name, "");
                else if (!property.numbers.empty() || (property.list && property.reference)) add(property.name, Json::array());
                else if (property.list) add(property.name, std::vector<int>(property.fields.size()));
                else add(property.name, 0);
                for (auto &known : result) if (known.name == property.name) known.reference = property.reference;
            }
            if (properties.empty()) {
                for (const auto &field : NumberFields()) add(field, 0);
                for (const char *name : RectNames) add(name, std::vector<int>(4));
            }
            return result;
        }

        std::set<std::string> GetUsedKeys(const std::string &type) const {
            std::set<std::string> result;
            const engine::map::Object usual;
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers)
                    for (const auto &object : layer.objects) {
                        const auto add = [&](const char *key, auto field) { if (object.*field != usual.*field) result.insert(key); };
                        using O = engine::map::Object;
                        add("name", &O::name), add("image", &O::image), add("animation", &O::animation), add("z", &O::z);
                        add("rotation", &O::rotation), add("scale", &O::scale), add("opacity", &O::opacity);
                        add("flipX", &O::flipX), add("flipY", &O::flipY), add("hidden", &O::hidden);
                    }
            for (const auto &property : properties)
                if (property.IsFor(type)) {
                    if (property.mirror) result.insert("flipX");
                    if (property.invert) result.insert("flipY");
                    if (property.layer) result.insert("z");
                }
            return result;
        }

        static Parser *Open(Map map, int room, const char *path, CustomMetaSerializer *serializer, bool windowsLines,
                            const std::set<int> &extraLevels = {}, std::optional<Start> fileStart = {}) {
            auto format = std::make_unique<JsonMap>(std::move(map), room, extraLevels);
            format->fileStart = fileStart ? std::move(*fileStart) : Start{format->map.start, format->map.startRoom};
            format->windowsLines = windowsLines;
            auto parser = std::make_unique<Parser>(path, serializer);
            format->Read(*parser);
            parser->m_hFormat = std::move(format);
            return parser.release();
        }

    private:
        Map map; // with sets of tiles from all chosen levels; the file gets only those that are used
        // What the map had when it was opened. It's the start of each writing, so that a change that was saved and undone
        // leaves no trace.
        struct {
            decltype(Map::tiles) tiles;
            Json resources, editor;
            std::vector<std::pair<int, Layer>> pictures; // layers that aren't planes, and their places in the room
            Start start; // can be in another room
        } opened;
        int room;
        Start fileStart; // as it was in the opened file
        bool windowsLines = false; // the file has \r\n, like files that git checks out on Windows
        GAME game = Game_Unknown;
        int baseLevel = 0;
        LevelSets::Rules rules;
        LevelSets::Tiles addedTiles;
        std::set<int> levels; // that names in the map can begin with now
        Size tileSize; // of the main layer
        std::vector<ObjectProperty> properties;
        std::string imagePrefix;
        std::map<std::pair<std::string, std::string>, size_t> listLengths; // by type and property

        // How rooms lie next to each other, when they make up one map. All of them have the same size.
        struct Joined {
            Size size; // of a room, in tiles
            int columns = 0, rows = 0; // of rooms
            std::vector<std::pair<int, int>> cells; // of each room
            std::map<std::pair<int, int>, int> rooms; // in each cell
            struct Exit { int from, to, sideX, sideY; };
            std::vector<Exit> exits; // to rooms that aren't on that side
            std::vector<bool> reachable; // rooms, from the first one
        };
        std::optional<Joined> joined;

        bool ShowsAll() const { return room == static_cast<int>(map.rooms.size()); }

        // When all are open, the first one stands for them, because they differ only in tiles and objects.
        engine::map::Room &CurrentRoom() { return map.rooms[ShowsAll() ? 0 : room]; }

        int RoomWidth() const { return joined->size.width * tileSize.width; }

        int RoomHeight() const { return joined->size.height * tileSize.height; }

        std::pair<int, int> PlaceOf(int number) const {
            const auto [x, y] = joined->cells[number];
            return {x * RoomWidth(), y * RoomHeight()};
        }

        // -1 when there is no room.
        int RoomInCell(int x, int y) const {
            const auto found = joined->rooms.find({x, y});
            return found == joined->rooms.end() ? -1 : found->second;
        }

        int RoomAt(int x, int y) const { return x < 0 || y < 0 ? -1 : RoomInCell(x / RoomWidth(), y / RoomHeight()); }

        int NearestRoom(int x, int y) const {
            int best = 0;
            std::int64_t shortest = -1;
            for (int i = 0; i < static_cast<int>(map.rooms.size()); ++i) {
                const auto [left, top] = PlaceOf(i);
                const std::int64_t dx = std::max({left - x, x - left - RoomWidth() + 1, 0});
                const std::int64_t dy = std::max({top - y, y - top - RoomHeight() + 1, 0});
                if (const auto distance = dx * dx + dy * dy; shortest < 0 || distance < shortest) best = i, shortest = distance;
            }
            return best;
        }

        // Rooms that lead to each other are put next to each other. Those that can't be reached this way from the first one
        // come below, apart from the others.
        void JoinRooms() {
            if (map.rooms.size() < 2 || !roomLinks) return;
            const auto links = roomLinks(game);
            if (links.IsEmpty()) return;
            if (objectProperties)
                for (const auto &property : objectProperties(game))
                    if (property.reference) return; // IDs repeat between rooms, so these would have to be changed too
            const auto &first = map.rooms[0].layers;
            for (const auto &each : map.rooms)
                if (each.layers.size() != 1 || each.layers[0].kind != Layer::Kind::Tiles || each.layers[0].size != first[0].size ||
                    each.layers[0].tileSize != first[0].tileSize || each.layers[0].tileSets != first[0].tileSets) return;
            Joined result{first[0].size};
            if (result.size.width <= 0 || result.size.height <= 0) return;

            struct Way { const std::string &there, &back; int x, y; };
            const Way ways[] = {{links.left, links.right, -1, 0}, {links.right, links.left, 1, 0}, {links.up, links.down, 0, -1}, {links.down, links.up, 0, 1}};
            std::map<std::string, int> numbers;
            const int count = static_cast<int>(map.rooms.size());
            for (int i = 0; i < count; ++i)
                if (!numbers.emplace(map.rooms[i].name, i).second) return;
            const auto next = [&](int from, const std::string &property) {
                const auto *name = property.empty() ? nullptr : Find(map.rooms[from].properties, property.c_str());
                const auto found = name && name->is_string() ? numbers.find(name->get<std::string>()) : numbers.end();
                return found == numbers.end() ? -1 : found->second;
            };
            result.cells.resize(count);
            std::vector<bool> placed(count);
            int row = 0; // of the first free cell for the next group
            int column = 0, height = 0;
            for (int start = 0; start < count; ++start) {
                if (placed[start]) continue;
                std::map<std::pair<int, int>, int> group{{{0, 0}, start}};
                std::vector<std::pair<int, std::pair<int, int>>> queue{{start, {0, 0}}};
                placed[start] = true;
                for (size_t i = 0; i < queue.size(); ++i) {
                    const auto [from, cell] = queue[i];
                    for (const auto &way : ways) {
                        const int to = next(from, way.there);
                        const std::pair place{cell.first + way.x, cell.second + way.y};
                        if (to < 0 || placed[to] || next(to, way.back) != from || !group.emplace(place, to).second) continue;
                        placed[to] = true;
                        queue.push_back({to, place});
                    }
                }
                int left = 0, right = 0, top = 0, bottom = 0;
                for (const auto &[place, number] : group) {
                    left = std::min(left, place.first), right = std::max(right, place.first);
                    top = std::min(top, place.second), bottom = std::max(bottom, place.second);
                }
                const int width = right - left + 1;
                if (column && column + width > result.columns) row += height + 1, column = height = 0;
                for (const auto &[place, number] : group) {
                    const std::pair cell{place.first - left + column, place.second - top + row};
                    result.cells[number] = cell;
                    result.rooms[cell] = number;
                }
                result.columns = std::max(result.columns, column + width);
                height = std::max(height, bottom - top + 1);
                result.rows = std::max(result.rows, row + height);
                column += width + 1;
            }
            result.reachable.resize(count);
            result.reachable[0] = true;
            for (std::vector<int> queue{0}; !queue.empty();) {
                const int from = queue.back();
                queue.pop_back();
                for (const auto &way : ways)
                    if (const int to = next(from, way.there); to >= 0 && !result.reachable[to]) result.reachable[to] = true, queue.push_back(to);
            }
            for (int from = 0; from < count; ++from)
                for (const auto &way : ways) {
                    const auto [x, y] = result.cells[from];
                    if (const int to = next(from, way.there); to >= 0 && result.cells[to] != std::pair(x + way.x, y + way.y))
                        result.exits.push_back({from, to, way.x, way.y});
                }
            if (std::int64_t(result.columns) * result.size.width * result.rows * result.size.height > engine::map::MaxTiles) return;
            joined = std::move(result);
        }

        void FindGameAndLevel() {
            if (const auto path = Resource("tiles"); !path.empty()) game = DetectGameByTilesPath(path, baseLevel);
            if (const auto named = FindGame(map.game); named != Game_Unknown) game = named;
            if (levelRules) rules = levelRules(game);
            if (imagePrefixes) imagePrefix = imagePrefixes(game);
            const bool own = map.properties.contains("baseLevel");
            if (const int level = LevelSets::BaseLevel(map, rules); level && (own || !baseLevel)) baseLevel = level;
        }

        Map Compacted() const {
            Map result = map;
            LevelSets::Compact(result, addedTiles, rules);
            return result;
        }

        // The name that the parser has for the sets of a layer, in upper case like all names in the editor.
        std::string ShownSet(const Layer &layer) const {
            if (layer.tileSets.empty() && layer.kind == Layer::Kind::Tiles && !info.numbers.sets.empty()) return "";
            const auto &sets = layer.tileSets.empty() ? info.numbers.sets : layer.tileSets;
            std::string result = sets.empty() ? "TILES" : sets.front();
            if (!rules.prefix.empty() && sets.size() > 1 && !LevelSets::IsRegular(layer, rules))
                for (size_t i = 1; i < sets.size(); ++i)
                    if (!sets[i].empty()) result += '+' + sets[i]; // not to be taken for the first one alone
            for (char &c : result) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
            return result;
        }

        // The other way round, for a layer that got another set in the editor.
        std::vector<std::string> SetsShownAs(const std::string &name) const {
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers)
                    if (!layer.tileSets.empty() && ShownSet(layer) == name) return layer.tileSets;
            std::vector<std::string> result{name};
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers)
                    if (LevelSets::IsRegular(layer, rules)) { // the numbers of tiles from other levels stay
                        for (size_t i = 1; i < layer.tileSets.size(); ++i)
                            result.push_back(layer.tileSets[i].substr(0, layer.tileSets[i].size() - layer.tileSets[0].size()) + name);
                        return result;
                    }
            return result;
        }

        // All sets of a layer are one set of the parser.
        void NumberTiles() {
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers)
                    if (layer.tileSets.size() > info.numbers.sets.size()) info.numbers.sets = layer.tileSets;
            const int sets = std::max<int>(1, info.numbers.sets.size());
            int first = 0, further = 0; // how many tiles the sets need
            const auto count = [&](int number) {
                if (number < 0) return;
                if ((number >> 16) >= sets) FailTooBig("a tile is from a set that its layer doesn't have");
                auto &needed = number >> 16 ? further : first;
                needed = std::max(needed, (number & 0xFFFF) + 1);
            };
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers) std::for_each(layer.tiles.begin(), layer.tiles.end(), count);
            for (const auto &[number, tile] : map.tiles) {
                count(number);
                if (tile.picture) count(*tile.picture);
                for (const auto &look : tile.over) if (look.picture) count(*look.picture);
            }
            constexpr int ids = 32768, spare = 256; // the spare ones are for tiles that aren't used yet
            auto &numbers = info.numbers;
            numbers.first = numbers.stride = ids / sets;
            if (sets > 1 && (first > numbers.first || further > numbers.stride)) {
                const std::int64_t room = ids - first - std::int64_t(further) * (sets - 1);
                if (room < 0) FailTooBig("there are too many tiles for this editor");
                const int extra = static_cast<int>(std::min<std::int64_t>(room / sets, spare));
                if (first > numbers.first) numbers.stride = (ids - first - extra) / (sets - 1);
                else numbers.stride = further + extra;
                numbers.first = ids - numbers.stride * (sets - 1);
            } else if (first > ids) {
                FailTooBig("there are too many tiles for this editor");
            }
            for (const auto &[number, tile] : map.tiles) {
                if (!tile.picture && !tile.flipX && !tile.flipY && tile.over.empty()) continue;
                TilePicture picture{info.numbers.ToId(number)};
                const auto add = [&](const engine::map::TileLook &look, int usual) {
                    const int shown = look.picture.value_or(usual);
                    picture.looks.push_back({shown < 0 ? -1 : info.numbers.ToId(shown), look.flipX, look.flipY});
                };
                add(tile, number);
                for (const auto &look : tile.over) add(look, number);
                info.pictures.push_back(std::move(picture));
            }
            info.resources = map.resources.dump();
            for (const auto &layer : CurrentRoom().layers)
                if (layer.tileSets.size() > 1) info.joinedSets[ShownSet(layer)] = layer.tileSets;
        }

        // --- Reading

        static int Percent(double value) { return ToInt(std::round(value * 100)); }

        // A layer without tiles can say in its properties how many of them it would have.
        static Size EmptySize(const Layer &layer) {
            const auto *size = Find(layer.properties, "size");
            if (!size || !size->is_array() || size->size() != 2) return {};
            return {Number(&(*size)[0]), Number(&(*size)[1])};
        }

        void Read(Parser &parser) {
            memset(&parser.m_Header, 0, sizeof(WWDHeader));
            parser.m_Header.size = sizeof(WWDHeader);
            parser.m_Header.m_iFlags = Flag_w_UseZCoords | Flag_w_Compress;
            parser.m_strMapName = map.name;
            parser.m_strAuthor = map.author;
            parser.m_strDate = map.date;
            parser.m_strTilesPath = Resource("tiles");
            parser.m_strPalPath = Resource("palette");
            if (map.start && StartsHere()) {
                const auto shown = ShownStart({map.start, map.startRoom});
                parser.m_Header.m_iStartX = shown.first;
                parser.m_Header.m_iStartY = shown.second;
            } else std::tie(parser.m_Header.m_iStartX, parser.m_Header.m_iStartY) = UnknownStart();
            parser.m_iBaseLevel = baseLevel;
            parser.m_iGame = game;
            if (objectProperties) properties = objectProperties(parser.m_iGame);

            int nextId = 1;
            for (const auto &each : map.rooms)
                for (const auto &layer : each.layers)
                    for (const auto &object : layer.objects) {
                        if (object.id >= nextId && object.id < INT_MAX) nextId = object.id + 1;
                        for (const auto &property : properties)
                            if (const auto *list = property.list ? Find(object.properties, property.name.c_str()) : nullptr) {
                                auto &length = listLengths[{object.type, property.name}];
                                length = std::max(length, list->size());
                            }
                    }

            if (ShowsAll()) ReadAllRooms(parser);
            const auto &layers = CurrentRoom().layers;
            for (int i = 0; !ShowsAll() && i < static_cast<int>(layers.size()); ++i) {
                if (layers[i].kind == Layer::Kind::Picture) continue;
                auto *plane = ReadLayer(layers[i], i);
                plane->m_iFirstFreeID = nextId;
                parser.m_hPlanes.push_back(plane);
                if (&layers[i] == CurrentRoom().mainLayer()) {
                    plane->m_Header.m_iFlags |= Flag_p_MainPlane;
                    parser.mainPlane = plane;
                }
            }
            if (!parser.mainPlane) Fail("there is no main layer");

            parser.m_hTileAttribs.resize(map.tiles.empty() ? 0 : info.numbers.ToId(map.tiles.rbegin()->first) + 1);
            for (auto &attribute : parser.m_hTileAttribs) attribute = ReadAttribute(nullptr, tileSize).release();
            for (const auto &[number, tile] : map.tiles) {
                auto &attribute = parser.m_hTileAttribs[info.numbers.ToId(number)];
                delete attribute;
                attribute = ReadAttribute(&tile, tileSize).release();
            }

            ReadEditorData(parser.hMetaSerializer);
        }

        void ReadEditorData(CustomMetaSerializer *serializer) const {
            if (!serializer) return;
            Json data = map.editor;
            data.erase("rooms");
            if (HasRooms() && !ShowsAll()) { // what belongs to the whole map is only shown with all rooms
                for (const char *key : RoomEditorKeys) data.erase(key);
                if (const auto *own = EditorOfRoom())
                    for (const auto &[key, value] : own->items()) data[key] = value;
            }
            if (!data.empty()) serializer->SetEditorData(data.dump());
        }

        // Everything that the editor adds to the map, except for the places, because only they can be undone.
        void TakeGuides(const Json &from) {
            const auto take = [](Json &to, const Json *source, const char *key) {
                if (const auto *value = source ? Find(*source, key) : nullptr) to[key] = *value;
                else to.erase(key);
            };
            Json editor = map.editor.is_object() ? map.editor : Json::object();
            for (const char *key : {"version", "build", "description", "toolbar"}) take(editor, &from, key);
            take(editor, &from, "guides");
            if (HasRooms()) {
                const auto *theirs = Find(from, "rooms"), *ours = Find(map.editor, "rooms");
                Json rooms = ours ? *ours : Json::object();
                for (const auto &each : map.rooms) {
                    Json own = rooms.contains(each.name) ? rooms[each.name] : Json::object();
                    if (!own.is_object()) continue;
                    take(own, theirs ? Find(*theirs, each.name.c_str()) : nullptr, "guides");
                    if (!own.empty()) rooms[each.name] = std::move(own);
                    else rooms.erase(each.name);
                }
                if (!rooms.empty()) editor["rooms"] = std::move(rooms);
                else editor.erase("rooms");
            }
            opened.editor = map.editor = std::move(editor);
        }

        static constexpr const char *RoomEditorKeys[] = {"guides", "places"};

        bool HasRooms() const { return map.rooms.size() > 1; }

        const Json *EditorOfRoom() const {
            const auto *rooms = Find(map.editor, "rooms");
            const auto *own = rooms && !ShowsAll() ? Find(*rooms, map.rooms[room].name.c_str()) : nullptr;
            return own && own->is_object() ? own : nullptr;
        }

        std::string Resource(const char *key) const {
            const auto *value = Find(map.resources, key);
            return value && value->is_string() ? value->get<std::string>() : "";
        }

        bool StartsHere() const { return IsHere(map.startRoom); }

        // The room that a start is in.
        int NumberOf(const std::string &startRoom) const {
            for (int i = 0; i < static_cast<int>(map.rooms.size()); ++i)
                if (map.rooms[i].name == startRoom) return i;
            return 0;
        }

        std::pair<int, int> ShownStart(const Start &start) const {
            const auto [x, y] = ShowsAll() ? PlaceOf(NumberOf(start.room)) : std::pair(0, 0);
            return {ToInt(start.place->x) + x, ToInt(start.place->y) + y};
        }

        // Where the editor goes in a map that doesn't tell its start.
        std::pair<int, int> UnknownStart() const {
            if (!ShowsAll()) return {0, 0};
            const auto [x, y] = PlaceOf(0);
            return {x + RoomWidth() / 2, y + RoomHeight() / 2};
        }

        bool IsHere(const std::string &startRoom) const {
            if (ShowsAll()) return true;
            return startRoom.empty() ? room == 0 : startRoom == map.rooms[room].name;
        }

        // One plane with the tiles and objects of all rooms. Objects get new IDs, because those in the file repeat.
        void ReadAllRooms(Parser &parser) {
            Layer all = map.rooms[0].layers[0];
            all.objects.clear();
            const auto [width, height] = joined->size;
            all.size = {joined->columns * width, joined->rows * height};
            all.tiles.assign(all.size.width * all.size.height, EmptyTile);
            for (int i = 0; i < static_cast<int>(map.rooms.size()); ++i) {
                const auto &tiles = map.rooms[i].layers[0].tiles;
                const auto [column, row] = joined->cells[i];
                for (int y = 0; y < height; ++y)
                    std::copy_n(tiles.begin() + y * width, width, all.tiles.begin() + (row * height + y) * all.size.width + column * width);
            }
            auto *plane = ReadLayer(all, 0);
            parser.m_hPlanes.push_back(plane);
            parser.mainPlane = plane;
            plane->m_Header.m_iFlags |= Flag_p_MainPlane;
            int id = 0;
            for (int i = 0; i < static_cast<int>(map.rooms.size()); ++i)
                for (const auto &source : map.rooms[i].layers[0].objects) {
                    auto *object = new Object();
                    plane->m_vObjects.push_back(object);
                    ReadObject(source, *object);
                    Move(*object, PlaceOf(i), 1);
                    object->SetParam(Param_ID, ++id);
                    object->m_hSource = std::make_shared<const JsonSource>(JsonSource{source, {}, id, id, i});
                }
            plane->m_iFirstFreeID = id + 1;
        }

        static bool IsAcross(const ObjectProperty &property, Object &object) {
            const int direction = object.GetParam(Param_Direction); // as on the numeric keypad
            return property.axis == "x" || (property.axis == "direction" && (direction == 4 || direction == 6));
        }

        // From places in a room to places on the map with all of them, or back with -1.
        void Move(Object &object, std::pair<int, int> room, int way) const {
            object.SetParam(Param_LocationX, object.GetParam(Param_LocationX) + way * room.first);
            object.SetParam(Param_LocationY, object.GetParam(Param_LocationY) + way * room.second);
            for (const auto &property : properties) {
                if (property.axis.empty() || !property.IsFor(object.GetLogic())) continue;
                const int value = GetField(object, property.fields[0]);
                if (property.special && value == property.special->second) continue;
                if (!value && way < 0 && !object.m_hSource) continue; // it wasn't set
                SetField(object, property.fields[0], value + way * (IsAcross(property, object) ? room.first : room.second));
            }
        }

        // Copies of an object keep its source, but only the object itself has its place in the file.
        bool IsOwnSource(Object &object) const {
            const auto &source = object.m_hSource;
            const int id = object.GetParam(Param_ID);
            return source && (ShowsAll() ? source->room >= 0 && source->id == id : source->object.id == id);
        }

        // The object that would be written now, and its room when all are open. Its place and properties are in the room then.
        std::pair<engine::map::Object, int> Describe(Parser &parser, Object &object) {
            if (ShowsAll()) {
                const int number = IsOwnSource(object) ? object.m_hSource->room : RoomOf(object);
                Object own(&object);
                Move(own, PlaceOf(number), -1);
                return {WriteObject(own, {}), number};
            }
            std::set<int> ids;
            for (auto *plane : parser.m_hPlanes)
                for (auto *other : plane->m_vObjects) ids.insert(other->GetParam(Param_ID));
            return {WriteObject(object, ids), -1};
        }

        static Json *FindOwn(engine::map::Object &object, const std::string &name) {
            return const_cast<Json *>(Find(object.properties, name.c_str()));
        }

        // Like Move, for an object from the file.
        void MoveProperties(engine::map::Object &object, std::pair<int, int> room, int way) const {
            Object shown;
            ReadObject(object, shown);
            object.x += way * room.first;
            object.y += way * room.second;
            for (const auto &property : properties) {
                auto *value = !property.axis.empty() && property.IsFor(object.type) ? FindOwn(object, property.name) : nullptr;
                if (!value || !value->is_number() || (property.special && Number(value) == property.special->first)) continue;
                *value = Number(value) + way * (IsAcross(property, shown) ? room.first : room.second);
            }
        }

        // Everything that a map in this format can change.
        static void CopyFields(Object &from, Object &to) {
            for (int i = 0; i < OBJ_PARAMS_CNT; ++i) to.SetParam(static_cast<OBJ_PARAMS>(i), from.GetParam(static_cast<OBJ_PARAMS>(i)));
            for (int i = 0; i < 8; ++i) to.SetUserValue(i, from.GetUserValue(i));
            for (int i = 0; i < 6; ++i) SetRect(to, i, GetRect(from, i));
            to.SetAddFlags(from.GetAddFlags());
            to.SetDynamicFlags(from.GetDynamicFlags());
            to.SetDrawFlags(from.GetDrawFlags());
            to.SetUserFlags(from.GetUserFlags());
            to.SetTypeFlags(from.GetTypeFlags());
            to.SetHitTypeFlags(from.GetHitTypeFlags());
            to.SetName(from.GetName());
            to.SetLogic(from.GetLogic());
            to.SetImageSet(from.GetImageSet());
            to.SetAnim(from.GetAnim());
        }

        // A value of the same kind that says nothing yet. The numbers in lists of pairs are names, so such a list is empty.
        static Json Emptied(const Json &value) {
            if (value.is_boolean()) return false;
            if (value.is_number_float()) return 0.0;
            if (value.is_number()) return 0;
            if (value.is_string()) return "";
            if (value.is_object()) return Json::object();
            Json result = Json::array();
            if (value.is_array() && std::all_of(value.begin(), value.end(), [](const Json &each) { return each.is_number(); }))
                for (const auto &each : value) result.push_back(Emptied(each));
            return result;
        }

        static int ToShown(const ObjectProperty &property, int value) {
            return property.special && value == property.special->first ? property.special->second : value;
        }

        static int ToSaved(const ObjectProperty &property, int value) {
            return property.special && value == property.special->second ? property.special->first : value;
        }

        // Some objects are placed outside of their room, for example to come from there, so they stay in it as long as they
        // aren't taken further away.
        int RoomOf(Object &object) const {
            constexpr int margin = 64;
            const int x = object.GetParam(Param_LocationX), y = object.GetParam(Param_LocationY);
            if (const auto &source = object.m_hSource; source && source->room >= 0 && source->id == object.GetParam(Param_ID)) {
                const auto [left, top] = PlaceOf(source->room);
                const int oldX = ToInt(source->object.x), oldY = ToInt(source->object.y);
                if (x == left + oldX && y == top + oldY) return source->room;
                const bool wasInside = oldX >= 0 && oldY >= 0 && oldX < RoomWidth() && oldY < RoomHeight();
                if (!wasInside && x >= left - margin && y >= top - margin && x < left + RoomWidth() + margin && y < top + RoomHeight() + margin)
                    return source->room;
                if (RoomAt(x, y) < 0 && x >= left - margin && y >= top - margin && x < left + RoomWidth() + margin && y < top + RoomHeight() + margin)
                    return source->room;
            }
            const int number = RoomAt(x, y);
            return number < 0 ? NearestRoom(x, y) : number;
        }

        void StoreAllRooms(Parser &parser) {
            auto &plane = *parser.mainPlane;
            const auto [width, height] = joined->size;
            const int across = plane.m_Header.m_iW, down = plane.m_Header.m_iH;
            for (int i = 0; i < static_cast<int>(map.rooms.size()); ++i) {
                auto &tiles = map.rooms[i].layers[0].tiles;
                const auto [column, row] = joined->cells[i];
                for (int y = 0; y < height; ++y)
                    for (int x = 0; x < width; ++x) {
                        const int left = column * width + x, top = row * height + y;
                        if (left < across && top < down) tiles[y * width + x] = SavedTile(plane.m_hTiles[top * across + left]);
                    }
            }

            std::vector<std::vector<Object *>> objects(map.rooms.size());
            for (auto *object : plane.m_vObjects) objects[RoomOf(*object)].push_back(object);
            for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
                const auto place = [&](Object *object) {
                    const auto &source = object->m_hSource;
                    return source && source->room == i && source->id == object->GetParam(Param_ID) ? source->index : INT_MAX;
                };
                std::stable_sort(objects[i].begin(), objects[i].end(), [&](auto *a, auto *b) { return place(a) < place(b); });
                int lastId = 0;
                for (auto *object : objects[i])
                    if (place(object) != INT_MAX) lastId = std::max(lastId, object->m_hSource->object.id);
                std::vector<engine::map::Object> written;
                for (auto *object : objects[i]) {
                    Object own(object);
                    own.m_hSource = object->m_hSource;
                    own.SetParam(Param_ID, place(object) != INT_MAX ? object->m_hSource->object.id : ++lastId);
                    Move(own, PlaceOf(i), -1);
                    written.push_back(WriteObject(own, {}));
                }
                map.rooms[i].layers[0].objects = std::move(written);
            }
        }

        int SavedTile(Tile &tile) const {
            return tile.IsInvisible() ? EmptyTile : tile.IsFilled() ? FillTile : info.numbers.ToNumber(tile.GetID());
        }

        Plane *ReadLayer(const Layer &layer, int index) {
            auto plane = std::unique_ptr<Plane, void (*)(Plane *)>(new Plane(), [](Plane *p) { delete p; });
            auto &header = plane->m_Header;
            plane->rowOffsets = nullptr;
            plane->m_hObjDeletionCB = nullptr;
            plane->m_strName = layer.name;
            header.m_iFlags = (layer.hidden ? Flag_p_NoDraw : 0) | (layer.wrapX ? Flag_p_XWrapping : 0) |
                              (layer.wrapY ? Flag_p_YWrapping : 0);
            header.m_iZCoord = layer.z;
            header.m_iMoveX = Percent(layer.parallax.x);
            header.m_iMoveY = Percent(layer.parallax.y);
            header.m_iOffsetX = ToInt(layer.offset.x);
            header.m_iOffsetY = ToInt(layer.offset.y);
            header.m_iFillColor = std::clamp(layer.fill, 0, 255);

            const bool hasTiles = layer.kind == Layer::Kind::Tiles;
            auto size = hasTiles ? layer.size : EmptySize(layer);
            const auto own = hasTiles ? layer.tileSize : tileSize;
            if (size.width <= 0 || size.height <= 0) { // enough for its objects
                size = {1, 1};
                for (const auto &object : layer.objects) {
                    size.width = std::max(size.width, ToInt(object.x) / own.width + 1);
                    size.height = std::max(size.height, ToInt(object.y) / own.height + 1);
                }
            }
            if (std::int64_t(size.width) * size.height > engine::map::MaxTiles) FailTooBig("a layer is too big");
            header.m_iW = size.width;
            header.m_iH = size.height;
            plane->SetTileWidth(own.width);
            plane->SetTileHeight(own.height);
            plane->m_hTiles = new Tile[size.width * size.height];
            plane->rowOffsets = new unsigned[size.height];
            for (int y = 0; y < size.height; ++y) plane->rowOffsets[y] = size.width * y;
            for (size_t i = 0; i < layer.tiles.size(); ++i) {
                if (layer.tiles[i] == FillTile) plane->m_hTiles[i].SetFilled();
                else if (layer.tiles[i] != EmptyTile)
                    plane->m_hTiles[i].SetID(static_cast<short>(info.numbers.ToId(layer.tiles[i])));
            }
            if (const auto set = ShownSet(layer); !set.empty()) plane->AddImageSet(set.c_str());

            for (const auto &source : layer.objects) {
                auto *object = new Object();
                plane->m_vObjects.push_back(object);
                ReadObject(source, *object);
                object->m_hSource = std::make_shared<const JsonSource>(JsonSource{source, {}, static_cast<int>(plane->m_vObjects.size()), source.id});
            }
            JsonSource source{{}, layer, index};
            source.layer.tiles.clear();
            source.layer.objects.clear();
            plane->m_hSource = std::make_shared<const JsonSource>(std::move(source));
            return plane.release();
        }

        const ObjectProperty *PropertyOfField(const std::string &field, const std::string &logic) const {
            for (const auto &property : properties)
                if (property.IsFor(logic) && std::find(property.fields.begin(), property.fields.end(), field) != property.fields.end())
                    return &property;
            return nullptr;
        }

        void ReadObject(const engine::map::Object &source, Object &object) const {
            object.SetParam(Param_ID, source.id);
            object.SetParam(Param_LocationX, ToInt(source.x));
            object.SetParam(Param_LocationY, ToInt(source.y));
            object.SetParam(Param_LocationZ, source.z);
            object.SetLogic(source.type.c_str());
            object.SetName(source.name.c_str());
            object.SetImageSet((source.image.empty() ? "" : imagePrefix + source.image).c_str());
            object.SetAnim(source.animation.c_str());
            object.SetDrawFlags(static_cast<OBJ_DRAW_FLAGS>((source.hidden ? Flag_dr_NoDraw : 0) |
                                                            (source.flipX ? Flag_dr_Mirror : 0) |
                                                            (source.flipY ? Flag_dr_Invert : 0)));
            const auto *own = &source.properties;
            for (const auto &property : properties) {
                const auto *value = property.IsFor(source.type) ? Find(*own, property.name.c_str()) : nullptr;
                if (!value) continue;
                if (property.text) {
                    if (value->is_string()) object.SetName(value->get_ref<const std::string &>().c_str());
                    continue;
                }
                if (!property.numbers.empty()) {
                    for (size_t i = 0; i < property.fields.size(); ++i)
                        if (const auto *setting = FindSetting(*value, property.numbers[i])) SetField(object, property.fields[i], Number(setting));
                    continue;
                }
                if (const int shown = property.GetShownBits()) {
                    const int number = Number(value);
                    int flags = object.GetDrawFlags();
                    if (number & property.mirror) flags |= Flag_dr_Mirror;
                    if (number & property.invert) flags |= Flag_dr_Invert;
                    object.SetDrawFlags(static_cast<OBJ_DRAW_FLAGS>(flags));
                    if (property.layer) object.SetParam(Param_LocationZ, (number & property.layer * (property.layers - 1)) / property.layer);
                    SetField(object, property.fields[0], number & ~shown);
                    continue;
                }
                for (size_t i = 0; i < property.fields.size(); ++i)
                    SetField(object, property.fields[i], ToShown(property,
                             !value->is_array() ? Number(i ? nullptr : value) : Number(i < value->size() ? &(*value)[i] : nullptr)));
            }
            for (const auto &field : NumberFields())
                if (!PropertyOfField(field, source.type))
                    if (const auto *value = Find(*own, field.c_str())) SetField(object, field, Number(value));
            for (int i = 0; i < 6; ++i)
                if (const auto *r = Find(*own, RectNames[i]); r && r->is_array() && r->size() == 4)
                    SetRect(object, i, Rect(Number(&(*r)[0]), Number(&(*r)[1]), Number(&(*r)[2]), Number(&(*r)[3])));
        }

        // --- Writing

        void Store(Parser &parser) {
            map.name = parser.m_strMapName;
            map.author = parser.m_strAuthor;
            if (!map.date.empty()) map.date = parser.m_strDate; // some games leave it out
            map.resources = opened.resources;
            const auto resource = [&](const char *key, const std::string &value) {
                if (value != Resource(key)) Put(map.resources, key, value, std::string());
            };
            resource("tiles", parser.m_strTilesPath);
            resource("palette", parser.m_strPalPath);
            StoreStart(parser);
            StoreTiles(parser);
            if (ShowsAll()) {
                StoreAllRooms(parser);
                if (auto *serializer = parser.hMetaSerializer) StoreEditorData(serializer->GetEditorData());
                return;
            }

            std::set<int> ids;
            for (auto *plane : parser.m_hPlanes)
                for (auto *object : plane->m_vObjects) ids.insert(object->GetParam(Param_ID));

            std::vector<Layer> result;
            size_t written = 0;
            const auto &pictures = opened.pictures;
            // Pictures aren't planes, they stay in front of the layers they were in front of.
            const auto writePictures = [&](int end) {
                for (; written < pictures.size() && pictures[written].first < end; ++written)
                    result.push_back(pictures[written].second);
            };
            const size_t count = parser.m_hPlanes.size() + pictures.size();
            for (auto *plane : parser.m_hPlanes) {
                if (plane->m_hSource) writePictures(plane->m_hSource->index);
                result.push_back(WriteLayer(*plane, parser, ids, count));
            }
            writePictures(INT_MAX);
            CurrentRoom().layers = std::move(result);

            if (auto *serializer = parser.hMetaSerializer) StoreEditorData(serializer->GetEditorData());
        }

        void StoreStart(Parser &parser) {
            const int x = parser.m_Header.m_iStartX, y = parser.m_Header.m_iStartY;
            const auto isShown = [&](const std::optional<Pair> &start, const std::string &startRoom) {
                return start && IsHere(startRoom) ? ShownStart({start, startRoom}) == std::pair(x, y) : UnknownStart() == std::pair(x, y);
            };
            // Not compared with the one stored last, which isn't what it was before a change that is undone now.
            for (const auto *before : {&opened.start, &fileStart})
                if (isShown(before->place, before->room)) {
                    map.start = before->place;
                    map.startRoom = before->room;
                    return;
                }
            const int number = ShowsAll() ? NearestRoom(x, y) : room;
            const auto [left, top] = ShowsAll() ? PlaceOf(number) : std::pair(0, 0);
            map.start = Pair{double(x - left), double(y - top)};
            map.startRoom = HasRooms() ? map.rooms[number].name : "";
        }

        void StoreEditorData(const std::string &text) {
            map.editor = opened.editor;
            const Json data = text.empty() ? Json::object() : Json::parse(text);
            const bool ofRoom = HasRooms() && !ShowsAll();
            Json own = ofRoom && EditorOfRoom() ? *EditorOfRoom() : ofRoom ? Json::object() : map.editor;
            for (const char *key : RoomEditorKeys) {
                if (const auto *value = Find(data, key)) own[key] = *value;
                else own.erase(key);
            }
            if (ofRoom) {
                const auto &name = CurrentRoom().name;
                if (!own.empty()) map.editor["rooms"][name] = std::move(own);
                else if (EditorOfRoom()) {
                    map.editor["rooms"].erase(name);
                    if (map.editor["rooms"].empty()) map.editor.erase("rooms");
                }
            } else map.editor = std::move(own);
            for (const char *key : {"version", "build", "description", "toolbar"})
                if (const auto *value = Find(data, key)) map.editor[key] = *value;
                else if (std::string_view(key) == "description" || std::string_view(key) == "toolbar") map.editor.erase(key);
        }

        void StoreTiles(Parser &parser) {
            map.tiles = opened.tiles;
            for (int id = 0; id < static_cast<int>(parser.m_hTileAttribs.size()); ++id) {
                auto *attribute = parser.m_hTileAttribs[id];
                if (!attribute) continue;
                const int number = info.numbers.ToNumber(id);
                const auto found = map.tiles.find(number);
                const auto *source = found == map.tiles.end() ? nullptr : &found->second;
                if (!source && IsClear(*attribute)) continue;
                if (Same(*ReadAttribute(source, tileSize), *attribute)) continue;
                auto &tile = map.tiles[number];
                WriteAttribute(tile, *attribute, tileSize);
                if (tile == engine::map::Tile{}) map.tiles.erase(number);
            }
        }

        Layer WriteLayer(Plane &plane, Parser &parser, const std::set<int> &ids, size_t layersCount) {
            Layer layer = plane.m_hSource ? plane.m_hSource->layer : Layer{};
            const auto shownSet = ShownSet(layer);
            const bool newTiles = !plane.m_hSource || layer.kind != Layer::Kind::Tiles;
            const auto &header = plane.m_Header;
            layer.name = plane.m_strName;
            layer.hidden = header.m_iFlags & Flag_p_NoDraw;
            layer.wrapX = header.m_iFlags & Flag_p_XWrapping;
            layer.wrapY = header.m_iFlags & Flag_p_YWrapping;
            // The only layer is the main one also without saying it.
            const bool main = &plane == parser.mainPlane;
            if (!main || !plane.m_hSource || layersCount > 1) layer.main = main;
            layer.z = header.m_iZCoord;
            if (header.m_iMoveX != Percent(layer.parallax.x) || header.m_iMoveY != Percent(layer.parallax.y))
                layer.parallax = {header.m_iMoveX / 100.0, header.m_iMoveY / 100.0};
            if (header.m_iOffsetX != ToInt(layer.offset.x) || header.m_iOffsetY != ToInt(layer.offset.y))
                layer.offset = {double(header.m_iOffsetX), double(header.m_iOffsetY)};

            const Size size{header.m_iW, header.m_iH};
            const int count = size.width * size.height;
            if (layer.kind == Layer::Kind::Objects) {
                if (std::any_of(plane.m_hTiles, plane.m_hTiles + count, [](Tile &tile) { return !tile.IsInvisible(); })) {
                    layer.kind = Layer::Kind::Tiles; // tiles were put on a layer that had none
                    layer.properties.erase("size");
                } else if (const auto old = EmptySize(layer); old.width > 0 && old != size) {
                    layer.properties["size"] = {size.width, size.height};
                }
            }
            if (layer.kind == Layer::Kind::Tiles) {
                layer.size = size;
                layer.tileSize = {header.m_iTileW, header.m_iTileH};
                const std::string set = plane.GetImageSetsCount() ? plane.GetImageSet(0) : "";
                if (newTiles) layer.tileSets = set.empty() || set == shownSet ? info.numbers.sets : SetsShownAs(set);
                else if (set != shownSet) layer.tileSets = set.empty() ? std::vector<std::string>{} : SetsShownAs(set);
                if (header.m_iFillColor != std::clamp(layer.fill, 0, 255)) {
                    layer.fill = header.m_iFillColor;
                    layer.fillColor.clear();
                }
                layer.tiles.reserve(count);
                for (int i = 0; i < count; ++i) {
                    layer.tiles.push_back(SavedTile(plane.m_hTiles[i]));
                }
            }
            // Windows of the editor put a changed object at the end of the list; the file keeps the order.
            auto objects = plane.m_vObjects;
            const auto place = [](Object *object) {
                const auto &source = object->m_hSource;
                return source && source->object.id == object->GetParam(Param_ID) ? source->index : INT_MAX;
            };
            std::stable_sort(objects.begin(), objects.end(), [&](auto *a, auto *b) { return place(a) < place(b); });
            for (auto *object : objects) layer.objects.push_back(WriteObject(*object, ids));
            return layer;
        }

        // The value of a number in a list of pairs.
        static const Json *FindSetting(const Json &list, int number) {
            if (!list.is_array()) return nullptr;
            for (const auto &pair : list)
                if (pair.is_array() && pair.size() == 2 && Number(&pair[0], number - 1) == number) return &pair[1];
            return nullptr;
        }

        static void PutSetting(Json &list, int number, int value) {
            if (!list.is_array()) list = Json::array();
            auto place = list.begin();
            for (; place != list.end(); ++place) {
                if (!place->is_array() || place->size() != 2) continue;
                const int other = Number(&(*place)[0]);
                if (other == number) {
                    (*place)[1] = value; // also 0, because without it the number can have another value
                    return;
                }
                if (other > number) break;
            }
            list.insert(place, Json::array({number, value}));
        }

        static void StoreReferences(Json &own, const ObjectProperty &property, Object &object, const std::set<int> &ids) {
            const auto *before = Find(own, property.name.c_str());
            Json values = Json::array();
            const auto add = [&](int id) { if (id && ids.contains(id)) values.push_back(id); };
            const bool wasList = before && before->is_array();
            for (size_t i = 0; i < property.fields.size(); ++i) {
                const int id = GetField(object, property.fields[i]);
                // Fields with 0 are empty, but a map can have an object with this id.
                if (!id && wasList && i < before->size() && (*before)[i] == 0 && ids.contains(0)) values.push_back(0);
                add(id);
            }
            if (wasList)
                for (size_t i = property.fields.size(); i < before->size(); ++i) add(Number(&(*before)[i])); // had no field
            if (values.empty()) own.erase(property.name);
            else if (!before || *before != values) own[property.name] = std::move(values);
        }

        engine::map::Object WriteObject(Object &object, const std::set<int> &ids) {
            auto result = object.m_hSource ? object.m_hSource->object : engine::map::Object{};
            Object old;
            ReadObject(result, old);
            result.id = object.GetParam(Param_ID);
            result.type = object.GetLogic();
            result.name = object.GetName();
            if (std::string image = object.GetImageSet(); image != old.GetImageSet())
                result.image = image.starts_with(imagePrefix) ? image.substr(imagePrefix.size()) : image;
            result.animation = object.GetAnim();
            // A fraction stays when the object wasn't moved.
            if (const int x = object.GetParam(Param_LocationX); x != old.GetParam(Param_LocationX)) result.x = x;
            if (const int y = object.GetParam(Param_LocationY); y != old.GetParam(Param_LocationY)) result.y = y;
            result.z = object.GetParam(Param_LocationZ);
            result.flipX = object.GetDrawFlags() & Flag_dr_Mirror;
            result.flipY = object.GetDrawFlags() & Flag_dr_Invert;
            result.hidden = object.GetDrawFlags() & Flag_dr_NoDraw;

            const std::string logic = object.GetLogic();
            const bool changedType = logic != old.GetLogic();
            Json &own = result.properties;
            if (changedType) // what only the old one had
                for (const auto &property : properties)
                    if (!property.IsFor(logic) && std::none_of(properties.begin(), properties.end(), [&](const auto &other) {
                            return other.name == property.name && other.IsFor(logic);
                        })) own.erase(property.name);
            const auto put = [&](const std::string &key, int value) { Put(own, key.c_str(), value, 0); };
            for (const auto &property : properties) {
                if (!property.IsFor(logic)) continue;
                if (property.text) {
                    const auto &kept = object.m_hSource ? object.m_hSource->object.name : std::string();
                    result.name = kept;
                    if (const std::string text = object.GetName(); text != old.GetName()) Put(own, property.name.c_str(), text, std::string());
                    continue;
                }
                if (!property.numbers.empty()) {
                    for (size_t i = 0; i < property.fields.size(); ++i)
                        if (const int value = GetField(object, property.fields[i]); value != GetField(old, property.fields[i]))
                            PutSetting(own[property.name], property.numbers[i], value);
                    continue;
                }
                if (const int shown = property.GetShownBits()) {
                    const auto &source = object.m_hSource ? object.m_hSource->object : engine::map::Object{};
                    int number = GetField(object, property.fields[0]) & ~shown;
                    if (property.mirror) result.flipX = source.flipX, number |= object.GetDrawFlags() & Flag_dr_Mirror ? property.mirror : 0;
                    if (property.invert) result.flipY = source.flipY, number |= object.GetDrawFlags() & Flag_dr_Invert ? property.invert : 0;
                    if (property.layer) {
                        result.z = source.z;
                        number |= std::clamp(object.GetParam(Param_LocationZ), 0, property.layers - 1) * property.layer;
                    }
                    if (number != Number(Find(own, property.name.c_str()))) put(property.name, number);
                    continue;
                }
                if (property.reference && property.list) {
                    StoreReferences(own, property, object, ids);
                    continue;
                }
                bool same = !changedType || property.types.empty();
                for (const auto &field : property.fields) same = same && GetField(object, field) == GetField(old, field);
                if (property.reference) {
                    int id = GetField(object, property.fields[0]);
                    if (id && !ids.contains(id)) id = 0;
                    if (id != Number(Find(own, property.name.c_str()))) put(property.name, id);
                    continue;
                }
                if (!property.list && !object.m_hSource && !property.optional) { // the game's own objects say it also when it's 0
                    own[property.name] = ToSaved(property, GetField(object, property.fields[0]));
                    continue;
                }
                if (same && !(property.list && changedType)) continue;
                if (!property.list) {
                    put(property.name, ToSaved(property, GetField(object, property.fields[0])));
                    continue;
                }
                std::vector<int> values;
                for (const auto &field : property.fields) values.push_back(GetField(object, field));
                size_t length = values.size();
                while (length && !values[length - 1]) --length;
                const auto usual = listLengths.find({object.GetLogic(), property.name});
                if (usual != listLengths.end()) length = std::max(length, usual->second);
                else if (const auto *before = changedType ? nullptr : Find(own, property.name.c_str()))
                    length = std::max(length, before->size());
                // What didn't fit in the fields stays.
                if (const auto *before = changedType ? nullptr : Find(own, property.name.c_str()); before && before->is_array())
                    for (size_t i = values.size(); i < before->size(); ++i) values.push_back(Number(&(*before)[i]));
                values.resize(length);
                if (values.empty()) own.erase(property.name);
                else own[property.name] = values;
            }
            // After the others, because the bit is in one of them.
            for (const auto &property : properties)
                if (property.reference && property.flag) {
                    const int bits = Number(Find(own, property.flagProperty.c_str()));
                    const int wanted = own.contains(property.name) ? bits | property.flag : bits & ~property.flag;
                    if (wanted != bits) put(property.flagProperty, wanted);
                }
            for (const auto &field : NumberFields())
                // New objects have -1 in "i", which means nothing to games with properties of their own.
                if (!PropertyOfField(field, logic) && (properties.empty() || object.m_hSource || field != "i") && GetField(object, field) != GetField(old, field))
                    put(field, GetField(object, field));
            for (int i = 0; i < 6; ++i)
                if (const auto r = GetRect(object, i); r != GetRect(old, i))
                    Put(own, RectNames[i], Json{r.x1, r.y1, r.x2, r.y2}, Json{0, 0, 0, 0});
            return result;
        }
    };

}

void WWD::SetObjectProperties(std::function<std::vector<ObjectProperty>(GAME)> getter) {
    objectProperties = std::move(getter);
}

void WWD::SetImagePrefix(std::function<std::string(GAME)> getter) {
    imagePrefixes = std::move(getter);
}

void WWD::SetRoomLinks(std::function<RoomLinks(GAME)> getter) {
    roomLinks = std::move(getter);
}

void WWD::SetLevelRules(std::function<LevelSets::Rules(GAME)> getter) {
    levelRules = std::move(getter);
}

WWD::Parser *WWD::LoadJsonMap(const std::string &text, const char *path, CustomMetaSerializer *serializer, int room) {
    try {
        return JsonMap::Open(MapFile::Read(text, 0), room, path, serializer, text.find("\r\n") != std::string::npos);
    } catch (const JsonMapError &) {
        throw;
    } catch (const std::exception &error) {
        throw JsonMapError(GetReason(text), error.what());
    }
}

const WWD::JsonMapInfo *WWD::GetJsonMapInfo(Parser &parser) {
    const auto *map = dynamic_cast<JsonMap *>(parser.GetFormat());
    return map ? &map->info : nullptr;
}

std::optional<engine::map::Object> WWD::GetMapObject(Parser &parser, Object &object) {
    auto *map = dynamic_cast<JsonMap *>(parser.GetFormat());
    if (!map) return {};
    return map->GetObject(parser, object);
}

bool WWD::SetMapObject(Parser &parser, Object &object, const engine::map::Object &changed) {
    auto *map = dynamic_cast<JsonMap *>(parser.GetFormat());
    return map && map->SetObject(parser, object, changed);
}

std::vector<WWD::KnownProperty> WWD::GetKnownProperties(Parser &parser, const std::string &type) {
    const auto *map = dynamic_cast<JsonMap *>(parser.GetFormat());
    return map ? map->GetKnown(type) : std::vector<KnownProperty>{};
}

std::set<std::string> WWD::GetUsedObjectKeys(Parser &parser, const std::string &type) {
    const auto *map = dynamic_cast<JsonMap *>(parser.GetFormat());
    return map ? map->GetUsedKeys(type) : std::set<std::string>{};
}
