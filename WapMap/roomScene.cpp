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
    constexpr int EmptyRows = 3; // that a picture can have at its edges
    constexpr float EdgeRows = 16; // how far from the edge of the screen a picture still belongs to it
    constexpr float FadeLength = 48; // where a picture gets transparent at its edge
    constexpr int SmoothRows = 12;

    // Edges where a picture gets transparent.
    struct Fade {
        bool left = false, top = false, right = false, bottom = false;
    };

    // Not flipped, at the scale of the map.
    template<class ToViewX, class ToViewY>
    void DrawFading(hgeSprite &sprite, int alpha, const Fade &fade, double x, double y, const ToViewX &toViewX, const ToViewY &toViewY) {
        float left, top, width, height;
        sprite.GetTextureRect(&left, &top, &width, &height);
        hgeQuad quad{};
        quad.tex = sprite.GetTexture();
        quad.blend = sprite.GetBlendMode();
        const float textureWidth = static_cast<float>(hge->Texture_GetWidth(quad.tex)), textureHeight = static_cast<float>(hge->Texture_GetHeight(quad.tex));
        const auto getPlaces = [](float size, bool first, bool last) {
            const float length = std::min(FadeLength, size / 2);
            std::vector<std::pair<float, float>> places{{0.f, first ? 0.f : 1.f}}; // with the alpha
            if (first) places.push_back({length, 1.f});
            if (last) places.push_back({size - length, 1.f});
            places.push_back({size, last ? 0.f : 1.f});
            return places;
        };
        const auto columns = getPlaces(width, fade.left, fade.right), rows = getPlaces(height, fade.top, fade.bottom);
        for (size_t row = 0; row + 1 < rows.size(); ++row)
            for (size_t column = 0; column + 1 < columns.size(); ++column) {
                for (int i = 0; i < 4; ++i) {
                    const auto [u, alphaX] = columns[column + (i == 1 || i == 2)];
                    const auto [v, alphaY] = rows[row + (i >= 2)];
                    auto &corner = quad.v[i];
                    corner.x = toViewX(x + u);
                    corner.y = toViewY(y + v);
                    corner.z = 0.5f;
                    corner.col = static_cast<DWORD>(alpha * alphaX * alphaY) << 24 | 0xFFFFFF;
                    corner.tx = (left + u) / textureWidth;
                    corner.ty = (top + v) / textureHeight;
                }
                hge->Gfx_RenderQuad(&quad);
            }
    }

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

std::vector<int> cRoomScene::GetRooms() const {
    std::vector<int> result;
    if (!waysBack.empty()) result.push_back(info.front->room);
    for (const auto &layer : layers) result.push_back(layer.info.room);
    return result;
}

