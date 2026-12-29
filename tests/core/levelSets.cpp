// Maps with files from many levels of the game, as the editor opens, changes and saves them.
#include "jsonMap.h"
#include "mapFile.h"
#include <cstdio>
#include <memory>
#include <sstream>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using engine::map::Json;
using Map = std::unique_ptr<WWD::Parser>;

static std::string Text(const char *tail) {
    return MapFile::ToJson(MapFile::Read(std::string(R"({"format": "map", "version": 2, "game": "test", )") + tail + "}", 0));
}

// The front layer uses level 3 and the main one level 5.
static const std::string Mixed = Text(R"("name": "Custom - Level 2",
  "tiles": {"1": {"collision": 1}, "65540": {"collision": 2}},
  "layers": [
    {"name": "Action", "main": true, "tileSize": [64, 64], "tileSets": ["ACTION", "LEVEL5_ACTION"],
     "tiles": [[1, 65540, 65541, -1, -2]],
     "objects": [{"id": 1, "type": "Officer", "x": 1, "y": 2, "image": "LEVEL_OFFICER"},
                 {"id": 2, "type": "Thing", "x": 1, "y": 2, "image": "LEVEL7_THING", "animation": "GAME_CYCLE"}]},
    {"name": "Front", "tileSize": [64, 64], "tileSets": ["ACTION", "LEVEL3_ACTION"], "tiles": [[1, 65541]]}
  ])");

static std::string Save(WWD::Parser &map) {
    std::stringstream stream;
    map.CompileToStream(&stream);
    return stream.str();
}

static Map Open(const std::string &text) { return Map(WWD::LoadJsonMap(text, "test.map.json")); }

static Map With(const Map &map, const std::set<int> &levels) {
    return Map(map->GetFormat()->OpenWithLevels(*map, levels, nullptr));
}

static int Collision(WWD::Parser &map, int id) {
    auto *attribute = map.GetTileAttribs(id); // null after the last one that means something
    return attribute ? static_cast<WWD::SingleTileAttrib *>(attribute)->getAttrib() : 0;
}

// The parser's id of a tile from another level.
static int Id(WWD::Parser &map, const std::string &set, int number) {
    const auto *info = WWD::GetJsonMapInfo(map);
    for (const auto &[shown, sets] : info->joinedSets)
        for (size_t i = 0; i < sets.size(); ++i)
            if (sets[i] == set) return info->numbers.ToId(static_cast<int>(i) << 16 | number);
    return -1;
}

static void TestNames() {
    const LevelSets::Rules rules{14, "LEVEL%d_", {}};
    CHECK(LevelSets::LevelOf("LEVEL5_OFFICER", rules) == 5 && LevelSets::LevelOf("LEVEL14_X", rules) == 14);
    for (const char *name : {"LEVEL_OFFICER", "LEVEL15_X", "LEVEL05_X", "LEVEL0_X", "LEVEL5", "GAME_LEVEL5_X", "", "LEVEL99999999999_X"})
        CHECK(!LevelSets::LevelOf(name, rules));
    CHECK(!LevelSets::LevelOf("LEVEL5_X", {14, "", {}}));
}

static void TestBaseLevel() {
    const auto level = [](const char *rest) { return Open(Text((std::string(rest) + R"(, "layers": [{"tileSize": [64, 64], "tiles": [[0]]}])").c_str()))->GetBaseLevel(); };
    CHECK(level(R"("name": "Claw - Level 9")") == 9);
    CHECK(level(R"("name": "Level 9", "properties": {"baseLevel": 4})") == 4);
    CHECK(level(R"("name": "Level 99")") == 0 && level(R"("name": "Mine")") == 0);
    CHECK(level(R"("name": "Level 9", "resources": {"tiles": "\\LEVEL3\\TILES"})") == 3);
}

static void TestUnchanged() {
    const auto map = Open(Mixed);
    CHECK(Save(*map) == Mixed && Save(*map) == Mixed);
    CHECK((map->GetFormat()->GetLevels() == std::set<int>{3, 5, 7}));
    CHECK((map->GetFormat()->GetUsedLevels(*map) == std::set<int>{3, 5, 7}));
    CHECK(!strcmp(map->GetPlane(0)->GetImageSet(0), "ACTION") && !strcmp(map->GetPlane(1)->GetImageSet(0), "ACTION"));
    CHECK(map->GetPlane(0)->GetTile(1, 0)->GetID() == Id(*map, "LEVEL5_ACTION", 4));
    CHECK(map->GetPlane(1)->GetTile(1, 0)->GetID() == Id(*map, "LEVEL3_ACTION", 5));
    // What the used tiles mean is in the file, for the others it's taken from their levels.
    CHECK(Collision(*map, Id(*map, "LEVEL5_ACTION", 4)) == 2 && Collision(*map, Id(*map, "LEVEL5_ACTION", 5)) == 0);
    CHECK(Collision(*map, Id(*map, "LEVEL5_ACTION", 6)) == 4);
    // Choosing more levels doesn't write anything by itself.
    const auto more = With(map, {1, 2, 4, 14, 15});
    CHECK((more->GetFormat()->GetLevels() == std::set<int>{1, 3, 4, 5, 7, 14})); // 2 is the base level
    CHECK(Save(*more) == Mixed && Id(*more, "LEVEL14_ACTION", 0) > 0);
}

