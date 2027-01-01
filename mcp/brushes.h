#ifndef H_MCP_BRUSHES
#define H_MCP_BRUSHES

#include "document.h"
#include "server.h"
#include <memory>
#include <string>
#include <vector>

namespace Mcp {
    struct Script;

    // Brushes of the editor that fit the map: scripts that place tiles which match what is already there.
    // The files are the same, see res/copy/brush.
    class Brushes {
    public:
        Brushes(Workspace &workspace, Document &document);
        ~Brushes();

        struct Setting {
            enum Kind { Checkbox = 1, Text = 2, Choice = 3, Slider = 4 } kind = Checkbox;
            std::string label, value; // the value of a checkbox and a choice is a number
            std::vector<std::string> options;
            int from = 0, to = 0; // of a slider
        };

        struct Brush {
            std::string name, file, tileSet;
            int icon = -1; // a tile
            std::vector<std::unique_ptr<Setting>> settings;

        private:
            friend class Brushes;
            Script *script = nullptr;
            int placed = -1; // a registry reference
            bool hasTools = false; // it fills areas by itself
            int stepX = 1, stepY = 1;
        };

        // Where a brush is used: at a place, or in a whole area when x2 and y2 are given.
        struct Use {
            int x, y;
            int x2 = -1, y2 = -1;
        };

        const std::vector<Brush> &GetBrushes() const { return brushes; }

        // Files that couldn't be used, and what the scripts said.
        const std::vector<std::string> &GetLog() const { return log; }

        // The settings are by label. A choice is an option or its number from 0, a slider is a number.
        void Set(Brush &brush, const Json &values);
        Brush &Find(const std::string &name);

        // One stroke: the button of the mouse is held from the first use to the last one.
        void Apply(Brush &brush, const std::vector<Use> &uses);

        WWD::Plane *GetPlane(const Brush &brush);

    private:
        friend struct Script;
        Script *Load(const std::string &file, const std::string &directory);
        void LoadLevel(const std::string &directory, const std::string &file);
        void LoadFile(const std::string &directory, const std::string &file);

        Workspace &workspace;
        Document &document;
        std::vector<std::unique_ptr<Script>> scripts;
        std::vector<Brush> brushes;
        std::vector<std::string> log;
    };
}

#endif
