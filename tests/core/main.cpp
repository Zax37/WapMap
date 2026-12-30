// Tests of the portable part of shared/: reading and writing the game's files has to give the same result everywhere.
#include "cANI.h"
#include "cPID.h"
#include "cREZ.h"
#include "cSFS.h"
#include "cWWD.h"
#include "commonFunc.h"
#include "fileUtils.h"
#include "../../WapMap/legacyText.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

namespace fs = std::filesystem;

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::string Read(const fs::path &path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

static void Write(const fs::path &path, const std::string &content) {
    std::ofstream(path, std::ios::binary) << content;
}

static int CountFiles(const fs::path &dir) {
    int count = 0;
    for (auto it = fs::directory_iterator(dir); it != fs::directory_iterator(); ++it)
        ++count;
    return count;
}

static uint32_t Fnv1a(const std::string &data) {
    uint32_t hash = 2166136261u;
    for (unsigned char c : data)
        hash = (hash ^ c) * 16777619u;
    return hash;
}

constexpr auto TestGame = static_cast<WWD::GAME>(1);

static std::unique_ptr<WWD::Parser> MakeMap(bool compressed) {
    auto map = std::make_unique<WWD::Parser>(TestGame, 3, 40, 30);
    map->SetFlag(WWD::Flag_w_Compress, compressed);
    map->SetName("Test map");
    map->SetAuthor("Tester");
    map->SetTilesPath("LEVEL3\\TILES");
    WWD::Plane *plane = map->GetMainPlane();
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
        plane->AddObjectAndCalcID(object);
        CHECK(object->GetParam(WWD::Param_ID) > 0); // 0 means no object where others keep an ID
        object->SetParam(WWD::Param_ID, i); // as 0.6.0 counted them, for the bytes below
    }
    map->SetTileAttribsCount(4);
    WWD::SingleTileAttrib solid(64, 64, WWD::Attrib_Solid);
    map->SetTileAttribs(2, &solid);
    return map;
}

static std::unique_ptr<WWD::Parser> LoadMap(const fs::path &path) {
    std::ifstream file(path, std::ios::binary);
    auto map = std::make_unique<WWD::Parser>();
    map->LoadFromStream(&file);
    return map;
}

static WWD::GAME LoadMapGame(const fs::path &dir) {
    const fs::path path = dir / "detected.wwd";
    MakeMap(false)->CompileToFile(path.string().c_str());
    return LoadMap(path)->GetGame();
}

static std::string Compile(WWD::Parser &map) {
    std::stringstream data(std::ios::binary | std::ios::in | std::ios::out);
    map.CompileToStream(&data);
    return data.str();
}

static void CheckMap(WWD::Parser &map) {
    CHECK(map.GetGame() == TestGame);
    CHECK(map.GetBaseLevel() == 3);
    CHECK(!strcmp(map.GetName(), "Test map"));
    CHECK(map.GetPlanesCount() == 1);
    WWD::Plane *plane = map.GetMainPlane();
    CHECK(plane && plane->GetPlaneWidth() == 40 && plane->GetPlaneHeight() == 30);
    CHECK(plane->GetTile(4, 2)->GetID() == 8);
    CHECK(plane->GetTile(1, 0)->IsFilled());
    CHECK(plane->GetTile(2, 0)->IsInvisible());
    CHECK(plane->GetObjectsCount() == 5);
    WWD::Object *object = plane->GetObjectByIterator(4);
    CHECK(!strcmp(object->GetName(), "Object4"));
    CHECK(!strcmp(object->GetLogic(), "Officer"));
    CHECK(object->GetParam(WWD::Param_LocationX) == 400);
    CHECK(object->GetParam(WWD::Param_LocationY) == -28);
    CHECK(map.GetTileAttribsCount() == 4);
    CHECK(map.GetTileAttribs(2)->getType() == WWD::AttribType_Single);
}

