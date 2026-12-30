// Small squares on the map that can be dragged. What they are for is up to the caller; places are in pixels of the active plane.
#include "../editing_ww.h"
#include "../../../shared/commonFunc.h"
#include <cmath>

extern HGE *hge;

namespace {
    constexpr int HandleSize = 5, HandleReach = 8; // from the center, regardless of zoom
}

void State::EditingWW::RenderHandle(HandlePlace place) {
    const int x = Wrd2ScrX(GetActivePlane(), place.first), y = Wrd2ScrY(GetActivePlane(), place.second);
    for (const auto &[size, color] : {std::pair{HandleSize, 0xFF000000u}, {HandleSize - 1, 0xFFFFFFFFu}, {HandleSize - 3, 0xFFFFAE00u}}) {
        SHR::SetQuad(&q, color, x - size, y - size, x + size, y + size);
        hge->Gfx_RenderQuad(&q);
    }
}

int State::EditingWW::FindHandle(const std::vector<HandlePlace> &places, float screenX, float screenY) {
    for (size_t i = 0; i < places.size(); ++i)
        if (std::abs(Wrd2ScrX(GetActivePlane(), places[i].first) - screenX) <= HandleReach &&
            std::abs(Wrd2ScrY(GetActivePlane(), places[i].second) - screenY) <= HandleReach) return static_cast<int>(i);
    return -1;
}

void State::EditingWW::SetHandleCursor(double directionX, double directionY) {
    constexpr double straight = 0.4142; // tangent of 22.5 degrees
    const double x = std::abs(directionX), y = std::abs(directionY);
    if (x == 0 && y == 0) GV->SetCursor(DRAG);
    else if (y <= x * straight) GV->SetCursor(RESIZE_X);
    else if (x <= y * straight) GV->SetCursor(RESIZE_Y);
    else GV->SetCursor((directionX > 0) == (directionY > 0) ? RESIZE_DOWN : RESIZE_UP);
}
