#include "iconFile.h"
#include "sheetFile.h"
#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace {
    using Bytes = std::vector<unsigned char>;

    struct Image {
        int size = 0;
        std::vector<std::uint32_t> pixels;
    };

    [[noreturn]] void Fail(const char *what) { throw std::runtime_error(what); }

    std::uint32_t Read(const Bytes &file, size_t at, int bytes) {
        if (at > file.size() || file.size() - at < static_cast<size_t>(bytes)) Fail("the file is cut off");
        std::uint32_t value = 0;
        for (int i = bytes; i--;) value = value << 8 | file[at + i];
        return value;
    }

    Image ReadPicture(const Bytes &data) {
        const auto sheet = SheetFile::ReadPng(data);
        if (sheet.width != sheet.height || sheet.indexed) Fail("unknown kind of an icon");
        Image image{sheet.width, {}};
        for (size_t at = 0; at < sheet.pixels.size(); at += sheet.channels) {
            const auto *pixel = &sheet.pixels[at];
            const std::uint32_t alpha = sheet.channels == 4 ? pixel[3] : 255;
            image.pixels.push_back(alpha << 24 | pixel[0] << 16 | pixel[1] << 8 | pixel[2]);
        }
        return image;
    }

    // A bitmap without the header of its file, and the mask of what is transparent below it.
    Image ReadBitmap(const Bytes &data) {
        const size_t header = Read(data, 0, 4);
        const auto size = Read(data, 4, 4), bits = Read(data, 14, 2);
        if (!size || size > 256 || Read(data, 16, 4) || (bits != 1 && bits != 4 && bits != 8 && bits != 24 && bits != 32))
            Fail("unknown kind of an icon");
        size_t colors = header < 36 ? 0 : Read(data, 32, 4);
        if (bits <= 8 && (!colors || colors > size_t(1) << bits)) colors = size_t(1) << bits;
        if (bits > 8) colors = 0;
        const size_t pixels = header + colors * 4, row = (size * bits + 31) / 32 * 4;
        const size_t mask = pixels + row * size, maskRow = (size + 31) / 32 * 4;
        Image image{static_cast<int>(size), {}};
        bool hasOpacity = false;
        for (std::uint32_t y = size; y--;)
            for (std::uint32_t x = 0; x < size; ++x) {
                const size_t line = pixels + row * y;
                std::uint32_t color;
                if (bits <= 8) {
                    const auto index = Read(data, line + x * bits / 8, 1) >> (8 - bits - x * bits % 8) & ((1u << bits) - 1);
                    color = index < colors ? Read(data, header + index * 4, 3) : 0;
                } else color = Read(data, line + x * bits / 8, static_cast<int>(bits / 8));
                if (bits < 32) color |= Read(data, mask + maskRow * y + x / 8, 1) >> (7 - x % 8) & 1 ? 0 : 0xFF000000;
                hasOpacity |= color >> 24 != 0;
                image.pixels.push_back(color);
            }
        if (!hasOpacity)
            for (auto &color : image.pixels) color |= 0xFF000000;
        return image;
    }

    // Every new pixel is the average of the old ones it covers.
    std::vector<std::uint32_t> Resize(const Image &image, int size) {
        std::vector<std::uint32_t> result;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                const int left = x * image.size / size, right = std::max((x + 1) * image.size / size, left + 1);
                const int top = y * image.size / size, bottom = std::max((y + 1) * image.size / size, top + 1);
                std::uint32_t alpha = 0, sums[3] = {}, count = 0;
                for (int fromY = top; fromY < bottom; ++fromY)
                    for (int fromX = left; fromX < right; ++fromX, ++count) {
                        const auto color = image.pixels[size_t(fromY) * image.size + fromX];
                        alpha += color >> 24;
                        for (int i = 0; i < 3; ++i) sums[i] += (color >> i * 8 & 255) * (color >> 24);
                    }
                std::uint32_t color = alpha / count << 24;
                for (int i = 0; alpha && i < 3; ++i) color |= sums[i] / alpha << i * 8;
                result.push_back(color);
            }
        return result;
    }
}

std::vector<std::uint32_t> IconFile::Read(const std::vector<unsigned char> &file, int size) {
    if (::Read(file, 0, 4) != 0x10000) Fail("this is not an icon");
    const auto count = ::Read(file, 4, 2);
    size_t best = 0;
    long bestRank = -1;
    for (std::uint32_t i = 0; i < count; ++i) {
        const size_t entry = 6 + i * 16;
        int width = static_cast<int>(::Read(file, entry, 1));
        if (!width) width = 256;
        // The right size, then the smallest of the bigger ones, then the biggest; of equal ones that with more colors.
        const long rank = (width == size ? 2000 : width > size ? 1000 - width : width) * 100L + static_cast<long>(::Read(file, entry + 6, 2));
        if (rank > bestRank) best = entry, bestRank = rank;
    }
    if (bestRank < 0) Fail("this is not an icon");
    const size_t length = ::Read(file, best + 8, 4), at = ::Read(file, best + 12, 4);
    if (at > file.size() || length > file.size() - at || length < 40) Fail("the file is cut off");
    const Bytes data(file.begin() + at, file.begin() + at + length);
    const auto image = data[0] == 0x89 ? ReadPicture(data) : ReadBitmap(data);
    return image.size == size ? image.pixels : Resize(image, size);
}
