#include "tools.h"
#include "objects.h"
#include "render.h"
#include "../WapMap/games/wwdObject.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Mcp {
namespace {
    bool Contains(std::string text, std::string part) {
        for (auto *value : {&text, &part})
            for (char &c : *value) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return text.find(part) != std::string::npos;
    }

    void CheckGameFiles(Document &document) {
        const auto &assets = document.GetAssets();
        if (assets.HasGameFiles() || !assets.GetImageSets().empty() || !assets.GetTileSets().empty()) return;
        const auto *game = document.GetGame();
        throw ToolError("the files of " + (game ? game->GetInfo().name : std::string("the game")) + " weren't found, so there are no pictures to show; list_games tells what to do about it");
    }

    // Problems of the map. The same ones are put together.
    class Problems {
    public:
        void Add(const char *severity, const std::string &problem, Json example) {
            auto &found = list[{severity, problem}];
            if (++found.count <= 20) found.examples.push_back(std::move(example));
        }

        Json Get(const char *severity) const {
            Json result = Json::array();
            for (const auto &[key, found] : list) {
                if (key.first != severity) continue;
                Json description = {{"problem", key.second}, {"count", found.count}};
                if (!(found.examples.size() == 1 && found.examples[0].is_null())) description["where"] = found.examples;
                result.push_back(description);
            }
            return result;
        }

    private:
        struct Found {
            int count = 0;
            Json examples = Json::array();
        };
        std::map<std::pair<std::string, std::string>, Found> list;
    };

    void Check(Document &document, Problems &problems) {
        auto &parser = document.GetParser();
        auto *main = parser.GetMainPlane();
        auto *game = document.GetGame();
        auto &assets = document.GetAssets();
        const auto atObject = [](const Games::Object &object) { return Json{{"id", object.params[Games::ParamID]}, {"logic", object.logic}}; };

        const int startX = parser.GetStartX(), startY = parser.GetStartY();
        if (startX < 0 || startY < 0 || startX >= main->GetPlaneWidthPx() || startY >= main->GetPlaneHeightPx()) problems.Add("errors", "the start is outside of the map", {startX, startY});
        else if (auto *tile = main->GetTile(startX / std::max(1, main->GetTileWidth()), startY / std::max(1, main->GetTileHeight())); tile && !tile->IsInvisible() && !tile->IsFilled())
            if (auto *single = dynamic_cast<WWD::SingleTileAttrib *>(parser.GetTileAttribs(tile->GetID())); single && (single->getAttrib() == WWD::Attrib_Solid || single->getAttrib() == WWD::Attrib_Death))
                problems.Add("warnings", "the start is inside of a solid or deadly tile", {startX, startY});
        if (!game) problems.Add("warnings", "the game isn't recognized by the path of the tiles", parser.GetTilesPath());

        for (int i = 0; i < parser.GetPlanesCount(); ++i) {
            auto *plane = parser.GetPlane(i);
            if (!plane->GetImageSetsCount()) {
                problems.Add("errors", "a plane has no set of tiles", plane->GetName());
                continue;
            }
            const auto set = assets.GetTileSets().find(plane->GetImageSet(0));
            if (assets.HasGameFiles() && set == assets.GetTileSets().end()) problems.Add("errors", "a plane uses a set of tiles that doesn't exist", {plane->GetName(), plane->GetImageSet(0)});
            for (int y = 0; y < plane->GetPlaneHeight(); ++y)
                for (int x = 0; x < plane->GetPlaneWidth(); ++x) {
                    auto *tile = plane->GetTile(x, y);
                    if (tile->IsInvisible() || tile->IsFilled()) continue;
                    if (assets.HasGameFiles() && set != assets.GetTileSets().end() && !set->second.contains(tile->GetID()))
                        problems.Add("warnings", std::string("tiles without a picture in the plane ") + plane->GetName() + ", as [column, row, tile]", {x, y, tile->GetID()});
                    if (plane == main && tile->GetID() >= parser.GetTileAttribsCount())
                        problems.Add("errors", "tiles without attributes, as [column, row, tile]", {x, y, tile->GetID()});
                }
        }

        std::set<int> ids;
        bool hasEnd = false;
        std::set<std::string> logics;
        if (game) logics.insert(game->GetInfo().logics.begin(), game->GetInfo().logics.end());
        for (int i = 0; i < main->GetObjectsCount(); ++i) {
            const auto object = Games::ToScript(*main->GetObjectByIterator(i));
            const int x = object.params[Games::ParamX], y = object.params[Games::ParamY];
            const auto *type = game ? game->GetType(object) : nullptr;
            hasEnd |= type && type->Is("levelEnd");
            if (!ids.insert(object.params[Games::ParamID]).second) problems.Add("warnings", "objects with an id that another one has; set_map_properties with renumberDuplicates fixes it", atObject(object));
            if (x < 0 || y < 0 || x >= main->GetPlaneWidthPx() || y >= main->GetPlaneHeightPx()) problems.Add("warnings", "objects outside of the map", atObject(object));
            if (object.logic.empty()) problems.Add("errors", "objects without a logic", atObject(object));
            else if (!logics.empty() && !logics.contains(object.logic) &&
                     std::none_of(assets.GetCustomLogics().begin(), assets.GetCustomLogics().end(), [&](const std::string &name) { return name.size() == object.logic.size() && Contains(name, object.logic); }))
                problems.Add("warnings", "objects with a logic that the game doesn't have", atObject(object));
            if (assets.HasGameFiles() && !object.imageSet.empty() && !assets.GetImageSets().contains(object.imageSet) && !assets.GetTileSets().contains(object.imageSet)) {
                Json where = atObject(object);
                where["imageSet"] = object.imageSet;
                problems.Add("warnings", "objects with an image set that doesn't exist", where);
            }
        }
        if (game && !hasEnd) {
            // Only games that mark such a type have one. What stands for it is found by its button.
            for (const auto &item : game->GetToolbar(document.GetContext()))
                if (const auto created = game->CreateObject(item.id, document.GetContext()); created)
                    if (const auto *type = game->GetType(created->object); type && type->Is("levelEnd"))
                        problems.Add("warnings", "there is no end of the level; add an object of the kind \"" + item.id + "\"", nullptr);
        }
    }
}

