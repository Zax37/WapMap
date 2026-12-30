#ifndef H_SHARED_ICONFILE
#define H_SHARED_ICONFILE

#include <cstdint>
#include <vector>

// Reads the icon that a game has as an *.ico file.
namespace IconFile {
    // Pixels (0xAARRGGBB) of the icon with this width and height; when the file has no such one, another is resized.
    // Throws std::runtime_error.
    std::vector<std::uint32_t> Read(const std::vector<unsigned char> &file, int size);
}

#endif
