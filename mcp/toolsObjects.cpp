#include "tools.h"
#include "objects.h"
#include "render.h"
#include "../WapMap/games/wwdObject.h"
#include "../shared/fileUtils.h"
#include <algorithm>
#include <set>

namespace Mcp {
namespace {
    std::string ToLower(std::string text) {
        for (char &c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    }

    Games::Game &GetGame(Document &document) {
        if (auto *game = document.GetGame()) return *game;
        throw ToolError("the game of this map isn't recognized, so there are no kinds of objects and no forms; pass \"game\" and \"level\" to open_map, or use raw \"fields\"");
    }

    std::vector<Games::Object> GetObjects(Document &document) {
        std::vector<Games::Object> objects;
        auto *plane = document.GetParser().GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i) objects.push_back(Games::ToScript(*plane->GetObjectByIterator(i)));
        return objects;
    }

    // What a form changes besides its object: what else it wants on the map, and other objects that keep its id.
    struct Aside {
        std::vector<Games::Object> others;
        std::vector<Games::Form::LinkChange> links;
    };

    // Objects of the map that keep the ids of deleted or linked ones.
    template<class Change>
    void ChangeLinks(Document &document, const Games::LinkKind &kind, WWD::Object &holder, const Change &change) {
        if (!document.GetGame()->CanHold(kind, holder.GetLogic(), holder.GetImageSet())) return;
        auto object = Games::ToScript(holder);
        if (change(object)) Games::FromScript(object, holder);
    }

