#ifndef H_SHARED_SHEETFILE
#define H_SHARED_SHEETFILE

#include <array>
#include <string>
#include <vector>

// PNG files with many images, and single images from them in the format the editor reads. Nothing here touches any shared
// state, so it can be called from many threads.
namespace SheetFile {
    using Bytes = std::vector<unsigned char>;
    using Color = std::array<unsigned char, 3>;

    struct Sheet {
        int width = 0, height = 0;
        Bytes pixels; // palette indices, or colors when the file has no palette
        bool indexed = false;
        int channels = 1; // bytes of a pixel: 1 with a palette, 3, or 4 with opacity
        std::vector<Color> palette;
    };

    // Graphics libraries turn a palette into colors, and the numbers are needed here. Throws std::runtime_error.
    Sheet ReadPng(const Bytes &file);

    // The first color is transparent.
    Bytes MakePid(const Bytes &pixels, int width, int height, int offsetX, int offsetY, const std::vector<Color> &palette);

    // Numbers of up to 255 colors, from 1; further ones get the closest number.
    class Numbering {
    public:
        std::vector<Color> palette;

        // The transparent color is only there for games that recognize it by the color.
        explicit Numbering(Color transparent = {}) : palette{transparent} {}

        unsigned char Find(const Color &color);

    private:
        std::vector<std::pair<Color, unsigned char>> known; // sorted
    };
}

#endif
