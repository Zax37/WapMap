#include "server.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace Mcp {
namespace {
    // Since this version every request stands on its own and carries the version in "_meta"; there is no handshake.
    const std::vector<std::string> statelessVersions = {"2026-07-28"};
    // The ones before it begin with "initialize". The first one is offered to clients that ask for something else.
    const std::vector<std::string> sessionVersions = {"2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"};

    constexpr const char *versionKey = "io.modelcontextprotocol/protocolVersion";
    constexpr const char *serverInfoKey = "io.modelcontextprotocol/serverInfo";
    constexpr int cacheTime = 60 * 60 * 1000; // the tools never change while the server is running

    struct ProtocolError {
        int code;
        std::string message;
        Json data;
    };

    std::string Base64(const std::string &data) {
        static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string result;
        result.reserve((data.size() + 2) / 3 * 4);
        for (size_t i = 0; i < data.size(); i += 3) {
            unsigned value = 0;
            for (size_t j = 0; j < 3; ++j) value = value << 8 | (i + j < data.size() ? static_cast<unsigned char>(data[i + j]) : 0);
            for (size_t j = 0; j < 4; ++j) result += i + j <= data.size() ? digits[value >> (18 - 6 * j) & 63] : '=';
        }
        return result;
    }

    std::string Dump(const Json &json) { return json.dump(-1, ' ', false, Json::error_handler_t::replace); }

    void Print(const Json &json, size_t indent, std::string &result) {
        const std::string line = Dump(json);
        const bool simple = json.is_array() && std::none_of(json.begin(), json.end(), [](const Json &item) { return item.is_structured(); });
        if (!json.is_structured() || line.size() + indent <= 160 || simple) {
            result += line;
            return;
        }
        const bool object = json.is_object();
        result += object ? '{' : '[';
        bool first = true;
        for (const auto &[key, value] : json.items()) {
            if (!first) result += ',';
            first = false;
            result += '\n';
            result.append(indent + 1, ' ');
            if (object) result += Dump(key) + ':';
            Print(value, indent + 1, result);
        }
        result += '\n';
        result.append(indent, ' ');
        result += object ? '}' : ']';
    }

    bool HasType(const Json &value, const std::string &type) {
        if (type == "object") return value.is_object();
        if (type == "array") return value.is_array();
        if (type == "string") return value.is_string();
        if (type == "boolean") return value.is_boolean();
        if (type == "null") return value.is_null();
        if (type == "number") return value.is_number();
        if (type != "integer") return false;
        if (value.is_number_unsigned()) return value.get<std::uint64_t>() <= INT32_MAX;
        return value.is_number_integer() && value.get<std::int64_t>() >= INT32_MIN && value.get<std::int64_t>() <= INT32_MAX;
    }

    std::vector<std::string> GetTypes(const Json &schema) {
        const auto type = schema.find("type");
        if (type == schema.end()) return {};
        if (type->is_string()) return {type->get<std::string>()};
        return type->get<std::vector<std::string>>();
    }

    std::string Join(const std::vector<std::string> &list, const char *separator) {
        std::string result;
        for (const auto &item : list) result += (result.empty() ? "" : separator) + item;
        return result;
    }

