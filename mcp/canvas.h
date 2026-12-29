#ifndef H_MCP_CANVAS
#define H_MCP_CANVAS

#include <cstdint>
#include <string>
#include <vector>

namespace Mcp {
    using Color = std::uint32_t; // 0xAARRGGBB

    struct Image {
        int width = 0, height = 0;
        std::vector<Color> pixels; // each one is either opaque or completely transparent
    };

    // A picture of a part of the map. Everything is given in the units of the map.
    class Canvas {
    public:
        // The scale is the size of a unit in pixels.
        Canvas(int x, int y, int width, int height, double scale, Color background);

        void Draw(const Image &image, double x, double y, bool mirror = false, bool invert = false);
        void Fill(double x1, double y1, double x2, double y2, Color color);
        void Outline(double x1, double y1, double x2, double y2, Color color, int thickness = 1); // in pixels
        void Line(double x1, double y1, double x2, double y2, Color color);
        void Arrow(double x1, double y1, double x2, double y2, Color color, bool twoHeaded = false);

        // Other characters than ASCII are question marks. The size is in pixels, a letter is 6 x 8 times that.
        void Text(double x, double y, const std::string &text, Color color, int size = 1, bool centered = false);

        double GetScale() const { return scale; }
        int GetWidth() const { return image.width; }
        int GetHeight() const { return image.height; }
        const Image &GetImage() const { return image; }
        std::string GetPng() const;

    private:
        int ToX(double x) const;
        int ToY(double y) const;
        void Blend(int x, int y, Color color);

        Image image;
        int left, top;
        double scale;
    };
}

#endif
