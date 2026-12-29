// The files that a map has of its own, as Claw 2 keeps them.
#include "assetBundle.h"
#include "cANI.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <zlib.h>

namespace fs = std::filesystem;

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void Write(const fs::path &path, const std::string &content) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << content;
}

static std::string Big(unsigned value) {
    return {char(value >> 24), char(value >> 16), char(value >> 8), char(value)};
}

static std::string Little(unsigned value, int bytes) {
    std::string out;
    for (int i = 0; i < bytes; ++i) out.push_back(char(value >> i * 8));
    return out;
}

// 4x4; the pixel's red is x, green is y and alpha is 0 on the diagonal.
static std::string MakePng() {
    std::string raw;
    for (int y = 0; y < 4; ++y) {
        raw.push_back('\0');
        for (int x = 0; x < 4; ++x) raw += {char(x), char(y), char(200), char(x == y ? 0 : 255)};
    }
    std::string packed(compressBound(raw.size()), '\0');
    uLongf length = packed.size();
    compress(reinterpret_cast<Bytef *>(packed.data()), &length, reinterpret_cast<const Bytef *>(raw.data()), raw.size());
    packed.resize(length);
    std::string out = "\x89PNG\r\n\x1a\n";
    const auto add = [&](const std::string &name, const std::string &data) {
        const auto body = name + data;
        out += Big(data.size()) + body + Big(crc32(0, reinterpret_cast<const Bytef *>(body.data()), body.size()));
    };
    add("IHDR", Big(4) + Big(4) + std::string("\x08\x06\x00\x00\x00", 5));
    add("IDAT", packed);
    add("IEND", "");
    return out;
}

static std::string MakeWav(int bits = 16) {
    std::string samples;
    for (int i = 0; i < 10; ++i) samples += Little(i * 100, 2);
    const auto body = "WAVEfmt " + Little(16, 4) + Little(1, 2) + Little(1, 2) + Little(22050, 4) + Little(44100, 4) +
                      Little(2, 2) + Little(bits, 2) + "data" + Little(samples.size(), 4) + samples;
    return "RIFF" + Little(body.size(), 4) + body;
}

static const std::string Custom = R"({"format": "claw-asset-bundle", "version": 1, "namespace": "CUSTOM", "type": "CUSTOM",
 "image": "CUSTOM.png", "frames": [
  {"filename": "LAMP_001", "frame": {"x": 1, "y": 0, "w": 2, "h": 3}, "offset": {"x": 5, "y": -6}},
  {"filename": "BIG_LAMP_12", "frame": {"x": 0, "y": 0, "w": 2, "h": 2}, "sourceSize": {"w": 6, "h": 2}},
  {"filename": "LAMP_002", "frame": {"x": 3, "y": 0, "w": 2, "h": 3}},
  {"filename": "LAMP", "frame": {"x": 0, "y": 0, "w": 1, "h": 1}}],
 "animations": {"LAMP_BLINK": {"sequence": "a", "variants": [{"scopes": ["LEVEL3"], "sequence": "b"}]}, "BAD": {"sequence": "c"}},
 "sequences": {
  "a": {"legacyField": 0, "imageSet": "CUSTOM_LAMP", "frames": [
   {"flags": 2, "imageOperation": 3, "advanceOperation": 0, "positionOperation": 0, "imageArgument": 7, "duration": 80,
    "event": 0, "offsetX": 0, "offsetY": 0, "reserved": 0, "sounds": "CUSTOM_HUM"}]},
  "b": {"legacyField": 0, "imageSet": "CUSTOM_LAMP", "frames": [
   {"flags": 0, "imageOperation": 3, "advanceOperation": 0, "positionOperation": 0, "imageArgument": 9, "duration": 80,
    "event": 0, "offsetX": 0, "offsetY": 0, "reserved": 0, "sounds": ""}]}},
 "sounds": {"file": "CUSTOM.wav", "encoding": "pcm-s16le", "channels": 1, "clips": {
  "CUSTOM_HUM": {"startSample": 3, "sampleCount": 4, "sampleRate": 11025},
  "CUSTOM_LONG": {"startSample": 8, "sampleCount": 4, "sampleRate": 11025},
  "OTHER_HUM": {"startSample": 0, "sampleCount": 4, "sampleRate": 11025}}}})";

