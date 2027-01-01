#ifndef H_SHARED_TILELINE
#define H_SHARED_TILELINE

#include <cstdlib>

namespace SHR {
    // Calls add(x, y) for the tiles from one to the other, side by side, without the first one.
    template <typename Add>
    void ForTilesOnLine(int x, int y, int toX, int toY, Add add) {
        const int dx = abs(toX - x), dy = abs(toY - y), stepX = toX > x ? 1 : -1, stepY = toY > y ? 1 : -1;
        for (int doneX = 0, doneY = 0; doneX != dx || doneY != dy;) {
            if (doneY == dy || doneX < dx && (2 * doneX + 1) * dy < (2 * doneY + 1) * dx) {
                x += stepX;
                ++doneX;
            } else {
                y += stepY;
                ++doneY;
            }
            add(x, y);
        }
    }
}

#endif
