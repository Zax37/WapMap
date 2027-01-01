#include "tools.h"
#include "brushes.h"
#include "../shared/tileLine.h"
#include <algorithm>
#include <climits>
#include <set>

namespace Mcp {
namespace {
    constexpr int emptyTile = -1, filledTile = -2;
    constexpr int readLimit = 20'000, writeLimit = 1'000'000, paintLimit = 100'000; // tiles in one call

    int GetId(WWD::Tile &tile) { return tile.IsInvisible() ? emptyTile : tile.IsFilled() ? filledTile : tile.GetID(); }

    void SetId(WWD::Tile &tile, int id) {
        if (id == emptyTile) tile.SetInvisible();
        else if (id == filledTile) tile.SetFilled();
        else tile.SetID(static_cast<short>(id));
    }

    struct Area {
        int x, y, width, height;
    };

    Area GetArea(const Json &arguments, const char *key, WWD::Plane &plane, int limit) {
        Area area{0, 0, plane.GetPlaneWidth(), plane.GetPlaneHeight()};
        if (arguments.contains(key)) {
            const auto &list = arguments[key];
            area = {list[0].get<int>(), list[1].get<int>(), list[2].get<int>(), list[3].get<int>()};
        }
        if (area.x < 0 || area.y < 0 || area.width < 1 || area.height < 1 || area.width > plane.GetPlaneWidth() - area.x || area.height > plane.GetPlaneHeight() - area.y)
            throw ToolError(std::string(key) + " doesn't fit in the plane, which has " + std::to_string(plane.GetPlaneWidth()) + " columns and " +
                            std::to_string(plane.GetPlaneHeight()) + " rows");
        if (static_cast<long long>(area.width) * area.height > limit)
            throw ToolError(std::string(key) + " is too big, there can be at most " + std::to_string(limit) + " tiles in one call; the plane has " +
                            std::to_string(plane.GetPlaneWidth()) + " columns and " + std::to_string(plane.GetPlaneHeight()) + " rows");
        return area;
    }

    Json TileParameter(const std::string &description) { return Parameter("integer", description, {{"minimum", filledTile}, {"maximum", SHRT_MAX}}); }

    // Tiles without a picture are most likely a mistake.
    void CheckPictures(Document &document, WWD::Plane &plane, const std::set<int> &ids, Json &result) {
        const auto &sets = document.GetAssets().GetTileSets();
        const auto set = plane.GetImageSetsCount() ? sets.find(plane.GetImageSet(0)) : sets.end();
        if (set == sets.end()) return;
        Json unknown = Json::array();
        for (const int id : ids)
            if (id >= 0 && !set->second.contains(id)) unknown.push_back(id);
        if (!unknown.empty()) result["warning"] = "these tiles have no picture in the set " + set->first + ": " + unknown.dump();
    }

    const std::vector<std::string> attributeNames = {"clear", "solid", "ground", "climb", "death"};

    Json AttributeToJson(WWD::TILE_ATTRIB attribute) {
        return attribute < attributeNames.size() ? Json(attributeNames[attribute]) : Json(static_cast<int>(attribute));
    }

    WWD::TILE_ATTRIB AttributeFromJson(const Json &json) {
        if (json.is_number()) return static_cast<WWD::TILE_ATTRIB>(json.get<int>());
        const auto name = std::find(attributeNames.begin(), attributeNames.end(), json.get<std::string>());
        if (name == attributeNames.end()) throw ToolError("a tile can be " + Json(attributeNames).dump() + " or have a number the game understands, not " + json.dump());
        return static_cast<WWD::TILE_ATTRIB>(name - attributeNames.begin());
    }

