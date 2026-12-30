// Maps in the common format, as the editor opens, changes and saves them. Also takes names of *.map.json files and checks
// that opening each of their rooms and saving changes nothing.
#include "cHistory.h"
#include "jsonMap.h"
#include "mapFile.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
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
    const std::unique_ptr<WWD::Parser> seen(map->GetFormat()->PeekRoom(1));
    CHECK(seen && seen->GetFormat()->GetRoom() == 1 && Find(*seen, 4) && map->GetFormat()->GetRoom() == 0);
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

// The start is one for all rooms, so changing it in one room takes it away from another.
static void TestStartInRooms(const std::string &text) {
    for (const bool saves : {false, true}) {
        const auto change = [&](WWD::Parser &map, WWD::History &history, int x) {
            history.Begin("MoveStartPosition");
            history.CaptureProperties();
            map.SetStartX(x), map.SetStartY(x);
            CHECK(history.End());
            if (saves) CHECK(Json::parse(Save(map))["start"]["x"] == x);
        };
        std::unique_ptr<WWD::Parser> first(WWD::LoadJsonMap(text, "test.map.json"));
        WWD::History firstHistory(first.get());
        change(*first, firstHistory, 5);
        const auto before = Save(*first);
        std::unique_ptr<WWD::Parser> second(first->GetFormat()->OpenRoom(*first, 1, nullptr));
        WWD::History secondHistory(second.get());
        change(*second, secondHistory, 7);
        change(*second, secondHistory, 9);
        const auto after = Save(*second);
        for (int time = 0; time < 2; ++time) {
            CHECK(secondHistory.Undo());
            if (saves) CHECK(Json::parse(Save(*second))["start"]["x"] == 7);
            CHECK(secondHistory.Undo() && Save(*second) == before);
            first->GetFormat()->Resume(*first, *second, nullptr);
            CHECK(Save(*first) == before);
            CHECK(firstHistory.Undo() && Save(*first) == text);
            CHECK(firstHistory.Redo() && Save(*first) == before);
            second->GetFormat()->Resume(*second, *first, nullptr);
            CHECK(secondHistory.Redo() && secondHistory.Redo() && Save(*second) == after);
        }
        // Looking at the first room again doesn't change it either.
        std::unique_ptr<WWD::Parser> again(second->GetFormat()->OpenRoom(*second, 0, nullptr));
        CHECK(Save(*again) == after);
    }
}

static void TestFillColor(const std::string &text) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    CHECK(map->GetFormat()->KeepsFillColor(*map->GetMainPlane()));
    map.reset(map->GetFormat()->OpenRoom(*map, 1, nullptr)); // only objects
    auto *plane = map->GetMainPlane();
    CHECK(!map->GetFormat()->KeepsFillColor(*plane));
    plane->GetTile(0, 0)->SetFilled();
    CHECK(map->GetFormat()->KeepsFillColor(*plane));
    plane->SetFillColor(7);
    CHECK(Json::parse(Save(*map))["rooms"][1]["layers"][0]["fill"] == 7);
}

// Things that only some games have: numbered registers, texts, bits for the look, properties of chosen types and lists of ids.
static const char *Registers = R"({
  "format": "map", "version": 2, "game": "registers", "name": "Registers",
  "tiles": {"1": {"picture": 1, "over": [{"picture": 3, "flipX": true}]}, "2": {"collision": 5}},
  "layers": [
    {"type": "tiles", "name": "Action", "main": true, "tileSize": [16, 16], "tileSets": ["one"],
     "tiles": [[1, 2, 3], [-1, 0, 1]],
     "objects": [
       {"id": 1, "type": "7", "x": 1, "y": 2, "image": "SET3", "properties": {"flags": 49920, "registers": [[13, 5], [40, 6], [12, -1]], "with": [2, 3], "text": "Hi\nthere", "own": 1}},
       {"id": 2, "type": "Door", "x": 1, "y": 2, "properties": {"width": 4}},
       {"id": 3, "type": "8", "x": 3, "y": 4},
       {"id": 0, "type": "7", "x": 3, "y": 4, "properties": {"with": [0, 3]}}
     ]}
  ]
})";

