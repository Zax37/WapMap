#include "sheetFile.h"
#include "cPID.h"
#include <zlib.h>
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace SheetFile {
namespace {
    constexpr int MaxSize = 16384;

    unsigned Read32(const unsigned char *p) { return unsigned(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

    void Write32(Bytes &out, int value) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<unsigned char>(unsigned(value) >> i * 8));
    }
}

Sheet ReadPng(const Bytes &file) {
    const auto fail = [](const char *what) { throw std::runtime_error(what); };
    static const unsigned char signature[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    if (file.size() < 33 || memcmp(file.data(), signature, 8)) fail("this is not a PNG file");
    Sheet sheet;
    Bytes packed;
    int depth = 0, type = 0;
    for (size_t at = 8; at + 12 <= file.size();) {
        const size_t length = Read32(&file[at]);
        if (length > file.size() - at - 12) fail("the file is cut off");
        const auto *name = &file[at + 4], *data = name + 4;
        if (!memcmp(name, "IHDR", 4) && length >= 13) {
            const unsigned width = Read32(data), height = Read32(data + 4);
            if (!width || !height || width > MaxSize || height > MaxSize) fail("wrong size");
            sheet.width = width, sheet.height = height;
            depth = data[8], type = data[9];
            if (depth != 8 || (type != 3 && type != 2 && type != 6) || data[12]) fail("only 8-bit PNGs without interlacing are supported");
        } else if (!memcmp(name, "PLTE", 4)) {
            for (size_t i = 0; i + 3 <= length && i < 768; i += 3) sheet.palette.push_back({data[i], data[i + 1], data[i + 2]});
        } else if (!memcmp(name, "IDAT", 4)) {
            packed.insert(packed.end(), data, data + length);
        } else if (!memcmp(name, "IEND", 4)) break;
        at += length + 12;
    }
    if (!sheet.width) fail("the file is cut off");
    sheet.indexed = type == 3;
    sheet.channels = type == 3 ? 1 : type == 2 ? 3 : 4;
    const size_t pixel = sheet.channels, row = sheet.width * pixel;
    Bytes raw((row + 1) * sheet.height);
    uLongf size = static_cast<uLongf>(raw.size());
    if (uncompress(raw.data(), &size, packed.data(), static_cast<uLong>(packed.size())) != Z_OK || size != raw.size())
        fail("the file is damaged");
    sheet.pixels.resize(row * sheet.height);
    for (int y = 0; y < sheet.height; ++y) {
        const auto *source = &raw[(row + 1) * y];
        auto *line = &sheet.pixels[row * y];
        const auto *above = y ? line - row : nullptr;
        const int filter = *source++;
        for (size_t x = 0; x < row; ++x) {
            const int left = x >= pixel ? line[x - pixel] : 0, up = above ? above[x] : 0,
                corner = above && x >= pixel ? above[x - pixel] : 0;
            int guess = 0;
            if (filter == 1) guess = left;
            else if (filter == 2) guess = up;
            else if (filter == 3) guess = (left + up) / 2;
            else if (filter == 4) {
                const int p = left + up - corner, a = std::abs(p - left), b = std::abs(p - up), c = std::abs(p - corner);
                guess = a <= b && a <= c ? left : b <= c ? up : corner;
            }
            line[x] = static_cast<unsigned char>(source[x] + guess);
        }
    }
    return sheet;
}

Bytes MakePid(const Bytes &pixels, int width, int height, int offsetX, int offsetY, const std::vector<Color> &palette) {
    Bytes out;
    for (int value : {10, PID::Flag_Transparency | PID::Flag_Compression | PID::Flag_OwnPalette, width, height, offsetX, offsetY, 0, 0})
        Write32(out, value);
    for (size_t at = 0; at < pixels.size();) {
        const bool empty = !pixels[at];
        size_t length = 1;
        while (length < (empty ? 127 : 128) && at + length < pixels.size() && !pixels[at + length] == empty) ++length;
        if (empty) out.push_back(static_cast<unsigned char>(128 + length));
        else {
            out.push_back(static_cast<unsigned char>(length));
            out.insert(out.end(), pixels.begin() + at, pixels.begin() + at + length);
        }
        at += length;
    }
    for (const auto &color : palette) out.insert(out.end(), color.begin(), color.end());
    return out;
}

unsigned char Numbering::Find(const Color &color) {
    const auto found = std::lower_bound(known.begin(), known.end(), color, [](const auto &one, const Color &other) { return one.first < other; });
    if (found != known.end() && found->first == color) return found->second;
    unsigned char number = 0;
    if (palette.size() < 256) {
        number = static_cast<unsigned char>(palette.size());
        palette.push_back(color);
    } else {
        int best = INT_MAX;
        for (int i = 1; i < 256; ++i) {
            int distance = 0;
            for (int c = 0; c < 3; ++c) distance += (palette[i][c] - color[c]) * (palette[i][c] - color[c]);
            if (distance < best) best = distance, number = static_cast<unsigned char>(i);
        }
    }
    known.insert(found, {color, number});
    return number;
}
}
