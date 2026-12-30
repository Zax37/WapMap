#include "objects.h"
#include "../WapMap/games/wwdObject.h"
#include <algorithm>
#include <climits>

namespace Mcp {
namespace {
    const std::vector<std::string> textFields = {"logic", "imageSet", "anim", "name"};

    const std::vector<std::string> &GetFlagNames(const std::string &kind) {
        static const std::map<std::string, std::vector<std::string>> names = {
            {"drawFlags", {"noDraw", "mirror", "invert", "flash"}},
            {"dynamicFlags", {"noHit", "alwaysActive", "safe", "autoHitDamage"}},
            {"addFlags", {"difficult", "eyeCandy", "highDetail", "multiplayer", "extraMemory", "fastCpu"}},
            {"userFlags", {"user1", "user2", "user3", "user4", "user5", "user6", "user7", "user8", "user9", "user10", "user11", "user12"}},
            {"typeFlags", {"generic", "player", "enemy", "powerup", "shot", "playerShot", "enemyShot", "special", "user1", "user2", "user3", "user4"}},
            {"hitTypeFlags", {"generic", "player", "enemy", "powerup", "shot", "playerShot", "enemyShot", "special", "user1", "user2", "user3", "user4"}},
            {"planeFlags", {"main", "noDraw", "wrapX", "wrapY", "autoTileSize"}},
        };
        static const std::vector<std::string> none;
        const auto found = names.find(kind);
        return found == names.end() ? none : found->second;
    }

    const char *GetKindName(Games::Field::Kind kind) {
        static const char *const names[] = {"label", "separator", "checkbox", "number", "text", "choice", "list", "imageChoice", "image",
                                            "point", "area", "vector", "handle", "items", "sound", "animation", "button", "links"};
        return names[kind];
    }

    Json ValueToJson(const Games::Value &value) {
        return std::visit([](const auto &v) -> Json {
            if constexpr (std::is_same_v<std::decay_t<decltype(v)>, std::monostate>) return nullptr;
            else return v;
        }, value);
    }

    std::optional<Games::Value> ValueFromJson(const Json &json) {
        if (json.is_null()) return Games::Value();
        if (json.is_boolean()) return Games::Value(json.get<bool>());
        if (json.is_number_float() && json.get<double>() != static_cast<int>(json.get<double>())) return std::nullopt;
        if (json.is_number()) return Games::Value(json.get<int>());
        if (json.is_string()) return Games::Value(json.get<std::string>());
        if (!json.is_array()) return std::nullopt;
        std::vector<int> list;
        for (const auto &item : json) {
            if (!item.is_number_integer()) return std::nullopt;
            list.push_back(item.get<int>());
        }
        return Games::Value(list);
    }

    // Labels often stand in a field of their own, before what they are about.
    std::string GetLabel(const std::vector<Games::Field> &fields, size_t index, const Workspace &workspace) {
        std::string label = fields[index].label;
        for (size_t i = index; label.empty() && i-- > 0 && fields[i].kind != Games::Field::Separator;)
            if (fields[i].kind == Games::Field::Label) label = fields[i].label;
        label = workspace.GetText(label);
        while (!label.empty() && (label.back() == ':' || label.back() == ' ')) label.pop_back();
        return label;
    }

    std::string GetOptionLabel(const Games::Field::Option &option, const Workspace &workspace) {
        for (const auto &text : {option.label, option.hint, option.icon, option.imageSet})
            if (!text.empty()) return workspace.GetText(text);
        return "";
    }

    Json DescribeField(const std::vector<Games::Field> &fields, size_t index, const Workspace &workspace) {
        using Games::Field;
        const Field &field = fields[index];
        Json result = {{"id", field.id}, {"kind", GetKindName(field.kind)}};
        if (const auto label = GetLabel(fields, index, workspace); !label.empty()) result["label"] = label;
        if (field.kind != Field::Button) result["value"] = ValueToJson(field.value);
        if (field.kind == Field::Number && (field.min || field.max)) {
            result["min"] = field.min;
            if (field.max != INT_MAX) result["max"] = field.max;
        }
        if (field.kind == Field::Items || (field.kind == Field::Links && field.max)) result["slots"] = field.max;
        if (!field.hint.empty()) result["hint"] = workspace.GetText(field.hint);
        if (!field.enabled) result["enabled"] = false;
        if (field.invalid) result["invalid"] = true;
        if (!field.unusable.empty()) result["itemsWithNoEffect"] = field.unusable;
        Json options = Json::array();
        size_t more = 0;
        for (const auto &option : field.options) {
            if (option.gap || !option.enabled) continue;
            if (options.size() >= 60) {
                ++more;
                continue;
            }
            const auto label = GetOptionLabel(option, workspace);
            const Json value = ValueToJson(option.value);
            if (label.empty() || value == Json(label)) options.push_back(value);
            else options.push_back({{"value", value}, {"label", label}});
        }
        if (!options.empty()) result["options"] = options;
        if (more) result["moreOptions"] = more;
        return result;
    }

