#include "render.h"
#include "../WapMap/games/wwdObject.h"
#include <algorithm>
#include <cmath>

namespace Mcp {
const char *const attributeLegend = "blue = solid, green = ground, yellow = climb, red = death, purple = other";

namespace {
    constexpr Color outside = 0xFF101014, background = 0xFF2A2A34;

    Color GetAttributeColor(WWD::TILE_ATTRIB attribute) {
        switch (attribute) {
            case WWD::Attrib_Clear: return 0;
            case WWD::Attrib_Solid: return 0x904060FF;
            case WWD::Attrib_Ground: return 0x9030D050;
            case WWD::Attrib_Climb: return 0x90FFD020;
            case WWD::Attrib_Death: return 0x90FF3030;
            default: return 0x90C040FF;
        }
    }

    // What an object looks like: an image, or none when it's not known.
    struct Look {
        const Picture *picture = nullptr;
        double x = 0, y = 0; // the left top corner
        bool mirror = false, invert = false;
    };

    void Place(Look &look, double x, double y) {
        look.x = x - (look.mirror ? look.picture->width - look.picture->hotX : look.picture->hotX);
        look.y = y - (look.invert ? look.picture->height - look.picture->hotY : look.picture->hotY);
    }

    Look GetLook(Assets &assets, const Games::Object &object) {
        Look look;
        look.mirror = object.drawFlags & WWD::Flag_dr_Mirror;
        look.invert = object.drawFlags & WWD::Flag_dr_Invert;
        const int frame = object.params[Games::ParamI];
        if (object.imageSet.find("FONT") != std::string::npos) look.picture = assets.GetImage(object.imageSet, std::max(frame, 0));
        else if (assets.GetTileSets().contains(object.imageSet)) look.picture = assets.GetTile(object.imageSet, frame);
        else look.picture = assets.GetImage(object.imageSet, frame);
        if (look.picture) Place(look, object.params[Games::ParamX], object.params[Games::ParamY]);
        return look;
    }

    std::optional<Games::Sprite> GetSprite(Document &document, const Games::Object &object, const Look &look) {
        auto *game = document.GetGame();
        if (!game || !game->HasSprite(object.logic, object.imageSet)) return std::nullopt;
        auto context = document.GetContext(object.params[Games::ParamX], object.params[Games::ParamY]);
        if (look.picture) std::tie(context.hotX, context.hotY) = Assets::GetHotSpot(*look.picture);
        return game->GetSprite(object, context);
    }

    // Shows what a tile does when its picture isn't known, with small differences between tiles.
    Color GetSubstitute(WWD::Parser &parser, int id, bool main) {
        const int shade = id * 37 % 5 * 8;
        const auto gray = [](int r, int g, int b) { return 0xFF000000 | static_cast<Color>(r) << 16 | static_cast<Color>(g) << 8 | static_cast<Color>(b); };
        auto *attributes = main ? parser.GetTileAttribs(id) : nullptr;
        if (attributes)
            for (const auto attribute : attributes->getAttribSummary()) {
                if (attribute == WWD::Attrib_Solid) return gray(110 + shade, 110 + shade, 120 + shade);
                if (attribute == WWD::Attrib_Ground) return gray(70 + shade, 140 + shade, 80);
                if (attribute == WWD::Attrib_Climb) return gray(170 + shade, 130 + shade, 50);
                if (attribute == WWD::Attrib_Death) return gray(190 + shade, 50, 50);
            }
        return gray(50 + shade, 55 + shade, 80 + shade);
    }

    class Renderer {
    public:
        Renderer(Document &document, const Workspace &workspace, const View &view)
            : document(document), workspace(workspace), view(view), parser(document.GetParser()), assets(document.GetAssets()),
              canvas(view.x, view.y, view.width, view.height, view.scale, outside) {}