    void Check(const Json &schema, Json &value, const std::string &path) {
        const auto types = GetTypes(schema);
        const auto fits = [&](const Json &candidate) {
            return types.empty() || std::any_of(types.begin(), types.end(), [&](const std::string &type) { return HasType(candidate, type); });
        };
        if (value.is_number_float()) {
            const double number = value.get<double>();
            if (number == std::floor(number) && std::abs(number) <= INT32_MAX) value = static_cast<std::int64_t>(number);
        }
        // Some clients give everything as a text.
        if (!fits(value) && value.is_string()) {
            auto parsed = Json::parse(value.get<std::string>(), nullptr, false);
            if (!parsed.is_discarded() && fits(parsed)) value = std::move(parsed);
        }
        if (!fits(value)) throw ToolError(path + " has to be of type " + Join(types, " or ") + ", not " + Dump(value).substr(0, 80));

        if (const auto allowed = schema.find("enum"); allowed != schema.end() &&
            std::find(allowed->begin(), allowed->end(), value) == allowed->end())
            throw ToolError(path + " has to be one of " + Dump(*allowed) + ", not " + Dump(value).substr(0, 80));
        if (value.is_number()) {
            if (const auto limit = schema.find("minimum"); limit != schema.end() && value < *limit)
                throw ToolError(path + " can't be less than " + Dump(*limit));
            if (const auto limit = schema.find("maximum"); limit != schema.end() && value > *limit)
                throw ToolError(path + " can't be more than " + Dump(*limit));
        } else if (value.is_array()) {
            if (const auto limit = schema.find("minItems"); limit != schema.end() && value.size() < limit->get<size_t>())
                throw ToolError(path + " needs at least " + Dump(*limit) + " items");
            if (const auto limit = schema.find("maxItems"); limit != schema.end() && value.size() > limit->get<size_t>())
                throw ToolError(path + " can't have more than " + Dump(*limit) + " items");
            if (const auto items = schema.find("items"); items != schema.end())
                for (size_t i = 0; i < value.size(); ++i) Check(*items, value[i], path + "[" + std::to_string(i) + "]");
        } else if (value.is_object()) {
            const auto properties = schema.find("properties");
            if (properties == schema.end()) return;
            for (auto &[key, item] : value.items()) {
                const auto property = properties->find(key);
                if (property != properties->end()) {
                    Check(*property, item, path.empty() ? key : path + "." + key);
                    continue;
                }
                std::vector<std::string> names;
                for (const auto &known : properties->items()) names.push_back(known.key());
                throw ToolError("unknown " + (path.empty() ? "argument" : "field of " + path) + " \"" + key + "\"; there are: " + Join(names, ", "));
            }
            if (const auto required = schema.find("required"); required != schema.end())
                for (const auto &key : *required)
                    if (!value.contains(key.get<std::string>()))
                        throw ToolError((path.empty() ? "" : path + ": ") + "\"" + key.get<std::string>() + "\" is required");
        }
    }

    // Objects only accept the listed properties, unless they say otherwise.
    void CloseObjects(Json &schema) {
        if (!schema.is_object()) return;
        if (auto properties = schema.find("properties"); properties != schema.end()) {
            for (auto &property : *properties) CloseObjects(property);
            if (!schema.contains("additionalProperties")) schema["additionalProperties"] = false;
        }
        if (auto items = schema.find("items"); items != schema.end()) CloseObjects(*items);
    }

    Json GetSchema(const Tool &tool) {
        Json schema = {{"type", "object"}, {"properties", tool.parameters.is_null() ? Json::object() : tool.parameters}};
        if (!tool.required.empty()) schema["required"] = tool.required;
        CloseObjects(schema);
        return schema;
    }
}

void CheckArguments(const Tool &tool, Json &arguments) { Check(GetSchema(tool), arguments, ""); }

std::string Print(const Json &json) {
    std::string result;
    Print(json, 0, result);
    return result;
}

Server::Server(std::string name, std::string title, std::string version, std::string instructions)
    : info({{"name", std::move(name)}, {"title", std::move(title)}, {"version", std::move(version)}}),
      instructions(std::move(instructions)) {}

void Server::Add(Tool tool) { tools.push_back(std::move(tool)); }

Json Server::ListTools() const {
    Json list = Json::array();
    for (const auto &tool : tools) {
        const bool readOnly = tool.effect == Tool::ReadOnly;
        Json annotations = {{"title", tool.title}, {"readOnlyHint", readOnly}};
        if (!readOnly) annotations["destructiveHint"] = tool.effect == Tool::Destructive;
        annotations["openWorldHint"] = false;
        list.push_back({{"name", tool.name}, {"title", tool.title}, {"description", tool.description},
                        {"inputSchema", GetSchema(tool)}, {"annotations", annotations}});
    }
    return {{"tools", list}};
}

Json Server::CallTool(const Json &parameters) {
    const std::string name = parameters.value("name", "");
    const auto tool = std::find_if(tools.begin(), tools.end(), [&](const Tool &candidate) { return candidate.name == name; });
    if (tool == tools.end()) throw ProtocolError{-32602, "Unknown tool: " + name, nullptr};

    const auto fail = [](const std::string &message) {
        return Json{{"content", {{{"type", "text"}, {"text", message}}}}, {"isError", true}};
    };
    try {
        Json arguments = parameters.contains("arguments") && !parameters["arguments"].is_null() ? parameters["arguments"] : Json::object();
        if (!arguments.is_object()) throw ProtocolError{-32602, "\"arguments\" has to be an object", nullptr};
        CheckArguments(*tool, arguments);
        const ToolResult result = tool->call(arguments);
        Json content = Json::array();
        for (const auto &image : result.images)
            content.push_back({{"type", "image"}, {"data", Base64(image)}, {"mimeType", "image/png"}});
        content.push_back({{"type", "text"}, {"text", result.data.is_string() ? result.data.get<std::string>() : Print(result.data)}});
        return {{"content", content}, {"isError", false}};
    } catch (const ToolError &error) {
        return fail(error.what());
    } catch (const std::exception &error) {
        return fail(name + " failed: " + error.what());
    }
}

