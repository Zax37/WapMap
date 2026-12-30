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
    struct Area {
        double x1, y1, x2, y2;
    };

    constexpr float WideFrom = 64; // pictures of the background, and not things in it
    constexpr float EmptyRows = 3; // that a picture can have at its edges
    constexpr float EdgeRows = 16; // how far from the edge of the screen a picture still belongs to it

    // Pieces that a surface is drawn in, because its image gets smaller with the distance and not evenly.
    constexpr int Pieces = 6;

    double WholePart(double value, double every) { return std::floor(value / every); }
}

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
        result->info = std::move(*scene);
    } catch (const std::exception &error) {
        GV->Console->Printf("~r~%s~w~", error.what());
    }
    return result;
}

void cRoomScene::DrawBehind(State::EditingWW &state) const {
    if (layers.empty()) return;
    const double zoom = state.fZoom;
    const int viewWidth = state.vPort->GetWidth(), viewHeight = state.vPort->GetHeight();
    auto *mainPlane = state.hParser->GetMainPlane();
    const double width = mainPlane->GetPlaneWidthPx(), height = mainPlane->GetPlaneHeightPx();

    // Only the area of the room is covered, on the map and in pixels of the view.
    Area area{state.fCamX, state.fCamY, state.fCamX + viewWidth / zoom, state.fCamY + viewHeight / zoom};
    if (!info.loopX) area.x1 = std::max(area.x1, 0.), area.x2 = std::min(area.x2, width);
    if (!info.loopY) area.y1 = std::max(area.y1, 0.), area.y2 = std::min(area.y2, height);
    if (area.x1 >= area.x2 || area.y1 >= area.y2) return;
    const auto toViewX = [&](double x) { return static_cast<float>(std::floor((x - state.fCamX) * zoom)); };
    const auto toViewY = [&](double y) { return static_cast<float>(std::floor((y - state.fCamY) * zoom)); };
    const int left = toViewX(area.x1), top = toViewY(area.y1), right = toViewX(area.x2), bottom = toViewY(area.y2);
    if (right <= left || bottom <= top) return;
    hge->Gfx_SetClipping(left, top, right - left, bottom - top);
    hgeQuad quad{};
    quad.blend = BLEND_DEFAULT;
    SHR::SetQuad(&quad, 0xFF000000, left, top, right, bottom);
    hge->Gfx_RenderQuad(&quad);

    // The left upper corner of the game's screen.
    double cameraX = state.fCamX + (viewWidth / zoom - info.width) / 2, cameraY = state.fCamY + (viewHeight / zoom - info.height) / 2;
    if (!info.loopX) cameraX = std::clamp(cameraX, 0., std::max(width - info.width, 0.));
    if (!info.loopY) cameraY = std::clamp(cameraY, double(info.top), std::max(height - info.height, double(info.top)));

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
    DrawSurfaces(state, cameraX + info.centerX, cameraY + info.centerY);
    hge->Gfx_SetClipping();
}

void cRoomScene::DrawSurfaces(State::EditingWW &state, double centerX, double centerY) const {
    const double furthest = layers.front().info.scale;
    if (furthest >= 1) return;
    struct Point {
        double x, y;
    };
    const auto getScale = [&](double depth) { return 1 / std::max(1 + depth * (1 / furthest - 1), 0.01); };
    const auto toView = [&](double x, double y, double scale) {
        return Point{(centerX + (x - centerX) * scale - state.fCamX) * state.fZoom, (centerY + (y - centerY) * scale - state.fCamY) * state.fZoom};
    };
    auto *plane = state.hParser->GetMainPlane();
    for (int i = 0; i < plane->GetObjectsCount(); ++i) {
        auto *object = plane->GetObjectByIterator(i);
        std::optional<Games::Sprite> look;
        state.SprBank->GetObjectSprite(object, &look);
        if (!look) continue;
        for (const auto &surface : look->surfaces) {
            auto *sprite = state.SprBank->GetSprite(surface.imageSet.c_str(), surface.frame);
            if (!sprite) continue;
            const auto &corners = surface.corners;
            if (!surface.turned) {
                const double scale = getScale(corners[0].depth);
                const auto place = toView(object->GetX() + corners[0].x, object->GetY() + corners[0].y, scale);
                sprite->SetColor(0xFFFFFFFF);
                sprite->SetFlip(false, false, true);
                sprite->RenderEx(static_cast<float>(place.x), static_cast<float>(place.y), 0, static_cast<float>(scale * state.fZoom));
                continue;
            }
            // Where a place of the image is on the view, both are from 0 to 1.
            const auto getPoint = [&](double u, double v) {
                const auto between = [&](auto member) {
                    const double upper = corners[0].*member * (1 - u) + corners[1].*member * u;
                    const double lower = corners[3].*member * (1 - u) + corners[2].*member * u;
                    return upper * (1 - v) + lower * v;
                };
                using Corner = Games::Sprite::Surface::Corner;
                return toView(object->GetX() + between(&Corner::x), object->GetY() + between(&Corner::y), getScale(between(&Corner::depth)));
            };
            const Point points[] = {getPoint(0, 0), getPoint(1, 0), getPoint(1, 1), getPoint(0, 1)};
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
                        const auto point = getPoint(u, v);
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
}
