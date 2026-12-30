#include "../editing_ww.h"
#include "../../games/editor.h"
#include "../../langID.h"
#include "../../version.h"
#include "../dialog.h"
#include <algorithm>
#include <memory>
#include <utility>

WWD::Object *State::EditingWW::FindInRoom(WWD::Parser &map, bool (Games::Game::*check)(const Games::Object &))
{
    auto *game = GetGameScript();
    auto *plane = map.GetMainPlane();
    if (!game || !plane) return nullptr;
    for (int i = 0; i < plane->GetObjectsCount(); ++i)
        if (auto *object = plane->GetObjectByIterator(i); (game->*check)(Games::ToScript(*object))) return object;
    return nullptr;
}

// The nearest room that has such an object: before this one first when looking backwards, otherwise only after it.
bool State::EditingWW::NavigateToOtherRoom(bool (Games::Game::*check)(const Games::Object &), bool backwards)
{
    auto *format = hParser->GetFormat();
    auto *game = GetGameScript();
    if (!format || !game) return false;
    const auto rooms = format->GetRooms();
    const int count = static_cast<int>(rooms.size()), current = format->GetRoom();
    std::vector<int> order;
    if (backwards) for (int i = current - 1; i >= 0; --i) order.push_back(i);
    for (int i = current + 1; i < count; ++i) order.push_back(i);
    for (const int number : order) {
        if (rooms[number].name.empty()) continue; // all of them at once
        const auto &logics = rooms[number].logics;
        if (std::none_of(logics.begin(), logics.end(), [&](const std::string &logic) {
            const auto *type = game->GetType(logic, "");
            return logic == game->GetInfo().startLogic || type && type->Is("levelEnd");
        })) continue;
        const std::unique_ptr<WWD::Parser> room(format->PeekRoom(number));
        if (auto *object = FindInRoom(*room, check)) {
            NavigateTo({number, object->GetParam(WWD::Param_LocationX), object->GetParam(WWD::Param_LocationY)});
            return true;
        }
    }
    return false;
}

void State::EditingWW::NavigateToStartLocation(bool anyRoom)
{
    int x = hParser->GetStartX(), y = hParser->GetStartY();
    if (const auto &info = Games::GetInfo(hParser->GetGame()); !info.startLogic.empty()) {
        if (auto *object = FindInRoom(*hParser, &Games::Game::IsStart)) {
            x = object->GetX();
            y = object->GetY();
        } else if (anyRoom && NavigateToOtherRoom(&Games::Game::IsStart, true)) return;
        else if (anyRoom && info.startPlace) return NavigateTo(*info.startPlace);
    }
    fCamX = x - (vPort->GetWidth() / 2 / fZoom);
    fCamY = y - (vPort->GetHeight() / 2 / fZoom);
}

