#include "tools.h"
#include "objects.h"
#include "../WapMap/games/wwdObject.h"
#include "../shared/fileUtils.h"
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>

namespace Mcp {
const char *const instructions =
    "WapMap edits maps (levels) of Captain Claw, Gruntz, Get Medieval and other games that use WWD files.\n"
    "\n"
    "Every tool that works on a map takes the path of its file; the map is opened by itself. Changes stay in memory until "
    "save_map, each call is one step for undo, and a call that fails changes nothing.\n"
    "\n"
    "A map has planes (layers) made of numbered tiles. One plane is the main one: the game happens there and only it has objects. "
    "Tiles are addressed by column and row from 0, objects by pixels of the main plane; x grows to the right and y down. Tile -1 is "
    "empty and -2 is filled with the color of the plane. What a tile does (solid, ground to stand on, climb, death) is set by its "
    "number for the whole map, not by its place.\n"
    "\n"
    "A good way to work:\n"
    "1. open_map or new_map, then render_map to see it. With grid the picture has numbers of columns and rows.\n"
    "2. Learn from what is there: get_tiles and find_tiles show which tiles go together, view_assets shows tiles and images with their "
    "numbers, the original levels are the best examples.\n"
    "3. Prefer list_brushes and apply_brush for terrain, because they choose matching edges. Otherwise use set_tiles, fill_tiles and copy_tiles.\n"
    "4. describe_game lists kinds of objects of the game. Pass one as \"kind\" to see its form, then use the kind and the form in add_objects: "
    "the game's script fills in all the low-level fields. Raw fields are for what the form doesn't have.\n"
    "5. render_map again after each bigger change, then validate_map, then save_map.\n"
    "\n"
    "If a map is also open in the WapMap window, it has to be opened there again after save_map.";

Json Parameter(const char *type, const std::string &description, Json more) {
    Json result = {{"type", type}, {"description", description}};
    result.update(more);
    return result;
}

Json ListParameter(Json items, const std::string &description, Json more) {
    Json result = {{"type", "array"}, {"description", description}, {"items", std::move(items)}};
    result.update(more);
    return result;
}

Json MapParameter() { return Parameter("string", "Path of the map file"); }

Json PlaneParameter() {
    return {{"type", {"string", "integer"}}, {"description", "Name or index of the plane; the main one by default"}};
}

Json AreaParameter(const std::string &description) {
    return ListParameter({{"type", "integer"}}, description, {{"minItems", 4}, {"maxItems", 4}});
}

std::string GetName(const WWD::Plane &plane) { return const_cast<WWD::Plane &>(plane).GetName(); }

Document &OpenMap(Workspace &workspace, const Json &arguments) { return workspace.Open(arguments["map"].get<std::string>()); }

int GetPlaneIndex(Document &document, const Json &arguments, const char *key) {
    auto &parser = document.GetParser();
    const auto plane = arguments.find(key);
    std::string names;
    for (int i = 0; i < parser.GetPlanesCount(); ++i) {
        if (plane == arguments.end() ? parser.GetPlane(i) == parser.GetMainPlane() : *plane == Json(parser.GetPlane(i)->GetName())) return i;
        names += (names.empty() ? "" : ", ") + std::to_string(i) + ": " + parser.GetPlane(i)->GetName();
    }
    if (plane != arguments.end()) {
        Json index = *plane;
        if (index.is_string()) index = Json::parse(index.get<std::string>(), nullptr, false);
        if (index.is_number_integer() && parser.GetPlane(index.get<int>())) return index.get<int>();
    }
    throw ToolError("there is no such plane; the map has " + names);
}

void AddWarnings(Workspace &workspace, Json &result) {
    if (const auto log = workspace.TakeLog(); !log.empty()) result["scriptMessages"] = log;
}

Json EditMap(Workspace &workspace, Document &document, const std::string &name, const std::function<void(Json &)> &change) {
    Json result = Json::object();
    const bool changed = document.Edit(name, [&] { change(result); });
    if (!changed) result["note"] = "nothing has changed, the map already was like that";
    AddWarnings(workspace, result);
    return result;
}

namespace {
    // The limits are the sizes of fields in the header of a map.
    struct Property {
        const char *name, *description;
        size_t limit;
        const char *(WWD::Parser::*get)();
        void (WWD::Parser::*set)(const char *);
    };