static void TestWwd(const fs::path &dir) {
    CHECK(LoadMapGame(dir) == WWD::Game_Unknown); // nothing is recognized without the detector
    WWD::SetGameDetector([](std::string_view path, std::string_view extension, int &level) {
        if (extension == "tst") return TestGame;
        return sscanf(std::string(path).c_str(), "LEVEL%d", &level) == 1 ? TestGame : WWD::Game_Unknown;
    });
    CHECK(LoadMapGame(dir) == TestGame);
    CHECK(WWD::GetGameTypeFromFile("missing.TST") == TestGame);
    for (bool compressed : {false, true}) {
        const fs::path path = dir / (compressed ? "compressed.wwd" : "plain.WWD");
        auto map = MakeMap(compressed);
        map->SetImageSet(0, "LEVEL3\\IMAGES");
        map->CompileToFile(path.string().c_str());
        CheckMap(*LoadMap(path));

        int level = 0;
        CHECK(WWD::GetGameTypeFromFile(path.string().c_str(), &level) == TestGame && level == 3);
    }

    // the exact bytes written by the Windows version of 0.6.0, except for the offset of the planes, which it left at 0
    const std::string bytes = Compile(*MakeMap(false));
    CHECK(bytes.size() == 8218);
    CHECK(Fnv1a(bytes) == 0xdbccac45);

    auto map = MakeMap(false);
    map->UpdateDate();
    int hour, minute, day, month, year;
    CHECK(sscanf(map->GetDate(), "%2d:%2d %2d.%2d.%4d", &hour, &minute, &day, &month, &year) == 5 && year >= 2024);

    bool thrown = false;
    try {
        MakeMap(true)->CompileToFile((dir / "missing" / "map.wwd").string().c_str());
    } catch (WWD::Exception &e) {
        thrown = e.iErrorCode == WWD::Error_SaveAccess;
    }
    CHECK(thrown);
}

// Maps keep their texts in a code page, the parser gives them in UTF-8.
static void TestWwdTexts() {
    const std::string polish = "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87", encoded = "Za\xBF\xF3\xB3\xE6";
    for (bool compressed : {false, true}) {
        LegacyText::mapCodePage = 1250;
        auto map = MakeMap(compressed);
        map->SetName(polish.c_str());
        map->SetImageSet(0, polish.c_str());
        auto *plane = new WWD::Plane(10, 10);
        plane->SetFlag(WWD::Flag_p_MainPlane, false);
        plane->SetName("Action"); // already taken
        map->AddPlane(plane);
        map->GetMainPlane()->AddImageSet(polish.c_str());
        WWD::Object *object = map->GetMainPlane()->GetObjectByIterator(1);
        object->SetName(polish.c_str());
        object->SetLogic(polish.c_str());
        object->SetImageSet(polish.c_str());
        object->SetAnim(polish.c_str());
        object->SetMeta(7);
        const std::string bytes = Compile(*map);
        CHECK(bytes.substr(16, 7) == encoded + '\0');

        const auto check = [&](const std::string &expected) {
            std::stringstream stream(bytes, std::ios::binary | std::ios::in);
            WWD::Parser loaded;
            loaded.LoadFromStream(&stream);
            CHECK(loaded.GetName() == expected && loaded.GetImageSet(0) == expected);
            CHECK(loaded.GetMainPlane()->GetImageSet(1) == expected);
            WWD::Object *copy = loaded.GetMainPlane()->GetObjectByIterator(1);
            CHECK(copy->GetName() == expected && copy->GetLogic() == expected);
            CHECK(copy->GetImageSet() == expected && copy->GetAnim() == expected);
            CHECK(copy->GetMeta() && copy->GetMeta()->locationListIndex == 7);
            CHECK(loaded.GetMainPlane()->GetObjectsCount() == 5 && loaded.GetTileAttribsCount() == 4);
            CHECK(!strcmp(loaded.GetPlane(0)->GetName(), "Action") && !strcmp(loaded.GetPlane(1)->GetName(), "Action (2)"));
        };
        check(polish);
        LegacyText::mapCodePage = 0; // leaves the bytes alone
        check(encoded);
    }

    // the longest names fill the whole field, like in the files made by other programs
    auto map = MakeMap(false);
    map->SetName(std::string(80, 'x').c_str());
    CHECK(Compile(*map).substr(16, 65) == std::string(64, 'x') + 'T');
}

