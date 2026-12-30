// The editor's way to the common map format: a WWD made by the editor has to come back the same.
#include "cWWD.h"
#include "mapFile.h"
#include "../../WapMap/legacyText.h"

#include <cstdio>
#include <memory>
#include <sstream>

using engine::map::Json;
using engine::map::Loss;

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::string Int(int value) {
    return {reinterpret_cast<const char *>(&value), 4};
}

static std::string Block(char type, const std::string &data) {
    return type + Int(int(data.size())) + data;
}

static std::string Compile(WWD::Parser &map) {
    std::stringstream data(std::ios::binary | std::ios::in | std::ios::out);
    map.CompileToStream(&data);
    return data.str();
}

static std::string Recompile(const std::string &bytes) {
    std::stringstream data(bytes, std::ios::binary | std::ios::in);
    WWD::Parser map;
    map.LoadFromStream(&data);
    return Compile(map);
}

static std::string MakeWwd(bool compressed) {
    WWD::Parser map(static_cast<WWD::GAME>(1), 3, 40, 30);
    map.SetFlag(WWD::Flag_w_Compress, compressed);
    map.SetName("Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87");
    map.SetAuthor("Tester");
    map.SetTilesPath("LEVEL3\\TILES");
    WWD::Plane *plane = map.GetMainPlane();
    plane->AddImageSet("ACTION");
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 40; ++x)
            if ((x + y) % 3 == 0) plane->GetTile(x, y)->SetID(x * y);
            else if ((x + y) % 3 == 1) plane->GetTile(x, y)->SetFilled();
    for (int i = 0; i < 5; ++i) {
        auto *object = new WWD::Object();
        object->SetName(("Object" + std::to_string(i)).c_str());
        object->SetLogic("Officer");
        object->SetImageSet("LEVEL_OFFICER");
        object->SetParam(WWD::Param_LocationX, 100 * i);
        object->SetParam(WWD::Param_LocationY, -7 * i);
        object->SetParam(WWD::Param_MinX, i);
        if (i == 2) object->SetMeta(200);
        plane->AddObjectAndCalcID(object);
    }
    map.SetTileAttribsCount(4);
    WWD::SingleTileAttrib solid(64, 64, WWD::Attrib_Solid);
    map.SetTileAttribs(2, &solid);
    return Compile(map);
}

static void TestWwd() {
    for (bool compressed : {false, true}) {
        const std::string bytes = MakeWwd(compressed);
        std::vector<Loss> losses;
        const auto map = MapFile::Read(bytes, 1250, &losses);
        CHECK(map.name == "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87" && map.rooms[0].layers.size() == 1);
        const auto &layer = map.rooms[0].layers[0];
        CHECK(layer.main && layer.tile(4, 2) == 8 && layer.tile(1, 0) == engine::map::FillTile);
        CHECK(layer.objects.size() == 5 && layer.objects[2].name == "Object2" && layer.objects[2].x == 200);
        CHECK(layer.objects[4].properties["minX"] == 4 && !layer.objects[4].properties.contains("score"));
        CHECK(map.tiles.at(2).collision == 1 && map.editor.empty());

        const std::string json = MapFile::ToJson(map);
        CHECK(MapFile::Read(json, 1250) == map);
        const std::string back = MapFile::ToWwd(MapFile::Read(json, 1250), 1250, losses);
        CHECK(losses.empty());
        CHECK(Recompile(back) == Recompile(bytes));
        CHECK(MapFile::Read(back, 1250) == map);
    }

    std::string old = MakeWwd(false); // like the new maps of 0.6.0
    old.replace(offsetof(WWDHeader, planesStart), 4, Int(0));
    CHECK(MapFile::Read(old, 1250) == MapFile::Read(MakeWwd(false), 1250));

    std::string cyrillic = MakeWwd(false);
    cyrillic.replace(offsetof(WWDHeader, name), 3, "\xCA\xEE\0", 3);
    CHECK(MapFile::Read(cyrillic, 1251).name == "\xD0\x9A\xD0\xBE");
}