static void TestPainting() {
    const auto map = With(Open(Mixed), {4});
    auto *main = map->GetPlane(0);
    main->GetTile(3, 0)->SetID(static_cast<short>(Id(*map, "LEVEL4_ACTION", 6)));
    main->GetTile(4, 0)->SetID(static_cast<short>(Id(*map, "LEVEL4_ACTION", 7)));
    auto saved = Json::parse(Save(*map));
    // Sets are in the order of levels, so tiles of level 5 have other numbers now.
    CHECK(saved["layers"][0]["tileSets"] == Json({"ACTION", "LEVEL4_ACTION", "LEVEL5_ACTION"}));
    CHECK(saved["layers"][0]["tiles"][0] == Json({1, 131076, 131077, 65542, 65543}));
    CHECK(saved["layers"][1] == Json::parse(Mixed)["layers"][1]);
    CHECK(saved["tiles"] == Json({{"1", {{"collision", 1}}}, {"65542", {{"collision", 4}}}, {"131076", {{"collision", 2}}}}));

    // The set goes away with its last tile.
    main->GetTile(1, 0)->SetInvisible();
    main->GetTile(2, 0)->SetInvisible();
    saved = Json::parse(Save(*map));
    CHECK(saved["layers"][0]["tileSets"] == Json({"ACTION", "LEVEL4_ACTION"}));
    CHECK(saved["layers"][0]["tiles"][0] == Json({1, -1, -1, 65542, 65543}));
}

static void TestTileMeaning() {
    const auto map = Open(Mixed);
    WWD::SingleTileAttrib clear(64, 64, WWD::Attrib_Clear);
    map->SetTileAttribs(Id(*map, "LEVEL5_ACTION", 6), &clear);
    map->GetPlane(0)->GetTile(0, 0)->SetID(static_cast<short>(Id(*map, "LEVEL5_ACTION", 6)));
    const auto text = Save(*map);
    CHECK(!Json::parse(text)["tiles"].contains("65542"));
    const auto again = Open(text);
    CHECK(Collision(*again, Id(*again, "LEVEL5_ACTION", 6)) == 0);
}

static void TestLayers() {
    const auto map = Open(Mixed);
    auto *front = map->GetPlane(1);
    front->ClearImageSets();
    front->AddImageSet("BACK");
    const auto saved = Json::parse(Save(*map));
    CHECK(saved["layers"][1]["tileSets"] == Json({"BACK", "LEVEL3_BACK"}) && saved["layers"][1]["tiles"][0] == Json({1, 65541}));

    // Each layer has its own set.
    const auto plain = Text(R"("name": "Level 1", "layers": [
      {"name": "Back", "tileSize": [64, 64], "tileSets": ["BACK"], "tiles": [[1]]},
      {"name": "Action", "main": true, "tileSize": [64, 64], "tileSets": ["ACTION"], "tiles": [[2]]}])");
    const auto two = Open(plain);
    CHECK(!strcmp(two->GetPlane(0)->GetImageSet(0), "BACK") && !strcmp(two->GetPlane(1)->GetImageSet(0), "ACTION"));
    CHECK(Save(*two) == plain && Save(*With(two, {5})) == plain);

    // Sets put together by hand stay as they are.
    const auto odd = Text(R"("name": "Level 1", "layers": [
      {"tileSize": [64, 64], "tileSets": ["ACTION", "MINE", "LEVEL5_BACK"], "tiles": [[1, 65537, 131073]]}])");
    const auto joined = Open(odd);
    CHECK(!strcmp(joined->GetPlane(0)->GetImageSet(0), "ACTION+MINE+LEVEL5_BACK"));
    CHECK(Save(*joined) == odd && Save(*With(joined, {7})) == odd);
}

