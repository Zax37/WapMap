#ifndef H_SHARED_IMAGEFILE
#define H_SHARED_IMAGEFILE

#include "cPID.h"
#include <string>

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

// Reads the images the games use: PID, and 8-bit BMP and PCX. Nothing here touches any shared state, so it can be called
// from many threads.
namespace ImageFile {
    // With the dot, empty for a name without one.
    std::string GetLowerExtension(const std::string &strPath);

    // How much of the file ReadImageInfo needs, 0 for files that aren't images.
    unsigned int GetImageHeaderSize(const std::string &strExt);

    // buf has to contain at least GetImageHeaderSize bytes
    bool ReadImageInfo(const std::string &strExt, const unsigned char *buf, cImageInfo *inf);

    // The palette indices of the pixels, or null. Both the result and the palette, which is null unless the file has its
    // own, belong to the caller.
    byte *DecodeImage(const std::string &strExt, const unsigned char *ptr, unsigned int len, int *pW, int *pH,
                      PID::Palette **pal);
}

#endif