        Canvas Render() {
            std::vector<int> planes;
            auto *main = parser.GetMainPlane();
            for (int i = 0; i < parser.GetPlanesCount(); ++i)
                if (view.plane >= 0 ? i == view.plane : !parser.GetPlane(i)->GetFlag(WWD::Flag_p_NoDraw)) planes.push_back(i);
            std::stable_sort(planes.begin(), planes.end(), [&](int a, int b) { return parser.GetPlane(a)->GetZCoord() < parser.GetPlane(b)->GetZCoord(); });
            auto *area = view.plane >= 0 ? parser.GetPlane(view.plane) : main;
            canvas.Fill(0, 0, area->GetPlaneWidthPx(), area->GetPlaneHeightPx(), background);
            for (const int plane : planes) {
                DrawPlane(*parser.GetPlane(plane));
                if (parser.GetPlane(plane) == main) DrawObjects();
            }
            if (view.attributes && area == main) DrawAttributes(*main);
            if (view.tileIds) DrawTileIds(*area);
            if (view.grid) DrawGrid(*area);
            if (area == main) DrawMarks();
            return canvas;
        }

    private:
        // Calls the function with the place on the picture of every visible tile.
        template <class Function>
        void ForTiles(WWD::Plane &plane, Function function) {
            const int width = plane.GetTileWidth(), height = plane.GetTileHeight();
            if (width <= 0 || height <= 0 || plane.GetPlaneWidth() <= 0 || plane.GetPlaneHeight() <= 0) return;
            double offsetX = 0, offsetY = 0; // of the plane, as seen with the camera in the center of the view
            if (view.plane < 0 && &plane != parser.GetMainPlane()) {
                offsetX = (view.x + view.width / 2.0) * (1 - plane.GetMoveModX() / 100.0);
                offsetY = (view.y + view.height / 2.0) * (1 - plane.GetMoveModY() / 100.0);
            }
            const bool wrap = view.plane < 0;
            const auto range = [&](int from, int size, double offset, int tile, int count, bool wraps) {
                int first = static_cast<int>(std::floor((from - offset) / tile)), last = static_cast<int>(std::ceil((from + size - offset) / tile));
                if (!wraps || !wrap) first = std::max(first, 0), last = std::min(last, count);
                return std::pair(first, last);
            };
            const auto [left, right] = range(view.x, view.width, offsetX, width, plane.GetPlaneWidth(), plane.GetFlag(WWD::Flag_p_XWrapping));
            const auto [top, bottom] = range(view.y, view.height, offsetY, height, plane.GetPlaneHeight(), plane.GetFlag(WWD::Flag_p_YWrapping));
            for (int y = top; y < bottom; ++y)
                for (int x = left; x < right; ++x)
                    if (auto *tile = plane.GetTile(x, y); tile && !tile->IsInvisible())
                        function(*tile, x * width + offsetX, y * height + offsetY, width, height);
        }

        void DrawPlane(WWD::Plane &plane) {
            const bool main = &plane == parser.GetMainPlane();
            const std::string set = plane.GetImageSetsCount() ? plane.GetImageSet(0) : "";
            ForTiles(plane, [&](WWD::Tile &tile, double x, double y, int width, int height) {
                if (tile.IsFilled()) canvas.Fill(x, y, x + width, y + height, assets.GetColor(plane.GetFillColor()));
                else if (const auto *picture = assets.GetTile(set, tile.GetID())) canvas.Draw(*picture, x, y);
                else if (main || view.plane >= 0) canvas.Fill(x, y, x + width, y + height, GetSubstitute(parser, tile.GetID(), main));
            });
        }