void AddViewTools(Server &server, Workspace &workspace) {
    server.Add({"render_map", "Show a map", "Returns a picture of a map or a part of it, as in the editor. Use a small area to see details, up to about 1200 x 1200 pixels of the map at full size.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"area", AreaParameter("[column, row, columns, rows] in tiles; the whole map by default")},
         {"plane", {{"type", {"string", "integer"}}, {"description", "Name or index of the only plane to show; all of them by default"}}},
         {"grid", Parameter("boolean", "Lines between tiles, with numbers of columns and rows at the edges")}, {"tileNumbers", Parameter("boolean", "Numbers of tiles, visible when a tile takes at least 20 pixels")},
         {"attributes", Parameter("boolean", std::string("Colors what tiles do: ") + attributeLegend)}, {"objects", Parameter("boolean", "Objects and the start, true by default")},
         {"objectIds", Parameter("boolean", "Ids of objects")},
         {"details", ListParameter({{"type", "integer"}}, "Ids of objects to mark, with their areas, paths and other things the editor shows for a selected object")},
         {"maxSize", Parameter("integer", "The longer side of the picture in pixels, 1200 by default", {{"minimum", 64}, {"maximum", 2048}})}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const int index = GetPlaneIndex(document, arguments);
            auto &plane = *document.GetParser().GetPlane(index);
            const int tileWidth = plane.GetTileWidth(), tileHeight = plane.GetTileHeight();
            if (tileWidth < 1 || tileHeight < 1 || plane.GetPlaneWidth() < 1 || plane.GetPlaneHeight() < 1) throw ToolError("the plane is empty");
            int left = 0, top = 0, right = plane.GetPlaneWidth(), bottom = plane.GetPlaneHeight();
            if (arguments.contains("area")) { // what is outside of the map is cut off
                const auto &area = arguments["area"];
                const auto clip = [](long long value, int limit) { return static_cast<int>(std::clamp<long long>(value, 0, limit)); };
                left = clip(area[0].get<int>(), right);
                right = clip(area[0].get<long long>() + area[2].get<int>(), right);
                top = clip(area[1].get<int>(), bottom);
                bottom = clip(area[1].get<long long>() + area[3].get<int>(), bottom);
                if (right <= left || bottom <= top) throw ToolError("the area is outside of the map, which has " + std::to_string(plane.GetPlaneWidth()) + " columns and " + std::to_string(plane.GetPlaneHeight()) + " rows");
            }
            View view;
            view.x = left * tileWidth;
            view.y = top * tileHeight;
            view.width = (right - left) * tileWidth;
            view.height = (bottom - top) * tileHeight;
            view.scale = std::min(1.0, arguments.value("maxSize", 1200) / static_cast<double>(std::max(view.width, view.height)));
            view.plane = arguments.contains("plane") ? index : -1;
            view.objects = arguments.value("objects", true) || arguments.contains("details");
            view.ids = arguments.value("objectIds", false);
            view.grid = arguments.value("grid", false);
            view.tileIds = arguments.value("tileNumbers", false);
            view.attributes = arguments.value("attributes", false);
            view.details = arguments.value("details", std::set<int>());
            for (const int id : view.details) (void) FindObject(document, id);
            const auto canvas = Render(document, workspace, view);
            ToolResult result(Json{{"area", {left, top, right - left, bottom - top}}, {"pixelsOfMap", {view.x, view.y, view.width, view.height}},
                                   {"picture", {canvas.GetWidth(), canvas.GetHeight()}}, {"scale", std::round(view.scale * 1000) / 1000}});
            if (view.attributes) result.data["attributes"] = attributeLegend;
            if (!document.GetAssets().HasGameFiles())
                result.data["note"] = "The game's files weren't found. Boxes are drawn instead of pictures: tiles gray = solid, green = ground, yellow = climb, red = death, dark = clear; objects pink.";
            result.images.push_back(canvas.GetPng());
            AddWarnings(workspace, result.data);
            return result;
        }});

    const Json kind = {{"type", "string"}, {"enum", {"images", "tiles", "sounds", "animations"}}, {"description", "What to look for"}};
    server.Add({"list_assets", "List images, tiles and sounds", "Lists what the game and the map's own directory have for this map: names for the fields of objects, sets of tiles, and numbers of images in them.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"kind", kind}, {"filter", Parameter("string", "A part of the name")}, {"limit", Parameter("integer", "200 by default", {{"minimum", 1}, {"maximum", 5000}})}}, {"map", "kind"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            auto &assets = document.GetAssets();
            const std::string what = arguments["kind"].get<std::string>(), filter = arguments.value("filter", "");
            const size_t limit = arguments.value("limit", 200);
            CheckGameFiles(document);
            Json list = Json::array();
            size_t found = 0;
            const auto add = [&](const std::string &name, Json description) {
                if (Contains(name, filter) && ++found <= limit) list.push_back(std::move(description));
            };
            if (what == "images" || what == "tiles") {
                for (const auto &[name, set] : what == "images" ? assets.GetImageSets() : assets.GetTileSets())
                    add(name, {{"name", name}, {"count", set.size()}, {"numbers", {set.begin()->first, set.rbegin()->first}}});
            } else {
                for (const auto &name : what == "sounds" ? assets.GetSounds() : assets.GetAnimations()) add(name, name);
            }
            return Json{{"found", found}, {what, list}};
        }});

    server.Add({"view_assets", "Show images or tiles", "Returns a picture with images or tiles and their numbers or names below. Without \"set\" shows the first image of each set whose name has the filter in it.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"kind", {{"type", "string"}, {"enum", {"images", "tiles"}}, {"description", "What to show"}}}, {"set", Parameter("string", "Whole name of a set, like ACTION for tiles or LEVEL_OFFICER for images")},
         {"filter", Parameter("string", "A part of names of sets")}, {"numbers", ListParameter({{"type", "integer"}}, "Only these from the set")},
         {"offset", Parameter("integer", "How many to skip", {{"minimum", 0}})}}, {"map", "kind"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            auto &assets = document.GetAssets();
            CheckGameFiles(document);
            assets.Trim();
            const bool tiles = arguments["kind"] == "tiles";
            const auto &sets = tiles ? assets.GetTileSets() : assets.GetImageSets();
            std::vector<std::tuple<std::string, std::string, int>> wanted; // the label, set and number
            if (arguments.contains("set")) {
                const auto name = arguments["set"].get<std::string>();
                const auto set = sets.find(name);
                if (set == sets.end()) throw ToolError("there is no set \"" + name + "\"; list_assets lists them");
                const auto numbers = arguments.value("numbers", std::set<int>());
                for (const auto &[number, file] : set->second)
                    if (numbers.empty() || numbers.contains(number)) wanted.emplace_back(std::to_string(number), name, number);
            } else {
                for (const auto &[name, set] : sets)
                    if (Contains(name, arguments.value("filter", ""))) wanted.emplace_back(name, name, set.begin()->first);
            }
            const bool named = !arguments.contains("set");
            const size_t offset = std::min<size_t>(arguments.value("offset", 0), wanted.size()), columns = named ? 6 : 14, limit = columns * (named ? 9 : 12);
            const int cellWidth = named ? 200 : 84, pictureSize = named ? 100 : 78, cellHeight = pictureSize + (named ? 24 : 14);
            const size_t count = std::min(limit, wanted.size() - offset);
            if (!count) throw ToolError("nothing like that was found");
            Canvas canvas(0, 0, static_cast<int>(std::min(columns, count)) * cellWidth, static_cast<int>((count + columns - 1) / columns) * cellHeight, 1, 0xFF3A3A48);
            Json shown = Json::array();
            for (size_t i = 0; i < count; ++i) {
                const auto &[label, set, number] = wanted[offset + i];
                const int x = static_cast<int>(i % columns) * cellWidth, y = static_cast<int>(i / columns) * cellHeight;
                const auto *picture = tiles ? assets.GetTile(set, number) : assets.GetImage(set, number);
                if (picture) {
                    // Drawn on its own canvas first, because each one can have another scale.
                    const double scale = std::min(1.0, std::min(static_cast<double>(cellWidth - 6) / picture->width, static_cast<double>(pictureSize - 4) / picture->height));
                    Canvas scaled(0, 0, picture->width, picture->height, scale, 0xFF3A3A48);
                    scaled.Draw(*picture, 0, 0);
                    canvas.Draw(scaled.GetImage(), x + (cellWidth - scaled.GetWidth()) / 2, y + (pictureSize - scaled.GetHeight()) / 2);
                }
                const size_t letters = static_cast<size_t>(cellWidth / 6 - 1);
                canvas.Text(x + cellWidth / 2, y + pictureSize + 1, label.substr(0, letters), 0xFFFFFFFF, 1, true);
                if (label.size() > letters) canvas.Text(x + cellWidth / 2, y + pictureSize + 11, label.substr(letters), 0xFFFFFFFF, 1, true);
                shown.push_back(named ? Json(label) : Json(number));
            }
            ToolResult result(Json{{"found", wanted.size()}, {"shown", shown}});
            if (offset + count < wanted.size()) result.data["next"] = "offset " + std::to_string(offset + count) + " shows more";
            result.images.push_back(canvas.GetPng());
            return result;
        }});

    server.Add({"validate_map", "Check a map", "Looks for mistakes: the start or objects outside of the map, unknown logics and images, tiles without a picture or attributes, repeated ids, no end of the level. "
        "Errors most likely break the map. Warnings can be fine, original maps have some too.", Tool::ReadOnly, {{"map", MapParameter()}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            Problems problems;
            Check(document, problems);
            Json result = {{"errors", problems.Get("errors")}, {"warnings", problems.Get("warnings")}};
            if (!document.GetAssets().HasGameFiles()) result["note"] = "The game's files weren't found, so images and pictures of tiles weren't checked.";
            AddWarnings(workspace, result);
            return result;
        }});
}
}