// New rows and columns can be added on each side, and what was on the plane stays in its place.
static void TestResize() {
    auto map = MakeMap(false);
    WWD::Plane *plane = map->GetMainPlane();
    std::vector<int> before;
    for (int i = 0; i < 40 * 30; ++i) before.push_back(plane->GetTile(i)->IsInvisible() ? -1 : plane->GetTile(i)->IsFilled() ? -2 : plane->GetTile(i)->GetID());
    plane->Resize(45, 36, 2, 4);
    CHECK(plane->GetPlaneWidth() == 45 && plane->GetPlaneHeight() == 36);
    bool same = true;
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 40; ++x) {
            WWD::Tile *tile = plane->GetTile(x + 2, y + 4);
            same = same && (tile->IsInvisible() ? -1 : tile->IsFilled() ? -2 : tile->GetID()) == before[y * 40 + x];
        }
    CHECK(same);
}

// The data of the editor is at the end of the file, also when the map isn't compressed.
static void TestEditorData() {
    class Serializer : public WWD::CustomMetaSerializer {
    public:
        void SerializeTo(std::iostream *stream) override { stream->write("EDITOR", 6); }
        void DeserializeFrom(std::istream *stream) override {
            char data[7] = {};
            stream->seekg(-6, std::ios::end);
            stream->read(data, 6);
            size = strcmp(data, "EDITOR") ? 0 : 6;
        }
        unsigned int getSize() override { return size; }
        unsigned int size = 0;
    };
    for (bool compressed : {false, true}) {
        Serializer serializer;
        auto map = MakeMap(compressed);
        map->SetCustomMetaSerializer(&serializer);
        std::istringstream data(Compile(*map), std::ios::binary);
        WWD::Parser loaded(&serializer);
        loaded.LoadFromStream(&data);
        CHECK(serializer.size == 6);
        CheckMap(loaded);
    }
}

static void TestAtomicWrite(const fs::path &dir) {
    const fs::path path = dir / "map.wwd";
    const std::string name = path.string();
    bool backupFailed = true;

    CHECK(SHR::WriteFileAtomically(name, "1", 2, &backupFailed) && !backupFailed);
    CHECK(CountFiles(dir) == 1);
    for (const char *content : {"2", "3", "4"})
        CHECK(SHR::WriteFileAtomically(name, content, 2, &backupFailed) && !backupFailed);
    CHECK(Read(path) == "4");
    CHECK(Read(name + ".bak") == "3");
    CHECK(Read(name + ".bak2") == "2");
    CHECK(CountFiles(dir) == 3);

    // lowering the limit removes the backups above it, no limit leaves them alone
    CHECK(SHR::WriteFileAtomically(name, "5", 1));
    CHECK(Read(name + ".bak") == "4" && CountFiles(dir) == 2);
    CHECK(SHR::WriteFileAtomically(name, "6", 0));
    CHECK(Read(path) == "6" && Read(name + ".bak") == "4" && CountFiles(dir) == 2);

    const std::string big(3 << 20, '\n');
    CHECK(SHR::WriteFileAtomically(name, big, 0) && Read(path) == big);

    // a failed save leaves nothing behind
    fs::create_directories(dir / "taken" / "content");
    CHECK(!SHR::WriteFileAtomically((dir / "taken").string(), "x", 1));
    CHECK(CountFiles(dir) == 3 && fs::is_directory(dir / "taken" / "content"));

#ifndef _WIN32
    fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write);
    CHECK(SHR::WriteFileAtomically(name, "7", 0));
    CHECK(fs::status(path).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
#endif

    CHECK(std::abs(difftime(SHR::GetFileModificationTime(name), time(nullptr))) < 60);
    CHECK(SHR::GetFileModificationTime((dir / "missing").string()) == 0);
}

static void TestCopyDir(const fs::path &dir) {
    fs::create_directories(dir / "source" / "IMAGES" / "OFFICER");
    fs::create_directories(dir / "source" / "EMPTY");
    Write(dir / "source" / "a.txt", "new");
    Write(dir / "source" / "IMAGES" / "OFFICER" / "FRAME001.PID", "pid");
    fs::create_directories(dir / "dest");
    Write(dir / "dest" / "a.txt", "old");
    Write(dir / "dest" / "b.txt", "kept");

    SHR::CopyDirR((dir / "source").string().c_str(), (dir / "dest").string().c_str());
    CHECK(Read(dir / "dest" / "a.txt") == "new");
    CHECK(Read(dir / "dest" / "b.txt") == "kept");
    CHECK(Read(dir / "dest" / "IMAGES" / "OFFICER" / "FRAME001.PID") == "pid");
    CHECK(fs::is_directory(dir / "dest" / "EMPTY"));

    // into its own subdirectory and from one that doesn't exist
    fs::create_directories(dir / "source" / "inner");
    SHR::CopyDirR((dir / "source").string().c_str(), (dir / "source" / "inner").string().c_str());
    CHECK(Read(dir / "source" / "inner" / "a.txt") == "new");
    CHECK(!fs::exists(dir / "source" / "inner" / "inner" / "a.txt"));
    SHR::CopyDirR((dir / "missing").string().c_str(), (dir / "dest").string().c_str());
}

