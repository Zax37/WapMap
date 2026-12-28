#include "jsonMap.h"
#include "third_party/json.hpp"
#include <algorithm>
#include <cmath>
#include <climits>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>

using Json = nlohmann::ordered_json;

struct WWD::JsonSource {
    Json json;
    int index = 0; // of a layer in its room
};

namespace {
    constexpr int Version = 2;
    constexpr int EmptyTile = -1, FillTile = -2;
    constexpr int MaxTiles = 16 * 1024 * 1024;

    std::function<std::vector<WWD::ObjectProperty>(WWD::GAME)> objectProperties;

    [[noreturn]] void Fail(const std::string &what) { throw std::runtime_error("Map: " + what); }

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

    std::string Text(const Json *json) { return json && json->is_string() ? json->get<std::string>() : ""; }

    bool Bool(const Json *json) { return json && json->is_boolean() && json->get<bool>(); }

    // One number stands for both.
    std::pair<double, double> Pair(const Json *json, double usual) {
        if (json && json->is_number()) return {json->get<double>(), json->get<double>()};
        if (json && json->is_array() && json->size() == 2 && (*json)[0].is_number() && (*json)[1].is_number())
            return {(*json)[0].get<double>(), (*json)[1].get<double>()};
        return {usual, usual};
    }

    // Sets a key, or removes it when it only says the usual thing.
    template <class T>
    void Put(Json &json, const char *key, const T &value, const T &usual) {
        if (value == usual) json.erase(key);
        else json[key] = value;
    }

    // New keys go to their usual places. Unknown ones stay behind the others.
    void Arrange(Json &json, std::initializer_list<const char *> order) {
        Json result = Json::object();
        for (const char *key : order)
            if (const auto found = json.find(key); found != json.end()) result[key] = std::move(*found);
        for (auto &[key, value] : json.items())
            if (!result.contains(key)) result[key] = std::move(value);
        json = std::move(result);
    }

