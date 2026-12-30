#include "roomScene.h"
#include "globals.h"
#include "databanks/imageSets.h"
#include "databanks/tiles.h"
#include "games/editor.h"
#include "states/editing_ww.h"
#include "../shared/commonFunc.h"
#include <algorithm>
#include <cmath>

extern HGE *hge;

namespace {
    constexpr float WideFrom = 64; // pictures of the background, and not things in it
    constexpr float EmptyRows = 3; // that a picture can have at its edges
    constexpr float EdgeRows = 16; // how far from the edge of the screen a picture still belongs to it

    // Pieces that a surface is drawn in, because its image gets smaller with the distance and not evenly.
    constexpr int Pieces = 6;

    double WholePart(double value, double every) { return std::floor(value / every); }
}

// How things between two rooms are seen from the edited one.
class cRoomScene::Projection {
public:
    // The center is the place of the map that things get closer to with the distance. The scale is that of the further
    // room, and the depth the one where the edited room is: 0 or 1.
    Projection(State::EditingWW &state, double centerX, double centerY, double scale, double depth)
        : state(state), centerX(centerX), centerY(centerY), further(1 / scale - 1), depth(depth) {}

    void Draw(WWD::Object &object) const {
        std::optional<Games::Sprite> look;
        state.SprBank->GetObjectSprite(&object, &look);
        if (!look) return;
        for (const auto &surface : look->surfaces) {
            auto *sprite = state.SprBank->GetSprite(surface.imageSet.c_str(), surface.frame);
            if (!sprite) continue;
            if (!surface.turned) {
                const auto &corner = surface.corners[0];
                const double scale = GetScale(corner.depth);
                const auto place = ToView(object.GetX() + corner.x, object.GetY() + corner.y, scale);
                sprite->SetColor(0xFFFFFFFF);
                sprite->SetFlip(false, false, true);
                sprite->RenderEx(static_cast<float>(place.x), static_cast<float>(place.y), 0, static_cast<float>(scale * state.fZoom));
                continue;
            }
            const Point points[] = {GetPoint(object, surface, 0, 0), GetPoint(object, surface, 1, 0), GetPoint(object, surface, 1, 1), GetPoint(object, surface, 0, 1)};
            double turn = 0;
            for (int j = 0; j < 4; ++j) turn += points[j].x * points[(j + 1) % 4].y - points[(j + 1) % 4].x * points[j].y;
            if (turn <= 0) continue; // seen from the other side
            hgeQuad quad{};
            quad.tex = sprite->GetTexture();
            quad.blend = BLEND_DEFAULT;
            float left, top, width, height;
            sprite->GetTextureRect(&left, &top, &width, &height);
            const float textureWidth = static_cast<float>(hge->Texture_GetWidth(quad.tex)), textureHeight = static_cast<float>(hge->Texture_GetHeight(quad.tex));
            for (int y = 0; y < Pieces; ++y)
                for (int x = 0; x < Pieces; ++x) {
                    for (int j = 0; j < 4; ++j) {
                        const double u = double(x + (j == 1 || j == 2)) / Pieces, v = double(y + (j >= 2)) / Pieces;
                        const auto point = GetPoint(object, surface, u, v);
                        auto &corner = quad.v[j];
                        corner.x = static_cast<float>(point.x);
                        corner.y = static_cast<float>(point.y);
                        corner.z = 0.5f;
                        corner.col = 0xFFFFFFFF;
                        corner.tx = (left + static_cast<float>(u) * width) / textureWidth;
                        corner.ty = (top + static_cast<float>(v) * height) / textureHeight;
                    }
                    hge->Gfx_RenderQuad(&quad);
                }
        }
    }

    // Around everything that Draw shows; only the place without the destination.
    std::optional<Passage> GetBounds(WWD::Object &object) const {
        std::optional<Games::Sprite> look;
        state.SprBank->GetObjectSprite(&object, &look);
        std::optional<Passage> result;
        const auto add = [&](const Point &point) {
            const auto x = static_cast<float>(point.x), y = static_cast<float>(point.y);
            if (!result) result = Passage{{}, x, y, x, y};
            result->x1 = std::min(result->x1, x), result->x2 = std::max(result->x2, x);
            result->y1 = std::min(result->y1, y), result->y2 = std::max(result->y2, y);
        };
        for (const auto &surface : look ? look->surfaces : std::vector<Games::Sprite::Surface>())
            if (surface.turned)
                for (const auto &corner : surface.corners) add(ToView(object.GetX() + corner.x, object.GetY() + corner.y, GetScale(corner.depth)));
        return result;
    }

private:
    struct Point {
        double x, y;
    };

    double GetScale(double at) const { return 1 / std::max(1 + (at - depth) * further, 0.01); }