static void Put(std::string &out, uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out += char(value >> (8 * i));
}

static void TestRez(const fs::path &dir) {
    const std::string content = "hello";
    const uint32_t dataStart = 200;
    std::string subdir;
    Put(subdir, 0);
    Put(subdir, dataStart);
    Put(subdir, content.size());
    Put(subdir, 0);
    Put(subdir, 7);
    subdir += std::string("VAW\0", 4);
    Put(subdir, 0);
    subdir += std::string("HI") + '\0' + '\0';

    std::string root;
    Put(root, 1);
    const uint32_t subdirStart = dataStart + content.size();
    Put(root, subdirStart);
    Put(root, subdir.size());
    Put(root, 0);
    root += std::string("SOUNDS") + '\0';

    std::string rez = "\r\n" + std::string(60, 'e') + "\r\n" + std::string(60, 'c') + "\r\n\x1a";
    Put(rez, 1);
    Put(rez, subdirStart + subdir.size());
    Put(rez, root.size());
    rez.resize(dataStart);
    rez += content + subdir + root;
    Write(dir / "test.rez", rez);

    REZ::Parser parser((dir / "test.rez").string().c_str());
    CHECK(parser.GetRoot()->GetFilesCountR() == 1);
    for (const char *name : {"sounds/hi.wav", "SOUNDS\\HI.WAV", "/Sounds/Hi.wav"}) {
        REZ::Element *element = parser.GetRoot()->GetElement(name);
        CHECK(element && element->IsFile());
        if (!element) continue;
        int size = 0;
        char *data = (char *) ((REZ::File *) element)->GetData(&size);
        CHECK(std::string(data, size) == content);
        delete[] data;
    }
    CHECK(parser.GetRoot()->GetElement("sounds/other.wav") == nullptr);
    CHECK(parser.GetActualModTime() != 0);
}

static void TestImages(const fs::path &dir) {
    for (int flags : {0, int(PID::Flag_Compression)}) {
        PID::Image image(70, 5);
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 70; ++x)
                image.SetColorIdAt(x, y, y == 2 ? 200 : x < 30 ? 0 : x);
        image.SetFlags(PID::FLAGS(flags));
        const std::string path = (dir / "test.pid").string();
        image.Save(path.c_str());

        PID::Palette palette;
        PID::Image loaded(path.c_str(), &palette);
        CHECK(loaded.GetWidth() == 70 && loaded.GetHeight() == 5);
        bool same = true;
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 70; ++x)
                same &= loaded.GetColorIdAt(x, y) == image.GetColorIdAt(x, y);
        CHECK(same);
        CHECK(loaded.GetColorAt(69, 0) == 0xFF454545u);

        DWORD pixels[70 * 5 + 1];
        pixels[70 * 5] = 0xCDCDCDCD;
        loaded.RenderTo(pixels);
        CHECK(pixels[0] == 0x00FFFFFFu && pixels[69] == 0xFF454545u && pixels[70 * 5] == 0xCDCDCDCDu);
    }

    std::string ani;
    for (uint32_t value : {32u, 0u, 0u, 1u, 4u, 0u, 0u, 0u})
        Put(ani, value);
    ani += "GAME";
    const short frame[] = {0, 0, 0, 0, 12, 100, 0, 0, 0, 0};
    ani.append((const char *) frame, sizeof(frame));
    ANI::Animation animation(ani.data(), ani.size());
    CHECK(animation.Valid() && animation.GetFramesCount() == 1);
    CHECK(!strcmp(animation.GetImageset(), "GAME"));
    CHECK(animation.GetFrame(0)->GetImageID() == 12 && animation.GetFrame(0)->GetDuration() == 100);
}

