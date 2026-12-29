#ifndef H_MCP_SERVER
#define H_MCP_SERVER

#include <functional>
#include <istream>
#include <json.hpp>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

// The Model Context Protocol over standard input and output. It knows nothing about maps.
namespace Mcp {
    using Json = nlohmann::ordered_json;

    // Something the agent can correct. Its message is the result of the tool.
    struct ToolError : std::runtime_error {
        using std::runtime_error::runtime_error;
    };

    struct ToolResult {
        Json data;
        std::vector<std::string> images; // PNG

        ToolResult(Json data = Json::object()) : data(std::move(data)) {}
    };

    struct Tool {
        enum Effect { ReadOnly, Edits, Destructive }; // the last one can lose something that undo doesn't bring back

        std::string name, title, description;
        Effect effect = ReadOnly;
        Json parameters; // properties of the JSON Schema, in the order they are described
        std::vector<std::string> required;
        std::function<ToolResult(const Json &)> call;
    };

    // Adds missing "type"s of the parameters, turns values like "5" into what the schema asks for, and refuses everything
    // that doesn't fit it.
    void CheckArguments(const Tool &tool, Json &arguments);

    // JSON that is short, and still readable: only what doesn't fit in a line is broken into more of them.
    std::string Print(const Json &json);

    class Server {
    public:
        Server(std::string name, std::string title, std::string version, std::string instructions);

        void Add(Tool tool);
        const std::vector<Tool> &GetTools() const { return tools; }

        // Null when there is nothing to answer.
        Json Handle(const Json &message);

        // Answers until the input ends.
        void Run(std::istream &input, std::ostream &output);

    private:
        Json Dispatch(const std::string &method, const Json &parameters, bool stateless);
        Json ListTools() const;
        Json CallTool(const Json &parameters);

        Json info;
        std::string instructions;
        std::vector<Tool> tools;
    };
}

#endif
