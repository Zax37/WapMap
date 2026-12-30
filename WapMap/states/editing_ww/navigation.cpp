#include "../editing_ww.h"
#include "../../games/editor.h"
#include "../../langID.h"
#include "../../version.h"
#include "../dialog.h"
#include <algorithm>
#include <cmath>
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

State::EditingWW::JourneyScope::JourneyScope(EditingWW &state, Journey::Way way) : state(state), begins(!state.journey || state.journey->opensRoom)
{
    if (!begins) return;
    const auto *document = state.MDI ? state.MDI->GetActiveDoc() : nullptr;
    state.journey = Journey{way, state.GetPlace(), document ? document->versions : nullptr};
    state.journey->width = state.vPort->GetWidth();
    state.journey->height = state.vPort->GetHeight();
}

State::EditingWW::JourneyScope::~JourneyScope()
{
    if (begins && !state.journey->opensRoom) state.FinishJourney();
}

void State::EditingWW::FinishJourney()
{
    const auto left = std::exchange(journey, {});
    const auto *document = MDI ? MDI->GetActiveDoc() : nullptr;
    if (left && document && document->versions && left->map.lock() == document->versions) {
        KeepCameraOnMap();
        auto &places = document->versions->places;
        const auto now = GetPlace();
        if (left->way == Journey::New) {
            const bool same = now.room == left->from.room && std::abs(now.x - left->from.x) < 1 && std::abs(now.y - left->from.y) < 1;
            if (!same) places.Leave(left->from);
        } else {
            const bool back = left->way == Journey::Back;
            const auto *place = places.Get(back);
            if (place && place->room == now.room) places.Go(back, left->from);
        }
    }
    if (hAppMenu) hAppMenu->SyncLocationHistory();
}

std::pair<float, float> State::EditingWW::GetHalfOfView()
{
    if (journey && journey->opensRoom) return {journey->width / 2 / fZoom, journey->height / 2 / fZoom};
    return {vPort->GetWidth() / 2 / fZoom, vPort->GetHeight() / 2 / fZoom};
}

cLocationHistory::Place State::EditingWW::GetPlace()
{
    const auto [width, height] = GetHalfOfView();
    const auto *format = hParser ? hParser->GetFormat() : nullptr;
    return {format ? format->GetRoom() : -1, fCamX + width, fCamY + height};
}

void State::EditingWW::ShowPlace(float x, float y)
{
    const auto [width, height] = GetHalfOfView();
    fCamX = x - width;
    fCamY = y - height;
    vPort->MarkToRedraw();
}

bool State::EditingWW::CanNavigateInHistory(bool back)
{
    const auto *document = MDI ? MDI->GetActiveDoc() : nullptr;
    return document && document->versions && document->versions->places.Get(back);
}

void State::EditingWW::NavigateInHistory(bool back)
{
    if (!CanNavigateInHistory(back)) return;
    const auto place = *MDI->GetActiveDoc()->versions->places.Get(back);
    const JourneyScope scope(*this, back ? Journey::Back : Journey::Forward);
    if (const auto *format = hParser->GetFormat(); format && place.room != format->GetRoom())
        journey->opensRoom = MDI->OpenRoom(place.room);
    else ShowPlace(place.x, place.y);
}

void State::EditingWW::NavigateToRoom(int room)
{
    const JourneyScope scope(*this);
    journey->opensRoom = MDI->OpenRoom(room);
}

void State::EditingWW::NavigateToStartLocation(bool anyRoom)
{
    const JourneyScope scope(*this);
    ShowStartLocation(anyRoom);
}

void State::EditingWW::ShowStartLocation(bool anyRoom)
{
    int x = hParser->GetStartX(), y = hParser->GetStartY();
    if (const auto &info = Games::GetInfo(hParser->GetGame()); !info.startLogic.empty()) {
        if (auto *object = FindInRoom(*hParser, &Games::Game::IsStart)) {
            x = object->GetX();
            y = object->GetY();
        } else if (anyRoom && NavigateToOtherRoom(&Games::Game::IsStart, true)) return;
        else if (anyRoom && info.startPlace) return NavigateTo(*info.startPlace);
    }
    ShowPlace(x, y);
}

void State::EditingWW::NavigateToEndLocation()
{
    const JourneyScope scope(*this);
    if (auto *object = FindInRoom(*hParser, &Games::Game::IsEnd)) {
        ShowPlace(object->GetX(), object->GetY());
    } else if (!NavigateToOtherRoom(&Games::Game::IsEnd, false))
        State::MessageBox(PRODUCT_NAME, GETL2S("Various", "NoFinish"), ST_DIALOG_ICON_INFO);
}

void State::EditingWW::NavigateToPoint(int x, int y)
{
    const JourneyScope scope(*this);
    ShowPoint(x, y);
}

void State::EditingWW::ShowPoint(int x, int y)
{
    auto* mainPlane = hParser->GetMainPlane();
    if (x > mainPlane->GetPlaneWidthPx())
        x = mainPlane->GetPlaneWidthPx();
    if (y > mainPlane->GetPlaneHeightPx())
        y = mainPlane->GetPlaneHeightPx();
    ShowPlace(x, y);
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
    NavigateTo(*destination);
}

