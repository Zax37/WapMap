#ifndef H_SHARED_IMAGEFILE
#define H_SHARED_IMAGEFILE

#include "cPID.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct cImageInfo {
    enum Format {
        PID = 0,
        BMP,
        PCX
    };
    enum Level {
        Dimensions,
        Full
    };

    Format iType;

    int iWidth;
    int iHeight;

    int iOffsetX, iOffsetY;
    int iUser1, iUser2;
    PID::FLAGS iFlags;
};

// Reads the images the games use: PID, 8-bit BMP, and PCX with 8 or 24 bits. Nothing here touches any shared state, so it can be called
// from many threads.
namespace ImageFile {
    // With the dot, empty for a name without one.
    std::string GetLowerExtension(const std::string &strPath);

    // How much of the file ReadImageInfo needs, 0 for files that aren't images.
    unsigned int GetImageHeaderSize(const std::string &strExt);

    // buf has to contain at least GetImageHeaderSize bytes
    bool ReadImageInfo(const std::string &strExt, const unsigned char *buf, cImageInfo *inf);

    // The palette indices of the pixels, or null. Both the result and the palette, which is null unless the file has its
    // own, belong to the caller. In games that recognize transparent pixels by a color (0xRRGGBB), it's also in the palette
    // for the pixels a PID file skips, and strengths of light are greys, with nothing where they don't change the map.
    byte *DecodeImage(const std::string &strExt, const unsigned char *ptr, unsigned int len, int *pW, int *pH,
                      PID::Palette **pal, const std::optional<std::uint32_t> &transparent = {});

    struct Pixels {
        int width = 0, height = 0;
        std::vector<std::uint32_t> colors; // ARGB
    };

    // Whether people would take them for the same picture. Levels of Claw have their own palettes, so the same image is never
    // exactly the same in two of them, and some are cut a few pixels differently.
    bool LookAlike(const Pixels &a, const Pixels &b);
}

#endif
