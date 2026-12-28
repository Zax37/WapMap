#include "../editing_ww.h"

void State::EditingWW::NavigateToStartLocation()
{
    fCamX = hParser->GetStartX() - (vPort->GetWidth() / 2 / fZoom);
    fCamY = hParser->GetStartY() - (vPort->GetHeight() / 2 / fZoom);
}

void State::EditingWW::NavigateToEndLocation()
{
    for (int i = 0; i < hParser->GetMainPlane()->GetObjectsCount(); ++i) {
        auto object = hParser->GetMainPlane()->GetObjectByIterator(i);

        const auto *type = GetObjectType(object);
        if (type && type->Is("levelEnd")) {
            fCamX = object->GetX() - (vPort->GetWidth() / 2 / fZoom);
            fCamY = object->GetY() - (vPort->GetHeight() / 2 / fZoom);

            return;
        }
    }
}

void State::EditingWW::NavigateToPoint(int x, int y)
{
    auto* mainPlane = hParser->GetMainPlane();
    if (x > mainPlane->GetPlaneWidthPx())
        x = mainPlane->GetPlaneWidthPx();
    if (y > mainPlane->GetPlaneHeightPx())
        y = mainPlane->GetPlaneHeightPx();
    fCamX = x - (vPort->GetWidth() / 2 / fZoom);
    fCamY = y - (vPort->GetHeight() / 2 / fZoom);
}

void State::EditingWW::NavigateToWarpDestination(WWD::Object *warp)
{
    int destX = warp->GetParam(WWD::Param_SpeedX), destY = warp->GetParam(WWD::Param_SpeedY);
    if (destX > 0 || destY > 0) {
        MDI->GetActiveDoc()->fPrevWarpX = warp->GetX();
        MDI->GetActiveDoc()->fPrevWarpY = warp->GetY();
        NavigateToPoint(destX, destY);
    }
}