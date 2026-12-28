#ifndef WAPMAP_RGBA_IMAGE_H
#define WAPMAP_RGBA_IMAGE_H

#include <cstddef>
#include <optional>
#include <vector>

// Plain CPU image: rows top to bottom, four bytes (R, G, B, A) per pixel.
struct RgbaImage {
    int width{};
    int height{};
    std::vector<unsigned char> bytes;

    RgbaImage() = default;
    RgbaImage(int imageWidth, int imageHeight)
        : width(imageWidth), height(imageHeight),
          bytes(static_cast<std::size_t>(imageWidth) * static_cast<std::size_t>(imageHeight) * 4) {}

    unsigned char* pixel(int x, int y) {
        return bytes.data() + (static_cast<std::size_t>(y) * width + x) * 4;
    }
    const unsigned char* pixel(int x, int y) const {
        return bytes.data() + (static_cast<std::size_t>(y) * width + x) * 4;
    }
    void set(int x, int y, unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255) {
        auto* target = pixel(x, y);
        target[0] = r; target[1] = g; target[2] = b; target[3] = a;
    }
};

// Decodes PNG, JPEG, BMP, TGA, GIF, PSD and PNM data.
std::optional<RgbaImage> DecodeImage(const void* data, std::size_t size);

#endif
