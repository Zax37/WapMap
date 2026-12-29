#pragma once
#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

// Names of the files that hold maps, whatever the format.
namespace engine::map {
inline constexpr std::array<std::string_view, 3> Extensions{".map.json", ".wwd.json", ".wwd"};

// The length of the name's extension; 0 when it isn't a map.
inline std::size_t extensionLength(std::string_view name) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
    for (const auto extension : Extensions) {
        if (name.size() <= extension.size()) continue;
        const auto end = name.substr(name.size() - extension.size());
        std::size_t i = 0;
        while (i < end.size() && lower(end[i]) == extension[i]) ++i;
        if (i == end.size()) return i;
    }
    return 0;
}

inline bool isMapFile(const std::filesystem::path& path) {
    const auto name = path.filename().u8string();
    return extensionLength({reinterpret_cast<const char*>(name.data()), name.size()}) != 0;
}

inline std::filesystem::path withoutExtension(const std::filesystem::path& path) {
    auto name = path.filename().u8string();
    name.resize(name.size() - extensionLength({reinterpret_cast<const char*>(name.data()), name.size()}));
    return path.parent_path() / std::filesystem::path(name);
}

// The file of a map known by its path without the extension; the WWD's name when there is none.
inline std::filesystem::path findMap(const std::filesystem::path& path) {
    std::error_code error;
    for (const char* extension : {".WWD", ".wwd", ".map.json", ".wwd.json"}) {
        auto file = path;
        file += extension;
        if (std::filesystem::is_regular_file(file, error)) return file;
    }
    auto file = path;
    file += ".WWD";
    return file;
}
}  // namespace engine::map
