#pragma once
#include <engine/map/CodePage.h>
#include <engine/map/MapJson.h>
#include <engine/wap/WWDDocument.h>
#if __has_include(<engine/wap/WWDTextMap.h>)
#include <engine/wap/WWDTextMap.h>
#define ENGINE_MAP_DRAFTS  // An editor that takes only the format has no use for them.
#endif
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <set>
#include <span>
#include <tuple>

// Maps from WWD files and back. A WWD can't hold everything a map can: toWWD()
// writes what fits and lists the rest, for the user to decide.
namespace engine::map {
// An object's own names of WWD fields, by its type: {"Warp": {"targetX": "speedX"}}.
// Without one a property has the name of its field.
using PropertyNames = std::map<std::string, std::map<std::string, std::string>, std::less<>>;

struct Loss {
    enum class Kind {
        Rooms, MapProperty, PictureLayer, ObjectsLayer, LayerOffset, LayerScale, LayerOpacity, LayerProperty, FillColor,
        TileProperty, TilePicture, TileAnimation, UnknownTile, Rotation, Scale, Opacity, Fraction, Property, PropertyValue,
        Text, UnknownData, FurtherTile
    };
    Kind kind;
    std::string layer;          // Its name, when it is about one.
    std::optional<int> object;  // Its id.
    std::string detail;         // The property, the text or the number.
};

inline std::string describe(const Loss& loss) {
    constexpr const char* texts[] = {
        "only one room is kept", "a property of the map is dropped", "a picture layer is dropped",
        "objects of a layer without tiles move to the main one", "the layer won't be moved from the corner", "the layer won't be scaled",
        "the layer won't be transparent", "a property of the layer is dropped", "the fill has to be a palette index",
        "a property of the tile is dropped", "the tile will show its own picture",
        "the tile won't be animated", "an unknown tile becomes empty",
        "the object won't be rotated", "the object won't be scaled", "the object won't be transparent",
        "a fraction is rounded", "the property has no place in a WWD", "the property's value doesn't fit",
        "the text is too long or has characters a WWD can't hold", "data unknown to this version is dropped",
        "a tile of a further set behaves like the first set's one with its number"};
    std::string text = texts[int(loss.kind)];
    if (!loss.detail.empty()) text += ": " + loss.detail;
    if (loss.object) text += " (object " + std::to_string(*loss.object) + ")";
    if (!loss.layer.empty()) text += " [" + loss.layer + "]";
    return text;
}

struct WWDOptions {
    const CodePage* codePage = &Windows1252;  // Null when the WWD's texts are already in UTF-8.
    PropertyNames names;
    std::size_t room = 0;  // The one to write.
};

namespace detail {
struct IntField { const char* name; std::int32_t WWDObjectData::* member; };
inline constexpr IntField intFields[] = {
    {"i", &WWDObjectData::i}, {"addFlags", &WWDObjectData::flags}, {"dynamicFlags", &WWDObjectData::dynamicFlags},
    {"drawFlags", &WWDObjectData::drawFlags}, {"userFlags", &WWDObjectData::userFlags},
    {"score", &WWDObjectData::score}, {"points", &WWDObjectData::points}, {"powerup", &WWDObjectData::powerup},
    {"damage", &WWDObjectData::damage}, {"smarts", &WWDObjectData::smarts}, {"health", &WWDObjectData::health},
    {"speedX", &WWDObjectData::speedX}, {"speedY", &WWDObjectData::speedY},
    {"tweakX", &WWDObjectData::tweakX}, {"tweakY", &WWDObjectData::tweakY}, {"counter", &WWDObjectData::counter},
    {"speed", &WWDObjectData::speed}, {"width", &WWDObjectData::width}, {"height", &WWDObjectData::height},
    {"direction", &WWDObjectData::direction}, {"faceDir", &WWDObjectData::faceDirection},
    {"timeDelay", &WWDObjectData::timeDelay}, {"frameDelay", &WWDObjectData::frameDelay},
    {"typeFlags", &WWDObjectData::typeFlags}, {"hitTypeFlags", &WWDObjectData::hitFlags},
    {"moveResX", &WWDObjectData::moveResX}, {"moveResY", &WWDObjectData::moveResY}};
struct RangeField { const char* name; std::int32_t WWDRect::* side; };
inline constexpr RangeField rangeFields[] = {
    {"minX", &WWDRect::left}, {"minY", &WWDRect::top}, {"maxX", &WWDRect::right}, {"maxY", &WWDRect::bottom}};
struct RectField { const char* name; WWDRect WWDObjectData::* member; };
inline constexpr RectField rectFields[] = {
    {"moveRect", &WWDObjectData::moveRect}, {"hitRect", &WWDObjectData::hitRect},
    {"attackRect", &WWDObjectData::attackRect}, {"clipRect", &WWDObjectData::clipRect},
    {"userRect1", &WWDObjectData::user1Rect}, {"userRect2", &WWDObjectData::user2Rect}};
inline constexpr const char* userNames[] = {"user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8"};

inline std::int32_t* intField(WWDObjectData& data, std::string_view name) {
    for (const auto& field : intFields) if (name == field.name) return &(data.*field.member);
    for (const auto& field : rangeFields) if (name == field.name) return &(data.minMaxRect.*field.side);
    for (int i = 0; i < 8; ++i) if (name == userNames[i]) return &data.userValues[i];
    return nullptr;
}
inline WWDRect* rectField(WWDObjectData& data, std::string_view name) {
    for (const auto& field : rectFields) if (name == field.name) return &(data.*field.member);
    return nullptr;
}

// Flags that maps have fields of their own for.
constexpr int DrawHidden = 1, DrawFlipX = 2, DrawFlipY = 4;
constexpr int LayerMain = 1, LayerHidden = 2, LayerWrapX = 4, LayerWrapY = 8;
constexpr int UsualWWDFlags = 3;  // Objects sorted by z, compressed.
constexpr int Compressed = 2;
constexpr std::int32_t WWDFillTile = -286331154;
// Fields that nobody knows a meaning of, by where they are in their record.
template<class T> struct ReservedField { const char* place; std::int32_t T::* member; };
inline constexpr ReservedField<WWDHeader> headerReserved[] = {
    {"4", &WWDHeader::null}, {"12", &WWDHeader::null2}, {"728", &WWDHeader::null3}, {"752", &WWDHeader::null4}};
inline constexpr ReservedField<WWDPlaneData> planeReserved[] = {
    {"4", &WWDPlaneData::field_4}, {"12", &WWDPlaneData::field_C}, {"148", &WWDPlaneData::field_94},
    {"152", &WWDPlaneData::field_98}, {"156", &WWDPlaneData::field_9C}};
template<class T, std::size_t N> void keepReserved(Json& wwd, const T& record, const ReservedField<T> (&fields)[N]) {
    for (const auto& field : fields) if (const int value = record.*field.member) wwd["reserved"][field.place] = value;
}
template<class T, std::size_t N> void putReserved(const Json& wwd, T& record, const ReservedField<T> (&fields)[N]) {
    const auto reserved = wwd.find("reserved");
    if (reserved == wwd.end() || !reserved->is_object()) return;
    for (const auto& field : fields)
        if (const auto value = reserved->find(field.place); value != reserved->end() && value->is_number_integer()) record.*field.member = value->template get<std::int32_t>();
}
constexpr const char* TileData = "wwdData";
constexpr const char* AfterName = "afterName";  // Bytes an editor hid behind the zero that ends an object's name.

inline std::string decode(std::string_view text, const CodePage* page) {
    return page ? toUtf8(text, *page) : std::string(text);
}
template<std::size_t N> std::string fixedText(const char (&text)[N], const CodePage* page) {
    return decode({text, std::size_t(std::find(text, text + N, '\0') - text)}, page);
}

inline Object fromWWD(const WWDDocument::Object& source, const WWDOptions& options) {
    auto data = source.data;
    Object o;
    o.id = data.id;
    o.type = decode(source.logic, options.codePage);
    const auto nameEnd = (std::min)(source.name.find('\0'), source.name.size());
    o.name = decode({source.name.data(), nameEnd}, options.codePage);
    if (nameEnd < source.name.size()) {
        auto& bytes = o.more["wwd"][AfterName] = Json::array();
        for (std::size_t i = nameEnd + 1; i < source.name.size(); ++i) bytes.push_back(int(static_cast<unsigned char>(source.name[i])));
    }
    o.image = decode(source.imageSet, options.codePage);
    o.animation = decode(source.animation, options.codePage);
    o.x = data.x;
    o.y = data.y;
    o.z = data.z;
    o.hidden = data.drawFlags & DrawHidden;
    o.flipX = data.drawFlags & DrawFlipX;
    o.flipY = data.drawFlags & DrawFlipY;
    data.drawFlags &= ~(DrawHidden | DrawFlipX | DrawFlipY);

    const auto names = options.names.find(o.type);
    const auto put = [&](std::string field, Json value) {
        if (names != options.names.end())
            for (const auto& [name, of] : names->second) if (of == field) { field = name; break; }
        o.properties[field] = std::move(value);
    };
    for (const auto& field : intFields) if (const int value = data.*field.member) put(field.name, value);
    for (const auto& field : rangeFields) if (const int value = data.minMaxRect.*field.side) put(field.name, value);
    for (const auto& field : rectFields) {
        const auto& r = data.*field.member;
        if (r.left || r.top || r.right || r.bottom) put(field.name, {r.left, r.top, r.right, r.bottom});
    }
    for (int i = 0; i < 8; ++i) if (data.userValues[i]) put(userNames[i], data.userValues[i]);
    return o;
}

struct WWDWriter {
    const WWDOptions& options;
    std::vector<Loss>& losses;
    std::string layer;
    std::optional<int> object;