    Json DescribeAttributes(WWD::TileAttrib *attributes, bool withMask) {
        if (auto *single = dynamic_cast<WWD::SingleTileAttrib *>(attributes)) return {{"attribute", AttributeToJson(single->getAttrib())}};
        if (auto *twofold = dynamic_cast<WWD::DoubleTileAttrib *>(attributes)) {
            const auto mask = twofold->getMask();
            if (twofold->getInsideAttrib() == twofold->getOutsideAttrib()) return {{"attribute", AttributeToJson(twofold->getInsideAttrib())}};
            return {{"attribute", AttributeToJson(twofold->getOutsideAttrib())}, {"inside", AttributeToJson(twofold->getInsideAttrib())},
                    {"rectangle", {mask.x1, mask.y1, mask.x2, mask.y2}}};
        }
        if (auto *mask = dynamic_cast<WWD::MaskTileAttrib *>(attributes)) {
            if (!withMask) return {{"mask", "a value for each pixel; ask for this tile alone to see it"}};
            Json rows = Json::array();
            for (int y = 0; y < mask->getHeight(); ++y) {
                Json row = Json::array();
                for (int x = 0; x < mask->getWidth(); ++x) row.push_back(static_cast<int>(mask->getData()[y * mask->getWidth() + x]));
                rows.push_back(row);
            }
            return {{"mask", rows}};
        }
        return {{"attribute", "clear"}};
    }

    // Tiles 1, 2, 3, 7 as "1-3, 7".
    std::string ToRanges(const std::vector<int> &ids) {
        std::string result;
        for (size_t i = 0; i < ids.size();) {
            size_t end = i;
            while (end + 1 < ids.size() && ids[end + 1] == ids[end] + 1) ++end;
            result += (result.empty() ? "" : ", ") + std::to_string(ids[i]) + (end > i ? "-" + std::to_string(ids[end]) : "");
            i = end + 1;
        }
        return result;
    }
}

void AddTileTools(Server &server, Workspace &workspace) {
    const Json rows = ListParameter({{"type", "array"}, {"items", {{"type", {"integer", "null"}}, {"minimum", filledTile}, {"maximum", SHRT_MAX}}}},
                                    "Rows of tiles from the top, each a list from the left. -1 is empty, -2 filled, null leaves what is on the map", {{"minItems", 1}});

    server.Add({"get_tiles", "Read tiles", "Returns rows of tile numbers from an area of a plane. -1 is empty, -2 is filled with a color.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"plane", PlaneParameter()}, {"area", AreaParameter("[column, row, columns, rows]; the whole plane by default. At most 20000 tiles")}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            auto &plane = *document.GetParser().GetPlane(GetPlaneIndex(document, arguments));
            const Area area = GetArea(arguments, "area", plane, readLimit);
            Json rows = Json::array();
            for (int y = 0; y < area.height; ++y) {
                Json row = Json::array();
                for (int x = 0; x < area.width; ++x) row.push_back(GetId(*plane.GetTile(area.x + x, area.y + y)));
                rows.push_back(std::move(row));
            }
            return Json{{"plane", plane.GetName()}, {"area", {area.x, area.y, area.width, area.height}}, {"rows", rows}};
        }});

    server.Add({"find_tiles", "Find tiles", "Without \"tiles\" counts how many times each tile is used, from the most common one. With them lists the places where they are, as [column, row].", Tool::ReadOnly,
        {{"map", MapParameter()}, {"plane", PlaneParameter()}, {"tiles", ListParameter({{"type", "integer"}}, "Numbers of tiles to find")},
         {"area", AreaParameter("[column, row, columns, rows]; the whole plane by default")},
         {"limit", Parameter("integer", "How many places to list, 200 by default", {{"minimum", 1}, {"maximum", 5000}})}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            auto &plane = *document.GetParser().GetPlane(GetPlaneIndex(document, arguments));
            const Area area = GetArea(arguments, "area", plane, INT_MAX);
            const auto wanted = arguments.value("tiles", std::set<int>());
            const size_t limit = arguments.value("limit", 200);
            std::map<int, int> counts;
            Json places = Json::array();
            size_t found = 0;
            for (int y = area.y; y < area.y + area.height; ++y)
                for (int x = area.x; x < area.x + area.width; ++x) {
                    const int id = GetId(*plane.GetTile(x, y));
                    if (wanted.empty()) ++counts[id];
                    else if (wanted.contains(id) && ++found <= limit) places.push_back(wanted.size() > 1 ? Json{x, y, id} : Json{x, y});
                }
            if (!wanted.empty()) return Json{{"found", found}, {wanted.size() > 1 ? "columnRowTile" : "columnRow", places}};
            std::vector<std::pair<int, int>> sorted(counts.begin(), counts.end());
            std::stable_sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
            Json list = Json::array();
            for (const auto &[id, count] : sorted) list.push_back({id, count});
            return Json{{"different", sorted.size()}, {"tileAndCount", list}};
        }});

