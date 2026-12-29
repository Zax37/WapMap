#ifndef H_MCP_RENDER
#define H_MCP_RENDER

#include "canvas.h"
#include "document.h"
#include <set>

namespace Mcp {
    struct View {
        int x = 0, y = 0, width = 0, height = 0; // in pixels of the map
        double scale = 1;
        int plane = -1; // only this one, without parallax; all when negative
        bool objects = true, ids = false, grid = false, tileIds = false, attributes = false;
        std::set<int> details; // objects to mark and to draw what their scripts say about them
    };

    // Colors of tile attributes in the picture, for the description.
    extern const char *const attributeLegend;

    Canvas Render(Document &document, const Workspace &workspace, const View &view);

    // Where the object's picture is on the map.
    Games::Rect GetBounds(Document &document, const Games::Object &object);
}

#endif
