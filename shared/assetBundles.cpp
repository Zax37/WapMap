#include "assetBundles.h"
#include "fileUtils.h"
#include "json.hpp"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>

namespace {
    using Json = nlohmann::json;
    using SheetFile::Bytes;

    constexpr int MaxImageSize = 2000; // has to fit in a texture

    std::filesystem::path ToPath(const std::string &text) { return {std::u8string(text.begin(), text.end())}; }

    Bytes ReadFile(const std::string &path) {
        std::ifstream file(ToPath(SHR::FindPath(path)), std::ios::binary);
        if (!file) throw std::runtime_error("no such file");
        return Bytes(std::istreambuf_iterator<char>(file), {});
    }

    Json ReadJson(const std::string &path) {
        const auto file = ReadFile(path);
        return Json::parse(file.begin(), file.end());
    }

    void Write(Bytes &out, int value, int size) {
        for (int i = 0; i < size; ++i) out.push_back(static_cast<unsigned char>(unsigned(value) >> i * 8));
    }

    void Write(Bytes &out, const std::string &text) { out.insert(out.end(), text.begin(), text.end()); }

    // The original format of animations.
    Bytes MakeAni(const Json &sequence) {
        const auto &frames = sequence.at("frames");
        const auto imageSet = sequence.value("imageSet", std::string());
        Bytes out;
        for (int value : {32, 0, sequence.value("legacyField", 0), static_cast<int>(frames.size()),
                          static_cast<int>(imageSet.size()), 0, 0, 0}) Write(out, value, 4);
        Write(out, imageSet);
        for (const auto &frame : frames) {
            const auto sounds = frame.value("sounds", std::string());
            const int flags = frame.value("flags", 0) & ~2;
            Write(out, sounds.empty() ? flags : flags | 2, 2); // a text follows
            for (const char *field : {"imageOperation", "advanceOperation", "positionOperation", "imageArgument", "duration",
                                      "event", "offsetX", "offsetY", "reserved"}) Write(out, frame.value(field, 0), 2);
            if (sounds.empty()) continue;
            Write(out, sounds.substr(0, 255));
            out.push_back(0);
        }
        return out;
    }

    std::string ToUpper(std::string text) {
        for (char &c : text) if (c >= 'a' && c <= 'z') c -= 32;
        return text;
    }
}

std::string AssetBundles::Find(const std::string &gameDirectory, const std::string &mapDirectory) {
    const auto isRight = [](const std::string &directory) {
        return !directory.empty() && SHR::PathExists(directory + "/ASSETS/GAME.json") && SHR::PathExists(directory + "/TILES");
    };
    if (isRight(gameDirectory)) return gameDirectory;
    std::string directory = mapDirectory;
    for (int i = 0; i < 4 && !directory.empty(); ++i) {
        if (isRight(directory)) return directory;
        const auto slash = directory.find_last_of("/\\");
        if (slash == std::string::npos) break;
        directory.resize(slash);
    }
    return {};
}

AssetBundles::AssetBundles(const std::string &directory, const std::vector<std::string> &packages, const Folders &folders,
                           SheetFile::Color transparent, std::vector<std::string> &errors) : transparent(transparent) {
    const auto attempt = [&](const std::string &path, const auto &func) {
        try {
            func();
        } catch (const std::exception &error) {
            errors.push_back(path + ": " + error.what());
        }
    };
    const auto withoutJson = [](const SHR::DirectoryEntry &entry) -> std::string {
        const auto name = ToUpper(entry.strName);
        return entry.bDirectory || !name.ends_with(".JSON") ? "" : name.substr(0, name.size() - 5);
    };
    const auto assets = SHR::FindPath(directory + "/ASSETS");
    for (const auto &entry : SHR::ListDirectory(assets)) {
        const auto name = withoutJson(entry);
        const auto package = std::ranges::find_if(packages, [&](const std::string &each) {
            return !each.empty() && (name == each || name.starts_with(each + '_')); // GRUNTZ_BOMBGRUNT is a part of GRUNTZ
        });
        if (package == packages.end()) continue;
        const auto path = assets + '/' + entry.strName;
        attempt(path, [&] { AddBundle(path, *package, folders); });
    }
    if (!folders.palettes.empty()) {
        const auto palettes = SHR::FindPath(directory + "/PALETTES");
        for (const auto &entry : SHR::ListDirectory(palettes)) {
            const auto name = ToUpper(entry.strName);
            if (entry.bDirectory || !name.ends_with(".PAL")) continue;
            const auto path = palettes + '/' + entry.strName;
            attempt(path, [&] { files[folders.palettes + '/' + name].content = ReadFile(path); });
        }
    }
    for (const auto &package : packages) {
        if (package.empty()) continue;
        const auto tiles = SHR::FindPath(directory + "/TILES/" + package);
        for (const auto &entry : SHR::ListDirectory(tiles)) {
            const auto name = withoutJson(entry);
            if (name.empty()) continue;
            const auto path = tiles + '/' + entry.strName;
            attempt(path, [&] { AddTiles(path, package + '/' + folders.tiles + '/' + name + '/'); });
        }
    }
}