static void TestRegisters(const std::string &text) {
    const auto change = [&](int id, const std::function<void(WWD::Parser &)> &how) {
        std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
        how(*map);
        const auto saved = Json::parse(Save(*map));
        for (const auto &object : saved["layers"][0]["objects"]) if (object["id"] == id) return object;
        return Json();
    };
    {
        std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
        auto *object = Find(*map, 1);
        CHECK(object->GetParam(WWD::Param_Speed) == 5 && object->GetParam(WWD::Param_Score) == -1);
        CHECK(object->GetUserValue(0) == 2 && object->GetUserValue(1) == 3 && !strcmp(object->GetName(), "Hi\nthere"));
        CHECK(!strcmp(object->GetImageSet(), "GAME_SET3") && object->GetParam(WWD::Param_LocationZ) == 3);
        CHECK(object->GetDrawFlags() == (WWD::Flag_dr_Mirror | WWD::Flag_dr_Invert));
        CHECK(Find(*map, 2)->GetParam(WWD::Param_Width) == 4);
    }
    const auto registers = change(1, [](auto &map) {
        Find(map, 1)->SetParam(WWD::Param_Speed, 9);
        Find(map, 1)->SetParam(WWD::Param_Health, 2);
        Find(map, 1)->SetImageSet("GAME_SET4");
        Find(map, 1)->SetName("Bye");
    })["properties"];
    CHECK(registers["registers"] == Json::parse("[[13, 9], [16, 2], [40, 6], [12, -1]]") && registers["text"] == "Bye" && registers["own"] == 1);
    CHECK(change(1, [](auto &map) { Find(map, 1)->SetImageSet("GAME_SET4"); })["image"] == "SET4");
    const auto look = change(1, [](auto &map) {
        Find(map, 1)->SetDrawFlags(WWD::Flag_dr_Invert);
        Find(map, 1)->SetParam(WWD::Param_LocationZ, 8);
    });
    CHECK(look["properties"]["flags"] == 16384 + 8 * 256);
    const auto alone = change(1, [](auto &map) { map.GetMainPlane()->DeleteObject(Find(map, 2)); });
    CHECK(alone["properties"]["with"] == Json({3}));
    CHECK(change(0, [](auto &map) { map.GetMainPlane()->DeleteObject(Find(map, 3)); })["properties"]["with"] == Json::parse("[0]"));
    // What the new type doesn't have goes away, and nothing is added.
    const auto other = change(2, [](auto &map) { Find(map, 2)->SetLogic("7"); });
    CHECK(other["type"] == "7" && !(other.contains("properties") && other["properties"].contains("width")));
    const auto added = change(4, [](auto &map) {
        auto *object = new WWD::Object();
        object->SetLogic("Door");
        object->SetParam(WWD::Param_Width, 6);
        map.GetMainPlane()->AddObjectAndCalcID(object);
    });
    CHECK(added["properties"] == Json({{"width", 6}}));
}

// Rooms that lead to each other are one map: 1 2 at the top, 3 under 2, and 4, which nothing leads to, below.
static const char *Joined = R"({
  "format": "map", "version": 2, "game": "joined", "name": "Joined",
  "tiles": {"1": {"collision": 5}},
  "rooms": [
    {"name": "1", "properties": {"right": "2", "title": "Start"}, "layers": [
      {"type": "tiles", "tileSize": [16, 16], "tileSets": ["one"], "tiles": [[1, 2], [3, -1]],
       "objects": [
         {"id": 5, "type": "Walker", "x": 3.5, "y": 6, "properties": {"minX": 2, "own": 1}},
         {"id": 6, "type": "Walker", "x": 40, "y": 6}
       ]}]},
    {"name": "2", "properties": {"left": "1", "down": "3"}, "layers": [
      {"type": "tiles", "tileSize": [16, 16], "tileSets": ["one"], "tiles": [[4, 5], [6, 7]],
       "objects": [
         {"id": 5, "type": "Door", "x": 1, "y": 2, "properties": {"target": 99}},
         {"id": 2, "type": "Door", "x": 1, "y": 2, "properties": {"target": 9}}
       ]}]},
    {"name": "3", "properties": {"up": "2", "left": "1"}, "layers": [
      {"type": "tiles", "tileSize": [16, 16], "tileSets": ["one"], "tiles": [[8, 9], [-1, -1]]}]},
    {"name": "4", "properties": {"up": "2"}, "layers": [
      {"type": "tiles", "tileSize": [16, 16], "tileSets": ["one"], "tiles": [[1, 1], [1, 1]]}]}
  ]
})";

