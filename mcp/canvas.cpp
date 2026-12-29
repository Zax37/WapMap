#include "canvas.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <zlib.h>

namespace Mcp {
namespace {
    // Characters from the space to the tilde: five columns, the lowest bit is at the top.
    constexpr unsigned char font[95][5] = {
        {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},
        {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x56, 0x20, 0x50}, {0x00, 0x08, 0x07, 0x03, 0x00},
        {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, {0x08, 0x08, 0x3E, 0x08, 0x08},
        {0x00, 0x80, 0x70, 0x30, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x00, 0x60, 0x60, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
        {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x72, 0x49, 0x49, 0x49, 0x46}, {0x21, 0x41, 0x49, 0x4D, 0x33},
        {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x31}, {0x41, 0x21, 0x11, 0x09, 0x07},
        {0x36, 0x49, 0x49, 0x49, 0x36}, {0x46, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x00, 0x14, 0x00, 0x00}, {0x00, 0x40, 0x34, 0x00, 0x00},
        {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x59, 0x09, 0x06},
        {0x3E, 0x41, 0x5D, 0x59, 0x4E}, {0x7C, 0x12, 0x11, 0x12, 0x7C}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
        {0x7F, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x41, 0x51, 0x73},
        {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
        {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x1C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
        {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x26, 0x49, 0x49, 0x49, 0x32},
        {0x03, 0x01, 0x7F, 0x01, 0x03}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
        {0x63, 0x14, 0x08, 0x14, 0x63}, {0x03, 0x04, 0x78, 0x04, 0x03}, {0x61, 0x59, 0x49, 0x4D, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x41},
        {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x41, 0x7F}, {0x04, 0x02, 0x01, 0x02, 0x04}, {0x40, 0x40, 0x40, 0x40, 0x40},
        {0x00, 0x03, 0x07, 0x08, 0x00}, {0x20, 0x54, 0x54, 0x78, 0x40}, {0x7F, 0x28, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x28},
        {0x38, 0x44, 0x44, 0x28, 0x7F}, {0x38, 0x54, 0x54, 0x54, 0x18}, {0x00, 0x08, 0x7E, 0x09, 0x02}, {0x18, 0xA4, 0xA4, 0x9C, 0x78},
        {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x44, 0x7D, 0x40, 0x00}, {0x20, 0x40, 0x40, 0x3D, 0x00}, {0x7F, 0x10, 0x28, 0x44, 0x00},
        {0x00, 0x41, 0x7F, 0x40, 0x00}, {0x7C, 0x04, 0x78, 0x04, 0x78}, {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38},
        {0xFC, 0x18, 0x24, 0x24, 0x18}, {0x18, 0x24, 0x24, 0x18, 0xFC}, {0x7C, 0x08, 0x04, 0x04, 0x08}, {0x48, 0x54, 0x54, 0x54, 0x24},
        {0x04, 0x04, 0x3F, 0x44, 0x24}, {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C},
        {0x44, 0x28, 0x10, 0x28, 0x44}, {0x4C, 0x90, 0x90, 0x90, 0x7C}, {0x44, 0x64, 0x54, 0x4C, 0x44}, {0x00, 0x08, 0x36, 0x41, 0x00},
        {0x00, 0x00, 0x77, 0x00, 0x00}, {0x00, 0x41, 0x36, 0x08, 0x00}, {0x02, 0x01, 0x02, 0x04, 0x02},
    };

    void AppendNumber(std::string &text, std::uint32_t value) {
        for (int shift = 24; shift >= 0; shift -= 8) text += static_cast<char>(value >> shift);
    }

    void AppendChunk(std::string &png, const char *type, const std::string &data) {
        AppendNumber(png, static_cast<std::uint32_t>(data.size()));
        const std::string content = type + data;
        png += content;
        AppendNumber(png, crc32(0, reinterpret_cast<const Bytef *>(content.data()), static_cast<uInt>(content.size())));
    }
}

Canvas::Canvas(int x, int y, int width, int height, double scale, Color background) : left(x), top(y), scale(scale) {
    image.width = std::max(1, static_cast<int>(std::lround(width * scale)));
    image.height = std::max(1, static_cast<int>(std::lround(height * scale)));
    image.pixels.assign(static_cast<size_t>(image.width) * image.height, background);
}

// Numbers that aren't on the picture anyway are cut, so that a broken map can't overflow them.
int Canvas::ToX(double x) const { return static_cast<int>(std::floor(std::clamp((x - left) * scale, -100000.0, 100000.0) + 0.001)); }
int Canvas::ToY(double y) const { return static_cast<int>(std::floor(std::clamp((y - top) * scale, -100000.0, 100000.0) + 0.001)); }

void Canvas::Blend(int x, int y, Color color) {
    if (x < 0 || y < 0 || x >= image.width || y >= image.height) return;
    Color &pixel = image.pixels[static_cast<size_t>(y) * image.width + x];
    const unsigned alpha = color >> 24;
    Color result = 0xFF000000;
    for (int shift = 0; shift <= 16; shift += 8)
        result |= ((color >> shift & 255) * alpha + (pixel >> shift & 255) * (255 - alpha) + 127) / 255 << shift;
    pixel = result;
}

void Canvas::Draw(const Image &source, double x, double y, bool mirror, bool invert) {
    const int x1 = ToX(x), y1 = ToY(y), x2 = ToX(x + source.width), y2 = ToY(y + source.height);
    // Each pixel is the average of all pixels of the image that it covers.
    for (int row = std::max(0, y1); row < std::min(image.height, y2); ++row) {
        const int top1 = std::clamp(static_cast<int>((row - y1) / scale), 0, source.height - 1),
                  top2 = std::clamp(static_cast<int>((row - y1 + 1) / scale), top1 + 1, source.height);
        for (int column = std::max(0, x1); column < std::min(image.width, x2); ++column) {
            const int left1 = std::clamp(static_cast<int>((column - x1) / scale), 0, source.width - 1),
                      left2 = std::clamp(static_cast<int>((column - x1 + 1) / scale), left1 + 1, source.width);
            unsigned red = 0, green = 0, blue = 0, visible = 0;
            for (int sy = top1; sy < top2; ++sy)
                for (int sx = left1; sx < left2; ++sx) {
                    const Color pixel = source.pixels[static_cast<size_t>(invert ? source.height - 1 - sy : sy) * source.width +
                                                      (mirror ? source.width - 1 - sx : sx)];
                    if (!(pixel >> 24)) continue;
                    red += pixel >> 16 & 255;
                    green += pixel >> 8 & 255;
                    blue += pixel & 255;
                    ++visible;
                }
            if (!visible) continue;
            const unsigned alpha = visible * 255 / ((top2 - top1) * (left2 - left1));
            Blend(column, row, alpha << 24 | red / visible << 16 | green / visible << 8 | blue / visible);
        }
    }
}

void Canvas::Fill(double x1, double y1, double x2, double y2, Color color) {
    const int right = std::min(image.width, std::max(ToX(x2), ToX(x1) + 1)), bottom = std::min(image.height, std::max(ToY(y2), ToY(y1) + 1));
    for (int y = std::max(0, ToY(y1)); y < bottom; ++y)
        for (int x = std::max(0, ToX(x1)); x < right; ++x) Blend(x, y, color);
}

void Canvas::Outline(double x1, double y1, double x2, double y2, Color color, int thickness) {
    const int left = ToX(x1), top = ToY(y1), right = std::max(ToX(x2), left + 1), bottom = std::max(ToY(y2), top + 1);
    const auto fill = [&](int fromX, int fromY, int toX, int toY) {
        for (int y = std::max(0, fromY); y < std::min(image.height, toY); ++y)
            for (int x = std::max(0, fromX); x < std::min(image.width, toX); ++x) Blend(x, y, color);
    };
    const int horizontal = std::min(top + thickness, bottom), vertical = std::min(left + thickness, right);
    fill(left, top, right, horizontal);
    fill(left, std::max(bottom - thickness, horizontal), right, bottom);
    fill(left, horizontal, vertical, bottom - thickness);
    fill(std::max(right - thickness, vertical), horizontal, right, bottom - thickness);
}

void Canvas::Line(double x1, double y1, double x2, double y2, Color color) {
    int x = ToX(x1), y = ToY(y1);
    const int endX = ToX(x2), endY = ToY(y2), dx = std::abs(endX - x), dy = -std::abs(endY - y), stepX = x < endX ? 1 : -1, stepY = y < endY ? 1 : -1;
    for (int error = dx + dy;;) {
        Blend(x, y, color);
        if (x == endX && y == endY) break;
        const int twice = 2 * error;
        if (twice >= dy) error += dy, x += stepX;
        if (twice <= dx) error += dx, y += stepY;
    }
}

void Canvas::Arrow(double x1, double y1, double x2, double y2, Color color, bool twoHeaded) {
    Line(x1, y1, x2, y2, color);
    const auto head = [&](double fromX, double fromY, double toX, double toY) {
        const double length = std::hypot(toX - fromX, toY - fromY);
        if (length < 1) return;
        const double size = std::min(8 / scale, length / 2), ux = (toX - fromX) / length * size, uy = (toY - fromY) / length * size;
        Line(toX, toY, toX - ux - uy / 2, toY - uy + ux / 2, color);
        Line(toX, toY, toX - ux + uy / 2, toY - uy - ux / 2, color);
    };
    head(x1, y1, x2, y2);
    if (twoHeaded) head(x2, y2, x1, y1);
}

void Canvas::Text(double x, double y, const std::string &text, Color color, int size, bool centered) {
    std::string line;
    for (const char c : text)
        if ((c & 0xC0) != 0x80) line += c >= ' ' && c <= '~' ? c : c == '\n' ? ' ' : '?';
    int left = ToX(x);
    const int top = ToY(y);
    if (centered) left -= static_cast<int>(line.size()) * 3 * size;
    // a shadow first, so that it can be read on anything
    for (const auto &[offset, shade] : {std::pair{1, Color(0xFF000000)}, std::pair{0, color}})
        for (size_t i = 0; i < line.size(); ++i)
            for (int column = 0; column < 5; ++column)
                for (int row = 0; row < 8; ++row)
                    if (font[line[i] - ' '][column] >> row & 1)
                        for (int py = 0; py < size; ++py)
                            for (int px = 0; px < size; ++px)
                                Blend(left + (static_cast<int>(i) * 6 + column) * size + px + offset, top + row * size + py + offset, shade);
}

std::string Canvas::GetPng() const {
    std::string rows;
    rows.reserve(static_cast<size_t>(image.height) * (image.width * 3 + 1));
    for (int y = 0; y < image.height; ++y) {
        // Every pixel as the difference from the one before it, which compresses best on average.
        rows += '\1';
        Color previous = 0;
        for (int x = 0; x < image.width; ++x) {
            const Color pixel = image.pixels[static_cast<size_t>(y) * image.width + x];
            for (int shift = 16; shift >= 0; shift -= 8) rows += static_cast<char>((pixel >> shift & 255) - (previous >> shift & 255));
            previous = pixel;
        }
    }
    uLongf size = compressBound(static_cast<uLong>(rows.size()));
    std::string packed(size, '\0');
    if (compress2(reinterpret_cast<Bytef *>(packed.data()), &size, reinterpret_cast<const Bytef *>(rows.data()), static_cast<uLong>(rows.size()), 6) != Z_OK)
        throw std::runtime_error("can't compress the picture");
    packed.resize(size);

    std::string header;
    AppendNumber(header, image.width);
    AppendNumber(header, image.height);
    header += {8, 2, 0, 0, 0}; // 8 bits, RGB
    std::string png = "\x89PNG\r\n\x1a\n";
    AppendChunk(png, "IHDR", header);
    AppendChunk(png, "IDAT", packed);
    AppendChunk(png, "IEND", "");
    return png;
}
}