        void DrawAttributes(WWD::Plane &plane) {
            ForTiles(plane, [&](WWD::Tile &tile, double x, double y, int width, int height) {
                auto *attributes = tile.IsFilled() ? nullptr : parser.GetTileAttribs(tile.GetID());
                if (!attributes) return;
                const auto fill = [&](double x1, double y1, double x2, double y2, WWD::TILE_ATTRIB attribute) {
                    if (const Color color = GetAttributeColor(attribute)) canvas.Fill(x + x1, y + y1, x + x2, y + y2, color);
                };
                if (auto *single = dynamic_cast<WWD::SingleTileAttrib *>(attributes)) fill(0, 0, width, height, single->getAttrib());
                if (auto *twofold = dynamic_cast<WWD::DoubleTileAttrib *>(attributes)) {
                    const auto mask = twofold->getMask();
                    const int left = std::clamp(mask.x1, 0, width), top = std::clamp(mask.y1, 0, height),
                              right = std::clamp(mask.x2 + 1, left, width), bottom = std::clamp(mask.y2 + 1, top, height);
                    if (right > left && bottom > top) fill(left, top, right, bottom, twofold->getInsideAttrib());
                    const auto rest = twofold->getOutsideAttrib();
                    if (top > 0) fill(0, 0, width, top, rest);
                    if (bottom < height) fill(0, bottom, width, height, rest);
                    if (bottom > top && left > 0) fill(0, top, left, bottom, rest);
                    if (bottom > top && right < width) fill(right, top, width, bottom, rest);
                }
                if (auto *mask = dynamic_cast<WWD::MaskTileAttrib *>(attributes)) {
                    const int step = std::max(1, static_cast<int>(1 / view.scale));
                    for (int py = 0; py < mask->getHeight(); py += step)
                        for (int px = 0; px < mask->getWidth(); px += step)
                            fill(px, py, px + step, py + step, mask->getData()[py * mask->getWidth() + px]);
                }
            });
        }

        void DrawTileIds(WWD::Plane &plane) {
            ForTiles(plane, [&](WWD::Tile &tile, double x, double y, int width, int) {
                if (width * view.scale < 20) return;
                canvas.Text(x + 2 / view.scale, y + 10 / view.scale, tile.IsFilled() ? "-2" : std::to_string(tile.GetID()), 0xFFFFFFFF);
            });
        }

        void DrawGrid(WWD::Plane &plane) {
            const int width = plane.GetTileWidth(), height = plane.GetTileHeight();
            if (width <= 0 || height <= 0) return;
            const auto step = [&](int size) { // at least 26 pixels, and a round number of tiles
                int count = 1;
                for (const int next : {2, 5, 10, 20, 50, 100, 200, 500, 1000})
                    if (count * size * view.scale < 26) count = next;
                return count;
            };
            const int stepX = step(width), stepY = step(height);
            for (int x = std::max(0, view.x / width / stepX * stepX); x <= plane.GetPlaneWidth() && x * width <= view.x + view.width; x += stepX) {
                canvas.Line(x * width, view.y, x * width, std::min(view.y + view.height, plane.GetPlaneHeightPx()), 0x60FFFFFF);
                if (x * width >= view.x && x < plane.GetPlaneWidth()) canvas.Text(x * width + 2 / view.scale, view.y + 1 / view.scale, std::to_string(x), 0xFFFFFF80);
            }
            for (int y = std::max(0, view.y / height / stepY * stepY); y <= plane.GetPlaneHeight() && y * height <= view.y + view.height; y += stepY) {
                canvas.Line(view.x, y * height, std::min(view.x + view.width, plane.GetPlaneWidthPx()), y * height, 0x60FFFFFF);
                if (y * height >= view.y && y < plane.GetPlaneHeight()) canvas.Text(view.x + 1 / view.scale, y * height + 12 / view.scale, std::to_string(y), 0xFFFFFF80);
            }
        }

        bool IsVisible(const Games::Object &object) const {
            const int margin = 1000, x = object.params[Games::ParamX], y = object.params[Games::ParamY];
            return x > view.x - margin && x < view.x + view.width + margin && y > view.y - margin && y < view.y + view.height + margin;
        }

        void DrawImage(const std::string &set, int frame, double x, double y) {
            Look look;
            look.picture = assets.GetImage(set, frame);
            if (!look.picture) return;
            Place(look, x, y);
            canvas.Draw(*look.picture, look.x, look.y);
        }

