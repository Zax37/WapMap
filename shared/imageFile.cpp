#include "imageFile.h"
#include "sheetFile.h"
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <vector>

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
                             PID::Palette **pal, const std::optional<std::uint32_t> &transparent) {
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
        if (len < 128 || ptr[3] != 8 || (ptr[65] != 1 && ptr[65] != 3)) return 0; // unsupported
        int w = *(unsigned short *) (ptr + 8) - *(unsigned short *) (ptr + 4) + 1,
            h = *(unsigned short *) (ptr + 10) - *(unsigned short *) (ptr + 6) + 1;
        if (!validSize(w, h)) return 0;

        if (ptr[65] == 3) { // every line has its red, then green, then blue parts
            const int part = *(unsigned short *) (ptr + 66);
            if (part < w) return 0;
            std::vector<unsigned char> parts(size_t(part) * 3 * h);
            size_t at = 0;
            for (const unsigned char *src = ptr + 128; at < parts.size() && src < end;) {
                unsigned char value = *src++;
                size_t repeat = 1;
                if (value >= 192) {
                    if (src == end) break;
                    repeat = std::min<size_t>(value - 192, parts.size() - at);
                    value = *src++;
                }
                std::fill_n(parts.begin() + at, repeat, value);
                at += repeat;
            }
            SheetFile::Numbering numbers;
            auto *ret = new byte[w * h];
            for (int y = 0; y < h; ++y) {
                const unsigned char *line = parts.data() + size_t(y) * part * 3;
                for (int x = 0; x < w; ++x) ret[y * w + x] = numbers.Find({line[x], line[part + x], line[part * 2 + x]});
            }
            numbers.palette.resize(256);
            *pal = new PID::Palette(numbers.palette.data(), 768);
            *pW = w;
            *pH = h;
            return ret;
        }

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
        const auto isTransparent = [&](int index) { return ((*pal)->GetColor(index) & 0xFFFFFF) == *transparent; };
        const auto makeTransparent = [&](int index) {
            (*pal)->SetColorRGB(index, *transparent >> 16 & 0xFF, *transparent >> 8 & 0xFF, *transparent & 0xFF);
        };
        int skipped = 0, zero = 0; // the numbers for pixels that were skipped, and for those that are 0 in the file
        if (transparent && *pal && compressed) {
            const int number = header.GetUserValue(2);
            if (number > 0 && number < 256 && isTransparent(number)) {
                skipped = number;
            } else if (!isTransparent(0)) {
                // 0 is a color as well, which has to move to a number without pixels, or to the one with the closest color.
                bool used[256] = {};
                for (const unsigned char *at = ptr + 32; at < end - 768;) {
                    int num = *at++;
                    if (num > 128) continue;
                    for (; num > 0 && at < end - 768; --num) used[*at++] = true;
                }
                int best = INT_MAX;
                for (int i = 1; i < 256 && used[0]; ++i) {
                    if (!used[i]) {
                        (*pal)->SetColorRGB(i, (*pal)->GetColorR(0), (*pal)->GetColorG(0), (*pal)->GetColorB(0));
                        zero = i;
                        break;
                    }
                    if (isTransparent(i)) continue;
                    int distance = 0;
                    for (int shift : {0, 8, 16}) {
                        const int difference = int((*pal)->GetColor(i) >> shift & 0xFF) - int((*pal)->GetColor(0) >> shift & 0xFF);
                        distance += difference * difference;
                    }
                    if (distance < best) best = distance, zero = i;
                }
                makeTransparent(0);
            }
        } else if (transparent && !*pal && header.GetFlags() & PID::Flag_Lights) {
            *pal = new PID::Palette(); // greys
            makeTransparent(0);
            makeTransparent(128);
        }
        while (destpos < size && src < end) {
            int num = *src++;
            if (compressed) {
                if (num > 128) { // transparent run
                    num = std::min(num - 128, size - destpos);
                    memset(ret + destpos, skipped, num);
                    destpos += num;
                } else {
                    num = std::min({num, size - destpos, int(end - src)});
                    memcpy(ret + destpos, src, num);
                    if (zero) std::replace(ret + destpos, ret + destpos + num, byte(0), byte(zero));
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

bool ImageFile::LookAlike(const Pixels &a, const Pixels &b) {
    constexpr int maxShift = 4;         // in pixels
    constexpr double maxDifference = 16; // of a color on average, out of 255
    if (a.colors.empty() || b.colors.empty() || std::abs(a.width - b.width) > maxShift || std::abs(a.height - b.height) > maxShift)
        return false;
    if (a.width == b.width && a.height == b.height && a.colors == b.colors) return true;
    const auto at = [](const Pixels &image, int x, int y) -> std::uint32_t {
        return x < 0 || y < 0 || x >= image.width || y >= image.height ? 0 : image.colors[size_t(y) * image.width + x];
    };
    const auto isVisible = [](std::uint32_t color) { return color >> 24 > 127; };
    const auto lookAlike = [&](int shiftX, int shiftY) {
        long long visible = 0, onlyInOne = 0, difference = 0;
        for (int y = std::min(0, shiftY); y < std::max(a.height, b.height + shiftY); ++y)
            for (int x = std::min(0, shiftX); x < std::max(a.width, b.width + shiftX); ++x) {
                const auto first = at(a, x, y), second = at(b, x - shiftX, y - shiftY);
                if (isVisible(first) != isVisible(second)) {
                    ++onlyInOne;
                } else if (isVisible(first)) {
                    ++visible;
                    int most = 0;
                    for (int shift : {0, 8, 16}) most = std::max(most, std::abs(int(first >> shift & 255) - int(second >> shift & 255)));
                    difference += most;
                }
            }
        return visible > 0 && onlyInOne * 20 <= visible && difference <= maxDifference * visible;
    };
    const int rangeX = std::abs(a.width - b.width), rangeY = std::abs(a.height - b.height);
    for (int y = -rangeY; y <= rangeY; ++y)
        for (int x = -rangeX; x <= rangeX; ++x)
            if (lookAlike(x, y)) return true;
    return false;
}