    const Property properties[] = {
        {"name", "Name of the map", 64, &WWD::Parser::GetName, &WWD::Parser::SetName},
        {"author", "Its author", 64, &WWD::Parser::GetAuthor, &WWD::Parser::SetAuthor},
        {"tilesPath", "Where the game keeps the tiles; decides the game and the level", 128, &WWD::Parser::GetTilesPath, &WWD::Parser::SetTilesPath},
        {"palettePath", "Path of the palette", 128, &WWD::Parser::GetPalettePath, &WWD::Parser::SetPalettePath},
        {"archivePath", "Path of the archive with the game's files, as written in the map", 256, &WWD::Parser::GetRezPath, &WWD::Parser::SetRezPath},
        {"executablePath", "Path of the game, as written in the map", 128, &WWD::Parser::GetExePath, &WWD::Parser::SetExePath},
    };

    Json DescribePlane(Document &document, int index) {
        auto &plane = *document.GetParser().GetPlane(index);
        Json sets = Json::array();
        for (int i = 0; i < plane.GetImageSetsCount(); ++i) sets.push_back(plane.GetImageSet(i));
        return {{"index", index}, {"name", plane.GetName()}, {"flags", FlagsToJson("planeFlags", plane.GetFlags())},
                {"columns", plane.GetPlaneWidth()}, {"rows", plane.GetPlaneHeight()}, {"tileSize", {plane.GetTileWidth(), plane.GetTileHeight()}},
                {"z", plane.GetZCoord()}, {"movement", {plane.GetMoveModX(), plane.GetMoveModY()}}, {"tileSets", sets}, {"fillColor", plane.GetFillColor()}};
    }

    Json DescribeMap(Workspace &workspace, Document &document) {
        auto &parser = document.GetParser();
        auto *plane = parser.GetMainPlane();
        Json result = {{"path", document.GetPath()}};
        if (const auto *game = document.GetGame()) {
            result["game"] = game->GetInfo().id;
            result["level"] = document.GetLevel();
        } else {
            result["game"] = nullptr;
            result["note"] = "The game isn't recognized, so only raw tiles and objects are available. Pass \"game\" and \"level\" if you know them.";
        }
        for (const auto &property : properties)
            if (const char *value = (parser.*property.get)(); *value) result[property.name] = value;
        if (*parser.GetDate()) result["date"] = parser.GetDate();
        if (const auto rooms = document.GetRooms(); !rooms.empty()) {
            result["room"] = document.GetRoom();
            result["rooms"] = rooms;
        }
        result["start"] = {parser.GetStartX(), parser.GetStartY()};
        result["sizeInPixels"] = {plane->GetPlaneWidthPx(), plane->GetPlaneHeightPx()};
        result["planes"] = Json::array();
        for (int i = 0; i < parser.GetPlanesCount(); ++i) result["planes"].push_back(DescribePlane(document, i));
        result["tileAttributes"] = parser.GetTileAttribsCount();

        std::map<std::string, int> logics;
        for (int i = 0; i < plane->GetObjectsCount(); ++i) ++logics[plane->GetObjectByIterator(i)->GetLogic()];
        result["objects"] = {{"count", plane->GetObjectsCount()}, {"byLogic", logics}};
        if (document.GetGame() && !document.GetAssets().HasGameFiles())
            result["gameFiles"] = "not found, so pictures show colored boxes instead of the game's graphics; list_games tells how to set the path";
        result["unsavedChanges"] = document.IsModified();
        return result;
    }