    // Original maps repeat ids; what is at the end of a link is still known by its kind.
    WWD::Object *FindLinked(Document &document, const Games::LinkKind &kind, bool holder, int id) {
        auto *plane = document.GetParser().GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); object->GetParam(WWD::Param_ID) == id &&
                document.GetGame()->IsOtherEnd(kind, holder, object->GetLogic(), object->GetImageSet())) return object;
        return nullptr;
    }

    void SaveLinks(Document &document, const std::vector<Games::Form::LinkChange> &links, int id) {
        for (const auto &link : links)
            if (auto *found = FindLinked(document, *link.kind, true, link.holder))
                ChangeLinks(document, *link.kind, *found, [&](Games::Object &holder) {
                    return link.linked ? Games::Link(*link.kind, holder, id) : Games::Unlink(*link.kind, holder, id);
                });
    }

    // Does what the user does in the "easy edit" window: fills it in and saves.
    Aside UseForm(Workspace &workspace, Document &document, Games::Object &object, const Json &values, bool required) {
        auto &game = GetGame(document);
        const auto fail = [&](const std::string &reason) {
            std::string text = reason;
            for (const auto &line : workspace.TakeLog()) text += "\n" + line;
            return ToolError(text);
        };
        if (!game.HasEditor(object)) {
            if (required) throw fail("the game's script has no form for the logic \"" + object.logic + "\"; use \"fields\"");
            return {};
        }
        const auto form = game.OpenEditor(object, document.GetContext(object.params[Games::ParamX], object.params[Games::ParamY]));
        if (!form) throw fail("the form of \"" + object.logic + "\" can't be opened");
        for (const auto &field : form->GetFields()) {
            if (field.kind != Games::Field::Links || !values.contains(field.id) || !values[field.id].is_array()) continue;
            const auto *kind = game.GetInfo().GetLinkKind(field.link);
            for (const auto &id : values[field.id]) {
                if (!id.is_number_integer()) continue;
                auto *other = kind ? FindLinked(document, *kind, field.incoming, id.get<int>()) : nullptr;
                if (!other) other = FindObject(document, id.get<int>());
                if (!form->CanLink(field, Games::ToScript(*other)))
                    throw fail("form: object " + id.dump() + " can't be in \"" + field.id + "\"");
            }
        }
        FillForm(*form, values, workspace);
        if (!form->CanSave()) throw fail("give right values of these fields in \"form\":\n" + GetInvalidFields(*form, workspace));
        if (!form->Save()) throw fail("the form of \"" + object.logic + "\" can't be saved");
        object = form->GetObject();
        return {form->GetOthers(), form->GetLinkChanges()};
    }

    void CheckTexts(const Games::Object &object) {
        for (const char *name : {"logic", "imageSet", "anim", "name"}) Workspace::CheckText(name, *Games::FindTextField(const_cast<Games::Object &>(object), name), 1000);
    }

    int AddObject(Document &document, const Games::Object &object) {
        CheckTexts(object);
        auto added = std::make_unique<WWD::Object>();
        Games::FromScript(object, *added);
        document.GetParser().GetMainPlane()->AddObjectAndCalcID(added.get());
        return added.release()->GetParam(WWD::Param_ID);
    }

    bool IsOutside(Document &document, const Games::Object &object) {
        auto *plane = document.GetParser().GetMainPlane();
        const int x = object.params[Games::ParamX], y = object.params[Games::ParamY];
        return x < 0 || y < 0 || x >= plane->GetPlaneWidthPx() || y >= plane->GetPlaneHeightPx();
    }

    Json Summarize(Document &document, const Games::Object &object) {
        Json result = {{"id", object.params[Games::ParamID]}, {"logic", object.logic}, {"imageSet", object.imageSet},
                       {"x", object.params[Games::ParamX]}, {"y", object.params[Games::ParamY]}, {"z", object.params[Games::ParamZ]}};
        if (!object.name.empty()) result["name"] = object.name;
        if (const auto *type = document.GetGame() ? document.GetGame()->GetType(object) : nullptr) result["type"] = type->id;
        return result;
    }

    Json DescribeItems(Games::Game &game, int level, const Workspace &workspace, const std::set<int> *only = nullptr) {
        Json list = Json::array();
        for (const auto &item : game.GetItems(level)) {
            if (only && !only->contains(item.id)) continue;
            Json description = {{"id", item.id}, {"imageSet", item.imageSet}};
            if (!item.hint.empty()) description["description"] = workspace.GetText(item.hint);
            list.push_back(description);
        }
        return list;
    }

    std::vector<int> GetIds(const Json &arguments, const char *key = "ids") {
        auto ids = arguments.at(key).get<std::vector<int>>();
        std::set<int> seen;
        std::erase_if(ids, [&](int id) { return !seen.insert(id).second; });
        return ids;
    }

    Json IdsParameter(const std::string &description) { return ListParameter({{"type", "integer"}}, description, {{"minItems", 1}}); }

    const char *const formDescription = "Values of the fields of the object's form by their ids, as in describe_game or get_object. Fields can depend on each other: "
                                        "choosing one may change which others there are. The game's script turns them into the fields of the object";
    const char *const fieldsDescription = "Raw fields of the object: logic, imageSet, anim, name, z, i (number of the image), score, points, powerup, damage, smarts, health, minX, minY, maxX, maxY, speedX, speedY, "
                                          "tweakX, tweakY, counter, speed, width, height, direction, faceDir, timeDelay, frameDelay, moveResX, moveResY, user1-user8, drawFlags, dynamicFlags, addFlags, userFlags, "
                                          "typeFlags, hitTypeFlags (lists of names), moveRect, hitRect, attackRect, clipRect, userRect1, userRect2 ([x1, y1, x2, y2]). They win over what the form sets";
}

