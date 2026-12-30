// Converted files of a game: images in the colors of a team, images made of parts, tiles and animations.
#include "assetBundles.h"
#include "cANI.h"
#include "cPID.h"
#include "imageFile.h"
#include <zlib.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using Bytes = SheetFile::Bytes;
using Pixel = std::array<unsigned char, 4>;

static void WritePng(const std::filesystem::path &path, int width, const std::vector<Pixel> &pixels) {
    std::string png("\x89PNG\r\n\x1a\n", 8);
    const auto number = [](unsigned value) {
        std::string result;
        for (int i = 24; i >= 0; i -= 8) result += static_cast<char>(value >> i);
        return result;
    };
    const auto chunk = [&](const std::string &name, const std::string &data) {
        const auto body = name + data;
        png += number(static_cast<unsigned>(data.size())) + body +
            number(static_cast<unsigned>(crc32(0, reinterpret_cast<const Bytef *>(body.data()), static_cast<uInt>(body.size()))));
    };
    chunk("IHDR", number(width) + number(static_cast<unsigned>(pixels.size()) / width) + std::string("\x08\x06\0\0\0", 5));
    std::string raw;
    for (size_t i = 0; i < pixels.size(); ++i) {
        if (i % width == 0) raw += '\0';
        raw.append(reinterpret_cast<const char *>(pixels[i].data()), 4);
    }
    uLongf size = compressBound(static_cast<uLong>(raw.size()));
    std::string packed(size, '\0');
    compress(reinterpret_cast<Bytef *>(packed.data()), &size, reinterpret_cast<const Bytef *>(raw.data()), static_cast<uLong>(raw.size()));
    packed.resize(size);
    chunk("IDAT", packed);
    chunk("IEND", "");
    std::ofstream(path, std::ios::binary) << png;
}

// 0xRRGGBB, or -1 where the image is transparent.
static std::vector<int> Decode(const Bytes &pid, int &width) {
    int height = 0;
    PID::Palette *palette = nullptr;
    const std::unique_ptr<byte[]> pixels(ImageFile::DecodeImage(".pid", pid.data(), static_cast<unsigned>(pid.size()), &width, &height, &palette));
    const std::unique_ptr<PID::Palette> owner(palette);
    std::vector<int> result;
    if (pixels && palette)
        for (int i = 0; i < width * height; ++i) result.push_back(pixels[i] ? int(palette->GetColor(pixels[i]) & 0xFFFFFF) : -1);
    return result;
}

// Lines of red, green and blue parts, here with one byte more than the width.
static void TestTrueColorPcx() {
    Bytes file(128);
    file[0] = 10, file[1] = 5, file[2] = 1, file[3] = 8;
    file[8] = 2, file[10] = 1; // the last column and line
    file[65] = 3, file[66] = 4;
    for (int value : {0xC1, 0xFF, 10, 10, 0,  0, 20, 20, 0,  0xC1, 0x84, 30, 30, 0,
                      0xC3, 1, 0,  0xC3, 2, 0,  0xC3, 3, 0})
        file.push_back(static_cast<unsigned char>(value));
    int width = 0, height = 0;
    PID::Palette *palette = nullptr;
    const std::unique_ptr<byte[]> pixels(ImageFile::DecodeImage(".pcx", file.data(), static_cast<unsigned>(file.size()), &width, &height, &palette));
    const std::unique_ptr<PID::Palette> owner(palette);
    CHECK(pixels && palette && width == 3 && height == 2);
    if (!pixels || !palette) return;
    const int expected[] = {0xFF0084, 0x0A141E, 0x0A141E, 0x010203, 0x010203, 0x010203};
    for (int i = 0; i < 6; ++i) CHECK(int(palette->GetColor(pixels[i]) & 0xFFFFFF) == expected[i]);
}