    void SetPlane(Document &document, WWD::Plane &plane, const Json &arguments) {
        auto &parser = document.GetParser();
        if (arguments.contains("name")) {
            const auto name = arguments["name"].get<std::string>();
            Workspace::CheckText("the name of a plane", name, 64);
            for (int i = 0; i < parser.GetPlanesCount(); ++i)
                if (parser.GetPlane(i) != &plane && name == parser.GetPlane(i)->GetName()) throw ToolError("another plane has the name \"" + name + "\"");
            plane.SetName(name.c_str());
        }
        if (arguments.contains("flags")) {
            const int flags = FlagsFromJson("planeFlags", arguments["flags"]);
            if ((flags & WWD::Flag_p_MainPlane) != (plane.GetFlags() & WWD::Flag_p_MainPlane)) throw ToolError("the main plane can't be changed");
            for (const int flag : {WWD::Flag_p_NoDraw, WWD::Flag_p_XWrapping, WWD::Flag_p_YWrapping, WWD::Flag_p_AutoTileSize})
                plane.SetFlag(static_cast<WWD::PLANE_FLAGS>(flag), flags & flag);
        }
        if (arguments.contains("z")) plane.SetZCoord(arguments["z"].get<int>());
        if (arguments.contains("movement")) {
            plane.SetMoveModX(arguments["movement"][0].get<int>());
            plane.SetMoveModY(arguments["movement"][1].get<int>());
        }
        if (arguments.contains("tileSize")) {
            plane.SetTileWidth(arguments["tileSize"][0].get<int>());
            plane.SetTileHeight(arguments["tileSize"][1].get<int>());
        }
        if (arguments.contains("tileSets")) {
            plane.ClearImageSets();
            for (const auto &set : arguments["tileSets"]) {
                Workspace::CheckText("the name of a tile set", set.get<std::string>(), 128);
                plane.AddImageSet(set.get<std::string>().c_str());
            }
        }
        if (arguments.contains("fillColor")) plane.SetFillColor(arguments["fillColor"].get<int>());
    }

    Json PlaneProperties() {
        return {{"name", Parameter("string", "Name of the plane")},
                {"flags", ListParameter({{"type", "string"}, {"enum", {"main", "noDraw", "wrapX", "wrapY", "autoTileSize"}}},
                                        "All flags of the plane, the others are cleared. wrapX and wrapY repeat it without end")},
                {"z", Parameter("integer", "Planes with a higher one are drawn over the others; in Claw objects are usually between 1000 and 7000")},
                {"movement", ListParameter({{"type", "integer"}}, "[x, y]: how much it moves with the camera, in percent. 100 like the main plane, less for a distant background",
                                           {{"minItems", 2}, {"maxItems", 2}})},
                {"tileSize", ListParameter({{"type", "integer"}, {"minimum", 1}, {"maximum", 4096}}, "[width, height] of a tile in pixels", {{"minItems", 2}, {"maxItems", 2}})},
                {"tileSets", ListParameter({{"type", "string"}}, "Names of its sets of tiles, usually one", {{"minItems", 1}})},
                {"fillColor", Parameter("integer", "Index in the palette of the color of tiles -2", {{"minimum", 0}, {"maximum", 255}})}};
    }

    void CheckSize(long long columns, long long rows) {
        if (columns < 1 || rows < 1) throw ToolError("a plane needs at least one column and one row");
        if (columns * rows > 16'000'000) throw ToolError("this plane would be too big");
    }