    Point ToView(double x, double y, double scale) const {
        return {(centerX + (x - centerX) * scale - state.fCamX) * state.fZoom, (centerY + (y - centerY) * scale - state.fCamY) * state.fZoom};
    }

    // Where a place of the image is on the view, both are from 0 to 1.
    Point GetPoint(WWD::Object &object, const Games::Sprite::Surface &surface, double u, double v) const {
        using Corner = Games::Sprite::Surface::Corner;
        const auto &corners = surface.corners;
        const auto between = [&](auto member) {
            const double upper = corners[0].*member * (1 - u) + corners[1].*member * u;
            const double lower = corners[3].*member * (1 - u) + corners[2].*member * u;
            return upper * (1 - v) + lower * v;
        };
        return ToView(object.GetX() + between(&Corner::x), object.GetY() + between(&Corner::y), GetScale(between(&Corner::depth)));
    }

    State::EditingWW &state;
    double centerX, centerY, further, depth;
};

std::shared_ptr<cRoomScene> cRoomScene::Load(WWD::Parser &map, Games::Game *game) {
    auto result = std::make_shared<cRoomScene>();
    auto *format = map.GetFormat();
    if (!format || !game) return result;
    std::map<int, std::shared_ptr<WWD::Parser>> rooms;
    const int count = static_cast<int>(format->GetRooms().size());
    const auto getRoom = [&](int number) -> std::shared_ptr<WWD::Parser> {
        if (number < 0 || number >= count) return nullptr;
        auto &room = rooms[number];
        if (!room) room.reset(format->PeekRoom(number));
        return room;
    };
    try {
        auto description = Games::DescribeMap(map);
        description.objects = [&](int number) {
            std::vector<Games::Object> objects;
            const auto room = getRoom(number);
            auto *plane = room ? room->GetMainPlane() : nullptr;
            for (int i = 0; plane && i < plane->GetObjectsCount(); ++i)
                objects.push_back(Games::ToScript(*plane->GetObjectByIterator(i)));
            return objects;
        };
        auto scene = game->GetScene(description);
        if (!scene) return result;
        for (const auto &layer : scene->layers) {
            auto room = getRoom(layer.room);
            if (!room) continue;
            result->layers.push_back({layer, std::move(room)});
        }
        if (scene->front) result->front = getRoom(scene->front->room);
        if (auto *plane = result->front ? result->front->GetMainPlane() : nullptr) {
            Games::Context context;
            context.room = Games::ToScript(format->GetRooms()[scene->front->room], scene->front->room, map);
            for (int i = 0; i < plane->GetObjectsCount(); ++i) {
                auto *object = plane->GetObjectByIterator(i);
                const auto destination = game->GetDestination(Games::ToScript(*object), context);
                if (destination && destination->room == format->GetRoom()) result->waysBack.push_back(object);
            }
        }
        result->info = std::move(*scene);
    } catch (const std::exception &error) {
        GV->Console->Printf("~r~%s~w~", error.what());
    }
    return result;
}

cRoomScene::Area cRoomScene::GetArea(State::EditingWW &state) const {
    auto *mainPlane = state.hParser->GetMainPlane();
    const double zoom = state.fZoom;
    Area area{state.fCamX, state.fCamY, state.fCamX + state.vPort->GetWidth() / zoom, state.fCamY + state.vPort->GetHeight() / zoom};
    if (!info.loopX) area.x1 = std::max(area.x1, 0.), area.x2 = std::min<double>(area.x2, mainPlane->GetPlaneWidthPx());
    if (!info.loopY) area.y1 = std::max(area.y1, 0.), area.y2 = std::min<double>(area.y2, mainPlane->GetPlaneHeightPx());
    area.left = static_cast<int>(std::floor((area.x1 - state.fCamX) * zoom));
    area.right = static_cast<int>(std::floor((area.x2 - state.fCamX) * zoom));
    area.top = static_cast<int>(std::floor((area.y1 - state.fCamY) * zoom));
    area.bottom = static_cast<int>(std::floor((area.y2 - state.fCamY) * zoom));
    return area;
}

std::pair<double, double> cRoomScene::GetCamera(State::EditingWW &state) const {
    auto *mainPlane = state.hParser->GetMainPlane();
    const double zoom = state.fZoom, width = mainPlane->GetPlaneWidthPx(), height = mainPlane->GetPlaneHeightPx();
    double x = state.fCamX + (state.vPort->GetWidth() / zoom - info.width) / 2, y = state.fCamY + (state.vPort->GetHeight() / zoom - info.height) / 2;
    if (!info.loopX) x = std::clamp(x, 0., std::max(width - info.width, 0.));
    if (!info.loopY) y = std::clamp(y, double(info.top), std::max(height - info.height, double(info.top)));
    return {x, y};
}

