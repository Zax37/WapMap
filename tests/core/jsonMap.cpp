// Maps in the common format, as the editor opens, changes and saves them. Also takes names of *.map.json files and checks
// that opening each of their rooms and saving changes nothing.
#include "jsonMap.h"
#include "mapFile.h"
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <sstream>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using engine::map::Json;

// Made up; has things that the editor doesn't show and must not lose.
static const char *Source = R"({
  "format": "map", "version": 2, "game": "test", "name": "Two rooms",
  "resources": {"world": "test.json"},
  "tiles": {"1": {"collision": 201}, "2": {"collision": 5, "picture": 1}, "65537": {"collision": 192}},
  "editor": {"rooms": {"first": {"guides": [{"x": 5}]}}},
  "rooms": [
    {"name": "first", "layers": [
      {"type": "tiles", "name": "Action", "main": true, "tileSize": [16, 16], "tileSets": ["one", "two"],
       "tiles": [[0, 1, 2], [-1, -2, 65537]],
       "objects": [
         {"id": 1, "type": "Waker", "x": 10.5, "y": 20, "rotation": 45, "scale": [2, 3], "properties": {"flags": 32768, "params": [7], "link": 3, "own": {"a": [1, 2]}}},
         {"id": 2, "type": "Long", "x": 1, "y": 2, "properties": {"flags": 0, "params": [1, 2, 3, 4, 5, 6, 7, 8, 9]}},
         {"id": 3, "type": "Long", "x": 3, "y": 4, "properties": {"flags": 1, "params": [0, 0]}}
       ]}
    ]},
    {"name": "second", "layers": [
      {"type": "objects", "name": "Empty", "main": true, "properties": {"size": [30, 20]},
       "objects": [{"id": 4, "type": "Plain", "x": 0, "y": 0}]}
    ]}
  ]
})";

static std::string Save(WWD::Parser &map) {
    std::stringstream stream;
    map.CompileToStream(&stream);
    return stream.str();
}

static WWD::Object *Find(WWD::Parser &map, int id) {
    auto *plane = map.GetMainPlane();
    for (int i = 0; i < plane->GetObjectsCount(); ++i)
        if (auto *object = plane->GetObjectByIterator(i); object->GetParam(WWD::Param_ID) == id) return object;
    return nullptr;
}

// The saved object after a change made in the first room.
static Json Changed(const std::string &text, int id, const std::function<void(WWD::Parser &)> &change) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    change(*map);
    const auto saved = Json::parse(Save(*map));
    for (const auto &object : saved["rooms"][0]["layers"][0]["objects"])
        if (object["id"] == id) return object;
    return {};
}

static void TestChanges(const std::string &text) {
    const auto waker = Changed(text, 1, [](auto &map) { Find(map, 1)->SetParam(WWD::Param_LocationY, 99); });
    CHECK(waker["x"] == 10.5 && waker["y"] == 99 && waker["rotation"] == 45 && waker["scale"] == Json({2, 3}));
    CHECK(waker["properties"]["own"] == Json({{"a", {1, 2}}}) && waker["properties"]["link"] == 3);

    // The bit follows the link.
    const auto alone = Changed(text, 1, [](auto &map) { Find(map, 1)->SetParam(WWD::Param_Powerup, 0); });
    CHECK(!alone["properties"].contains("link") && alone["properties"].value("flags", 0) == 0);
    const auto dangling = Changed(text, 1, [](auto &map) { map.GetMainPlane()->DeleteObject(Find(map, 3)); });
    CHECK(!dangling["properties"].contains("link") && dangling["properties"].value("flags", 0) == 0);
    const auto linked = Changed(text, 3, [](auto &map) { Find(map, 3)->SetParam(WWD::Param_Powerup, 1); });
    CHECK(linked["properties"]["link"] == 1 && linked["properties"]["flags"] == 32769);

    // Lists keep their length and what doesn't fit in the fields.
    const auto shown = Changed(text, 2, [](auto &map) { Find(map, 2)->SetUserValue(1, 20); });
    CHECK(shown["properties"]["params"] == Json({1, 20, 3, 4, 5, 6, 7, 8, 9}));

    const auto added = Changed(text, 5, [](auto &map) {
        auto *object = new WWD::Object();
        object->SetLogic("Waker");
        object->SetUserValue(0, 3);
        object->SetParam(WWD::Param_LocationI, -1);
        map.GetMainPlane()->AddObjectAndCalcID(object); // ids of the other room are taken too
    });
    CHECK(added["type"] == "Waker" && added["properties"] == Json({{"flags", 0}, {"params", {3}}}));

    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    auto *plane = map->GetMainPlane();
    // The numbers of the second set follow those of the first one.
    const int second = plane->GetTile(2, 1)->GetID();
    CHECK(second > 2 && static_cast<WWD::SingleTileAttrib *>(map->GetTileAttribs(second))->getAttrib() == 192);
    CHECK(static_cast<WWD::SingleTileAttrib *>(map->GetTileAttribs(1))->getAttrib() == 201);
    WWD::SingleTileAttrib wall(16, 16, static_cast<WWD::TILE_ATTRIB>(176));
    map->SetTileAttribs(2, &wall);
    plane->GetTile(0, 0)->SetID(static_cast<short>(second));
    const auto saved = Json::parse(Save(*map));
    CHECK(saved["tiles"]["2"] == Json({{"collision", 176}, {"picture", 1}}));
    CHECK(saved["rooms"][0]["layers"][0]["tiles"][0] == Json({65537, 1, 2}));
}

