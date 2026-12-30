#include "assets.h"
#include "../shared/fileUtils.h"
#include "../shared/imageFile.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <iterator>

namespace Mcp {
namespace {
    std::string ToUpper(std::string text) {
        for (char &c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return text;
    }

    // Two places hold the files of a package, the earlier one in the list goes first.
    using Files = std::map<std::string, Assets::File>;

    void ListArchive(REZ::Dir *directory, const std::string &path, Files &files) {
        for (int i = 0; i < directory->GetElementsCount(); ++i) {
            auto *element = directory->GetElement(i);
            const std::string name = path + element->GetName();
            if (element->IsDir()) ListArchive(static_cast<REZ::Dir *>(element), name + '/', files);
            else files.try_emplace(ToUpper(name), Assets::File{static_cast<REZ::File *>(element), name});
        }
    }

    void ListDisk(const std::string &root, const std::string &path, Files &files, int depth = 0) {
        for (const auto &entry : SHR::ListDirectory(root + '/' + path)) {
            const std::string name = path + entry.strName;
            if (!entry.bDirectory) files.insert_or_assign(ToUpper(name), Assets::File{nullptr, root + '/' + name});
            else if (depth < 16) ListDisk(root, name + '/', files, depth + 1);
        }
    }

    REZ::Dir *FindDirectory(REZ::Dir *directory, const std::string &path) {
        size_t begin = 0;
        while (directory && begin < path.size()) {
            const size_t end = std::min(path.find('/', begin), path.size());
            const std::string name = ToUpper(path.substr(begin, end - begin));
            REZ::Dir *found = nullptr;
            for (int i = 0; i < directory->GetElementsCount() && !found; ++i) {
                auto *element = directory->GetElement(i);
                if (element->IsDir() && ToUpper(element->GetName()) == name) found = static_cast<REZ::Dir *>(element);
            }
            directory = found;
            begin = end + 1;
        }
        return directory;
    }

    // The first number in the name, -1 when there is none.
    int GetNumber(const std::string &name) {
        size_t i = name.find_first_of("0123456789");
        if (i == std::string::npos) return -1;
        int number = 0;
        for (; i < name.size() && std::isdigit(static_cast<unsigned char>(name[i])) && number < 1000000; ++i) number = number * 10 + (name[i] - '0');
        return number;
    }

    std::string Read(const Assets::File &file) {
        if (file.archived) {
            int size = 0;
            std::unique_ptr<char[]> data(static_cast<char *>(file.archived->GetData(&size)));
            return data ? std::string(data.get(), size) : std::string();
        }
        std::ifstream stream(file.path, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), {}};
    }
}

Assets::Assets(const Games::Info *info, int level, std::shared_ptr<REZ::Parser> rez, const std::string &gamePath,
               const std::string &customPath) : archive(std::move(rez)) {
    if (info) game = *info;
    const std::vector<std::string> directories = gamePath.empty() ? std::vector<std::string>() : std::vector{gamePath + "/Assets"};
    auto *root = archive ? archive->GetRoot() : nullptr;
    for (const auto &package : game.packages) {
        if (package.otherLevels) continue; // only the editor lets the user choose them so far
        AddPackage(Games::InsertNumber(package.source, level), package.mount, directories, root);
    }
    if (game.packages.empty()) AddPackage("GAME", "GAME", directories, root);
    gameFiles = !imageSets.empty() || !tileSets.empty();
    if (!customPath.empty()) AddPackage("", "CUSTOM", {customPath}, nullptr);
}

void Assets::AddPackage(const std::string &source, const std::string &prefix, const std::vector<std::string> &directories, REZ::Dir *rez) {
    const auto list = [&](const std::string &folder) {
        const std::string path = source.empty() ? folder : source + '/' + folder;
        Files files;
        if (auto *directory = FindDirectory(rez, path); rez && directory) ListArchive(directory, "", files);
        for (const auto &directory : directories)
            if (const auto found = SHR::FindPath(directory + '/' + path); SHR::PathExists(found)) ListDisk(found, "", files);
        return files;
    };
    const auto toName = [&](std::string path) {
        std::replace(path.begin(), path.end(), '/', '_');
        return ToUpper(prefix + '_' + path);
    };
    const auto isKind = [](const std::string &path, std::string_view extension) { return path.ends_with(extension); };

    for (const auto &[path, file] : list(game.folders.images)) {
        if (!isKind(path, ".PID") && !isKind(path, ".PCX") && !isKind(path, ".BMP")) continue;
        const size_t slash = path.rfind('/');
        const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        auto &set = imageSets[slash == std::string::npos ? ToUpper(prefix) : toName(path.substr(0, slash))];
        set.insert_or_assign(std::max(0, GetNumber(name)), file);
    }
    for (const auto &[path, file] : list(game.folders.tiles)) {
        const size_t slash = path.find('/');
        const int number = slash == std::string::npos ? -1 : GetNumber(path.substr(slash + 1));
        if (number >= 0) tileSets[path.substr(0, slash)].insert_or_assign(number, file);
    }
    for (const auto &[path, file] : list(game.folders.sounds))
        if (isKind(path, ".WAV")) sounds.insert(toName(path.substr(0, path.size() - 4)));
    for (const auto &[path, file] : list(game.folders.anims))
        if (isKind(path, ".ANI")) animations.insert(toName(path.substr(0, path.size() - 4)));
    for (const auto &[path, file] : list("PALETTES")) {
        if (!isKind(path, "MAIN.PAL")) continue;
        if (const std::string data = Read(file); data.size() == 768) palette = PID::Palette(data.data(), 768);
    }
    if (source.empty())
        for (const auto &[path, file] : list(game.folders.logics))
            if (isKind(path, ".LUA")) customLogics.insert(path.substr(0, path.size() - 4));
}

const Picture *Assets::Load(const File &file, const std::string &key) {
    if (const auto known = cache.find(key); known != cache.end()) return known->second.width ? &known->second : nullptr;
    Picture &picture = cache[key]; // stays empty when the file is broken

    const std::string data = Read(file), extension = ImageFile::GetLowerExtension(file.path);
    const auto *bytes = reinterpret_cast<const unsigned char *>(data.data());
    const size_t headerSize = ImageFile::GetImageHeaderSize(extension);
    cImageInfo info;
    if (!headerSize || data.size() < headerSize || !ImageFile::ReadImageInfo(extension, bytes, &info)) return nullptr;
    int width = 0, height = 0;
    PID::Palette *own = nullptr;
    const std::unique_ptr<unsigned char[]> pixels(ImageFile::DecodeImage(extension, bytes, static_cast<unsigned>(data.size()), &width, &height, &own,
                                                                              game.transparentColor));
    const std::unique_ptr<PID::Palette> ownPalette(own);
    if (!pixels) return nullptr;

    PID::Palette &colors = own ? *own : palette;
    Color table[256];
    for (int i = 0; i < 256; ++i) {
        table[i] = colors.GetColor(i);
        const bool transparent = game.transparentColor ? (table[i] & 0xFFFFFF) == (*game.transparentColor & 0xFFFFFF) : i == game.transparentIndex;
        if (transparent) table[i] = 0;
    }
    picture.width = width;
    picture.height = height;
    picture.hotX = width / 2 - info.iOffsetX;
    picture.hotY = height / 2 - info.iOffsetY;
    picture.pixels.resize(static_cast<size_t>(width) * height);
    std::transform(pixels.get(), pixels.get() + picture.pixels.size(), picture.pixels.begin(), [&](unsigned char index) { return table[index]; });
    cachedPixels += picture.pixels.size();
    return &picture;
}

const Picture *Assets::GetImage(const std::string &set, int id) {
    const auto found = imageSets.find(set);
    if (found == imageSets.end() || found->second.empty()) return nullptr;
    auto image = id < 0 ? found->second.end() : found->second.find(id);
    if (image == found->second.end()) image = found->second.begin();
    return Load(image->second, "I" + set + '/' + std::to_string(image->first));
}

bool Assets::HaveSameLook(const std::string &first, const std::string &second) {
    const auto a = imageSets.find(first), b = imageSets.find(second);
    if (a == imageSets.end() || b == imageSets.end() ||
        !std::ranges::equal(a->second, b->second, {}, [](const auto &image) { return image.first; }, [](const auto &image) { return image.first; }))
        return false;
    const auto toPixels = [](const Picture *picture) {
        return picture ? ImageFile::Pixels{picture->width, picture->height, picture->pixels} : ImageFile::Pixels();
    };
    return ImageFile::LookAlike(toPixels(GetImage(first, -1)), toPixels(GetImage(second, -1)));
}

const Picture *Assets::GetTile(const std::string &set, int id) {
    const auto found = tileSets.find(ToUpper(set));
    if (found == tileSets.end()) return nullptr;
    const auto tile = found->second.find(id);
    return tile == found->second.end() ? nullptr : Load(tile->second, "T" + found->first + '/' + std::to_string(id));
}

void Assets::Trim() {
    if (cachedPixels < 32 * 1024 * 1024) return;
    cache.clear();
    cachedPixels = 0;
}

std::pair<double, double> Assets::GetHotSpot(const Picture &picture) {
    return {picture.hotX - picture.width / 2.0, picture.hotY - picture.height / 2.0};
}
}