std::optional<std::pair<double, double>> cRoomScene::GetPlaceInLayer(int room, double x, double y) const {
    for (const auto &layer : layers) {
        if (layer.info.room != room) continue;
        auto *plane = layer.map->GetMainPlane();
        const double width = plane->GetPlaneWidthPx(), halfX = info.width / 2., halfY = info.height / 2.;
        x = (x - halfX) * layer.info.paceX + layer.info.x + halfX;
        y = (y - halfY) * layer.info.paceY + layer.info.y + halfY;
        if (width > 0) x -= std::floor(x / width) * width; // layers are repeated
        return std::pair(x, y);
    }
    return {};
}

void cRoomScene::DrawBehind(State::EditingWW &state) const {
    if (layers.empty()) return;
    const double zoom = state.fZoom;
    const Area area = GetArea(state);
    if (area.IsEmpty()) return;
    const auto toViewX = [&](double x) { return static_cast<float>(std::floor((x - state.fCamX) * zoom)); };
    const auto toViewY = [&](double y) { return static_cast<float>(std::floor((y - state.fCamY) * zoom)); };
    const int left = area.left, top = area.top, right = area.right, bottom = area.bottom;
    hge->Gfx_SetClipping(left, top, right - left, bottom - top);
    hgeQuad quad{};
    quad.blend = BLEND_DEFAULT;
    SHR::SetQuad(&quad, 0xFF000000, left, top, right, bottom);
    hge->Gfx_RenderQuad(&quad);

    const auto [cameraX, cameraY] = GetCamera(state);

    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        auto *plane = layer->map->GetMainPlane();
        const double scale = layer->info.scale;
        const double layerX = cameraX * layer->info.paceX + layer->info.x, layerY = cameraY * layer->info.paceY + layer->info.y;
        // Where the corner of the layer is on the edited map.
        const double cornerX = cameraX + info.centerX - (layerX + info.centerX) * scale,
            cornerY = cameraY + info.centerY - (layerY + info.centerY) * scale;

        const double tileWidth = plane->GetTileWidth() * scale, tileHeight = plane->GetTileHeight() * scale;
        auto *tiles = state.hTileset->GetSet(plane->GetImageSet(0));
        if (tiles && tileWidth > 0 && tileHeight > 0) {
            const int columns = plane->GetPlaneWidth(), rows = plane->GetPlaneHeight();
            const int firstX = static_cast<int>(WholePart(area.x1 - cornerX, tileWidth)), lastX = static_cast<int>(WholePart(area.x2 - cornerX, tileWidth));
            const int firstY = std::max(static_cast<int>(WholePart(area.y1 - cornerY, tileHeight)), 0),
                lastY = std::min(static_cast<int>(WholePart(area.y2 - cornerY, tileHeight)), rows - 1);
            for (int y = firstY; y <= lastY; ++y)
                for (int x = firstX; x <= lastX; ++x) {
                    auto *tile = plane->GetTile((x % columns + columns) % columns, y);
                    if (!tile || tile->IsInvisible() || tile->IsFilled()) continue;
                    auto *image = tiles->GetTile(tile->GetID());
                    if (!image) continue;
                    auto *sprite = image->GetImage();
                    sprite->SetColor(0xFFFFFFFF);
                    sprite->SetFlip(false, false);
                    sprite->SetHotSpot(0, 0);
                    sprite->RenderStretch(toViewX(cornerX + x * tileWidth), toViewY(cornerY + y * tileHeight),
                                          toViewX(cornerX + (x + 1) * tileWidth), toViewY(cornerY + (y + 1) * tileHeight));
                }
        }

        struct Picture {
            WWD::Object *object;
            hgeSprite *sprite;
            Games::Sprite look;
        };
        std::vector<Picture> pictures;
        for (int i = 0; i < plane->GetObjectsCount(); ++i) {
            auto *object = plane->GetObjectByIterator(i);
            std::optional<Games::Sprite> look;
            auto *sprite = state.SprBank->GetObjectSprite(object, &look);
            if (sprite && look && !look->marker) pictures.push_back({object, sprite, std::move(*look)});
        }
        std::stable_sort(pictures.begin(), pictures.end(), [](const Picture &a, const Picture &b) { return a.look.order < b.look.order; });
        for (const auto &[object, sprite, look] : pictures) {
            double x = object->GetX() + look.x, y = object->GetY() + look.y, pictureScale = scale;
            if (look.onScreen) {
                x += cameraX - layerX * look.paceX;
                y += cameraY - layerY * look.paceY;
                pictureScale = 1;
            } else {
                x = cornerX + x * scale;
                y = cornerY + y * scale;
            }
            sprite->SetColor(static_cast<DWORD>(look.alpha) << 24 | 0xFFFFFF);
            sprite->SetFlip(object->GetFlipX(), object->GetFlipY(), true);
            float hotX, hotY;
            sprite->GetHotSpot(&hotX, &hotY);
            if (object->GetFlipX()) x += (hotX - sprite->GetWidth() / 2) * 2 * pictureScale;
            if (object->GetFlipY()) y += (hotY - sprite->GetHeight() / 2) * 2 * pictureScale;
            // How far from its place the picture can reach.
            const double reach = (sprite->GetWidth() + sprite->GetHeight() + std::abs(hotX) + std::abs(hotY)) * pictureScale;
            const auto repeated = [&](double place, int every, double from, double to, auto &&draw) {
                if (!look.onScreen || every <= 0) return draw(place);
                for (double at = place + std::ceil((from - reach - place) / every) * every; at < to + reach; at += every) draw(at);
            };
            // Pictures that fill the screen and stay in place are repeated too, because the view can also be wider.
            const bool stays = look.onScreen && look.everyX <= 0 && look.paceX == 0 && sprite->GetWidth() >= WideFrom;
            repeated(x, stays ? info.width : look.everyX, area.x1, area.x2, [&](double atX) {
                repeated(y, look.everyY, area.y1, area.y2, [&](double atY) {
                    if (atX + reach < area.x1 || atX - reach > area.x2 || atY + reach < area.y1 || atY - reach > area.y2) return;
                    sprite->RenderEx(toViewX(atX), toViewY(atY), 0, static_cast<float>(pictureScale * zoom));
                    if (!look.onScreen || look.everyY > 0 || object->GetFlipX() || object->GetFlipY() || sprite->GetWidth() < WideFrom) return;
                    // The view can be higher than the game's screen, and there's nothing outside of it. Pictures that reach
                    // the upper edge of the screen go on there with their first row.
                    const double pictureTop = atY - hotY, pictureLeft = atX - hotX;
                    float textureX, textureY, width, height;
                    sprite->GetTextureRect(&textureX, &textureY, &width, &height);
                    hgeSprite row(*sprite);
                    row.SetHotSpot(0, 0);
                    const float x1 = toViewX(pictureLeft), x2 = toViewX(pictureLeft + width);
                    const auto goOn = [&](float from, float y1, float y2) {
                        if (y1 >= y2) return;
                        row.SetTextureRect(textureX, textureY + from, width, 1);
                        row.RenderStretch(x1, y1, x2, y2);
                    };
                    if (pictureTop - cameraY <= EdgeRows) goOn(EmptyRows, top, toViewY(pictureTop + EmptyRows));
                    // Below there is often something more complicated, so it's mirrored.
                    const double edge = cameraY + info.height - EmptyRows, shown = std::min<double>(height, edge - pictureTop);
                    if (shown <= 0) return;
                    row.SetTextureRect(textureX, textureY, width, static_cast<float>(shown));
                    row.SetFlip(false, true);
                    row.RenderStretch(x1, toViewY(2 * edge - pictureTop - shown), x2, toViewY(2 * edge - pictureTop));
                });
            });
        }
    }
    if (const double scale = layers.front().info.scale; scale < 1) {
        const Projection projection(state, cameraX + info.centerX, cameraY + info.centerY, scale, 0);
        auto *plane = state.hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i) projection.Draw(*plane->GetObjectByIterator(i));
    }
    hge->Gfx_SetClipping();
}

