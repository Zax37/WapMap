#include "cMapGraphics.h"
#include "globals.h"
#include "games/editor.h"
#include "../shared/fileUtils.h"
#include "../shared/jsonMap.h"
#include "../shared/sheetFile.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>

namespace {
    using SheetFile::Bytes;
    using SheetFile::Color;
    using SheetFile::MakePid;
    using SheetFile::Sheet;

    constexpr int MaxSize = 16384;
    constexpr int MaxImageSize = 2000; // has to fit in a texture

    struct Picture {
        int width, height;
        std::vector<int> colors; // -1 is transparent

        Picture(int width, int height) : width(width), height(height), colors(size_t(width) * height, -1) {}

        // The hot spot is relative to the center.
        Bytes ToPid(int offsetX, int offsetY) const {
            Bytes pixels(colors.size());
            SheetFile::Numbering numbers;
            int last = -1;
            unsigned char number = 0;
            for (size_t i = 0; i < colors.size(); ++i) {
                if (colors[i] < 0) continue;
                if (colors[i] != last) {
                    last = colors[i];
                    number = numbers.Find({static_cast<unsigned char>(last >> 16), static_cast<unsigned char>(last >> 8),
                                           static_cast<unsigned char>(last)});
                }
                pixels[i] = number;
            }
            numbers.palette.resize(256);
            return MakePid(pixels, width, height, offsetX, offsetY, numbers.palette);
        }
    };

    class Sheets {
    public:
        Sheets(std::string mapDirectory, std::filesystem::path scripts) :
            mapDirectory(std::move(mapDirectory)), scripts(std::move(scripts)) {}

        // Scripts only reach files of their own, those next to the map and in the directory above it.
        std::optional<Bytes> Read(std::string name, bool own) const {
            const bool above = !own && name.starts_with("../");
            if (above) name.erase(0, 3);
            if (name.empty() || name[0] == '.' || name.find_first_of("/\\:") != name.npos) return {};
            const auto path = own ? scripts / name
                                  : std::filesystem::path(SHR::FindPath(mapDirectory + (above ? "/../" : "/") + name));
            std::error_code error;
            if (!std::filesystem::is_regular_file(path, error)) return {};
            std::ifstream file(path, std::ios::binary);
            if (!file) return {};
            return Bytes(std::istreambuf_iterator<char>(file), {});
        }

        const Sheet &Get(const std::string &name, bool own) {
            const auto [found, added] = sheets.try_emplace({name, own});
            if (added) {
                try {
                    const auto file = Read(name, own);
                    if (!file) throw std::runtime_error("no such file");
                    found->second = SheetFile::ReadPng(*file);
                } catch (const std::exception &error) {
                    GV->Console->Printf("~r~Can't use the graphics from ~y~%s~r~: %s.", name.c_str(), error.what());
                }
            }
            return found->second;
        }

        std::vector<Color> GetPalette(const Games::ImagePart &part) {
            auto palette = Get(part.file, part.own).palette;
            if (!part.palette.empty()) {
                const auto &colors = Get(part.palette, part.own);
                if (colors.width && !colors.indexed && part.row >= 0 && part.row < colors.height) {
                    palette.clear();
                    for (int x = 0; x < std::min(colors.width, 256); ++x) {
                        const auto *p = &colors.pixels[(size_t(part.row) * colors.width + x) * colors.channels];
                        palette.push_back({p[0], p[1], p[2]});
                    }
                }
            }
            palette.resize(256);
            return palette;
        }

        // Fills in the size of the part. False when there's no such place in the file.
        bool Check(Games::ImagePart &part) {
            const auto &sheet = Get(part.file, part.own);
            if (part.width <= 0 || part.height <= 0) part.width = sheet.width, part.height = sheet.height;
            return part.width > 0 && part.x >= 0 && part.y >= 0 && part.width <= sheet.width - part.x &&
                   part.height <= sheet.height - part.y && std::abs(part.offsetX) <= MaxSize && std::abs(part.offsetY) <= MaxSize;
        }

        // Puts a checked part over a picture whose left top corner is at the given place.
        void Draw(const Games::ImagePart &part, Picture &picture, int left, int top) {
            const auto &sheet = Get(part.file, part.own);
            const auto colors = sheet.indexed ? GetPalette(part) : std::vector<Color>();
            for (int y = 0; y < part.height; ++y)
                for (int x = 0; x < part.width; ++x) {
                    const int toX = part.offsetX - left + (part.flipX ? part.width - 1 - x : x),
                        toY = part.offsetY - top + (part.flipY ? part.height - 1 - y : y);
                    if (toX < 0 || toY < 0 || toX >= picture.width || toY >= picture.height) continue;
                    const auto *p = &sheet.pixels[(size_t(part.y + y) * sheet.width + part.x + x) * sheet.channels];
                    if (sheet.indexed ? !*p : sheet.channels == 4 && p[3] < 128) continue;
                    const Color color = sheet.indexed ? colors[*p] : Color{p[0], p[1], p[2]};
                    picture.colors[size_t(toY) * picture.width + toX] = color[0] << 16 | color[1] << 8 | color[2];
                }
        }

    private:
        std::string mapDirectory;
        std::filesystem::path scripts;
        std::map<std::pair<std::string, bool>, Sheet> sheets;
    };