static void TestLayersWithoutSets() {
    const auto text = Text(R"("name": "Level 1", "layers": [
      {"name": "Back", "tileSize": [64, 64], "tileSets": ["BACK"], "tiles": [[1]]},
      {"name": "Snow", "tileSize": [64, 64], "tiles": [[-1, 3]]},
      {"name": "Action", "main": true, "tileSize": [64, 64], "tileSets": ["ACTION"], "tiles": [[2]]}])");
    const auto map = Open(text);
    CHECK(map->GetPlane(1)->GetImageSetsCount() == 0);
    CHECK(Save(*map) == text && Save(*With(map, {5})) == text);
    map->GetPlane(1)->AddImageSet("ACTION");
    CHECK(Json::parse(Save(*map))["layers"][1]["tileSets"] == Json({"ACTION"}));
    map->GetPlane(0)->ClearImageSets();
    CHECK(!Json::parse(Save(*map))["layers"][0].contains("tileSets"));
}

static void TestUnnamedSets() {
    const auto text = Text(R"("name": "Level 1", "layers": [
      {"name": "Action", "main": true, "tileSize": [64, 64], "tileSets": ["ACTION", "", ""], "tiles": [[2, -1]]}])");
    const auto map = Open(text);
    CHECK(!strcmp(map->GetPlane(0)->GetImageSet(0), "ACTION") && Save(*map) == text);
    const auto more = With(map, {5});
    more->GetPlane(0)->GetTile(1, 0)->SetID(static_cast<short>(Id(*more, "LEVEL5_ACTION", 6)));
    const auto saved = Json::parse(Save(*more));
    CHECK(saved["layers"][0]["tileSets"] == Json({"ACTION", "LEVEL5_ACTION"}) && saved["layers"][0]["tiles"][0] == Json({2, 65542}));
    // One that a tile is from stays.
    const auto used = Text(R"("name": "Level 1", "layers": [
      {"name": "Action", "main": true, "tileSize": [64, 64], "tileSets": ["ACTION", "", ""], "tiles": [[2, 65537]]}])");
    CHECK(Save(*Open(used)) == used);
}

static void TestManyTiles() {
    std::set<int> all;
    for (int level = 1; level <= 14; ++level) all.insert(level);
    const auto open = [](int first, const char *sets, int further) {
        return Open(Text((R"("name": "Level 1", "layers": [{"name": "Action", "main": true, "tileSize": [64, 64], "tileSets": )" +
                          std::string(sets) + ", \"tiles\": [[" + std::to_string(first) + ", " + std::to_string(further) + "]]}]").c_str()));
    };
    for (int highest : {2659, 12000, 32768 - 13 * 8}) {
        const auto map = open(highest, "[\"ACTION\"]", -1);
        const auto more = With(map, all);
        CHECK(Save(*more) == Save(*map) && more->GetPlane(0)->GetTile(0, 0)->GetID() == highest);
        more->GetPlane(0)->GetTile(1, 0)->SetID(static_cast<short>(Id(*more, "LEVEL14_ACTION", 6)));
        CHECK(Json::parse(Save(*more))["layers"][0]["tiles"][0] == Json({highest, 65542}));
    }
    const auto further = With(open(1, "[\"ACTION\", \"LEVEL5_ACTION\"]", 65536 + 2400), all);
    CHECK(Json::parse(Save(*further))["layers"][0]["tiles"][0] == Json({1, 65536 + 2400}));
    bool failed = false;
    try {
        With(open(32767, "[\"ACTION\"]", -1), {5});
    } catch (const WWD::JsonMapError &error) {
        failed = error.reason == WWD::JsonMapError::TooBig;
    }
    CHECK(failed);
}

static void TestResuming() {
    const auto map = Open(Mixed);
    const auto more = With(map, {3, 5, 8});
    CHECK(more->GetFormat()->GetLevels().contains(8) && !map->GetFormat()->GetLevels().contains(8));
    map->GetFormat()->Resume(*map, *more, nullptr);
    CHECK(Save(*map) == Mixed);
}

int main() {
    constexpr auto game = static_cast<WWD::GAME>(3);
    WWD::SetGameFinder([](std::string_view id) { return id == "test" ? game : WWD::Game_Unknown; });
    WWD::SetGameDetector([](std::string_view path, std::string_view, int &level) {
        if (path != "\\LEVEL3\\TILES") return WWD::Game_Unknown;
        level = 3;
        return game;
    });
    WWD::SetLevelRules([](WWD::GAME) {
        return LevelSets::Rules{14, "LEVEL%d_", [](int) {
            return Text(R"("tiles": {"4": {"collision": 3}, "5": {"collision": 3}, "6": {"collision": 4}},
              "layers": [{"tileSize": [64, 64], "tileSets": ["ACTION"], "tiles": [[4]]}])");
        }};
    });
    try {
        TestNames();
        TestBaseLevel();
        TestUnchanged();
        TestPainting();
        TestTileMeaning();
        TestLayers();
        TestLayersWithoutSets();
        TestUnnamedSets();
        TestManyTiles();
    TestResuming();
    } catch (const std::exception &e) {
        printf("%s\n", e.what());
        ++failures;
    }
    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