Json Server::Dispatch(const std::string &method, const Json &parameters, bool stateless) {
    if (method == "tools/list" || (method == "server/discover" && stateless)) {
        Json result;
        if (method == "tools/list") {
            if (parameters.contains("cursor")) throw ProtocolError{-32602, "Invalid cursor", nullptr};
            result = ListTools();
        } else {
            result = {{"supportedVersions", statelessVersions}, {"capabilities", {{"tools", Json::object()}}}, {"instructions", instructions}};
        }
        if (stateless) {
            result["ttlMs"] = cacheTime;
            result["cacheScope"] = "public";
        }
        return result;
    }
    if (method == "tools/call") return CallTool(parameters);
    if (method == "ping" && !stateless) return Json::object();
    if (method == "initialize" && !stateless) {
        const std::string requested = parameters.value("protocolVersion", "");
        const bool known = std::find(sessionVersions.begin(), sessionVersions.end(), requested) != sessionVersions.end();
        return {{"protocolVersion", known ? requested : sessionVersions.front()}, {"capabilities", {{"tools", Json::object()}}},
                {"serverInfo", info}, {"instructions", instructions}};
    }
    throw ProtocolError{-32601, "Method not found: " + method, nullptr};
}

Json Server::Handle(const Json &message) {
    const auto fail = [](const Json &id, int code, const std::string &text, const Json &data = nullptr) {
        Json error = {{"code", code}, {"message", text}};
        if (!data.is_null()) error["data"] = data;
        return Json{{"jsonrpc", "2.0"}, {"id", id}, {"error", error}};
    };
    if (message.is_array()) { // a batch, which only the version 2025-03-26 has
        Json answers = Json::array();
        for (const auto &item : message)
            if (auto answer = Handle(item); !answer.is_null()) answers.push_back(std::move(answer));
        if (message.empty()) return fail(nullptr, -32600, "Invalid request");
        return answers.empty() ? Json() : answers;
    }
    if (!message.is_object()) return fail(nullptr, -32600, "Invalid request");
    const Json id = message.contains("id") ? message["id"] : Json();
    if (!message.contains("method") || !message["method"].is_string())
        return message.contains("result") || message.contains("error") ? Json() : fail(id, -32600, "Invalid request");
    if (!message.contains("id")) return {}; // notifications: nothing here depends on them

    const Json parameters = message.contains("params") ? message["params"] : Json::object();
    if (!parameters.is_object()) return fail(id, -32602, "\"params\" has to be an object");
    try {
        const auto meta = parameters.find("_meta");
        const bool stateless = meta != parameters.end() && meta->is_object() && meta->contains(versionKey);
        if (stateless && std::none_of(statelessVersions.begin(), statelessVersions.end(), [&](const std::string &version) { return (*meta)[versionKey] == Json(version); }))
            throw ProtocolError{-32022, "Unsupported protocol version", {{"supported", statelessVersions}, {"requested", (*meta)[versionKey]}}};
        Json result = Dispatch(message["method"].get<std::string>(), parameters, stateless);
        if (stateless) {
            result["resultType"] = "complete";
            result["_meta"] = {{serverInfoKey, info}};
        }
        return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
    } catch (const ProtocolError &error) {
        return fail(id, error.code, error.message, error.data);
    } catch (const std::exception &error) {
        return fail(id, -32602, error.what());
    }
}

void Server::Run(std::istream &input, std::ostream &output) {
    for (std::string line; std::getline(input, line);) {
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        const auto message = Json::parse(line, nullptr, false);
        const Json answer = message.is_discarded()
            ? Json{{"jsonrpc", "2.0"}, {"id", nullptr}, {"error", {{"code", -32700}, {"message", "Parse error"}}}}
            : Handle(message);
        if (!answer.is_null()) output << Dump(answer) << '\n' << std::flush;
    }
}
}