std::optional<cRoomScene::Passage> State::EditingWW::FindPassage(float x, float y)
{
    if (iMode != EWW_MODE_OBJECT || iActiveTool != EWW_TOOL_NONE) return {};
    const auto scene = GetRoomScene();
    const float left = vPort->GetX(), top = vPort->GetY(); // the scene is drawn from the corner of the view
    auto passage = scene ? scene->FindPassage(*this, x - left, y - top) : std::nullopt;
    if (passage) {
        passage->x1 += left, passage->x2 += left;
        passage->y1 += top, passage->y2 += top;
    }
    return passage;
}

std::string State::EditingWW::GetPassageLabel(const cRoomScene::Passage &passage)
{
    const int room = passage.destination.room.value_or(0);
    const auto info = hParser->GetFormat()->GetRooms()[room];
    return std::string(GETL2S("EditObj_Warp", "Context_GoBack")) + ": " +
        Games::GetText(GetGameScript()->GetRoomLabel(Games::ToScript(info, room, *hParser)));
}

void State::EditingWW::NavigateTo(const Games::Destination &destination)
{
    const JourneyScope scope(*this);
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
    else if (!(journey->opensRoom = MDI->OpenRoom(*destination.room))) nextPlace.reset();
}

bool State::EditingWW::FinishNavigation()
{
    const auto place = std::exchange(nextPlace, {});
    auto *format = hParser->GetFormat();
    if (journey && journey->way != Journey::New) {
        const auto *left = CanNavigateInHistory(journey->way == Journey::Back)
            ? MDI->GetActiveDoc()->versions->places.Get(journey->way == Journey::Back) : nullptr;
        if (!left || !format || format->GetRoom() != left->room) return false;
        ShowPlace(left->x, left->y);
        return true;
    }
    if (!place) return false;
    if (place->room && (!format || format->GetRoom() != *place->room)) return false; // it didn't open
    if (place->x || place->y) ShowPoint(place->x.value_or(0), place->y.value_or(0));
    else {
        auto *plane = hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); place->logic == object->GetLogic()) {
                ShowPoint(object->GetX(), object->GetY());
                return true;
            }
        ShowStartLocation();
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

const std::vector<Games::RoomLayer> &State::EditingWW::GetRoomLayers()
{
    static const std::vector<Games::RoomLayer> none;
    const auto *document = MDI ? MDI->GetActiveDoc() : nullptr;
    const auto *format = hParser ? hParser->GetFormat() : nullptr;
    auto *game = format ? GetGameScript() : nullptr;
    if (!game || !document || document->hParser != hParser || !document->versions) return none;
    auto &known = document->versions->roomLayers;
    const int room = format->GetRoom();
    if (known && known->first == room) return known->second;
    // One background can belong to many rooms, so what led to it matters.
    if (!known || std::ranges::find(known->second, room, &Games::RoomLayer::room) == known->second.end()) {
        const auto rooms = format->GetRooms();
        known.emplace();
        document->versions->layerPlace.reset();
        if (room >= 0 && room < static_cast<int>(rooms.size())) known->second = game->GetRoomLayers(Games::ToScript(rooms[room], room, *hParser));
        std::erase_if(known->second, [&](const auto &layer) { return layer.room < 0 || layer.room >= static_cast<int>(rooms.size()); });
        for (auto &layer : known->second) layer.label = Games::GetText(layer.label);
    }
    known->first = room;
    return known->second;
}

std::string State::EditingWW::GetPlaneLabel(int plane)
{
    const std::string name = hParser->GetPlane(plane)->GetName();
    return name.empty() ? std::string(GETL2S("Various", "UnnamedLayer")) + " " + std::to_string(plane + 1) : name;
}

std::vector<State::EditingWW::LayerChoice> State::EditingWW::GetLayerChoices()
{
    std::vector<LayerChoice> result;
    if (!hParser) return result;
    const int planes = hParser->GetPlanesCount();
    for (int i = 0; i < planes; ++i) result.push_back({GetPlaneLabel(i), -1, i});
    const auto &rooms = GetRoomLayers();
    int order = 0;
    for (const auto &[room, label] : rooms) {
        if (room != hParser->GetFormat()->GetRoom()) result.push_back({label, room, order++});
        else if (planes == 1) result[0] = {label, -1, order++};
        else for (int i = 0; i < planes; ++i) {
            result[i].label = label + ": " + result[i].label;
            result[i].order = order++;
        }
    }
    return result;
}

void State::EditingWW::SyncLayerList()
{
    hmbTile->SetLayerListShown(GetLayerChoices().size() > 1);
    hmbObject->SetLayerListShown(!GetRoomLayers().empty());
}

void State::EditingWW::OpenRoomLayer(int room)
{
    auto *document = MDI->GetActiveDoc();
    auto place = GetPlace();
    auto &left = document->versions->layerPlace;
    const auto scene = document->scene ? document->scene : cRoomScene::Load(*hParser, GetGameScript());
    if (scene->HasLayers()) left = place;
    else if (left) place = *left; // back from the background
    if (const auto there = scene->GetPlaceInLayer(room, place.x, place.y)) {
        place.x = static_cast<float>(there->first);
        place.y = static_cast<float>(there->second);
    }
    NavigateTo({room, static_cast<int>(std::lround(place.x)), static_cast<int>(std::lround(place.y))});
}

std::string State::EditingWW::GetRoomLayerLabel(int room)
{
    for (const auto &layer : GetRoomLayers()) if (layer.room == room) return layer.label;
    const auto info = hParser->GetFormat()->GetRooms()[room];
    return Games::GetText(GetGameScript()->GetRoomLabel(Games::ToScript(info, room, *hParser)));
}