    void lose(Loss::Kind kind, std::string detail = {}) { losses.push_back({kind, layer, object, std::move(detail)}); }

    std::string text(const std::string& value, std::size_t limit = std::string::npos) {
        bool lost = false;
        auto result = options.codePage ? fromUtf8(value, *options.codePage, lost) : value;
        // Every reader of these stops at a zero.
        const auto end = (std::min)(result.find('\0'), limit);
        if (end < result.size()) { result.resize(end); lost = true; }
        if (lost) lose(Loss::Kind::Text, value);
        return result;
    }
    template<std::size_t N> void text(char (&target)[N], const std::string& value) {
        const auto result = text(value, N - 1);
        std::memcpy(target, result.data(), result.size());
    }
    template<std::size_t N> void text(char (&target)[N], const Json& from, const char* key) {
        const auto found = from.find(key);
        if (found == from.end()) return;
        if (found->is_string()) text(target, found->get<std::string>());
        else lose(Loss::Kind::Text, key);
    }
    static bool fits(double value) { return value >= -2147483648.0 && value <= 2147483647.0; }
    std::int32_t whole(double value, const char* what) {
        if (!fits(value)) throw Error(std::string(what) + ": the number is too big for a WWD");
        const auto result = std::int32_t(std::floor(value + 0.5) > 2147483647.0 ? value : std::floor(value + 0.5));
        if (result != value) lose(Loss::Kind::Fraction, what);
        return result;
    }
    std::optional<std::int32_t> integer(const Json& value, const std::string& name) {
        if (value.is_boolean()) return value.get<bool>();
        if (!value.is_number() || !fits(value.get<double>())) return {};
        return whole(value.get<double>(), name.c_str());
    }