static void TestOrder(const std::string &text) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    auto *plane = map->GetMainPlane();
    auto *copy = new WWD::Object(Find(*map, 1)); // like the windows of the editor do it
    plane->DeleteObject(Find(*map, 1));
    plane->AddObjectAndCalcID(copy);
    CHECK(Save(*map) == text);
}

static void TestRooms(const std::string &text) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    const auto rooms = map->GetFormat()->GetRooms();
    CHECK(rooms.size() == 2 && rooms[0].name == "first" && rooms[0].width == 3 && rooms[1].width == 30 && rooms[1].height == 20);
    CHECK((rooms[0].logics == std::vector<std::string>{"Long", "Waker"}));
    Find(*map, 1)->SetParam(WWD::Param_LocationX, 77);
    // What was changed in one room stays when another one is opened.
    std::unique_ptr<WWD::Parser> other(map->GetFormat()->OpenRoom(*map, 1, nullptr));
    CHECK(other->GetFormat()->GetRoom() == 1 && Find(*other, 4) && !Find(*other, 1));
    Find(*other, 4)->SetParam(WWD::Param_LocationX, 8);
    const auto saved = Json::parse(Save(*other));
    CHECK(saved["rooms"][0]["layers"][0]["objects"][0]["x"] == 77);
    CHECK(saved["rooms"][1]["layers"][0]["objects"][0]["x"] == 8);
    CHECK(saved["editor"] == Json::parse(text)["editor"]);
}

static void TestStart(const std::string &text) {
    const auto move = [](WWD::Parser &map, int x, int y) { map.SetStartX(x), map.SetStartY(y); };
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    move(*map, 5, 6);
    CHECK(Json::parse(Save(*map))["start"] == Json({{"x", 5}, {"y", 6}, {"room", "first"}}));
    // Moved back after saving, also from another room.
    move(*map, 0, 0);
    CHECK(Save(*map) == text);
    map.reset(map->GetFormat()->OpenRoom(*map, 1, nullptr));
    move(*map, 7, 8);
    CHECK(Json::parse(Save(*map))["start"]["room"] == "second");
    move(*map, 0, 0);
    CHECK(Save(*map) == text);

    auto json = Json::parse(text);
    json["start"] = {{"x", 10.5}, {"y", 20}, {"room", "first"}};
    const auto started = MapFile::ToJson(MapFile::Read(json.dump(), 0));
    map.reset(WWD::LoadJsonMap(started, "test.map.json"));
    const int x = map->GetStartX(), y = map->GetStartY();
    move(*map, 0, 0);
    CHECK(Json::parse(Save(*map))["start"]["x"] == 0);
    move(*map, x, y);
    CHECK(Save(*map) == started);
}

static void TestMistakes() {
    using Error = WWD::JsonMapError;
    const std::pair<const char *, Error::Reason> files[] = {
        {"", Error::Damaged},
        {"{", Error::Damaged},
        {"[]", Error::NotMap},
        {R"({"format": "other"})", Error::NotMap},
        {R"({"format": "map", "version": 99})", Error::NewerVersion},
        {R"({"format": "map", "version": 2, "rooms": [{"name": "a", "layers": []}]})", Error::Damaged},
        {R"({"format": "map", "version": 2, "layers": [{"type": "tiles", "main": true, "tileSize": [2000, 2000], "tiles": [[0]]}]})", Error::TooBig},
    };
    for (const auto &[text, reason] : files) {
        try {
            delete WWD::LoadJsonMap(text, "test.map.json");
            CHECK(!"opened");
        } catch (const Error &error) {
            CHECK(error.reason == reason);
            if (error.reason != reason) printf("  %s: %s\n", text, error.what());
        }
    }
}

static void RoundTrip(const std::string &text, const char *name) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, name));
    const int rooms = static_cast<int>(map->GetFormat()->GetRooms().size());
    for (int room = 0;; ++room) {
        if (Save(*map) != text) {
            printf("%s changes when room %d is open\n", name, room);
            ++failures;
        }
        if (room + 1 >= rooms) break;
        map.reset(map->GetFormat()->OpenRoom(*map, room + 1, nullptr));
    }
}

int main(int argc, char **argv) {
    constexpr auto game = static_cast<WWD::GAME>(3);
    WWD::SetGameFinder([](std::string_view id) { return id == "test" || id == "lomax" ? game : WWD::Game_Unknown; });
    WWD::SetObjectProperties([](WWD::GAME id) {
        std::vector<WWD::ObjectProperty> result;
        if (id != game) return result;
        result.push_back({"flags", {"smarts"}});
        result.push_back({"params", {"user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8"}, true});
        result.push_back({"link", {"powerup"}, false, true, "flags", 32768});
        return result;
    });
    try {
        // In the way the format is always written.
        const auto text = MapFile::ToJson(MapFile::Read(Source, 0));
        RoundTrip(text, "test.map.json");
        std::string windows; // as git checks it out there
        for (const char c : text) windows += c == '\n' ? std::string("\r\n") : std::string(1, c);
        RoundTrip(windows, "windows.map.json");
        TestChanges(text);
        TestOrder(text);
        TestRooms(text);
        TestStart(text);
        TestMistakes();
        for (int i = 1; i < argc; ++i) {
            std::ifstream file(argv[i], std::ios::binary);
            RoundTrip({std::istreambuf_iterator<char>(file), {}}, argv[i]);
        }
    } catch (const std::exception &e) {
        printf("%s\n", e.what());
        ++failures;
    }
    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
