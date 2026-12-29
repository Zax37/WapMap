#include <engine/map/MapFile.h>
#include <engine/map/MapWWD.h>
#include <fstream>
#include <iostream>
#include <iterator>

// Without arguments: what the format promises. With files: that each WWD survives
// being turned into a map, written, read and turned back.
using namespace engine::map;

namespace {
int failures = 0;
void check(bool ok, const char* what, int line) {
    if (ok) return;
    std::cerr << "line " << line << ": " << what << '\n';
    ++failures;
}
#define CHECK(condition) check(condition, #condition, __LINE__)

std::string errorOf(const std::string& text) {
    try { parse(text); } catch (const Error& e) { return e.what(); }
    return {};
}
bool lost(const std::vector<Loss>& losses, Loss::Kind kind) {
    return std::any_of(losses.begin(), losses.end(), [&](const Loss& loss) { return loss.kind == kind; });
}
WWDDocument document(const std::vector<char>& bytes) { return WWDDocument(bytes); }

Map sample() {
    Map m;
    m.game = "example";
    m.name = "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87";
    m.start = Pair{100, 200};
    m.resources = {{"tiles", "LEVEL1\\TILES"}, {"imageSets", {{{"path", "GAME\\IMAGES"}, {"prefix", "GAME"}}}}};
    m.tiles[1].collision = 1;
    m.tiles[3].shape = Tile::Shape::Rectangle;
    m.tiles[3].inside = 2;
    m.tiles[3].rectangle = {0, 0, 63, 20};
    m.tiles[4].shape = Tile::Shape::Mask;
    m.tiles[4].size = Size{2, 2};
    m.tiles[4].mask = {0, 1, 1, 0};
    Layer l;
    l.name = "Action";
    l.main = true;
    l.size = {3, 2};
    l.tileSize = {64, 64};
    l.tileSets = {"ACTION"};
    l.tiles = {EmptyTile, 1, 2, FillTile, 3, 4};
    l.fill = 7;
    Object o;
    o.id = 5;
    o.type = "Warp";
    o.x = 10;
    o.y = -20;
    o.flipX = true;
    o.properties = {{"score", 100}, {"targetX", 300}, {"maxX", 9}, {"moveRect", {1, 2, 3, 4}}, {"user3", -1}};
    l.objects.push_back(o);
    m.rooms[0].layers = {l};
    Layer back = l;
    back.name = "Back";
    back.main = false;
    back.wrapX = true;
    back.parallax = {0.57, 0.5};
    back.objects.clear();
    m.rooms[0].layers.insert(m.rooms[0].layers.begin(), back);
    return m;
}

void json() {
    const auto m = sample();
    const auto text = write(m);
    CHECK(parse(text) == m);
    CHECK(write(parse(text)) == text);
    CHECK(text.find("\"rotation\"") == std::string::npos && text.find("\"health\"") == std::string::npos);
    Map wide = m;
    auto& layer = wide.rooms[0].layers[1];
    layer.size = {50, 2};
    layer.tiles.assign(100, 1234);
    layer.tiles[99] = 7;
    CHECK(write(wide).find("1234,7]\n") != std::string::npos);  // A row of tiles is a line.
}

void unknownKeysStay() {
    const auto m = parse(R"({"format": "x-map", "version": 2, "later": [1, {"a": null}], "tiles": {"7": {"sound": "S"}},
        "layers": [{"type": "tiles", "tileSize": [8, 20], "tiles": [[0]], "shader": 3,
            "objects": [{"id": 1, "type": "A", "x": 1.5, "y": 2, "glow": true, "properties": {"text": "b"}}]}]})");
    const auto json = toJson(m);
    CHECK(json["later"][1]["a"].is_null() && json["tiles"]["7"]["sound"] == "S");
    CHECK(json["layers"][0]["shader"] == 3 && json["layers"][0]["objects"][0]["glow"] == true);
    CHECK(json["layers"][0]["objects"][0]["x"] == 1.5);
    CHECK(m.rooms[0].mainLayer() == &m.rooms[0].layers[0]);
}

void rooms() {
    Map m = sample();
    m.rooms[0].name = "hall";
    m.rooms[0].properties["left"] = "cellar";
    m.rooms.push_back(m.rooms[0]);
    m.rooms[1].name = "cellar";
    m.rooms[1].layers[1].tiles[0] = 2;
    m.startRoom = "cellar";
    CHECK(parse(write(m)) == m);
    std::vector<Loss> losses;
    WWDOptions options;
    options.room = 1;
    const auto wwd = document(toWWD(m, losses, options));
    CHECK(wwd.tiles(wwd.plane(1))[0] == 2);
    CHECK(lost(losses, Loss::Kind::Rooms) && lost(losses, Loss::Kind::MapProperty));
}

