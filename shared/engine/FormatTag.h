#pragma once
#include <string_view>

namespace engine {
// Whether a document's "format" says it is of this kind. The tool that wrote it
// may have put a name of its own in front: both "map" and "example-map" are maps.
inline bool isFormat(std::string_view tag, std::string_view kind) {
    if (!tag.ends_with(kind)) return false;
    tag.remove_suffix(kind.size());
    return tag.empty() || (tag.size() > 1 && tag.ends_with('-'));
}
}  // namespace engine
