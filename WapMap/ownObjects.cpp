#include "ownObjects.h"
#include "games/game.h"
#include "../incl/json.hpp"

using Json = nlohmann::ordered_json;

namespace {
    const std::vector<std::string> textFields = {"name", "logic", "imageSet", "anim"};

    Json Write(Games::Object object) {
        static Games::Object empty;
        Json result = Json::object();
        for (const auto &name : textFields)
            if (const auto *text = Games::FindTextField(object, name); text && !text->empty()) result[name] = *text;
        for (const auto &name : Games::GetNumberFields())
            if (const int value = *Games::FindNumberField(object, name)) result[name] = value;
        for (const auto &name : Games::GetRectFields())
            if (const auto &rect = *Games::FindRectField(object, name); rect != *Games::FindRectField(empty, name))
                result[name] = {rect.x1, rect.y1, rect.x2, rect.y2};
        return result;
    }

    Games::Object Read(const Json &json) {
        Games::Object result;
        for (const auto &[name, value] : json.items()) {
            if (auto *text = Games::FindTextField(result, name); text && value.is_string()) *text = value.get<std::string>();
            if (auto *number = Games::FindNumberField(result, name); number && value.is_number_integer()) *number = value.get<int>();
            auto *rect = Games::FindRectField(result, name);
            if (!rect || !value.is_array() || value.size() != 4) continue;
            int sides[4]{};
            for (int i = 0; i < 4; ++i)
                if (value[i].is_number_integer()) sides[i] = value[i].get<int>();
            *rect = {sides[0], sides[1], sides[2], sides[3]};
        }
        return result;
    }
}

std::string WriteOwnObjects(const std::vector<cOwnObject> &objects) {
    Json list = Json::array();
    for (const auto &own : objects) {
        Json item = {{"name", own.name}, {"object", Write(own.object)}};
        if (auto properties = Json::parse(own.properties, nullptr, false); properties.is_object()) item["properties"] = properties;
        list.push_back(std::move(item));
    }
    return list.dump(-1, ' ', false, Json::error_handler_t::replace);
}

std::vector<cOwnObject> ReadOwnObjects(const std::string &json) {
    std::vector<cOwnObject> result;
    const auto list = Json::parse(json, nullptr, false);
    if (!list.is_array()) return result;
    for (const auto &item : list) {
        if (!item.is_object() || !item.contains("object") || !item["object"].is_object()) continue;
        cOwnObject own;
        own.object = Read(item["object"]);
        if (item.contains("name") && item["name"].is_string()) own.name = item["name"].get<std::string>();
        if (item.contains("properties") && item["properties"].is_object()) own.properties = item["properties"].dump();
        result.push_back(std::move(own));
    }
    return result;
}
