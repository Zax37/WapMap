#include "cMapBundles.h"
#include "../shared/fileUtils.h"
#include <algorithm>
#include <cstring>

namespace {
    constexpr int MaxImageSize = 2000; // has to fit in a texture

    // As the banks of sounds and animations do it: the prefix is a directory.
    std::string GetMountPoint(const std::string &folder, std::string name, const char *extension) {
        if (const size_t end = name.find('_'); end != std::string::npos) name[end] = '/';
        return '/' + folder + '/' + name + extension;
    }
}

cMapBundles::cMapBundles(const std::string &folder, int baseLevel, const Games::Info &game) {
    myType = Feed_Unknown;
    strAbsoluteLocation = folder;
    auto contents = AssetBundle::Read(folder, baseLevel, game.bundlesWithoutImages);
    problems = std::move(contents.problems);
    const auto addPictures = [&](auto &sets, const std::string &bankFolder) {
        auto &points = mountPoints[bankFolder];
        for (auto &[set, frames] : sets)
            for (auto &[number, picture] : frames) {
                const auto path = picture.atlas->file + '/' + picture.name;
                if (picture.width > MaxImageSize || picture.height > MaxImageSize) {
                    problems.push_back(path + ": the picture is too big for the editor");
                    continue;
                }
                points.emplace_back('/' + bankFolder + '/' + set + '/' + std::to_string(number), path);
                pictures.insert_or_assign(path, std::move(picture));
            }
    };
    addPictures(contents.images, game.folders.images);
    addPictures(contents.tiles, game.folders.tiles);
    const auto addFiles = [&](auto &sources, const std::string &bankFolder, const char *extension) {
        auto &points = mountPoints[bankFolder];
        for (auto &[name, file] : sources) {
            const auto path = file.source + '/' + name + extension;
            points.emplace_back(GetMountPoint(bankFolder, name, extension), path);
            files.insert_or_assign(path, std::move(file.content));
        }
    };
    addFiles(contents.animations, game.folders.anims, ".ANI");
    addFiles(contents.sounds, game.folders.sounds, ".WAV");
}

const std::vector<std::pair<std::string, std::string>> &cMapBundles::GetMountPoints(const std::string &bankFolder) const {
    static const std::vector<std::pair<std::string, std::string>> none;
    const auto found = mountPoints.find(bankFolder);
    return found == mountPoints.end() ? none : found->second;
}

bool cMapBundles::GetPicture(const char *path, cFeedPicture &picture) const {
    const auto found = pictures.find(path);
    if (found == pictures.end()) return false;
    const auto &source = found->second;
    picture = {source.atlas->At(source.x, source.y), source.atlas->width, source.width, source.height, source.offsetX, source.offsetY};
    return true;
}

int cMapBundles::GetFileSize(const char *path) {
    if (cFeedPicture picture; GetPicture(path, picture)) return picture.width * picture.height * 4;
    const auto found = files.find(path);
    return found == files.end() ? 0 : static_cast<int>(found->second.size());
}

time_t cMapBundles::GetFileModTime(const char *path) {
    return SHR::GetFileModificationTime(strAbsoluteLocation + '/' + std::string(path, strrchr(path, '/')));
}

unsigned char *cMapBundles::GetFileContent(const char *path, unsigned int &oiDataLength, unsigned int iReadStart,
                                           unsigned int iReadLen) {
    oiDataLength = 0;
    std::string pixels;
    const std::string *content = &pixels;
    if (cFeedPicture picture; GetPicture(path, picture)) {
        for (int y = 0; y < picture.height; ++y)
            pixels.append(reinterpret_cast<const char *>(picture.pixels) + size_t(y) * picture.rowLength * 4, size_t(picture.width) * 4);
    } else if (const auto found = files.find(path); found != files.end()) content = &found->second;
    else return nullptr;
    if (iReadStart > content->size()) return nullptr;
    const size_t left = content->size() - iReadStart, length = iReadLen ? std::min<size_t>(iReadLen, left) : left;
    auto *result = new unsigned char[length + 1];
    memcpy(result, content->data() + iReadStart, length);
    oiDataLength = static_cast<unsigned int>(length);
    return result;
}