static void TestBundle(const fs::path &folder) {
    Write(folder / "custom.JSON", Custom); // the case doesn't matter
    Write(folder / "CUSTOM.png", MakePng());
    Write(folder / "CUSTOM.wav", MakeWav());
    const auto contents = AssetBundle::Read(folder.string(), 5, {});
    CHECK(contents.images.size() == 2);
    const auto &lamp = contents.images.at("CUSTOM_LAMP");
    CHECK(lamp.size() == 1); // 2 lies outside of the picture
    const auto &picture = lamp.at(1);
    CHECK(picture.width == 2 && picture.height == 3 && picture.offsetX == 5 && picture.offsetY == -6);
    CHECK(!memcmp(picture.atlas->At(picture.x + 1, picture.y + 1), "\x02\x01\xc8\xff", 4));
    CHECK(picture.atlas->At(1, 1)[3] == 0);
    CHECK(contents.images.at("CUSTOM_BIG_LAMP").at(12).offsetX == -2); // the centre is where that of the uncut one was

    CHECK(contents.animations.size() == 1);
    const auto check = [](const AssetBundle::Contents &contents, int image, const char *sound) {
        auto data = contents.animations.at("CUSTOM_LAMP_BLINK").content;
        ANI::Animation animation(data.data(), static_cast<int>(data.size()));
        CHECK(animation.Valid() && animation.GetFramesCount() == 1 && !strcmp(animation.GetImageset(), "CUSTOM_LAMP"));
        auto *frame = animation.GetFrame(0);
        CHECK(frame->GetImageID() == image && frame->GetDuration() == 80);
        CHECK(sound ? !strcmp(frame->GetKeyFrameName(), sound) : !frame->GetKeyFrameName());
    };
    check(contents, 7, "CUSTOM_HUM");
    check(AssetBundle::Read(folder.string(), 3, {}), 9, nullptr); // that of level 3

    const auto &hum = contents.sounds.at("CUSTOM_HUM");
    CHECK(hum.source == "CUSTOM.wav" && hum.content.size() == 44 + 8);
    CHECK(hum.content.substr(24, 4) == Little(11025, 4));
    CHECK(hum.content.substr(44, 4) == Little(300, 2) + Little(400, 2));
    CHECK(!contents.sounds.contains("OTHER_HUM"));
    CHECK(contents.problems.size() == 5); // LAMP_002, LAMP, BAD, CUSTOM_LONG, OTHER_HUM

    CHECK(AssetBundle::Read(folder.string(), 5, {"CUSTOM"}).images.empty());
    fs::rename(folder / "CUSTOM.wav", folder / "CUSTOM.flac");
    const auto silent = AssetBundle::Read(folder.string(), 5, {});
    CHECK(silent.sounds.at("CUSTOM_HUM").content.empty()); // the name can still be chosen
    CHECK(silent.images.size() == 2);
}

static void TestTiles(const fs::path &folder) {
    Write(folder / "Tiles" / "LEVEL5_ACTION.json", R"({"frames": [{"filename": "012", "frame": {"x": 0, "y": 2, "w": 2, "h": 2}}]})");
    Write(folder / "Tiles" / "LEVEL5_ACTION.png", MakePng());
    const auto contents = AssetBundle::Read(folder.string(), 5, {});
    CHECK(contents.tiles.size() == 1);
    CHECK(contents.tiles.at("LEVEL5_ACTION").at(12).y == 2);
    CHECK(contents.tiles.at("LEVEL5_ACTION").at(12).atlas->file == "Tiles/LEVEL5_ACTION.png");
}

static void TestBroken(const fs::path &folder) {
    CHECK(AssetBundle::Read((folder / "missing").string(), 1, {}).IsEmpty());
    CHECK(AssetBundle::Read((folder / "missing").string(), 1, {}).problems.empty());
    Write(folder / "OTHER.json", R"({"something": 1})"); // not a bundle
    CHECK(AssetBundle::Read(folder.string(), 1, {}).problems.empty());
    Write(folder / "LEVEL.json", R"({"format": "claw-asset-bundle", "version": 2})");
    Write(folder / "GAME.json", "{");
    Write(folder / "CLAW.json", Custom);
    Write(folder / "CLAW.png", "not a picture");
    Write(folder / "CLAW.wav", MakeWav(8));
    Write(folder / "LEVEL2.json", R"({"format": "claw-asset-bundle", "version": 1, "frames": 5, "animations": [1], "sounds": {}})");
    const auto contents = AssetBundle::Read(folder.string(), 1, {});
    CHECK(contents.images.empty() && contents.sounds.empty());
    CHECK(contents.animations.size() == 1);
    CHECK(contents.problems.size() >= 6);
    const auto png = MakePng();
    for (size_t length = 0; length < png.size(); length += 3) { // cut off anywhere
        Write(folder / "CLAW.png", png.substr(0, length));
        Write(folder / "CLAW.wav", MakeWav().substr(0, length));
        AssetBundle::Read(folder.string(), 1, {});
    }
}

int main(int argc, char **argv) {
    if (argc > 1) { // a folder of a real map
        const auto contents = AssetBundle::Read(argv[1], argc > 2 ? atoi(argv[2]) : 1, {"CLAW"});
        for (const auto *sets : {&contents.images, &contents.tiles})
            for (const auto &[name, frames] : *sets) printf("%s: %zu pictures\n", name.c_str(), frames.size());
        for (const auto &[name, file] : contents.animations) printf("%s: animation\n", name.c_str());
        for (const auto &[name, file] : contents.sounds) printf("%s: sound, %zu bytes\n", name.c_str(), file.content.size());
        for (const auto &problem : contents.problems) printf("problem: %s\n", problem.c_str());
        return 0;
    }
    const auto folder = fs::temp_directory_path() / "wapmap_bundle_tests";
    fs::remove_all(folder);
    TestBundle(folder / "bundle");
    TestTiles(folder / "tiles");
    TestBroken(folder / "broken");
    CHECK(AssetBundle::IsPart("CUSTOM.png") && AssetBundle::IsPart("TILES/ACTION.json"));
    CHECK(!AssetBundle::IsPart("IMAGES/LAMP/1.png") && !AssetBundle::IsPart("LOGICS/main.lua") && !AssetBundle::IsPart("a.txt"));
    fs::remove_all(folder);
    if (!failures) printf("All tests passed\n");
    return failures != 0;
}
