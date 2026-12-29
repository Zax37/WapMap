#include "cMapGraphics.h"
#include "globals.h"
#include "games/editor.h"
#include "../shared/cPID.h"
#include "../shared/fileUtils.h"
#include "../shared/jsonMap.h"
#include <zlib.h>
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
    using Bytes = std::vector<unsigned char>;
    using Color = std::array<unsigned char, 3>;

    constexpr int MaxSize = 16384;
    constexpr int MaxImageSize = 2000; // has to fit in a texture

    // An image with a palette. The first color is transparent.
    struct Sheet {
        int width = 0, height = 0;
        Bytes pixels; // indices, or colors when the file has no palette
        bool indexed = false;
        std::vector<Color> palette;
    };

    unsigned Read32(const unsigned char *p) { return unsigned(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

    // Graphics libraries turn a palette into colors, and the numbers are needed here.
    Sheet ReadPng(const Bytes &file) {
        const auto fail = [](const char *what) { throw std::runtime_error(what); };
        static const unsigned char signature[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
        if (file.size() < 33 || memcmp(file.data(), signature, 8)) fail("this is not a PNG file");
        Sheet sheet;
        Bytes packed;
        int depth = 0, type = 0;
        for (size_t at = 8; at + 12 <= file.size();) {
            const size_t length = Read32(&file[at]);
            if (length > file.size() - at - 12) fail("the file is cut off");
            const auto *name = &file[at + 4], *data = name + 4;
            if (!memcmp(name, "IHDR", 4) && length >= 13) {
                const unsigned width = Read32(data), height = Read32(data + 4);
                if (!width || !height || width > MaxSize || height > MaxSize) fail("wrong size");
                sheet.width = width, sheet.height = height;
                depth = data[8], type = data[9];
                if (depth != 8 || (type != 3 && type != 2) || data[12]) fail("only 8-bit PNGs without interlacing are supported");
            } else if (!memcmp(name, "PLTE", 4)) {
                for (size_t i = 0; i + 3 <= length && i < 768; i += 3) sheet.palette.push_back({data[i], data[i + 1], data[i + 2]});
            } else if (!memcmp(name, "IDAT", 4)) {
                packed.insert(packed.end(), data, data + length);
            } else if (!memcmp(name, "IEND", 4)) break;
            at += length + 12;
        }
        if (!sheet.width) fail("the file is cut off");
        sheet.indexed = type == 3;
        const size_t pixel = sheet.indexed ? 1 : 3, row = sheet.width * pixel;
        Bytes raw((row + 1) * sheet.height);
        uLongf size = static_cast<uLongf>(raw.size());
        if (uncompress(raw.data(), &size, packed.data(), static_cast<uLong>(packed.size())) != Z_OK || size != raw.size())
            fail("the file is damaged");
        sheet.pixels.resize(row * sheet.height);
        for (int y = 0; y < sheet.height; ++y) {
            const auto *source = &raw[(row + 1) * y];
            auto *line = &sheet.pixels[row * y];
            const auto *above = y ? line - row : nullptr;
            const int filter = *source++;
            for (size_t x = 0; x < row; ++x) {
                const int left = x >= pixel ? line[x - pixel] : 0, up = above ? above[x] : 0,
                    corner = above && x >= pixel ? above[x - pixel] : 0;
                int guess = 0;
                if (filter == 1) guess = left;
                else if (filter == 2) guess = up;
                else if (filter == 3) guess = (left + up) / 2;
                else if (filter == 4) {
                    const int p = left + up - corner, a = std::abs(p - left), b = std::abs(p - up), c = std::abs(p - corner);
                    guess = a <= b && a <= c ? left : b <= c ? up : corner;
                }
                line[x] = static_cast<unsigned char>(source[x] + guess);
            }
        }
        return sheet;
    }

    class Sheets {
    public:
        Sheets(std::string mapDirectory, std::filesystem::path scripts) :
            mapDirectory(std::move(mapDirectory)), scripts(std::move(scripts)) {}

        // Scripts only reach files of their own and those next to the map.
        std::optional<Bytes> Read(const std::string &name, bool own) const {
            if (name.empty() || name[0] == '.' || name.find_first_of("/\\:") != name.npos) return {};
            const auto path = own ? scripts / name
                                  : std::filesystem::path(SHR::FindPath(mapDirectory + '/' + name));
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
                    found->second = ReadPng(*file);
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
                        const auto *p = &colors.pixels[(size_t(part.row) * colors.width + x) * 3];
                        palette.push_back({p[0], p[1], p[2]});
                    }
                }
            }
            palette.resize(256);
            return palette;
        }

    private:
        std::string mapDirectory;
        std::filesystem::path scripts;
        std::map<std::pair<std::string, bool>, Sheet> sheets;
    };

    void Write32(Bytes &out, int value) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<unsigned char>(unsigned(value) >> i * 8));
    }

    Bytes MakePid(const Bytes &pixels, int width, int height, int offsetX, int offsetY, const std::vector<Color> &palette) {
        Bytes out;
        for (int value : {10, PID::Flag_Transparency | PID::Flag_Compression | PID::Flag_OwnPalette, width, height, offsetX, offsetY, 0, 0})
            Write32(out, value);
        for (size_t at = 0; at < pixels.size();) {
            const bool empty = !pixels[at];
            size_t length = 1;
            while (length < (empty ? 127 : 128) && at + length < pixels.size() && !pixels[at + length] == empty) ++length;
            if (empty) out.push_back(static_cast<unsigned char>(128 + length));
            else {
                out.push_back(static_cast<unsigned char>(length));
                out.insert(out.end(), pixels.begin() + at, pixels.begin() + at + length);
            }
            at += length;
        }
        for (const auto &color : palette) out.insert(out.end(), color.begin(), color.end());
        return out;
    }

    // Draws the parts one over another. They can have different palettes, so the image gets one of its own.
    Bytes MakeImage(Sheets &sheets, std::vector<Games::ImagePart> parts) {
        int x1 = INT_MAX, y1 = INT_MAX, x2 = INT_MIN, y2 = INT_MIN;
        std::erase_if(parts, [&](Games::ImagePart &part) {
            const auto &sheet = sheets.Get(part.file, part.own);
            if (!sheet.indexed) return true;
            if (part.width <= 0 || part.height <= 0) part.width = sheet.width, part.height = sheet.height;
            if (part.x < 0 || part.y < 0 || part.width > sheet.width - part.x || part.height > sheet.height - part.y ||
                std::abs(part.offsetX) > MaxSize || std::abs(part.offsetY) > MaxSize) return true;
            x1 = std::min(x1, part.offsetX), y1 = std::min(y1, part.offsetY);
            x2 = std::max(x2, part.offsetX + part.width), y2 = std::max(y2, part.offsetY + part.height);
            return false;
        });
        if (parts.empty()) return {};
        const int width = std::min(x2 - x1, MaxImageSize), height = std::min(y2 - y1, MaxImageSize);
        Bytes pixels(size_t(width) * height);
        std::vector<Color> palette(1);
        std::map<Color, unsigned char> numbers;
        const auto find = [&](const Color &color) {
            const auto [found, added] = numbers.try_emplace(color);
            if (!added) return found->second;
            if (palette.size() < 256) {
                found->second = static_cast<unsigned char>(palette.size());
                palette.push_back(color);
            } else {
                int best = INT_MAX;
                for (int i = 1; i < 256; ++i) {
                    int distance = 0;
                    for (int c = 0; c < 3; ++c) distance += (palette[i][c] - color[c]) * (palette[i][c] - color[c]);
                    if (distance < best) best = distance, found->second = static_cast<unsigned char>(i);
                }
            }
            return found->second;
        };
        for (const auto &part : parts) {
            const auto &sheet = sheets.Get(part.file, part.own);
            const auto colors = sheets.GetPalette(part);
            for (int y = 0; y < part.height; ++y)
                for (int x = 0; x < part.width; ++x) {
                    const int toX = part.offsetX - x1 + (part.flipX ? part.width - 1 - x : x),
                        toY = part.offsetY - y1 + (part.flipY ? part.height - 1 - y : y);
                    const int index = sheet.pixels[size_t(part.y + y) * sheet.width + part.x + x];
                    if (index && toX < width && toY < height) pixels[size_t(toY) * width + toX] = find(colors[index]);
                }
        }
        palette.resize(256);
        return MakePid(pixels, width, height, x1 + width / 2, y1 + height / 2, palette);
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
    std::map<int, Bytes> tiles; // pixels
    std::map<int, const std::vector<Color> *> tilePalettes;
    std::vector<std::vector<Color>> palettes(json->numbers.sets.size());
    for (size_t set = 0; set < json->numbers.sets.size(); ++set) {
        const auto found = assets->tileSets.find(json->numbers.sets[set]);
        if (found == assets->tileSets.end()) continue;
        const auto &sheet = sheets.Get(found->second.file, found->second.own);
        if (!sheet.indexed) continue;
        palettes[set] = sheets.GetPalette(found->second);
        const int columns = sheet.width / tileWidth, count = columns * (sheet.height / tileHeight);
        for (int i = 0; i < std::min(count, json->numbers.SizeOf(static_cast<int>(set))); ++i) {
            const int id = json->numbers.ToId(static_cast<int>(set) << 16 | i);
            auto &pixels = tiles[id];
            for (int y = 0; y < tileHeight; ++y) {
                const auto *row = &sheet.pixels[size_t(i / columns * tileHeight + y) * sheet.width + i % columns * tileWidth];
                pixels.insert(pixels.end(), row, row + tileWidth);
            }
            tilePalettes[id] = &palettes[set];
        }
    }
    std::map<int, std::pair<Bytes, const std::vector<Color> *>> changed;
    for (const auto &tile : json->pictures) {
        const auto source = tiles.find(tile.picture);
        auto &[pixels, palette] = changed[tile.id];
        pixels.assign(size_t(tileWidth) * tileHeight, 0);
        palette = source == tiles.end() ? nullptr : tilePalettes[tile.picture];
        if (source == tiles.end()) continue;
        for (int y = 0; y < tileHeight; ++y)
            for (int x = 0; x < tileWidth; ++x)
                pixels[y * tileWidth + x] = source->second[(tile.flipY ? tileHeight - 1 - y : y) * tileWidth +
                                                           (tile.flipX ? tileWidth - 1 - x : x)];
    }
    for (auto &[id, tile] : changed) {
        tiles[id] = std::move(tile.first);
        tilePalettes[id] = tile.second;
    }
    // The same as in Load of the document: the package has the name that it gets without a list of packages.
    const std::string package = "GAME/";
    if (!tiles.empty()) {
        const auto directory = package + info.folders.tiles + '/' + map.GetMainPlane()->GetImageSet(0) + '/';
        const std::vector<Color> black(256);
        for (const auto &[id, pixels] : tiles)
            result->files[directory + std::to_string(id) + ".pid"] =
                MakePid(pixels, tileWidth, tileHeight, 0, 0, tilePalettes[id] ? *tilePalettes[id] : black);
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

int cMapGraphics::GetFileSize(const char *path) {
    const auto found = files.find(path);
    return found == files.end() ? 0 : static_cast<int>(found->second.size());
}

unsigned char *cMapGraphics::GetFileContent(const char *path, unsigned int &oiDataLength, unsigned int iReadStart,
                                            unsigned int iReadLen) {
    oiDataLength = 0;
    const auto found = files.find(path);
    if (found == files.end() || iReadStart > found->second.size()) return nullptr;
    const auto &file = found->second;
    const size_t left = file.size() - iReadStart, length = iReadLen ? std::min<size_t>(iReadLen, left) : left;
    auto *result = new unsigned char[length + 1];
    memcpy(result, file.data() + iReadStart, length);
    oiDataLength = static_cast<unsigned int>(length);
    return result;
}

bool cMapGraphics::DirectoryExists(const char *path) {
    const auto prefix = std::string(path) + '/';
    const auto found = files.lower_bound(prefix);
    return found != files.end() && found->first.starts_with(prefix);
}

std::vector<std::string> cMapGraphics::GetDirectoryContents(const char *path, bool bRecursive) {
    const auto prefix = std::string(path) + '/';
    std::vector<std::string> result;
    for (auto it = files.lower_bound(prefix); it != files.end() && it->first.starts_with(prefix); ++it) {
        auto name = it->first.substr(prefix.size());
        if (bRecursive) result.push_back(std::move(name));
        else if (name.erase(std::min(name.find('/'), name.size())); result.empty() || result.back() != name)
            result.push_back(std::move(name));
    }
    return result;
}