void errorsSayWhere() {
    CHECK(errorOf("{") != "");
    CHECK(errorOf(R"({"format": "level", "version": 2})").find("not a map") != std::string::npos);
    CHECK(errorOf(R"({"format": "map", "version": 3})").find("newer") != std::string::npos);
    const auto layer = [](const std::string& rest) {
        return R"({"format": "map", "version": 2, "layers": [{"type": "tiles", "tileSize": [8, 8], )" + rest + "}]}";
    };
    CHECK(errorOf(layer(R"("tiles": [[1, 2], [3]])")).starts_with("layers[0].tiles[1]:"));
    CHECK(errorOf(layer(R"("tiles": [[-3]])")).starts_with("layers[0].tiles[0]:"));
    CHECK(errorOf(layer(R"("tiles": [[1]], "objects": [{"x": "1"}])")).starts_with("layers[0].objects[0].x:"));
    CHECK(errorOf(layer(R"("tiles": [[4294967296]])")) != "");
    CHECK(errorOf(R"({"format": "map", "version": 2, "tiles": {"x": {}}, "layers": []})").starts_with("tiles:"));
}

void wwd() {
    auto m = sample();
    WWDOptions options;
    options.codePage = &Windows1250;
    options.names["Warp"]["targetX"] = "speedX";
    std::vector<Loss> losses;
    const auto bytes = toWWD(m, losses, options);
    for (const auto& loss : losses) std::cerr << describe(loss) << '\n';
    CHECK(losses.empty());
    const auto file = document(bytes);
    CHECK(std::string(file.header.name) == "Za\xBF\xF3\xB3\xE6" && file.mainPlaneIndex() == 1);
    CHECK(file.plane(0).moveXPercent == 57);
    const auto object = file.objects(file.plane(1)).at(0);
    CHECK(object.data.speedX == 300 && object.data.drawFlags == 2 && object.data.minMaxRect.right == 9);
    CHECK(file.tiles(file.plane(1))[3] == -286331154);
    CHECK(file.tileCollision().size() == 5 && file.tileCollision()[3].at(5, 5) == 2);
    m.game.clear();  // A WWD doesn't say it.
    CHECK(load(bytes, options) == m);
    const auto text = write(m);
    CHECK(wwdBytes(bytes, options) == bytes && wwdBytes({text.begin(), text.end()}, options) == bytes);
}

void bytesBehindANameStay() {
    auto m = sample();
    auto& o = m.rooms[0].layers[1].objects[0];
    o.name = "A";
    o.more["wwd"]["afterName"] = {4, 0, 0, 0, 255, 0, 0, 0};
    std::vector<Loss> losses;
    m.name.clear();
    o.properties.erase("targetX");
    const auto bytes = toWWD(m, losses);
    CHECK(losses.empty());
    CHECK(document(bytes).objects(document(bytes).plane(1))[0].name == std::string("A\0\4\0\0\0\xFF\0\0\0", 10));
    m.game.clear();
    CHECK(load(bytes) == m && parse(write(m)) == m);
    o.more["wwd"]["afterName"] = {256};
    toWWD(m, losses);
    CHECK(lost(losses, Loss::Kind::UnknownData));
}