    server.Add({"set_tiles", "Place tiles", "Places a rectangle of tiles on a plane. What reaches over the edge of the plane is an error.", Tool::Edits,
        {{"map", MapParameter()}, {"plane", PlaneParameter()}, {"column", Parameter("integer", "Where the left tile goes", {{"minimum", 0}})},
         {"row", Parameter("integer", "Where the top tile goes", {{"minimum", 0}})}, {"rows", rows}}, {"map", "column", "row", "rows"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const int index = GetPlaneIndex(document, arguments);
            return EditMap(workspace, document, "set_tiles", [&](Json &result) {
                auto &plane = *document.GetParser().GetPlane(index);
                std::set<int> used;
                const int left = arguments["column"].get<int>(), top = arguments["row"].get<int>();
                for (size_t y = 0; y < arguments["rows"].size(); ++y)
                    for (size_t x = 0; x < arguments["rows"][y].size(); ++x) {
                        const auto &tile = arguments["rows"][y][x];
                        if (tile.is_null()) continue;
                        const long long column = left + static_cast<long long>(x), row = top + static_cast<long long>(y);
                        if (column >= plane.GetPlaneWidth() || row >= plane.GetPlaneHeight())
                            throw ToolError("the tiles reach column " + std::to_string(column) + " and row " + std::to_string(row) + ", but the plane has only " +
                                            std::to_string(plane.GetPlaneWidth()) + " columns and " + std::to_string(plane.GetPlaneHeight()) + " rows; resize_plane can make it bigger");
                        SetId(*plane.GetTile(static_cast<int>(column), static_cast<int>(row)), tile.get<int>());
                        used.insert(tile.get<int>());
                    }
                CheckPictures(document, plane, used, result);
            });
        }});

    server.Add({"fill_tiles", "Fill with tiles", "Fills an area with one tile or with a repeated pattern. With \"onlyReplace\" it's also a way to swap tiles for others.", Tool::Edits,
        {{"map", MapParameter()}, {"plane", PlaneParameter()}, {"area", AreaParameter("[column, row, columns, rows]; the whole plane by default")},
         {"pattern", rows}, {"tile", TileParameter("One tile instead of a pattern")},
         {"onlyReplace", ListParameter({{"type", "integer"}}, "Only changes these tiles, for example [-1] fills empty places")}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            if (arguments.contains("pattern") == arguments.contains("tile")) throw ToolError("give either a tile or a pattern");
            const Json pattern = arguments.contains("tile") ? Json::array({Json::array({arguments["tile"]})}) : arguments["pattern"];
            for (const auto &row : pattern)
                if (row.empty() || row.size() != pattern[0].size()) throw ToolError("all rows of the pattern need the same length");
            auto &document = OpenMap(workspace, arguments);
            const int index = GetPlaneIndex(document, arguments);
            return EditMap(workspace, document, "fill_tiles", [&](Json &result) {
                auto &plane = *document.GetParser().GetPlane(index);
                const Area area = GetArea(arguments, "area", plane, INT_MAX);
                const auto replaced = arguments.value("onlyReplace", std::set<int>());
                std::set<int> used;
                int changed = 0;
                for (int y = 0; y < area.height; ++y)
                    for (int x = 0; x < area.width; ++x) {
                        const auto &id = pattern[y % pattern.size()][x % pattern[0].size()];
                        auto &tile = *plane.GetTile(area.x + x, area.y + y);
                        if (id.is_null() || GetId(tile) == id.get<int>() || (arguments.contains("onlyReplace") && !replaced.contains(GetId(tile)))) continue;
                        SetId(tile, id.get<int>());
                        used.insert(id.get<int>());
                        ++changed;
                    }
                result["changedTiles"] = changed;
                CheckPictures(document, plane, used, result);
            });
        }});