void AssetBundles::AddBundle(const std::string &path, const std::string &package, const Folders &folders) {
    const auto bundle = ReadJson(path);
    if (bundle.value("format", "") != "claw-asset-bundle") return;
    const auto directory = path.substr(0, path.find_last_of('/') + 1);

    if (const auto animations = bundle.find("animations"); animations != bundle.end())
        for (const auto &[name, animation] : animations->items())
            files[package + '/' + folders.anims + '/' + name + ".ANI"].content =
                MakeAni(bundle.at("sequences").at(animation.at("sequence").get<std::string>()));

    const auto frames = bundle.find("frames");
    if (frames == bundle.end()) return;
    std::shared_ptr<Atlas> atlas, teamAtlas;
    const auto addAtlas = [&](const Json &description) {
        auto result = std::make_shared<Atlas>();
        result->path = directory + description.at("image").get<std::string>();
        if (const auto palette = description.find("clawPalette"); palette != description.end())
            result->colors = palette->at("colors").get<std::vector<SheetFile::Color>>();
        return result;
    };
    if (bundle.contains("image")) atlas = addAtlas(bundle);
    if (bundle.contains("teamAtlas")) teamAtlas = addAtlas(bundle.at("teamAtlas"));

    auto pictures = std::make_shared<Pictures>();
    if (const auto composed = bundle.find("composed"); composed != bundle.end() && composed->contains("pieces"))
        for (const auto &[name, place] : composed->at("pieces").items()) {
            auto &picture = (*pictures)[name];
            picture.atlas = atlas;
            picture.x = place.at(0), picture.y = place.at(1), picture.width = place.at(2), picture.height = place.at(3);
        }
    std::vector<std::pair<std::string, std::string>> names; // of a file, and of its picture
    for (const auto &frame : *frames) {
        const auto name = frame.at("filename").get<std::string>();
        Picture picture;
        picture.atlas = frame.value("atlas", "") == "team" ? teamAtlas : atlas;
        const auto &place = frame.at("frame");
        picture.x = place.at("x"), picture.y = place.at("y"), picture.width = place.at("w"), picture.height = place.at("h");
        if (const auto offset = frame.find("offset"); offset != frame.end())
            picture.offsetX = offset->value("x", 0), picture.offsetY = offset->value("y", 0);
        picture.light = frame.value("light", false);
        bool hasText = false;
        if (const auto parts = frame.find("parts"); parts != frame.end())
            for (const auto &description : *parts) {
                if (!description.contains("image")) {
                    hasText = true;
                    break;
                }
                Part part;
                part.image = description.at("image");
                part.x = description.value("x", 0), part.y = description.value("y", 0);
                if (const auto from = description.find("from"); from != description.end())
                    part.fromX = from->at(0), part.fromY = from->at(1), part.fromWidth = from->at(2), part.fromHeight = from->at(3);
                if (const auto to = description.find("to"); to != description.end())
                    part.x = to->at(0), part.y = to->at(1), part.width = to->at(2), part.height = to->at(3);
                picture.parts.push_back(std::move(part));
            }
        if (hasText || picture.width <= 0 || picture.height <= 0 || picture.width > MaxImageSize || picture.height > MaxImageSize) continue;
        (*pictures)[name] = std::move(picture);
        // Most files are called FRAME and a number; the names of others are kept: WAPWORLDONLY_BRICK_BRICK.
        const auto frameEnd = name.rfind("_FRAME");
        const auto end = frameEnd != std::string::npos ? frameEnd : name.rfind('_');
        if (end == std::string::npos || end == 0) continue;
        names.emplace_back(package + '/' + folders.images + '/' + name.substr(0, end) + '/' +
                           name.substr(end + (frameEnd != std::string::npos ? 6 : 1)) + ".PID", name);
    }
    for (const auto &[file, name] : names) {
        files[file].pictures = pictures;
        files[file].picture = &pictures->at(name);
    }
}