// What other people's editors write and games run.
void strangeWWDs() {
    auto m = sample();
    m.name.clear();
    m.wwd["flags"] = 1;  // Not compressed, so its bytes can be changed here.
    m.rooms[0].layers[0].tileSets.clear();
    m.tiles[1].shape = m.tiles[2].shape = Tile::Shape::Rectangle;
    m.tiles[1].size = Size{0, 0};
    std::vector<Loss> losses;
    auto bytes = toWWD(m, losses);
    const auto put = [&](std::size_t at, std::int32_t value) { std::memcpy(bytes.data() + at, &value, 4); };
    const auto header = document(bytes).header;
    put(offsetof(WWDHeader, null3), 2);
    put(offsetof(WWDHeader, unpackedSize), 56864);
    const auto plane = std::size_t(header.planesStart);
    put(plane + offsetof(WWDPlaneData, fillColor), 0x5EED0000 + document(bytes).plane(0).fillColor);
    put(plane + offsetof(WWDPlaneData, field_98), -7);
    const auto rectangle = std::size_t(header.tileAttributesStart) + 32 + 20 + offsetof(WWDTileAttributesData, rect);  // Of tile 1.
    put(rectangle, 40);
    put(rectangle + 8, 64);
    put(rectangle + 4, 9);
    put(rectangle + 12, 3);
    put(offsetof(WWDHeader, checksume), std::int32_t(engine::map::detail::wwdChecksum(std::span<const char>(bytes).subspan(sizeof(WWDHeader)))));

    losses.clear();
    const auto read = load(bytes, {}, &losses);
    CHECK(read.rooms[0].layers[0].fill == (document(bytes).plane(0).fillColor & 255));
    CHECK(read.tiles.at(1).size == Size{} && read.tiles.at(1).rectangle.right == 64);
    CHECK(parse(write(read)) == read && toWWD(read, losses) == bytes && losses.empty());

    // A new colour wins over the bytes that were beside the old one.
    auto changed = read;
    changed.rooms[0].layers[0].fill ^= 1;
    CHECK(document(toWWD(changed, losses)).plane(0).fillColor == changed.rooms[0].layers[0].fill);

    // Tables that are there and empty.
    Map empty;
    auto& layer = empty.rooms[0].layers.emplace_back();
    layer.main = true;
    layer.size = {1, 1};
    layer.tileSize = {64, 64};
    layer.tiles = {0};
    layer.wwd = {{"emptyObjects", true}, {"emptySets", true}};
    empty.wwd["tiles"] = 0;
    empty.start = Pair{};
    const auto wwd = toWWD(empty, losses);
    CHECK(losses.empty() && document(wwd).header.tileAttributesStart && document(wwd).plane(0).objectsDataPointer);
    CHECK(load(wwd) == empty && toWWD(load(wwd), losses) == wwd);

    // A WWD describes tiles of the first set only.
    empty.tiles[65536 + 3].collision = 1;
    CHECK(document(toWWD(empty, losses)).tileCollision().empty() && lost(losses, Loss::Kind::FurtherTile));

    // The first set's descriptions hold for the others too: said only when that changes something.
    losses.clear();
    empty.rooms[0].layers[0].tiles = {65536 + 3};
    empty.tiles[3].collision = 1;
    const auto kept = document(toWWD(empty, losses));
    CHECK(losses.empty() && kept.tiles(kept.plane(0)) == std::vector<std::int32_t>{65536 + 3});
    empty.tiles.erase(65536 + 3);
    (void)toWWD(empty, losses);
    CHECK(lost(losses, Loss::Kind::FurtherTile));
}

void lossesAreListed() {
    auto m = sample();
    auto& o = m.rooms[0].layers[1].objects[0];
    o.rotation = 45;
    o.scale = {2, 2};
    o.x = 10.5;
    o.properties["mood"] = "grim";
    o.properties["score"] = "many";
    m.tiles[1].frames = {1, 2};
    m.tiles[2].picture = 1;
    m.tiles[2].flipX = true;
    TileLook look;
    look.picture = 3;
    look.front = true;
    look.frames = {3, 4};
    look.frameTime = 50.5;
    m.tiles[2].over = {look};
    m.rooms[0].layers[0].opacity = 0.5;
    Layer picture;
    picture.kind = Layer::Kind::Picture;
    picture.image = "SKY";
    m.rooms[0].layers.push_back(picture);
    CHECK(parse(write(m)) == m);
    std::vector<Loss> losses;
    const auto wwd = document(toWWD(m, losses));
    for (const auto kind : {Loss::Kind::Rotation, Loss::Kind::Scale, Loss::Kind::Fraction, Loss::Kind::Property,
            Loss::Kind::PropertyValue, Loss::Kind::TileAnimation, Loss::Kind::TilePicture, Loss::Kind::LayerOpacity, Loss::Kind::PictureLayer,
            Loss::Kind::Text})  // 1252 has no Polish letters.
        CHECK(lost(losses, kind));
    CHECK(wwd.header.planesCount == 2);
    for (const auto& loss : losses)
        if (loss.kind == Loss::Kind::Rotation) CHECK(describe(loss) == "the object won't be rotated (object 5) [Action]");

    m.rooms[0].layers[1].tileSize = {32, 20};
    try { toWWD(m, losses); CHECK(false); } catch (const Error&) {}
}

#ifdef ENGINE_MAP_DRAFTS
void draft() {
    const std::string text = R"({"format": "x-map", "version": 1, "map": {"name": "Żółw", "start": {"x": 1, "y": 2}},
        "layers": [{"type": "tilemap", "name": "Main", "flags": 1, "size": {"width": 2, "height": 1},
            "tileSize": {"width": 32, "height": 32}, "moveXPercent": 100, "moveYPercent": 100, "tiles": [-1, 0],
            "objects": [{"id": 1, "name": "", "logic": "Hero", "health": 5}]}]})";
    const auto m = load({text.begin(), text.end()});
    CHECK(m.name == "Żółw" && m.rooms[0].layers[0].main && m.rooms[0].layers[0].objects[0].properties["health"] == 5);
}
#endif