    server.Add({"copy_tiles", "Copy tiles", "Copies an area of tiles to another place, plane or map. The areas can overlap. Objects aren't copied, add_objects can do that.", Tool::Edits,
        {{"map", Parameter("string", "Path of the map to change")}, {"area", AreaParameter("[column, row, columns, rows] to copy")},
         {"column", Parameter("integer", "Where the left column goes")}, {"row", Parameter("integer", "Where the top row goes")},
         {"plane", PlaneParameter()}, {"fromMap", Parameter("string", "Path of the map to copy from, the same one by default")},
         {"fromPlane", {{"type", {"string", "integer"}}, {"description", "Name or index of the plane to copy from; the same as \"plane\" by default"}}},
         {"skipEmpty", Parameter("boolean", "Leaves what is on the map under empty tiles")}}, {"map", "area", "column", "row"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            auto &source = arguments.contains("fromMap") ? workspace.Open(arguments["fromMap"].get<std::string>()) : document;
            const int index = GetPlaneIndex(document, arguments);
            const int sourceIndex = GetPlaneIndex(source, arguments, arguments.contains("fromPlane") ? "fromPlane" : "plane");
            auto &from = *source.GetParser().GetPlane(sourceIndex);
            const Area area = GetArea(arguments, "area", from, writeLimit);
            std::vector<int> tiles;
            for (int y = 0; y < area.height; ++y)
                for (int x = 0; x < area.width; ++x) tiles.push_back(GetId(*from.GetTile(area.x + x, area.y + y)));
            return EditMap(workspace, document, "copy_tiles", [&](Json &result) {
                auto &plane = *document.GetParser().GetPlane(index);
                const long long left = arguments["column"].get<int>(), top = arguments["row"].get<int>();
                std::set<int> used;
                int outside = 0;
                for (int y = 0; y < area.height; ++y)
                    for (int x = 0; x < area.width; ++x) {
                        const int id = tiles[static_cast<size_t>(y) * area.width + x];
                        if (id == emptyTile && arguments.value("skipEmpty", false)) continue;
                        if (left + x < 0 || top + y < 0 || left + x >= plane.GetPlaneWidth() || top + y >= plane.GetPlaneHeight()) {
                            ++outside;
                            continue;
                        }
                        SetId(*plane.GetTile(static_cast<int>(left) + x, static_cast<int>(top) + y), id);
                        used.insert(id);
                    }
                if (outside) result["tilesCutOffAtEdges"] = outside;
                CheckPictures(document, plane, used, result);
            });
        }});