    // Puts back what fromWWD() found behind the name.
    static bool hidden(const Json& wwd, std::string& name) {
        const auto bytes = wwd.find(AfterName);
        if (bytes == wwd.end() || !bytes->is_array() || wwd.size() != 1) return false;
        std::string rest(1, '\0');
        for (const auto& byte : *bytes) {
            if (!byte.is_number_unsigned() && !byte.is_number_integer()) return false;
            const auto value = byte.get<std::int64_t>();
            if (value < 0 || value > 255) return false;
            rest += char(value);
        }
        name += rest;
        return true;
    }

    WWDDocument::Object write(const Object& o) {
        object = o.id;
        WWDDocument::Object result;
        auto& data = result.data;
        const auto names = options.names.find(o.type);
        for (const auto& [name, value] : o.properties.items()) {
            auto field = name;
            if (names != options.names.end())
                if (const auto own = names->second.find(name); own != names->second.end()) field = own->second;
            if (auto* number = intField(data, field)) {
                if (const auto whole = integer(value, name)) *number = *whole;
                else lose(Loss::Kind::PropertyValue, name);
            } else if (auto* rect = rectField(data, field)) {
                std::optional<std::int32_t> sides[4];
                if (value.is_array() && value.size() == 4)
                    for (int i = 0; i < 4; ++i) sides[i] = integer(value[i], name);
                if (sides[0] && sides[1] && sides[2] && sides[3]) *rect = {*sides[0], *sides[1], *sides[2], *sides[3]};
                else lose(Loss::Kind::PropertyValue, name);
            } else lose(Loss::Kind::Property, name);
        }
        data.id = o.id;
        data.x = whole(o.x, "x");
        data.y = whole(o.y, "y");
        data.z = o.z;
        data.drawFlags |= (o.hidden ? DrawHidden : 0) | (o.flipX ? DrawFlipX : 0) | (o.flipY ? DrawFlipY : 0);
        if (std::fmod(o.rotation, 360)) lose(Loss::Kind::Rotation);
        if (o.scale != Pair{1, 1}) lose(Loss::Kind::Scale);
        if (o.opacity != 1) lose(Loss::Kind::Opacity);
        result.name = text(o.name);
        for (const auto& [key, value] : o.more.items())
            if (key != "wwd" || !hidden(value, result.name)) lose(Loss::Kind::UnknownData, key);
        result.logic = text(o.type);
        result.imageSet = text(o.image);
        result.animation = text(o.animation);
        data.nameLength = std::int32_t(result.name.size());
        data.logicLength = std::int32_t(result.logic.size());
        data.imagesetLength = std::int32_t(result.imageSet.size());
        data.animationLength = std::int32_t(result.animation.size());
        object.reset();
        return result;
    }
};

// As WapMap counts it. The original levels have a few more than this, and the games run both.
inline std::uint32_t wwdChecksum(std::span<const char> bytes) {
    std::uint32_t sum = 0xFFFFFFFFu - 159, n = 0;
    for (const char byte : bytes) sum += std::uint32_t(static_cast<unsigned char>(byte)) - ++n;
    return sum;
}

inline void append(std::vector<char>& bytes, const void* data, std::size_t size) {
    if (bytes.size() + size > WWDDocument::MaxFileSize) throw Error("the map is too big for a WWD");
    bytes.insert(bytes.end(), static_cast<const char*>(data), static_cast<const char*>(data) + size);
}
}  // namespace detail

// One plane without its objects.
inline Layer layerOf(const WWDDocument& wwd, std::size_t index, const WWDOptions& options = {}, std::vector<Loss>* losses = nullptr) {
    const auto plane = wwd.plane(index);
    Layer l;
    l.name = detail::fixedText(plane.name, options.codePage);
    l.main = plane.flags & detail::LayerMain;
    l.hidden = plane.flags & detail::LayerHidden;
    l.wrapX = plane.flags & detail::LayerWrapX;
    l.wrapY = plane.flags & detail::LayerWrapY;
    if (const int rest = plane.flags & ~15) l.wwd["flags"] = rest;
    l.z = plane.zCoord;
    l.parallax = {plane.moveXPercent / 100.0, plane.moveYPercent / 100.0};
    // The view's first place, before the camera takes it over.
    if (plane.startXOffset) l.wwd["startX"] = plane.startXOffset;
    if (plane.startYOffset) l.wwd["startY"] = plane.startYOffset;
    l.size = {plane.tilesWide, plane.tilesHigh};
    l.tileSize = {plane.tileWidthPx, plane.tileHeightPx};
    std::uint64_t storage = 0;
    for (const auto& set : wwd.imageSets(plane, storage)) l.tileSets.push_back(detail::decode(set, options.codePage));
    // Editors left the bytes after the first one as they happened to be.
    l.fill = plane.fillColor & 255;
    if (l.fill != plane.fillColor) l.wwd["fillColor"] = plane.fillColor;
    detail::keepReserved(l.wwd, plane, detail::planeReserved);
    // Some editors say where the objects or sets would be when there are none.
    if (!plane.objectsCount && plane.objectsDataPointer) l.wwd["emptyObjects"] = true;
    if (!plane.imageSetsCount && plane.imageSetsDataPointer) l.wwd["emptySets"] = true;
    l.tiles = wwd.tiles(plane);
    for (auto& tile : l.tiles) {
        if (tile == detail::WWDFillTile) tile = FillTile;
        else if (tile < EmptyTile) {
            if (losses) losses->push_back({Loss::Kind::UnknownTile, l.name, {}, std::to_string(tile)});
            tile = EmptyTile;
        }
    }
    return l;
}

inline Map fromWWD(const WWDDocument& wwd, const WWDOptions& options = {}, std::vector<Loss>* losses = nullptr) {
    const auto text = [&](const auto& chars) { return detail::fixedText(chars, options.codePage); };
    const auto& header = wwd.header;
    Map m;
    m.name = text(header.name);
    m.author = text(header.author);
    m.date = text(header.date);
    m.start = Pair{double(header.startX), double(header.startY)};
    detail::Writer resources;
    resources.put("archive", text(header.rezPath));
    resources.put("tiles", text(header.tilesPath));
    resources.put("palette", text(header.palettePath));
    resources.put("executable", text(header.exePath));
    auto sets = Json::array();
    const auto addSet = [&](const auto& path, const auto& prefix) {
        sets.push_back({{"path", text(path)}, {"prefix", text(prefix)}});
    };
    addSet(header.imageSet1, header.prefix1);
    addSet(header.imageSet2, header.prefix2);
    addSet(header.imageSet3, header.prefix3);
    addSet(header.imageSet4, header.prefix4);
    while (!sets.empty() && sets.back()["path"] == "" && sets.back()["prefix"] == "") sets.erase(sets.size() - 1);
    resources.put("imageSets", sets);
    m.resources = std::move(resources.json);
    if (header.flags != detail::UsualWWDFlags) m.wwd["flags"] = header.flags;
    if (!(header.flags & detail::Compressed) && header.unpackedSize) m.wwd["unpackedSize"] = header.unpackedSize;
    detail::keepReserved(m.wwd, header, detail::headerReserved);

    auto& room = m.rooms[0];
    for (std::size_t i = 0; i < std::size_t(header.planesCount); ++i) {
        auto l = layerOf(wwd, i, options, losses);
        for (const auto& object : wwd.objects(wwd.plane(i))) l.objects.push_back(detail::fromWWD(object, options));
        room.layers.push_back(std::move(l));
    }

    // The table has an entry for every tile; most of them say nothing.
    const auto usual = detail::usualTileSize(m);
    const auto table = wwd.tileCollision();
    for (std::size_t i = 0; i < table.size(); ++i) {
        const auto& entry = table[i];
        Tile t;
        t.shape = Tile::Shape(entry.type - 1);
        t.collision = entry.outside;
        t.inside = entry.inside;
        const auto& r = entry.rectangle;
        t.rectangle = {r.left, r.top, r.right, r.bottom};
        t.mask = entry.mask;
        if (const Size size{entry.width, entry.height}; size != usual) t.size = size;
        if (entry.data) t.properties[detail::TileData] = entry.data;
        if (t != Tile{}) m.tiles[int(i)] = std::move(t);
    }
    if (header.tileAttributesStart && !m.tiles.contains(int(table.size()) - 1)) m.wwd["tiles"] = table.size();
    return m;
}

// Throws Error when the map can't be a WWD at all.
inline std::vector<char> toWWD(const Map& m, std::vector<Loss>& losses, const WWDOptions& options = {}) {
    if (options.room >= m.rooms.size()) throw Error("the map has no such room");
    detail::WWDWriter w{options, losses, {}, {}};
    if (m.rooms.size() > 1) w.lose(Loss::Kind::Rooms, std::to_string(m.rooms.size()));
    for (const auto* set : {&m.properties, &m.rooms[options.room].properties})
        for (const auto& [name, value] : set->items()) w.lose(Loss::Kind::MapProperty, name);
    for (const auto* set : {&m.more, &m.rooms[options.room].more})
        for (const auto& [name, value] : set->items()) w.lose(Loss::Kind::UnknownData, name);

    const auto wwdNumber = [&](const Json& from, const char* key, int usual) {
        const auto found = from.find(key);
        return found != from.end() && found->is_number_integer() ? found->get<int>() : usual;
    };
    WWDHeader header{};
    header.header_size = sizeof(WWDHeader);
    header.flags = wwdNumber(m.wwd, "flags", detail::UsualWWDFlags);
    detail::putReserved(m.wwd, header, detail::headerReserved);
    w.text(header.name, m.name);
    w.text(header.author, m.author);
    w.text(header.date, m.date);
    w.text(header.rezPath, m.resources, "archive");
    w.text(header.tilesPath, m.resources, "tiles");
    w.text(header.palettePath, m.resources, "palette");
    w.text(header.exePath, m.resources, "executable");
    if (const auto sets = m.resources.find("imageSets"); sets != m.resources.end() && sets->is_array()) {
        const auto set = [&](std::size_t i, auto& path, auto& prefix) {
            if (i >= sets->size() || !(*sets)[i].is_object()) return;
            w.text(path, (*sets)[i], "path");
            w.text(prefix, (*sets)[i], "prefix");
        };
        set(0, header.imageSet1, header.prefix1);
        set(1, header.imageSet2, header.prefix2);
        set(2, header.imageSet3, header.prefix3);
        set(3, header.imageSet4, header.prefix4);
        if (sets->size() > 4) w.lose(Loss::Kind::MapProperty, "imageSets");
    }
    if (m.start) {
        header.startX = w.whole(m.start->x, "start x");
        header.startY = w.whole(m.start->y, "start y");
    }

    const auto& layers = m.rooms[options.room].layers;
    std::vector<const Layer*> planes;
    for (const auto& layer : layers) if (layer.kind == Layer::Kind::Tiles) planes.push_back(&layer);
    const auto* main = m.rooms[options.room].mainLayer();
    if (!main && planes.size() == 1) main = planes[0];
    if (!main || main->kind != Layer::Kind::Tiles) throw Error("a WWD needs a main layer made of tiles");

    std::vector<std::vector<WWDDocument::Object>> objects(planes.size());
    const auto mainIndex = std::size_t(std::find(planes.begin(), planes.end(), main) - planes.begin());
    std::vector<WWDPlaneData> records(planes.size());
    for (std::size_t i = 0; i < planes.size(); ++i) {
        const auto& l = *planes[i];
        w.layer = l.name;
        auto& plane = records[i];
        const auto powerOfTwo = [](int n) { return n > 0 && !(n & (n - 1)); };
        if (!powerOfTwo(l.tileSize.width) || !powerOfTwo(l.tileSize.height))
            throw Error("layer \"" + l.name + "\": a WWD needs tiles whose sides are powers of two");
        if (l.size.width <= 0 || l.size.height <= 0 || l.tiles.size() != std::size_t(l.size.width) * l.size.height)
            throw Error("layer \"" + l.name + "\": the number of tiles doesn't match its size");
        plane.size = sizeof(WWDPlaneData);
        plane.flags = (&l == main ? detail::LayerMain : 0) | (l.hidden ? detail::LayerHidden : 0)
            | (l.wrapX ? detail::LayerWrapX : 0) | (l.wrapY ? detail::LayerWrapY : 0)
            | (wwdNumber(l.wwd, "flags", 0) & ~15);
        w.text(plane.name, l.name);
        plane.tileWidthPx = l.tileSize.width;
        plane.tileHeightPx = l.tileSize.height;
        plane.tilesWide = l.size.width;
        plane.tilesHigh = l.size.height;
        plane.planeWidthPx = w.whole(double(l.size.width) * l.tileSize.width, "layer width");
        plane.planeHeightPx = w.whole(double(l.size.height) * l.tileSize.height, "layer height");
        plane.startXOffset = wwdNumber(l.wwd, "startX", 0);
        plane.startYOffset = wwdNumber(l.wwd, "startY", 0);
        if (l.offset != Pair{}) w.lose(Loss::Kind::LayerOffset);
        // 0.57 * 100 isn't quite 57.
        const auto percent = [&](double part) { return w.whole(std::round(part * 1e8) / 1e6, "parallax"); };
        plane.moveXPercent = percent(l.parallax.x);
        plane.moveYPercent = percent(l.parallax.y);
        plane.fillColor = l.fill;
        if (!l.fillColor.empty()) { plane.fillColor = 0; w.lose(Loss::Kind::FillColor, l.fillColor); }
        else if (l.fill < 0 || l.fill > 255) throw Error("layer \"" + l.name + "\": the fill isn't a palette index");
        else if (const int raw = wwdNumber(l.wwd, "fillColor", 0); (raw & 255) == l.fill) plane.fillColor = raw ? raw : l.fill;
        plane.zCoord = l.z;
        detail::putReserved(l.wwd, plane, detail::planeReserved);
        if (l.scale != Pair{1, 1}) w.lose(Loss::Kind::LayerScale);
        if (l.opacity != 1) w.lose(Loss::Kind::LayerOpacity);
        for (const auto& [name, value] : l.properties.items()) w.lose(Loss::Kind::LayerProperty, name);
        for (const auto& [name, value] : l.more.items()) w.lose(Loss::Kind::UnknownData, name);
        for (const auto& object : l.objects) objects[i].push_back(w.write(object));
    }
    for (const auto& l : layers) {
        if (l.kind == Layer::Kind::Tiles) continue;
        w.layer = l.name;
        if (l.kind == Layer::Kind::Picture) w.lose(Loss::Kind::PictureLayer, l.image);
        if (l.objects.empty()) continue;
        w.lose(Loss::Kind::ObjectsLayer);
        for (const auto& object : l.objects) objects[mainIndex].push_back(w.write(object));
    }
    w.layer.clear();

    std::vector<char> bytes(sizeof(WWDHeader) + records.size() * sizeof(WWDPlaneData));
    for (std::size_t i = 0; i < planes.size(); ++i) {
        records[i].tilesDataPointer = std::int32_t(bytes.size());
        auto tiles = planes[i]->tiles;
        for (auto& tile : tiles) if (tile == FillTile) tile = detail::WWDFillTile;
        detail::append(bytes, tiles.data(), tiles.size() * sizeof(std::int32_t));
    }
    for (std::size_t i = 0; i < planes.size(); ++i) {
        records[i].imageSetsCount = std::int32_t(planes[i]->tileSets.size());
        if (planes[i]->tileSets.empty() && !planes[i]->wwd.contains("emptySets")) continue;
        records[i].imageSetsDataPointer = std::int32_t(bytes.size());
        for (const auto& set : planes[i]->tileSets) {
            const auto name = w.text(set);
            detail::append(bytes, name.c_str(), name.size() + 1);
        }
    }
    for (std::size_t i = 0; i < planes.size(); ++i) {
        records[i].objectsCount = std::int32_t(objects[i].size());
        if (objects[i].empty() && !planes[i]->wwd.contains("emptyObjects")) continue;
        records[i].objectsDataPointer = std::int32_t(bytes.size());
        for (const auto& object : objects[i]) {
            detail::append(bytes, &object.data, sizeof(object.data));
            for (const auto* text : {&object.name, &object.logic, &object.imageSet, &object.animation})
                detail::append(bytes, text->data(), text->size());
        }
    }

    // The table describes tiles of the first set; the games use it for the others too.
    constexpr int TableEnd = 65536;
    const Tile plain;
    const auto tileOf = [&](int number) -> const Tile& {
        const auto found = m.tiles.find(number);
        return found == m.tiles.end() ? plain : found->second;
    };
    const auto behaviour = [](const Tile& t) { return std::tie(t.shape, t.collision, t.inside, t.rectangle, t.mask); };
    const auto further = m.tiles.lower_bound(TableEnd);
    std::set<int> others;
    for (auto tile = further; tile != m.tiles.end(); ++tile) others.insert(tile->first);
    for (const auto tile : main->tiles) if (tile >= TableEnd) others.insert(tile);
    for (const auto tile : others)
        if (behaviour(tileOf(tile)) != behaviour(tileOf(tile % TableEnd))) w.lose(Loss::Kind::FurtherTile, std::to_string(tile));
    const int lastTile = further == m.tiles.begin() ? 0 : std::prev(further)->first + 1;
    if (const int count = (std::max)(lastTile, wwdNumber(m.wwd, "tiles", 0)); count || m.wwd.contains("tiles")) {
        if (count > TableEnd) throw Error("a WWD can't describe so many tiles");
        header.tileAttributesStart = std::int32_t(bytes.size());
        std::int32_t table[8]{sizeof(table), 0, count};
        detail::append(bytes, table, sizeof(table));
        for (int i = 0; i < count; ++i) {
            const auto& t = tileOf(i);
            const auto number = std::to_string(i);
            WWDTileAttributesData record{};
            const auto size = t.size.value_or(main->tileSize);
            record.type = int(t.shape) + 1;
            record.width = size.width;
            record.height = size.height;
            record.outside = t.collision;
            record.inside = t.inside;
            record.rect = {t.rectangle.left, t.rectangle.top, t.rectangle.right, t.rectangle.bottom};
            if (t.picture.value_or(i) != i || t.flipX || t.flipY || t.front || !t.over.empty()) w.lose(Loss::Kind::TilePicture, number);
            if (!t.frames.empty()) w.lose(Loss::Kind::TileAnimation, number);
            for (const auto& [name, value] : t.properties.items()) {
                if (name == detail::TileData && value.is_number_integer()) record.data = value.get<int>();
                else w.lose(Loss::Kind::TileProperty, number + ": " + name);
            }
            for (const auto& [name, value] : t.more.items()) w.lose(Loss::Kind::UnknownData, number + ": " + name);
            if (t.shape == Tile::Shape::Whole) detail::append(bytes, &record, 20);
            else if (t.shape == Tile::Shape::Rectangle) detail::append(bytes, &record, sizeof(record));
            else {
                if (t.mask.size() != std::size_t(size.width) * size.height)
                    throw Error("the mask of tile " + number + " doesn't match its size");
                detail::append(bytes, &record, 16);
                detail::append(bytes, t.mask.data(), t.mask.size());
            }
        }
    }

    header.planesCount = std::int32_t(records.size());
    header.planesStart = sizeof(WWDHeader);
    std::memcpy(bytes.data() + sizeof(WWDHeader), records.data(), records.size() * sizeof(WWDPlaneData));
    if (header.flags & detail::Compressed) {
        const auto size = bytes.size() - sizeof(WWDHeader);
        header.unpackedSize = std::int32_t(size);
        uLongf packed = compressBound(uLong(size));
        std::vector<char> result(sizeof(WWDHeader) + packed);
        if (compress2(reinterpret_cast<Bytef*>(result.data() + sizeof(WWDHeader)), &packed,
                reinterpret_cast<const Bytef*>(bytes.data() + sizeof(WWDHeader)), uLong(size), Z_BEST_COMPRESSION) != Z_OK)
            throw Error("the map can't be compressed");
        result.resize(sizeof(WWDHeader) + packed);
        bytes = std::move(result);
    } else header.unpackedSize = wwdNumber(m.wwd, "unpackedSize", 0);
    header.checksume = std::int32_t(detail::wwdChecksum(std::span(bytes).subspan(sizeof(WWDHeader))));
    std::memcpy(bytes.data(), &header, sizeof(header));
    return bytes;
}

// A map from the bytes of any file that holds one: JSON of either version, or a WWD.
inline Map load(std::vector<char> bytes, const WWDOptions& options = {}, std::vector<Loss>* losses = nullptr) {
    const std::string_view text(bytes.data(), bytes.size());
    const auto first = text.find_first_not_of("\xEF\xBB\xBF \t\r\n");
    try {
        if (first == std::string_view::npos || text[first] != '{') return fromWWD(WWDDocument(std::move(bytes)), options, losses);
        Json json;
        try {
            json = Json::parse(text.substr(first));
        } catch (const Json::exception& e) {
            throw Error(e.what());
        }
#ifdef ENGINE_MAP_DRAFTS
        if (isMap(json) && json.value("version", Json()) == 1) {
            std::vector<char> wwd;
            std::string error;
            if (!WWDTextMap::convert(bytes.data(), bytes.size(), wwd, error)) throw Error(error);
            auto draft = options;
            draft.codePage = nullptr;
            return fromWWD(WWDDocument(std::move(wwd)), draft, losses);
        }
#endif
        return fromJson(std::move(json));
    } catch (const Error&) {
        throw;
    } catch (const std::exception& e) {
        throw Error(e.what());
    }
}

// For a game that works on WWDs: the bytes of one from any file that load() reads.
// What a WWD can't hold is left out without a word.
inline std::vector<char> wwdBytes(std::vector<char> file, const WWDOptions& options = {}) {
    const auto first = std::string_view(file.data(), file.size()).find_first_not_of("\xEF\xBB\xBF \t\r\n");
    if (first == std::string_view::npos || file[first] != '{') return file;
    std::vector<Loss> losses;
    return toWWD(load(std::move(file), options), losses, options);
}
}  // namespace engine::map