    void RenumberDuplicates(WWD::Plane &plane, const Games::Game *game, Json &result) {
        // What others are linked with keeps its id, so that the links stay.
        const auto isHeld = [&](WWD::Object &object) {
            return game && std::ranges::any_of(game->GetInfo().links, [&](const auto &kind) {
                return game->CanBeHeld(kind, object.GetLogic(), object.GetImageSet());
            });
        };
        std::map<int, WWD::Object *> kept;
        for (const bool held : {true, false})
            for (int i = 0; i < plane.GetObjectsCount(); ++i)
                if (auto *object = plane.GetObjectByIterator(i); !held || isHeld(*object)) kept.emplace(object->GetParam(WWD::Param_ID), object);
        std::set<int> used;
        std::vector<WWD::Object *> duplicates;
        for (int i = 0; i < plane.GetObjectsCount(); ++i)
            if (auto *object = plane.GetObjectByIterator(i); kept[object->GetParam(WWD::Param_ID)] != object) duplicates.push_back(object);
        for (const auto &[id, object] : kept) used.insert(id);
        if (game) // nor may a new id be one that a link to nothing has
            for (const auto &kind : game->GetInfo().links)
                for (int i = 0; i < plane.GetObjectsCount(); ++i)
                    if (auto *object = plane.GetObjectByIterator(i); game->CanHold(kind, object->GetLogic(), object->GetImageSet()))
                        for (const int id : Games::GetLinks(kind, Games::ToScript(*object))) used.insert(id);
        int next = 1;
        for (auto *object : duplicates) {
            while (used.contains(next)) ++next;
            used.insert(next);
            object->SetParam(WWD::Param_ID, next);
        }
        result["renumbered"] = duplicates.size();
    }
}

void AddMapTools(Server &server, Workspace &workspace) {
    server.Add({"list_maps", "List maps", "Lists maps that are open now and, when a directory is given, the map files in it.", Tool::ReadOnly,
        {{"directory", Parameter("string", "Where to look")}, {"recursive", Parameter("boolean", "Also in its subdirectories")}}, {},
        [&workspace](const Json &arguments) -> ToolResult {
            Json result = {{"open", Json::array()}};
            for (auto *document : workspace.GetDocuments())
                result["open"].push_back({{"path", document->GetPath()}, {"name", document->GetParser().GetName()}, {"unsavedChanges", document->IsModified()},
                                          {"undo", document->GetUndoCount()}, {"redo", document->GetRedoCount()}});
            if (!arguments.contains("directory")) return result;
            const std::string root = Workspace::NormalizePath(arguments["directory"].get<std::string>());
            if (!SHR::PathExists(root)) throw ToolError("there is no directory " + root);
            const bool recursive = arguments.value("recursive", false);
            Json files = Json::array();
            bool more = false;
            const std::function<void(const std::string &, int)> list = [&](const std::string &directory, int depth) {
                for (const auto &entry : SHR::ListDirectory(directory)) {
                    std::string name = entry.strName;
                    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });
                    const std::string path = directory + '/' + entry.strName;
                    if (entry.bDirectory) {
                        if (recursive && depth < 8 && !more) list(path, depth + 1);
                    } else if (name.ends_with(".wwd") || name.ends_with(".map.json")) {
                        if (files.size() < 500) files.push_back(path);
                        else more = true;
                    }
                }
            };
            list(root, 0);
            result["files"] = files;
            if (more) result["note"] = "there are more, only the first 500 are listed";
            return result;
        }});

    server.Add({"open_map", "Open a map", "Describes a map: its game and level, properties, planes and a summary of its objects. Other tools open maps on their own, "
        "so this is only needed to look at it, or to say which game it's for when that isn't recognized.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"game", Parameter("string", "Id of the game, only when it isn't recognized")},
         {"level", Parameter("integer", "Number of the level whose tiles and images the map uses, together with \"game\"", {{"minimum", 0}})},
         {"room", Parameter("integer", "In a map with rooms, which one the tools should work on from now, counted from 0. The result lists them", {{"minimum", 0}})}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            if (arguments.contains("room")) document.OpenRoom(arguments["room"].get<int>());
            workspace.Identify(document, arguments.value("game", ""), arguments.value("level", 1));
            Json result = DescribeMap(workspace, document);
            AddWarnings(workspace, result);
            return result;
        }});

    server.Add({"new_map", "Make a new map", "Makes a new map in memory, like the window of a new map in the editor. The file is written by save_map. The start is in the middle of the map; "
        "move it with set_map_properties.", Tool::Edits,
        {{"map", Parameter("string", "Path of the new file, ending with .wwd")}, {"game", Parameter("string", "Id of the game from list_games")},
         {"level", Parameter("integer", "The level whose tiles, images and sounds it uses", {{"minimum", 1}})},
         {"columns", Parameter("integer", "Width of the main plane in tiles", {{"minimum", 1}, {"maximum", 10000}})},
         {"rows", Parameter("integer", "Height of the main plane in tiles", {{"minimum", 1}, {"maximum", 10000}})},
         {"name", Parameter("string", "Name of the map")}, {"author", Parameter("string", "Its author")},
         {"backgroundPlanes", Parameter("boolean", "Whether to add the level's background and foreground, true by default")},
         {"overwrite", Parameter("boolean", "Allows a file with this path to be replaced when the map is saved")}},
        {"map", "game", "level", "columns", "rows"},
        [&workspace](const Json &arguments) -> ToolResult {
            Workspace::NewMap description;
            description.game = arguments["game"].get<std::string>();
            description.level = arguments["level"].get<int>();
            description.width = arguments["columns"].get<int>();
            description.height = arguments["rows"].get<int>();
            description.name = arguments.value("name", "");
            description.author = arguments.value("author", "");
            description.extraPlanes = arguments.value("backgroundPlanes", true);
            CheckSize(description.width, description.height);
            Workspace::CheckText("the name", description.name, 64);
            Workspace::CheckText("the author", description.author, 64);
            auto &document = workspace.Create(arguments["map"].get<std::string>(), description, arguments.value("overwrite", false));
            Json result = DescribeMap(workspace, document);
            AddWarnings(workspace, result);
            return result;
        }});

    server.Add({"save_map", "Save a map", "Writes the map to its file, or to another one with \"saveAs\". The previous version stays next to it with .bak added to its name. "
        "Refuses when another program has changed the file in the meantime.", Tool::Destructive,
        {{"map", MapParameter()}, {"saveAs", Parameter("string", "New path; the map is under this path from now on")},
         {"overwrite", Parameter("boolean", "Replaces an existing file at the new path, or one that another program has changed")}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            const auto saved = workspace.Save(OpenMap(workspace, arguments), arguments.value("saveAs", ""), arguments.value("overwrite", false));
            return Json{{"saved", saved.path}, {"bytes", saved.size}, {"backupsKept", saved.backups}};
        }});

    server.Add({"close_map", "Close a map", "Forgets an open map together with its undo history. The file isn't touched.", Tool::Destructive,
        {{"map", MapParameter()}, {"discard", Parameter("boolean", "Required to lose unsaved changes")}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            const std::string path = Workspace::NormalizePath(arguments["map"].get<std::string>());
            for (auto *document : workspace.GetDocuments()) {
                if (document->GetPath() != path) continue;
                if (document->IsModified() && !arguments.value("discard", false))
                    throw ToolError("the map has unsaved changes; use save_map, or pass discard to lose them");
                workspace.Close(*document);
                return Json{{"closed", path}};
            }
            throw ToolError("this map isn't open");
        }});

    for (const bool undo : {true, false})
        server.Add({undo ? "undo" : "redo", undo ? "Undo" : "Redo", undo ? "Takes back the latest changes of a map." : "Brings back changes taken back by undo.", Tool::Edits,
            {{"map", MapParameter()}, {"steps", Parameter("integer", "How many, 1 by default", {{"minimum", 1}, {"maximum", 100}})}}, {"map"},
            [&workspace, undo](const Json &arguments) -> ToolResult {
                auto &document = OpenMap(workspace, arguments);
                const auto names = document.Undo(arguments.value("steps", 1) * (undo ? 1 : -1));
                return Json{{undo ? "undone" : "redone", names}, {"undoLeft", document.GetUndoCount()}, {"redoLeft", document.GetRedoCount()}};
            }});

    Json parameters = {{"map", MapParameter()}};
    for (const auto &property : properties) parameters[property.name] = Parameter("string", property.description);
    parameters["start"] = ListParameter({{"type", "integer"}}, "[x, y] in pixels: where the player begins", {{"minItems", 2}, {"maxItems", 2}});
    parameters["renumberDuplicates"] = Parameter("boolean", "Gives new ids to objects whose id is already used by an earlier one");
    server.Add({"set_map_properties", "Change properties of a map", "Changes the given properties, the others stay.", Tool::Edits, parameters, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "set_map_properties", [&](Json &result) {
                auto &parser = document.GetParser();
                for (const auto &property : properties) {
                    if (!arguments.contains(property.name)) continue;
                    const auto value = arguments[property.name].get<std::string>();
                    Workspace::CheckText(property.name, value, property.limit);
                    (parser.*property.set)(value.c_str());
                }
                if (arguments.contains("start")) {
                    const int x = arguments["start"][0].get<int>(), y = arguments["start"][1].get<int>();
                    auto *plane = parser.GetMainPlane();
                    if (x < 0 || y < 0 || x >= plane->GetPlaneWidthPx() || y >= plane->GetPlaneHeightPx())
                        throw ToolError("the start has to be inside the map, which is " + std::to_string(plane->GetPlaneWidthPx()) + " x " + std::to_string(plane->GetPlaneHeightPx()) + " pixels");
                    parser.SetStartX(x);
                    parser.SetStartY(y);
                }
                if (arguments.value("renumberDuplicates", false)) RenumberDuplicates(*parser.GetMainPlane(), document.GetGame(), result);
            });
        }});

    parameters = {{"map", MapParameter()}, {"columns", Parameter("integer", "Width in tiles", {{"minimum", 1}, {"maximum", 10000}})},
                  {"rows", Parameter("integer", "Height in tiles", {{"minimum", 1}, {"maximum", 10000}})}};
    parameters.update(PlaneProperties());
    server.Add({"add_plane", "Add a plane", "Adds an empty plane to the map.", Tool::Edits, parameters, {"map", "name", "columns", "rows", "tileSets"},
        [&workspace](const Json &arguments) -> ToolResult {
            CheckSize(arguments["columns"].get<int>(), arguments["rows"].get<int>());
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "add_plane", [&](Json &result) {
                auto &parser = document.GetParser();
                auto *plane = new WWD::Plane();
                parser.AddPlane(plane);
                auto *main = parser.GetMainPlane();
                plane->SetTileWidth(main->GetTileWidth());
                plane->SetTileHeight(main->GetTileHeight());
                plane->SetMoveModX(100);
                plane->SetMoveModY(100);
                plane->Resize(arguments["columns"].get<int>(), arguments["rows"].get<int>(), 0, 0, true);
                SetPlane(document, *plane, arguments);
                result["plane"] = DescribePlane(document, parser.GetPlanesCount() - 1);
            });
        }});

    parameters = {{"map", MapParameter()}, {"plane", PlaneParameter()}};
    parameters.update(PlaneProperties());
    server.Add({"set_plane", "Change properties of a plane", "Changes the given properties of a plane, the others stay. For its size use resize_plane.", Tool::Edits, parameters, {"map", "plane"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const int index = GetPlaneIndex(document, arguments);
            return EditMap(workspace, document, "set_plane", [&](Json &result) {
                SetPlane(document, *document.GetParser().GetPlane(index), arguments);
                result["plane"] = DescribePlane(document, index);
            });
        }});

    server.Add({"delete_plane", "Delete a plane", "Removes a plane other than the main one.", Tool::Edits, {{"map", MapParameter()}, {"plane", PlaneParameter()}}, {"map", "plane"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const int index = GetPlaneIndex(document, arguments);
            return EditMap(workspace, document, "delete_plane", [&](Json &) {
                if (document.GetParser().GetPlane(index) == document.GetParser().GetMainPlane()) throw ToolError("the main plane can't be deleted");
                document.GetParser().DeletePlane(index);
            });
        }});

    const auto side = [](const char *name) { return Parameter("integer", std::string("Tiles to add on the ") + name + ", or to remove when negative"); };
    server.Add({"resize_plane", "Resize a plane", "Adds or removes columns and rows on each side of a plane. In the main plane objects, their areas and the start keep their place among the tiles.", Tool::Edits,
        {{"map", MapParameter()}, {"plane", PlaneParameter()}, {"left", side("left")}, {"top", side("top")}, {"right", side("right")}, {"bottom", side("bottom")}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const int index = GetPlaneIndex(document, arguments);
            return EditMap(workspace, document, "resize_plane", [&](Json &result) {
                auto &parser = document.GetParser();
                auto &plane = *parser.GetPlane(index);
                const long long left = arguments.value("left", 0), top = arguments.value("top", 0), right = arguments.value("right", 0), bottom = arguments.value("bottom", 0);
                const long long columns = plane.GetPlaneWidth() + left + right, rows = plane.GetPlaneHeight() + top + bottom;
                CheckSize(columns, rows);
                if (plane.GetPlaneWidth() + left <= 0 || plane.GetPlaneHeight() + top <= 0) throw ToolError("nothing would be left of the plane");
                const int x = static_cast<int>(left), y = static_cast<int>(top), moveX = x * plane.GetTileWidth(), moveY = y * plane.GetTileHeight();
                plane.Resize(static_cast<int>(columns), static_cast<int>(rows), x, y); // moves objects of the main plane
                if (&plane == parser.GetMainPlane()) {
                    parser.SetStartX(parser.GetStartX() + moveX);
                    parser.SetStartY(parser.GetStartY() + moveY);
                    int outside = 0;
                    for (int i = 0; i < plane.GetObjectsCount(); ++i) {
                        auto *source = plane.GetObjectByIterator(i);
                        if (moveX || moveY) {
                            auto object = Games::ToScript(*source);
                            const bool attackRect = document.GetGame() && document.GetGame()->GetMovedArea(object).attackRect;
                            MoveArea(object, moveX, moveY, attackRect);
                            Games::FromScript(object, *source);
                        }
                        const int objectX = source->GetParam(WWD::Param_LocationX), objectY = source->GetParam(WWD::Param_LocationY);
                        outside += objectX < 0 || objectY < 0 || objectX >= plane.GetPlaneWidthPx() || objectY >= plane.GetPlaneHeightPx();
                    }
                    if (outside) result["objectsOutsideOfMap"] = outside;
                }
                result["plane"] = DescribePlane(document, index);
            });
        }});
}
}