void AssetBundles::AddTiles(const std::string &path, const std::string &target) {
    auto atlas = std::make_shared<Atlas>();
    atlas->path = path.substr(0, path.size() - 5) + ".png";
    auto pictures = std::make_shared<Pictures>();
    const auto sheet = ReadJson(path);
    for (const auto &frame : sheet.at("frames")) {
        const auto name = frame.at("filename").get<std::string>();
        const auto &place = frame.at("frame");
        auto &picture = (*pictures)[name];
        picture.atlas = atlas;
        picture.x = place.at("x"), picture.y = place.at("y"), picture.width = place.at("w"), picture.height = place.at("h");
        if (picture.width <= 0 || picture.height <= 0 || picture.width > MaxImageSize || picture.height > MaxImageSize) continue;
        auto &file = files[target + name + ".PID"];
        file.pictures = pictures;
        file.picture = &picture;
    }
}

bool AssetBundles::Draw(const Pictures &pictures, const Picture &picture, Pixels &pixels, int depth) {
    pixels.assign(size_t(picture.width) * picture.height, {});
    if (!picture.parts.empty()) {
        if (depth > 8) return false;
        Pixels source;
        for (const auto &part : picture.parts) {
            const auto found = pictures.find(part.image);
            if (found == pictures.end() || !Draw(pictures, found->second, source, depth + 1)) return false;
            const auto &image = found->second;
            const int width = part.fromWidth > 0 ? part.fromWidth : image.width, height = part.fromHeight > 0 ? part.fromHeight : image.height;
            const int toWidth = part.width > 0 ? part.width : width, toHeight = part.height > 0 ? part.height : height;
            for (int y = std::max(0, -part.y); y < std::min(toHeight, picture.height - part.y); ++y)
                for (int x = std::max(0, -part.x); x < std::min(toWidth, picture.width - part.x); ++x) {
                    const int fromX = part.fromX + x % width, fromY = part.fromY + y % height;
                    if (fromX < 0 || fromY < 0 || fromX >= image.width || fromY >= image.height) continue;
                    const auto &color = source[size_t(fromY) * image.width + fromX];
                    if (color[3] >= 128) pixels[size_t(part.y + y) * picture.width + part.x + x] = color;
                }
        }
        return true;
    }
    if (!picture.atlas) return false;
    const auto &atlas = *picture.atlas;
    const auto shared = picture.atlas->Get();
    const auto &sheet = *shared;
    if (picture.x < 0 || picture.y < 0 || picture.width > sheet.width - picture.x || picture.height > sheet.height - picture.y) return false;
    for (int y = 0; y < picture.height; ++y)
        for (int x = 0; x < picture.width; ++x) {
            const auto *p = &sheet.pixels[(size_t(picture.y + y) * sheet.width + picture.x + x) * sheet.channels];
            const int alpha = sheet.channels == 4 ? p[3] : 255;
            if (alpha < 128) continue;
            SheetFile::Color color{};
            if (sheet.indexed) {
                if (p[0] < sheet.palette.size()) color = sheet.palette[p[0]];
            } else if (!atlas.colors.empty()) {
                if (const size_t number = p[0] | p[1] << 8; number < atlas.colors.size()) color = atlas.colors[number];
            } else color = {p[0], p[1], p[2]};
            // Light maps change nothing where they are in the middle of the range.
            if (picture.light && color == SheetFile::Color{128, 128, 128}) continue;
            pixels[size_t(y) * picture.width + x] = {color[0], color[1], color[2], 255};
        }
    return true;
}

std::shared_ptr<const SheetFile::Sheet> AssetBundles::Atlas::Get() {
    std::lock_guard lock(mutex);
    if (!sheet) {
        try {
            sheet = std::make_shared<SheetFile::Sheet>(SheetFile::ReadPng(ReadFile(path)));
        } catch (const std::exception &) {
            sheet = std::make_shared<SheetFile::Sheet>(); // no images then
        }
    }
    return sheet;
}

void AssetBundles::Release() {
    for (const auto &[name, file] : files) {
        if (!file.pictures) continue;
        for (const auto &[picture, description] : *file.pictures) {
            if (!description.atlas) continue;
            std::lock_guard lock(description.atlas->mutex);
            description.atlas->sheet.reset();
        }
    }
}

std::vector<std::string> AssetBundles::GetFiles() const {
    std::vector<std::string> result;
    for (const auto &[name, file] : files) result.push_back(name);
    return result;
}

AssetBundles::Bytes AssetBundles::Read(const std::string &name) const {
    const auto found = files.find(name);
    if (found == files.end()) return {};
    if (!found->second.picture) return found->second.content;
    const auto &picture = *found->second.picture;
    Pixels pixels;
    if (!Draw(*found->second.pictures, picture, pixels)) return {};
    SheetFile::Numbering numbers(transparent);
    Bytes result;
    result.reserve(pixels.size());
    for (const auto &color : pixels) result.push_back(color[3] ? numbers.Find({color[0], color[1], color[2]}) : 0);
    numbers.palette.resize(256);
    return SheetFile::MakePid(result, picture.width, picture.height, picture.offsetX, picture.offsetY, numbers.palette);
}