static void TestJoined(const std::string &text) {
    const auto open = [&] { return std::unique_ptr<WWD::Parser>(WWD::LoadJsonMap(text, "test.map.json")); };
    const auto objects = [](const Json &map, int room) {
        const auto &layer = map["rooms"][room]["layers"][0];
        return layer.contains("objects") ? layer["objects"] : Json::array();
    };
    {
        const auto map = open();
        const auto rooms = map->GetFormat()->GetRooms();
        CHECK(rooms.size() == 5 && rooms[4].name.empty() && map->GetFormat()->GetRoom() == 4);
        const auto areas = map->GetFormat()->GetRoomAreas();
        CHECK(areas.size() == 4 && areas[1].x1 == 32 && areas[1].y1 == 0 && areas[2].x1 == 32 && areas[2].y1 == 32);
        CHECK(areas[3].x1 == 0 && areas[3].y1 == 96);
        CHECK(areas[2].reachable && !areas[3].reachable);
        const auto exits = map->GetFormat()->GetRoomExits();
        CHECK(exits.size() == 2 && exits[0].from == 2 && exits[0].to == 0 && exits[1].from == 3 && exits[1].to == 1);
        CHECK(exits[1].x == 16 && exits[1].y == 96 && exits[1].toX == 48 && exits[1].toY == 32);
        auto *plane = map->GetMainPlane();
        CHECK(plane->GetPlaneWidth() == 4 && plane->GetPlaneHeight() == 8);
        CHECK(plane->GetTile(2, 0)->GetID() == 4 && plane->GetTile(3, 2)->GetID() == 9 && plane->GetTile(0, 2)->IsInvisible());
        // IDs repeat in the file, but not in the editor.
        CHECK(Find(*map, 1)->GetX() == 3 && Find(*map, 1)->GetParam(WWD::Param_MinX) == 2);
        CHECK(Find(*map, 3)->GetX() == 33 && Find(*map, 3)->GetUserValue(0) == -99 && Find(*map, 4)->GetUserValue(0) == 41);
    }
    {
        // Outside of its room, but only as far as it already was.
        const auto map = open();
        Find(*map, 2)->SetParam(WWD::Param_LocationY, 7);
        const auto saved = Json::parse(Save(*map));
        CHECK(objects(saved, 0).size() == 2 && objects(saved, 0)[1]["x"] == 40 && objects(saved, 0)[1]["y"] == 7);
    }
    {
        const auto map = open();
        WWD::History history(map.get());
        auto *plane = map->GetMainPlane();
        history.Begin("DrawTiles");
        history.CaptureTiles(plane);
        plane->GetTile(3, 3)->SetID(2);
        plane->GetTile(0, 2)->SetID(2); // where there is no room
        CHECK(history.End() && plane->GetTile(0, 2)->IsInvisible());
        auto *walker = Find(*map, 1);
        walker->SetParam(WWD::Param_LocationX, 35);
        walker->SetParam(WWD::Param_LocationY, 34);
        walker->SetParam(WWD::Param_MinX, 36);
        Find(*map, 4)->SetUserValue(0, -99);
        auto *added = new WWD::Object();
        added->SetLogic("Walker");
        added->SetParam(WWD::Param_LocationX, 40);
        added->SetParam(WWD::Param_LocationY, 1);
        plane->AddObjectAndCalcID(added);
        const auto saved = Json::parse(Save(*map));
        CHECK(saved["rooms"][2]["layers"][0]["tiles"] == Json::parse("[[8, 9], [-1, 2]]") && saved["rooms"][0]["layers"][0]["tiles"] == Json::parse("[[1, 2], [3, -1]]"));
        CHECK(objects(saved, 0).size() == 1 && objects(saved, 2).size() == 1 && objects(saved, 1).size() == 3);
        CHECK(objects(saved, 2)[0]["x"] == 3.5 && objects(saved, 2)[0]["y"] == 2 && objects(saved, 2)[0]["properties"] == Json({{"minX", 4}, {"own", 1}}));
        CHECK(objects(saved, 1)[0]["properties"]["target"] == 99 && objects(saved, 1)[1]["properties"]["target"] == 99);
        CHECK(objects(saved, 1)[2]["id"] == 6 && objects(saved, 1)[2]["x"] == 8 && !objects(saved, 1)[2].contains("properties"));
        // The same in a single room, and back.
        std::unique_ptr<WWD::Parser> single(map->GetFormat()->OpenRoom(*map, 2, nullptr));
        CHECK(single->GetMainPlane()->GetObjectsCount() == 1 && single->GetFormat()->GetRoomAreas().empty() && Json::parse(Save(*single)) == saved);
        single.reset(single->GetFormat()->OpenRoom(*single, 4, nullptr));
        CHECK(Json::parse(Save(*single)) == saved);
    }
    {
        const auto map = open();
        map->SetStartX(35);
        map->SetStartY(40);
        const auto saved = Save(*map);
        CHECK(Json::parse(saved)["start"] == Json::parse(R"({"x": 3, "y": 8, "room": "3"})"));
        std::unique_ptr<WWD::Parser> again(WWD::LoadJsonMap(saved, "test.map.json"));
        CHECK(again->GetStartX() == 35 && again->GetStartY() == 40 && Save(*again) == saved);
    }
}