void AddObjectTools(Server &server, Workspace &workspace) {
    server.Add({"list_games", "List games", "Lists games whose maps can be edited, and tells whether their files with graphics were found.", Tool::ReadOnly, Json::object(), {},
        [&workspace](const Json &) -> ToolResult {
            Json list = Json::array();
            bool missing = false;
            for (const auto &game : workspace.GetGames().GetGames()) {
                const auto &info = game->GetInfo();
                if (!info.offered) continue;
                Json description = {{"id", info.id}, {"name", info.name}};
                if (info.levelsCount) description["levels"] = info.levelsCount;
                const std::string path = workspace.GetGamePath(info);
                const bool found = !path.empty() && !info.archive.empty() && SHR::PathExists(path + '/' + info.archive);
                if (found) description["directory"] = path;
                else if (path.empty()) description["directory"] = nullptr;
                else description["problem"] = "there is no " + info.archive + " in " + path;
                missing |= !found;
                list.push_back(description);
            }
            Json result = {{"games", list}};
            if (missing)
                result["note"] = "Without the files of a game its maps can be edited, but pictures show colored boxes. The user can set the directory of the game in WapMap's options, "
                                 "or start this server with --game ID=DIRECTORY.";
            AddWarnings(workspace, result);
            return result;
        }});

    server.Add({"describe_game", "Describe a game", "Describes what can be put on maps of a game: kinds of objects, items they can hold, and all logics. With \"kind\" describes one kind: "
        "the form to fill in for add_objects, with values it has at the beginning, and the raw fields of a new object.", Tool::ReadOnly,
        {{"game", Parameter("string", "Id of the game from list_games, unless there's a map")}, {"level", Parameter("integer", "Number of the level, 1 by default; some objects are only on some levels", {{"minimum", 1}})},
         {"map", Parameter("string", "Path of a map to take the game and level from")}, {"kind", Parameter("string", "Kind of object to describe")}}, {},
        [&workspace](const Json &arguments) -> ToolResult {
            std::unique_ptr<Document> scratch;
            if (!arguments.contains("map")) {
                if (!arguments.contains("game")) throw ToolError("give a game or a map");
                scratch = workspace.Make("", {arguments["game"].get<std::string>(), "", "", arguments.value("level", 1), 100, 100, false});
            }
            auto &document = scratch ? *scratch : OpenMap(workspace, arguments);
            auto &game = GetGame(document);
            const auto &info = game.GetInfo();
            if (arguments.contains("kind")) {
                const auto kind = arguments["kind"].get<std::string>();
                const auto toolbar = game.GetToolbar(document.GetContext());
                const auto item = std::find_if(toolbar.begin(), toolbar.end(), [&](const auto &candidate) { return candidate.id == kind; });
                const auto created = item == toolbar.end() ? std::nullopt : game.CreateObject(kind, document.GetContext(1000, 1000));
                if (!created) throw ToolError("there is no kind \"" + kind + "\" on this level; describe_game without \"kind\" lists them");
                Json result = {{"kind", kind}, {"name", workspace.GetText(item->caption.empty() ? item->tooltip : item->caption)}, {"object", ToJson(created->object)}};
                if (game.HasEditor(created->object))
                    if (const auto form = game.OpenEditor(created->object, document.GetContext(1000, 1000))) result["form"] = DescribeForm(*form, workspace);
                if (!result.contains("form")) result["note"] = "There is no form, everything is in raw fields.";
                AddWarnings(workspace, result);
                return result;
            }
            Json kinds = Json::array();
            for (const auto &item : game.GetToolbar(document.GetContext())) {
                Json description = {{"kind", item.id}, {"name", workspace.GetText(item.caption.empty() ? item.tooltip : item.caption)}};
                if (!item.caption.empty() && !item.tooltip.empty()) description["description"] = workspace.GetText(item.tooltip);
                kinds.push_back(description);
            }
            Json result = {{"game", info.id}, {"name", info.name}, {"level", document.GetLevel()}, {"kinds", kinds},
                           {"items", DescribeItems(game, document.GetLevel(), workspace)}, {"logics", info.logics}};
            AddWarnings(workspace, result);
            return result;
        }});

    server.Add({"list_objects", "List objects", "Lists objects of a map that fit all given conditions, with their main fields.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"logic", Parameter("string", "Logic, whole, in any case of letters")}, {"type", Parameter("string", "Type given by the game's script, as in the results")},
         {"imageSet", Parameter("string", "A part of the name of the image set")}, {"text", Parameter("string", "A part of any text of the object")},
         {"area", AreaParameter("[x, y, width, height] in pixels where the object is")}, {"ids", IdsParameter("Only these objects")},
         {"fields", ListParameter({{"type", "string"}}, "Names of more fields to return, or \"all\" for everything that isn't 0")},
         {"limit", Parameter("integer", "100 by default", {{"minimum", 1}, {"maximum", 2000}})}, {"offset", Parameter("integer", "How many to skip", {{"minimum", 0}})}}, {"map"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const auto contains = [](const std::string &text, const std::string &part) { return ToLower(text).find(ToLower(part)) != std::string::npos; };
            const auto get = [&](const char *key) { return arguments.value(key, std::string()); };
            const size_t limit = arguments.value("limit", 100), offset = arguments.value("offset", 0);
            const auto fields = arguments.value("fields", std::vector<std::string>());
            const auto ids = arguments.value("ids", std::set<int>());
            Json list = Json::array();
            size_t found = 0;
            for (const auto &object : GetObjects(document)) {
                const auto *type = document.GetGame() ? document.GetGame()->GetType(object) : nullptr;
                if (!get("logic").empty() && ToLower(object.logic) != ToLower(get("logic"))) continue;
                if (!get("type").empty() && (!type || type->id != get("type"))) continue;
                if (!contains(object.imageSet, get("imageSet"))) continue;
                if (const auto text = get("text"); !text.empty() && !contains(object.logic, text) && !contains(object.imageSet, text) && !contains(object.anim, text) && !contains(object.name, text)) continue;
                if (!ids.empty() && !ids.contains(object.params[Games::ParamID])) continue;
                if (arguments.contains("area")) {
                    const auto &area = arguments["area"];
                    const long long x = object.params[Games::ParamX] - area[0].get<long long>(), y = object.params[Games::ParamY] - area[1].get<long long>();
                    if (x < 0 || y < 0 || x >= area[2].get<int>() || y >= area[3].get<int>()) continue;
                }
                if (++found <= offset || list.size() >= limit) continue;
                Json description = Summarize(document, object);
                for (const auto &field : fields) {
                    if (field == "all") {
                        description.update(ToJson(object));
                        continue;
                    }
                    Json value = GetField(object, field);
                    if (value.is_null()) throw ToolError("objects have no field \"" + field + "\"; there are: " + Json(GetFieldNames()).dump());
                    description[field] = std::move(value);
                }
                list.push_back(std::move(description));
            }
            Json result = {{"found", found}, {"objects", list}};
            if (offset + list.size() < found) result["next"] = "offset " + std::to_string(offset + list.size()) + " gives more";
            return result;
        }});

    server.Add({"get_object", "Describe an object", "Returns everything about an object: raw fields that aren't 0, and its form with current values, which is the easiest way to understand and change it.", Tool::ReadOnly,
        {{"map", MapParameter()}, {"id", Parameter("integer", "Id of the object")}}, {"map", "id"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            const auto object = Games::ToScript(*FindObject(document, arguments["id"].get<int>()));
            Json result = {{"object", ToJson(object)}};
            const auto bounds = GetBounds(document, object);
            if (document.GetAssets().HasGameFiles()) result["picture"] = {{"left", bounds.x1}, {"top", bounds.y1}, {"right", bounds.x2}, {"bottom", bounds.y2}};
            if (auto *game = document.GetGame()) {
                if (const auto *type = game->GetType(object)) result["type"] = type->id;
                if (game->HasContents(object)) {
                    const auto contents = game->GetContents(object).items;
                    const std::set<int> known(contents.begin(), contents.end());
                    result["contains"] = {{"items", contents}, {"descriptions", DescribeItems(*game, document.GetLevel(), workspace, &known)}};
                }
                if (game->HasEditor(object))
                    if (const auto form = game->OpenEditor(object, document.GetContext(object.params[Games::ParamX], object.params[Games::ParamY]))) result["form"] = DescribeForm(*form, workspace);
            }
            AddWarnings(workspace, result);
            return result;
        }});

    server.Add({"add_objects", "Add objects", "Adds objects to a map. Each one is made from a kind of the game (recommended), a copy of another object, or raw fields alone. Positions are in pixels: the center of tile (column, row) is "
        "(column * 64 + 32, row * 64 + 32) when tiles are 64 x 64. Areas of a copy move together with it.", Tool::Edits,
        {{"map", MapParameter()}, {"objects", ListParameter({{"type", "object"}, {"properties",
            {{"kind", Parameter("string", "Kind from describe_game")}, {"copyOf", Parameter("integer", "Id of an object to copy")},
             {"x", Parameter("integer", "Position in pixels")}, {"y", Parameter("integer", "Position in pixels")},
             {"form", Parameter("object", formDescription)}, {"fields", Parameter("object", fieldsDescription)}}}, {"required", {"x", "y"}}}, "Objects to add", {{"minItems", 1}, {"maxItems", 1000}})}}, {"map", "objects"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "add_objects", [&](Json &result) {
                result["added"] = Json::array();
                for (size_t i = 0; i < arguments["objects"].size(); ++i) try {
                    const auto &description = arguments["objects"][i];
                    const int x = description["x"].get<int>(), y = description["y"].get<int>();
                    const Json form = description.value("form", Json::object()), fields = description.value("fields", Json::object());
                    if (description.contains("kind") && description.contains("copyOf")) throw ToolError("give either \"kind\" or \"copyOf\"");
                    if (fields.contains("x") || fields.contains("y") || fields.contains("id")) throw ToolError("the position goes next to \"fields\", and the id is given automatically");
                    Games::Object object;
                    object.params[Games::ParamI] = -1;
                    bool useForm = !form.empty();
                    if (description.contains("kind")) {
                        const auto kind = description["kind"].get<std::string>();
                        const auto toolbar = GetGame(document).GetToolbar(document.GetContext());
                        const bool known = std::any_of(toolbar.begin(), toolbar.end(), [&](const auto &item) { return item.id == kind; });
                        const auto created = known ? GetGame(document).CreateObject(kind, document.GetContext(x, y)) : std::nullopt;
                        if (!created) throw ToolError("there is no kind \"" + kind + "\" on this level; describe_game lists them");
                        object = created->object;
                        useForm |= created->openEditor;
                    } else if (description.contains("copyOf")) {
                        object = Games::ToScript(*FindObject(document, description["copyOf"].get<int>()));
                        const bool attackRect = document.GetGame() && document.GetGame()->GetMovedArea(object).attackRect;
                        MoveArea(object, x - object.params[Games::ParamX], y - object.params[Games::ParamY], attackRect);
                    } else if (fields.value("logic", "").empty()) {
                        throw ToolError("give \"kind\", \"copyOf\", or at least \"logic\" in \"fields\"");
                    }
                    object.params[Games::ParamX] = x;
                    object.params[Games::ParamY] = y;
                    object.params[Games::ParamID] = 0;
                    SetFields(object, fields);
                    Aside aside;
                    if (useForm) {
                        aside = UseForm(workspace, document, object, form, !form.empty());
                        SetFields(object, fields); // the form may have changed them
                    }
                    object.params[Games::ParamID] = AddObject(document, object);
                    SaveLinks(document, aside.links, object.params[Games::ParamID]);
                    Json added = Summarize(document, object);
                    if (IsOutside(document, object)) added["warning"] = "it's outside of the map";
                    for (const auto &other : aside.others) added["togetherWith"].push_back(AddObject(document, other));
                    result["added"].push_back(added);
                } catch (const ToolError &error) {
                    throw ToolError("objects[" + std::to_string(i) + "]: " + error.what() + "\nNo object was added.");
                }
            });
        }});

    server.Add({"update_objects", "Change objects", "Changes the given form values and raw fields of objects, everything else stays. To move objects use move_objects, which also takes care of their areas.", Tool::Edits,
        {{"map", MapParameter()}, {"changes", ListParameter({{"type", "object"}, {"properties",
            {{"ids", IdsParameter("Objects that get the same changes")}, {"form", Parameter("object", formDescription)}, {"fields", Parameter("object", fieldsDescription)}}},
            {"required", {"ids"}}}, "Changes to make", {{"minItems", 1}})}}, {"map", "changes"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "update_objects", [&](Json &result) {
                result["changed"] = Json::array();
                for (const auto &change : arguments["changes"]) {
                    const Json form = change.value("form", Json::object()), fields = change.value("fields", Json::object());
                    if (form.empty() && fields.empty()) throw ToolError("give \"form\" or \"fields\" to change");
                    const auto ids = GetIds(change);
                    if (fields.contains("id") && ids.size() > 1) throw ToolError("many objects can't have the same id");
                    for (const int id : ids) try {
                        auto *target = FindObject(document, id);
                        auto object = Games::ToScript(*target);
                        SetFields(object, fields);
                        Aside aside;
                        if (!form.empty()) {
                            aside = UseForm(workspace, document, object, form, true);
                            SetFields(object, fields);
                        }
                        CheckTexts(object);
                        const int newId = object.params[Games::ParamID];
                        if (newId != id)
                            for (const auto &other : GetObjects(document))
                                if (other.params[Games::ParamID] == newId) throw ToolError("another object has the id " + std::to_string(newId));
                        Games::FromScript(object, *target);
                        SaveLinks(document, aside.links, newId);
                        Json changed = Summarize(document, object);
                        for (const auto &other : aside.others) changed["togetherWith"].push_back(AddObject(document, other));
                        result["changed"].push_back(changed);
                    } catch (const ToolError &error) {
                        throw ToolError("object " + std::to_string(id) + ": " + error.what() + "\nNothing was changed.");
                    }
                }
            });
        }});

    server.Add({"move_objects", "Move objects", "Moves objects by a distance in pixels, together with the areas where they walk or work.", Tool::Edits,
        {{"map", MapParameter()}, {"ids", IdsParameter("Objects to move")}, {"dx", Parameter("integer", "To the right")}, {"dy", Parameter("integer", "Down")},
         {"moveAreas", Parameter("boolean", "Whether areas set in absolute positions move too, true by default. Some always do")}}, {"map", "ids"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "move_objects", [&](Json &result) {
                const int dx = arguments.value("dx", 0), dy = arguments.value("dy", 0);
                result["moved"] = Json::array();
                for (const int id : GetIds(arguments)) {
                    auto *target = FindObject(document, id);
                    auto object = Games::ToScript(*target);
                    const auto area = document.GetGame() ? document.GetGame()->GetMovedArea(object) : Games::MovedArea();
                    if (area.mode == Games::MovedArea::Always || arguments.value("moveAreas", true)) MoveArea(object, dx, dy, area.attackRect);
                    object.params[Games::ParamX] += dx;
                    object.params[Games::ParamY] += dy;
                    Games::FromScript(object, *target);
                    Json moved = Summarize(document, object);
                    if (IsOutside(document, object)) moved["warning"] = "it's outside of the map";
                    result["moved"].push_back(moved);
                }
            });
        }});

    server.Add({"delete_objects", "Delete objects", "Removes objects from a map.", Tool::Edits, {{"map", MapParameter()}, {"ids", IdsParameter("Objects to delete")}}, {"map", "ids"},
        [&workspace](const Json &arguments) -> ToolResult {
            auto &document = OpenMap(workspace, arguments);
            return EditMap(workspace, document, "delete_objects", [&](Json &result) {
                auto *plane = document.GetParser().GetMainPlane();
                const auto ids = GetIds(arguments);
                for (const int id : ids) {
                    auto *object = FindObject(document, id);
                    for (int i = plane->GetObjectsCount() - 1; i >= 0; --i)
                        if (plane->GetObjectByIterator(i) == object) plane->DeleteObjectByIterator(i);
                }
                if (const auto *game = document.GetGame())
                    for (const auto &kind : game->GetInfo().links)
                        for (int i = 0; i < plane->GetObjectsCount(); ++i)
                            ChangeLinks(document, kind, *plane->GetObjectByIterator(i), [&](Games::Object &holder) {
                                bool changed = false;
                                for (const int id : ids) changed |= Games::Unlink(kind, holder, id);
                                return changed;
                            });
                result["deleted"] = ids.size();
            });
        }});
}
}