    // Draws the parts one over another. They can have different palettes, so the image gets one of its own.
    Bytes MakeImage(Sheets &sheets, std::vector<Games::ImagePart> parts) {
        int x1 = INT_MAX, y1 = INT_MAX, x2 = INT_MIN, y2 = INT_MIN;
        std::erase_if(parts, [&](Games::ImagePart &part) {
            if (!sheets.Check(part)) return true;
            x1 = std::min(x1, part.offsetX), y1 = std::min(y1, part.offsetY);
            x2 = std::max(x2, part.offsetX + part.width), y2 = std::max(y2, part.offsetY + part.height);
            return false;
        });
        if (parts.empty()) return {};
        Picture picture(std::min(x2 - x1, MaxImageSize), std::min(y2 - y1, MaxImageSize));
        for (const auto &part : parts) sheets.Draw(part, picture, x1, y1);
        return picture.ToPid(x1 + picture.width / 2, y1 + picture.height / 2);
    }
}

std::unique_ptr<cMapGraphics> cMapGraphics::Load(WWD::Parser &map, const std::string &mapDirectory) {
    auto *game = GV->games.FindByWwdGame(map.GetGame());
    const auto *json = WWD::GetJsonMapInfo(map);
    if (!game || !json || !game->GetInfo().describesAssets) return nullptr;
    const auto &info = game->GetInfo();
    Sheets sheets(mapDirectory, info.directory);

    Games::MapInfo description;
    description.name = map.GetName();
    description.resources = json->resources;
    description.tileSets = json->numbers.sets;
    const auto rooms = map.GetFormat()->GetRooms();
    if (const int room = map.GetFormat()->GetRoom(); room < static_cast<int>(rooms.size()))
        description.room = Games::ToScript(rooms[room], room);
    description.readFile = [&](const std::string &name) -> std::optional<std::string> {
        const auto file = sheets.Read(name, false);
        if (!file) return {};
        return std::string(file->begin(), file->end());
    };
    const auto assets = game->GetAssets(description);
    if (!assets) return nullptr;

    std::unique_ptr<cMapGraphics> result(new cMapGraphics());
    result->myType = Feed_Unknown;
    result->strAbsoluteLocation = mapDirectory;
    result->logics = assets->logics;

    // The editor knows one set of tiles in a layer, so all of them become one, under the name of the first one.
    const int tileWidth = map.GetMainPlane()->GetTileWidth(), tileHeight = map.GetMainPlane()->GetTileHeight();
    std::map<int, Picture> tiles;
    for (int set = 0; set < static_cast<int>(json->numbers.sets.size()); ++set) {
        const auto add = [&](int number, const std::vector<Games::ImagePart> &parts) {
            if (number < 0 || number >= json->numbers.SizeOf(set)) return;
            Picture tile(tileWidth, tileHeight);
            for (auto part : parts)
                if (sheets.Check(part)) sheets.Draw(part, tile, 0, 0);
            tiles.insert_or_assign(json->numbers.ToId(set << 16 | number), std::move(tile));
        };
        const auto &name = json->numbers.sets[set];
        if (const auto listed = assets->tiles.find(name); listed != assets->tiles.end())
            for (const auto &[number, parts] : listed->second) add(number, parts);
        const auto found = assets->tileSets.find(name);
        if (found == assets->tileSets.end()) continue;
        auto part = found->second;
        const auto &sheet = sheets.Get(part.file, part.own);
        const int columns = sheet.width / tileWidth, count = columns * (sheet.height / tileHeight);
        part.width = tileWidth, part.height = tileHeight;
        for (int i = 0; i < count; ++i) {
            part.x = i % columns * tileWidth, part.y = i / columns * tileHeight;
            add(i, {part});
        }
    }
    std::map<int, Picture> changed;
    for (const auto &tile : json->pictures) {
        auto &picture = changed.emplace(tile.id, Picture(tileWidth, tileHeight)).first->second;
        for (const auto &look : tile.looks) {
            const auto source = tiles.find(look.picture);
            if (source == tiles.end()) continue;
            for (int y = 0; y < tileHeight; ++y)
                for (int x = 0; x < tileWidth; ++x) {
                    const int color = source->second.colors[(look.flipY ? tileHeight - 1 - y : y) * tileWidth +
                                                            (look.flipX ? tileWidth - 1 - x : x)];
                    if (color >= 0) picture.colors[y * tileWidth + x] = color;
                }
        }
    }
    for (auto &[id, tile] : changed) tiles.insert_or_assign(id, std::move(tile));
    // The same as in Load of the document: the package has the name that it gets without a list of packages.
    const std::string package = "GAME/";
    if (!tiles.empty()) {
        const auto directory = package + info.folders.tiles + '/' + map.GetMainPlane()->GetImageSet(0) + '/';
        for (const auto &[id, tile] : tiles) result->files[directory + std::to_string(id) + ".pid"] = tile.ToPid(0, 0);
    }
    for (const auto &[name, images] : assets->images) {
        if (name.empty() || name.find_first_of("/\\") != name.npos) continue;
        for (const auto &[id, parts] : images)
            if (auto image = MakeImage(sheets, parts); id >= 0 && !image.empty())
                result->files[package + info.folders.images + '/' + name + '/' + std::to_string(id) + ".pid"] = std::move(image);
    }
    if (result->files.empty()) return nullptr;
    return result;
}