void State::EditingWW::NavigateToEndLocation()
{
    if (auto *object = FindInRoom(*hParser, &Games::Game::IsEnd)) {
        fCamX = object->GetX() - (vPort->GetWidth() / 2 / fZoom);
        fCamY = object->GetY() - (vPort->GetHeight() / 2 / fZoom);
    } else if (!NavigateToOtherRoom(&Games::Game::IsEnd, false))
        State::MessageBox(PRODUCT_NAME, GETL2S("Various", "NoFinish"), ST_DIALOG_ICON_INFO);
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

std::optional<Games::Destination> State::EditingWW::GetWarpDestination(WWD::Object *warp)
{
    const auto *type = GetObjectType(warp);
    if (!type || !type->Is("warp")) return {};
    if (type->HasDestination())
        return GetGameScript()->GetDestination(Games::ToScript(*warp), GetScriptContext(warp->GetX(), warp->GetY()));
    const int x = warp->GetParam(WWD::Param_SpeedX), y = warp->GetParam(WWD::Param_SpeedY);
    if (x <= 0 && y <= 0) return {};
    return Games::Destination{{}, x, y};
}

void State::EditingWW::NavigateToWarpDestination(WWD::Object *warp)
{
    const auto destination = GetWarpDestination(warp);
    if (!destination) return;
    const int x = warp->GetX(), y = warp->GetY();
    auto *format = hParser->GetFormat();
    if (destination->room && format && *destination->room != format->GetRoom()) {
        leftWarp = {format->GetRoom(), x, y};
    } else {
        auto *document = MDI->GetActiveDoc();
        document->fPrevWarpX = x;
        document->fPrevWarpY = y;
        document->iPrevWarpRoom = -1;
    }
    NavigateTo(*destination);
}

void State::EditingWW::NavigateToPreviousWarp()
{
    const auto *document = MDI->GetActiveDoc();
    const int x = document->fPrevWarpX, y = document->fPrevWarpY;
    if (x <= 0 || y <= 0) return;
    Games::Destination destination{{}, x, y};
    if (document->iPrevWarpRoom >= 0) destination.room = document->iPrevWarpRoom;
    NavigateTo(destination);
}

void State::EditingWW::NavigateTo(const Games::Destination &destination)
{
    nextPlace = destination;
    auto *format = hParser->GetFormat();
    if (const auto areas = format ? format->GetRoomAreas() : std::vector<WWD::MapFormat::RoomArea>(); destination.room && !areas.empty()) {
        // All rooms are open, each one in its own place.
        const auto rooms = format->GetRooms();
        const auto &name = rooms[*destination.room].name;
        for (const auto &area : areas) {
            if (area.name != name) continue;
            nextPlace->room.reset();
            nextPlace->x = area.x1 + destination.x.value_or(0);
            nextPlace->y = area.y1 + destination.y.value_or(0);
            FinishNavigation();
            return;
        }
    }
    if (!destination.room || !format || *destination.room == format->GetRoom()) FinishNavigation();
    else MDI->OpenRoom(*destination.room);
}

bool State::EditingWW::FinishNavigation()
{
    const auto place = std::exchange(nextPlace, {});
    const auto left = std::exchange(leftWarp, {});
    if (!place) return false;
    auto *format = hParser->GetFormat();
    if (place->room && (!format || format->GetRoom() != *place->room)) return false; // it didn't open
    if (left.room >= 0) {
        auto *document = MDI->GetActiveDoc();
        document->fPrevWarpX = left.x;
        document->fPrevWarpY = left.y;
        document->iPrevWarpRoom = left.room;
    }
    if (place->x || place->y) NavigateToPoint(place->x.value_or(0), place->y.value_or(0));
    else {
        auto *plane = hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); place->logic == object->GetLogic()) {
                NavigateToPoint(object->GetX(), object->GetY());
                return true;
            }
        NavigateToStartLocation();
    }
    return true;
}

void State::EditingWW::AddRoomsToContext(SHR::Context *context, int x, int y)
{
    const auto *format = hParser->GetFormat();
    if (!format) return;
    const auto areas = format->GetRoomAreas();
    const auto here = std::find_if(areas.begin(), areas.end(), [&](const auto &area) {
        return x >= area.x1 && x < area.x2 && y >= area.y1 && y < area.y2;
    });
    if (here == areas.end()) return;
    const int number = static_cast<int>(here - areas.begin());
    const auto add = [&](int room) {
        if (context->GetElementByID(OBJMENU::ROOM_GOTO + room)) return;
        const auto caption = std::string(GETL2S("Win_Rooms", "GoTo")) + " " + areas[room].name;
        context->AddElement(OBJMENU::ROOM_GOTO + room, caption.c_str(), GV->sprIcons16[Icon16_Warp]);
    };
    const auto exits = format->GetRoomExits();
    for (const auto &exit : exits) if (exit.from == number) add(exit.to);
    for (const auto &exit : exits) if (exit.to == number) add(exit.from);
}

bool State::EditingWW::GoToRoomFromContext(int id)
{
    const auto *format = hParser->GetFormat();
    const auto areas = format ? format->GetRoomAreas() : std::vector<WWD::MapFormat::RoomArea>();
    const int room = id - OBJMENU::ROOM_GOTO;
    if (room < 0 || room >= static_cast<int>(areas.size())) return false;
    NavigateTo({room, (areas[room].x2 - areas[room].x1) / 2, (areas[room].y2 - areas[room].y1) / 2});
    vPort->MarkToRedraw();
    return true;
}
