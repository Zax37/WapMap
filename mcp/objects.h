#ifndef H_MCP_OBJECTS
#define H_MCP_OBJECTS

#include "document.h"
#include "server.h"

// Objects and their "easy edit" forms as JSON. Fields have the names from game scripts, see WapMap/games/README.md.
namespace Mcp {
    // Only what isn't 0 or empty. Rectangles are [x1, y1, x2, y2], flags are lists of names.
    Json ToJson(const Games::Object &object);

    // One field, also when it's 0. Null when there's no such field.
    Json GetField(const Games::Object &object, const std::string &name);
    void SetField(Games::Object &object, const std::string &name, const Json &value);
    void SetFields(Games::Object &object, const Json &fields);
    std::vector<std::string> GetFieldNames();

    // Named bits. The names for plane and map flags are here as well.
    Json FlagsToJson(const std::string &kind, int value);
    int FlagsFromJson(const std::string &kind, const Json &value);

    Json DescribeForm(const Games::Form &form, const Workspace &workspace);

    // Sets the values in any order, because one can decide whether there is another. Throws when some don't fit;
    // the others are changed then, so the form is of no use any more.
    void FillForm(Games::Form &form, const Json &values, const Workspace &workspace);

    // Why the form can't be saved.
    std::string GetInvalidFields(const Games::Form &form, const Workspace &workspace);

    // How the area of an object moves together with it. The one the object doesn't use stays.
    void MoveArea(Games::Object &object, int dx, int dy, bool attackRect);

    WWD::Object *FindObject(Document &document, int id);
}

#endif