    server.Add({"get_tile_attributes", "Read tile attributes", "Tells what tiles of the main plane do, for the whole map: clear (passable), solid, ground (can be stood on, but jumped through from below), climb or death. "
        "A tile can have another attribute inside of a rectangle, or one for each pixel. Tiles with the same attributes are listed together.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"tiles", ListParameter({{"type", "integer"}}, "Only these tiles")}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            auto &parser = document.GetParser();
            auto ids = arguments.value("tiles", std::vector<int>());
            if (ids.empty())
                for (int i = 0; i < parser.GetTileAttribsCount(); ++i) ids.push_back(i);
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            std::vector<std::pair<Json, std::vector<int>>> groups;
            for (const int id : ids) {
                Json description = parser.GetTileAttribs(id) ? DescribeAttributes(parser.GetTileAttribs(id), ids.size() == 1) : Json{{"attribute", "clear"}};
                auto group = std::find_if(groups.begin(), groups.end(), [&](const auto &known) { return known.first == description; });
                if (group == groups.end()) group = groups.emplace(groups.end(), std::move(description), std::vector<int>());
                group->second.push_back(id);
            }
            Json result = Json::array();
            for (auto &[description, tiles] : groups) {
                Json group = {{"tiles", ToRanges(tiles)}};
                group.update(description);
                result.push_back(std::move(group));
            }
            return Json{{"count", parser.GetTileAttribsCount()}, {"groups", result}};
        }});

    const Json attribute = {{"type", {"string", "integer"}}};
    const auto withDescription = [](Json schema, const char *description) {
        schema["description"] = description;
        return schema;
    };
    server.Add({"set_tile_attributes", "Change tile attributes", "Changes what the given tiles do, everywhere on the map.", Tool::Edits,
        {{"map", MapParameter()}, {"tiles", ListParameter({{"type", "integer"}, {"minimum", 0}, {"maximum", SHRT_MAX}}, "Numbers of tiles", {{"minItems", 1}})},
         {"attribute", withDescription(attribute, "clear, solid, ground, climb, death, or a number the game understands")},
         {"inside", withDescription(attribute, "Another attribute inside of \"rectangle\"")},
         {"rectangle", AreaParameter("[left, top, right, bottom] in pixels of the tile, the last ones belong to it")},
         {"mask", ListParameter({{"type", "array"}, {"items", {{"type", "integer"}, {"minimum", 0}, {"maximum", 255}}}},
                                "Instead of all the above: rows with a number for each pixel, 0 clear, 1 solid, 2 ground, 3 climb, 4 death")}}, {"map", "tiles"},
        [&workspace](const Json &arguments) -> ToolResult {
            if (arguments.contains("mask") == arguments.contains("attribute")) throw ToolError("give either an attribute or a mask");
            if (arguments.contains("inside") != arguments.contains("rectangle")) throw ToolError("\"inside\" and \"rectangle\" go together");
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "set_tile_attributes", [&](Json &) {
                auto &parser = document.GetParser();
                const int width = parser.GetMainPlane()->GetTileWidth(), height = parser.GetMainPlane()->GetTileHeight();
                std::unique_ptr<WWD::TileAttrib> attributes;
                if (arguments.contains("mask")) {
                    const auto &mask = arguments["mask"];
                    const int size = static_cast<int>(mask.size());
                    // the format has no place for others
                    if (size < 1 || (size & (size - 1)) || std::any_of(mask.begin(), mask.end(), [&](const Json &row) { return row.size() != mask.size(); }))
                        throw ToolError("a mask has to be a square, with a side that is a power of 2");
                    auto pixels = std::make_unique<WWD::MaskTileAttrib>(size, size);
                    for (int y = 0; y < size; ++y)
                        for (int x = 0; x < size; ++x) pixels->setArea(x, y, x, y, AttributeFromJson(mask[y][x]));
                    attributes = std::move(pixels);
                } else if (arguments.contains("inside")) {
                    const auto &r = arguments["rectangle"];
                    const WWD::Rect rectangle(r[0].get<int>(), r[1].get<int>(), r[2].get<int>(), r[3].get<int>());
                    if (rectangle.x1 < 0 || rectangle.y1 < 0 || rectangle.x2 < rectangle.x1 || rectangle.y2 < rectangle.y1 || rectangle.x2 >= width || rectangle.y2 >= height)
                        throw ToolError("the rectangle has to be inside the tile, from 0 to " + std::to_string(width - 1) + " and " + std::to_string(height - 1));
                    attributes = std::make_unique<WWD::DoubleTileAttrib>(width, height, AttributeFromJson(arguments["inside"]), AttributeFromJson(arguments["attribute"]), rectangle);
                } else {
                    attributes = std::make_unique<WWD::SingleTileAttrib>(width, height, AttributeFromJson(arguments["attribute"]));
                }
                for (const auto &tile : arguments["tiles"]) {
                    const int id = tile.get<int>();
                    if (id >= parser.GetTileAttribsCount()) parser.SetTileAttribsCount(id + 1);
                    parser.SetTileAttribs(id, attributes.get());
                }
            });
        }});

    server.Add({"list_brushes", "List brushes", "Lists the editor's brushes for the game and level of the map. A brush places tiles together with the edges and corners that fit what is around.", Tool::ReadOnly,
        {{"map", MapParameter()}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            Brushes brushes(workspace, document);
            Json list = Json::array();
            for (const auto &brush : brushes.GetBrushes()) {
                Json description = {{"name", brush.name}, {"file", brush.file}};
                if (brush.icon >= 0) description["tile"] = brush.icon;
                const auto *plane = brushes.GetPlane(brush);
                if (plane != document.GetParser().GetMainPlane()) description["plane"] = GetName(*plane);
                for (const auto &setting : brush.settings) {
                    static const char *const kinds[] = {"", "checkbox", "text", "choice", "slider"};
                    Json options = {{"kind", kinds[setting->kind]}};
                    if (!setting->options.empty()) options["options"] = setting->options;
                    if (setting->kind == Brushes::Setting::Slider) {
                        options["from"] = setting->from;
                        options["to"] = setting->to;
                    }
                    description["settings"][setting->label] = options;
                }
                list.push_back(description);
            }
            Json result = {{"brushes", list}};
            if (!brushes.GetLog().empty()) result["scriptMessages"] = brushes.GetLog();
            return result;
        }});

    server.Add({"apply_brush", "Paint with a brush", "Paints with a brush like the mouse in the editor: fills areas, or goes along a path with its button held. Look at the result with render_map, because some brushes need a place that suits them.", Tool::Edits,
        {{"map", MapParameter()}, {"brush", Parameter("string", "Its name or file from list_brushes")},
         {"areas", ListParameter(AreaParameter("[column, row, columns, rows]"), "Rectangles to paint, one after another. An area of one tile is a click, for example to put a tree there")},
         {"path", ListParameter(ListParameter({{"type", "integer"}}, "[column, row]", {{"minItems", 2}, {"maxItems", 2}}), "Places where the mouse goes, also over all tiles between them, for example along the top of hilly ground. What isn't ground, such as a ladder, goes from the first place to the last one")},
         {"settings", Parameter("object", "Settings of the brush by their labels: true or false, a text, a number, or one of the options")}}, {"map", "brush"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            Brushes brushes(workspace, document);
            auto &brush = brushes.Find(arguments["brush"].get<std::string>());
            brushes.Set(brush, arguments.value("settings", Json::object()));
            auto &plane = *brushes.GetPlane(brush);
            std::vector<std::vector<Brushes::Use>> strokes;
            for (const auto &rectangle : arguments.value("areas", Json::array())) {
                const Area area = GetArea({{"areas", rectangle}}, "areas", plane, paintLimit);
                if (area.width == 1 && area.height == 1) strokes.push_back({{area.x, area.y}});
                else strokes.push_back({{area.x, area.y, area.x + area.width - 1, area.y + area.height - 1}});
            }
            std::vector<Brushes::Use> path;
            for (const auto &place : arguments.value("path", Json::array())) {
                const int x = place[0].get<int>(), y = place[1].get<int>();
                if (!plane.GetTile(x, y)) throw ToolError("there is no tile " + place.dump() + " in the plane");
                if (path.empty()) path.push_back({x, y});
                else SHR::ForTilesOnLine(path.back().x, path.back().y, x, y, [&](int x, int y) { path.push_back({x, y}); });
                if (path.size() > paintLimit) throw ToolError("the path is too long, paint a part of it at a time");
            }
            if (!path.empty()) strokes.push_back(std::move(path));
            if (strokes.empty()) throw ToolError("give areas or a path to paint");
            return EditMap(workspace, document, "apply_brush", [&](Json &result) {
                std::vector<int> before;
                const int count = plane.GetPlaneWidth() * plane.GetPlaneHeight();
                for (int i = 0; i < count; ++i) before.push_back(GetId(*plane.GetTile(i)));
                for (const auto &stroke : strokes) brushes.Apply(brush, stroke);
                int left = INT_MAX, top = INT_MAX, right = -1, bottom = -1, changed = 0;
                for (int i = 0; i < count; ++i) {
                    if (GetId(*plane.GetTile(i)) == before[i]) continue;
                    const int x = i % plane.GetPlaneWidth(), y = i / plane.GetPlaneWidth();
                    left = std::min(left, x), top = std::min(top, y), right = std::max(right, x), bottom = std::max(bottom, y);
                    ++changed;
                }
                result["changedTiles"] = changed;
                if (changed) result["changedArea"] = {left, top, right - left + 1, bottom - top + 1};
                if (!brushes.GetLog().empty()) result["scriptMessages"] = brushes.GetLog();
            });
        }});
}
}
