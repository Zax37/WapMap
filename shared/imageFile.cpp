#include "imageFile.h"
#include <algorithm>
#include <cstring>

std::string ImageFile::GetLowerExtension(const std::string &strPath) {
    size_t dot = strPath.rfind('.'), slash = strPath.rfind('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    std::string strExt = strPath.substr(dot);
    std::ranges::transform(strExt, strExt.begin(), ::tolower);
    return strExt;
}

unsigned int ImageFile::GetImageHeaderSize(const std::string &strExt) {
    if (strExt == ".pid") return 32;
    if (strExt == ".bmp") return 34;
    if (strExt == ".pcx") return 16;
    return 0;
}

bool ImageFile::ReadImageInfo(const std::string &strExt, const unsigned char *buf, cImageInfo *inf) {
    if (strExt == ".pid") {
        PID::HeaderInfo pidinf(buf);
        inf->iWidth = pidinf.GetWidth();
        inf->iHeight = pidinf.GetHeight();
        inf->iFlags = pidinf.GetFlags();
        inf->iOffsetX = pidinf.GetOffsetX();
        inf->iOffsetY = pidinf.GetOffsetY();
        inf->iUser1 = pidinf.GetUserValue(2);
        inf->iUser2 = pidinf.GetUserValue(3);
        inf->iType = cImageInfo::PID;
        return true;
    }

    inf->iFlags = (PID::FLAGS) 0;
    inf->iOffsetX = inf->iOffsetY = 0;
    inf->iUser1 = inf->iUser2 = 0;
    if (strExt == ".bmp") {
        int headerlen = *(int *) (buf + 14);
        short colordepth = (headerlen == 12 ? *(short *) (buf + 24)
                                            : *(short *) (buf + 28));
        int compression = 0;
        if (headerlen > 12) compression = (*(int *) (buf + 30));
        if (buf[0] != 'B' || buf[1] != 'M' || colordepth != 8 || compression != 0)
            return false;
        inf->iWidth = *(int *) (buf + 18);
        inf->iHeight = *(int *) (buf + 22);
        inf->iType = cImageInfo::BMP;
        return true;
    }
    if (strExt == ".pcx") {
        if (buf[0] != 10 || buf[2] != 1 || buf[3] != 8)
            return false;
        inf->iWidth = *(unsigned short *) (buf + 8) - *(unsigned short *) (buf + 4) + 1;
        inf->iHeight = *(unsigned short *) (buf + 10) - *(unsigned short *) (buf + 6) + 1;
        inf->iType = cImageInfo::PCX;
        return true;
    }
    return false;
}

byte *ImageFile::DecodeImage(const std::string &strExt, const unsigned char *ptr, unsigned int len, int *pW, int *pH,
                             PID::Palette **pal) {
    const int MAX_DIMENSION = 1 << 14; // anything bigger is a broken file
    auto validSize = [&](int w, int h) { return w > 0 && h > 0 && w <= MAX_DIMENSION && h <= MAX_DIMENSION; };
    const unsigned char *end = ptr + len;
    *pal = 0;

    if (len >= 34 && ptr[0] == 'B' && ptr[1] == 'M') {
        unsigned int pixeldata = *(unsigned int *) (ptr + 10);
        int width = *(int *) (ptr + 18), height = *(int *) (ptr + 22);
        if (!validSize(width, height)) return 0;
        unsigned int stride = (width + 3) / 4 * 4;
        if (pixeldata > len || len - pixeldata < stride * (height - 1) + width) return 0;

        byte *ret = new byte[width * height];
        for (int y = 0; y < height; y++)
            memcpy(ret + (height - 1 - y) * width, ptr + pixeldata + y * stride, width);
        *pW = width;
        *pH = height;
        return ret;
    }

    if (strExt == ".pcx") {
        if (len < 128 || ptr[3] != 8 || ptr[65] != 1) return 0; // unsupported
        int w = *(unsigned short *) (ptr + 8) - *(unsigned short *) (ptr + 4) + 1,
            h = *(unsigned short *) (ptr + 10) - *(unsigned short *) (ptr + 6) + 1;
        if (!validSize(w, h)) return 0;

        int size = w * h, destpos = 0;
        byte *ret = new byte[size]();
        const unsigned char *src = ptr + 128;
        while (destpos < size && src < end) {
            unsigned char value = *src++;
            int repeat = 1;
            if (value >= 192) {
                if (src == end) break;
                repeat = std::min(value - 192, size - destpos);
                value = *src++;
            }
            memset(ret + destpos, 255 - value, repeat);
            destpos += repeat;
        }
        *pW = w;
        *pH = h;
        return ret;
    }

    if (strExt == ".pid") {
        if (len < 32) return 0;
        PID::HeaderInfo header(ptr);
        int w = header.GetWidth(), h = header.GetHeight();
        if (!validSize(w, h)) return 0;
        if (header.GetFlags() & PID::Flag_OwnPalette) {
            if (len < 32 + 768) return 0;
            *pal = new PID::Palette(end - 768, 768);
        }

        int size = w * h, destpos = 0;
        byte *ret = new byte[size]();
        const unsigned char *src = ptr + 32;
        const bool compressed = header.GetFlags() & PID::Flag_Compression;
        while (destpos < size && src < end) {
            int num = *src++;
            if (compressed) {
                if (num > 128) { // transparent run, already zeroed
                    destpos += num - 128;
                } else {
                    num = std::min({num, size - destpos, int(end - src)});
                    memcpy(ret + destpos, src, num);
                    src += num;
                    destpos += num;
                }
            } else if (num > 192) {
                if (src == end) break;
                num = std::min(num - 192, size - destpos);
                memset(ret + destpos, *src++, num);
                destpos += num;
            } else {
                ret[destpos++] = num;
            }
        }
        *pW = w;
        *pH = h;
        return ret;
    }
    return 0;
}