// Objects as the window with their properties shows and changes them.
static void TestObjects(const std::string &text) {
    const auto change = [&](int id, const std::function<void(engine::map::Object &)> &edit) {
        return Changed(text, id, [&](WWD::Parser &map) {
            auto *object = Find(map, id);
            const auto before = *WWD::GetMapObject(map, *object);
            CHECK(!WWD::SetMapObject(map, *object, before));
            auto changed = before;
            edit(changed);
            WWD::History history(&map);
            const auto untouched = Save(map);
            history.Begin("ObjectProperties");
            history.CaptureObjects(map.GetMainPlane());
            CHECK(WWD::SetMapObject(map, *object, changed));
            CHECK(history.End()); // also when the editor has no field for what was changed
            CHECK(*WWD::GetMapObject(map, *object) == changed);
            const auto saved = Save(map);
            CHECK(history.Undo());
            CHECK(Save(map) == untouched);
            CHECK(history.Redo());
            CHECK(Save(map) == saved);
        });
    };
    auto saved = change(1, [](auto &object) { object.properties["own"]["a"][0] = 5; });
    CHECK(saved["properties"] == Json::parse(R"({"flags": 32768, "params": [7], "link": 3, "own": {"a": [5, 2]}})"));
    CHECK(saved["x"] == 10.5 && saved["rotation"] == 45);
    saved = change(1, [](auto &object) {
        object.rotation = 0, object.x = 12.25, object.properties.erase("own");
        object.properties["alive"] = true;
        object.properties["speech"] = "Hi";
        object.properties["params"] = {0, 0, 0};
    });
    CHECK(saved["properties"] == Json::parse(R"({"flags": 32768, "params": [0, 0, 0], "link": 3, "alive": true, "speech": "Hi"})"));
    CHECK(saved["x"] == 12.25 && !saved.contains("rotation"));
    saved = change(2, [](auto &object) { object.properties["params"][8] = 10, object.properties["flags"] = 3; });
    CHECK(saved["properties"] == Json::parse(R"({"flags": 3, "params": [1, 2, 3, 4, 5, 6, 7, 8, 10]})"));
    saved = change(2, [](auto &object) { object.type = "Other", object.id = 9; });
    CHECK(saved.is_null());

    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    CHECK(WWD::GetUsedObjectKeys(*map, "Long") == (std::set<std::string>{"rotation", "scale"}));
    const auto known = WWD::GetKnownProperties(*map, "Waker");
    CHECK(std::any_of(known.begin(), known.end(), [](const auto &each) { return each.name == "own" && each.empty == Json::object(); }));
    CHECK(std::any_of(known.begin(), known.end(), [](const auto &each) { return each.name == "link" && each.reference; }));
}

static void TestObjectBits(const std::string &text) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    auto *object = Find(*map, 1);
    auto shown = *WWD::GetMapObject(*map, *object);
    CHECK(shown.flipX && shown.flipY && shown.z == 3 && shown.properties["flags"] == 0);
    shown.flipX = false, shown.z = 5, shown.properties["flags"] = 7;
    CHECK(WWD::SetMapObject(*map, *object, shown) && *WWD::GetMapObject(*map, *object) == shown);
    CHECK(object->GetParam(WWD::Param_LocationZ) == 5 && !(object->GetDrawFlags() & WWD::Flag_dr_Mirror));
    const auto saved = Json::parse(Save(*map))["layers"][0]["objects"][0];
    CHECK(saved["properties"]["flags"] == (16384 | 5 * 256 | 7) && !saved.contains("z") && !saved.contains("flipY"));
}

