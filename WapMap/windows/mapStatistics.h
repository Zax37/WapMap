#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace MapStatistics {
using Counts = std::array<std::int64_t, 6>;
inline void AddTile(Counts& counts, bool invisible, bool filled, std::span<const unsigned char> attributes, bool known = true) {
    if (invisible) { ++counts[0]; return; }
    if (filled) { ++counts[1]; return; }
    if (!known || attributes.empty()) { ++counts[5]; return; }
    std::array<bool, 6> seen{};
    for (auto attribute : attributes) seen[attribute < 5 ? attribute : 5] = true;
    for (size_t i = 0; i < seen.size(); ++i) if (seen[i]) ++counts[i];
}
// Which of the parts of names is in the name of the image set, regardless of the size of letters.
inline std::optional<size_t> Find(std::string_view imageSet, std::span<const std::string> parts) {
    const auto same = [](char a, char b) {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c; };
        return lower(a) == lower(b);
    };
    for (size_t i = 0; i < parts.size(); ++i)
        if (std::search(imageSet.begin(), imageSet.end(), parts[i].begin(), parts[i].end(), same) != imageSet.end()) return i;
    return std::nullopt;
}
}