    bool IsInput(const Games::Field &field) {
        return !field.id.empty() && field.kind != Games::Field::Label && field.kind != Games::Field::Separator;
    }

    std::string GetInputs(const Games::Form &form) {
        std::string names;
        for (const auto &field : form.GetFields())
            if (IsInput(field)) names += (names.empty() ? "" : ", ") + field.id;
        return names;
    }

    std::string ToLower(std::string text) {
        for (char &c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    }
}

Json FlagsToJson(const std::string &kind, int value) {
    const auto &names = GetFlagNames(kind);
    Json result = Json::array();
    for (size_t i = 0; i < names.size(); ++i) {
        if (value & 1 << i) result.push_back(names[i]);
        value &= ~(1 << i);
    }
    if (value) result.push_back(value); // bits without a name
    return result;
}

int FlagsFromJson(const std::string &kind, const Json &value) {
    if (value.is_number_integer()) return value.get<int>();
    if (value.is_string()) return FlagsFromJson(kind, Json::array({value}));
    const auto &names = GetFlagNames(kind);
    const auto refuse = [&] { return ToolError(kind + " has to be a number or a list of: " + Json(names).dump()); };
    if (!value.is_array()) throw refuse();
    int result = 0;
    for (const auto &item : value) {
        if (item.is_number_integer()) {
            result |= item.get<int>();
            continue;
        }
        const auto name = item.is_string() ? std::find_if(names.begin(), names.end(), [&](const std::string &known) {
            return ToLower(known) == ToLower(item.get<std::string>());
        }) : names.end();
        if (name == names.end()) throw refuse();
        result |= 1 << (name - names.begin());
    }
    return result;
}

std::vector<std::string> GetFieldNames() {
    std::vector<std::string> names = {"id"};
    for (const auto *list : {&textFields, &Games::GetNumberFields(), &Games::GetRectFields()})
        for (const auto &name : *list)
            if (name != "id") names.push_back(name);
    return names;
}

Json GetField(const Games::Object &object, const std::string &name) {
    auto &source = const_cast<Games::Object &>(object); // only read below
    if (const auto *text = Games::FindTextField(source, name)) return *text;
    if (const auto *number = Games::FindNumberField(source, name))
        return GetFlagNames(name).empty() ? Json(*number) : FlagsToJson(name, *number);
    if (const auto *rect = Games::FindRectField(source, name)) return Json::array({rect->x1, rect->y1, rect->x2, rect->y2});
    return nullptr;
}

Json ToJson(const Games::Object &object) {
    static const std::vector<std::string> names = GetFieldNames();
    static const Games::Object empty;
    Json result = Json::object();
    for (const auto &name : names) {
        Json value = GetField(object, name);
        if (name == "id" || name == "logic" || name == "x" || name == "y" || value != GetField(empty, name)) result[name] = std::move(value);
    }
    return result;
}

void SetField(Games::Object &object, const std::string &name, const Json &value) {
    if (auto *text = Games::FindTextField(object, name)) {
        if (!value.is_string()) throw ToolError(name + " has to be a text");
        Workspace::CheckText(name, value.get<std::string>(), 1000);
        *text = value.get<std::string>();
    } else if (auto *number = Games::FindNumberField(object, name)) {
        if (!GetFlagNames(name).empty()) *number = FlagsFromJson(name, value);
        else if (value.is_number() && value.get<double>() == static_cast<int>(value.get<double>())) *number = value.get<int>();
        else throw ToolError(name + " has to be a whole number");
    } else if (auto *rect = Games::FindRectField(object, name)) {
        std::vector<int> sides;
        if (value.is_array())
            for (const auto &side : value)
                if (side.is_number_integer()) sides.push_back(side.get<int>());
        if (value.is_object())
            for (const char *side : {"x1", "y1", "x2", "y2"})
                if (value.contains(side) && value[side].is_number_integer()) sides.push_back(value[side].get<int>());
        if (sides.size() != 4 || value.size() != 4) throw ToolError(name + " has to be [x1, y1, x2, y2]");
        *rect = {sides[0], sides[1], sides[2], sides[3]};
    } else {
        std::string names;
        for (const auto &known : GetFieldNames()) names += (names.empty() ? "" : ", ") + known;
        throw ToolError("objects have no field \"" + name + "\"; there are: " + names);
    }
}

void SetFields(Games::Object &object, const Json &fields) {
    for (const auto &[name, value] : fields.items()) SetField(object, name, value);
}

Json DescribeForm(const Games::Form &form, const Workspace &workspace) {
    Json fields = Json::array();
    for (size_t i = 0; i < form.GetFields().size(); ++i)
        if (IsInput(form.GetFields()[i]) && !form.GetFields()[i].forNext && !form.GetFields()[i].saves)
            fields.push_back(DescribeField(form.GetFields(), i, workspace));
    return {{"title", workspace.GetText(form.GetTitle())}, {"fields", fields}};
}

void FillForm(Games::Form &form, const Json &values, const Workspace &workspace) {
    using Games::Field;
    const auto find = [&](const std::string &id) -> const Field * {
        for (const auto &field : form.GetFields())
            if (IsInput(field) && field.id == id) return &field;
        return nullptr;
    };
    // Options can also be given by their label.
    const auto convert = [&](const Field &field, const Json &json) -> std::optional<Games::Value> {
        auto value = ValueFromJson(json);
        if (field.options.empty()) return value;
        for (const auto &option : field.options)
            if (value && option.value == *value) return value;
        if (json.is_string())
            for (const auto &option : field.options)
                if (option.enabled && !option.gap && ToLower(GetOptionLabel(option, workspace)) == ToLower(json.get<std::string>())) return option.value;
        return value;
    };

    std::map<std::string, bool> pressed;
    std::vector<std::string> pending;
    for (int round = 0; round < 8; ++round) {
        pending.clear();
        bool progress = false;
        for (const auto &[id, json] : values.items()) {
            const auto *field = find(id);
            if (!field) {
                pending.push_back(id);
                continue;
            }
            if (field->kind == Field::Button) {
                if (pressed[id] || json == Json(false)) continue;
                pressed[id] = true;
                if (field->saves) throw ToolError("form: \"" + id + "\" saves the object, which happens anyway");
                form.Set(id, true);
                progress = true;
                continue;
            }
            const auto value = convert(*field, json);
            if (value && field->value == *value) continue;
            pending.push_back(id);
            if (value && form.Set(id, *value)) progress = true;
        }
        if (pending.empty()) return;
        if (!progress) break;
    }

    std::string problems;
    for (const auto &id : pending) {
        problems += problems.empty() ? "" : "\n";
        const auto &fields = form.GetFields();
        const auto field = std::find_if(fields.begin(), fields.end(), [&](const Field &f) { return IsInput(f) && f.id == id; });
        if (field == fields.end()) problems += "form has no field \"" + id + "\" with these values; it has: " + GetInputs(form);
        else problems += "form: " + values[id].dump(-1, ' ', false, Json::error_handler_t::replace) + " doesn't fit \"" + id + "\": " + DescribeField(fields, field - fields.begin(), workspace).dump(-1, ' ', false, Json::error_handler_t::replace);
    }
    throw ToolError(problems);
}

std::string GetInvalidFields(const Games::Form &form, const Workspace &workspace) {
    std::string result;
    for (size_t i = 0; i < form.GetFields().size(); ++i) {
        const auto &field = form.GetFields()[i];
        if (field.invalid && field.enabled)
            result += (result.empty() ? "" : "\n") + DescribeField(form.GetFields(), i, workspace).dump(-1, ' ', false, Json::error_handler_t::replace);
    }
    return result;
}

void MoveArea(Games::Object &object, int dx, int dy, bool attackRect) {
    using namespace Games;
    // 0 means that there is no limit on that side
    const auto move = [](int &side, int distance) { if (side != 0) side += distance; };
    move(attackRect ? object.attackRect.x1 : object.params[ParamMinX], dx);
    move(attackRect ? object.attackRect.y1 : object.params[ParamMinY], dy);
    move(attackRect ? object.attackRect.x2 : object.params[ParamMaxX], dx);
    move(attackRect ? object.attackRect.y2 : object.params[ParamMaxY], dy);
}

WWD::Object *FindObject(Document &document, int id) {
    auto *plane = document.GetParser().GetMainPlane();
    WWD::Object *found = nullptr;
    for (int i = 0; i < plane->GetObjectsCount(); ++i) {
        auto *object = plane->GetObjectByIterator(i);
        if (object->GetParam(WWD::Param_ID) != id) continue;
        if (found)
            throw ToolError("more than one object has the id " + std::to_string(id) + "; set_map_properties with renumberDuplicates gives them new ones");
        found = object;
    }
    if (!found) throw ToolError("there is no object with the id " + std::to_string(id));
    return found;
}
}