// Files of games where a color is transparent. The compression skips such pixels, and 0 is a color like the others.
static void TestSkippedPixels() {
    const auto number = [](Bytes &file, int value) { for (int i = 0; i < 4; ++i) file.push_back(static_cast<unsigned char>(value >> 8 * i)); };
    const auto decode = [&](int flags, int transparent, const std::vector<SheetFile::Color> &colors) {
        Bytes file;
        for (int value : {10, flags, 5, 1, 0, 0, transparent, 0}) number(file, value);
        for (int value : {129, 3, 0, 1, 128, 129}) file.push_back(static_cast<unsigned char>(value));
        if (!colors.empty()) {
            const size_t at = file.size();
            file.resize(at + 768, 0x55);
            for (size_t i = 0; i < colors.size(); ++i) std::copy(colors[i].begin(), colors[i].end(), file.begin() + at + i * 3);
        }
        int width = 0, height = 0;
        PID::Palette *palette = nullptr;
        const std::unique_ptr<byte[]> pixels(ImageFile::DecodeImage(".pid", file.data(), static_cast<unsigned>(file.size()), &width, &height, &palette, 0xFF0084));
        const std::unique_ptr<PID::Palette> owner(palette);
        std::vector<int> result;
        if (pixels && palette) for (int i = 0; i < width * height; ++i) result.push_back(int(palette->GetColor(pixels[i]) & 0xFFFFFF));
        return result;
    };
    const int key = 0xFF0084, compressed = PID::Flag_Transparency | PID::Flag_Compression;
    CHECK((decode(compressed | PID::Flag_OwnPalette, 3, {{0, 0, 0}, {1, 2, 3}, {9, 9, 9}, {0xFF, 0, 0x84}}) == std::vector<int>{key, 0, 0x010203, 0x555555, key}));
    CHECK((decode(compressed | PID::Flag_OwnPalette, 0, {{0, 0, 0}, {9, 9, 9}, {1, 0, 0}}) == std::vector<int>{key, 0, 0x090909, 0x555555, key}));
    CHECK((decode(compressed | PID::Flag_Lights, 0, {}) == std::vector<int>{key, key, 0x010101, key, key}));
}

