// Which pictures people would take for the same one.
#include "imageFile.h"

#include <cstdio>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

// A filled square with a transparent margin on each side.
static ImageFile::Pixels Square(int left, int top, int right, int bottom, std::uint32_t color, int size = 40) {
    ImageFile::Pixels result{left + size + right, top + size + bottom, {}};
    for (int y = 0; y < result.height; ++y)
        for (int x = 0; x < result.width; ++x)
            result.colors.push_back(x >= left && x < left + size && y >= top && y < top + size ? color : 0x00FFFFFF);
    return result;
}

int main() {
    using ImageFile::LookAlike;
    const auto square = Square(2, 2, 2, 2, 0xFF808080);
    CHECK(LookAlike(square, square));
    CHECK(LookAlike(square, Square(2, 2, 2, 2, 0xFF88807A))); // another palette
    CHECK(!LookAlike(square, Square(2, 2, 2, 2, 0xFFC08080))); // red
    CHECK(LookAlike(square, Square(0, 1, 2, 2, 0xFF808080)) && LookAlike(Square(0, 1, 2, 2, 0xFF808080), square)); // cut closer
    CHECK(!LookAlike(square, Square(2, 2, 2, 2, 0xFF808080, 30)));
    CHECK(!LookAlike(square, Square(2, 2, 12, 2, 0xFF808080)));
    CHECK(!LookAlike({}, {}) && !LookAlike(square, {}));
    if (!failures) printf("OK\n");
    return failures ? 1 : 0;
}