static void TestSfs() {
    cSFS_Repository repository(WAPMAP_DATA_SFS);
    CHECK(repository.GetFilesNumTotal() > 0);

    // the templates of Claw levels 1-14, loaded and saved again without compression by the Windows version of 0.6.0
    const uint32_t hashes[] = {
        0x88b9850a, 0x61945fa8, 0xfa07012f, 0x6a591b2f, 0x8ae0b4e0, 0x3a4e5357, 0x43aebf77,
        0x4f4e53b6, 0x6d2b73de, 0xcc0e13c9, 0xafc66d92, 0xab490ba7, 0x3f279a69, 0x74828b60
    };
    for (int i = 0; i < 14; ++i) {
        int size = 0;
        char *data = repository.GetFileAsRawData(("lvl" + std::to_string(i + 1) + ".wms").c_str(), &size);
        CHECK(data != nullptr);
        if (!data) continue;
        std::istringstream stream(std::string(data, size), std::ios::binary);
        delete[] data;
        WWD::Parser map;
        map.LoadFromStream(&stream);
        map.SetFlag(WWD::Flag_w_Compress, false);
        CHECK(Fnv1a(Compile(map)) == hashes[i]);
    }
}

// Conversions like %d in the order they appear.
static std::string Conversions(const std::string &text) {
    std::string result;
    for (size_t i = 0; i + 1 < text.size(); ++i) {
        if (text[i] != '%') continue;
        const size_t end = text.find_first_not_of("0123456789.", i + 1);
        if (end != std::string::npos && strchr("dsf%", text[end])) result += text.substr(i, end - i + 1), i = end;
    }
    return result;
}

static void TestLanguages() {
    using Texts = std::map<std::string, std::string>;
    const auto load = [](const char *name) {
        std::istringstream file(Read(fs::path(WAPMAP_LANG_DIR) / name));
        Texts texts;
        std::string line, section;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t separator = line.find('=');
            if (!line.empty() && line[0] == '[') section = line.substr(1, line.find(']') - 1);
            else if (separator != std::string::npos)
                texts[section + '.' + line.substr(0, line.find_last_not_of(' ', separator - 1) + 1)] = line.substr(separator + 1);
        }
        return texts;
    };
    const Texts english = load("English.ini");
    CHECK(english.size() > 1000);
    for (const char *name : {"Polski.ini", "Russian.ini", "Spanish.ini"}) {
        const Texts texts = load(name);
        for (const auto &[key, text] : english) {
            const auto it = texts.find(key);
            const char *problem = it == texts.end() ? "missing" : !LegacyText::IsUtf8(it->second) ? "not UTF-8"
                    : Conversions(it->second) != Conversions(text) ? "different values than in English" : nullptr;
            if (problem) printf("%s: %s: %s\n", name, key.c_str(), problem);
            CHECK(!problem);
        }
    }

    // The fonts used in Russian have all the characters of its texts.
    cSFS_Repository repository(WAPMAP_DATA_SFS);
    for (const char *name : {"16px_r.fnt", "20px_r.fnt"}) {
        int size = 0;
        const std::unique_ptr<char[]> data(repository.GetFileAsRawData(name, &size));
        CHECK(data != nullptr);
        if (!data) continue;
        bool characters[256] = {};
        std::istringstream file(std::string(data.get(), size));
        for (std::string line; std::getline(file, line);)
            if (line.rfind("Char=", 0) == 0)
                characters[line[5] == '"' ? static_cast<unsigned char>(line[6]) : std::stoi(line.substr(5, 2), nullptr, 16)] = true;
        for (const auto &[key, text] : load("Russian.ini")) {
            bool substituted = false, complete = true;
            for (const char c : LegacyText::FromUtf8(text, 1251, &substituted)) complete &= characters[static_cast<unsigned char>(c)];
            if (substituted || !complete) printf("%s can't show %s\n", name, key.c_str());
            CHECK(!substituted && complete);
        }
    }
}

int main() {
    const fs::path dir = fs::temp_directory_path() / ("wapcore-" + std::to_string(time(nullptr)));
    int number = 0;
    for (void (*test)(const fs::path &) : {TestWwd, TestAtomicWrite, TestCopyDir, TestRez, TestImages}) {
        const fs::path testDir = dir / std::to_string(number++);
        fs::create_directories(testDir);
        test(testDir);
    }
    TestWwdTexts();
    TestResize();
    TestEditorData();
    TestSfs();
    TestLanguages();
    fs::remove_all(dir);

    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