static void TestJoinedObjects(const std::string &text) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json"));
    const auto objects = [&](int room) { return Json::parse(Save(*map))["rooms"][room]["layers"][0]["objects"]; };
    auto shown = *WWD::GetMapObject(*map, *Find(*map, 4)); // in the room 2, which is at 32, 0
    CHECK(shown.id == 4 && shown.x == 33 && shown.properties["target"] == 41);
    shown.properties["target"] = 40, shown.properties["own"] = 1;
    CHECK(WWD::SetMapObject(*map, *Find(*map, 4), shown) && *WWD::GetMapObject(*map, *Find(*map, 4)) == shown);
    CHECK(objects(1)[1] == Json::parse(R"({"id": 2, "type": "Door", "x": 1, "y": 2, "properties": {"target": 8, "own": 1}})"));
    shown = *WWD::GetMapObject(*map, *Find(*map, 3));
    CHECK(shown.properties["target"] == 99); // not a place
    shown = *WWD::GetMapObject(*map, *Find(*map, 1));
    CHECK(shown.x == 3.5 && shown.properties["minX"] == 2);
    shown.x = 35, shown.y = 34, shown.properties["minX"] = 36; // to the room 3
    CHECK(WWD::SetMapObject(*map, *Find(*map, 1), shown) && Find(*map, 1)->GetParam(WWD::Param_MinX) == 36);
    CHECK(objects(0).size() == 1 && objects(2)[0]["x"] == 3.5 && objects(2)[0]["properties"] == Json({{"minX", 4}, {"own", 1}}));
    auto *added = new WWD::Object();
    added->SetLogic("Walker");
    added->SetParam(WWD::Param_LocationX, 40);
    map->GetMainPlane()->AddObjectAndCalcID(added);
    shown = *WWD::GetMapObject(*map, *added);
    shown.properties["own"] = "new";
    CHECK(WWD::SetMapObject(*map, *added, shown) && objects(1).size() == 3 && objects(1)[2]["x"] == 8);
    CHECK(objects(1)[2]["properties"] == Json({{"own", "new"}}));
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

// What the window with properties shows is what the file has, and a change that is taken back leaves no trace.
static void CheckObjects(WWD::Parser &map, const std::string &text, const char *name) {
    for (int i = 0; i < map.GetPlanesCount(); ++i) {
        auto *plane = map.GetPlane(i);
        for (int j = 0; j < plane->GetObjectsCount(); ++j) {
            auto *object = plane->GetObjectByIterator(j);
            const auto before = *WWD::GetMapObject(map, *object);
            auto changed = before;
            changed.properties["added in a test"] = "text";
            const bool same = WWD::SetMapObject(map, *object, changed) && *WWD::GetMapObject(map, *object) == changed &&
                              WWD::SetMapObject(map, *object, before) && *WWD::GetMapObject(map, *object) == before;
            if (same) continue;
            printf("%s: properties of object %d don't survive a change\n", name, before.id);
            ++failures;
        }
    }
    if (Save(map) == text) return;
    printf("%s changes when properties of its objects are set to what they were\n", name);
    ++failures;
}

static void RoundTrip(const std::string &text, const char *name) {
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, name, nullptr, 0));
    const int rooms = static_cast<int>(map->GetFormat()->GetRooms().size());
    for (int room = 0;; ++room) {
        if (Save(*map) != text) {
            printf("%s changes when room %d is open\n", name, room);
            ++failures;
        }
        CheckObjects(*map, text, name);
        if (room + 1 >= rooms) break;
        map.reset(map->GetFormat()->OpenRoom(*map, room + 1, nullptr));
    }
}