int main() {
    TestTrueColorPcx();
    TestSkippedPixels();
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / "wapmap-asset-bundles";
    fs::remove_all(root);
    fs::create_directories(root / "ASSETS");
    fs::create_directories(root / "TILES" / "AREA1");
    fs::create_directories(root / "WORLDS" / "AREA1");

    WritePng(root / "ASSETS" / "GAME.png", 3, {{1, 2, 3, 255}, {4, 5, 6, 255}, {0, 0, 0, 0}, {128, 128, 128, 255}, {9, 9, 9, 255}, {7, 8, 9, 255}});
    // Red and green are the number of the color, 257 is in the second palette.
    WritePng(root / "ASSETS" / "GAME_TEAM.png", 2, {{1, 0, 0, 255}, {1, 1, 0, 255}});
    std::string colors;
    for (int i = 0; i < 512; ++i) colors += (i ? "," : "") + std::string(i == 1 ? "[10,20,30]" : i == 257 ? "[200,100,50]" : "[0,0,0]");
    std::ofstream(root / "ASSETS" / "GAME.json") << R"({"format": "claw-asset-bundle", "version": 1, "namespace": "GAME", "type": "GAME",
        "image": "GAME.png", "teamAtlas": {"image": "GAME_TEAM.png", "clawPalette": {"version": 4, "colors": [)" << colors << R"(]}},
        "frames": [
            {"filename": "ITEM_FRAME001", "frame": {"x": 0, "y": 0, "w": 3, "h": 1}, "offset": {"x": -4, "y": 5}},
            {"filename": "MARKER_BRICK_BRICK", "frame": {"x": 0, "y": 0, "w": 3, "h": 1}},
            {"filename": "SHADE_FRAME001", "frame": {"x": 0, "y": 1, "w": 2, "h": 1}, "light": true},
            {"filename": "FLAG_KING_FRAME002", "frame": {"x": 0, "y": 0, "w": 2, "h": 1}, "atlas": "team"},
            {"filename": "ITEM_FRAME002", "frame": {"x": 0, "y": 9, "w": 3, "h": 1},
             "parts": [{"image": "ITEM_FRAME001"}, {"image": "PATCH", "x": 2}]},
            {"filename": "CAPTION_FRAME001", "frame": {"x": 0, "y": 9, "w": 3, "h": 1}, "parts": [{"text": "A", "font": "F", "ramp": "R", "x": 0, "y": 0}]}
        ],
        "composed": {"width": 3, "height": 10, "pieces": {"PATCH": [2, 1, 1, 1]}},
        "animations": {"SPIN": {"sequence": "a"}},
        "sequences": {"a": {"legacyField": 0, "imageSet": "", "frames": [
            {"flags": 0, "imageArgument": 3, "duration": 50, "sounds": ""}, {"flags": 2, "imageArgument": 4, "duration": 70, "sounds": "GAME_BELL"}]}}})";
    fs::create_directories(root / "PALETTES");
    std::ofstream(root / "PALETTES" / "RedTool.pal") << "colors";
    std::ofstream(root / "ASSETS" / "GAMES.json") << "{"; // of no package
    std::ofstream(root / "ASSETS" / "AREA1.json") << "{";
    WritePng(root / "TILES" / "AREA1" / "ACTION.png", 2, {{1, 1, 1, 255}, {2, 2, 2, 255}});
    std::ofstream(root / "TILES" / "AREA1" / "ACTION.json") << R"({"frames": [{"filename": "007", "frame": {"x": 1, "y": 0, "w": 1, "h": 1}}]})";

    const auto directory = root.generic_string();
    CHECK(AssetBundles::Find(directory, "") == directory);
    CHECK(AssetBundles::Find("", directory + "/WORLDS/AREA1") == directory);
    CHECK(AssetBundles::Find("", "").empty());

    std::vector<std::string> errors;
    AssetBundles bundles(directory, {"GAME", "AREA1"}, {"IMAGEZ", "TILEZ", "ANIZ", "GAME/PALETTEZ"}, {255, 0, 132}, errors);
    CHECK(errors.size() == 1); // the damaged one
    CHECK((bundles.GetFiles() == std::vector<std::string>{"AREA1/TILEZ/ACTION/007.PID", "GAME/ANIZ/SPIN.ANI", "GAME/IMAGEZ/FLAG_KING/002.PID",
        "GAME/IMAGEZ/ITEM/001.PID", "GAME/IMAGEZ/ITEM/002.PID", "GAME/IMAGEZ/MARKER_BRICK/BRICK.PID", "GAME/IMAGEZ/SHADE/001.PID", "GAME/PALETTEZ/REDTOOL.PAL"}));
    CHECK(bundles.Read("GAME/PALETTEZ/REDTOOL.PAL").size() == 6);

    int width = 0;
    const auto item = bundles.Read("GAME/IMAGEZ/ITEM/001.PID");
    CHECK((Decode(item, width) == std::vector<int>{0x010203, 0x040506, -1}) && width == 3);
    cImageInfo info;
    CHECK(ImageFile::ReadImageInfo(".pid", item.data(), &info) && info.iOffsetX == -4 && info.iOffsetY == 5);
    CHECK((Decode(bundles.Read("GAME/IMAGEZ/FLAG_KING/002.PID"), width) == std::vector<int>{0x0A141E, 0xC86432}));
    CHECK((Decode(bundles.Read("GAME/IMAGEZ/ITEM/002.PID"), width) == std::vector<int>{0x010203, 0x040506, 0x070809}));
    CHECK((Decode(bundles.Read("GAME/IMAGEZ/SHADE/001.PID"), width) == std::vector<int>{-1, 0x090909}));
    bundles.Release();
    CHECK((Decode(bundles.Read("AREA1/TILEZ/ACTION/007.PID"), width) == std::vector<int>{0x020202}));
    CHECK(bundles.Read("GAME/IMAGEZ/MISSING/001.PID").empty());

    auto ani = bundles.Read("GAME/ANIZ/SPIN.ANI");
    ANI::Animation animation(ani.data(), static_cast<int>(ani.size()));
    CHECK(animation.Valid() && animation.GetFramesCount() == 2 && animation.GetFrame(0)->GetImageID() == 3 &&
          animation.GetFrame(1)->GetDuration() == 70 && animation.GetFrame(1)->GetKeyFrameName() == std::string("GAME_BELL"));

    fs::remove_all(root);
    printf(failures ? "%d checks failed\n" : "all passed\n", failures);
    return failures != 0;
}