static void TestEditorData() {
    const std::string header = Int(77) + "0.6.0" + '\0' + Int(3) + "1.2" + '\0' + "\xB3\xF3" + '\0';
    const std::string guides = Int(2) + '\1' + Int(480) + '\0' + Int(-640);
    const std::string places = Int(1) + "Boss" + '\0' + Int(100) + Int(200);
    const std::string toolbar = std::string(R"([{"name":"łó","object":{"logic":"Rat","x":5}}])") + '\0';
    const std::string blocks = Block(2, header) + Block(3, guides) + Block(4, places) + Block(5, toolbar);
    const std::string size = Int(int(9 + 9 + blocks.size() + 9 + 10));
    const std::string meta = "<wm_meta>" + Block(0, size) + blocks + Block(1, size) + "</wm_meta>";

    for (bool compressed : {false, true}) {
        const auto map = MapFile::Read(MakeWwd(compressed) + meta, 1250);
        CHECK(map.editor == Json::parse(R"({
            "program": {"name": "WapMap", "version": "0.6.0", "build": 77},
            "version": "1.2", "build": 3, "description": "łó",
            "guides": [{"y": 480}, {"x": -640}],
            "places": [{"name": "Boss", "x": 100, "y": 200}],
            "toolbar": [{"name": "łó", "object": {"logic": "Rat", "x": 5}}]
        })"));
        std::vector<Loss> losses;
        const auto back = MapFile::ToWwd(MapFile::Read(MapFile::ToJson(map), 1250), 1250, losses);
        CHECK(losses.empty() && back.ends_with(meta));
    }

    // damaged ones give what they can
    for (size_t cut = 1; cut < meta.size(); ++cut) MapFile::Read(MakeWwd(false) + meta.substr(cut), 1250);
    for (size_t i = 0; i < meta.size(); ++i) {
        std::string damaged = meta;
        damaged[i] = char(0xFF);
        MapFile::Read(MakeWwd(false) + damaged, 1250);
    }

    auto map = MapFile::Read(MakeWwd(false), 1250);
    map.editor = Json::parse(R"({"zoom": 2, "guides": [{"x": 1.5}, {"x": 5, "colour": 1}], "description": "ж",
        "places": 3, "version": 7})");
    std::vector<Loss> losses;
    const auto again = MapFile::Read(MapFile::ToWwd(map, 1250, losses), 1250);
    CHECK(again.editor["guides"] == Json::parse(R"([{"x": 5}])"));
    std::string lost;
    for (const auto &loss : losses) lost += loss.detail + ' ';
    CHECK(lost == "ж editor.guides editor.guides.colour editor.zoom editor.places editor.version ");
}

static void TestErrors() {
    for (const std::string bytes : {"", "{", "{}", "abc", R"({"format": "map", "version": 1})"}) {
        bool thrown = false;
        try {
            MapFile::Read(bytes, 0);
        } catch (const engine::map::Error &) {
            thrown = true;
        }
        CHECK(thrown);
    }
}

// Gruntz has attributes above 255.
static void TestAttributes() {
    WWD::Parser map(static_cast<WWD::GAME>(1), 3, 4, 3);
    map.SetTileAttribsCount(3);
    WWD::SingleTileAttrib brick(32, 32, static_cast<WWD::TILE_ATTRIB>(301));
    map.SetTileAttribs(0, &brick);
    WWD::MaskTileAttrib mask(32, 32);
    mask.setArea(2, 3, 10, 20, static_cast<WWD::TILE_ATTRIB>(200));
    map.SetTileAttribs(1, &mask);
    std::stringstream data(Compile(map), std::ios::binary | std::ios::in);
    WWD::Parser read;
    read.LoadFromStream(&data);
    CHECK(static_cast<WWD::SingleTileAttrib *>(read.GetTileAttribs(0))->getAttrib() == 301);
    CHECK(read.GetTileAttribs(1)->getType() == WWD::AttribType_Mask && !(*read.GetTileAttribs(1) != mask));
}

int main() {
    LegacyText::mapCodePage = 1250;
    TestWwd();
    TestAttributes();
    TestEditorData();
    TestErrors();
    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