// Every step is saved, undone and redone. Saving in between must not leave a trace of what was undone.
static void TestHistory(const std::string &text, const char *name) {
    using WWD::History, WWD::Parser;
    std::unique_ptr<Parser> map(WWD::LoadJsonMap(text, name, nullptr, 0));
    const int rooms = std::max(1, static_cast<int>(map->GetFormat()->GetRooms().size()));
    for (int room = 0; room < rooms; ++room) {
        if (room) map.reset(map->GetFormat()->OpenRoom(*map, room, nullptr));
        History history(map.get());
        const auto main = [&] { return map->GetMainPlane(); };
        std::vector<std::string> saved{Save(*map)};
        CHECK(saved[0] == text);
        const auto step = [&](const std::function<void()> &capture, const std::function<void()> &change) {
            history.Begin("Step");
            capture();
            change();
            if (history.End()) saved.push_back(Save(*map));
        };
        const auto objects = [&] { history.CaptureObjects(main()), history.CaptureProperties(); };
        if (main()->GetObjectsCount()) {
            step(objects, [&] {
                auto *object = main()->GetObjectByIterator(0);
                object->SetParam(WWD::Param_LocationX, object->GetParam(WWD::Param_LocationX) + 3);
                object->SetLogic("Changed");
                object->SetUserValue(0, 12);
                object->SetParam(WWD::Param_Smarts, 5);
            });
            step(objects, [&] { // like the windows of the editor: the changed one goes to the end
                auto *copy = new WWD::Object(main()->GetObjectByIterator(0));
                copy->SetName("copy");
                main()->DeleteObject(main()->GetObjectByIterator(0));
                main()->AddObjectAndCalcID(copy);
            });
            step(objects, [&] { main()->DeleteObject(main()->GetObjectByIterator(main()->GetObjectsCount() / 2)); });
        }
        step(objects, [&] {
            auto *object = new WWD::Object();
            object->SetLogic("New");
            main()->AddObjectAndCalcID(object);
        });
        step([&] { history.CaptureProperties(); }, [&] { map->SetStartX(map->GetStartX() + 9), map->SetStartY(5); });
        step([&] { history.CaptureProperties(); }, [&] { map->SetName("Other"), map->SetAuthor("Somebody"); });
        step([&] { history.CaptureTiles(main()); }, [&] { main()->GetTile(0, 0)->SetID(1); });
        step([&] { history.CaptureFillColor(main()); }, [&] { main()->SetFillColor(main()->GetFillColor() ^ 1); });
        for (int id = 0; id < std::min(4, map->GetTileAttribsCount()); ++id)
            step([&] { history.CaptureTileAttribs(id); },
                 [&] { map->SetTileAttribs(id, new WWD::SingleTileAttrib(16, 16, static_cast<WWD::TILE_ATTRIB>(id % 2 ? 0 : 2))); });
        step([&] { history.CapturePlanes(); }, [&] {
            auto *plane = new WWD::Plane(5, 6);
            plane->SetFlag(WWD::Flag_p_MainPlane, false);
            plane->SetName("New");
            map->AddPlane(plane);
            map->SortPlanes();
            map->UpdateMainPlane();
        });
        step([&] { history.CapturePlanes(); }, [&] { main()->Resize(main()->GetPlaneWidth() + 3, main()->GetPlaneHeight() + 2, 1, 1, false); });
        for (int i = 0; i < map->GetPlanesCount() && map->GetPlanesCount() > 1; ++i)
            if (map->GetPlane(i) != main()) {
                step([&] { history.CapturePlanes(); }, [&] { map->DeletePlane(i); });
                break;
            }
        CHECK(history.GetPosition() + 1 == saved.size() && saved.size() > 7);
        for (int time = 0; time < 2; ++time) {
            while (history.Undo())
                if (Save(*map) != saved[history.GetPosition()]) {
                    printf("%s, room %d: undoing step %d gives another map\n", name, room, int(history.GetPosition()) + 1);
                    ++failures;
                }
            CHECK(!history.GetPosition() && Save(*map) == text);
            while (history.Redo())
                if (Save(*map) != saved[history.GetPosition()]) {
                    printf("%s, room %d: redoing step %d gives another map\n", name, room, int(history.GetPosition()));
                    ++failures;
                }
            CHECK(history.GetPosition() + 1 == saved.size());
        }
        // Another room can be opened and left without losing anything of this one.
        std::unique_ptr<Parser> other(map->GetFormat()->OpenRoom(*map, (room + 1) % rooms, nullptr));
        CHECK(Save(*other) == saved.back());
        other->SetFilePath("renamed.map.json");
        map->GetFormat()->Resume(*map, *other, nullptr);
        CHECK(Save(*map) == saved.back() && !strcmp(map->GetFilePath(), "renamed.map.json"));
        while (history.Undo());
        CHECK(Save(*map) == text);
    }
}

// Keeps what the editor adds to the map, as the editor does.
class EditorData : public WWD::CustomMetaSerializer {
public:
    Json data = Json::object();

    std::string GetEditorData() override { return data.dump(); }

    void SetEditorData(const std::string &json) override { data = Json::parse(json); }
};