void cRoomScene::DrawFront(State::EditingWW &state) const {
    const Area area = GetArea(state);
    if (waysBack.empty() || area.IsEmpty()) return;
    const auto [cameraX, cameraY] = GetCamera(state);
    const Projection projection(state, cameraX + info.centerX, cameraY + info.centerY, info.front->scale, 1);
    hge->Gfx_SetClipping(area.left, area.top, area.right - area.left, area.bottom - area.top);
    for (auto *object : waysBack) projection.Draw(*object);
    hge->Gfx_SetClipping();
}

std::optional<cRoomScene::Passage> cRoomScene::FindPassage(State::EditingWW &state, float x, float y) const {
    const Area area = GetArea(state);
    if (waysBack.empty() || x < area.left || x >= area.right || y < area.top || y >= area.bottom) return {};
    const auto [cameraX, cameraY] = GetCamera(state);
    const Projection projection(state, cameraX + info.centerX, cameraY + info.centerY, info.front->scale, 1);
    for (auto object = waysBack.rbegin(); object != waysBack.rend(); ++object) {
        auto passage = projection.GetBounds(**object);
        if (!passage || x < passage->x1 || x >= passage->x2 || y < passage->y1 || y >= passage->y2) continue;
        passage->destination = {info.front->room, (*object)->GetX(), (*object)->GetY()};
        return passage;
    }
    return {};
}