cRoomScene::Area cRoomScene::GetArea(State::EditingWW &state) const {
    auto *mainPlane = state.hParser->GetMainPlane();
    const double zoom = state.fZoom;
    Area area{state.fCamX, state.fCamY, state.fCamX + state.vPort->GetWidth() / zoom, state.fCamY + state.vPort->GetHeight() / zoom};
    if (!LoopsX()) area.x1 = std::max(area.x1, 0.), area.x2 = std::min<double>(area.x2, mainPlane->GetPlaneWidthPx());
    if (!LoopsY()) area.y1 = std::max(area.y1, 0.), area.y2 = std::min<double>(area.y2, mainPlane->GetPlaneHeightPx());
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
    if (!LoopsX()) x = std::clamp(x, 0., std::max(width - info.width, 0.));
    if (!LoopsY()) y = std::clamp(y, double(info.top), std::max(height - info.height, double(info.top)));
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

// The average color of each row of pictures that are next to each other, 0 for those that aren't filled.
const std::vector<DWORD> &cRoomScene::GetRowColors(const std::vector<std::pair<std::string, hgeSprite *>> &parts) const {
    std::string key;
    for (const auto &part : parts) key += part.first + '|';
    const auto found = rowColors.find(key);
    if (found != rowColors.end()) return found->second;
    auto &result = rowColors[key];
    struct Row {
        long long all = 0, filled = 0, red = 0, green = 0, blue = 0;
    };
    std::vector<Row> sums;
    for (const auto &[name, sprite] : parts) {
        float left, top, width, height;
        sprite->GetTextureRect(&left, &top, &width, &height);
        const int columns = static_cast<int>(width), rows = static_cast<int>(height);
        const auto texture = sprite->GetTexture();
        const DWORD *pixels = columns > 0 && rows > 0
            ? hge->Texture_Lock(texture, true, static_cast<int>(left), static_cast<int>(top), columns, rows) : nullptr;
        if (!pixels) return result;
        const int pitch = hge->Texture_GetWidth(texture);
        sums.resize(std::max<size_t>(sums.size(), rows));
        for (int y = 0; y < rows; ++y) {
            auto &sum = sums[y];
            sum.all += columns;
            for (int x = 0; x < columns; ++x) {
                const DWORD color = pixels[y * pitch + x];
                if (color >> 24 < 128) continue;
                ++sum.filled, sum.red += color >> 16 & 0xFF, sum.green += color >> 8 & 0xFF, sum.blue += color & 0xFF;
            }
        }
        hge->Texture_Unlock(texture);
    }
    for (const auto &sum : sums)
        result.push_back(!sum.filled || sum.filled * 10 < sum.all * 9 ? 0 : ARGB(255, sum.red / sum.filled, sum.green / sum.filled, sum.blue / sum.filled));
    const int rows = static_cast<int>(result.size());
    // Single rows with something bright in them would be seen as stripes.
    std::vector<DWORD> smooth(result.size());
    for (int y = 0; y < rows; ++y) {
        if (!result[y]) continue;
        int count = 0, red = 0, green = 0, blue = 0;
        for (int i = std::max(y - SmoothRows, 0); i <= std::min(y + SmoothRows, rows - 1); ++i)
            if (result[i]) ++count, red += GETR(result[i]), green += GETG(result[i]), blue += GETB(result[i]);
        smooth[y] = ARGB(255, red / count, green / count, blue / count);
    }
    return result = std::move(smooth);
}

void cRoomScene::DrawBehind(State::EditingWW &state) const {
    if (std::ranges::none_of(layers, [&](const Layer &layer) { return IsShown(layer.info.room); })) return;
    const double zoom = state.fZoom;
    const Area area = GetArea(state);
    if (area.IsEmpty()) return;
    const auto toViewX = [&](double x) { return static_cast<float>(std::floor((x - state.fCamX) * zoom)); };
    const auto toViewY = [&](double y) { return static_cast<float>(std::floor((y - state.fCamY) * zoom)); };
    const int left = area.left, top = area.top, right = area.right, bottom = area.bottom;
    hge->Gfx_SetClipping(left, top, right - left, bottom - top);
    hgeQuad quad{};
    quad.blend = BLEND_DEFAULT;
    if (IsShown(layers.back().info.room)) {
        SHR::SetQuad(&quad, 0xFF000000, left, top, right, bottom);
        hge->Gfx_RenderQuad(&quad);
    }

    const auto [cameraX, cameraY] = GetCamera(state);

    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        if (!IsShown(layer->info.room)) continue;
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
            const double fadeRows = FadeLength / tileHeight;
            const bool fadesTop = scale == 1 && cornerY > area.y1 && cornerY <= cameraY + EdgeRows;
            const bool fadesBottom = scale == 1 && cornerY + rows * tileHeight < area.y2 && cornerY + rows * tileHeight >= cameraY + info.height - EdgeRows;
            const auto getColor = [&](double row) {
                double alpha = 1;
                if (fadesTop) alpha = std::min(alpha, row / fadeRows);
                if (fadesBottom) alpha = std::min(alpha, (rows - row) / fadeRows);
                return static_cast<DWORD>(std::max(alpha, 0.) * 255) << 24 | 0xFFFFFF;
            };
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
                    const DWORD upper = getColor(y), lower = getColor(y + 1);
                    sprite->SetColor(upper, 0), sprite->SetColor(upper, 1);
                    sprite->SetColor(lower, 2), sprite->SetColor(lower, 3);
                    sprite->SetFlip(false, false);
                    sprite->SetHotSpot(0, 0);
                    sprite->RenderStretch(toViewX(cornerX + x * tileWidth), toViewY(cornerY + y * tileHeight),
                                          toViewX(cornerX + (x + 1) * tileWidth), toViewY(cornerY + (y + 1) * tileHeight));
                    sprite->SetColor(0xFFFFFFFF);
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
        // Pictures next to each other can make up one that goes on without gaps, like a sky in a few parts.
        const auto isPart = [](const Picture &a, const Picture &b) {
            return b.look.onScreen && a.object->GetY() + a.look.y == b.object->GetY() + b.look.y && a.look.everyX == b.look.everyX &&
                a.look.everyY == b.look.everyY && a.look.paceX == b.look.paceX && a.look.paceY == b.look.paceY && a.look.order == b.look.order &&
                a.look.alpha == b.look.alpha && a.sprite->GetHeight() == b.sprite->GetHeight();
        };
        for (const auto &picture : pictures) {
            const auto &[object, sprite, look] = picture;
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
            // The view can be bigger than the game's screen, for which these pictures were made. Repeating what the game
            // shows once looks broken, so they fade into colors of their edges there.
            repeated(x, look.everyX, area.x1, area.x2, [&](double atX) {
                repeated(y, look.everyY, area.y1, area.y2, [&](double atY) {
                    if (atX + reach < area.x1 || atX - reach > area.x2 || atY + reach < area.y1 || atY - reach > area.y2) return;
                    const bool turned = object->GetFlipX() || object->GetFlipY();
                    const double pictureLeft = atX - hotX, pictureTop = atY - hotY;
                    const double pictureRight = pictureLeft + sprite->GetWidth(), pictureBottom = pictureTop + sprite->GetHeight();
                    const double screenRight = cameraX + info.width, screenBottom = cameraY + info.height;
                    const bool wide = look.onScreen && !turned && sprite->GetWidth() >= WideFrom;
                    const bool endsX = wide && look.everyX <= 0 && look.paceX == 0, endsY = wide && look.everyY <= 0;
                    const Fade fade{
                        endsX && pictureLeft > area.x1 && pictureLeft <= cameraX + EdgeRows,
                        endsY && pictureTop > area.y1 && pictureTop <= cameraY + EdgeRows,
                        endsX && pictureRight < area.x2 && pictureRight >= screenRight - EdgeRows,
                        endsY && pictureBottom < area.y2 && pictureBottom >= screenBottom - EdgeRows
                    };
                    if (!fade.left && !fade.top && !fade.right && !fade.bottom) {
                        sprite->RenderEx(toViewX(atX), toViewY(atY), 0, static_cast<float>(pictureScale * zoom));
                        return;
                    }
                    std::vector<std::pair<std::string, hgeSprite *>> parts;
                    float covered = 0;
                    for (const auto &other : pictures) {
                        if (endsX ? &other != &picture : !isPart(picture, other)) continue;
                        parts.push_back({other.look.imageSet + '#' + std::to_string(other.look.frame), other.sprite});
                        covered += other.sprite->GetWidth();
                    }
                    static const std::vector<DWORD> none;
                    const auto &rows = look.alpha == 255 && (endsX || covered >= look.everyX) ? GetRowColors(parts) : none;
                    const auto fill = [&](double x1, double y1, double x2, double y2, DWORD upper, DWORD lower) {
                        x1 = std::max(x1, area.x1), x2 = std::min(x2, area.x2);
                        if (x1 >= x2 || y1 >= y2) return;
                        SHR::SetQuad(&quad, 0, toViewX(x1), toViewY(y1), toViewX(x2), toViewY(y2));
                        quad.v[0].col = quad.v[1].col = upper;
                        quad.v[2].col = quad.v[3].col = lower;
                        hge->Gfx_RenderQuad(&quad);
                    };
                    if (!rows.empty()) {
                        const int last = static_cast<int>(rows.size()) - 1, step = 8;
                        const double x1 = endsX ? area.x1 : pictureLeft, x2 = endsX ? area.x2 : pictureRight;
                        const DWORD upper = rows[std::min(EmptyRows, last)], lower = rows[std::max(last - EmptyRows, 0)];
                        if (fade.top && upper) fill(x1, area.y1, x2, pictureTop + FadeLength, upper, upper);
                        if (fade.bottom && lower) fill(x1, pictureBottom - FadeLength, x2, area.y2, lower, lower);
                        if (endsX)
                            for (int row = 0; row <= last; row += step) {
                                const int next = std::min(row + step, last + 1);
                                const auto color = [&](int at) { return rows[std::clamp(at, std::min(EmptyRows, last), std::max(last - EmptyRows, 0))]; };
                                if (color(row) && color(next)) fill(x1, pictureTop + row, x2, pictureTop + next, color(row), color(next));
                            }
                    }
                    DrawFading(*sprite, look.alpha, fade, pictureLeft, pictureTop, toViewX, toViewY);
                });
            });
        }
    }
    if (const double scale = layers.front().info.scale; scale < 1 && IsShown(layers.front().info.room)) {
        const Projection projection(state, cameraX + info.centerX, cameraY + info.centerY, scale, 0);
        auto *plane = state.hParser->GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i) projection.Draw(*plane->GetObjectByIterator(i));
    }
    hge->Gfx_SetClipping();
}

void cRoomScene::DrawFront(State::EditingWW &state) const {
    const Area area = GetArea(state);
    if (!ShowsWaysBack() || area.IsEmpty()) return;
    const auto [cameraX, cameraY] = GetCamera(state);
    const Projection projection(state, cameraX + info.centerX, cameraY + info.centerY, info.front->scale, 1);
    hge->Gfx_SetClipping(area.left, area.top, area.right - area.left, area.bottom - area.top);
    for (auto *object : waysBack) projection.Draw(*object);
    hge->Gfx_SetClipping();
}

std::optional<cRoomScene::Passage> cRoomScene::FindPassage(State::EditingWW &state, float x, float y) const {
    const Area area = GetArea(state);
    if (!ShowsWaysBack() || x < area.left || x >= area.right || y < area.top || y >= area.bottom) return {};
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