static void TestResume(const std::string &text) {
    EditorData first, second, again;
    std::unique_ptr<WWD::Parser> map(WWD::LoadJsonMap(text, "test.map.json", &first));
    first.data["places"] = {{{"name", "a"}, {"x", 1}, {"y", 2}}};
    std::unique_ptr<WWD::Parser> other(map->GetFormat()->OpenRoom(*map, 1, &second));
    second.data["guides"] = {{{"y", 7}}};
    second.data["places"] = {{{"name", "undone"}, {"x", 1}, {"y", 2}}};
    second.data["description"] = "new";
    second.data["toolbar"] = {{{"name", "own"}, {"object", {{"logic", "Rat"}}}}};
    map->GetFormat()->Resume(*map, *other, &again);
    CHECK(again.data["places"][0]["name"] == "a" && again.data["guides"][0]["x"] == 5 && again.data["description"] == "new");
    const auto saved = Json::parse(Save(*map));
    CHECK(saved["editor"]["rooms"]["second"] == Json({{"guides", {{{"y", 7}}}}}));
    CHECK(saved["editor"]["toolbar"] == second.data["toolbar"]); // of the whole map, not of a room
    again.data.erase("toolbar");
    CHECK(!Json::parse(Save(*map))["editor"].contains("toolbar"));
}

int main(int argc, char **argv) {
    constexpr auto game = static_cast<WWD::GAME>(3);
    constexpr auto registers = static_cast<WWD::GAME>(4), joinedRooms = static_cast<WWD::GAME>(5);
    WWD::SetRoomLinks([](WWD::GAME id) { return id == joinedRooms ? WWD::RoomLinks{"left", "right", "up", "down"} : WWD::RoomLinks{}; });
    WWD::SetGameFinder([](std::string_view id) {
        if (id == "joined" || id == "microman") return joinedRooms;
        return id == "test" || id == "lomax" ? game : id == "registers" || id == "gex" ? registers : WWD::Game_Unknown;
    });
    WWD::SetImagePrefix([](WWD::GAME id) -> std::string { return id == registers ? "GAME_" : ""; });
    WWD::SetObjectProperties([](WWD::GAME id) {
        std::vector<WWD::ObjectProperty> result;
        if (id == joinedRooms) {
            WWD::ObjectProperty minX{"minX", {"minX"}}, target{"target", {"user1"}};
            minX.types = {"Walker"}, target.types = {"Door"};
            minX.optional = target.optional = true;
            minX.axis = target.axis = "x";
            target.special = {99, -99};
            return std::vector<WWD::ObjectProperty>{minX, target};
        }
        if (id == registers) {
            WWD::ObjectProperty flags{"flags", {"userFlags"}};
            flags.optional = true;
            flags.mirror = 32768, flags.invert = 16384, flags.layer = 256, flags.layers = 16;
            WWD::ObjectProperty numbered{"registers", {"score", "speed", "health"}, true};
            numbered.numbers = {12, 13, 16};
            WWD::ObjectProperty with{"with", {"user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8"}, true, true};
            WWD::ObjectProperty text{"text", {"name"}};
            text.text = true;
            WWD::ObjectProperty width{"width", {"width"}};
            width.types = {"Door"};
            width.optional = true;
            return std::vector<WWD::ObjectProperty>{flags, numbered, with, text, width};
        }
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
        TestHistory(text, "test.map.json");
        TestResume(text);
        TestStartInRooms(text);
        TestObjects(text);
        TestFillColor(text);
        const auto registers = MapFile::ToJson(MapFile::Read(Registers, 0));
        RoundTrip(registers, "registers.map.json");
        TestHistory(registers, "registers.map.json");
        TestRegisters(registers);
        TestObjectBits(registers);
        const auto joined = MapFile::ToJson(MapFile::Read(Joined, 0));
        RoundTrip(joined, "joined.map.json");
        TestHistory(joined, "joined.map.json");
        TestJoined(joined);
        TestJoinedObjects(joined);
        TestMistakes();
        const bool onlyRoundTrip = argc > 1 && !strcmp(argv[1], "--round-trip"); // the rest takes long for big maps
        for (int i = onlyRoundTrip ? 2 : 1; i < argc; ++i) {
            std::ifstream file(argv[i], std::ios::binary);
            const std::string map{std::istreambuf_iterator<char>(file), {}};
            RoundTrip(map, argv[i]);
            if (!onlyRoundTrip) TestHistory(map, argv[i]);
        }
    } catch (const std::exception &e) {
        printf("%s\n", e.what());
        ++failures;
    }
    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