        void DrawObject(const Games::Object &object) {
            const int x = object.params[Games::ParamX], y = object.params[Games::ParamY];
            Look look = GetLook(assets, object);
            const auto sprite = GetSprite(document, object, look);
            if (sprite) {
                for (const auto &part : sprite->behind) DrawImage(part.imageSet, part.frame, x + part.x, y + part.y);
                look.picture = assets.GetImage(sprite->imageSet, sprite->frame);
                if (look.picture) Place(look, x + sprite->x, y + sprite->y);
            }
            if (!look.picture) {
                const double size = 16;
                canvas.Fill(x - size, y - size, x + size, y + size, 0x80E060E0);
                canvas.Outline(x - size, y - size, x + size, y + size, 0xFFE060E0);
                if (view.scale >= 0.3) canvas.Text(x, y - size - 9 / view.scale, object.logic, 0xFFFFC0FF, 1, true);
                return;
            }
            const int copies = sprite ? std::clamp(sprite->copies, 0, 1000) : 1;
            for (int i = 0; i < copies; ++i) canvas.Draw(*look.picture, look.x + i * (sprite ? sprite->stepX : 0), look.y + i * (sprite ? sprite->stepY : 0), look.mirror, look.invert);
        }

        void DrawObjects() {
            if (!view.objects) return;
            auto *plane = parser.GetMainPlane();
            for (int i = 0; i < plane->GetObjectsCount(); ++i)
                if (auto object = Games::ToScript(*plane->GetObjectByIterator(i)); IsVisible(object)) objects.push_back(std::move(object));
            std::stable_sort(objects.begin(), objects.end(), [](const auto &a, const auto &b) { return a.params[Games::ParamZ] < b.params[Games::ParamZ]; });
            for (const auto &object : objects) DrawObject(object);
        }

        // What isn't a part of the map: ids, the start, and details of some objects.
        void DrawMarks() {
            const int startX = parser.GetStartX(), startY = parser.GetStartY();
            const auto *game = document.GetGame();
            if (view.objects && game && !game->GetInfo().startMarker.imageSet.empty())
                DrawImage(game->GetInfo().startMarker.imageSet, game->GetInfo().startMarker.frame, startX, startY);
            if (view.objects) {
                const double size = 10 / view.scale;
                canvas.Line(startX - size, startY, startX + size, startY, 0xFF40FF40);
                canvas.Line(startX, startY - size, startX, startY + size, 0xFF40FF40);
                canvas.Text(startX, startY + size, "START", 0xFF40FF40, 1, true);
            }
            for (const auto &object : objects) {
                const int id = object.params[Games::ParamID];
                const bool detailed = view.details.contains(id);
                if (detailed) {
                    const auto bounds = GetBounds(document, object);
                    DrawOverlay(object, bounds);
                    canvas.Outline(bounds.x1, bounds.y1, bounds.x2, bounds.y2, 0xFF40E0FF, 2);
                }
                if (view.ids || detailed) {
                    const auto text = std::to_string(id);
                    const double x = object.params[Games::ParamX], y = object.params[Games::ParamY], half = (text.size() * 3 + 1) / view.scale;
                    canvas.Fill(x - half, y - 5 / view.scale, x + half, y + 5 / view.scale, 0xC0000000);
                    canvas.Text(x, y - 4 / view.scale, text, detailed ? 0xFF40E0FF : 0xFFFFFFFF, 1, true);
                }
            }
        }

