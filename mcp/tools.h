#ifndef H_MCP_TOOLS
#define H_MCP_TOOLS

#include "document.h"
#include "server.h"

namespace Mcp {
    extern const char *const instructions; // for the agent, about the whole server

    void AddMapTools(Server &server, Workspace &workspace);    // files, properties and planes
    void AddTileTools(Server &server, Workspace &workspace);   // tiles, their attributes and brushes
    void AddObjectTools(Server &server, Workspace &workspace); // games and objects
    void AddViewTools(Server &server, Workspace &workspace);   // pictures, assets and checking

    // Parts of schemas.
    Json Parameter(const char *type, const std::string &description, Json more = Json::object());
    Json MapParameter();
    Json PlaneParameter();
    Json AreaParameter(const std::string &description); // [x, y, width, height]
    Json ListParameter(Json items, const std::string &description, Json more = Json::object());

    Document &OpenMap(Workspace &workspace, const Json &arguments);

    // The number of the plane given by its name or number, the main one by default.
    int GetPlaneIndex(Document &document, const Json &arguments, const char *key = "plane");

    // The result of a change: whether there was any, and what there is to tell.
    Json EditMap(Workspace &workspace, Document &document, const std::string &name, const std::function<void(Json &)> &change);

    // The logs of scripts, when there are any.
    void AddWarnings(Workspace &workspace, Json &result);

    std::string GetName(const WWD::Plane &plane);
}

#endif