    // Rows of numbers and short values take one line, so that a change of a tile or an object is a change of one line.
    void Print(std::string &out, const Json &json, int depth) {
        constexpr size_t LineWidth = 160;
        const auto text = json.dump();
        const bool numbers = json.is_array() &&
                             std::all_of(json.begin(), json.end(), [](const Json &item) { return item.is_number(); });
        if (json.is_primitive() || json.empty() || numbers || (depth > 0 && text.size() <= LineWidth)) {
            out += text;
            return;
        }
        const bool list = json.is_array();
        const std::string indent((depth + 1) * 2, ' ');
        out += list ? "[\n" : "{\n";
        size_t left = json.size();
        for (const auto &[key, value] : json.items()) {
            out += indent;
            if (!list) out += Json(key).dump() + ": ";
            Print(out, value, depth + 1);
            out += --left ? ",\n" : "\n";
        }
        out += std::string(depth * 2, ' ') + (list ? ']' : '}');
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

    Attribute ReadAttribute(const Json *tile, int width, int height) {
        if (const auto *size = tile ? Find(*tile, "size") : nullptr) {
            const auto [w, h] = Pair(size, 0);
            if (w > 0 && h > 0 && w <= 1024 && h <= 1024) width = ToInt(w), height = ToInt(h);
        }
        const auto *collision = tile ? Find(*tile, "collision") : nullptr;
        if (collision && collision->is_object()) {
            if (const auto *r = Find(*collision, "rectangle"); r && r->is_array() && r->size() == 4)
                return std::make_unique<WWD::DoubleTileAttrib>(
                    width, height, ToAttribute(Number(Find(*collision, "inside"))),
                    ToAttribute(Number(Find(*collision, "outside"))),
                    WWD::Rect(Number(&(*r)[0]), Number(&(*r)[1]), Number(&(*r)[2]), Number(&(*r)[3])));
            if (const auto *rows = Find(*collision, "mask"); rows && rows->is_array()) {
                auto mask = std::make_unique<WWD::MaskTileAttrib>(width, height);
                for (int y = 0; y < height && y < static_cast<int>(rows->size()); ++y) {
                    const auto &row = (*rows)[y];
                    for (int x = 0; row.is_array() && x < width && x < static_cast<int>(row.size()); ++x)
                        mask->setArea(x, y, x, y, ToAttribute(Number(&row[x])));
                }
                return mask;
            }
        }
        return std::make_unique<WWD::SingleTileAttrib>(width, height, ToAttribute(Number(collision)));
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

    void WriteAttribute(Json &tile, WWD::TileAttrib &attribute, int width, int height) {
        tile.erase("collision");
        tile.erase("size");
        if (IsClear(attribute)) return;
        if (attribute.getWidth() != width || attribute.getHeight() != height)
            tile["size"] = {attribute.getWidth(), attribute.getHeight()};
        if (attribute.getType() == WWD::AttribType_Single) {
            tile["collision"] = int(static_cast<WWD::SingleTileAttrib &>(attribute).getAttrib());
        } else if (attribute.getType() == WWD::AttribType_Double) {
            auto &both = static_cast<WWD::DoubleTileAttrib &>(attribute);
            const auto mask = both.getMask();
            Json shape = {{"rectangle", {mask.x1, mask.y1, mask.x2, mask.y2}}};
            if (both.getInsideAttrib()) shape["inside"] = int(both.getInsideAttrib());
            if (both.getOutsideAttrib()) shape["outside"] = int(both.getOutsideAttrib());
            tile["collision"] = std::move(shape);
        } else {
            const auto *data = static_cast<WWD::MaskTileAttrib &>(attribute).getData();
            Json rows = Json::array();
            for (int y = 0; y < attribute.getHeight(); ++y) {
                Json row = Json::array();
                for (int x = 0; x < attribute.getWidth(); ++x) row.push_back(int(*data++));
                rows.push_back(std::move(row));
            }
            tile["collision"]["mask"] = std::move(rows);
        }
        Arrange(tile, {"size", "collision"});
    }

    std::pair<int, int> TileSize(const Json &layer) {
        const auto [width, height] = Pair(Find(layer, "tileSize"), 0);
        return {ToInt(width), ToInt(height)};
    }
}

namespace WWD {
    class JsonMap : public MapFormat {
    public:
        JsonMapInfo info;

        JsonMap(Json json, int room) : doc(std::move(json)) {
            const auto *format = Find(doc, "format");
            const auto name = Text(format);
            if (name != "map" && !name.ends_with("-map")) Fail("this is not a map");
            const int version = Number(Find(doc, "version"));
            if (version > Version) Fail("the file was made by a newer version of the program");
            if (version != Version) Fail("unknown version");
            if (const auto *rooms = Find(doc, "rooms")) {
                if (!rooms->is_array() || rooms->empty()) Fail("rooms: expected a list");
                this->room = std::clamp(room, 0, static_cast<int>(rooms->size()) - 1);
            }
            FindTileSize();
            NumberTiles();
        }

        std::vector<Room> GetRooms() const override {
            std::vector<Room> result;
            if (room < 0) return result;
            for (const auto &each : doc["rooms"]) {
                Room info{Text(Find(each, "name"))};
                std::set<std::string> logics;
                const auto *layers = Find(each, "layers");
                if (layers && layers->is_array())
                    for (const auto &layer : *layers) {
                        if (Bool(Find(layer, "main")) || layers->size() == 1) {
                            const auto *rows = HasTiles(layer) ? Find(layer, "tiles") : nullptr;
                            if (rows && rows->is_array() && !rows->empty()) {
                                info.width = static_cast<int>((*rows)[0].size());
                                info.height = static_cast<int>(rows->size());
                            } else std::tie(info.width, info.height) = EmptySize(layer);
                        }
                        if (const auto *objects = Find(layer, "objects"); objects && objects->is_array())
                            for (const auto &object : *objects) logics.insert(Text(Find(object, "type")));
                    }
                info.logics.assign(logics.begin(), logics.end());
                result.push_back(std::move(info));
            }
            return result;
        }

        std::string RoomName() const { return Text(Find(doc["rooms"][room], "name")); }

        int GetRoom() const override { return std::max(room, 0); }

        Parser *OpenRoom(Parser &parser, int next, CustomMetaSerializer *serializer) override {
            Store(parser);
            return Open(doc, next, parser.GetFilePath(), serializer);
        }

        std::string Write(Parser &parser) override {
            Store(parser);
            std::string text;
            Print(text, doc, 0);
            return text + '\n';
        }

        static Parser *Open(Json json, int room, const char *path, CustomMetaSerializer *serializer) {
            auto format = std::make_unique<JsonMap>(std::move(json), room);
            auto parser = std::make_unique<Parser>(path, serializer);
            format->Read(*parser);
            parser->m_hFormat = std::move(format);
            return parser.release();
        }

    private:
        Json doc;
        int room = -1; // in "rooms", -1 when the layers are in the map itself
        int tileWidth = 64, tileHeight = 64; // of the main layer
        std::vector<ObjectProperty> properties;
        std::map<std::pair<std::string, std::string>, size_t> listLengths; // by type and property

        Json &CurrentRoom() { return room < 0 ? doc : doc["rooms"][room]; }

        template <class F>
        void ForEachLayer(F &&f) const {
            const auto visit = [&](const Json &holder) {
                const auto *layers = Find(holder, "layers");
                if (!layers || !layers->is_array()) return;
                for (const auto &layer : *layers) f(layer);
            };
            visit(doc);
            if (room >= 0)
                for (const auto &each : doc["rooms"]) visit(each);
        }

        static bool HasTiles(const Json &layer) {
            const auto *type = Find(layer, "type");
            return !type || *type == "tiles";
        }

        void FindTileSize() {
            bool found = false, foundMain = false;
            ForEachLayer([&](const Json &layer) {
                if (!HasTiles(layer) || (found && !Bool(Find(layer, "main")))) return;
                const auto [width, height] = TileSize(layer);
                if (width <= 0 || height <= 0 || width > 1024 || height > 1024) Fail("tileSize: missing or wrong");
                if (found && foundMain) return; // the first main layer decides, like in the engine
                tileWidth = width, tileHeight = height;
                found = true;
                foundMain = Bool(Find(layer, "main"));
            });
        }

        // All sets of a layer are one set of the parser.
        void NumberTiles() {
            ForEachLayer([&](const Json &layer) {
                const auto *sets = Find(layer, "tileSets");
                if (sets && sets->is_array() && sets->size() > info.numbers.sets.size()) {
                    info.numbers.sets.clear();
                    for (const auto &set : *sets) info.numbers.sets.push_back(Text(&set));
                }
            });
            info.numbers.stride = 32768 / std::max<int>(1, info.numbers.sets.size());
            const auto check = [&](int number) {
                if (number >= 0 && ((number & 0xFFFF) >= info.numbers.stride ||
                                    (number >> 16) >= std::max<int>(1, info.numbers.sets.size())))
                    Fail("there are too many tiles for this editor");
                return number;
            };
            ForEachLayer([&](const Json &layer) {
                const auto *rows = Find(layer, "tiles");
                if (!rows || !rows->is_array()) return;
                for (const auto &row : *rows) {
                    if (!row.is_array()) Fail("tiles: expected rows of numbers");
                    for (const auto &tile : row) {
                        if (!tile.is_number_integer() || tile.get<std::int64_t>() < FillTile ||
                            tile.get<std::int64_t>() > INT_MAX) Fail("tiles: unknown tile");
                        check(tile.get<int>());
                    }
                }
            });
            ForEachTile([&](int number, const Json &tile) {
                const auto *picture = Find(tile, "picture");
                const bool flipX = Bool(Find(tile, "flipX")), flipY = Bool(Find(tile, "flipY"));
                check(number);
                if (!picture && !flipX && !flipY) return;
                const int shown = check(Number(picture, number));
                info.pictures.push_back({info.numbers.ToId(number), shown < 0 ? -1 : info.numbers.ToId(shown), flipX, flipY});
            });
            if (const auto *resources = Find(doc, "resources")) info.resources = resources->dump();
        }

        template <class F>
        void ForEachTile(F &&f) const {
            const auto *tiles = Find(doc, "tiles");
            if (!tiles) return;
            if (!tiles->is_object()) Fail("tiles: expected an object");
            for (const auto &[key, tile] : tiles->items()) {
                if (key.empty() || key.size() > 9 || key.find_first_not_of("0123456789") != key.npos)
                    Fail("tiles: \"" + key + "\" is not a tile number");
                f(std::stoi(key), tile);
            }
        }

        // --- Reading

        struct LayerFields {
            std::string name;
            int flags = 0, z = 0, moveX = 100, moveY = 100, offsetX = 0, offsetY = 0, tileWidth = 0, tileHeight = 0, fill = 0;
        };

        LayerFields ReadFields(const Json &layer) const {
            LayerFields f;
            f.name = Text(Find(layer, "name"));
            if (Bool(Find(layer, "hidden"))) f.flags |= Flag_p_NoDraw;
            if (Bool(Find(layer, "wrapX"))) f.flags |= Flag_p_XWrapping;
            if (Bool(Find(layer, "wrapY"))) f.flags |= Flag_p_YWrapping;
            f.z = Number(Find(layer, "z"));
            const auto [moveX, moveY] = Pair(Find(layer, "parallax"), 1);
            f.moveX = ToInt(std::round(moveX * 100));
            f.moveY = ToInt(std::round(moveY * 100));
            const auto [offsetX, offsetY] = Pair(Find(layer, "offset"), 0);
            f.offsetX = ToInt(offsetX);
            f.offsetY = ToInt(offsetY);
            std::tie(f.tileWidth, f.tileHeight) = HasTiles(layer) ? TileSize(layer) : std::pair(tileWidth, tileHeight);
            f.fill = std::clamp(Number(Find(layer, "fill")), 0, 255);
            return f;
        }

        // A layer without tiles can say in its properties how many of them it would have.
        static std::pair<int, int> EmptySize(const Json &layer) {
            const auto *more = Find(layer, "properties");
            const auto [width, height] = Pair(more ? Find(*more, "size") : nullptr, 0);
            return {ToInt(width), ToInt(height)};
        }

        void Read(Parser &parser) {
            memset(&parser.m_Header, 0, sizeof(WWDHeader));
            parser.m_Header.size = sizeof(WWDHeader);
            parser.m_Header.m_iFlags = Flag_w_UseZCoords | Flag_w_Compress;
            parser.m_strMapName = Text(Find(doc, "name"));
            parser.m_strAuthor = Text(Find(doc, "author"));
            parser.m_strDate = Text(Find(doc, "date"));
            if (const auto *resources = Find(doc, "resources")) {
                parser.m_strTilesPath = Text(Find(*resources, "tiles"));
                parser.m_strPalPath = Text(Find(*resources, "palette"));
            }
            if (const auto *start = Find(doc, "start"); start && StartsHere(*start)) {
                parser.m_Header.m_iStartX = Number(Find(*start, "x"));
                parser.m_Header.m_iStartY = Number(Find(*start, "y"));
            }
            parser.m_iBaseLevel = 0;
            parser.m_iGame = Game_Unknown;
            if (!parser.m_strTilesPath.empty()) parser.m_iGame = DetectGameByTilesPath(parser.m_strTilesPath, parser.m_iBaseLevel);
            if (const auto game = FindGame(Text(Find(doc, "game"))); game != Game_Unknown) parser.m_iGame = game;
            if (objectProperties) properties = objectProperties(parser.m_iGame);

            int nextId = 1;
            ForEachLayer([&](const Json &layer) {
                const auto *objects = Find(layer, "objects");
                if (!objects || !objects->is_array()) return;
                for (const auto &object : *objects) {
                    if (const int id = Number(Find(object, "id")); id >= nextId && id < INT_MAX) nextId = id + 1;
                    const auto *own = Find(object, "properties");
                    if (!own) continue;
                    for (const auto &property : properties)
                        if (const auto *list = property.list ? Find(*own, property.name.c_str()) : nullptr) {
                            auto &length = listLengths[{Text(Find(object, "type")), property.name}];
                            length = std::max(length, list->size());
                        }
                }
            });

            const auto *layers = Find(CurrentRoom(), "layers");
            if (!layers || !layers->is_array()) Fail("layers: expected a list");
            for (int i = 0; i < static_cast<int>(layers->size()); ++i) {
                const auto &layer = (*layers)[i];
                if (Text(Find(layer, "type")) == "picture") continue;
                auto *plane = ReadLayer(layer, i);
                plane->m_iFirstFreeID = nextId;
                parser.m_hPlanes.push_back(plane);
                if (Bool(Find(layer, "main")) || layers->size() == 1) {
                    if (parser.mainPlane) Fail("only one layer can be the main one");
                    plane->m_Header.m_iFlags |= Flag_p_MainPlane;
                    parser.mainPlane = plane;
                }
            }
            if (!parser.mainPlane) Fail("there is no main layer");

            int count = 0;
            ForEachTile([&](int number, const Json &) { count = std::max(count, info.numbers.ToId(number) + 1); });
            parser.m_hTileAttribs.resize(count);
            for (auto &attribute : parser.m_hTileAttribs)
                attribute = new SingleTileAttrib(tileWidth, tileHeight, Attrib_Clear);
            ForEachTile([&](int number, const Json &tile) {
                auto &attribute = parser.m_hTileAttribs[info.numbers.ToId(number)];
                delete attribute;
                attribute = ReadAttribute(&tile, tileWidth, tileHeight).release();
            });

            if (auto *serializer = parser.hMetaSerializer)
                if (const auto *editor = Find(doc, "editor"))
                    if (const auto *own = room < 0 ? editor : EditorOfRoom(*editor)) serializer->SetEditorData(own->dump());
        }

        const Json *EditorOfRoom(const Json &editor) const {
            const auto *rooms = Find(editor, "rooms");
            return rooms ? Find(*rooms, RoomName().c_str()) : nullptr;
        }

        bool StartsHere(const Json &start) const {
            const auto *name = Find(start, "room");
            return room < 0 || (name ? Text(name) == RoomName() : room == 0);
        }

        Plane *ReadLayer(const Json &layer, int index) {
            auto plane = std::unique_ptr<Plane, void (*)(Plane *)>(new Plane(), [](Plane *p) { delete p; });
            const auto fields = ReadFields(layer);
            auto &header = plane->m_Header;
            plane->rowOffsets = nullptr;
            plane->m_hObjDeletionCB = nullptr;
            plane->m_strName = fields.name;
            header.m_iFlags = fields.flags;
            header.m_iZCoord = fields.z;
            header.m_iMoveX = fields.moveX;
            header.m_iMoveY = fields.moveY;
            header.m_iOffsetX = fields.offsetX;
            header.m_iOffsetY = fields.offsetY;
            header.m_iFillColor = fields.fill;

            const auto *rows = HasTiles(layer) ? Find(layer, "tiles") : nullptr;
            if (HasTiles(layer) && (!rows || rows->empty() || (*rows)[0].empty())) Fail("tiles: missing");
            std::int64_t width, height;
            if (rows) {
                width = (*rows)[0].size();
                height = rows->size();
            } else {
                std::tie(width, height) = EmptySize(layer);
                if (width <= 0 || height <= 0) { // enough for its objects
                    width = height = 1;
                    if (const auto *objects = Find(layer, "objects"); objects && objects->is_array())
                        for (const auto &object : *objects) {
                            width = std::max<std::int64_t>(width, Number(Find(object, "x")) / tileWidth + 1);
                            height = std::max<std::int64_t>(height, Number(Find(object, "y")) / tileHeight + 1);
                        }
                }
            }
            if (width * height > MaxTiles || width > MaxTiles || height > MaxTiles) Fail("a layer is too big");
            header.m_iW = static_cast<int>(width);
            header.m_iH = static_cast<int>(height);
            plane->SetTileWidth(fields.tileWidth);
            plane->SetTileHeight(fields.tileHeight);
            plane->m_hTiles = new Tile[width * height];
            plane->rowOffsets = new unsigned[height];
            for (int y = 0; y < height; ++y) plane->rowOffsets[y] = header.m_iW * y;
            if (rows)
                for (int y = 0; y < height; ++y) {
                    const auto &row = (*rows)[y];
                    if (row.size() != static_cast<size_t>(width)) Fail("tiles: rows differ in length");
                    for (int x = 0; x < width; ++x) {
                        auto &tile = plane->m_hTiles[y * width + x];
                        const int number = row[x].get<int>();
                        if (number == FillTile) tile.SetFilled();
                        else if (number != EmptyTile) tile.SetID(static_cast<short>(info.numbers.ToId(number)));
                    }
                }
            // The parser knows one set, see NumberTiles. The editor has names in upper case.
            std::string set = info.numbers.sets.empty() ? "TILES" : info.numbers.sets.front();
            for (char &c : set) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
            plane->AddImageSet(set.c_str());

            if (const auto *objects = Find(layer, "objects")) {
                if (!objects->is_array()) Fail("objects: expected a list");
                for (const auto &json : *objects) {
                    if (!json.is_object()) Fail("objects: expected an object");
                    auto *object = new Object();
                    plane->m_vObjects.push_back(object);
                    ReadObject(json, *object);
                    object->m_hSource = std::make_shared<const JsonSource>(JsonSource{json});
                }
            }

            auto source = std::make_shared<JsonSource>(JsonSource{Json::object(), index});
            for (const auto &[key, value] : layer.items())
                if (key != "tiles" && key != "objects") source->json[key] = value;
            plane->m_hSource = std::move(source);
            return plane.release();
        }

        const ObjectProperty *PropertyOfField(const std::string &field) const {
            for (const auto &property : properties)
                if (std::find(property.fields.begin(), property.fields.end(), field) != property.fields.end())
                    return &property;
            return nullptr;
        }

        void ReadObject(const Json &json, Object &object) const {
            object.SetParam(Param_ID, Number(Find(json, "id")));
            object.SetParam(Param_LocationX, Number(Find(json, "x")));
            object.SetParam(Param_LocationY, Number(Find(json, "y")));
            object.SetParam(Param_LocationZ, Number(Find(json, "z")));
            object.SetLogic(Text(Find(json, "type")).c_str());
            object.SetName(Text(Find(json, "name")).c_str());
            object.SetImageSet(Text(Find(json, "image")).c_str());
            object.SetAnim(Text(Find(json, "animation")).c_str());
            object.SetDrawFlags(static_cast<OBJ_DRAW_FLAGS>((Bool(Find(json, "hidden")) ? Flag_dr_NoDraw : 0) |
                                                            (Bool(Find(json, "flipX")) ? Flag_dr_Mirror : 0) |
                                                            (Bool(Find(json, "flipY")) ? Flag_dr_Invert : 0)));
            const auto *own = Find(json, "properties");
            if (!own) return;
            for (const auto &property : properties) {
                const auto *value = Find(*own, property.name.c_str());
                if (!value) continue;
                for (size_t i = 0; i < property.fields.size(); ++i)
                    SetField(object, property.fields[i],
                             !value->is_array() ? Number(i ? nullptr : value) : Number(i < value->size() ? &(*value)[i] : nullptr));
            }
            for (const auto &field : NumberFields())
                if (!PropertyOfField(field))
                    if (const auto *value = Find(*own, field.c_str())) SetField(object, field, Number(value));
            for (int i = 0; i < 6; ++i)
                if (const auto *r = Find(*own, RectNames[i]); r && r->is_array() && r->size() == 4)
                    SetRect(object, i, Rect(Number(&(*r)[0]), Number(&(*r)[1]), Number(&(*r)[2]), Number(&(*r)[3])));
        }

        // --- Writing

        void Store(Parser &parser) {
            const auto keys = doc.size();
            const auto text = [&](Json &json, const char *key, const std::string &value) {
                if (value != Text(Find(json, key))) Put(json, key, value, std::string());
            };
            text(doc, "name", parser.m_strMapName);
            text(doc, "author", parser.m_strAuthor);
            if (doc.contains("date")) text(doc, "date", parser.m_strDate);
            if (doc.contains("resources") || !parser.m_strTilesPath.empty() || !parser.m_strPalPath.empty()) {
                text(doc["resources"], "tiles", parser.m_strTilesPath);
                text(doc["resources"], "palette", parser.m_strPalPath);
            }
            StoreStart(parser);
            StoreTiles(parser);

            std::set<int> ids;
            for (auto *plane : parser.m_hPlanes)
                for (auto *object : plane->m_vObjects) ids.insert(object->GetParam(Param_ID));

            auto &layers = CurrentRoom()["layers"];
            Json result = Json::array();
            std::vector<bool> written(layers.size());
            // Pictures aren't planes, they stay in front of the layers they were in front of.
            const auto writePictures = [&](size_t end) {
                for (size_t i = 0; i < end; ++i)
                    if (!written[i] && Text(Find(layers[i], "type")) == "picture") {
                        written[i] = true;
                        result.push_back(layers[i]);
                    }
            };
            for (auto *plane : parser.m_hPlanes) {
                if (plane->m_hSource) writePictures(plane->m_hSource->index);
                result.push_back(WriteLayer(*plane, parser, ids));
            }
            writePictures(layers.size());
            layers = std::move(result);

            if (auto *serializer = parser.hMetaSerializer) StoreEditorData(serializer->GetEditorData());
            if (doc.size() > keys)
                Arrange(doc, {"format", "version", "game", "name", "author", "date", "start", "resources", "properties",
                              "tiles", "layers", "rooms", "editor", "wwd"});
        }

        void StoreStart(Parser &parser) {
            const int x = parser.m_Header.m_iStartX, y = parser.m_Header.m_iStartY;
            const auto *start = Find(doc, "start");
            const bool here = start && StartsHere(*start);
            if (here ? x == Number(Find(*start, "x")) && y == Number(Find(*start, "y")) : !x && !y) return;
            Json place = {{"x", x}, {"y", y}};
            if (room >= 0) place["room"] = RoomName();
            doc["start"] = std::move(place);
        }

        void StoreEditorData(const std::string &text) {
            const Json data = text.empty() ? Json::object() : Json::parse(text);
            const bool had = doc.contains("editor");
            if (data.empty() && !had) return;
            const auto merge = [&](Json &into) {
                if (!into.is_object()) into = Json::object();
                for (const char *key : {"guides", "places"}) {
                    if (const auto *value = Find(data, key)) into[key] = *value;
                    else into.erase(key);
                }
            };
            auto &editor = doc["editor"];
            if (room < 0) {
                merge(editor);
            } else if (!data.empty() || EditorOfRoom(editor)) {
                const auto name = RoomName();
                merge(editor["rooms"][name]);
                if (editor["rooms"][name].empty()) editor["rooms"].erase(name);
                if (editor["rooms"].empty()) editor.erase("rooms");
            }
            if (editor.empty()) doc.erase("editor");
        }

        void StoreTiles(Parser &parser) {
            Json before = doc.contains("tiles") ? doc["tiles"] : Json::object();
            std::map<int, Json> changed;
            for (int id = 0; id < static_cast<int>(parser.m_hTileAttribs.size()); ++id) {
                auto *attribute = parser.m_hTileAttribs[id];
                if (!attribute) continue;
                const int number = info.numbers.ToNumber(id);
                const auto key = std::to_string(number);
                const auto *source = Find(before, key.c_str());
                if (!source && IsClear(*attribute)) continue;
                if (Same(*ReadAttribute(source, tileWidth, tileHeight), *attribute)) continue;
                Json tile = source ? *source : Json::object();
                WriteAttribute(tile, *attribute, tileWidth, tileHeight);
                changed[number] = std::move(tile);
            }
            if (changed.empty()) return;
            for (auto &[key, tile] : before.items()) changed.try_emplace(std::stoi(key), std::move(tile));
            Json tiles = Json::object();
            for (auto &[number, tile] : changed)
                if (!tile.empty()) tiles[std::to_string(number)] = std::move(tile);
            if (tiles.empty()) doc.erase("tiles");
            else doc["tiles"] = std::move(tiles);
        }

        Json WriteLayer(Plane &plane, Parser &parser, const std::set<int> &ids) {
            Json layer = plane.m_hSource ? plane.m_hSource->json : Json{{"type", "tiles"}, {"tileSize", {0, 0}}};
            const auto old = ReadFields(layer);
            const auto &header = plane.m_Header;
            if (plane.m_strName != old.name) Put(layer, "name", plane.m_strName, std::string());
            const auto flag = [&](const char *key, int bit, bool before) {
                if (bool(header.m_iFlags & bit) != before) Put(layer, key, bool(header.m_iFlags & bit), false);
            };
            flag("hidden", Flag_p_NoDraw, old.flags & Flag_p_NoDraw);
            flag("wrapX", Flag_p_XWrapping, old.flags & Flag_p_XWrapping);
            flag("wrapY", Flag_p_YWrapping, old.flags & Flag_p_YWrapping);
            // The only layer is the main one also without saying it.
            const bool main = &plane == parser.mainPlane;
            if (main != Bool(Find(layer, "main")) && !(main && plane.m_hSource && parser.m_hPlanes.size() == 1))
                Put(layer, "main", main, false);
            if (header.m_iZCoord != old.z) Put(layer, "z", header.m_iZCoord, 0);
            if (header.m_iMoveX != old.moveX || header.m_iMoveY != old.moveY)
                Put(layer, "parallax", Json{Percent(header.m_iMoveX), Percent(header.m_iMoveY)}, Json{1, 1});
            if (header.m_iOffsetX != old.offsetX || header.m_iOffsetY != old.offsetY)
                Put(layer, "offset", Json{header.m_iOffsetX, header.m_iOffsetY}, Json{0, 0});

            const int count = header.m_iW * header.m_iH;
            bool tiles = HasTiles(layer);
            if (!tiles) { // tiles were put on a layer that had none
                tiles = std::any_of(plane.m_hTiles, plane.m_hTiles + count, [](Tile &tile) { return !tile.IsInvisible(); });
                if (tiles) {
                    layer.erase("type");
                    layer["type"] = "tiles";
                    if (layer.contains("properties")) {
                        layer["properties"].erase("size");
                        if (layer["properties"].empty()) layer.erase("properties");
                    }
                } else if (const auto size = EmptySize(layer); size.first > 0 && size != std::pair(header.m_iW, header.m_iH)) {
                    layer["properties"]["size"] = {header.m_iW, header.m_iH};
                }
            }
            if (tiles) {
                if (header.m_iTileW != old.tileWidth || header.m_iTileH != old.tileHeight || !layer.contains("tileSize"))
                    layer["tileSize"] = {header.m_iTileW, header.m_iTileH};
                if (!layer.contains("tileSets") && !info.numbers.sets.empty()) layer["tileSets"] = info.numbers.sets;
                if (header.m_iFillColor != old.fill) Put(layer, "fill", header.m_iFillColor, 0);
                Json rows = Json::array();
                for (int y = 0; y < header.m_iH; ++y) {
                    std::vector<int> row(header.m_iW);
                    for (int x = 0; x < header.m_iW; ++x) {
                        auto &tile = plane.m_hTiles[y * header.m_iW + x];
                        row[x] = tile.IsInvisible() ? EmptyTile : tile.IsFilled() ? FillTile : info.numbers.ToNumber(tile.GetID());
                    }
                    rows.push_back(std::move(row));
                }
                layer["tiles"] = std::move(rows);
            }
            if (!plane.m_vObjects.empty()) {
                Json objects = Json::array();
                for (auto *object : plane.m_vObjects) objects.push_back(WriteObject(*object, ids));
                layer["objects"] = std::move(objects);
            }
            Arrange(layer, {"type", "name", "main", "hidden", "wrapX", "wrapY", "z", "parallax", "offset", "scale",
                              "opacity", "image", "properties", "wwd", "tileSize", "tileSets", "fill", "tiles", "objects"});
            return layer;
        }

        static Json Percent(int value) { return value % 100 ? Json(value / 100.0) : Json(value / 100); }

        Json WriteObject(Object &object, const std::set<int> &ids) {
            Json json = object.m_hSource ? object.m_hSource->json : Json::object();
            Object old;
            ReadObject(json, old);
            const auto keys = json.size();
            const auto number = [&](const char *key, OBJ_PARAMS param, bool always) {
                const int value = object.GetParam(param);
                if (value == old.GetParam(param) && (!always || json.contains(key))) return;
                if (value || always) json[key] = value;
                else json.erase(key);
            };
            number("id", Param_ID, true);
            const auto text = [&](const char *key, const char *value, const char *before, bool always) {
                if (!strcmp(value, before) && (!always || json.contains(key))) return;
                if (*value || always) json[key] = value;
                else json.erase(key);
            };
            text("type", object.GetLogic(), old.GetLogic(), true);
            text("name", object.GetName(), old.GetName(), false);
            number("x", Param_LocationX, true);
            number("y", Param_LocationY, true);
            number("z", Param_LocationZ, false);
            text("image", object.GetImageSet(), old.GetImageSet(), false);
            text("animation", object.GetAnim(), old.GetAnim(), false);
            const auto flag = [&](const char *key, int bit) {
                const bool value = object.GetDrawFlags() & bit;
                if (value != bool(old.GetDrawFlags() & bit)) Put(json, key, value, false);
            };
            flag("flipX", Flag_dr_Mirror);
            flag("flipY", Flag_dr_Invert);
            flag("hidden", Flag_dr_NoDraw);

            const bool changedType = strcmp(object.GetLogic(), old.GetLogic()) != 0;
            Json own = json.contains("properties") ? json["properties"] : Json::object();
            const auto put = [&](const std::string &key, int value) { Put(own, key.c_str(), value, 0); };
            for (const auto &property : properties) {
                bool same = true;
                for (const auto &field : property.fields) same = same && GetField(object, field) == GetField(old, field);
                if (property.reference) {
                    int id = GetField(object, property.fields[0]);
                    if (id && !ids.contains(id)) id = 0;
                    if (id != Number(Find(own, property.name.c_str()))) put(property.name, id);
                    continue;
                }
                if (same && !(property.list && changedType)) continue;
                if (!property.list) {
                    put(property.name, GetField(object, property.fields[0]));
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
                if (!PropertyOfField(field) && GetField(object, field) != GetField(old, field))
                    put(field, GetField(object, field));
            for (int i = 0; i < 6; ++i)
                if (const auto r = GetRect(object, i); r != GetRect(old, i))
                    Put(own, RectNames[i], Json{r.x1, r.y1, r.x2, r.y2}, Json{0, 0, 0, 0});
            if (own.empty()) json.erase("properties");
            else json["properties"] = std::move(own);
            if (json.size() != keys || !object.m_hSource)
                Arrange(json, {"id", "type", "name", "x", "y", "z", "image", "animation", "rotation", "scale", "opacity",
                                 "flipX", "flipY", "hidden", "properties"});
            return json;
        }
    };

}

void WWD::SetObjectProperties(std::function<std::vector<ObjectProperty>(GAME)> getter) {
    objectProperties = std::move(getter);
}

WWD::Parser *WWD::LoadJsonMap(const std::string &text, const char *path, CustomMetaSerializer *serializer, int room) {
    try {
        return JsonMap::Open(Json::parse(text), room, path, serializer);
    } catch (const nlohmann::json::exception &error) {
        throw std::runtime_error(std::string("Map: ") + error.what());
    }
}

const WWD::JsonMapInfo *WWD::GetJsonMapInfo(Parser &parser) {
    const auto *map = dynamic_cast<JsonMap *>(parser.GetFormat());
    return map ? &map->info : nullptr;
}