        void DrawOverlay(const Games::Object &object, const Games::Rect &bounds) {
            using namespace Games;
            const auto &params = object.params;
            std::vector<DrawCommand> commands;
            auto *game = document.GetGame();
            if (game && game->HasOverlay(object)) {
                auto context = document.GetContext(params[ParamX], params[ParamY]);
                context.bounds = bounds;
                commands = game->GetOverlay(object, context);
            } else if (params[ParamMinX] != params[ParamMaxX] || params[ParamMinY] != params[ParamMaxY]) {
                commands.emplace_back();
                if (params[ParamMinX] != params[ParamMaxX]) commands[0].rect.x1 = params[ParamMinX], commands[0].rect.x2 = params[ParamMaxX];
                if (params[ParamMinY] != params[ParamMaxY]) commands[0].rect.y1 = params[ParamMinY], commands[0].rect.y2 = params[ParamMaxY];
            }
            if (game && !game->GetInfo().links.empty()) {
                const auto arrows = game->GetLinkArrows(object, document.GetContext(params[ParamX], params[ParamY]));
                commands.insert(commands.end(), arrows.begin(), arrows.end());
            }
            auto *plane = parser.GetMainPlane();
            double imageWidth = 0;
            for (const auto &command : commands) {
                const auto color = command.color.value_or(0xFFFFFFFF);
                std::string text = workspace.GetText(command.text);
                for (size_t i = 0; i < command.values.size(); ++i) text += (i ? ", " : text.empty() ? "" : " ") + std::to_string(command.values[i]);
                double x = command.rect.x1, y = command.rect.y1;
                switch (command.kind) {
                    case DrawCommand::Area: {
                        const double right = command.rect.x2 ? command.rect.x2 : plane->GetPlaneWidthPx(), bottom = command.rect.y2 ? command.rect.y2 : plane->GetPlaneHeightPx();
                        if (command.fill) canvas.Fill(std::min(x, right), std::min(y, bottom), std::max(x, right), std::max(y, bottom), (color & 0xFFFFFF) | 0x28000000);
                        canvas.Outline(std::min(x, right), std::min(y, bottom), std::max(x, right), std::max(y, bottom), color | 0xFF000000);
                        x = std::max<double>(x, view.x) + 4 / view.scale;
                        y = std::max<double>(y, view.y) + 4 / view.scale;
                        break;
                    }
                    case DrawCommand::Arrow:
                        canvas.Arrow(x, y, command.rect.x2, command.rect.y2, color | 0xFF000000, command.twoHeaded);
                        break;
                    case DrawCommand::Image: {
                        if (command.imageSet.empty()) {
                            auto copy = object;
                            copy.params[ParamX] = command.rect.x1;
                            copy.params[ParamY] = command.rect.y1;
                            DrawObject(copy);
                            imageWidth = bounds.x2 - bounds.x1;
                        } else {
                            const auto *picture = assets.GetImage(command.imageSet, command.frame);
                            imageWidth = picture ? picture->width : 0;
                            DrawImage(command.imageSet, command.frame, x, y);
                        }
                        break;
                    }
                    case DrawCommand::Text:
                        x += command.offsetX / view.scale + (command.nextToImage ? imageWidth / 2 + 4 / view.scale : 0);
                        y += command.offsetY / view.scale;
                        break;
                }
                if (!text.empty()) canvas.Text(x, y, text, color | 0xFF000000, 1, command.kind == DrawCommand::Text && command.centered);
            }
        }

        Document &document;
        const Workspace &workspace;
        const View &view;
        WWD::Parser &parser;
        Assets &assets;
        Canvas canvas;
        std::vector<Games::Object> objects; // the drawn ones
    };
}

Games::Rect GetBounds(Document &document, const Games::Object &object) {
    auto &assets = document.GetAssets();
    Look look = GetLook(assets, object);
    const int x = object.params[Games::ParamX], y = object.params[Games::ParamY];
    const auto sprite = GetSprite(document, object, look);
    if (sprite) {
        look.picture = assets.GetImage(sprite->imageSet, sprite->frame);
        if (look.picture) Place(look, x + sprite->x, y + sprite->y);
    }
    if (!look.picture) return {x - 16, y - 16, x + 16, y + 16};
    Games::Rect bounds = {static_cast<int>(look.x), static_cast<int>(look.y), static_cast<int>(look.x) + look.picture->width, static_cast<int>(look.y) + look.picture->height};
    if (sprite) {
        const int width = (sprite->copies - 1) * sprite->stepX, height = (sprite->copies - 1) * sprite->stepY;
        bounds.x1 += std::min(0, width) + sprite->margin.x1;
        bounds.y1 += std::min(0, height) + sprite->margin.y1;
        bounds.x2 += std::max(0, width) + sprite->margin.x2;
        bounds.y2 += std::max(0, height) + sprite->margin.y2;
    }
    return bounds;
}

Canvas Render(Document &document, const Workspace &workspace, const View &view) {
    document.GetAssets().Trim();
    return Renderer(document, workspace, view).Render();
}
}