void fileNames() {
    CHECK(isMapFile("a/Level 1.MAP.json") && isMapFile("b.wwd.json") && isMapFile("c.WWD"));
    CHECK(!isMapFile("a.json") && !isMapFile(".wwd") && !isMapFile("map.json"));
    CHECK(withoutExtension("a/x.y.map.json") == std::filesystem::path("a/x.y") && withoutExtension("x.WWD") == std::filesystem::path("x"));
    CHECK(findMap("no/such") == std::filesystem::path("no/such.WWD"));
}

// The records as they are, without where in the file they lie.
bool same(const WWDDocument& a, const WWDDocument& b) {
    const auto header = [](WWDHeader h) {
        h.planesStart = h.tileAttributesStart = h.unpackedSize = h.checksume = 0;
        for (auto text : {std::span<char>(h.name), std::span<char>(h.author), std::span<char>(h.date),
                std::span<char>(h.rezPath), std::span<char>(h.tilesPath), std::span<char>(h.palettePath),
                std::span<char>(h.exePath), std::span<char>(h.imageSet1), std::span<char>(h.imageSet2),
                std::span<char>(h.imageSet3), std::span<char>(h.imageSet4), std::span<char>(h.prefix1),
                std::span<char>(h.prefix2), std::span<char>(h.prefix3), std::span<char>(h.prefix4)})
            std::fill(std::find(text.begin(), text.end(), '\0'), text.end(), '\0');
        return h;
    };
    const auto equal = [](const auto& x, const auto& y) { return !std::memcmp(&x, &y, sizeof(x)); };
    if (!equal(header(a.header), header(b.header))) return false;
    std::uint64_t storageA = 0, storageB = 0;
    for (std::size_t i = 0; i < std::size_t(a.header.planesCount); ++i) {
        auto p = a.plane(i), q = b.plane(i);
        if (a.tiles(p) != b.tiles(q) || a.imageSets(p, storageA) != b.imageSets(q, storageB)) return false;
        const auto x = a.objects(p), y = b.objects(q);
        if (x.size() != y.size()) return false;
        for (std::size_t j = 0; j < x.size(); ++j)
            if (!equal(x[j].data, y[j].data) || x[j].name != y[j].name || x[j].logic != y[j].logic
                || x[j].imageSet != y[j].imageSet || x[j].animation != y[j].animation) return false;
        for (auto* plane : {&p, &q}) {
            plane->tilesDataPointer = plane->imageSetsDataPointer = plane->objectsDataPointer = 0;
            std::fill(std::find(plane->name, plane->name + 64, '\0'), plane->name + 64, '\0');
        }
        if (!equal(p, q)) return false;
    }
    const auto s = a.tileCollision(), t = b.tileCollision();
    return std::equal(s.begin(), s.end(), t.begin(), t.end(), [&](const auto& x, const auto& y) {
        return x.type == y.type && x.width == y.width && x.height == y.height && x.outside == y.outside
            && x.inside == y.inside && equal(x.rectangle, y.rectangle) && x.mask == y.mask;
    });
}

void files(int count, char** names) {
    std::size_t before = 0, after = 0;
    int exact = 0;
    for (int i = 0; i < count; ++i) {
        std::ifstream file(names[i], std::ios::binary);
        const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
        const WWDDocument source(bytes);
        std::vector<Loss> losses;
        const auto map = load(bytes, {}, &losses);
        const auto text = write(map);
        const auto back = toWWD(parse(text), losses);
        const bool ok = losses.empty() && same(source, WWDDocument(back));
        if (!ok) std::cerr << names[i] << " changes\n";
        for (const auto& loss : losses) std::cerr << "  " << describe(loss) << '\n';
        failures += !ok;
        exact += source.header.unpackedSize == WWDDocument(back).header.unpackedSize;
        before += bytes.size();
        after += text.size();
    }
    std::cout << count << " files, " << exact << " of the same length, " << before << " bytes of WWD, " << after << " of JSON\n";
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) files(argc - 1, argv + 1);
    else {
        json();
        unknownKeysStay();
        rooms();
        errorsSayWhere();
        wwd();
        bytesBehindANameStay();
        strangeWWDs();
        lossesAreListed();
#ifdef ENGINE_MAP_DRAFTS
        draft();
#endif
        fileNames();
    }
    if (!failures) std::cout << "ok\n";
    return failures != 0;
}
